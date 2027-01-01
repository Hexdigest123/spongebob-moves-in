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

// A failed allocation says nothing about reachability.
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

// The first twelve shops in each chain retain the old timing. A larger
// service area can spend several ticks comparing routes, even when only
// one portion per address is stocked. Finish a search already in progress.
enum { SMALL_CITY = COUNTER_SHOPS/BRANCH_LIMIT*COUNTER_CHOICES*COUNTER_SIZE, CELLS_PER_TICK = 200000 };

typedef struct {
    uint64_t cells;
    CityRouteCosts costs;
} Searches;

static uint64_t search_budget(const City *city)
{
    for (int i = SMALL_CITY/COUNTER_SIZE+1; i <= COUNTER_SHOPS; ++i)
        if (counter_count(city,i,-1)) return CELLS_PER_TICK;
    return UINT64_MAX;
}

static void spend(uint64_t *cells, size_t visited)
{
    *cells = visited < *cells ? *cells-visited : 0;
}

static bool follow(City *city, CounterPortion *p, int number, bool live, Searches *searches)
{
    const CityHome *home = city_address(city,p->fish);
    if (counter_claims(p,home)) {
        if ((live && (home->elapsed || home->rest)) || !searches->cells) return false;
        Front front;
        // An edit cannot serve a diner until at least the next live tick.
        if ((live || home->wish.age < WISH_TICKS-1) &&
            front_open(city,counter_location(city,number),&front)) {
            CityHome *h = city->homes+(home-city->homes);
            TripProbe probe = {.costs=&searches->costs};
            Trip trip = approach(city,&front,lower_bound(h,&front),&probe);
            spend(&searches->cells,probe.visited);
            if (probe.status == CITY_ROUTE_NO_MEMORY) {
                if (!h->elapsed) h->next = h->cell;
                return false;
            }
            if (trip.home) return steer(city,p,trip,live);
        }
    }
    counter_release(city,p->fish);
    return true;
}

// One line per dish and address, in counter and slot order.
enum { PORTIONS = COUNTER_SHOPS*COUNTER_SIZE, CHOICES = COUNTER_CHOICES };
_Static_assert(BRANCH_LIMIT <= 64 && WISH_TICKS/HOUSE_STEP <= UINT16_MAX,
               "Review counter search masks and hop counts");
typedef struct {
    Front *front;
    CounterPortion *portions[COUNTER_SIZE];
    int number, count, filled;
} Line;

typedef struct {
    Line *lines[BRANCH_LIMIT];
    int count;
} Dish;

typedef struct {
    Front fronts[COUNTER_SHOPS];
    Line lines[PORTIONS];
    Dish menu[FOOD_COUNT];
    int count, portions;
} Supply;

static uint64_t bit(const Line *line)
{
    return UINT64_C(1) << (line->number-1);
}

typedef struct { Trip trip; int line; uint8_t rank; bool exact; } Candidate;

typedef struct {
    const Dish *dish;
    CityHome *home;
    Candidate *queue;
    size_t count;
} Remaining;

// An exhausted search identifies a whole connected area. Check *every*
// door before ruling out a shop: even one entrance on this side counts.
// One search can prove that a whole district needs the farther counters.
static void exclude_outside(const CitySearch *visited, size_t cells, void *context)
{
    const Remaining *rest = context;
    uint64_t outside = 0;
    for (int i = 0; i < rest->dish->count; ++i) {
        const Line *line = rest->dish->lines[i];
        const Front *f = line->front;
        int j = 0;
        while (j < f->doors && !city_route_visited(visited,f->cells[j])) ++j;
        if (j && j == f->doors) outside |= bit(line);
    }
    rest->home->search.failed |= outside;
    // For many tiny yards the extra queue scan would be quadratic.
    if (cells < rest->count/32) return;
    for (size_t i = 0; i < rest->count; ++i) {
        CityHome *h = rest->queue[i].trip.home;
        if (h->wish.food != rest->home->wish.food || (h->search.failed & outside) == outside) continue;
        if (city_route_visited(visited,trip_start(h))) h->search.failed |= outside;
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

static void sift(Candidate *q, size_t n, size_t i, bool reverse)
{
    while (i < n/2) {
        size_t child = 2*i+1;
        if (child+1 < n && before(q+child+1,q+child) != reverse) ++child;
        if (before(q+child,q+i) == reverse) break;
        Candidate tmp = q[i];
        q[i] = q[child];
        q[child] = tmp;
        i = child;
    }
}

static const Dish *requested(const CityHome *h, const Dish *menu)
{
    int food = h->wish.food;
    if ((unsigned)food >= FOOD_COUNT || !menu[food].count || !civilian_hungry(h) ||
        h->wish.served == INT_MAX) return NULL;
    return &menu[food];
}

static void check_yard(const City *city, Front *front)
{
    if (front->reach == UNCHECKED) front->reach = enclosed(city,front) ? ENCLOSED : BEYOND_LOCAL;
}

// Keep the first twelve choices, even if a more distant shop would have
// a quicker road. Advance when every trip fails or its last portion goes
// to an earlier diner. Failed members keep their places on resumption.
static size_t nearest(const City *city, CityHome *h, const Supply *supply, Candidate *q)
{
    const Dish *dish = &supply->menu[h->wish.food];
    CounterSearch *search = &h->search;
    size_t n = 0;
    search->more = false;
    for (int k = 0; k < dish->count; ++k) {
        const Line *line = dish->lines[k];
        if (line->filled == line->count || (search->skipped & bit(line))) continue;
        check_yard(city,line->front);
        Candidate c = {lower_bound(h,line->front),(int)(line-supply->lines),0,false};
        if (!c.trip.home) continue;
        if (n == CHOICES) {
            search->more = true;
            if (!before(&c,q+n-1)) continue;
        }
        size_t pos = n < CHOICES ? n++ : n-1;
        for (; pos && before(&c,q+pos-1); --pos) q[pos] = q[pos-1];
        q[pos] = c;
    }
    size_t pending = 0;
    for (size_t i = 0; i < n; ++i) {
        const Line *line = &supply->lines[q[i].line];
        if (search->failed & bit(line)) continue;
        q[i].rank = (uint8_t)i;
        // Waiting can shorten a stride but never extends the wish. Recheck
        // arrival against the live clock, even for an already proven route.
        CounterPath path = search->paths[i];
        if (path.number == line->number) {
            int ticks = (h->elapsed ? HOUSE_STEP-h->elapsed : 0)+path.hops*HOUSE_STEP;
            if (ticks >= WISH_TICKS-h->wish.age) {
                search->failed |= bit(line);
                continue;
            }
            q[i].trip = (Trip){h,ticks,path.dx,path.dy};
            q[i].exact = true;
        }
        q[pending++] = q[i];
    }
    search->pending = (uint8_t)pending;
    return pending;
}

static size_t choices(const City *city, CityHome *h, const Supply *supply, Candidate *batch)
{
    size_t n = nearest(city,h,supply,batch);
    // A resumed batch may have expired or been ruled out by another probe.
    if (!n && h->search.more) {
        h->search.skipped = h->search.failed;
        n = nearest(city,h,supply,batch);
    }
    return n;
}

// On allocation failure keep the earliest bounds that fit on the stack.
// The earliest omitted bound stops this pass before it can affect a pick.
typedef struct {
    Candidate *q;
    size_t count, capacity;
    Candidate omitted;
} Queue;

static void enqueue(Queue *queue, Candidate c)
{
    Candidate *q = queue->q;
    size_t n = queue->count;
    if (n < queue->capacity) {
        q[queue->count++] = c;
        return;
    }
    if (!queue->omitted.trip.home)
        for (size_t i = n/2; i; --i) sift(q,n,i-1,true);
    if (before(&c,q)) {
        Candidate last = q[0];
        q[0] = c;
        sift(q,n,0,true);
        c = last;
    }
    if (!queue->omitted.trip.home || before(&c,&queue->omitted)) queue->omitted = c;
}

static void rank_trips(const City *city, Supply *supply, Queue *queue)
{
    for (size_t i = 0; i < city->home_count; ++i) {
        CityHome *h = city->homes+i;
        if (!requested(h,supply->menu) || counter_assigned(city,h->fish)) {
            h->search.offer = 0;
            continue;
        }
        Cell start = trip_start(h);
        CounterSearch *s = &h->search;
        if (!city->counter_resume || s->offer != h->wish.offer || s->food != h->wish.food ||
            s->from.x != start.x || s->from.y != start.y)
            *s = (CounterSearch){.offer=h->wish.offer,.food=h->wish.food,.from=start};
        s->picked = false;
        Candidate batch[CHOICES];
        size_t n = choices(city,h,supply,batch);
        for (size_t j = 0; j < n; ++j) enqueue(queue,batch[j]);
    }
    for (size_t i = queue->count/2; i; --i) sift(queue->q,queue->count,i-1,false);
}

static void insert(Candidate *q, size_t i, Candidate c)
{
    while (i && before(&c,q+(i-1)/2)) {
        q[i] = q[(i-1)/2];
        i = (i-1)/2;
    }
    q[i] = c;
}

static CityRouteStatus check_trip(City *city, Supply *supply, Candidate *q, size_t n, Searches *searches)
{
    CityHome *h = q->trip.home;
    Line *line = &supply->lines[q->line];
    Remaining rest = {&supply->menu[h->wish.food],h,q+1,n-1};
    TripProbe probe = {&searches->costs,exclude_outside,&rest,CITY_ROUTE_INVALID,0};
    Trip trip = approach(city,line->front,q->trip,&probe);
    spend(&searches->cells,probe.visited);
    h->search.started = true;
    if (trip.home) {
        h->search.paths[q->rank] = (CounterPath){line->number,trip.dx,trip.dy,trip.ticks/HOUSE_STEP};
        q->trip = trip;
        q->exact = true;
    }
    return probe.status;
}

// The next group can only have worse bounds than the one it replaces.
// Resolve ties in the same heap, before anyone moves or collects food.
static int shortlist(City *city, Supply *supply, Queue *queue, int limit, Searches *searches)
{
    Candidate *q = queue->q;
    size_t n = queue->count;
    struct { Trip trip; CounterPortion *portion; } winners[PORTIONS];
    int picked = 0;
    bool more = queue->omitted.trip.home != NULL;
    while (n && picked < limit && searches->cells) {
        if (queue->omitted.trip.home && !before(q,&queue->omitted)) break;
        Line *line = &supply->lines[q->line];
        CityHome *h = q->trip.home;
        CounterSearch *s = &h->search;
        if (!s->picked && line->filled < line->count) {
            if (q->exact) {
                s->picked = true;
                winners[picked].trip = q->trip;
                winners[picked++].portion = line->portions[line->filled++];
            } else {
                if (!(s->failed & bit(line)) &&
                    check_trip(city,supply,q,n,searches) == CITY_ROUTE_NO_MEMORY) return -1;
                if (q->exact) {
                    sift(q,n,0,false);
                    continue;
                }
                s->failed |= bit(line);
            }
        }
        // A filled line also exhausts a choice, but it isn't a failed
        // route: tentative winners can still be discarded on retry.
        bool extend = !s->picked && --s->pending == 0 && s->more;
        q[0] = q[--n];
        sift(q,n,0,false);
        if (extend) {
            s->skipped = s->failed;
            Candidate batch[CHOICES];
            size_t k = choices(city,h,supply,batch);
            if (k > queue->capacity-n) {
                more = true;
                break;
            }
            for (size_t i = 0; i < k; ++i) insert(q,n++,batch[i]);
        }
    }
    more |= n && picked < supply->portions;
    // A pick removes a serving. With no picks the same comparison can
    // continue next tick, without paying for the same probes again.
    city->counter_resume = more && !picked;
    if (more) city->counter_retry = 0;
    for (int i = 0; i < picked; ++i) {
        Trip trip = winners[i].trip;
        CounterPortion *p = winners[i].portion;
        p->fish = trip.home->fish;
        p->offer = trip.home->wish.offer;
        trip.home->rest = 0;
        steer(city,p,trip,true);
    }
    return picked;
}

static void gather(City *city, Supply *supply)
{
    *supply = (Supply){0};
    for (int i = 0; i < COUNTER_SHOPS; ++i) {
        if (counter_count(city,i+1,-1) == counter_claimed(city,i+1,-1)) continue;
        Front *front = &supply->fronts[i];
        if (!front_open(city,counter_location(city,i+1),front)) continue;
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            CounterPortion *p = &city->counters[i][j];
            if (!p->food || p->fish || !counter_accepts(city->story,i+1,p->food)) continue;
            Dish *dish = &supply->menu[p->food];
            Line *line = dish->count ? dish->lines[dish->count-1] : NULL;
            if (!line || line->front != front) {
                line = dish->lines[dish->count++] = &supply->lines[supply->count++];
                line->front = front;
                line->number = counter_number(i+1);
            }
            line->portions[line->count++] = p;
            ++supply->portions;
        }
    }
}

// Keep the larger retry buffer out of the ordinary assignment frame.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#endif
static int retry_lines(City *city, Supply *supply, Searches *searches)
{
    Candidate bounded[SMALL_CITY*CHOICES];
    Queue queue = {.q=bounded,.capacity=SMALL_CITY*CHOICES};
    for (int i = 0; i < supply->count; ++i) supply->lines[i].filled = 0;
    rank_trips(city,supply,&queue);
    return shortlist(city,supply,&queue,SMALL_CITY,searches);
}

static int assign(City *city, Searches *searches)
{
    Supply supply;
    gather(city,&supply);
    if (!supply.count) return 0;

    // At most one line per location in this dish's chain. Count the stocked
    // ones; the costlier claim and distance checks can only remove pairs.
    if (city->home_count > SIZE_MAX/sizeof(Candidate)/CHOICES) return retry_lines(city,&supply,searches);
    size_t slots = 0;
    for (size_t i = 0; i < city->home_count; ++i) {
        const Dish *dish = requested(city->homes+i,supply.menu);
        if (dish) slots += dish->count < CHOICES ? dish->count : CHOICES;
    }

    if (!slots) return 0;
    Candidate *q = malloc(slots*sizeof *q);
    if (q) {
        Queue queue = {.q=q,.capacity=slots};
        rank_trips(city,&supply,&queue);
        int seated = shortlist(city,&supply,&queue,supply.portions,searches);
        free(q);
        if (seated >= 0) return seated;
        // The winners haven't claimed anything. Reuse only completed probes.
        city->counter_resume = true;
    }
    return retry_lines(city,&supply,searches);
}

static bool update(City *city, bool live)
{
    bool changed = false;
    // Serving, releasing and assigning change no tiles. All probes in this
    // call can share the same step costs, including after a road edit.
    Searches searches = {.cells=search_budget(city)};
    int available = 0;
    for (int i = 0; i < COUNTER_SHOPS; ++i)
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            CounterPortion *p = &city->counters[i][j];
            if (p->fish) changed |= follow(city,p,i+1,live,&searches);
            available += p->food && !p->fish;
        }
    if (!live || !available) return changed;
    if (city->counter_retry > 0) --city->counter_retry;
    if (!city->counter_retry && searches.cells) {
        city->counter_retry = SIM_HZ;
        int seated = assign(city,&searches);
        changed |= seated > 0;
        if (city->counter_retry) city->counter_resume = false;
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
    city->counter_resume = false;
    city->counter_retry = 0;
}
