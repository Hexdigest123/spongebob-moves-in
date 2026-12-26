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

enum { PASSPORT_FIRST = 11, PASSPORT_LAST = 35, STAMP_COUNT = PASSPORT_LAST-PASSPORT_FIRST+1,
       STAMPS_PER_PAGE = 5, FULL_TOWN = 17 };
typedef enum {
    STAMP_RESIDENT, STAMP_BUILD, STAMP_RECIPE, STAMP_TREE, STAMP_STOCK, STAMP_VISIT,
    STAMP_STASH, STAMP_GIFT, STAMP_CONTEST, STAMP_POPULATION
} StampKind;
typedef struct {
    StampKind kind;
    int subject;
    const char *name, *task;
} Stamp;
typedef enum { STAMP_LOCKED, STAMP_OPEN, STAMP_READY, STAMP_TAKEN } StampState;

const Stamp *passport_goal(int level);
int passport_xp(int level);
StampState passport_state(const FirstDay *day, int level);
int passport_next(const FirstDay *day);
int passport_count(const FirstDay *day, StampState state);
Payout passport_prize(int level);
bool passport_claim(FirstDay *day, int level, Payout *paid);
bool passport_valid(const FirstDay *day);

// First civilian housing uses the Full house stamp alone, including in older towns.
typedef enum {
    HOUSING_NEEDS_XP, HOUSING_NEEDS_RESIDENTS, HOUSING_NEEDS_STAMP, HOUSING_READY
} HousingStatus;
HousingStatus day_housing_status(const FirstDay *day);

#endif
