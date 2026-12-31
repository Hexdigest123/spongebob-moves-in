/* HEX-301: the Glove World rides, from the spots they accept to a visitor's pay and BBCh. */
#include "core/boardwalk.h"
#include "core/city_clear.h"
#include "core/city_internal.h"
#include "core/city_route.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/quests.h"
#include "editor.h"
#include "render/rides.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { COINS = 1000000000, LIMIT = DAY_SAVE_BYTES+32768,
       // BBCh, see city_save.c. The rides come last, right before the checksum.
       NEXT = 20, HEADER = 44, PARCEL = 8+CITY_CELLS, RECORD = 36,
       ID = 0, KIND = 8, X = 12, Y = 16, FACING = 20, PHASE = 24, VISITOR = 28, TICKS = 32 };
static const char path[] = "rides-test.town1";
static Game game;
static FirstDay *const day = &game.day;
static Town *const town = &game.town;
static City *city;
static uint8_t saved[LIMIT], bad[LIMIT];
static size_t size;

/* ---- towns ------------------------------------------------------------------ */

static void begin(void)
{
    city_free(city);
    game_init(&game);
    game.mode = STORY;
    day_init(day);
    CHECK(day_town(day,town) && day_build(day,town,(Object){PINEAPPLE,11,22}));
    day->sectors = 0xffff;
    day->kitchen.coins = COINS;
    day->kitchen.xp = passport_xp(PASSPORT_LAST); // No level pays anything in between.
    city = game.city = city_import(day,11);
    CHECK(city && city_attach(city,day) && day_town(day,town));
}

// A cell of the pier: a counts south from its north end and d from the shore.
static Cell deck(int a, int d) { return (Cell){36+d,-9+a}; }

// Buy sections in an order that always has a way to them.
static void pier(unsigned sections)
{
    static const int order[] = {2,3,4,5,1,6};
    for (int i = 0; i < 6; ++i) {
        CityQuote q;
        if (!(sections >> (order[i]-1) & 1)) continue;
        CHECK(city_quote(city,(Cell){4,order[i]-2},&q) && q.section == order[i] && city_purchase(city,q));
    }
}

static void clear_deck(int section, int keep)
{
    for (int i = 0; i < CITY_CELLS; ++i) {
        Cell c = deck(9*(section-1)+i/DAY_EDGE,i%DAY_EDGE);
        if (!city_obstacle(city,c) || keep-- > 0) continue;
        CHECK(city_clear(city,c,0));
        day->outer_cleared = true;
    }
}

static void finish_pier(void)
{
    pier(63);
    for (int s = 1; s <= 6; ++s) clear_deck(s,0);
}

static CityId stand(RideKind kind, int a, int d, int facing)
{
    CityId id = city_ride_buy(city,town,kind,deck(a,d),facing);
    CHECK(id);
    return id;
}

static bool same_cell(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }

static Cell gate(CityId id)
{
    const Ride *r = city_ride_by_id(city,id);
    return ride_step(r->kind,r->at,r->facing);
}

// Every resident, every trip and a household, wherever there is room.
static void put(int kind)
{
    for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i) {
        Object o = {kind,i%TOWN_SIZE,i/TOWN_SIZE};
        if (city_check_story(city,town,o,-1,0) != PLACE_OK) continue;
        CHECK(day_build(day,town,o) && city_sync_story(city,town));
        return;
    }
    CHECK(false);
}

static void neighborhood(void)
{
    begin();
    day->harvests = 63;
    day->jelly = 100;
    day->fishing_done = 1;
    day->kitchen.stock[BURGER] = 21;
    put(DAVE_HOME);
    CHECK(day_deliver(day,DAVE,0,NULL));
    static const int first[] = {
        BAKERY,ROCK_HOME,MOAI,NET_STORE,FIELDS_SIGN,GOO_SIGN,CINEMA,JUDY_HOME,HARRY_HOME,TREEDOME,
        POLICE_STATION,ANCHOR_HOME,BOATING_SCHOOL,PUFF_HOME,MUSEUM,CHUM_BUCKET,MARKET,FLOWER_SHOP,JAIL,ROCKET,
        TICKI_SIGN,CHUMINATOR,ICE_CREAM,FLOWER_POT
    };
    CHECK(day_clear(day,(Cell){26,9},0));
    for (size_t i = 0; i < sizeof first/sizeof *first; ++i) put(first[i]);
    day->pearl_line = 0; // Has said hello.
    day->larry_met = 1;
    day->kelp_harvests = 4;
    day->kitchen.stock[FOOD_KELP] = 8;
    day->chum_made = day->chum_served = day->wishes[PLANKTON].served = 1;
    day->lab_done = 1;
    day->work_done[PLANKTON] = 1;
    put(GYM);
    put(KELPSHAKE);
    put(WORKSHOP);
    CHECK(day_welcome_gene(day) && day_welcome_neptune(day) && passport_claim(day,PASSPORT_LAST,NULL));
    put(FRANK_HOME);
    put(MARTHA_HOME);
    put(TOMMY_HOME);
    put(BILL_HOME);
    put(HAMMOCK);
    day->wishes[SQUIDWARD].served = 2;
    for (int i = 0; i < QUEST_STEPS; ++i) CHECK(day_quest_claim(day,QUEST_STEPS*PEACE_AT_LAST+i,NULL));
    put(TOWER_HOME);
    for (int i = 0; i < NEWCOMERS; ++i) day->newcomer_line[i] = LINES_DONE;
    for (int who = 0; who < RESIDENT_COUNT; ++who) CHECK(day_present(day,who));
    CHECK(day_valid(day) && day_housing_status(day) == HOUSING_READY);
}

static CityId household(void)
{
    for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i) {
        Cell c = {i%TOWN_SIZE,i/TOWN_SIZE};
        CityId id = city_house_buy(city,town,c,0);
        if (!id) continue;
        city_houses_away(city,HOUSE_BUILD,false);
        return id;
    }
    CHECK(false);
    return 0;
}

/* ---- buying, placing and moving ------------------------------------------------ */

static void table(void)
{
    static const struct { const char *name; int price, turns; } want[RIDE_KINDS] = {
        [FERRIS_WHEEL] = {"Ferris Wheel",3600,2}, [ROLLERCOASTER] = {"Fiery Fist O' Pain",4000,1}
    };
    CHECK(ride_pay.coins == 11 && ride_pay.xp == 5 && !ride_pay.jelly && RIDE_TICKS == 5*60*SIM_HZ);
    for (int k = 0; k < RIDE_KINDS; ++k) {
        CHECK(!strcmp(ride_name(k),want[k].name) && ride_price(k) == want[k].price && ride_turns(k) == want[k].turns);
        // The rules and the drawing keep their own numbers.
        CHECK(ride_turns(k) == ride_facings(k));
        for (int facing = 0; facing < ride_turns(k); ++facing) {
            Footprint f = ride_size(k,facing), drawn = ride_lot(k,facing);
            CHECK(f.w == drawn.w && f.h == drawn.h);
            // One step outside of a front edge.
            Cell at = {100,-50}, step = ride_step(k,at,facing);
            int x = step.x-at.x, y = step.y-at.y;
            CHECK((x == f.w && y >= 0 && y < f.h) || (y == f.h && x >= 0 && x < f.w));
        }
    }
    CHECK(same_cell(ride_step(FERRIS_WHEEL,(Cell){0,0},0),(Cell){2,1}));
    CHECK(same_cell(ride_step(FERRIS_WHEEL,(Cell){0,0},1),(Cell){1,2}));
    CHECK(same_cell(ride_step(ROLLERCOASTER,(Cell){0,0},0),(Cell){5,2}));
    for (int who = -1; who <= RESIDENT_COUNT; ++who) {
        bool anyone = (unsigned)who < RESIDENT_COUNT && who != BOT_RED && who != BOT_GREEN && who != BOT_BLUE &&
                      who != OFFICER_TALL && who != OFFICER_SHORT;
        bool big = who == LARRY || who == NEPTUNE || who == PEARL || who == MAN_RAY;
        CHECK(ride_carries(ROLLERCOASTER,who) == anyone && ride_carries(FERRIS_WHEEL,who) == (anyone && !big));
    }
    CHECK(!city_ride_count(NULL) && !city_ride(NULL,0) && !city_ride_by_id(NULL,1) && !city_ride_kind(NULL,0) &&
          !city_rider(NULL,KRABS) && !city_ride_gate(NULL,(Cell){0,0},0) && !city_rides_step(NULL,1,false));
    CHECK(!city_ride_buy(NULL,town,0,(Cell){0,0},0) && !city_ride_start(NULL,1,KRABS) && !city_ride_claim(NULL,1,NULL));
}

// The same answer from every single cell. Section holds what is wrong with each.
static PlaceResult expected(const PlaceResult section[6], RideKind kind, Cell at, int facing)
{
    int w = kind == ROLLERCOASTER ? 5 : facing ? 3 : 2, h = kind == ROLLERCOASTER ? 5 : facing ? 2 : 3;
    Cell step = kind == ROLLERCOASTER ? (Cell){5,2} : facing ? (Cell){1,2} : (Cell){2,1};
    PlaceResult worst = PLACE_OK, taken = PLACE_OK;
    for (int i = 0; i <= w*h; ++i) {
        bool lot = i < w*h;
        Cell c = lot ? (Cell){at.x+i%w,at.y+i/w} : (Cell){at.x+step.x,at.y+step.y};
        int a = c.y+9, d = c.x-36;
        PlaceResult r = d < 0 || d > 8 || a < 0 || a > 53 ? (lot ? PLACE_BOARDWALK : PLACE_GATE) : section[a/9];
        if (r > worst) worst = r;
        if (city_at(city,c) && taken == PLACE_OK) taken = lot ? PLACE_OCCUPIED : PLACE_GATE;
    }
    return worst != PLACE_OK ? worst : taken;
}

static void refuse(RideKind kind, Cell at, int facing, PlaceResult why)
{
    FirstDay before = *day;
    CityId next = city->next_id;
    size_t count = city->ride_count;
    CHECK(city_ride_check(city,town,kind,at,facing,0) == why);
    CHECK(!city_ride_buy(city,town,kind,at,facing));
    CHECK(!memcmp(&before,day,sizeof before) && city->next_id == next && city->ride_count == count);
}

static void check_pier(const PlaceResult section[6])
{
    for (int kind = 0; kind < RIDE_KINDS; ++kind) {
        int seen[PLACE_BOARDWALK+1] = {0};
        for (int facing = -1; facing <= 4; ++facing)
            for (int y = -17; y < 54; ++y)
                for (int x = 28; x < 54; ++x) {
                    PlaceResult r = city_ride_check(city,town,kind,(Cell){x,y},facing,0);
                    if (facing < 0 || facing >= ride_turns(kind)) CHECK(r == PLACE_INVALID);
                    else CHECK(r == expected(section,kind,(Cell){x,y},facing));
                    ++seen[r];
                }
        CHECK(seen[PLACE_OK] && seen[PLACE_BOARDWALK] && seen[PLACE_FOR_SALE] && seen[PLACE_DEBRIS] &&
              seen[PLACE_GATE] && seen[PLACE_OCCUPIED]);
    }
}

static void placement(void)
{
    // Sections 1 and 6 for sale, 2 and 3 finished, one last piece on 4 and a
    // job on the last one of 5.
    begin();
    refuse(FERRIS_WHEEL,deck(20,3),0,PLACE_FOR_SALE);
    pier(0x1e);
    refuse(FERRIS_WHEEL,deck(20,3),0,PLACE_DEBRIS);
    for (int s = 2; s <= 5; ++s) clear_deck(s,s > 3);
    CHECK(boardwalk_left(city,1) == -1 && boardwalk_left(city,2) == 0 && boardwalk_left(city,4) == 1);
    CHECK(boardwalk_left(city,0) == -1 && boardwalk_left(city,7) == -1 && boardwalk_left(NULL,2) == -1);
    Cell last = {0};
    for (int i = 0; i < CITY_CELLS; ++i)
        if (city_obstacle(city,deck(36+i/9,i%9))) last = deck(36+i/9,i%9);
    CHECK(city_start_clearing(city,day,last,0,(Kind)city_root_kind(city,last),NULL));
    CHECK(day_build(day,town,(Object){SIGN,deck(16,4).x,deck(16,4).y}) && city_sync_story(city,town));
    PlaceResult section[] = {PLACE_FOR_SALE,PLACE_OK,PLACE_OK,PLACE_DEBRIS,PLACE_DEBRIS,PLACE_FOR_SALE};
    check_pier(section);
    // The star counts as debris until somebody collects it.
    day_step(day,INT_MAX);
    CHECK(city_work_slots(city,day) == 2 && boardwalk_left(city,5) == 1);
    check_pier(section);
    CHECK(city_collect_clearing(city,day,day_clearing(day,last,0),NULL));
    section[4] = PLACE_OK;
    check_pier(section);

    // The pier is nine cells deep, so the coaster's gate ends up over the water.
    CHECK(city_ride_check(city,town,ROLLERCOASTER,deck(20,3),0,0) == PLACE_OK);
    refuse(ROLLERCOASTER,deck(20,4),0,PLACE_GATE);
    refuse(ROLLERCOASTER,deck(20,5),0,PLACE_BOARDWALK);
    CHECK(city_ride_check(city,town,FERRIS_WHEEL,deck(20,6),0,0) == PLACE_OK);
    refuse(FERRIS_WHEEL,deck(20,7),0,PLACE_GATE);
    CHECK(city_ride_check(city,town,FERRIS_WHEEL,deck(20,6),1,0) == PLACE_OK);
    // Only its doorstep would stand on the section with the debris.
    refuse(FERRIS_WHEEL,deck(25,3),1,PLACE_DEBRIS);
    CHECK(city_ride_check(city,town,FERRIS_WHEEL,deck(24,3),1,0) == PLACE_OK);

    const int far[] = {INT_MIN,INT_MIN+1,-1000000,1000000,INT_MAX-1,INT_MAX};
    for (int i = 0; i < 36; ++i)
        for (int kind = 0; kind < RIDE_KINDS; ++kind) refuse(kind,(Cell){far[i%6],far[i/6]},0,PLACE_BOARDWALK);
    refuse(RIDE_KINDS,deck(20,3),0,PLACE_INVALID);
    refuse((RideKind)-1,deck(20,3),0,PLACE_INVALID);

    // Whatever stands on the doorstep blocks it, from a lamp to the other ride.
    static const int kinds[] = {STREET_LIGHT,BENCH,BEACH_UMBRELLA};
    for (int i = 0; i < 3; ++i) {
        if (kinds[i] == BENCH) continue;
        FirstDay before = *day;
        Cell c = deck(21,5);
        CHECK(day_build(day,town,(Object){kinds[i],c.x,c.y}) && city_sync_story(city,town));
        refuse(FERRIS_WHEEL,deck(20,3),0,PLACE_GATE);
        CHECK(city_ride_check(city,town,FERRIS_WHEEL,deck(21,3),0,0) == PLACE_OK);
        *day = before;
        CHECK(day_town(day,town) && city_sync_story(city,town));
        CHECK(city_ride_check(city,town,FERRIS_WHEEL,deck(20,3),0,0) == PLACE_OK);
    }
    stand(ROLLERCOASTER,20,3,0);
    refuse(FERRIS_WHEEL,deck(21,1),0,PLACE_GATE);    // Its own doorstep inside the coaster.
    refuse(FERRIS_WHEEL,deck(21,7),1,PLACE_BOARDWALK);
    refuse(FERRIS_WHEEL,deck(21,2),0,PLACE_OCCUPIED);
}

static void purchase(void)
{
    begin();
    finish_pier();
    for (int kind = 0; kind < RIDE_KINDS; ++kind) {
        Cell at = kind ? deck(30,2) : deck(20,3);
        Footprint f = ride_size(kind,0);
        day->kitchen.coins = ride_price(kind)-1;
        CHECK(city_ride_check(city,town,kind,at,0,0) == PLACE_OK && !city_ride_buy(city,town,kind,at,0));
        CHECK(day->kitchen.coins == ride_price(kind)-1 && !city_ride_kind(city,kind));
        day->kitchen.coins = ride_price(kind)+7;
        int xp = day->kitchen.xp;
        CityId next = city->next_id, id = city_ride_buy(city,town,kind,at,0);
        CHECK(id == next && city->next_id == id+1 && day->kitchen.coins == 7 && day->kitchen.xp == xp+1);
        const Ride *r = city_ride_kind(city,kind);
        CHECK(r && r == city_ride(city,(size_t)kind) && r == city_ride_by_id(city,id) && city_ride_count(city) == (size_t)kind+1);
        CHECK(r->kind == (RideKind)kind && same_cell(r->at,at) && !r->facing && r->phase == RIDE_OPEN && !r->ticks);
        for (int y = -1; y <= f.h; ++y)
            for (int x = -1; x <= f.w; ++x) {
                Cell c = {at.x+x,at.y+y};
                bool lot = x >= 0 && y >= 0 && x < f.w && y < f.h;
                CHECK(city_at(city,c) == (lot ? id : 0) && city_step_cost(city,c) == !lot);
            }
        CHECK(city_ride_gate(city,ride_step(kind,at,0),0) && !city_ride_gate(city,ride_step(kind,at,0),id));
        // One of each per town, however many coins are left.
        day->kitchen.coins = COINS;
        for (int a = 0; a < 40; ++a) refuse(kind,deck(a,1),0,PLACE_FULL);
    }
    CHECK(!city_ride(city,2) && city_validate_layout(city,town) && city_rides_valid(city,town));
    // XP near its limit must not cost the coins either.
    begin();
    finish_pier();
    day->kitchen.xp = INT_MAX;
    CHECK(!city_ride_buy(city,town,FERRIS_WHEEL,deck(20,3),0) && day->kitchen.coins > COINS/2);
}

static bool covers(Cell at, Footprint f, Cell c)
{
    return c.x >= at.x && c.x < at.x+f.w && c.y >= at.y && c.y < at.y+f.h;
}

// No lot, light, house, shop or prize may ever stand on a ride or its doorstep.
static void guards(void)
{
    neighborhood();
    finish_pier();
    for (int i = 0; i < 15; ++i) household();
    city_street_step(city,HOUSE_DOOR,false);
    for (int i = 0; i < FESTIVAL_DINERS; ++i) {
        CivilianWish *w = &city->homes[i].wish;
        w->served = FESTIVAL_SERVED;
        w->offer = FESTIVAL_SERVED+1;
        w->previous = w->food;
    }
    CityId prize = city_pennant_award(city);
    CHECK(prize && !city_ride_count(city));
    CityId rides[] = {stand(FERRIS_WHEEL,16,2,1),stand(ROLLERCOASTER,30,1,0)};
    int refused = 0, open = 0;
    for (int n = 0; n < 2; ++n) {
        const Ride *r = city_ride_by_id(city,rides[n]);
        Cell step = gate(r->id);
        Footprint lot = ride_size(r->kind,r->facing);
        CHECK(!city_at(city,step) && city_step_cost(city,step) == 1);
        for (int i = 0; i < LOT_COUNT+LIGHT_COUNT; ++i) {
            int kind = i < LOT_COUNT ? lot_kinds[i] : light_kinds[i-LOT_COUNT];
            for (int facing = 0; facing < (catalog_rotatable(kind) ? 4 : 1); ++facing) {
                Footprint f = kind == BOATING_SCHOOL ? (Footprint){CAMPUS_SIZE,CAMPUS_SIZE} :
                                                       oriented(footprints[kind],facing);
                int moving = -1; // Single buildings already stand somewhere.
                for (int j = 0; j < town->count; ++j)
                    if (town->objects[j].kind == kind && kind != FLOWER_POT && light_type(kind) < 0) moving = j;
                for (int y = step.y-f.h; y <= step.y+1; ++y)
                    for (int x = step.x-f.w; x <= step.x+1; ++x) {
                        PlaceResult result = city_check_story(city,town,(Object){kind,x,y},moving,facing);
                        bool hit = covers((Cell){x,y},f,step);
                        if (hit) CHECK(result == PLACE_GATE || result == PLACE_OCCUPIED || result == PLACE_OUTSIDE);
                        for (int j = 0; j < lot.w*lot.h; ++j)
                            if (covers((Cell){x,y},f,(Cell){r->at.x+j%lot.w,r->at.y+j/lot.w}))
                                CHECK(result != PLACE_OK);
                        refused += result == PLACE_GATE;
                        open += result == PLACE_OK;
                    }
            }
        }
        for (int facing = 0; facing < 4; ++facing)
            for (int i = 0; i < 4; ++i) {
                Cell c = {step.x-i%2,step.y-i/2};
                CHECK(city_house_check(city,town,c,facing,0) != PLACE_OK);
                CHECK(!city_house_buy(city,town,c,facing));
            }
        for (int i = 0; i < 9; ++i) {
            Cell c = {step.x-i%3,step.y-i/3};
            CHECK(city_branch_check(city,town,SHAKE_BAR,c,0,0) != PLACE_OK);
        }
        CHECK(city_branch_check(city,town,GRILL,(Cell){step.x,step.y},0,0) != PLACE_OK);
        CHECK(city_pennant_check(city,town,prize,step,0) == PLACE_GATE);
        CHECK(!city_pennant_place(city,town,prize,step,0));
        CHECK(city_pennant_check(city,town,prize,r->at,0) == PLACE_OCCUPIED);
        CHECK(city_check_story(city,town,(Object){STREET_LIGHT,step.x,step.y},-1,0) == PLACE_GATE);
        // Beside the doorstep there is room, and the way to it stays open.
        CHECK(city_check_story(city,town,(Object){STREET_LIGHT,step.x+1,step.y},-1,0) == PLACE_OK);
        // Whoever goes around the checks still can't save it.
        FirstDay before = *day;
        CHECK(day_build(day,town,(Object){STREET_LIGHT,step.x,step.y}));
        city_sync_story(city,town);
        CHECK(!city_validate_layout(city,town) && !city_slot_save(city,path));
        *day = before;
        CHECK(day_town(day,town) && city_sync_story(city,town) && city_validate_layout(city,town));
    }
    CHECK(refused > 100 && open > 100);
    // The other way round: one ride on the doorstep of the other.
    CHECK(same_cell(gate(rides[1]),deck(32,6)));
    CHECK(city_ride_check(city,town,FERRIS_WHEEL,deck(31,6),0,rides[0]) == PLACE_GATE);
    CHECK(city_ride_check(city,town,FERRIS_WHEEL,deck(33,6),0,rides[0]) == PLACE_OK);

    // Neither may a ride take the last step in front of a house.
    CHECK(city_ride_move(city,town,rides[0],deck(1,6),0));
    CityId home = city_house_buy(city,town,deck(16,2),0);
    CHECK(home);
    CHECK(city_ride_check(city,town,FERRIS_WHEEL,deck(16,4),0,rides[0]) == PLACE_OCCUPIED);
    CHECK(city_ride_check(city,town,FERRIS_WHEEL,deck(17,4),0,rides[0]) == PLACE_OK); // One of two is left.
    CHECK(city_ride_check(city,town,FERRIS_WHEEL,deck(16,5),0,rides[0]) == PLACE_OK);
}

static Ride state(CityId id) { return *city_ride_by_id(city,id); }

static void moving(void)
{
    begin();
    finish_pier();
    CityId wheel = stand(FERRIS_WHEEL,20,3,0), coaster = stand(ROLLERCOASTER,30,2,0);
    CHECK(city_ride_start(city,coaster,SPONGEBOB)); // The other one doesn't matter.
    FirstDay before = *day;
    static const struct { int a, d, facing; } spots[] = {{21,3,0},{21,3,1},{20,4,1},{0,0,0},{51,6,0},{20,3,0}};
    for (size_t i = 0; i < sizeof spots/sizeof *spots; ++i) {
        Ride old = state(wheel);
        Cell at = deck(spots[i].a,spots[i].d);
        CHECK(city_ride_check(city,town,FERRIS_WHEEL,at,spots[i].facing,wheel) == PLACE_OK);
        CHECK(city_ride_move(city,town,wheel,at,spots[i].facing));
        Ride now = state(wheel);
        CHECK(same_cell(now.at,at) && now.facing == spots[i].facing && now.id == wheel && city_ride_count(city) == 2);
        // Both lots, cell by cell.
        Footprint a = ride_size(old.kind,old.facing), b = ride_size(now.kind,now.facing);
        for (int y = -12; y < 48; ++y)
            for (int x = 34; x < 47; ++x) {
                Cell c = {x,y};
                bool lot = covers(at,b,c);
                if (lot || covers(old.at,a,c)) CHECK(city_at(city,c) == (lot ? wheel : 0));
            }
        CHECK(city_validate_layout(city,town) && city_rides_valid(city,town));
    }
    CHECK(!memcmp(&before,day,sizeof before)); // Free.
    const Ride still = state(wheel);
    CHECK(!city_ride_move(city,town,wheel,deck(20,7),0) && !city_ride_move(city,town,wheel,deck(20,3),2));
    CHECK(!city_ride_move(city,town,wheel,deck(31,3),0) && !city_ride_move(city,town,0,deck(1,1),0));
    CHECK(!city_ride_move(city,town,wheel+100,deck(1,1),0) && !city_ride_move(city,town,wheel,(Cell){10,10},0));
    CHECK(city_ride_check(city,town,ROLLERCOASTER,deck(1,1),0,wheel) == PLACE_INVALID);
    CHECK(!memcmp(&still,city_ride_by_id(city,wheel),sizeof still));

    // It stays put from the first step to the last minute, and no longer.
    CHECK(city_ride_start(city,wheel,KRABS));
    for (int phase = RIDE_COMING; phase <= RIDE_ABOARD; ++phase) {
        CHECK(state(wheel).phase == (RidePhase)phase);
        CHECK(city_ride_check(city,town,FERRIS_WHEEL,deck(1,1),0,wheel) == PLACE_INVALID);
        CHECK(!city_ride_move(city,town,wheel,deck(1,1),0) && same_cell(state(wheel).at,deck(20,3)));
        CHECK(city_ride_enter(city,wheel) == (phase == RIDE_COMING));
    }
    CHECK(city_rides_step(city,RIDE_TICKS,false) && state(wheel).phase == RIDE_PAYS);
    CHECK(city_ride_move(city,town,wheel,deck(1,1),0) && state(wheel).phase == RIDE_PAYS);
    CHECK(city_ride_claim(city,wheel,NULL) && city_ride_move(city,town,wheel,deck(2,1),1));
}

/* ---- visitors ------------------------------------------------------------------ */

static bool movie_night(void) { return day_outing_start(day,MOVIE_NIGHT); }
static bool mars(void) { return day_outing_start(day,MARS_TRIP); }
static bool gary_walk(void) { return day_leash_start(day,LEASH_GARY); }
static bool lagoon_krabs(void) { return day_lagoon_visit(day,KRABS); }
static bool tacka(void) { return day_tiki_visit_for(day,SQUIDWARD); }
static bool shift(void) { return day_beach_start(day,LIFEGUARD); }
static bool beach_contest(void) { return day_beach_start(day,CONTEST); }
static bool puns(void) { return day_work_start(day,GENE); }
static bool inspection(void) { return day_critic_start(day); }
static bool tuxedo(void) { return day_tuxedo_start(day); }
static bool count_money(void) { return day_work_start(day,KRABS); }
static bool dance(void) { return day_work_start(day,SPONGEBOB); }
static bool grill(void) { return day_contest_start(day); }
static bool allowance(void) { return day_allowance_start(day); }
static bool museum(void) { return day_museum_start(day); }
static bool movie(void) { return day_movie_start(day); }
static bool stash(void) { return day_stash_start(day); }
static bool spar(void) { return day_spar_start(day); }
static bool lab(void) { return day_lab_start(day); }
static bool fish(void) { return day_fish_start(day,PATRICK,false); }
static bool fish_both(void) { return day_fish_start(day,SPONGEBOB,true); }
static bool fields(void) { return day_fields_start(day,SPONGEBOB,false); }
static bool lesson(void) { return day_school_start(day,DRIVING,0); }
static bool complaint(void) { return day_school_start(day,COMPLAINT,0); }
static bool field_trip(void) { return day_school_start(day,FIELD_TRIP,(1<<FRANK)|(1<<MARTHA)); }

#define BY(who) (1u << (who))
static const struct { bool (*start)(void); unsigned who; } jobs[] = {
    {movie_night,BY(SPONGEBOB)|BY(PATRICK)}, {mars,BY(SPONGEBOB)|BY(PATRICK)}, {gary_walk,BY(SPONGEBOB)},
    {lagoon_krabs,BY(KRABS)}, {tacka,BY(SQUIDWARD)}, {shift,BY(LARRY)}, {beach_contest,BY(LARRY)|BY(SANDY)},
    {puns,BY(GENE)}, {count_money,BY(KRABS)}, {dance,BY(SPONGEBOB)}, {grill,BY(SPONGEBOB)|BY(NEPTUNE)},
    {allowance,BY(PEARL)|BY(KRABS)}, {museum,BY(JUDY)}, {movie,BY(DAVE)}, {stash,BY(PATRICK)},
    {spar,BY(SANDY)|BY(SPONGEBOB)}, {lab,BY(PLANKTON)}, {fish,BY(PATRICK)}, {fish_both,BY(SPONGEBOB)|BY(PATRICK)},
    {fields,BY(SPONGEBOB)}, {lesson,BY(PUFF)|BY(SPONGEBOB)}, {complaint,BY(PUFF)|BY(SQUIDWARD)},
    {field_trip,BY(PUFF)|BY(FRANK)|BY(MARTHA)}, {inspection,BY(GENE)}, {tuxedo,BY(SQUIDWARD)}
};

// Whoever rides is busy everywhere, and whoever is busy anywhere can't ride.
static void busy(void)
{
    neighborhood();
    finish_pier();
    CityId wheel = stand(FERRIS_WHEEL,20,3,0), coaster = stand(ROLLERCOASTER,30,2,0);
    CHECK(work_valid(day));
    for (int who = 0; who < RESIDENT_COUNT; ++who)
        for (int kind = 0; kind < RIDE_KINDS; ++kind) {
            CityId id = kind ? coaster : wheel;
            bool fits = ride_carries(kind,who);
            CHECK(ride_guest(day,who) && city_ride_start(city,id,who) == fits);
            CHECK(ride_busy(day,who) == fits && day_working(day,who) == fits && !day_away(day,who));
            CHECK((city_rider(city,who) != NULL) == fits && work_valid(day));
            if (!fits) continue;
            CHECK(!city_ride_start(city,id,KRABS) && !city_ride_start(city,kind ? wheel : coaster,who));
            CHECK(!day_work_start(day,who) && !school_guest(day,who) && !ride_guest(day,who));
            CHECK(city_ride_enter(city,id) && day_away(day,who) && day_working(day,who) && work_valid(day));
            CHECK(!day_work_start(day,who) && !city_ride_start(city,kind ? wheel : coaster,who));
            CHECK(city_rides_step(city,RIDE_TICKS,false) && !day_away(day,who) && !day_working(day,who));
            CHECK(!ride_busy(day,who) && !city_rider(city,who) && city_ride_claim(city,id,NULL));
        }
    CHECK(!city_ride_start(city,coaster,-1) && !city_ride_start(city,coaster,RESIDENT_COUNT) &&
          !city_ride_start(city,0,KRABS) && !city_ride_start(city,coaster+50,KRABS));

    int crossed = 0;
    for (size_t i = 0; i < sizeof jobs/sizeof *jobs; ++i) {
        const FirstDay before = *day;
        CHECK(jobs[i].start());
        *day = before;
        for (int who = 0; who < RESIDENT_COUNT; ++who) {
            if (!(jobs[i].who & BY(who))) {
                // Everybody else is still free to go.
                CHECK(jobs[i].start() && city_ride_start(city,coaster,who) == ride_carries(ROLLERCOASTER,who));
                CHECK(work_valid(day));
                city_ride_abandon(city,coaster);
                *day = before;
                continue;
            }
            for (int aboard = 0; aboard < 2; ++aboard) {
                CHECK(city_ride_start(city,coaster,who) && (!aboard || city_ride_enter(city,coaster)));
                const FirstDay riding = *day;
                CHECK(!jobs[i].start() && !memcmp(&riding,day,sizeof riding) && work_valid(day));
                if (aboard) CHECK(city_rides_step(city,RIDE_TICKS,false) && city_ride_claim(city,coaster,NULL));
                else city_ride_abandon(city,coaster);
                *day = before;
            }
            CHECK(jobs[i].start() && !city_ride_start(city,coaster,who) && !ride_guest(day,who));
            CHECK(state(coaster).phase == RIDE_OPEN && !day->riders);
            // Not even a damaged file may have both.
            day->riders = BY(who);
            CHECK(!work_valid(day));
            *day = before;
            ++crossed;
        }
    }
    CHECK(crossed == 36);
    CHECK(day_tuxedo_start(day) && day_work_enter(day,SQUIDWARD));
    CHECK(day_away(day,SQUIDWARD) && !city_ride_start(city,wheel,SQUIDWARD));
    CHECK(work_step(day,TUXEDO_TICKS) && day->tuxedo.phase == WORK_READY);
    CHECK(!day_away(day,SQUIDWARD) && !city_ride_start(city,wheel,SQUIDWARD));
    CHECK(day_tuxedo_claim(day,NULL) && city_ride_start(city,wheel,SQUIDWARD));
    city_ride_abandon(city,wheel);
    // Gene has a separate job record. Keep it exclusive through collection.
    CHECK(day_critic_start(day));
    for (int phase = CRITIC_GOING; phase <= CRITIC_READY; ++phase) {
        CHECK(day->critic.phase == phase && work_valid(day));
        CHECK(!ride_guest(day,GENE) && !city_ride_start(city,wheel,GENE) && !city_ride_start(city,coaster,GENE));
        day->riders = BY(GENE);
        CHECK(!work_valid(day));
        day->riders = 0;
        if (phase == CRITIC_GOING) CHECK(day_critic_arrive(day));
        else if (phase == CRITIC_ENTERING) CHECK(day_work_enter(day,GENE));
        else if (phase == CRITIC_READY) CHECK(day_critic_claim(day,NULL));
        else CHECK(day_critic_step(day,day->critic.ticks,false,false));
    }
    CHECK(city_ride_start(city,wheel,GENE));
    city_ride_abandon(city,wheel);
    // Rent waiting at home, or a visit there.
    day->visits[KRABS] = -1;
    CHECK(!city_ride_start(city,coaster,KRABS));
    day->visits[KRABS] = VISIT_TICKS;
    CHECK(!city_ride_start(city,coaster,KRABS));
    day->visits[KRABS] = 0;
    // Rent that falls due on the way waits until afterwards.
    CHECK(city_ride_start(city,coaster,KRABS));
    day->visits[KRABS] = -1;
    CHECK(work_valid(day) && city_ride_enter(city,coaster) && work_valid(day) && city_rides_valid(city,town));
    CHECK(city_rides_step(city,RIDE_TICKS,false) && day->visits[KRABS] == -1);
}

static void pay(void)
{
    begin();
    finish_pier();
    CityId wheel = stand(FERRIS_WHEEL,20,3,0), coaster = stand(ROLLERCOASTER,30,2,0);
    Payout paid = {-1,-1,-1};
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    CHECK(!city_ride_claim(city,wheel,&paid) && !city_ride_enter(city,wheel) && paid.coins == -1);
    CHECK(city_ride_start(city,wheel,KRABS) && !city_ride_claim(city,wheel,&paid));
    CHECK(state(wheel).phase == RIDE_COMING && !state(wheel).ticks && state(wheel).visitor == KRABS);
    // Walking has no timer.
    CHECK(!city_rides_step(city,INT64_MAX,true) && state(wheel).phase == RIDE_COMING);
    CHECK(city_ride_enter(city,wheel) && !city_ride_enter(city,wheel) && !city_ride_claim(city,wheel,&paid));
    CHECK(state(wheel).ticks == RIDE_TICKS);
    city_ride_abandon(city,wheel); // Too late for that.
    CHECK(state(wheel).phase == RIDE_ABOARD);
    CHECK(!city_rides_step(city,1000,false) && state(wheel).ticks == RIDE_TICKS-1000);
    // The other ride runs on its own.
    CHECK(city_ride_start(city,coaster,SPONGEBOB) && city_ride_enter(city,coaster));
    CHECK(day->riders == ((1u<<KRABS)|(1u<<SPONGEBOB)) && day->aboard == day->riders);
    CHECK(!city_rides_step(city,RIDE_TICKS-1001,false) && state(wheel).ticks == 1);
    CHECK(city_rides_step(city,1,false) && state(wheel).phase == RIDE_PAYS && !state(wheel).ticks);
    CHECK(state(wheel).visitor == KRABS && state(coaster).phase == RIDE_ABOARD && day->riders == 1u<<SPONGEBOB);
    CHECK(!city_rides_step(city,1,false) && !city_ride_start(city,wheel,KRABS)); // Free once the pay is collected.
    CHECK(day->kitchen.coins == coins && day->kitchen.xp == xp);
    day->kitchen.coins = INT_MAX-10;
    CHECK(!city_ride_claim(city,wheel,&paid) && state(wheel).phase == RIDE_PAYS && day->kitchen.coins == INT_MAX-10);
    day->kitchen.coins = coins;
    CHECK(city_ride_claim(city,wheel,&paid) && paid.coins == 11 && paid.xp == 5 && !paid.jelly);
    CHECK(day->kitchen.coins == coins+11 && day->kitchen.xp == xp+5);
    CHECK(!city_ride_claim(city,wheel,&paid) && day->kitchen.coins == coins+11 && day->kitchen.xp == xp+5);
    CHECK(state(wheel).phase == RIDE_OPEN && !state(wheel).visitor);
    // The same visitor again, and one who never gets through.
    CHECK(city_ride_start(city,wheel,KRABS));
    city_ride_abandon(city,wheel);
    CHECK(state(wheel).phase == RIDE_OPEN && !ride_busy(day,KRABS) && !city_ride_claim(city,wheel,&paid));
    CHECK(day->kitchen.coins == coins+11 && ride_guest(day,KRABS));

    // 20x speed, and time away of any length. A single long step finishes both.
    static const struct { int64_t ticks; bool fast, done; } steps[] = {
        {0,false,false}, {-5,true,false}, {INT64_MIN,true,false}, {RIDE_TICKS-1,false,false}, {RIDE_TICKS,false,true},
        {RIDE_TICKS/20-1,true,false}, {RIDE_TICKS/20,true,true}, {INT_MAX,false,true}, {INT_MAX,true,true},
        {(int64_t)INT_MAX+1,false,true}, {INT64_C(1)<<32,true,true}, {INT64_MAX,false,true}, {INT64_MAX,true,true}
    };
    CHECK(city_rides_step(city,RIDE_TICKS,false) && city_ride_claim(city,coaster,NULL));
    for (size_t i = 0; i < sizeof steps/sizeof *steps; ++i) {
        CHECK(city_ride_start(city,wheel,KRABS) && city_ride_enter(city,wheel));
        CHECK(city_ride_start(city,coaster,SPONGEBOB) && city_ride_enter(city,coaster));
        CHECK(city_rides_step(city,steps[i].ticks,steps[i].fast) == steps[i].done);
        CHECK((state(wheel).phase == RIDE_PAYS) == steps[i].done && (day->aboard == 0) == steps[i].done);
        if (!steps[i].done && steps[i].ticks > 0) CHECK(state(coaster).ticks == (steps[i].fast ? 20 : 1));
        if (!steps[i].done) CHECK(city_rides_step(city,RIDE_TICKS,false));
        CHECK(city_ride_claim(city,wheel,NULL) && city_ride_claim(city,coaster,NULL));
    }
}

/* ---- the walk there and back ------------------------------------------------------- */

static void walkers(void)
{
    walk_reset(&game);
    for (int i = 0; i < RESIDENT_COUNT; ++i) game.walkers[i].rest = 1000000;
}

// Stands there and stays, see above.
static void post(int who, Cell c)
{
    CHECK(day_present(day,who));
    game.walkers[who].cell = c;
    game.walkers[who].position = (Vector2){c.x,c.y};
}

static bool in_lot(CityId id, Vector2 p)
{
    const Ride *r = city_ride_by_id(city,id);
    Footprint f = ride_size(r->kind,r->facing);
    return p.x > r->at.x-.5f && p.y > r->at.y-.5f && p.x < r->at.x+f.w-.5f && p.y < r->at.y+f.h-.5f;
}

// Up to the first tick aboard. Returns how long it took.
static int board(CityId id, int who)
{
    const Ride *r = city_ride_by_id(city,id);
    Walker *w = &game.walkers[who];
    Vector2 last = w->position;
    int door = 0;
    for (int t = 1; t < 10*TRIP_LIMIT; ++t) {
        walk_step(&game,1);
        CHECK(hypotf(w->position.x-last.x,w->position.y-last.y) < .25f && !w->teleport); // No jumps.
        last = w->position;
        CHECK(city_step_cost(city,w->cell));
        if (w->phase != ENTER_HOUSE) CHECK(!in_lot(id,w->position) && resident_available(&game,who));
        else {
            ++door;
            CHECK(same_cell(w->cell,gate(id)) && !resident_available(&game,who));
        }
        CHECK(day_away(day,who) == (r->phase == RIDE_ABOARD));
        if (r->phase != RIDE_ABOARD) continue;
        CHECK(door == DOOR_TICKS && r->ticks == RIDE_TICKS && in_lot(id,w->position));
        return t;
    }
    CHECK(false);
    return 0;
}

static void leave(CityId id, int who)
{
    Walker *w = &game.walkers[who];
    Cell step = gate(id);
    CHECK(!ride_busy(day,who) && w->phase == ENTER_HOUSE);
    for (int t = 0; t < DOOR_TICKS; ++t) {
        CHECK(!resident_available(&game,who));
        walk_step(&game,1);
        if (!t) CHECK(in_lot(id,w->position));
    }
    CHECK(w->phase == STROLL && !w->ride && same_cell(w->cell,step) && resident_available(&game,who));
    CHECK(w->position.x == step.x && w->position.y == step.y);
}

static void walks(void)
{
    static const struct { RideKind kind; int a, d, facing; } spots[] = {
        {FERRIS_WHEEL,20,3,0}, {FERRIS_WHEEL,16,5,1}, {ROLLERCOASTER,30,2,0}
    };
    for (int i = 0; i < 3; ++i) {
        begin();
        finish_pier();
        CityId id = stand(spots[i].kind,spots[i].a,spots[i].d,spots[i].facing);
        game.neighbors[KRABS] = (Cell){30,13};
        game.neighbors[SPONGEBOB] = (Cell){25,20};
        walkers();
        CHECK(city_ride_start(city,id,KRABS));
        int whole = board(id,KRABS);
        CHECK(whole > 5*18);
        // Nothing moves or shows while they are aboard, with or without a reload.
        for (int reload = 0; reload < 2; ++reload) {
            if (reload) walkers();
            Vector2 at = game.walkers[KRABS].position;
            walk_step(&game,500);
            CHECK(game.walkers[KRABS].position.x == at.x && game.walkers[KRABS].position.y == at.y);
            CHECK(in_lot(id,at) && !resident_available(&game,KRABS) && !game.walkers[KRABS].offsite);
        }
        CHECK(city_rides_step(city,RIDE_TICKS,false));
        // The pay may be gone before their first step outside.
        if (i) CHECK(city_ride_claim(city,id,NULL));
        leave(id,KRABS);
        if (!i) CHECK(city_ride_claim(city,id,NULL));

        // A reload on the way starts over from home.
        walkers();
        CHECK(city_ride_start(city,id,KRABS));
        for (int t = 0; t < 40; ++t) walk_step(&game,1);
        CHECK(city_ride_by_id(city,id)->phase == RIDE_COMING);
        walkers();
        CHECK(same_cell(game.walkers[KRABS].cell,game.neighbors[KRABS]) && ride_busy(day,KRABS));
        CHECK(board(id,KRABS) == whole);

        // Someone who stands in the way when they come out.
        Cell step = gate(id);
        Walker *w = &game.walkers[KRABS];
        post(SPONGEBOB,step);
        CHECK(city_rides_step(city,RIDE_TICKS,true));
        for (int t = 0; t < DOOR_TICKS; ++t) walk_step(&game,1);
        CHECK(w->phase == STROLL && !same_cell(w->cell,step) && city_step_cost(city,w->cell));
        CHECK(abs(w->cell.x-step.x) <= 3 && abs(w->cell.y-step.y) <= 3);
        CHECK(city_ride_claim(city,id,NULL));
    }
}

// Edits, a panel and people on the way, and no way at all.
static void detours(void)
{
    begin();
    finish_pier();
    CityId wheel = stand(FERRIS_WHEEL,20,6,0); // Its doorstep is the outermost cell of the pier.
    game.neighbors[KRABS] = (Cell){30,13};
    walkers();
    Walker *w = &game.walkers[KRABS];
    CHECK(city_ride_start(city,wheel,KRABS));
    game.panel = PAUSE_PANEL;
    walk_step(&game,100);
    CHECK(same_cell(w->cell,(Cell){30,13}) && !w->elapsed);
    game.panel = NO_PANEL;
    // A lamp on the very next cell, again and again.
    for (int i = 0; i < 4; ++i) {
        do walk_step(&game,1); while (w->elapsed || w->remaining < 3);
        Cell next = w->route[w->remaining-2];
        CHECK(day_build(day,town,(Object){STREET_LIGHT,next.x,next.y}) && story_layout_changed(&game,STREET_LIGHT));
        for (int t = 0; t < 40; ++t) {
            walk_step(&game,1);
            CHECK(!same_cell(w->cell,next));
        }
    }
    // With a lamp on one side of the doorstep the other is a lane one cell wide.
    // Somebody who stays there lets the visitor squeeze past.
    Cell step = gate(wheel);
    CHECK(day_build(day,town,(Object){STREET_LIGHT,step.x,step.y-1}) && story_layout_changed(&game,STREET_LIGHT));
    post(SPONGEBOB,(Cell){step.x,step.y+1});
    board(wheel,KRABS);
    CHECK(city_rides_step(city,RIDE_TICKS,false) && city_ride_claim(city,wheel,NULL));
    post(SPONGEBOB,(Cell){10,30});
    leave(wheel,KRABS);

    // The wheel leaves while its visitor is still coming out of it.
    CHECK(city_ride_start(city,wheel,KRABS));
    board(wheel,KRABS);
    CHECK(city_rides_step(city,RIDE_TICKS,false) && city_ride_claim(city,wheel,NULL));
    walk_step(&game,5);
    CHECK(w->phase == EXIT_HOUSE && city_ride_move(city,town,wheel,deck(40,2),0));
    walk_layout_changed(&game,-1);
    CHECK(w->phase == STROLL && !w->ride && same_cell(w->cell,step) && w->position.x == step.x && w->position.y == step.y);
    CHECK(city_ride_move(city,town,wheel,deck(20,6),0));
    walk_layout_changed(&game,-1);

    // Both neighbors of the doorstep taken: after thirty seconds of waiting
    // the visitor gives up and gets on with the day. Nobody is paid.
    CHECK(day_build(day,town,(Object){STREET_LIGHT,step.x,step.y+1}));
    int coins = day->kitchen.coins;
    CHECK(story_layout_changed(&game,STREET_LIGHT));
    game.neighbors[KRABS] = (Cell){30,13};
    walkers();
    game.dirty = false;
    CHECK(city_ride_start(city,wheel,KRABS));
    walk_step(&game,TRIP_LIMIT-1);
    CHECK(state(wheel).phase == RIDE_COMING && !game.dirty);
    walk_step(&game,1);
    CHECK(state(wheel).phase == RIDE_OPEN && !ride_busy(day,KRABS) && !w->ride && game.dirty);
    CHECK(day->kitchen.coins == coins && !city_ride_claim(city,wheel,NULL) && ride_guest(day,KRABS));

    // Someone who stays on the doorstep only costs a moment.
    begin();
    finish_pier();
    wheel = stand(FERRIS_WHEEL,20,3,0);
    step = gate(wheel);
    game.neighbors[KRABS] = (Cell){step.x+2,step.y};
    walkers();
    post(SPONGEBOB,step);
    CHECK(city_ride_start(city,wheel,KRABS));
    walk_step(&game,SIM_HZ);
    CHECK(state(wheel).phase == RIDE_COMING && !same_cell(w->cell,step)); // A polite one.
    CHECK(board(wheel,KRABS) < 5*SIM_HZ && same_cell(game.walkers[SPONGEBOB].cell,step));
}

// Unscripted neighbors keep walking while someone heads for a ride or outing.
static void street_ticks(int ticks)
{
    while (ticks-- > 0) {
        ++game.clock.ticks;
        mood_step(&game,1);
        animate_steps(&game,1);
        day_wish_step(day,1);
        city_street_step(city,1,game.fast);
        day_advance(day,1,game.fast);
        city_rides_step(city,1,game.fast);
        companion_step(&game,1);
        encounter_step(&game,1);
        CHECK(work_valid(day));
    }
}

static void movie_after_wait(void)
{
    neighborhood();
    finish_pier();
    game.fast = true;
    game.walk_seed = 252;
    CityId wheel = stand(FERRIS_WHEEL,19,6,0);
    CHECK(day_build(day,town,(Object){STREET_LIGHT,44,10}));
    CHECK(day_build(day,town,(Object){STREET_LIGHT,44,12}));
    story_neighbors(&game);
    CHECK(city_ride_start(city,wheel,PATRICK));
    street_ticks(889);
    Walker *w = game.walkers+PATRICK;
    CHECK(w->outing_wait == 889 && state(wheel).phase == RIDE_COMING);
    int lamp = town_at(town,footprints,(Cell){44,12});
    CHECK(lamp >= 0 && day_move_facing(day,town,lamp,(Cell){36,14},0));
    CHECK(story_layout_changed(&game,STREET_LIGHT));
    for (int i = 0; i < 5000 && state(wheel).phase == RIDE_COMING; ++i) street_ticks(1);
    CHECK(state(wheel).phase == RIDE_ABOARD && !w->outing_wait && !w->outing_delay);
    street_ticks(RIDE_TICKS/20-1+DOOR_TICKS);
    CHECK(city_ride_claim(city,wheel,NULL) && resident_available(&game,PATRICK));
    game.panel = OUTING_PANEL;
    editor_action(&game,(Action){ACT_OUTING_START,MOVIE_NIGHT});
    for (int i = 0; i < 5*TRIP_LIMIT && day->outing.inside != OUTING_PAIR; ++i) {
        CHECK(day->outing.kind == MOVIE_NIGHT);
        street_ticks(1);
    }
    CHECK(day->outing.inside == OUTING_PAIR);
}

// Patrick hammers and Sandy spars for minutes, so never on the only doorstep of a ride.
static void standing(void)
{
    neighborhood();
    finish_pier();
    CityId rides[] = {stand(FERRIS_WHEEL,20,3,0),stand(ROLLERCOASTER,30,1,0)};
    int sites = 0, domes = 0, dome = 0;
    while (town->objects[dome].kind != TREEDOME) ++dome;
    const FirstDay before = *day;
    for (int i = 0; i < 2*4*18*18; ++i) {
        Cell step = gate(rides[i/1296]), at = {step.x-9+i%18,step.y-9+i/18%18};
        int facing = i/324%4;
        if (city_check_story(city,town,(Object){JUICE_BAR,at.x,at.y},-1,facing) == PLACE_OK) {
            CHECK(city_begin_build(city,day,town,(Object){JUICE_BAR,at.x,at.y},facing) && city_sync_story(city,town));
            day->builder = JUICE_LOT+1;
            walk_reset(&game);
            CHECK(game.walkers[PATRICK].build_site == day->builder && !same_cell(game.walkers[PATRICK].cell,step));
            ++sites;
        }
        *day = before;
        CHECK(day_town(day,town) && city_sync_story(city,town));
        if (city_check_story(city,town,(Object){TREEDOME,at.x,at.y},dome,facing) == PLACE_OK) {
            CHECK(day_move_facing(day,town,dome,at,facing) && city_sync_story(city,town));
            // A lamp on the best spot leaves the next one, and so on.
            for (int lamps = 0; lamps < 6; ++lamps) {
                walk_reset(&game);
                Vector2 between;
                CHECK(spar_position(&game,&between));
                Cell bob = {(int)floorf(between.x),(int)ceilf(between.y)};
                CHECK(!same_cell(bob,step) && !same_cell((Cell){bob.x+1,bob.y-1},step));
                if (!day_build(day,town,(Object){STREET_LIGHT,bob.x,bob.y})) break;
                CHECK(city_sync_story(city,town));
            }
            ++domes;
        }
        *day = before;
        CHECK(day_town(day,town) && city_sync_story(city,town));
    }
    CHECK(sites > 50 && domes > 50);
}

/* ---- BBCh ------------------------------------------------------------------------- */

static uint32_t get32(const uint8_t *p)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= (uint32_t)p[i] << (8*i);
    return v;
}

static uint64_t get64(const uint8_t *p) { return get32(p) | (uint64_t)get32(p+4) << 32; }

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static size_t read_file(uint8_t *data)
{
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t n = fread(data,1,LIMIT,f);
    CHECK(feof(f) && !ferror(f) && !fclose(f));
    return n;
}

static void write_file(const uint8_t *data, size_t n)
{
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,n,f) == n && !fclose(f));
}

static void sign(uint8_t *data, size_t n)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < n-4; ++i) hash = (hash ^ data[i])*16777619u;
    put32(data+n-4,hash);
}

static void resume(void)
{
    CHECK(city_slot_load(&city,path,99) && city_attach(city,day) && day_town(day,town));
    CHECK(city_validate_layout(city,town) && city_rides_valid(city,town));
    game.city = city;
}

static void same_rides(const Ride *before, size_t count)
{
    CHECK(city_ride_count(city) == count);
    for (size_t i = 0; i < count; ++i) {
        Ride a = before[i], b = *city_ride(city,i);
        CHECK(a.id == b.id && a.kind == b.kind && same_cell(a.at,b.at) && a.facing == b.facing && a.phase == b.phase &&
              a.visitor == b.visitor && a.ticks == b.ticks && city_at(city,a.at) == a.id);
    }
}

// Save, load and write the same bytes again.
static void roundtrip(char version)
{
    Ride rides[RIDE_KINDS];
    size_t count = city_ride_count(city);
    memcpy(rides,city->rides,sizeof rides);
    unsigned riders = day->riders, aboard = day->aboard;
    CityId next = city->next_id;
    CHECK(city_slot_save(city,path));
    size = read_file(saved);
    CHECK(!memcmp(saved,"BBC",3) && saved[3] == version);
    FirstDay summary;
    CHECK(city_slot_summary(&summary,path) && summary.riders == riders);
    resume();
    same_rides(rides,count);
    CHECK(day->riders == riders && day->aboard == aboard && city->next_id == next);
    CHECK(city_slot_save(city,path));
    static uint8_t again[LIMIT];
    CHECK(read_file(again) == size && !memcmp(saved,again,size));
}

static void restart(void) { CHECK(!remove(path)); }

static void lamp_at(int x, int y)
{
    Object lamp = {STREET_LIGHT,x,y};
    CHECK(city_check_story(city,town,lamp,-1,0) == PLACE_OK);
    CHECK(day_build(day,town,lamp) && story_layout_changed(&game,STREET_LIGHT));
}

static void ride_with(CityId id, int who)
{
    CHECK(city_ride_start(city,id,who));
    for (int i = 0; i < 5000 && state(id).phase == RIDE_COMING; ++i) street_ticks(1);
    CHECK(state(id).phase == RIDE_ABOARD && state(id).visitor == who && day_away(day,who));
}

static void take_ride(CityId id) { ride_with(id,KRABS); }

static bool linked(Cell from, CityId to)
{
    CityRoute route = city_route_cell(city,from,gate(to));
    bool ok = route.status == CITY_ROUTE_ENTRANCE;
    city_route_free(&route);
    return ok;
}

// A step within a pocket is not an escape. The same visitor must be able to
// board the other attraction without moving the first one or undoing an edit.
typedef enum { SINGLE, PAIR, TWO_POCKETS, LONG_LANE, DURING_EXIT } Enclosure;

static void enclosure(Enclosure layout, bool fast, bool reload)
{
    if (layout == DURING_EXIT) begin();
    else neighborhood();
    finish_pier();
    bool coaster = layout == LONG_LANE;
    CityId first = coaster ? stand(ROLLERCOASTER,18,3,0) : stand(FERRIS_WHEEL,19,6,0);
    CityId next = coaster ? stand(FERRIS_WHEEL,12,1,1) : stand(ROLLERCOASTER,12,0,0);
    story_neighbors(&game);
    game.fast = fast;
    game.walk_seed = 381;
    take_ride(first);
    CHECK(same_cell(gate(first),(Cell){44,11}) && linked(gate(first),next));
    lamp_at(44,coaster ? 8 : 10);
    if (layout != DURING_EXIT) lamp_at(44,coaster ? 14 : layout == PAIR ? 13 : 12);
    if (layout == TWO_POCKETS) { // A second pocket where the nearest alternative would be.
        lamp_at(44,7);
        lamp_at(43,8);
        lamp_at(43,9);
    }
    if (reload) {
        roundtrip('h');
        restart();
        story_neighbors(&game);
    }
    street_ticks(RIDE_TICKS/(fast ? 20 : 1)-1);
    CHECK(state(first).phase == RIDE_PAYS && !ride_busy(day,KRABS));
    if (layout == DURING_EXIT) {
        street_ticks(5);
        CHECK(game.walkers[KRABS].phase == EXIT_HOUSE && same_cell(game.walkers[KRABS].cell,gate(first)));
        lamp_at(44,13);
    } else street_ticks(DOOR_TICKS);
    Cell landing = game.walkers[KRABS].cell;
    CHECK(resident_available(&game,KRABS) && city_step_cost(city,landing));
    CHECK(!linked(gate(first),next) && linked(landing,next));
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    CHECK(city_ride_claim(city,first,NULL) && !city_ride_claim(city,first,NULL));
    CHECK(day->kitchen.coins == coins+11 && day->kitchen.xp == xp+5);
    int t = 0;
    while (same_cell(game.walkers[KRABS].cell,landing) && t++ < 60*SIM_HZ) street_ticks(1);
    CHECK(t <= 60*SIM_HZ);
    take_ride(next);
    CHECK(state(first).phase == RIDE_OPEN && !city_ride_claim(city,next,NULL));
}

// Facing 3 puts the restaurant's north door in two disconnected streets.
// With the gate open, only the isolated square is a valid entrance.
static void beside_restaurant(bool open_gate, int facing, bool fast, bool reload, bool both)
{
    neighborhood();
    finish_pier();
    CityId wheel = stand(FERRIS_WHEEL,19,6,0);
    CityId coaster = both ? stand(ROLLERCOASTER,12,0,0) : 0;
    game.fast = day->saved_fast = fast;
    day->saved_at = 1000000;
    game.walk_seed = 381;
    story_neighbors(&game);
    CHECK(city_check_story(city,town,(Object){KRUSTY_KRAB,40,13},0,facing) == PLACE_OK);
    CHECK(day_move_facing(day,town,0,(Cell){40,13},facing) && story_layout_changed(&game,KRUSTY_KRAB));
    if (open_gate) {
        lamp_at(40,12);
        lamp_at(41,11);
        lamp_at(44,12);
    }
    take_ride(wheel);
    if (!open_gate) lamp_at(44,10);
    if (reload) {
        roundtrip('h');
        restart();
        story_neighbors(&game);
        game.fast = day->saved_fast;
    }
    CHECK(state(wheel).ticks == RIDE_TICKS-(fast ? 20 : 1));
    street_ticks(RIDE_TICKS/(fast ? 20 : 1)-1+DOOR_TICKS);
    Walker *w = game.walkers+KRABS;
    CHECK(resident_available(&game,KRABS) && !w->teleport && state(wheel).phase == RIDE_PAYS);
    // This point on the open pier is reachable even in a one-ride town.
    CityRoute route = city_route_cell(city,w->cell,(Cell){44,9});
    CHECK(route.status == CITY_ROUTE_ENTRANCE);
    city_route_free(&route);
    CHECK(city_ride_claim(city,wheel,NULL) && !city_ride_claim(city,wheel,NULL));
    if (both) {
        CHECK(linked(gate(wheel),coaster) == open_gate && linked(w->cell,coaster));
        take_ride(coaster);
    }
}

// The first landing is north of the wheel. The edit cuts it off from the
// coaster. The way out to the south is in range of the step only.
static CityId ride_to_exit(bool restaurant, int dy, bool reload, int who, CityId *coaster)
{
    neighborhood();
    finish_pier();
    CityId wheel = stand(FERRIS_WHEEL,19+dy,6,0);
    *coaster = stand(ROLLERCOASTER,(restaurant ? 11 : 12)+dy,3,0);
    game.fast = day->saved_fast = true;
    day->saved_at = 1000000;
    game.walk_seed = 381;
    story_neighbors(&game);
    Cell shop = restaurant ? (Cell){40,14+dy} : (Cell){39,8+dy};
    int facing = restaurant ? 3 : 0;
    CHECK(city_check_story(city,town,(Object){KRUSTY_KRAB,shop.x,shop.y},0,facing) == PLACE_OK);
    CHECK(day_move_facing(day,town,0,shop,facing) && story_layout_changed(&game,KRUSTY_KRAB));
    if (restaurant) {
        lamp_at(40,13+dy);
        lamp_at(41,12+dy);
        lamp_at(44,13+dy);
        lamp_at(44,5+dy);
    } else lamp_at(44,10+dy);
    ride_with(wheel,who);
    lamp_at(44,(restaurant ? 10 : 13)+dy);
    if (reload) {
        roundtrip('h');
        restart();
        story_neighbors(&game);
    }
    street_ticks(RIDE_TICKS/20-1);
    CHECK(state(wheel).phase == RIDE_PAYS && !ride_busy(day,who));
    return wheel;
}

static void edit_at_exit(bool restaurant, int when, bool reload)
{
    int dy = reload ? (restaurant ? -10 : -11) : 0;
    CityId coaster, wheel = ride_to_exit(restaurant,dy,reload,KRABS,&coaster);
    Cell step = gate(wheel);
    street_ticks(when);
    Walker *w = game.walkers+KRABS;
    CHECK(resident_available(&game,KRABS) == (when == DOOR_TICKS));
    if (when) CHECK(w->cell.y == 9+dy && linked(w->cell,coaster));
    if (restaurant) {
        CHECK(city_check_story(city,town,(Object){KRUSTY_KRAB,39,7+dy},0,2) == PLACE_OK);
        CHECK(day_move_facing(day,town,0,(Cell){39,7+dy},2) && story_layout_changed(&game,KRUSTY_KRAB));
    } else lamp_at(44,6+dy);
    CHECK(!linked((Cell){44,9+dy},coaster) && linked(w->cell,coaster));
    CHECK(abs(w->cell.x-step.x) <= 3 && abs(w->cell.y-step.y) <= 3);
    CHECK(w->cell.y >= 13+dy && w->cell.y <= 14+dy);
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    CHECK(city_ride_claim(city,wheel,NULL) && !city_ride_claim(city,wheel,NULL));
    if (!restaurant && !when) {
        // Opening and closing the same gap during the original fade must
        // keep both sides of the step in range, even after collection.
        street_ticks(7);
        int lamp = town_at(town,footprints,(Cell){44,6+dy});
        CHECK(day_remove_light(day,town,lamp) && story_layout_changed(&game,-1));
        CHECK(w->cell.y == 9+dy && linked(w->cell,coaster));
        street_ticks(7);
        lamp_at(44,6+dy);
        CHECK(w->cell.y >= 13+dy && linked(w->cell,coaster));
        when = 14;
    }
    if (restaurant && reload) {
        CHECK(city_ride_move(city,town,wheel,deck(40,2),1) && story_layout_changed(&game,-1));
        CHECK(abs(w->cell.x-step.x) <= 3 && abs(w->cell.y-step.y) <= 3);
    }
    street_ticks(DOOR_TICKS-when);
    CHECK(resident_available(&game,KRABS) && !w->ride && !w->teleport);
    if (!restaurant && when == DOOR_TICKS) {
        // One tick later an ordinary edit must leave the pedestrian alone.
        Cell landed = w->cell;
        street_ticks(1);
        int lamp = town_at(town,footprints,(Cell){44,6+dy});
        CHECK(day_remove_light(day,town,lamp) && story_layout_changed(&game,-1));
        CHECK(same_cell(landed,w->cell));
        lamp_at(44,6+dy);
    }
    take_ride(coaster);
    CHECK(day->kitchen.coins == coins+11 && day->kitchen.xp == xp+5);
}

// Rent came due on the way or aboard. Hold the visit in the queue until
// the walk home starts, even with the ride pay collected.
static void rent_at_exit(bool repeat)
{
    CityId coaster, wheel = ride_to_exit(false,0,repeat,SPONGEBOB,&coaster);
    Walker *w = game.walkers+SPONGEBOB;
    CHECK(day->visits[SPONGEBOB] == -1 && !day_rent_left(day,SPONGEBOB));
    if (repeat) {
        street_ticks(1);
        lamp_at(36,20);
        game.tool = PLACE; // Hold the home walk while pinning a second light.
        street_ticks(DOOR_TICKS-2);
        game.tool = BROWSE;
    } else street_ticks(DOOR_TICKS);
    CHECK(w->phase == STROLL && w->cell.y == 9 && linked(w->cell,coaster));
    CHECK(city_ride_claim(city,wheel,NULL) && !city_ride_claim(city,wheel,NULL));
    lamp_at(44,6);
    CHECK(!linked((Cell){44,9},coaster) && linked(w->cell,coaster));
    CHECK(day->visits[SPONGEBOB] == -1 && !ride_guest(day,SPONGEBOB));
    if (repeat) {
        // Reopening the north lane at tick 15 must leave the commute alone.
        Cell landing = w->cell;
        street_ticks(1);
        CHECK(w->phase == RETURN_HOME && !w->landing_ticks);
        int lamp = town_at(town,footprints,(Cell){44,6});
        CHECK(day_remove_light(day,town,lamp) && story_layout_changed(&game,-1));
        CHECK(same_cell(w->cell,landing));
    }
    int door = 0;
    for (int i = 0; i < 5000 && day->visits[SPONGEBOB] < 0; ++i) {
        street_ticks(1);
        CHECK(!w->teleport);
        if (w->phase == ENTER_HOUSE) ++door;
    }
    CHECK(door == DOOR_TICKS && day->visits[SPONGEBOB] == VISIT_TICKS);
    CHECK(day_take_rent(day,SPONGEBOB) && !day_take_rent(day,SPONGEBOB));
    street_ticks(VISIT_TICKS);
    CHECK(!day->visits[SPONGEBOB] && w->phase == EXIT_HOUSE && !w->ride);
    street_ticks(DOOR_TICKS);
    CHECK(resident_available(&game,SPONGEBOB) && ride_guest(day,SPONGEBOB));
    CHECK(abs(w->cell.x-day->lots[PINEAPPLE_LOT].x) <= 3 && abs(w->cell.y-day->lots[PINEAPPLE_LOT].y) <= 3);
}

// One more row north seals the coaster against the rim of the pier.
// Stay on the main street and count only blocked approach ticks.
static void sealed_rim(void)
{
    CityId coaster, wheel = ride_to_exit(true,-11,false,KRABS,&coaster);
    street_ticks(5);
    CHECK(day_move_facing(day,town,0,(Cell){39,-4},2) && story_layout_changed(&game,KRUSTY_KRAB));
    street_ticks(DOOR_TICKS-5);
    Walker *w = game.walkers+KRABS;
    CHECK(w->cell.y >= 2 && w->cell.y <= 3 && !linked(w->cell,coaster));
    CHECK(same_cell(gate(coaster),(Cell){44,-7}) && city_ride_start(city,coaster,KRABS));
    street_ticks(TRIP_LIMIT-1);
    CHECK(state(coaster).phase == RIDE_COMING && w->outing_wait == 899);
    street_ticks(1);
    CHECK(state(coaster).phase == RIDE_OPEN && !w->outing_wait && !w->outing_delay && !w->ride);
    CHECK(!city_ride_claim(city,coaster,NULL) && ride_guest(day,KRABS));
    CHECK(city_ride_claim(city,wheel,NULL) && !city_ride_claim(city,wheel,NULL));
}

static void sealed_exit(void)
{
    rent_at_exit(false);
    rent_at_exit(true);
    sealed_rim();
    for (int reload = 0; reload < 2; ++reload) {
        for (int when = 0; when <= DOOR_TICKS; ++when) {
            edit_at_exit(true,when,reload);
            edit_at_exit(false,when,reload);
        }
        enclosure(SINGLE,true,reload);
        enclosure(TWO_POCKETS,true,reload);
        enclosure(DURING_EXIT,true,reload);
        for (int fast = 0; fast < 2; ++fast) {
            enclosure(PAIR,fast,reload);
            enclosure(LONG_LANE,fast,reload);
            for (int facing = 3; facing >= 1; facing -= 2) {
                beside_restaurant(true,facing,fast,reload,true);
                beside_restaurant(false,facing,fast,reload,true);
            }
            beside_restaurant(true,3,fast,reload,false);
            beside_restaurant(false,3,fast,reload,false);
        }
    }

    // Close every square around the step with the coaster and lamps.
    // When no alternative exists, the protected doorstep is still usable.
    begin();
    finish_pier();
    CityId id = stand(ROLLERCOASTER,18,3,0);
    story_neighbors(&game);
    take_ride(id);
    for (int y = 8; y <= 14; ++y) {
        if (y != 11) lamp_at(44,y);
        if (y == 8 || y == 14)
            for (int x = 41; x <= 43; ++x) lamp_at(x,y);
    }
    CHECK(city_rides_step(city,RIDE_TICKS,false));
    leave(id,KRABS);
    CHECK(city_ride_claim(city,id,NULL) && !city_ride_claim(city,id,NULL));
}

static size_t records(void) { return size-4-RECORD*city_ride_count(city); }

// Every phase of both rides at once, on a small town and on a full one.
static void phases(void)
{
    for (int full = 0; full < 2; ++full) {
        if (full) {
            neighborhood();
            household();
        } else begin();
        finish_pier();
        roundtrip('g');
        CityId wheel = stand(FERRIS_WHEEL,16,5,1);
        roundtrip('h');
        CHECK(get32(saved+records()-4) == 1 && get64(saved+records()) == wheel);
        CityId coaster = stand(ROLLERCOASTER,30,2,0);
        for (int a = RIDE_OPEN; a <= RIDE_PAYS; ++a)
            for (int b = RIDE_OPEN; b <= RIDE_PAYS; ++b) {
                CityId ids[] = {wheel,coaster};
                int phase[] = {a,b}, who[] = {SPONGEBOB,KRABS};
                for (int i = 0; i < 2; ++i) {
                    if (phase[i] >= RIDE_COMING) CHECK(city_ride_start(city,ids[i],who[i]));
                    if (phase[i] >= RIDE_ABOARD) CHECK(city_ride_enter(city,ids[i]));
                    if (phase[i] == RIDE_PAYS) CHECK(city_rides_step(city,RIDE_TICKS,false));
                }
                // The step above also finished the first ride if both are done.
                if (a == RIDE_ABOARD && b == RIDE_PAYS)
                    CHECK(city_ride_claim(city,wheel,NULL) && city_ride_start(city,wheel,SPONGEBOB) &&
                          city_ride_enter(city,wheel));
                city_rides_step(city,1234,false);
                CHECK(state(wheel).phase == (RidePhase)a && state(coaster).phase == (RidePhase)b);
                roundtrip('h');
                const uint8_t *r = saved+records();
                CHECK(get32(r-4) == 2 && get64(r) == wheel && get64(r+RECORD) == coaster);
                CHECK(get32(r+KIND) == 0 && get32(r+X) == 41 && get32(r+Y) == 7 && get32(r+FACING) == 1);
                CHECK(get32(r+PHASE) == (uint32_t)a && get32(r+VISITOR) == (uint32_t)(a ? SPONGEBOB : 0));
                CHECK(get32(r+TICKS) == (a == RIDE_ABOARD ? RIDE_TICKS-1234u : 0));
                CHECK(get32(r+RECORD+KIND) == 1 && get32(r+RECORD+PHASE) == (uint32_t)b);
                // The rest of the trip works on the loaded town, and pays once.
                int coins = day->kitchen.coins;
                for (int i = 0; i < 2; ++i) {
                    if (phase[i] == RIDE_COMING) CHECK(city_ride_enter(city,ids[i]));
                }
                city_rides_step(city,RIDE_TICKS,false);
                for (int i = 0; i < 2; ++i) CHECK(city_ride_claim(city,ids[i],NULL) == (phase[i] != RIDE_OPEN));
                CHECK(day->kitchen.coins == coins+11*(!!a+!!b) && !day->riders);
                CHECK(!city_ride_claim(city,wheel,NULL) && !city_ride_claim(city,coaster,NULL));
            }
        // The Story image knows nothing about it.
        static uint8_t with[DAY_SAVE_BYTES], without[DAY_SAVE_BYTES];
        size_t n = day_encode(day,without);
        CHECK(n && city_ride_start(city,wheel,SPONGEBOB) && city_ride_enter(city,wheel));
        CHECK(day_encode(day,with) == n && !memcmp(with,without,n));
        CHECK(city_ride_move(city,town,coaster,deck(31,1),0));
        roundtrip('h');

        // Without the tail it is a BBCg town that never had a ride.
        size_t tail = records()-4;
        memcpy(bad,saved,tail);
        bad[3] = 'g';
        put32(bad+NEXT,(uint32_t)wheel);
        sign(bad,tail+4);
        write_file(bad,tail+4);
        resume();
        CHECK(!city_ride_count(city) && !day->riders && city_slot_save(city,path));
        CHECK(read_file(saved) == tail+4 && !memcmp(saved,bad,tail+4));
        restart();
    }
}

static City *load_bad(const uint8_t *data, size_t n, FirstDay *copy)
{
    City *other = NULL;
    write_file(data,n);
    if (!city_slot_load(&other,path,1)) return NULL;
    CHECK(city_attach(other,copy));
    return other;
}

static void reject(size_t n)
{
    static uint8_t disk[LIMIT];
    City *before = city;
    FirstDay summary = {.name="keep"};
    sign(bad,n);
    write_file(bad,n);
    CHECK(!city_slot_summary(&summary,path) && !strcmp(summary.name,"keep"));
    CHECK(!city_slot_load(&city,path,1) && city == before && city_story(city) == day);
    CHECK(!city_slot_save(city,path) && read_file(disk) == n && !memcmp(bad,disk,n));
}

static void fault(size_t offset, uint32_t value)
{
    memcpy(bad,saved,size);
    if (get32(bad+offset) == value) return;
    put32(bad+offset,value);
    reject(size);
}

static void hostile(void)
{
    neighborhood();
    household();
    finish_pier();
    CityId wheel = stand(FERRIS_WHEEL,20,3,0), coaster = stand(ROLLERCOASTER,30,2,0);
    CHECK(city_ride_start(city,wheel,SPONGEBOB) && city_ride_enter(city,wheel) && city_ride_start(city,coaster,PEARL));
    CHECK(day_work_start(day,KRABS) && day_critic_start(day) && day_tuxedo_start(day));
    roundtrip('h');
    CHECK(day->critic.phase == CRITIC_GOING && day->tuxedo.phase == WORK_GOING);
    const size_t w = records(), c = w+RECORD;

    for (int version = 0; version < 256; ++version) {
        if (version == 'h') continue;
        memcpy(bad,saved,size);
        bad[3] = (uint8_t)version;
        reject(size);
    }
    const uint32_t counts[] = {0,1,3,UINT32_MAX};
    for (int i = 0; i < 4; ++i) fault(w-4,counts[i]);
    // One record less, but then the IDs end too early. Three don't exist.
    memcpy(bad,saved,size);
    put32(bad+w-4,1);
    memcpy(bad+c,saved+size-4,4);
    reject(size-RECORD);
    memcpy(bad,saved,c);
    memcpy(bad+c,saved+w,RECORD);
    memcpy(bad+c+RECORD,saved+c,RECORD+4);
    put32(bad+w-4,3);
    reject(size+RECORD);

    const uint32_t ids[] = {0,1,CITY_DYNAMIC-1,(uint32_t)city->homes[0].id,(uint32_t)city->homes[0].fish,
                            (uint32_t)coaster,(uint32_t)coaster+1,(uint32_t)coaster+2,UINT32_MAX};
    for (size_t i = 0; i < sizeof ids/sizeof *ids; ++i) fault(w+ID,ids[i]);
    for (size_t i = 0; i < sizeof ids/sizeof *ids; ++i) fault(c+ID,ids[i]);
    fault(c+ID,(uint32_t)wheel);
    fault(w+ID+4,1);
    const uint32_t other[] = {2,3,UINT32_MAX,INT32_MAX,(uint32_t)INT32_MIN};
    for (size_t i = 0; i < 5; ++i) {
        fault(w+KIND,other[i]);
        fault(w+FACING,other[i]);
        fault(c+FACING,other[i]);
        fault(w+PHASE,other[i] == 2 ? 4 : other[i] == 3 ? 5 : other[i]);
    }
    fault(w+KIND,1); // Two coasters, or two wheels.
    fault(c+KIND,0);
    fault(c+FACING,1);
    // Ashore, in the water, on the other ride, or with a gate over the water.
    const uint32_t xs[] = {34,35,43,44,45,54,0,UINT32_MAX,INT32_MAX,(uint32_t)INT32_MIN};
    for (size_t i = 0; i < sizeof xs/sizeof *xs; ++i) fault(w+X,xs[i]);
    fault(c+X,40);
    const uint32_t ys[] = {(uint32_t)-10,(uint32_t)-11,44,45,60,21,INT32_MAX,(uint32_t)INT32_MIN};
    for (size_t i = 0; i < sizeof ys/sizeof *ys; ++i) fault(w+Y,ys[i]);
    // A phase without its visitor or its time, and the other way round.
    fault(w+PHASE,RIDE_OPEN);
    fault(w+PHASE,RIDE_COMING);
    fault(w+PHASE,RIDE_PAYS);
    fault(c+PHASE,RIDE_OPEN);
    fault(c+PHASE,RIDE_ABOARD);
    const uint32_t ticks[] = {0,RIDE_TICKS+1,UINT32_MAX,INT32_MAX,(uint32_t)INT32_MIN};
    for (size_t i = 0; i < 5; ++i) fault(w+TICKS,ticks[i]);
    fault(c+TICKS,1);
    const uint32_t people[] = {KRABS,GENE,SQUIDWARD,PEARL,LARRY,NEPTUNE,MAN_RAY,BOT_RED,BOT_BLUE,OFFICER_TALL,OFFICER_SHORT,
                               RESIDENT_COUNT,31,32,33,UINT32_MAX,(uint32_t)INT32_MIN};
    for (size_t i = 0; i < sizeof people/sizeof *people; ++i) fault(w+VISITOR,people[i]);
    const uint32_t too[] = {KRABS,GENE,SQUIDWARD,SPONGEBOB,BOT_GREEN,OFFICER_SHORT,RESIDENT_COUNT,UINT32_MAX};
    for (size_t i = 0; i < sizeof too/sizeof *too; ++i) fault(c+VISITOR,too[i]);
    // The next ID, up and down.
    fault(NEXT,(uint32_t)coaster);
    fault(NEXT,(uint32_t)coaster+2);

    // Cut off anywhere, or with something attached.
    for (size_t n = HEADER; n < size; n += n < w-200 ? 97 : 1) {
        memcpy(bad,saved,n);
        reject(n);
    }
    memcpy(bad,saved,size);
    memset(bad+size,0,4);
    reject(size+4);

    // Any piece of debris back on section 3, which only holds the wheel.
    size_t parcel = HEADER+get32(saved+4);
    while (get32(saved+parcel) != 4 || get32(saved+parcel+4) != 1 ||
           get32(saved+parcel-PARCEL) != 4 || get32(saved+parcel-PARCEL+4) != 0) ++parcel;
    int back = 0;
    for (int i = 0; i < CITY_CELLS; ++i) {
        memcpy(bad,saved,size);
        if (!bad[parcel+8+i]) continue;
        bad[parcel+8+i] = 0;
        reject(size);
        ++back;
    }
    CHECK(back > 10);

    // Any other byte: what still loads must be a whole town that can be saved.
    int loaded = 0;
    for (size_t i = 0; i < size; i += i < w-4 ? 61 : 1)
        for (int k = 0; k < 3; ++k) {
            memcpy(bad,saved,size);
            bad[i] ^= (uint8_t)(k == 0 ? 1 : k == 1 ? 0x82 : 0xff);
            sign(bad,size);
            static FirstDay copy;
            Town map;
            City *found = load_bad(bad,size,&copy);
            if (!found) continue;
            CHECK(day_town(&copy,&map) && city_validate_layout(found,&map) && city_rides_valid(found,&map));
            CHECK(work_valid(&copy) && city_ride_count(found) == 2 && city_slot_save(found,path));
            city_free(found);
            ++loaded;
        }
    CHECK(loaded);
    write_file(saved,size);
    CHECK(city_slot_save(city,path));

    // Another window with an older town, and one that has lost its rides.
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,1) && city_attach(stale,&old));
    CHECK(city_ride_move(stale,town,wheel,deck(1,1),0) == false); // Somebody is aboard there, too.
    CHECK(city_rides_step(city,RIDE_TICKS,false) && city_ride_claim(city,wheel,NULL));
    roundtrip('h');
    CHECK(!city_slot_save(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    Ride gone = city->rides[1];
    city_ride_abandon(city,coaster);
    city_occupy(city,(Object){.x=gone.at.x,.y=gone.at.y},ride_size(gone.kind,gone.facing),0);
    city->ride_count = 1;
    city->next_id = coaster;
    CHECK(!city_slot_save(city,path) && city_slot_conflict(city));
    restart();
}

// Houses, shops and prizes number themselves from the same row as the rides.
static void numbers(void)
{
    // An old town whose IDs ran ahead long ago.
    begin();
    finish_pier();
    roundtrip('g');
    memcpy(bad,saved,size);
    put32(bad+NEXT,5000);
    sign(bad,size);
    write_file(bad,size);
    resume();
    CHECK(stand(FERRIS_WHEEL,20,3,0) == 5000);
    roundtrip('h');
    CHECK(stand(ROLLERCOASTER,30,2,0) == 5001);
    roundtrip('h');
    CHECK(get64(saved+records()) == 5000);
    restart();

    // A ride before the first house, one between two and a shop at the end.
    neighborhood();
    finish_pier();
    CityId wheel = stand(FERRIS_WHEEL,20,3,0);
    roundtrip('h');
    CityId home = household();
    CHECK(home > wheel);
    roundtrip('h');
    CityId coaster = stand(ROLLERCOASTER,30,2,0);
    CHECK(coaster > home+1);
    roundtrip('h');
    for (int i = 0; i < 14; ++i) household();
    roundtrip('h');
    city_street_step(city,HOUSE_DOOR,false);
    for (int i = 0; i < FESTIVAL_DINERS; ++i) {
        CivilianWish *w = &city->homes[i].wish;
        w->served = FESTIVAL_SERVED;
        w->offer = FESTIVAL_SERVED+1;
        w->previous = w->food;
    }
    CityId shake = city_branch_buy(city,town,SHAKE_BAR,2,deck(1,2),0);
    CHECK(shake);
    roundtrip('h');
    CityId prize = city_pennant_award(city);
    CHECK(prize && city_pennant_place(city,town,prize,deck(10,2),0));
    roundtrip('h');
    CHECK(city_ride_start(city,coaster,GENE) && city_ride_enter(city,coaster));
    roundtrip('h');
    CHECK(city_at(city,deck(30,2)) == coaster && city_at(city,deck(1,2)) == shake && city_at(city,deck(10,2)) == prize);
    CHECK(!city_house_move(city,town,home,deck(30,2),0) && city_house_move(city,town,home,deck(5,2),0));
    roundtrip('h');
    restart();
}

int main(void)
{
    remove(path); // A failed run may have left it behind.
    table();
    placement();
    purchase();
    guards();
    moving();
    busy();
    pay();
    walks();
    detours();
    movie_after_wait();
    sealed_exit();
    standing();
    phases();
    hostile();
    numbers();
    city_free(city);
    remove("rides-test.town1.lck");
    return 0;
}
