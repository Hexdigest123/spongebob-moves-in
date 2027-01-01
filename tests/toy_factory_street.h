#ifndef TEST_TOY_FACTORY_STREET_H
#define TEST_TOY_FACTORY_STREET_H

#include "toy_street.h"
#include "core/city_route.h"

enum { FACTORY = 2, FACTORY_X = -10, FACTORY_Y = 6 };

// Keep both doors in the City's occupancy index until the route checks
// finish. Borrow the Seed Shop slot alongside the apartments' Cone House.
static inline void factory_block(Game *g)
{
    toy_block(g);
    Object o = {TOY_FACTORY,BLOCK+FACTORY_X,BLOCK+FACTORY_Y};
    CHECK(g->town.objects[FACTORY].kind == SEED_SHOP);
    CHECK(city_check_story(g->city,&g->town,o,-1,0) == PLACE_OK);
    for (int face = 1; face < 4; ++face)
        CHECK(city_check_story(g->city,&g->town,o,-1,face) == PLACE_INVALID);
    g->town.objects[FACTORY] = o;
    g->town.flipped[FACTORY] = 0;
    CHECK(city_sync_story(g->city,&g->town));
    CityId id = city_at(g->city,(Cell){o.x,o.y});
    CHECK(id && id != city_at(g->city,(Cell){BLOCK,BLOCK}));
    for (int x = 0; x < 3; ++x)
        for (int y = 0; y < 3; ++y)
            CHECK(city_at(g->city,(Cell){o.x+x,o.y+y}) == id);
    // Continue the road to the front step, and move the back lane away
    // from the arch and the reindeer in Patchy's arrangement.
    Cell join = {BLOCK-12,BLOCK};
    if (city_obstacle(g->city,join)) CHECK(city_clear(g->city,join,0));
    CHECK(city_pave(g->city,join,true));
    for (int y = 0; y <= 16; ++y) {
        if (y >= 1 && y <= 14) CHECK(city_pave(g->city,(Cell){BLOCK-11,BLOCK+y},false));
        Cell c = {BLOCK-13,BLOCK+y};
        if (city_obstacle(g->city,c)) CHECK(city_clear(g->city,c,0));
        CHECK(city_pave(g->city,c,true));
    }
    for (int x = -7; x <= -4; ++x)
        CHECK(city_pave(g->city,(Cell){BLOCK+x,BLOCK+7},true));
}

static inline void factory_neighborhood(Game *g, int stage)
{
    toy_neighborhood(g,stage);
    // Keep Patchy's arch, reindeer and globe on the factory's left, but
    // move the arch clear of the star and the garland clear of the posts.
    static const int pieces[][5] = {
        {CANDY_ARCH,-2,1}, {LAWN_REINDEER,-1,3,1}, {HOLIDAY_TREE,-2,0},
        {SNOW_GLOBE,-7,1}, {GARLAND_POLE,3,-1,1},
        {WINTER_PLANT_5,-1,4}, {STREET_LIGHT,1,6},
        {WINTER_PLANT_2,0,4}, {SUNSET_LIGHT,5,-1},
        {CIVILIAN_BEND,2,-4}, {WINTER_PLANT_2,4,-2},
        {CIVILIAN_HOME,-5,0}, {CIVILIAN_BEND,-6,5}, {NUTCRACKER_1,-4,4},
        {HOLIDAY_TREE,-4,6}, {GIFT_STACK_3,-2,5}, {CIVILIAN_TOWER,-2,15},
        {CIVILIAN_PIER,0,13}, {HOLIDAY_TREE,5,10,0,DOCK_STREET}, {GIFT_STACK_2,7,6,0,DOCK_STREET},
        {GARLAND_POLE,8,9,0,DOCK_STREET}, {WINTER_PLANT_5,8,5}, {STREET_LIGHT,10,6,1,DOCK_STREET},
        {HOLIDAY_TREE,13,3}, {OLIVE_CORAL,10,8,0,DOCK_STREET}
    };
    for (size_t i = 0; i < sizeof pieces/sizeof *pieces; ++i) {
        int k = pieces[i][0], x = FACTORY_X+pieces[i][1], y = FACTORY_Y+pieces[i][2];
        if (pieces[i][4] && stage >= pieces[i][4]) continue;
        for (int u = 0; u < footprints[k].w; ++u) {
            for (int v = 0; v < footprints[k].h; ++v) {
                Cell c = {BLOCK+x+u,BLOCK+y+v};
                if (city_obstacle(g->city,c)) CHECK(city_clear(g->city,c,0));
            }
        }
        street_piece(g,k,x,y,pieces[i][3]);
    }
    CHECK(city_validate_layout(g->city,&g->town));
}

static inline void factory_street(Game *g)
{
    factory_neighborhood(g,FACTORY_STREET);
}

// Borrow a real walker. The caller can play the approach one tick at a time.
static inline CityRoute street_route(Game *g, int index, Cell start)
{
    Object o = g->town.objects[index];
    CityId id = city_at(g->city,(Cell){o.x,o.y});
    CityRoute route = city_route(g->city,start,id);
    CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count);
    g->neighbors[KRABS] = start;
    walk_reset(g);
    Walker *w = &g->walkers[KRABS];
    CHECK(!w->remaining && route.count <= sizeof w->route/sizeof *w->route);
    w->duration = SIM_HZ;
    w->rest = 0;
    for (size_t i = route.count; i; --i) w->route[w->remaining++] = route.hops[i-1];
    return route;
}

static inline Walker *street_arrival(Game *g, int index, Cell start)
{
    CityRoute route = street_route(g,index,start);
    Walker *w = &g->walkers[KRABS];
    for (size_t i = 0; i < route.count; ++i) {
        walk_step(g,SIM_HZ);
        CHECK(!w->teleport && !city_at(g->city,w->cell));
        CHECK(w->cell.x == route.hops[i].x && w->cell.y == route.hops[i].y);
        CHECK(town_at(&g->town,footprints,w->cell) < 0);
    }
    city_route_free(&route);
    return w;
}

// Only the opening addresses are indexed by City here. Check every hop
// against the additional decorations in the furnished Town as well.
static inline void check_road(const Game *g, Cell start, Cell end)
{
    CityRoute road = city_route_cell(g->city,start,end);
    CHECK(road.status == CITY_ROUTE_ENTRANCE && road.count);
    for (size_t i = 0; i <= road.count; ++i) {
        Cell c = i ? road.hops[i-1] : start;
        CHECK(city_paved(g->city,c) && town_at(&g->town,footprints,c) < 0);
    }
    city_route_free(&road);
}

static inline void check_clear(const Game *g, int x, int y, int side)
{
    for (int u = 0; u < side; ++u) {
        for (int v = 0; v < side; ++v) {
            Cell c = {BLOCK+x+u,BLOCK+y+v};
            CHECK(city_owned(g->city,c) && !city_obstacle(g->city,c) && !city_paved(g->city,c));
            CHECK(town_at(&g->town,footprints,c) < 0);
        }
    }
}

static inline void check_visitors(const Game *g, const Fran *fran, const ElfWorkers *crew, int tick)
{
    Vector2 feet[ELF_WORKERS+2] = {g->winter.position,fran->position};
    for (int i = 0; i < ELF_WORKERS; ++i) feet[i+2] = crew->actor[i].position;
    for (int i = 0; i < ELF_WORKERS+2; ++i) {
        Cell c = {(int)roundf(feet[i].x),(int)roundf(feet[i].y)};
        CHECK(city_owned(g->city,c) && !city_obstacle(g->city,c));
        if (town_at(&g->town,footprints,c) >= 0)
            fprintf(stderr,"tick %d, visitor %d, occupied %d,%d\n",tick,i,c.x-BLOCK,c.y-BLOCK);
        CHECK(town_at(&g->town,footprints,c) < 0);
        for (int j = 0; j < i; ++j) CHECK(hypotf(feet[i].x-feet[j].x,feet[i].y-feet[j].y) > 1);
    }
}

#endif
