/* HEX-581 / HEX-594: a large district is cut off from the rest of the town.
 * The shops have open entrances, including those on the other side of the cut. */
#include "core/city_internal.h"
#include "core/city_route.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)
#include "growing_city.h"

static int calls, fail_route;
static bool fail_queue, one_probe;
static size_t cells, longest;

static void *try_queue(size_t bytes)
{
    return fail_queue ? NULL : malloc(bytes);
}

static CityRoute measure(const City *c, Cell start, CityId id, CityBlockedFn blocked,
                         void *context, CityRouteCosts *costs)
{
    if (++calls == fail_route) return (CityRoute){.status=CITY_ROUTE_NO_MEMORY};
    CityRoute route = city_route_candidate(c,start,id,blocked,context,costs);
    // Make even the last successful comparison end a tick, without changing
    // any route, candidate, tie or entrance.
    if (one_probe) route.visited = 200000;
    cells += route.visited;
    if (longest < route.visited) longest = route.visited;
    return route;
}

#define malloc try_queue
#define city_route_candidate measure
#include "core/counter_walk.c"
#undef city_route_candidate
#undef malloc

enum { LAST = CITY_LOCATIONS };
static const Cell start = {-81,0}, south = {-375,1}, north = {-374,-3}, gap = {-67,0};
static CityId gate;

static int ice(int n) { return counter_index(FREEZER,n); }
static CityId shop(int n) { return counter_location(city,ice(n)); }

static void district(void)
{
    begin();
    reach_goal(LAST);
    // The pennants need evidence of distinct diners in each prior round.
    for (int i = 1; i < FESTIVAL_DINERS; ++i) {
        CivilianWish *w = &city->homes[i].wish;
        w->previous = w->food;
        w->served = DAY_EDGE;
        w->offer += DAY_EDGE;
        city->homes[0].wish.served -= DAY_EDGE;
    }
    take_step(1);
    for (int n = 2; n <= LAST; ++n) open_shops(n);
    // One nine-cell neck between two regions much larger than the local probe.
    add_block(-8,0);
    for (int x = -9; x >= -43; --x) {
        add_block(x,0);
        for (int y = 1; y <= 3; ++y) {
            add_block(x,y);
            add_block(x,-y);
        }
    }
    CHECK(city_pave(city,gap,false));
    for (int y = 0; y < DAY_EDGE; ++y) {
        CityId id = city_pennant_award(city);
        CHECK(id && city_pennant_place(city,&town,id,(Cell){gap.x,y},0));
        if (!y) gate = id;
    }
    CHECK(counter_held(city,-1) > SMALL_CITY && counters_valid(city));
}

static CityHome *diner(int i, int age)
{
    CityHome *h = city->homes+i;
    counter_release(city,h->fish);
    h->cell = h->next = start;
    h->phase = HOUSE_STROLL;
    h->rest = SIM_HZ;
    h->elapsed = 0;
    ++h->wish.offer;
    h->wish.food = SEA_SALT;
    h->wish.age = age;
    CHECK(civilian_hungry(h) && city_wish_valid(&day,h));
    return h;
}

static bool step(void)
{
    cells = longest = 0;
    bool changed = counter_step(city);
    CHECK(cells < CELLS_PER_TICK+longest && counters_valid(city));
    return changed;
}

static int match(CityHome *h)
{
    for (int t = 0; t <= LAST+2; ++t) {
        step();
        int index = counter_assigned(city,h->fish);
        if (index || city->counter_retry) return index;
    }
    CHECK(false);
    return 0;
}

static int distance(int n)
{
    CityRoute r = city_route(city,start,shop(n));
    int hops = r.status == CITY_ROUTE_ENTRANCE ? (int)r.count : -1;
    city_route_free(&r);
    return hops;
}

static void last_portions(void)
{
    // One of the twelve near shops can serve a single diner. After that
    // portion goes, the second-oldest wish must get the distant one before
    // a younger diner standing just a few cells from the far shop.
    CHECK(city_branch_move(city,&town,shop(2),(Cell){-88,-3},0));
    CHECK(counter_change(city,ice(2),SEA_SALT,-2));
    CHECK(counter_change(city,ice(LAST),SEA_SALT,-2));
    CHECK(distance(2) > 0 && distance(2) < distance(LAST));
    for (int retry = 0; retry < 3; ++retry) {
        CityHome *a = diner(1,2), *b = diner(2,1), *c = diner(3,0);
        c->cell = c->next = (Cell){-370,1};
        fail_queue = retry == 1;
        calls = 0;
        fail_route = retry == 2 ? 3 : 0;
        CHECK(step() && calls > fail_route);
        CHECK(counter_assigned(city,a->fish) == ice(2));
        CHECK(counter_assigned(city,b->fish) == ice(LAST));
        CHECK(!counter_assigned(city,c->fish));
        fail_queue = false;
        fail_route = 0;
        counter_release(city,a->fish);
        counter_release(city,b->fish);
        b->wish.food = b->favorite;
        c->wish.food = c->favorite;
    }
    CHECK(city_branch_move(city,&town,shop(2),shop_site(4,2),0));
    stock_counter(ice(2),SEA_SALT,2);
    stock_counter(ice(LAST),SEA_SALT,2);
}

static void thirteenth(void)
{
    CityHome *h = diner(1,0);
    CHECK(city_branch_move(city,&town,shop(LAST),south,0));
    // Exactly twelve nearer eligible counters. Neither a blocked door nor
    // a small fenced yard can explain why the diner has to keep looking.
    for (int n = 14; n < LAST; ++n) CHECK(counter_change(city,ice(n),SEA_SALT,-3));
    Front far;
    CHECK(front_open(city,shop(LAST),&far));
    int bound = lower_bound(h,&far).ticks;
    for (int n = 2; n <= 13; ++n) {
        Front front;
        CHECK(front_open(city,shop(n),&front) && !enclosed(city,&front));
        Trip near = lower_bound(h,&front);
        CHECK(near.home && near.ticks < bound && distance(n) == -1);
    }
    CHECK(distance(LAST) > 0 && counter_held(city,-1) > SMALL_CITY);
    CHECK(match(h) == ice(LAST));
    last_portions();
    for (int n = 14; n < LAST; ++n) stock_counter(ice(n),SEA_SALT,3);
    for (int retry = 0; retry < 3; ++retry) {
        diner(1,0);
        calls = 0;
        fail_queue = retry == 1;
        fail_route = retry == 2 ? 2 : 0;
        CHECK(match(h) == ice(LAST) && calls > fail_route);
        CHECK(counter_claimed(city,ice(LAST),SEA_SALT) == 1);
        CounterPortion p = city->counters[ice(LAST)-1][0];
        CHECK(p.fish == h->fish && p.offer == h->wish.offer);
        fail_queue = false;
        fail_route = 0;
    }
    // A failed hop doesn't give a promised serving to a different diner.
    calls = 0;
    fail_route = 1;
    CHECK(!step() && calls == 1 && counter_assigned(city,h->fish) == ice(LAST));
    diner(1,0);
    calls = 0;
    fail_queue = true;
    CHECK(!step() && !counter_assigned(city,h->fish) && city->counter_retry == SIM_HZ);
    fail_queue = false;
    fail_route = 0;
    for (int t = 1; t < SIM_HZ; ++t) CHECK(!step() && !cells);
    CHECK(match(h) == ice(LAST));
}

static void resume(void)
{
    const char *path = "counter-reach-test.town1";
    remove(path);
    CityHome *h = diner(1,0);
    one_probe = true;
    CHECK(!step() && !city->counter_retry && !counter_assigned(city,h->fish));
    one_probe = false;
    CHECK(day_valid(&day));
    CHECK(city_houses_valid(city,&town));
    CHECK(city_branches_valid(city,&town));
    CHECK(city_pennants_valid(city,&town) && festival_valid(city));
    CHECK(city_validate_layout(city,&town));
    CHECK(city_slot_save(city,path));
    // Saving during a probe keeps no speculative claim. Reopening starts
    // a fresh comparison. Once promised, the same offer resumes in flight.
    static FirstDay loaded;
    City *copy = NULL;
    CHECK(city_slot_load(&copy,path,91) && city_attach(copy,&loaded));
    CHECK(!counter_assigned(copy,h->fish) && !copy->counter_retry);
    city_street_step(copy,1,false);
    CHECK(counter_assigned(copy,h->fish) == ice(LAST));
    CHECK(city_slot_update(copy,path) && city_slot_load(&copy,path,91) && city_attach(copy,&loaded));
    CHECK(counter_assigned(copy,h->fish) == ice(LAST));
    CHECK(copy->counters[ice(LAST)-1][0].offer == h->wish.offer);
    int travel = distance(LAST)*HOUSE_STEP;
    city_street_step(copy,travel-1,false);
    CHECK(counter_claimed(copy,ice(LAST),-1) == 1 && city_served(copy) == city_served(city));
    city_street_step(copy,1,false);
    CHECK(!counter_assigned(copy,h->fish) && city_served(copy) == city_served(city)+1);
    CHECK(counter_count(copy,ice(LAST),SEA_SALT) == 2 && counters_valid(copy));
    city_free(copy);
    CHECK(!remove(path));
    counter_replan(city);
}

static void changes(void)
{
    CityHome *h = diner(1,0);
    // A withdrawn serving cannot be assigned by a comparison from last tick.
    one_probe = true;
    CHECK(!step() && !city->counter_retry);
    // Even an unsynchronized brush stroke and its undo invalidate a probe.
    size_t mark = city_road_mark(city);
    CHECK(city_paint_road(city,(Cell){-82,0},false));
    CHECK(!step() && !city->counter_retry);
    CHECK(city_undo_roads(city,mark));
    CHECK(!step() && !city->counter_retry);
    CHECK(!step() && !city->counter_retry); // Last shop now confirmed.
    CHECK(counter_change(city,ice(LAST),SEA_SALT,-3));
    CHECK(!match(h) && city->counter_retry == SIM_HZ);
    CHECK(!step() && !cells && city->counter_retry == SIM_HZ-1);
    // Opening the gate restarts the search with the closest choices.
    CHECK(city_pennant_store(city,gate) && !city->counter_retry);
    int index = match(h);
    CHECK(index && index != ice(LAST));
    CHECK(city_pennant_place(city,&town,gate,gap,0) && !counter_assigned(city,h->fish));
    stock_counter(ice(LAST),SEA_SALT,3);
    CHECK(!step() && !city->counter_retry);
    CHECK(city_branch_move(city,&town,shop(LAST),shop_site(4,LAST),0));
    CHECK(!match(h) && city->counter_retry == SIM_HZ);
    CHECK(city_branch_move(city,&town,shop(LAST),south,0));
    CHECK(match(h) == ice(LAST));
    CHECK(city_branch_move(city,&town,shop(LAST),shop_site(4,LAST),0));
    CHECK(!counter_assigned(city,h->fish));
    one_probe = false;
    CHECK(city_branch_move(city,&town,shop(LAST),south,0));
}

static void service(void)
{
    CityHome *a = diner(1,0), *b = diner(2,0);
    CHECK(city_branch_move(city,&town,shop(LAST-1),north,0));
    CHECK(distance(LAST-1) == distance(LAST) && distance(LAST) > 0);
    // Leave room for both choices in the same group of twelve.
    CHECK(counter_change(city,ice(LAST-2),SEA_SALT,-3));
    CHECK(counter_change(city,ice(LAST-1),SEA_SALT,-2));
    CHECK(counter_change(city,ice(LAST),SEA_SALT,-2));
    // Both diners want the same portion. Fish ID breaks the tie, followed
    // by counter ID. A changed offer cannot steal or collect an old claim.
    CHECK(match(a) == ice(LAST-1) && match(b) == ice(LAST));
    uint64_t stale = a->wish.offer;
    CounterPortion old = city->counters[ice(LAST-1)-1][0];
    CHECK(old.fish == a->fish && old.offer == stale);
    ++a->wish.offer;
    CHECK(!city_deliver(city,a->fish,stale,SEA_SALT,NULL));
    CHECK(match(a) == ice(LAST-1) && !counter_claims(&old,a));
    CHECK(counter_assigned(city,b->fish) == ice(LAST));
    // Arrive just before expiry. Only the matching shelf and serial change.
    CityRoute r = city_route(city,start,shop(LAST));
    CHECK(r.status == CITY_ROUTE_ENTRANCE && r.count);
    b->cell = b->next = r.hops[r.count-1];
    city_route_free(&r);
    b->wish.age = WISH_TICKS-1;
    uint64_t before = city_served(city);
    CHECK(step() && city_served(city) == before+1 && b->wish.eating);
    CHECK(!counter_count(city,ice(LAST),-1) && !counter_assigned(city,b->fish));
    CHECK(counter_assigned(city,a->fish) == ice(LAST-1));
    CHECK(counter_change(city,ice(LAST-1),SEA_SALT,-1) && !counter_assigned(city,a->fish));
    CHECK(city_served(city) == before+1 && counters_valid(city));
}

static void crowd(void)
{
    // More pairs than the fallback buffer. The oldest request is last in
    // the address book. Losing it from the heap would let a younger wish win.
    stock_counter(ice(LAST),SEA_SALT,1);
    int last = (int)city_home_count(city)-1;
    CHECK(last > SMALL_CITY);
    for (int i = 0; i <= last; ++i) {
        CityHome *h = city->homes+i;
        if (!h->wish.eating) diner(i,i == last ? 2 : 1);
    }
    fail_queue = true;
    CHECK(match(city->homes+last) == ice(LAST));
    CHECK(counter_claimed(city,ice(LAST),SEA_SALT) == 1);
    fail_queue = false;
    for (int i = 0; i <= last; ++i) {
        CityHome *h = city->homes+i;
        counter_release(city,h->fish);
        if (!h->wish.eating) h->wish.food = h->favorite;
    }
}

static void long_way_round(void)
{
    // This bridge brings *every* shop into the diner's component, but each
    // walk east is now longer than the whole wish. The component shortcut
    // can't decide any of them. Resume after each actual route comparison.
    add_block(-40,4);
    for (int x = -40; x < -7; ++x) add_block(x,5);
    CityHome *h = diner(1,0);
    CHECK(distance(2)*HOUSE_STEP >= WISH_TICKS);
    one_probe = true;
    calls = 0;
    CHECK(match(h) == ice(LAST) && calls > 3*CHOICES);
    int probes = calls;
    // The street clock must keep advancing. Finish a stride already in
    // progress, then compare from its endpoint even across several strides.
    diner(1,0);
    h->cell.x++;
    h->elapsed = 2;
    h->rest = 0;
    calls = 0;
    city_street_step(city,probes+1,false);
    CHECK(h->cell.x == start.x && h->cell.y == start.y && !h->elapsed);
    CHECK(h->wish.age == probes+1 && calls == probes && counter_assigned(city,h->fish) == ice(LAST));
    diner(1,0);
    one_probe = false;
    fail_queue = true;
    calls = 0;
    CHECK(match(h) == ice(LAST) && calls == probes);
    fail_queue = false;

    // If the last comparison used the budget, the exact result still needs
    // a live offer, start and enough time on the next tick.
    diner(1,0);
    one_probe = true;
    calls = 0;
    for (int i = 0; i < probes; ++i) CHECK(!step() && !city->counter_retry);
    CHECK(calls == probes);
    h->wish.age = WISH_TICKS-distance(LAST)*HOUSE_STEP;
    CHECK(!step() && !counter_assigned(city,h->fish));
    diner(1,0);
    counter_replan(city);
    for (int i = 0; i < probes; ++i) CHECK(!step());
    ++h->wish.offer;
    CHECK(!step() && !counter_assigned(city,h->fish));
    h->cell = h->next = (Cell){south.x+2,south.y};
    one_probe = false;
    uint64_t before = city_served(city);
    CHECK(step() && city_served(city) == before+1 && !counter_count(city,ice(LAST),-1));

    // A long chain still needs a work limit with fewer than 240 portions.
    for (int i = 1; i <= COUNTER_SHOPS; ++i) {
        int stocked = counter_count(city,i,-1);
        if (stocked && counter_station(i) != FREEZER)
            CHECK(counter_change(city,i,city->counters[i-1][0].food,-stocked));
    }
    stock_counter(ice(LAST),SEA_SALT,1);
    CHECK(counter_held(city,-1) < SMALL_CITY);
    h = diner(3,0);
    calls = 0;
    CHECK(!step() && !city->counter_retry && cells >= CELLS_PER_TICK);
    CHECK(match(h) == ice(LAST) && calls == probes);
    CHECK(counter_change(city,ice(LAST),SEA_SALT,-1));
    calls = 0;
    fail_queue = true;
    CHECK(!match(h) && calls == probes-1 && city->counter_retry == SIM_HZ);
    CHECK(!step() && !cells);
    stock_counter(ice(LAST),SEA_SALT,1);
    CHECK(!city->counter_retry && match(h) == ice(LAST));
    fail_queue = false;

    // A shorter bridge makes an earlier group viable. It keeps preference
    // even though the last shop's actual walk is quicker than the detour.
    add_block(-27,4);
    h = diner(3,0);
    int index = match(h);
    CHECK(index && index != ice(LAST) && distance(counter_number(index)) > distance(LAST));
    CHECK(city_houses_valid(city,&town) && counters_valid(city));
}

int main(void)
{
    district();
    thirteenth();
    resume();
    changes();
    service();
    crowd();
    long_way_round();
    city_free(city);
    return EXIT_SUCCESS;
}
