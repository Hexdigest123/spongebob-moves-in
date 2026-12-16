#include "editor.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;

static void street(void)
{
    game = (Game){.mode=STORY,.drag_food=-1};
    day_init(&game.day);
    game.day.lots[PINEAPPLE_LOT] = (Cell){24,17};
    CHECK(town_place(&game.town,footprints,(Object){PINEAPPLE,24,17},-1));
    for (int x = 10; x <= 25; ++x) game.town.paths[19][x] = true;
    game.neighbors[KRABS] = (Cell){15,19};
    game.neighbors[SPONGEBOB] = (Cell){17,19};
    walk_reset(&game);
}

static void route(int who, int x)
{
    Walker *w = &game.walkers[who];
    w->duration = SIM_HZ;
    w->rest = 0;
    int step = x > w->cell.x ? 1 : -1;
    for (; x != w->cell.x; x -= step) w->route[w->remaining++] = (Cell){x,19};
}

static void tick(void)
{
    Vector2 before[RESIDENT_COUNT];
    for (int i = 0; i < RESIDENT_COUNT; ++i) before[i] = game.walkers[i].position;
    walk_step(&game,1);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!day_present(&game.day,i)) continue;
        Vector2 p = game.walkers[i].position;
        CHECK(hypotf(p.x-before[i].x,p.y-before[i].y) < .1f);
        CHECK(day_owned(&game.day,game.walkers[i].cell));
        CHECK(town_at(&game.town,footprints,game.walkers[i].cell) < 0);
        for (int j = 0; j < i; ++j) {
            if (!day_present(&game.day,j)) continue;
            Vector2 q = game.walkers[j].position;
            Vector2 gap = project(p.x-q.x,p.y-q.y);
            CHECK(fabsf(gap.x) >= 63.99f || fabsf(gap.y) >= 95.99f);
        }
    }
}

static void follow(void)
{
    street();
    route(KRABS,19);
    route(SPONGEBOB,23);
    Walker *w = &game.walkers[KRABS];
    for (int i = 0; i < 6*SIM_HZ && w->cell.x != 19; ++i) {
        tick();
        CHECK(w->position.y == 19 && w->position.x >= 15);
    }
    CHECK(w->cell.x == 19);
}

static void pass(bool frozen)
{
    street();
    route(KRABS,20);
    route(SPONGEBOB,frozen ? 23 : 12);
    if (frozen) {
        game.walkers[SPONGEBOB].elapsed = SIM_HZ/2;
        game.walkers[SPONGEBOB].position.x = 17.5f;
        game.focus_who = SPONGEBOB;
        game.focus_left = 1000;
    }
    bool arrived[2] = {false,frozen};
    for (int i = 0; i < 24*SIM_HZ; ++i) {
        tick();
        if (frozen) CHECK(game.walkers[SPONGEBOB].position.x == 17.5f);
        for (int j = 0; j < 2; ++j) {
            Walker *w = &game.walkers[j];
            if (arrived[j]) continue;
            int goal = j == KRABS ? 20 : 12;
            arrived[j] = w->cell.x == goal && w->cell.y == 19;
            CHECK(arrived[j] || (w->remaining && w->route[0].x == goal && w->route[0].y == 19));
            if (arrived[j]) w->rest = 1000;
        }
        if (arrived[0] && arrived[1]) return;
    }
    CHECK(false);
}

static void distant_pass(void)
{
    street();
    game.day.sectors |= 1<<11;
    for (int x = 26; x <= 35; ++x) game.town.paths[19][x] = true;
    // Both walkers are already beyond their original neighborhoods.
    Walker *w = &game.walkers[KRABS], *stopped = &game.walkers[SPONGEBOB];
    w->cell = (Cell){26,19};
    w->position = (Vector2){26,19};
    stopped->cell = (Cell){29,19};
    stopped->position = (Vector2){29,19};
    game.focus_who = SPONGEBOB;
    game.focus_left = 1000;
    route(KRABS,34);
    bool passed = false;
    for (int t = 0; t < 18*SIM_HZ && w->remaining; ++t) {
        tick();
        CHECK(w->route[0].x == 34 && w->route[0].y == 19);
        if (w->cell.y != 19) passed = true;
    }
    CHECK(passed && w->cell.x == 34 && w->cell.y == 19);
}

static void new_clearing(void)
{
    street();
    game.day.sectors |= 1<<11;
    game.focus_who = SPONGEBOB;
    game.focus_left = 1000;
    Walker *w = &game.walkers[KRABS];
    route(KRABS,10);
    tick();
    game.town.paths[19][13] = false;
    game.day.clearing[0] = (ClearingJob){{13,19},1,CLAM,100};
    for (int i = 0; i < 5*SIM_HZ; ++i) {
        tick();
        CHECK(w->cell.x != 13 || w->cell.y != 19);
    }
}

static void leave_shoulder(void)
{
    street();
    // A commuter just passed behind a stroller and paused mid-stride.
    Walker *w = &game.walkers[SPONGEBOB];
    w->cell = (Cell){17,20};
    w->position = (Vector2){17.5f,20};
    w->phase = RETURN_HOME;
    w->route[0] = (Cell){18,20};
    w->remaining = w->passing = 1;
    w->duration = 18;
    w->elapsed = 9;
    game.focus_who = SPONGEBOB;
    game.focus_left = 1000;
    route(KRABS,12);
    walk_step(&game,SIM_HZ);
    CHECK(game.walkers[KRABS].position.x == 14);
    CHECK(w->position.x == 17.5f);
}

static void neighborhood(void)
{
    game = (Game){.mode=STORY,.drag_food=-1};
    day_init(&game.day);
    game.day.lots[PINEAPPLE_LOT] = (Cell){13,23};
    game.day.lots[DAVE_LOT] = (Cell){20,21};
    game.day.lots[BAKERY_LOT] = (Cell){20,9};
    game.day.lots[PATRICK_LOT] = (Cell){16,17};
    game.day.lots[SQUIDWARD_LOT] = (Cell){24,17};
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    int still[RESIDENT_COUNT] = {0};
    for (int t = 0; t < 120*SIM_HZ; ++t) {
        tick();
        for (int i = 0; i <= SQUIDWARD; ++i) {
            CHECK(day_present(&game.day,i));
            if (game.walkers[i].elapsed) still[i] = 0;
            else ++still[i];
            CHECK(still[i] < 4*SIM_HZ);
        }
    }
}

int main(void)
{
    neighborhood();
    follow();
    leave_shoulder();
    pass(true);
    pass(false);
    distant_pass();
    new_clearing();
    return 0;
}
