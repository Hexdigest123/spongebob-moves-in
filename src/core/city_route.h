#ifndef TOWN_CITY_ROUTE_H
#define TOWN_CITY_ROUTE_H

#include "core/city.h"

typedef enum {
    CITY_ROUTE_INVALID,   // No placed building at this ID, or an unwalkable start.
    CITY_ROUTE_BLOCKED,   // Neither a street nor a footprint edge is reachable.
    CITY_ROUTE_ENTRANCE,  // At the entrance, ready to walk in.
    CITY_ROUTE_TRANSFER,  // At another edge or a disconnected street; transfer needed.
    CITY_ROUTE_NO_MEMORY
} CityRouteStatus;

typedef struct {
    CityRouteStatus status;
    Cell *hops;   // Walking order, excluding start. NULL for zero hops.
    size_t count; // Number of cardinal steps, independent of routing costs.
} CityRoute;

// Classic trips to original buildings approach the nearest street and stay
// on its paving, or use sand if no street is reachable. Live towns with
// outer land and trips to dynamic buildings seek the lowest-cost walk to an
// entrance (paving 1, sand 3), transferring only if no entrance is reachable.
// Both successful statuses allow zero hops. Replan by the same ID after edits.
// The caller owns the returned path independently of the city's lifetime.
CityRoute city_route(const City *city, Cell start, CityId building);

// An expanded search that finishes without an entrance has visited every
// cell reachable from its start. The callback may query this set only
// during the call. Partial searches (including allocation failures) never report it.
typedef struct CitySearch CitySearch;
typedef void (*CityBlockedFn)(const CitySearch *visited, size_t count, void *context);
bool city_route_visited(const CitySearch *visited, Cell cell);
CityRoute city_route_probe(const City *city, Cell start, CityId building,
                           CityBlockedFn blocked, void *context);

// Zero once per batch of counter candidates on the same unchanged map.
// Cache only step costs. Each candidate still needs its own search and ties.
enum { CITY_COST_SIDE = 32*DAY_EDGE };
typedef struct { uint8_t tiles[CITY_COST_SIDE][CITY_COST_SIDE]; } CityRouteCosts;
CityRoute city_route_candidate(const City *city, Cell start, CityId building,
                               CityBlockedFn blocked, void *context, CityRouteCosts *costs);
// Route to an exact walkable cell. Success is CITY_ROUTE_ENTRANCE, including
// a zero-hop route when already there. An isolated goal has no transfer.
CityRoute city_route_cell(const City *city, Cell start, Cell goal);
void city_route_free(CityRoute *route);

// Index of the landing with the most reachable cells, then access to home,
// then the earliest in the caller's preference order. Supply distinct,
// walkable choices. On allocation failure keep the first choice.
size_t city_route_landing(const City *city, CityId home, const Cell *choices, size_t count);

#endif
