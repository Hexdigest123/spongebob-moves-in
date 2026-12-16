#include "core/elapsed.h"

// Construction can start rent, but never another build. Use the original
// deadlines so a full wallet leaving a site at one tick cannot cause a loop.
static uint64_t advance_lots(FirstDay *day, int ticks)
{
    int due[LOT_COUNT];
    for (int i = 0; i < LOT_COUNT; ++i) {
        int left = day->construction[i];
        due[i] = day->builder == i + 1 ? left / 2 + left % 2 : left;
    }

    uint64_t opened = 0;
    for (int elapsed = 0; elapsed < ticks;) {
        int next = ticks;
        for (int i = 0; i < LOT_COUNT; ++i)
            if (due[i] > elapsed && due[i] < next) next = due[i];
        day_rent_step(day,next-elapsed);
        opened |= day_build_step(day,next-elapsed);
        elapsed = next;
    }
    return opened;
}

uint64_t day_elapsed(FirstDay *day, int64_t now)
{
    if (!day || now <= 0) return 0;
    int64_t then = day->saved_at;
    day->saved_at = now;
    if (then <= 0 || now <= then) return 0;

    // All running timers fit in int and stop at pickup. Clamp before scaling.
    int64_t delta = now - then;
    int elapsed = delta > INT_MAX ? INT_MAX : (int)delta;
    bool fast = day->saved_fast;
    if (day_built(day,PINEAPPLE_LOT)) {
        day_production_step(day,elapsed,fast);
        // Fixed travel delays count offline, but the walk to the sign waits.
        day_beach_step(day,elapsed,fast);
        day_school_step(day,elapsed,fast);
    }
    return advance_lots(day,production_ticks(elapsed,fast));
}
