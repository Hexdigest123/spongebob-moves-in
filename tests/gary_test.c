#include "game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;

static void setup(void)
{
    game = (Game){.mode=STORY,.drag_food=-1};
    day_init(&game.day);
    game.neighbors[KRABS] = (Cell){12,19};
    game.neighbors[SPONGEBOB] = (Cell){17,19};
    walk_reset(&game);
    CHECK(!game.gary.visible);
    game.day.lots[PINEAPPLE_LOT] = (Cell){16,15};
    CHECK(town_place(&game.town,footprints,(Object){PINEAPPLE,16,15},-1));
    walk_reset(&game);
    CHECK(game.gary.visible);
}

static float distance(Vector2 a, Vector2 b)
{
    return hypotf(a.x-b.x,a.y-b.y);
}

static void tick(void)
{
    Vector2 before = game.gary.position;
    bool visible = game.gary.visible;
    walk_step(&game,1);
    if (!game.gary.visible) return;
    Vector2 p = game.gary.position;
    if (visible) CHECK(distance(before,p) < .04f);
    Cell c = {(int)roundf(p.x),(int)roundf(p.y)};
    CHECK(day_owned(&game.day,c));
    CHECK(town_at(&game.town,footprints,c) < 0);
}

static void roam(void)
{
    setup();
    for (int i = 0; i < 120*SIM_HZ; ++i) {
        gary_step(&game);
        CHECK(!game.gary.searching);
        if (i < 30*SIM_HZ-1) CHECK(!gary_search_start(&game));
    }
    CHECK(!game.gary.search_delay);
}

static void search(bool click)
{
    setup();
    int coins = game.day.kitchen.coins, xp = game.day.kitchen.xp;
    for (int i = 0; i < 60*SIM_HZ; ++i) {
        gary_step(&game);
        if (!game.gary.moving) continue;
        Vector2 before = game.gary.position;
        if (!gary_search_start(&game)) continue;
        CHECK(!distance(before,game.gary.position));
        break;
    }
    CHECK(game.gary.searching && game.gary.visible && !game.gary.moving);
    CHECK(game.gary.search_delay == 120*SIM_HZ && game.gary.rest == 15*SIM_HZ);
    Vector2 spot = game.gary.position;
    CHECK(distance(spot,(Vector2){18,16}) >= .5f && distance(spot,(Vector2){18,16}) <= GARY_RANGE);
    if (click) {
        gary_greet(&game);
        CHECK(!game.gary.searching && game.gary.reaction == SIM_HZ && game.cue == CUE_MEOW);
    } else {
        for (int i = 1; i < 15*SIM_HZ; ++i) {
            tick();
            CHECK(game.gary.searching && !distance(spot,game.gary.position));
        }
        tick();
        CHECK(!game.gary.searching);
    }
    for (int i = 0; i < 30*SIM_HZ && game.gary.visible; ++i) tick();
    CHECK(!game.gary.visible && !game.gary.searching);
    CHECK(!distance(game.gary.position,(Vector2){18,16}));
    CHECK(coins == game.day.kitchen.coins && xp == game.day.kitchen.xp);
}

static void relocate(void)
{
    setup();
    walk_step(&game,SIM_HZ);
    game.day.lots[PINEAPPLE_LOT] = (Cell){22,20};
    game.day.lot_flips = game.day.lot_backs = 1u << PINEAPPLE_LOT;
    CHECK(town_place_facing(&game.town,footprints,(Object){PINEAPPLE,22,20},0,3));
    walk_layout_changed(&game,PINEAPPLE);
    for (int i = 0; i < 40*SIM_HZ && game.gary.visible; ++i) tick();
    CHECK(!game.gary.visible && !distance(game.gary.position,(Vector2){22,19}));
    CHECK(town_place(&game.town,footprints,(Object){GARDEN,22,19},-1));
    CHECK(town_place(&game.town,footprints,(Object){GARDEN,23,19},-1));
    walk_layout_changed(&game,GARDEN);
    walk_step(&game,8*SIM_HZ);
    CHECK(!game.gary.visible);
    CHECK(town_remove(&game.town,2));
    walk_layout_changed(&game,GARDEN);
    CHECK(game.gary.visible && !distance(game.gary.position,(Vector2){23,19}));
}

static void leash(int kind)
{
    setup();
    for (int x = 10; x <= 25; ++x) game.town.paths[19][x] = true;
    game.day.leash = (LeashJob){.kind=kind,.ticks=LEASH_TICKS};
    game.day.visits[SPONGEBOB] = -1;
    game.neighbors[KRABS] = (Cell){20,19};
    walk_reset(&game); // As on reload, no transient routes or Gary state.
    game.gary.search_delay = 0;
    Walker *w = &game.walkers[SPONGEBOB];
    w->duration = 20;
    for (int x = 25; x > 17; --x) w->route[w->remaining++] = (Cell){x,19};
    game.focus_who = KRABS;
    game.focus_left = 10000;
    bool passed = false, arrived = false;
    for (int i = 0; i < 60*SIM_HZ; ++i) {
        if (i == SIM_HZ) game.meals[SPONGEBOB].left = SIM_HZ;
        tick();
        CHECK(w->phase == STROLL && game.day.visits[SPONGEBOB] == -1);
        CHECK(game.day.work[SPONGEBOB].phase == WORK_IDLE && !game.day.work[SPONGEBOB].ticks);
        CHECK(!gary_search_start(&game) && !game.gary.searching);
        if (kind == LEASH_GARY) {
            CHECK(game.gary.visible && distance(w->position,game.gary.position) < 1.15f);
        }
        passed |= w->passing > 0;
        arrived |= w->cell.x == 25 && w->cell.y == 19;
    }
    CHECK(passed && arrived);
    game.day.leash.ticks = 0;
    for (int i = 0; i < 3*SIM_HZ && w->phase == STROLL; ++i) tick();
    CHECK(!game.gary.leashed && w->phase != STROLL);
}

static void mid_stride(void)
{
    setup();
    Walker *w = &game.walkers[SPONGEBOB];
    w->duration = 20;
    w->remaining = 2;
    w->route[1] = (Cell){18,19};
    w->route[0] = (Cell){18,20};
    w->rest = 0;
    walk_step(&game,6);
    CHECK(w->elapsed == 6);
    game.day.leash = (LeashJob){.kind=LEASH_GARY,.ticks=LEASH_TICKS};
    walk_step(&game,1);
    CHECK(w->position.x < 17.34f);
    CHECK(town_place(&game.town,footprints,(Object){GARDEN,18,19},-1));
    walk_layout_changed(&game,GARDEN);
    for (int i = 0; i < 10*SIM_HZ; ++i) {
        tick();
        CHECK(distance(w->position,game.gary.position) < 1.15f);
    }
}

static void meet_up(void)
{
    setup();
    game.camera = (TownCamera){project(17,19),ZOOM_HOME};
    game.walkers[SPONGEBOB].cell = (Cell){13,23};
    game.walkers[SPONGEBOB].position = (Vector2){13,23};
    Rectangle before = gary_box(&game);
    game.day.leash = (LeashJob){.kind=LEASH_GARY,.ticks=LEASH_TICKS};
    gary_join_walk(&game);
    Rectangle start = gary_box(&game);
    CHECK(fabsf(start.x-before.x) < .01f && fabsf(start.y-before.y) < .01f);
    walk_step(&game,GARY_TRANSFER/2);
    CHECK(game.gary.transfer && gary_box(&game).y < start.y);
    CHECK(distance(game.walkers[SPONGEBOB].position,(Vector2){13,23}) == 0);
    walk_step(&game,GARY_TRANSFER-GARY_TRANSFER/2);
    CHECK(!game.gary.transfer && game.gary.leashed);
    CHECK(distance(game.gary.position,game.walkers[SPONGEBOB].position) <= 1);
}

int main(void)
{
    roam();
    search(true);
    search(false);
    relocate();
    leash(LEASH_GARY);
    leash(LEASH_JELLY);
    mid_stride();
    meet_up();
    return 0;
}
