#include "core/quests.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void money_count(void)
{
    FirstDay d;
    day_init(&d);
    CHECK(quests_valid(&d) && !quests_valid(NULL));
    CHECK(!day_quest_claim(NULL,0,NULL));
    CHECK(!day_quest_claim(&d,INT_MIN,NULL) && !day_quest_claim(&d,INT_MAX,NULL));
    CHECK(quest_current(&d,-1) == -1 && quest_current(&d,QUEST_CHAINS) == -1);
    for (int id = 0; id < QUEST_COUNT; ++id) CHECK(!day_quest_claim(&d,id,NULL));

    Town town;
    d.kitchen.coins = 10000;
    CHECK(day_town(&d,&town));
    CHECK(day_build(&d,&town,(Object){PINEAPPLE,11,22}));
    CHECK(day_build(&d,&town,(Object){lot_kinds[POSTER_LOT],20,22}));
    CHECK(day_work_start(&d,KRABS) && day_work_enter(&d,KRABS));
    CHECK(work_step(&d,COUNT_TICKS));
    int id = quest_current(&d,1);
    CHECK(day_quest_claim(&d,id,NULL) && !day_quest_claim(&d,id,NULL));
    CHECK(!day_quest_claim(&d,id+1,NULL)); // Finished but not collected.
    CHECK(day_work_claim(&d,KRABS,NULL));
    CHECK(!day_quest_claim(&d,id+2,NULL));
    int coins = d.kitchen.coins, xp = d.kitchen.xp;
    Payout paid = {1,2,3};
    d.kitchen.coins = INT_MAX;
    CHECK(!day_quest_claim(&d,id+1,&paid) && d.kitchen.xp == xp);
    d.kitchen.coins = coins;
    d.kitchen.xp = INT_MAX;
    CHECK(!day_quest_claim(&d,id+1,&paid) && d.kitchen.coins == coins);
    CHECK(paid.coins == 1 && paid.xp == 2 && paid.jelly == 3);
    d.kitchen.xp = xp;
    CHECK(day_quest_claim(&d,id+1,&paid) && paid.coins > 0 && paid.xp > 0 && !paid.jelly);
    CHECK(d.kitchen.coins == coins+paid.coins && d.kitchen.xp == xp+paid.xp);
    CHECK(day_valid(&d) && quests_valid(&d));
    d.kitchen.coins = 0;
    CHECK(quests_valid(&d));
    d.work_done[KRABS] = 0;
    CHECK(!quests_valid(&d));
}

static void chains(void)
{
    FirstDay d;
    day_init(&d);
    // Isolate milestone checks from placement geometry and recipe timers.
    for (int i = 0; i < LOT_COUNT; ++i) d.lots[i] = (Cell){i,10};
    for (int i = 0; i < RESIDENT_COUNT; ++i) d.wishes[i].served = 3;
    d.sectors |= (1<<1) | (1<<2);
    d.kitchen.xp = 800;
    d.fishing_done = 5;
    d.work_done[KRABS] = 3;
    d.work_done[SPONGEBOB] = 1;
    d.jelly_toast_made = 1;
    for (int chain = QUEST_CHAINS-1; chain >= 0; --chain) {
        int first = chain*QUEST_STEPS;
        CHECK(!day_quest_claim(&d,first+1,NULL));
        for (int id = first; id < first+QUEST_STEPS; ++id) {
            CHECK(quest_current(&d,chain) == id);
            int coins = d.kitchen.coins, xp = d.kitchen.xp, jelly = d.jelly;
            int step = id-first;
            if (step == 2) {
                d.jelly = INT_MAX;
                CHECK(!day_quest_claim(&d,id,NULL) && quest_current(&d,chain) == id);
                CHECK(d.kitchen.coins == coins && d.kitchen.xp == xp && d.jelly == INT_MAX);
                d.jelly = jelly;
            }
            Payout paid;
            CHECK(day_quest_claim(&d,id,&paid) && quests_valid(&d));
            CHECK(!day_quest_claim(&d,id,NULL));
            CHECK(paid.coins == (25 << step) && paid.xp == (step == 0 ? 10 : step == 1 ? 15 : 25));
            bool level_six = xp < 1150 && xp+paid.xp >= 1150;
            CHECK(paid.jelly == (step == 2) && d.jelly == jelly+paid.jelly+5*level_six);
            CHECK(d.kitchen.coins == coins+paid.coins+250*level_six && d.kitchen.xp == xp+paid.xp);
        }
        CHECK(quest_current(&d,chain) == -1);
    }
    CHECK(d.quests == (1<<QUEST_COUNT)-1);
    FirstDay bad = d;
    bad.quests |= 1<<QUEST_COUNT;
    CHECK(!quests_valid(&bad));
    bad.quests = -1;
    CHECK(!quests_valid(&bad));
    bad.quests = d.quests & ~1;
    CHECK(!quests_valid(&bad));
    bad = d;
    bad.fishing_done = 4;
    CHECK(!quests_valid(&bad));
    bad = d;
    bad.wishes[JUDY].served = 1;
    CHECK(!quests_valid(&bad));
    bad = d;
    bad.lots[JUICE_LOT] = (Cell){-1,-1};
    CHECK(!quests_valid(&bad));
    bad = d;
    bad.jelly_toast_made = 0;
    CHECK(!quests_valid(&bad));
}

static void bakery(void)
{
    FirstDay d;
    day_init(&d);
    CHECK(QUEST_COUNT == 27 && BAKERY_FIRST == 27 && BAKERY_STEPS == 5);
    CHECK(bakery_current(NULL) == -1 && !bakery_ready(NULL,0));
    CHECK(!bakery_ready(&d,-1) && !bakery_ready(&d,BAKERY_STEPS));
    CHECK(!day_quest_claim(&d,BAKERY_FIRST+BAKERY_STEPS,NULL));
    d.lots[DAVE_LOT] = (Cell){10,10};
    d.lots[BAKERY_LOT] = (Cell){12,10};
    CHECK(!bakery_ready(&d,0));
    d.lots[BAKERY_LOT] = (Cell){-1,-1};
    d.wishes[DAVE].served = 1;
    CHECK(!day_quest_claim(&d,BAKERY_FIRST,NULL));
    CHECK(day_quest_claim(&d,0,NULL));
    d.lots[BAKERY_LOT] = (Cell){12,10};
    CHECK(bakery_ready(&d,0));

    // Finish production before opening the journal; no stock needs to remain.
    d.learned[0] = 93;
    d.croutons_made = 3;
    d.learned[1] = 31;
    CHECK(bakery_goal_met(&d,3) && !bakery_ready(&d,3));
    d.salads_made = 1;
    d.kitchen.xp = 100;
    const int coins[] = {25,25,50,50,100};
    for (int step = 0; step < BAKERY_STEPS; ++step) {
        int id = BAKERY_FIRST+step;
        CHECK(bakery_current(&d) == step && bakery_ready(&d,step));
        CHECK(!day_quest_claim(&d,id+1,NULL));
        int before = d.kitchen.coins, xp = d.kitchen.xp, jelly = d.jelly;
        Payout paid = {1,2,3};
        if (step == 4) {
            d.jelly = INT_MAX;
            CHECK(!day_quest_claim(&d,id,&paid) && bakery_ready(&d,step));
            CHECK(paid.coins == 1 && paid.xp == 2 && paid.jelly == 3);
            CHECK(d.kitchen.coins == before && d.kitchen.xp == xp);
            d.jelly = jelly;
        }
        CHECK(day_quest_claim(&d,id,&paid) && quests_valid(&d));
        CHECK(paid.coins == coins[step] && paid.xp == 10+5*step && paid.jelly == (step == 4));
        CHECK(d.kitchen.xp == xp+paid.xp && d.quests == 1);
        CHECK(d.kitchen.coins == before+paid.coins+115*(step == 3));
        CHECK(d.jelly == jelly+paid.jelly+10*(step == 3));
        CHECK(!bakery_ready(&d,step) && !day_quest_claim(&d,id,NULL));
    }
    CHECK(bakery_current(&d) == -1 && d.extra_quests == 31);
    d.kitchen.xp = 109; // Original Dave claim plus all five bakery steps require 110.
    CHECK(!quests_valid(&d));
    d.kitchen.xp = 110;
    CHECK(quests_valid(&d));
    int *required[] = {&d.learned[0], &d.croutons_made, &d.learned[1], &d.salads_made};
    for (int i = 0; i < 4; ++i) {
        int saved = *required[i];
        *required[i] = 0;
        CHECK(!quests_valid(&d));
        *required[i] = saved;
    }
    d.extra_quests = 5;
    CHECK(!quests_valid(&d));
    d.extra_quests = 1 << BAKERY_STEPS;
    CHECK(!quests_valid(&d));
    d.extra_quests = -1;
    CHECK(!quests_valid(&d));
}

int main(void)
{
    money_count();
    chains();
    bakery();
    return 0;
}
