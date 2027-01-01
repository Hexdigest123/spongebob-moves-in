/* A ride offered in April remains unbuilt in June. Only this fixture
 * enables a ride source and a turnable shop alongside the Games. */
#include "core/day_codec.h"
#include "core/games.h"
#include "core/rides.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#include "games_town.h"

static const SeasonReward wheel = {.count=1,.ride=FERRIS_WHEEL+1,.coins=3600};
static const SeasonGoal goals[GAMES_FINAL] = {
    [GAMES_STORE] = {.type=GOAL_PLACE},
    [GAMES_WAIT] = {.type=GOAL_DATE,.date=GAMES_FIRST_DAY},
    [GAMES_COMPETE] = {.type=GOAL_DATE,.date=GAMES_CLOSING}
};
const SeasonDef season_defs[SEASON_COUNT] = {
    [SEASON_CARNIVAL] = {.name="April",.opens=401,.closes=430,.resident=SPONGEBOB,
                         .rewards=&wheel,.reward_count=1},
    [SEASON_GAMES] = {.name="Games",.opens=GAMES_OPENING,.closes=GAMES_CLOSING,
                      .resident=SQUILLIAM,.prop=FULL_OF_HEALTH,.goals=goals,.goal_count=GAMES_FINAL,
                      .rules=games_rules,.placed=games_open}
};

static void reject(FirstDay *back, uint8_t *copy, size_t n)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < n-4; ++i) hash = (hash ^ copy[i])*16777619u;
    for (int i = 0; i < 4; ++i) copy[n-4+i] = (uint8_t)(hash >> (8*i));
    FirstDay keep;
    memcpy(&keep,back,sizeof keep);
    CHECK(!day_decode(back,copy,n) && !memcmp(&keep,back,sizeof keep));
}

int main(void)
{
    static FirstDay day, back;
    static uint8_t bytes[DAY_SAVE_BYTES], copy[DAY_SAVE_BYTES];
    Town town;
    before_tower(&day);
    CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){TOWER_HOME,12,33}));
    CHECK(season_date(&day,20270401) == SEASON_STARTED);
    season_earn(&day,1);
    CHECK(season_claim(&day,0) && day.season_kept.rides == 1);
    CHECK(season_date(&day,20270619) == SEASON_ENDED);
    CHECK(season_date(&day,20270619) == SEASON_STARTED && day.games.round == 1);
    // No shop yet: one fixed GAME header, no resident rows or open report.
    enum { KEPT = 8+12, GAME = 8+40 };
    size_t n = day_encode(&day,bytes);
    CHECK(n >= KEPT+GAME+4 && day_decode(&back,bytes,n));
    CHECK(back.season_kept.rides == 1 && back.games.round == 1);
    CHECK(day_encode(&back,copy) == n && !memcmp(bytes,copy,n));
    size_t at = n-4-GAME-KEPT;
    CHECK(!memcmp(bytes+at,"CARN",4) && !memcmp(bytes+at+KEPT,"GAME",4));
    memcpy(copy+at,bytes+at+KEPT,GAME);
    memcpy(copy+at+GAME,bytes+at,KEPT);
    reject(&back,copy,n);

    // Unlike the production site, this one can turn to exercise all four parts.
    season_told(&day);
    CHECK(season_place_facing(&day,&town,(Object){FULL_OF_HEALTH,15,1},1));
    enum { FACING = 8+4 };
    n = day_encode(&day,bytes);
    enum { SEASON = 8+25*4 };
    CHECK(n >= SEASON+KEPT+FACING+GAME+4 && day_decode(&back,bytes,n));
    CHECK(back.season_kept.rides == 1 && back.season.facing == 1 && games_cans(&back) == CAN_LIMIT);
    CHECK(day_encode(&back,copy) == n && !memcmp(bytes,copy,n));
    at = n-4-GAME-FACING-KEPT;
    CHECK(!memcmp(bytes+at-SEASON,"SEAS",4));
    CHECK(!memcmp(bytes+at,"CARN",4) && !memcmp(bytes+at+KEPT,"SFAC",4));
    at += KEPT;
    CHECK(!memcmp(bytes+at+FACING,"GAME",4));
    memcpy(copy+at,bytes+at+FACING,GAME);
    memcpy(copy+at+GAME,bytes+at,FACING);
    reject(&back,copy,n);
    return 0;
}
