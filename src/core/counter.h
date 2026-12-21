#ifndef TOWN_COUNTER_H
#define TOWN_COUNTER_H

#include "core/housing.h"

// The two Krusty Krabs offer four portions each, after the second opens.
// Inventory in Kitchen.stock is always free to spend. A counter holds the
// actual portion and optionally the diner and offer claiming it.
enum { COUNTER_SHOPS = 2, COUNTER_SIZE = 4 };
typedef struct {
    int food; // 0 is an empty space. Lettuce is never a finished meal.
    CityId fish;
    uint64_t offer;
} CounterPortion;

bool counter_open(const City *city);
bool counter_food(const FirstDay *day, int food);
CityId counter_location(const City *city, int number); // 1 or 2, zero if unavailable
int counter_assigned(const City *city, CityId fish); // location number, zero if none
int counter_count(const City *city, int number, int food); // -1 for all dishes
int counter_claimed(const City *city, int number, int food);
int counter_held(const City *city, int food); // both locations, -1 for all dishes
int counter_available(const City *city, int food); // free after Story wishes
bool counter_change(City *city, int number, int food, int delta); // positive stocks, negative withdraws
bool counters_valid(const City *city);

#endif
