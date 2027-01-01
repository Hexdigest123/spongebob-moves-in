/* HEX-791: fixed payload and refusal boundaries. The paired playthroughs are
 * in toy_quests_test.c; no live Story part is registered for this trial. */
#include "core/toy_progress.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(1); \
} } while (0)

// Seed 165, serving 25: stored Salt, ready Peanuts and a full jelly wallet.
static const ToyQuests held = {
    .opened=20261201, .goal=2092, .phase=TOY_ACTIVE, .earned=3, .paid=3,
    .owned=31, .placed=27, .built=31,
    .kitchen={
        .random=805477909, .serial=364, .learned=511, .misses=2, .wave=2,
        .batch={[TOY_CAFE]={9008,900}, [TOY_SEED]={9115,0}, [TOY_TREE]={10010,0}},
        .stock={[4]=1, [29]=3}, .fruit={7,0},
        .owed_dish=9103, .owed_unit=3047, .owed_recipe=9127, .owed_bonus=4
    }
};
static const uint8_t expected[112] = {
    1, 0x51,0x29,0x35,1, 0x2c,8,0,0,
    [13]=31, [15]=27, [17]=31, [21]=1, [24]=3,3,
    [27]=0x15,0x9e,2,0x30, 0x6c,1,0,0,
    [39]=0x30,0x23,0x84,3, 0x9b,0x23,0,0, [59]=0x1a,0x27,
    [67]=0xff,1, 0x8f,0x23, 0xe7,0x0b, 0xa7,0x23, 4,
    [80]=1, [105]=3, [107]=7,0,2,2,0
};

static void refuse(const uint8_t *data, size_t size)
{
    ToyQuests live = held;
    live.revision = 950;
    live.readiness = 9;
    live.date = 20270106;
    live.gates = 7;
    uint8_t before[sizeof live];
    memcpy(before,&live,sizeof live);
    CHECK(!toy_progress_read(&live,data,size));
    CHECK(!memcmp(before,&live,sizeof live));
}

static void bounds(void)
{
    uint8_t guard[TOY_PROGRESS_BYTES+2], before[sizeof guard];
    memset(guard,0xa5,sizeof guard);
    memcpy(before,guard,sizeof guard);
    CHECK(TOY_PROGRESS_BYTES == sizeof expected);
    ToyQuests fresh = {0};
    CHECK(!toy_progress_write(&fresh,NULL,0));
    CHECK(!toy_progress_write(&fresh,guard,sizeof guard));
    fresh.kitchen.stock[0] = 1;
    CHECK(toy_progress_write(&fresh,guard,sizeof guard) == SIZE_MAX);
    CHECK(toy_progress_write(NULL,guard,sizeof guard) == SIZE_MAX);
    CHECK(toy_progress_write(&held,NULL,sizeof guard) == SIZE_MAX);
    CHECK(!memcmp(guard,before,sizeof guard));
    CHECK(!toy_progress_read(NULL,expected,sizeof expected));
    refuse(NULL,0);
    refuse(NULL,sizeof expected);
    refuse(guard,sizeof guard);
    refuse(expected,SIZE_MAX);
    for (size_t n = 0; n < sizeof expected; ++n) {
        CHECK(toy_progress_write(&held,guard+1,n) == SIZE_MAX);
        CHECK(!memcmp(guard,before,sizeof guard));
        refuse(expected,n);
    }
    CHECK(toy_progress_write(&held,guard+1,sizeof guard-1) == sizeof expected);
    CHECK(guard[0] == 0xa5 && guard[sizeof guard-1] == 0xa5);
    CHECK(!memcmp(guard+1,expected,sizeof expected));
    refuse(guard+1,sizeof guard-1);
    refuse((const uint8_t[TOY_PROGRESS_BYTES]){1},TOY_PROGRESS_BYTES); // Omitted, never present.
}

static void damage(void)
{
    static const struct { int offset; uint8_t value; } cases[] = {
        {0,0}, {0,2}, {4,128}, {5,0}, {8,128}, {9,1}, {11,1},   // version, year, goal, pages
        {14,8}, {15,31+32}, {15,26}, {17,30}, {19,1},           // site masks and construction
        {21,0}, {21,4}, {21,6}, {22,151}, {23,1}, {24,7}, {25,4}, {26,4},
        {37,1}, {39,0}, {41,0x85}, {43,0x30}, {59,0},           // idle, running and plant slots
        {68,8}, {69,0}, {71,0}, {73,0x94}, {75,0}, {75,6},     // discoveries and pending result
        {76,255}, {80,0}, {104,1}, {107,5}, {108,3}, {109,3}, {110,1}, {111,32}
    };
    uint8_t data[TOY_PROGRESS_BYTES];
    for (size_t i = 0; i < sizeof cases/sizeof *cases; ++i) {
        memcpy(data,expected,sizeof data);
        data[cases[i].offset] = cases[i].value;
        refuse(data,sizeof data);
    }
    memcpy(data,expected,sizeof data);
    data[73] = data[74] = 0; // A third draw must have a result.
    refuse(data,sizeof data);
    ToyQuests bad = held;
    bad.kitchen.owed_recipe = 0;
    CHECK(!toy_quests_valid(&bad));
    memcpy(data,expected,sizeof data);
    CHECK(toy_progress_write(&bad,data,sizeof data) == SIZE_MAX);
    CHECK(!memcmp(expected,data,sizeof data));
}

static void inserted_goals(void)
{
    ToyQuests q = {
        .opened=20261201, .goal=2080999, .line=654, .reading=771, .phase=TOY_TIMEOUT,
        .owned=31, .placed=31, .built=31, .earned=1, .paid=1,
        .kitchen={.random=2667813775u, .serial=20, .batch={[TOY_TREE]={10010,54000}},
                  .fruit={7,0}, .stock={[29]=6}}
    };
    uint8_t data[TOY_PROGRESS_BYTES];
    CHECK(toy_progress_write(&q,data,sizeof data) == sizeof data);
    const uint8_t roast[] = {0xe7,0xc0,0x1f,0, 0x8e,2, 3,3};
    CHECK(!memcmp(data+5,roast,sizeof roast));
    ToyQuests next = {0};
    CHECK(toy_progress_read(&next,data,sizeof data));
    CHECK(next.goal == 2080999 && next.line == 654 && next.reading == 771);
    ++data[9]; // The middle of an exchange cannot be waiting behind 771.
    refuse(data,sizeof data);

    q.goal = 2092111;
    q.line = q.reading = 0;
    q.phase = TOY_ACTIVE;
    q.earned = q.paid = 3;
    q.kitchen.learned = TOY_ALL;
    q.kitchen.wave = 2;
    q.kitchen.batch[TOY_TREE].ticks = 0;
    q.kitchen.stock[29] = 3;
    q.kitchen.serial = 396;
    q.kitchen.random = 3545595154u;
    CHECK(toy_progress_write(&q,data,sizeof data) == sizeof data);
    const uint8_t bush[] = {0x4f,0xec,0x1f,0, 0,0, 0,0};
    CHECK(!memcmp(data+5,bush,sizeof bush));
    CHECK(toy_progress_read(&next,data,sizeof data));
    CHECK(next.goal == 2092111 && !next.line && !next.reading);
}

static void resume(void)
{
    ToyQuests live = {.revision=400, .date=20270106, .gates=95, .readiness=7,
                      .chase=TOY_TAPPED, .target=TOY_DOLL};
    CHECK(toy_progress_read(&live,expected,sizeof expected));
    CHECK(live.revision == 401 && !live.date && !live.gates && !live.readiness);
    CHECK(!live.target && live.chase == TOY_HIDDEN && toy_quests_valid(&live));
    CHECK(live.opened == 20261201 && live.goal == 2092 && live.paid == 3 && !live.given);
    CHECK(live.kitchen.random == held.kitchen.random && live.kitchen.serial == 364);
    CHECK(live.kitchen.owed_recipe == 9127 && live.kitchen.owed_bonus == 4);
    ToyPendingOrders p;
    CHECK(!toy_orders_finished(&live,&p) && p.batches == 6 && p.ready == 4 && p.stored == 2);
    CHECK(p.delivery == 9103 && p.recipient == 3047);

    // Distinct values exercise every stock byte, including the two harvests.
    ToyQuests all = {
        .opened=20261201, .goal=2102, .phase=TOY_ACTIVE, .earned=3, .paid=1, .given=2,
        .owned=2047, .placed=2047, .built=2047, .chase=TOY_TAPPED, .target=TOY_DOLL,
        .kitchen={.random=0xfedcba98u, .serial=UINT32_MAX, .wave=2, .learned=TOY_ALL,
                  .batch={[TOY_TREE]={10010,54000}, [TOY_BUSH]={10011,1}}, .fruit={9,4}}
    };
    for (int i = 0; i < TOY_PRODUCTS; ++i) all.kitchen.stock[i] = 255-i;
    uint8_t data[TOY_PROGRESS_BYTES];
    CHECK(toy_progress_write(&all,data,sizeof data) == sizeof data);
    CHECK(toy_progress_read(&live,data,sizeof data) && live.revision == 402);
    CHECK(live.chase == TOY_HIDDEN && !live.target && live.given == 2 && live.paid == 1);
    CHECK(live.kitchen.random == 0xfedcba98u && live.kitchen.serial == UINT32_MAX);
    CHECK(live.kitchen.batch[TOY_TREE].ticks == 54000 && live.kitchen.batch[TOY_BUSH].ticks == 1);
    for (int i = 0; i < TOY_PRODUCTS; ++i) {
        int did = !i ? 9008 : i < 29 ? 9099+i : 10010+i-29;
        CHECK(data[76+i] == 255-i && toy_stock(&live.kitchen,did) == 255-i);
    }
}

int main(void)
{
    bounds();
    damage();
    inserted_goals();
    resume();
    return 0;
}
