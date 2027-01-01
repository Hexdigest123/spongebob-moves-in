#ifndef TEST_TOY_CAFE_STREET_H
#define TEST_TOY_CAFE_STREET_H

#include "toy_factory_street.h"

enum { CAFE = 3, CAFE_X = 6, CAFE_Y = -10 };

static inline void cafe_block(Game *g)
{
    factory_block(g);
    // Borrow the first empty garden's opening index in this disposable City.
    Object o = {MILK_COOKIE_CAFE,BLOCK+CAFE_X,BLOCK+CAFE_Y};
    CHECK(g->town.objects[CAFE].kind == GARDEN);
    CHECK(city_check_story(g->city,&g->town,o,-1,0) == PLACE_OK);
    for (int face = 1; face < 4; ++face)
        CHECK(city_check_story(g->city,&g->town,o,-1,face) == PLACE_INVALID);
    g->town.objects[CAFE] = o;
    g->town.flipped[CAFE] = 0;
    CHECK(city_sync_story(g->city,&g->town));
    CityId id = city_at(g->city,(Cell){o.x,o.y});
    CHECK(id && id != city_at(g->city,(Cell){BLOCK,BLOCK}));
    CHECK(id != city_at(g->city,(Cell){BLOCK+FACTORY_X,BLOCK+FACTORY_Y}));
    for (int x = 0; x < 3; ++x)
        for (int y = 0; y < 3; ++y)
            CHECK(city_at(g->city,(Cell){o.x+x,o.y+y}) == id);
    // The short spur meets the door on the right of the tree and parcels.
    for (int y = -7; y <= -5; ++y)
        CHECK(city_pave(g->city,(Cell){BLOCK+8,BLOCK+y},true));
}

static inline void cafe_neighborhood(Game *g, int stage)
{
    factory_neighborhood(g,stage);
    static const int pieces[][4] = {
        {HOLIDAY_TREE,11,-9}, {LAWN_REINDEER,11,-8,1},
        {WINTER_PLANT_5,6,-6}, {CIVILIAN_TERRACE,12,-13,1},
        {CANDY_ARCH,12,-10}, {SUNSET_LIGHT,13,-10}, {HOLIDAY_TREE,14,-5},
        {WINTER_PLANT_2,12,-3}, {GIFT_STACK_2,11,-2}, {STREET_LIGHT,11,1},
        {CIVILIAN_PIER,15,2,3}, {GARLAND_POLE,16,-6}
    };
    for (size_t i = 0; i < sizeof pieces/sizeof *pieces; ++i) {
        int k = pieces[i][0], x = pieces[i][1], y = pieces[i][2];
        // Leave the near lane clear for the longer walk past the café.
        if (stage == DOCK_STREET && k == STREET_LIGHT) { ++x; ++y; }
        Footprint f = oriented(footprints[k],pieces[i][3]);
        for (int u = 0; u < f.w; ++u)
            for (int v = 0; v < f.h; ++v) {
                Cell c = {BLOCK+x+u,BLOCK+y+v};
                if (city_obstacle(g->city,c)) CHECK(city_clear(g->city,c,0));
            }
        street_piece(g,k,x,y,pieces[i][3]);
    }
    CHECK(city_validate_layout(g->city,&g->town));
}

static inline void cafe_street(Game *g)
{
    cafe_neighborhood(g,CAFE_STREET);
}

#endif
