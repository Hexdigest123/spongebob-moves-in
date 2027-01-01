#include "core/city_internal.h"
#include "core/city_route.h"
#include "core/elapsed.h"

#include <stdlib.h>

static const Cell directions[] = {{1,0},{0,1},{-1,0},{0,-1}};

static bool same(Cell a, Cell b)
{
    return a.x == b.x && a.y == b.y;
}

static Cell neighbor(Cell c, int i)
{
    return (Cell){c.x+directions[i].x,c.y+directions[i].y};
}

static unsigned roll(CityHome *h, unsigned limit)
{
    uint32_t x = h->random;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    h->random = x;
    return x % limit;
}

// The sill is near the middle of the facing edge. Both steps reach it.
static Cell outside_step(const CityHome *h, int side)
{
    int front = h->facing < 2 ? 2 : -1;
    if (h->facing & 1) return (Cell){h->at.x+side,h->at.y+front};
    return (Cell){h->at.x+front,h->at.y+side};
}

static bool at_door(const CityHome *h)
{
    return same(h->cell,outside_step(h,0)) || same(h->cell,outside_step(h,1));
}

static bool open_step(const City *city, const CityHome *h, Cell *out)
{
    Cell a = outside_step(h,h->facing < 2), b = outside_step(h,h->facing >= 2);
    int ca = city_step_cost(city,a), cb = city_step_cost(city,b);
    *out = ca && (!cb || ca <= cb) ? a : b;
    return ca || cb;
}

static void stop(CityHome *h, HousePhase phase, Cell at)
{
    h->phase = phase;
    h->cell = h->next = at;
    h->elapsed = h->rest = 0;
}

static void cross_door(CityHome *h, HousePhase phase, Cell outside, int elapsed)
{
    stop(h,phase,outside);
    h->elapsed = elapsed;
    bool outward_left = h->facing == 1 || h->facing == 2;
    h->left = phase == HOUSE_EXIT ? outward_left : !outward_left;
}

static bool use_door(const City *city, CityHome *h, HousePhase phase, int elapsed)
{
    Cell outside;
    if (open_step(city,h,&outside)) {
        cross_door(h,phase,outside,elapsed);
        return true;
    }
    // A blocked exit holds on the last indoor tick until the door clears.
    stop(h,HOUSE_INSIDE,h->at);
    if (phase == HOUSE_EXIT) h->elapsed = HOUSE_VISIT-1;
    return false;
}

static bool nearby(const CityHome *h, Cell c)
{
    // Manhattan distance from the center of the 2x2 lot in half tiles.
    int64_t dx = (int64_t)c.x-h->at.x, dy = (int64_t)c.y-h->at.y;
    return llabs(2*dx-1) + llabs(2*dy-1) <= 2*DAY_EDGE;
}

static void stride(CityHome *h, Cell to)
{
    h->next = to;
    h->left = to.x-h->cell.x < to.y-h->cell.y;
}

// Ordinary walks only inspect four cells. Favor streets and avoid doubling
// back on every step, but allow a fish to leave a loop or a dead end.
static void stroll(const City *city, CityHome *h, Cell previous)
{
    unsigned weights[4] = {0}, total = 0;
    for (int i = 0; i < 4; ++i) {
        Cell c = neighbor(h->cell,i);
        if (!nearby(h,c)) continue;
        int cost = city_step_cost(city,c);
        if (!cost) continue;
        weights[i] = (cost == 1 ? 8 : 1) * (same(c,previous) ? 1 : 6);
        total += weights[i];
    }
    if (!total) {
        h->rest = SIM_HZ;
        return;
    }
    unsigned pick = roll(h,total);
    for (int i = 0; i < 4; ++i) {
        if (pick < weights[i]) {
            stride(h,neighbor(h->cell,i));
            return;
        }
        pick -= weights[i];
    }
}

// Search only at a hop boundary on a return trip or after a distant move.
// The two steps touch, so if both are free either reaches the same component.
static void toward_home(const City *city, CityHome *h)
{
    if (at_door(h)) {
        cross_door(h,HOUSE_ENTER,h->cell,0);
        return;
    }
    Cell goal;
    if (open_step(city,h,&goal)) {
        for (int i = 0; i < 4; ++i) {
            if (!same(neighbor(h->cell,i),goal)) continue;
            stride(h,goal);
            return;
        }
        CityRoute route = city_route_cell(city,h->cell,goal);
        if (route.count) stride(h,route.hops[0]);
        city_route_free(&route);
    }
    if (same(h->cell,h->next)) h->rest = 5*SIM_HZ;
}

// A large comparison can take longer than one stride. Finish the current
// hop, then keep the starting tile until the comparison ends or goes stale.
static bool comparing(const City *city, const CityHome *h)
{
    const CounterSearch *s = &h->search;
    return city->counter_resume && s->started && s->offer == h->wish.offer &&
           s->food == h->wish.food && same(s->from,h->cell) && civilian_hungry(h);
}

static void walk(const City *city, CityHome *h, int ticks)
{
    while (ticks > 0) {
        if (h->rest) {
            int used = ticks < h->rest ? ticks : h->rest;
            h->rest -= used;
            ticks -= used;
            continue;
        }
        if (!h->elapsed && comparing(city,h)) return;
        if ((h->phase == HOUSE_STROLL || h->phase == HOUSE_RETURN) && same(h->cell,h->next)) {
            // Counter trips use the usual stride clock. At a stop, wait for
            // the live wish check before choosing a hop or eating.
            if (counter_assigned(city,h->fish)) return;
            if (h->phase == HOUSE_STROLL && nearby(h,h->cell)) stroll(city,h,h->cell);
            else toward_home(city,h);
            if (h->rest) continue;
        }
        int duration = h->phase == HOUSE_INSIDE ? HOUSE_VISIT :
                       h->phase == HOUSE_ENTER || h->phase == HOUSE_EXIT ? HOUSE_DOOR : HOUSE_STEP;
        int left = duration-h->elapsed;
        if (ticks < left) {
            h->elapsed += ticks;
            return;
        }
        ticks -= left;
        h->elapsed = 0;
        if (h->phase == HOUSE_ENTER) stop(h,HOUSE_INSIDE,h->at);
        else if (h->phase == HOUSE_INSIDE) {
            if (!use_door(city,h,HOUSE_EXIT,0)) return;
        } else if (h->phase == HOUSE_EXIT) h->phase = HOUSE_STROLL;
        else {
            Cell previous = h->cell;
            h->cell = h->next;
            if (comparing(city,h) || counter_assigned(city,h->fish)) return;
            if (h->phase == HOUSE_RETURN) {
                if (at_door(h)) cross_door(h,HOUSE_ENTER,h->cell,0);
            } else if (nearby(h,h->cell)) {
                if (!roll(h,6)) h->rest = SIM_HZ + roll(h,2*SIM_HZ+1);
                else stroll(city,h,previous);
            }
        }
    }
}

static void visit(const City *city, CityHome *h)
{
    if (h->phase == HOUSE_STROLL) {
        h->phase = HOUSE_RETURN;
        // Rent can come due during a counter trip, including while away.
        // Keep the pending hop and resume the visit after the meal.
        if (counter_assigned(city,h->fish)) return;
        h->rest = 0;
        if (!h->elapsed) h->next = h->cell;
    } else if (h->phase == HOUSE_EXIT) {
        // Rent can mature while away, even on the first step out. Turn
        // around at the same point on the threshold without moving offline.
        int elapsed = h->elapsed;
        if (!elapsed) stop(h,HOUSE_INSIDE,h->at);
        else cross_door(h,HOUSE_ENTER,h->cell,HOUSE_DOOR-elapsed);
    }
}

static bool advance(City *city, int active, bool fast, bool live, WorkQueue queue)
{
    if (!city || active <= 0) return false;
    int work = production_ticks(active,fast), rate = production_ticks(1,fast);
    bool changed = false;
    for (size_t i = 0; i < city->home_count; ++i) {
        CityHome *h = city->homes+i;
        int build = h->construction;
        if (build) {
            int delay = work_reserve(&queue,build);
            if (delay >= work) continue;
            if (build > work-delay) {
                h->construction -= work-delay;
                continue;
            }
            // Only rent and walking after the actual opening count.
            build += delay;
        }
        // Round only the live animation boundaries. A speed change may
        // leave part of the opening tick available for the first rent.
        int start = 0;
        if (build) {
            h->construction = 0;
            use_door(city,h,HOUSE_EXIT,0);
            start = 1+(build-1)/rate;
            changed = true;
        }
        if (h->rent > work-build) h->rent -= work-build;
        else if (h->rent) {
            int due = 1+(build+h->rent-1)/rate;
            if (live && !h->wish.eating) walk(city,h,due-start);
            start = due;
            h->rent = 0;
            visit(city,h);
            changed = true;
        }
        if (live && !h->wish.eating) walk(city,h,active-start);
    }
    return changed;
}

bool city_houses_step(City *city, int active_ticks, bool fast)
{
    if (!city || active_ticks <= 0) return false;
    bool changed = city_branches_step(city,active_ticks,fast);
    changed |= advance(city,active_ticks,fast,true,work_after_clearing(city->story));
    return changed;
}

bool city_street_step(City *city, int active_ticks, bool fast)
{
    // A meal can finish, a home open or a resident step indoors during a
    // multi-tick frame. Keep those boundaries identical at every frame rate.
    // Branches are last in the work queue. Read the original household
    // deadlines once before advancing the individual live street ticks.
    bool changed = city_branches_step(city,active_ticks,fast);
    if (!city_home_count(city)) return changed;
    WorkQueue queue = work_after_clearing(city->story);
    int rate = production_ticks(1,fast);
    for (int i = 0; i < active_ticks; ++i) {
        changed |= advance(city,1,fast,true,queue);
        for (int j = 0; j < TOWN_WORK_LIMIT; ++j)
            queue.free_at[j] = queue.free_at[j] > rate ? queue.free_at[j]-rate : 0;
        changed |= city_wishes_step(city,1,fast);
        changed |= counter_step(city);
    }
    return changed;
}

void city_houses_away(City *city, int64_t active_ticks, bool fast)
{
    if (!city || active_ticks <= 0) return;
    int ticks = active_ticks > INT_MAX ? INT_MAX : (int)active_ticks;
    city_branches_step(city,ticks,fast);
    advance(city,ticks,fast,false,work_after_clearing(city->story));
}

void city_houses_replan(City *city)
{
    if (!city) return;
    for (size_t i = 0; i < city->home_count; ++i) {
        CityHome *h = city->homes+i;
        if (h->phase == HOUSE_SITE || h->phase == HOUSE_INSIDE) {
            h->cell = h->next = h->at;
            continue;
        }
        bool clear = city_step_cost(city,h->cell) != 0;
        if (h->phase == HOUSE_ENTER || h->phase == HOUSE_EXIT) {
            // A rotated home can still share this step, but face the other way.
            if (clear && at_door(h)) cross_door(h,h->phase,h->cell,h->elapsed);
            else if (clear && h->phase == HOUSE_ENTER) stop(h,HOUSE_RETURN,h->cell);
            else use_door(city,h,h->phase,h->elapsed);
            continue;
        }
        // Preserve a legal hop, even after moving the house. The next
        // decision uses its new address and the latest paving and roots.
        if (h->phase == HOUSE_RETURN && !counter_assigned(city,h->fish)) h->rest = 0;
        if (clear) {
            if (!city_step_cost(city,h->next)) stop(h,h->phase,h->cell);
        } else {
            Cell safe = h->next;
            for (int j = 0; j < 4 && !city_step_cost(city,safe); ++j)
                safe = neighbor(h->cell,j);
            if (city_step_cost(city,safe)) stop(h,h->phase,safe);
            else stop(h,HOUSE_INSIDE,h->at);
        }
    }
    counter_replan(city);
}
