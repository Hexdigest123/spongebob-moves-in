#ifndef TOWN_CITY_INTERNAL_H
#define TOWN_CITY_INTERNAL_H

#include "core/city.h"

enum {
    CITY_CELLS = DAY_EDGE*DAY_EDGE,
    CITY_ROAD = 1, CITY_CLEAR_0 = 2, CITY_CLEAR_1 = 4,
    CITY_DYNAMIC = 4096
};

typedef struct {
    Cell at;
    uint8_t edits[CITY_CELLS];
    uint8_t roots[CITY_CELLS]; // Generated kind + 1; independent of the mutable clear bits.
    CityId occupant[CITY_CELLS]; // Rebuilt from placements, never serialized.
} CityParcel;

struct City {
    FirstDay *story;
    bool attached; // A running Story borrows Game.day. Standalone cities own this allocation.
    bool expanded_save; // A live extended slot must never be downgraded.
    bool signed_save; // BBC3 once the saved layout crosses the original boundary.
    uint64_t seed;
    uint32_t generation;
    CityId next_id;
    CityParcel *parcels;
    size_t count, capacity;
    size_t *lookup; // open-addressed parcel index + 1, two slots per capacity
    CityRecord *records; // ID order, compacted after removals
    size_t used, reserved;
    Cell *paving; // Coordinates toggled by live road strokes, never serialized.
    size_t painted, paving_capacity;
};

// Replay already paid purchases without debiting the wallet a second time.
bool city_extend(City *city, Cell parcel);
bool city_connected(const City *city);
// Live traversal cost: blocked 0, paved 1, sand 3.
int city_step_cost(const City *city, Cell cell);
// Import records in increasing ID order, preserving gaps after removals.
bool city_restore(City *city, CityRecord record);

#endif
