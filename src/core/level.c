#include "core/level.h"

#include <limits.h>

// Leveling.csv: cumulative XP, Reward Gold and Reward Jelly. Missing rewards
// are zero. Special recipe 60002 is separate from the currency transaction.
static const struct { int xp, coins, jelly; } levels[] = {
    {0,0,0},         {155,115,10},    {300,200,10},    {475,250,10},    {800,250,5},
    {1150,250,5},    {1500,250,5},    {1875,250,5},    {2325,250,5},    {2925,250,5},
    {3725,500,5},    {4775,500,5},    {6150,500,5},    {7975,500,5},    {10375,500,5},
    {13575,1000,5},  {17775,1000,5},  {23375,1000,5},  {30775,1000,5},  {40275,1000,5},
    {52275,2500,5},  {66875,2500,5},  {84175,2500,5},  {104575,2500,5}, {128575,2500,5},
    {156775,5000,5}, {189975,5000,5}, {229075,5000,5}, {275075,5000,5}, {329075,5000,5},
    {392075,5000,5}, {465075,5000,5}, {549075,5000,5}, {645075,5000,5}, {754075,5000,5}
};
enum { LEVEL_COUNT = sizeof levels / sizeof levels[0] };

const LevelJob level_jobs[LEVEL_JOB_COUNT] = {
    {6, 4, OVEN, BAKERY},
    {7, 5, FRUIT, MARKET},
    {8, 5, JUICER, JUICE_BAR},
    {9, 6, CHUM_GRILL, CHUM_BUCKET},
    {10, 7, GRILL, KRUSTY_KRAB}
};

bool day_level_job(const FirstDay *day, int index)
{
    if (!day || index < 0 || index >= LEVEL_JOB_COUNT) return false;
    const LevelJob *job = &level_jobs[index];
    if (day->kitchen.xp < levels[job->level - 1].xp || !day_built(day,PINEAPPLE_LOT) ||
        day_population(day) < job->population) return false;
    switch (job->station) {
    case OVEN: return day_built(day,BAKERY_LOT);
    case FRUIT: return day_built(day,MARKET_LOT);
    case JUICER: return day_built(day,JUICE_LOT);
    case CHUM_GRILL: return day_built(day,CHUM_LOT) && day_built(day,CHUMINATOR_LOT);
    case GRILL: return true;
    default: return false;
    }
}

TownLevel town_level(int xp)
{
    if (xp < 0) xp = 0;
    int level = 1;
    while (level < LEVEL_COUNT && xp >= levels[level].xp) ++level;
    int start = levels[level - 1].xp;
    if (level == LEVEL_COUNT) return (TownLevel){level, start, 0, 1};
    int next = levels[level].xp;
    return (TownLevel){level, start, next, (float)(xp - start) / (next - start)};
}

Payout level_rewards(int old_xp, int new_xp)
{
    Payout bonus = {0};
    if (new_xp <= old_xp) return bonus;
    for (int i = town_level(old_xp).number; i < LEVEL_COUNT && levels[i].xp <= new_xp; ++i) {
        bonus.coins += levels[i].coins;
        bonus.jelly += levels[i].jelly;
    }
    return bonus;
}

static bool payable(const FirstDay *day, Payout *pay)
{
    if (!day || pay->coins < 0 || pay->xp < 0 || pay->jelly < 0) return false;
    const Kitchen *k = &day->kitchen;
    if (k->coins < 0 || day->jelly < 0 || k->xp < 0 || k->xp > INT_MAX-pay->xp) return false;
    Payout bonus = level_rewards(k->xp,k->xp+pay->xp);
    if (k->coins > INT_MAX-pay->coins-bonus.coins ||
        day->jelly > INT_MAX-pay->jelly-bonus.jelly) return false;
    pay->coins += bonus.coins;
    pay->jelly += bonus.jelly;
    return true;
}

bool day_can_credit(const FirstDay *day, Payout pay)
{
    return payable(day,&pay);
}

bool day_credit(FirstDay *day, Payout pay)
{
    if (!payable(day,&pay)) return false;
    day->kitchen.xp += pay.xp;
    day->kitchen.coins += pay.coins;
    day->jelly += pay.jelly;
    return true;
}

int day_population(const FirstDay *day)
{
    int count = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) count += day_present(day, i);
    return count;
}
