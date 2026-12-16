#include <math.h>

#include "town.h"

enum { SIM_MAX_STEPS = 5 };

/* Absorbs floating-point drift so that, e.g., 1/60 s frames add up to whole ticks. */
static const double TICK_EPSILON = 1e-9;

int sim_advance(SimClock *clock, double frame_seconds, bool paused)
{
    if (paused) {
        clock->remainder = 0.0;
        return 0;
    }
    if (!isfinite(frame_seconds) || frame_seconds <= 0.0)
        return 0;

    double due = clock->remainder + frame_seconds * SIM_HZ;
    if (due >= SIM_MAX_STEPS + 1) {
        /* Hitch or lost focus: run the cap and drop the backlog. */
        clock->ticks += SIM_MAX_STEPS;
        clock->remainder = 0.0;
        return SIM_MAX_STEPS;
    }

    int steps = (int)floor(due + TICK_EPSILON);
    if (steps > SIM_MAX_STEPS)
        steps = SIM_MAX_STEPS;
    clock->remainder = fmin(fmax(due - steps, 0.0), 1.0);
    clock->ticks += (unsigned long long)steps;
    return steps;
}
