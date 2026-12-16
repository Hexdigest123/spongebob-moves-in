#include "game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game, fast;

static void check_school(const Game *g, int expected)
{
    int count = 0;
    for (int id = 0; id < MAP_PARCELS; ++id) {
        const Jelly *j = &g->jellies.swimmers[id];
        if (!j->random) continue;
        ++count;
        CHECK((unsigned)j->palette < JELLY_COUNT);
        CHECK(j->lifetime >= 50*SIM_HZ && j->lifetime <= 110*SIM_HZ);
        CHECK(j->age >= 0 && j->age < j->lifetime);
        CHECK(j->phase >= 0 && j->phase < 2*PI);
        Cell c = {(int)floorf(j->position.x+.5f), (int)floorf(j->position.y+.5f)};
        CHECK(town_land(g,c));
    }
    CHECK(count == expected);
}

static void check_weights(void)
{
    int counts[2][JELLY_COUNT] = {0};
    enum { schools = 25000, samples = schools*4 };
    for (uint32_t i = 1; i <= schools; ++i) {
        game.jellies = (JellySchool){.seed = i*2654435761u};
        for (int visit = 0; visit < 2; ++visit) {
            jelly_step(&game,1);
            check_school(&game,4);
            for (int id = 0; id < MAP_PARCELS; ++id) {
                Jelly *j = &game.jellies.swimmers[id];
                if (!j->random) continue;
                CHECK(j->age == 0);
                ++counts[visit][j->palette];
                j->age = j->lifetime-1; // Skip to the next handoff.
            }
        }
    }
    for (int visit = 0; visit < 2; ++visit) {
        const int *n = counts[visit];
        CHECK(n[JELLY_PINK] > .94*samples && n[JELLY_PINK] < .96*samples);
        CHECK(n[JELLY_BLUE] > .025*samples && n[JELLY_BLUE] < .035*samples);
        CHECK(n[JELLY_LILAC] > .011*samples && n[JELLY_LILAC] < .019*samples);
        CHECK(n[JELLY_GOLD] > .003*samples && n[JELLY_GOLD] < .007*samples);
    }
    game.jellies = (JellySchool){0};
}

int main(void)
{
    game.mode = STORY;
    game.walk_seed = 739;
    game.walkers[0].random = 123;
    day_init(&game.day);
    unsigned random = game.day.random;
    check_weights();
    fast = game;
    fast.fast = true;
    camera_home(&fast.camera);
    fast.camera.zoom = ZOOM_MAX;
    bool rested = false, surged = false, crossed = false;
    int arrivals[MAP_PARCELS] = {0};
    bool varied = false;
    for (int t = 0; t < 260*SIM_HZ; ++t) {
        if (t == 30*SIM_HZ) game.day.sectors |= 1 << 1;
        fast.day.sectors = game.day.sectors;
        JellySchool before = game.jellies;
        jelly_step(&game,1);
        check_school(&game,t < 30*SIM_HZ ? 4 : 5);
        for (int id = 0; id < MAP_PARCELS; ++id) {
            const Jelly *j = &game.jellies.swimmers[id], *old = &before.swimmers[id];
            if (!j->random) continue;
            float alpha = jelly_opacity(j);
            CHECK(alpha >= 0 && alpha <= 1);
            CHECK(fabsf(alpha-jelly_opacity(old)) < .03f);
            if (!old->random || old->age+1 == old->lifetime) {
                CHECK(j->age == 0 && alpha == 0 && jelly_opacity(old) == 0);
                ++arrivals[id];
                varied |= old->random && old->lifetime != j->lifetime;
            } else {
                CHECK(j->age == old->age+1 && j->lifetime == old->lifetime);
                CHECK(j->palette == old->palette);
                CHECK(hypotf(j->position.x-old->position.x,j->position.y-old->position.y) < .1f);
                if (j->age == j->lifetime/2) CHECK(alpha == 1);
            }
        }
        if (t%5 != 4) continue;
        jelly_step(&fast,5);
        jelly_step(&fast,0);
        for (int id = 0; id < MAP_PARCELS; ++id) {
            Jelly j = game.jellies.swimmers[id], other = fast.jellies.swimmers[id];
            if (!j.random) continue;
            CHECK(j.position.x == other.position.x && j.position.y == other.position.y);
            CHECK(j.phase == other.phase);
            CHECK(j.age == other.age && j.lifetime == other.lifetime && j.palette == other.palette);
            rested |= j.speed == 0;
            surged |= j.speed > 1;
            Cell home = parcel_origin(id);
            crossed |= j.position.x < home.x-.5f || j.position.y < home.y-.5f;
        }
    }
    for (int id = 0; id < MAP_PARCELS; ++id)
        if (town_land(&game,parcel_origin(id))) CHECK(arrivals[id] >= 3);
    CHECK(varied && rested && surged && crossed);
    CHECK(game.day.random == random && game.walk_seed == 739 && game.walkers[0].random == 123);
    game = (Game){.mode=SANDBOX};
    jelly_step(&game,1);
    check_school(&game,MAP_PARCELS);
    return 0;
}
