/* HEX-592, HEX-589, HEX-594: live meal demand and paged diners share one read-only view. */
#include "core/demand.h"
#include "core/city_internal.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/quests.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static void totals(void)
{
    DishDemand d = {.story=2,.civilians=4,.assigned=2,.stock=1,.ready=1,.cooking=1};
    demand_totals(&d);
    CHECK(d.wanted == 4 && d.missing == 3 && d.make == 1);
    d.held = 2; // The one free serving is already separate from both counters.
    demand_totals(&d);
    CHECK(d.wanted == 4 && d.missing == 3 && d.make == 1);
    d.cooking = INT_MAX;
    demand_totals(&d);
    CHECK(d.missing == 3 && !d.make);
    d.stock = 3;
    demand_totals(&d);
    CHECK(d.missing == 1 && !d.make);
    d.assigned = 7;
    demand_totals(&d);
    CHECK(!d.wanted && !d.missing && !d.make);
}

static void story(void)
{
    FirstDay day;
    Town town;
    Diner rows[2];
    day_init(&day);
    CHECK(!city_diners(NULL,&day,DEMAND_ALL,-1,0,NULL,0));
    CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    day.harvests = 63;
    day.kitchen.coins = 5000;
    day.kitchen.jobs[job_slot(GRILL,0)] = (Job){BURGER,0};
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,24,13}));
    CHECK(city_diners(NULL,&day,DEMAND_ALL,-1,0,rows,2) == 1);
    CHECK(rows[0].resident == DAVE && rows[0].ticks == -1 && rows[0].food == BURGER);
    CHECK(!rows[0].fish && !rows[0].address && !rows[0].offer);
    CHECK(!city_diners(NULL,&day,DEMAND_READY,BURGER,0,rows,2));
    CHECK(day_collect(&day,job_slot(GRILL,0)));
    CHECK(day_deliver(&day,DAVE,0,NULL));
    day.wish_age[KRABS] = WISH_TICKS-1;
    CHECK(city_diners(NULL,&day,DEMAND_STORY,-1,0,rows,2) == 2);
    CHECK(rows[0].resident == KRABS && rows[0].ticks == 1 && rows[1].resident == SPONGEBOB);
    CHECK(day_wish_step(&day,1) == (1u<<KRABS));
    CHECK(!city_diners(NULL,&day,DEMAND_ALL,BURGER,0,NULL,0));
    CHECK(city_diners(NULL,&day,DEMAND_ALL,-1,0,rows,2) == 2);
    CHECK(rows[0].ticks == WISH_TICKS && rows[1].ticks == WISH_TICKS-1);

    day.work[KRABS] = (IndoorJob){WORK_INSIDE,100};
    day.visits[SPONGEBOB] = VISIT_TICKS;
    CHECK(!city_diners(NULL,&day,DEMAND_ALL,-1,0,NULL,0));
    day.visits[SPONGEBOB] = 0;
    day.lagoon = (LagoonTrip){LAGOON_ARRIVING,LAGOON_TRAVEL,SPONGEBOB,0};
    CHECK(!city_diners(NULL,&day,DEMAND_ALL,-1,0,NULL,0));
    day.lagoon.phase = LAGOON_STROLL;
    CHECK(city_diners(NULL,&day,DEMAND_ALL,-1,0,rows,2) == 1 && rows[0].resident == SPONGEBOB);
}

// Keep the test independent of town geometry. Give every house a real wish
// profile and a distinct 64-bit ID, with only two Story diners hungry.
static void populate(City *city, FirstDay *day, CityHome *homes, size_t count)
{
    day_init(day);
    for (int lot = 0; lot < LOT_COUNT; ++lot) day->lots[lot] = (Cell){lot,0};
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        day->wishes[who].wait = who != KRABS && who != DAVE;
        day->wishes[who].served = 1;
    }
    day->kitchen.xp = passport_xp(PASSPORT_LAST);
    CHECK(passport_claim(day,PASSPORT_LAST,NULL));
    *city = (City){.story=day,.attached=true,.home_count=count,.homes=homes};
    for (size_t i = 0; i < count; ++i) {
        CityId id = UINT64_C(0x100000000)+2*i;
        homes[i] = (CityHome){.id=id,.fish=id+1,.phase=HOUSE_STROLL,.favorite=BURGER};
    }
    city_wishes_init(city);
}

static void crowd(void)
{
    enum { COUNT = 131, HUNGRY = COUNT-6 };
    FirstDay day, other;
    City city;
    CityHome homes[COUNT], saved[COUNT];
    populate(&city,&day,homes,COUNT);
    homes[1].phase = HOUSE_INSIDE;
    homes[2].phase = HOUSE_ENTER;
    homes[3].construction = HOUSE_BUILD;
    homes[4].wish.wait = 1;
    homes[5].wish.eating = 1;
    homes[6].wish.offer = 0;
    homes[7].phase = HOUSE_RETURN;
    homes[7].wish.offer = UINT64_C(0x200000001);
    homes[7].wish.age = 90;
    day.kitchen.stock[BURGER] = 2;
    unsigned outside = (1u<<KRABS) | (1u<<DAVE);
    CHECK(day_request_accept(&day,outside,request_preview(&day,outside,NULL)));
    FirstDay before = day;
    memcpy(saved,homes,sizeof saved);
    CityDemand summary;
    const size_t named[] = {2,2,0,2,0}, civilians[] = {HUNGRY,0,HUNGRY,HUNGRY,0};
    for (int f = 0; f < DEMAND_FILTERS; ++f) {
        city_demand(&city,&day,f,&summary);
        DishDemand d = summary.dish[BURGER];
        CHECK(d.story == named[f] && d.civilians == civilians[f] && !d.assigned && !d.held);
        CHECK(d.wanted == d.story+d.civilians && d.stock == 2 && !d.reserved && d.spare == 2);
        CHECK(city_diners(&city,&day,f,BURGER,0,NULL,0) == d.wanted);
    }
    Diner rows[4] = {0};
    CHECK(city_diners(&city,&day,DEMAND_ALL,BURGER,1,rows,3) == HUNGRY+2);
    CHECK(rows[0].resident == DAVE && rows[0].ticks == -1); // Lunch holds the clock.
    CHECK(rows[1].resident == -1 && rows[1].address == 1 && rows[1].fish == homes[0].fish);
    CHECK(rows[2].address == 8 && rows[2].offer == homes[7].wish.offer && rows[2].ticks == WISH_TICKS-90);
    CHECK(!rows[3].address && !rows[3].fish);
    CHECK(city_diners(&city,&day,DEMAND_CIVILIANS,-1,HUNGRY-1,rows,4) == HUNGRY);
    CHECK(rows[0].address == COUNT && rows[0].fish == homes[COUNT-1].fish && rows[1].address == 1);
    CHECK(city_diners(&city,&day,DEMAND_ALL,-1,SIZE_MAX,rows,4) == HUNGRY+2);
    CHECK(rows[0].address == COUNT && !city_diners(&city,&day,DEMAND_ALL,FOOD_COUNT,0,rows,4));

    City second;
    CityHome neighbor;
    populate(&second,&other,&neighbor,1);
    neighbor.wish.food = APPLE_JUICE;
    other.wishes[KRABS].wait = other.wishes[DAVE].wait = 1;
    city_demand(&second,&other,DEMAND_ALL,&summary);
    CHECK(!summary.dish[BURGER].wanted && !summary.dish[BURGER].stock);
    CHECK(summary.dish[APPLE_JUICE].wanted == 1 && neighbor.fish == homes[0].fish);
    city_demand(&city,&day,DEMAND_ALL,&summary);
    CHECK(summary.dish[BURGER].wanted == HUNGRY+2 && !summary.dish[APPLE_JUICE].wanted);
    CHECK(!memcmp(&before,&day,sizeof day) && !memcmp(saved,homes,sizeof saved));
}

static void wallet(void)
{
    FirstDay day;
    City city;
    CityHome home;
    populate(&city,&day,&home,1);
    day.kitchen.stock[BURGER] = 1;
    day.kitchen.xp = INT_MAX-10;
    day.wishes[DAVE].wait = 1;
    unsigned accepted = 0;
    for (unsigned seed = 1; seed <= 128; ++seed) {
        day.random = seed;
        home.wish.random = seed+1;
        FirstDay test = day;
        bool named = day_deliver(&test,KRABS,1,NULL);
        test = day;
        CityHome fish = home;
        City trial = {.story=&test,.attached=true,.home_count=1,.homes=&fish};
        bool civilian = city_deliver(&trial,fish.fish,fish.wish.offer,BURGER,NULL);
        Diner rows[2];
        size_t ready = city_diners(&city,&day,DEMAND_READY,BURGER,0,rows,2);
        CHECK(ready == (size_t)named+civilian);
        if (named) CHECK(rows[0].resident == KRABS);
        if (civilian) CHECK(rows[ready-1].fish == home.fish);
        CHECK(day.random == seed && home.wish.random == seed+1);
        accepted += named;
    }
    CHECK(accepted && accepted < 128);
}

static DishDemand bread_demand(const City *city, DemandFilter filter)
{
    CityDemand summary;
    city_demand(city,city->story,filter,&summary);
    DishDemand d = summary.dish[BANANA_BREAD];
    CHECK(d.stock == city->story->kitchen.stock[BANANA_BREAD]);
    CHECK(d.spare == counter_available(city,BANANA_BREAD));
    CHECK(city_diners(city,city->story,filter,BANANA_BREAD,0,NULL,0) == d.wanted+d.assigned);
    return d;
}

static void queued_special(void)
{
    FirstDay day;
    City city;
    CityHome home;
    populate(&city,&day,&home,1);
    CityBranch grill = {.id=CITY_DYNAMIC,.station=GRILL,.number=2,.slots=2,.jobs={{-1,0},{-1,0}}};
    city.branches = &grill;
    city.branch_count = 1;
    day.learned[0] = recipes[CROUTONS].did;
    day.learned[1] = recipes[SEA_SIR_SALAD].did;
    day.croutons_made = 1;
    day.kitchen.stock[BANANA_BREAD] = day.kitchen.stock[SEA_SIR_SALAD] = 1;
    day.wishes[SPONGEBOB].food = home.wish.food = BANANA_BREAD;
    CHECK(outfit_earn(&day,OUTFIT_ABRASIVE) && outfit_wear(&day,SPONGEBOB,OUTFIT_ABRASIVE));
    CHECK(day_special_wish(&day,SPONGEBOB) && day.wishes[SPONGEBOB].wait);
    CHECK(civilian_reserved(&day,BANANA_BREAD) && civilian_reserved(&day,SEA_SIR_SALAD));
    CHECK(!counter_available(&city,BANANA_BREAD) && !counter_available(&city,SEA_SIR_SALAD));
    CHECK(!city_deliver(&city,home.fish,home.wish.offer,BANANA_BREAD,NULL));
    CHECK(day.usual_wish[SPONGEBOB] == BANANA_BREAD+1);
    for (int stock = 1; stock <= 2; ++stock) {
        day.kitchen.stock[BANANA_BREAD] = stock;
        FirstDay before = day;
        for (int f = 0; f < DEMAND_FILTERS; ++f) {
            DishDemand d = bread_demand(&city,f);
            bool shown = f == DEMAND_ALL || f == DEMAND_CIVILIANS || (f == DEMAND_READY && stock == 2);
            CHECK(!d.story && d.civilians == shown && d.wanted == shown && !d.assigned && !d.held);
            CHECK(d.stock == stock && d.reserved == 1 && d.spare == stock-1);
            CHECK(d.missing == (shown && stock == 1) && d.make == d.missing);
            CHECK(d.shortage == 4*d.make && d.ingredient == (d.make ? BANANA : -1));
        }
        CHECK(!memcmp(&before,&day,sizeof day));
    }

    // Dave's visible loaf counts once, alongside the deferred one and the civilian's.
    day.wishes[DAVE].food = BANANA_BREAD;
    DishDemand d = bread_demand(&city,DEMAND_ALL);
    CHECK(d.wanted == 2 && d.story == 1 && d.reserved == 2 && !d.spare && d.make == 1);
    CHECK(bread_demand(&city,DEMAND_CIVILIANS).make == 1);
    CHECK(!bread_demand(&city,DEMAND_STORY).make && !bread_demand(&city,DEMAND_READY).make);
    day.wishes[DAVE].food = BURGER;

    // A sale leaves both orders to cover. One finished batch still falls short.
    day.kitchen.stock[BANANA_BREAD] = 0;
    int oven = job_slot(OVEN,0);
    day.kitchen.jobs[oven] = (Job){BANANA_BREAD,0};
    d = bread_demand(&city,DEMAND_ALL);
    CHECK(d.missing == 2 && d.ready == 1 && d.make == 1 && d.shortage == 4);
    day.kitchen.stock[BANANA_BREAD] = 1;
    day.kitchen.jobs[oven].ticks = 1;
    d = bread_demand(&city,DEMAND_CIVILIANS);
    CHECK(d.missing == 1 && d.cooking == 1 && !d.make && !d.shortage);
    day.kitchen.jobs[oven] = (Job){-1,0};
    city.counters[COUNTER_BAKERY-1][0] = (CounterPortion){BANANA_BREAD,home.fish,home.wish.offer};
    d = bread_demand(&city,DEMAND_ASSIGNED);
    CHECK(d.held == 1 && d.assigned == 1 && !d.wanted && !d.spare && !d.make && !d.missing);
    CHECK(!bread_demand(&city,DEMAND_ALL).make && !bread_demand(&city,DEMAND_READY).civilians);
    city.counters[COUNTER_BAKERY-1][0] = (CounterPortion){0};
    ++day.kitchen.stock[BANANA_BREAD];
    CHECK(counter_available(&city,BANANA_BREAD) == 1);
    CHECK(city_deliver(&city,home.fish,home.wish.offer,BANANA_BREAD,NULL));
    CHECK(day.kitchen.stock[BANANA_BREAD] == 1 && civilian_reserved(&day,BANANA_BREAD));
    day.wishes[SPONGEBOB].wait = 0;
    CHECK(day_deliver(&day,SPONGEBOB,1,NULL));
    CHECK(!day.kitchen.stock[SEA_SIR_SALAD] && !day.usual_wish[SPONGEBOB]);
    CHECK(counter_available(&city,BANANA_BREAD) == (day.wishes[SPONGEBOB].food != BANANA_BREAD));
}

static void assigned(void)
{
    FirstDay day;
    City city;
    CityHome homes[4];
    populate(&city,&day,homes,4);
    CityBranch grill = {.id=CITY_DYNAMIC,.station=GRILL,.number=2,.slots=2,.jobs={{-1,0},{-1,0}}};
    city.branches = &grill;
    city.branch_count = 1;
    CHECK(counter_open(&city));
    homes[3].wish.age = WISH_TICKS-1;
    homes[3].wish.offer = UINT64_C(0x100000005);
    city.counters[0][0] = (CounterPortion){BURGER,homes[1].fish,homes[1].wish.offer};
    city.counters[0][1] = (CounterPortion){.food=BURGER}; // Still waiting for a diner.
    city.counters[1][0] = (CounterPortion){BURGER,homes[3].fish,homes[3].wish.offer};
    city.counters[1][1] = (CounterPortion){.food=SALAD};
    day.kitchen.stock[BURGER] = 1;
    day.kitchen.jobs[job_slot(GRILL,0)] = (Job){BURGER,0};
    day.kitchen.jobs[job_slot(GRILL,1)] = (Job){BURGER,5};

    CityDemand summary;
    const size_t named[] = {2,2,0,2,0}, civilians[] = {4,0,4,4,2}, claims[] = {2,0,2,2,2};
    for (int f = 0; f < DEMAND_FILTERS; ++f) {
        city_demand(&city,&day,f,&summary);
        DishDemand d = summary.dish[BURGER];
        CHECK(d.story == named[f] && d.civilians == civilians[f] && d.assigned == claims[f]);
        CHECK(d.stock == 1 && d.held == 3 && summary.dish[SALAD].held == 1);
        CHECK(d.wanted == d.story+d.civilians-d.assigned);
        ShopDemand grill_total = shop_demand(&summary,SALAD);
        CHECK(grill_total.waiting == d.wanted && grill_total.assigned == d.assigned);
        CHECK(city_diners(&city,&day,f,BURGER,0,NULL,0) == d.wanted+d.assigned);
        if (f == DEMAND_ALL) CHECK(d.wanted == 4 && d.missing == 3 && d.make == 1);
        if (f == DEMAND_ASSIGNED) CHECK(!d.wanted && !d.missing && !d.make && !d.shortage);
    }

    day.kitchen.stock[BURGER] = 0;
    CHECK(!city_diners(&city,&day,DEMAND_READY,-1,0,NULL,0));
    Diner rows[2];
    CHECK(city_diners(&city,&day,DEMAND_ASSIGNED,-1,0,rows,2) == 2);
    CHECK(rows[0].address == 2 && rows[0].counter == COUNTER_GRILL && rows[0].ticks == WISH_TICKS);
    CHECK(rows[1].address == 4 && rows[1].counter == COUNTER_GRILL_2 && rows[1].ticks == 1);
    CHECK(rows[1].fish == homes[3].fish && rows[1].offer == homes[3].wish.offer);
    ++homes[3].wish.offer; // A replacement wish never inherits the previous assignment.
    city_demand(&city,&day,DEMAND_ALL,&summary);
    CHECK(summary.dish[BURGER].held == 3 && summary.dish[BURGER].assigned == 1);
    CHECK(city_diners(&city,&day,DEMAND_ASSIGNED,-1,0,rows,2) == 1 && rows[0].counter == COUNTER_GRILL);
    homes[0].wish.food = homes[0].wish.fallback = SALAD;
    homes[0].wish.excluded = TOAST;
    homes[2].wish.food = homes[2].wish.fallback = TOAST;
    homes[2].wish.excluded = SALAD;
    CHECK(city_wish_valid(&day,homes) && city_wish_valid(&day,homes+2));
    city_demand(&city,&day,DEMAND_ALL,&summary);
    CHECK(summary.dish[BURGER].wanted == 3 && summary.dish[SALAD].wanted == 1);
    ShopDemand all = shop_demand(&summary,BURGER);
    CHECK(all.waiting == 4 && all.assigned == 1 && shop_demand(&summary,BUN).waiting == 1);
    CHECK(!shop_demand(&summary,-1).waiting && !shop_demand(NULL,BURGER).assigned);
    summary.dish[LEMON].wanted = 3;
    summary.dish[FOOD_LIME].wanted = 4;
    summary.dish[APPLE].wanted = 5;
    CHECK(shop_demand(&summary,LEMON).waiting == 3 && shop_demand(&summary,APPLE).waiting == 5);
}

static void shop_pickups(void)
{
    static const struct { int counter, food; const char *name; } pickups[] = {
        {COUNTER_SHAKE_2,KELP_SHAKE,"KelpShake 2"}, {COUNTER_JUICE,APPLE_JUICE,"Juice Bar 1"},
        {COUNTER_BAKERY,TOAST,"Bakery 1"}, {COUNTER_ICE,SEA_SALT,"Ice Cream Shop 1"},
        {COUNTER_SHAKE,KELP_SHAKE,"KelpShake 1"}
    };
    enum { COUNT = sizeof pickups/sizeof *pickups };
    FirstDay day;
    City city;
    CityHome homes[COUNT];
    populate(&city,&day,homes,COUNT);
    CityBranch shake = {.id=CITY_DYNAMIC,.station=SHAKE_BAR,.number=2,.slots=2,.jobs={{-1,0},{-1,0}}};
    city.branches = &shake;
    city.branch_count = 1;
    CHECK(counter_open(&city) && !counter_food(&day,KELP_SHAKE));
    CHECK(!strcmp(counter_title(&city,COUNTER_BAKERY),"Bakery"));
    CHECK(!strcmp(counter_title(&city,COUNTER_JUICE),"Juice Bar"));
    CHECK(!strcmp(counter_title(&city,COUNTER_ICE),"Ice Cream Shop"));
    CHECK(!strcmp(counter_title(&city,COUNTER_SHAKE),"KelpShake 1"));
    CHECK(!strcmp(counter_title(&city,COUNTER_SHAKE_2),"KelpShake 2"));
    day.kelp_furry = 1;
    for (int i = 0; i < COUNT; ++i) {
        int counter = pickups[i].counter, food = pickups[i].food;
        CityHome *h = homes+i;
        h->wish.food = food;
        h->wish.excluded = SALAD;
        h->wish.fallback = TOAST;
        CHECK(counter_accepts(&day,counter,food) && city_wish_valid(&day,h));
        city.counters[counter-1][0] = (CounterPortion){food,h->fish,h->wish.offer};
    }
    city.counters[COUNTER_SHAKE-1][1] = (CounterPortion){.food=KELP_SHAKE};
    CityDemand summary;
    city_demand(&city,&day,DEMAND_ASSIGNED,&summary);
    Diner rows[COUNT];
    CHECK(city_diners(&city,&day,DEMAND_ASSIGNED,-1,0,rows,COUNT) == COUNT);
    for (int i = 0; i < COUNT; ++i) {
        Diner r = rows[i];
        CHECK(r.fish == homes[i].fish && r.counter == pickups[i].counter && r.food == pickups[i].food);
        CHECK(counter_station(r.counter) == recipes[r.food].station);
        CHECK(!strcmp(counter_name(r.counter),pickups[i].name));
        DishDemand d = summary.dish[r.food];
        CHECK(d.assigned == (r.food == KELP_SHAKE ? 2u : 1u) && d.held == (r.food == KELP_SHAKE ? 3 : 1));
        CHECK(!d.wanted && !d.missing && !d.make);
    }
    counter_release(&city,homes[0].fish);
    city_demand(&city,&day,DEMAND_CIVILIANS,&summary);
    DishDemand d = summary.dish[KELP_SHAKE];
    CHECK(d.assigned == 1 && d.held == 3 && d.wanted == 1 && d.make == 1);
    CHECK(city_diners(&city,&day,DEMAND_ASSIGNED,KELP_SHAKE,0,rows,COUNT) == 1);
    CHECK(rows[0].counter == COUNTER_SHAKE && rows[0].fish == homes[COUNT-1].fish);
}

static void numbered_shops(void)
{
    static const struct { int counter, food; const char *name; } shops[] = {
        {COUNTER_SHAKE_3,KELP_SHAKE,"KelpShake 3"}, {COUNTER_ICE_3,SEA_SALT,"Ice Cream Shop 3"},
        {COUNTER_BAKERY_3,TOAST,"Bakery 3"}, {COUNTER_JUICE_3,APPLE_JUICE,"Juice Bar 3"},
        {COUNTER_GRILL_3,BURGER,"Krusty Krab 3"}
    };
    enum { COUNT = sizeof shops/sizeof *shops };
    CHECK(COUNTER_GRILL_3 == 11 && COUNTER_SHAKE_3 == 12 && COUNTER_BAKERY_3 == 13 &&
          COUNTER_JUICE_3 == 14 && COUNTER_ICE_3 == 15);
    CHECK(!counter_index(FRUIT,3) && !counter_index(FLORIST,3) && !counter_index(PERFUMERY,3));
    CHECK(!counter_index(GRILL,BRANCH_LIMIT+1) && !counter_location(NULL,COUNTER_GRILL_3));
    FirstDay day;
    City city;
    CityHome homes[COUNT];
    CityBranch branches[(BRANCH_LIMIT-1)*COUNT] = {0};
    populate(&city,&day,homes,COUNT);
    city.branches = branches;
    for (int i = 0; i < COUNT; ++i) {
        int food = shops[i].food, index = shops[i].counter;
        Station s = recipes[food].station;
        CHECK(counter_index(s,3) == index && counter_station(index) == s && counter_number(index) == 3);
        CHECK(!strcmp(counter_name(index),shops[i].name));
        for (int n = 2; n <= 3; ++n) {
            CityBranch *b = &branches[2*i+n-2];
            *b = (CityBranch){.id=CITY_DYNAMIC+2*i+n,.station=s,.number=n,.slots=branch_slots(s)};
            for (int j = 0; j < BRANCH_JOB_COUNT; ++j) b->jobs[j].food = -1;
            b->jobs[0] = (Job){food,n == 2 ? 10 : 0};
        }
        day.kitchen.jobs[job_slot(s,0)] = (Job){food,0};
    }

    // KelpShake 3 alone unlocks counters, but Dave must taste the shakes first.
    city.branch_count = 2;
    branches[0].construction = 1;
    branches[0].jobs[0] = (Job){-1,0};
    CHECK(counter_open(&city) && !counter_location(&city,COUNTER_SHAKE_3));
    CHECK(!counter_accepts(&day,COUNTER_SHAKE_3,KELP_SHAKE));
    day.kelp_furry = 1;
    CHECK(!counter_location(&city,COUNTER_SHAKE_2) && !counter_location(&city,COUNTER_ICE_3));
    CHECK(counter_location(&city,COUNTER_SHAKE_3) == branches[1].id);
    city.branch_count = 2*COUNT;
    for (int i = 0; i < COUNT; ++i) {
        int food = shops[i].food, index = shops[i].counter;
        CHECK(counter_location(&city,index) == branches[2*i+1].id);
        day.kitchen.stock[food] = city_stock_limit(&city,&day,food);
        CHECK(!counter_accepts(&day,index,shops[(i+1)%COUNT].food));
        CHECK(counter_change(&city,index,food,4) && !counter_change(&city,index,food,1));
        CHECK(!city_batch_fits(&city,&day,food));
        homes[i].wish.food = food;
        homes[i].wish.fallback = TOAST;
        homes[i].wish.excluded = SALAD;
        city.counters[index-1][3] = (CounterPortion){food,homes[i].fish,homes[i].wish.offer};
    }
    CHECK(counters_valid(&city) && counter_held(&city,-1) == 4*COUNT);
    CityDemand summary;
    Diner rows[COUNT];
    city_demand(&city,&day,DEMAND_ASSIGNED,&summary);
    CHECK(city_diners(&city,&day,DEMAND_ASSIGNED,-1,0,rows,COUNT) == COUNT);
    for (int i = 0; i < COUNT; ++i) {
        int food = shops[i].food;
        Station s = recipes[food].station;
        DishDemand d = summary.dish[food];
        CHECK(rows[i].counter == shops[i].counter && rows[i].fish == homes[i].fish);
        CHECK(d.held == 4 && d.assigned == 1 && !d.wanted && d.stock == day.kitchen.stock[food]);
        CHECK(d.slots == day_slots(&day,s)+(s == SHAKE_BAR ? 1 : 2)*branch_slots(s));
        CHECK(d.ready == 2 && d.cooking == (s != SHAKE_BAR) && d.active == d.ready+d.cooking);
    }
    branches[1].slots = BRANCH_JOB_COUNT+1;
    city_demand(&city,&day,DEMAND_ALL,&summary);
    CHECK(summary.dish[KELP_SHAKE].slots == day_slots(&day,SHAKE_BAR) && summary.dish[KELP_SHAKE].ready == 1);
    branches[1].slots = branch_slots(SHAKE_BAR);
    branches[1].construction = 1;
    CHECK(!counters_valid(&city) && !counter_change(&city,COUNTER_SHAKE_3,KELP_SHAKE,-1));
    CHECK(!counter_serve(&city,&city.counters[COUNTER_SHAKE_3-1][3],NULL));
    CHECK(counter_held(&city,KELP_SHAKE) == 4 && !city_served(&city));

    // Keep the third location's claims while stocking the fourth, then send
    // the same diners to the fifth. Held portions are neither free nor ready.
    branches[1].construction = 0;
    for (int n = 4; n <= BRANCH_LIMIT; ++n) {
        for (int j = 0; j < COUNT; ++j) {
            int i = n%2 ? j : COUNT-1-j, food = shops[i].food;
            Station s = recipes[food].station;
            CityBranch *b = &branches[city.branch_count++];
            *b = (CityBranch){.id=CITY_DYNAMIC+city.branch_count+1,.station=s,.number=n,.slots=branch_slots(s)};
            for (int k = 0; k < BRANCH_JOB_COUNT; ++k) b->jobs[k].food = -1;
            b->jobs[0] = (Job){food,5};
            int index = counter_index(s,n);
            CHECK(index == shops[i].counter+COUNT*(n-3) && counter_location(&city,index) == b->id);
            char title[48];
            snprintf(title,sizeof title,"%s %d",chain_name(s),n);
            CHECK(!strcmp(counter_title(&city,index),title));
            CHECK(counter_change(&city,index,food,4) && counter_held(&city,food) == 8);
            if (n > 4) {
                counter_release(&city,homes[i].fish);
                city.counters[index-1][3] = (CounterPortion){food,homes[i].fish,homes[i].wish.offer};
            }
        }
        CHECK(counters_valid(&city));
        city_demand(&city,&day,DEMAND_ASSIGNED,&summary);
        CHECK(city_diners(&city,&day,DEMAND_ASSIGNED,-1,0,rows,COUNT) == COUNT);
        for (int i = 0; i < COUNT; ++i) {
            int food = shops[i].food;
            Station s = recipes[food].station;
            int index = counter_index(s,n), assigned = n == 4 ? shops[i].counter : index;
            DishDemand d = summary.dish[food];
            CHECK(rows[i].counter == assigned && rows[i].fish == homes[i].fish);
            CHECK(d.held == 8 && d.assigned == 1 && !d.wanted && d.stock == day.kitchen.stock[food]);
            CHECK(d.slots == day_slots(&day,s)+(n-1-(s == SHAKE_BAR))*branch_slots(s));
            CHECK(d.ready == 2 && d.cooking == n-3+(s != SHAKE_BAR) && d.active == d.ready+d.cooking);
            CHECK(counter_change(&city,index,food,-4) && counter_held(&city,food) == 4);
            CHECK(counter_assigned(&city,homes[i].fish) == (n == 4 ? shops[i].counter : 0));
        }
    }
}

static void reserved(void)
{
    FirstDay day;
    City city;
    CityHome home;
    populate(&city,&day,&home,1);
    home.wish.food = APPLE_JUICE;
    day.wishes[JUDY] = (Wish){APPLE_JUICE,1,1};
    day.kitchen.stock[APPLE_JUICE] = 1;
    Diner rows[2];
    CHECK(city_diners(&city,&day,DEMAND_ALL,APPLE_JUICE,0,rows,2) == 1);
    CHECK(!city_diners(&city,&day,DEMAND_READY,APPLE_JUICE,0,rows,2)); // Queued Story wish.
    day.wishes[JUDY].wait = 0;
    CHECK(city_diners(&city,&day,DEMAND_READY,APPLE_JUICE,0,rows,2) == 1 && rows[0].resident == JUDY);
    CityDemand summary;
    city_demand(&city,&day,DEMAND_READY,&summary);
    CHECK(summary.dish[APPLE_JUICE].story == 1 && !summary.dish[APPLE_JUICE].civilians);
    city_demand(&city,&day,DEMAND_ALL,&summary);
    CHECK(summary.dish[APPLE_JUICE].wanted == 2 && summary.dish[APPLE_JUICE].make == 1);
    city_demand(&city,&day,DEMAND_CIVILIANS,&summary);
    CHECK(summary.dish[APPLE_JUICE].wanted == 1 && summary.dish[APPLE_JUICE].make == 1);
    ++day.kitchen.stock[APPLE_JUICE];
    CHECK(city_diners(&city,&day,DEMAND_READY,APPLE_JUICE,0,rows,2) == 2);
    CHECK(city_deliver(&city,rows[1].fish,rows[1].offer,rows[1].food,NULL));
    CHECK(!city_diners(&city,&day,DEMAND_CIVILIANS,-1,0,NULL,0));
    CHECK(city_wishes_step(&city,home.wish.wait+WISH_TICKS-1,false));
    CHECK(city_diners(&city,&day,DEMAND_CIVILIANS,-1,0,rows,1) == 1 && rows[0].ticks == 1);
    CHECK(city_wishes_step(&city,1,true));
    CHECK(!city_diners(&city,&day,DEMAND_CIVILIANS,rows[0].food,0,NULL,0));
    CHECK(city_diners(&city,&day,DEMAND_CIVILIANS,-1,0,rows+1,1) == 1);
    CHECK(rows[1].fish == rows[0].fish && rows[1].offer == rows[0].offer+1 && rows[1].ticks == WISH_TICKS);
}

static void production(void)
{
    City city;
    FirstDay day;
    CityHome homes[3];
    populate(&city,&day,homes,3);
    day.learned[0] = recipes[CROUTONS].did;
    day.learned[1] = recipes[SEA_SIR_SALAD].did;
    day.croutons_made = 1;
    day.wishes[KRABS].food = day.wishes[DAVE].food = SEA_SIR_SALAD;
    for (int i = 0; i < 3; ++i) homes[i].wish.food = SEA_SIR_SALAD;
    Kitchen *k = &day.kitchen;
    k->stock[SEA_SIR_SALAD] = 1;
    k->stock[LETTUCE] = 11;
    k->stock[CROUTONS] = 4;
    k->jobs[job_slot(GRILL,0)] = (Job){SEA_SIR_SALAD,0};
    k->jobs[job_slot(GRILL,1)] = (Job){PATTY,80};
    k->jobs[job_slot(GRILL,day_slots(&day,GRILL)-1)] = (Job){SEA_SIR_SALAD,5};
    k->jobs[job_slot(OVEN,0)] = (Job){CROUTONS,0};
    k->jobs[job_slot(OVEN,1)] = (Job){CROUTONS,50};
    CityDemand summary;
    city_demand(&city,&day,DEMAND_ALL,&summary);
    DishDemand d = summary.dish[SEA_SIR_SALAD];
    CHECK(d.wanted == 5 && d.stock == 1 && d.ready == 1 && d.cooking == 1);
    CHECK(d.slots == day_slots(&day,GRILL) && d.active == 3 && d.missing == 4 && d.make == 2);
    CHECK(d.ingredient == CROUTONS && d.shortage == 20);
    CHECK(summary.dish[CROUTONS].ready == 8 && summary.dish[CROUTONS].cooking == 8);
    CHECK(day_collect(&day,job_slot(OVEN,0)));
    city_demand(&city,&day,DEMAND_ALL,&summary);
    CHECK(summary.dish[SEA_SIR_SALAD].ingredient == LETTUCE && summary.dish[SEA_SIR_SALAD].shortage == 13);
    CHECK(day_collect(&day,job_slot(GRILL,0)));
    city_demand(&city,&day,DEMAND_STORY,&summary);
    d = summary.dish[SEA_SIR_SALAD];
    CHECK(d.wanted == 2 && d.stock == 2 && !d.ready && d.active == 2);
    CHECK(!d.missing && !d.make && d.ingredient == -1 && !d.shortage);
}

int main(void)
{
    totals();
    story();
    crowd();
    queued_special();
    assigned();
    shop_pickups();
    numbered_shops();
    reserved();
    wallet();
    production();
    return 0;
}
