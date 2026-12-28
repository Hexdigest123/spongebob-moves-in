/* Definition checks and the jobs and rides that can outlive a scene. */
#include "core/day_codec.h"
#include "core/rides.h"
#include "core/season.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { APRIL = 2, MAY = 3, LAUNCH = 4, FIRST = 20270401, NEXT = 20270501 };
static const SeasonTask jobs[96] = {
    [94] = {.who=SPONGEBOB,.seconds=60,.reward={7,1,0}},
    [95] = {.who=SPONGEBOB,.seconds=60,.reward={7,1,0}}
};
static SeasonGoal april[] = {
    {.type=GOAL_TASKS,.tasks={96}},
    {.type=GOAL_DATE,.date=402},
    {.type=GOAL_TASKS,.tasks={96},.reward={71,0,0}},
    {.type=GOAL_WOOD,.amount=1}
};
static SeasonGoal launch[] = {
    {.type=GOAL_PLACE}, {.type=GOAL_LAUNCH,.reward={10,0,0}}
};
static const SeasonReward wheel = {.count=1,.ride=FERRIS_WHEEL+1,.coins=3600};
static const SeasonReward coaster = {.count=1,.ride=ROLLERCOASTER+1,.coins=4000};
const SeasonDef season_defs[SEASON_COUNT] = {
    [SEASON_WINTER] = {.name="Winter",.opens=1201,.closes=106,.resident=SPONGEBOB},
    [APRIL] = {.name="April",.opens=401,.closes=430,.resident=SPONGEBOB,
               .tasks=jobs,.task_count=96,.goals=april,.goal_count=4},
    [MAY] = {.name="May",.opens=501,.closes=531,.resident=SPONGEBOB,
             .rewards=&wheel,.reward_count=1},
    [LAUNCH] = {.name="Launch",.opens=701,.closes=731,.resident=SPONGEBOB,
                .goals=launch,.goal_count=2,.prop=BOTTLE_SHOOTER,.load_seconds=600,
                .load_limit=8,.load_reward={6,1,0},.rewards=&coaster,.reward_count=1},
    [SEASON_GAMES] = {.rewards=&coaster,.reward_count=1} // Unnamed.
};

static FirstDay day;
static uint8_t bytes[DAY_SAVE_BYTES];

static void town(void)
{
    day_init(&day);
    day.lots[PINEAPPLE_LOT] = (Cell){11,21};
    day.kitchen.xp = 900000;
}

static size_t reload(void)
{
    static uint8_t copy[DAY_SAVE_BYTES];
    FirstDay back;
    size_t n = day_encode(&day,bytes);
    CHECK(n && day_decode(&back,bytes,n));
    CHECK(day_encode(&back,copy) == n && !memcmp(copy,bytes,n));
    day = back;
    return n;
}

static void rejected(int id, int date)
{
    town();
    day.season.id = id;
    day.season.opened = date;
    CHECK(!season_def(&day) && !day_valid(&day) && !day_encode(&day,bytes));
    town();
    CHECK(season_date(&day,date) == SEASON_SAME && !day.season.id);
    reload();
}

static void definitions(void)
{
    rejected(APRIL,FIRST); // 96, April 2, 96
    // A date after the second assignment can stop at an unplaced site.
    april[1] = (SeasonGoal){.type=GOAL_PLACE};
    april[3] = (SeasonGoal){.type=GOAL_DATE,.date=402};
    rejected(APRIL,FIRST);
    april[1] = april[3];
    april[3] = (SeasonGoal){.type=GOAL_WOOD,.amount=1};
    april[2] = (SeasonGoal){.type=GOAL_TASKS,.tasks={95,96},.reward={71,0,0}};
    rejected(APRIL,FIRST);
    april[2].tasks[1] = 0;
    rejected(LAUNCH,20270701);
    launch[1].reward = (Payout){0,1,0};
    rejected(LAUNCH,20270701);
    launch[1].reward = (Payout){0,0,1};
    rejected(LAUNCH,20270701);
    launch[1].reward = (Payout){10,0,0};
}

static void assign(bool ready)
{
    town();
    CHECK(season_date(&day,FIRST) == SEASON_STARTED && day.season.id == APRIL);
    season_told(&day);
    CHECK(season_task_start(&day,95) && day.season.jobs[0].task == 96);
    if (ready) CHECK(season_run(&day,60*SIM_HZ));
    reload();
}

static void manual(bool ready)
{
    assign(ready);
    CHECK(season_date(&day,FIRST+1) == SEASON_SAME && day.season.goal == 2);
    reload(); // The second scene has not been shown.
    CHECK(season_untold(&day) && day.season.jobs[0].task == 96);
    CHECK(day_job(&day,SPONGEBOB).phase == (ready ? WORK_READY : WORK_OUTSIDE));
    season_told(&day);
    reload();
    if (!ready) CHECK(season_run(&day,60*SIM_HZ));
    int coins = day.kitchen.coins;
    CHECK(season_task_claim(&day,SPONGEBOB,NULL));
    reload();
    CHECK(day.kitchen.coins == coins+7 && day.season.goal == 2 && !day.season.done);
    CHECK(!season_task_claim(&day,SPONGEBOB,NULL) && !season_task_start(&day,95));
    CHECK(season_task_start(&day,94) && season_run(&day,60*SIM_HZ));
    CHECK(season_task_claim(&day,SPONGEBOB,NULL) && day.season.goal == 3);
    CHECK(day.kitchen.coins == coins+7+78);
    reload();
}

static void automatic(bool ready)
{
    assign(ready);
    day.kitchen.coins = INT_MAX;
    CHECK(season_date(&day,NEXT) == SEASON_ENDED);
    CHECK(day.season.goal == 2 && !day.season.told && !day.season.done);
    reload();
    CHECK(season_date(&day,NEXT) == SEASON_STARTED && day.season.id == MAY);
    size_t n = reload();
    CHECK(bytes[n-5] == APRIL && bytes[n-6] == 159);
    uint32_t *due = day.season.owed[APRIL];
    for (int i = 0; i < SEASON_DUES; ++i) CHECK(due[i] == (i == 159));
    day.kitchen.coins -= 6;
    CHECK(season_date(&day,NEXT) == SEASON_SAME && due[159] && !due[66]);
    CHECK(day.kitchen.coins == INT_MAX-6 && day.kitchen.xp == 900000);
    reload();
    --day.kitchen.coins;
    for (int i = 0; i < 3; ++i) {
        CHECK(season_date(&day,NEXT) == SEASON_SAME && !due[159] && !due[66]);
        CHECK(day.kitchen.coins == INT_MAX && day.kitchen.xp == 900001);
        reload();
    }
}

static void rides(void)
{
    town();
    CHECK(season_date(&day,NEXT) == SEASON_STARTED);
    season_earn(&day,1);
    CHECK(season_claim(&day,0) && day.season_kept.rides == 1);
    reload();
    CHECK(season_date(&day,20271201) == SEASON_ENDED);
    reload();
    CHECK(season_date(&day,20271201) == SEASON_STARTED && day.season.id == SEASON_WINTER);
    size_t n = reload();
    CHECK(day.season_kept.rides == 1 && n >= 24 && !memcmp(bytes+n-24,"CARN",4));
    // Neither an invalid definition nor an unnamed one can supply the coaster.
    for (int mask = 2; mask <= 3; ++mask) {
        bytes[n-12] = mask;
        uint32_t hash = 2166136261u;
        for (size_t i = 0; i < n-4; ++i) hash = (hash ^ bytes[i])*16777619u;
        for (int i = 0; i < 4; ++i) bytes[n-4+i] = (uint8_t)(hash >> (8*i));
        FirstDay keep;
        memcpy(&keep,&day,sizeof day);
        CHECK(!day_decode(&day,bytes,n) && !memcmp(&day,&keep,sizeof day));
    }
    CHECK(season_date(&day,20280501) == SEASON_ENDED);
    CHECK(season_date(&day,20280501) == SEASON_STARTED);
    season_earn(&day,1);
    int coins = day.kitchen.coins;
    CHECK(season_claim(&day,0) && day.kitchen.coins == coins+3600);
    reload();
}

int main(void)
{
    definitions();
    manual(false);
    manual(true);
    automatic(false);
    automatic(true);
    rides();
    return 0;
}
