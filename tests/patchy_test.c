/* HEX-280, HEX-303: what a town remembers about its visits to Patchy's town, and
 * where things, people and chests are over there. */
#include "core/daily.h"
#include "core/day_codec.h"
#include "core/patchy.h"
#include "core/patchy_map.h"
#include "core/outfits.h"
#include "tiny_town.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { TODAY = 20261231, TOMORROW = 20270101, ALL = 7 };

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

static FirstDay grown(void)
{
    FirstDay d;
    day_init(&d);
    d.kitchen.coins = 500;
    CHECK(day_expand(&d,1) && day_valid(&d));
    return d;
}

static FirstDay visited(void)
{
    FirstDay d = grown();
    CHECK(patchy_invite(&d) && patchy_arrive(&d));
    return d;
}

static void steps(void)
{
    FirstDay d;
    day_init(&d);
    CHECK(day_valid(&d) && !patchy_open(&d) && !patchy_invite(&d) && !patchy_arrive(&d));
    d.patchy.stage = PATCHY_INVITED;
    CHECK(!day_valid(&d)); // Nobody is invited before the first parcel.
    d = grown();
    CHECK(patchy_open(&d) && !patchy_arrive(&d) && !patchy_chests(&d,TODAY));
    CHECK(patchy_invite(&d) && !patchy_invite(&d) && day_valid(&d));
    CHECK(!patchy_chests(&d,TODAY) && !day_patchy_claim(&d,TODAY,0,NULL));
    CHECK(patchy_arrive(&d) && !patchy_arrive(&d) && !patchy_invite(&d) && day_valid(&d));
    CHECK(patchy_chests(&d,TODAY) == ALL);
}

static void chests(void)
{
    FirstDay d = visited();
    Payout paid = {0};
    const int order[] = {1,0,2};
    int left = ALL, jelly = d.jelly, xp = d.kitchen.xp;
    CHECK(!day_patchy_claim(&d,TODAY,-1,&paid) && !day_patchy_claim(&d,TODAY,PATCHY_CHESTS,&paid));
    CHECK(!day_patchy_claim(&d,0,0,&paid) && !day_patchy_claim(&d,20261301,0,&paid) && !paid.coins);
    for (int i = 0; i < PATCHY_CHESTS; ++i) {
        int chest = order[i], coins = d.kitchen.coins;
        CHECK(day_patchy_claim(&d,TODAY,chest,&paid));
        CHECK(paid.coins == patchy_reward(TODAY,chest).coins && d.kitchen.coins == coins+paid.coins);
        left &= ~(1 << chest);
        CHECK(patchy_chests(&d,TODAY) == left && day_valid(&d));
        CHECK(!day_patchy_claim(&d,TODAY,chest,&paid) && d.kitchen.coins == coins+paid.coins);
    }
    CHECK(!left && d.jelly == jelly && d.kitchen.xp == xp);

    // Three more tomorrow. Setting the clock back opens nothing.
    CHECK(patchy_chests(&d,TOMORROW) == ALL && day_patchy_claim(&d,TOMORROW,2,NULL));
    CHECK(patchy_chests(&d,TOMORROW) == 3 && !patchy_chests(&d,TODAY) && !day_patchy_claim(&d,TODAY,0,NULL));
    CHECK(day_valid(&d));

    // A full wallet leaves the chest closed for later.
    d = visited();
    d.kitchen.coins = INT_MAX;
    CHECK(!day_patchy_claim(&d,TODAY,0,NULL) && patchy_chests(&d,TODAY) == ALL && !d.patchy.date);
}

static void contents(void)
{
    static const struct { int coins, share; } table[] = {{75,10}, {125,15}, {175,30}, {200,30}, {225,15}};
    int count[5] = {0}, draws = 0;
    for (int n = 0, date = 20260101; n < 4000; ++n, date = daily_next_date(date))
        for (int chest = 0; chest < PATCHY_CHESTS; ++chest, ++draws) {
            Payout pay = patchy_reward(date,chest);
            int k = 0;
            while (k < 5 && table[k].coins != pay.coins) ++k;
            CHECK(k < 5 && !pay.jelly && !pay.xp && patchy_reward(date,chest).coins == pay.coins);
            ++count[k];
        }
    for (int k = 0; k < 5; ++k) CHECK(abs(count[k]*100-table[k].share*draws) < 2*draws);
    CHECK(!patchy_reward(0,0).coins && !patchy_reward(TODAY,-1).coins && !patchy_reward(TODAY,3).coins);
}

static void saves(void)
{
    static uint8_t plain[DAY_SAVE_BYTES], data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    FirstDay d = visited(), back, keep;
    CHECK(day_patchy_claim(&d,TODAY,1,NULL));
    back = d;
    memset(&back.patchy,0,sizeof back.patchy);
    const size_t image = day_encode(&back,plain), size = day_encode(&d,data), part = 8+image+4;
    CHECK(image && memcmp(plain,"BBF",3)); // Without a visit the older format stays.
    CHECK(size == part+8+6+4 && !memcmp(data+8,plain,image) && !memcmp(data+part,"PTCH",4));
    CHECK(day_decode(&back,data,size) && back.patchy.stage == PATCHY_VISITED);
    CHECK(back.patchy.date == TODAY && back.patchy.taken == 2 && patchy_chests(&back,TODAY) == 5);
    CHECK(day_encode(&back,again) == size && !memcmp(again,data,size));

    memset(&keep,0,sizeof keep);
    strcpy(keep.name,"keep");
    for (size_t i = 0; i < size; ++i) {
        memcpy(bad,data,size);
        bad[i] ^= (uint8_t)(1u << (i%8));
        CHECK(!day_decode(&keep,bad,size));
    }
    for (size_t n = 0; n < size; ++n) CHECK(!day_decode(&keep,data,n));

    // Signed again, the values still have to make sense together.
    const struct { int stage, taken; uint32_t date; } wrong[] = {
        {0,0,0}, {0,2,TODAY}, {3,2,TODAY}, {255,2,TODAY}, {1,2,TODAY}, {2,0,TODAY}, {2,8,TODAY},
        {2,2,0}, {2,2,20261301}, {2,2,99991232}, {2,2,UINT32_MAX}
    };
    for (size_t i = 0; i < sizeof wrong/sizeof *wrong; ++i) {
        memcpy(bad,data,size);
        bad[part+8] = (uint8_t)wrong[i].stage;
        bad[part+9] = (uint8_t)wrong[i].taken;
        put32(bad+part+10,wrong[i].date);
        sign(bad,size);
        CHECK(!day_decode(&keep,bad,size));
    }
    CHECK(!strcmp(keep.name,"keep"));

    // Together with the outfits, and only in table order.
    CHECK(outfit_earn(&d,OUTFIT_TUXEDO));
    const size_t both = day_encode(&d,data);
    CHECK(both == size+16 && get32(data+part-4) == 2 && !memcmp(data+part,"OUTF",4) && !memcmp(data+part+16,"PTCH",4));
    CHECK(day_decode(&back,data,both) && outfit_owned(&back,OUTFIT_TUXEDO) && back.patchy.taken == 2);
    memcpy(bad,data,both);
    memcpy(bad+part,data+part+16,14);
    memcpy(bad+part+14,data+part,16);
    sign(bad,both);
    CHECK(!day_decode(&keep,bad,both) && !strcmp(keep.name,"keep"));
}

static void slots(void)
{
    static const char *const path[] = {"patchy-test-1.town1", "patchy-test-2.town1"};
    FirstDay d[2] = {visited(), visited()};
    for (int i = 0; i < 2; ++i) remove(path[i]);
    CHECK(day_patchy_claim(&d[0],TODAY,0,NULL) && day_patchy_claim(&d[0],TODAY,2,NULL));
    for (int i = 0; i < 2; ++i) CHECK(day_save_slot(&d[i],path[i],true));
    for (int i = 0; i < 2; ++i) CHECK(day_read_file(&d[i],path[i]) == STORY_SAVED);
    CHECK(patchy_chests(&d[0],TODAY) == 2 && patchy_chests(&d[1],TODAY) == ALL);
    CHECK(!day_patchy_claim(&d[0],TODAY,0,NULL) && day_patchy_claim(&d[1],TODAY,0,NULL));
    for (int i = 0; i < 2; ++i) CHECK(!remove(path[i]));
    remove("patchy-test-1.town1.lck");
    remove("patchy-test-2.town1.lck");
}

static void map(void)
{
    const PatchyTown *town = &patchy_town;
    static const struct { Cell at; int thing; bool street; } cells[] = {
        {{0,3},TINY_WHEEL,false}, {{1,5},TINY_WHEEL,false}, {{0,6},-1,false}, {{3,3},TINY_HOUSE,false},
        {{4,4},TINY_HOUSE,false}, {{4,5},-1,false}, {{8,4},TINY_SHOP,false}, {{8,5},-1,false},
        {{7,6},TINY_BENCH,false}, {{6,6},-1,true}, {{8,6},-1,true}, {{2,2},-1,true}, {{5,9},-1,true}, {{5,10},-1,false},
        {{10,8},TINY_STATUE,false}, {{11,8},TINY_MAILBOX,false}, {{12,0},-1,false}, {{0,0},-1,false},
        {{-1,2},-1,false}, {{5,-1},-1,false}, {{14,2},-1,false}, {{5,12},-1,false}, {{INT_MAX,INT_MIN},-1,false}
    };
    for (size_t i = 0; i < sizeof cells/sizeof *cells; ++i) {
        CHECK(patchy_thing_at(town,cells[i].at) == cells[i].thing);
        CHECK(patchy_street(town,cells[i].at) == cells[i].street);
    }
}

// People move smoothly, stay on the streets, and depend on the ticks alone.
static void walks(void)
{
    const PatchyTown *town = &patchy_town;
    for (int i = 0; i < town->walker_count; ++i) {
        Cell route[PATCHY_ROUTE], again[PATCHY_ROUTE];
        patchy_route(town,i,route);
        patchy_route(town,i,again);
        CHECK(!memcmp(route,again,sizeof route) && !memcmp(route,&town->walkers[i].start,sizeof *route));
        for (int pace = 7; pace <= 30; pace += 23) {
            PatchySpot last = patchy_on_route(route,pace,0);
            float far = 0;
            for (unsigned long long t = 1; t < 9000; ++t) {
                const PatchySpot at = patchy_on_route(route,pace,t);
                const float x = at.x-last.x, y = at.y-last.y;
                CHECK(fabsf(x)+fabsf(y) < 1.01f/(float)pace && (!x || !y));
                CHECK(patchy_street(town,(Cell){(int)floorf(at.x),(int)floorf(at.y)}));
                CHECK(patchy_street(town,(Cell){(int)ceilf(at.x),(int)ceilf(at.y)}));
                // The direction belongs to the hop ahead, so compare it in mid-hop.
                if (t%(unsigned)pace) CHECK(at.left == (x < y) && at.uphill == (x+y < 0));
                far = fmaxf(far,fabsf(at.x-(float)route[0].x)+fabsf(at.y-(float)route[0].y));
                last = at;
            }
            CHECK(far > 3);
        }
    }
    // Nowhere to go: stand still.
    static const char *const spot[] = {"...", ".#.", "..."};
    static const PatchyWalker alone = {PATRICK,{1,1}};
    const PatchyTown island = {.width = 3, .height = 3, .ground = spot, .walkers = &alone, .walker_count = 1};
    Cell route[PATCHY_ROUTE];
    patchy_route(&island,0,route);
    const PatchySpot at = patchy_on_route(route,30,12345);
    CHECK(at.x == 1 && at.y == 1);
}

static void places(void)
{
    PatchyTown town = patchy_town;
    for (town.chest_count = PATCHY_CHESTS; town.chest_count <= patchy_town.chest_count; ++town.chest_count) {
        unsigned used = 0;
        for (int n = 0, date = 20260101; n < 800; ++n, date = daily_next_date(date))
            for (int i = 0; i < PATCHY_CHESTS; ++i) {
                const Cell c = patchy_chest_cell(&town,date,i), again = patchy_chest_cell(&town,date,i);
                int at = 0;
                while (at < town.chest_count && memcmp(&town.chests[at],&c,sizeof c)) ++at;
                CHECK(at < town.chest_count && !memcmp(&c,&again,sizeof c));
                used |= 1u << at;
                for (int k = 0; k < i; ++k) {
                    const Cell other = patchy_chest_cell(&town,date,k);
                    CHECK(memcmp(&other,&c,sizeof c));
                }
            }
        CHECK(used == (1u << town.chest_count)-1); // Sooner or later each of them.
    }
}

int main(void)
{
    steps();
    chests();
    contents();
    saves();
    slots();
    map();
    walks();
    places();
    puts("What a town keeps of its visits, and the map of the other one, passed.");
    return 0;
}
