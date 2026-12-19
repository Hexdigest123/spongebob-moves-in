#ifndef TOWN_CITY_CLEAR_H
#define TOWN_CITY_CLEAR_H

#include "core/city.h"

#include <limits.h>

// Signed roots require a City attached to this exact Story. A null City
// keeps the original fixed-map behavior and cannot edit outer parcels.
bool city_start_clearing(City *city, FirstDay *day, Cell cell, int part, Kind kind, Payout *paid);
bool city_collect_clearing(City *city, FirstDay *day, int index, Payout *paid);

// The preview and burst also compute center + column - radius.
static inline bool cake_center_in_range(Cell c)
{
    return c.x >= INT_MIN + CAKE_RADIUS && c.x <= INT_MAX - (CAKE_SIDE - 1) &&
           c.y >= INT_MIN + CAKE_RADIUS && c.y <= INT_MAX - (CAKE_SIDE - 1);
}

int city_cake_parts(const City *city, const FirstDay *day, const Town *town, Cell cell);
bool city_use_cake(City *city, FirstDay *day, const Town *town, const CakeArea *area);

#endif
