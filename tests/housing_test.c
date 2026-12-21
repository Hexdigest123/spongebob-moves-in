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
    CHECK(h->fish == before.fish && h->name == before.name && h->appearance == before.appearance &&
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

static void restore(void)
{
    City *city = start();
    CityRecord bench = {.type=CITY_BUILDING,.building={.object.kind=BENCH,.placement=CITY_STORED}};
    CityId retained = city_add(city,bench);
    CityId removed = city_add(city,bench);
    CHECK(retained && removed == retained+1 && city_remove(city,removed));
    bench.id = retained;
    Cell at = {5,29};
    CHECK(city_house_buy(city,&town,at,0) == removed+1);
    CityHome home = *city_home(city,0);
    CHECK(!city_house_restore(city,&town,home) && city_houses_valid(city,&town));
    const char *path = "housing-gap-test.town1";
    CHECK(city_slot_save(city,path) && city_slot_load(&city,path,0) && !remove(path));
    CHECK(!city_address(city,removed) && city_address(city,home.id) == city_home(city,0));
    CHECK(city_address(city,home.fish) == city_home(city,0) && city->next_id == home.fish+1);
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
    int coins = day.kitchen.coins;
    unsigned random = day.random, foods = 0;
    for (int i = 0; i < COUNT; ++i) {
        Cell at = {3*(i%12),i < 12 ? 0 : 24+3*(i/12)};
        CityId id = city_house_buy(city,&town,at,0);
        CHECK(id == CITY_DYNAMIC+2u*i);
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
    CHECK(foods == ((1u<<BURGER) | (1u<<SALAD) | (1u<<TOAST)));
    CHECK(city_home_count(city) == COUNT && !city_occupied_homes(city) && city_houses_valid(city,&town));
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
        footprint(city,old.at,0);
        CHECK(city_house_move(city,&town,old.id,old.at,old.facing));
        CHECK(city_houses_valid(city,&town));
    }
    for (int i = 0; i < COUNT; ++i) {
        const CityHome *h = city_home(city,i);
        CHECK(h == city_address(city,saved[i].fish) && h->id == saved[i].id);
        CHECK(h->name == saved[i].name && h->appearance == saved[i].appearance &&
              h->favorite == saved[i].favorite);
        footprint(city,saved[i].at,h->id);
    }
    CHECK(day.random == random && city_occupied_homes(city) == COUNT && day_population(&day) == FULL_TOWN);
    city_free(city);
}

int main(void)
{
    availability();
    placement();
    seam();
    lifecycle();
    restore();
    growth();
    return 0;
}
