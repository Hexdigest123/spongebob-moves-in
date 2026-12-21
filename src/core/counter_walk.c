#include "core/city_internal.h"
#include "core/city_route.h"

#include <limits.h>

typedef struct {
    CityHome *home;
    size_t hops;
    Cell next;
} Trip;

// Keep only the next stride. A transfer to a street end or a different
// edge of the restaurant never qualifies as a walk to the counter.
static Trip approach(const City *city, CityHome *h, CityId address)
{
    CityRoute route = city_route(city,h->cell,address);
    Trip trip = {0};
    if (route.status == CITY_ROUTE_ENTRANCE)
        trip = (Trip){h,route.count,route.count ? route.hops[0] : h->cell};
    city_route_free(&route);
    return trip;
}

static bool steer(City *city, CounterPortion *p, Trip trip, bool live)
{
    CityHome *h = trip.home;
    if (h->elapsed) return false; // Finish a legal stride, even after an edit.
    h->next = trip.next;
    if (trip.hops) {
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
        CityHome *h = city->homes+(home-city->homes);
        Trip trip = approach(city,h,counter_location(city,number));
        if (trip.home) return steer(city,p,trip,live);
    }
    counter_release(city,p->fish);
    return true;
}

// One line per dish and address. Even if every other portion goes to
// someone ahead of us, at most eight reachable candidates can be needed.
enum { PORTIONS = COUNTER_SHOPS*COUNTER_SIZE };
typedef struct {
    CityId address;
    CounterPortion *portions[COUNTER_SIZE];
    int count, filled;
    Trip waiting[PORTIONS];
    int length, first;
} Line;

static bool earlier(Trip a, Trip b)
{
    if (a.home->wish.age != b.home->wish.age) return a.home->wish.age > b.home->wish.age;
    if (a.hops != b.hops) return a.hops < b.hops;
    return a.home->fish < b.home->fish;
}

static void consider(const City *city, CityHome *h, Line *line, int limit)
{
    if (line->length == limit && line->waiting[limit-1].home->wish.age > h->wish.age) return;
    Trip trip = approach(city,h,line->address);
    if (!trip.home) return;
    int pos = line->length;
    while (pos && earlier(trip,line->waiting[pos-1])) {
        if (pos < limit) line->waiting[pos] = line->waiting[pos-1];
        --pos;
    }
    if (pos < limit) line->waiting[pos] = trip;
    if (line->length < limit) ++line->length;
}

// A route to a sealed entrance can exhaust the whole connected street
// network looking for a transfer. Check the visible sides once per shop
// before searching from any of the waiting fish.
static bool front_open(const City *city, CityId address)
{
    CityRecord r;
    if (!city_get(city,address,&r) || r.type != CITY_BUILDING) return false;
    Object o = r.building.object;
    int facing = r.building.facing;
    Footprint f = oriented(footprints[KRUSTY_KRAB],facing);
    if (facing != 3)
        for (int y = 0; y < f.h; ++y)
            if (city_step_cost(city,(Cell){o.x+(facing == 2 ? -1 : f.w),o.y+y})) return true;
    if (facing != 2)
        for (int x = 0; x < f.w; ++x)
            if (city_step_cost(city,(Cell){o.x+x,o.y+(facing == 3 ? -1 : f.h)})) return true;
    return false;
}

static bool assign(City *city)
{
    Line lines[PORTIONS] = {0};
    Line *menu[COUNTER_SHOPS][FOOD_COUNT] = {0};
    int stock[FOOD_COUNT] = {0}, count = 0;
    for (int i = 0; i < COUNTER_SHOPS; ++i) {
        CityId address = counter_location(city,i+1);
        if (!address || !front_open(city,address)) continue;
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            CounterPortion *p = &city->counters[i][j];
            if (!p->food || p->fish || !counter_food(city->story,p->food)) continue;
            Line *line = menu[i][p->food];
            if (!line) {
                line = menu[i][p->food] = &lines[count++];
                line->address = address;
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

    // Merge the lines in priority order. A fish can be in both lines;
    // equal trips to both addresses keep the original shop's first slot.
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
