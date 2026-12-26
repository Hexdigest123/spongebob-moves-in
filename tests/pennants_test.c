/* HEX-585: reusable festival prizes share the City's address and occupancy indexes. */
#include "core/city_clear.h"
#include "core/city_internal.h"
#include "core/city_route.h"
#include "core/level.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay day;
static Town town;

static void build(int kind)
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

static City *start(bool households)
{
    day_init(&day);
    day.sectors = 0xffff;
    day.kitchen.coins = 200000;
    day.kitchen.xp = passport_xp(PASSPORT_LAST);
    CHECK(day_town(&day,&town));
    build(PINEAPPLE);
    day.harvests = 63;
    day.kitchen.stock[BURGER] = 1;
    build(DAVE_HOME);
    CHECK(day_deliver(&day,DAVE,0,NULL) && day_clear(&day,(Cell){26,9},0));
    build(BAKERY);
    if (households) {
        const int lots[] = {MOAI,ROCK_HOME,NET_STORE,JUDY_HOME,HARRY_HOME,TREEDOME,
                            POLICE_STATION,CHUM_BUCKET,CHUMINATOR,ANCHOR_HOME,JAIL,CINEMA};
        for (size_t i = 0; i < sizeof lots/sizeof *lots; ++i) build(lots[i]);
        CHECK(day_welcome_gene(&day));
        day.chum_made = day.chum_served = day.wishes[PLANKTON].served = 1;
        day.lab_done = day.work_done[PLANKTON] = 1;
        build(WORKSHOP);
        CHECK(passport_claim(&day,PASSPORT_LAST,NULL));
    }
    City *city = city_import(&day,11);
    CHECK(city && !city_pennant_award(city) && city_attach(city,&day));
    if (households) {
        CityId retired = city_add(city,(CityRecord){.type=CITY_BUILDING,.building.object.kind=BENCH});
        CHECK(retired == CITY_DYNAMIC && city_remove(city,retired));
        for (int i = 0; i < FESTIVAL_HOMES; ++i) {
            if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
            CHECK(city_house_buy(city,&town,(Cell){1+i%10*3,1+i/10*4},1));
        }
        city_houses_away(city,HOUSE_BUILD,false);
        city_wishes_init(city);
        CivilianWish *wish = &city->homes[0].wish;
        wish->served = FESTIVAL_SERVED+3*FESTIVAL_MEALS;
        wish->offer = (uint64_t)wish->served+1;
        wish->previous = wish->food;
        CHECK(city_houses_valid(city,&town) && city_wish_valid(&day,city_home(city,0)));
    }
    return city;
}

static void check_piece(const City *city, size_t index, CityId id, Cell at, int facing, bool placed)
{
    const CityPennant *p = city_pennant(city,index);
    CHECK(p && p->id == id && p == city_pennant_by_id(city,id));
    CHECK(p->placed == placed && p->at.x == at.x && p->at.y == at.y && p->facing == facing);
    CityRecord r;
    CHECK(city_get(city,id,&r) && r.type == CITY_BUILDING && r.id == id);
    CityBuilding b = r.building;
    CHECK(b.object.kind == FESTIVAL_PENNANTS && b.object.x == at.x && b.object.y == at.y);
    CHECK(b.facing == facing && b.placement == (placed ? CITY_PLACED : CITY_STORED));
    CHECK(!b.construction && !b.boost && (city_at(city,at) == id) == placed);
    if (placed) CHECK(!city_step_cost(city,at));
}

static void bend_and_storage(void)
{
    City *city = start(false);
    CHECK(!city_pennant_count(NULL) && !city_pennant(NULL,0) && !city_pennant_by_id(NULL,CITY_DYNAMIC));
    CHECK(!city_pennant_award(NULL) && !city_pennant_store(NULL,0) && city_pennants_valid(city,&town));
    CHECK(!catalog_placeable(FESTIVAL_PENNANTS) && catalog_flippable(FESTIVAL_PENNANTS) &&
          !catalog_rotatable(FESTIVAL_PENNANTS));
    CHECK(footprints[FESTIVAL_PENNANTS].w == 1 && footprints[FESTIVAL_PENNANTS].h == 1);
    CityRecord fake = {.type=CITY_BUILDING,.building.object.kind=FESTIVAL_PENNANTS};
    CHECK(!city_add(city,fake) && !city_begin_build(city,&day,&town,fake.building.object,0));
    CHECK(city_check_story(city,&town,fake.building.object,-1,0) == PLACE_INVALID);
    FirstDay before = day;
    Town layout = town;
    Cell origin = {0,0}, corner = {1,0}, end = {1,1};
    CityId a = city_pennant_award(city), b = city_pennant_award(city), c = city_pennant_award(city);
    CHECK(a == CITY_DYNAMIC && b == a+1 && c == b+1 && city->expanded_save);
    CHECK(!city_pennant(city,3) && !city_pennant_by_id(city,1) && !city_pennant_by_id(city,c+1));
    CHECK(!city_pennant_store(city,a) && !city_pennant_place(city,&town,0,origin,0));
    CHECK(city_pennant_check(city,NULL,a,origin,0) == PLACE_INVALID);
    CHECK(city_pennant_check(city,&town,a,origin,-1) == PLACE_INVALID);
    CHECK(city_pennant_check(city,&town,a,origin,2) == PLACE_INVALID);
    CHECK(city_pennant_check(city,&town,a,(Cell){INT_MIN,INT_MAX},0) == PLACE_OUTSIDE);
    CHECK(city_pennant_check(city,&town,a,day.opening[0],0) == PLACE_OCCUPIED);
    CHECK(city_pennant_check(city,&town,a,(Cell){18,19},0) == PLACE_PATH);
    CHECK(city_pennant_place(city,&town,a,origin,0));
    check_piece(city,1,b,origin,0,false);
    CHECK(city_pennant_place(city,&town,b,corner,0) && city_pennant_place(city,&town,c,end,1));
    CHECK(city_pennant_place(city,&town,b,corner,1) && !city_pennant_place(city,&town,a,corner,1));
    CHECK(!city_move(city,b,end,0) && !city_remove(city,b));
    check_piece(city,0,a,origin,0,true);
    check_piece(city,1,b,corner,1,true);
    check_piece(city,2,c,end,1,true);
    CHECK(city_check_story(city,&town,(Object){SIGN,1,0},-1,0) == PLACE_OCCUPIED);
    town.paths[0][1] = true;
    CHECK(!city_validate_layout(city,&town) && !city_sync_story(city,&town) && !city_pennants_valid(city,&town));
    town.paths[0][1] = false;
    CHECK(city_sync_story(city,&town) && city_pennants_valid(city,&town));
    CHECK(city_pennant_store(city,b) && !city_pennant_store(city,b) && !city_at(city,corner));
    check_piece(city,1,b,origin,1,false);
    CHECK(city_pennant_place(city,&town,a,corner,1) && !city_at(city,origin));
    CHECK(!memcmp(&before,&day,sizeof day) && !memcmp(&layout,&town,sizeof town));
    // A normal Story decoration reuses the vacated tile and keeps its own storage.
    CHECK(day_build(&day,&town,(Object){SIGN,0,0}) && city_sync_story(city,&town));
    CHECK(!city_pennant_place(city,&town,b,origin,1));
    CHECK(day_store_decor(&day,&town,SIGN_LOT) && city_sync_story(city,&town));
    CHECK(city_pennant_place(city,&town,b,origin,1) && day_stored(&day,SIGN_LOT));
    CHECK(city_begin_build(city,&day,&town,(Object){BOATING_SCHOOL,6,1},0) && city_sync_story(city,&town));
    CHECK(day.construction[SCHOOL_LOT] && !city_pennant_place(city,&town,c,(Cell){8,4},0));
    check_piece(city,2,c,end,1,true);
    CHECK(city_pennants_valid(city,&town) && city->next_id == c+1);
    city_free(city);
}

static void full_land(void)
{
    City *city = start(false);
    CHECK(city_finds_step(city,&day,&town,30*SIM_HZ) == (1u<<FIND_COUNT)-1);
    Cell last = find_cell(&day.finds.item[FIND_CHEST]);
    CityId first = city_pennant_award(city);
    CHECK(city_pennant_check(city,&town,first,last,0) == PLACE_OCCUPIED);
    CHECK(day_find_claim(&day,FIND_CHEST,NULL) && day_find_claim(&day,FIND_WOOD,NULL));
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Cell at = {x,y};
            if (!city_at(city,at) && !town.paths[y][x]) CHECK(day_road(&day,&town,at,true));
        }
    CHECK(city_sync_story(city,&town) && !city_finds_room(city,&day,&town));
    day.kitchen.coins = 0;
    FirstDay before = day;
    for (size_t i = 1; i < 64; ++i) CHECK(city_pennant_award(city) == first+i);
    CHECK(!memcmp(&before,&day,sizeof day) && city_pennant_count(city) == 64);
    for (size_t i = 0; i < 64; ++i) check_piece(city,i,first+i,(Cell){0},0,false);
    CHECK(city_pennant_check(city,&town,first,last,1) == PLACE_PATH);
    CHECK(day_road(&day,&town,last,false) && city_sync_story(city,&town));
    CHECK(city_finds_room(city,&day,&town) && city_pennant_place(city,&town,first,last,1));
    CHECK(!city_finds_room(city,&day,&town) && city_pennants_valid(city,&town));
    CHECK(city_pennant_store(city,first) && city_finds_room(city,&day,&town));
    city_free(city);
}

static void signed_land(void)
{
    City *city = start(false);
    CityId id = city_pennant_award(city);
    Cell inside = {6,1}, outside = {-1,-1}, root = {-5,-3};
    CHECK(city_pennant_check(city,&town,id,outside,1) == PLACE_OUTSIDE);
    CHECK(city_start_clearing(city,&day,inside,0,CLAM,NULL));
    CHECK(!city_pennant_place(city,&town,id,inside,0));
    day.clearing[0].ticks = 0;
    CHECK(!city_pennant_place(city,&town,id,inside,0) && city_collect_clearing(city,&day,0,NULL));
    CHECK(city_pennant_place(city,&town,id,inside,0));
    CHECK(!city_start_clearing(city,&day,inside,1,SPROUT,NULL) && !city_cake_parts(city,&day,&town,inside));
    CityQuote q;
    CHECK(city_quote(city,(Cell){-1,0},&q) && city_purchase(city,q));
    CHECK(city_quote(city,(Cell){-1,-1},&q) && city_purchase(city,q));
    CHECK(city_obstacle(city,root) && city_pennant_check(city,&town,id,root,1) == PLACE_OCCUPIED);
    if (city_obstacle(city,outside)) {
        CHECK(city_clear(city,outside,0));
        day.outer_cleared = true;
    }
    CHECK(city_pave(city,outside,true) && city_pennant_check(city,&town,id,outside,1) == PLACE_PATH);
    CHECK(city_paint_road(city,outside,false) && city_pennant_place(city,&town,id,outside,1));
    CHECK(!city_at(city,inside) && !city_undo_roads(city,0) && !city_pave(city,outside,true));
    CHECK(!city_clear(city,outside,1));
    CHECK(city_check_story(city,&town,(Object){SIGN,-1,-1},-1,0) == PLACE_OCCUPIED);
    CHECK(city_sync_story(city,&town) && city_pennants_valid(city,&town));
    check_piece(city,0,id,outside,1,true);
    City *copy = city_import(&day,11);
    CHECK(copy && city_extend(copy,(Cell){-1,0}) && city_extend(copy,(Cell){-1,-1}));
    if (city_obstacle(copy,outside)) CHECK(city_clear(copy,outside,0));
    CHECK(city_sync_story(copy,&town) && city_pennant_restore(copy,&town,*city_pennant(city,0)));
    check_piece(copy,0,id,outside,1,true);
    city_free(copy);
    CHECK(city_pennant_store(city,id) && city_undo_roads(city,0) && city_paved(city,outside));
    CHECK(city_pave(city,outside,false) && city_pennant_place(city,&town,id,outside,0));
    CHECK(city_pennant_place(city,&town,id,inside,1) && city_step_cost(city,outside) == 3);
    city_free(city);
}

static void interleaved(void)
{
    City *city = start(true);
    CityId a = city_pennant_award(city);
    Cell shop = {30,0}, house = {20,5}, sand = {24,5};
    CityId grill = city_branch_buy(city,&town,GRILL,2,shop,0);
    CityId b = city_pennant_award(city);
    CityId home = city_house_buy(city,&town,house,1);
    CHECK(grill == a+1 && b == grill+1 && home == b+1 && !city_work_slots(city,&day));
    CityId c = city_pennant_award(city);
    CHECK(c == home+2 && !city_pennant_place(city,&town,c,shop,0));
    CHECK(!city_pennant_place(city,&town,c,house,0) && city_pennant_place(city,&town,c,sand,1));
    CHECK(!city_house_move(city,&town,home,sand,1));
    CHECK(!city_branch_move(city,&town,grill,(Cell){24,3},0));
    CHECK(city_pennant_store(city,c) && city_house_move(city,&town,home,sand,1));
    // Cover one of the two exit steps. A move can swap steps in one transaction.
    const CityHome *h = city_home(city,0);
    Cell left = {1,3}, right = {2,3};
    CHECK(h->phase == HOUSE_EXIT && h->cell.x == right.x);
    CHECK(city_pennant_place(city,&town,a,right,1) && h->cell.x == left.x);
    CHECK(!city_pennant_place(city,&town,b,left,0));
    CHECK(city_check_story(city,&town,(Object){SIGN,1,3},-1,0) == PLACE_OCCUPIED);
    CHECK(city_pennant_place(city,&town,a,left,0) && h->cell.x == right.x);
    CityRoute route = city_route(city,right,grill);
    CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count);
    city_route_free(&route);
    CHECK(city_pennants_valid(city,&town) && city_houses_valid(city,&town) && city_branches_valid(city,&town));

    City *copy = city_import(&day,11);
    CHECK(copy);
    for (size_t i = 0; i < city_home_count(city); ++i) CHECK(city_house_restore(copy,&town,*city_home(city,i)));
    CHECK(city_branch_restore(copy,&town,*city_branch(city,0)) && copy->next_id == c);
    CHECK(!city_pennant_restore(copy,&town,(CityPennant){.id=CITY_DYNAMIC}));
    CHECK(!city_pennant_restore(copy,&town,(CityPennant){.id=h->fish}));
    CHECK(!city_pennant_restore(copy,&town,(CityPennant){.id=grill}));
    CHECK(!city_pennant_restore(copy,&town,(CityPennant){.id=home}));
    CHECK(city_pennant_restore(copy,&town,*city_pennant(city,0)) && copy->next_id == c);
    CHECK(!city_pennant_restore(copy,&town,(CityPennant){.id=b,.at=right,.placed=true}));
    CHECK(city_pennant_restore(copy,&town,*city_pennant(city,1)) && copy->next_id == c);
    CHECK(city_pennant_restore(copy,&town,*city_pennant(city,2)) && copy->next_id == c+1);
    CHECK(city_pennants_valid(copy,&town) && city_houses_valid(copy,&town) && city_branches_valid(copy,&town));
    check_piece(copy,0,a,left,0,true);
    check_piece(copy,2,c,(Cell){0},1,false);
    copy->pennants[1].id = grill;
    CHECK(!city_pennants_valid(copy,&town) && !city_branches_valid(copy,&town));
    copy->pennants[1].id = home;
    CHECK(!city_pennants_valid(copy,&town) && !city_houses_valid(copy,&town));
    copy->pennants[1].id = b;
    CHECK(city_attach(copy,&day));
    --copy->next_id;
    CHECK(!city_cursor_valid(copy) && !city_pennant_award(copy) && !city_houses_valid(copy,&town));
    ++copy->next_id;
    CHECK(city_pennant_award(copy) == c+1 && city_cursor_valid(copy));
    city_free(copy);
    city_free(city);
}

static void restore(void)
{
    City *city = start(false);
    CityRecord bench = {.type=CITY_BUILDING,.building.object.kind=BENCH};
    CityId old = city_add(city,bench), gap = city_add(city,bench);
    CHECK(old && gap == old+1 && city_remove(city,gap) && city_pennant_award(city) == gap+1);
    CHECK(!city_add(city,bench) && !city_pennant_restore(city,&town,*city_pennant(city,0)));
    city_free(city);
    city = city_import(&day,11);
    CHECK(city && city_add(city,bench) == old);
    CHECK(city_add(city,bench) == gap && city_remove(city,gap));
    CHECK(!city_pennant_restore(city,&town,(CityPennant){.id=gap}) && city_cursor_valid(city));
    CityId high = UINT64_C(0x100000100);
    CityPennant bad[] = {
        {.id=old}, {.id=1}, {.id=UINT64_MAX}, {.id=high,.at={-1,-1}},
        {.id=high,.facing=2}, {.id=high,.placed=true,.facing=-1},
        {.id=high,.placed=true,.at=day.opening[0]}, {.id=high,.placed=true,.at={18,19}},
        {.id=high,.placed=true,.at={-1,-1}}
    };
    for (size_t i = 0; i < sizeof bad/sizeof *bad; ++i)
        CHECK(!city_pennant_restore(city,&town,bad[i]) && !city_pennant_count(city) && city->next_id == gap+1);
    CityPennant p = {.id=high,.at={0,0},.placed=true};
    CHECK(city_pennant_restore(city,&town,p) && !city_pennant_restore(city,&town,p));
    CHECK(!city_pennant_restore(city,&town,(CityPennant){.id=high-1}));
    CHECK(!city_pennant_restore(city,&town,(CityPennant){.id=high+1,.placed=true}));
    CHECK(!city_pennant_place(city,&town,high,(Cell){1,2},1) && !city_pennant_store(city,high));
    CHECK(city_pennant_restore(city,&town,(CityPennant){.id=UINT64_MAX-1,.facing=1}));
    CHECK(city_attach(city,&day) && city->next_id == UINT64_MAX && !city_pennant_award(city));
    CHECK(city_pennants_valid(city,&town) && !city_pennant_by_id(city,gap));
    city_occupy(city,(Object){FESTIVAL_PENNANTS,0,0},footprints[FESTIVAL_PENNANTS],0);
    CHECK(!city_pennants_valid(city,&town) && !city_validate_layout(city,&town));
    CHECK(!city_pennant_store(city,high) && !city_pennant_place(city,&town,high,(Cell){1,2},1));
    city_free(city);
}

int main(void)
{
    bend_and_storage();
    full_land();
    signed_land();
    interleaved();
    restore();
    return 0;
}
