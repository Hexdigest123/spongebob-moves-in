/* The same reward, task and goal indexes in two events must keep their own meanings. */
#include "core/day_codec.h"
#include "core/prizes.h"
#include "core/season.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// These tables take the place of season_table.c in this test only.
static const SeasonTask feb_work = {.name="Sort",.who=SPONGEBOB,.seconds=1,.reward={5,0,0}};
static const SeasonTask dec_work = {.name="Pack",.who=SPONGEBOB,.seconds=1,.reward={11,0,0}};
static const SeasonGoal feb_goals[] = {
    {.name="Place",.type=GOAL_PLACE}, {.name="Sort",.type=GOAL_TASKS,.tasks={1},.reward={7,0,0}}
};
static const SeasonGoal dec_goals[] = {
    {.name="Place",.type=GOAL_PLACE}, {.name="Pack",.type=GOAL_TASKS,.tasks={1},.reward={13,0,0}}
};
static const SeasonReward feb_prize = {.count=1,.kind=CANDY_ARCH};
static const SeasonReward dec_prize = {.count=1,.kind=SNOW_GLOBE};
const SeasonDef season_defs[SEASON_COUNT] = {
    [SEASON_CARNIVAL] = {
        .name="February", .resident=SPONGEBOB, .opens=201, .closes=229,
        .tasks=&feb_work, .goals=feb_goals, .rewards=&feb_prize,
        .task_count=1, .goal_count=2, .reward_count=1,
        .prop=BOTTLE_SHOOTER, .load_limit=12, .load_seconds=1, .load_reward={3,0,0}
    },
    [SEASON_WINTER] = {
        .name="December", .resident=SPONGEBOB, .opens=1201, .closes=106,
        .tasks=&dec_work, .goals=dec_goals, .rewards=&dec_prize,
        .task_count=1, .goal_count=2, .reward_count=1,
        .prop=BOTTLE_SHOOTER, .load_limit=1, .load_seconds=1, .load_reward={10,0,0}
    }
};

static FirstDay day;
static uint8_t bytes[DAY_SAVE_BYTES];

static size_t reload(void)
{
    static uint8_t copy[DAY_SAVE_BYTES];
    FirstDay back;
    size_t size = day_encode(&day,bytes);
    CHECK(size && day_decode(&back,bytes,size));
    CHECK(!memcmp(&day.season,&back.season,sizeof day.season));
    CHECK(day_encode(&back,copy) == size && !memcmp(copy,bytes,size));
    day = back;
    return size;
}

static void refuse_word(size_t size, size_t index, uint32_t value)
{
    static uint8_t bad[DAY_SAVE_BYTES];
    memcpy(bad,bytes,size);
    for (int i = 0; i < 4; ++i) bad[index+i] = (uint8_t)(value >> (8*i));
    uint32_t checksum = 2166136261u;
    for (size_t i = 0; i < size-4; ++i) checksum = (checksum ^ bad[i])*16777619u;
    for (int i = 0; i < 4; ++i) bad[size-4+i] = (uint8_t)(checksum >> (8*i));
    FirstDay back;
    CHECK(!day_decode(&back,bad,size));
}

static void run_window(int start, int end, int id)
{
    Town town;
    CHECK(season_date(&day,start) == SEASON_STARTED && day.season.id == id);
    season_told(&day);
    CHECK(day_town(&day,&town) && season_place(&day,&town,(Object){BOTTLE_SHOOTER,12,13}));
    season_told(&day);
    CHECK(season_task_start(&day,0));
    reload();
    CHECK(season_run(&day,12*SIM_HZ));
    CHECK(season_date(&day,end) == SEASON_ENDED);
    CHECK(day.season.count == season_defs[id].load_limit && season_claimed(&day,0));
    reload();
}

int main(void)
{
    day_init(&day);
    day.lots[PINEAPPLE_LOT] = (Cell){11,21};
    day.kitchen.coins = INT_MAX;
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(&day,HOLIDAY_TREE));
    for (int year = 1970; year <= 1971; ++year) {
        run_window(year*10000+201,year*10000+301,SEASON_CARNIVAL);
        run_window(year*10000+1201,(year+1)*10000+107,SEASON_WINTER);
    }
    CHECK(season_date(&day,19720201) == SEASON_STARTED);
    reload();
    uint32_t *feb = day.season.owed[SEASON_CARNIVAL], *dec = day.season.owed[SEASON_WINTER];
    CHECK(feb[0] == 2 && dec[0] == 2 && feb[SEASON_LOAD] == 24 && dec[SEASON_LOAD] == 2);
    CHECK(feb[SEASON_TASK_PAY] == 2 && dec[SEASON_TASK_PAY] == 2);
    CHECK(feb[SEASON_GOAL_PAY+1] == 2 && dec[SEASON_GOAL_PAY+1] == 2);
    ++dec[SEASON_LOAD];
    CHECK(!day_valid(&day)); // The active building's larger capacity doesn't apply.
    --dec[SEASON_LOAD];
    day.season.owed[SEASON_HALLOWEEN][0] = 1;
    CHECK(!day_valid(&day));
    day.season.owed[SEASON_HALLOWEEN][0] = 0;
    day.kitchen.coins = 0;
    for (int i = 0; i < 2; ++i) CHECK(season_date(&day,19720201) == SEASON_SAME);
    CHECK(day.kitchen.coins == 2*(12*3+5+7+10+11+13) && !day.season.count);
    reload();
    memset(day.prizes+PRIZE_LIMIT-3,0,3*sizeof(Prize));
    CHECK(season_date(&day,19720202) == SEASON_SAME);
    CHECK(prize_count(&day,SNOW_GLOBE) == 2 && prize_count(&day,CANDY_ARCH) == 1);
    CHECK(!dec[0] && feb[0] == 1);
    size_t size = reload(); // The original masks, including a hole between events.
    CHECK(size >= 124 && !memcmp(bytes+size-124,"SEAS",4));
    CHECK(!memcmp(bytes+size-16,(uint8_t[12]){[8]=1},12));
    refuse_word(size,size-12,1); // No table in the gap.
    day.prizes[PRIZE_LIMIT-1] = (Prize){0};
    CHECK(season_date(&day,19720203) == SEASON_SAME && !feb[0]);
    CHECK(day.prizes[PRIZE_LIMIT-1].kind == CANDY_ARCH);
    reload();

    // More than 65,535 pieces can accrue within the supported calendar.
    day.season.opened = 80000201;
    feb[SEASON_LOAD] = UINT16_MAX;
    size = reload();
    ++feb[SEASON_LOAD];
    CHECK(reload() == size+4);
    refuse_word(size+4,size-4,UINT16_MAX); // Must use the short form.
    refuse_word(size+4,size-4,UINT32_MAX); // More than all the annual loads combined.
    refuse_word(size+4,size-8,0x031e0000); // Only the building key accepts an extra word.
    refuse_word(size+4,size-8,0x011f0000); // The smaller building could never owe so many.
    day.kitchen.coins = INT_MAX-3;
    CHECK(season_date(&day,80000201) == SEASON_SAME && feb[SEASON_LOAD] == UINT16_MAX);
    CHECK(reload() == size);
    day.kitchen.coins = 0;
    CHECK(season_date(&day,80000202) == SEASON_SAME && !feb[SEASON_LOAD]);
    CHECK(day.kitchen.coins == 3*UINT16_MAX);
    reload();
    return 0;
}
