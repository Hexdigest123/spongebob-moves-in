#ifndef TEST_HOLIDAY_STREET_H
#define TEST_HOLIDAY_STREET_H

#include "editor.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { DAY = 300*SIM_HZ, DUSK = 614*SIM_HZ, NIGHT = 750*SIM_HZ };

// Use a real hidden framebuffer at both sizes. Resizing can take a few frames.
static inline Viewport street_view(int width)
{
    int height = width*9/16, steady = 0;
    for (int i = 0; i < 200 && steady < 5; ++i) {
        bool fits = GetRenderWidth() == width && GetRenderHeight() == height;
        if (!fits) SetWindowSize(width,height);
        steady = fits ? steady+1 : 0;
        BeginDrawing();
        EndDrawing();
        WaitTime(.01);
    }
    return steady == 5 ? viewport_fit(width,height) : (Viewport){0};
}

static inline bool same(Image a, Image b)
{
    return a.data && b.data && a.width == b.width && a.height == b.height &&
           a.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 && a.format == b.format &&
           !memcmp(a.data,b.data,(size_t)a.width*a.height*4);
}

// Along and across a road in half tiles, with the shooter on the far side.
static Vector2 street(float along, float depth)
{
    return (Vector2){22+(depth+along)*.5f,22+(depth-along)*.5f};
}

static float ease(float t, float from, float to)
{
    float u = fmaxf(0,fminf(1,(t-from)/(to-from)));
    return u*u*(3-2*u);
}

static int difference(Color a, Color b)
{
    return abs(a.r-b.r)+abs(a.g-b.g)+abs(a.b-b.b);
}

static int changed(Image a, Image b, Vector2 center, float rx, float ry)
{
    int total = 0;
    for (int y = (int)(center.y-ry); y <= center.y+ry; ++y)
        for (int x = (int)(center.x-rx); x <= center.x+rx; ++x) {
            int i = y*a.width+x;
            total += difference(((Color *)a.data)[i],((Color *)b.data)[i]) > 25;
        }
    return total;
}

// Where both silhouettes differ from each other and the road, the front
// actor's pixels should survive. Allow for antialiased edges and shadows.
static inline bool front_matches(Image both, Image front, Image back, Image road, int minimum)
{
    int overlap = 0, correct = 0;
    for (int i = 0; i < road.width*road.height; ++i) {
        Color b = ((Color *)road.data)[i], s = ((Color *)back.data)[i], f = ((Color *)front.data)[i];
        if (difference(s,b) < 60 || difference(f,b) < 60 || difference(f,s) < 60) continue;
        ++overlap;
        correct += difference(((Color *)both.data)[i],f) < 30;
    }
    return overlap > minimum && correct > .9f*overlap;
}

// Disposable street shared by the HEX-791 visitor reviews.
static inline bool holiday_street(Game *g)
{
    game_init(g);
    g->mode = STORY;
    g->bubbles = false;
    g->walk_seed = 1357;
    FirstDay *d = &g->day;
    day_init(d);
    d->sectors = 0xffff;
    g->city = city_import(d,11);
    if (!g->city || !city_attach(g->city,d)) return false;
    d->lots[PINEAPPLE_LOT] = (Cell){15,20};
    d->opening[2] = (Cell){30,5};
    for (int i = 3; i < DAY_OPENING; ++i) d->opening[i].x += 9;
    if (!day_town(d,&g->town)) return false;
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            bool paved = abs(x+y-44) <= 2 && abs(x-y) <= 15;
            int bit = y*TOWN_SIZE+x;
            if (g->town.paths[y][x] != paved) d->paving[bit/8] ^= (unsigned char)(1u << (bit%8));
        }
    if (!day_town(d,&g->town)) return false;
    story_neighbors(g);
    g->gary.visible = false;
    for (int i = 0; i < RESIDENT_COUNT; ++i) g->walkers[i].position = (Vector2){5,5};
    g->winter = (Winter){.snow=true,.flurry=1};
    g->camera = (TownCamera){project(21,21),ZOOM_MAX};
    g->sky_ticks = DAY;
    static const int pieces[][3] = {
        {MOAI,6,-8}, {ROCK_HOME,-10,-8}, {HOLIDAY_TREE,0,-8},
        {GIFT_STACK_3,-2,-10}, {GIFT_STACK_2,2,-10},
        {GARLAND_POLE,-7,-3}, {GARLAND_POLE,7,-3},
        {HOLIDAY_TREE,-9,-3}, {HOLIDAY_TREE,9,-3},
        {STREET_LIGHT,-3,-3}, {STREET_LIGHT,1,-5},
        {LAWN_REINDEER,-5,-3}, {BOTTLE_SHOOTER,5,-3},
        {WINTER_PLANT_5,-1,-7}, {WINTER_PLANT_5,1,-7},
        {CANDY_ARCH,-8,4}, {SNOW_GLOBE,8,4},
        {HOLIDAY_TREE,-6,6}, {HOLIDAY_TREE,6,6},
        {GIFT_STACK_2,-4,6}, {GIFT_STACK_3,4,6},
        {WINTER_PLANT_2,-2,6}, {WINTER_PLANT_2,2,6},
        {GARLAND_POLE,-5,5}, {GARLAND_POLE,5,5}
    };
    for (size_t i = 0; i < sizeof pieces/sizeof *pieces; ++i) {
        int k = pieces[i][0];
        Vector2 p = street(pieces[i][1],pieces[i][2]);
        if (!town_place(&g->town,footprints,(Object){k,(int)p.x,(int)p.y},-1)) return false;
        if (k == STREET_LIGHT) {
            g->town.light_mode[g->town.count-1] = 1;
            g->town.flipped[g->town.count-1] = pieces[i][1] < 0;
        }
        if (k == BOTTLE_SHOOTER) {
            Vector2 post = {p.x-1.1f,p.y+.6f};
            stan_send(&g->winter,post,post,true);
            for (int j = 0; j < SIM_HZ; ++j) winter_step(&g->winter);
        }
    }
    return g->winter.visitor && stan_ready(&g->winter) && !g->winter.faint;
}

#endif
