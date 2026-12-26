#include "core/city_clear.h"
#include "core/city_internal.h"
#include "core/level.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay day;
static Town town;
static const uint64_t seed = UINT64_C(0xe4f1020304050607);

static void place(int kind)
{
    for (int y = 5; y < TOWN_SIZE; ++y)
        for (int x = 1; x < TOWN_SIZE; ++x) {
            Object o = {kind,x,y};
            if (day_check(&day,&town,o,-1) != PLACE_OK) continue;
            CHECK(day_build(&day,&town,o));
            return;
        }
    CHECK(false);
}

// Exactly seventeen Story residents and only the Full house stamp.
static void full_town(void)
{
    day_init(&day);
    CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    day.harvests = 63;
    day.kitchen.coins = 500000;
    day.kitchen.stock[BURGER] = 4;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,24,13}) && day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}));
    day.sectors = 0xffff;
    CHECK(day_start_clearing(&day,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&day,&town,(Object){MOAI,10,16}));
    CHECK(day_build(&day,&town,(Object){ROCK_HOME,15,21}));
    CHECK(day_build(&day,&town,(Object){NET_STORE,12,6}));
    day.kitchen.xp = passport_xp(35);
    const int sites[] = {BOATING_SCHOOL,PUFF_HOME,MUSEUM,JUDY_HOME,HARRY_HOME,TREEDOME,
                         POLICE_STATION,CHUM_BUCKET,GOO_SIGN,ANCHOR_HOME,CINEMA,JAIL};
    for (size_t i = 0; i < sizeof sites/sizeof sites[0]; ++i) place(sites[i]);
    day.larry_met = 1;
    place(GYM);
    CHECK(day_welcome_gene(&day) && day_welcome_neptune(&day));
    CHECK(day_population(&day) == FULL_TOWN && passport_claim(&day,35,NULL));
    CHECK(day_valid(&day) && day_housing_status(&day) == HOUSING_READY);
}

static City *start(void)
{
    full_town();
    City *city = city_import(&day,seed);
    CHECK(city && city_attach(city,&day));
    return city;
}

static void footprint(const City *city, Cell at, CityId id)
{
    for (int j = 0; j < 4; ++j)
        CHECK(city_at(city,(Cell){at.x+j%2,at.y+j/2}) == id);
}

static void availability(void)
{
    full_town();
    Cell at = {5,29};
    CHECK(!city_home_count(NULL) && !city_occupied_homes(NULL) && !city_address(NULL,0));
    CHECK(!city_address(NULL,CITY_DYNAMIC) && !city_address(NULL,CITY_DYNAMIC+1));
    CHECK(!city_home(NULL,0) && !city_house_buy(NULL,&town,at,0));
    CHECK(!*city_first_name(-1) && !*city_first_name(INT_MAX));
    City *city = city_import(&day,seed);
    CHECK(city && !city_house_buy(city,&town,at,0) && city_attach(city,&day));
    day.stamps = 0;
    CHECK(!city_house_buy(city,&town,at,0));
    CHECK(passport_claim(&day,35,NULL));
    day.kitchen.coins = HOUSE_PRICE-1;
    CHECK(!city_house_buy(city,&town,at,0) && day.kitchen.coins == HOUSE_PRICE-1);
    day.kitchen.coins++;
    FirstDay before = day;
    Town layout = town;
    CHECK(!city_house_buy(city,NULL,at,0) && !city_house_buy(city,&town,at,4));
    CHECK(!city_house_buy(city,&town,(Cell){INT_MIN,INT_MAX},0));
    CHECK(!city_house_buy(city,&town,day.opening[0],0));
    CHECK(!city_house_move(city,&town,0,at,0) && !city_house_move(city,&town,1,at,0));
    CHECK(!city->expanded_save && !city_home_count(city) && city->next_id == CITY_DYNAMIC);
    city->next_id = UINT64_MAX-1;
    CHECK(!city_house_buy(city,&town,at,0) && city->next_id == UINT64_MAX-1);
    city->next_id = CITY_DYNAMIC;
    footprint(city,at,0);
    CHECK(!memcmp(&before,&day,sizeof day));

    CityId id = city_house_buy(city,&town,at,0);
    CHECK(id == CITY_DYNAMIC && city->expanded_save && city->next_id == id+2);
    before.kitchen.coins -= HOUSE_PRICE;
    CHECK(!memcmp(&before,&day,sizeof day) && !memcmp(&layout,&town,sizeof town));
    CHECK(city_home_count(city) == 1 && !city_occupied_homes(city));
    const CityHome *home = city_home(city,0);
    CHECK(home && home == city_address(city,id) && home == city_address(city,id+1));
    CHECK(!city_home(city,1) && !city_address(city,0) && !city_address(city,id-1));
    CHECK(!city_address(city,UINT64_MAX));
    CHECK(home->phase == HOUSE_SITE && home->construction == HOUSE_BUILD && home->rent == HOUSE_RENT);
    CityRecord r;
    CHECK(city_get(city,id,&r) && r.type == CITY_BUILDING && r.building.object.kind == CIVILIAN_HOME);
    CHECK(!city_get(city,id+1,&r) && !city_house_collect(city,id,NULL));
    CHECK(!city_remove(city,id) && !city_remove(city,id+1));
    CHECK(!city_house_move(city,&town,id+1,(Cell){7,29},0));
    CHECK(!city_house_move(city,&town,id,(Cell){35,29},2));
    footprint(city,at,id);
    CHECK(city_houses_valid(city,&town));

    // Validate a supplied layout independently of the already indexed house
    // at (5,29). Touching an edge is fine; covering one corner is enough.
    Town preview = {.count=1};
    preview.objects[0] = (Object){BOATING_SCHOOL,-1,24};
    CHECK(city_houses_valid(city,&preview));
    ++preview.objects[0].x; // Only the future driving course overlaps.
    CHECK(!city_houses_valid(city,&preview));
    preview.objects[0] = (Object){KRUSTY_KRAB,1,29};
    CHECK(city_houses_valid(city,&preview));
    preview.flipped[0] = 1;
    CHECK(!city_houses_valid(city,&preview));
    preview.objects[0] = (Object){GARDEN,6,30}; // Only the last corner of the house.
    CHECK(!city_houses_valid(city,&preview));
    preview.objects[0] = (Object){GARDEN,7,30};
    CHECK(city_houses_valid(city,&preview));
    preview.paths[30][6] = true; // Paths still apply outside all Story footprints.
    CHECK(!city_houses_valid(city,&preview));
    city_free(city);
}

static void placement(void)
{
    City *city = start();
    const Cell edge[] = {{34,29},{6,34},{0,29},{6,0}};
    for (int i = 0; i < 4; ++i) {
        CHECK(city_house_check(city,&town,edge[i],i,0) != PLACE_OK);
        CHECK(city_house_check(city,&town,edge[i],(i+2)%4,0) == PLACE_OK);
    }
    Cell at = {10,29}, corner = {11,30};
    int coins = day.kitchen.coins;
    CHECK(city_house_check(city,&town,at,0,0) == PLACE_OK);
    day.finds.item[FIND_WOOD].tile = 1+corner.y*TOWN_SIZE+corner.x;
    CHECK(!city_house_buy(city,&town,at,0));
    day.finds.item[FIND_WOOD].tile = 0;
    ClearingJob *last = day.clearing+CLEAR_JOB_COUNT-1;
    *last = (ClearingJob){corner,1,CLAM,8};
    CHECK(!city_house_buy(city,&town,at,0));
    last->ticks = 0;
    CHECK(!city_house_buy(city,&town,at,0));
    *last = (ClearingJob){0};
    CHECK(day_road(&day,&town,corner,true));
    city_sync_roads(city,&town);
    CHECK(city_house_check(city,&town,at,0,0) == PLACE_PATH && !city_house_buy(city,&town,at,0));
    CHECK(day_road(&day,&town,corner,false));
    city_sync_roads(city,&town);
    CHECK(day.kitchen.coins == coins);

    CityId first = city_house_buy(city,&town,at,0);
    CHECK(first && !city_house_buy(city,&town,corner,1));
    CHECK(city_check_story(city,&town,(Object){SIGN,corner.x,corner.y},-1,0) == PLACE_OCCUPIED);
    CHECK(!city_house_buy(city,&town,(Cell){12,29},0)); // Both east steps sealed.
    city_houses_away(city,HOUSE_BUILD,false);
    CityId second = city_house_buy(city,&town,(Cell){12,28},0);
    CHECK(second && !city_house_buy(city,&town,(Cell){12,30},0));
    CHECK(city_house_move(city,&town,second,(Cell){12,30},0)); // Free one step and take the other.
    CHECK(!city_house_move(city,&town,second,(Cell){12,29},0));
    CHECK(city_house_move(city,&town,first,(Cell){9,29},0)); // Step onto the old footprint.
    CHECK(!city_at(city,corner) && day.kitchen.coins == coins-2*HOUSE_PRICE);
    CHECK(city_houses_valid(city,&town));
    city_free(city);

    // A road in the far corner keeps this legacy school at 3x3 for now.
    full_town();
    CHECK(day_road(&day,&town,(Cell){35,31},true));
    day.lots[SCHOOL_LOT] = (Cell){30,26};
    CHECK(day_town(&day,&town) && !town.expanded_index_plus1);
    city = city_import(&day,seed);
    CHECK(city && city_attach(city,&day) && !city_at(city,(Cell){33,27}));
    CHECK(city_house_check(city,&town,(Cell){33,27},0,0) == PLACE_OCCUPIED);
    // Both steps at (30,29) and (30,30) would disappear with the road.
    CHECK(!city_house_buy(city,&town,(Cell){28,29},0));
    CityId home = city_house_buy(city,&town,(Cell){28,31},0);
    CHECK(home && !city_house_move(city,&town,home,(Cell){28,29},0));
    // One step lies outside the future course. Keep that particular step free.
    CHECK(city_check_story(city,&town,(Object){SIGN,30,32},-1,0) == PLACE_OCCUPIED);
    CHECK(!city_house_buy(city,&town,(Cell){30,32},0));
    CHECK(!city_start_clearing(city,&day,(Cell){30,32},0,CLAM,NULL));
    CHECK(day_road(&day,&town,(Cell){35,31},false) && town.expanded_index_plus1);
    CHECK(city_sync_story(city,&town));
    city_houses_away(city,HOUSE_BUILD,false);
    const CityHome *h = city_address(city,home);
    CHECK(h->phase == HOUSE_EXIT && h->cell.x == 30 && h->cell.y == 32);
    CHECK(city_houses_valid(city,&town));
    city_free(city);
}

static void doorstep_access(void)
{
    City *city = start();
    Cell at = {4,1}, upper = {6,1}, lower = {6,2};
    CityId first = city_house_buy(city,&town,at,0);
    CityId second = city_house_buy(city,&town,lower,0);
    CHECK(first && second);
    // Both clearing starts must have room so only the doorstep can block them.
    city_houses_away(city,HOUSE_BUILD,false);
    FirstDay before = day;
    Payout paid = {-1,-1,-1};
    CHECK(!city_start_clearing(city,&day,upper,0,CLAM,&paid));
    CHECK(!memcmp(&before,&day,sizeof day) && paid.coins == -1);
    CHECK(city_check_story(city,&town,(Object){SIGN,6,1},-1,0) == PLACE_OCCUPIED);

    CHECK(city_house_move(city,&town,second,(Cell){9,2},0));
    CHECK(city_check_story(city,&town,(Object){HAMMOCK,6,1},-1,0) == PLACE_OCCUPIED);
    CHECK(city_check_story(city,&town,(Object){HAMMOCK,6,1},-1,1) == PLACE_OK);
    // As in the brush, each accepted job must be visible to the next start.
    // Restoring just the Story snapshot rolls back all reservations and costs.
    before = day;
    CHECK(city_start_clearing(city,&day,upper,0,CLAM,NULL));
    CHECK(!city_start_clearing(city,&day,lower,1,SPROUT,NULL));
    CHECK(!city_house_move(city,&town,second,lower,0));
    CHECK(city_check_story(city,&town,(Object){SIGN,6,2},-1,0) == PLACE_OCCUPIED);
    day.clearing[0].ticks = 0;
    CHECK(!city_start_clearing(city,&day,lower,1,SPROUT,NULL));
    day = before;
    CHECK(city_step_cost(city,upper) && city_step_cost(city,lower));

    // A ground find reserves its tile for building, but a fish can cross it.
    day.finds.item[FIND_WOOD].tile = 1+upper.y*TOWN_SIZE+upper.x;
    CHECK(city_step_cost(city,upper) && !city_house_buy(city,&town,(Cell){6,0},0));
    CHECK(city_house_move(city,&town,second,lower,0));
    CHECK(city_house_check(city,&town,at,0,first) == PLACE_OK);
    const CityHome *h = city_address(city,first);
    CHECK(h->phase == HOUSE_EXIT && day_find_at(&day,h->cell) == FIND_WOOD);
    CHECK(city_house_move(city,&town,second,(Cell){9,2},0));
    day.finds.item[FIND_WOOD].tile = 0;

    // A Story move can switch which step it occupies in one transaction.
    CHECK(day_build(&day,&town,(Object){SIGN,6,1}) && city_sync_story(city,&town));
    city_houses_replan(city);
    int sign = day_lot_index(&day,SIGN_LOT);
    CHECK(city_check_story(city,&town,(Object){SIGN,6,2},sign,0) == PLACE_OK);
    CHECK(day_move(&day,&town,sign,lower) && city_sync_story(city,&town));
    city_houses_replan(city);
    CHECK(!city_start_clearing(city,&day,upper,0,CLAM,NULL));
    CHECK(city_houses_valid(city,&town));
    city_free(city);
}

static void parcel(City *city, Cell p)
{
    CityQuote quote;
    CHECK(city_quote(city,p,&quote) && city_purchase(city,quote));
    for (int i = 0; i < CITY_CELLS; ++i) {
        Cell c = {p.x*DAY_EDGE+i%DAY_EDGE,p.y*DAY_EDGE+i/DAY_EDGE};
        if (!city_obstacle(city,c)) continue;
        CHECK(!city_house_buy(city,&town,c,0) && city_clear(city,c,0));
        day.outer_cleared = true;
    }
}

static void seam(void)
{
    City *city = start();
    Cell at = {-1,-1};
    parcel(city,(Cell){-1,0});
    parcel(city,(Cell){-1,-1});
    CHECK(city_house_check(city,&town,at,0,0) == PLACE_OUTSIDE);
    parcel(city,(Cell){0,-1});
    CHECK(city_pave(city,(Cell){0,-1},true));
    CHECK(city_house_check(city,&town,at,0,0) == PLACE_PATH);
    CHECK(city_pave(city,(Cell){0,-1},false));
    day.clearing[0] = (ClearingJob){{0,-1},0,CLAM,0};
    CHECK(!city_house_buy(city,&town,at,0));
    day.clearing[0] = (ClearingJob){0};
    CityId id = city_house_buy(city,&town,at,2);
    CHECK(id && !city_pave(city,at,true) && city_houses_valid(city,&town));
    footprint(city,at,id);
    CHECK(city_house_move(city,&town,id,(Cell){-7,-3},3));
    footprint(city,at,0);
    footprint(city,(Cell){-7,-3},id);
    CHECK(city_houses_valid(city,&town));
    city_free(city);
}

static void lifecycle(void)
{
    City *city = start();
    day.kitchen.coins = HOUSE_PRICE;
    Cell at = {7,28};
    CityId id = city_house_buy(city,&town,at,0);
    CHECK(id && !day.kitchen.coins);
    CityHome before = *city_home(city,0);
    city_houses_step(city,HOUSE_BUILD-1,false);
    CHECK(city_house_move(city,&town,id,(Cell){13,28},1));
    const CityHome *h = city_home(city,0);
    CHECK(h->construction == 1 && !city_occupied_homes(city) && city_houses_valid(city,&town));
    CHECK(city_houses_step(city,1,false) && city_occupied_homes(city) == 1);
    CHECK(h->rent == HOUSE_RENT && !h->construction && !city_house_collect(city,id,NULL));
    CityRecord fish;
    CHECK(city_get(city,h->fish,&fish) && fish.type == CITY_NEIGHBOR && fish.neighbor.home == id);
    CHECK(!city_remove(city,id) && !city_remove(city,h->fish));
    city_houses_away(city,HOUSE_RENT-1,false);
    CHECK(h->rent == 1 && !city_house_collect(city,id,NULL));
    city_houses_away(city,1,false);
    CHECK(!h->rent && h->phase == HOUSE_INSIDE);
    city_houses_step(city,37,false);
    CHECK(city_house_move(city,&town,id,at,3));
    CHECK(h->phase == HOUSE_INSIDE && h->elapsed == 37 && !h->rent && !day.kitchen.coins);
    CHECK(h->fish == before.fish && h->name == before.name && h->look == before.look &&
          h->appearance == before.appearance &&
          h->favorite == before.favorite && h->random == before.random);
    CHECK(city_houses_valid(city,&town) && day_population(&day) == FULL_TOWN);

    Payout paid = {-1,-1,-1};
    day.kitchen.coins = INT_MAX-HOUSE_COINS+1;
    CHECK(!city_house_collect(city,id,&paid) && !h->rent && paid.coins == -1);
    day.kitchen.coins--;
    CHECK(!city_house_collect(city,h->fish,&paid) && city_house_collect(city,id,&paid));
    CHECK(paid.coins == HOUSE_COINS && !paid.xp && !paid.jelly && day.kitchen.coins == INT_MAX);
    CHECK(h->rent == HOUSE_RENT && !city_house_collect(city,id,NULL));
    day.kitchen.coins = 0;
    city_houses_away(city,INT64_MAX,true);
    CHECK(city_house_collect(city,id,NULL) && !city_house_collect(city,id,NULL));
    CHECK(day.kitchen.coins == HOUSE_COINS && h->elapsed == 37 && city_houses_valid(city,&town));
    city_free(city);
}

static City *reload_work(City *city)
{
    const char *path = "housing-work-test.town1";
    CHECK(city_slot_save(city,path) && city_slot_load(&city,path,0) && !remove(path));
    CHECK(city_attach(city,&day) && day_town(&day,&town));
    return city;
}

static void work_slots(void)
{
    City *city = start();
    int coins = day.kitchen.coins;
    Cell third = {12,29};
    CHECK(city_work_slots(city,&day) == 2);
    CityId first = city_house_buy(city,&town,(Cell){3,29},0);
    CHECK(first && city_work_slots(city,&day) == 1);
    city_houses_away(city,HOUSE_BUILD-1,false);
    CityId second = city_house_buy(city,&town,(Cell){7,29},0);
    CHECK(second && !city_work_slots(city,&day) && day.kitchen.coins == coins-2*HOUSE_PRICE);

    CityId next = city->next_id;
    FirstDay before = day;
    CHECK(!city_house_buy(city,&town,third,0));
    CHECK(city_home_count(city) == 2 && city->next_id == next && city_seed(city) == seed);
    footprint(city,third,0);
    CHECK(city_house_move(city,&town,first,(Cell){16,29},1));
    CHECK(!memcmp(&before,&day,sizeof day) && !city_work_slots(city,&day));

    city = reload_work(city);
    CHECK(!city_work_slots(city,&day) && !city_house_buy(city,&town,third,0));
    CHECK(city_address(city,first)->construction == 1 && city_address(city,second)->construction == HOUSE_BUILD);
    CHECK(city_houses_step(city,1,false) && city_work_slots(city,&day) == 1);
    city = reload_work(city);
    CHECK(city_work_slots(city,&day) == 1 && city_occupied_homes(city) == 1);
    CHECK(city_house_buy(city,&town,third,0) == next && !city_work_slots(city,&day));
    CHECK(day.kitchen.coins == coins-3*HOUSE_PRICE && day.random == before.random);
    city_houses_away(city,HOUSE_BUILD,false);
    CHECK(city_work_slots(city,&day) == 2 && city_occupied_homes(city) == 3);
    city_free(city);
}

static void mixed_work(void)
{
    City *city = start();
    Cell sprout = {6,2}, clam = {6,1}, next = {12,29};
    Object market = {MARKET,24,29};
    CHECK(city_house_buy(city,&town,(Cell){3,29},0));
    CHECK(city_start_clearing(city,&day,sprout,1,SPROUT,NULL) && !city_work_slots(city,&day));
    FirstDay before = day;
    CHECK(!city_begin_build(city,&day,&town,market,0) && !city_house_buy(city,&town,next,0));
    CHECK(!memcmp(&before,&day,sizeof day));

    // The star still owns its root, but the market can use the freed slot.
    int ticks = day.clearing[0].ticks;
    CHECK(ticks > 0 && ticks < HOUSE_BUILD && day_step(&day,ticks));
    city_houses_away(city,ticks,false);
    city = reload_work(city);
    CHECK(day_clearing(&day,sprout,1) == 0 && !day.clearing[0].ticks && city_work_slots(city,&day) == 1);
    CHECK(city_begin_build(city,&day,&town,market,0) && city_sync_story(city,&town));
    CHECK(!city_work_slots(city,&day) && !city_start_clearing(city,&day,clam,0,CLAM,NULL));
    CHECK(!city_house_buy(city,&town,next,0));
    city_houses_away(city,HOUSE_BUILD-ticks,false);
    CHECK(city_work_slots(city,&day) == 1 && city_start_clearing(city,&day,clam,0,CLAM,NULL));
    CHECK(!city_work_slots(city,&day) && !city_house_buy(city,&town,next,0));
    CHECK(city_collect_clearing(city,&day,0,NULL) && !city_work_slots(city,&day));
    CHECK(day_build_step(&day,build_ticks(MARKET_LOT)) && city_work_slots(city,&day) == 1);
    CHECK(city_house_buy(city,&town,next,0) && !city_work_slots(city,&day));
    city_free(city);
}

static void old_backlog(void)
{
    // Older versions could start a market, a clearing and multiple houses.
    // Restore all four and compare a single 20x step with 20 ticks away.
    for (int live = 0; live <= 1; ++live) {
        City *city = start();
        CHECK(city_begin_build(city,&day,&town,(Object){MARKET,24,29},0));
        CHECK(city_sync_story(city,&town));
        CHECK(city_start_clearing(city,&day,(Cell){6,2},1,SPROUT,NULL));
        ClearingJob saved = day.clearing[0];
        day.clearing[0] = (ClearingJob){0};
        day.construction[MARKET_LOT] = 0;
        CHECK(city_house_buy(city,&town,(Cell){3,29},0));
        CHECK(city_house_buy(city,&town,(Cell){7,29},0));
        day.clearing[0] = saved;
        day.clearing[0].ticks = 8;
        day.construction[MARKET_LOT] = 12;
        day.saved_at = 100;
        day.saved_fast = true;
        city = reload_work(city);
        CHECK(!city_work_slots(city,&day));
        CHECK(!city_work_queued(city,&day,&day.construction[MARKET_LOT]));
        CHECK(!city_work_queued(city,&day,&day.clearing[0].ticks));
        CHECK(city_work_queued(city,&day,&city_home(city,0)->construction));
        CHECK(city_work_queued(city,&day,&city_home(city,1)->construction));
        if (live) {
            city_street_step(city,1,true);
            day_advance(&day,1,true);
            day_build_step(&day,20);
        } else {
            city_houses_away(city,1,true);
            day_elapsed(&day,101);
        }
        CHECK(day_built(&day,MARKET_LOT) && !day.clearing[0].ticks);
        CHECK(city_home(city,0)->construction == HOUSE_BUILD-12);
        CHECK(city_home(city,1)->construction == HOUSE_BUILD-8);
        CHECK(!city_work_queued(city,&day,&city_home(city,1)->construction));
        CHECK(!city_work_slots(city,&day));
        city = reload_work(city);
        city_houses_away(city,HOUSE_BUILD-12,false);
        CHECK(city_occupied_homes(city) == 1 && city_work_slots(city,&day) == 1);
        CHECK(city_home(city,1)->construction == 4);
        city_free(city);
    }
}

static void check_building(const City *city, CityId id, int kind, Cell at, int facing)
{
    CityRecord r;
    CHECK(city_house_kind(id) == kind);
    CHECK(city_get(city,id,&r) && r.type == CITY_BUILDING && r.id == id);
    CHECK(r.building.object.kind == kind && r.building.facing == facing);
    CHECK(r.building.object.x == at.x && r.building.object.y == at.y && city_at(city,at) == id);
}

static void restore(void)
{
    City *city = start();
    CityRecord bench = {.type=CITY_BUILDING,.building={.object.kind=BENCH,.placement=CITY_STORED}};
    CityId retained = city_add(city,bench);
    CityId removed = city_add(city,bench);
    CHECK(retained && removed == retained+1 && city_remove(city,removed));
    bench.id = retained;
    Cell at = {5,29};
    // The preview follows the next permanent ID, even with no homes yet.
    int kind = city_next_house_kind(city);
    CHECK(kind == city_house_kind(removed+1));
    CHECK(city_house_buy(city,&town,at,0) == removed+1);
    CityHome home = *city_home(city,0);
    CHECK(!city_house_restore(city,&town,home) && city_houses_valid(city,&town));
    const char *path = "housing-gap-test.town1";
    CHECK(city_slot_save(city,path) && city_slot_load(&city,path,0) && !remove(path));
    CHECK(!city_address(city,removed) && city_address(city,home.id) == city_home(city,0));
    CHECK(city_address(city,home.fish) == city_home(city,0) && city->next_id == home.fish+1);
    check_building(city,home.id,kind,at,0);
    CHECK(city_next_house_kind(city) == city_house_kind(home.fish+1));
    city_free(city);
    city = city_import(&day,seed);
    CHECK(city && city_restore(city,bench) && city->next_id == removed);
    int coins = day.kitchen.coins;
#define REJECT(field,value) do { \
    CityHome bad = home; bad.field = (value); \
    CHECK(!city_house_restore(city,&town,bad) && !city_home_count(city) && city->next_id == removed); \
} while (0)
    REJECT(id,bench.id);
    REJECT(fish,home.id);
    REJECT(facing,-1);
    REJECT(appearance,0);
    REJECT(look,CIVILIAN_LOOKS);
    REJECT(look,UINT8_MAX);
    REJECT(random,0);
    REJECT(favorite,KETCHUP);
    REJECT(name,INT_MAX);
    REJECT(construction,HOUSE_BUILD+1);
    REJECT(construction,0);
    REJECT(phase,HOUSE_EXIT);
    REJECT(next.x,at.x+1);
    REJECT(rent,0);
    REJECT(elapsed,1);
    REJECT(rest,1);
    home.construction = 0;
    home.phase = HOUSE_STROLL;
    home.cell = home.next = (Cell){7,29};
    REJECT(rent,HOUSE_RENT+1);
    REJECT(elapsed,1);
    REJECT(rest,5*SIM_HZ+1);
    REJECT(cell.x,INT_MAX);
    REJECT(cell.x,6);
    REJECT(next.y,31);
    REJECT(phase,HOUSE_SITE);
    home.phase = HOUSE_RETURN;
    ++home.next.y;
    REJECT(elapsed,HOUSE_STEP);
    REJECT(rest,1);
    home.next = home.cell;
    home.phase = HOUSE_ENTER;
    REJECT(elapsed,HOUSE_DOOR);
    REJECT(facing,2);
    home.phase = HOUSE_EXIT;
    REJECT(next.y,30);
    home.phase = HOUSE_INSIDE;
    home.cell = home.next = home.at;
    REJECT(elapsed,HOUSE_VISIT);
    REJECT(cell.y,30);
#undef REJECT
    footprint(city,at,0);
    CHECK(city_house_restore(city,&town,home) && !city_house_restore(city,&town,home));
    CHECK(city->next_id == home.fish+1 && city_story(city)->kitchen.coins == coins);
    // Missing IDs stay unused even if another pair follows a large gap.
    CityHome later = home;
    later.id = UINT64_C(0x100000100);
    later.fish = later.id+1;
    later.at.x += 8;
    later.cell.x += 8;
    later.next.x += 8;
    CHECK(city_house_restore(city,&town,later) && city_houses_valid(city,&town));
    CHECK(city->next_id == later.fish+1 && !city_address(city,0) && !city_address(city,bench.id));
    CHECK(!city_address(city,removed) && !city_address(city,home.fish+1) && !city_address(city,later.id-1));
    CHECK(city_address(city,home.id) == city_home(city,0) && city_address(city,home.fish) == city_home(city,0));
    CHECK(city_address(city,later.id) == city_home(city,1) && city_address(city,later.fish) == city_home(city,1));
    city->homes[0].fish++;
    CHECK(!city_houses_valid(city,&town));
    city->homes[0] = home;
    city_house_occupy(city,at,0);
    CHECK(!city_houses_valid(city,&town));
    city_free(city);
}

static void growth(void)
{
    enum { COUNT = 48 };
    City *city = start();
    CityHome saved[COUNT];
    int kinds[COUNT];
    int coins = day.kitchen.coins;
    unsigned random = day.random, foods = 0;
    CHECK(city_next_house_kind(city) == CIVILIAN_HOME);
    for (int i = 0; i < COUNT; ++i) {
        if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
        Cell at = {3*(i%12),i < 12 ? 0 : 24+3*(i/12)};
        kinds[i] = city_next_house_kind(city);
        CHECK(civilian_house_kind(kinds[i]));
        // Every group, starting with the first purchase, uses each style once.
        for (int j = i-i%CIVILIAN_STYLES; j < i; ++j) CHECK(kinds[i] != kinds[j]);
        CityId id = city_house_buy(city,&town,at,0);
        CHECK(id == CITY_DYNAMIC+2u*i);
        check_building(city,id,kinds[i],at,0);
        const CityHome *h = city_address(city,id);
        CHECK(h && h->fish == id+1 && h->random && h->appearance && *city_first_name(h->name));
        CHECK(h->favorite == BURGER || h->favorite == SALAD || h->favorite == TOAST);
        foods |= 1u << h->favorite;
        for (int j = 0; j < i; ++j) {
            CHECK(strcmp(city_first_name(h->name),city_first_name(saved[j].name)));
            CHECK(h->random != saved[j].random && h->appearance != saved[j].appearance);
        }
        saved[i] = *h;
    }
    if (CIVILIAN_STYLES > 1)
        CHECK(memcmp(kinds,kinds+CIVILIAN_STYLES,CIVILIAN_STYLES*sizeof *kinds));
    int next_kind = city_next_house_kind(city);
    CHECK(next_kind == city_house_kind(CITY_DYNAMIC+2u*COUNT));
    CHECK(foods == ((1u<<BURGER) | (1u<<SALAD) | (1u<<TOAST)));
    CHECK(city_home_count(city) == COUNT && city_occupied_homes(city) == COUNT-2 && city_houses_valid(city,&town));
    CHECK(day.random == random && day.kitchen.coins == coins-COUNT*HOUSE_PRICE);
    CHECK(city_houses_step(city,HOUSE_BUILD/20,true) && city_occupied_homes(city) == COUNT);

    // Reallocate the parcel index and compact Story lots while these fish walk.
    parcel(city,(Cell){-1,0});
    CHECK(day_build(&day,&town,(Object){SIGN,5,24}) && city_sync_story(city,&town));
    CHECK(day_store_decor(&day,&town,SIGN_LOT) && city_sync_story(city,&town));
    for (int i = 0; i < COUNT; ++i) {
        CityHome old = saved[i];
        city_houses_step(city,11,false);
        CHECK(city_house_move(city,&town,old.id,(Cell){-6,3},2));
        check_building(city,old.id,kinds[i],(Cell){-6,3},2);
        footprint(city,old.at,0);
        // Keep a relocated, rear-facing copy of each style in the save.
        if (i < CIVILIAN_STYLES) {
            ++saved[i].at.x;
            saved[i].facing = 2;
        }
        CHECK(city_house_move(city,&town,old.id,saved[i].at,saved[i].facing));
        check_building(city,old.id,kinds[i],saved[i].at,saved[i].facing);
        CHECK(city_houses_valid(city,&town));
    }
    CHECK(city_next_house_kind(city) == next_kind);
    const char *path = "housing-growth-test.town1";
    CHECK(city_slot_save(city,path) && city_slot_load(&city,path,0) && !remove(path));
    CHECK(city_attach(city,&day) && day_town(&day,&town) && city_houses_valid(city,&town));
    CHECK(city_home_count(city) == COUNT && city_next_house_kind(city) == next_kind);
    for (int i = 0; i < COUNT; ++i) {
        const CityHome *h = city_home(city,i);
        CHECK(h == city_address(city,saved[i].fish) && h->id == saved[i].id);
        check_building(city,h->id,kinds[i],saved[i].at,saved[i].facing);
        CHECK(h->name == saved[i].name && h->look == saved[i].look && h->appearance == saved[i].appearance &&
              h->favorite == saved[i].favorite);
        footprint(city,saved[i].at,h->id);
    }
    CHECK(day.random == random && city_occupied_homes(city) == COUNT && day_population(&day) == FULL_TOWN);
    CityId next = city_house_buy(city,&town,(Cell){-6,3},3);
    CHECK(next == CITY_DYNAMIC+2u*COUNT);
    check_building(city,next,next_kind,(Cell){-6,3},3);
    city_free(city);
}

static void switch_towns(void)
{
    const char *paths[] = {"housing-switch-test.town1","housing-switch-test.town2"};
    const uint64_t seeds[] = {seed,seed+1};
    enum { COUNT = 8 };
    CityHome before[2][COUNT+1];
    int different = 0;
    for (int slot = 0; slot < 2; ++slot) {
        full_town();
        City *city = city_import(&day,seeds[slot]);
        CHECK(city && city_attach(city,&day));
        for (int i = 0; i < COUNT; ++i) {
            if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
            CHECK(city_house_buy(city,&town,(Cell){3*i,0},0));
        }
        city_houses_away(city,HOUSE_BUILD,false);
        city_houses_step(city,HOUSE_DOOR,false);
        CHECK(city_occupied_homes(city) == COUNT);
        city_wishes_init(city);
        city_wishes_step(city,37+slot,false);
        CHECK(city_slot_save(city,paths[slot]));
        // The next purchase after switching back must match uninterrupted play.
        CHECK(city_house_buy(city,&town,(Cell){3*COUNT,0},0));
        for (int i = 0; i <= COUNT; ++i) {
            before[slot][i] = *city_home(city,i);
            if (slot && before[slot][i].look != before[0][i].look) ++different;
        }
        city_free(city);
    }
    CHECK(different > COUNT/2);
    City *city = NULL;
    for (int slot = 0; slot < 2; ++slot) {
        CHECK(city_slot_load(&city,paths[slot],0) && city_attach(city,&day));
        CHECK(city_seed(city) == seeds[slot] && day_town(&day,&town));
        CHECK(city_house_buy(city,&town,(Cell){3*COUNT,0},0));
        for (int i = 0; i <= COUNT; ++i) {
            const CityHome *old = &before[slot][i], *h = city_home(city,i);
            CHECK(h->fish == old->fish && h->look == old->look && h->appearance == old->appearance);
            CHECK(h->name == old->name && h->favorite == old->favorite && h->random == old->random);
            CHECK(h->wish.age == (i == COUNT ? 0 : 37+slot) && h->wish.random == old->wish.random);
        }
        CHECK(city_slot_save(city,paths[slot]) && !remove(paths[slot]));
    }
    city_free(city);
}

int main(void)
{
    availability();
    doorstep_access();
    placement();
    seam();
    lifecycle();
    work_slots();
    mixed_work();
    old_backlog();
    restore();
    growth();
    switch_towns();
    return 0;
}
