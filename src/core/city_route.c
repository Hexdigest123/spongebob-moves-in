#include "core/city_route.h"
#include "core/city_internal.h" // CITY_DYNAMIC
#include "core/scenery.h"

#include <limits.h>
#include <stdlib.h>

typedef struct { int left, top, right, bottom, facing; } Bounds;

static bool destination(const City *city, CityId id, Bounds *out)
{
    CityRecord r;
    if (!id || !city_get(city,id,&r) || r.type != CITY_BUILDING ||
        r.building.placement != CITY_PLACED) return false;
    Object o = r.building.object;
    if (city_at(city,(Cell){o.x,o.y}) != id) return false;
    // Occupied rectangles include the school's actual compact or expanded campus.
    Bounds b = {o.x,o.y,o.x,o.y,r.building.facing};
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
    return gap(c.x,b.left,b.right) + gap(c.y,b.top,b.bottom) == 1;
}

static bool entrance_side(Cell c, Bounds b)
{
    if (b.facing == 2) return c.x < b.left;
    if (b.facing == 3) return c.y < b.top;
    return true;
}

static bool closer(Cell a, Cell b, Bounds edge)
{
    uint64_t ax = gap(a.x,edge.left,edge.right), ay = gap(a.y,edge.top,edge.bottom);
    uint64_t bx = gap(b.x,edge.left,edge.right), by = gap(b.y,edge.top,edge.bottom);
    // Each squared gap fits in 64 bits, but their sum can need 65.
    if (ax >= bx) return ay < by && ax*ax - bx*bx < by*by - ay*ay;
    return ay <= by || bx*bx - ax*ax > ay*ay - by*by;
}

// Only discovered cells need storage. Parent and hash entries are indices
// so reallocations cannot invalidate a path or change the search order.
typedef struct { Cell cell; size_t parent, next; } Stop;
typedef struct {
    Stop *stops;
    size_t *lookup; // One-based stop indices, zero for an empty bucket.
    size_t count, capacity;
} Search;

static size_t bucket(const Search *s, Cell c)
{
    size_t mask = 2*s->capacity-1;
    size_t pos = cell_hash(c.x,c.y) & mask;
    while (s->lookup[pos]) {
        Cell seen = s->stops[s->lookup[pos]-1].cell;
        if (seen.x == c.x && seen.y == c.y) break;
        pos = (pos+1) & mask;
    }
    return pos;
}

static bool discover(Search *s, Cell c, size_t parent, size_t *head)
{
    size_t pos = s->capacity ? bucket(s,c) : 0;
    if (s->capacity && s->lookup[pos]) return true;
    if (s->count == s->capacity) {
        if (s->capacity > SIZE_MAX/sizeof(Stop)/2 ||
            s->capacity > SIZE_MAX/sizeof(size_t)/4) return false;
        size_t cap = s->capacity ? 2*s->capacity : 32;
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
        s->capacity = cap;
        for (size_t i = 0; i < s->count; ++i)
            lookup[bucket(s,stops[i].cell)] = i+1;
        pos = bucket(s,c);
    }
    s->stops[s->count] = (Stop){c,parent,*head};
    *head = ++s->count;
    s->lookup[pos] = *head;
    return true;
}

static bool walkable(const City *city, Cell c)
{
    return city_owned(city,c) && !city_at(city,c) && !city_obstacle(city,c);
}

typedef enum { SEEK_STREET, FOLLOW_STREET, EXPANDED } SearchMode;
enum { PAVED_COST = 1, SAND_COST = 3, BUCKETS = SAND_COST+1 };

// Dial's algorithm: all incoming steps to a cell have the same cost, so
// its first discovery from a settled predecessor is optimal. Prepending
// within each cost bucket also preserves streets.c's unit-cost tie order.
static bool search(Search *s, const City *city, Cell start, Bounds house,
                   SearchMode mode, size_t *goal)
{
    static const Cell steps[] = {{-1,0},{0,1},{1,0},{0,-1}};
    size_t pending[BUCKETS] = {0}; // One-based stop indices.
    if (!discover(s,start,0,&pending[0])) return false;
    Bounds edge = house;
    if (house.facing == 2) edge.right = edge.left;
    if (house.facing == 3) edge.bottom = edge.top;
    size_t best = SIZE_MAX, fallback = SIZE_MAX;
    bool found_end = false;
    for (size_t done = 0, layer = 0; done < s->count; layer = (layer+1)%BUCKETS) {
        while (pending[layer]) {
            size_t i = pending[layer]-1;
            pending[layer] = s->stops[i].next;
            ++done;
            Cell c = s->stops[i].cell;
            bool paved = city_paved(city,c);
            bool beside = adjacent(c,house);
            bool entrance = beside && entrance_side(c,house);
            if (mode == SEEK_STREET ? paved : entrance) {
                *goal = i;
                return true;
            }
            if (entrance && best == SIZE_MAX) best = i;
            if (beside && fallback == SIZE_MAX) fallback = i;
            int degree = 0;
            for (int k = 0; k < 4; ++k) {
                int64_t x = (int64_t)c.x+steps[k].x, y = (int64_t)c.y+steps[k].y;
                if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX) continue;
                Cell n = {(int)x,(int)y};
                if (mode != EXPANDED && !town_inside(n)) continue;
                bool road = city_paved(city,n);
                if ((mode == FOLLOW_STREET && !road) || !walkable(city,n)) continue;
                degree += road;
                size_t cost = mode == EXPANDED && !road ? SAND_COST : PAVED_COST;
                if (!discover(s,n,i,&pending[(layer+cost)%BUCKETS])) return false;
            }
            // A real street end wins over an interior tile, even on a loop
            // with a branch. Equal gaps retain the first (least costly) path.
            bool end = degree <= 1;
            if (paved && (best == SIZE_MAX || (end && !found_end) ||
                (end == found_end && closer(c,s->stops[best].cell,edge)))) {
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

CityRoute city_route(const City *city, Cell start, CityId building)
{
    Bounds house;
    if (!city || !destination(city,building,&house) || !walkable(city,start))
        return (CityRoute){.status=CITY_ROUTE_INVALID};
    if (adjacent(start,house) && entrance_side(start,house))
        return (CityRoute){.status=CITY_ROUTE_ENTRANCE};

    CityRoute route = {0};
    bool expanded = building >= CITY_DYNAMIC || !town_inside(start) ||
                    !town_inside((Cell){house.left,house.top}) ||
                    !town_inside((Cell){house.right,house.bottom});
    SearchMode mode = expanded ? EXPANDED : city_paved(city,start) ? FOLLOW_STREET : SEEK_STREET;
    for (;;) {
        Search s = {0};
        size_t goal = SIZE_MAX;
        bool ok = search(&s,city,start,house,mode,&goal);
        if (ok && goal != SIZE_MAX) {
            start = s.stops[goal].cell;
            ok = append_path(&route,&s,goal);
        }
        free(s.lookup);
        free(s.stops);
        if (!ok || goal == SIZE_MAX) {
            free(route.hops);
            return (CityRoute){.status=ok ? CITY_ROUTE_BLOCKED : CITY_ROUTE_NO_MEMORY};
        }
        if (mode != SEEK_STREET || !city_paved(city,start)) break;
        mode = FOLLOW_STREET;
    }
    route.status = adjacent(start,house) && entrance_side(start,house) ?
                   CITY_ROUTE_ENTRANCE : CITY_ROUTE_TRANSFER;
    return route;
}

void city_route_free(CityRoute *route)
{
    if (!route) return;
    free(route->hops);
    *route = (CityRoute){0};
}
