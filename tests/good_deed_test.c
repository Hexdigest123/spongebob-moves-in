#include "game.h"
#include "editor.h"
#include "core/level.h"
#include "ui/widgets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game g;

// Two fractional strides on the open east end of the starter road. Leave
// Mr. Krabs walking on the west end so we can detect a town-wide pause.
static void setup(void)
{
    game_init(&g);
    g.mode = STORY;
    day_init(&g.day);
    g.day.kitchen.xp = passport_xp(JAIL_LEVEL);
    g.day.harvests = 63;
    g.day.lots[PINEAPPLE_LOT] = (Cell){11,22};
    g.day.lots[DAVE_LOT] = (Cell){20,21};
    g.day.wishes[DAVE].served = 1;
    g.day.lots[BAKERY_LOT] = (Cell){20,9};
    g.day.lots[JAIL_LOT] = (Cell){9,9};
    g.day.kitchen.stock[BURGER] = 3;
    CHECK(day_valid(&g.day) && day_town(&g.day,&g.town));
    g.camera = (TownCamera){project(23,19),ZOOM_HOME};
    g.walkers[MAN_RAY] = (Walker){.cell={24,19},.position={24.5f,19},.route={{25,19}},
                                  .remaining=1,.elapsed=10,.duration=20,.random=39};
    g.walkers[DAVE] = (Walker){.cell={21,19},.position={21.5f,19},.route={{22,19}},
                               .remaining=1,.elapsed=10,.duration=20,.random=45};
    g.walkers[KRABS] = (Walker){.cell={15,19},.position={15,19},.route={{14,19}},
                                .remaining=1,.duration=25,.random=9};
    g.walkers[SPONGEBOB] = (Walker){.cell={10,24},.position={10,24},.rest=6*SIM_HZ,.random=7};
    g.encounters.random = 31;
    for (int k = STREET_NAP; k < ENCOUNTER_COUNT; ++k)
        if (k != GOOD_DEED) g.encounters.delay[k] = 5*60*SIM_HZ;
}

static void start(void)
{
    encounter_step(&g,1);
    Encounters *e = &g.encounters;
    CHECK(e->kind == GOOD_DEED && e->previous == GOOD_DEED && e->left == 4*SIM_HZ);
    CHECK(e->lead == MAN_RAY && e->audience == (1u<<DAVE));
    CHECK(e->delay[GOOD_DEED] >= 120*SIM_HZ && e->delay[GOOD_DEED] <= 210*SIM_HZ);
    CHECK(encounter_holds(&g,MAN_RAY) && encounter_holds(&g,DAVE));
    CHECK(!encounter_holds(&g,KRABS) && !encounter_holds(&g,SPONGEBOB));
    CHECK(encounter_left(&g,MAN_RAY) != encounter_left(&g,DAVE));
}

static void released(void)
{
    CHECK(!encounter_holds(&g,MAN_RAY) && !encounter_holds(&g,DAVE));
    CHECK(!g.encounters.left && !g.encounters.audience && g.encounters.kind == ENCOUNTER_NONE);
    CHECK(!g.coin.left && !g.day.moments);
}

static void complete(bool fast)
{
    setup();
    g.fast = fast;
    if (fast) {
        Walker swap = g.walkers[DAVE];
        g.walkers[DAVE] = g.walkers[MAN_RAY];
        g.walkers[MAN_RAY] = swap;
        g.camera.zoom = ZOOM_MAX;
        g.camera.center.y -= 40; // Keep the taller walker's cloud below the HUD.
    }
    FirstDay before;
    Walker ray, dave;
    memcpy(&before,&g.day,sizeof before);
    memcpy(&ray,&g.walkers[MAN_RAY],sizeof ray);
    memcpy(&dave,&g.walkers[DAVE],sizeof dave);
    g.cue = CUE_TAP;
    start();
    CHECK(encounter_left(&g,MAN_RAY) == !fast);
    encounter_step(&g,0);
    for (int f = 0; f < GOOD_DEED_TICKS; ++f) {
        CHECK(g.encounters.left == GOOD_DEED_TICKS-f);
        CHECK(g.encounters.cue == (f < DEED_CATCH ? CUE_NONE : CUE_REPLY) && g.cue == CUE_TAP);
        for (int i = 0; i < 2; ++i) {
            int who = i ? DAVE : MAN_RAY;
            CHECK(day_hungry(&g.day,who) && meal_target(&g,who) && resident_foreground(&g,who));
            Rectangle cloud = meal_cloud_box(&g,who), body = resident_box(&g,who);
            CHECK(cloud.y+cloud.height < body.y);
        }
        animate_steps(&g,1);
        if (!f) CHECK(g.walkers[KRABS].elapsed == 1);
        CHECK(!memcmp(&g.walkers[MAN_RAY],&ray,sizeof ray));
        CHECK(!memcmp(&g.walkers[DAVE],&dave,sizeof dave));
        encounter_step(&g,1);
        CHECK(!g.coin.left && !g.pickups.count && !g.dirty && !memcmp(&before,&g.day,sizeof before));
    }
    released();
    CHECK(g.encounters.cue == CUE_NONE);
    g.encounters.quiet = 0;
    g.encounters.previous = ENCOUNTER_NONE;
    encounter_step(&g,1);
    CHECK(!g.encounters.left && g.encounters.quiet >= 2*SIM_HZ); // Still cooling down.
    animate_steps(&g,1);
    CHECK(g.walkers[MAN_RAY].elapsed == 11 && g.walkers[DAVE].elapsed == 11);
}

static void interruptions(int who, int partner)
{
    setup();
    start();
    encounter_step(&g,DEED_SCOOP);
    editor_action(&g,(Action){ACT_RESIDENT,who});
    released();
    CHECK(g.focus_who == who && !g.dirty && !g.pickups.count);
    animate_steps(&g,1);
    CHECK(g.walkers[partner].elapsed == 11);

    setup();
    start();
    encounter_step(&g,DEED_TOSS);
    FirstDay expected;
    memcpy(&expected,&g.day,sizeof expected);
    CHECK(day_deliver(&expected,who,expected.wishes[who].served,NULL));
    g.drag_food = g.day.wishes[who].food;
    story_drop(&g,who);
    released();
    CHECK(g.meals[who].left == MEAL_TICKS && !memcmp(&expected,&g.day,sizeof expected));
    animate_steps(&g,1);
    CHECK(g.walkers[partner].elapsed == 11 && g.meals[who].left == MEAL_TICKS-1);

    setup();
    start();
    CHECK(day_work_start(&g.day,who));
    IndoorJob job = g.day.work[who];
    CHECK(!encounter_holds(&g,partner));
    encounter_step(&g,1);
    released();
    CHECK(day_working(&g.day,who) && !memcmp(&job,&g.day.work[who],sizeof job));
    animate_steps(&g,1);
    CHECK(g.walkers[partner].elapsed == 11 && g.walkers[who].elapsed == 11);
}

static void skip(void)
{
    encounter_step(&g,1);
    released();
    CHECK(!g.dirty && !g.encounters.delay[GOOD_DEED]);
    setup();
}

static void eligibility(void)
{
    setup();
    g.day.construction[JAIL_LOT] = 1; skip();
    g.camera.center.x += VIEW_W;
    start();
    encounter_step(&g,DEED_CATCH);
    CHECK(g.encounters.cue == CUE_REPLY && g.encounters.cue_offscreen);
    setup();
    g.camera.center.y += 123; // The HUD can cover a wish without preventing the exchange.
    start();
    g.camera.center.x += VIEW_W;
    encounter_step(&g,DEED_SCOOP);
    CHECK(encounter_holds(&g,MAN_RAY) && encounter_holds(&g,DAVE));
    setup();
    g.town.paths[19][24] = false; skip();
    g.town.paths[19][22] = false; skip();
    g.walkers[DAVE].remaining = 0; skip();
    g.walkers[DAVE].position.x += .25f; skip();
    g.walkers[DAVE] = (Walker){.cell={11,19},.position={11,19}}; skip();
    g.walkers[DAVE] = (Walker){.cell={24,19},.position={24,19}}; skip();
    g.walkers[MAN_RAY].phase = EXIT_HOUSE; skip();
    g.lagoon_walker = MAN_RAY+1; skip();
    g.day.visits[DAVE] = -1; skip();
    g.day.work[DAVE].phase = WORK_READY; skip();
    g.day.work[MAN_RAY].phase = WORK_GOING; skip();
    g.walkers[SPONGEBOB] = g.walkers[DAVE];
    g.day.visits[DAVE] = -1;
    g.day.trips[0].members = 1<<SPONGEBOB; skip();
    g.day.school.members = 1<<DAVE; skip();
    g.meals[MAN_RAY].left = MEAL_TICKS; skip();
    g.receiving[DAVE].left = GIFT_TICKS; skip();
    g.celebration_left[MAN_RAY] = CELEBRATION_TICKS; skip();
    g.focus_who = DAVE; g.focus_left = 1; skip();
    g.drag_food = BURGER; skip();
    g.panel = JAIL_PANEL; skip();
    g.encounters.previous = GOOD_DEED; skip();
    start();
    g.day.visits[MAN_RAY] = -1;
    encounter_step(&g,1);
    released();
    CHECK(g.day.visits[MAN_RAY] == -1);
}

static void crossing(void)
{
    setup();
    g.encounters.random = 0;
    g.walk_seed = 5;
    encounter_step(&g,1);
    CHECK(g.encounters.quiet > 40*SIM_HZ && g.encounters.quiet <= 60*SIM_HZ);
    encounter_step(&g,40*SIM_HZ-1);
    CHECK(!g.encounters.left);
    start(); // Catch this pass inside the usual interval, before the next roll.
    encounter_greet(&g,KRABS);
    CHECK(encounter_holds(&g,DAVE));
    g.walkers[KRABS] = (Walker){.cell={19,19},.position={19,19},.route={{20,19}},.remaining=1};
    CHECK(day_work_start(&g.day,KRABS));
    encounter_step(&g,1);
    released();
    CHECK(g.day.work[KRABS].phase == WORK_GOING);
}

static void poses(void)
{
    setup();
    start();
    RigData r;
    CHECK(rig_load(&r,"assets/desktop/rigs/manray.rig"));
    Vector2 ground = good_deed_hand(&r,MAN_RAY,DEED_SCOOP);
    Vector2 show = good_deed_hand(&r,MAN_RAY,63);
    CHECK(ground.x > 25 && ground.y > -13 && ground.y < 0);
    CHECK(show.x > ground.x+6 && show.y < ground.y-35);
    // The four corners of his glove must track the prop even if the
    // street actor was partway through a different stride at the start.
    for (int t = DEED_SCOOP; t <= DEED_TOSS; ++t) {
        g.encounters.left = GOOD_DEED_TICKS-t;
        g.clock.remainder = .5;
        RigMatrix pose[48];
        rig_sample(&r,1,t,pose);
        rig_mood(&g,MAN_RAY,&r,pose);
        Vector2 grip = good_deed_hand(&r,MAN_RAY,t+.5f);
        for (int j = 0; j < 2; ++j) {
            float center = 0;
            for (int i = 86; i < 90; ++i) {
                CHECK(r.points[i].joints[0] == rig_joint(&r,"BN_ELBOW_R"));
                for (int k = 0; k < 4; ++k)
                    center += .25f*pose[r.points[i].joints[0]].m[j][k]*r.points[i].local[0][k];
            }
            CHECK(fabsf(center*10.4f-(j ? -grip.y : grip.x)) < .01f);
        }
    }
    rig_free(&r);
    CHECK(rig_load(&r,"assets/desktop/rigs/dave.rig"));
    Vector2 look = good_deed_hand(&r,DAVE,42);
    Vector2 reach = good_deed_hand(&r,DAVE,DEED_CATCH);
    CHECK(reach.x > look.x+5 && reach.y < look.y-8);
    rig_free(&r);
}

int main(void)
{
    complete(false);
    complete(true);
    eligibility();
    crossing();
    interruptions(MAN_RAY,DAVE);
    interruptions(DAVE,MAN_RAY);
    poses();
    return 0;
}
