#ifndef TEST_TOY_DOCK_STREET_H
#define TEST_TOY_DOCK_STREET_H

#include "toy_cafe_street.h"

enum { DOCK = 4, DOCK_X = -5, DOCK_Y = 14 };

static inline void dock_block(Game *g)
{
    cafe_block(g);
    check_clear(g,DOCK_X,DOCK_Y,2);
    // The second garden is the last borrowed address in this review.
    Object o = {TOY_FACTORY_DOCK,BLOCK+DOCK_X,BLOCK+DOCK_Y};
    CHECK(g->town.objects[DOCK].kind == GARDEN);
    CHECK(city_check_story(g->city,&g->town,o,-1,0) == PLACE_OK);
    for (int face = 1; face < 4; ++face)
        CHECK(city_check_story(g->city,&g->town,o,-1,face) == PLACE_INVALID);
    g->town.objects[DOCK] = o;
    g->town.flipped[DOCK] = 0;
    CHECK(city_sync_story(g->city,&g->town));
    CityId id = city_at(g->city,(Cell){o.x,o.y});
    CHECK(id);
    for (int i = APARTMENTS; i < DOCK; ++i) {
        Object other = g->town.objects[i];
        CHECK(city_at(g->city,(Cell){other.x,other.y}) != id);
    }
    for (int x = 0; x < 2; ++x)
        for (int y = 0; y < 2; ++y)
            CHECK(city_at(g->city,(Cell){o.x+x,o.y+y}) == id);
    for (int y = 12; y <= DOCK_Y; ++y)
        CHECK(city_pave(g->city,(Cell){o.x+2,BLOCK+y},true));
}

static inline void dock_street(Game *g)
{
    cafe_neighborhood(g,DOCK_STREET);
    // Keep the access road, both front corners and the antlers clear.
    static const int pieces[][4] = {
        {HOLIDAY_TREE,-6,16}, {WINTER_PLANT_2,-3,18}, {SUNSET_LIGHT,-1,15,1},
        {GARLAND_POLE,-7,17}, {GIFT_STACK_3,-6,19}, {GIFT_STACK_2,-1,13},
        {CIVILIAN_BEND,4,13,2}, {CIVILIAN_PIER,-5,-9,1}, {CIVILIAN_TOWER,5,-15},
        {HOLIDAY_TREE,6,16}, {WINTER_PLANT_5,1,16}, {GARLAND_POLE,4,-15}, {STREET_LIGHT,1,13,1},
        {WINTER_PLANT_5,7,4}, {WINTER_PLANT_2,7,6}
    };
    for (size_t i = 0; i < sizeof pieces/sizeof *pieces; ++i) {
        int x = pieces[i][1], y = pieces[i][2];
        Footprint f = oriented(footprints[pieces[i][0]],pieces[i][3]);
        for (int u = 0; u < f.w; ++u)
            for (int v = 0; v < f.h; ++v) {
                Cell c = {BLOCK+x+u,BLOCK+y+v};
                if (city_obstacle(g->city,c)) CHECK(city_clear(g->city,c,0));
            }
        street_piece(g,pieces[i][0],x,y,pieces[i][3]);
    }
    CHECK(city_validate_layout(g->city,&g->town));
}

#endif
