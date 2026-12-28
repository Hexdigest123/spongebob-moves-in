#include "core/city_route.h"
#include "core/city_internal.h"
#include "core/streets.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static bool same(Cell a, Cell b)
{
    return a.x == b.x && a.y == b.y;
}

static Cell check_path(const City *city, Cell start, const CityRoute *path)
{
    CHECK(path->status == CITY_ROUTE_ENTRANCE || path->status == CITY_ROUTE_TRANSFER);
    CHECK((path->count != 0) == (path->hops != NULL));
    Cell c = start;
    for (size_t i = 0; i < path->count; ++i) {
        Cell n = path->hops[i];
        CHECK(llabs((int64_t)n.x-c.x) + llabs((int64_t)n.y-c.y) == 1);
        CHECK(city_owned(city,n) && !city_at(city,n) && !city_obstacle(city,n));
        c = n;
    }
    return c;
}

static void check_empty(const City *city, Cell start, CityId id, CityRouteStatus status)
{
    CityRoute route = city_route(city,start,id);
    CHECK(route.status == status && !route.count && !route.hops);
    city_route_free(&route);
}

// Compare all legal starts, including ties on the way to a street and
// transfers from a street end that already holds the walker.
static void compare(const FirstDay *d, const Town *town, int index)
{
    City *city = city_import(d,11);
    Object house = town->objects[index];
    CityId id = city_at(city,(Cell){house.x,house.y});
    CHECK(city && id);
    for (int y = 0; y < TOWN_SIZE; ++y) {
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Cell start = {x,y}, hops[TOWN_SIZE*TOWN_SIZE];
            if (!day_owned(d,start) || town_at(town,footprints,start) >= 0) continue;
            int n = street_route(d,town,start,house,hops);
            CityRoute route = city_route(city,start,id);
            CHECK(n >= 0 && route.count == (size_t)n);
            Cell end = check_path(city,start,&route);
            for (int i = 0; i < n; ++i) {
                CHECK(same(route.hops[i],hops[i]));
                CHECK(!city_paved(city,i ? hops[i-1] : start) || city_paved(city,hops[i]));
            }
            bool door = street_at_entrance(end,house,town->flipped[index]);
            CHECK(route.status == (door ? CITY_ROUTE_ENTRANCE : CITY_ROUTE_TRANSFER));
            city_route_free(&route);
        }
    }
    city_free(city);
}

static void legacy(void)
{
    FirstDay d;
    Town town;
    day_init(&d);
    CHECK(day_town(&d,&town));
    compare(&d,&town,0);
    CHECK(day_build(&d,&town,(Object){PINEAPPLE,11,22}));
    d.kitchen.coins = 50000;
    d.harvests = 63;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&town,(Object){DAVE_HOME,21,21}));
    int home = day_lot_index(&d,DAVE_LOT);
    for (int facing = 0; facing < 4; ++facing) {
        CHECK(day_move_facing(&d,&town,home,d.lots[DAVE_LOT],facing));
        compare(&d,&town,home);
    }
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (town.paths[y][x]) CHECK(day_road(&d,&town,(Cell){x,y},false));
    compare(&d,&town,home);

    // A loop without an entrance, then the same loop with a distant dead end.
    for (int x = 17; x <= 24; ++x) {
        CHECK(day_road(&d,&town,(Cell){x,18},true));
        CHECK(day_road(&d,&town,(Cell){x,24},true));
    }
    for (int y = 19; y < 24; ++y) {
        CHECK(day_road(&d,&town,(Cell){17,y},true));
        CHECK(day_road(&d,&town,(Cell){24,y},true));
    }
    compare(&d,&town,home);
    CHECK(day_road(&d,&town,(Cell){16,20},true));
    compare(&d,&town,home);

    // The school's occupied course extends beyond its catalog footprint.
    CHECK(day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&town,(Object){BAKERY,20,9}));
    d.kitchen.xp = 1000;
    d.sectors = 0xffff;
    CHECK(day_build(&d,&town,(Object){BOATING_SCHOOL,0,0}));
    City *city = city_import(&d,11);
    CityId school = city_at(city,(Cell){0,0});
    CHECK(school && city_at(city,(Cell){5,5}) == school);
    check_empty(city,(Cell){6,5},school,CITY_ROUTE_ENTRANCE);
    check_empty(city,(Cell){5,5},school,CITY_ROUTE_INVALID);
    city_free(city);
}

static City *new_city(uint64_t seed)
{
    FirstDay d;
    day_init(&d);
    d.kitchen.coins = 10000000;
    City *city = city_import(&d,seed);
    CHECK(city);
    return city;
}

static void purchase(City *city, int px, int py)
{
    CityQuote quote;
    CHECK(city_quote(city,(Cell){px,py},&quote) && city_purchase(city,quote));
}

static void buy(City *city, int px, int py, const Cell *keep)
{
    purchase(city,px,py);
    for (int y = 0; y < DAY_EDGE; ++y)
        for (int x = 0; x < DAY_EDGE; ++x) {
            Cell c = {px*DAY_EDGE+x,py*DAY_EDGE+y};
            if (!keep || !same(*keep,c)) CHECK(city_clear(city,c,0));
        }
}

static CityId place(City *city, int kind, int x, int y, int facing)
{
    CityId id = city_add(city,(CityRecord){.type=CITY_BUILDING,
        .building={.object={kind,x,y},.placement=CITY_PLACED,.facing=facing}});
    CHECK(id);
    return id;
}

static void check_walk(const City *city, Cell start, CityId id, CityRouteStatus status,
                       size_t count, Cell finish)
{
    CityRoute route = city_route(city,start,id);
    CHECK(route.status == status && route.count == count);
    CHECK(same(check_path(city,start,&route),finish));
    city_route_free(&route);
}

static void live_addresses(void)
{
    FirstDay day;
    City *city = new_city(11);
    CHECK(city_attach(city,&day));
    CityId home = city_at(city,day.opening[1]);
    Cell start = {18,11};
    // Both addresses stay in the original map. Buying outer land lets the
    // walker leave this dead end and cross two sand cells to the door.
    purchase(city,0,1);
    check_empty(city,start,home,CITY_ROUTE_TRANSFER);
    purchase(city,-1,1);
    check_walk(city,start,home,CITY_ROUTE_ENTRANCE,2,(Cell){16,11});
    Cell clearing = {17,11};
    CHECK(day_clear(&day,clearing,0));
    CHECK(day_start_clearing(&day,clearing,1,SPROUT,NULL));
    check_empty(city,clearing,home,CITY_ROUTE_INVALID);
    check_walk(city,start,home,CITY_ROUTE_ENTRANCE,3,(Cell){16,10});
    day.clearing[0].ticks = 0;
    check_empty(city,clearing,home,CITY_ROUTE_INVALID);
    CHECK(day_collect_clearing(&day,0,NULL));
    check_walk(city,start,home,CITY_ROUTE_ENTRANCE,2,(Cell){16,11});
    // At the last corner of the original map, a ready job still blocks
    // travel. Only collection should open the cell to a walker.
    purchase(city,3,2);
    purchase(city,3,3);
    Cell corner = {TOWN_SIZE-1,TOWN_SIZE-1};
    CitySteps steps = {0};
    CHECK(city_route_step(city,corner,&steps) == 3);
    CHECK(day_start_clearing(&day,corner,0,SPROUT,NULL));
    CHECK(!city_route_step(city,corner,&steps));
    day.clearing[0].ticks = 0;
    CHECK(!city_route_step(city,corner,&steps));
    CHECK(day_collect_clearing(&day,0,NULL));
    CHECK(city_route_step(city,corner,&steps) == 3);
    city_free(city);
}

static int path_cost(const City *city, const CityRoute *route)
{
    int total = 0;
    for (size_t i = 0; i < route->count; ++i) total += city_paved(city,route->hops[i]) ? 1 : 3;
    return total;
}

enum { W = 2*DAY_EDGE, H = DAY_EDGE, INF = 3*W*H };

// Bellman-Ford uses the generated costs directly, independent of the sparse
// search, its queue order and the city's traversal index.
static void reference_costs(int step[H][W], int dist[H][W])
{
    bool changed;
    do {
        changed = false;
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                if (!step[y][x]) continue;
                int best = dist[y][x];
                if (x && dist[y][x-1] < best) best = dist[y][x-1];
                if (y && dist[y-1][x] < best) best = dist[y-1][x];
                if (x+1 < W && dist[y][x+1] < best) best = dist[y][x+1];
                if (y+1 < H && dist[y+1][x] < best) best = dist[y+1][x];
                if (best + step[y][x] >= dist[y][x]) continue;
                dist[y][x] = best + step[y][x];
                changed = true;
            }
        }
    } while (changed);
}

typedef struct {
    int (*dist)[W];
    bool called;
} Probe;

// Verify the entire set used to skip other stranded diners, including
// cells reached only after the search has found a fallback street end.
static void check_component(const CitySearch *visited, size_t count, void *context)
{
    Probe *probe = context;
    CHECK(!probe->called);
    probe->called = true;
    size_t reached = 0;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            CHECK(city_route_visited(visited,(Cell){x-W,y+H}) == (probe->dist[y][x] < INF));
            reached += probe->dist[y][x] < INF;
        }
    CHECK(count == reached);
    CHECK(!city_route_visited(visited,(Cell){INT_MIN,INT_MAX}));
    CHECK(!city_route_visited(visited,(Cell){INT_MAX,INT_MIN}));
}

// Two isolated parcels, translated into the classic grid for its door tests.
static void randomized_costs(void)
{
    uint32_t seed = 580;
    for (int trial = 0; trial < 64; ++trial) {
        City *city = new_city(11);
        // Vary the road range, including towns without any paving.
        if (trial >= 32) city_sync_roads(city,&(Town){0});
        int road_width = trial < 32 ? W : trial%(W+1);
        for (int px = 0; px >= -2; --px) buy(city,px,1,NULL);
        for (int y = 0; y < H; ++y) place(city,BENCH,0,H+y,0);
        int facing = trial%4;
        Object shop = {KRUSTY_KRAB,W-7,2};
        CityId id = place(city,shop.kind,shop.x-W,shop.y+H,facing);
        Cell start = {-W,H+trial%H};
        int step[H][W] = {0}, dist[H][W];
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                Cell c = {x-W,y+H};
                dist[y][x] = same(c,start) ? 0 : INF;
                if (city_at(city,c)) continue;
                seed = 1664525u*seed + 1013904223u;
                unsigned roll = (seed >> 16)%10;
                if (roll < 2 && !same(c,start)) place(city,BENCH,c.x,c.y,0);
                else {
                    step[y][x] = roll < 6 && x >= W-road_width ? 1 : 3;
                    if (step[y][x] == 1) CHECK(city_pave(city,c,true));
                }
            }
        }
        reference_costs(step,dist);

        int entrance = INF, edge = INF;
        bool street = false;
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                Cell local = {x,y}, goal = {x-W,y+H};
                int d = dist[y][x];
                if (d < entrance && street_at_entrance(local,shop,facing)) entrance = d;
                if (d < edge && street_at_door_facing(local,shop,facing)) edge = d;
                if (d < INF && step[y][x] == 1) street = true;
                CityRoute route = city_route_cell(city,start,goal);
                if (d == INF) {
                    CHECK(route.status == (step[y][x] ? CITY_ROUTE_BLOCKED : CITY_ROUTE_INVALID));
                    CHECK(!route.count && !route.hops);
                } else {
                    CHECK(route.status == CITY_ROUTE_ENTRANCE);
                    CHECK(same(check_path(city,start,&route),goal) && path_cost(city,&route) == d);
                }
                city_route_free(&route);
            }
        }
        Probe probe = {.dist=dist};
        CityRoute route = city_route_probe(city,start,id,check_component,&probe);
        CHECK(probe.called == (entrance == INF));
        if (entrance < INF || edge < INF || street) {
            Cell end = check_path(city,start,&route);
            Cell local = {end.x+W,end.y-H};
            CHECK((unsigned)local.x < W && (unsigned)local.y < H);
            CHECK(route.status == (entrance < INF ? CITY_ROUTE_ENTRANCE : CITY_ROUTE_TRANSFER));
            CHECK(path_cost(city,&route) == dist[local.y][local.x]);
            if (entrance < INF) {
                CHECK(street_at_entrance(local,shop,facing) && path_cost(city,&route) == entrance);
            } else if (edge < INF) {
                CHECK(street_at_door_facing(local,shop,facing) && path_cost(city,&route) == edge);
            } else CHECK(city_paved(city,end));
        } else CHECK(route.status == CITY_ROUTE_BLOCKED && !route.count && !route.hops);
        city_route_free(&route);
        city_free(city);
    }
}

static void nearby_shop(void)
{
    // On the untouched seed-42 terrain, the old street search walked 23–25
    // hops east to (10,19) for a transfer instead of one hop west to the door.
    City *city = new_city(42);
    purchase(city,0,1);
    purchase(city,-1,1);
    CityId shop = place(city,KRUSTY_KRAB,-9,9,0);
    for (int y = 9; y <= 11; ++y)
        check_walk(city,(Cell){-5,y},shop,CITY_ROUTE_ENTRANCE,1,(Cell){-6,y});

    // An isolated tile must neither capture a passerby nor keep a walker
    // replanning at the same dead end. Connecting it makes the road useful.
    Cell start = {-5,11}, stub = {-5,12};
    CHECK(city_pave(city,stub,true));
    check_walk(city,start,shop,CITY_ROUTE_ENTRANCE,1,(Cell){-6,11});
    check_walk(city,stub,shop,CITY_ROUTE_ENTRANCE,1,(Cell){-6,12});
    CHECK(city_pave(city,(Cell){-6,12},true));
    check_walk(city,start,shop,CITY_ROUTE_ENTRANCE,2,(Cell){-6,12});
    CHECK(city_pave(city,(Cell){-6,12},false));
    check_walk(city,start,shop,CITY_ROUTE_ENTRANCE,1,(Cell){-6,11});

    // A signed start also changes how we approach a classic home.
    CityId cone = city_at(city,(Cell){14,10});
    CityRoute inward = city_route(city,(Cell){-1,13},cone);
    CHECK(inward.status == CITY_ROUTE_ENTRANCE);
    Cell end = check_path(city,(Cell){-1,13},&inward);
    CHECK(street_at_entrance(end,(Object){CONE_HOME,14,10},0));
    city_route_free(&inward);

    // A dynamic destination keeps the same policy inside the original grid.
    CHECK(city_move(city,shop,(Cell){1,10},0));
    check_walk(city,(Cell){5,11},shop,CITY_ROUTE_ENTRANCE,1,(Cell){4,11});
    city_free(city);
}

static void detour_and_transfer(void)
{
    City *city = new_city(11);
    buy(city,0,1,NULL);
    for (int py = 1; py >= -5; --py) buy(city,-1,py,NULL);
    CityId shop = place(city,KRUSTY_KRAB,-9,9,0);
    // The U reaches the shop's north edge after more than 100 paved hops.
    // The east edge across one sand cell remains the better entrance.
    for (int y = -45; y <= 9; ++y) CHECK(city_pave(city,(Cell){-5,y},true));
    for (int y = -45; y <= 8; ++y) CHECK(city_pave(city,(Cell){-8,y},true));
    CHECK(city_pave(city,(Cell){-7,-45},true) && city_pave(city,(Cell){-6,-45},true));
    check_walk(city,(Cell){-5,9},shop,CITY_ROUTE_ENTRANCE,1,(Cell){-6,9});
    city_free(city);

    // No west or north parcel. Seal the two remaining sides, so a transfer
    // is genuinely needed. Opening one gap permits walking from the endpoint.
    city = new_city(11);
    buy(city,0,1,NULL);
    buy(city,-1,1,NULL);
    shop = place(city,KRUSTY_KRAB,-9,9,0);
    for (int y = 9; y <= 13; ++y) place(city,BENCH,-6,y,0);
    for (int x = -9; x <= -7; ++x) place(city,BENCH,x,14,0);
    for (int x = -5; x <= -1; ++x) CHECK(city_pave(city,(Cell){x,11},true));
    Cell end = {-5,11}, gap = {-6,11};
    check_walk(city,(Cell){-1,11},shop,CITY_ROUTE_TRANSFER,4,end);
    check_empty(city,end,shop,CITY_ROUTE_TRANSFER);
    CHECK(city_remove(city,city_at(city,gap)));
    check_walk(city,end,shop,CITY_ROUTE_ENTRANCE,1,gap);
    city_free(city);

    // Both street ends are ten cells from the sealed home by Euclidean
    // distance. A* reaches (2,10) first, but (0,16) costs seven versus nine.
    city = new_city(11);
    buy(city,0,1,NULL);
    buy(city,-1,1,NULL);
    CityId home = place(city,CONE_HOME,-9,9,0);
    for (int y = 9; y <= 10; ++y) place(city,BENCH,-7,y,0);
    for (int x = -9; x <= -8; ++x) place(city,BENCH,x,11,0);
    for (int y = 10; y <= 12; ++y) CHECK(city_pave(city,(Cell){2,y},true));
    CHECK(city_pave(city,(Cell){0,16},true));
    check_walk(city,(Cell){1,14},home,CITY_ROUTE_TRANSFER,3,(Cell){0,16});
    city_free(city);
}

static void obstacles(void)
{
    City *city = new_city(11);
    Cell start = {-5,-4}, rock = {-5,-3}; // Version 1, seed 11.
    buy(city,0,1,NULL);
    buy(city,0,0,NULL);
    buy(city,-1,0,NULL);
    buy(city,-1,-1,&rock);
    buy(city,0,-1,NULL);
    CHECK(city_obstacle(city,rock));
    CityId home = place(city,CONE_HOME,-5,-2,0);
    place(city,BENCH,-5,-5,0);
    for (int y = -4; y <= -3; ++y) {
        place(city,BENCH,-6,y,0);
        place(city,BENCH,-4,y,0);
    }
    check_empty(city,rock,home,CITY_ROUTE_INVALID);
    check_empty(city,start,home,CITY_ROUTE_BLOCKED);
    CHECK(city_clear(city,rock,0));
    CityRoute path = city_route(city,start,home);
    CHECK(path.status == CITY_ROUTE_ENTRANCE && path.count == 1);
    CHECK(same(check_path(city,start,&path),rock));
    city_route_free(&path);
    check_empty(city,rock,home,CITY_ROUTE_ENTRANCE);

    CityId stored = city_add(city,(CityRecord){.type=CITY_BUILDING,
        .building={.object.kind=BENCH,.placement=CITY_STORED}});
    CityId neighbor = city_add(city,(CityRecord){.type=CITY_NEIGHBOR,.neighbor={home,BURGER,0,0}});
    CHECK(stored && neighbor);
    check_empty(NULL,start,home,CITY_ROUTE_INVALID);
    check_empty(city,start,0,CITY_ROUTE_INVALID);
    check_empty(city,start,UINT64_MAX,CITY_ROUTE_INVALID);
    check_empty(city,start,stored,CITY_ROUTE_INVALID);
    check_empty(city,start,neighbor,CITY_ROUTE_INVALID);
    check_empty(city,(Cell){-5,-5},home,CITY_ROUTE_INVALID);
    check_empty(city,(Cell){-10,-1},home,CITY_ROUTE_INVALID);
    check_empty(city,(Cell){INT_MIN,INT_MAX},home,CITY_ROUTE_INVALID);
    check_empty(city,(Cell){INT_MAX,INT_MIN},home,CITY_ROUTE_INVALID);

    // A rotated 5x3 restaurant straddles both axes. Unpaving the rear
    // entrance leaves it accessible. Blocking the entire edge forces transfer.
    CityId grill = place(city,KRUSTY_KRAB,-2,-2,3);
    start = (Cell){3,-2};
    Cell door = {2,-3};
    CHECK(city_pave(city,start,true) && city_pave(city,(Cell){3,-3},true));
    CHECK(city_pave(city,door,true));
    path = city_route(city,start,grill);
    CHECK(path.status == CITY_ROUTE_ENTRANCE && path.count == 2);
    CHECK(same(check_path(city,start,&path),door));
    city_route_free(&path);
    CHECK(city_pave(city,door,false));
    check_walk(city,start,grill,CITY_ROUTE_ENTRANCE,2,door);
    for (int x = -2; x <= 2; ++x) place(city,BENCH,x,-3,0);
    check_empty(city,start,grill,CITY_ROUTE_TRANSFER);
    CHECK(city_move(city,grill,(Cell){-2,-2},1));
    check_empty(city,start,grill,CITY_ROUTE_ENTRANCE);
    CHECK(city_remove(city,grill));
    check_empty(city,start,grill,CITY_ROUTE_INVALID);
    city_free(city);
}

// Different parcels at the same local cell can compete for one cache slot.
// Check each signed axis independently, including an unowned neighbor.
static void parcel_collisions(void)
{
    // Floor division at either end of the signed range and at both seams.
    for (int i = 0; i <= 2*DAY_EDGE; ++i) {
        Cell p = city_parcel((Cell){INT_MIN+i,INT_MAX-i});
        CHECK(p.x == ((int64_t)INT_MIN+i-DAY_EDGE+1)/DAY_EDGE && p.y == (INT_MAX-i)/DAY_EDGE);
        CHECK(same(city_parcel((Cell){-i,i}),(Cell){-(i+DAY_EDGE-1)/DAY_EDGE,i/DAY_EDGE}));
    }
    City *city = new_city(11);
    buy(city,0,1,NULL);
    for (int i = 1; i <= CITY_STEP_SIDE+1; ++i) buy(city,-i,1,NULL);
    for (int i = 1; i <= CITY_STEP_SIDE; ++i) buy(city,-1,1-i,NULL);
    enum { SPAN = CITY_STEP_SIDE*DAY_EDGE };
    Cell road = {-1,DAY_EDGE}, west = {-1-SPAN,DAY_EDGE};
    Cell north = {-1,DAY_EDGE-SPAN}, east = {-1+SPAN,DAY_EDGE};
    CHECK(city_pave(city,road,true));
    CityId bench = place(city,BENCH,north.x,north.y,0);
    CitySteps steps = {0};
    CHECK(city_route_step(city,road,&steps) == 1);
    CHECK(city_route_step(city,west,&steps) == 3);
    CHECK(city_route_step(city,road,&steps) == 1);
    CHECK(city_route_step(city,north,&steps) == 0);
    CHECK(city_remove(city,bench));
    CHECK(city_route_step(city,north,&steps) == 3);
    CHECK(city_route_step(city,road,&steps) == 1);
    CHECK(city_route_step(city,east,&steps) == 0);
    CHECK(city_route_step(city,road,&steps) == 1);
    CHECK(city_pave(city,road,false));
    CHECK(city_route_step(city,road,&steps) == 3);
    city_free(city);
}

// A sealed street fits in the direct index first, then extends beyond both
// the trip window and the counter queue's cost cache. Include the far end
// in the blocked component but never include the benches on the boundary.
static void check_street(const CitySearch *visited, size_t count, void *context)
{
    int *width = context;
    CHECK(*width > 0 && count == (size_t)*width*DAY_EDGE);
    for (int y = DAY_EDGE-1; y <= 2*DAY_EDGE; ++y)
        for (int x = -*width-1; x <= 1; ++x) {
            bool inside = x >= -*width && x < 0 && y >= DAY_EDGE && y < 2*DAY_EDGE;
            CHECK(city_route_visited(visited,(Cell){x,y}) == inside);
        }
    CHECK(!city_route_visited(visited,(Cell){INT_MIN,INT_MAX}));
    CHECK(!city_route_visited(visited,(Cell){INT_MAX,INT_MIN}));
    *width = 0;
}

static void counter_streets(void)
{
    City *city = new_city(11);
    buy(city,0,1,NULL);
    CityId home = place(city,CONE_HOME,3,12,2);
    for (int y = 9; y <= 17; ++y) place(city,BENCH,0,y,0);
    const Cell start = {-20,13};
    int blocks = 0;
    for (int pass = 0; pass < 2; ++pass) {
        while (blocks < (pass ? 23 : 5)) buy(city,-(++blocks),1,NULL);
        if (!pass) for (int x = -3; x < 0; ++x) CHECK(city_pave(city,(Cell){x,13},true));
        CityRouteCosts costs = {0};
        for (int j = 0; j < 2; ++j) {
            int width = blocks*DAY_EDGE;
            Cell at = {start.x-j,start.y};
            CityRoute route = city_route_candidate(city,at,home,check_street,&width,&costs);
            CHECK(!width && route.status == CITY_ROUTE_TRANSFER);
            CHECK(same(check_path(city,at,&route),(Cell){-1,13}));
            city_route_free(&route);
        }
    }

    // Edit the road and open the gate. The only route now doubles back
    // around the far end of a new wall, spilling mid-search in both directions.
    for (int x = -3; x < 0; ++x) CHECK(city_pave(city,(Cell){x,13},false));
    CHECK(city_remove(city,city_at(city,(Cell){0,12})));
    int west = -blocks*DAY_EDGE;
    for (int x = west+1; x < 0; ++x) place(city,BENCH,x,13,0);
    CityRouteCosts costs = {0};
    Cell a = {-20,14}, b = {-1,12};
    CityRoute trip = city_route_candidate(city,a,home,NULL,NULL,&costs);
    CHECK(trip.status == CITY_ROUTE_ENTRANCE && same(check_path(city,a,&trip),(Cell){2,12}));
    CHECK(trip.count == (size_t)(a.x-west+2+2-west));
    city_route_free(&trip);
    trip = city_route_cell(city,b,a);
    CHECK(trip.status == CITY_ROUTE_ENTRANCE && same(check_path(city,b,&trip),a));
    CHECK(trip.count == (size_t)(a.x-west+2+b.x-west));
    city_route_free(&trip);
    city_free(city);
}

// Two equally long streets reach separate parts of the same restaurant edge.
// Only the distant end differs, well beyond a walker's local window.
static void landing_areas(void)
{
    City *city = new_city(11);
    enum { BLOCKS = 23, WEST = -BLOCKS*DAY_EDGE };
    for (int x = 0; x >= -BLOCKS; --x) buy(city,x,1,NULL);
    for (int y = 9; y <= 17; ++y) place(city,BENCH,0,y,0);
    CityId home = place(city,KRUSTY_KRAB,-7,11,2);
    for (int x = WEST; x < 0; ++x)
        if (!city_at(city,(Cell){x,13})) place(city,BENCH,x,13,0);
    // Both sides have two entrances. Several choices share the south side.
    Cell choices[] = {{-2,12},{-2,14},{-9,15},{-3,14}};
    CHECK(city_route_landing(city,home,choices,4) == 0);
    CityId far = place(city,BENCH,WEST,9,0);
    CHECK(city_route_landing(city,home,choices,4) == 1);
    CHECK(city_remove(city,far));

    // Only the south still has an entrance. Give the north one more cell,
    // then equalize the two areas and check the door and local tie breakers.
    for (int y = 11; y <= 12; ++y) place(city,BENCH,-8,y,0);
    for (int x = WEST; x < WEST+3; ++x) place(city,BENCH,x,17,0);
    CHECK(city_route_landing(city,home,choices,4) == 0);
    CHECK(city_remove(city,city_at(city,(Cell){WEST,17})));
    CHECK(city_route_landing(city,home,choices,4) == 1);
    CHECK(city_route_landing(city,0,choices,4) == 0);
    // Rejoin the two sides at the far end. The first choice wins again.
    CHECK(city_remove(city,city_at(city,(Cell){WEST,13})));
    CHECK(city_route_landing(city,home,choices,4) == 0);
    city_free(city);
}

static void long_route(void)
{
    City *city = new_city(11);
    enum { ARM = 80, BEND = (1-ARM)*DAY_EDGE+4 };
    for (int n = 0; n < ARM; ++n) buy(city,-n,1,NULL);
    for (int n = 0; n < ARM; ++n) buy(city,1-ARM,-n,NULL);
    CHECK(city_purchases(city) == 2*ARM && !city_owned(city,(Cell){0,0}));

    // Seal the original streets off from the L. Place more than the old
    // object ceiling before the destination, leaving both long legs open.
    for (int y = 9; y <= 17; ++y) place(city,BENCH,8,y,0);
    for (int i = 1; i <= 520; ++i) place(city,BENCH,-i,16,0);
    CityId home = place(city,CONE_HOME,BEND,BEND,0);
    Cell start = {7,13};
    CityRoute sand = city_route(city,start,home);
    CHECK(sand.status == CITY_ROUTE_ENTRANCE && sand.count > TOWN_SIZE*TOWN_SIZE);
    Cell end = check_path(city,start,&sand);
    CHECK(same(end,(Cell){BEND+1,BEND+2}) || same(end,(Cell){BEND+2,BEND+1}));
    CHECK(sand.count == (size_t)(start.x+start.y-2*BEND-3));
    city_route_free(&sand);

    for (int x = start.x; x >= BEND; --x) CHECK(city_pave(city,(Cell){x,start.y},true));
    for (int y = start.y-1; y >= BEND+2; --y) CHECK(city_pave(city,(Cell){BEND,y},true));
    CityRoute direct = city_route(city,start,home);
    CHECK(direct.status == CITY_ROUTE_ENTRANCE && direct.count == (size_t)(start.x+start.y-2*BEND-2));
    CHECK(same(check_path(city,start,&direct),(Cell){BEND,BEND+2}));

    CHECK(city_pave(city,(Cell){0,13},false));
    CityRoute broken = city_route(city,start,home);
    CHECK(broken.status == CITY_ROUTE_ENTRANCE && broken.count == direct.count);
    CHECK(same(check_path(city,start,&broken),(Cell){BEND,BEND+2}));
    CHECK(same(broken.hops[6],(Cell){0,13}) && !city_paved(city,broken.hops[6]));
    city_route_free(&broken);
    // Two equal detours across zero. Replanning must choose the same hops.
    for (int x = -1; x <= 1; ++x) {
        CHECK(city_pave(city,(Cell){x,12},true));
        CHECK(city_pave(city,(Cell){x,14},true));
    }
    CityRoute a = city_route(city,start,home), b = city_route(city,start,home);
    CHECK(a.status == CITY_ROUTE_ENTRANCE && a.count == direct.count+2);
    CHECK(same(check_path(city,start,&a),(Cell){BEND,BEND+2}));
    CHECK(a.status == b.status && a.count == b.count && a.hops != b.hops);
    for (size_t i = 0; i < a.count; ++i) {
        CHECK(same(a.hops[i],b.hops[i]));
        CHECK(city_paved(city,a.hops[i]));
    }
    city_route_free(&a);
    city_route_free(&b);

    CHECK(city_remove(city,city_at(city,(Cell){-1,16})));
    CHECK(city_move(city,home,(Cell){BEND+1,0},0));
    CityRoute moved = city_route(city,start,home);
    CHECK(moved.status == CITY_ROUTE_ENTRANCE && moved.count < direct.count);
    CHECK(same(check_path(city,start,&moved),(Cell){BEND,1}));
    city_free(city);
    CHECK(same(direct.hops[6],(Cell){0,13}));
    CHECK(same(moved.hops[moved.count-1],(Cell){BEND,1}));
    city_route_free(&direct);
    city_route_free(&moved);
    CHECK(!moved.hops && !moved.count);
    city_route_free(&moved);
    city_route_free(NULL);
}

int main(void)
{
    legacy();
    live_addresses();
    randomized_costs();
    nearby_shop();
    detour_and_transfer();
    obstacles();
    parcel_collisions();
    counter_streets();
    landing_areas();
    long_route();
    return 0;
}
