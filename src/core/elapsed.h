#ifndef CORE_ELAPSED_H
#define CORE_ELAPSED_H

#include "core/day.h"
#include <limits.h>

// Older saves can have more than two paid jobs. Assign them to the
// earliest free worker in save order: Story lots, debris, then homes.
// Times are measured in production ticks from the start of this step.
enum { TOWN_WORK_LIMIT = 2 };
typedef struct { int free_at[TOWN_WORK_LIMIT]; } WorkQueue;
int work_reserve(WorkQueue *queue, int duration);
int work_lot_duration(const FirstDay *day, int lot);
WorkQueue work_after_lots(const FirstDay *day);
WorkQueue work_after_clearing(const FirstDay *day);

// UTC ticks at SIM_HZ. Returns one bit per newly opened Story lot.
uint64_t day_elapsed(FirstDay *day, int64_t now);
// A capped frame can have a monotonic start distinct from the UTC checkpoint.
uint64_t day_elapsed_from(FirstDay *day, int64_t then, int64_t now);
// Update the ordinary save time, retaining any later event checkpoint on a rewind.
void day_checkpoint(FirstDay *day, int64_t now);

// Shared by the live and return clocks. Boosts consume unscaled time.
static inline int production_ticks(int active_ticks, bool fast)
{
    int rate = fast ? 20 : 1;
    return active_ticks > INT_MAX / rate ? INT_MAX : active_ticks * rate;
}

bool day_production_step(FirstDay *day, int active_ticks, bool fast);
bool day_rent_step(FirstDay *day, int ticks);
// After live rent, advance construction and start rent for any newly opened homes.
uint64_t day_live_build_step(FirstDay *day, int ticks);

#endif
