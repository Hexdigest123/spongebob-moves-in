/* HEX-584: independent meals and shared stock in a Full house town. */
#include "core/city_internal.h"
#include "core/level.h"
#include "core/quests.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay base, day;
static Town town;

static void place(int kind)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object o = {kind,x,y};
            if (day_check(&base,&town,o,-1) != PLACE_OK) continue;
            CHECK(day_build(&base,&town,o));
            return;
        }
    CHECK(false);
}

static void full_town(void)
{
    day_init(&base);
    base.sectors = 0xffff;
    base.kitchen.xp = passport_xp(PASSPORT_LAST);
    base.kitchen.coins = 2000000;
    CHECK(day_town(&base,&town) && day_build(&base,&town,(Object){PINEAPPLE,11,22}));
    base.harvests = 63;
    base.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&base,&town,(Object){DAVE_HOME,20,21}) && day_deliver(&base,DAVE,0,NULL));
    CHECK(day_build(&base,&town,(Object){BAKERY,20,9}) && day_clear(&base,(Cell){26,9},0));
    const Object sites[] = {
        {JAIL,9,9}, {MOAI,10,1}, {ROCK_HOME,15,1}, {NET_STORE,12,5}, {GOO_SIGN,16,4},
        {CINEMA,23,17}, {JUDY_HOME,0,0}, {HARRY_HOME,2,0}, {TREEDOME,18,0},
        {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9},
        {PUFF_HOME,0,16}, {MUSEUM,0,20}, {CHUM_BUCKET,0,29}
    };
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(&base,&town,sites[i]));
    base.larry_met = 1;
    CHECK(day_build(&base,&town,(Object){GYM,0,25}));
    CHECK(day_welcome_gene(&base) && day_welcome_neptune(&base) && day_population(&base) == FULL_TOWN);
    CHECK(passport_claim(&base,PASSPORT_LAST,NULL));
    base.kelp_harvests = 100;
    const int extra[] = {MARKET,JUICE_BAR,CHUMINATOR,KELPSHAKE,ICE_CREAM,ORANGE_TREE,LEMON_TREE,LIME_TREE};
    for (size_t i = 0; i < sizeof extra/sizeof *extra; ++i) place(extra[i]);
    memset(base.kitchen.stock,0,sizeof base.kitchen.stock);
    CHECK(day_valid(&base) && day_housing_status(&base) == HOUSING_READY);
}

// Each 9x9 extension fits nine real addresses, each with a clear doorstep.
static City *sites(int count)
{
    City *city = city_import(&base,15);
    CHECK(city && city_attach(city,&day));
    size_t finished = 0;
    for (int x = -1; count > 0; --x) {
        CityQuote q;
        CHECK(city_quote(city,(Cell){x,1},&q) && city_purchase(city,q));
        for (int j = 0; j < CITY_CELLS; ++j) {
            Cell c = {x*DAY_EDGE+j%DAY_EDGE,DAY_EDGE+j/DAY_EDGE};
            if (city_obstacle(city,c)) {
                CHECK(city_clear(city,c,0));
                day.outer_cleared = true;
            }
        }
        for (int j = 0; j < 9 && count; ++j, --count) {
            if (!city_work_slots(city,&day)) {
                city_houses_away(city,HOUSE_BUILD,false);
                finished = city_home_count(city);
                // Keep early residents out of rent visits while building the 100-house town.
                for (size_t i = 0; i < finished; ++i) city->homes[i].rent = HOUSE_RENT;
            }
            Cell at = {x*DAY_EDGE+3*(j%3),DAY_EDGE+3*(j/3)};
            CHECK(city_house_buy(city,&town,at,0));
        }
    }
    CHECK(city_houses_valid(city,&town) && city_occupied_homes(city) == finished);
    return city;
}

static City *opened(int count)
{
    City *city = sites(count);
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    city_houses_step(city,HOUSE_DOOR,false);
    CHECK(city_occupied_homes(city) == (size_t)count && city_houses_valid(city,&town));
    for (int i = 0; i < count; ++i) {
        const CityHome *h = city_home(city,i);
        CHECK(civilian_hungry(h) && city_wish_valid(&day,h));
        CHECK(h->wish.offer && h->wish.random && h->wish.food == h->favorite && h->wish.previous == -1);
        CHECK(((1u<<h->favorite) | (1u<<h->wish.fallback) | (1u<<h->wish.excluded)) ==
              ((1u<<BURGER) | (1u<<SALAD) | (1u<<TOAST)));
    }
    return city;
}

static void clocks(void)
{
    City *city = sites(1);
    CityHome *h = city->homes;
    CivilianWish *w = &h->wish;
    city_wishes_init(city);
    CHECK(!w->offer && city_wish_valid(&day,h) && !civilian_hungry(h));
    CHECK(city_houses_step(city,HOUSE_BUILD/20,true) && h->phase == HOUSE_EXIT);
    CHECK(!w->offer && city_wish_valid(&day,h)); // An opened BBC4 home.
    CHECK(city_wishes_step(city,1,true) && w->offer && !w->age && !civilian_hungry(h));
    city_houses_step(city,HOUSE_DOOR,false);
    CHECK(civilian_hungry(h));
    FirstDay before = day;
    CivilianWish start = *w;
    CHECK(!city_wishes_step(city,0,false) && !city_wishes_step(city,-1,true));
    CHECK(!city_wishes_step(city,WISH_TICKS-1,true) && w->age == WISH_TICKS-1);
    city_houses_away(city,INT64_MAX,true);
    city_wishes_init(city);
    CHECK(h->phase == HOUSE_RETURN && civilian_hungry(h) && w->age == WISH_TICKS-1);
    CHECK(city_wishes_step(city,1,false) && !w->age && w->offer == start.offer+1);
    CHECK(w->food == start.fallback && w->previous == -1 && !w->served && !city_served(city));
    CHECK(!city_wishes_step(city,27,true) && w->age == 27);
    city_houses_step(city,1,false);
    CHECK(h->phase == HOUSE_ENTER);
    CHECK(!city_wishes_step(city,WISH_TICKS,false) && !civilian_hungry(h));
    city_houses_step(city,HOUSE_DOOR,false);
    CHECK(h->phase == HOUSE_INSIDE && !city_wishes_step(city,WISH_TICKS,true));
    city_houses_step(city,HOUSE_VISIT,false);
    CHECK(h->phase == HOUSE_EXIT && !city_wishes_step(city,WISH_TICKS,false));
    CHECK(w->age == 27 && w->offer == start.offer+1);
    city_houses_step(city,HOUSE_DOOR,false);
    CHECK(city_wishes_step(city,3*WISH_TICKS+4,true) && w->age == 31);
    CHECK(w->offer == start.offer+4 && w->food == start.food && w->random != start.random);
    CHECK(!memcmp(&before,&day,sizeof day));
    day.kitchen.stock[w->food] = 1;
    CHECK(!city_deliver(city,h->fish,start.offer,start.food,NULL)); // Same dish, obsolete ID.
    CHECK(day.kitchen.stock[w->food] == 1 && !city_served(city));
    city_free(city);
}

static void reject(City *city, CityId id, uint64_t offer, int food)
{
    FirstDay before = day;
    CityHome first = city->homes[0];
    Payout p = {-1,-1,-1};
    CHECK(!city_deliver(city,id,offer,food,&p));
    CHECK(p.coins == -1 && p.xp == -1 && p.jelly == -1);
    CHECK(!memcmp(&day,&before,sizeof day) && !memcmp(city->homes,&first,sizeof first));
}

static void validation(void)
{
    City *city = opened(1);
    CityHome h = city->homes[0];
    CivilianWish first = h.wish;
#define INVALID(field,value) do { \
    h.wish = first; h.wish.field = (value); CHECK(!city_wish_valid(&day,&h)); \
} while (0)
    INVALID(fallback,h.favorite);
    INVALID(excluded,first.fallback);
    INVALID(food,first.excluded);
    INVALID(food,KELP_SHAKE);
    INVALID(food,CHUM_BURGER);
    INVALID(food,SEA_SIR_SALAD); // Lesson still locked.
    INVALID(previous,BURGER);
    INVALID(served,1);
    INVALID(eating,1);
    INVALID(wait,1);
    first.served = 1;
    first.previous = first.fallback;
    first.wait = meal_fullness(first.previous)+3*SIM_HZ;
    h.wish = first;
    CHECK(city_wish_valid(&day,&h));
    INVALID(age,1);
    INVALID(wait,first.wait+1);
    INVALID(previous,first.excluded);
#undef INVALID
    city_free(city);
}

static void service(void)
{
    City *city = opened(2);
    CityHome *a = city->homes, *b = a+1;
    CivilianWish *w = &a->wish;
    CHECK(w->food == BURGER && b->wish.food == BURGER && w->random != b->wish.random);
    uint64_t serial = w->offer;
    reject(city,a->fish,serial,BURGER); // Sold out.
    day.kitchen.stock[BURGER] = 1;
    CHECK(!civilian_reserved(&day,BURGER)); // A matching Story wish never locks a common dish.
    CHECK(!civilian_reserved(NULL,BURGER) && !civilian_reserved(&day,-1) && !civilian_reserved(&day,FOOD_COUNT));
    reject(city,a->id,serial,BURGER);
    reject(city,UINT64_MAX,serial,BURGER);
    reject(city,a->fish,serial+1,BURGER);
    reject(city,a->fish,serial,SALAD);
    reject(city,a->fish,serial,-1);
    a->phase = HOUSE_INSIDE;
    reject(city,a->fish,serial,BURGER);
    a->phase = HOUSE_STROLL;
    int coins = day.kitchen.coins;
    day.kitchen.coins = INT_MAX;
    reject(city,a->fish,serial,BURGER);
    day.kitchen.coins = coins;

    CityHome other = *b;
    uint32_t walk = a->random;
    FirstDay before = day, named = day;
    named.random = w->random;
    Payout p, reference;
    CHECK(day_deliver(&named,KRABS,0,&reference));
    CHECK(city_deliver(city,a->fish,serial,BURGER,&p));
    CHECK(p.coins == meal_coins(BURGER) && p.xp == reference.xp && p.jelly == reference.jelly);
    before.kitchen.coins += p.coins;
    before.kitchen.xp += p.xp;
    before.jelly += p.jelly;
    --before.kitchen.stock[BURGER];
    CHECK(!memcmp(&day,&before,sizeof day) && !memcmp(b,&other,sizeof other) && a->random == walk);
    CHECK(w->previous == BURGER && w->offer == serial+1 && w->served == 1 && city_served(city) == 1);
    CHECK(!civilian_hungry(a) && civilian_hungry(b) && w->eating == CIVILIAN_MEAL_TICKS);
    CHECK(w->wait == named.wishes[KRABS].wait && city_wish_valid(&day,a));
    int wait = w->wait;
    day.kitchen.stock[BURGER] = 1;
    reject(city,a->fish,serial,BURGER);
    reject(city,a->fish,w->offer,w->food);
    city_houses_away(city,10,true);
    CHECK(w->wait == wait && w->eating == CIVILIAN_MEAL_TICKS);
    city_street_step(city,CIVILIAN_MEAL_TICKS-1,true);
    CHECK(w->eating == 1 && w->wait == wait-20*(CIVILIAN_MEAL_TICKS-1) && a->random == walk);
    city_wishes_step(city,1,false);
    CHECK(!w->eating && !w->age && !civilian_hungry(a));
    int ticks = (w->wait+19)/20;
    CHECK(city_wishes_step(city,ticks+4,true) && w->age == 4 && civilian_hungry(a));
    CHECK(city_wish_valid(&day,a) && day_valid(&day));
    a->wish.served = b->wish.served = INT_MAX;
    CHECK(city_served(city) == 2*(uint64_t)INT_MAX);
    city_free(city);
}

static void bonuses(void)
{
    City *city = opened(1);
    CityHome *h = city->homes;
    unsigned rewards = 0;
    bool repeated = false;
    for (int i = 0; i < 500; ++i) {
        int food = h->wish.food;
        uint64_t serial = h->wish.offer;
        day.kitchen.stock[food] = 1;
        FirstDay named = day;
        named.wishes[KRABS].food = food;
        named.random = h->wish.random;
        Payout p, reference;
        CHECK(day_deliver(&named,KRABS,0,&reference));
        CHECK(city_deliver(city,h->fish,serial,food,&p));
        CHECK(p.xp == reference.xp && p.jelly == reference.jelly && p.coins == reference.coins);
        CHECK(h->wish.wait == named.wishes[KRABS].wait && h->wish.offer == serial+1);
        rewards |= 1u<<(p.jelly ? p.jelly : p.xp);
        repeated |= h->wish.food == food;
        city_wishes_step(city,h->wish.wait,false);
    }
    CHECK(repeated && rewards == ((1u<<1) | (1u<<2) | (1u<<6) | (1u<<11) | (1u<<16)));
    CHECK(city_served(city) == 500 && day.random == base.random);
    city_free(city);
}

static int category(int food)
{
    if (food == BURGER || food == SALAD || food == TOAST) return 0;
    if (recipe_drink(food)) return 1;
    if (recipe_jelly(food)) return 2;
    return food == SEA_SIR_SALAD ? 3 : 4;
}

static void stock(void)
{
    day.learned[0] = recipes[CROUTONS].did;
    day.learned[1] = recipes[SEA_SIR_SALAD].did;
    day.croutons_made = day.jelly_toast_made = day.chum_made = 1;
    day.wishes[SPONGEBOB].served = 1;
    day.wishes[KRABS] = (Wish){JELLIED_TOAST,0,1};
    day.wishes[JUDY] = (Wish){APPLE_JUICE,0,1};
    day.wishes[HARRY] = (Wish){SEA_SIR_SALAD,SIM_HZ,1};
    day.wishes[SANDY] = (Wish){KELP_FRIES,SIM_HZ,1};
    day.wishes[DAVE].served = 2;
    day.shakes_made = 2;
    day.shakes_served = 1;
    day.shake_window[DAVE] = SHAKE_WINDOW;
    for (int food = 0; food < FOOD_COUNT; ++food)
        if (wish_food(food)) day.kitchen.stock[food] = 25;
    day.kitchen.stock[APPLE_JUICE] = day.kitchen.stock[JELLIED_TOAST] = 1;
    day.kitchen.stock[KELP_SHAKE] = 1;
    day.kitchen.stock[SEA_SIR_SALAD] = 3;
    day.kitchen.stock[KELP_FRIES] = 2;
    unsigned outside = (1u<<KRABS) | (1u<<JUDY);
    CHECK(day_request_accept(&day,outside,request_preview(&day,outside,NULL)));
    CHECK(day_valid(&day));
}

static void rolls(int count)
{
    City *city = opened(count);
    for (int turn = 0; turn < 10; ++turn) {
        CHECK(city_wishes_step(city,WISH_TICKS,true));
        for (int i = 0; i < count; ++i) {
            const CivilianWish *w = &city->homes[i].wish;
            CHECK(!category(w->food) && w->food != w->excluded && w->previous == -1);
        }
    }
    stock();
    FirstDay before = day;
    bool seen[FOOD_COUNT] = {0};
    int last[100], peak = 0;
    for (int turn = 0; turn < 300; ++turn) {
        for (int i = 0; i < count; ++i) last[i] = city->homes[i].wish.food;
        CHECK(city_wishes_step(city,WISH_TICKS,turn%2));
        int used[5] = {0}, portions[FOOD_COUNT] = {0};
        for (int i = 0; i < count; ++i) {
            const CityHome *h = city_home(city,i);
            int food = h->wish.food, kind = category(food);
            CHECK(city_wish_valid(&day,h) && food != last[i] && food != h->wish.excluded);
            CHECK(wish_food(food) && day_recipe(&day,food) && food != KELP_SHAKE && food != CHUM_BURGER);
            CHECK(!kind || (kind != category(last[i]) && ++used[kind] <= (count+4)/5));
            seen[food] = true;
            ++portions[food];
        }
        if (peak < used[1]) peak = used[1];
        CHECK(!portions[APPLE_JUICE] && !portions[JELLIED_TOAST]);
        CHECK(portions[SEA_SIR_SALAD] <= 2 && portions[KELP_FRIES] <= 1);
    }
    CHECK(peak == (count+4)/5 && seen[JELLY_PATTY] && seen[SEA_SIR_SALAD] && seen[KELP_FRIES]);
    CHECK(!memcmp(&day,&before,sizeof day) && !city_served(city));
    city_free(city);
}

static void queued(void)
{
    City *city = opened(5);
    CityHome *h = city->homes;
    day.kitchen.stock[APPLE_JUICE] = 2;
    for (int i = 0; i < 500 && h->wish.food != APPLE_JUICE; ++i) {
        int food = h->wish.food;
        day.kitchen.stock[food] = 1;
        CHECK(city_deliver(city,h->fish,h->wish.offer,food,NULL));
        if (h->wish.food != APPLE_JUICE) city_wishes_step(city,h->wish.wait,false);
    }
    CHECK(h->wish.food == APPLE_JUICE && h->wish.wait);
    // The other four offers all expire while the drinker's cloud is hidden.
    for (int i = 1; i < 5; ++i) city->homes[i].wish.age = WISH_TICKS-1;
    city_wishes_step(city,WISH_TICKS/2,false);
    CHECK(h->wish.wait);
    for (int i = 1; i < 5; ++i) CHECK(!category(city->homes[i].wish.food));
    day.kitchen.stock[APPLE_JUICE] = 0;
    CHECK(city_wish_valid(&day,h));
    city_wishes_step(city,h->wish.wait,false);
    CHECK(civilian_hungry(h) && city_wish_valid(&day,h));
    reject(city,h->fish,h->wish.offer,APPLE_JUICE);
    day.wishes[JUDY] = (Wish){APPLE_JUICE,SIM_HZ,1};
    CHECK(!civilian_reserved(&day,APPLE_JUICE)); // Sold out, not a held serving.
    day.kitchen.stock[APPLE_JUICE] = 1;
    CHECK(civilian_reserved(&day,APPLE_JUICE)); // Queued Story order.
    reject(city,h->fish,h->wish.offer,APPLE_JUICE);
    day.wishes[JUDY].wait = 0;
    CHECK(civilian_reserved(&day,APPLE_JUICE));
    reject(city,h->fish,h->wish.offer,APPLE_JUICE);
    day.kitchen.stock[APPLE_JUICE] = 2;
    CHECK(!civilian_reserved(&day,APPLE_JUICE));
    CHECK(city_deliver(city,h->fish,h->wish.offer,APPLE_JUICE,NULL));
    CHECK(civilian_reserved(&day,APPLE_JUICE));
    CHECK(h->wish.previous == APPLE_JUICE && !recipe_drink(h->wish.food) && day.kitchen.stock[APPLE_JUICE] == 1);
    CHECK(city_wish_valid(&day,h) && day_valid(&day));
    city_free(city);
}

int main(void)
{
    full_town();
    clocks();
    validation();
    service();
    bonuses();
    queued();
    rolls(1);
    rolls(5);
    rolls(6);
    rolls(15);
    rolls(100);
    return 0;
}
