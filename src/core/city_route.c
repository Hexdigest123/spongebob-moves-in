#include "core/city_route.h"
#include "core/city_internal.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int left, top, right, bottom, facing; bool front; } Bounds;
static const Cell steps[] = {{-1,0},{0,1},{1,0},{0,-1}};

static bool live_streets(const City *city)
{
    return city->attached && (city->story->outer_parcels || city->home_count);
}

static bool destination(const City *city, CityId id, Bounds *out)
{
    CityRecord r;
    if (!id || !city_get(city,id,&r) || r.type != CITY_BUILDING ||
        r.building.placement != CITY_PLACED) return false;
    Object o = r.building.object;
    if (city_at(city,(Cell){o.x,o.y}) != id) return false;
    // Branches use the same visible edges as the originals. The Lagoon board and
    // Plankton's parade only need a place to stand beside the lot.
    bool front = live_streets(city) && (id < CITY_DYNAMIC || city_location(city,id)) &&
                 o.kind != GOO_SIGN && o.kind != CHUM_BUCKET;
    Bounds b = {o.x,o.y,o.x,o.y,r.building.facing,front};
    // Occupied rectangles include the school's actual compact or expanded campus.
    while (b.right < INT_MAX && city_at(city,(Cell){b.right+1,o.y}) == id) ++b.right;
    while (b.bottom < INT_MAX && city_at(city,(Cell){o.x,b.bottom+1}) == id) ++b.bottom;
    *out = b;
    return true;
}

static uint64_t gap(int v, int lo, int hi)
{
    if (v < lo) return (uint64_t)((int64_t)lo-v);
    if (v > hi) return (uint64_t)((int64_t)v-hi);
    return 0;
}

static bool adjacent(Cell c, Bounds b)
{
    uint64_t dx = gap(c.x,b.left,b.right);
    return dx <= 1 && dx + gap(c.y,b.top,b.bottom) == 1;
}

static bool entrance_side(Cell c, Bounds b)
{
    if (b.facing == 2) return c.x < b.left;
    if (b.facing == 3) return c.y < b.top;
    return !b.front || c.x > b.right || c.y > b.bottom;
}

static bool closer(Cell a, Cell b, Bounds edge, bool cheaper)
{
    uint64_t ax = gap(a.x,edge.left,edge.right), ay = gap(a.y,edge.top,edge.bottom);
    uint64_t bx = gap(b.x,edge.left,edge.right), by = gap(b.y,edge.top,edge.bottom);
    // Each squared gap fits in 64 bits, but their sum can need 65.
    uint64_t da = ax*ax + ay*ay, db = bx*bx + by*by;
    bool carry_a = da < ax*ax, carry_b = db < bx*bx;
    if (carry_a != carry_b) return carry_b;
    return da < db || (da == db && cheaper);
}

typedef enum { SEEK_STREET, FOLLOW_STREET, EXPANDED, EXACT } SearchMode;
enum { PAVED_COST = 1, SAND_COST = 3, BUCKETS = 8 };
// A power of two makes wrapping cheap. A step raises g+h by at most
// twice the sand cost, so distinct pending priorities cannot share a slot.
_Static_assert(BUCKETS > 2*SAND_COST, "Route queue must span all pending costs");

typedef struct {
    Bounds edge;
    bool exact;
    uint64_t road_min, road_limit; // Range of remaining distances that may have paving.
} Target;

static uint64_t remaining(Cell c, const Target *t)
{
    Bounds b = t->edge;
    uint64_t d = gap(c.x,b.left,b.right) + gap(c.y,b.top,b.bottom);
    // A building trip stops one step short of the footprint or required edge.
    return d && !t->exact ? d-1 : d;
}

// For long trips, bound the distances at which a road or planks can possibly help.
// Cap this work by the length of the trip: local routes in big towns need
// only the ordinary Manhattan heuristic and never scan the parcel list.
static void road_range(Target *t, const City *city, Cell start)
{
    uint64_t distance = remaining(start,t);
    if (distance < DAY_EDGE || city->count > distance) {
        t->road_limit = UINT64_MAX;
        return;
    }
    t->road_min = UINT64_MAX;
    for (size_t i = 0; i < city->count; ++i) {
        const CityParcel *p = &city->parcels[i];
        for (int j = 0; j < CITY_CELLS; ++j) {
            if (!((p->edits[j] | p->planks) & CITY_ROAD)) continue;
            Cell c = {p->at.x*DAY_EDGE+j%DAY_EDGE,p->at.y*DAY_EDGE+j/DAY_EDGE};
            uint64_t d = remaining(c,t);
            if (d < t->road_min) t->road_min = d;
            if (d >= t->road_limit) t->road_limit = d+1;
        }
    }
    if (!t->road_limit) t->road_min = 0;
}

// A*: each distance from d-1 down to zero must be entered at least once.
// Outside the road range it costs three to enter, inside at least one.
// Thus h drops by at most the step cost, and g+h increases by 0..6.
// Classic searches keep h=0 and their original LIFO ties.
static uint64_t estimate(Cell c, const Target *target)
{
    if (!target) return 0;
    uint64_t d = remaining(c,target);
    uint64_t sand = d < target->road_min ? d : target->road_min;
    if (d > target->road_limit) sand += d-target->road_limit;
    return d + (SAND_COST-PAVED_COST)*sand;
}

// Change in distance to an interval on the axis of a single step.
static int gap_change(int from, int step, int lo, int hi)
{
    if (step < 0) return (from <= lo) - (from > hi);
    return (from >= hi) - (from < lo);
}

// Only discovered cells need storage. Parent and hash entries are indices
// so reallocations cannot invalidate a path or change the search order.
typedef struct { Cell cell; size_t parent, cost, prev, next; } Stop;

// A direct index near the trip midpoint avoids probing and rehashing
// thousands of stops. On a longer detour revert to the sparse index.
enum { SIDE = 176, BLOCKED = UINT16_MAX };
_Static_assert(SIDE*SIDE < BLOCKED, "Local stop indices must fit below the blocked sentinel");
typedef struct CitySearch {
    Stop *stops;
    size_t *lookup; // One-based stop indices, zero for an empty bucket.
    size_t count, capacity;
    size_t pending[BUCKETS];
    unsigned row_shift; // 64 - log2(number of lookup slots).
    CitySteps steps;
    CityRouteCosts *costs;
    unsigned left, top;
    uint16_t *local;
} Search;

#define PROBE_STEP UINT32_C(0x85ebca6b)
_Static_assert(PROBE_STEP % 2, "Triangular probes require an odd multiplier");

static inline size_t bucket(const Search *s, Cell c)
{
    size_t mask = 2*s->capacity-1;
    // Take the high bits of the golden-ratio product so successive rows
    // stay well separated as the table grows. Keep neighbors contiguous.
    uint64_t row = (uint64_t)c.y * UINT64_C(0x9e3779b97f4a7c15);
    size_t pos = ((size_t)c.x + (row >> s->row_shift)) & mask;
    size_t stride = 0;
    while (s->lookup[pos]) {
        Cell seen = s->stops[s->lookup[pos]-1].cell;
        if (seen.x == c.x && seen.y == c.y) break;
        // Spread probes beyond the occupied run. An odd multiplier keeps
        // triangular probing a permutation of the power-of-two table.
        stride += PROBE_STEP;
        pos = (pos + stride) & mask;
    }
    return pos;
}

static void reindex(Search *s)
{
    for (size_t i = 0; i < s->count; ++i)
        s->lookup[bucket(s,s->stops[i].cell)] = i+1;
}

bool city_route_visited(const CitySearch *visited, Cell cell)
{
    if (visited->local) {
        unsigned x = cell.x-visited->left, y = cell.y-visited->top;
        if (x >= SIDE || y >= SIDE) return false;
        unsigned index = visited->local[y*SIDE+x];
        return index && index != BLOCKED;
    }
    return visited->lookup[bucket(visited,cell)] != 0;
}

static void dequeue(Search *s, size_t i, size_t layer)
{
    Stop *stop = &s->stops[i];
    if (stop->prev) s->stops[stop->prev-1].next = stop->next;
    else s->pending[layer] = stop->next;
    if (stop->next) s->stops[stop->next-1].prev = stop->prev;
}

// In weighted searches a discovered cell's cost already includes the
// price of entering it. Its parent is settled, and the map is fixed.
// The start has no incoming step; classic searches count hops instead.
static inline int entry_cost(Search *s, size_t index, const Target *target,
                             const City *city, Cell c)
{
    if (target && index > 1) {
        const Stop *stop = &s->stops[index-1];
        return (int)(stop->cost - s->stops[stop->parent].cost);
    }
    // The counter queue often crosses the same streets for many diners.
    // Center its window on the original town; farther cells use live parcels.
    if (!s->costs) return city_route_step(city,c,&s->steps);
    unsigned x = (unsigned)c.x+(CITY_COST_SIDE-TOWN_SIZE)/2;
    unsigned y = (unsigned)c.y+(CITY_COST_SIDE-TOWN_SIZE)/2;
    if (x >= CITY_COST_SIDE || y >= CITY_COST_SIDE)
        return city_route_step(city,c,&s->steps);
    uint8_t *tile = &s->costs->tiles[y][x];
    if (!*tile) *tile = 1+city_route_step(city,c,&s->steps); // Zero means unchecked.
    return *tile-1;
}

static bool grow(Search *s)
{
    if (s->capacity > SIZE_MAX/sizeof(Stop)/2 ||
        s->capacity > SIZE_MAX/sizeof(size_t)/4) return false;
    enum { INITIAL_BITS = 5 };
    size_t cap = s->capacity ? 2*s->capacity : 1u << INITIAL_BITS;
    size_t *lookup = calloc(2*cap,sizeof *lookup);
    if (!lookup) return false;
    Stop *stops = realloc(s->stops,cap*sizeof *stops);
    if (!stops) {
        free(lookup);
        return false;
    }
    free(s->lookup);
    s->lookup = lookup;
    s->stops = stops;
    s->row_shift = s->capacity ? s->row_shift-1 : 64-INITIAL_BITS-1;
    s->capacity = cap;
    // Reserve the ordinary lookup at the same time even if the local
    // window still fits. Crossing its edge must never require allocation.
    if (!s->local) reindex(s);
    return true;
}

static inline void enqueue(Search *s, size_t pos, size_t index, Cell c,
                           size_t parent, size_t cost, uint64_t h)
{
    if (index) {
        // Consistency guarantees that an improved stop is still pending.
        dequeue(s,index-1,(s->stops[index-1].cost+h)%BUCKETS);
    } else {
        index = ++s->count;
        if (s->local) s->local[pos] = index;
        else s->lookup[pos] = index;
    }
    size_t *head = &s->pending[(cost+h)%BUCKETS];
    if (*head) s->stops[*head-1].prev = index;
    s->stops[index-1] = (Stop){c,parent,cost,0,*head};
    *head = index;
}

static bool search(Search *s, const City *city, Cell start, Bounds house,
                   SearchMode mode, size_t *goal)
{
    Bounds edge = house;
    if (house.facing == 2) edge.right = edge.left;
    if (house.facing == 3) edge.bottom = edge.top;
    bool exact = mode == EXACT;
    Target trip = {.edge=edge,.exact=exact};
    Target *target = mode == EXPANDED || exact ? &trip : NULL;
    if (target) road_range(target,city,start);
    if (!grow(s)) return false;
    uint64_t first = estimate(start,target);
    // Unsigned offsets also handle a window extending past INT_MIN.
    s->left = (unsigned)(((int64_t)start.x+house.left)/2)-SIDE/2;
    s->top = (unsigned)(((int64_t)start.y+house.top)/2)-SIDE/2;
    unsigned x = start.x-s->left, y = start.y-s->top;
    // Small searches cost less than clearing the window.
    if (!target || remaining(start,target) < 14 || x >= SIDE || y >= SIDE) s->local = NULL;
    else memset(s->local,0,SIDE*SIDE*sizeof *s->local);
    enqueue(s,s->local ? y*SIDE+x : bucket(s,start),0,start,0,0,first);
    size_t layer = first%BUCKETS;
    size_t best = SIZE_MAX, fallback = SIZE_MAX;
    bool found_end = false;
    for (size_t done = 0; done < s->count; layer = (layer+1)%BUCKETS) {
        while (s->pending[layer]) {
            size_t i = s->pending[layer]-1;
            // This stop is always the head, so it has no predecessor to unlink.
            size_t top = s->stops[i].next;
            s->pending[layer] = top;
            if (top) s->stops[top-1].prev = 0;
            ++done;
            Cell c = s->stops[i].cell;
            // Inside the rim all four neighbors fit. On the rim rebuild
            // once, in discovery order, without touching the priority queue.
            unsigned col = c.x-s->left, row = c.y-s->top;
            if (s->local && (col-1 >= SIDE-2 || row-1 >= SIDE-2)) {
                s->local = NULL;
                reindex(s);
            }
            size_t cost = s->stops[i].cost;
            if (exact && c.x == house.left && c.y == house.top) {
                *goal = i;
                return true;
            }
            bool paved = !exact && entry_cost(s,i+1,target,city,c) == PAVED_COST;
            bool beside = !exact && adjacent(c,house);
            bool entrance = beside && entrance_side(c,house);
            if (mode == SEEK_STREET ? paved : entrance) {
                *goal = i;
                return true;
            }
            if (entrance && best == SIZE_MAX) best = i;
            if (beside && (fallback == SIZE_MAX || cost < s->stops[fallback].cost)) fallback = i;
            int degree = 0;
            size_t parent = s->stops[i].parent;
            Cell previous = s->stops[parent].cell;
            // Going back cannot improve the parent. Count its pavement
            // for street ends, without looking up that neighbor again.
            if (i && paved) degree += entry_cost(s,parent+1,target,city,previous) == PAVED_COST;
            // Let the compiler specialize each cardinal offset in the hot loop.
#if defined(__GNUC__) && __GNUC__ >= 8
#pragma GCC unroll 4
#endif
            for (int k = 0; k < 4; ++k) {
                int64_t x = (int64_t)c.x+steps[k].x, y = (int64_t)c.y+steps[k].y;
                if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX) continue;
                Cell n = {(int)x,(int)y};
                if (!target && !town_inside(n)) continue;
                if (n.x == previous.x && n.y == previous.y) continue;
                size_t pos, index;
                if (s->local) {
                    pos = (row+steps[k].y)*SIDE+(col+steps[k].x);
                    index = s->local[pos];
                    if (index == BLOCKED) continue;
                } else {
                    pos = bucket(s,n);
                    index = s->lookup[pos];
                }
                // No step costs less than one. Only a paved stop still needs
                // to count exits when this neighbor cannot improve.
                if (index && !paved && s->stops[index-1].cost <= cost+1) continue;
                int step = entry_cost(s,index,target,city,n);
                if (!step) {
                    if (s->local) s->local[pos] = BLOCKED;
                    continue;
                }
                if (mode == FOLLOW_STREET && step != PAVED_COST) continue;
                degree += step == PAVED_COST;
                size_t next = cost+(target ? step : 1);
                if (index && s->stops[index-1].cost <= next) continue;
                if (!index && s->count == s->capacity) {
                    if (!grow(s)) return false;
                    if (!s->local) pos = bucket(s,n);
                }
                uint64_t h;
                if (target && target->road_limit == UINT64_MAX) {
                    // Plain Manhattan: only the moving axis changes. Both
                    // stops are outside any building, so its -1 cancels.
                    // The queue only needs h modulo BUCKETS; layer is g+h.
                    int delta = steps[k].x ? gap_change(c.x,steps[k].x,edge.left,edge.right) :
                                             gap_change(c.y,steps[k].y,edge.top,edge.bottom);
                    h = layer + BUCKETS + delta - cost%BUCKETS;
                } else h = estimate(n,target);
                enqueue(s,pos,index,n,i,next,h);
            }
            // A real street end wins over an interior tile, even on a loop
            // with a branch. A* can settle equal gaps in either cost order.
            bool end = degree <= 1;
            if (paved && (best == SIZE_MAX || (end && !found_end) ||
                (end == found_end && closer(c,s->stops[best].cell,edge,cost < s->stops[best].cost)))) {
                best = i;
                found_end = end;
            }
        }
    }
    // A non-entrance edge is a better transfer than a distant street end.
    if (fallback != SIZE_MAX && (mode != SEEK_STREET || best == SIZE_MAX)) best = fallback;
    *goal = best;
    return true;
}

static bool append_path(CityRoute *route, const Search *s, size_t goal)
{
    if (!goal) return true;
    size_t length = 0;
    for (size_t i = goal; i; i = s->stops[i].parent) ++length;
    if (length > SIZE_MAX/sizeof(Cell) - route->count) return false;
    size_t count = route->count + length;
    Cell *hops = realloc(route->hops,count*sizeof *hops);
    if (!hops) return false;
    route->hops = hops;
    route->count = count;
    for (size_t i = goal; i; i = s->stops[i].parent) hops[--count] = s->stops[i].cell;
    return true;
}

static CityRoute plan(const City *city, Cell start, Bounds house, SearchMode mode,
                      CityBlockedFn blocked, void *context, CityRouteCosts *costs)
{
    CityRoute route = {0};
    for (;;) {
        uint16_t local[SIDE*SIDE];
        Search s = {.local=local,.costs=costs};
        size_t goal = SIZE_MAX;
        bool ok = search(&s,city,start,house,mode,&goal);
        if (ok && goal != SIZE_MAX) {
            start = s.stops[goal].cell;
            ok = append_path(&route,&s,goal);
        }
        // EXPANDED stops early only at a qualifying entrance. A transfer
        // or a blocked walk proves that this whole component has no door.
        if (blocked && ok && mode == EXPANDED &&
            (goal == SIZE_MAX || !adjacent(start,house) || !entrance_side(start,house)))
            blocked(&s,s.count,context);
        free(s.lookup);
        free(s.stops);
        if (!ok || goal == SIZE_MAX) {
            free(route.hops);
            return (CityRoute){.status=ok ? CITY_ROUTE_BLOCKED : CITY_ROUTE_NO_MEMORY};
        }
        if (mode != SEEK_STREET || !city_paved(city,start)) break;
        mode = FOLLOW_STREET;
    }
    route.status = mode == EXACT || (adjacent(start,house) && entrance_side(start,house)) ?
                   CITY_ROUTE_ENTRANCE : CITY_ROUTE_TRANSFER;
    return route;
}

CityRoute city_route_cell(const City *city, Cell start, Cell goal)
{
    if (!city || !city_step_cost(city,start) || !city_step_cost(city,goal))
        return (CityRoute){.status=CITY_ROUTE_INVALID};
    return plan(city,start,(Bounds){goal.x,goal.y,goal.x,goal.y,0,false},EXACT,NULL,NULL,NULL);
}

CityRoute city_route(const City *city, Cell start, CityId building)
{
    return city_route_probe(city,start,building,NULL,NULL);
}

CityRoute city_route_probe(const City *city, Cell start, CityId building,
                           CityBlockedFn blocked, void *context)
{
    return city_route_candidate(city,start,building,blocked,context,NULL);
}

CityRoute city_route_candidate(const City *city, Cell start, CityId building,
                               CityBlockedFn blocked, void *context, CityRouteCosts *costs)
{
    Bounds house;
    if (!city || !destination(city,building,&house) || !city_step_cost(city,start))
        return (CityRoute){.status=CITY_ROUTE_INVALID};
    if (adjacent(start,house) && entrance_side(start,house))
        return (CityRoute){.status=CITY_ROUTE_ENTRANCE};
    // Even two original addresses may need a detour through outer land.
    bool expanded = live_streets(city) ||
                    building >= CITY_DYNAMIC || !town_inside(start) ||
                    !town_inside((Cell){house.left,house.top}) ||
                    !town_inside((Cell){house.right,house.bottom});
    SearchMode mode = expanded ? EXPANDED : city_paved(city,start) ? FOLLOW_STREET : SEEK_STREET;
    return plan(city,start,house,mode,blocked,context,costs);
}

void city_route_free(CityRoute *route)
{
    if (!route) return;
    free(route->hops);
    *route = (CityRoute){0};
}

// Flood from all landings at once. The sparse stop index doubles as a FIFO;
// each stop's parent names the landing that discovered it. When fronts meet,
// the earliest choice represents the combined area, including its whole queue.
typedef struct {
    size_t first, size, pending;
    bool door;
} Area;

static size_t representative(Area *areas, size_t i)
{
    while (areas[i].first != i) {
        areas[i].first = areas[areas[i].first].first;
        i = areas[i].first;
    }
    return i;
}

static size_t join_areas(Area *areas, size_t a, size_t b)
{
    size_t first = a < b ? a : b, other = a < b ? b : a;
    areas[other].first = first;
    areas[first].size += areas[other].size;
    areas[first].pending += areas[other].pending;
    areas[first].door |= areas[other].door;
    return first;
}

static bool better_area(Area a, Area b)
{
    if (a.size != b.size) return a.size > b.size;
    if (a.door != b.door) return a.door;
    return a.first < b.first;
}

static bool discover(Search *s, Cell c, size_t pos, size_t from)
{
    if (s->count == s->capacity) {
        if (!grow(s)) return false;
        pos = bucket(s,c);
    }
    s->stops[s->count] = (Stop){.cell=c,.parent=from};
    s->lookup[pos] = ++s->count;
    return true;
}

static size_t landing_search(Search *s, Area *areas, const City *city, CityId home,
                             const Cell *choices, size_t count)
{
    Bounds house;
    bool has_home = destination(city,home,&house);
    if (!grow(s)) return 0;
    for (size_t i = 0; i < count; ++i) {
        if (!discover(s,choices[i],bucket(s,choices[i]),i)) return 0;
        areas[i] = (Area){.first=i,.size=1,.pending=1};
    }
    size_t active = count, best = count;
    for (size_t i = 0; i < s->count; ++i) {
        size_t a = representative(areas,s->stops[i].parent);
        // Only one front left, already larger than every finished pocket.
        // This also ends an ordinary departure as soon as all choices meet.
        if (active == 1 && (best == count || areas[a].size > areas[best].size)) return a;
        Cell c = s->stops[i].cell;
        if (has_home && adjacent(c,house) && entrance_side(c,house)) areas[a].door = true;
        for (int k = 0; k < 4; ++k) {
            int64_t x = (int64_t)c.x+steps[k].x, y = (int64_t)c.y+steps[k].y;
            if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX) continue;
            Cell n = {(int)x,(int)y};
            size_t pos = bucket(s,n), index = s->lookup[pos];
            if (!index) {
                if (!city_route_step(city,n,&s->steps)) continue;
                if (!discover(s,n,pos,a)) return 0;
                ++areas[a].size;
                ++areas[a].pending;
                continue;
            }
            size_t b = representative(areas,s->stops[index-1].parent);
            if (a == b) continue;
            a = join_areas(areas,a,b);
            --active;
        }
        if (--areas[a].pending) continue;
        --active;
        if (best == count || better_area(areas[a],areas[best])) best = a;
    }
    return best;
}

size_t city_route_landing(const City *city, CityId home, const Cell *choices, size_t count)
{
    if (!city || !choices || count < 2) return 0;
    Area *areas = calloc(count,sizeof *areas);
    if (!areas) return 0;
    Search s = {0};
    size_t best = landing_search(&s,areas,city,home,choices,count);
    free(s.lookup);
    free(s.stops);
    free(areas);
    return best;
}
