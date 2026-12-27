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
    size_t visited;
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
    probe->visited = route.visited;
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

// Nearly all of the work is looking for routes. Up to as many portions as twelve
// shops per chain hold, everybody gets a turn in every tick. A larger city stops
// a tick's searches after this many cells, so a rush takes a few ticks instead of
// one long one. Whoever is left waits at a stop, or ends a hop that is still legal.
enum { SMALL_CITY = 5*12*COUNTER_SIZE, CELLS_PER_TICK = 200000 };

static void spend(uint64_t *cells, size_t visited)
{
    *cells = visited < *cells ? *cells-visited : 0;
}

static bool follow(City *city, CounterPortion *p, int number, bool live, uint64_t *cells)
{
    const CityHome *home = city_address(city,p->fish);
    if (counter_claims(p,home)) {
        if ((live && (home->elapsed || home->rest)) || !*cells) return false;
        Front front;
        // An edit cannot serve a diner until at least the next live tick.
        if ((live || home->wish.age < WISH_TICKS-1) &&
            front_open(city,counter_location(city,number),&front)) {
            CityHome *h = city->homes+(home-city->homes);
            TripProbe probe = {0};
            Trip trip = approach(city,&front,lower_bound(h,&front),&probe);
            spend(cells,probe.visited);
            if (trip.home) return steer(city,p,trip,live);
        }
    }
    counter_release(city,p->fish);
    return true;
}

// One line per dish and address, in counter and slot order. A diner compares
// the nearest addresses only, as many as a chain of twelve has.
enum { PORTIONS = COUNTER_SHOPS*COUNTER_SIZE, CHOICES = 12 };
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

typedef struct {
    Front fronts[COUNTER_SHOPS];
    Line lines[PORTIONS];
    Dish menu[FOOD_COUNT];
    int count, portions;
} Supply;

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
// Once the cells are spent, the first seats end the tick. Its picks are final.
static bool shortlist(const City *city, Line *lines, int portions, Candidate *q, size_t n, uint64_t *cells)
{
    if (!n) return true;
    // No edits or service until the entire queue has been ranked. Discard
    // this snapshot on every return, including a failed search and retry.
    CityRouteCosts costs = {0};
    CityHome *chosen[PORTIONS];
    int picked = 0;
    for (size_t i = n/2; i; --i) sift(q,n,i-1);
    while (n && picked < portions && (*cells || !picked)) {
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
                TripProbe probe = {&costs,exclude_outside,&rest,CITY_ROUTE_INVALID,0};
                q->trip = approach(city,line->front,q->trip,&probe);
                spend(cells,probe.visited);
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

static void check_yard(const City *city, Front *front)
{
    if (front->reach == UNCHECKED) front->reach = enclosed(city,front) ? ENCLOSED : BEYOND_LOCAL;
}

// The heap's order doesn't depend on the order in which candidates arrive.
static size_t nearest(const City *city, CityHome *h, const Dish *dish, const Line *lines, Candidate *q)
{
    size_t n = 0;
    for (int k = 0; k < dish->count; ++k) {
        const Line *line = dish->lines[k];
        check_yard(city,line->front);
        Candidate c = {lower_bound(h,line->front),(int)(line-lines),false,false};
        if (!c.trip.home || (n == CHOICES && !before(&c,q+n-1))) continue;
        size_t pos = n < CHOICES ? n++ : n-1;
        for (; pos && before(&c,q+pos-1); --pos) q[pos] = q[pos-1];
        q[pos] = c;
    }
    return n;
}

static bool rank_trips(const City *city, Supply *supply, Candidate *q, Trip *waiting, uint64_t *cells)
{
    // The heap saves only winners. On retry discard any partial picks and
    // keep the first K trips per line, where K is the supply of that dish.
    Line *lines = supply->lines;
    for (int i = 0; i < supply->count; ++i) {
        Line *line = &lines[i];
        line->length = 0;
        line->waiting = waiting;
        waiting += q ? line->count : supply->menu[line->portions[0]->food].stock;
    }

    size_t n = 0;
    for (size_t i = 0; i < city->home_count; ++i) {
        CityHome *h = city->homes+i;
        const Dish *dish = requested(h,supply->menu);
        if (!dish || counter_assigned(city,h->fish)) continue;
        if (q) n += nearest(city,h,dish,lines,q+n);
        else for (int k = 0; k < dish->count; ++k) {
            check_yard(city,dish->lines[k]->front);
            consider(city,h,dish->lines[k],dish->stock);
        }
    }
    return !q || shortlist(city,lines,supply->portions,q,n,cells);
}

// Skip everybody who has found another counter since the ranking.
static bool next_trip(const City *city, Line *line)
{
    for (; line->filled < line->count && line->first < line->length; ++line->first) {
        const CityHome *h = line->waiting[line->first].home;
        if (civilian_hungry(h) && !counter_assigned(city,h->fish)) return true;
    }
    return false;
}

static int fill_lines(City *city, Supply *supply)
{
    // Merge the lines in priority order. A fish can appear at several
    // addresses; equal trips keep the first counter and slot in ID order.
    Line *open[PORTIONS];
    int count = 0, seated = 0;
    for (int i = 0; i < supply->count; ++i)
        if (next_trip(city,&supply->lines[i])) open[count++] = &supply->lines[i];
    while (count) {
        Line *best = open[0];
        for (int i = 1; i < count; ++i)
            if (earlier(open[i]->waiting[open[i]->first],best->waiting[best->first])) best = open[i];
        Trip trip = best->waiting[best->first];
        CounterPortion *p = best->portions[best->filled++];
        p->fish = trip.home->fish;
        p->offer = trip.home->wish.offer;
        trip.home->rest = 0;
        steer(city,p,trip,true);
        ++seated;
        // Only lines led by this fish have to move on.
        int left = 0;
        for (int i = 0; i < count; ++i)
            if (open[i]->waiting[open[i]->first].home != trip.home || next_trip(city,open[i]))
                open[left++] = open[i];
        count = left;
    }
    return seated;
}

static void gather(City *city, Supply *supply, int portions, int choices)
{
    *supply = (Supply){0};
    for (int i = 0; i < COUNTER_SHOPS && supply->portions < portions; ++i) {
        if (counter_count(city,i+1,-1) == counter_claimed(city,i+1,-1)) continue;
        Front *front = &supply->fronts[i];
        if (!front_open(city,counter_location(city,i+1),front)) continue;
        for (int j = 0; j < COUNTER_SIZE && supply->portions < portions; ++j) {
            CounterPortion *p = &city->counters[i][j];
            if (!p->food || p->fish || !counter_accepts(city->story,i+1,p->food)) continue;
            Dish *dish = &supply->menu[p->food];
            Line *line = dish->count ? dish->lines[dish->count-1] : NULL;
            if (!line || line->front != front) {
                if (dish->count == choices) continue;
                line = dish->lines[dish->count++] = &supply->lines[supply->count++];
                line->front = front;
            }
            line->portions[line->count++] = p;
            ++dish->stock;
            ++supply->portions;
        }
    }
}

// Keep the larger retry buffer out of the ordinary assignment frame.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#endif
static int retry_lines(City *city, Supply *supply)
{
    // Each portion contributes one slot per address selling its dish. Only its
    // own chain can sell it. A larger city offers just the first counters here.
    Trip waiting[SMALL_CITY*CHOICES];
    gather(city,supply,SMALL_CITY,CHOICES);
    rank_trips(city,supply,NULL,waiting,NULL);
    return fill_lines(city,supply);
}

static int assign(City *city, uint64_t *cells)
{
    Supply supply;
    gather(city,&supply,PORTIONS,BRANCH_LIMIT);
    if (!supply.count) return 0;

    // At most one line per location in this dish's chain. Count the stocked
    // ones; the costlier claim and distance checks can only remove pairs.
    if (city->home_count > SIZE_MAX/sizeof(Candidate)/CHOICES) return retry_lines(city,&supply);
    size_t slots = 0;
    for (size_t i = 0; i < city->home_count; ++i) {
        const Dish *dish = requested(city->homes+i,supply.menu);
        if (dish) slots += dish->count < CHOICES ? dish->count : CHOICES;
    }

    // Preserve allocation order even with no matches: either result of
    // malloc(0) is safe since neither scan has a candidate to write.
    // Free the heap before retrying a failed route, before committing picks.
    Candidate *q = malloc(slots*sizeof *q);
    if (q) {
        Trip winners[PORTIONS];
        bool complete = rank_trips(city,&supply,q,winners,cells);
        free(q);
        if (complete) return fill_lines(city,&supply);
    }
    return retry_lines(city,&supply);
}

static bool update(City *city, bool live)
{
    bool changed = false;
    uint64_t cells = counter_held(city,-1) > SMALL_CITY ? CELLS_PER_TICK : UINT64_MAX;
    int available = 0;
    for (int i = 0; i < COUNTER_SHOPS; ++i)
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            CounterPortion *p = &city->counters[i][j];
            if (p->fish) changed |= follow(city,p,i+1,live,&cells);
            available += p->food && !p->fish;
        }
    if (!live || !available) return changed;
    if (city->counter_retry > 0) --city->counter_retry;
    if (!city->counter_retry && cells) {
        city->counter_retry = SIM_HZ;
        int seated = assign(city,&cells);
        changed |= seated > 0;
        // There can be more matches. Look for them in the next tick, not in a second.
        if (!cells && seated && seated < available) city->counter_retry = 0;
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
