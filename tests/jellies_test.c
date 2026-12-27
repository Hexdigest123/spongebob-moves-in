#include "game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game, fast;

static void check_school(const Game *g)
{
    CHECK(TOWN_JELLIES == 3);
    for (int id = 0; id < TOWN_JELLIES; ++id) {
        const Jelly *j = &g->jellies.swimmers[id];
        CHECK(j->random && town_land(g,j->home));
        CHECK(j->home.x%DAY_EDGE == 0 && j->home.y%DAY_EDGE == 0);
        for (int i = 0; i < id; ++i) {
            Cell other = g->jellies.swimmers[i].home;
            CHECK(j->home.x != other.x || j->home.y != other.y);
        }
        CHECK((unsigned)j->palette < JELLY_COUNT);
        CHECK(j->lifetime >= 50*SIM_HZ && j->lifetime <= 110*SIM_HZ);
        CHECK(j->age >= 0 && j->age < j->lifetime);
        CHECK(j->phase >= 0 && j->phase < 2*PI);
        Cell c = {(int)floorf(j->position.x+.5f), (int)floorf(j->position.y+.5f)};
        CHECK(town_land(g,c));
        if (!j->age) {
            CHECK(c.x >= j->home.x && c.x < j->home.x+DAY_EDGE);
            CHECK(c.y >= j->home.y && c.y < j->home.y+DAY_EDGE);
        }
    }
}

static void check_weights(void)
{
    int counts[2][JELLY_COUNT] = {0};
    enum { schools = 25000, samples = schools*TOWN_JELLIES };
    for (uint32_t i = 1; i <= schools; ++i) {
        game.jellies = (JellySchool){.seed = i*2654435761u};
        for (int visit = 0; visit < 2; ++visit) {
            jelly_step(&game,1);
            check_school(&game);
            for (int id = 0; id < TOWN_JELLIES; ++id) {
                Jelly *j = &game.jellies.swimmers[id];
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

static void check_activities(void)
{
    // The draw budget must respond even on a frame with no simulation ticks.
    fast = game;
    CHECK(ambient_jelly_limit(&fast) == 3);
    fast.day.trips[0] = (FishingTrip){.members=(1<<SPONGEBOB)|(1<<PATRICK),.ticks=1};
    CHECK(ambient_jelly_limit(&fast) == 2); // One shared target.
    fast.day.trips[0].members = 1<<SPONGEBOB;
    fast.day.trips[1] = (FishingTrip){.members=1<<PATRICK,.ticks=1};
    CHECK(ambient_jelly_limit(&fast) == 1);
    fast.jelly_release = 1;
    CHECK(ambient_jelly_limit(&fast) == 0);
    jelly_step(&fast,0);
    CHECK(!memcmp(&game.jellies,&fast.jellies,sizeof game.jellies));
    fast.jelly_release = 0;
    fast.day.trips[0].ticks = 0; // Unclaimed reward.
    CHECK(ambient_jelly_limit(&fast) == 2);
    fast.day.leash = (LeashJob){.kind=LEASH_JELLY,.ticks=1};
    CHECK(ambient_jelly_limit(&fast) == 1);
    fast.day.trips[1].fields = 1;
    CHECK(ambient_jelly_limit(&fast) == 2);
    fast.day.leash.ticks = 0;
    CHECK(ambient_jelly_limit(&fast) == 3);
    fast.jelly_release = 2*SIM_HZ;
    CHECK(ambient_jelly_limit(&fast) == 2);
    fast.jelly_release = 0;
    fast.day.leash = (LeashJob){.kind=LEASH_GARY,.ticks=1};
    CHECK(ambient_jelly_limit(&fast) == 3);

    // Hiding swimmers for an activity leaves their lifetimes and RNG alone.
    fast.day.trips[1].fields = 0;
    jelly_step(&fast,110*SIM_HZ);
    for (int t = 0; t < 110*SIM_HZ; ++t) jelly_step(&game,1);
    CHECK(!memcmp(&game.jellies,&fast.jellies,sizeof game.jellies));
}

static void check_expansion(void)
{
    game = (Game){.mode=STORY,.walk_seed=739};
    day_init(&game.day);
    game.day.kitchen.coins = 200000;
    game.city = city_import(&game.day,42);
    CHECK(game.city && city_attach(game.city,&game.day));
    Cell origin;
    CHECK(city_parcel_count(game.city) == 4 && !city_parcel_count(NULL));
    CHECK(!city_parcel_origin(game.city,4,&origin) && !city_parcel_origin(NULL,0,&origin));
    fast = (Game){.mode=SANDBOX,.fast=true,.jellies.seed=739};
    // The last parcel is a boardwalk section, the others are sand.
    const Cell added[] = {{0,1},{-1,1},{-2,1},{1,0},{1,-1},{1,-2},{1,3},{1,4},{3,1},{4,1}};
    enum { purchases = sizeof added / sizeof *added };
    unsigned expanded = 0, sandbox = 0;
    for (int t = 0; t < 60*60*SIM_HZ; ++t) {
        if (t == 30*SIM_HZ) {
            for (int i = 0; i < purchases; ++i) {
                CityQuote quote;
                CHECK(city_quote(game.city,added[i],&quote) && city_purchase(game.city,quote));
                CHECK(city_parcel_origin(game.city,4+i,&origin));
                CHECK(origin.x == added[i].x*DAY_EDGE && origin.y == added[i].y*DAY_EDGE);
            }
        }
        jelly_step(&game,1);
        jelly_step(&fast,1);
        check_school(&game);
        check_school(&fast);
        for (int id = 0; id < TOWN_JELLIES; ++id) {
            const Jelly *j = &game.jellies.swimmers[id], *other = &fast.jellies.swimmers[id];
            // Different land and paths must not perturb the arrival stream.
            CHECK(j->age == other->age && j->lifetime == other->lifetime && j->palette == other->palette);
            if (j->age) continue;
            Cell p = city_parcel(j->home);
            for (int i = 0; i < purchases; ++i)
                if (p.x == added[i].x && p.y == added[i].y) expanded |= 1u<<i;
            p = city_parcel(other->home);
            sandbox |= 1u<<(p.x+MAP_SIDE*p.y);
        }
    }
    CHECK(expanded == (1u<<purchases)-1 && sandbox == (1u<<MAP_PARCELS)-1);
    city_free(game.city);
    game.city = NULL;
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
    int arrivals[TOWN_JELLIES] = {0};
    int visited = 0;
    bool varied = false;
    for (int t = 0; t < 260*SIM_HZ; ++t) {
        if (t == 30*SIM_HZ) game.day.sectors |= 1 << 1;
        fast.day.sectors = game.day.sectors;
        JellySchool before = game.jellies;
        jelly_step(&game,1);
        check_school(&game);
        for (int id = 0; id < TOWN_JELLIES; ++id) {
            const Jelly *j = &game.jellies.swimmers[id], *old = &before.swimmers[id];
            float alpha = jelly_opacity(j);
            CHECK(alpha >= 0 && alpha <= 1);
            CHECK(fabsf(alpha-jelly_opacity(old)) < .03f);
            if (!old->random || old->age+1 == old->lifetime) {
                CHECK(j->age == 0 && alpha == 0 && jelly_opacity(old) == 0);
                CHECK(!old->random || j->home.x != old->home.x || j->home.y != old->home.y);
                Cell p = city_parcel(j->home);
                visited |= 1<<(p.x+MAP_SIDE*p.y);
                ++arrivals[id];
                varied |= old->random && old->lifetime != j->lifetime;
            } else {
                CHECK(j->age == old->age+1 && j->lifetime == old->lifetime);
                CHECK(j->home.x == old->home.x && j->home.y == old->home.y);
                CHECK(j->palette == old->palette);
                CHECK(hypotf(j->position.x-old->position.x,j->position.y-old->position.y) < .1f);
                if (j->age == j->lifetime/2) CHECK(alpha == 1);
            }
        }
        if (t%5 != 4) continue;
        jelly_step(&fast,5);
        jelly_step(&fast,0);
        CHECK(!memcmp(&game.jellies,&fast.jellies,sizeof game.jellies));
        for (int id = 0; id < TOWN_JELLIES; ++id) {
            Jelly j = game.jellies.swimmers[id];
            rested |= j.speed == 0;
            surged |= j.speed > 1;
            crossed |= j.position.x < j.home.x-.5f || j.position.y < j.home.y-.5f;
        }
    }
    for (int id = 0; id < TOWN_JELLIES; ++id) CHECK(arrivals[id] >= 3);
    CHECK(visited == game.day.sectors);
    CHECK(varied && rested && surged && crossed);
    check_activities();
    CHECK(game.day.random == random && game.walk_seed == 739 && game.walkers[0].random == 123);
    check_expansion();
    game = (Game){.mode=SANDBOX};
    jelly_step(&game,1);
    check_school(&game);
    CHECK(ambient_jelly_limit(&game) == 3);
    return 0;
}
