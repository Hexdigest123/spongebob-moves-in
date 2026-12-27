/* HEX-280, HEX-303: what a town remembers about its visits to Patchy's town, and
 * where things, people and chests are over there. */
#include "core/daily.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/patchy.h"
#include "core/patchy_map.h"
#include "core/outfits.h"
#include "core/prizes.h"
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

// As in prizes_test, let this test town win decorations the Story doesn't sell.
const bool prize_kinds[MAX_KINDS] = {[BENCH]=true, [MAILBOX]=true};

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

// Quest 2400 pays 10 jelly and 25 XP, once, and only after a visit.
static void quest(void)
{
    FirstDay d = grown(), keep;
    Payout paid = {0};
    CHECK(!day_patchy_quest(&d,&paid) && patchy_invite(&d) && !day_patchy_quest(&d,&paid) && !paid.jelly && !paid.xp);
    CHECK(patchy_arrive(&d));
    const int coins = d.kitchen.coins, xp = d.kitchen.xp, jelly = d.jelly;
    CHECK(day_patchy_quest(&d,&paid) && paid.jelly == 10 && paid.xp == 25 && !paid.coins && day_valid(&d));
    CHECK(d.jelly == jelly+10 && d.kitchen.xp == xp+25 && d.kitchen.coins == coins);
    keep = d;
    CHECK(!day_patchy_quest(&d,NULL) && !patchy_invite(&d) && !patchy_arrive(&d) && !memcmp(&keep,&d,sizeof d));
    // The chests don't mind, before or after.
    CHECK(patchy_chests(&d,TODAY) == ALL && day_patchy_claim(&d,TODAY,1,NULL) && day_valid(&d));
    CHECK(patchy_chests(&d,TODAY) == 5 && patchy_chests(&d,TOMORROW) == ALL && !day_patchy_quest(&d,NULL));
    d = visited();
    CHECK(day_patchy_claim(&d,TODAY,1,NULL) && day_patchy_quest(&d,NULL) && patchy_chests(&d,TODAY) == 5 && day_valid(&d));

    // Without room for all of it nothing changes, and it's still there later.
    static const struct { int jelly, xp, spare_jelly, spare_xp; } full[] = {
        {INT_MAX,50,10,0}, {INT_MAX-9,50,1,0}, {3,INT_MAX,0,25}, {3,INT_MAX-24,0,1},
        {INT_MAX-19,130,1,0} // The new level brings 10 more.
    };
    for (size_t i = 0; i < sizeof full/sizeof *full; ++i) {
        d = visited();
        d.jelly = full[i].jelly;
        d.kitchen.xp = full[i].xp;
        keep = d;
        CHECK(!day_patchy_quest(&d,&paid) && !memcmp(&keep,&d,sizeof d));
        d.jelly -= full[i].spare_jelly;
        d.kitchen.xp -= full[i].spare_xp;
        CHECK(day_patchy_quest(&d,NULL) && !day_patchy_quest(&d,NULL) && d.patchy.stage == PATCHY_REWARDED);
    }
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

// As in critic_test: the critic has moved in and been to the restaurant before.
static FirstDay critics_town(void)
{
    FirstDay d = visited();
    d.kitchen.xp = 900;
    d.harvests = 63;
    d.lots[PINEAPPLE_LOT] = (Cell){11,21};
    d.lots[DAVE_LOT] = (Cell){16,13};
    d.wishes[DAVE].served = 1;
    d.lots[BAKERY_LOT] = (Cell){20,9};
    d.sectors |= 1<<1;
    CHECK(day_clear(&d,(Cell){10,2},0));
    d.lots[PATRICK_LOT] = (Cell){15,21};
    d.lots[CINEMA_LOT] = (Cell){15,16};
    CHECK(day_welcome_gene(&d));
    d.critic.done = 3;
    CHECK(day_valid(&d));
    return d;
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
        {0,0,0}, {0,2,TODAY}, {4,2,TODAY}, {4,0,0}, {255,2,TODAY}, {1,2,TODAY}, {2,0,TODAY}, {2,8,TODAY},
        {2,2,0}, {2,2,20261301}, {2,2,99991232}, {2,2,UINT32_MAX}, {3,0,TODAY}, {3,8,TODAY}, {3,2,0}, {3,2,20261301}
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
    // Every stage comes back as it was, and only the third one pays.
    const struct { int stage, taken; uint32_t date; } right[] = {{1,0,0}, {2,0,0}, {2,2,TODAY}, {3,0,0}, {3,7,TODAY}};
    for (size_t i = 0; i < sizeof right/sizeof *right; ++i) {
        memcpy(bad,data,size);
        bad[part+8] = (uint8_t)right[i].stage;
        bad[part+9] = (uint8_t)right[i].taken;
        put32(bad+part+10,right[i].date);
        sign(bad,size);
        CHECK(day_decode(&back,bad,size) && back.patchy.stage == right[i].stage && back.patchy.taken == right[i].taken);
        CHECK(day_encode(&back,again) == size && !memcmp(again,bad,size));
        CHECK(day_patchy_quest(&back,NULL) == (right[i].stage == PATCHY_VISITED));
        CHECK(day_encode(&back,again) == size && again[part+8] == (right[i].stage == PATCHY_VISITED ? 3 : right[i].stage));
        CHECK(day_decode(&back,again,size) && !day_patchy_quest(&back,NULL));
    }

    // Older visits have neither a search nor prizes.
    enum { OUTF = 16, CRIT = 24, PTCH = 14 };
    d = critics_town();
    CHECK(outfit_earn(&d,OUTFIT_TUXEDO) && day_patchy_claim(&d,TODAY,1,NULL));
    const size_t all = day_encode(&d,data), first = all-4-PTCH-CRIT-OUTF, second = first+OUTF, last = second+CRIT;
    CHECK(all && get32(data+first-4) == 3);
    CHECK(!memcmp(data+first,"OUTF",4) && !memcmp(data+second,"CRIT",4) && !memcmp(data+last,"PTCH",4));
    CHECK(day_decode(&back,data,all) && outfit_owned(&back,OUTFIT_TUXEDO) && back.critic.done == 3 && back.patchy.taken == 2);
    CHECK(day_encode(&back,again) == all && !memcmp(again,data,all));
    memcpy(bad,data,all);
    memcpy(bad+second,data+last,PTCH);
    memcpy(bad+second+PTCH,data+second,CRIT);
    sign(bad,all);
    CHECK(!day_decode(&keep,bad,all) && !strcmp(keep.name,"keep"));

    // A town that never went there keeps the bytes it had before there was a PTCH.
    memset(&d.patchy,0,sizeof d.patchy);
    CHECK(day_encode(&d,again) == all-PTCH && get32(again+first-4) == 2 && !memcmp(again+first,data+first,OUTF+CRIT));
    CHECK(day_decode(&back,again,all-PTCH) && back.critic.done == 3 && !back.patchy.stage);
}

static void notices(void)
{
    static uint8_t prior[DAY_SAVE_BYTES], data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES];
    FirstDay d = visited(), back;
    CHECK(outfit_earn(&d,OUTFIT_ABRASIVE));
    const size_t old = day_encode(&d,prior);
    d.patchy.notice = PATCHY_ARRIVAL;
    d.patchy.unannounced = 1u << OUTFIT_ABRASIVE;
    CHECK(!day_patchy_claim(&d,TODAY,0,NULL) && !day_patchy_quest(&d,NULL));
    const size_t size = day_encode(&d,data), at = old-4;
    CHECK(old && size == old+13 && !memcmp(data+at,"PNOT",4) && get32(data+at+4) == 5);
    CHECK(!memcmp(data+at-30,prior+at-30,30)); // Original OUTF and PTCH, headers included.
    CHECK(day_decode(&back,data,size) && back.patchy.notice == PATCHY_ARRIVAL &&
          back.patchy.unannounced == d.patchy.unannounced);
    CHECK(day_encode(&back,bad) == size && !memcmp(data,bad,size));
    const struct { int stage, notice; uint32_t mask; } wrong[] = {
        {2,0,0}, {2,3,1}, {2,255,1}, {1,1,1}, {3,2,1}, {2,0,2}, {2,1,UINT32_MAX}
    };
    for (size_t i = 0; i < sizeof wrong/sizeof *wrong; ++i) {
        memcpy(bad,data,size);
        bad[at-6] = (uint8_t)wrong[i].stage;
        bad[at+8] = (uint8_t)wrong[i].notice;
        put32(bad+at+9,wrong[i].mask);
        sign(bad,size);
        CHECK(!day_decode(&back,bad,size));
    }
    memcpy(bad,data,size);
    bad[at-5] = 1;
    put32(bad+at-4,TODAY);
    sign(bad,size);
    CHECK(!day_decode(&back,bad,size)); // Cannot have opened a chest in the first arrival.
    memcpy(bad,data,size);
    put32(bad+at+4,4);
    sign(bad,size-1);
    CHECK(!day_decode(&back,bad,size-1));
    memcpy(bad,data,size);
    memcpy(bad+at-14,data+at,13);
    memcpy(bad+at-1,data+at-14,14);
    sign(bad,size);
    CHECK(!day_decode(&back,bad,size));
    d.patchy.notice = PATCHY_NO_NOTICE;
    d.patchy.unannounced = 0;
    CHECK(day_encode(&d,bad) == old && !memcmp(prior,bad,old));
}

// The last prize must fit even with every other part present. Both jobs can
// finish while the town is closed, but a full wallet leaves all rewards waiting.
static void busy_town(void)
{
    static uint8_t data[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    FirstDay d = critics_town(), back;
    d.sectors |= 1<<2;
    d.lots[SQUIDWARD_LOT] = (Cell){13,4};
    CHECK(outfit_earn(&d,OUTFIT_ABRASIVE) && outfit_wear(&d,SPONGEBOB,OUTFIT_ABRASIVE));
    CHECK(day_tuxedo_start(&d) && day_work_enter(&d,SQUIDWARD));
    CHECK(day_critic_start(&d) && day_critic_arrive(&d));
    CHECK(day_patchy_claim(&d,TODAY,2,NULL));
    CHECK(PRIZE_LIMIT == 256);
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(&d,i%2 ? BENCH : MAILBOX));
    CHECK(!prize_win(&d,BENCH));
    d.saved_at = 100;
    d.kitchen.coins = d.jelly = INT_MAX;
    const size_t size = day_encode(&d,data);
    CHECK(size && !memcmp(data,"BBF1",4));
    size_t at = 8+get32(data+4);
    CHECK(get32(data+at) == 5);
    at += 4;
    const struct { const char *tag; size_t bytes; } parts[] = {
        {"OUTF",8}, {"TUXE",8}, {"CRIT",16}, {"PRIZ",4+20*PRIZE_LIMIT}, {"PTCH",6}
    };
    for (int i = 0; i < 5; ++i) {
        CHECK(at+8+parts[i].bytes <= size && !memcmp(data+at,parts[i].tag,4));
        CHECK(get32(data+at+4) == parts[i].bytes);
        at += 8+parts[i].bytes;
    }
    CHECK(at+4 == size && day_decode(&back,data,size));
    CHECK(day_encode(&back,again) == size && !memcmp(again,data,size));
    CHECK(day_job(&back,SQUIDWARD).phase == WORK_INSIDE && day_job(&back,GENE).phase == WORK_OUTSIDE);
    CHECK(outfit_worn(&back,SPONGEBOB) == OUTFIT_ABRASIVE && back.patchy.taken == 4);
    CHECK(!memcmp(back.prizes,d.prizes,sizeof d.prizes));
    d.patchy.notice = PATCHY_THANKED;
    d.patchy.unannounced = 1u << OUTFIT_ABRASIVE;
    CHECK(day_encode(&d,again) == size+13 && size+13 <= DAY_SAVE_BYTES);
    CHECK(day_decode(&d,again,size+13) && d.patchy.notice == PATCHY_THANKED &&
          d.patchy.unannounced && prize_count(&d,-1) == PRIZE_LIMIT);

    // The same four-part town from before visits keeps its original bytes.
    const size_t prior = size-14;
    put32(data+8+get32(data+4),4);
    sign(data,prior);
    CHECK(day_decode(&d,data,prior) && !d.patchy.stage && prize_count(&d,-1) == PRIZE_LIMIT);
    CHECK(day_encode(&d,again) == prior && !memcmp(data,again,prior));

    day_elapsed(&back,back.saved_at+TUXEDO_TICKS);
    CHECK(day_job(&back,SQUIDWARD).phase == WORK_READY && day_job(&back,GENE).phase == WORK_READY);
    CHECK(!day_critic_claim(&back,NULL) && !day_tuxedo_claim(&back,NULL));
    CHECK(!day_patchy_quest(&back,NULL) && !day_patchy_claim(&back,TODAY,1,NULL));
    size_t full = day_encode(&back,data);
    CHECK(full && day_decode(&d,data,full) && d.jelly == INT_MAX && d.kitchen.coins == INT_MAX);
    CHECK(d.patchy.stage == PATCHY_VISITED && d.patchy.taken == 4 && !outfit_owned(&d,OUTFIT_TUXEDO));
    d.kitchen.coins = d.jelly = 0;
    CHECK(day_critic_claim(&d,NULL) && day_tuxedo_claim(&d,NULL));
    CHECK(day_patchy_quest(&d,NULL) && day_patchy_claim(&d,TODAY,1,NULL));
    CHECK(!day_critic_claim(&d,NULL) && !day_tuxedo_claim(&d,NULL));
    CHECK(!day_patchy_quest(&d,NULL) && !day_patchy_claim(&d,TODAY,1,NULL));
    CHECK(!memcmp(back.prizes,d.prizes,sizeof d.prizes) && day_valid(&d));
}

static const char *const slot[SAVE_COUNT] = {"patchy-test.town1", "patchy-test.town2", "patchy-test.town3"};

static void save(const FirstDay *d, bool creating)
{
    for (int i = 0; i < SAVE_COUNT; ++i) CHECK(day_save_slot(&d[i],slot[i],creating));
}

static void load(FirstDay *d)
{
    memset(d,0,SAVE_COUNT*sizeof *d);
    for (int i = 0; i < SAVE_COUNT; ++i) CHECK(day_read_file(&d[i],slot[i]) == STORY_SAVED);
}

static void clear_slots(void)
{
    static const char *const lock[SAVE_COUNT] = {"patchy-test.town1.lck", "patchy-test.town2.lck", "patchy-test.town3.lck"};
    for (int i = 0; i < SAVE_COUNT; ++i) {
        remove(slot[i]);
        remove(lock[i]);
    }
}

static void slots(void)
{
    FirstDay d[SAVE_COUNT] = {visited(), visited(), visited()};
    clear_slots();
    CHECK(day_patchy_claim(&d[0],TODAY,0,NULL) && day_patchy_claim(&d[0],TODAY,2,NULL));
    save(d,true);
    load(d);
    CHECK(patchy_chests(&d[0],TODAY) == 2 && patchy_chests(&d[1],TODAY) == ALL && patchy_chests(&d[2],TODAY) == ALL);
    CHECK(!day_patchy_claim(&d[0],TODAY,0,NULL) && day_patchy_claim(&d[1],TODAY,0,NULL));

    // The reward: one slot after the other, and never twice, however often they're loaded.
    for (int paid = 0; paid <= SAVE_COUNT; ++paid) {
        for (int again = 0; again < 2; ++again) {
            save(d,false);
            load(d);
            for (int i = 0; i < SAVE_COUNT; ++i) {
                FirstDay copy = d[i];
                CHECK(day_patchy_quest(&copy,NULL) == (i >= paid));
            }
        }
        if (paid < SAVE_COUNT) CHECK(day_patchy_quest(&d[paid],NULL));
    }
    const FirstDay fresh = grown();
    for (int i = 0; i < SAVE_COUNT; ++i) CHECK(d[i].jelly == fresh.jelly+10 && d[i].kitchen.xp == fresh.kitchen.xp+25);
    clear_slots();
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
    quest();
    chests();
    contents();
    saves();
    notices();
    busy_town();
    slots();
    map();
    walks();
    places();
    puts("What a town keeps of its visits, and the map of the other one, passed.");
    return 0;
}
