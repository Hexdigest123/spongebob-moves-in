/* HEX-581 / HEX-590 / HEX-591 / HEX-593 / HEX-594: permanent shops share land, IDs and builders with civilian homes. */
#include "core/city_clear.h"
#include "core/city_internal.h"
#include "core/city_route.h"
#include "core/day_codec.h"
#include "core/level.h"
#include "core/quests.h"
#include "core/selling.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay day;
static Town town;
static const Cell shop = {23,1};
static const Cell bar = {29,1};
static const struct { Cell at; Lot lot; Food food; int skip; } shops[STATION_COUNT] = {
    [GRILL] = {{23,1},PINEAPPLE_LOT,PATTY,4},
    [SHAKE_BAR] = {{29,1},KELPSHAKE_LOT,KELP_SHAKE,10},
    [OVEN] = {{28,5},BAKERY_LOT,BUN,2},
    [FRUIT] = {{32,3},MARKET_LOT,APPLE,4},
    [JUICER] = {{23,6},JUICE_LOT,APPLE_JUICE,10},
    [FREEZER] = {{26,1},ICE_CREAM_LOT,SEA_SALT,10},
    [FLORIST] = {{20,5},FLOWER_LOT,BOUQUET,10},
    [PERFUMERY] = {{26,4},PERFUME_LOT,CAPSIZE,10}
};

// Keep the northern row of parcels available for the test street.
static void place(int kind)
{
    for (int y = DAY_EDGE; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object o = {kind,x,y};
            if (day_check(&day,&town,o,-1) != PLACE_OK) continue;
            CHECK(day_build(&day,&town,o));
            return;
        }
    CHECK(false);
}

static City *start(void)
{
    day_init(&day);
    day.sectors = 0xffff;
    day.kitchen.coins = 200000;
    day.kitchen.xp = passport_xp(PASSPORT_LAST);
    CHECK(day_town(&day,&town));
    place(PINEAPPLE);
    day.harvests = 63;
    day.kitchen.stock[BURGER] = 1;
    place(DAVE_HOME);
    CHECK(day_deliver(&day,DAVE,0,NULL) && day_clear(&day,(Cell){26,9},0));
    const int sites[] = {BAKERY,MOAI,ROCK_HOME,NET_STORE,JUDY_HOME,HARRY_HOME,TREEDOME,
                         POLICE_STATION,CHUM_BUCKET,CHUMINATOR,ANCHOR_HOME,JAIL,CINEMA};
    for (size_t i = 0; i < sizeof sites/sizeof sites[0]; ++i) place(sites[i]);
    CHECK(day_welcome_gene(&day));
    day.chum_made = day.chum_served = day.wishes[PLANKTON].served = 1;
    day.lab_done = day.work_done[PLANKTON] = 1;
    place(WORKSHOP);
    CHECK(passport_claim(&day,PASSPORT_LAST,NULL) && day_valid(&day));
    City *city = city_import(&day,11);
    CHECK(city && city_attach(city,&day));
    for (int i = 0; i < 5; ++i) {
        if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
        CHECK(city_house_buy(city,&town,(Cell){1+i*4,1},1));
    }
    CHECK(city_occupied_homes(city) == 4);
    city_wishes_init(city);
    CivilianWish *wish = &city->homes[0].wish;
    wish->served = 20;
    wish->offer = 21;
    wish->previous = wish->food;
    CHECK(city_wish_valid(&day,city_home(city,0)));
    CHECK(!city_branch_buy(city,&town,GRILL,2,shop,0));
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    CHECK(city_occupied_homes(city) == 5 && city_served(city) == 20);
    return city;
}

static void availability(void)
{
    CHECK(!city_branch_count(NULL) && !city_branch(NULL,0) && !city_location(NULL,1));
    CHECK(!city_locations(NULL,GRILL,true) && !city_branches_step(NULL,20,true));
    day_init(&day);
    City *city = city_import(&day,11);
    CHECK(city && !city_locations(city,GRILL,false) && city_locations(city,GRILL,true) == 1);
    CHECK(!city_locations(city,OVEN,true) && !city_locations(city,FARM,true));
    city_free(city);

    city = start();
    CHECK(city_locations(city,GRILL,false) == 1 && city_locations(city,OVEN,true) == 1);
    CHECK(!city_locations(city,STATION_COUNT,true));
    --city->homes[0].wish.served;
    CHECK(!city_branch_buy(city,&town,GRILL,2,shop,0));
    ++city->homes[0].wish.served;
    day.construction[PINEAPPLE_LOT] = 1;
    CHECK(!city_branch_buy(city,&town,GRILL,2,shop,0));
    day.construction[PINEAPPLE_LOT] = 0;
    day.kitchen.coins = SECOND_GRILL_PRICE-1;
    CHECK(!city_branch_buy(city,&town,GRILL,2,shop,0));
    ++day.kitchen.coins;
    CityId next = city->next_id;
    FirstDay before = day;
    CHECK(!city_branch_buy(city,&town,GRILL,1,shop,0));
    CHECK(!city_branch_buy(city,&town,GRILL,3,shop,0));
    CHECK(!city_branch_buy(city,&town,OVEN,2,shop,0));
    CHECK(!city_branch_buy(city,&town,STATION_COUNT,2,shop,0));
    CHECK(!city_branch_buy(city,NULL,GRILL,2,shop,0));
    CHECK(!city_branch_buy(city,&town,GRILL,2,shop,-1));
    CHECK(!city_branch_buy(city,&town,GRILL,2,shop,4));
    CHECK(!city_branch_buy(city,&town,GRILL,2,(Cell){INT_MIN,INT_MAX},0));
    CHECK(!city_branch_buy(city,&town,GRILL,2,day.opening[0],0));
    CHECK(!city_branch_buy(city,&town,GRILL,2,city_home(city,0)->at,0));
    CHECK(!city_branch_buy(city,&town,GRILL,2,(Cell){1,3},0)); // Both door steps.
    CHECK(!city_branch_count(city) && city->next_id == next && !memcmp(&before,&day,sizeof day));
    CityId id = city_branch_buy(city,&town,GRILL,2,shop,0);
    CHECK(id == next && city->next_id == id+1 && city_branch_count(city) == 1);
    before.kitchen.coins = 0;
    before.branch_sites = branch_site_bit(GRILL,2);
    CHECK(!memcmp(&before,&day,sizeof day));
    const CityBranch *b = city_branch(city,0);
    CHECK(b && b == city_location(city,id) && !city_branch(city,1) && !city_address(city,id));
    CHECK(b->slots == 2 && b->construction == SECOND_GRILL_BUILD && !b->opening);
    for (int i = 0; i < BRANCH_JOB_COUNT; ++i) CHECK(b->jobs[i].food == -1 && !b->jobs[i].ticks);
    CHECK(!city_branch_welcome(city,id) && !branch_start(city,id,0,PATTY));
    CHECK(city_locations(city,GRILL,true) == 2 && city_locations(city,GRILL,false) == 1);
    CityRecord r;
    CHECK(city_get(city,id,&r) && r.type == CITY_BUILDING && r.id == id &&
          r.building.object.kind == KRUSTY_KRAB && r.building.placement == CITY_PLACED &&
          r.building.construction == SECOND_GRILL_BUILD);
    CHECK(!city_remove(city,id) && !city_move(city,id,(Cell){24,2},1));
    day.kitchen.coins = 50000;
    CHECK(!city_branch_buy(city,&town,GRILL,2,(Cell){29,1},0));
    CHECK(day.kitchen.coins == 50000 && !city_branches_step(city,-1,true));
    CHECK(!city_houses_step(city,SECOND_GRILL_BUILD-21,false));
    CHECK(!city_houses_step(city,1,true) && b->construction == 1);
    CHECK(city_houses_step(city,1,false) && b->opening && !b->construction);
    CHECK(city_locations(city,GRILL,false) == 2 && city_work_slots(city,&day) == 2);
    CHECK(!city_branch_welcome(city,id-1) && city_branch_welcome(city,id));
    CHECK(!city_branch_welcome(city,id) && !city_branches_step(city,20,true));
    CHECK(!b->opening && city_branches_valid(city,&town) && city_houses_valid(city,&town));
    city_free(city);
}

static void footprint(const City *city, Cell at, int facing, CityId id)
{
    Footprint f = oriented(footprints[KRUSTY_KRAB],facing);
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x) {
            Cell c = {at.x+x,at.y+y};
            CHECK(city_at(city,c) == id && !city_step_cost(city,c));
        }
}

static void moves(void)
{
    City *city = start();
    Cell corner = {shop.x+2,shop.y+4};
    day.finds.item[FIND_WOOD].tile = 1+corner.y*TOWN_SIZE+corner.x;
    CHECK(city_branch_check(city,&town,GRILL,shop,0,0) == PLACE_OCCUPIED);
    day.finds.item[FIND_WOOD].tile = 0;
    day.clearing[0] = (ClearingJob){corner,0,CLAM,0};
    CHECK(city_branch_check(city,&town,GRILL,shop,0,0) == PLACE_OCCUPIED);
    day.clearing[0] = (ClearingJob){0};
    town.paths[corner.y][corner.x] = true;
    CHECK(city_branch_check(city,&town,GRILL,shop,0,0) == PLACE_PATH);
    town.paths[corner.y][corner.x] = false;
    CityId id = city_branch_buy(city,&town,GRILL,2,shop,0);
    CHECK(id && !city_branch_move(city,&town,id-1,shop,0));
    CHECK(!city_branch_move(city,&town,id,(Cell){1,3},2));
    CHECK(!city_branch_move(city,&town,id,(Cell){-1,4},0));
    CHECK(!city_house_buy(city,&town,corner,0));
    CHECK(city_check_story(city,&town,(Object){SIGN,corner.x,corner.y},-1,0) == PLACE_OCCUPIED);
    town.paths[corner.y][corner.x] = true;
    CHECK(!city_validate_layout(city,&town) && !city_sync_story(city,&town));
    town.paths[corner.y][corner.x] = false;
    CHECK(city_sync_story(city,&town));
    footprint(city,shop,0,id);
    const CityBranch *b = city_location(city,id);
    CHECK(!city_branches_step(city,14,false));
    for (int facing = 1; facing <= 3; ++facing) {
        CHECK(city_branch_move(city,&town,id,shop,facing));
        CHECK(b->construction == SECOND_GRILL_BUILD-14 && b->facing == facing);
        footprint(city,shop,facing,id);
        CHECK(city_at(city,corner) == (facing & 1 ? 0 : id));
    }
    // Cover one of the door steps occupied by an exiting fish.
    const CityHome *home = city_home(city,0);
    CHECK(home->phase == HOUSE_EXIT && home->cell.x == 2);
    CHECK(city_branch_move(city,&town,id,(Cell){2,3},0));
    CHECK(home->cell.x == 1 && home->next.x == 1 && city_houses_valid(city,&town));
    CHECK(!city_at(city,shop));

    CityQuote quote;
    CHECK(city_quote(city,(Cell){-1,0},&quote) && city_purchase(city,quote));
    for (int i = 0; i < CITY_CELLS; ++i) {
        Cell c = {-DAY_EDGE+i%DAY_EDGE,i/DAY_EDGE};
        if (!city_obstacle(city,c)) continue;
        CHECK(city_branch_check(city,&town,GRILL,c,0,id) == PLACE_OCCUPIED);
        CHECK(city_clear(city,c,0));
        day.outer_cleared = true;
    }
    Cell seam = {-1,4};
    CHECK(city_pave(city,seam,true) && !city_branch_move(city,&town,id,seam,2));
    CHECK(city_pave(city,seam,false) && city_branch_move(city,&town,id,seam,2));
    footprint(city,seam,2,id);
    CHECK(!city_pave(city,seam,true) && city_branches_valid(city,&town));
    city_houses_away(city,SECOND_GRILL_BUILD,true);
    CHECK(b->opening && city_branch_welcome(city,id) && branch_start(city,id,0,PATTY));
    day.jelly = 20;
    CHECK(branch_boost(city,id,5));
    int ticks = b->jobs[0].ticks, boost = b->boost, balance = day.kitchen.coins;
    CHECK(city_branch_move(city,&town,id,(Cell){-7,1},3));
    CHECK(b->jobs[0].ticks == ticks && b->boost == boost && day.kitchen.coins == balance);
    CityRecord r;
    CHECK(city_get(city,id,&r) && r.building.boost == boost && r.building.object.x == -7 &&
          !r.building.construction && r.building.facing == 3);
    city_street_step(city,3,true);
    CHECK(b->boost == boost-3 && b->jobs[0].ticks == ticks-120);
    city_houses_away(city,INT64_MAX,true);
    CHECK(!b->boost && b->jobs[0].food == PATTY && !b->jobs[0].ticks && !b->opening);
    CHECK(city_houses_valid(city,&town) && city_branches_valid(city,&town));
    city_free(city);
}

static void shared_work(void)
{
    for (int live = 0; live <= 1; ++live) {
        City *city = start();
        CHECK(city_begin_build(city,&day,&town,(Object){MARKET,29,1},0));
        CHECK(city_sync_story(city,&town));
        CHECK(!city_locations(city,FRUIT,false) && city_locations(city,FRUIT,true) == 1);
        CHECK(city_house_buy(city,&town,(Cell){17,5},1));
        CHECK(!city_work_slots(city,&day) && !city_branch_buy(city,&town,GRILL,2,shop,0));
        day.construction[MARKET_LOT] = 0;
        CityId id = city_branch_buy(city,&town,GRILL,2,shop,0);
        CHECK(id && !city_work_slots(city,&day) && !city_house_buy(city,&town,(Cell){12,5},1));
        CHECK(!city_begin_build(city,&day,&town,(Object){JUICE_BAR,32,1},0));
        CHECK(!city_start_clearing(city,&day,(Cell){6,6},0,CLAM,NULL));
        const CityBranch *b = city_location(city,id);
        CHECK(!city_work_queued(city,&day,&b->construction));
        // Simulate an older paid backlog. At 20x one worker spends 12
        // ticks on the market; the other spends 8 clearing and 3 building.
        day.construction[MARKET_LOT] = 12;
        day.clearing[0] = (ClearingJob){{6,6},0,CLAM,8};
        city->homes[5].construction = 3;
        CHECK(city_work_queued(city,&day,&b->construction));
        if (live) city_street_step(city,1,true);
        else city_houses_away(city,1,true);
        CHECK(b->construction == SECOND_GRILL_BUILD-9 && !city_home(city,5)->construction);
        CHECK(day.construction[MARKET_LOT] == 12 && day.clearing[0].ticks == 8);
        day_advance(&day,1,true);
        day_build_step(&day,20);
        CHECK(city_work_slots(city,&day) == 1 && !city_work_queued(city,&day,&b->construction));
        city_free(city);
    }
}

static void restore(void)
{
    City *city = start();
    CityId id = city_branch_buy(city,&town,GRILL,2,shop,0);
    CHECK(id == city_home(city,4)->fish+1);
    CityBranch b = *city_location(city,id);
    CHECK(city_house_buy(city,&town,(Cell){17,5},1) == id+1);
    CHECK(city->next_id == id+3 && city_houses_valid(city,&town) && city_branches_valid(city,&town));
    City *copy = city_import(&day,11);
    CHECK(copy);
    for (size_t i = 0; i < city_home_count(city); ++i)
        CHECK(city_house_restore(copy,&town,*city_home(city,i)));
    CityId next = copy->next_id;
    CHECK(next == id+3);
#define REJECT(field,value) do { \
    CityBranch bad = b; bad.field = (value); \
    CHECK(!city_branch_restore(copy,&town,bad) && !city_branch_count(copy) && copy->next_id == next); \
} while (0)
    REJECT(id,city_home(city,0)->id);
    REJECT(id,city_home(city,5)->fish);
    REJECT(id,1);
    REJECT(id,UINT64_MAX);
    REJECT(number,3);
    REJECT(number,INT_MAX);
    REJECT(number,INT_MIN);
    REJECT(station,FARM);
    REJECT(station,(Station)INT_MAX);
    REJECT(slots,3);
    REJECT(at,city_home(city,0)->at);
    REJECT(at,day.opening[0]);
    REJECT(facing,4);
    REJECT(construction,-1);
    REJECT(construction,SECOND_GRILL_BUILD+1);
    REJECT(opening,true);
    REJECT(boost,1);
    REJECT(jobs[0].food,PATTY);
#undef REJECT
    CHECK(city_branch_restore(copy,&town,b) && copy->next_id == next);
    CHECK(!city_branch_restore(copy,&town,b) && city_branch_count(copy) == 1);
    CHECK(city_houses_valid(copy,&town) && city_branches_valid(copy,&town));
    CHECK(!city_branch_move(copy,&town,id,(Cell){24,1},1));
    ++copy->next_id;
    CHECK(!city_houses_valid(copy,&town) && !city_branches_valid(copy,&town));
    --copy->next_id;
    copy->branches[0].id = city_home(copy,1)->fish;
    CHECK(!city_houses_valid(copy,&town) && !city_branches_valid(copy,&town));
    copy->branches[0] = b;
    CHECK(city_attach(copy,&day));
    CHECK(city_branch_move(copy,&town,id,(Cell){24,1},1));
    CHECK(city_houses_valid(copy,&town) && city_branches_valid(copy,&town));
    city_free(copy);
    city_free(city);
}

static City *shake_ready(void)
{
    City *city = start();
    for (int i = 0; i < 5; ++i) {
        if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
        CHECK(city_house_buy(city,&town,(Cell){1+i*4,5},1));
    }
    CivilianWish *wish = &city->homes[0].wish;
    wish->served = 50;
    wish->offer = 51;
    CHECK(city_occupied_homes(city) == 9 && city_served(city) == 50);
    CHECK(day_start(&day,0,FOOD_KELP) && day_production_step(&day,600*SIM_HZ,false));
    CHECK(city_original_collect(city,&day,0) && day.kelp_harvests == 1);
    place(KELPSHAKE);
    CHECK(city_sync_story(city,&town));
    CHECK(!city_branch_buy(city,&town,SHAKE_BAR,2,bar,0));
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    CHECK(city_occupied_homes(city) == 10);
    --wish->served;
    CHECK(!city_branch_buy(city,&town,SHAKE_BAR,2,bar,0));
    ++wish->served;
    day.construction[KELPSHAKE_LOT] = 1;
    CHECK(!city_locations(city,SHAKE_BAR,false) && city_locations(city,SHAKE_BAR,true) == 1);
    CHECK(!city_branch_buy(city,&town,SHAKE_BAR,2,bar,0));
    day.construction[KELPSHAKE_LOT] = 0;
    int coins = day.kitchen.coins;
    day.kitchen.coins = 2499;
    CHECK(!city_branch_buy(city,&town,SHAKE_BAR,2,bar,0) && day.kitchen.coins == 2499);
    day.kitchen.coins = coins;
    FirstDay before = day;
    CHECK(city_branch_check(city,&town,SHAKE_BAR,bar,3,0) == PLACE_OK);
    CHECK(!city_branch_buy(city,&town,SHAKE_BAR,3,bar,0));
    CHECK(!memcmp(&before,&day,sizeof day) && !city_branch_count(city) && day_valid(&day));
    return city;
}

static void restore_sites(City *city)
{
    // Both signs of each assignment stay out of the embedded Story image.
    uint8_t data[DAY_SAVE_BYTES];
    FirstDay plain;
    for (size_t i = 0; i < 2; ++i) {
        const CityBranch *site = city_branch(city,i);
        int owner = branch_target(site->station,site->number);
        for (int sign = -1; sign <= 1; sign += 2) {
            day.builder = sign*owner;
            size_t bytes = day_encode(&day,data);
            CHECK(bytes && day_decode(&plain,data,bytes) && day.builder == sign*owner);
            CHECK(!branch_sites_any(plain.branch_sites) && !plain.builder);
        }
    }
    day.builder = 0;
    City *copy = city_import(&plain,11);
    CHECK(copy);
    for (size_t i = 0; i < city_home_count(city); ++i)
        CHECK(city_house_restore(copy,&town,*city_home(city,i)));
    CityBranch a = *city_branch(city,0), b = *city_branch(city,1), bad = b;
    if (b.number == 3) CHECK(!city_branch_restore(copy,&town,b));
    CHECK(city_branch_restore(copy,&town,a));
    bad.station = a.station;
    bad.number = a.number;
    bad.construction = 1;
    CHECK(!city_branch_restore(copy,&town,bad));
    bad = b;
    bad.id = a.id;
    CHECK(!city_branch_restore(copy,&town,bad));
    bad.id = a.id+2; // The interleaved household's fish.
    CHECK(!city_branch_restore(copy,&town,bad));
    if (b.number == 3) {
        bad = b;
        bad.construction = 0;
        bad.opening = true;
        CHECK(!city_branch_restore(copy,&town,bad));
        --copy->homes[0].wish.served;
        CHECK(!city_branch_restore(copy,&town,b));
        ++copy->homes[0].wish.served;
    }
    CHECK(city_branch_restore(copy,&town,b) && copy->next_id == city->next_id);
    CHECK(city_branches_valid(copy,&town) && city_houses_valid(copy,&town));
    CHECK(branch_sites_equal(copy->story->branch_sites,day.branch_sites));
    CHECK(branch_building(copy->story,a.station) && branch_building(copy->story,b.station));
    city_free(copy);
}

static void two_sites(bool shake_first)
{
    City *city = shake_ready();
    Station first = shake_first ? SHAKE_BAR : GRILL, last = shake_first ? GRILL : SHAKE_BAR;
    Cell a = shake_first ? bar : shop, b = shake_first ? shop : bar;
    int coins = day.kitchen.coins;
    CityId one = city_branch_buy(city,&town,first,2,a,0);
    CHECK(one && city_second(city,first)->id == one && !city_second(city,last));
    CHECK(day.kitchen.coins == coins-branch_price(first));
    CHECK(branch_building(&day,SHAKE_BAR) == shake_first && branch_building(&day,GRILL) != shake_first);
    CHECK(!city_branch_buy(city,&town,first,2,b,0));
    CHECK(city_house_buy(city,&town,(Cell){20,5},1) == one+1);
    CHECK(!city_work_slots(city,&day) && !city_branch_buy(city,&town,last,2,b,0));
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    CityId two = city_branch_buy(city,&town,last,2,b,0);
    CHECK(two == one+3 && day.kitchen.coins == coins-7500-HOUSE_PRICE);
    CHECK(city_branch_count(city) == 2 && branch_building(&day,GRILL) && branch_building(&day,SHAKE_BAR));
    CHECK(!city_work_slots(city,&day) && !city_house_buy(city,&town,(Cell){33,5},1));
    CHECK(!city_begin_build(city,&day,&town,(Object){MARKET,33,1},0));
    CHECK(!city_start_clearing(city,&day,(Cell){6,6},0,CLAM,NULL));
    const CityBranch *grill = city_second(city,GRILL), *shake = city_second(city,SHAKE_BAR);
    CHECK(grill && shake && shake->slots == 2 && !shake->opening);
    CHECK(city_locations(city,SHAKE_BAR,true) == 2 && city_locations(city,SHAKE_BAR,false) == 1);
    CHECK(city_slots(city,&day,SHAKE_BAR) == 2 && !branch_start(city,shake->id,0,KELP_SHAKE));
    CHECK(!city_branch_move(city,&town,shake->id,shop,2));
    CHECK(city_branch_check(city,&town,GRILL,bar,0,shake->id) == PLACE_INVALID);
    restore_sites(city);

    // A previous paid job queues only the later branch. Its worker becomes
    // available partway through this 20x step.
    day.clearing[0] = (ClearingJob){{0,8},0,CLAM,8};
    CHECK(!city_work_queued(city,&day,&city_branch(city,0)->construction));
    CHECK(city_work_queued(city,&day,&city_branch(city,1)->construction) && !city_send_builder(city,two));
    city_houses_away(city,1,true);
    CHECK(city_branch(city,0)->construction == branch_duration(first)-HOUSE_BUILD-20);
    CHECK(city_branch(city,1)->construction == branch_duration(last)-12);
    day.clearing[0] = (ClearingJob){0};
    CHECK(city_send_builder(city,shake->id) && day.builder == -SHAKE_BUILDER);
    CHECK(!city_send_builder(city,grill->id) && !day_work_start(&day,PATRICK));
    branch_site_set(&day.branch_sites,SHAKE_BAR,2,false);
    CHECK(!work_valid(&day) && !city_branches_valid(city,&town));
    branch_site_set(&day.branch_sites,SHAKE_BAR,2,true);
    day.builder = SHAKE_BUILDER;
    CHECK(city_branch_move(city,&town,grill->id,shop,2) && day.builder == SHAKE_BUILDER);
    int g = grill->construction, s = shake->construction;
    city_street_step(city,1,true);
    CHECK(grill->construction == g-20 && shake->construction == s-40);
    CityQuote quote;
    CHECK(city_quote(city,(Cell){-1,0},&quote) && city_purchase(city,quote));
    Cell seam = {-2,3};
    for (int x = -2; x < 0; ++x)
        for (int y = 3; y < 6; ++y)
            if (city_obstacle(city,(Cell){x,y})) {
                CHECK(city_clear(city,(Cell){x,y},0));
                day.outer_cleared = true;
            }
    CHECK(city_branch_move(city,&town,shake->id,seam,3) && day.builder == -SHAKE_BUILDER);
    CHECK(city_at(city,(Cell){0,5}) == shake->id && !city_at(city,bar));
    CHECK(!city_branches_step(city,1,false) && shake->construction == s-41);
    day.builder = 0; // Recall Patrick. Both paid sites continue.
    CHECK(city_send_builder(city,two) && day.builder == -branch_builder(last));
    day.builder = branch_builder(last);
    int cost = branch_skip_cost(city_location(city,one));
    day.jelly = cost-1;
    CHECK(!city_branch_finish(city,one,cost));
    ++day.jelly;
    CHECK(!city_branch_finish(city,one,cost-1) && city_branch_finish(city,one,cost));
    CHECK(!day.jelly && !city_branch_finish(city,one,cost) && day.builder == branch_builder(last));
    CHECK(branch_building(&day,GRILL) == shake_first && branch_building(&day,SHAKE_BAR) != shake_first &&
          city_work_slots(city,&day) == 1);
    int wait = (city_location(city,two)->construction+1)/2;
    CHECK(!city_branches_step(city,wait-1,false) && city_branches_step(city,1,false));
    CHECK(!day.builder && !branch_sites_any(day.branch_sites) && city_work_slots(city,&day) == 2);
    CHECK(grill->opening && !shake->opening && !city_branch_welcome(city,shake->id));
    CHECK(city_slots(city,&day,SHAKE_BAR) == 4 && city_locations(city,SHAKE_BAR,false) == 2);
    CHECK(branch_start(city,shake->id,0,KELP_SHAKE) && !day_start(&day,job_slot(SHAKE_BAR,0),KELP_SHAKE));
    CHECK(!branch_start(city,grill->id,0,PATTY) && city_branch_welcome(city,grill->id));
    CHECK(city_branches_valid(city,&town) && day_valid(&day));
    ++day.kitchen.stock[FOOD_KELP];
    CHECK(day_valid(&day) && !city_branches_valid(city,&town));
    --day.kitchen.stock[FOOD_KELP];
    city_houses_away(city,180*SIM_HZ,false);
    CHECK(branch_collect(city,shake->id,0) && day.shakes_made == 1);
    CHECK(day_valid(&day) && city_branches_valid(city,&town) && city_houses_valid(city,&town));
    city_free(city);
}

static void original_gift_shops(void)
{
    place(FLOWER_SHOP);
    place(FLOWER_POT);
    place(PERFUME_SHOP);
}

// Leave the fifteenth house under construction at 100 civilian meals.
static void start_fifteenth_house(City *city)
{
    for (int i = 0; i < 5; ++i) {
        if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
        CHECK(city_house_buy(city,&town,(Cell){3+i*4,1},1));
    }
    CivilianWish *wish = &city->homes[0].wish;
    wish->served = 100;
    wish->offer = 101;
    CHECK(city_occupied_homes(city) == 14 && city_served(city) == 100);
}

static void fill_houses(City *city, size_t count)
{
    int width = city_owned(city,(Cell){TOWN_SIZE,TOWN_SIZE-1}) ? TOWN_SIZE+DAY_EDGE : TOWN_SIZE;
    if (city_owned(city,(Cell){width,TOWN_SIZE-1})) width += DAY_EDGE;
    for (int y = TOWN_SIZE-3; y >= DAY_EDGE && city_home_count(city) < count; --y)
        for (int x = 0; x < width && city_home_count(city) < count; ++x) {
            Cell at = {x,y};
            if (city_house_check(city,&town,at,1,0) != PLACE_OK) continue;
            if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
            CHECK(city_house_buy(city,&town,at,1));
        }
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    CHECK(city_occupied_homes(city) == count);
}

static City *near_third(void)
{
    City *city = shake_ready();
    place(MARKET);
    place(JUICE_BAR);
    place(ICE_CREAM);
    original_gift_shops();
    CHECK(city_sync_story(city,&town));
    start_fifteenth_house(city);
    fill_houses(city,24);
    CivilianWish *wish = &city->homes[1].wish;
    wish->served = 100;
    wish->offer = 101;
    wish->previous = wish->food;
    CHECK(city_wish_valid(&day,city_home(city,1)) && city_served(city) == 200);
    return city;
}

static void paired_grill_sites(int assigned)
{
    City *city = near_third();
    CityId two = city_branch_buy(city,&town,GRILL,2,shop,0);
    CHECK(two && city_work_slots(city,&day) == 1 && !city_branch_buy(city,&town,GRILL,3,bar,0));
    fill_houses(city,25);
    CHECK(city_occupied_homes(city) == 25 && city_served(city) == 200);
    int coins = day.kitchen.coins;
    --city->homes[1].wish.served;
    CHECK(!city_branch_buy(city,&town,GRILL,3,bar,0));
    ++city->homes[1].wish.served;
    uint32_t stamps = day.stamps;
    day.stamps = 0;
    CHECK(!city_branch_buy(city,&town,GRILL,3,bar,0));
    day.stamps = stamps;
    day.construction[PINEAPPLE_LOT] = 1;
    CHECK(!city_branch_buy(city,&town,GRILL,3,bar,0));
    day.construction[PINEAPPLE_LOT] = 0;
    CHECK(!city_branch_buy(city,&town,GRILL,2,bar,0) && day.kitchen.coins == coins);
    day.kitchen.coins = SECOND_GRILL_PRICE-1;
    CHECK(!city_branch_buy(city,&town,GRILL,3,bar,0));
    day.kitchen.coins = coins;
    CityId three = city_branch_buy(city,&town,GRILL,3,bar,0);
    CHECK(three == two+3 && day.kitchen.coins == coins-SECOND_GRILL_PRICE);
    CHECK(!city_work_slots(city,&day) && !city_branch_buy(city,&town,SHAKE_BAR,2,(Cell){32,4},0));
    CHECK(city_locations(city,GRILL,true) == 3 && city_locations(city,GRILL,false) == 1);
    CHECK(city_second(city,GRILL) == city_numbered(city,GRILL,2) && city_numbered(city,GRILL,3)->id == three);
    CHECK(!city_numbered(city,GRILL,1) && !city_numbered(city,GRILL,4));
    restore_sites(city);

    const CityBranch *a = city_numbered(city,GRILL,assigned), *b = city_numbered(city,GRILL,5-assigned);
    BranchSites mine = branch_site_bit(GRILL,a->number), both = mine;
    branch_site_set(&both,GRILL,b->number,true);
    CHECK(branch_sites_equal(day.branch_sites,both));
    // A paid clearing job holds the second worker for eight production ticks.
    day.clearing[0] = (ClearingJob){{0,8},0,CLAM,8};
    CHECK(!city_send_builder(city,three));
    city_houses_away(city,1,true);
    CHECK(city_location(city,two)->construction == SECOND_GRILL_BUILD-HOUSE_BUILD-20);
    CHECK(city_location(city,three)->construction == SECOND_GRILL_BUILD-12);
    day.clearing[0] = (ClearingJob){0};
    int target = branch_target(GRILL,assigned);
    branch_site_set(&day.branch_sites,GRILL,a->number,false);
    CHECK(!city_send_builder(city,a->id));
    day.branch_sites = both;
    CHECK(city_send_builder(city,a->id) && day.builder == -target && !city_send_builder(city,b->id));
    branch_site_set(&day.branch_sites,GRILL,a->number,false);
    CHECK(branch_building(&day,GRILL) && !work_valid(&day) && !city_branches_valid(city,&town));
    day.branch_sites = both;
    day.builder = target;
    CHECK(work_valid(&day) && city_branch_move(city,&town,b->id,b->at,1) && day.builder == target);
    int x = a->construction, y = b->construction;
    city_street_step(city,1,true);
    CHECK(a->construction == x-40 && b->construction == y-20);
    CHECK(city_branch_move(city,&town,a->id,a->at,1) && day.builder == -target);
    int cost = branch_skip_cost(b);
    CHECK(!city_branch_finish(city,b->id,cost+1) && city_branch_finish(city,b->id,cost));
    CHECK(day.builder == -target && branch_sites_equal(day.branch_sites,mine) && branch_building(&day,GRILL));
    CHECK(b->opening == (b->number == 2) && city_locations(city,GRILL,false) == 2);
    if (b->number == 3) CHECK(branch_start(city,three,0,PATTY));
    CHECK(city_branches_valid(city,&town) && day_valid(&day));
    day.builder = target;
    city_houses_away(city,(a->construction+1)/2,false);
    CHECK(!day.builder && !branch_sites_any(day.branch_sites) && !branch_building(&day,GRILL));
    CHECK(city_second(city,GRILL)->opening && !city_numbered(city,GRILL,3)->opening);
    CHECK(!city_branch_welcome(city,three) && city_branch_welcome(city,two));
    CHECK(city_branches_valid(city,&town) && day_valid(&day));
    city_free(city);
}

static Cell vacant_site(const City *city, Station s, int facing, CityId moving)
{
    const CityBranch *b = moving ? city_location(city,moving) : NULL;
    int width = city_owned(city,(Cell){TOWN_SIZE,0}) ? TOWN_SIZE+DAY_EDGE : TOWN_SIZE;
    if (city_owned(city,(Cell){width,0})) width += DAY_EDGE;
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < width; ++x) {
            if (b && b->at.x == x && b->at.y == y) continue;
            if (city_branch_check(city,&town,s,(Cell){x,y},facing,moving) == PLACE_OK) return (Cell){x,y};
        }
    CHECK(false);
    return (Cell){0};
}

static Cell available_site(const City *city, Station s)
{
    return vacant_site(city,s,0,0);
}

static void purchase_order(void)
{
    City *city = near_third();
    fill_houses(city,45);
    city->homes[0].wish.served += 200;
    city->homes[0].wish.offer += 200;
    CHECK(city_allowance(city_progress(city),GRILL) == 5);
    CityId two = city_branch_buy(city,&town,GRILL,2,shop,0);
    CHECK(two && city_branch_buy(city,&town,SHAKE_BAR,2,bar,0) == two+1);
    city_houses_away(city,SECOND_SHAKE_BUILD,false);
    CHECK(city_branch_welcome(city,two));
    Cell third_site = available_site(city,GRILL);
    CityId three = city_branch_buy(city,&town,GRILL,3,third_site,0);
    CHECK(three == two+2 && city_branch_move(city,&town,two,available_site(city,GRILL),0));
    CityId four = city_branch_buy(city,&town,GRILL,4,shop,0);
    CHECK(four == three+1 && city_branch_move(city,&town,three,third_site,2));
    city_houses_away(city,SECOND_GRILL_BUILD,false);
    CHECK(!branch_sites_any(day.branch_sites) && city_branches_valid(city,&town));

    // All four records are open. Swapping the last two numbers preserves the set.
    CityBranch *third = &city->branches[2], *fourth = &city->branches[3];
    third->number = 4;
    fourth->number = 3;
    CHECK(!city_branches_valid(city,&town) && !city_branch_move(city,&town,three,third_site,0));
    fourth->number = 4;
    third->number = 2;
    CHECK(!city_branches_valid(city,&town));
    third->number = 3;
    CHECK(city_branches_valid(city,&town));

    City *copy = city_import(&day,11);
    CHECK(copy);
    for (size_t i = 0; i < city_home_count(city); ++i)
        CHECK(city_house_restore(copy,&town,*city_home(city,i)));
    CHECK(city_branch_restore(copy,&town,*city_branch(city,0)));
    CHECK(city_branch_restore(copy,&town,*city_branch(city,1)));
    CHECK(!city_branch_restore(copy,&town,*fourth)); // Missing number 3.
    CHECK(city_branch_restore(copy,&town,*third));
    CityBranch fifth = *fourth;
    fifth.id = city->next_id;
    fifth.number = 5;
    fifth.at = available_site(city,GRILL);
    CHECK(!city_branch_restore(copy,&town,fifth)); // Missing number 4.
    CHECK(city_branch_restore(copy,&town,*fourth) && city_branch_restore(copy,&town,fifth));
    CHECK(city_branches_valid(copy,&town) && city_at(copy,shop) == four);
    CHECK(city_numbered(copy,GRILL,2) == city_location(copy,two));
    CHECK(city_numbered(copy,GRILL,5) == city_location(copy,fifth.id));
    CHECK(city_branch_buy(city,&town,GRILL,5,fifth.at,0) == fifth.id);
    CityBranch extra = fifth;
    extra.id = copy->next_id;
    extra.number = BRANCH_LIMIT+1;
    extra.at = (Cell){29,4};
    CHECK(city_branch_check(city,&town,GRILL,extra.at,0,four) == PLACE_OK);
    CHECK(!city_branch_restore(copy,&town,extra));
    CHECK(copy->next_id == city->next_id);
    city_free(copy);
    city_free(city);
}

static City *four_per_chain(void)
{
    City *city = near_third();
    fill_houses(city,25);
    day.jelly = 500;
    day.kitchen.stock[APPLE] = 4;
    day.kitchen.stock[SEA_FLOWER] = 7;
    day.kitchen.stock[CUP_CORAL] = 2;
    for (int s = 0; s < STATION_COUNT; ++s) {
        if (!branch_price(s)) continue;
        int coins = day.kitchen.coins, base = day_slots(&day,s);
        Cell at = available_site(city,s);
        CHECK(!city_branch_buy(city,&town,s,3,at,0));
        CityId two = city_branch_buy(city,&town,s,2,at,0);
        Cell next = available_site(city,s);
        CityId three = city_branch_buy(city,&town,s,3,next,0);
        CHECK(two && three == two+1 && day.kitchen.coins == coins-2*branch_price(s));
        const CityBranch *b = city_numbered(city,s,3);
        CHECK(b && b->id == three && b->construction == branch_duration(s) && b->slots == branch_slots(s));
        BranchSites pair = branch_site_bit(s,2);
        branch_site_set(&pair,s,3,true);
        CHECK(branch_sites_equal(day.branch_sites,pair));
        CHECK(city_slots(city,&day,s) == base && !branch_boost(city,three,5));
        CHECK(!branch_add_freezer(city,three,1) && !branch_add_gift_slot(city,three,s,1));
        CHECK(city_send_builder(city,three) && day.builder == -branch_target(s,3) && day_valid(&day));
        CHECK(!city_branch_move(city,&town,three,at,0) && city_branches_valid(city,&town));
        city_houses_away(city,branch_duration(s),false);
        CHECK(!day.builder && !branch_sites_any(day.branch_sites) && !b->opening && city_locations(city,s,false) == 3);
        CHECK(city_slots(city,&day,s) == base+2*branch_slots(s));
        CHECK(city_branch_check(city,&town,s,at,0,0) == PLACE_INVALID && !city_branch_buy(city,&town,s,4,at,0));
        if (s == GRILL) CHECK(city_branch_welcome(city,two));
        if (s == FREEZER || s == FLORIST || s == PERFUMERY) {
            int limit = s == FREEZER ? FREEZER_COUNT : GIFT_SLOTS;
            CityBranch *last = &city->branches[city->branch_count-1];
            last->number = 2; // The ID and slot count still match, but the address is a duplicate.
            CHECK(!city_branches_valid(city,&town) && !city_branch_move(city,&town,three,next,1));
            CHECK(!branch_add_freezer(city,three,1) && !branch_add_gift_slot(city,three,s,1));
            last->number = 3;
            for (int i = 1; i < limit; ++i) {
                CHECK(s == FREEZER ? branch_add_freezer(city,three,i) : branch_add_gift_slot(city,three,s,i));
                CHECK(!branch_add_freezer(city,three,i) && !branch_add_gift_slot(city,three,s,i));
            }
            CHECK(!branch_add_freezer(city,three,limit) && !branch_add_gift_slot(city,three,s,limit));
            CHECK(b->slots == limit && city_second(city,s)->slots == 1 && day_slots(&day,s) == 1);
            CHECK(city_stock_limit(city,&day,shops[s].food) == 50);
        }
        CHECK(branch_start(city,three,b->slots-1,shops[s].food));
        CHECK(city_branches_valid(city,&town) && day_valid(&day));
    }
    CHECK(city_branch_count(city) == 16 && day.jelly == 50);
    CHECK(city_branches_step(city,1800*SIM_HZ,false));
    for (size_t i = 0; i < city_branch_count(city); ++i) {
        const CityBranch *b = city_branch(city,i);
        if (b->number == 3) CHECK(branch_collect(city,b->id,b->slots-1));
    }
    // Both goals must be met before buying a fourth location.
    fill_houses(city,34);
    city->homes[0].wish.served += 100;
    city->homes[0].wish.offer += 100;
    CHECK(city_served(city) == 300 && city_allowance(city_progress(city),GRILL) == 3);
    fill_houses(city,35);
    int balance = day.kitchen.coins;
    for (int s = 0; s < STATION_COUNT; ++s) {
        if (!branch_price(s)) continue;
        CHECK(city_allowance(city_progress(city),s) == 4);
        Cell at = available_site(city,s);
        CityId next = city->next_id;
        --city->homes[0].wish.served;
        CHECK(!city_branch_buy(city,&town,s,4,at,0));
        ++city->homes[0].wish.served;
        city->homes[34].construction = 1;
        CHECK(!city_branch_buy(city,&town,s,4,at,0));
        city->homes[34].construction = 0;
        CHECK(city->next_id == next && day.kitchen.coins == balance);
        CHECK(city_branch_buy(city,&town,s,4,at,0) == next);
        balance -= branch_price(s);
        const CityBranch *b = city_location(city,next);
        CHECK(b == city_numbered(city,s,4) && b->slots == branch_slots(s));
        CHECK(branch_sites_equal(day.branch_sites,branch_site_bit(s,4)) && b->construction == branch_duration(s));
        CHECK(city_branch_check(city,&town,s,at,0,0) == PLACE_INVALID);
        CHECK(!city_branch_buy(city,&town,s,4,at,0) && day.kitchen.coins == balance);
        CHECK(city_send_builder(city,next) && day.builder == -branch_target(s,4) && work_valid(&day));
        day.builder = -day.builder;
        city_houses_away(city,branch_duration(s)/2,false);
        CHECK(!day.builder && !branch_sites_any(day.branch_sites) && !b->construction && !b->opening);
        CHECK(city_locations(city,s,false) == 4 && !city_branch_welcome(city,next));
    }
    CHECK(city_branch_count(city) == 24);
    CHECK(city_branches_valid(city,&town) && day_valid(&day) && city_houses_valid(city,&town));
    return city;
}

// Any pair at the shared 15-home, 100-meal milestone can be the first two branches.
static City *shop_pair(Station first, Station second)
{
    City *city = shake_ready();
    place(MARKET);
    place(LEMON_TREE);
    place(LIME_TREE);
    place(JUICE_BAR);
    place(ICE_CREAM);
    if (first == PERFUMERY || second == PERFUMERY) original_gift_shops();
    else if (first == FLORIST || second == FLORIST) place(FLOWER_SHOP);
    CHECK(city_sync_story(city,&town));
    Cell a = shops[first].at, b = shops[second].at;
    start_fifteenth_house(city);
    CHECK(!city_branch_buy(city,&town,first,2,a,0));
    CHECK(!city_branch_buy(city,&town,second,2,b,0));
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    CHECK(city_occupied_homes(city) == 15);
    CivilianWish *wish = &city->homes[0].wish;
    --wish->served;
    CHECK(!city_branch_buy(city,&town,first,2,a,0));
    CHECK(!city_branch_buy(city,&town,second,2,b,0));
    ++wish->served;

    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    int lot = shops[first].lot, total = branch_price(first)+branch_price(second);
    day.construction[lot] = 1;
    CHECK(!city_branch_buy(city,&town,first,2,a,0));
    CHECK(city_branch_check(city,&town,second,b,0,0) == PLACE_OK);
    day.construction[lot] = 0;
    day.kitchen.coins = branch_price(first)-1;
    CHECK(!city_branch_buy(city,&town,first,2,a,0) && day.kitchen.coins == branch_price(first)-1);
    day.kitchen.coins = coins;
    CHECK(!city_branch_buy(city,&town,first,3,a,0));
    CityId one = city_branch_buy(city,&town,first,2,a,0);
    CHECK(one && day.kitchen.coins == coins-branch_price(first) && city_branch_count(city) == 1);
    CHECK(branch_building(&day,first) && !branch_building(&day,second));
    CHECK(!city_branch_buy(city,&town,first,2,b,0) && city_send_builder(city,one));
    CityId two = city_branch_buy(city,&town,second,2,b,0);
    CHECK(two == one+1 && day.kitchen.coins == coins-total && day.builder == -branch_builder(first));
    BranchSites pair = branch_site_bit(first,2);
    branch_site_set(&pair,second,2,true);
    CHECK(branch_sites_equal(day.branch_sites,pair));
    CHECK(!city_work_slots(city,&day) && !city_branch_buy(city,&town,GRILL,2,shop,0));
    CHECK(!city_send_builder(city,two) && !city_send_builder(city,one) && !day_work_start(&day,PATRICK));
    day.jelly = 100;
    CHECK(!branch_boost(city,one,5) && !branch_start(city,one,0,shops[first].food));
    CHECK(city_slots(city,&day,first) == day_slots(&day,first));
    CHECK(city_slots(city,&day,second) == day_slots(&day,second));
    for (size_t i = 0; i < city_branch_count(city); ++i) {
        CityBranch site = *city_branch(city,i);
        if (site.station == FREEZER) CHECK(!branch_add_freezer(city,site.id,1));
        else if (site.station == FLORIST || site.station == PERFUMERY)
            CHECK(!branch_add_gift_slot(city,site.id,site.station,1));
        else continue;
        site.slots = 2;
        CHECK(!city_branch_jobs_valid(city,&site) && day.jelly == 100);
    }
    CHECK(city_branches_valid(city,&town) && day_valid(&day));
    const CityBranch *left = city_location(city,one), *right = city_location(city,two);
    CHECK(left == city_second(city,first) && right == city_second(city,second));
    CHECK(left->slots == branch_slots(first) && right->slots == branch_slots(second));
    CHECK(!city_branches_step(city,1,true) && left->construction == branch_duration(first)-20);
    day.builder = branch_builder(first);
    CHECK(city_branch_move(city,&town,two,b,1) && day.builder == branch_builder(first));
    city_houses_away(city,1,true);
    CHECK(left->construction == branch_duration(first)-60 && right->construction == branch_duration(second)-40);
    int facing = catalog_rotatable(chain_kind(first)) ? 2 : 1;
    CHECK(city_branch_move(city,&town,one,a,facing) && day.builder == -branch_builder(first));
    CHECK(city_at(city,a) == one && city_at(city,b) == two && day.kitchen.coins == coins-total);
    CHECK(!city_branch_move(city,&town,one,b,0));

    // The branch record owns both the site and Patrick's assignment.
    uint8_t bytes[DAY_SAVE_BYTES];
    FirstDay plain;
    size_t size = day_encode(&day,bytes);
    CHECK(size && day_decode(&plain,bytes,size) && !plain.builder && !branch_sites_any(plain.branch_sites));
    day.builder = INT_MIN;
    CHECK(!work_valid(&day));
    day.builder = branch_builder(first);
    BranchSites active = day.branch_sites;
    day.branch_sites = (BranchSites){0};
    CHECK(!work_valid(&day) && !city_branches_valid(city,&town));
    day.branch_sites = active;
    CHECK(day_valid(&day) && city_branches_valid(city,&town));
    int cost = branch_skip_cost(right), jelly = day.jelly;
    CHECK(cost == shops[second].skip && city_branch_finish(city,two,cost));
    CHECK(!city_branch_finish(city,two,cost) && !city_branch_welcome(city,two) && !right->opening);
    CHECK(day.builder == branch_builder(first) && !branch_building(&day,second));
    CHECK(city_work_slots(city,&day) == 1 && day.jelly == jelly-cost);
    city_houses_away(city,left->construction/2-1,false);
    CHECK(left->construction == 2 && branch_building(&day,first));
    CHECK(city_branches_step(city,1,false) && !left->opening && !city_branch_welcome(city,one));
    CHECK(!day.builder && !branch_sites_any(day.branch_sites) && !city_send_builder(city,one));
    CHECK(!city_branches_step(city,1,false) && city_work_slots(city,&day) == 2);
    CHECK(day.kitchen.coins == coins-total && day.kitchen.xp == xp && day.jelly == jelly-cost);
    CHECK(city_branches_valid(city,&town) && city_houses_valid(city,&town) && day_valid(&day));
    return city;
}

static void eight_shops(void)
{
    City *city = shop_pair(FRUIT,OVEN);
    CityId grill = city_branch_buy(city,&town,GRILL,2,shop,0);
    CityId shake = city_branch_buy(city,&town,SHAKE_BAR,2,bar,0);
    CHECK(grill && shake == grill+1 && city_branch_count(city) == 4);
    CHECK(city_send_builder(city,grill) && !city_send_builder(city,shake));
    CHECK(branch_building(&day,GRILL) && branch_building(&day,SHAKE_BAR));
    CHECK(!branch_building(&day,OVEN) && !branch_building(&day,FRUIT));
    CHECK(city_branches_valid(city,&town) && day_valid(&day));
    CHECK(branch_start(city,city_second(city,OVEN)->id,2,TOAST));
    CHECK(branch_start(city,city_second(city,FRUIT)->id,1,APPLE));
    city_houses_away(city,SECOND_SHAKE_BUILD,false);
    CHECK(!day.builder && city_branch_welcome(city,grill) && !city_branch_welcome(city,shake));
    CHECK(branch_start(city,grill,0,PATTY) && branch_start(city,shake,1,KELP_SHAKE));
    CHECK(day_add_freezer(&day));
    CityId juice = city_branch_buy(city,&town,JUICER,2,shops[JUICER].at,0);
    CityId ice = city_branch_buy(city,&town,FREEZER,2,shops[FREEZER].at,0);
    CHECK(juice && ice == juice+1 && city_branch_count(city) == 6);
    CHECK(!counter_location(city,COUNTER_JUICE_2) && !counter_location(city,COUNTER_ICE_2));
    city_houses_away(city,SECOND_ICE_BUILD,false);
    CHECK(counter_location(city,COUNTER_JUICE_2) == juice && counter_location(city,COUNTER_ICE_2) == ice);
    original_gift_shops();
    CHECK(city_sync_story(city,&town));
    CityId flower = city_branch_buy(city,&town,FLORIST,2,shops[FLORIST].at,0);
    CityId perfume = city_branch_buy(city,&town,PERFUMERY,2,shops[PERFUMERY].at,0);
    CHECK(flower == ice+1 && perfume == flower+1 && city_branch_count(city) == 8);
    city_houses_away(city,SECOND_FLOWER_BUILD,false);
    CHECK(!branch_add_gift_slot(city,ice,FREEZER,1) && !branch_add_gift_slot(city,ice,FLORIST,1));
    CHECK(branch_add_gift_slot(city,flower,FLORIST,1));
    day.kitchen.stock[SEA_FLOWER] = 7;
    day.kitchen.stock[CUP_CORAL] = 2;
    CHECK(branch_start(city,flower,1,BOUQUET) && branch_start(city,perfume,0,CAPSIZE));
    CHECK(day_slots(&day,FREEZER) == 2 && city_location(city,ice)->slots == 1);
    CHECK(branch_add_freezer(city,ice,1) && branch_start(city,ice,1,SEA_SALT));
    day.kitchen.stock[APPLE] = 4;
    CHECK(branch_start(city,juice,1,APPLE_JUICE));

    day.jelly = 100;
    City *copy = city_import(&day,11);
    CHECK(copy);
    for (size_t i = 0; i < city_home_count(city); ++i)
        CHECK(city_house_restore(copy,&town,*city_home(city,i)));
    for (size_t i = 0; i < city_branch_count(city); ++i) {
        CityBranch branch = *city_branch(city,i);
        CHECK(city_branch_restore(copy,&town,branch) && !city_branch_restore(copy,&town,branch));
        CHECK(city_second(copy,branch.station)->id == branch.id && city_at(copy,branch.at) == branch.id);
    }
    CHECK(city_branches_valid(copy,&town) && city_houses_valid(copy,&town) && copy->next_id == city->next_id);
    CHECK(!branch_add_freezer(copy,ice,2) && !branch_add_gift_slot(copy,perfume,PERFUMERY,1));
    CHECK(city_attach(copy,&day));
    CHECK(branch_collect(copy,city_second(copy,FRUIT)->id,1));
    CHECK(branch_collect(copy,city_second(copy,OVEN)->id,2));
    CHECK(branch_collect(copy,grill,0) && branch_collect(copy,shake,1));
    CHECK(!branch_collect(copy,juice,1) && !branch_collect(copy,ice,1));
    CHECK(city_branches_step(copy,300*SIM_HZ,false));
    CHECK(branch_collect(copy,juice,1) && branch_collect(copy,ice,1));
    CHECK(counter_change(copy,COUNTER_JUICE_2,APPLE_JUICE,1) && counter_change(copy,COUNTER_ICE_2,SEA_SALT,1));
    CHECK(!branch_collect(copy,flower,1) && !branch_collect(copy,perfume,0));
    CHECK(city_branches_step(copy,1500*SIM_HZ,false));
    CHECK(branch_collect(copy,flower,1) && branch_collect(copy,perfume,0));
    CHECK(!counter_index(FLORIST,2) && !counter_index(PERFUMERY,2));
    CHECK(!counter_food(&day,BOUQUET) && !counter_food(&day,CAPSIZE) && city_served(copy) == 100);
    CHECK(counters_valid(copy) && city_branches_valid(copy,&town));
    city_free(copy);
    city_free(city);
}

static void before_first_pot(void)
{
    City *city = shop_pair(FLORIST,OVEN);
    CityBranch flower = *city_second(city,FLORIST);
    CHECK(day_recipe(&day,BOUQUET) && !city_slots(city,&day,POTS));
    CHECK(!city_branch_buy(city,&town,PERFUMERY,2,shops[PERFUMERY].at,0));
    CHECK(!city_branch_buy(city,&town,POTS,2,bar,0));

    // The branch can open first, but even a ready bouquet needs a pot in the saved town.
    City *copy = city_import(&day,11);
    CHECK(copy);
    for (size_t i = 0; i < city_home_count(city); ++i)
        CHECK(city_house_restore(copy,&town,*city_home(city,i)));
    CityBranch bad = flower;
    for (int ticks = 0; ticks <= 1; ++ticks) {
        bad.jobs[0] = (Job){BOUQUET,ticks};
        CHECK(!branch_jobs_valid(&day,&bad) && !city_branch_restore(copy,&town,bad));
    }
    CHECK(city_branch_restore(copy,&town,flower));
    city_free(copy);

    day.kitchen.stock[SEA_FLOWER] = 5;
    CHECK(!branch_can_start(city,flower.id,0,BOUQUET) && !branch_start(city,flower.id,0,BOUQUET));
    CHECK(day.kitchen.stock[SEA_FLOWER] == 5);
    day.kitchen.stock[SEA_FLOWER] = 0;
    place(FLOWER_POT);
    CHECK(city_sync_story(city,&town) && branch_jobs_valid(&day,&bad));
    int pot = job_slot(POTS,0);
    for (int i = 0; i < 5; ++i) {
        CHECK(day_start(&day,pot,SEA_FLOWER) && day_production_step(&day,300*SIM_HZ,false));
        CHECK(city_original_collect(city,&day,pot));
    }
    CHECK(branch_start(city,flower.id,0,BOUQUET) && !day.kitchen.stock[SEA_FLOWER]);
    CHECK(city_branches_valid(city,&town) && day_valid(&day));
    city_free(city);
}

static void gift_slots(void)
{
    City *city = shop_pair(PERFUMERY,FLORIST);
    CHECK(!counter_open(city) && city_slots(city,&day,POTS) == 1);
    for (int i = 1; i < POT_COUNT; ++i) place(FLOWER_POT);
    CHECK(city_sync_story(city,&town) && city_slots(city,&day,POTS) == 6);
    CHECK(city_stock_limit(city,&day,SEA_FLOWER) == 90 && city_stock_limit(city,&day,CUP_CORAL) == 90);
    Kitchen *k = &day.kitchen;
    k->stock[SEA_FLOWER] = 14;
    k->stock[CUP_CORAL] = 4;
    for (size_t i = 0; i < city_branch_count(city); ++i) {
        const CityBranch *b = city_branch(city,i);
        Station s = b->station, other = s == FLORIST ? PERFUMERY : FLORIST;
        CityId id = b->id, original = city_at(city,day.lots[shops[s].lot]);
        int food = shops[s].food;
        CHECK(day_slots(&day,s) == 1 && b->slots == 1 && city_stock_limit(city,&day,food) == 15);
        day.jelly = GIFT_SLOT_PRICE-1;
        CHECK(!branch_add_gift_slot(city,id,s,1) && day.jelly == GIFT_SLOT_PRICE-1);
        day.jelly = 325;
        CHECK(!branch_add_gift_slot(NULL,id,s,1) && !branch_add_gift_slot(city,original,s,1));
        CHECK(!branch_add_gift_slot(city,city->next_id,s,1) && !branch_add_gift_slot(city,id,other,1));
        CHECK(!branch_add_gift_slot(city,id,FREEZER,1) && !branch_add_freezer(city,id,1));
        CHECK(!branch_add_gift_slot(city,id,STATION_COUNT,1) && !branch_add_gift_slot(city,id,s,0));
        CHECK(!branch_add_gift_slot(city,id,s,2) && day.jelly == 325);
        CityBranch bad = *b;
        bad.slots = GIFT_SLOTS+1;
        CHECK(!city_branch_jobs_valid(city,&bad));
        bad = *b;
        bad.jobs[1] = (Job){food,0};
        CHECK(!city_branch_jobs_valid(city,&bad));
        for (int slots = 1; slots < GIFT_SLOTS; ++slots) {
            CHECK(!branch_can_start(city,id,slots,food) && branch_add_gift_slot(city,id,s,slots));
            CHECK(!branch_add_gift_slot(city,id,s,slots) && day.jelly == 325-25*slots);
            CHECK(branch_can_start(city,id,slots,food) && b->slots == slots+1 && day_slots(&day,s) == 1);
            CHECK(city_stock_limit(city,&day,food) == 15+5*slots);
        }
        for (int slots = 1; slots < GIFT_SLOTS; ++slots) CHECK(day_add_gift_slot(&day,s));
        CHECK(!day_add_gift_slot(&day,s) && !branch_add_gift_slot(city,id,s,GIFT_SLOTS) && day.jelly == 25);
        CHECK(city_slots(city,&day,s) == 14 && city_stock_limit(city,&day,food) == 75);
        int last = job_slot(s,GIFT_SLOTS-1);
        CHECK(day_start(&day,last,food) && branch_start(city,id,GIFT_SLOTS-1,food));
        CHECK(day_production_step(&day,1800*SIM_HZ,false) && city_branches_step(city,1800*SIM_HZ,false));
        k->stock[food] = 74;
        CHECK(!day_batch_fits(&day,food) && city_original_collect(city,&day,last));
        int xp = k->xp;
        CHECK(!branch_collect(city,id,GIFT_SLOTS-1) && branch_discard(city,id,GIFT_SLOTS-1,food));
        CHECK(k->stock[food] == 75 && k->xp == xp && !day.gifts[s-FLORIST].delivered);
    }
    CHECK(!k->stock[SEA_FLOWER] && !k->stock[CUP_CORAL] && city_slots(city,&day,POTS) == 6);
    CHECK(city_branches_valid(city,&town) && day_valid(&day));
    city_free(city);
}

static void gift_production(void)
{
    City *city = shop_pair(FLORIST,PERFUMERY);
    place(BOATING_SCHOOL);
    place(PUFF_HOME);
    CHECK(city_sync_story(city,&town));
    const CityBranch *flower = city_second(city,FLORIST), *perfume = city_second(city,PERFUMERY);
    Kitchen *k = &day.kitchen;
    int f = job_slot(FLORIST,0), p = job_slot(PERFUMERY,0), coins = k->coins, xp = k->xp;
    k->stock[SEA_FLOWER] = 14;
    k->stock[CUP_CORAL] = 4;
    CHECK(!branch_start(city,flower->id,0,CAPSIZE) && !branch_start(city,perfume->id,0,BOUQUET));
    CHECK(day_start(&day,f,BOUQUET) && day_start(&day,p,CAPSIZE));
    CHECK(city_suggest_branch(city,BOUQUET) == flower && city_suggest_branch(city,CAPSIZE) == perfume);
    CHECK(branch_start(city,flower->id,0,BOUQUET) && branch_start(city,perfume->id,0,CAPSIZE));
    CHECK(!k->stock[SEA_FLOWER] && !k->stock[CUP_CORAL] && !city_suggest_branch(city,BOUQUET));
    day.jelly = 120;
    CHECK(city_upgrade(city,&day,FLORIST) && city_upgrade(city,&day,PERFUMERY) && day.jelly == 20);
    CHECK(k->jobs[f].ticks == 1620*SIM_HZ && flower->jobs[0].ticks == k->jobs[f].ticks);
    CHECK(k->jobs[p].ticks == 810*SIM_HZ && perfume->jobs[0].ticks == k->jobs[p].ticks);
    CHECK(branch_boost(city,flower->id,5) && day_boost(&day,PERFUMERY,5) && !day.jelly);
    CHECK(!perfume->boost && !day.boost[FLORIST] && !day.boost[POTS] && !day.upgrades[POTS]);
    CHECK(city_branch_move(city,&town,flower->id,shop,3) && !city_branch_move(city,&town,perfume->id,bar,2));
    CHECK(city_branch_move(city,&town,perfume->id,bar,1));
    city_houses_away(city,20*SIM_HZ,true);
    day_production_step(&day,20*SIM_HZ,true);
    CHECK(flower->boost == 280*SIM_HZ && flower->jobs[0].ticks == k->jobs[f].ticks-400*SIM_HZ);
    CHECK(day.boost[PERFUMERY] == flower->boost && perfume->jobs[0].ticks == k->jobs[p].ticks+400*SIM_HZ);
    CHECK(city_branches_step(city,410*SIM_HZ/20,true) && day_production_step(&day,410*SIM_HZ/20,true));
    CHECK(!city_original_collect(city,&day,f) && city_suggest_branch(city,BOUQUET) == flower);
    CHECK(branch_collect(city,flower->id,0) && branch_collect(city,perfume->id,0));
    CHECK(!branch_collect(city,flower->id,0) && !branch_collect(city,perfume->id,0));
    CHECK(day_production_step(&day,810*SIM_HZ/20,true));
    CHECK(k->stock[BOUQUET] == 1 && k->stock[CAPSIZE] == 1 && k->xp == xp+42 && k->coins == coins);
    CHECK(passport_state(&day,29) == STAMP_OPEN && passport_state(&day,31) == STAMP_OPEN);

    // Picking up the originals during cooldown must leave the same two orders in progress.
    FirstDay before = day;
    CHECK(day_give(&day,SPONGEBOB,BOUQUET,0,NULL) && day_give(&day,JUDY,CAPSIZE,0,NULL));
    CHECK(city_original_collect(city,&day,f) && city_original_collect(city,&day,p));
    CHECK(gift_recipient(&day,BOUQUET) == DAVE && gift_recipient(&day,CAPSIZE) == PUFF);
    CHECK(day.gifts[0].delivered == 1 && day.gifts[1].delivered == 1);
    CHECK(k->coins == coins+395 && k->xp == xp+86 && passport_claim(&day,29,NULL) && passport_claim(&day,31,NULL));
    CHECK(!passport_claim(&day,29,NULL) && !passport_claim(&day,31,NULL));
    city_branches_step(city,ACTIVITY_COOLDOWN_TICKS-1,false);
    day_production_step(&day,ACTIVITY_COOLDOWN_TICKS-1,false);
    CHECK(day.gifts[0].cooldown == 1 && day.gifts[1].cooldown == 1);
    CHECK(!day_give(&day,DAVE,BOUQUET,1,NULL) && !day_give(&day,PUFF,CAPSIZE,1,NULL));
    CHECK(day_production_step(&day,1,false) && !day_give(&day,DAVE,BOUQUET,0,NULL));
    CHECK(day_give(&day,DAVE,BOUQUET,1,NULL) && day_give(&day,PUFF,CAPSIZE,1,NULL));
    CHECK(gift_recipient(&day,BOUQUET) == JUDY && gift_recipient(&day,CAPSIZE) == JUDY);
    CHECK(!k->stock[BOUQUET] && !k->stock[CAPSIZE] && k->coins == coins+790 && k->xp == xp+88);
    CHECK(!memcmp(before.wishes,day.wishes,sizeof day.wishes) && before.random == day.random);
    CHECK(day.growth_orders == before.growth_orders && city_served(city) == 100);
    CHECK(city_branches_valid(city,&town) && day_valid(&day));
    city_free(city);
}

static void add_pot(City *city, int i)
{
    const int first_job[] = {52,84,114,120,138,156,174,192,210,228,246,264};
    // Continue the second row to the left, clear of the homes' doorways.
    Object pot = i < TOWN_SIZE ? (Object){FLOWER_POT,(1+i)%TOWN_SIZE,8} :
                 i < 42 ? (Object){FLOWER_POT,28+i-TOWN_SIZE,7} : (Object){FLOWER_POT,22+i-42,7};
    if (i >= 48) {
        for (int n = 0; n < 8*TOWN_SIZE; ++n) {
            pot = (Object){FLOWER_POT,(21+TOWN_SIZE-n%TOWN_SIZE)%TOWN_SIZE,7-n/TOWN_SIZE};
            if (city_check_story(city,&town,pot,-1,0) == PLACE_OK) break;
        }
    }
    int lot = pot_lot(i), slot = job_slot(POTS,i);
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    CHECK(lot == (i < 6 ? 44+i : 52+i-6));
    CHECK(slot == first_job[i/6]+i%6);
    CHECK(job_station(slot) == POTS);
    CHECK(branch_builder_station(lot+1) == STATION_COUNT && !branch_builder_number(-(lot+1)));
    CHECK(!day_can_start(&day,slot,SEA_FLOWER) && !day_built(&day,lot));
    CHECK(city_begin_build(city,&day,&town,pot,i%2) && city_sync_story(city,&town));
    CHECK(!city_begin_build(city,&day,&town,pot,i%2));
    CHECK(day.kitchen.coins == coins-(i < POT_COUNT ? 0 : 400) && day.kitchen.xp == xp+5);
    CHECK(day_built(&day,lot) && day_pot_at(&day,(Cell){pot.x,pot.y}) == i);
    CHECK(day_lot_facing(&day,lot) == i%2 && city_at(city,day.lots[lot]) == (CityId)(256+lot));
    CHECK(city_slots(city,&day,POTS) == i+1 && day_can_start(&day,slot,SEA_FLOWER));
}

static City *twelve_pots(void)
{
    City *city = shake_ready();
    start_fifteenth_house(city);
    CHECK(POT_COUNT == 6 && CITY_POT_STEP == 6 && CITY_POTS == 66 && POT_LIMIT == 72);
    CHECK(FIRST_CITY_POT == 52 && FIRST_EXTRA_POT == 58 && LAST_CITY_POT == 117);
    CHECK(LOT_COUNT == 118 && JOB_COUNT == 270 && GIFT_SLOTS == 7);
    CHECK(!day_recipe(&day,SEA_FLOWER) && !day_recipe(&day,CUP_CORAL) && !day_recipe(&day,BOUQUET));
    place(FLOWER_SHOP);
    CHECK(city_sync_story(city,&town) && !day_unlocked(&day,PERFUME_LOT));
    CHECK(day_recipe(&day,SEA_FLOWER) && day_recipe(&day,CUP_CORAL) && day_recipe(&day,BOUQUET));
    for (int i = 0; i < POT_COUNT; ++i) add_pot(city,i);

    Object seventh = {FLOWER_POT,7,8};
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    CHECK(!city_begin_build(city,&day,&town,seventh,0));
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    CHECK(city_occupied_homes(city) == 15);
    --city->homes[0].wish.served;
    CHECK(!city_begin_build(city,&day,&town,seventh,0));
    ++city->homes[0].wish.served;
    CHECK(city_served(city) == 100 && day.kitchen.coins == coins);
    day.kitchen.coins = 399;
    CHECK(!city_begin_build(city,&day,&town,seventh,0) && day.kitchen.coins == 399);
    day.kitchen.coins = coins;

    // The original Flower Shop suffices for the first six paid pots.
    CHECK(city_pot_limit(city,&day) == 12);
    for (int i = POT_COUNT; i < 12; ++i) add_pot(city,i);
    Object thirteenth = {FLOWER_POT,13,8};
    CHECK(city_check_story(city,&town,thirteenth,-1,0) == PLACE_OK);
    CHECK(!city_begin_build(city,&day,&town,thirteenth,0));
    CHECK(day.kitchen.coins == coins-2400 && day.kitchen.xp == xp+30);
    CHECK(!city_branch_count(city) && day_unlocked(&day,PERFUME_LOT) && !day_recipe(&day,CAPSIZE));
    CHECK(city_stock_limit(city,&day,SEA_FLOWER) == 150 && city_stock_limit(city,&day,CUP_CORAL) == 150);
    CHECK(day_valid(&day) && city_houses_valid(city,&town));
    return city;
}

static void grow_gift_stock(City *city, int food, int count, bool fast)
{
    int speed = fast ? 20 : 1, duration = (food == SEA_FLOWER ? 300 : 900)*SIM_HZ;
    int pots = city_slots(city,&day,POTS);
    CHECK(pots > 0 && !day.kitchen.stock[food]);
    for (int left = count; left > 0; left -= pots) {
        int n = left < pots ? left : pots;
        for (int i = 0; i < n; ++i) {
            int slot = job_slot(POTS,i);
            CHECK(day_start(&day,slot,food) && !day_start(&day,slot,food));
            CityRecord record;
            CHECK(city_get(city,1280+slot,&record) && record.type == CITY_ORDER && !record.order.slot);
            CHECK(record.order.kitchen == city_at(city,day.lots[pot_lot(i)]) && record.order.job.food == food);
        }
        day_production_step(&day,duration/speed-1,fast);
        for (int i = 0; i < n; ++i) {
            int slot = job_slot(POTS,i);
            CHECK(day.kitchen.jobs[slot].ticks == speed && !city_original_collect(city,&day,slot));
        }
        CHECK(day_production_step(&day,1,fast));
        for (int i = 0; i < n; ++i) {
            int slot = job_slot(POTS,i);
            CHECK(city_original_collect(city,&day,slot) && !city_original_collect(city,&day,slot));
        }
    }
    CHECK(day.kitchen.stock[food] == count);
}

static void check_magic(const char *path, const char *version)
{
    FILE *f = fopen(path,"rb");
    char magic[4];
    CHECK(f && fread(magic,1,4,f) == 4 && !fclose(f) && !memcmp(magic,version,4));
}

// Each new gift shop can precede its optional batch of six paid pots.
static const struct { const char *site, *full_pots; } versions[] = {
    [5] = {"BBCP","BBCQ"}, [6] = {"BBCS","BBCT"}, [7] = {"BBCU","BBCV"},
    [8] = {"BBCW","BBCX"}, [9] = {"BBCY","BBCZ"}, [10] = {"BBCa","BBCb"},
    [11] = {"BBCc","BBCd"}, [12] = {"BBCe","BBCf"}
};

static void resume_gift_sites(City *city, int number, CityId flower, CityId perfume)
{
    const char path[] = "branches-pair-test.town1";
    int pots = day_slots(&day,POTS);
    const char *magic = pots == city_pot_limit(city,&day) ? versions[number].full_pots : versions[number].site;
    remove(path);
    BranchSites mask = branch_site_bit(FLORIST,number);
    branch_site_set(&mask,PERFUMERY,number,true);
    int target = branch_target(PERFUMERY,number);
    CHECK(branch_sites_equal(day.branch_sites,mask) && day.builder == -target);
    City *copy = NULL;
    FirstDay loaded;
    CHECK(city_slot_save(city,path) && city_slot_load(&copy,path,0) && city_attach(copy,&loaded));
    check_magic(path,magic);
    CHECK(branch_sites_equal(loaded.branch_sites,mask) && loaded.builder == -target && !city_work_slots(copy,&loaded));
    CHECK(day_slots(&loaded,POTS) == pots && !copy->counter_retry);
    CHECK(loaded.extra_pot_flips == day.extra_pot_flips && !loaded.extra_pot_seams);
    // Both workers are occupied. Patrick's double speed applies only to the perfume site.
    int first = job_slot(POTS,pots-6);
    for (int i = 0; i < 6; ++i) CHECK(day_start(&loaded,first+i,i%2 ? CUP_CORAL : SEA_FLOWER));
    loaded.builder = target;
    city_houses_away(copy,1,true);
    day_production_step(&loaded,1,true);
    CHECK(city_slot_update(copy,path) && city_slot_load(&copy,path,0) && city_attach(copy,&loaded));
    CHECK(branch_sites_equal(loaded.branch_sites,mask) && loaded.builder == target && work_valid(&loaded));
    for (int i = 0; i < 6; ++i) {
        CityRecord order;
        CHECK(city_get(copy,1280+first+i,&order) && order.type == CITY_ORDER && !order.order.slot);
        CHECK(order.order.kitchen == (CityId)(256+pot_lot(pots-6+i)));
        CHECK(order.order.job.food == (i%2 ? CUP_CORAL : SEA_FLOWER));
        CHECK(order.order.job.ticks == (i%2 ? 900 : 300)*SIM_HZ-20);
    }
    const CityBranch *a = city_numbered(copy,FLORIST,number), *b = city_numbered(copy,PERFUMERY,number);
    CHECK(a && a->id == flower && a->construction == SECOND_FLOWER_BUILD-20);
    CHECK(b && b->id == perfume && b->construction == SECOND_PERFUME_BUILD-40);
    loaded.jelly = branch_skip_cost(a);
    CHECK(city_branch_finish(copy,flower,loaded.jelly) && !loaded.jelly);
    CHECK(branch_sites_equal(loaded.branch_sites,branch_site_bit(PERFUMERY,number)) && loaded.builder == target);
    Cell to = vacant_site(copy,PERFUMERY,1,perfume);
    CHECK(city_branch_move(copy,&town,perfume,to,1) && loaded.builder == -target);
    CHECK(b->construction == SECOND_PERFUME_BUILD-40 && city_branches_valid(copy,&town));
    if (number >= 6) {
        // A pending counter retry shares the save with a walking builder and live pot jobs.
        CityId bar2 = city_branch_buy(copy,&town,SHAKE_BAR,2,available_site(copy,SHAKE_BAR),0);
        loaded.jelly = 10;
        CHECK(bar2 && city_branch_finish(copy,bar2,10));
        loaded.kitchen.stock[BURGER] = city_stock_limit(copy,&loaded,BURGER);
        CHECK(counter_change(copy,COUNTER_GRILL,BURGER,1));
        copy->counter_retry = SIM_HZ-1;
        CHECK(city_slot_update(copy,path) && city_slot_load(&copy,path,0) && city_attach(copy,&loaded));
        check_magic(path,magic);
        CHECK(copy->counter_retry == SIM_HZ-1 && counter_count(copy,COUNTER_GRILL,BURGER) == 1);
        CHECK(loaded.builder == -target && loaded.kitchen.jobs[first+5].ticks == 900*SIM_HZ-20);
    }
    city_free(copy);
    CHECK(!remove(path));
}

static void add_gift_shops(City *city, int number, int pots)
{
    int slots = GIFT_SLOTS*number;
    if (number > 2) {
        fill_houses(city,chain_goal(FLORIST,number).homes);
        CHECK(city_pot_limit(city,&day) == 6*(number-1));
        city->homes[0].wish.served += 100;
        city->homes[0].wish.offer += 100;
    }
    CHECK(city_served(city) == 100u*(number-1));
    CHECK(city_pot_limit(city,&day) == (6*number < POT_LIMIT ? 6*number : POT_LIMIT));
    int coins = day.kitchen.coins;
    CityId flower = city_branch_buy(city,&town,FLORIST,number,available_site(city,FLORIST),0);
    CityId perfume = city_branch_buy(city,&town,PERFUMERY,number,available_site(city,PERFUMERY),0);
    CHECK(flower && perfume && day.kitchen.coins == coins-17000);
    CHECK(!city_work_slots(city,&day) && city_send_builder(city,perfume));
    if (number >= 6) {
        const char path[] = "branches-before-pot.town1";
        remove(path);
        int previous = 6*(number-1);
        CHECK(day_slots(&day,POTS) == (previous < pots ? previous : pots) && city_slot_save(city,path));
        check_magic(path,versions[number].site);
        CHECK(!remove(path));
    }
    for (int i = day_slots(&day,POTS); i < pots; ++i) add_pot(city,i);
    CHECK(day.builder == -branch_target(PERFUMERY,number) && work_valid(&day));
    if (number >= 5) resume_gift_sites(city,number,flower,perfume);
    CHECK(day_present(&day,PEARL) && day_pot_at(&day,day.lots[ANCHOR_LOT]) == -1);
    CHECK(day_present(&day,MAN_RAY) && day_pot_at(&day,day.lots[JAIL_LOT]) == -1);
    city_houses_away(city,SECOND_FLOWER_BUILD,false);
    CHECK(!day.builder && !branch_sites_any(day.branch_sites) && city_slots(city,&day,POTS) == pots);
    CHECK(city_locations(city,FLORIST,false) == number && city_locations(city,PERFUMERY,false) == number);
    CHECK(city_stock_limit(city,&day,SEA_FLOWER) == 30+10*pots);
    CHECK(city_stock_limit(city,&day,CUP_CORAL) == 30+10*pots);
    day.jelly = number == 2 ? 600 : 300;
    for (int i = 1; i < GIFT_SLOTS; ++i) {
        if (number == 2) CHECK(day_add_gift_slot(&day,FLORIST) && day_add_gift_slot(&day,PERFUMERY));
        CHECK(branch_add_gift_slot(city,flower,FLORIST,i) && branch_add_gift_slot(city,perfume,PERFUMERY,i));
    }
    CHECK(!day.jelly && city_slots(city,&day,FLORIST) == slots && city_slots(city,&day,PERFUMERY) == slots);
    CHECK(city_stock_limit(city,&day,BOUQUET) == 5+5*slots && city_stock_limit(city,&day,CAPSIZE) == 5+5*slots);
    CHECK(city_houses_valid(city,&town) && city_branches_valid(city,&town) && day_valid(&day));
}

static void collect_gifts(City *city, Station ready)
{
    Station other = ready == FLORIST ? PERFUMERY : FLORIST;
    for (int i = 0; i < GIFT_SLOTS; ++i) {
        CHECK(city_original_collect(city,&day,job_slot(ready,i)));
        CHECK(!city_original_collect(city,&day,job_slot(other,i)));
        for (size_t j = 0; j < city_branch_count(city); ++j) {
            const CityBranch *b = city_branch(city,j);
            CHECK(branch_collect(city,b->id,i) == (b->station == ready));
        }
    }
}

static void full_gift_pots(City *city, int number, bool fast)
{
    Kitchen *k = &day.kitchen;
    int pots = day_slots(&day,POTS), limit = 30+10*pots;
    int speed = fast ? 20 : 1;
    grow_gift_stock(city,SEA_FLOWER,limit,fast);
    grow_gift_stock(city,CUP_CORAL,limit,fast);
    CHECK(!city_batch_fits(city,&day,SEA_FLOWER) && !city_batch_fits(city,&day,CUP_CORAL));

    // The last four pots can still grow both ingredients while the pantry is full.
    int xp = k->xp;
    for (int i = pots-4; i < pots; ++i)
        CHECK(day_start(&day,job_slot(POTS,i),i%2 ? CUP_CORAL : SEA_FLOWER));
    CHECK(day_production_step(&day,300*SIM_HZ/speed,fast));
    CHECK(!k->jobs[job_slot(POTS,pots-2)].ticks && k->jobs[job_slot(POTS,pots-1)].ticks == 600*SIM_HZ);
    CHECK(day_production_step(&day,600*SIM_HZ/speed,fast));
    for (int i = pots-4; i < pots; ++i) CHECK(!city_original_collect(city,&day,job_slot(POTS,i)));
    CHECK(k->xp == xp && k->stock[SEA_FLOWER] == limit && k->stock[CUP_CORAL] == limit);

    // Starting one perfume at the newest shop frees exactly enough room for all four.
    const CityBranch *b = city_numbered(city,PERFUMERY,number);
    CHECK(b && branch_start(city,b->id,6,CAPSIZE) && !branch_start(city,b->id,6,CAPSIZE));
    CHECK(k->stock[SEA_FLOWER] == limit-2 && k->stock[CUP_CORAL] == limit-2);
    for (int i = pots-4; i < pots; ++i) CHECK(city_original_collect(city,&day,job_slot(POTS,i)));
    CHECK(k->xp == xp+8 && k->stock[SEA_FLOWER] == limit && k->stock[CUP_CORAL] == limit);
    CHECK(city_branches_step(city,900*SIM_HZ/speed,fast) && branch_collect(city,b->id,6));
    CHECK(day_sell(&day,CAPSIZE,1) && day_sell(&day,SEA_FLOWER,limit) && day_sell(&day,CUP_CORAL,limit));
}

static void gift_run(City *city, int number, bool fast)
{
    // Grow every input before starting any gift: 588 Flowers and 168 Cup Coral for twelve pairs.
    Kitchen *k = &day.kitchen;
    int coins = k->coins, xp = k->xp, count = number*GIFT_SLOTS;
    int flowers = 7*count, coral = 2*count;
    grow_gift_stock(city,SEA_FLOWER,flowers,fast);
    const CityBranch *last = city_numbered(city,PERFUMERY,number);
    CHECK(!day_start(&day,job_slot(PERFUMERY,0),CAPSIZE));
    CHECK(last && !branch_start(city,last->id,0,CAPSIZE));
    grow_gift_stock(city,CUP_CORAL,coral,fast);
    CHECK(k->coins == coins-flowers*20-coral*30 && k->xp == xp+flowers+coral*3);
    CHECK(k->stock[SEA_FLOWER] == flowers && k->stock[CUP_CORAL] == coral);
    coins = k->coins;
    xp = k->xp;
    for (int n = 1; n <= number; ++n) {
        const CityBranch *f = city_numbered(city,FLORIST,n), *p = city_numbered(city,PERFUMERY,n);
        CHECK(n == 1 || (f && p && f->slots == 7 && p->slots == 7));
        for (int i = 0; i < GIFT_SLOTS; ++i) {
            CHECK(n == 1 ? day_start(&day,job_slot(FLORIST,i),BOUQUET) : branch_start(city,f->id,i,BOUQUET));
            flowers -= 5;
            CHECK(k->stock[SEA_FLOWER] == flowers && k->stock[CUP_CORAL] == coral);
            CHECK(n == 1 ? day_start(&day,job_slot(PERFUMERY,i),CAPSIZE) : branch_start(city,p->id,i,CAPSIZE));
            flowers -= 2;
            coral -= 2;
            CHECK(k->stock[SEA_FLOWER] == flowers && k->stock[CUP_CORAL] == coral);
        }
    }
    CHECK(!k->stock[SEA_FLOWER] && !k->stock[CUP_CORAL] && k->coins == coins && k->xp == xp);
    CHECK(day_valid(&day) && city_branches_valid(city,&town));
    int speed = fast ? 20 : 1, half = 900*SIM_HZ/speed;
    CHECK(day_production_step(&day,half,fast) && city_branches_step(city,half,fast));
    collect_gifts(city,PERFUMERY);
    CHECK(!k->stock[BOUQUET] && k->stock[CAPSIZE] == count && k->xp == xp+count*22);
    CHECK(day_production_step(&day,half,fast) && city_branches_step(city,half,fast));
    collect_gifts(city,FLORIST);
    CHECK(k->stock[BOUQUET] == count && k->stock[CAPSIZE] == count && k->xp == xp+count*(20+22));

    // All addresses continue the same rotation and cooldown per gift.
    const int bouquets[] = {SPONGEBOB,DAVE,JUDY}, perfumes[] = {JUDY,PUFF};
    int first = day.gifts[0].delivered;
    for (int i = first; i < first+count; ++i) {
        int a = bouquets[i%3], b = perfumes[i%2];
        CHECK(gift_recipient(&day,BOUQUET) == a && gift_recipient(&day,CAPSIZE) == b);
        if (i > first) {
            day_production_step(&day,ACTIVITY_COOLDOWN_TICKS/speed-1,fast);
            CHECK(!day_give(&day,a,BOUQUET,i,NULL) && !day_give(&day,b,CAPSIZE,i,NULL));
            CHECK(day_production_step(&day,1,fast));
            CHECK(!day_give(&day,a,BOUQUET,i-1,NULL) && !day_give(&day,b,CAPSIZE,i-1,NULL));
        }
        CHECK(day_give(&day,a,BOUQUET,i,NULL) && day_give(&day,b,CAPSIZE,i,NULL));
    }
    CHECK(day.gifts[0].delivered == first+count && day.gifts[1].delivered == first+count);
    CHECK(city_served(city) == 100u*(number-1));
    CHECK(!k->stock[BOUQUET] && !k->stock[CAPSIZE] && k->coins == coins+count*(180+215));
    CHECK(k->xp == xp+count*(20+22+2) && day_valid(&day) && city_branches_valid(city,&town));
}

static void expanded_gifts(bool fast, int final_pots)
{
    City *city = twelve_pots();
    day.kitchen.coins = 400000; // Fund the shops plus a full pantry at every step.
    place(PERFUME_SHOP);
    place(BOATING_SCHOOL);
    place(PUFF_HOME);
    CHECK(city_sync_story(city,&town) && day_recipe(&day,CAPSIZE));
    int delivered = 0;
    // One run needs 49 flowers per pair. Respect the smaller pantry in older towns.
    int last = (30+10*final_pots)/49;
    if (last > BRANCH_LIMIT) last = BRANCH_LIMIT;
    for (int number = 2; number <= last; ++number) {
        GiftOrder before[2] = {day.gifts[0],day.gifts[1]};
        add_gift_shops(city,number,6*number < final_pots ? 6*number : final_pots);
        for (int i = 0; i < 2; ++i) {
            CHECK(day.gifts[i].recipient == before[i].recipient && day.gifts[i].delivered == before[i].delivered);
            CHECK(day.gifts[i].cooldown == before[i].cooldown);
        }
        if (number > 2) full_gift_pots(city,number,fast);
        gift_run(city,number,fast);
        delivered += number*GIFT_SLOTS;
        if (number == 6) CHECK(delivered == 140);
        if (number == 7) CHECK(delivered == 189);
        if (number == 8) CHECK(delivered == 245);
        if (number == 9) CHECK(delivered == 308);
        if (number == 10) CHECK(delivered == 378);
        if (number == 11) CHECK(delivered == 455);
        if (number == 12) CHECK(delivered == 539);
        CHECK(day.gifts[0].delivered == delivered && day.gifts[1].delivered == delivered);
    }
    city_free(city);
}

static void freezer_slots(void)
{
    City *city = shop_pair(JUICER,FREEZER);
    CityBranch *ice = &city->branches[1];
    CityId id = ice->id, original = city_at(city,day.lots[ICE_CREAM_LOT]);
    CHECK(ice == city_second(city,FREEZER) && ice->slots == 1 && day_slots(&day,FREEZER) == 1);
    CHECK(!counter_open(city) && city_stock_limit(city,&day,SEA_SALT) == 15);
    day.jelly = 24;
    CHECK(!branch_add_freezer(city,id,1) && ice->slots == 1 && day.jelly == 24);
    day.jelly = 150;
    CHECK(!branch_add_freezer(NULL,id,1) && !branch_add_freezer(city,original,1));
    CHECK(!branch_add_freezer(city,id+1,1) && !branch_add_freezer(city,city_second(city,JUICER)->id,2));
    CHECK(!branch_add_freezer(city,id,2) && !branch_add_freezer(city,id,0));
    ice->slots = 0;
    CHECK(!city_branch_jobs_valid(city,ice) && !branch_add_freezer(city,id,0));
    ice->slots = FREEZER_COUNT+1;
    CHECK(!city_branches_valid(city,&town) && !branch_jobs_step(ice,1,false));
    CHECK(city_slots(city,&day,FREEZER) == 1 && !branch_add_freezer(city,id,ice->slots));
    ice->slots = 1;
    ice->jobs[1] = (Job){SEA_SALT,0};
    CHECK(!branch_add_freezer(city,id,1) && day.jelly == 150);
    ice->jobs[1] = (Job){-1,0};

    // Patrick has one stash. A new freezer makes room for its blocked pickup.
    day.kitchen.stock[SEA_SALT] = 15;
    CHECK(day_stash_start(&day) && !day_stash_start(&day) && day_work_enter(&day,PATRICK));
    CHECK(day_production_step(&day,STASH_TICKS,false));
    CHECK(!city_work_claim(city,&day,PATRICK,NULL) && day.stash && !day.stash_done);
    for (int slots = 1; slots < FREEZER_COUNT; ++slots) {
        CHECK(!branch_can_start(city,id,slots,SEA_SALT) && branch_add_freezer(city,id,slots));
        CHECK(!branch_add_freezer(city,id,slots) && day.jelly == 150-25*slots);
        CHECK(ice->slots == slots+1 && branch_slots(FREEZER) == 1 && !day.extra_freezers);
        CHECK(branch_can_start(city,id,slots,SEA_SALT) && !day_can_start(&day,job_slot(FREEZER,slots),SEA_SALT));
        CHECK(city_stock_limit(city,&day,SEA_SALT) == 15+5*slots);
        CHECK(city_slots(city,&day,FREEZER) == slots+2 && city_branches_valid(city,&town));
    }
    CHECK(!day.jelly);
    day.jelly = 175;
    CHECK(!branch_add_freezer(city,id,FREEZER_COUNT) && day.jelly == 175);
    CHECK(city_work_claim(city,&day,PATRICK,NULL) && !city_work_claim(city,&day,PATRICK,NULL));
    CHECK(day.kitchen.stock[SEA_SALT] == 16 && !day.stash && day.stash_done == 1 && !day_stash_start(&day));
    for (int i = 1; i < FREEZER_COUNT; ++i) CHECK(day_add_freezer(&day));
    CHECK(ice->slots == 7 && day_slots(&day,FREEZER) == 7 && city_slots(city,&day,FREEZER) == 14);
    CHECK(!day_add_freezer(&day) && !branch_add_freezer(city,id,7) && day.jelly == 25);
    CHECK(city_stock_limit(city,&day,SEA_SALT) == 75 && city_stock_limit(city,&day,SALTY_BANANA) == 75);
    CHECK(city_stock_limit(city,&day,BANANA_ICE) == 85 && city_branches_valid(city,&town) && day_valid(&day));
    city_free(city);
}

static void cold_production(void)
{
    City *city = shop_pair(FREEZER,JUICER);
    const CityBranch *juice = city_second(city,JUICER), *ice = city_second(city,FREEZER);
    Kitchen *k = &day.kitchen;
    int j = job_slot(JUICER,0), f = job_slot(FREEZER,0), coins = k->coins;
    CHECK(city_slots(city,&day,JUICER) == 5 && city_stock_limit(city,&day,APPLE_JUICE) == 25);
    k->stock[APPLE] = 20;
    for (int i = 0; i < 3; ++i) CHECK(day_start(&day,job_slot(JUICER,i),APPLE_JUICE));
    CHECK(city_suggest_branch(city,APPLE_JUICE) == juice && !branch_start(city,juice->id,2,APPLE_JUICE));
    CHECK(branch_start(city,juice->id,0,APPLE_JUICE) && branch_start(city,juice->id,1,APPLE_JUICE));
    CHECK(!k->stock[APPLE] && !city_suggest_branch(city,APPLE_JUICE));

    // Fill each new freezer as it is purchased, leaving only the last one free.
    day.jelly = 270;
    k->stock[BANANA] = 24;
    CHECK(day_start(&day,f,SEA_SALT));
    for (int i = 0; i < 6; ++i) {
        CHECK(branch_start(city,ice->id,i,BANANA_ICE) && branch_add_freezer(city,ice->id,i+1));
    }
    CHECK(!k->stock[BANANA] && city_suggest_branch(city,SEA_SALT) == ice);
    CHECK(!branch_start(city,ice->id,7,SEA_SALT) && branch_start(city,ice->id,6,SEA_SALT));
    CHECK(k->coins == coins-16 && !city_suggest_branch(city,SEA_SALT));
    CHECK(city_upgrade(city,&day,JUICER) && city_upgrade(city,&day,FREEZER) && day.jelly == 20);
    CHECK(k->jobs[j].ticks == 108*SIM_HZ && juice->jobs[1].ticks == k->jobs[j].ticks);
    CHECK(k->jobs[f].ticks == 270*SIM_HZ && ice->jobs[6].ticks == k->jobs[f].ticks);
    CHECK(branch_boost(city,juice->id,5) && branch_boost(city,ice->id,5) && !day.jelly);
    CHECK(!day.boost[JUICER] && !day.boost[FREEZER]);
    CHECK(city_branch_move(city,&town,juice->id,bar,3) && city_branch_move(city,&town,ice->id,shop,2));
    city_street_step(city,1,false);
    CHECK(!day_production_step(&day,1,false));
    CHECK(juice->jobs[1].ticks == k->jobs[j].ticks-1 && ice->jobs[6].ticks == k->jobs[f].ticks-1);
    city_houses_away(city,54*SIM_HZ-1,false);
    day_production_step(&day,54*SIM_HZ-1,false);
    CHECK(city_suggest_branch(city,APPLE_JUICE) == juice && k->jobs[j].ticks == 54*SIM_HZ);
    CHECK(branch_collect(city,juice->id,1) && !branch_collect(city,ice->id,6));
    city_houses_away(city,81*SIM_HZ,false);
    CHECK(day_production_step(&day,81*SIM_HZ,false));
    CHECK(ice->boost == 165*SIM_HZ && juice->boost == ice->boost && ice->jobs[5].ticks == 270*SIM_HZ);
    CHECK(city_suggest_branch(city,SEA_SALT) == ice && k->jobs[f].ticks == 135*SIM_HZ);
    CHECK(!city_suggest_branch(city,APPLE_JUICE) && city_original_collect(city,&day,j));
    CHECK(k->stock[APPLE_JUICE] == 2);

    k->stock[SEA_SALT] = 44;
    CHECK(branch_collect(city,ice->id,6) && !branch_collect(city,ice->id,6));
    city_houses_away(city,165*SIM_HZ,false);
    CHECK(day_production_step(&day,165*SIM_HZ,false) && !ice->boost && !juice->boost);
    CHECK(k->stock[SEA_SALT] == 45 && !city_original_collect(city,&day,f));
    CHECK(branch_collect(city,ice->id,5) && branch_start(city,ice->id,6,SALTY_BANANA));
    CHECK(!k->stock[BANANA_ICE] && city_original_collect(city,&day,f));
    CHECK(city_branches_step(city,270*SIM_HZ,false) && branch_collect(city,ice->id,6));
    CHECK(k->stock[SALTY_BANANA] == 1 && !day.stash_done && day_valid(&day) && city_branches_valid(city,&town));
    city_free(city);
}

static void pantry_production(void)
{
    City *city = shop_pair(OVEN,FRUIT);
    const CityBranch *oven = city_second(city,OVEN), *fruit = city_second(city,FRUIT);
    Kitchen *k = &day.kitchen;
    day.growth_orders = day.wishes[KRABS].served = 150;
    CHECK(day_slots(&day,OVEN) == 7 && city_slots(city,&day,OVEN) == 10);
    CHECK(day_slots(&day,FRUIT) == 3 && city_slots(city,&day,FRUIT) == 5);
    CHECK(city_stock_limit(city,&day,TOAST) == 55 && city_stock_limit(city,&day,BANANA_BREAD) == 45);
    CHECK(city_stock_limit(city,&day,CROUTONS) == 80 && city_stock_limit(city,&day,APPLE) == 70);
    CHECK(city_stock_limit(city,&day,LEMON) == 70 && city_stock_limit(city,&day,FOOD_LIME) == 70);
    CityBranch bad = *oven;
    bad.slots = 2;
    bad.jobs[0] = (Job){BUN,1};
    CHECK(!branch_jobs_valid(&day,&bad) && !branch_jobs_step(&bad,1,false) && bad.jobs[0].ticks == 1);
    bad = *fruit;
    bad.slots = 3;
    CHECK(!branch_jobs_valid(&day,&bad));
    bad = *fruit;
    bad.jobs[2] = (Job){BANANA,1};
    CHECK(!branch_jobs_valid(&day,&bad));
    bad.jobs[2] = (Job){-1,0};
    bad.jobs[1] = (Job){LEMON,0};
    CHECK(!branch_jobs_valid(&day,&bad));

    int coins = k->coins, xp = k->xp, original = job_slot(OVEN,0);
    for (int i = 0; i < 3; ++i) CHECK(day_start(&day,job_slot(FRUIT,i),APPLE));
    CHECK(city_suggest_branch(city,APPLE) == fruit && city_suggest_branch(city,FOOD_ORANGE) == fruit);
    CHECK(day_recipe(&day,LEMON) && day_recipe(&day,FOOD_LIME));
    CHECK(!city_suggest_branch(city,LEMON) && !city_suggest_branch(city,FOOD_LIME));
    CHECK(!branch_start(city,fruit->id,0,LEMON) && !branch_can_start(city,fruit->id,1,FOOD_LIME));
    CHECK(!branch_start(city,fruit->id,2,APPLE) && !branch_start(city,oven->id,3,BUN));
    CHECK(!branch_start(city,fruit->id,0,TOAST) && !branch_start(city,oven->id,0,BANANA));
    CHECK(day_start(&day,original,TOAST) && branch_start(city,oven->id,2,TOAST));
    CHECK(branch_start(city,oven->id,0,SPONGE_CAKE) && branch_start(city,oven->id,1,TOAST));
    CHECK(branch_start(city,fruit->id,0,BANANA) && branch_start(city,fruit->id,1,BANANA));
    CHECK(!branch_start(city,oven->id,2,TOAST) && k->coins == coins-109 && k->xp == xp);

    day.jelly = 120;
    city_houses_away(city,1,true);
    CHECK(!day_production_step(&day,1,true));
    CHECK(city_upgrade(city,&day,OVEN) && city_upgrade(city,&day,FRUIT) && day.jelly == 20);
    CHECK(oven->jobs[2].ticks == (30*SIM_HZ-20)*9/10 && k->jobs[original].ticks == oven->jobs[2].ticks);
    CHECK(fruit->jobs[1].ticks == (10*SIM_HZ-20)*9/10 && k->jobs[job_slot(FRUIT,0)].ticks == fruit->jobs[1].ticks);
    CHECK(branch_boost(city,oven->id,5) && branch_boost(city,fruit->id,5) && !day.jelly);
    CHECK(!day.boost[OVEN] && !day.boost[FRUIT]);
    CHECK(city_branch_move(city,&town,oven->id,(Cell){27,5},3));
    CHECK(city_branch_move(city,&town,fruit->id,(Cell){32,4},0) && k->coins == coins-109);
    city_street_step(city,1,true);
    CHECK(!day_production_step(&day,1,true));
    CHECK(k->jobs[original].ticks == oven->jobs[2].ticks+20 && oven->boost == 300*SIM_HZ-1);
    CHECK(k->jobs[job_slot(FRUIT,0)].ticks == fruit->jobs[1].ticks+20 && fruit->boost == oven->boost);
    city_houses_away(city,900*SIM_HZ,false);
    CHECK(day_production_step(&day,900*SIM_HZ,false) && !oven->boost && !fruit->boost);
    CHECK(branch_collect(city,oven->id,2) && !branch_collect(city,oven->id,2));
    CHECK(city_original_collect(city,&day,original) && branch_collect(city,oven->id,1));
    CHECK(branch_collect(city,oven->id,0) && branch_collect(city,fruit->id,0) && branch_collect(city,fruit->id,1));
    CHECK(k->stock[TOAST] == 3 && k->stock[SPONGE_CAKE] == 1 && k->stock[BANANA] == 4);
    CHECK(k->xp == xp+24 && !day.learned[0] && !branch_start(city,oven->id,0,CROUTONS));
    CHECK(!branch_start(city,oven->id,1,BANANA_BREAD));

    // Both addresses draw from the expanded fruit stack, two apples at a time.
    k->stock[APPLE] = 66;
    CHECK(!day_batch_fits(&day,APPLE) && city_original_collect(city,&day,job_slot(FRUIT,0)));
    CHECK(branch_start(city,fruit->id,1,APPLE) && city_branches_step(city,9*SIM_HZ,false));
    CHECK(branch_collect(city,fruit->id,1) && k->stock[APPLE] == 70);
    CHECK(!city_original_collect(city,&day,job_slot(FRUIT,1)));

    day.wishes[KRABS].food = TOAST;
    CHECK(day_deliver(&day,KRABS,150,NULL) && day_recipe(&day,CROUTONS));
    CHECK(day_quest_claim(&day,BAKERY_FIRST,NULL) && day_quest_claim(&day,BAKERY_FIRST+1,NULL));
    CHECK(branch_start(city,oven->id,0,CROUTONS) && branch_start(city,oven->id,2,CROUTONS));
    CHECK(!k->stock[TOAST] && !day_start(&day,original,CROUTONS));
    CHECK(branch_start(city,oven->id,1,BANANA_BREAD) && !k->stock[SPONGE_CAKE] && !k->stock[BANANA]);
    CHECK(city_branches_step(city,270*SIM_HZ,false) && !bakery_goal_met(&day,2));
    coins = k->coins;
    xp = k->xp;
    k->stock[CROUTONS] = 73;
    CHECK(!branch_collect(city,oven->id,0) && branch_discard(city,oven->id,0,CROUTONS));
    CHECK(!day.croutons_made && k->xp == xp);
    k->stock[CROUTONS] = 72;
    CHECK(branch_collect(city,oven->id,2) && !branch_collect(city,oven->id,2));
    CHECK(day.croutons_made == 1 && k->stock[CROUTONS] == 80 && bakery_ready(&day,2));
    CHECK(!day.learned[1] && k->xp == xp+1 && k->coins == coins);
    CHECK(branch_collect(city,oven->id,1) && k->stock[BANANA_BREAD] == 1);
    CHECK(day_quest_claim(&day,BAKERY_FIRST+2,NULL) && !day_quest_claim(&day,BAKERY_FIRST+2,NULL));

    // Finish the lesson using the second Bakery and grill. Only delivery
    // teaches the recipe, and the final journal reward still needs a claim.
    CityId bakery_id = oven->id;
    CHECK(branch_start(city,bakery_id,2,TOAST));
    CityId grill = city_branch_buy(city,&town,GRILL,2,shop,0);
    city_houses_away(city,SECOND_GRILL_BUILD,false);
    CHECK(city_branch_welcome(city,grill) && branch_collect(city,bakery_id,2));
    day.wishes[SPONGEBOB].food = TOAST;
    CHECK(day_deliver(&day,SPONGEBOB,0,NULL) && day_recipe(&day,SEA_SIR_SALAD));
    CHECK(day_quest_claim(&day,BAKERY_FIRST+3,NULL));
    k->stock[LETTUCE] = 12;
    CHECK(branch_start(city,grill,0,SEA_SIR_SALAD) && city_branches_step(city,900*SIM_HZ,false));
    CHECK(branch_collect(city,grill,0) && day.salads_made == 1 && bakery_ready(&day,4));
    CHECK(day_quest_claim(&day,BAKERY_FIRST+4,NULL) && !day_quest_claim(&day,BAKERY_FIRST+4,NULL));
    CHECK(city_branches_valid(city,&town) && day_valid(&day));
    city_free(city);
}

static City *restaurants(void)
{
    City *city = start();
    day.kitchen.stock[BURGER] = city_stock_limit(city,&day,BURGER);
    CHECK(!counter_open(city) && !counter_change(city,1,BURGER,1));
    CityId second = city_branch_buy(city,&town,GRILL,2,shop,0);
    CHECK(second && !counter_change(city,2,BURGER,1));
    city_houses_away(city,SECOND_GRILL_BUILD,false);
    CHECK(!counter_open(city) && !counter_change(city,1,BURGER,1));
    CHECK(city_branch_welcome(city,second) && counter_open(city));
    CHECK(counter_location(city,1) == city_at(city,day.opening[0]));
    CHECK(counter_location(city,2) == second && !counter_location(city,3));
    CHECK(!counter_held(city,-1) && counters_valid(city));
    city_street_step(city,HOUSE_DOOR,false);
    for (size_t i = 0; i < city_home_count(city); ++i) {
        CityHome *h = city->homes+i;
        if (h->wish.excluded == BURGER) {
            h->wish.excluded = h->wish.fallback;
            h->wish.fallback = BURGER;
        }
        h->wish.food = h->wish.excluded == SALAD ? TOAST : SALAD;
        CHECK(civilian_hungry(h) && city_wish_valid(&day,h));
    }
    return city;
}

static void inventory(void)
{
    City *city = restaurants();
    CityId branch = counter_location(city,2);
    int *stock = day.kitchen.stock;
    for (int food = -1; food <= FOOD_COUNT; ++food)
        CHECK(counter_accepts(&day,COUNTER_GRILL,food) == (food == BURGER || food == SALAD));
    CHECK(!counter_change(city,1,PATTY,1) && !counter_change(city,1,BURGER,INT_MIN));
    CHECK(!counter_change(city,0,BURGER,1) && !counter_change(city,1,BURGER,5));
    int limit = city_stock_limit(city,&day,BURGER);
    stock[BURGER] = limit;
    day.wishes[KRABS].food = BURGER;
    int spare = counter_available(city,BURGER);
    CHECK(spare < limit && spare >= 8);
    stock[BURGER] -= spare;
    CHECK(!counter_change(city,1,BURGER,1));
    stock[BURGER] = limit;
    CHECK(counter_change(city,1,BURGER,4) && counter_change(city,2,BURGER,4));
    CHECK(!counter_change(city,2,BURGER,1) && !counter_change(city,1,BURGER,-5));
    CHECK(stock[BURGER] == limit-8 && counter_held(city,BURGER) == 8);
    CHECK(!city_batch_fits(city,&day,BURGER) && !city_contest_room(city,&day));
    int slot = job_slot(GRILL,0);
    day.kitchen.jobs[slot] = city->branches[0].jobs[0] = (Job){BURGER,0};
    CHECK(!city_original_collect(city,&day,slot) && !branch_collect(city,branch,0));
    CHECK(city_original_discard(city,&day,slot,BURGER) && !branch_collect(city,branch,0));
    CHECK(day_sell(&day,BURGER,1) && city_batch_fits(city,&day,BURGER));
    CHECK(!branch_discard(city,branch,0,BURGER) && branch_collect(city,branch,0));
    CHECK(!day_sell(&day,BURGER,stock[BURGER]+1) && day_sell(&day,BURGER,stock[BURGER]));
    day.jelly_toast_made = 1;
    day.jelly = 10;
    CHECK(!day_start(&day,slot,JELLY_PATTY) && !branch_start(city,branch,0,JELLY_PATTY));
    CHECK(counter_change(city,1,BURGER,-4) && counter_change(city,2,BURGER,-4));
    CHECK(!counter_held(city,-1) && stock[BURGER] == 8 && day_start(&day,slot,JELLY_PATTY));
    CHECK(day_valid(&day) && counters_valid(city));
    day.learned[0] = recipes[CROUTONS].did;
    day.wishes[KRABS].served = 1;
    day.kelp_harvests = 3;
    stock[KELP_FRIES] = 2;
    CHECK(counter_change(city,2,KELP_FRIES,2) && city_branches_valid(city,&town));
    --day.kelp_harvests;
    CHECK(day_valid(&day) && !city_branches_valid(city,&town));
    city_free(city);
}

static void counter_trip(void)
{
    City *city = restaurants();
    CityHome *a = &city->homes[0], *b = &city->homes[4];
    a->wish.food = b->wish.food = BURGER;
    a->wish.age = 200;
    int stock = day.kitchen.stock[BURGER], coins = day.kitchen.coins;
    CHECK(counter_change(city,2,BURGER,1));
    city_street_step(city,2,false);
    CHECK(counter_assigned(city,a->fish) == 2 && !counter_assigned(city,b->fish));
    CHECK(counter_claimed(city,2,BURGER) == 1 && counters_valid(city));
    CityHome before = *a;
    city_houses_away(city,60*SIM_HZ,true);
    CHECK(a->cell.x == before.cell.x && a->cell.y == before.cell.y && a->elapsed == before.elapsed);
    CHECK(a->wish.age == before.wish.age && counter_assigned(city,a->fish) == 2);
    CHECK(counter_change(city,2,BURGER,-1) && !counter_assigned(city,a->fish));
    CHECK(day.kitchen.stock[BURGER] == stock && day.kitchen.coins == coins);
    CHECK(counter_change(city,2,BURGER,1));
    city_street_step(city,2,true);
    CHECK(counter_assigned(city,a->fish) == 2);
    uint64_t offer = a->wish.offer;
    CHECK(city_deliver(city,a->fish,offer,BURGER,NULL));
    CHECK(!city_deliver(city,a->fish,offer,BURGER,NULL) && !counter_assigned(city,a->fish));
    CHECK(counter_held(city,BURGER) == 1 && day.kitchen.stock[BURGER] == stock-2);
    CHECK(city_served(city) == 21 && day.kitchen.coins == coins+meal_coins(BURGER));
    city_street_step(city,2,false);
    CHECK(counter_assigned(city,b->fish) == 2);
    b->wish.age = WISH_TICKS-1;
    city_street_step(city,1,false);
    CHECK(!counter_assigned(city,b->fish) && b->wish.food != BURGER && counter_held(city,BURGER) == 1);
    CHECK(counter_change(city,2,BURGER,-1) && day.kitchen.stock[BURGER] == stock-1);
    city_free(city);
}

static void clear_block(City *city, Cell parcel)
{
    CityQuote q;
    CHECK(city_quote(city,parcel,&q) && city_purchase(city,q));
    for (int x = parcel.x*DAY_EDGE; x < (parcel.x+1)*DAY_EDGE; ++x)
        for (int y = parcel.y*DAY_EDGE; y < (parcel.y+1)*DAY_EDGE; ++y)
            if (city_obstacle(city,(Cell){x,y})) {
                CHECK(city_clear(city,(Cell){x,y},0));
                day.outer_cleared = true;
            }
}

static void check_unbought_growers(City *city, int steps)
{
    if (steps > CITY_GROWER_STEPS) steps = CITY_GROWER_STEPS;
    CHECK(!day.city_plots && !day_trees(&day,-1) && day_slots(&day,POTS) == 1);
    CHECK(city_plot_limit(city,&day) == day_plot_limit(&day)+12*steps);
    CHECK(city_orchard_capacity(city,&day) == 24*(steps+1));
    CHECK(city_pot_limit(city,&day) == 6*(steps+1));
}

// Any chain can be the first to need the new reader, even during construction.
// Reload the same town for each purchase so no other new site can mask a failure.
static void first_site(City *city, Cell spare, int number)
{
    const char base[] = "branches-prior.town1", path[] = "branches-first-site.town1";
    const char *version = versions[number].site;
    remove(base);
    remove(path);
    CHECK(city_slot_save(city,base));
    check_magic(base,versions[number-1].site);
    for (int s = 0; s < STATION_COUNT; ++s) {
        if (!branch_price(s)) continue;
        City *copy = NULL;
        FirstDay loaded;
        Town layout;
        CHECK(city_slot_load(&copy,base,0) && city_attach(copy,&loaded) && day_town(&loaded,&layout));
        loaded.kitchen.coins = branch_price(s)-1;
        CHECK(city_branch_check(copy,&layout,s,spare,0,0) == PLACE_OK);
        CHECK(!city_branch_buy(copy,&layout,s,number,spare,0));
        CHECK(loaded.kitchen.coins == branch_price(s)-1 && copy->next_id == city->next_id);
        CHECK(!city_at(copy,spare) && !branch_sites_any(loaded.branch_sites) && city_work_slots(copy,&loaded) == 2);
        ++loaded.kitchen.coins;
        CityId id = city_branch_buy(copy,&layout,s,number,spare,0);
        CHECK(id == city->next_id && !loaded.kitchen.coins && city_send_builder(copy,id));
        CHECK(city_slot_save(copy,path));
        check_magic(path,version);
        CHECK(city_slot_load(&copy,path,0) && city_attach(copy,&loaded));
        CHECK(city_branch_count(copy) == city_branch_count(city)+1 && copy->next_id == id+1);
        for (size_t i = 0; i < city_branch_count(city); ++i) {
            const CityBranch *old = city_branch(city,i);
            const CityBranch *same = city_numbered(copy,old->station,old->number);
            CHECK(same && same->id == old->id && city_at(copy,old->at) == old->id);
        }
        const CityBranch *site = city_numbered(copy,s,number);
        int target = branch_target(s,number);
        CHECK(site && site->id == id && site->construction == branch_duration(s));
        CHECK(loaded.builder == -target);
        CHECK(branch_sites_equal(loaded.branch_sites,branch_site_bit(s,number)));
        CHECK(city_work_slots(copy,&loaded) == 1 && !branch_start(copy,id,0,shops[s].food));
        CHECK(!counter_location(copy,counter_index(s,number)));
        // Patrick doubles construction only while on site. Moving sends him back out.
        loaded.builder = target;
        city_houses_away(copy,1,false);
        CHECK(site->construction == branch_duration(s)-2);
        Cell moved = {spare.x-1,spare.y};
        CHECK(city_branch_move(copy,&layout,id,moved,1) && loaded.builder == -target);
        CHECK(city_at(copy,moved) == id && site->construction == branch_duration(s)-2 && !loaded.kitchen.coins);
        city_houses_away(copy,2,false);
        CHECK(site->construction == branch_duration(s)-4);
        loaded.builder = target;
        city_houses_away(copy,site->construction/2-1,false);
        CHECK(site->construction == 2 && loaded.builder == target && city_branches_step(copy,1,false));
        CHECK(!loaded.builder && !branch_sites_any(loaded.branch_sites) && !city_branch_welcome(copy,id));
        CHECK(city_work_slots(copy,&loaded) == 2 && !city_send_builder(copy,id));
        CHECK(city_locations(copy,s,false) == number && !site->construction && !site->opening);
        CHECK(city_slot_update(copy,path));
        check_magic(path,version);
        CHECK(!remove(path));
        city_free(copy);
    }
    CHECK(!remove(base));
}

static void open_locations(City *city, int number, bool meals_first, Cell spare)
{
    Kitchen *k = &day.kitchen;
    if (number == 8) {
        clear_block(city,(Cell){4,0}); // Shops.
        clear_block(city,(Cell){4,3}); // Homes.
    }
    if (number == 9) {
        clear_block(city,(Cell){4,1});
        clear_block(city,(Cell){4,2});
    }
    if (number == 11) {
        clear_block(city,(Cell){5,0});
        clear_block(city,(Cell){5,3});
    }
    if (number == 12) {
        clear_block(city,(Cell){5,1});
        clear_block(city,(Cell){5,2});
    }
    size_t homes = 5+10*(number-1);
    uint64_t meals = 100*(number-1);
    fill_houses(city,homes-meals_first);
    city->homes[0].wish.served += meals_first ? 100 : 99;
    city->homes[0].wish.offer += meals_first ? 100 : 99;
    CityProgress progress = city_progress(city);
    CHECK(progress.homes == homes-meals_first && progress.meals == meals-!meals_first);
    check_unbought_growers(city,number-2);
    CityId next = city->next_id;
    int coins = k->coins;
    for (int s = 0; s < STATION_COUNT; ++s) {
        if (!branch_price(s)) continue;
        CHECK(city_allowance(progress,s) == (uint64_t)number-1);
        CHECK(city_branch_check(city,&town,s,spare,0,0) == PLACE_INVALID);
        CHECK(!city_branch_buy(city,&town,s,number,spare,0));
    }
    CHECK(city->next_id == next && k->coins == coins && !branch_sites_any(day.branch_sites));
    if (meals_first) fill_houses(city,homes);
    else {
        city_street_step(city,HOUSE_DOOR,false);
        const CityHome *h = city_home(city,homes-1);
        k->stock[h->wish.food] = city_stock_limit(city,&day,h->wish.food);
        CHECK(city_deliver(city,h->fish,h->wish.offer,h->wish.food,NULL));
    }
    CHECK(city_occupied_homes(city) == homes && city_served(city) == meals);
    check_unbought_growers(city,number-1);
    if (number >= 6 && !meals_first) first_site(city,spare,number);

    // Buy in both orders. Each site moves off the western parcel while its first batch runs.
    day.jelly = 100+(FREEZER_COUNT-1)*FREEZER_SLOT_PRICE;
    k->stock[APPLE] = 4;
    k->stock[SEA_FLOWER] = 7;
    k->stock[CUP_CORAL] = 2;
    CHECK(day_start(&day,0,FOOD_KELP) && day_production_step(&day,600*SIM_HZ,false));
    CHECK(city_original_collect(city,&day,0));
    for (int i = 0; i < STATION_COUNT; ++i) {
        Station s = meals_first ? i : STATION_COUNT-1-i;
        if (!branch_price(s)) continue;
        Cell at = available_site(city,s);
        next = city->next_id;
        coins = k->coins;
        int slots = city_slots(city,&day,s), jelly = day.jelly;
        CHECK(city_allowance(city_progress(city),s) == (uint64_t)number);
        CHECK(!city_branch_buy(city,&town,s,number+1,spare,0));
        CHECK(city_branch_buy(city,&town,s,number,spare,0) == next);
        const CityBranch *b = city_numbered(city,s,number);
        CHECK(b && b->id == next && b->slots == branch_slots(s) && b->construction == branch_duration(s));
        CHECK(city_locations(city,s,true) == number && city_locations(city,s,false) == number-1);
        CHECK(branch_sites_equal(day.branch_sites,branch_site_bit(s,number)) && city_slots(city,&day,s) == slots);
        CHECK(!city_branch_buy(city,&town,s,number,at,0) && k->coins == coins-branch_price(s));
        int food = shops[s].food, price = shops[s].skip;
        CHECK(!branch_start(city,next,0,food) && !city_branch_finish(city,next,price+1));
        CHECK(city_branch_finish(city,next,price) && !city_branch_finish(city,next,price));
        CHECK(day.jelly == jelly-price && !branch_sites_any(day.branch_sites) &&
              !b->opening && !city_branch_welcome(city,next));
        CHECK(city_locations(city,s,false) == number && city_slots(city,&day,s) == slots+b->slots);
        if (s == FREEZER) {
            for (int j = 1; j < FREEZER_COUNT; ++j) CHECK(branch_add_freezer(city,next,j));
            CHECK(b->slots == FREEZER_COUNT && city_numbered(city,s,4)->slots == 1);
            CHECK(city_slots(city,&day,s) == slots+FREEZER_COUNT && !branch_add_freezer(city,next,FREEZER_COUNT));
        }
        int slot = b->slots-1;
        CHECK(branch_start(city,next,slot,food) && !branch_collect(city,next,slot));
        CHECK(!city_branches_step(city,1,false));
        coins = k->coins;
        CHECK(city_branch_move(city,&town,next,at,0) && !city_at(city,spare) && city_at(city,at) == next);
        CHECK(k->coins == coins && b->jobs[slot].food == food && b->jobs[slot].ticks == day_recipe_ticks(&day,food)-1);
    }
    CHECK(city_branch_count(city) == 8u*(number-1) && city_branches_valid(city,&town));
    check_unbought_growers(city,number-1);
    CHECK(city_branches_step(city,1800*SIM_HZ,false));
    for (int s = 0; s < STATION_COUNT; ++s) {
        if (!branch_price(s)) continue;
        const CityBranch *b = city_numbered(city,s,number);
        int food = shops[s].food, batch = recipes[food].yield;
        CHECK(city_suggest_branch(city,food) == b);
        if (s == FRUIT) {
            // A two-apple pickup needs one more space. Selling just one apple frees it.
            int limit = city_stock_limit(city,&day,APPLE);
            CHECK(limit == 50+20*(number-1) && batch == 2);
            k->stock[APPLE] = limit-1;
            coins = k->coins;
            CHECK(!branch_collect(city,b->id,b->slots-1) && k->stock[APPLE] == limit-1);
            CHECK(day_sell(&day,APPLE,1) && k->coins == coins+4 && k->stock[APPLE] == limit-2);
        }
        int before = k->stock[food];
        int xp = k->xp, proceeds = sale_price(&day,food)*batch;
        coins = k->coins;
        CHECK(proceeds > 0 && !day_sell(&day,food,before+batch));
        CHECK(branch_collect(city,b->id,b->slots-1) && !branch_collect(city,b->id,b->slots-1));
        CHECK(k->stock[food] == before+batch && k->xp == xp+recipes[food].xp && k->coins == coins);
        CHECK(day_sell(&day,food,batch) && k->stock[food] == before && k->coins == coins+proceeds);
    }
}

static void later_locations(bool meals_first)
{
    City *city = four_per_chain();
    Kitchen *k = &day.kitchen;
    k->coins = 500000;
    clear_block(city,(Cell){-1,0});
    Cell spare = {-7,1};
    for (int n = 5; n <= BRANCH_LIMIT; ++n) open_locations(city,n,meals_first,spare);
    CHECK(city_branch_count(city)+8 == 96 && city_occupied_homes(city) == 115 && city_served(city) == 1100);
    CityMilestone preview = city_milestone(city_progress(city),0);
    CHECK(preview.locations == 13 && preview.goal.homes == 125 && preview.goal.meals == 1200);
    // The preview cannot take a worker, ID or payment, even at its goal.
    fill_houses(city,5+10*BRANCH_LIMIT);
    city->homes[0].wish.served += 100;
    city->homes[0].wish.offer += 100;
    check_unbought_growers(city,BRANCH_LIMIT);
    CHECK(city_occupied_homes(city) == 125 && city_served(city) == 1200);
    int coins = k->coins;
    CityId next = city->next_id;
    for (int s = 0; s < STATION_COUNT; ++s) {
        if (!branch_price(s)) continue;
        CHECK(city_allowance(city_progress(city),s) == BRANCH_LIMIT+1 && !city_numbered(city,s,BRANCH_LIMIT+1));
        CHECK(!branch_target(s,13) && !branch_sites_any(branch_site_bit(s,13)) && !counter_index(s,13));
        CHECK(city_branch_check(city,&town,s,spare,0,0) == PLACE_FULL);
        CHECK(!city_branch_buy(city,&town,s,BRANCH_LIMIT+1,spare,0));
    }
    CHECK(city->next_id == next && k->coins == coins && !branch_sites_any(day.branch_sites));
    CHECK(city_work_slots(city,&day) == 2 && city_branch_count(city) == 88 && !city_at(city,spare));
    CHECK(city_branches_valid(city,&town) && day_valid(&day) && city_houses_valid(city,&town));
    city_free(city);
}

static void counter_across_seam(void)
{
    City *city = restaurants();
    clear_block(city,(Cell){-1,0});
    CityHome *h = city->homes+2;
    h->wish.food = BURGER;
    CityId id = counter_location(city,2);
    CHECK(counter_change(city,2,BURGER,1));
    city_street_step(city,HOUSE_STEP+1,false);
    CHECK(counter_assigned(city,h->fish) == 2);
    CHECK(city_branch_move(city,&town,id,(Cell){-8,2},1));
    int coins = day.kitchen.coins;
    day.kitchen.coins = INT_MAX;
    city_street_step(city,50*SIM_HZ,false);
    CHECK(day.kitchen.coins == INT_MAX && counter_held(city,BURGER) == 1 && city_served(city) == 20);
    day.kitchen.coins = coins;
    uint64_t offer = h->wish.offer;
    for (int i = 0; i < 60*SIM_HZ && h->wish.offer == offer; ++i) city_street_step(city,1,false);
    CHECK(h->cell.x < 0 && h->wish.eating && h->wish.previous == BURGER);
    CHECK(city_served(city) == 21 && day.kitchen.coins == coins+meal_coins(BURGER));
    CHECK(!counter_held(city,-1) && !city_deliver(city,h->fish,offer,BURGER,NULL));
    CHECK(city_houses_valid(city,&town) && counters_valid(city) && day_valid(&day));
    city_free(city);
}

static void mixed_counters(void)
{
    City *city = shake_ready();
    place(MARKET);
    place(JUICE_BAR);
    place(ICE_CREAM);
    CHECK(city_sync_story(city,&town));
    CityId second = city_branch_buy(city,&town,SHAKE_BAR,2,bar,0);
    CHECK(second && !counter_open(city));
    city_houses_away(city,SECOND_SHAKE_BUILD,false);
    CHECK(counter_open(city) && !city_second(city,GRILL) && !counter_location(city,COUNTER_GRILL_2));
    CHECK(counter_location(city,COUNTER_GRILL) && counter_location(city,COUNTER_BAKERY));
    CHECK(counter_location(city,COUNTER_JUICE) && counter_location(city,COUNTER_ICE));
    CHECK(!counter_location(city,INT_MIN) && !counter_location(city,COUNTER_SHOPS+1));
    int *stock = day.kitchen.stock;
    day.kelp_harvests = 12;
    day.shakes_made = stock[KELP_SHAKE] = 8;
    CHECK(!counter_change(city,COUNTER_SHAKE,KELP_SHAKE,1));
    CHECK(!counter_change(city,COUNTER_SHAKE_2,KELP_SHAKE,1));
    CHECK(!counter_location(city,COUNTER_SHAKE_2));
    for (int i = 0; i < 2; ++i) {
        Wish *dave = &day.wishes[DAVE];
        day_advance(&day,dave->wait,false);
        dave->food = KELP_SHAKE;
        CHECK(day_deliver(&day,DAVE,dave->served,NULL));
    }
    CHECK(day.kelp_furry && counter_location(city,COUNTER_SHAKE_2) == second);
    CHECK(day_valid(&day) && city_branches_valid(city,&town));
    for (int i = 1; i <= COUNTER_SHOPS; ++i) {
        CHECK(counter_index(counter_station(i),counter_number(i)) == i);
        CHECK(*counter_name(i));
    }
    CHECK(!counter_index(HOME_KITCHEN,1) && !counter_index(JUICER,BRANCH_LIMIT+1));
    CHECK(counter_index(JUICER,2) == COUNTER_JUICE_2 && counter_index(FREEZER,2) == COUNTER_ICE_2);
    CHECK(counter_index(JUICER,3) == COUNTER_JUICE_3 && counter_index(FREEZER,3) == COUNTER_ICE_3);
    CHECK(counter_index(JUICER,4) == COUNTER_JUICE_4 && counter_index(FREEZER,4) == COUNTER_ICE_4);
    CHECK(COUNTER_ICE_2 == 10 && COUNTER_GRILL_3 == 11 && COUNTER_GRILL_4 == 16);
    CHECK(counter_index(GRILL,5) == 21 && counter_index(FREEZER,5) == 25);
    CHECK(counter_index(GRILL,6) == 26 && counter_index(FREEZER,6) == 30);
    CHECK(counter_index(GRILL,7) == 31 && counter_index(SHAKE_BAR,7) == 32 && counter_index(OVEN,7) == 33);
    CHECK(counter_index(JUICER,7) == 34 && counter_index(FREEZER,7) == 35);
    CHECK(counter_index(GRILL,8) == 36 && counter_index(SHAKE_BAR,8) == 37 && counter_index(OVEN,8) == 38);
    CHECK(counter_index(JUICER,8) == 39 && counter_index(FREEZER,8) == 40);
    CHECK(counter_index(GRILL,9) == 41 && counter_index(SHAKE_BAR,9) == 42 && counter_index(OVEN,9) == 43);
    CHECK(counter_index(JUICER,9) == 44 && counter_index(FREEZER,9) == 45);
    CHECK(counter_index(GRILL,10) == 46 && counter_index(SHAKE_BAR,10) == 47 && counter_index(OVEN,10) == 48);
    CHECK(counter_index(JUICER,10) == 49 && counter_index(FREEZER,10) == 50);
    CHECK(counter_index(GRILL,11) == 51 && counter_index(SHAKE_BAR,11) == 52 && counter_index(OVEN,11) == 53);
    CHECK(counter_index(JUICER,11) == 54 && counter_index(FREEZER,11) == 55);
    CHECK(counter_index(GRILL,12) == 56 && counter_index(SHAKE_BAR,12) == 57 && counter_index(OVEN,12) == 58);
    CHECK(counter_index(JUICER,12) == 59 && counter_index(FREEZER,12) == 60);
    CHECK(COUNTER_SHOPS == 60 && COUNTER_SHOPS*COUNTER_SIZE == 240);
    CHECK(!counter_change(city,COUNTER_JUICE,KELP_SHAKE,1));
    CHECK(!counter_change(city,COUNTER_BAKERY,BUN,1));
    CHECK(!counter_change(city,COUNTER_ICE,BANANA_ICE,1));
    CHECK(!counter_change(city,COUNTER_ICE,APPLE_JUICE,1));
    CHECK(!counter_change(city,COUNTER_GRILL,TOAST,1));

    // Market purchases and Patrick's stash share space with held food.
    stock[TOAST] = city_stock_limit(city,&day,TOAST);
    CHECK(counter_change(city,COUNTER_BAKERY,TOAST,2));
    day.market = (MarketStock){.round=2};
    CHECK(day_market_offer(&day,0).food == TOAST);
    CHECK(!city_market_buy(city,&day,0));
    CHECK(day_sell(&day,TOAST,1) && city_market_buy(city,&day,0));
    CHECK(!city_batch_fits(city,&day,TOAST));
    CHECK(counter_change(city,COUNTER_BAKERY,TOAST,-2));
    CHECK(stock[TOAST] == city_stock_limit(city,&day,TOAST));
    stock[SEA_SALT] = city_stock_limit(city,&day,SEA_SALT);
    CHECK(counter_change(city,COUNTER_ICE,SEA_SALT,1));
    CHECK(day_stash_start(&day) && day_work_enter(&day,PATRICK));
    CHECK(day_production_step(&day,STASH_TICKS,false));
    CHECK(!city_work_claim(city,&day,PATRICK,NULL) && day.stash);
    CHECK(day_sell(&day,SEA_SALT,1) && city_work_claim(city,&day,PATRICK,NULL));
    CHECK(counter_change(city,COUNTER_ICE,SEA_SALT,-1));
    CHECK(stock[SEA_SALT] == city_stock_limit(city,&day,SEA_SALT));
    stock[APPLE_JUICE] = 4;
    CHECK(counter_change(city,COUNTER_JUICE,APPLE_JUICE,1) && stock[APPLE_JUICE] == 3);
    CHECK(counter_change(city,COUNTER_JUICE,APPLE_JUICE,-1));
    CHECK(stock[APPLE_JUICE] == 4 && !counter_held(city,-1));

    // Walk to the bottle restaurant twice. Both servings are held and
    // unavailable to a manual drag, but the second taste can still roll.
    city_street_step(city,HOUSE_DOOR,false);
    CityHome *h = city->homes;
    h->wish.food = KELP_SHAKE;
    CHECK(civilian_hungry(h) && counter_change(city,COUNTER_SHAKE_2,KELP_SHAKE,2));
    CHECK(day_sell(&day,KELP_SHAKE,stock[KELP_SHAKE]) && !stock[KELP_SHAKE]);
    CHECK(!city_deliver(city,h->fish,h->wish.offer,KELP_SHAKE,NULL));
    int coins = day.kitchen.coins;
    for (int i = 0; i < 100*SIM_HZ && h->wish.shakes < 2; ++i)
        city_street_step(city,1,true);
    CHECK(h->wish.shakes == 2 && h->wish.fur_ticks == FUR_TICKS);
    CHECK(!h->wish.shake_window && h->wish.previous == KELP_SHAKE);
    CHECK(!counter_held(city,-1) && day.kitchen.coins == coins+2*meal_coins(KELP_SHAKE));
    CHECK(day.shakes_served == 2 && city_served(city) == 52 && !day.kelp_reward);
    CHECK(counters_valid(city) && day_valid(&day));
    city_free(city);
}

static void pickup_deadlines(void)
{
    City *city = restaurants();
    CityHome *a = city->homes, *b = city->homes+1;
    a->wish.food = b->wish.food = BURGER;
    a->wish.age = WISH_TICKS-2;
    CHECK(counter_change(city,2,BURGER,1));
    CHECK(counter_step(city) && counter_assigned(city,b->fish) == 2);
    CHECK(!counter_assigned(city,a->fish) && counter_change(city,2,BURGER,-1));
    b->wish.food = b->wish.excluded == TOAST ? SALAD : TOAST;

    // At one stride from the entrance, expiry on the arrival tick takes
    // precedence. One more tick is enough to complete this order.
    a->cell = a->next = (Cell){27,4};
    a->elapsed = a->rest = 0;
    a->wish.age = WISH_TICKS-HOUSE_STEP;
    CHECK(counter_change(city,2,BURGER,1));
    counter_step(city);
    CHECK(!counter_assigned(city,a->fish) && counter_held(city,BURGER) == 1);
    CHECK(counter_change(city,2,BURGER,-1));
    --a->wish.age;
    CHECK(counter_change(city,2,BURGER,1) && counter_step(city));
    CHECK(counter_assigned(city,a->fish) == 2);
    city_street_step(city,HOUSE_STEP,true);
    CHECK(!counter_held(city,BURGER) && a->wish.eating && city_served(city) == 21);
    city_free(city);
}

static void counter_detour(void)
{
    City *city = restaurants();
    CityId id = counter_location(city,2);
    CHECK(city_branch_move(city,&town,id,(Cell){4,14},3));
    // The oldest request is cut off. Of the two equally old requests,
    // diner 1 is only three tiles from the north doors but must walk around
    // the grill. Diner 2 has a clear five-step walk along the frontage.
    CityHome *h = city->homes;
    const Cell start[] = {{3,10},{3,15},{13,13}};
    for (int i = 0; i < 3; ++i) {
        h[i].wish.food = BURGER;
        h[i].wish.age = i ? 1 : 2;
        h[i].cell = h[i].next = start[i];
        CityRoute route = city_route(city,start[i],id);
        if (!i) CHECK(route.status == CITY_ROUTE_BLOCKED);
        else CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count == (i == 1 ? 13 : 5));
        city_route_free(&route);
    }
    CHECK(city_houses_valid(city,&town) && counter_change(city,2,BURGER,1));
    CHECK(counter_step(city) && counter_assigned(city,h[2].fish) == 2);
    CHECK(!counter_assigned(city,h[0].fish) && !counter_assigned(city,h[1].fish));
    CHECK(h[2].next.x == 12 && h[2].next.y == 13 && counters_valid(city));
    city_free(city);
}

// Inject failures only in this copy of the counter walker.
static int route_calls, failed_route, step_checks;
static bool fail_queue;

static void *retry_malloc(size_t bytes)
{
    if (!fail_queue) return malloc(bytes);
    fail_queue = false;
    return NULL;
}

static CityRoute retry_route(const City *city, Cell start, CityId id, CityBlockedFn blocked,
                             void *context, CityRouteCosts *costs)
{
    if (++route_calls == failed_route) return (CityRoute){.status=CITY_ROUTE_NO_MEMORY};
    return city_route_candidate(city,start,id,blocked,context,costs);
}

static int count_step(const City *city, Cell c)
{
    ++step_checks;
    return city_step_cost(city,c);
}

#define malloc retry_malloc
#define city_step_cost count_step
#define city_route_candidate retry_route
#define counter_step retry_counter_step
#define counter_replan retry_counter_replan
#include "core/counter_walk.c"
#undef counter_replan
#undef counter_step
#undef city_route_candidate
#undef city_step_cost
#undef malloc

static void counter_route_retry(void)
{
    City *city = restaurants();
    CityHome *a = city->homes, *b = a+1;
    a->wish.food = b->wish.food = BURGER;
    a->cell = a->next = (Cell){27,4};
    b->cell = b->next = (Cell){28,4};
    CHECK(counter_change(city,2,BURGER,2));
    // A is already shortlisted when B's route fails. Keeping A on the
    // retry would put A in both places and leave B without a claim.
    route_calls = 0;
    failed_route = 2;
    CHECK(retry_counter_step(city) && route_calls > 2);
    const CounterPortion *p = city->counters[COUNTER_GRILL_2-1];
    CHECK(p[0].fish == a->fish && p[1].fish == b->fish && counters_valid(city));
    city_free(city);
}

static void counter_queue_retry(void)
{
    City *city = restaurants();
    CityHome *h = city->homes;
    // All five prefer grill 2. Grill 1 has just one portion, but must
    // retain its fifth choice after the four older wishes take grill 2.
    for (int i = 0; i < 5; ++i) {
        h[i].wish.food = BURGER;
        h[i].wish.age = i;
        h[i].cell = h[i].next = (Cell){27,4};
    }
    CHECK(counter_change(city,1,BURGER,1) && counter_change(city,2,BURGER,4));
    route_calls = failed_route = 0;
    fail_queue = true;
    CHECK(retry_counter_step(city) && !fail_queue);
    CHECK(city->counters[COUNTER_GRILL-1][0].fish == h[0].fish);
    for (int i = 0; i < 4; ++i)
        CHECK(city->counters[COUNTER_GRILL_2-1][i].fish == h[4-i].fish);
    CHECK(counters_valid(city));
    city_free(city);
}

static void full_grill_queues(void)
{
    enum { HOMES = 5+10*(BRANCH_LIMIT-1), SERVINGS = COUNTER_SIZE*BRANCH_LIMIT };
    City *city = restaurants();
    fill_houses(city,HOMES);
    clear_block(city,(Cell){-1,0});
    clear_block(city,(Cell){4,0});
    for (int i = 0; i < HOMES; ++i) {
        CityHome *h = city->homes+i;
        h->wish.served = 10;
        h->wish.offer = 11+i;
        h->wish.food = h->wish.previous = h->favorite = BURGER;
        h->wish.fallback = SALAD;
        h->wish.excluded = TOAST;
        h->phase = HOUSE_STROLL;
        h->elapsed = h->rest = 0;
        h->cell = h->next = (Cell){-8,8};
    }
    for (int n = 3; n <= BRANCH_LIMIT; ++n) {
        CHECK(city_branch_buy(city,&town,GRILL,n,available_site(city,GRILL),0));
        city_houses_away(city,SECOND_GRILL_BUILD,false);
    }
    day.kitchen.stock[BURGER] = city_stock_limit(city,&day,BURGER);
    for (int n = 1; n <= BRANCH_LIMIT; ++n)
        CHECK(counter_change(city,counter_index(GRILL,n),BURGER,COUNTER_SIZE));

    // Every diner can reach every counter. The heap needs HOMES entries
    // per address; the bounded retry may need the last of SERVINGS choices.
    int assigned[HOMES];
    for (int retry = 0; retry <= 1; ++retry) {
        fail_queue = retry;
        failed_route = route_calls = 0;
        CHECK(retry_counter_step(city) && !fail_queue && counters_valid(city));
        for (int i = 0; i < HOMES; ++i) {
            CityHome *h = city->homes+i;
            int shop = counter_assigned(city,h->fish);
            CHECK(!!shop == (i < SERVINGS));
            if (retry) CHECK(shop == assigned[i]);
            else {
                assigned[i] = shop;
                counter_release(city,h->fish);
                h->next = h->cell;
            }
        }
    }
    city_free(city);
}

static void stranded_diners(void)
{
    City *city = restaurants();
    CHECK(city_branch_move(city,&town,counter_location(city,2),(Cell){4,14},3));
    CityHome *h = city->homes;
    // Four older requests are trapped in the same pocket as in counter_detour.
    // The failed route must not trigger a second search from the open shop.
    for (int i = 0; i < 5; ++i) {
        h[i].wish.food = BURGER;
        h[i].wish.age = 5-i;
        h[i].cell = h[i].next = i == 4 ? (Cell){13,13} : (Cell){3,10};
    }
    CHECK(city_houses_valid(city,&town) && counter_change(city,2,BURGER,1));
    step_checks = route_calls = failed_route = 0;
    CHECK(retry_counter_step(city) && counter_assigned(city,h[4].fish) == 2);
    // One blocked route and one winner. The walker's own reachability
    // checks visit at most one parcel plus the entrance steps.
    CHECK(route_calls == 2 && step_checks <= 4*CITY_CELLS+2*DAY_EDGE);
    city_free(city);
}

static void blocked_counter(void)
{
    City *city = restaurants();
    clear_block(city,(Cell){-1,0});
    CityId id = counter_location(city,2);
    Cell edge = {-9,2};
    CityHome *h = city->homes+2;
    h->wish.food = BURGER;
    int stock = day.kitchen.stock[BURGER];
    // This rear-facing entrance opens onto unowned land. A walk to some
    // other side of the building cannot complete the pickup.
    CHECK(city_branch_move(city,&town,id,edge,2) && counter_change(city,2,BURGER,1));
    city_street_step(city,SIM_HZ*2,true);
    CHECK(!counter_assigned(city,h->fish) && counter_held(city,BURGER) == 1);
    CHECK(city_branch_move(city,&town,id,edge,0));
    city_street_step(city,HOUSE_STEP,false);
    CHECK(counter_assigned(city,h->fish) == 2);
    CHECK(city_branch_move(city,&town,id,edge,2));
    CHECK(!counter_assigned(city,h->fish) && counter_held(city,BURGER) == 1);
    CHECK(city_branch_move(city,&town,id,edge,0));
    CHECK(city_pave(city,(Cell){-3,3},true));
    city_street_step(city,HOUSE_STEP,false);
    CHECK(city_pave(city,(Cell){-3,3},false));
    // On the last walking tick a hand delivery wins the race. Its claim
    // must clear even if the remaining portion could still be collected.
    int ticks = 0;
    for (; ticks < SIM_HZ*40; ++ticks) {
        if (h->elapsed == HOUSE_STEP-1) {
            CityRoute route = city_route(city,h->next,id);
            bool arrival = route.status == CITY_ROUTE_ENTRANCE && !route.count;
            city_route_free(&route);
            if (arrival) break;
        }
        city_street_step(city,1,false);
    }
    CHECK(ticks < SIM_HZ*40 && counter_assigned(city,h->fish) == 2);
    int coins = day.kitchen.coins;
    CHECK(city_deliver(city,h->fish,h->wish.offer,BURGER,NULL));
    city_street_step(city,1,false);
    CHECK(counter_held(city,BURGER) == 1 && !counter_assigned(city,h->fish));
    CHECK(city_served(city) == 21 && day.kitchen.coins == coins+meal_coins(BURGER));
    CHECK(counter_change(city,2,BURGER,-1) && day.kitchen.stock[BURGER] == stock-1);
    CHECK(city_houses_valid(city,&town) && counters_valid(city) && day_valid(&day));
    city_free(city);
}

static void branch_targets(void)
{
    CHECK(branch_price(GRILL) == 5000 && branch_duration(GRILL) == 120*SIM_HZ && branch_builder(GRILL) == GRILL_BUILDER);
    CHECK(branch_price(SHAKE_BAR) == 2500 && branch_duration(SHAKE_BAR) == 300*SIM_HZ &&
          branch_builder(SHAKE_BAR) == SHAKE_BUILDER);
    CHECK(branch_price(OVEN) == 2000 && branch_duration(OVEN) == 60*SIM_HZ && branch_slots(OVEN) == 3);
    CHECK(branch_price(FRUIT) == 2500 && branch_duration(FRUIT) == 120*SIM_HZ && branch_slots(FRUIT) == 2);
    CHECK(branch_slots(GRILL) == 2 && branch_slots(SHAKE_BAR) == 2);
    CHECK(branch_price(JUICER) == 3000 && branch_duration(JUICER) == 300*SIM_HZ && branch_slots(JUICER) == 2);
    CHECK(branch_price(FREEZER) == 6500 && branch_duration(FREEZER) == 300*SIM_HZ && branch_slots(FREEZER) == 1);
    CHECK(branch_price(FLORIST) == 7000 && branch_duration(FLORIST) == 300*SIM_HZ && branch_slots(FLORIST) == 1);
    CHECK(branch_price(PERFUMERY) == 10000 && branch_duration(PERFUMERY) == 300*SIM_HZ && branch_slots(PERFUMERY) == 1);
    CHECK(!branch_price(POTS) && !branch_slots(POTS) && !branch_builder(POTS));
    CHECK(!branch_price(FARM) && !branch_duration(STATION_COUNT) && !branch_builder((Station)-1));
    CHECK(!branch_slots(FARM) && !branch_slots(STATION_COUNT) && !branch_slots((Station)-1));
    CHECK(!branch_building(NULL,OVEN) && !branch_building(&day,STATION_COUNT));
    CHECK(!branch_sites_any(branch_site_bit((Station)-1,3)) && !branch_target(STATION_COUNT,2));
    CHECK(BRANCH_LIMIT == 12 && branch_target(GRILL,2) == LOT_COUNT+1);
    CHECK(BRANCH_SITE_COUNT == 88 && BRANCH_SITE_WORDS == 3);
    CHECK(branch_target(GRILL,7) == 159 && branch_target(PERFUMERY,7) == 166);
    const Station order[] = {GRILL,SHAKE_BAR,OVEN,FRUIT,JUICER,FREEZER,FLORIST,PERFUMERY};
    for (int i = 0; i < 8; ++i) {
        BranchSites eighth = {{0,UINT32_C(1) << (16+i)}}; // Construction bits 48–55.
        BranchSites ninth = {{0,UINT32_C(1) << (24+i)}};  // Construction bits 56–63.
        BranchSites tenth = {{0,0,UINT32_C(1) << i}};     // Construction bits 64–71.
        BranchSites eleventh = {{0,0,UINT32_C(1) << (8+i)}}; // Construction bits 72–79.
        BranchSites twelfth = {{0,0,UINT32_C(1) << (16+i)}}; // Construction bits 80–87.
        CHECK(branch_target(order[i],8) == 167+i && branch_sites_equal(branch_site_bit(order[i],8),eighth));
        CHECK(branch_target(order[i],9) == 175+i && branch_sites_equal(branch_site_bit(order[i],9),ninth));
        CHECK(branch_target(order[i],10) == 183+i && branch_sites_equal(branch_site_bit(order[i],10),tenth));
        CHECK(branch_target(order[i],11) == 191+i && branch_sites_equal(branch_site_bit(order[i],11),eleventh));
        CHECK(branch_target(order[i],12) == 199+i && branch_sites_equal(branch_site_bit(order[i],12),twelfth));
    }
    CHECK(PLOT_COUNT+CITY_PLOTS == 144 && TREE_LIMIT == 288 && POT_LIMIT == 72);
    for (int lot = 70; lot <= 117; ++lot) {
        CHECK(branch_builder_station(lot+1) == STATION_COUNT && !branch_builder_number(-(lot+1)));
    }
    BranchSites bit31 = {{UINT32_C(1)<<31}};
    CHECK(branch_sites_equal(branch_site_bit(PERFUMERY,5),bit31));
    BranchSites unchanged = bit31;
    branch_site_set(&unchanged,GRILL,BRANCH_LIMIT+1,true);
    branch_site_set(&unchanged,STATION_COUNT,5,false);
    CHECK(branch_sites_equal(unchanged,bit31));
    int last = branch_target(PERFUMERY,BRANCH_LIMIT);
    CHECK(last == LOT_COUNT+8*(BRANCH_LIMIT-1));
    const int invalid[] = {INT_MIN,INT_MAX,0,LOT_COUNT,-LOT_COUNT,last+1,-last-1};
    for (size_t i = 0; i < sizeof invalid/sizeof *invalid; ++i) {
        CHECK(branch_builder_station(invalid[i]) == STATION_COUNT && !branch_builder_number(invalid[i]));
        CHECK(!branch_target(GRILL,invalid[i]) && !branch_sites_any(branch_site_bit(GRILL,invalid[i])));
    }
    BranchSites bits = {0};
    for (int s = 0; s < STATION_COUNT; ++s) {
        int owner = branch_builder(s);
        if (owner) {
            CityProgress six = chain_goal(s,6), seven = chain_goal(s,7), eight = chain_goal(s,8);
            CHECK(six.homes == 55 && six.meals == 500 && seven.homes == 65 && seven.meals == 600);
            CHECK(eight.homes == 75 && eight.meals == 700);
            CityProgress nine = chain_goal(s,9);
            CHECK(nine.homes == 85 && nine.meals == 800);
            CityProgress ten = chain_goal(s,10);
            CHECK(ten.homes == 95 && ten.meals == 900);
            CityProgress eleven = chain_goal(s,11);
            CHECK(eleven.homes == 105 && eleven.meals == 1000);
            CityProgress twelve = chain_goal(s,12);
            CHECK(twelve.homes == 115 && twelve.meals == 1100);
        }
        for (int n = 2; n <= BRANCH_LIMIT; ++n) {
            int target = branch_target(s,n);
            if (!owner) {
                CHECK(!target && !branch_sites_any(branch_site_bit(s,n)));
                continue;
            }
            CHECK(target == owner+(n-2)*8 && !branch_site_has(bits,s,n));
            int bit = target-GRILL_BUILDER;
            BranchSites expected = {0};
            expected.words[bit/32] = UINT32_C(1) << (bit%32);
            CHECK(branch_sites_equal(branch_site_bit(s,n),expected));
            branch_site_set(&bits,s,n,true);
            CHECK(branch_site_has(bits,s,n));
            CHECK(branch_builder_station(target) == (Station)s && branch_builder_station(-target) == (Station)s);
            CHECK(branch_builder_number(target) == n && branch_builder_number(-target) == n);
        }
    }
    // At every word boundary Perfume ends one word and the next Grill starts another.
    for (int w = 1; w < BRANCH_SITE_WORDS; ++w) {
        int n = 2+4*w;
        BranchSites pair = branch_site_bit(PERFUMERY,n-1);
        branch_site_set(&pair,GRILL,n,true);
        CHECK(pair.words[w-1] == (UINT32_C(1)<<31) && pair.words[w] == 1);
        branch_site_set(&pair,PERFUMERY,n-1,false);
        CHECK(branch_sites_any(pair) && branch_sites_equal(pair,branch_site_bit(GRILL,n)));
    }
    for (int t = GRILL_BUILDER; t <= last; ++t) {
        Station s = branch_builder_station(t);
        int n = branch_builder_number(t);
        CHECK(branch_site_has(bits,s,n) && branch_sites_any(bits));
        branch_site_set(&bits,s,n,false);
        CHECK(!branch_site_has(bits,s,n));
    }
    CHECK(!branch_sites_any(bits));
}

int main(void)
{
    branch_targets();
    CHECK(!city_second(NULL,SHAKE_BAR));
    availability();
    moves();
    shared_work();
    restore();
    two_sites(false);
    two_sites(true);
    paired_grill_sites(2);
    paired_grill_sites(3);
    purchase_order();
    later_locations(false);
    later_locations(true);
    eight_shops();
    before_first_pot();
    gift_slots();
    gift_production();
    // Nine pairs of shops can run the full menu with either pot count.
    expanded_gifts(false,42);
    expanded_gifts(true,42);
    expanded_gifts(false,48);
    expanded_gifts(true,48);
    expanded_gifts(false,54);
    expanded_gifts(true,54);
    expanded_gifts(false,60);
    expanded_gifts(true,60);
    expanded_gifts(false,66);
    expanded_gifts(true,66);
    expanded_gifts(false,72);
    expanded_gifts(true,72);
    pantry_production();
    freezer_slots();
    cold_production();
    inventory();
    counter_trip();
    counter_across_seam();
    blocked_counter();
    pickup_deadlines();
    counter_detour();
    counter_route_retry();
    counter_queue_retry();
    full_grill_queues();
    stranded_diners();
    mixed_counters();
    puts("Branch purchases, shared work, signed moves and interleaved addresses passed.");
    return 0;
}
