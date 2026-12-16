#include "game.h"
#include "editor.h"
#include "core/streets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game g;
static const Object moai = {MOAI,10,1};

static Walker *setup(int facing)
{
    game_init(&g);
    g.mode = STORY;
    FirstDay *d = &g.day;
    day_init(d);
    CHECK(day_town(d,&g.town));
    CHECK(day_build(d,&g.town,(Object){PINEAPPLE,11,22}));
    d->kitchen.coins = 5000;
    d->harvests = 63;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,&g.town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&g.town,(Object){BAKERY,20,9}));
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&g.town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build_facing(d,&g.town,moai,facing));
    CHECK(day_valid(d));
    story_neighbors(&g);
    for (int i = 0; i < RESIDENT_COUNT; ++i) g.walkers[i].rest = 30*SIM_HZ;
    g.walkers[PATRICK].cell = (Cell){16,7};
    g.walkers[PATRICK].position = (Vector2){16,7};
    g.dirty = false;
    g.encounters.disturbances = 1;
    Walker *w = &g.walkers[SQUIDWARD];
    *w = (Walker){.cell={14,4},.route={{13,5},{13,4}},.remaining=2,.duration=24,
                  .elapsed=6,.position={13.75f,4},.random=17};
    return w;
}

static void round_trip(int facing)
{
    Walker *w = setup(facing);
    CHECK(town_place(&g.town,footprints,(Object){BENCH,12,4},-1));
    FirstDay before;
    memcpy(&before,&g.day,sizeof before);
    Walker frozen;
    memcpy(&frozen,w,sizeof frozen);
    CHECK(walk_can_retreat(&g) && !memcmp(w,&frozen,sizeof frozen));
    g.focus_who = SQUIDWARD;
    g.focus_left = -.01f; // A frame can run just past the end of focus.
    CHECK(walk_retreat(&g));
    walk_step(&g,18);
    CHECK(w->position.x == 13 && w->position.y == 4 && !w->elapsed);
    int inside = 0;
    Vector2 door = building_door(moai,facing);
    for (int n = 0; g.encounters.retreat; ++n) {
        CHECK(n < 10*SIM_HZ);
        Vector2 p = w->position;
        walk_step(&g,1);
        CHECK(!w->teleport && hypotf(p.x-w->position.x,p.y-w->position.y) < .1f);
        CHECK(town_at(&g.town,footprints,w->cell) < 0);
        if (w->phase == ENTER_HOUSE || w->phase == EXIT_HOUSE) {
            CHECK(street_at_entrance(w->cell,moai,facing));
            CHECK((facing & 1) ? w->cell.y == (facing == 1 ? 3 : 0)
                               : w->cell.x == (facing == 0 ? 12 : 9));
        }
        if (w->position.x == door.x && w->position.y == door.y) {
            ++inside;
            CHECK(g.encounters.sign == 24*SIM_HZ && !g.encounters.disturbances);
        } else if (!inside) CHECK(!g.encounters.sign);
        CHECK(!g.dirty && !memcmp(&before,&g.day,sizeof before));
    }
    CHECK(inside >= 2*SIM_HZ && w->phase == STROLL);
    walk_step(&g,SIM_HZ);
    CHECK(w->elapsed || w->remaining);
}

int main(void)
{
    for (int facing = 0; facing < 4; ++facing) round_trip(facing);
    Walker *w = setup(0);
    g.day.trips[1] = (FishingTrip){.members=1<<PATRICK,.ticks=FISH_TICKS};
    Walker *pat = &g.walkers[PATRICK];
    pat->phase = FISHING;
    pat->rest = 0;
    pat->route[0] = (Cell){15,7};
    pat->remaining = 1;
    pat->duration = 15;
    walk_step(&g,3);
    g.encounters = (Encounters){.snag=true,.kind=NET_COMPLAINT,.left=2*SIM_HZ};
    CHECK(net_mishap(&g));
    Walker frozen;
    memcpy(&frozen,pat,sizeof frozen);
    walk_step(&g,SIM_HZ);
    CHECK(pat->trail.ticks == frozen.trail.ticks+SIM_HZ);
    frozen.trail = pat->trail;
    CHECK(!memcmp(&frozen,pat,sizeof frozen));
    g.encounters = (Encounters){0};
    walk_step(&g,1);
    CHECK(pat->elapsed == 4 && g.day.trips[1].ticks == FISH_TICKS);

    w = setup(0);
    CHECK(walk_can_retreat(&g));
    for (int y = 1; y <= 2; ++y)
        CHECK(town_place(&g.town,footprints,(Object){BENCH,12,y},-1));
    CHECK(!walk_can_retreat(&g) && !walk_retreat(&g) && w->remaining == 2);
    w = setup(0);
    w->elapsed = w->remaining = 0;
    w->cell = (Cell){17,19};
    w->position = (Vector2){17,19};
    CHECK(!walk_can_retreat(&g));

    w = setup(0);
    CHECK(walk_retreat(&g));
    walk_step(&g,18);
    Cell next = w->route[w->remaining-1];
    CHECK(town_place(&g.town,footprints,(Object){BENCH,next.x,next.y},-1));
    walk_step(&g,1);
    CHECK(!g.encounters.retreat && !g.encounters.sign && !w->remaining);

    // Let a passerby get to the next tile after the original plan. A
    // moving obstruction should cost time, not the entire sign sequence.
    w = setup(0);
    CHECK(walk_retreat(&g));
    walk_step(&g,18);
    next = w->route[w->remaining-1];
    pat->cell = next;
    pat->position = (Vector2){next.x,next.y};
    walk_step(&g,1);
    CHECK(g.encounters.retreat < 0 && !g.encounters.sign);
    pat->cell = (Cell){16,7};
    pat->position = (Vector2){16,7};
    walk_step(&g,5*SIM_HZ);
    CHECK(!g.encounters.retreat && !g.encounters.retreat_wait && g.encounters.sign);
    CHECK(!g.day.visits[SQUIDWARD] && !g.dirty);

    w = setup(0);
    // A held walker on each front stair must not lock Squidward indefinitely.
    CHECK(walk_retreat(&g));
    for (int i = 0; i < 2; ++i) {
        Walker *other = &g.walkers[i ? DAVE : PATRICK];
        other->cell = (Cell){12,1+i};
        other->position = (Vector2){12,1+i};
    }
    walk_step(&g,8*SIM_HZ);
    CHECK(!g.encounters.retreat && !g.encounters.retreat_wait && !g.encounters.sign);
    CHECK(w->phase == STROLL && !g.dirty);

    w = setup(0);
    CHECK(walk_retreat(&g));
    walk_layout_changed(&g,BENCH);
    CHECK(!g.encounters.retreat && w->elapsed == 6 && w->remaining == 1);
    CHECK(walk_retreat(&g));
    g.focus_who = SQUIDWARD;
    g.focus_left = SIM_HZ;
    walk_step(&g,1);
    CHECK(!g.encounters.retreat && w->position.x == 13.75f);
    g.focus_left = 0;
    CHECK(walk_retreat(&g));
    g.day.work[SQUIDWARD].phase = WORK_GOING;
    walk_step(&g,1);
    CHECK(!g.encounters.retreat && w->elapsed == 7 && !g.dirty);

    w = setup(0);
    CHECK(walk_retreat(&g));
    for (int i = 0; i < 6*SIM_HZ && w->phase == STROLL; ++i) walk_step(&g,1);
    CHECK(w->phase == ENTER_HOUSE);
    g.day.visits[SQUIDWARD] = -1;
    walk_step(&g,1);
    CHECK(!g.encounters.retreat && !g.encounters.sign && g.day.visits[SQUIDWARD] == -1);
    CHECK(w->phase == STROLL && !g.dirty);
    return 0;
}
