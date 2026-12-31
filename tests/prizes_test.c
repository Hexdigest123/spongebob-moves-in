/* HEX-285, HEX-324: decorations won in events, from the win to the saved town. */
#include "core/boardwalk.h"
#include "core/city_clear.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/level.h"
#include "core/prizes.h"
#include "core/streets.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// This table takes the place of prize_kinds.c. Keep the original three fixture
// codes. Stand-ins for future prizes have DIDs unrelated to their layout order.
const int prize_kinds[MAX_KINDS] = {
    [BENCH]=BENCH, [MAILBOX]=MAILBOX, [HOSPITAL]=HOSPITAL,
    [CORAL]=20112, [CLAM]=20101, [LIGHTHOUSE]=20410, [ANCHOR_HOME]=20622, [SNOW_GLOBE]=130,
    [BLUE_ROCK]=9999, [PINK_CORAL]=9999 // Deliberate collision.
};

static const char path[] = "prizes-test.town1";
static FirstDay day;
static Town town;
static City *city;

static void begin(int sectors)
{
    day_init(&day);
    if (sectors) day.sectors = sectors;
    day.kitchen.coins = 100000;
    CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){PINEAPPLE,11,22}));
}

static void open_city(int sectors)
{
    begin(sectors);
    city = city_import(&day,11);
    CHECK(city && city_attach(city,&day) && day_town(&day,&town));
}

static void close_city(void)
{
    city_free(city);
    city = NULL;
}

static void buy(int x, int y)
{
    CityQuote quote;
    CHECK(city_quote(city,(Cell){x,y},&quote) && city_purchase(city,quote));
}

static void clear_site(int x, int y, int w, int h)
{
    for (int i = 0; i < w*h; ++i) {
        Cell c = {x+i%w,y+i/w};
        if (!city_obstacle(city,c)) continue;
        CHECK(city_clear(city,c,0));
        day.outer_cleared = true;
    }
}

static int win(int kind)
{
    int slot = prize_count(&day,-1);
    CHECK(prize_win(&day,kind) && prize_count(&day,-1) == slot+1);
    return slot;
}

static bool place(int slot, int x, int y, int facing)
{
    return prize_place(&day,&town,slot,(Object){day.prizes[slot].kind,x,y},facing);
}

// What the game does before it asks for a new layout.
static PlaceResult at(int slot, int x, int y, int facing)
{
    return city_check_story(city,&town,(Object){day.prizes[slot].kind,x,y},prize_index(&day,&town,slot),facing);
}

/* ---- the list ---------------------------------------------------------------- */

static void winning(void)
{
    day_init(&day);
    CHECK(!prize_count(&day,-1) && !prizes_stored(&day,-1) && !prizes_placed(&day) && prizes_valid(&day));
    // Whatever isn't in the table can't be won, and neither can nothing.
    const int others[] = {PINEAPPLE,JUKEBOX,LANTERN,GARDEN,FESTIVAL_PENNANTS,KIND_COUNT,MAX_KINDS-1,MAX_KINDS,-1,
                          INT_MIN,INT_MAX};
    for (size_t i = 0; i < sizeof others/sizeof *others; ++i) CHECK(!prize_win(&day,others[i]));

    // A win needs no Pineapple. Placing one does, like any other decoration.
    FirstDay before = day;
    CHECK(win(MAILBOX) == 0 && win(BENCH) == 1 && win(MAILBOX) == 2 && day_valid(&day));
    CHECK(prize_count(&day,MAILBOX) == 2 && prize_count(&day,BENCH) == 1 && !prize_count(&day,HOSPITAL));
    CHECK(prizes_stored(&day,-1) == 3 && prizes_stored(&day,MAILBOX) == 2 && !prizes_placed(&day));
    memset(day.prizes,0,sizeof day.prizes);
    CHECK(!memcmp(&before,&day,sizeof day)); // Nothing but the list has changed.
    CHECK(day_town(&day,&town));
    win(BENCH);
    CHECK(!place(0,16,16,0) && !day.prizes[0].placed);

    begin(0);
    Town empty = town;
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(win(i%3 ? BENCH : MAILBOX) == i && day_valid(&day));
    before = day;
    CHECK(!prize_win(&day,BENCH) && !prize_win(&day,HOSPITAL) && !memcmp(&before,&day,sizeof day));
    CHECK(prize_count(&day,-1) == PRIZE_LIMIT && prize_count(&day,MAILBOX) == (PRIZE_LIMIT+2)/3);
    CHECK(day_town(&day,&town) && !memcmp(&empty,&town,sizeof town)); // Storage takes no room in town.
}

static void broken_lists(void)
{
    begin(0);
    win(BENCH);
    win(HOSPITAL);
    CHECK(place(0,16,16,1) && day_valid(&day));
    const Prize wrong[] = {
        {PINEAPPLE,0,0,0,0}, {JUKEBOX,0,0,0,0}, {-1,0,0,0,0}, {MAX_KINDS,0,0,0,0}, {INT_MAX,0,0,0,0},
        {HOSPITAL,1,0,0,0}, {HOSPITAL,0,-1,0,0}, {HOSPITAL,0,0,4,0}, {HOSPITAL,0,0,-1,0},
        {HOSPITAL,0,0,0,2}, {HOSPITAL,20,21,0,-1}, {BENCH,0,0,2,0}, {BENCH,0,0,3,0}
    };
    for (size_t i = 0; i < sizeof wrong/sizeof *wrong; ++i) {
        FirstDay bad = day;
        bad.prizes[1] = wrong[i];
        // Slot 1 is the last one, so an empty kind just ends the list there.
        bool ends = !wrong[i].kind;
        CHECK(prizes_valid(&bad) == ends && day_valid(&bad) == ends);
    }
    // Nothing may follow the end, not even a facing.
    for (int i = 0; i < 5; ++i) {
        FirstDay bad = day;
        bad.prizes[2] = (Prize){i == 0 ? -1 : 0,i == 1,i == 2,i == 3,i == 4};
        CHECK(!prizes_valid(&bad) && !day_valid(&bad));
        bad = day;
        bad.prizes[1] = (Prize){0};
        bad.prizes[PRIZE_LIMIT-1] = (Prize){BENCH,i,0,0,0};
        CHECK(!prizes_valid(&bad) && !day_valid(&bad));
    }
}

static void cards(void)
{
    int slots[PRIZE_LIMIT];
    begin(0);
    CHECK(!prize_cards(&day,slots));
    const int won[] = {MAILBOX,BENCH,MAILBOX,HOSPITAL,BENCH,MAILBOX};
    for (int i = 0; i < 6; ++i) win(won[i]);
    CHECK(prize_cards(&day,slots) == 3 && slots[0] == 0 && slots[1] == 1 && slots[2] == 3);
    // Placing copies never changes the order of the cards that are left.
    CHECK(place(0,16,16,0) && prize_cards(&day,slots) == 3 && slots[0] == 2 && slots[1] == 1 && slots[2] == 3);
    CHECK(place(2,17,16,0) && place(5,16,17,0) && prize_cards(&day,slots) == 2 && slots[0] == 1 && slots[1] == 3);
    CHECK(prize_store(&day,&town,2) && prize_cards(&day,slots) == 3 && slots[0] == 2 && slots[1] == 1);
    CHECK(prizes_stored(&day,MAILBOX) == 1 && prizes_placed(&day) == 2);
    CHECK(place(3,24,21,0));
    for (int i = 0; i < 6; ++i)
        if (!day.prizes[i].placed) CHECK(place(i,20+i,25,0));
    CHECK(!prize_cards(&day,slots) && !prizes_stored(&day,-1) && day_valid(&day));
}

/* ---- in town ------------------------------------------------------------------- */

// Everything a move or a trip to storage has to leave alone.
static void same_town(const FirstDay *before, const Town *was, int slot)
{
    FirstDay now = day;
    now.prizes[slot] = before->prizes[slot];
    CHECK(!memcmp(&now,before,sizeof now) && !memcmp(town.paths,was->paths,sizeof town.paths));
    int old = prize_index(before,was,slot), current = prize_index(&day,&town,slot);
    for (int i = 0, j = 0;; ++i, ++j) {
        i += i == old;
        j += j == current;
        CHECK((i < was->count) == (j < town.count));
        if (i >= was->count) break;
        CHECK(!memcmp(&was->objects[i],&town.objects[j],sizeof(Object)));
        CHECK(was->flipped[i] == town.flipped[j] && was->light_mode[i] == town.light_mode[j]);
    }
}

static void living_there(void)
{
    begin(0xffff);
    day.harvests = 63;
    day.kitchen.xp = passport_xp(PASSPORT_LAST);
    // A tree comes before the prizes and a lamp after them.
    day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,24,13}) && day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}) && day_clear(&day,(Cell){26,9},0));
    CHECK(day_build(&day,&town,(Object){ROCK_HOME,15,1}) && day_build(&day,&town,(Object){MOAI,10,1}));
    CHECK(day_build(&day,&town,(Object){NET_STORE,12,5}) && day_build(&day,&town,(Object){MARKET,15,5}));
    CHECK(day_build(&day,&town,(Object){SIGN,0,0}) && day_build(&day,&town,(Object){APPLE_TREE,1,1}));
    for (int i = 0; i < 2; ++i) {
        CHECK(day_build_facing(&day,&town,(Object){LANTERN,2+i,2},i));
        CHECK(day_set_light(&day,&town,town.count-1,2+7*i));
    }
    const int kinds[] = {BENCH,HOSPITAL,MAILBOX};
    for (int i = 0; i < 3; ++i) win(kinds[i]);
    int coins = day.kitchen.coins, xp = day.kitchen.xp, jelly = day.jelly;

    FirstDay before = day;
    Town was = town;
    for (int i = 0; i < 3; ++i) {
        before = day;
        was = town;
        CHECK(prize_index(&day,&town,i) == -1 && place(i,3*i,30,0));
        CHECK(!place(i,3*i,33,0)); // One copy, one place.
        same_town(&before,&was,i);
        CHECK(prize_index(&day,&town,i) == town.count-3 && prize_slot(&day,&town,town.count-3) == i);
        CHECK(town_at(&town,footprints,(Cell){3*i,30}) == town.count-3 && day_valid(&day));
    }
    // The tree, the three prizes, the two lamps.
    for (int i = 0; i < town.count; ++i) {
        int slot = i-(town.count-5);
        CHECK(prize_slot(&day,&town,i) == (slot >= 0 && slot < 3 ? slot : -1));
    }
    CHECK(prize_slot(&day,&town,-1) == -1 && prize_slot(&day,&town,town.count) == -1);
    CHECK(prize_slot(&day,&town,INT_MIN) == -1 && prize_slot(&day,&town,INT_MAX) == -1);
    CHECK(prize_index(&day,&town,-1) == -1 && prize_index(&day,&town,3) == -1 && prize_index(&day,&town,PRIZE_LIMIT) == -1);
    CHECK(town.objects[town.count-6].kind == APPLE_TREE && town.objects[town.count-2].kind == LANTERN);

    // Move and turn the one in the middle. The hospital swaps its sides on a quarter turn.
    const struct { Cell to; int facing; bool ok; } steps[] = {
        {{10,28},0,true}, {{10,28},1,true}, {{10,28},2,true}, {{10,28},3,true}, {{11,28},3,true}, {{10,28},4,false},
        {{10,28},-1,false}, {{0,30},0,false}, {{-1,30},0,false}, {{34,34},0,false}, {{33,34},1,true}, {{3,30},0,true}
    };
    for (size_t i = 0; i < sizeof steps/sizeof *steps; ++i) {
        before = day;
        was = town;
        int index = prize_index(&day,&town,1);
        CHECK(day_move_facing(&day,&town,index,steps[i].to,steps[i].facing) == steps[i].ok);
        CHECK(prize_index(&day,&town,1) == index && day_valid(&day));
        if (steps[i].ok) {
            Footprint f = town_footprint(&town,footprints,index);
            CHECK(town.flipped[index] == steps[i].facing && f.w == (steps[i].facing & 1 ? 3 : 2));
            CHECK(town_at(&town,footprints,(Cell){steps[i].to.x+f.w-1,steps[i].to.y+f.h-1}) == index);
            same_town(&before,&was,1);
        } else CHECK(!memcmp(&before,&day,sizeof day) && !memcmp(&was,&town,sizeof town));
    }
    CHECK(!day_move_facing(&day,&town,prize_index(&day,&town,0),(Cell){0,30},2)); // A bench only flips.
    CHECK(day_move_facing(&day,&town,prize_index(&day,&town,0),(Cell){0,30},1));

    // Into storage and out again, facing as before.
    CHECK(day_move_facing(&day,&town,prize_index(&day,&town,1),(Cell){3,30},3));
    before = day;
    was = town;
    CHECK(prize_store(&day,&town,1) && !prize_store(&day,&town,1) && day_valid(&day));
    same_town(&before,&was,1);
    CHECK(town.count == was.count-1 && town_at(&town,footprints,(Cell){3,30}) == -1);
    CHECK(day.prizes[1].kind == HOSPITAL && day.prizes[1].facing == 3 && !day.prizes[1].x && !day.prizes[1].placed);
    CHECK(prize_slot(&day,&town,town.count-3) == 2 && prize_slot(&day,&town,town.count-4) == 0);
    CHECK(place(1,3,30,day.prizes[1].facing) && !memcmp(&before,&day,sizeof day) && !memcmp(&was,&town,sizeof town));

    // The lamps still follow their own slots, and no other tool can take a prize.
    int lamp = town.count-1, bench = prize_index(&day,&town,0);
    CHECK(day_set_light(&day,&town,lamp,4) && !day_set_light(&day,&town,bench,4) && !day_remove_light(&day,&town,bench));
    CHECK(!day_store_decor(&day,&town,PRIZE_OFFER) && !day_can_store(&day,PRIZE_OFFER) && !day_stored(&day,PRIZE_OFFER));
    CHECK(day_store_decor(&day,&town,SIGN_LOT) && prize_index(&day,&town,0) == bench-1);
    CHECK(town.light_mode[town.count-1] == 4 && day.light_modes[1] == 4 && day_valid(&day));
    CHECK(day.kitchen.coins == coins && day.kitchen.xp == xp && day.jelly == jelly && prize_count(&day,-1) == 3);
}

// A cell with something to clear, away from everything else.
static Cell overgrown(void)
{
    for (int y = 20; y < 27; ++y)
        for (int x = 20; x < 27; ++x)
            if (day_cake_parts(&day,&town,(Cell){x,y}) & 1) return (Cell){x,y};
    CHECK(false);
    return (Cell){0};
}

// A prize is in the way like a building, and gives way to nothing.
static void in_the_way(void)
{
    begin(0xffff);
    CHECK(day_clear(&day,(Cell){26,9},0));
    int bench = win(BENCH), hospital = win(HOSPITAL), spare = win(BENCH);
    Cell c = overgrown();
    CHECK(place(bench,c.x,c.y,0));

    CHECK(!place(spare,c.x,c.y,0) && day_check(&day,&town,(Object){SIGN,c.x,c.y},-1) == PLACE_OCCUPIED);
    CHECK(day_check(&day,&town,(Object){HOSPITAL,c.x-1,c.y-2},-1) == PLACE_OCCUPIED);
    CHECK(!day_build(&day,&town,(Object){SIGN,c.x,c.y}) && !day_move(&day,&town,1,(Cell){c.x-1,c.y-1}));
    CHECK(!day_road(&day,&town,c,true) && !day_cake_parts(&day,&town,c));
    FirstDay before = day;
    CHECK(!day_start_clearing(&day,c,0,CLAM,NULL) && !memcmp(&before,&day,sizeof day));
    // The same rock is there again once the bench has gone.
    CHECK(prize_store(&day,&town,bench) && day_start_clearing(&day,c,0,CLAM,NULL) && day_valid(&day));
    CHECK(!place(bench,c.x,c.y,0) && day_check(&day,&town,(Object){BENCH,c.x,c.y},-1) == PLACE_OCCUPIED);
    CHECK(place(bench,c.x+1,c.y,0) && day_valid(&day)); // Right beside the job.

    // Streets stay clear, and a stroke ends at the prize.
    CHECK(day_check(&day,&town,(Object){BENCH,18,19},-1) == PLACE_PATH && !place(spare,18,19,0));
    CHECK(place(spare,17,18,0) && !day_road(&day,&town,(Cell){17,18},true) && day_road(&day,&town,(Cell){16,18},true));
    unsigned char streets[ROAD_BYTES];
    CHECK(prize_store(&day,&town,spare) && day_road(&day,&town,(Cell){17,18},true));
    memcpy(streets,day.paving,sizeof streets);
    CHECK(day_road(&day,&town,(Cell){17,18},false) && place(spare,17,18,0));
    before = day;
    Town was = town;
    // Undoing the last stroke would pave right through it.
    CHECK(!day_roads_restore(&day,&town,streets) && !memcmp(&before,&day,sizeof day) && !memcmp(&was,&town,sizeof town));
    CHECK(prize_store(&day,&town,spare) && day_roads_restore(&day,&town,streets) && town.paths[18][17]);

    // Treasure neither lands on a prize nor gets one put on top.
    day.finds.item[FIND_WOOD] = (GroundFind){.tile=1+14*TOWN_SIZE+15,.amount=4};
    day.finds.seed = 1;
    CHECK(day_find_at(&day,(Cell){15,14}) == FIND_WOOD && !place(spare,15,14,0));
    CHECK(day_check(&day,&town,(Object){HOSPITAL,14,12},-1) == PLACE_OCCUPIED && !place(hospital,14,12,0));

    // Unowned land is out of reach in part or as a whole.
    begin(0);
    hospital = win(HOSPITAL);
    CHECK(!place(hospital,8,14,0) && !place(hospital,0,0,0) && !place(hospital,26,14,0) && place(hospital,25,20,0));
    CHECK(!day_move(&day,&town,prize_index(&day,&town,hospital),(Cell){26,20}) && day_valid(&day));
    CHECK(prize_store(&day,&town,hospital) && !prize_place(&day,&town,hospital,(Object){BENCH,16,16},0));
    const int slots[] = {-1,1,PRIZE_LIMIT-1,PRIZE_LIMIT,INT_MIN,INT_MAX};
    for (int i = 0; i < 6; ++i) CHECK(!prize_place(&day,&town,slots[i],(Object){BENCH,16,16},0));
    CHECK(!prize_place(&day,&town,1,(Object){0,16,16},0)); // An empty slot isn't a Pineapple.
}

// Every prize at once, among the largest lists that the other Story slots can hold.
static void full_town(void)
{
    begin(0xffff);
    for (int i = 0; i < PRIZE_LIMIT; ++i) win(i%2 ? BENCH : MAILBOX);
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(place(i,i%32,28+i/32,i%4 == 1));
    CHECK(!prizes_stored(&day,-1) && prizes_placed(&day) == PRIZE_LIMIT && day_valid(&day));
    for (int i = 0; i < LIGHT_LIMIT; ++i) CHECK(day_build(&day,&town,(Object){LANTERN,i,0}));
    for (int i = 0; i < PRIZE_LIMIT; ++i) {
        int index = prize_index(&day,&town,i);
        CHECK(index == town.count-LIGHT_LIMIT-PRIZE_LIMIT+i && prize_slot(&day,&town,index) == i);
    }
    // Store every other one, and the rest keep their numbers.
    for (int i = 0; i < PRIZE_LIMIT; i += 2) CHECK(prize_store(&day,&town,i));
    for (int i = 1; i < PRIZE_LIMIT; i += 2) CHECK(prize_slot(&day,&town,prize_index(&day,&town,i)) == i);
    CHECK(prizes_stored(&day,MAILBOX) == PRIZE_LIMIT/2 && !prizes_stored(&day,BENCH) && day_valid(&day));
}

/* ---- a growing City --------------------------------------------------------------- */

static void outer_land(void)
{
    open_city(0xffff);
    int hospital = win(HOSPITAL), bench = win(BENCH), box = win(MAILBOX);
    buy(-1,1);
    buy(-1,0);
    buy(-1,-1);
    buy(0,-1);
    clear_site(-9,-9,9,27);
    clear_site(0,-9,9,9);

    // On the old map edge, half in and half out, in all four facings.
    static const struct { int x, y; } edge[] = {{-1,2},{-2,2},{-1,-1},{3,-2}};
    for (int i = 0; i < 4; ++i)
        for (int facing = 0; facing < 4; ++facing) {
            int x = edge[i].x, y = edge[i].y;
            Footprint f = oriented(footprints[HOSPITAL],facing);
            CHECK(at(hospital,x,y,facing) == PLACE_OK);
            CHECK(day.prizes[hospital].placed ? day_move_facing(&day,&town,prize_index(&day,&town,hospital),(Cell){x,y},facing) :
                                                place(hospital,x,y,facing));
            CHECK(city_sync_story(city,&town) && city_validate_layout(city,&town) && day_valid(&day));
            CityId id = city_at(city,(Cell){x,y});
            CHECK(id && id < CITY_DYNAMIC && id == city_at(city,(Cell){x+f.w-1,y+f.h-1}));
            CHECK(!city_step_cost(city,(Cell){x,y}) && !city_step_cost(city,(Cell){x+f.w-1,y+f.h-1}));
            CHECK(!city_pave(city,(Cell){x < 0 ? x : 3,x < 0 ? y : -1},true));
        }
    CityId home = city_at(city,(Cell){3,-2});
    CHECK(home == 3840); // Fixed, whatever PRIZE_LIMIT is.
    CityRecord record;
    CHECK(city_get(city,home,&record) && record.type == CITY_BUILDING && record.building.object.kind == HOSPITAL);
    CHECK(record.building.facing == 3 && record.building.placement == CITY_PLACED && !record.building.construction);

    // (-1,-1) is an ordinary cell. The list says by itself what is in town.
    CHECK(at(bench,-1,-1,0) == PLACE_OK && place(bench,-1,-1,0) && city_sync_story(city,&town));
    CHECK(!day.seam_lots && prizes_placed(&day) == 2 && city_at(city,(Cell){-1,-1}) == home+1);
    // Addresses stay with their prizes, whatever comes and goes around them.
    CHECK(place(box,0,8,0) && city_sync_story(city,&town) && city_at(city,(Cell){0,8}) == home+2);
    CHECK(prize_store(&day,&town,hospital) && city_sync_story(city,&town));
    CHECK(!city_at(city,(Cell){3,-2}) && !city_get(city,home,&record));
    CHECK(city_at(city,(Cell){-1,-1}) == home+1 && city_at(city,(Cell){0,8}) == home+2);
    CHECK(day_build(&day,&town,(Object){SIGN,2,2}) && day_build(&day,&town,(Object){LANTERN,3,3}) && city_sync_story(city,&town));
    CHECK(city_at(city,(Cell){-1,-1}) == home+1 && city_at(city,(Cell){0,8}) == home+2);
    CHECK(at(hospital,3,-2,1) == PLACE_OK && place(hospital,3,-2,1) && city_sync_story(city,&town));
    CHECK(city_at(city,(Cell){5,-1}) == home);

    // Plants, asphalt and land for sale refuse it there as well.
    buy(-2,1);
    Cell rock = {-18,9};
    while (!city_obstacle(city,rock)) ++rock.x;
    CHECK(rock.x < -9 && at(box,rock.x,rock.y,0) == PLACE_OCCUPIED && at(box,-19,9,0) == PLACE_OUTSIDE);
    CHECK(city_pave(city,(Cell){-5,12},true) && at(box,-5,12,0) == PLACE_PATH && at(box,-4,12,0) == PLACE_OK);
    CHECK(day_move(&day,&town,prize_index(&day,&town,box),(Cell){-4,12}) && city_sync_story(city,&town));
    CHECK(!city_pave(city,(Cell){-4,12},true) && city_pave(city,(Cell){-3,12},true)); // Asphalt on both sides.
    Cell beside = {rock.x-1,rock.y};
    if (city_obstacle(city,beside)) CHECK(city_clear(city,beside,0));
    if (beside.x >= -18) {
        CHECK(day_move(&day,&town,prize_index(&day,&town,box),beside) && city_sync_story(city,&town));
        day.outer_cleared = true;
        CHECK(city_start_clearing(city,&day,rock,0,(Kind)city_root_kind(city,rock),NULL) && day_valid(&day));
        CHECK(!city_start_clearing(city,&day,beside,0,CLAM,NULL));
    }
    close_city();
}

static void planks(void)
{
    open_city(0xffff);
    int hospital = win(HOSPITAL), bench = win(BENCH);
    buy(4,1);
    clear_site(36,9,9,9);
    // Two of its six cells on sand, then three, then none.
    const struct { int x, y, facing; PlaceResult result; } spots[] = {
        {35,12,1,PLACE_OK}, {35,12,0,PLACE_OK}, {34,12,1,PLACE_OK}, {36,12,0,PLACE_OK}, {43,14,2,PLACE_OK},
        {43,14,3,PLACE_OUTSIDE}, {40,8,0,PLACE_OUTSIDE}, {40,16,0,PLACE_OUTSIDE}
    };
    for (size_t i = 0; i < sizeof spots/sizeof *spots; ++i) {
        CHECK(at(hospital,spots[i].x,spots[i].y,spots[i].facing) == spots[i].result);
        if (spots[i].result != PLACE_OK) continue;
        Cell to = {spots[i].x,spots[i].y};
        CHECK(i ? day_move_facing(&day,&town,prize_index(&day,&town,hospital),to,spots[i].facing) :
                  place(hospital,to.x,to.y,spots[i].facing));
        CHECK(city_sync_story(city,&town) && !city_step_cost(city,to) && day_valid(&day));
    }
    CHECK(city_ground(city,(Cell){35,12}) == GROUND_SAND && city_ground(city,(Cell){36,12}) == GROUND_PLANKS);
    CHECK(at(bench,44,17,1) == PLACE_OK && at(bench,45,17,1) == PLACE_OUTSIDE && place(bench,44,17,1));
    CHECK(city_sync_story(city,&town));
    // Back in storage, the planks carry steps again.
    CHECK(prize_store(&day,&town,bench) && city_sync_story(city,&town) && city_step_cost(city,(Cell){44,17}) == 1);
    close_city();
}

// A civilian house keeps one of its two doorsteps, and a prize counts like any building.
static void doorsteps(void)
{
    open_city(0xffff);
    int box = win(MAILBOX), bench = win(BENCH), hospital = win(HOSPITAL);
    CityHome *home = calloc(1,sizeof *home);
    CHECK(home);
    *home = (CityHome){.id=CITY_DYNAMIC,.fish=CITY_DYNAMIC+1,.at={3,3},.rent=HOUSE_RENT,.random=1,.favorite=BURGER};
    city->homes = home;
    city->home_count = city->home_capacity = 1;
    city->next_id = CITY_DYNAMIC+2;
    city_house_occupy(city,home->at,home->id);
    Cell steps[2];
    int blocked = 0;
    for (int i = 0; i < 16*16; ++i) {
        Cell a = {2+i/16%4,2+i/64}, b = {2+i%4,2+i/4%4};
        bool in_a = a.x >= 3 && a.x < 5 && a.y >= 3 && a.y < 5, in_b = b.x >= 3 && b.x < 5 && b.y >= 3 && b.y < 5;
        CHECK((at(bench,a.x,a.y,0) == PLACE_OK) == !in_a && (at(box,b.x,b.y,0) == PLACE_OK) == !in_b);
        if (in_a || in_b || (a.x == b.x && a.y == b.y)) continue;
        // With the bench on one step, nothing else fits on the other.
        CHECK(place(bench,a.x,a.y,0) && city_sync_story(city,&town) && city_at(city,home->at) == home->id);
        PlaceResult result = at(box,b.x,b.y,0);
        CHECK(result == city_check_story(city,&town,(Object){SIGN,b.x,b.y},-1,0));
        CHECK(result == PLACE_OK || (result == PLACE_OCCUPIED && blocked < 2));
        if (result != PLACE_OK) steps[blocked++] = a;
        CHECK(at(bench,b.x,b.y,0) == PLACE_OK); // It can still change sides itself.
        CHECK(prize_store(&day,&town,bench) && city_sync_story(city,&town));
    }
    CHECK(blocked == 2 && abs(steps[0].x-steps[1].x)+abs(steps[0].y-steps[1].y) == 1);
    CHECK(steps[0].x == 5 && steps[1].x == 5 && at(hospital,5,3,0) == PLACE_OCCUPIED && at(hospital,5,4,0) == PLACE_OK);
    close_city();
}

/* ---- saves ------------------------------------------------------------------------ */

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static uint32_t get32(const uint8_t *p)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= (uint32_t)p[i] << (8*i);
    return v;
}

static void sign(uint8_t *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size-4; ++i) hash = (hash ^ data[i])*16777619u;
    put32(data+size-4,hash);
}

static void part(void)
{
    static uint8_t plain[DAY_SAVE_BYTES], data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    static FirstDay back, keep;
    begin(0);
    const size_t image = day_encode(&day,plain);
    CHECK(image && memcmp(plain,"BBF",3));
    win(HOSPITAL);
    win(BENCH);
    win(MAILBOX);
    CHECK(place(0,20,21,3) && place(2,16,16,1));
    const size_t size = day_encode(&day,data), at = 8+image+4;
    CHECK(size == at+8+4+3*20+4 && !memcmp(data,"BBF1",4) && !memcmp(data+8,plain,image));
    CHECK(get32(data+at-4) == 1 && !memcmp(data+at,"PRIZ",4) && get32(data+at+4) == 64);
    const uint32_t expected[] = {3, HOSPITAL,20,21,3,1, BENCH,0,0,0,0, MAILBOX,16,16,1,1};
    for (int i = 0; i < 16; ++i) CHECK(get32(data+at+8+4*i) == expected[i]);
    CHECK(day_decode(&back,data,size) && !memcmp(&back,&day,sizeof day));
    CHECK(day_encode(&back,again) == size && !memcmp(data,again,size));
    memset(back.prizes,0,sizeof back.prizes);
    CHECK(day_encode(&back,again) == image && !memcmp(again,plain,image));

    memset(&keep,0,sizeof keep);
    strcpy(keep.name,"keep");
    for (size_t i = 0; i < size; ++i) {
        memcpy(bad,data,size);
        bad[i] ^= 1u << (i%8);
        CHECK(!day_decode(&keep,bad,size) && !day_decode(&keep,data,i));
    }
    // Signed again. Positions: on the bench's street, inside the Pineapple, on land for sale, on each other.
    const size_t first = at+12, bench = first+20, box = first+40;
    const struct { size_t at; uint32_t value; } wrong[] = {
        {at+4,63}, {at+4,65}, {at+8,0}, {at+8,2}, {at+8,4}, {at+8,UINT32_MAX},
        {first,0}, {first,PINEAPPLE}, {first,JUKEBOX}, {first,KIND_COUNT}, {first,255}, {first,UINT32_MAX}, {bench,0},
        {first+4,0}, {first+4,UINT32_MAX}, {first+4,0x80000000u}, {first+4,0x7fffffffu}, {first+4,TOWN_SIZE},
        {first+8,3}, {first+8,0x80000000u}, {first+12,4}, {first+12,UINT32_MAX}, {first+16,0}, {first+16,2},
        {first+16,UINT32_MAX}, {bench+4,1}, {bench+8,UINT32_MAX}, {bench+12,2}, {bench+16,1},
        {box+4,18}, {box+4,20}, {box+4,11}
    };
    for (size_t i = 0; i < sizeof wrong/sizeof *wrong; ++i) {
        memcpy(bad,data,size);
        put32(bad+wrong[i].at,wrong[i].value);
        if (wrong[i].at == box+4 && wrong[i].value == 18) put32(bad+box+8,19);  // A street.
        if (wrong[i].at == box+4 && wrong[i].value == 20) put32(bad+box+8,22);  // The hospital.
        if (wrong[i].at == box+4 && wrong[i].value == 11) put32(bad+box+8,22);  // The Pineapple.
        sign(bad,size);
        CHECK(!day_decode(&keep,bad,size) && !strcmp(keep.name,"keep"));
    }
    // The same change to a free cell is fine, so the checks above failed for their own reason.
    memcpy(bad,data,size);
    put32(bad+box+4,17);
    sign(bad,size);
    CHECK(day_decode(&back,bad,size) && back.prizes[2].x == 17);

    // A full list, together with the outfits, still fits.
    day.outfits = 1;
    while (prize_win(&day,BENCH)) {}
    CHECK(day_encode(&day,data) == at+8+8+8+4+PRIZE_LIMIT*20+4 && get32(data+at-4) == 2);
    CHECK(day_decode(&back,data,at+8+8+8+4+PRIZE_LIMIT*20+4) && !memcmp(&back,&day,sizeof day));

    // One more than the list can hold, in a file that is right in every other way.
    const size_t list = at+8+8+8, end = list+4+PRIZE_LIMIT*20;
    CHECK(end+20+4 <= sizeof data);
    memcpy(data+end,data+end-20,20);
    put32(data+list-4,4+(PRIZE_LIMIT+1)*20);
    put32(data+list,PRIZE_LIMIT+1);
    sign(data,end+20+4);
    CHECK(!day_decode(&keep,data,end+20+4) && !strcmp(keep.name,"keep"));
}

static void saved_as(const char *magic)
{
    FILE *f = fopen(path,"rb");
    char header[4];
    CHECK(f && fread(header,1,4,f) == 4 && !fclose(f) && !memcmp(header,magic,4));
}

static void reload(const char *magic)
{
    static FirstDay before;
    static Town was;
    before = day;
    was = town;
    CHECK(city_slot_save(city,path));
    saved_as(magic);
    static FirstDay summary;
    CHECK(city_slot_summary(&summary,path) && !memcmp(summary.prizes,day.prizes,sizeof day.prizes));
    CHECK(city_slot_load(&city,path,99) && city_attach(city,&day) && day_town(&day,&town));
    CHECK(city_validate_layout(city,&town) && !memcmp(before.prizes,day.prizes,sizeof day.prizes));
    CHECK(was.count == town.count && !memcmp(was.objects,town.objects,(size_t)town.count*sizeof(Object)));
    CHECK(!memcmp(was.flipped,town.flipped,(size_t)town.count));
}

static void slots(void)
{
    remove(path);
    open_city(0xffff);
    win(BENCH);
    win(HOSPITAL);
    reload("BBF1");
    CHECK(place(1,3,3,3) && city_sync_story(city,&town));
    reload("BBF1");

    // Outer land bought, but every object still stands on the old map.
    buy(-1,0);
    buy(-1,1);
    clear_site(-9,0,9,18);
    reload("BBC2");
    CHECK(place(0,-1,8,1) && city_sync_story(city,&town));
    reload("BBC3");
    CHECK(prizes_placed(&day) == 2 && city_at(city,(Cell){-1,8}) && city_at(city,(Cell){4,3}));
    CHECK(day_move_facing(&day,&town,prize_index(&day,&town,1),(Cell){-2,9},1) && city_sync_story(city,&town));
    reload("BBC3");
    CHECK(city_at(city,(Cell){-2,9}) == city_at(city,(Cell){0,10}) && !city_at(city,(Cell){3,3}));

    // Prizes never disappear or trade places, not even with another copy of the game.
    City *other = NULL;
    static FirstDay old;
    Town map;
    CHECK(city_slot_load(&other,path,99) && city_attach(other,&old) && day_town(&old,&map));
    win(MAILBOX);
    CHECK(city_slot_save(city,path) && !city_slot_save(other,path) && city_slot_conflict(other));
    CHECK(city_slot_load(&other,path,99) && city_attach(other,&old) && prize_count(&old,-1) == 3);
    Prize kept = old.prizes[2];
    old.prizes[2] = (Prize){0};
    CHECK(!city_slot_save(other,path) && city_slot_conflict(other));
    old.prizes[2] = (Prize){.kind=BENCH};
    CHECK(!city_slot_save(other,path) && city_slot_conflict(other));
    old.prizes[2] = kept;
    CHECK(city_slot_save(other,path));
    city_free(other);
    close_city();

    // A plain Story file makes the same promise.
    CHECK(!remove(path));
    open_city(0);
    win(BENCH);
    reload("BBF1");
    day.prizes[0].kind = MAILBOX;
    CHECK(!city_slot_save(city,path) && city_slot_conflict(city));
    day.prizes[0].kind = BENCH;
    CHECK(city_slot_save(city,path));

    // On land that was never bought or on asphalt the file is refused, also by the City's own checks.
    buy(0,1);
    buy(-1,1);
    clear_site(-9,9,9,9);
    CHECK(city_pave(city,(Cell){-3,10},true));
    const Cell nowhere[] = {{-3,10},{-10,10},{-1,8},{INT_MIN,INT_MIN},{INT_MAX,0}};
    for (int i = 0; i < 5; ++i) {
        day.prizes[0] = (Prize){BENCH,nowhere[i].x,nowhere[i].y,0,1};
        CHECK(!city_slot_save(city,path));
    }
    day.prizes[0] = (Prize){BENCH,-2,10,0,1};
    CHECK(day_town(&day,&town) && city_sync_story(city,&town));
    reload("BBC3");
    close_city();
    CHECK(!remove(path));
}

enum { FILE_BYTES = 1 << 16 };
static size_t contents(uint8_t data[FILE_BYTES])
{
    FILE *f = fopen(path,"rb");
    CHECK(f);
    const size_t size = fread(data,1,FILE_BYTES,f);
    CHECK(size && size < FILE_BYTES && !fclose(f));
    return size;
}

static void refused_codes(uint8_t *data, size_t size, uint8_t *last)
{
    // A bad last row cannot truncate the list or replace the destination.
    const int invalid[] = {0,132,BOTTLE_SHOOTER,CORAL,CLAM,LIGHTHOUSE,ANCHOR_HOME,
                           9999,20081,20601,INT_MAX,INT_MIN,-1};
    FirstDay back = day;
    for (size_t i = 0; i < sizeof invalid/sizeof *invalid; ++i) {
        put32(last,(uint32_t)invalid[i]);
        sign(data,size);
        CHECK(!day_decode(&back,data,size) && !memcmp(&day,&back,sizeof day));
    }

    // Missing and duplicate registrations can't be won or written.
    const int missing[] = {WINTER_PLANT_2,BILL_HOME,BOTTLE_SHOOTER,BLUE_ROCK,PINK_CORAL,KIND_COUNT,20112,-1};
    day_init(&back);
    for (size_t i = 0; i < sizeof missing/sizeof *missing; ++i) {
        int kind = missing[i];
        CHECK(!prize_kind(kind) && !prize_code(kind) && !prize_win(&back,kind));
        back.prizes[0].kind = kind;
        CHECK(!prizes_valid(&back) && !day_encode(&back,data));
        back.prizes[0].kind = 0;
    }
}

// Neither the layout order nor the order of the wins supplies a PRIZ code.
static void stable_codes(void)
{
    static const struct { int kind; uint32_t code; } won[] = {
        {LIGHTHOUSE,20410}, {CLAM,20101}, {SNOW_GLOBE,130}, {ANCHOR_HOME,20622}, {CORAL,20112}, {SNOW_GLOBE,130}
    };
    enum { CYCLE = sizeof won / sizeof *won };
    static const Cell door[] = {{4,3},{6,5},{9,3},{14,2}};
    static uint8_t data[FILE_BYTES], again[FILE_BYTES];
    remove(path);
    open_city(0xffff);
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(win(won[i%CYCLE].kind) == i);
    CHECK(prize_count(&day,-1) == 256 && !prize_win(&day,CORAL));
    for (int facing = 0; facing < 4; ++facing) {
        int slot = facing*CYCLE;
        CHECK(place(slot,2+4*facing,3,facing));
        CHECK(place(slot+3,2,27,facing) && prize_store(&day,&town,slot+3));
    }
    CHECK(city_sync_story(city,&town));
    for (int outer = 0; outer <= 1; ++outer) {
        if (outer) {
            buy(-1,0);
            buy(-1,-1);
            clear_site(-9,-9,9,9);
            CHECK(at(4,-1,-1,1) == PLACE_OK && place(4,-1,-1,1) && city_sync_story(city,&town));
        }
        reload(outer ? "BBC3" : "BBF1");
        size_t size = contents(data);
        uint8_t *story = data + (outer ? 44 : 0);
        CHECK(!memcmp(story,"BBF1",4));
        uint8_t *part = story + 12 + get32(story+4);
        CHECK(!memcmp(part,"PRIZ",4) && get32(part+4) == 4+20*PRIZE_LIMIT && get32(part+8) == PRIZE_LIMIT);
        for (int i = 0; i < PRIZE_LIMIT; ++i) {
            const uint8_t *p = part+12+20*i;
            Prize prize = day.prizes[i];
            CHECK(prize.kind == won[i%CYCLE].kind && get32(p) == won[i%CYCLE].code);
            CHECK(get32(p+4) == (uint32_t)prize.x && get32(p+8) == (uint32_t)prize.y);
            CHECK(get32(p+12) == (uint32_t)prize.facing && get32(p+16) == (uint32_t)prize.placed);
        }
        for (int facing = 0; facing < 4; ++facing) {
            int slot = facing*CYCLE, index = prize_index(&day,&town,slot);
            CHECK(index >= 0 && town.flipped[index] == facing);
            CHECK(street_at_entrance(door[facing],town.objects[index],town.flipped[index]));
            Prize stored = day.prizes[slot+3];
            CHECK(!stored.placed && !stored.x && !stored.y && stored.facing == facing);
        }
        if (outer) CHECK(city_at(city,(Cell){-1,-1}) == 3844 && day.prizes[4].facing == 1);
        CHECK(city_slot_update(city,path) && contents(again) == size && !memcmp(data,again,size));
        if (!outer) refused_codes(data,size,part+12+20*(PRIZE_LIMIT-1));
    }
    close_city();
    CHECK(!remove(path));
}

// The same town with a full list. Only the wrapper around the Story and its one part are new.
static void only_prizes(const uint8_t *without, size_t size, const uint8_t *with, size_t full)
{
    enum { HEADER = 44, ADDED = 8+4+8+4+PRIZE_LIMIT*20+4 };
    const bool plain = memcmp(without,"BBC",3) != 0;
    const size_t at = plain ? 0 : HEADER, image = plain ? size : get32(without+4);
    CHECK(full == size+ADDED && !memcmp(with+at,"BBF1",4) && get32(with+at+4) == image);
    CHECK(!memcmp(with+at+8,without+at,image) && !memcmp(with+at+8+image+4,"PRIZ",4));
    if (plain) return;
    CHECK(!memcmp(without,with,4) && get32(with+4) == image+ADDED && !memcmp(without+8,with+8,HEADER-8));
    CHECK(!memcmp(without+at+image,with+at+image+ADDED,size-at-image-4));
}

// All prizes standing in town, in every kind of file: on the first map alone, with outer
// land next to it, across its western edge and across the edge of the boardwalk.
static void full_files(void)
{
    static const struct { const char *with; Cell land; int left; } files[] = {
        {"BBF1",{0,0},0}, {"BBC2",{-1,3},0}, {"BBC3",{-1,3},-9}, {"BBCg",{4,3},13}
    };
    static uint8_t without[FILE_BYTES], with[FILE_BYTES], again[FILE_BYTES];
    remove(path);
    for (int n = 0; n < 4; ++n) {
        const Cell land = files[n].land;
        open_city(0xffff);
        if (n) {
            buy(land.x,land.y);
            clear_site(9*land.x,9*land.y,9,9);
        }
        if (n == 2) CHECK(day_build(&day,&town,(Object){SIGN,-1,27}) && city_sync_story(city,&town));
        CHECK(city_slot_save(city,path));
        const size_t size = contents(without);
        CHECK(n ? !memcmp(without,files[n].with,4) : memcmp(without,"BBF",3) && memcmp(without,"BBC",3));

        for (int i = 0; i < PRIZE_LIMIT; ++i) win(i%2 ? BENCH : MAILBOX);
        for (int i = 0; i < PRIZE_LIMIT; ++i) {
            const Cell c = {files[n].left+i%32,28+i/32};
            CHECK(at(i,c.x,c.y,i%4 == 1) == PLACE_OK && place(i,c.x,c.y,i%4 == 1) && city_sync_story(city,&town));
        }
        reload(files[n].with);
        only_prizes(without,size,with,contents(with));
        CHECK(prizes_placed(&day) == PRIZE_LIMIT && day_valid(&day));
        for (int i = 0; i < PRIZE_LIMIT; ++i)
            CHECK(city_at(city,(Cell){files[n].left+i%32,28+i/32}) == 3840u+(unsigned)i);

        // The last one is as safe as the first.
        const Prize last = day.prizes[PRIZE_LIMIT-1];
        day.prizes[PRIZE_LIMIT-1] = (Prize){0};
        CHECK(!city_slot_save(city,path) && city_slot_conflict(city));
        day.prizes[PRIZE_LIMIT-1] = last;
        CHECK(city_slot_save(city,path));

        // Without prizes, the town writes the file it always did.
        memset(day.prizes,0,sizeof day.prizes);
        CHECK(day_town(&day,&town) && city_sync_story(city,&town) && !remove(path) && city_slot_save(city,path));
        CHECK(contents(again) == size && !memcmp(without,again,size));
        close_city();
        CHECK(!remove(path));
    }
}

// The file itself is wrong. The writer above would never have made it.
static void damaged_city(void)
{
    remove(path);
    open_city(0xffff);
    int bench = win(BENCH);
    buy(-1,0);
    clear_site(-9,0,9,9);
    CHECK(city_pave(city,(Cell){-7,4},true));
    CHECK(place(bench,-5,4,0) && city_sync_story(city,&town) && city_slot_save(city,path));
    static uint8_t data[FILE_BYTES], bad[FILE_BYTES];
    const size_t size = contents(data);
    size_t part = 0;
    while (part < size && memcmp(data+part,"PRIZ",4)) ++part;
    CHECK(part < size && get32(data+part+16) == (uint32_t)-5 && get32(data+part+20) == 4);
    size_t image = part;
    while (memcmp(data+image,"BBF1",4)) --image;
    const size_t end = part+8+24+4;
    const struct { int x, y; bool ok; } sites[] = {
        {-5,4,true}, {-4,4,true}, {5,4,true}, {-7,4,false}, {-10,4,false}, {-5,9,false}, {36,4,false}, {INT_MIN,INT_MAX,false}
    };
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) {
        memcpy(bad,data,size);
        put32(bad+part+16,(uint32_t)sites[i].x);
        put32(bad+part+20,(uint32_t)sites[i].y);
        sign(bad+image,end-image);
        sign(bad,size);
        FILE *f = fopen(path,"wb");
        CHECK(f && fwrite(bad,1,size,f) == size && !fclose(f));
        City *loaded = NULL;
        CHECK(city_slot_load(&loaded,path,0) == sites[i].ok);
        city_free(loaded);
    }
    close_city();
    CHECK(!remove(path));
}

int main(void)
{
    winning();
    broken_lists();
    cards();
    living_there();
    in_the_way();
    full_town();
    outer_land();
    planks();
    doorsteps();
    part();
    slots();
    stable_codes();
    full_files();
    damaged_city();
    puts("Prizes passed.");
    return 0;
}
