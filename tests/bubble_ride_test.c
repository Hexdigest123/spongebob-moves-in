#include "game.h"
#include "editor.h"
#include "ui/widgets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game g;

static void setup(void)
{
    game_init(&g);
    g.mode = STORY;
    day_init(&g.day);
    CHECK(day_town(&g.day,&g.town));
    CHECK(day_build(&g.day,&g.town,(Object){PINEAPPLE,11,22}));
    g.day.kitchen.coins = 5000;
    g.day.harvests = 63;
    g.day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&g.day,&g.town,(Object){DAVE_HOME,20,21}));
    CHECK(day_hungry(&g.day,DAVE));
    g.camera = (TownCamera){project(19,24),ZOOM_HOME};
    g.walkers[KRABS] = (Walker){.cell={10,18},.position={10,18},.rest=5*SIM_HZ};
    g.walkers[SPONGEBOB] = (Walker){.cell={18,25},.position={18,25},.left=true};
    g.walkers[DAVE] = (Walker){.cell={20,23},.position={20.5f,23},.duration=20,
                              .elapsed=10,.remaining=2,.route={{22,23},{21,23}}};
    g.encounters.random = 147;
    for (int i = STREET_NAP; i < ENCOUNTER_COUNT; ++i)
        if (i != GIANT_BUBBLE) g.encounters.delay[i] = 90*SIM_HZ;
}

static void start(bool paired)
{
    encounter_step(&g,1);
    CHECK(g.encounters.kind == GIANT_BUBBLE && g.encounters.left == BUBBLE_TICKS);
    CHECK(g.encounters.cue == CUE_INFLATE && encounter_holds(&g,SPONGEBOB));
    CHECK(g.encounters.rider == (paired ? DAVE+1 : 0));
    CHECK(encounter_holds(&g,DAVE) == paired && !bubble_rider(&g,SPONGEBOB));
    CHECK(bubble_left(&g) == !paired);
}

static void flight(void)
{
    setup();
    g.fast = true;
    Rectangle ground = resident_box(&g,DAVE);
    int xp = g.day.kitchen.xp;
    start(true);
    Walker *w = &g.walkers[DAVE];
    for (int tick = 1; tick < BUBBLE_TICKS; ++tick) {
        encounter_step(&g,1);
        animate_steps(&g,1);
        CHECK(bubble_rider(&g,DAVE) && meal_target(&g,DAVE) && day_hungry(&g.day,DAVE));
        CHECK(w->position.x == 20.5f && w->position.y == 23 && w->elapsed == 10 &&
              w->remaining == 2 && w->cell.x == 20 && w->route[1].x == 21);
        CHECK(g.encounters.cue == (tick < BUBBLE_BURST*SIM_HZ ? CUE_INFLATE : CUE_POP));
        Rectangle b = resident_box(&g,DAVE);
        Rectangle wish = wish_box(&g,DAVE);
        CHECK(fabsf(b.x+b.width*.5f-wish.x-wish.width*.5f) < .001f);
        CHECK(fabsf(wish.y+65-b.y) < .001f);
        CHECK(b.y <= ground.y && b.width == ground.width && b.height == ground.height);
        if (tick <= SIM_HZ || tick == BUBBLE_TICKS-1)
            CHECK(b.x == ground.x && b.y == ground.y);
        if (tick == 3*SIM_HZ) CHECK(b.y < ground.y-65 && b.x > ground.x+5);
        if (tick == 101) CHECK(b.y < ground.y-60);
        if (tick == 116) CHECK(b.y < ground.y-4 && b.y > ground.y-9);
    }
    encounter_step(&g,1);
    CHECK(!g.encounters.rider && !encounter_holds(&g,DAVE) && !encounter_holds(&g,SPONGEBOB));
    CHECK(g.day.moments & (1<<SPONGEBOB));
    editor_action(&g,(Action){ACT_MOMENT_CLAIM,SPONGEBOB});
    editor_action(&g,(Action){ACT_MOMENT_CLAIM,SPONGEBOB});
    CHECK(!g.day.moments && g.day.kitchen.xp == xp+1 && g.pickups.count == 1);
    animate_steps(&g,1);
    CHECK(w->elapsed == 11 && fabsf(w->position.x-20.55f) < .001f);
}

static void solo(void)
{
    setup();
    g.walkers[KRABS] = (Walker){.cell={21,23},.position={21,23}};
    g.day.work[KRABS].phase = WORK_READY;
    start(false);
    setup();
    g.day.leash.kind = LEASH_GARY;
    start(false);
    setup();
    g.walkers[DAVE].approach = 1;
    start(false);
    setup();
    g.walkers[DAVE].remaining = 0;
    start(false);
    setup();
    g.walkers[DAVE].position.x += .25f;
    start(false);
    setup();
    g.walkers[DAVE] = (Walker){.cell={25,25},.position={25,25}};
    start(false);
    setup();
    g.camera.center.y += 140; // The HUD shortens the lift without changing the rider.
    start(true);
    CHECK(g.encounters.lift_scale > 0 && g.encounters.lift_scale < 1);
    setup();
    g.day.visits[DAVE] = -1;
    start(false);
    setup();
    g.day.work[DAVE].phase = WORK_READY;
    start(false);
    setup();
    g.day.school.members = 1<<DAVE;
    start(false);
    setup();
    g.focus_who = DAVE;
    g.focus_left = 1;
    start(false);
    setup();
    CHECK(town_place(&g.town,footprints,(Object){GARDEN,20,23},-1));
    start(false);
}

static void interruptions(void)
{
    setup();
    g.walkers[SPONGEBOB] = (Walker){.cell={20,23},.position={20,23}};
    g.walkers[DAVE] = (Walker){.cell={18,25},.position={18,25}};
    Rectangle ground = resident_box(&g,DAVE);
    encounter_step(&g,1);
    CHECK(bubble_rider(&g,DAVE) && bubble_left(&g));
    encounter_step(&g,2*SIM_HZ);
    CHECK(resident_box(&g,DAVE).x < ground.x);
    editor_action(&g,(Action){ACT_RESIDENT,DAVE});
    CHECK(bubble_rider(&g,DAVE) && !g.day.moments && bubble_left(&g));
    CHECK(resident_box(&g,DAVE).x < ground.x && resident_box(&g,DAVE).y < ground.y);

    setup();
    start(true);
    encounter_step(&g,2*SIM_HZ);
    g.camera.center.x += VIEW_W;
    CHECK(bubble_rider(&g,DAVE));
    CHECK(town_place(&g.town,footprints,(Object){GARDEN,21,23},-1));
    CHECK(!bubble_rider(&g,DAVE));
    encounter_step(&g,1);
    CHECK(!g.encounters.rider && encounter_holds(&g,SPONGEBOB));

    setup();
    start(true);
    g.day.dave_rent = 1;
    day_step(&g.day,1);
    CHECK(g.day.visits[DAVE] == -1 && encounter_holds(&g,DAVE));
    animate_steps(&g,SIM_HZ);
    CHECK(g.walkers[DAVE].elapsed == 10 && g.day.visits[DAVE] == -1);
    encounter_step(&g,BUBBLE_TICKS);
    CHECK(!g.encounters.rider && g.day.moments && !encounter_holds(&g,DAVE));
    animate_steps(&g,1);
    CHECK(g.walkers[DAVE].elapsed == 11);

    setup();
    start(true);
    g.day.work[DAVE].phase = WORK_GOING;
    CHECK(!bubble_rider(&g,DAVE));
    encounter_step(&g,1);
    CHECK(!g.encounters.rider);

    setup();
    start(true);
    encounter_step(&g,3*SIM_HZ);
    Rectangle before = resident_box(&g,DAVE);
    g.drag_food = BURGER;
    CHECK(bubble_rider(&g,DAVE));
    story_drop(&g,DAVE);
    CHECK(g.meals[DAVE].left == MEAL_TICKS && bubble_rider(&g,DAVE));
    CHECK(resident_box(&g,DAVE).y == before.y);
    for (int i = 0; i < SIM_HZ; ++i) {
        animate_steps(&g,1);
        encounter_step(&g,1);
    }
    CHECK(!g.encounters.rider && g.day.wishes[DAVE].served == 1);
    CHECK(g.meals[DAVE].left == MEAL_TICKS-SIM_HZ);
    CHECK(day_moment_claim(&g.day,SPONGEBOB,NULL) && !g.day.moments);
}

int main(void)
{
    flight();
    solo();
    interruptions();
    return 0;
}
