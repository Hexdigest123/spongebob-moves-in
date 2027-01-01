#include <limits.h>
#include <math.h>

#include "town.h"

enum { SIM_MAX_STEPS = 5 };

/* Absorbs floating-point drift so that, e.g., 1/60 s frames add up to whole ticks. */
static const double TICK_EPSILON = 1e-9;

int sim_advance(SimClock *clock, double frame_seconds, bool paused)
{
    int omitted;
    return sim_budget(clock, frame_seconds, paused, &omitted);
}

int sim_budget(SimClock *clock, double frame_seconds, bool paused, int *omitted)
{
    *omitted = 0;
    if (paused) {
        clock->remainder = 0.0;
        return 0;
    }
    if (!isfinite(frame_seconds) || frame_seconds <= 0.0)
        return 0;

    double due = clock->remainder + frame_seconds * SIM_HZ;
    double whole = floor(due + TICK_EPSILON);
    int steps = whole > SIM_MAX_STEPS ? SIM_MAX_STEPS : (int)whole;
    *omitted = (int)fmin(whole - steps, INT_MAX);
    clock->remainder = isfinite(due) ? fmax(due - whole, 0.0) : 0.0;
    clock->ticks += (unsigned long long)steps;
    return steps;
}
