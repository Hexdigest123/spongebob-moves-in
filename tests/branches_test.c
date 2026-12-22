/* HEX-590 / HEX-591 / HEX-594: permanent shops share land, IDs and builders with civilian homes. */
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
static const Cell bakery = {28,5};
static const Cell market = {32,3};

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
    before.branch_sites = 1u << GRILL;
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
    REJECT(station,JUICER);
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
        int owner = branch_builder(city_branch(city,i)->station);
        for (int sign = -1; sign <= 1; sign += 2) {
            day.builder = sign*owner;
            size_t bytes = day_encode(&day,data);
            CHECK(bytes && day_decode(&plain,data,bytes) && day.builder == sign*owner);
            CHECK(!plain.branch_sites && !plain.builder);
        }
    }
    day.builder = 0;
    City *copy = city_import(&plain,11);
    CHECK(copy);
    for (size_t i = 0; i < city_home_count(city); ++i)
        CHECK(city_house_restore(copy,&town,*city_home(city,i)));
    CityBranch a = *city_branch(city,0), b = *city_branch(city,1), bad = b;
    CHECK(city_branch_restore(copy,&town,a));
    bad.station = a.station;
    bad.construction = 1;
    CHECK(!city_branch_restore(copy,&town,bad));
    bad = b;
    bad.id = a.id;
    CHECK(!city_branch_restore(copy,&town,bad));
    bad.id = a.id+2; // The interleaved household's fish.
    CHECK(!city_branch_restore(copy,&town,bad));
    CHECK(city_branch_restore(copy,&town,b) && copy->next_id == city->next_id);
    CHECK(city_branches_valid(copy,&town) && city_houses_valid(copy,&town));
    CHECK(branch_building(copy->story,GRILL) && branch_building(copy->story,SHAKE_BAR));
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
    day.branch_sites &= ~(1u << SHAKE_BAR);
    CHECK(!work_valid(&day) && !city_branches_valid(city,&town));
    day.branch_sites |= 1u << SHAKE_BAR;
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
    CHECK(!day.builder && !day.branch_sites && city_work_slots(city,&day) == 2);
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

static City *pantry_shops(bool market_first)
{
    City *city = shake_ready();
    place(MARKET);
    place(LEMON_TREE);
    place(LIME_TREE);
    CHECK(city_sync_story(city,&town));
    for (int i = 0; i < 5; ++i) {
        if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
        CHECK(city_house_buy(city,&town,(Cell){3+i*4,1},1));
    }
    CivilianWish *wish = &city->homes[0].wish;
    wish->served = 100;
    wish->offer = 101;
    CHECK(city_occupied_homes(city) == 14 && city_served(city) == 100);
    CHECK(!city_branch_buy(city,&town,OVEN,2,bakery,0));
    CHECK(!city_branch_buy(city,&town,FRUIT,2,market,0));
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    CHECK(city_occupied_homes(city) == 15);
    --wish->served;
    CHECK(!city_branch_buy(city,&town,OVEN,2,bakery,0));
    CHECK(!city_branch_buy(city,&town,FRUIT,2,market,0));
    ++wish->served;

    Station first = market_first ? FRUIT : OVEN, second = market_first ? OVEN : FRUIT;
    Cell a = market_first ? market : bakery, b = market_first ? bakery : market;
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    int lot = market_first ? MARKET_LOT : BAKERY_LOT;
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
    CHECK(two == one+1 && day.kitchen.coins == coins-4500 && day.builder == -branch_builder(first));
    CHECK(day.branch_sites == ((1u << OVEN) | (1u << FRUIT)));
    CHECK(!city_work_slots(city,&day) && !city_branch_buy(city,&town,GRILL,2,shop,0));
    CHECK(!city_send_builder(city,two) && !city_send_builder(city,one) && !day_work_start(&day,PATRICK));
    CHECK(!branch_boost(city,one,5) && !branch_start(city,one,0,market_first ? APPLE : BUN));
    CHECK(city_slots(city,&day,OVEN) == day_slots(&day,OVEN) && city_slots(city,&day,FRUIT) == 3);
    CHECK(city_branches_valid(city,&town) && day_valid(&day));
    const CityBranch *left = city_location(city,one), *right = city_location(city,two);
    CHECK(left == city_second(city,first) && right == city_second(city,second));
    CHECK(left->slots == branch_slots(first) && right->slots == branch_slots(second));
    CHECK(!city_branches_step(city,1,true) && left->construction == branch_duration(first)-20);
    day.builder = branch_builder(first);
    CHECK(city_branch_move(city,&town,two,b,1) && day.builder == branch_builder(first));
    city_houses_away(city,1,true);
    CHECK(left->construction == branch_duration(first)-60 && right->construction == branch_duration(second)-40);
    CHECK(city_branch_move(city,&town,one,a,2) && day.builder == -branch_builder(first));
    CHECK(city_at(city,a) == one && city_at(city,b) == two && day.kitchen.coins == coins-4500);
    CHECK(!city_branch_move(city,&town,one,b,0));

    // The branch record owns both the site and Patrick's assignment.
    uint8_t bytes[DAY_SAVE_BYTES];
    FirstDay plain;
    size_t size = day_encode(&day,bytes);
    CHECK(size && day_decode(&plain,bytes,size) && !plain.builder && !plain.branch_sites);
    day.builder = INT_MIN;
    CHECK(!work_valid(&day));
    day.builder = branch_builder(first);
    uint32_t active = day.branch_sites;
    day.branch_sites = 0;
    CHECK(!work_valid(&day) && !city_branches_valid(city,&town));
    day.branch_sites = active;
    CHECK(day_valid(&day) && city_branches_valid(city,&town));
    int cost = branch_skip_cost(right), jelly = day.jelly;
    CHECK(cost == (market_first ? 2 : 4) && city_branch_finish(city,two,cost));
    CHECK(!city_branch_finish(city,two,cost) && !city_branch_welcome(city,two) && !right->opening);
    CHECK(day.builder == branch_builder(first) && !branch_building(&day,second));
    CHECK(city_work_slots(city,&day) == 1 && day.jelly == jelly-cost);
    city_houses_away(city,left->construction/2-1,false);
    CHECK(left->construction == 2 && branch_building(&day,first));
    CHECK(city_branches_step(city,1,false) && !left->opening && !city_branch_welcome(city,one));
    CHECK(!day.builder && !day.branch_sites && !city_send_builder(city,one));
    CHECK(!city_branches_step(city,1,false) && city_work_slots(city,&day) == 2);
    CHECK(day.kitchen.coins == coins-4500 && day.kitchen.xp == xp && day.jelly == jelly-cost);
    CHECK(city_branches_valid(city,&town) && city_houses_valid(city,&town) && day_valid(&day));
    return city;
}

static void four_shops(void)
{
    City *city = pantry_shops(true);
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
    CHECK(city_attach(copy,&day));
    CHECK(branch_collect(copy,city_second(copy,FRUIT)->id,1));
    CHECK(branch_collect(copy,city_second(copy,OVEN)->id,2));
    CHECK(!branch_collect(copy,grill,0) && !branch_collect(copy,shake,1));
    city_free(copy);
    city_free(city);
}

static void pantry_production(void)
{
    City *city = pantry_shops(false);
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

static void west_block(City *city)
{
    CityQuote q;
    CHECK(city_quote(city,(Cell){-1,0},&q) && city_purchase(city,q));
    for (int x = -9; x < 0; ++x)
        for (int y = 0; y < 9; ++y)
            if (city_obstacle(city,(Cell){x,y})) {
                CHECK(city_clear(city,(Cell){x,y},0));
                day.outer_cleared = true;
            }
}

static void counter_across_seam(void)
{
    City *city = restaurants();
    west_block(city);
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
    CHECK(!counter_index(HOME_KITCHEN,1) && !counter_index(JUICER,2));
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

static void blocked_counter(void)
{
    City *city = restaurants();
    west_block(city);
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

int main(void)
{
    CHECK(branch_price(GRILL) == 5000 && branch_duration(GRILL) == 120*SIM_HZ && branch_builder(GRILL) == GRILL_BUILDER);
    CHECK(branch_price(SHAKE_BAR) == 2500 && branch_duration(SHAKE_BAR) == 300*SIM_HZ &&
          branch_builder(SHAKE_BAR) == SHAKE_BUILDER);
    CHECK(branch_price(OVEN) == 2000 && branch_duration(OVEN) == 60*SIM_HZ && branch_slots(OVEN) == 3);
    CHECK(branch_price(FRUIT) == 2500 && branch_duration(FRUIT) == 120*SIM_HZ && branch_slots(FRUIT) == 2);
    CHECK(branch_slots(GRILL) == 2 && branch_slots(SHAKE_BAR) == 2);
    CHECK(!branch_price(JUICER) && !branch_duration(STATION_COUNT) && !branch_builder((Station)-1));
    CHECK(!branch_slots(JUICER) && !branch_slots(STATION_COUNT) && !branch_slots((Station)-1));
    CHECK(!branch_building(NULL,OVEN) && !branch_building(&day,STATION_COUNT));
    CHECK(branch_builder_station(INT_MIN) == STATION_COUNT && branch_builder_station(0) == STATION_COUNT);
    for (int s = 0; s < STATION_COUNT; ++s) {
        int owner = branch_builder(s);
        if (owner) CHECK(branch_builder_station(owner) == (Station)s && branch_builder_station(-owner) == (Station)s);
    }
    CHECK(!city_second(NULL,SHAKE_BAR));
    availability();
    moves();
    shared_work();
    restore();
    two_sites(false);
    two_sites(true);
    four_shops();
    pantry_production();
    inventory();
    counter_trip();
    counter_across_seam();
    blocked_counter();
    pickup_deadlines();
    mixed_counters();
    puts("Branch purchases, shared work, signed moves and interleaved addresses passed.");
    return 0;
}
