#ifndef TOWN_PICKUPS_H
#define TOWN_PICKUPS_H

#include "core/branches.h"
#include <raylib.h>

typedef struct {
    Vector2 origin;
    double start;
    int food, coins, xp, jelly;
    int scene; // zero in town, destination index + 1 elsewhere
} PickupBurst;

// One second address per station, and one rent per resident (including both
// officers). The map targets and reward flights share this upper bound.
enum { PICKUP_CAPACITY = JOB_COUNT + STATION_COUNT * BRANCH_JOB_COUNT +
                         RESIDENT_COUNT + CLEAR_JOB_COUNT + TREE_LIMIT };
typedef struct {
    PickupBurst bursts[PICKUP_CAPACITY];
    int next, count;
} Pickups;

#endif
