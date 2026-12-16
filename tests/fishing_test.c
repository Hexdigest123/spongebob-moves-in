#include "core/day.h"
#include "core/elapsed.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static FirstDay open_store(void)
{
    FirstDay d;
    day_init(&d);
    CHECK(fishing_valid(&d) && !d.fishing_seed);
    d.lots[PINEAPPLE_LOT] = (Cell){13,21};
    d.harvests = 3;
    d.lots[DAVE_LOT] = (Cell){20,21};
    d.wishes[DAVE].served = 1;
    d.lots[BAKERY_LOT] = (Cell){20,9};
    d.sectors |= 1 << 1;
    CHECK(day_clear(&d, (Cell){10,2}, 0));
    d.lots[PATRICK_LOT] = (Cell){10,4};
    CHECK(!day_unlocked(&d, NET_LOT));
    d.lots[SQUIDWARD_LOT] = (Cell){13,4};
    CHECK(day_unlocked(&d, NET_LOT) && !day_fish_start(&d, SPONGEBOB, false));
    Town town;
    d.kitchen.coins = NET_PRICE;
    CHECK(day_valid(&d) && day_town(&d, &town));
    unsigned random = d.random;
    CHECK(day_build(&d, &town, (Object){NET_STORE,10,9}));
    CHECK(!d.kitchen.coins && d.random == random && d.fishing_seed > 0 && day_valid(&d));
    return d;
}

static void solos(FirstDay d)
{
    int seed = d.fishing_seed;
    CHECK(!day_fish_start(&d, INT_MIN, true) && day_trip(&d, INT_MAX) == -1);
    CHECK(!day_fish_start(&d, SQUIDWARD, false));
    d.visits[PATRICK] = VISIT_TICKS;
    CHECK(!day_fish_start(&d, SPONGEBOB, true) && !day_fish_start(&d, PATRICK, false));
    CHECK(d.fishing_seed == seed && day_fish_start(&d, SPONGEBOB, false));
    CHECK(day_trip(&d, SPONGEBOB) == 0 && day_trip(&d, PATRICK) == -1);
    CHECK(!fishing_step(&d, INT_MIN) && !fishing_step(&d, 0));
    CHECK(d.trips[0].ticks == 120 * SIM_HZ && !day_step(&d, 1));
    d.visits[PATRICK] = 0;
    CHECK(!day_fish_start(&d, PATRICK, true) && day_fish_start(&d, PATRICK, false));
    CHECK(day_trip(&d, PATRICK) == 1 && day_valid(&d));
    seed = d.fishing_seed;
    CHECK(!day_step(&d, FISH_TICKS - 2) && !day_fish_claim(&d, SPONGEBOB, NULL));
    CHECK(day_step(&d, 1) && !d.trips[0].ticks && d.trips[1].ticks == 1);
    CHECK(!day_fish_claim(&d, PATRICK, NULL) && !day_fish_start(&d, SPONGEBOB, false));
    CHECK(fishing_step(&d, INT_MAX) && !fishing_step(&d, INT_MAX));
    CHECK(d.jelly == 10 && d.fishing_seed == seed && day_valid(&d));
    int jars = day_fish_yield(&d.trips[0]) + day_fish_yield(&d.trips[1]);
    CHECK(day_fish_claim(&d, PATRICK, NULL) && !day_fish_claim(&d, PATRICK, NULL));
    CHECK(day_trip(&d, SPONGEBOB) == 0 && day_fish_claim(&d, SPONGEBOB, NULL));
    CHECK(d.jelly == 10 + jars && day_valid(&d));
    CHECK(!day_fish_start(&d, SPONGEBOB, false) && !day_fish_start(&d, PATRICK, false));
    CHECK(d.fishing_seed == seed && day_fish_start(&d, PATRICK, true));
    CHECK(day_valid(&d));
}

static void together(FirstDay d)
{
    d.rent = 1;
    CHECK(day_fish_start(&d, PATRICK, true));
    CHECK(day_trip(&d, SPONGEBOB) == 1 && day_trip(&d, PATRICK) == 1);
    CHECK(!day_fish_start(&d, SPONGEBOB, false) && !day_fish_start(&d, PATRICK, true));
    CHECK(day_step(&d, 1) && d.visits[SPONGEBOB] == -1 && day_valid(&d));
    CHECK(day_step(&d, FISH_TICKS) && !day_step(&d, 1) && day_valid(&d));
    CHECK(!day_fish_start(&d, SPONGEBOB, true) && !day_fish_claim(&d, DAVE, NULL));
    int jars = day_fish_yield(&d.trips[1]);
    CHECK(jars == 3 || jars == 5);
    d.jelly = INT_MAX - jars + 1;
    Payout paid = {1,2,3};
    CHECK(!day_fish_claim(&d, SPONGEBOB, &paid) && paid.coins == 1);
    CHECK(d.jelly == INT_MAX - jars + 1 && day_trip(&d, PATRICK) == 1);
    --d.jelly;
    d.kitchen.xp = INT_MAX-3;
    CHECK(!day_fish_claim(&d,PATRICK,&paid) && paid.xp == 2);
    CHECK(d.jelly == INT_MAX-jars && !d.fishing_done && day_trip(&d,SPONGEBOB) == 1);
    --d.kitchen.xp;
    CHECK(day_fish_claim(&d, SPONGEBOB, &paid) && !day_fish_claim(&d, PATRICK, NULL));
    CHECK(!paid.coins && paid.xp == 4 && paid.jelly == jars && d.jelly == INT_MAX);
    CHECK(d.kitchen.xp == INT_MAX && d.fishing_done == 1);
    CHECK(d.visits[SPONGEBOB] == -1 && day_valid(&d));
    CHECK(!day_fish_start(&d, SPONGEBOB, false));
    d.visits[SPONGEBOB] = 0;
    int seed = d.fishing_seed;
    day_step(&d, ACTIVITY_COOLDOWN_TICKS - 1);
    CHECK(!day_fish_start(&d, PATRICK, true) && !day_fish_start(&d, SPONGEBOB, true));
    CHECK(day_fish_cooldown(&d,SPONGEBOB,true,false) == 1 && d.fishing_seed == seed);
    day_step(&d,1);
    CHECK(day_fish_start(&d, SPONGEBOB, true));
}

static void integrity(FirstDay d)
{
    FirstDay bad = d;
    bad.lots[NET_LOT] = (Cell){-1,-1};
    CHECK(!fishing_valid(&bad));
    bad.fishing_seed = 0;
    bad.trips[0].members = 1 << SPONGEBOB;
    CHECK(!fishing_valid(&bad));
    for (int lot = PATRICK_LOT; lot <= SQUIDWARD_LOT; ++lot) {
        bad = d;
        bad.lots[lot] = (Cell){-1,-1};
        CHECK(!fishing_valid(&bad) && !day_fish_start(&bad, SPONGEBOB, false));
    }
    bad = d;
    bad.fishing_seed = 0;
    CHECK(!fishing_valid(&bad));
    bad.fishing_seed = -1;
    CHECK(!fishing_valid(&bad));
    int solo = 1 << SPONGEBOB;
    FishingTrip invalid[] = {
        {0,1,0,0,0}, {0,0,1,0,0}, {0,0,0,1,0}, {1 << PATRICK,0,0,0,0}, {solo | (1 << DAVE),0,0,0,0},
        {solo,-1,0,0,0}, {solo,FISH_TICKS+1,0,0,0}, {solo,0,-1,0,0}, {solo,0,JELLY_COUNT,0,0},
        {solo,0,JELLY_PINK,1,0}, {solo,0,JELLY_BLUE,2,0}, {solo,0,JELLY_GOLD,-1,0}
    };
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
        bad = d;
        bad.trips[0] = invalid[i];
        CHECK(!day_valid(&bad) && !day_fish_claim(&bad, SPONGEBOB, NULL));
    }
    CHECK(day_fish_start(&d, SPONGEBOB, true));
    d.trips[1].members = 1 << PATRICK;
    CHECK(!fishing_valid(&d));
    d.trips[1].members = 0;
    d.visits[PATRICK] = 1;
    CHECK(!fishing_valid(&d));
    CHECK(fishing_step(&d,FISH_TICKS));
    CHECK(day_valid(&d) && day_fish_claim(&d,PATRICK,NULL));
    CHECK(d.visits[PATRICK] == 1 && day_trip(&d,SPONGEBOB) == -1);
}

static void targets(FirstDay d)
{
    CHECK(!day_fields_target(&d, SPONGEBOB, false, 0));
    d.fishing_done = 1;
    d.lots[FIELDS_LOT] = (Cell){16,4};
    d.fishing_seed = 2; // The second draw is 14; seed 110 gives 15.
    CHECK(day_valid(&d));
    CHECK(!day_fields_target(&d, SPONGEBOB, false, -1));
    CHECK(!day_fields_target(&d, PATRICK, true, FIELD_SWIMMERS));
    CHECK(!day_fields_target(&d, PATRICK, true, INT_MAX));
    CHECK(!day_fields_target(&d, DAVE, false, 0) && d.fishing_seed == 2);

    FirstDay legacy = d;
    CHECK(day_fields_start(&legacy, SPONGEBOB, false));
    CHECK(!legacy.field_target[0] && legacy.fishing_seed == 4);
    for (int i = 0; i < FIELD_SWIMMERS; ++i) {
        int color = i == 2 ? JELLY_BLUE : i == 3 ? JELLY_GOLD : i == 7 ? JELLY_LILAC : JELLY_PINK;
        FirstDay solo = d;
        CHECK(day_fields_target(&solo, SPONGEBOB, false, i));
        CHECK(solo.field_target[0] == i + 1 && solo.trips[0].color == color);
        CHECK(solo.trips[0].caught == (color != JELLY_PINK) && solo.trips[0].ticks == FIELDS_TICKS);
        CHECK(solo.fishing_seed == legacy.fishing_seed && day_valid(&solo));
    }

    CHECK(day_fields_target(&d, SPONGEBOB, false, 2));
    CHECK(!day_fields_target(&d, PATRICK, false, 2) && d.fishing_seed == 4);
    CHECK(!fishing_step(&d, 1) && day_fields_target(&d, PATRICK, false, 9));
    CHECK(!fishing_step(&d, FIELDS_TICKS - 3 * SIM_HZ * 20));
    d.field_finish[0] = 3 * SIM_HZ;
    CHECK(!fishing_step(&d, 1) && d.field_finish[0] == 3 * SIM_HZ);
    int left = d.trips[0].ticks;
    day_production_step(&d, SIM_HZ, true);
    CHECK(d.trips[0].ticks == left - 20 * SIM_HZ && d.field_finish[0] == 2 * SIM_HZ);
    CHECK(!d.field_finish[1] && fishing_step(&d, d.trips[0].ticks));
    CHECK(!d.field_finish[0]);
    CHECK(!d.field_target[0] && d.field_target[1] == 10 && d.trips[1].ticks == 1);
    Payout paid;
    CHECK(day_fish_claim(&d, SPONGEBOB, &paid) && paid.jelly == 5 && paid.xp == 2);
    CHECK(fishing_step(&d, 1) && !d.field_target[1]);
    CHECK(day_fish_claim(&d, PATRICK, &paid) && paid.jelly == 3 && paid.xp == 2);
    CHECK(!day_fields_target(&d, SPONGEBOB, false, 2));
    d.fishing_seed = 110;
    CHECK(day_fields_target(&d, PATRICK, true, 3) && d.field_target[1] == 4);
    CHECK(!d.trips[1].caught && fishing_step(&d, FIELDS_TICKS));
    CHECK(day_fish_claim(&d, SPONGEBOB, &paid) && paid.jelly == 7 && paid.xp == 4);
    CHECK(day_fish_cooldown(&d, PATRICK, true, true) == ACTIVITY_COOLDOWN_TICKS);
    CHECK(day_fish_start(&d, PATRICK, true) && !d.field_target[1]);
    d.trips[1].color = JELLY_PINK;
    d.trips[1].caught = 0;
    d.field_target[1] = 1;
    CHECK(!fishing_valid(&d));
}

static void odds(FirstDay d)
{
    int weights[] = {950,30,15,5};
    unsigned n = 0;
    for (int c = 0; c < JELLY_COUNT; ++c)
        for (int j = 0; j < weights[c]; ++j) CHECK(jelly_palette(n++) == (JellyColor)c);

    int seen[JELLY_COUNT] = {0}, caught[JELLY_COUNT] = {0};
    unsigned random = d.random;
    int xp = d.kitchen.xp;
    d.fishing_seed = INT_MAX;
    FirstDay replay = d;
    CHECK(day_fish_start(&replay, PATRICK, true));
    d.rent = d.patrick_rent = 0; // No home visits during the long simulated fishing season.
    for (int i = 0; i < 500000; ++i) {
        bool group = i % 2;
        int seed = d.fishing_seed;
        JellyColor next = day_fish_color(&d);
        CHECK(d.fishing_seed == seed);
        CHECK(day_fish_start(&d, SPONGEBOB, group));
        FishingTrip t = d.trips[0];
        CHECK(t.color == (int)next);
        CHECK(fishing_valid(&d) && !day_fish_yield(&t));
        if (!i) CHECK(replay.trips[1].color == t.color && replay.trips[1].caught == t.caught &&
                      replay.fishing_seed == d.fishing_seed);
        ++seen[t.color];
        caught[t.color] += t.caught;
        CHECK(day_step(&d, FISH_TICKS));
        Payout paid;
        CHECK(day_fish_claim(&d, group ? PATRICK : SPONGEBOB, &paid));
        CHECK(paid.jelly == (group ? 3 : 1) + 2 * t.caught);
        CHECK(paid.xp == (group ? 4 : 2));
        xp += paid.xp;
    }
    // This season crosses every threshold. Only level rewards pay coins.
    CHECK(d.random == random && d.kitchen.xp == xp && d.kitchen.coins == 72065 && !caught[JELLY_PINK]);
    for (int c = 0; c < JELLY_COUNT; ++c) {
        int expected = weights[c] * 500;
        CHECK(abs(seen[c] - expected) < expected / 10);
        if (c != JELLY_PINK) CHECK(abs(100 * caught[c] - 15 * seen[c]) < 3 * seen[c]);
    }
}

int main(void)
{
    FirstDay d = open_store();
    solos(d);
    together(d);
    integrity(d);
    targets(d);
    odds(d);
    return 0;
}
