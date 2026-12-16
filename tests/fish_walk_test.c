#include "game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;

static float distance(Vector2 a, Vector2 b)
{
    return hypotf(a.x-b.x,a.y-b.y);
}

static void setup(void)
{
    game = (Game){.mode=STORY,.drag_food=-1};
    day_init(&game.day);
    game.day.lots[PINEAPPLE_LOT] = (Cell){24,17};
    game.day.lots[PATRICK_LOT] = (Cell){10,17};
    game.day.lots[SQUIDWARD_LOT] = (Cell){20,11};
    game.day.lots[NET_LOT] = (Cell){12,11};
    game.day.fishing_seed = 47;
    for (int i = 0; i < LOT_COUNT; ++i) {
        Cell c = game.day.lots[i];
        if (c.x >= 0) CHECK(town_place(&game.town,footprints,(Object){lot_kinds[i],c.x,c.y},-1));
    }
    for (int x = 10; x <= 25; ++x) game.town.paths[19][x] = true;
    game.neighbors[KRABS] = (Cell){17,19};
    game.neighbors[SPONGEBOB] = (Cell){11,19};
    game.neighbors[PATRICK] = (Cell){25,19};
    game.neighbors[SQUIDWARD] = (Cell){17,10};
    game.focus_who = KRABS;
    game.focus_left = 1000;
    walk_reset(&game);
}

static void clear_position(Vector2 p)
{
    Cell c = {(int)roundf(p.x),(int)roundf(p.y)};
    CHECK(day_owned(&game.day,c));
    CHECK(town_at(&game.town,footprints,c) < 0);
}

static void tick(void)
{
    Vector2 before[RESIDENT_COUNT];
    for (int i = 0; i < RESIDENT_COUNT; ++i) before[i] = game.walkers[i].position;
    walk_step(&game,1);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!day_present(&game.day,i)) continue;
        Vector2 p = game.walkers[i].position;
        clear_position(p);
        CHECK(distance(p,before[i]) < .1f);
        for (int j = 0; j < i; ++j) {
            if (!day_present(&game.day,j)) continue;
            Vector2 q = game.walkers[j].position;
            Vector2 gap = project(p.x-q.x,p.y-q.y);
            CHECK(fabsf(gap.x) >= 63.99f || fabsf(gap.y) >= 95.99f);
        }
    }
}

static void pair(int who)
{
    setup();
    CHECK(day_fish_start(&game.day,who,true));
    int id = day_trip(&game.day,who);
    game.day.rent = 1;
    unsigned random = game.day.random;
    int seed = game.day.fishing_seed;
    Vector2 start = fishing_target(&game,id);
    int together = 0, on_sand = 0;
    for (int t = 0; t < FISH_TICKS; ++t) {
        Vector2 prev = fishing_target(&game,id);
        tick();
        Vector2 p = fishing_target(&game,id);
        clear_position(p);
        CHECK(distance(prev,p) < .1f);
        CHECK(distance(start,p) < 7);
        if (distance(p,game.walkers[SPONGEBOB].position) < 2.5f &&
            distance(p,game.walkers[PATRICK].position) < 2.5f) ++together;
        if (fabsf(p.y-19) > 1) ++on_sand;
        day_step(&game.day,1);
        CHECK(game.day.visits[SPONGEBOB] == -1);
    }
    CHECK(together > 10*SIM_HZ && on_sand > 10*SIM_HZ);
    CHECK(game.day.random == random && game.day.fishing_seed == seed);
    CHECK(game.day.trips[id].members && !game.day.trips[id].ticks);
    for (int t = 0; t < 60*SIM_HZ && game.day.visits[SPONGEBOB] < 0; ++t)
        walk_step(&game,1);
    CHECK(game.day.visits[SPONGEBOB] == VISIT_TICKS);
    CHECK(game.day.trips[id].members);
    CHECK(game.walkers[PATRICK].phase == STROLL);
}

static void fields(void)
{
    setup();
    game.day.lots[FIELDS_LOT] = (Cell){13,15};
    game.day.fishing_done = 1;
    game.panel = DESTINATION_PANEL;
    game.focus_left = 0;
    game.neighbors[KRABS] = (Cell){13,19};
    CHECK(day_fields_start(&game.day,PATRICK,true));
    walk_reset(&game);
    game.day.rent = 1;
    CHECK(day_step(&game.day,1));
    Walker *k = &game.walkers[KRABS];
    k->duration = SIM_HZ;
    k->route[0] = (Cell){11,19};
    k->route[1] = (Cell){12,19};
    k->remaining = 2;
    walk_step(&game,2*SIM_HZ);
    CHECK(k->cell.x == 11 && k->cell.y == 19);
    game.focus_left = 100;
    walk_step(&game,TRIP_LIMIT);
    CHECK(game.walkers[SPONGEBOB].position.x == 11 && game.walkers[PATRICK].position.x == 25);
    CHECK(!game.walkers[PATRICK].trail.ticks && game.day.visits[SPONGEBOB] == -1);
    CHECK(!resident_available(&game,PATRICK) && !resident_available(&game,SPONGEBOB));
    CHECK(day_step(&game.day,FIELDS_TICKS));
    walk_step(&game,1);
    CHECK(distance(game.walkers[SPONGEBOB].position,k->position) > 1);
    for (int i = 0; i < TRIP_LIMIT && game.day.visits[SPONGEBOB] < 0; ++i) walk_step(&game,1);
    CHECK(game.day.visits[SPONGEBOB] == VISIT_TICKS);
    CHECK(game.day.trips[1].members && !game.day.trips[1].ticks);
}

static void solos(void)
{
    setup();
    CHECK(day_fish_start(&game.day,SPONGEBOB,false));
    CHECK(day_fish_start(&game.day,PATRICK,false));
    game.fast = true;
    game.panel = FISH_PANEL;
    walk_step(&game,SIM_HZ);
    CHECK(game.walkers[SPONGEBOB].position.x == 11);
    game.panel = NO_PANEL;
    game.meals[PATRICK].left = MEAL_TICKS;
    for (int t = 0; t < FISH_TICKS/20; ++t) {
        if (t == 75) {
            CHECK(town_place(&game.town,footprints,(Object){GARDEN,18,16},-1));
            walk_layout_changed(&game,GARDEN);
        }
        if (t == 110) walk_reset(&game);
        tick();
        if (t < MEAL_TICKS) CHECK(game.walkers[PATRICK].position.x == 25);
        Vector2 a = fishing_target(&game,0), b = fishing_target(&game,1);
        clear_position(a);
        clear_position(b);
        CHECK(distance(a,b) > 5);
        day_step(&game.day,20);
    }
    CHECK(!game.day.trips[0].ticks && !game.day.trips[1].ticks);
    CHECK(game.walkers[PATRICK].position.x < 25);
    CHECK(game.walkers[SPONGEBOB].position.x > 11);
}

int main(void)
{
    pair(SPONGEBOB);
    pair(PATRICK);
    solos();
    fields();
    return 0;
}
