#ifndef TOWN_LEVEL_H
#define TOWN_LEVEL_H

#include "core/day.h"

typedef struct {
    int number, start_xp, next_xp; // Lifetime thresholds; next_xp is zero at the cap.
    float progress;               // Fraction of this level completed, full at the cap.
} TownLevel;

typedef struct {
    int level, population;
    Station station;
    Kind kind;
} LevelJob;

extern const LevelJob level_jobs[LEVEL_JOB_COUNT];
bool day_level_job(const FirstDay *day, int index);

TownLevel town_level(int xp);
// Only lifetime XP is needed to tell which rewards have already been paid.
Payout level_rewards(int old_xp, int new_xp);
bool day_can_credit(const FirstDay *day, Payout pay);
bool day_credit(FirstDay *day, Payout pay);
int day_population(const FirstDay *day);

#endif
