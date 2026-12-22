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

// The first cells are all walkable entrance steps. For a small enclosed
// frontage we can also keep its entire reachable area for this one scan.
enum { LOCAL_CELLS = 2*DAY_EDGE };
typedef struct {
    CityId address;
    Cell cells[LOCAL_CELLS];
    int doors, enclosed;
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

static bool contains(const Front *front, int count, Cell c)
{
    for (int i = 0; i < count; ++i)
        if (front->cells[i].x == c.x && front->cells[i].y == c.y) return true;
    return false;
}

// Only exclude outside diners if the search from *every* entrance finishes
// within our small buffer. A larger area falls back to ordinary routing.
static void check_enclosure(const City *city, Front *front)
{
    static const Cell delta[] = {{1,0},{0,1},{-1,0},{0,-1}};
    int count = front->doors;
    for (int i = 0; i < count; ++i) {
        Cell c = front->cells[i];
        for (int j = 0; j < 4; ++j) {
            Cell n;
            if (!offset(c,delta[j].x,delta[j].y,&n)) continue;
            if (contains(front,count,n) || !city_step_cost(city,n)) continue;
            if (count == LOCAL_CELLS) return;
            front->cells[count++] = n;
        }
    }
    front->enclosed = count;
}

// Keep only the next stride. A transfer to a street end or a different
// edge of the restaurant never qualifies as a walk to the counter.
static Trip approach(const City *city, CityHome *h, const Front *front, const Trip *last)
{
    Trip trip = {0};
    if (last && h->wish.age < last->home->wish.age) return trip;
    // Wishes age before service. Finish any stride already underway, then
    // allow only whole hops that arrive strictly before the expiry tick.
    if ((unsigned)h->elapsed >= HOUSE_STEP) return trip;
    Cell start = h->elapsed ? h->next : h->cell;
    int stride = h->elapsed ? HOUSE_STEP-h->elapsed : 0;
    int budget = WISH_TICKS-1-h->wish.age-stride;
    if (budget < 0 || (front->enclosed && !contains(front,front->enclosed,start))) return trip;
    int limit = budget/HOUSE_STEP;
    int64_t nearest = front->doors ? INT64_MAX : 0;
    for (int i = 0; i < front->doors; ++i) {
        Cell c = front->cells[i];
        int64_t d = llabs((int64_t)c.x-start.x)+llabs((int64_t)c.y-start.y);
        if (d < nearest) nearest = d;
    }
    if (nearest > limit) return trip;
    Trip fastest = {.home=h,.ticks=stride+(int)nearest*HOUSE_STEP};
    if (last && !earlier(fastest,*last)) return trip;

    CityRoute route = city_route(city,start,front->address);
    if (route.status == CITY_ROUTE_ENTRANCE && route.count <= (size_t)limit)
        trip = (Trip){h,stride+(int)route.count*HOUSE_STEP,route.count ? route.hops[0] : start};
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
            Trip trip = approach(city,h,&front,NULL);
            if (trip.home) return steer(city,p,trip,live);
        }
    }
    counter_release(city,p->fish);
    return true;
}

// One line per dish and address. Keep as many reachable candidates as
// there are unclaimed portions of that dish across all addresses. Each
// dish belongs to a single chain, with up to BRANCH_LIMIT counters.
enum { PORTIONS = COUNTER_SHOPS*COUNTER_SIZE };
typedef struct {
    const Front *front;
    CounterPortion *portions[COUNTER_SIZE];
    int count, filled;
    Trip waiting[BRANCH_LIMIT*COUNTER_SIZE];
    int length, first;
} Line;

static void consider(const City *city, CityHome *h, Line *line, int limit)
{
    const Trip *last = line->length == limit ? &line->waiting[limit-1] : NULL;
    Trip trip = approach(city,h,line->front,last);
    if (!trip.home) return;
    int pos = line->length;
    while (pos && earlier(trip,line->waiting[pos-1])) {
        if (pos < limit) line->waiting[pos] = line->waiting[pos-1];
        --pos;
    }
    if (pos < limit) line->waiting[pos] = trip;
    if (line->length < limit) ++line->length;
}

static bool assign(City *city)
{
    Front fronts[COUNTER_SHOPS];
    Line lines[PORTIONS] = {0};
    Line *menu[COUNTER_SHOPS][FOOD_COUNT] = {0};
    int stock[FOOD_COUNT] = {0}, count = 0;
    for (int i = 0; i < COUNTER_SHOPS; ++i) {
        if (counter_count(city,i+1,-1) == counter_claimed(city,i+1,-1)) continue;
        if (!front_open(city,counter_location(city,i+1),&fronts[i])) continue;
        check_enclosure(city,&fronts[i]);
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
        }
    }
    if (!count) return false;

    // Scan the address book once, routing a candidate at most once to
    // each stocked restaurant, regardless of how many portions it holds.
    for (size_t i = 0; i < city->home_count; ++i) {
        CityHome *h = city->homes+i;
        int food = h->wish.food;
        if ((unsigned)food >= FOOD_COUNT || !stock[food] || !civilian_hungry(h) ||
            h->wish.served == INT_MAX || counter_assigned(city,h->fish)) continue;
        for (int k = 0; k < COUNTER_SHOPS; ++k)
            if (menu[k][food]) consider(city,h,menu[k][food],stock[food]);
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
