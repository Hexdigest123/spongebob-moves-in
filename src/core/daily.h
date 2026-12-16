#ifndef TOWN_DAILY_H
#define TOWN_DAILY_H

#include "core/day.h"

// Local Gregorian YYYYMMDD, 19700101 through 99991231. The caller supplies
// today's date independently of Story clocks.
bool daily_date(int date);
// Returns 0 for an invalid input or a successor outside the supported range.
int daily_next_date(int date);

// Either an untouched (all-zero) card or a claim at or below the town level.
bool daily_valid(const FirstDay *day);
// Levels 1..35, steps 1..7; invalid inputs yield an empty payout.
Payout daily_reward(int level, int step);
// Offered step, or the last claimed step on duplicate/earlier dates.
// Returns 0 for an invalid date or card.
int daily_step(const FirstDay *day, int today);
// Calendar eligibility only; use day_can_credit separately for wallet space.
bool daily_available(const FirstDay *day, int today);
// Credit and record together. Only success writes the optional paid output.
bool day_daily_claim(FirstDay *day, int today, Payout *paid);

#endif
