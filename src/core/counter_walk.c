#include "core/city_internal.h"
#include "core/city_route.h"

#include <limits.h>
#include <stdlib.h>

typedef struct {
    CityHome *home;
    int ticks;
    Cell next;
} Trip;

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
    enum { UNCHECKED, ENCLOSED, BEYOND_LOCAL, SEARCHED } reach;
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

static int cell_index(Cell origin, Cell c, int side)
{
    int64_t x = (int64_t)c.x-origin.x+side/2, y = (int64_t)c.y-origin.y+side/2;
    if (x < 0 || x >= side || y < 0 || y >= side) return -1;
    return (int)y*side+(int)x;
}

static bool reached(const uint8_t *seen, int i)
{
    return i >= 0 && (seen[i/8] & (1u << (i%8)));
}

// Flood from *all* open steps, including disconnected edges. A local
// probe must finish inside its buffer to prove anyone is outside.
static bool flood(const City *city, const Front *front, int side, uint8_t *seen,
                  int *queue, int capacity)
{
    static const Cell delta[] = {{1,0},{0,1},{-1,0},{0,-1}};
    if (!front->doors || front->doors > capacity) return false;
    Cell origin = front->cells[0];
    int count = front->doors;
    for (int i = 0; i < count; ++i) {
        int k = cell_index(origin,front->cells[i],side);
        if (k < 0) return false;
        queue[i] = k;
        seen[k/8] |= 1u << (k%8);
    }
    for (int i = 0; i < count; ++i) {
        int x = queue[i]%side-side/2, y = queue[i]/side-side/2;
        for (int j = 0; j < 4; ++j) {
            Cell n;
            if (!offset(origin,x+delta[j].x,y+delta[j].y,&n)) continue;
            int k = cell_index(origin,n,side);
            if (reached(seen,k) || !city_step_cost(city,n)) continue;
            if (k < 0) {
                if (side == LOCAL_SIDE) return false;
                continue;
            }
            if (count == capacity) return false;
            seen[k/8] |= 1u << (k%8);
            queue[count++] = k;
        }
    }
    return true;
}

// Every legal route must reach a door. Until the route is known, next
// holds its start cell, after the current stride (if any).
static Trip lower_bound(CityHome *h, const Front *front)
{
    Trip trip = {0};
    // Wishes age before service. Finish any stride already underway, then
    // allow only whole hops that arrive strictly before the expiry tick.
    if ((unsigned)h->elapsed >= HOUSE_STEP) return trip;
    Cell start = h->elapsed ? h->next : h->cell;
    int stride = h->elapsed ? HOUSE_STEP-h->elapsed : 0;
    int budget = WISH_TICKS-1-h->wish.age-stride;
    if (budget < 0) return trip;
    if (front->reach == ENCLOSED &&
        !reached(front->local,cell_index(front->cells[0],start,LOCAL_SIDE))) return trip;
    int limit = budget/HOUSE_STEP;
    int64_t nearest = front->doors ? INT64_MAX : 0;
    for (int i = 0; i < front->doors; ++i) {
        Cell c = front->cells[i];
        int64_t d = llabs((int64_t)c.x-start.x)+llabs((int64_t)c.y-start.y);
        if (d < nearest) nearest = d;
    }
    if (nearest > limit) return trip;
    return (Trip){h,stride+(int)nearest*HOUSE_STEP,start};
}

// Keep only the next stride. A transfer to a street end or a different
// edge of the restaurant never qualifies as a walk to the counter.
static Trip approach(const City *city, const Front *front, Trip bound, CityRouteStatus *status)
{
    if (!bound.home) return bound;
    Trip trip = {0};
    CityHome *h = bound.home;
    int stride = h->elapsed ? HOUSE_STEP-h->elapsed : 0;
    int limit = (WISH_TICKS-1-h->wish.age-stride)/HOUSE_STEP;
    CityRoute route = city_route(city,bound.next,front->address);
    if (status) *status = route.status;
    if (route.status == CITY_ROUTE_ENTRANCE && route.count <= (size_t)limit)
        trip = (Trip){h,stride+(int)route.count*HOUSE_STEP,route.count ? route.hops[0] : bound.next};
    city_route_free(&route);
    return trip;
}

static bool steer(City *city, CounterPortion *p, Trip trip, bool live)
{
    CityHome *h = trip.home;
    if (h->elapsed) return false; // Finish a legal stride, even after an edit.
    h->next = trip.next;
    if (trip.ticks) {
        h->rest = 0;
        h->left = h->next.x-h->cell.x < h->next.y-h->cell.y;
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

// One line per dish and address. The low-memory scan keeps up to K exact
// trips per line, where K is the supply of that dish across its chain.
enum { PORTIONS = COUNTER_SHOPS*COUNTER_SIZE };
typedef struct {
    Front *front;
    CounterPortion *portions[COUNTER_SIZE];
    int count, filled;
    Trip waiting[BRANCH_LIMIT*COUNTER_SIZE];
    int length, first;
} Line;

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

// One failed walk can exhaust an entire city. Check the remaining starts
// for this address once, before routing any more of them. Leave heap keys,
// confirmed trips and all weighted path choices to the original search.
static void exclude_outside(const City *city, Front *front, const Line *lines,
                            Candidate *q, size_t n)
{
    if (front->reach != BEYOND_LOCAL || !front->doors) return;
    front->reach = SEARCHED;
    // At most 499 hops even for a fresh wish. No qualifying walk can
    // leave the square containing the doors plus that many cells per side.
    int hops = 0;
    for (size_t i = 0; i < n; ++i) {
        if (q[i].exact || lines[q[i].line].front != front) continue;
        int limit = (WISH_TICKS-1-q[i].trip.home->wish.age)/HOUSE_STEP;
        if (limit > hops) hops = limit;
    }
    if (!hops) return;
    int side = LOCAL_SIDE+2*hops, area = side*side;
    int capacity = city->count > (size_t)area/CITY_CELLS ? area : (int)city->count*CITY_CELLS;
    uint8_t *seen = calloc((area+7)/8,1);
    int *queue = malloc(capacity*sizeof *queue);
    if (seen && queue && flood(city,front,side,seen,queue,capacity)) {
        for (size_t i = 0; i < n; ++i) {
            Candidate *c = q+i;
            if (c->exact || lines[c->line].front != front) continue;
            c->outside = !reached(seen,cell_index(front->cells[0],c->trip.next,side));
        }
    }
    free(queue);
    free(seen);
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
                CityRouteStatus status = CITY_ROUTE_INVALID;
                q->trip = approach(city,line->front,q->trip,&status);
                if (status == CITY_ROUTE_NO_MEMORY) return false;
                if (n > 1 && (status == CITY_ROUTE_TRANSFER || status == CITY_ROUTE_BLOCKED))
                    exclude_outside(city,line->front,lines,q+1,n-1);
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

static bool rank_trips(const City *city, Line *lines, Line *menu[][FOOD_COUNT],
                       const int *stock, int portions, Candidate *q)
{
    size_t n = 0;
    for (size_t i = 0; i < city->home_count; ++i) {
        CityHome *h = city->homes+i;
        int food = h->wish.food;
        if ((unsigned)food >= FOOD_COUNT || !stock[food] || !civilian_hungry(h) ||
            h->wish.served == INT_MAX || counter_assigned(city,h->fish)) continue;
        for (int k = 0; k < COUNTER_SHOPS; ++k) {
            Line *line = menu[k][food];
            if (!line) continue;
            Front *front = line->front;
            if (front->reach == UNCHECKED) {
                int local[CITY_CELLS];
                front->reach = flood(city,front,LOCAL_SIDE,front->local,local,CITY_CELLS) ?
                               ENCLOSED : BEYOND_LOCAL;
            }
            if (!q) consider(city,h,line,stock[food]);
            else {
                Trip bound = lower_bound(h,front);
                if (bound.home) q[n++] = (Candidate){bound,(int)(line-lines),false,false};
            }
        }
    }
    return !q || shortlist(city,lines,portions,q,n);
}

static bool assign(City *city)
{
    Front fronts[COUNTER_SHOPS];
    Line lines[PORTIONS] = {0};
    Line *menu[COUNTER_SHOPS][FOOD_COUNT] = {0};
    int stock[FOOD_COUNT] = {0}, count = 0, portions = 0;
    for (int i = 0; i < COUNTER_SHOPS; ++i) {
        if (counter_count(city,i+1,-1) == counter_claimed(city,i+1,-1)) continue;
        if (!front_open(city,counter_location(city,i+1),&fronts[i])) continue;
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            CounterPortion *p = &city->counters[i][j];
            if (!p->food || p->fish || !counter_accepts(city->story,i+1,p->food)) continue;
            Line *line = menu[i][p->food];
            if (!line) {
                line = menu[i][p->food] = &lines[count++];
                line->front = &fronts[i];
            }
            line->portions[line->count++] = p;
            ++stock[p->food];
            ++portions;
        }
    }
    if (!count) return false;

    // Each wish can match at most one line per location in its chain.
    // Use the original top-K scan if the heap won't fit, or if its memory
    // was needed by a route. No portions or residents have changed yet.
    Candidate *q = city->home_count <= SIZE_MAX/sizeof *q/BRANCH_LIMIT ?
                   malloc(city->home_count*BRANCH_LIMIT*sizeof *q) : NULL;
    bool complete = rank_trips(city,lines,menu,stock,portions,q);
    free(q);
    if (!complete) {
        for (int i = 0; i < count; ++i) lines[i].length = 0;
        rank_trips(city,lines,menu,stock,portions,NULL);
    }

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
