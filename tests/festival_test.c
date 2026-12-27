/* HEX-588: a festival observes paid civilian wishes without changing service. */
#include "core/city_internal.h"
#include "core/level.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)
#define DISH(food) (UINT64_C(1) << (food))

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
    CHECK(day_welcome_gene(&base) && day_welcome_neptune(&base) && passport_claim(&base,PASSPORT_LAST,NULL));
    base.kelp_harvests = 100;
    place(MARKET);
    place(JUICE_BAR);
    place(CHUMINATOR);
    place(KELPSHAKE);
    place(ICE_CREAM);
    memset(base.kitchen.stock,0,sizeof base.kitchen.stock);
    CHECK(day_valid(&base) && day_housing_status(&base) == HOUSING_READY);
}

static void block(City *city, Cell parcel)
{
    CityQuote q;
    CHECK(city_quote(city,parcel,&q) && city_purchase(city,q));
    for (int j = 0; j < CITY_CELLS; ++j) {
        Cell c = {parcel.x*DAY_EDGE+j%DAY_EDGE,parcel.y*DAY_EDGE+j/DAY_EDGE};
        if (city_obstacle(city,c)) {
            CHECK(city_clear(city,c,0));
            city->story->outer_cleared = true;
        }
    }
}

static void house(City *city, int i)
{
    int x = -1-i/9;
    if (!(i%9)) block(city,(Cell){x,1});
    if (!city_work_slots(city,city->story)) city_houses_away(city,HOUSE_BUILD,false);
    Cell at = {x*DAY_EDGE+3*(i%3),DAY_EDGE+3*((i/3)%3)};
    CHECK(city_house_buy(city,&town,at,0) == (CityId)(CITY_DYNAMIC+2*i));
}

// Keep the fifteenth household under construction for the threshold check.
static City *sites(FirstDay *story, uint64_t seed)
{
    City *city = city_import(&base,seed);
    CHECK(city && city_attach(city,story) && festival_valid(city));
    for (int i = 0; i < 15; ++i) house(city,i);
    city_wishes_init(city);
    CHECK(city_occupied_homes(city) == 14);
    CityHome *h = city->homes;
    h->wish.served = 100;
    h->wish.offer = 101;
    h->wish.previous = h->favorite;
    CHECK(city_houses_valid(city,&town) && city_wish_valid(story,h));
    return city;
}

static void finish(City *city)
{
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    city_houses_step(city,HOUSE_DOOR,false);
    CHECK(city_occupied_homes(city) == city_home_count(city) && city_houses_valid(city,&town));
}

static City *opened(FirstDay *story)
{
    City *city = sites(story,15);
    finish(city);
    return city;
}

static void serve(City *city, int i)
{
    const CityHome *h = city_home(city,i);
    int food = h->wish.food;
    uint64_t offer = h->wish.offer;
    ++city->story->kitchen.stock[food];
    CHECK(city_deliver(city,h->fish,offer,food,NULL));
    CHECK(!city_deliver(city,h->fish,offer,food,NULL) && festival_valid(city));
}

static void start(City *city)
{
    Festival preview;
    CHECK(festival_preview(city,&preview) && festival_accept(city,&preview));
    CHECK(festival_valid(city) && festival_active(city) && !festival_accept(city,&preview));
    CHECK(!festival_preview(city,&preview) && !festival_claim(city));
}

static void preview_and_cancel(void)
{
    City *city = sites(&day,15);
    Festival preview;
    CHECK(!festival_preview(NULL,&preview) && !festival_active(NULL) && !festival_progress(NULL).complete);
    CHECK(!festival_preview(city,&preview) && !festival_cancel(city) && !festival_claim(city));
    --city->homes[0].wish.served;
    finish(city);
    CHECK(city_served(city) == 99 && !festival_preview(city,&preview));
    serve(city,0);
    CHECK(!counter_open(city) && city_served(city) == 100 && !festival_active(city));

    CHECK(festival_preview(city,&preview) && preview.dish_goal == 3 && preview.started == 100);
    CHECK(day_recipe(&day,CHUM_BURGER) && day_recipe(&day,KELP_SHAKE));
    for (int food = 0; food < FOOD_COUNT; ++food) {
        bool eligible = wish_food(food) && day_recipe(&day,food) && food != CHUM_BURGER && food != KELP_SHAKE &&
                        food != CHUM_SHAKE && food != CHUM_FRIES && food != BANANA_ICE;
        CHECK(!!(preview.eligible & DISH(food)) == eligible);
    }
    day.kitchen.stock[TOAST] = 2;
    CHECK(!festival_accept(city,&preview)); // The suggestion changed.
    CHECK(festival_preview(city,&preview) && preview.featured == TOAST);
    day.jelly_toast_made = 1;
    CHECK(!festival_accept(city,&preview)); // A new dish is eligible.
    CHECK(festival_preview(city,&preview) && (preview.eligible & DISH(JELLY_PATTY)));
    Festival changed = preview;
    changed.dish_goal = 2;
    CHECK(!festival_accept(city,&changed));
    serve(city,1); // Acceptance must use the total at release.
    FirstDay before = day;
    CityHome homes[15];
    memcpy(homes,city->homes,sizeof homes);
    CHECK(festival_accept(city,&preview) && city->festival.started == 101);
    CHECK(!memcmp(&before,&day,sizeof day) && !memcmp(homes,city->homes,sizeof homes));
    ++day.kitchen.stock[day.wishes[KRABS].food];
    CHECK(day_deliver(&day,KRABS,day.wishes[KRABS].served,NULL));
    CHECK(city_wishes_step(city,2*WISH_TICKS,true) && !city->festival.count);
    city_houses_away(city,HOUSE_RENT,false);
    CHECK(!city->festival.count && festival_valid(city));
    serve(city,2);
    before = day;
    CHECK(city->festival.count == 1 && festival_cancel(city) && !festival_active(city));
    CHECK(!memcmp(&before,&day,sizeof day) && city_served(city) == 102 && !city_pennant_count(city));
    CHECK(festival_valid(city) && !festival_cancel(city));
    start(city);
    CHECK(city->festival.started == 102 && !city->festival.count);
    city_free(city);
}

static void stock_counter(City *city)
{
    block(city,(Cell){-1,0});
    CityId shop = city_branch_buy(city,&town,GRILL,2,(Cell){-9,1},0);
    CHECK(shop && city_branches_step(city,SECOND_GRILL_BUILD,false) && city_branch_welcome(city,shop));
    city->story->kitchen.stock[BURGER] = city_stock_limit(city,city->story,BURGER);
    CHECK(counter_change(city,COUNTER_GRILL_2,BURGER,2));
    for (int i = 0; i < 2; ++i) {
        CityHome *h = city->homes+i;
        CHECK(h->wish.food == BURGER);
        h->wish.offer = UINT64_MAX;
        city->counters[COUNTER_GRILL_2-1][i] = (CounterPortion){BURGER,h->fish,h->wish.offer};
    }
    CHECK(counters_valid(city));
}

static void both_routes(void)
{
    FirstDay reference;
    City *city = opened(&day), *control = opened(&reference);
    stock_counter(city);
    stock_counter(control);
    start(city);
    CounterPortion *shelf = city->counters[COUNTER_GRILL_2-1];
    CityHome *h = city->homes;
    int coins = day.kitchen.coins;
    day.kitchen.coins = INT_MAX;
    CHECK(!counter_serve(city,shelf,NULL) && !city_deliver(city,h[1].fish,UINT64_MAX,BURGER,NULL));
    CHECK(!city->festival.count && shelf[0].fish && shelf[1].fish);
    day.kitchen.coins = coins;
    CHECK(!city_deliver(city,h[0].id,UINT64_MAX,BURGER,NULL));
    CHECK(!city_deliver(city,h[0].fish,1,BURGER,NULL));
    CHECK(!city_deliver(city,h[0].fish,UINT64_MAX,TOAST,NULL) && !city->festival.count);

    CHECK(counter_serve(city,shelf,NULL) && counter_serve(control,control->counters[COUNTER_GRILL_2-1],NULL));
    CHECK(!counter_serve(city,shelf,NULL) && !city_deliver(city,h[0].fish,UINT64_MAX,BURGER,NULL));
    CHECK(city_deliver(city,h[1].fish,UINT64_MAX,BURGER,NULL));
    CHECK(city_deliver(control,h[1].fish,UINT64_MAX,BURGER,NULL));
    CHECK(!counter_serve(city,shelf+1,NULL) && counter_held(city,BURGER) == 1);
    CHECK(city_served(city) == 102 && city->festival.count == 2 && festival_valid(city));
    for (int i = 0; i < 2; ++i) {
        FestivalMeal meal = city->festival.log[i];
        CHECK(meal.offer == UINT64_MAX && meal.fish == h[i].fish && meal.food == BURGER);
        CHECK(h[i].wish.offer == 1 && !memcmp(&h[i].wish,&control->homes[i].wish,sizeof h[i].wish));
    }
    CHECK(!memcmp(&day,&reference,sizeof day) && !memcmp(city->counters,control->counters,sizeof city->counters));
    CHECK(city_wishes_step(city,h->wish.wait,false));
    serve(city,0);
    CHECK(city->festival.log[2].offer == 1 && festival_valid(city));
    city_free(control);
    city_free(city);
}

// With only common foods in circulation, an expiry switches between the
// two real choices. No test-only serving path or festival increment.
static void repeat(City *city, int i, int food)
{
    const CivilianWish *w = &city_home(city,i)->wish;
    if (w->wait) city_wishes_step(city,w->wait,false);
    if (w->food != food) city_wishes_step(city,WISH_TICKS,false);
    CHECK(w->food == food);
    serve(city,i);
}

static void long_round(void)
{
    City *city = opened(&day);
    start(city);
    Festival *round = &city->festival;
    for (int i = 0; i < 12; ++i) repeat(city,0,BURGER);
    FestivalProgress p = festival_progress(round);
    CHECK(p.meals == 12 && p.diners == 1 && p.dishes == 1 && !p.complete && !festival_claim(city));
    repeat(city,0,BURGER);
    CHECK(round->count == 12);
    int n = 0;
    for (int i = 1; i < 15; ++i) {
        if (city->homes[i].wish.excluded == BURGER) continue;
        repeat(city,i,BURGER);
        ++n;
    }
    CHECK(n > 5 && round->count == 17 && !festival_claim(city));
    int salad = 0, toast = 0;
    while (city->homes[salad].wish.excluded == SALAD) ++salad;
    while (city->homes[toast].wish.excluded == TOAST) ++toast;
    repeat(city,salad,SALAD);
    repeat(city,salad,SALAD);
    CHECK(round->count == 18 && !festival_progress(round).complete);
    repeat(city,toast,TOAST);
    p = festival_progress(round);
    CHECK(round->count == FESTIVAL_LOG && p.complete && p.meals == 12 && p.diners == 6 && p.dishes == 3);
    CHECK(p.foods == (DISH(BURGER) | DISH(SALAD) | DISH(TOAST)) && !festival_cancel(city));
    repeat(city,0,BURGER);
    CHECK(round->count == FESTIVAL_LOG && festival_valid(city));
    CityId next = city->next_id;
    city->next_id = UINT64_MAX; // The allocator cannot issue another permanent ID.
    CHECK(!festival_claim(city) && festival_progress(round).complete && !city_pennant_count(city));
    city->next_id = next;
    FirstDay before = day;
    CHECK(festival_claim(city) == next && !festival_claim(city) && !festival_active(city));
    CHECK(!memcmp(&before,&day,sizeof day) && city_pennant_count(city) == 1 && festival_valid(city));
    CHECK(city_pennant(city,0)->id == next && !city_pennant(city,0)->placed);

    day.wishes[JUDY].food = APPLE_JUICE;
    day.kitchen.stock[APPLE_JUICE] = 1;
    day.kitchen.stock[ORANGE_JUICE] = 4;
    Festival preview;
    CHECK(civilian_reserved(&day,APPLE_JUICE) && festival_preview(city,&preview));
    CHECK(preview.featured == ORANGE_JUICE && (preview.eligible & DISH(APPLE_JUICE)));
    day.kitchen.stock[APPLE_JUICE] = 4;
    start(city);
    CHECK(round->featured == APPLE_JUICE);
    day.kitchen.stock[APPLE_JUICE] = day.kitchen.stock[ORANGE_JUICE] = 0;
    for (int i = 0; i < 15; ++i) {
        if (city->homes[i].wish.wait) city_wishes_step(city,city->homes[i].wish.wait,false);
        serve(city,i);
    }
    CHECK(round->count == 12 && festival_claim(city) == next+1 && city_pennant_count(city) == 2);
    day.kitchen.stock[APPLE_JUICE] = day.kitchen.stock[ORANGE_JUICE] = 4;
    start(city);
    CHECK(round->featured == ORANGE_JUICE);
    city_free(city);
}

static void rare_roster(void)
{
    // Fest04999702, slot 1: the first 15 consecutive addresses all refuse Salad.
    City *city = sites(&day,UINT64_C(0x7542f87b672ef047));
    city_houses_away(city,HOUSE_BUILD,false);
    Festival preview;
    CHECK(!city->homes[14].wish.offer && festival_preview(city,&preview));
    CHECK(!city->homes[14].wish.offer && preview.dish_goal == 2 && !(preview.eligible & DISH(SALAD)));
    CHECK(preview.eligible & DISH(APPLE_JUICE)); // Even with other recipes available.
    finish(city);
    int burgers = 0, toast = 0;
    for (int i = 0; i < 15; ++i) {
        const CityHome *h = city_home(city,i);
        burgers += h->favorite == BURGER;
        toast += h->favorite == TOAST;
        CHECK(h->wish.excluded == SALAD);
    }
    CHECK(burgers == 8 && toast == 7 && festival_accept(city,&preview));
    for (int i = 15; i < 20; ++i) house(city,i);
    finish(city);
    CHECK(city->homes[19].favorite == SALAD);
    CHECK(festival_valid(city) && city->festival.dish_goal == 2);
    for (int i = 0; i < 12; ++i) serve(city,i);
    CHECK(festival_progress(festival_active(city)).complete && festival_claim(city));
    CHECK(festival_preview(city,&preview) && preview.dish_goal == 3 && (preview.eligible & DISH(SALAD)));
    city_free(city);
}

static void frozen_menu(void)
{
    City *city = opened(&day);
    start(city);
    uint64_t menu = city->festival.eligible;
    CHECK(!(menu & DISH(KELP_SHAKE)));
    day.wishes[DAVE] = (Wish){SALAD,0,4};
    day.kelp_furry = 1;
    day.fur_ticks[DAVE] = FUR_TICKS;
    day.shakes_made = 4;
    day.shakes_served = 2;
    day.kitchen.stock[KELP_SHAKE] = 2;
    CHECK(day_valid(&day));
    int diner = -1;
    for (int turn = 0; turn < 100 && diner < 0; ++turn) {
        city_wishes_step(city,WISH_TICKS,false);
        for (int i = 0; i < 15; ++i)
            if (city->homes[i].wish.food == KELP_SHAKE) diner = i;
    }
    CHECK(diner >= 0);
    const CityHome *h = city_home(city,diner);
    CHECK(city_deliver(city,h->fish,h->wish.offer,KELP_SHAKE,NULL));
    CHECK(city_served(city) == 101 && city->festival.eligible == menu && !city->festival.count);
    CHECK(festival_valid(city) && festival_cancel(city));
    day.wishes[KRABS].food = TOAST;
    day.kitchen.stock[TOAST] = 1;
    CHECK(day_deliver(&day,KRABS,0,NULL) && day_valid(&day));
    start(city);
    CHECK(city->festival.eligible & DISH(KELP_SHAKE));
    CHECK((city->festival.eligible & (DISH(BANANA_BREAD) | DISH(KELP_FRIES))) ==
          (DISH(BANANA_BREAD) | DISH(KELP_FRIES)));
    CHECK(city_wishes_step(city,h->wish.wait,false) && h->wish.food == KELP_SHAKE);
    CHECK(city_deliver(city,h->fish,h->wish.offer,KELP_SHAKE,NULL));
    CHECK(city->festival.count == 1 && city->festival.log[0].food == KELP_SHAKE && festival_valid(city));
    city_free(city);
}

static void malformed(void)
{
    City *city = opened(&day);
    Festival *r = &city->festival;
    r->log[FESTIVAL_LOG-1].offer = 1;
    CHECK(!festival_valid(city));
    *r = (Festival){0};
    city->pennant_count = 1;
    CHECK(!festival_valid(city)); // No twelve meals beyond unlock.
    city->homes[0].wish.served += 12;
    CHECK(!festival_valid(city)); // Still only one diner for the claimed round.
    city->homes[0].wish.served -= 12;
    city->pennant_count = 0;
    start(city);
    repeat(city,1,BURGER);
    repeat(city,1,BURGER);
    Festival saved = *r;
    CityHome *h = city->homes+1;
#define INVALID(field,value) do { \
    r->field = (value); CHECK(!festival_valid(city)); *r = saved; \
} while (0)
    INVALID(started,0);
    INVALID(started,99);
    INVALID(started,101);
    INVALID(started,UINT64_MAX);
    INVALID(eligible,r->eligible | DISH(CHUM_BURGER));
    INVALID(eligible,r->eligible | DISH(KELP_SHAKE));
    INVALID(eligible,r->eligible | DISH(63));
    INVALID(eligible,r->eligible & ~DISH(BURGER));
    INVALID(featured,FOOD_COUNT);
    INVALID(featured,APPLE_JUICE);
    INVALID(dish_goal,2);
    INVALID(count,-1);
    INVALID(count,FESTIVAL_LOG+1);
    INVALID(log[0].fish,h->id);
    INVALID(log[0].fish,city->homes[2].fish);
    INVALID(log[0].food,h->wish.excluded);
    INVALID(log[0].food,-1);
    INVALID(log[0].food,FOOD_COUNT);
    INVALID(log[0].offer,0);
    INVALID(log[1].offer,r->log[0].offer);
    INVALID(log[1].offer,h->wish.offer);
    INVALID(log[1].offer,h->wish.offer+1);
    INVALID(log[1].food,h->wish.fallback);
    INVALID(log[2].fish,h->fish);
#undef INVALID
    r->dish_goal = 2;
    r->eligible &= ~DISH(SALAD);
    CHECK(!festival_valid(city));
    *r = saved;
    --h->wish.served;
    ++city->homes[0].wish.served;
    CHECK(city_served(city) == 102 && !festival_valid(city));
    city_free(city);
}

int main(void)
{
    full_town();
    preview_and_cancel();
    both_routes();
    long_round();
    rare_roster();
    frozen_menu();
    malformed();
    return 0;
}
