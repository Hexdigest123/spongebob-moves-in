#ifndef TOWN_COUNTER_H
#define TOWN_COUNTER_H

#include "core/branches.h"

// Each counter has four spaces. A one-based counter ID names a specific
// station and location independently of construction or purchase order.
// Inventory in Kitchen.stock is always free to spend. A counter holds the
// actual portion and optionally the diner and offer claiming it.
enum {
    COUNTER_GRILL = 1, COUNTER_GRILL_2, COUNTER_SHAKE, COUNTER_SHAKE_2,
    COUNTER_JUICE, COUNTER_ICE, COUNTER_BAKERY, COUNTER_BAKERY_2,
    COUNTER_JUICE_2, COUNTER_ICE_2,
    COUNTER_GRILL_3, COUNTER_SHAKE_3, COUNTER_BAKERY_3, COUNTER_JUICE_3, COUNTER_ICE_3,
    COUNTER_GRILL_4, COUNTER_SHAKE_4, COUNTER_BAKERY_4, COUNTER_JUICE_4, COUNTER_ICE_4,
    COUNTER_SHOPS = 5*BRANCH_LIMIT, COUNTER_SIZE = 4
};
typedef struct {
    int food; // 0 is an empty space. Lettuce is never a finished meal.
    CityId fish;
    uint64_t offer;
} CounterPortion;

bool counter_open(const City *city);
int counter_index(Station station, int number); // Zero for non-counter shops.
Station counter_station(int index);
int counter_number(int index);
const char *counter_name(int index); // Full address including the shop number.
const char *counter_title(const City *city, int index); // Omit the number for a single shop.
bool counter_food(const FirstDay *day, int food);
bool counter_accepts(const FirstDay *day, int index, int food);
CityId counter_location(const City *city, int index); // Zero if unavailable.
int counter_assigned(const City *city, CityId fish); // Counter ID, zero if none.
int counter_count(const City *city, int index, int food); // -1 for all dishes
int counter_claimed(const City *city, int index, int food);
int counter_held(const City *city, int food); // all locations, -1 for all dishes
int counter_available(const City *city, int food); // free after Story wishes
bool counter_change(City *city, int index, int food, int delta); // positive stocks, negative withdraws
bool counters_valid(const City *city);

#endif
