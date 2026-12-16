#ifndef TOWN_PICKUPS_H
#define TOWN_PICKUPS_H

#include "core/day.h"
#include <raylib.h>

typedef struct {
    Vector2 origin;
    double start;
    int food, coins, xp, jelly;
    int scene; // zero in town, destination index + 1 elsewhere
} PickupBurst;

// Reserve a pickup per lot so every home can pay rent alongside all jobs.
enum { PICKUP_CAPACITY = JOB_COUNT + LOT_COUNT + CLEAR_JOB_COUNT + TREE_LIMIT };
typedef struct {
    PickupBurst bursts[PICKUP_CAPACITY];
    int next, count;
} Pickups;

#endif
