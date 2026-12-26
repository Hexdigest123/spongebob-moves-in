#ifndef TOWN_EXPANSION_H
#define TOWN_EXPANSION_H

#include "core/housing.h"

typedef struct { uint64_t homes, meals; } CityProgress;
typedef struct { uint64_t plots, trees, pots; } CityGrowers;
typedef struct {
    CityProgress goal;
    Station station; // STATION_COUNT applies to every eligible chain.
    uint64_t locations;
} CityMilestone;

// Occupied civilian homes and their lifetime deliveries, local to this town.
CityProgress city_progress(const City *city);
// Zero previews the next unmet goal, one the goal after it.
CityMilestone city_milestone(CityProgress progress, int ahead);
// Extra spaces earned from civilian progress, independent of shop ownership and storage.
CityGrowers city_earned_growers(CityProgress progress);

enum { CITY_PLOT_PRICE = 400, CITY_POT_PRICE = 400 };
// The three allowances below cap earned spaces at the current layout capacities.
int city_plot_allowance(CityProgress progress);
// Total earned capacity; only placed plots contribute to day_slots(FARM).
int city_plot_limit(const City *city, const FirstDay *day);
// Next earned purchase, Story first. Zero when no plot is available.
int city_plot_price(const City *city, const FirstDay *day);

// The original Flower Shop serves both the free and paid pots.
int city_pot_allowance(CityProgress progress);
int city_pot_limit(const City *city, const FirstDay *day);
bool city_pot_available(const City *city, const FirstDay *day, int lot); // excludes wallet check

// Additional tree spaces across all kinds. The original market controls
// the orchard even in a town without any extra shops.
int city_tree_allowance(CityProgress progress);
int city_orchard_capacity(const City *city, const FirstDay *day);
// Per kind, including the Story allowance.
int city_tree_limit(const City *city, const FirstDay *day, int kind);
// Stage a purchase for place_build; publish only after rebuilding the layout.
bool orchard_plant_next(const City *city, const FirstDay *day, Object tree, FirstDay *next);

// The allowance includes the original shop, even before it opens. Other
// stations have zero allowance, kind -1 and an empty name.
uint64_t city_allowance(CityProgress progress, Station s);
int chain_kind(Station s);
const char *chain_name(Station s);
bool chain_open(const FirstDay *day, Station s);
// No civilian goal for the original or an ineligible station. Goal counters
// beyond the representable range saturate individually at UINT64_MAX.
CityProgress chain_goal(Station s, uint64_t locations);

#endif
