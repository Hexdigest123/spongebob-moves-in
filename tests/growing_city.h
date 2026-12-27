#ifndef TOWN_TEST_GROWING_CITY_H
#define TOWN_TEST_GROWING_CITY_H

/* HEX-594: a town that takes every step of the city, up to CITY_LOCATIONS. A step brings
 * a shop of each chain, ten homes, twelve plots, six trees of each kind and six pots.
 * The test defines CHECK before it includes this. */
#include "core/city_internal.h"
#include "core/level.h"

// Eighteen parcels a side hold 50 shops of each chain with their homes and suppliers.
enum { CHAINS = 8, SIDE = 18, RINGS = (SIDE-4)/2, NORTH_BLOCK = 16+2, CORNER_BLOCK = 16+4*4,
       SHOP_BLOCKS = 4*(CITY_LOCATIONS-1) };
static const Station chains[CHAINS] = {GRILL,OVEN,JUICER,SHAKE_BAR,FREEZER,FRUIT,FLORIST,PERFUMERY};
static FirstDay day;
static Town town;
static City *city;
static int planted; // Growers in the shop blocks so far.

static void put_down(int kind)
{
    // Leave room at the north-western corner for whatever moves there later.
    for (int y = 5; y < TOWN_SIZE; ++y)
        for (int x = 1; x < TOWN_SIZE; ++x) {
            Object o = {kind,x,y};
            if (day_check(&day,&town,o,-1) != PLACE_OK) continue;
            CHECK(day_build(&day,&town,o));
            return;
        }
    CHECK(false);
}

// Streets along the north and west edge of every block, sand cleared.
static void add_block(int x, int y)
{
    CHECK(city_extend(city,(Cell){x,y}));
    ++day.outer_parcels;
    day.signed_layout = city->expanded_save = true;
    for (int i = 0; i < CITY_CELLS; ++i) {
        Cell c = {x*DAY_EDGE+i%DAY_EDGE,y*DAY_EDGE+i/DAY_EDGE};
        if (city_obstacle(city,c)) {
            CHECK(city_clear(city,c,0));
            day.outer_cleared = true;
        }
        if (!(i%DAY_EDGE) || i < DAY_EDGE) CHECK(city_pave(city,c,true));
    }
}

static void begin(void)
{
    city_free(city);
    city = NULL;
    planted = 0;
    day_init(&day);
    day.random = 4173;
    day.sectors = 0xffff;
    day.kitchen.coins = 80000000;
    day.kitchen.xp = passport_xp(PASSPORT_LAST);
    CHECK(day_town(&day,&town));
    put_down(PINEAPPLE);
    day.harvests = 63;
    day.kitchen.stock[BURGER] = 1;
    put_down(DAVE_HOME);
    CHECK(day_deliver(&day,DAVE,0,NULL) && day_clear(&day,(Cell){26,9},0));
    const int sites[] = {BAKERY,MOAI,ROCK_HOME,NET_STORE,JUDY_HOME,HARRY_HOME,TREEDOME,POLICE_STATION,
                         CHUM_BUCKET,CHUMINATOR,ANCHOR_HOME,JAIL,CINEMA,FRANK_HOME,MARTHA_HOME,TOMMY_HOME};
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) put_down(sites[i]);
    CHECK(day_welcome_gene(&day));
    day.chum_made = day.chum_served = day.wishes[PLANKTON].served = 1;
    day.lab_done = day.work_done[PLANKTON] = 1;
    put_down(WORKSHOP);
    CHECK(passport_claim(&day,PASSPORT_LAST,NULL));
    day.jelly = 10000;
    day.kelp_harvests = 4000;
    const int shops[] = {KELPSHAKE,MARKET,JUICE_BAR,ICE_CREAM,FLOWER_SHOP,FLOWER_POT,PERFUME_SHOP};
    for (size_t i = 0; i < sizeof shops/sizeof *shops; ++i) put_down(shops[i]);
    put_down(ORANGE_TREE);
    put_down(LANTERN);
    day.learned[0] = recipes[CROUTONS].did;
    day.learned[1] = recipes[SEA_SIR_SALAD].did;
    day.wishes[KRABS].served = day.growth_orders = 150;
    day.wishes[SPONGEBOB].served = 1;
    day.croutons_made = day.jelly_toast_made = 1;
    day.wishes[DAVE] = (Wish){SALAD,0,3};
    day.shakes_made = day.shakes_served = 2;
    day.kelp_furry = day.kelp_recovered = 1;
    CHECK(day_valid(&day));
    city = city_import(&day,9981);
    CHECK(city && city_attach(city,&day));
    // Rings around the original town. They cross the boardwalk, so they are sand
    // from an older version. Its strip lies east of them all.
    for (int r = 1; r <= RINGS; ++r) {
        int low = -r, high = 3+r;
        for (int i = low+1; i < high; ++i) {
            add_block(low,i);
            add_block(high,i);
            add_block(i,low);
            add_block(i,high);
        }
        add_block(low,low);
        add_block(high,low);
        add_block(low,high);
        add_block(high,high);
    }
    CHECK(city_parcel_count(city) == SIDE*SIDE);
}

// Blocks in the order of purchase. The one that ends at (-1,-1) stays empty, and so
// does its neighbor: something large on that cell reaches into it.
static Cell block_at(int i)
{
    Cell at;
    i += 16;
    i += i >= NORTH_BLOCK;
    i += i >= CORNER_BLOCK;
    CHECK(city_parcel_origin(city,(size_t)i,&at));
    return at;
}

// Front and back row of the shop blocks, twelve a block. Two aisles stay open.
static Cell grower_site(int i)
{
    static const int columns[] = {1,2,3,5,6,7};
    CHECK(i/12 < SHOP_BLOCKS);
    Cell at = block_at(i/12);
    return (Cell){at.x+columns[i%6],at.y+(i%12 < 6 ? 1 : 8)};
}

static void place_grower(int kind)
{
    Cell at = grower_site(planted++);
    CHECK(city_begin_build(city,&day,&town,(Object){kind,at.x,at.y},0) && city_sync_story(city,&town));
}

static Cell shop_site(int chain, int number)
{
    int i = (number-2)*CHAINS+chain;
    Cell at = block_at(i/2);
    return (Cell){at.x+1+4*(i%2),at.y+2};
}

static void add_homes(int count)
{
    while ((int)city_home_count(city) < count) {
        int i = (int)city_home_count(city);
        if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
        Cell at = block_at(SHOP_BLOCKS+i/9);
        // The last column of a block turns away from the edge of the town.
        CHECK(city_house_buy(city,&town,(Cell){at.x+1+3*(i%3),at.y+1+3*(i/3%3)},i%3 == 2 ? 2 : 0));
    }
    city_houses_away(city,HOUSE_BUILD,false);
    city_houses_step(city,HOUSE_DOOR,false);
    city_wishes_init(city);
}

static void set_meals(int meals)
{
    CivilianWish *w = &city->homes[0].wish;
    int rest = meals-(int)city_progress(city).meals;
    if (rest) w->previous = w->food;
    w->served += rest;
    w->offer += (uint64_t)rest;
    CHECK(city_progress(city).meals == (uint64_t)meals && city_wish_valid(&day,city->homes));
}

static CityProgress goal(int number)
{
    return (CityProgress){5+10*(uint64_t)(number-1),100*(uint64_t)(number-1)};
}

static void plant_all(int number)
{
    int plot = 12*(number-1), pot = 6*(number-1);
    while (day_slots(&day,FARM) < 12*number) {
        CHECK(number == 1 || city_plot_price(city,&day) == CITY_PLOT_PRICE);
        place_grower(GARDEN);
    }
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind)
        while (day_trees(&day,kind) < 6*number) place_grower(kind);
    while (day_slots(&day,POTS) < 6*number) place_grower(FLOWER_POT);
    for (; plot < 12*number; ++plot) CHECK(day_start(&day,job_slot(FARM,plot),plot%2 ? ONION : LETTUCE));
    for (; pot < 6*number; ++pot) CHECK(day_start(&day,job_slot(POTS,pot),pot%2 ? CUP_CORAL : SEA_FLOWER));
}

static void stock_counter(int index, int food, int portions)
{
    int *stock = &day.kitchen.stock[food], before = *stock;
    while (counter_available(city,food) < portions) ++*stock; // Story wishes come first.
    if (food == KELP_SHAKE) day.shakes_made += *stock-before;
    CHECK(counter_change(city,index,food,portions));
}

static void open_shops(int number)
{
    static const int dishes[CHAINS] = {PATTY,BUN,APPLE_JUICE,KELP_SHAKE,SEA_SALT,APPLE,BOUQUET,CAPSIZE};
    for (int i = 0; i < CHAINS; ++i) {
        CityId id = city_branch_buy(city,&town,chains[i],number,shop_site(i,number),0);
        CHECK(id && branch_building(&day,chains[i]));
        // The first of each step opens by itself, the rest take the shortcut.
        if (i) CHECK(city_branch_finish(city,id,branch_skip_cost(city_location(city,id))));
        else CHECK(city_branches_step(city,SECOND_GRILL_BUILD,false));
        CHECK(!city_location(city,id)->opening || city_branch_welcome(city,id));
        for (int food = 0; food < FOOD_COUNT; ++food)
            day.kitchen.stock[food] += recipes[dishes[i]].needs[food];
        CHECK(branch_start(city,id,0,dishes[i]));
    }
    static const int menu[] = {KELP_FRIES,BANANA_BREAD,APPLE_JUICE,KELP_SHAKE,SEA_SALT};
    for (int i = 0; i < 5; ++i) stock_counter(counter_index(chains[i],number),menu[i],3);
}

// Enough homes and meals for this many shops of each chain.
static void reach_goal(int number)
{
    CityProgress next = goal(number);
    add_homes((int)next.homes);
    set_meals((int)next.meals);
}

// Everything the goal allows, planted, opened and at work.
static void take_step(int number)
{
    plant_all(number);
    if (number > 1) open_shops(number);
}

#endif
