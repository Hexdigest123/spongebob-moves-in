#ifndef TOWN_DEMAND_H
#define TOWN_DEMAND_H

#include "core/city.h"

#include <stddef.h>
#include <stdint.h>

typedef enum {
    DEMAND_ALL, DEMAND_STORY, DEMAND_CIVILIANS, DEMAND_READY, DEMAND_ASSIGNED, DEMAND_FILTERS
} DemandFilter;

typedef struct {
    size_t story, civilians, assigned, wanted; // Assigned diners are included in civilians.
    int stock, held;    // Physical pantry stock and all counter portions, respectively.
    int reserved, spare; // Story orders with priority and pantry stock free for civilians.
    int ready, cooking; // Servings, including the full yield of each job.
    size_t missing, make;
    int slots, active; // Station capacity and occupied slots, including pending pickups.
    int ingredient;    // Largest direct pantry shortfall, or -1.
    size_t shortage;
} DishDemand;

typedef struct { DishDemand dish[FOOD_COUNT]; } CityDemand;
typedef struct { size_t waiting, assigned; } ShopDemand;

// Recompute spare, wanted (unassigned), missing (before pickups) and make (after jobs).
void demand_totals(DishDemand *dish);

// Filters affect diners only. Supply is shared by the entire town.
void city_demand(const City *city, const FirstDay *day, DemandFilter filter, CityDemand *out);
// All dishes from this food's producer, with the current filter and all pages.
ShopDemand shop_demand(const CityDemand *summary, int food);

typedef struct {
    int resident;   // Story ID, or -1 for a civilian.
    CityId fish;
    size_t address; // One-based permanent address. Zero for Story, as are fish and offer.
    int food;
    int ticks;      // Active ticks to expiry, or -1 for an untimed wish.
    uint64_t offer;
    int counter;    // Counter ID for counter_name(), or zero if unassigned.
} Diner;

// Food -1 selects all dishes. Returns the total before pagination, even with rows == NULL.
size_t city_diners(const City *city, const FirstDay *day, DemandFilter filter, int food,
                   size_t skip, Diner *rows, size_t capacity);

#endif
