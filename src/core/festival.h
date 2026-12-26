#ifndef TOWN_FESTIVAL_H
#define TOWN_FESTIVAL_H

#include "core/city.h"

enum {
    FESTIVAL_HOMES = 15, FESTIVAL_SERVED = 100,
    FESTIVAL_MEALS = 12, FESTIVAL_DINERS = 6, FESTIVAL_DISHES = 3,
    // After meal twelve, only a new diner or dish needed for a goal counts.
    FESTIVAL_LOG = FESTIVAL_MEALS + FESTIVAL_DINERS-1 + FESTIVAL_DISHES-1
};

typedef struct {
    CityId fish;
    uint64_t offer;
    int food;
} FestivalMeal;

typedef struct {
    uint64_t started; // Lifetime civilian meals at acceptance. Zero while idle.
    uint64_t eligible; // Bit per food, frozen at acceptance.
    int featured, dish_goal, count;
    FestivalMeal log[FESTIVAL_LOG];
} Festival;

typedef struct {
    int meals, diners, dishes;
    uint64_t foods;
    bool complete;
} FestivalProgress;

// Preview and active rounds use the same presentation. A featured dish is a suggestion.
bool festival_preview(const City *city, Festival *preview);
const Festival *festival_active(const City *city);
FestivalProgress festival_progress(const Festival *round);
bool festival_accept(City *city, const Festival *preview);
bool festival_cancel(City *city);
CityId festival_claim(City *city);

#endif
