#ifndef TOWN_PICKUPS_H
#define TOWN_PICKUPS_H

#include "core/branches.h"
#include <raylib.h>

typedef struct {
    Vector2 origin;
    double start;
    int food, coins, xp, jelly;
    int scene; // zero in town, destination index + 1 elsewhere
    bool pantry; // A street find always flies to storage, even for a meal.
} PickupBurst;

// JOB_COUNT covers the originals. Allow every extra address its full queue,
// plus one rent per resident, for both map targets and reward flights.
enum { PICKUP_CAPACITY = JOB_COUNT + (BRANCH_LIMIT-1) * STATION_COUNT * BRANCH_JOB_COUNT +
                         RESIDENT_COUNT + CLEAR_JOB_COUNT + TREE_LIMIT };
typedef struct {
    PickupBurst bursts[PICKUP_CAPACITY];
    int next, count;
} Pickups;

#endif
