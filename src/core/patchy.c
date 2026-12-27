#include "core/patchy.h"
#include "core/daily.h"
#include "core/level.h"

enum { ALL_CHESTS = (1 << PATCHY_CHESTS) - 1 };
const Payout patchy_quest = {.xp = 25, .jelly = 10};

// Treasure.csv 20001: coins and how many chests in a hundred hold them.
static const struct { int coins, share; } contents[] = {
    {75,10}, {125,15}, {175,30}, {200,30}, {225,15}
};
enum { CONTENTS = sizeof contents / sizeof contents[0] };

bool patchy_open(const FirstDay *day)
{
    return day && day_expansions(day) > 0;
}

bool patchy_valid(const FirstDay *day)
{
    int stage = day->patchy.stage, date = day->patchy.date, taken = day->patchy.taken;
    if (stage < PATCHY_UNKNOWN || stage > PATCHY_REWARDED || (stage && !patchy_open(day))) return false;
    int notice = day->patchy.notice;
    if (notice < PATCHY_NO_NOTICE || notice > PATCHY_THANKED || (notice && stage != PATCHY_VISITED)) return false;
    if (notice == PATCHY_ARRIVAL && taken) return false;
    if (day->patchy.unannounced && (!stage || (day->patchy.unannounced & ~day->outfits))) return false;
    if (!date) return !taken;
    return stage >= PATCHY_VISITED && daily_date(date) && taken > 0 && taken <= ALL_CHESTS;
}

bool patchy_invite(FirstDay *day)
{
    if (!patchy_open(day) || day->patchy.stage != PATCHY_UNKNOWN) return false;
    day->patchy.stage = PATCHY_INVITED;
    return true;
}

bool patchy_arrive(FirstDay *day)
{
    if (!patchy_open(day) || day->patchy.stage != PATCHY_INVITED) return false;
    day->patchy.stage = PATCHY_VISITED;
    return true;
}

bool day_patchy_quest(FirstDay *day, Payout *paid)
{
    if (day->patchy.stage != PATCHY_VISITED || day->patchy.notice == PATCHY_ARRIVAL ||
        !day_credit(day,patchy_quest)) return false;
    day->patchy.stage = PATCHY_REWARDED;
    day->patchy.notice = PATCHY_NO_NOTICE;
    if (paid) *paid = patchy_quest;
    return true;
}

int patchy_chests(const FirstDay *day, int today)
{
    if (!day || day->patchy.stage < PATCHY_VISITED || !daily_date(today) ||
        today < day->patchy.date) return 0;
    return today > day->patchy.date ? ALL_CHESTS : ALL_CHESTS & ~day->patchy.taken;
}

Payout patchy_reward(int today, int chest)
{
    if (!daily_date(today) || chest < 0 || chest >= PATCHY_CHESTS) return (Payout){0};
    // The date decides, so loading an older save can't draw again.
    uint32_t n = (uint32_t)today * PATCHY_CHESTS + (uint32_t)chest;
    n = (n ^ n >> 16) * UINT32_C(0x7feb352d);
    n = (n ^ n >> 15) * UINT32_C(0x846ca68b);
    int left = (int)((n ^ n >> 16) % 100), i = 0;
    while (i < CONTENTS - 1 && left >= contents[i].share) left -= contents[i++].share;
    return (Payout){.coins = contents[i].coins};
}

bool day_patchy_claim(FirstDay *day, int today, int chest, Payout *paid)
{
    if (chest < 0 || chest >= PATCHY_CHESTS || !((patchy_chests(day,today) >> chest) & 1) ||
        day->patchy.notice == PATCHY_ARRIVAL) return false;
    Payout reward = patchy_reward(today,chest);
    if (!day_credit(day,reward)) return false;
    if (today > day->patchy.date) day->patchy.taken = 0;
    day->patchy.date = today;
    day->patchy.taken |= 1 << chest;
    if (paid) *paid = reward;
    return true;
}
