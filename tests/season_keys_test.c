/* Exercise both edges of each saved task range, with real automatic claims. */
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/season.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// Keep the expected wire values independent of the production mapping.
static const struct { int task, key; } edges[] = {
    {0,32}, {31,63}, {32,96}, {62,126}, {63,127}, {64,128}, {73,137}, {95,159}
};
#define TASK(i) [i] = {.who=SPONGEBOB,.seconds=60,.opens=1,.reward={(i)+1,0,0}}
static const SeasonTask tasks[96] = {
    TASK(0), TASK(31), TASK(32), TASK(62), TASK(63), TASK(64), TASK(73), TASK(95)
};
static const SeasonTask other[74] = {
    [73] = {.who=SPONGEBOB,.seconds=60,.opens=1,.reward={900,0,0}}
};
static const SeasonGoal goals[32] = {
    [0] = {.type=GOAL_WOOD,.amount=1,.reward={17,0,0}},
    [1] = {.type=GOAL_WOOD,.amount=5},
    [31] = {.type=GOAL_WOOD,.amount=1,.reward={19,0,0}}
};
const SeasonDef season_defs[SEASON_COUNT] = {
    [SEASON_CARNIVAL] = {
        .name="Long",.resident=SPONGEBOB,.opens=201,.closes=229,
        .tasks=tasks,.task_count=96,.goals=goals,.goal_count=32
    },
    [SEASON_WINTER] = {
        .name="Short",.resident=SPONGEBOB,.opens=1201,.closes=1231,
        .tasks=other,.task_count=74,.goals=goals,.goal_count=2
    },
    [SEASON_HALLOWEEN] = {.name="Too many goals",.goal_count=33},
    [SEASON_SWEETHEARTS] = {.name="Too many tasks",.task_count=97}
};

static FirstDay day;
static uint8_t bytes[DAY_SAVE_BYTES];

static size_t reload(void)
{
    static uint8_t copy[DAY_SAVE_BYTES];
    FirstDay back;
    size_t n = day_encode(&day,bytes);
    CHECK(n && day_decode(&back,bytes,n));
    CHECK(!memcmp(&day.season,&back.season,sizeof day.season));
    CHECK(day_encode(&back,copy) == n && !memcmp(copy,bytes,n));
    day = back;
    return n;
}

static void refuse(size_t n, int id, int key, int copies)
{
    uint8_t bad[DAY_SAVE_BYTES];
    memcpy(bad,bytes,n);
    bad[n-8] = (uint8_t)copies;
    bad[n-7] = (uint8_t)(copies >> 8);
    bad[n-6] = (uint8_t)key;
    bad[n-5] = (uint8_t)id;
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < n-4; ++i) hash = (hash ^ bad[i])*16777619u;
    for (int i = 0; i < 4; ++i) bad[n-4+i] = (uint8_t)(hash >> (8*i));
    FirstDay keep;
    strcpy(keep.name,"keep");
    CHECK(!day_decode(&keep,bad,n) && !strcmp(keep.name,"keep"));
}

static void start(int year, int task)
{
    CHECK(season_date(&day,year*10000+201) == SEASON_STARTED);
    season_told(&day);
    season_wood(&day,1);
    season_told(&day);
    CHECK(day.season.goal == 1 && !season_task_start(&day,96));
    CHECK(season_task_start(&day,task));
    CHECK(day.season.jobs[0].task == task+1);
}

static void town(void)
{
    day_init(&day);
    day.lots[PINEAPPLE_LOT] = (Cell){11,21};
}

static void automatic(int task, int key)
{
    town();
    start(1970,task);
    day.kitchen.coins = INT_MAX;
    reload();
    CHECK(season_date(&day,19700301) == SEASON_ENDED);
    CHECK(!season_task_claim(&day,SPONGEBOB,NULL));
    uint32_t *owed = day.season.owed[SEASON_CARNIVAL];
    owed[key] = 1;
    CHECK(!day_valid(&day)); // No job can have been auto-collected yet.
    owed[key] = 0;
    reload();
    CHECK(season_date(&day,19701201) == SEASON_STARTED);
    CHECK(day.season.id == SEASON_WINTER && owed[key] == 1);
    size_t n = reload();
    CHECK(n >= 8 && bytes[n-8] == 1 && !bytes[n-7] && bytes[n-6] == key && bytes[n-5] == SEASON_CARNIVAL);
    refuse(n,SEASON_CARNIVAL,key,2); // One source window so far.
    refuse(n,SEASON_CARNIVAL,160,1);
    refuse(n,SEASON_CARNIVAL,255,1);
    refuse(n,SEASON_CARNIVAL,62,1); // No payout at task 30.
    refuse(n,SEASON_CARNIVAL,65,1); // No payout at goal 1.
    refuse(n,SEASON_CARNIVAL,97,1); // No payout at task 33.
    refuse(n,SEASON_CARNIVAL,159,0); // A second count word is only for LOAD.
    refuse(n,SEASON_GAMES,key,1); // Absent table.
    day.kitchen.coins -= task+1;
    for (int i = 0; i < 2; ++i) {
        CHECK(season_date(&day,19701201) == SEASON_SAME);
        CHECK(!owed[key] && day.kitchen.coins == INT_MAX);
        reload();
    }
}

static void adjacent(void)
{
    town();
    CHECK(season_date(&day,19700201) == SEASON_STARTED);
    day.kitchen.coins = INT_MAX;
    day.season.goal = 31;
    season_told(&day);
    season_wood(&day,1);
    CHECK(season_date(&day,19700301) == SEASON_ENDED);
    uint32_t *owed = day.season.owed[SEASON_CARNIVAL];
    CHECK(day.season.goal == 32 && owed[95] == 1);
    size_t n = reload();
    refuse(n,SEASON_CARNIVAL,96,1);
    CHECK(season_date(&day,19720201) == SEASON_STARTED);
    owed[63] = owed[64] = owed[96] = 1;
    owed[159] = 2;
    day.season.owed[SEASON_WINTER][137] = 1;
    n = reload();
    day.kitchen.coins -= 32+17+19+33+96;
    CHECK(season_date(&day,19720202) == SEASON_SAME);
    CHECK(day.kitchen.coins == INT_MAX && owed[159] == 1 && day.season.owed[SEASON_WINTER][137] == 1);
    CHECK(!owed[63] && !owed[64] && !owed[95] && !owed[96]);
    reload();
    day.kitchen.coins = 0;
    CHECK(season_date(&day,19720202) == SEASON_SAME && day.kitchen.coins == 900+96);
    reload();
    CHECK(season_date(&day,19720202) == SEASON_SAME && day.kitchen.coins == 900+96);
    day.season.owed[SEASON_WINTER][137] = 1;
    n = reload();
    refuse(n,SEASON_WINTER,138,1); // Beyond the short table.
    refuse(n,SEASON_WINTER,95,1);
}

static void rewind_clock(void)
{
    town();
    start(2027,95);
    int64_t then = INT64_C(1801440000)*SIM_HZ;
    day.saved_at = then;
    day.saved_fast = true;
    day_elapsed(&day,then+30*SIM_HZ);
    CHECK(day.season.jobs[0].job.ticks == 30*SIM_HZ);
    day_elapsed(&day,then);
    reload();
    CHECK(day.season.credited_until == then+30*SIM_HZ);
    day_elapsed(&day,then+30*SIM_HZ);
    CHECK(!day.season.credited_until && day.season.jobs[0].job.ticks == 30*SIM_HZ);
    day_advance(&day,30*SIM_HZ-1,true);
    CHECK(day.season.jobs[0].job.ticks == 1);
    reload();
    day_advance(&day,1,true);
    int before = day.kitchen.coins;
    CHECK(season_task_claim(&day,SPONGEBOB,NULL) && day.kitchen.coins == before+96);
    reload();
    CHECK(!season_task_claim(&day,SPONGEBOB,NULL));
}

int main(void)
{
    town();
    day.season.id = SEASON_HALLOWEEN;
    CHECK(!season_def(&day));
    day.season.id = SEASON_SWEETHEARTS;
    CHECK(!season_def(&day));
    for (size_t i = 0; i < sizeof edges / sizeof *edges; ++i) automatic(edges[i].task,edges[i].key);
    adjacent();
    rewind_clock();
    return 0;
}
