#include "core/city_internal.h"
#include "core/city_route.h"

#include <limits.h>
#include <stdlib.h>

typedef struct {
    CityHome *home;
    int ticks;
    int8_t dx, dy; // First cardinal step, or zero at the door.
} Trip;

// Starts stay fixed throughout ranking, including a retry after a failed route.
static Cell trip_start(const CityHome *h)
{
    return h->elapsed ? h->next : h->cell;
}

static bool earlier(Trip a, Trip b)
{
    if (a.home->wish.age != b.home->wish.age) return a.home->wish.age > b.home->wish.age;
    if (a.ticks != b.ticks) return a.ticks < b.ticks;
    return a.home->fish < b.home->fish;
}

// Every entrance step is within DAY_EDGE cells of the first on each axis.
enum { LOCAL_SIDE = 2*DAY_EDGE+1 };
typedef struct {
    CityId address;
    Cell cells[2*DAY_EDGE];
    int doors;
    enum { UNCHECKED, ENCLOSED, BEYOND_LOCAL } reach;
    uint8_t local[(LOCAL_SIDE*LOCAL_SIDE+7)/8];
} Front;

static bool offset(Cell from, int dx, int dy, Cell *out)
{
    int64_t x = (int64_t)from.x+dx, y = (int64_t)from.y+dy;
    if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX) return false;
    *out = (Cell){(int)x,(int)y};
    return true;
}

static bool front_open(const City *city, CityId address, Front *front)
{
    CityRecord r;
    if (!address || !city_get(city,address,&r) || r.type != CITY_BUILDING) return false;
    Object o = r.building.object;
    Cell at = {o.x,o.y}, c;
    int facing = r.building.facing;
    Footprint f = oriented(footprints[o.kind],facing);
    *front = (Front){.address=address};
    // Let city_route handle future shops too large for the local check.
    if (f.w > DAY_EDGE || f.h > DAY_EDGE) return true;
    if (facing != 3)
        for (int y = 0; y < f.h; ++y) {
            if (offset(at,facing == 2 ? -1 : f.w,y,&c) && city_step_cost(city,c))
                front->cells[front->doors++] = c;
        }
    if (facing != 2)
        for (int x = 0; x < f.w; ++x) {
            if (offset(at,x,facing == 3 ? -1 : f.h,&c) && city_step_cost(city,c))
                front->cells[front->doors++] = c;
        }
    return front->doors != 0;
}

static int cell_index(Cell origin, Cell c)
{
    int64_t x = (int64_t)c.x-origin.x+DAY_EDGE, y = (int64_t)c.y-origin.y+DAY_EDGE;
    if (x < 0 || x >= LOCAL_SIDE || y < 0 || y >= LOCAL_SIDE) return -1;
    return (int)y*LOCAL_SIDE+(int)x;
}

static bool reached(const uint8_t *seen, int i)
{
    return i >= 0 && (seen[i/8] & (1u << (i%8)));
}

// Flood from *all* open steps, including disconnected edges. A local
// probe must finish inside its buffer to prove anyone is outside.
static bool enclosed(const City *city, Front *front)
{
    static const Cell delta[] = {{1,0},{0,1},{-1,0},{0,-1}};
    int queue[CITY_CELLS];
    if (!front->doors || front->doors > CITY_CELLS) return false;
    uint8_t *seen = front->local;
    Cell origin = front->cells[0];
    int count = front->doors;
    for (int i = 0; i < count; ++i) {
        int k = cell_index(origin,front->cells[i]);
        if (k < 0) return false;
        queue[i] = k;
        seen[k/8] |= 1u << (k%8);
    }
    for (int i = 0; i < count; ++i) {
        int x = queue[i]%LOCAL_SIDE-DAY_EDGE, y = queue[i]/LOCAL_SIDE-DAY_EDGE;
        for (int j = 0; j < 4; ++j) {
            Cell n;
            if (!offset(origin,x+delta[j].x,y+delta[j].y,&n)) continue;
            int k = cell_index(origin,n);
            if (reached(seen,k) || !city_step_cost(city,n)) continue;
            if (k < 0 || count == CITY_CELLS) return false;
            seen[k/8] |= 1u << (k%8);
            queue[count++] = k;
        }
    }
    return true;
}

// Every legal route must reach a door after the current stride (if any).
static Trip lower_bound(CityHome *h, const Front *front)
{
    Trip trip = {0};
    // Wishes age before service. Finish any stride already underway, then
    // allow only whole hops that arrive strictly before the expiry tick.
    if ((unsigned)h->elapsed >= HOUSE_STEP) return trip;
    Cell start = trip_start(h);
    int stride = h->elapsed ? HOUSE_STEP-h->elapsed : 0;
    int budget = WISH_TICKS-1-h->wish.age-stride;
    if (budget < 0) return trip;
    if (front->reach == ENCLOSED &&
        !reached(front->local,cell_index(front->cells[0],start))) return trip;
    int limit = budget/HOUSE_STEP;
    int64_t nearest = front->doors ? INT64_MAX : 0;
    for (int i = 0; i < front->doors; ++i) {
        Cell c = front->cells[i];
        int64_t d = llabs((int64_t)c.x-start.x)+llabs((int64_t)c.y-start.y);
        if (d < nearest) nearest = d;
    }
    if (nearest > limit) return trip;
    return (Trip){h,stride+(int)nearest*HOUSE_STEP,0,0};
}

// Only the heap search needs to distinguish an allocation failure from
// a blocked route and to mark other diners in the same component.
typedef struct {
    CityRouteCosts *costs;
    CityBlockedFn blocked;
    void *context;
    CityRouteStatus status;
} TripProbe;

// Keep only the next stride. A transfer to a street end or a different
// edge of the restaurant never qualifies as a walk to the counter.
static Trip approach(const City *city, const Front *front, Trip bound, TripProbe *probe)
{
    if (!bound.home) return bound;
    Trip trip = {0};
    CityHome *h = bound.home;
    int stride = h->elapsed ? HOUSE_STEP-h->elapsed : 0;
    int limit = (WISH_TICKS-1-h->wish.age-stride)/HOUSE_STEP;
    Cell start = trip_start(h);
    TripProbe single = {0};
    if (!probe) probe = &single;
    CityRoute route = city_route_candidate(city,start,front->address,probe->blocked,
                                           probe->context,probe->costs);
    probe->status = route.status;
    if (route.status == CITY_ROUTE_ENTRANCE && route.count <= (size_t)limit) {
        Cell next = route.count ? route.hops[0] : start;
        trip = (Trip){h,stride+(int)route.count*HOUSE_STEP,next.x-start.x,next.y-start.y};
    }
    city_route_free(&route);
    return trip;
}

static bool steer(City *city, CounterPortion *p, Trip trip, bool live)
{
    CityHome *h = trip.home;
    if (h->elapsed) return false; // Finish a legal stride, even after an edit.
    h->next = (Cell){h->cell.x+trip.dx,h->cell.y+trip.dy};
    if (trip.ticks) {
        h->rest = 0;
        h->left = trip.dx < trip.dy;
    } else if (live) {
        if (counter_serve(city,p,NULL)) return true;
        // A full wallet leaves the diner at this entrance with the same
        // offer. Its ordinary rest clock limits retries and survives saves.
        h->rest = SIM_HZ;
    }
    return false;
}

static bool follow(City *city, CounterPortion *p, int number, bool live)
{
    const CityHome *home = city_address(city,p->fish);
    if (home && counter_assigned(city,p->fish) == number) {
        if (live && (home->elapsed || home->rest)) return false;
        Front front;
        // An edit cannot serve a diner until at least the next live tick.
        if ((live || home->wish.age < WISH_TICKS-1) &&
            front_open(city,counter_location(city,number),&front)) {
            CityHome *h = city->homes+(home-city->homes);
            Trip trip = approach(city,&front,lower_bound(h,&front),NULL);
            if (trip.home) return steer(city,p,trip,live);
        }
    }
    counter_release(city,p->fish);
    return true;
}

// One line per dish and address, in counter and slot order.
enum { PORTIONS = COUNTER_SHOPS*COUNTER_SIZE };
typedef struct {
    Front *front;
    CounterPortion *portions[COUNTER_SIZE];
    int count, filled;
    Trip *waiting;
    int length, first;
} Line;

typedef struct {
    Line *lines[BRANCH_LIMIT];
    int count, stock;
} Dish;

static void consider(const City *city, CityHome *h, Line *line, int limit)
{
    const Trip *last = line->length == limit ? &line->waiting[limit-1] : NULL;
    if (last && h->wish.age < last->home->wish.age) return;
    Trip bound = lower_bound(h,line->front);
    if (!bound.home || (last && !earlier(bound,*last))) return;
    Trip trip = approach(city,line->front,bound,NULL);
    if (!trip.home) return;
    int pos = line->length;
    while (pos && earlier(trip,line->waiting[pos-1])) {
        if (pos < limit) line->waiting[pos] = line->waiting[pos-1];
        --pos;
    }
    if (pos < limit) line->waiting[pos] = trip;
    if (line->length < limit) ++line->length;
}

typedef struct { Trip trip; int line; bool exact, outside; } Candidate;

typedef struct {
    const Front *front;
    const Line *lines;
    Candidate *queue;
    size_t count;
} Remaining;

// The failed search already contains the diner's entire yard. Look up
// other starts in that set, leaving all other shops and exact trips alone.
static void exclude_outside(const CitySearch *visited, size_t cells, void *context)
{
    const Remaining *rest = context;
    // Many separate one-cell yards can make repeated queue scans quadratic.
    // Skip the scan when repeating a tiny search is cheaper. This only
    // controls how many routes we can prove blocked ahead of time.
    if (cells < rest->count/32) return;
    for (size_t i = 0; i < rest->count; ++i) {
        Candidate *c = rest->queue+i;
        if (c->exact || c->outside || rest->lines[c->line].front != rest->front) continue;
        c->outside = city_route_visited(visited,trip_start(c->trip.home));
    }
}

// Lines are created in counter and slot order. Preserve this last tie
// even when the earlier counter still has only a bound for the same fish.
static bool before(const Candidate *a, const Candidate *b)
{
    if (earlier(a->trip,b->trip)) return true;
    if (earlier(b->trip,a->trip)) return false;
    return a->line < b->line;
}

static void sift(Candidate *q, size_t n, size_t i)
{
    while (i < n/2) {
        size_t child = 2*i+1;
        if (child+1 < n && before(q+child+1,q+child)) ++child;
        if (!before(q+child,q+i)) break;
        Candidate tmp = q[i];
        q[i] = q[child];
        q[child] = tmp;
        i = child;
    }
}

// A route can only worsen its bound, so an exact heap minimum wins the
// original merge. No winner can be beyond its line's first K: skipping K
// different diners would already have consumed every portion of that dish.
// Reserve winners locally: serving at a door can change a wish's age.
static bool shortlist(const City *city, Line *lines, int portions, Candidate *q, size_t n)
{
    if (!n) return true;
    // No edits or service until the entire queue has been ranked. Discard
    // this snapshot on every return, including a failed search and retry.
    CityRouteCosts costs = {0};
    CityHome *chosen[PORTIONS];
    int picked = 0;
    for (size_t i = n/2; i; --i) sift(q,n,i-1);
    while (n && picked < portions) {
        Line *line = lines+q->line;
        CityHome *h = q->trip.home;
        bool skip = q->outside || line->length == line->count;
        for (int i = 0; !skip && i < picked; ++i) skip = chosen[i] == h;
        if (!skip) {
            if (q->exact) {
                chosen[picked++] = h;
                line->waiting[line->length++] = q->trip;
            } else {
                Remaining rest = {line->front,lines,q+1,n-1};
                TripProbe probe = {&costs,exclude_outside,&rest,CITY_ROUTE_INVALID};
                q->trip = approach(city,line->front,q->trip,&probe);
                if (probe.status == CITY_ROUTE_NO_MEMORY) return false;
                if (q->trip.home) {
                    q->exact = true;
                    sift(q,n,0);
                    continue;
                }
            }
        }
        q[0] = q[--n];
        sift(q,n,0);
    }
    return true;
}

static const Dish *requested(const CityHome *h, const Dish *menu)
{
    int food = h->wish.food;
    if ((unsigned)food >= FOOD_COUNT || !menu[food].stock || !civilian_hungry(h) ||
        h->wish.served == INT_MAX) return NULL;
    return &menu[food];
}

static bool rank_trips(const City *city, Line *lines, int count, const Dish *menu,
                       Candidate *q, Trip *waiting)
{
    // The heap saves only winners. On retry discard any partial picks and
    // keep the first K trips per line, where K is the supply of that dish.
    int portions = 0;
    for (int i = 0; i < count; ++i) {
        Line *line = &lines[i];
        line->length = 0;
        line->waiting = waiting;
        waiting += q ? line->count : menu[line->portions[0]->food].stock;
        portions += line->count;
    }

    size_t n = 0;
    for (size_t i = 0; i < city->home_count; ++i) {
        CityHome *h = city->homes+i;
        const Dish *dish = requested(h,menu);
        if (!dish || counter_assigned(city,h->fish)) continue;
        for (int k = 0; k < dish->count; ++k) {
            Line *line = dish->lines[k];
            Front *front = line->front;
            if (front->reach == UNCHECKED)
                front->reach = enclosed(city,front) ? ENCLOSED : BEYOND_LOCAL;
            if (!q) consider(city,h,line,dish->stock);
            else {
                Trip bound = lower_bound(h,front);
                if (bound.home) q[n++] = (Candidate){bound,(int)(line-lines),false,false};
            }
        }
    }
    return !q || shortlist(city,lines,portions,q,n);
}

static bool fill_lines(City *city, Line *lines, int count)
{
    // Merge the lines in priority order. A fish can appear at several
    // addresses; equal trips keep the first counter and slot in ID order.
    bool changed = false;
    for (;;) {
        Line *best = NULL;
        for (int i = 0; i < count; ++i) {
            Line *line = &lines[i];
            if (line->filled == line->count) continue;
            while (line->first < line->length) {
                Trip trip = line->waiting[line->first];
                if (civilian_hungry(trip.home) && !counter_assigned(city,trip.home->fish)) {
                    if (!best || earlier(trip,best->waiting[best->first])) best = line;
                    break;
                }
                ++line->first;
            }
        }
        if (!best) return changed;
        Trip trip = best->waiting[best->first++];
        CounterPortion *p = best->portions[best->filled++];
        p->fish = trip.home->fish;
        p->offer = trip.home->wish.offer;
        trip.home->rest = 0;
        steer(city,p,trip,true);
        changed = true;
    }
}

// Keep the larger retry buffer out of the ordinary assignment frame.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#endif
static bool retry_lines(City *city, Line *lines, int count, const Dish *menu)
{
    // Each portion contributes one slot per address selling its dish.
    // Only its own chain can sell it, at most BRANCH_LIMIT addresses.
    Trip waiting[PORTIONS*BRANCH_LIMIT];
    rank_trips(city,lines,count,menu,NULL,waiting);
    return fill_lines(city,lines,count);
}

static bool assign(City *city)
{
    Front fronts[COUNTER_SHOPS];
    Line lines[PORTIONS] = {0};
    Dish menu[FOOD_COUNT] = {0};
    int count = 0;
    for (int i = 0; i < COUNTER_SHOPS; ++i) {
        if (counter_count(city,i+1,-1) == counter_claimed(city,i+1,-1)) continue;
        if (!front_open(city,counter_location(city,i+1),&fronts[i])) continue;
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            CounterPortion *p = &city->counters[i][j];
            if (!p->food || p->fish || !counter_accepts(city->story,i+1,p->food)) continue;
            Dish *dish = &menu[p->food];
            Line *line = dish->count ? dish->lines[dish->count-1] : NULL;
            if (!line || line->front != &fronts[i]) {
                line = dish->lines[dish->count++] = &lines[count++];
                line->front = &fronts[i];
            }
            line->portions[line->count++] = p;
            ++dish->stock;
        }
    }
    if (!count) return false;

    // At most one line per location in this dish's chain. Count the stocked
    // ones; the costlier claim and distance checks can only remove pairs.
    if (city->home_count > SIZE_MAX/sizeof(Candidate)/BRANCH_LIMIT)
        return retry_lines(city,lines,count,menu);
    size_t slots = 0;
    for (size_t i = 0; i < city->home_count; ++i) {
        const Dish *dish = requested(city->homes+i,menu);
        if (dish) slots += dish->count;
    }

    // Preserve allocation order even with no matches: either result of
    // malloc(0) is safe since neither scan has a candidate to write.
    // Free the heap before retrying a failed route, before committing picks.
    Candidate *q = malloc(slots*sizeof *q);
    if (q) {
        Trip winners[PORTIONS];
        bool complete = rank_trips(city,lines,count,menu,q,winners);
        free(q);
        if (complete) return fill_lines(city,lines,count);
    }
    return retry_lines(city,lines,count,menu);
}

static bool update(City *city, bool live)
{
    bool changed = false, available = false;
    for (int i = 0; i < COUNTER_SHOPS; ++i)
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            CounterPortion *p = &city->counters[i][j];
            if (p->fish) changed |= follow(city,p,i+1,live);
            if (p->food && !p->fish) available = true;
        }
    if (!live || !available) return changed;
    if (city->counter_retry > 0) --city->counter_retry;
    if (!city->counter_retry) {
        city->counter_retry = SIM_HZ;
        changed |= assign(city);
    }
    return changed;
}

bool counter_step(City *city)
{
    return city && city->attached && update(city,true);
}

void counter_replan(City *city)
{
    if (!city) return;
    update(city,false);
    city->counter_retry = 0;
}
