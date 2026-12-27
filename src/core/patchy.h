#ifndef TOWN_PATCHY_H
#define TOWN_PATCHY_H

#include "core/day.h"

// Patchy's town is only for looking around. The visiting save owns the
// introduction, outstanding announcements and daily chest claims.
enum { PATCHY_CHESTS = 3 };
enum { PATCHY_UNKNOWN, PATCHY_INVITED, PATCHY_VISITED, PATCHY_REWARDED }; // day->patchy.stage
enum { PATCHY_NO_NOTICE, PATCHY_ARRIVAL, PATCHY_THANKED }; // day->patchy.notice
extern const Payout patchy_quest; // 2400, for the first visit

bool patchy_open(const FirstDay *day);   // The first parcel is bought.
bool patchy_valid(const FirstDay *day);
bool patchy_invite(FirstDay *day);       // Only the first call succeeds.
bool patchy_arrive(FirstDay *day);       // True on the first arrival.
bool day_patchy_quest(FirstDay *day, Payout *paid); // Once after that visit, when there's room.

// Dates are local YYYYMMDD from the caller, as in daily.h. An invalid date or
// one before the last opened chest leaves nothing to open.
int patchy_chests(const FirstDay *day, int today); // Bit per waiting chest.
Payout patchy_reward(int today, int chest);        // The same on every call.
bool day_patchy_claim(FirstDay *day, int today, int chest, Payout *paid);

#endif
