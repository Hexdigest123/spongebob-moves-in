#ifndef CORE_ELAPSED_H
#define CORE_ELAPSED_H

#include "core/day.h"
#include <limits.h>

// UTC ticks at SIM_HZ. Returns one bit per newly opened Story lot.
uint64_t day_elapsed(FirstDay *day, int64_t now);

// Shared by the live and return clocks. Boosts consume unscaled time.
static inline int production_ticks(int active_ticks, bool fast)
{
    int rate = fast ? 20 : 1;
    return active_ticks > INT_MAX / rate ? INT_MAX : active_ticks * rate;
}

bool day_production_step(FirstDay *day, int active_ticks, bool fast);
bool day_rent_step(FirstDay *day, int ticks);

#endif
