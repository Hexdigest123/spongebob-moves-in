/* HEX-581, HEX-584, HEX-591, HEX-594: independent meals and shared stock in a Full house town. */
#include "core/city_internal.h"
#include "core/city_route.h"
#include "core/dishes.h"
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

static void clear_block(City *city, Cell parcel)
{
    CityQuote q;
    CHECK(city_quote(city,parcel,&q) && city_purchase(city,q));
    for (int j = 0; j < CITY_CELLS; ++j) {
        Cell c = {parcel.x*DAY_EDGE+j%DAY_EDGE,parcel.y*DAY_EDGE+j/DAY_EDGE};
        if (city_obstacle(city,c)) {
            CHECK(city_clear(city,c,0));
            day.outer_cleared = true;
        }
    }
}

// Each 9x9 extension fits nine real addresses, each with a clear doorstep.
static City *sites(int count)
{
    City *city = city_import(&base,15);
    CHECK(city && city_attach(city,&day));
    size_t finished = 0;
    for (int x = -1; count > 0; --x) {
        clear_block(city,(Cell){x,1});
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

static void after_dave(int portions)
{
    day.wishes[DAVE] = (Wish){SALAD,0,4};
    day.shakes_made = portions+2;
    day.shakes_served = 2;
    day.kelp_furry = 1;
    day.fur_ticks[DAVE] = FUR_TICKS;
    day.kitchen.stock[KELP_SHAKE] = portions;
    CHECK(day_valid(&day));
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
    first.wait = 0;
    first.shakes = 1;
    INVALID(previous,KELP_SHAKE); // Even a historical serving requires Dave's transformation.
    after_dave(3);
    INVALID(previous,first.fallback); // All meals counted as shakes.
    first.previous = KELP_SHAKE;
    first.shake_window = SHAKE_WINDOW;
    h.wish = first;
    CHECK(city_wish_valid(&day,&h));
    INVALID(shakes,-1);
    INVALID(shakes,2);
    INVALID(shake_window,-1);
    INVALID(shake_window,SHAKE_WINDOW+1);
    INVALID(wait,meal_fullness(KELP_SHAKE)+3*SIM_HZ+1);
    first.shake_window = 0;
    INVALID(shakes,0);
    INVALID(fur_ticks,1);
    first.shakes = first.served = 2;
    first.fur_ticks = FUR_TICKS;
    INVALID(shake_window,1);
    INVALID(fur_ticks,-1);
    INVALID(fur_ticks,FUR_TICKS+1);
    first = city->homes[0].wish;
    INVALID(shake_window,1);
    INVALID(fur_ticks,1);
    first = (CivilianWish){0};
    INVALID(shakes,1);
    INVALID(shake_window,1);
    INVALID(fur_ticks,1);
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
    for (int food = 0; food < FOOD_COUNT; ++food) {
        dish_learn(&day,food);
        if (wish_food(food) && day_recipe(&day,food)) day.kitchen.stock[food] = 25;
    }
    CHECK(day_recipe(&day,KRABBY_KLONE) && day_recipe(&day,SAILORS_SURPRISE));
    day.kitchen.stock[APPLE_JUICE] = day.kitchen.stock[JELLIED_TOAST] = 1;
    day.kitchen.stock[KELP_SHAKE] = 1;
    day.kitchen.stock[SEA_SIR_SALAD] = 3;
    day.kitchen.stock[KELP_FRIES] = 2;
    day.kelp_harvests = 118; // 225 for the later dishes, six for fries, four for shakes.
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
            CHECK(wish_food(food) && day_recipe(&day,food) && food != KELP_SHAKE && food != CHUM_BURGER &&
                  food != KRABBY_KLONE && food != SAILORS_SURPRISE && food != BANANA_ICE);
            CHECK(!kind || (kind != category(last[i]) && ++used[kind] <= (count+4)/5));
            seen[food] = true;
            ++portions[food];
        }
        if (peak < used[1]) peak = used[1];
        CHECK(!portions[APPLE_JUICE] && !portions[JELLIED_TOAST]);
        CHECK(portions[SEA_SIR_SALAD] <= 2 && portions[KELP_FRIES] <= 1);
    }
    CHECK(peak == (count+4)/5 && seen[JELLY_PATTY] && seen[SEA_SIR_SALAD] && seen[KELP_FRIES]);
    for (int food = FIRST_DISH; food < FOOD_COUNT; ++food)
        CHECK(seen[food] == (dish_learned(&day,food) && food != KRABBY_KLONE && food != SAILORS_SURPRISE));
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

static void shake_service(void)
{
    City *city = opened(1);
    CityHome *h = city->homes;
    CivilianWish *w = &h->wish;
    // Stock alone must leave the pre-transformation menu and random stream intact.
    day.shakes_made = 4;
    for (int i = 0; i < 100; ++i) {
        CivilianWish start = *w;
        day.kitchen.stock[KELP_SHAKE] = 0;
        CHECK(city_wishes_step(city,WISH_TICKS,false));
        CivilianWish empty = *w;
        *w = start;
        day.kitchen.stock[KELP_SHAKE] = 4;
        CHECK(city_wishes_step(city,WISH_TICKS,false));
        CHECK(w->food == empty.food && w->random == empty.random && w->offer == empty.offer);
    }
    CivilianWish initial = *w;
    w->food = KELP_SHAKE;
    reject(city,h->fish,w->offer,KELP_SHAKE);
    *w = initial;
    after_dave(4);
    for (int i = 0; i < 500 && w->food != KELP_SHAKE; ++i)
        CHECK(city_wishes_step(city,WISH_TICKS,false));
    CHECK(w->food == KELP_SHAKE && city_wish_valid(&day,h));
    uint64_t first = w->offer;
    FirstDay before = day;
    CivilianWish order = *w;
    day.kitchen.coins = INT_MAX-meal_coins(KELP_SHAKE)+1;
    reject(city,h->fish,first,KELP_SHAKE);
    day = before;
    day.kitchen.xp = INT_MAX-1;
    w->random = 1; // Base XP fits, bonus XP does not.
    reject(city,h->fish,first,KELP_SHAKE);
    day = before;
    day.jelly = INT_MAX-1;
    w->random = 56; // Two bonus jelly.
    reject(city,h->fish,first,KELP_SHAKE);
    day = before;
    w->previous = KELP_SHAKE;
    w->served = w->shakes = INT_MAX;
    reject(city,h->fish,first,KELP_SHAKE);
    *w = order;

    FirstDay named = day;
    named.random = w->random;
    named.wishes[DAVE].food = KELP_SHAKE;
    Payout p, reference;
    CHECK(day_deliver(&named,DAVE,named.wishes[DAVE].served,&reference));
    CHECK(city_deliver(city,h->fish,first,KELP_SHAKE,&p));
    CHECK(p.coins == 55 && p.coins == reference.coins && p.xp == reference.xp && p.jelly == reference.jelly);
    before.kitchen.coins += p.coins;
    before.kitchen.xp += p.xp;
    before.jelly += p.jelly;
    --before.kitchen.stock[KELP_SHAKE];
    CHECK(!memcmp(&day,&before,sizeof day) && w->wait == named.wishes[DAVE].wait);
    CHECK(w->served == 1 && w->shakes == 1 && w->shake_window == SHAKE_WINDOW && !w->fur_ticks);
    CHECK(w->food == KELP_SHAKE && w->offer == first+1 && !civilian_hungry(h));
    city_houses_away(city,SHAKE_WINDOW,true);
    CHECK(w->shake_window == SHAKE_WINDOW && w->eating == CIVILIAN_MEAL_TICKS);
    int ticks = (w->wait+19)/20;
    CHECK(city_wishes_step(city,ticks,true) && w->shake_window == SHAKE_WINDOW-ticks);
    reject(city,h->fish,first,KELP_SHAKE); // Same drink, new offer.
    CHECK(city_deliver(city,h->fish,w->offer,KELP_SHAKE,NULL));
    CHECK(w->shakes == 2 && !w->shake_window && w->fur_ticks == FUR_TICKS && !recipe_drink(w->food));
    uint64_t next = w->offer;
    city_houses_away(city,FUR_TICKS,true);
    CHECK(w->fur_ticks == FUR_TICKS);
    city_street_step(city,CIVILIAN_MEAL_TICKS-1,true);
    CHECK(w->eating == 1 && w->previous == KELP_SHAKE && w->offer == next && city_wish_valid(&day,h));
    CHECK(w->fur_ticks == FUR_TICKS-CIVILIAN_MEAL_TICKS+1);
    CHECK(city_wishes_step(city,(w->wait+19)/20,true));
    w->food = KELP_SHAKE;
    int left = w->fur_ticks;
    CHECK(left && city_deliver(city,h->fish,w->offer,KELP_SHAKE,NULL));
    CHECK(w->shakes == 3 && !w->shake_window && w->fur_ticks == left && !recipe_drink(w->food));
    h->phase = HOUSE_INSIDE;
    city_wishes_step(city,left-1,false);
    CHECK(w->fur_ticks == 1 && city_wishes_step(city,1,true) && !w->fur_ticks);
    CHECK(city_served(city) == 3 && day.shakes_served == 2 && day.fur_ticks[DAVE] == FUR_TICKS);
    CHECK(!day.kelp_recovered && city_wish_valid(&day,h) && day_valid(&day));
    city_free(city);
}

static void shake_supply(void)
{
    City *city = opened(5);
    CityHome *h = city->homes;
    CivilianWish *w = &h->wish, *other = &h[1].wish;
    after_dave(2);
    w->food = KELP_SHAKE;
    day.wishes[PATRICK] = (Wish){KELP_SHAKE,SIM_HZ,1};
    day.kitchen.stock[KELP_SHAKE] = 1;
    CHECK(civilian_reserved(&day,KELP_SHAKE));
    reject(city,h->fish,w->offer,KELP_SHAKE);
    day.wishes[PATRICK].wait = 0;
    reject(city,h->fish,w->offer,KELP_SHAKE);
    ++day.kitchen.stock[KELP_SHAKE];
    CHECK(city_deliver(city,h->fish,w->offer,KELP_SHAKE,NULL));
    CHECK(!recipe_drink(w->food) && civilian_reserved(&day,KELP_SHAKE));
    CHECK(city_wishes_step(city,w->wait,false));
    ++day.shakes_made;
    ++day.kitchen.stock[KELP_SHAKE];
    other->food = APPLE_JUICE;
    w->age = WISH_TICKS-1;
    CHECK(city_wishes_step(city,1,false) && !recipe_drink(w->food)); // One shared drink slot.
    other->age = WISH_TICKS-1;
    CHECK(city_wishes_step(city,1,false) && !recipe_drink(other->food));
    w->age = WISH_TICKS-1;
    CHECK(city_wishes_step(city,1,false) && w->food == KELP_SHAKE);
    w->age = WISH_TICKS-1;
    CHECK(city_wishes_step(city,1,false) && !recipe_drink(w->food)); // Missed second taste.
    w->age = WISH_TICKS-1;
    CHECK(city_wishes_step(city,1,false) && w->food == KELP_SHAKE);
    h->phase = HOUSE_INSIDE;
    city_wishes_step(city,w->shake_window-1,true);
    CHECK(w->shake_window == 1 && !w->age);
    city_wishes_step(city,1,false);
    CHECK(!w->shake_window && w->food == KELP_SHAKE);
    h->phase = HOUSE_STROLL;
    CHECK(city_deliver(city,h->fish,w->offer,KELP_SHAKE,NULL));
    CHECK(w->shakes == 2 && !w->fur_ticks && w->shake_window == SHAKE_WINDOW && !recipe_drink(w->food));
    CHECK(day.kitchen.stock[KELP_SHAKE] == 1 && day_valid(&day));
    city_free(city);

    city = opened(6);
    after_dave(3);
    h = city->homes;
    w = &h->wish;
    other = &h[1].wish;
    w->food = other->food = KELP_SHAKE;
    CHECK(city_deliver(city,h->fish,w->offer,KELP_SHAKE,NULL) && w->food == KELP_SHAKE);
    CHECK(city_deliver(city,h[1].fish,other->offer,KELP_SHAKE,NULL));
    CHECK(!recipe_drink(other->food) && other->shake_window == SHAKE_WINDOW && !other->fur_ticks);
    CHECK(city_wishes_step(city,w->wait,false));
    CHECK(city_deliver(city,h->fish,w->offer,KELP_SHAKE,NULL) && w->fur_ticks == FUR_TICKS);
    CHECK(other->shake_window && !other->fur_ticks && other->shakes == 1 && !day.kitchen.stock[KELP_SHAKE]);
    city_free(city);
}

static void busy_grills(int locations)
{
    int homes = locations == 4 ? 35 : 25;
    int meals = locations == 4 ? 300 : 200;
    int portions = locations*COUNTER_SIZE;
    City *city = opened(homes);
    CityHome *h = city->homes;
    h->wish.served = meals;
    h->wish.offer = meals+1;
    h->wish.previous = h->favorite;
    clear_block(city,(Cell){-1,0});
    CityId second = city_branch_buy(city,&town,GRILL,2,(Cell){-9,1},0);
    CityId third = city_branch_buy(city,&town,GRILL,3,(Cell){-4,1},0);
    CHECK(second && third && !counter_open(city));
    CHECK(city_branch_finish(city,third,branch_skip_cost(city_location(city,third))));
    CHECK(counter_open(city) && counter_location(city,COUNTER_GRILL_3) == third);
    CHECK(!counter_location(city,COUNTER_GRILL_2) && city_location(city,second)->construction);
    day.kitchen.stock[BURGER] = city_stock_limit(city,&day,BURGER);
    CHECK(!counter_change(city,COUNTER_GRILL_2,BURGER,1));
    CHECK(counter_change(city,COUNTER_GRILL_3,BURGER,4));
    city_houses_away(city,branch_duration(GRILL),false);
    CHECK(city_location(city,second)->opening && !counter_location(city,COUNTER_GRILL_2));
    CHECK(counter_location(city,COUNTER_GRILL_3) == third && counters_valid(city));
    CHECK(city_branch_welcome(city,second) && counter_location(city,COUNTER_GRILL_2) == second);
    CHECK(counter_location(city,COUNTER_GRILL) == city_at(city,day.opening[0]));
    CHECK(counter_change(city,COUNTER_GRILL,BURGER,4) && counter_change(city,COUNTER_GRILL_2,BURGER,4));
    CHECK(counter_held(city,BURGER) == 12 && !counter_change(city,COUNTER_GRILL_3,BURGER,1));
    if (locations == 4) {
        clear_block(city,(Cell){-2,0});
        CityId fourth = city_branch_buy(city,&town,GRILL,4,(Cell){-14,1},0);
        CHECK(fourth && city_branches_step(city,SECOND_GRILL_BUILD,false));
        CHECK(counter_location(city,COUNTER_GRILL_4) == fourth);
        CHECK(counter_change(city,COUNTER_GRILL_4,BURGER,4) && counter_held(city,BURGER) == portions);
    }

    // One more diner than servings, all one step from #3. The first would arrive on
    // the expiry tick; the next has one tick to spare. Break other ties by ID.
    for (int i = 0; i < homes; ++i) {
        CivilianWish *w = &h[i].wish;
        if (i <= portions) {
            if (w->excluded == BURGER) {
                w->excluded = w->fallback;
                w->fallback = BURGER;
            }
            w->food = BURGER;
            h[i].cell = h[i].next = (Cell){-3,7};
        } else w->food = w->excluded == SALAD ? TOAST : SALAD;
        CHECK(city_wish_valid(&day,h+i));
    }
    h[0].wish.age = WISH_TICKS-HOUSE_STEP;
    h[1].wish.age = WISH_TICKS-HOUSE_STEP-1;
    CHECK(counter_step(city) && !counter_assigned(city,h[0].fish));
    for (int i = 1; i <= portions; ++i) {
        int expected = i <= 4 ? COUNTER_GRILL_3 : i <= 8 ? COUNTER_GRILL_2 :
                       locations == 4 && i <= 12 ? COUNTER_GRILL_4 : COUNTER_GRILL;
        CHECK(counter_assigned(city,h[i].fish) == expected);
    }
    CHECK(counters_valid(city));
    CounterPortion *p = city->counters[COUNTER_GRILL_3-1];
    CounterPortion saved = *p;
    *p = city->counters[COUNTER_GRILL_2-1][0];
    CHECK(!counters_valid(city)); // Duplicate claim across addresses.
    *p = saved;

    // A hand delivery and an expiry each release one portion. Only the two
    // remaining arrivals should eat from #3 and receive a counter reward.
    int coins = day.kitchen.coins, stock = day.kitchen.stock[BURGER];
    CHECK(city_deliver(city,h[2].fish,h[2].wish.offer,BURGER,NULL));
    CHECK(!counter_assigned(city,h[2].fish) && counter_claimed(city,COUNTER_GRILL_3,BURGER) == 3);
    h[3].wish.age = WISH_TICKS-1;
    city_street_step(city,HOUSE_STEP,false);
    CHECK(h[1].wish.eating && h[4].wish.eating && !h[0].wish.eating && !h[3].wish.eating);
    CHECK(city_served(city) == (uint64_t)meals+3 && day.kitchen.coins == coins+3*meal_coins(BURGER));
    CHECK(day.kitchen.stock[BURGER] == stock-1 && counter_held(city,BURGER) == portions-2);
    CHECK(!counter_claimed(city,COUNTER_GRILL_3,-1) && counter_change(city,COUNTER_GRILL_3,BURGER,-2));
    CHECK(day.kitchen.stock[BURGER] == stock+1 && counter_held(city,BURGER) == portions-4);
    if (locations == 4) {
        city_street_step(city,60*SIM_HZ,false);
        CHECK(!counter_held(city,BURGER) && city_served(city) == (uint64_t)meals+15);
        CHECK(day.kitchen.coins == coins+15*meal_coins(BURGER) && day.kitchen.stock[BURGER] == stock+1);
    }
    CHECK(counters_valid(city) && city_houses_valid(city,&town) && city_branches_valid(city,&town) && day_valid(&day));
    city_free(city);
}

static void check_burger_line(const City *city, int counter, const int order[COUNTER_SIZE])
{
    for (int i = 0; i < COUNTER_SIZE; ++i) {
        const CityHome *h = city_home(city,order[i]);
        CounterPortion p = city->counters[counter-1][i];
        CHECK(p.food == BURGER && p.fish == h->fish && p.offer == h->wish.offer);
        CHECK(counter_assigned(city,h->fish) == counter);
    }
}

static void counter_priority(void)
{
    enum { HOMES = 25 };
    City *city = opened(HOMES);
    CityHome *h = city->homes;
    for (int i = 0; i < HOMES; ++i) {
        CivilianWish *w = &h[i].wish;
        w->served = 8; // 200 meals unlock the third grill.
        w->offer = 9+i;
        w->food = w->previous = h[i].favorite = BURGER;
        w->fallback = SALAD;
        w->excluded = TOAST;
        h[i].cell = h[i].next = (Cell){-8,8};
    }
    clear_block(city,(Cell){-1,0});
    CityId second = city_branch_buy(city,&town,GRILL,2,(Cell){-9,1},0);
    CHECK(second && city_branch_buy(city,&town,GRILL,3,(Cell){-3,1},0));
    CHECK(city_branches_step(city,SECOND_GRILL_BUILD,false) && city_branch_welcome(city,second));
    day.kitchen.stock[BURGER] = city_stock_limit(city,&day,BURGER);
    CHECK(counter_change(city,COUNTER_GRILL_2,BURGER,4) && counter_change(city,COUNTER_GRILL_3,BURGER,4));

    // At grill 3, 22's older wish beats four one-hop trips. Diner 24 has
    // the oldest wish and is three hops from either grill, so grill 2 wins.
    for (int i = 0; i < 4; ++i) h[i].cell = h[i].next = (Cell){-2,7};
    h[22].cell = h[22].next = (Cell){-2,8};
    h[22].wish.age = 1;
    h[24].cell = h[24].next = (Cell){-5,7};
    h[24].wish.age = WISH_TICKS-4*HOUSE_STEP;

    // Diner 4 is walking away from grill 2. Of the three walking toward
    // it, 20 is furthest along. Fish ID breaks the tie between 19 and 21.
    h[4].cell.y = 7;
    h[4].elapsed = HOUSE_STEP-1;
    h[4].left = true;
    h[23].cell = h[23].next = (Cell){-5,5};
    h[21].cell.x = h[21].next.x = -9;
    h[19].next.y = h[20].next.y = h[21].next.y = 7;
    h[19].elapsed = h[21].elapsed = 3;
    h[20].elapsed = 7;
    CHECK(city_houses_valid(city,&town) && counter_step(city));
    const int third[] = {22,0,1,2};
    check_burger_line(city,COUNTER_GRILL_2,(int[]){24,23,20,19});
    check_burger_line(city,COUNTER_GRILL_3,third);
    CHECK(h[23].next.x == -6 && h[23].next.y == 5 && h[23].left);
    CHECK(h[24].next.x == -5 && h[24].next.y == 6 && !h[24].left);
    CHECK(h[20].next.y == 7 && h[20].elapsed == 7 && h[19].next.y == 7 && h[19].elapsed == 3);

    // Turn grill 2 toward unowned land, then reopen one tile farther north.
    // Now 24 would arrive on expiry. Retry with 21 and preserve grill 3's line.
    CHECK(city_branch_move(city,&town,second,(Cell){-9,1},2));
    CHECK(!counter_claimed(city,COUNTER_GRILL_2,BURGER) && counter_held(city,BURGER) == 8);
    CHECK(!counter_step(city) && counters_valid(city));
    CHECK(city_branch_move(city,&town,second,(Cell){-9,0},0));
    CHECK(!counter_claimed(city,COUNTER_GRILL_2,BURGER) && counter_step(city));
    check_burger_line(city,COUNTER_GRILL_2,(int[]){23,20,19,21});
    check_burger_line(city,COUNTER_GRILL_3,third);
    CHECK(!counter_assigned(city,h[24].fish) && h[21].next.y == 7 && h[21].elapsed == 3);
    city_street_step(city,HOUSE_STEP,false);
    CHECK(h[20].cell.y == 7 && h[20].next.y == 6 && h[20].elapsed == 7);
    CHECK(h[0].wish.eating && h[1].wish.eating && h[2].wish.eating && !h[3].wish.eating);
    CHECK(city_served(city) == 203 && counter_held(city,BURGER) == 5);
    CHECK(counters_valid(city) && city_houses_valid(city,&town) && city_branches_valid(city,&town));
    city_free(city);
}

static void enclosed_counter(void)
{
    enum { HOMES = 25 };
    City *city = opened(HOMES);
    CityHome *h = city->homes;
    for (int i = 0; i < HOMES; ++i) {
        h[i].wish.served = 20;
        h[i].wish.offer = 21+i;
        h[i].wish.food = h[i].wish.previous = h[i].favorite = BURGER;
        h[i].wish.fallback = SALAD;
        h[i].wish.excluded = TOAST;
        h[i].cell = h[i].next = (Cell){-7,9};
    }
    clear_block(city,(Cell){-1,0});
    clear_block(city,(Cell){-2,0});
    CityId shop = city_branch_buy(city,&town,GRILL,2,(Cell){-7,2},0);
    CHECK(shop && city_branches_step(city,SECOND_GRILL_BUILD,false) && city_branch_welcome(city,shop));

    // Close the east and south edges of both parcels. Split the right
    // and bottom entrances into two disconnected yards (118 cells total).
    for (int x = -18; x < 0; ++x)
        CHECK(city_pennant_place(city,&town,city_pennant_award(city),(Cell){x,8},0));
    for (int y = 0; y < 8; ++y)
        CHECK(city_pennant_place(city,&town,city_pennant_award(city),(Cell){-1,y},0));
    const Cell split[] = {{-4,0},{-4,1},{-4,7}};
    for (int i = 0; i < 3; ++i)
        CHECK(city_pennant_place(city,&town,city_pennant_award(city),split[i],0));
    Cell opening = {-7,8};
    CityId gate = city_at(city,opening);
    day.kitchen.stock[BURGER] = city_stock_limit(city,&day,BURGER);
    CHECK(counter_change(city,COUNTER_GRILL_2,BURGER,4));
    CHECK(!counter_step(city) && city->counter_retry == SIM_HZ);
    CHECK(!counter_claimed(city,COUNTER_GRILL_2,BURGER));
    CHECK(city_pennant_store(city,gate) && !city->counter_retry && counter_step(city));
    check_burger_line(city,COUNTER_GRILL_2,(int[]){0,1,2,3});
    CHECK(h[0].next.x == -7 && h[0].next.y == 8);
    CHECK(city_pennant_place(city,&town,gate,opening,0));
    CHECK(!counter_claimed(city,COUNTER_GRILL_2,BURGER) && !counter_step(city));

    // The older wishes all fail from outside. Both yards still have a
    // valid diner, one is mid-stride and another is already at the door.
    for (int i = 0; i < 21; ++i) h[i].wish.age = 100;
    h[21].cell = h[21].next = (Cell){-3,4};
    h[22].cell = h[22].next = (Cell){-9,7};
    h[23].cell = (Cell){-3,5};
    h[23].next = (Cell){-4,5};
    h[23].left = true;
    h[23].elapsed = HOUSE_STEP-1;
    h[24].cell = h[24].next = (Cell){-5,7};
    for (int t = 1; t < SIM_HZ; ++t) CHECK(!counter_step(city));
    CHECK(counter_step(city) && h[24].wish.eating);
    CounterPortion *shelf = city->counters[COUNTER_GRILL_2-1];
    CHECK(!shelf[0].food && shelf[1].fish == h[23].fish &&
          shelf[2].fish == h[21].fish && shelf[3].fish == h[22].fish);
    CHECK(h[21].next.x == -4 && h[21].next.y == 4 && h[22].next.x == -8 && h[22].next.y == 7);
    CHECK(h[23].elapsed == HOUSE_STEP-1 && h[23].next.x == -4 && h[23].next.y == 5);
    CHECK(counters_valid(city) && city_houses_valid(city,&town) && city_branches_valid(city,&town));
    CHECK(city_pennants_valid(city,&town) && day_valid(&day));
    city_free(city);
}

static void rear_counters(void)
{
    City *city = opened(25);
    CityHome *h = city->homes;
    for (int x = -1; x >= -5; --x) clear_block(city,(Cell){x,0});
    const Cell start[] = {{-27,0},{-27,2},{-44,6},{-5,1}};
    for (size_t i = 0; i < city_home_count(city); ++i) {
        CivilianWish *w = &h[i].wish;
        w->served = 8; // 200 meals unlock the third grill and cover six pennants.
        w->offer = 9+i;
        if (i < sizeof start/sizeof *start) {
            w->food = h[i].favorite = BURGER;
            w->fallback = SALAD;
            w->excluded = TOAST;
            w->age = WISH_TICKS-1-(i < 2 ? 6 : 13)*HOUSE_STEP;
            h[i].cell = h[i].next = start[i];
        }
        w->previous = h[i].favorite;
        CHECK(city_wish_valid(&day,h+i));
    }

    // Grill 2 and four pennants seal a 143-cell yard west of x=-28.
    // Grill 3 opens north onto the rest of town. Isolate diner 0 between them.
    CityId west = city_branch_buy(city,&town,GRILL,2,(Cell){-30,2},2);
    CityId north = city_branch_buy(city,&town,GRILL,3,(Cell){-22,2},3);
    CHECK(west && north && city_branches_step(city,SECOND_GRILL_BUILD,false));
    CHECK(city_branch_welcome(city,west));
    const Cell fence[] = {{-28,0},{-28,1},{-28,7},{-28,8},{-26,0},{-27,1}};
    for (size_t i = 0; i < sizeof fence/sizeof *fence; ++i)
        CHECK(city_pennant_place(city,&town,city_pennant_award(city),fence[i],0));
    CHECK(city_houses_valid(city,&town) && city_branches_valid(city,&town));
    CHECK(city_pennants_valid(city,&town) && festival_valid(city));

    // Diner 1 has the shortest bound at grill 2 but stands at its wrong edge.
    // At grill 3, diner 0 wins the six-hop tie by ID but cannot leave the pocket.
    CityRoute route = city_route(city,start[1],west);
    CHECK(route.status == CITY_ROUTE_TRANSFER && !route.count);
    city_route_free(&route);
    route = city_route(city,start[0],north);
    CHECK(route.status == CITY_ROUTE_BLOCKED);
    city_route_free(&route);
    day.kitchen.stock[BURGER] = city_stock_limit(city,&day,BURGER);
    CHECK(counter_change(city,COUNTER_GRILL_2,BURGER,1) && counter_change(city,COUNTER_GRILL_3,BURGER,2));
    CHECK(counter_step(city) && !counter_assigned(city,h[0].fish));
    CHECK(counter_assigned(city,h[1].fish) == COUNTER_GRILL_3);
    CHECK(counter_assigned(city,h[2].fish) == COUNTER_GRILL_2);
    CHECK(counter_assigned(city,h[3].fish) == COUNTER_GRILL_3);
    city_street_step(city,6*HOUSE_STEP,false);
    CHECK(h[1].wish.eating == CIVILIAN_MEAL_TICKS && h[1].cell.x == -22 && h[1].cell.y == 1);

    // Both 13-hop walks reach the fifth step of the facing edge one tick before expiry.
    city_street_step(city,7*HOUSE_STEP-1,false);
    CHECK(h[2].wish.age == WISH_TICKS-2 && h[3].wish.age == WISH_TICKS-2);
    CHECK(h[2].elapsed == HOUSE_STEP-1 && h[3].elapsed == HOUSE_STEP-1);
    CHECK(counter_held(city,BURGER) == 2 && city_served(city) == 201);
    CHECK(city_street_step(city,1,false));
    CHECK(h[2].wish.eating == CIVILIAN_MEAL_TICKS && h[2].cell.x == -31 && h[2].cell.y == 6);
    CHECK(h[3].wish.eating == CIVILIAN_MEAL_TICKS && h[3].cell.x == -18 && h[3].cell.y == 1);
    CHECK(!counter_held(city,BURGER) && city_served(city) == 203 && h[0].wish.served == 8);
    CHECK(counters_valid(city) && city_houses_valid(city,&town) && day_valid(&day));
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
    shake_service();
    shake_supply();
    busy_grills(3);
    busy_grills(4);
    counter_priority();
    enclosed_counter();
    rear_counters();
    rolls(1);
    rolls(5);
    rolls(6);
    rolls(15);
    rolls(100);
    return 0;
}
