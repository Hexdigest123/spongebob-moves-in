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

static void setup(void)
{
    g = (Game){.mode=STORY,.drag_food=-1};
    day_init(&g.day);
    g.day.lots[PINEAPPLE_LOT] = (Cell){12,11};
    g.day.lots[PATRICK_LOT] = (Cell){12,17};
    g.day.lots[SQUIDWARD_LOT] = (Cell){23,21};
    g.walkers[SQUIDWARD].position = (Vector2){13,15};
    g.walkers[SPONGEBOB].position = (Vector2){20,14};
    g.walkers[PATRICK].position = (Vector2){14,16};
}

static void fishing(void)
{
    setup();
    FishingTrip *t = &g.day.trips[0];
    t->members = 1 << SPONGEBOB;
    t->ticks = FISH_TICKS;
    encounter_step(&g,5);
    CHECK(!g.encounters.left); // Neither walker nor house is close.
    t->members |= 1 << PATRICK;
    t->fields = 1;
    encounter_step(&g,5);
    CHECK(!g.encounters.left);
    t->fields = t->ticks = 0;
    encounter_step(&g,5);
    CHECK(!g.encounters.left);

    t->ticks = FISH_TICKS;
    FirstDay before;
    memcpy(&before,&g.day,sizeof before);
    encounter_step(&g,1);
    CHECK(encounter_annoyed(&g,SQUIDWARD) && !g.encounters.at_home);
    CHECK(!encounter_holds(&g,PATRICK));
    int duration = g.encounters.left;
    g.fast = true;
    encounter_step(&g,duration-1);
    CHECK(encounter_holds(&g,SQUIDWARD));
    encounter_step(&g,2);
    CHECK(!encounter_holds(&g,SQUIDWARD) && g.encounters.cooldown > 0);

    g.walkers[PATRICK].position = (Vector2){24,23};
    Walker route;
    memcpy(&route,&g.walkers[SQUIDWARD],sizeof route);
    encounter_step(&g,g.encounters.cooldown);
    CHECK(encounter_annoyed(&g,SQUIDWARD) && g.encounters.at_home);
    CHECK(g.encounters.sign > 0);
    encounter_step(&g,g.encounters.sign);
    CHECK(!g.encounters.sign && !encounter_holds(&g,SQUIDWARD));
    CHECK(!memcmp(&before,&g.day,sizeof before));
    CHECK(!memcmp(&route,&g.walkers[SQUIDWARD],sizeof route));
}

static void party(void)
{
    setup();
    g.party_ticks = 2*SIM_HZ;
    g.day.work[SPONGEBOB].phase = WORK_GOING;
    encounter_step(&g,1);
    CHECK(!g.encounters.left);
    g.day.work[SPONGEBOB].phase = WORK_INSIDE;
    g.day.visits[SQUIDWARD] = -1;
    encounter_step(&g,1);
    g.day.visits[SQUIDWARD] = VISIT_TICKS;
    encounter_step(&g,1);
    g.day.visits[SQUIDWARD] = 0;
    g.focus_who = SQUIDWARD;
    g.focus_left = 1;
    encounter_step(&g,1);
    CHECK(!g.encounters.left);
    g.focus_left = 0;
    encounter_step(&g,1);
    CHECK(g.encounters.kind == PARTY_COMPLAINT && g.encounters.at_home);
    g.meals[SQUIDWARD].left = MEAL_TICKS;
    CHECK(!encounter_holds(&g,SQUIDWARD));
    encounter_step(&g,1);
    g.meals[SQUIDWARD].left = 0;
    encounter_step(&g,60*SIM_HZ);
    CHECK(!g.encounters.left && !g.encounters.sign);
}

static void street(void)
{
    setup();
    g.camera = (TownCamera){project(15,16),ZOOM_HOME};
    g.encounters.random = 17;
    g.encounters.delay[STREET_JIG] = 90*SIM_HZ;
    g.encounters.delay[STREET_HELLO] = 90*SIM_HZ;
    g.day.work[SPONGEBOB].phase = WORK_GOING;
    encounter_step(&g,1);
    CHECK(!g.encounters.left); // Sand, not street.
    g.town.paths[16][14] = true;
    encounter_step(&g,g.encounters.quiet);
    CHECK(encounter_napping(&g,PATRICK) && g.encounters.cue == CUE_SNORE);
    g.day.visits[PATRICK] = -1;
    CHECK(!encounter_holds(&g,PATRICK));
    encounter_step(&g,1);
    g.day.work[SPONGEBOB].phase = WORK_IDLE;
    encounter_step(&g,g.encounters.quiet);
    CHECK(g.encounters.kind == GIANT_BUBBLE && encounter_holds(&g,SPONGEBOB));
    CHECK(g.encounters.cue == CUE_INFLATE);
    encounter_step(&g,100);
    CHECK(g.encounters.cue == CUE_INFLATE);
    encounter_step(&g,3); // Cross the 3.35-second burst in a single frame.
    CHECK(g.encounters.cue == CUE_POP);
    g.day.work[SPONGEBOB].phase = WORK_GOING;
    CHECK(!encounter_holds(&g,SPONGEBOB));
}

static void neighbors(void)
{
    setup();
    g.camera = (TownCamera){project(14,16),ZOOM_HOME};
    g.day.lots[DAVE_LOT] = (Cell){20,21};
    g.walkers[DAVE].position = (Vector2){13,17};
    g.walkers[SPONGEBOB].position = (Vector2){15,15};
    g.walkers[SQUIDWARD].position = (Vector2){16,14};
    g.walkers[KRABS].offsite = true;
    g.town.paths[16][14] = true;
}

static void city_events(bool fast)
{
    neighbors();
    g.day.lots[ANCHOR_LOT] = (Cell){19,17};
    g.walkers[PEARL].position = (Vector2){12,18};
    g.fast = fast;
    g.walk_seed = 471;
    Encounters *e = &g.encounters;
    encounter_step(&g,1);
    CHECK(g.encounters.cue == CUE_NONE);
    int start = e->quiet;
    CHECK(start >= 40*SIM_HZ && start <= 60*SIM_HZ);
    g.panel = DESTINATION_PANEL;
    encounter_step(&g,2*start);
    CHECK(e->quiet == start && e->previous == ENCOUNTER_NONE);
    g.panel = NO_PANEL;
    unsigned seen = 0;
    int last = 0, last_bubble = -240*SIM_HZ, events = 0;
    for (int t = 1; t <= 30*60*SIM_HZ; ++t) {
        EncounterKind prev = e->previous;
        bool idle = !e->left;
        encounter_step(&g,1);
        if (!idle || !e->left) continue;
        CHECK(e->kind != prev && e->kind == e->previous);
        CHECK(!street_reaction(&g,PEARL));
        CHECK(t-last >= 40*SIM_HZ && t-last <= 60*SIM_HZ);
        if (e->kind == GIANT_BUBBLE) {
            CHECK(t-last_bubble >= 240*SIM_HZ);
            last_bubble = t;
        }
        if (e->kind == STREET_JIG) CHECK(e->cue == CUE_JIG);
        ++events;
        last = t;
        seen |= 1u<<e->kind;
    }
    CHECK(events >= 30 && events <= 45);
    for (int k = STREET_NAP; k <= STREET_JIG; ++k) CHECK(seen & (1u<<k));

    // When the only possible event is the previous one, wait. New
    // eligibility must not require another full interval.
    setup();
    g.encounters = (Encounters){.random=123,.previous=GIANT_BUBBLE};
    g.camera = (TownCamera){project(15,16),ZOOM_HOME};
    g.day.visits[PATRICK] = -1;
    g.walkers[KRABS].offsite = true;
    g.encounters.delay[STREET_JIG] = 120*SIM_HZ;
    g.encounters.delay[STREET_HELLO] = 120*SIM_HZ;
    encounter_step(&g,90*SIM_HZ);
    CHECK(!g.encounters.left && !g.day.moments);
    g.day.visits[PATRICK] = 0;
    g.town.paths[16][14] = true;
    encounter_step(&g,5*SIM_HZ);
    CHECK(encounter_napping(&g,PATRICK));
}

static void reactions(void)
{
    neighbors();
    Encounters *e = &g.encounters;
    e->random = 147;
    for (int i = STREET_NAP; i < ENCOUNTER_COUNT; ++i)
        if (i != STREET_STUMBLE) e->delay[i] = 100*SIM_HZ;
    g.day.work[SPONGEBOB].phase = WORK_GOING;
    encounter_step(&g,1);
    CHECK(e->kind == STREET_STUMBLE && e->lead == DAVE);
    CHECK(!encounter_holds(&g,SPONGEBOB) && encounter_holds(&g,PATRICK));
    CHECK(!encounter_napping(&g,PATRICK) && !encounter_annoyed(&g,SQUIDWARD));
    encounter_step(&g,STUMBLE_IMPACT-1);
    CHECK(e->cue == CUE_NONE);
    g.cue = CUE_TAP;
    encounter_step(&g,1);
    CHECK(e->cue == CUE_OUCH && !e->cue_offscreen && g.cue == CUE_TAP);
    g.cue = CUE_NONE;
    encounter_step(&g,e->left);
    CHECK(!e->left && !g.day.moments && !encounter_holds(&g,PATRICK) && e->cue == CUE_NONE);
    e->quiet = e->delay[STREET_HELLO] = 0;
    encounter_step(&g,1);
    CHECK(e->kind == STREET_HELLO && e->audience);
    CHECK(e->cue == CUE_NONE);
    encounter_step(&g,8);
    CHECK(e->cue == CUE_HELLO && !e->cue_offscreen);
    TownCamera camera = g.camera;
    g.camera.center.x += VIEW_W*2;
    encounter_step(&g,36);
    CHECK(e->cue == CUE_REPLY && e->cue_offscreen);
    g.camera = camera;
    encounter_step(&g,1);
    CHECK(e->cue_offscreen);
    int peer = 0;
    while (!(e->audience & (1u<<peer))) ++peer;
    CHECK(encounter_left(&g,peer) != encounter_left(&g,e->lead));
    encounter_greet(&g,peer);
    CHECK(!e->left && !g.day.moments);

    g.coin.left = 60;
    encounter_step(&g,1);
    CHECK(e->cue == CUE_MONEY);
    g.coin.left = 0;
    g.gary.visible = true;
    for (int i = 0; i < 5*60*SIM_HZ; ++i) {
        gary_step(&g);
        encounter_step(&g,1);
        CHECK(e->cue != CUE_MEOW && !g.gary.reaction && g.gary.rest <= 4*SIM_HZ);
    }
    g.gary.visible = true;
    gary_greet(&g);
    encounter_step(&g,1);
    CHECK(e->cue != CUE_MEOW && g.cue == CUE_MEOW);
}

static void meals_near_pearl(void)
{
    game_init(&g);
    g.mode = STORY;
    FirstDay *d = &g.day;
    day_init(d);
    CHECK(day_town(d,&g.town));
    CHECK(day_build(d,&g.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 4000;
    d->kitchen.stock[BURGER] = 4;
    d->kitchen.stock[SALAD] = 1;
    CHECK(day_build(d,&g.town,(Object){DAVE_HOME,24,13}));
    CHECK(day_deliver(d,DAVE,0,NULL) && day_build(d,&g.town,(Object){BAKERY,20,9}));
    d->kitchen.xp = 800;
    g.camera = (TownCamera){project(19.5f,24),ZOOM_HOME};
    g.walkers[PEARL] = (Walker){.cell={19,24},.position={19.5f,24},.route={{20,24}},
                               .duration=20,.elapsed=10,.remaining=1};
    g.walkers[DAVE] = (Walker){.cell={15,24},.position={15.5f,24},.route={{16,24}},
                              .duration=20,.elapsed=10,.remaining=1};
    g.walkers[SPONGEBOB] = (Walker){.cell={22,24},.position={22,24}};
    g.walkers[KRABS] = (Walker){.cell={23,21},.position={23,21},.rest=6*SIM_HZ};
    CHECK(day_build(d,&g.town,(Object){ANCHOR_HOME,15,14}));
    d->pearl_line = 0;
    CHECK(day_valid(d));
    // Let the ambient scheduler run beside a diner and two free neighbors.
    // Hold off the ordinary greetings, dances, falls and bubbles for this meal.
    g.encounters.random = 147;
    for (int i = STREET_NAP; i <= COIN_DASH; ++i)
        g.encounters.delay[i] = 2*MEAL_TICKS;
    g.drag_food = SALAD;
    story_drop(&g,SPONGEBOB);
    CHECK(g.meals[SPONGEBOB].left == MEAL_TICKS && !d->kitchen.stock[SALAD]);
    for (int t = 0; t < MEAL_TICKS; ++t) {
        encounter_step(&g,1);
        CHECK(g.encounters.kind == ENCOUNTER_NONE && g.encounters.cue == CUE_NONE);
        CHECK(!encounter_holds(&g,PEARL) && !encounter_holds(&g,DAVE));
        animate_steps(&g,1);
    }
    CHECK(day_hungry(d,PEARL) && meal_target(&g,PEARL));
    g.drag_food = BURGER;
    story_drop(&g,PEARL);
    CHECK(d->wishes[PEARL].served == 1 && g.meals[PEARL].left == MEAL_TICKS);
}

static void tips(void)
{
    setup();
    int xp = g.day.kitchen.xp, jars = g.day.jelly;
    g.encounters = (Encounters){.kind=GIANT_BUBBLE,.left=2,.quiet=60,.random=10u<<8};
    encounter_step(&g,1);
    CHECK(!g.day.moments && !g.dirty);
    encounter_step(&g,1);
    CHECK(g.day.moments && g.dirty && g.day.kitchen.xp == xp);
    CHECK(!day_moment_ready(&g.day,SPONGEBOB,1));
    CHECK(day_moment_ready(&g.day,PATRICK,3));
    editor_action(&g,(Action){ACT_MOMENT_CLAIM,SPONGEBOB});
    editor_action(&g,(Action){ACT_MOMENT_CLAIM,SPONGEBOB});
    CHECK(g.day.kitchen.xp == xp+1 && g.day.jelly == jars+1 && g.pickups.count == 1);
    editor_action(&g,(Action){ACT_MOMENT_CLAIM,PATRICK});
    CHECK(g.day.kitchen.xp == xp+2 && g.day.jelly == jars+1 && !g.day.moments);
    g.encounters = (Encounters){.kind=STREET_NAP,.left=1,.quiet=30};
    g.meals[PATRICK].left = MEAL_TICKS;
    encounter_step(&g,1);
    CHECK(!g.day.moments);
}

static void delayed_complaint(void)
{
    setup();
    g.fast = true;
    g.encounters = (Encounters){.kind=STREET_NAP,.left=3*SIM_HZ,.random=43,.previous=STREET_NAP};
    g.walkers[SPONGEBOB].position = (Vector2){13,16};
    g.day.trips[0] = (FishingTrip){.members=1<<SPONGEBOB,.ticks=1};
    encounter_step(&g,1);
    CHECK(encounter_napping(&g,PATRICK) && !g.day.moments);
    g.day.trips[0].ticks = 0;
    encounter_step(&g,3*SIM_HZ-1);
    CHECK(g.day.moments & (1<<PATRICK));
    CHECK(encounter_annoyed(&g,SQUIDWARD) && g.encounters.kind == NET_COMPLAINT);
    CHECK(!g.encounters.pending_complaint && g.encounters.previous == STREET_NAP);
}

static void encore(void)
{
    setup();
    g.fast = true;
    g.meals[SQUIDWARD].left = MEAL_TICKS;
    g.day.visits[SQUIDWARD] = -1;
    g.day.lots[PATRICK_LOT] = (Cell){15,20};
    CHECK(day_town(&g.day,&g.town));
    story_neighbors(&g);
    walk_step(&g,MEAL_TICKS-1);
    CHECK(!g.clarinet_left);
    walk_step(&g,1);
    CHECK(g.clarinet_left == 3*SIM_HZ);
    walk_step(&g,0);
    CHECK(g.clarinet_left == CLARINET_TICKS);
    walk_step(&g,CLARINET_TICKS-1);
    CHECK(g.clarinet_left == 1 && g.day.visits[SQUIDWARD] == -1);
    walk_step(&g,1);
    CHECK(!g.clarinet_left && g.day.visits[SQUIDWARD] == -1);
    for (int i = 0; i < TRIP_LIMIT && g.day.visits[SQUIDWARD] < 0; ++i) walk_step(&g,1);
    CHECK(g.day.visits[SQUIDWARD] == VISIT_TICKS && !g.clarinet_left);
}

// Playable Story layout: the Bucket is a parcel north of the restaurant.
static void chase_town(void)
{
    game_init(&g);
    g.mode = STORY;
    g.walk_seed = 17;
    story_camera(&g.camera);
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
    CHECK(day_build(d,&g.town,(Object){MOAI,10,1}));
    CHECK(day_build(d,&g.town,(Object){NET_STORE,10,5}));
    CHECK(day_build(d,&g.town,(Object){CHUM_BUCKET,13,5}));
    CHECK(day_valid(d));
    story_neighbors(&g);
}

static void on_lawn(void)
{
    chase_town();
    g.camera = (TownCamera){project(13,3),ZOOM_HOME};
    g.encounters.quiet = 40*SIM_HZ;
    g.walkers[SQUIDWARD] = (Walker){.cell={13,3},.position={13,3},.random=11};
    g.walkers[PATRICK] = (Walker){.cell={11,4},.position={11,4},.random=37};
    g.walkers[SPONGEBOB] = (Walker){.cell={14,1},.position={14,1},.random=73};
    g.walkers[PLANKTON] = (Walker){.cell={18,5},.position={18,5},.random=51};
    CHECK(walk_can_retreat(&g));
}

static void accidental_catch(void)
{
    for (int speed = 0; speed < 2; ++speed) {
        on_lawn();
        g.fast = speed;
        CHECK(day_fish_start(&g.day,PATRICK,true));
        if (speed) g.day.trips[1].ticks = SIM_HZ*20; // Ready before the scoop.
        FirstDay expected = g.day;
        encounter_step(&g,1);
        CHECK(net_mishap(&g) && encounter_holds(&g,PATRICK) && !g.encounters.sign);
        CHECK(encounter_left(&g,SQUIDWARD) && !encounter_left(&g,PATRICK));
        for (int i = 1; i <= COMPLAINT_TICKS_LIVE; ++i) {
            animate_steps(&g,1);
            day_advance(&g.day,1,g.fast);
            day_advance(&expected,1,g.fast);
            encounter_step(&g,1);
            CHECK(g.walkers[PATRICK].position.x == 11 && g.walkers[SQUIDWARD].position.x == 13);
            if (i == NET_CONTACT) CHECK(g.encounters.cue == CUE_NET);
            if (i == NET_RELEASE) CHECK(g.encounters.cue == CUE_POP);
        }
        CHECK(!net_mishap(&g) && !g.encounters.left && g.encounters.retreat);
        CHECK(g.day.fishing_seed == expected.fishing_seed && !g.day.moments);
        CHECK(!memcmp(&g.day.trips,&expected.trips,sizeof expected.trips));
        if (!speed) day_advance(&g.day,FISH_TICKS,false);
        day_advance(&expected,FISH_TICKS,false);
        Payout a, b;
        CHECK(day_fish_claim(&g.day,PATRICK,&a) && day_fish_claim(&expected,PATRICK,&b));
        CHECK(a.xp == b.xp && a.jelly == b.jelly && !day_fish_claim(&g.day,SPONGEBOB,NULL));
    }

    on_lawn();
    CHECK(day_fish_start(&g.day,SPONGEBOB,false));
    encounter_step(&g,1);
    CHECK(net_mishap(&g)); // Patrick can lend a hand as a bystander.
    g.day.visits[PATRICK] = -1;
    encounter_step(&g,1);
    CHECK(!g.encounters.snag && !encounter_holds(&g,PATRICK) && encounter_annoyed(&g,SQUIDWARD));
    CHECK(g.day.visits[PATRICK] == -1);
    on_lawn();
    CHECK(day_fish_start(&g.day,PATRICK,false));
    encounter_step(&g,1);
    CHECK(net_mishap(&g));
    g.day.visits[SQUIDWARD] = -1;
    encounter_step(&g,1);
    CHECK(!g.encounters.left && !g.encounters.snag && !g.encounters.retreat);
    CHECK(g.day.visits[SQUIDWARD] == -1);
    on_lawn();
    CHECK(day_fish_start(&g.day,SPONGEBOB,false));
    g.day.lots[PATRICK_LOT] = (Cell){-1,-1};
    encounter_step(&g,1);
    CHECK(!net_mishap(&g) && encounter_annoyed(&g,SQUIDWARD));
}

static void await_rivals(RivalPhase phase)
{
    if (g.encounters.rivals.phase == RIVAL_IDLE) {
        CHECK(rivalry_start(&g));
        CHECK(g.encounters.rivals.phase == RIVAL_APPROACH && !rivalry_start(&g));
    }
    for (int i = 0; i < 60*SIM_HZ && g.encounters.rivals.phase != phase; ++i) {
        animate_steps(&g,1);
        for (int j = 0; j < 2; ++j) {
            int who = j ? PLANKTON : KRABS;
            Walker *w = &g.walkers[who];
            CHECK(!w->teleport && day_owned(&g.day,w->cell));
            CHECK(town_at(&g.town,footprints,w->cell) < 0);
            if (w->elapsed) CHECK(g.gait[who].speed > 0);
        }
    }
    CHECK(g.encounters.rivals.phase == phase);
}

static void chase_routes(void)
{
    for (int facing = 0; facing < 4; ++facing) {
        chase_town();
        if (facing) {
            CHECK(day_move_facing(&g.day,&g.town,0,(Cell){11,13},facing));
            story_layout_changed(&g,KRUSTY_KRAB);
        }
        FirstDay day;
        memcpy(&day,&g.day,sizeof day);
        Rivalry *r = &g.encounters.rivals;
        animate_steps(&g,6*SIM_HZ-1);
        CHECK(r->phase == RIVAL_IDLE);
        await_rivals(RIVAL_CAUGHT);
        encounter_step(&g,1);
        CHECK(g.encounters.cue == CUE_NONE);
        CHECK(street_at_entrance(r->lane[0],g.town.objects[0],facing));
        if (!facing) CHECK(g.town.paths[r->lane[RUN_LENGTH].y][r->lane[RUN_LENGTH].x]);
        CHECK((facing & 1) ? r->lane[0].y == 13+(facing == 1 ? 3 : -1) :
              r->lane[0].x == day.opening[0].x+(facing == 0 ? 3 : -1));
        for (int i = 1; i <= RUN_LENGTH; ++i) {
            Cell a = r->lane[i-1], b = r->lane[i];
            CHECK(abs(a.x-b.x)+abs(a.y-b.y) == 1);
            CHECK(day_owned(&day,b) && town_at(&g.town,footprints,b) < 0);
        }
        await_rivals(RIVAL_RUN);
        encounter_step(&g,1);
        CHECK(g.encounters.cue == CUE_CHASE);
        int moving = 0;
        while (r->phase == RIVAL_RUN) {
            if (g.gait[PLANKTON].speed > 0) {
                CHECK(g.gait[KRABS].speed > 0);
                CHECK(g.walkers[KRABS].duration < 16 && g.walkers[PLANKTON].duration < 16);
                ++moving;
            }
            animate_steps(&g,1);
        }
        CHECK(moving == (RUN_LENGTH-HEAD_START)*10);
        CHECK(r->retry >= 150*SIM_HZ && r->retry <= 270*SIM_HZ);
        CHECK(!rivalry_start(&g));
        CHECK(!memcmp(&day,&g.day,sizeof day));
    }
}

static void chase_interruptions(void)
{
    chase_town();
    Rivalry *r = &g.encounters.rivals;
    animate_steps(&g,12*SIM_HZ);
    CHECK(!r->phase && !r->ticks && !r->retry);
    g.coin.left = 1;
    CHECK(!rivalry_start(&g));
    g.coin.left = 0;
    chase_town();
    await_rivals(RIVAL_APPROACH);
    editor_action(&g,(Action){ACT_RESIDENT,KRABS});
    CHECK(!r->phase && g.activity_open);
    chase_town();
    await_rivals(RIVAL_APPROACH);
    editor_action(&g,(Action){ACT_MOVE,-1});
    animate_steps(&g,1);
    CHECK(g.tool == RELOCATE && !r->phase);
    chase_town();
    await_rivals(RIVAL_CAUGHT);
    CHECK(day_move_facing(&g.day,&g.town,day_lot_index(&g.day,CHUM_LOT),(Cell){15,5},3));
    story_layout_changed(&g,CHUM_BUCKET);
    CHECK(!r->phase && day_valid(&g.day));

    chase_town();
    g.day.lab_ticks = 100;
    g.walkers[PLANKTON].cell = (Cell){25,25};
    r->retry = 1;
    animate_steps(&g,1);
    CHECK(!r->retry && !rivalry_start(&g));
    animate_steps(&g,10*SIM_HZ);
    CHECK(!r->phase && g.day.lab_ticks == 100);
    chase_town();
    CHECK(day_work_start(&g.day,KRABS));
    CHECK(!rivalry_start(&g));
    animate_steps(&g,15*SIM_HZ);
    CHECK(!r->phase && g.day.work[KRABS].phase == WORK_INSIDE);

    chase_town();
    // Let Plankton leave the doorstep so the new job requires a commute.
    animate_steps(&g,6*SIM_HZ);
    await_rivals(RIVAL_APPROACH);
    CHECK(day_work_start(&g.day,PLANKTON));
    animate_steps(&g,1);
    CHECK(!r->phase && g.day.work[PLANKTON].phase == WORK_GOING);
    animate_steps(&g,TRIP_LIMIT);
    CHECK(!r->phase && g.day.work[PLANKTON].phase == WORK_OUTSIDE);

    chase_town();
    await_rivals(RIVAL_RUN);
    Vector2 before = g.walkers[KRABS].position;
    editor_action(&g,(Action){ACT_RESIDENT,KRABS});
    CHECK(!r->phase && g.activity_open);
    animate_steps(&g,SIM_HZ);
    CHECK(g.walkers[KRABS].position.x == before.x && g.walkers[KRABS].position.y == before.y);

    chase_town();
    await_rivals(RIVAL_RUN);
    g.day.kitchen.stock[TOAST] = 1;
    g.drag_food = TOAST;
    story_drop(&g,PLANKTON);
    CHECK(!r->phase && g.meals[PLANKTON].left == MEAL_TICKS);
    animate_steps(&g,MEAL_TICKS);
    CHECK(!g.meals[PLANKTON].left && g.day.wishes[PLANKTON].served == 1);

    chase_town();
    await_rivals(RIVAL_RUN);
    before = g.walkers[PLANKTON].position;
    CHECK(day_move_facing(&g.day,&g.town,0,(Cell){11,13},2));
    story_layout_changed(&g,KRUSTY_KRAB);
    CHECK(!r->phase && g.walkers[PLANKTON].remaining == 1);
    animate_steps(&g,1);
    Vector2 after = g.walkers[PLANKTON].position;
    CHECK(hypotf(after.x-before.x,after.y-before.y) < .11f);
}

static void chase_traffic(void)
{
    // The restaurant has a clear lane, but Plankton cannot reach it.
    chase_town();
    g.walkers[PLANKTON] = (Walker){.cell={26,26},.position={26,26},.random=11};
    CHECK(town_place(&g.town,footprints,(Object){GARDEN,25,26},-1));
    CHECK(town_place(&g.town,footprints,(Object){GARDEN,26,25},-1));
    CHECK(!rivalry_start(&g) && !g.encounters.rivals.phase);

    chase_town();
    // At the owned boundary the whole rear approach is inaccessible.
    CHECK(day_move_facing(&g.day,&g.town,0,(Cell){9,14},2));
    story_layout_changed(&g,KRUSTY_KRAB);
    CHECK(!rivalry_start(&g));
    CHECK(!g.encounters.rivals.phase && g.encounters.rivals.retry);

    chase_town();
    await_rivals(RIVAL_CAUGHT);
    Rivalry *r = &g.encounters.rivals;
    // A neighbor stops on the next hop after the lane was chosen.
    Cell block = r->lane[HEAD_START+1];
    g.walkers[DAVE] = (Walker){.cell=block,.position={block.x,block.y},.random=11};
    g.focus_who = DAVE;
    g.focus_left = 10;
    animate_steps(&g,2*SIM_HZ);
    CHECK(r->phase == RIVAL_RUN && r->plankton == HEAD_START && !r->krabs);
    // Measure the five-second timeout from the start of the actual run;
    // the initial conversation is a separate beat.
    animate_steps(&g,r->ticks-1);
    CHECK(r->phase == RIVAL_RUN && r->plankton == HEAD_START);
    animate_steps(&g,1);
    CHECK(!r->phase && r->retry);

    chase_town();
    await_rivals(RIVAL_APPROACH);
    int grill = job_slot(GRILL,0);
    CHECK(kitchen_start(&g.day.kitchen,grill,PATTY));
    g.day.rent = 1;
    day_step(&g.day,1);
    CHECK(g.day.visits[SPONGEBOB] == -1);
    for (int i = 0; i < TRIP_LIMIT && g.day.visits[SPONGEBOB] < 0; ++i) {
        animate_steps(&g,1);
        day_step(&g.day,1);
    }
    CHECK(g.day.visits[SPONGEBOB] == VISIT_TICKS && !g.day.rent);
    CHECK(g.day.kitchen.jobs[grill].ticks < recipes[PATTY].seconds*SIM_HZ-1);
    animate_steps(&g,VISIT_TICKS+DOOR_TICKS);
    CHECK(resident_available(&g,SPONGEBOB) && day_take_rent(&g.day,SPONGEBOB));
}

static void officers(void)
{
    setup();
    g.day.lots[POLICE_LOT] = (Cell){15,20};
    g.walkers[OFFICER_TALL].position = (Vector2){15,15};
    g.walkers[OFFICER_SHORT].position = (Vector2){16,14};
    g.walkers[OFFICER_TALL].elapsed = g.walkers[OFFICER_SHORT].elapsed = 3;
    encounter_step(&g,1);
    CHECK(!g.police_grin); // Patrick is simply standing still.
    g.walkers[PATRICK].elapsed = 1;
    g.walkers[OFFICER_SHORT].position.x += 8;
    encounter_step(&g,1);
    CHECK(!g.police_grin);
    g.walkers[OFFICER_SHORT].position.x -= 8;
    g.walkers[OFFICER_SHORT].elapsed = 0;
    encounter_step(&g,1);
    CHECK(!g.police_grin);
    g.walkers[OFFICER_SHORT].elapsed = 3;
    g.day.visits[OFFICER_TALL] = -1;
    encounter_step(&g,1);
    g.day.visits[OFFICER_TALL] = 0;
    g.day.work[OFFICER_SHORT].phase = WORK_GOING;
    encounter_step(&g,1);
    g.day.work[OFFICER_SHORT].phase = WORK_IDLE;
    g.day.trips[0] = (FishingTrip){.members=1<<PATRICK,.ticks=FISH_TICKS};
    encounter_step(&g,1);
    g.day.trips[0] = (FishingTrip){0};
    g.day.work[PATRICK].phase = WORK_OUTSIDE;
    encounter_step(&g,1);
    g.day.work[PATRICK].phase = WORK_IDLE;
    g.day.builder = -1;
    encounter_step(&g,1);
    g.day.builder = 0;
    g.focus_who = OFFICER_TALL;
    g.focus_left = 1;
    encounter_step(&g,1);
    g.focus_left = 0;
    g.panel = POLICE_PANEL;
    encounter_step(&g,1);
    g.panel = NO_PANEL;
    g.pressed = true;
    encounter_step(&g,1);
    g.pressed = false;
    g.drag_food = BURGER;
    encounter_step(&g,1);
    g.drag_food = -1;
    CHECK(!g.police_grin && !g.police_near);
    encounter_step(&g,1);
    CHECK(g.police_grin == 2*SIM_HZ && !encounter_holds(&g,OFFICER_SHORT));
    g.fast = true;
    encounter_step(&g,0);
    CHECK(g.police_grin == 2*SIM_HZ);
    encounter_step(&g,2*SIM_HZ-1);
    CHECK(g.police_grin == 1);
    encounter_step(&g,30*SIM_HZ);
    CHECK(!g.police_grin && !g.police_cooldown && g.police_near);
    g.walkers[PATRICK].position.x += 8;
    encounter_step(&g,1);
    CHECK(!g.police_near);
    g.walkers[PATRICK].position.x -= 8;
    g.walkers[PATRICK].elapsed = 0;
    g.encounters = (Encounters){.kind=STREET_NAP,.left=5*SIM_HZ};
    encounter_step(&g,1);
    CHECK(g.police_grin && encounter_napping(&g,PATRICK));
    g.meals[OFFICER_SHORT].left = MEAL_TICKS;
    encounter_step(&g,1);
    CHECK(!g.police_grin && encounter_napping(&g,PATRICK));
}

static void patrol(void)
{
    int observed = 0, repeated = 0;
    for (int seed = 1; seed <= 12; ++seed) {
        game_init(&g);
        g.mode = STORY;
        g.fast = seed%2;
        g.walk_seed = seed;
        FirstDay *d = &g.day;
        day_init(d);
        CHECK(day_town(d,&g.town));
        CHECK(day_build(d,&g.town,(Object){PINEAPPLE,11,22}));
        d->kitchen.coins = 5000;
        d->kitchen.xp = 1000;
        d->harvests = 63;
        d->kitchen.stock[BURGER] = 1;
        bool west = seed > 6;
        CHECK(day_build(d,&g.town,(Object){DAVE_HOME,west ? 20 : 23,west ? 21 : 22}));
        CHECK(day_deliver(d,DAVE,0,NULL));
        CHECK(day_build(d,&g.town,(Object){BAKERY,20,9}));
        CHECK(day_expand(d,1));
        CHECK(day_clear(d,(Cell){10,2},0));
        CHECK(day_build(d,&g.town,(Object){ROCK_HOME,16,17}));
        CHECK(day_build(d,&g.town,(Object){POLICE_STATION,west ? 15 : 19,20}));
        CHECK(day_valid(d));
        story_neighbors(&g);
        int passes = 0, last = -24*SIM_HZ;
        for (int t = 0; t < 120*SIM_HZ; ++t) {
            day_advance(d,1,g.fast);
            encounter_step(&g,1);
            if (g.police_grin == 2*SIM_HZ) {
                CHECK(t-last >= 24*SIM_HZ);
                last = t;
                ++passes;
                CHECK(!encounter_holds(&g,OFFICER_TALL) && !encounter_holds(&g,OFFICER_SHORT));
                CHECK(g.walkers[PATRICK].elapsed || encounter_napping(&g,PATRICK));
                Vector2 p = g.walkers[PATRICK].position;
                for (int who = OFFICER_TALL; who <= OFFICER_SHORT; ++who) {
                    Vector2 q = g.walkers[who].position;
                    CHECK(g.walkers[who].elapsed && hypotf(p.x-q.x,p.y-q.y) <= 3.5f);
                }
            }
            animate_steps(&g,1);
            for (int who = OFFICER_TALL; who <= OFFICER_SHORT; ++who) {
                Walker *w = &g.walkers[who];
                CHECK(!w->teleport && day_owned(d,w->cell) && town_at(&g.town,footprints,w->cell) < 0);
                for (int j = 0; j < who; ++j) {
                    if (!resident_available(&g,j)) continue;
                    Vector2 q = g.walkers[j].position;
                    Vector2 gap = project(w->position.x-q.x,w->position.y-q.y);
                    CHECK(fabsf(gap.x) >= 52 || fabsf(gap.y) >= 45);
                }
            }
        }
        observed += passes > 0;
        repeated += passes > 1;
        // Interrupt the live routes, including any fractional steps. Both
        // must still make it to the shared station through normal traffic.
        CHECK(day_work_start(d,OFFICER_TALL));
        CHECK(day_work_start(d,OFFICER_SHORT));
        for (int t = 0; t < 90*SIM_HZ; ++t) {
            encounter_step(&g,1);
            CHECK(!g.police_grin);
            animate_steps(&g,1);
            if (g.walkers[OFFICER_TALL].at_work && g.walkers[OFFICER_SHORT].at_work) break;
        }
        CHECK(g.walkers[OFFICER_TALL].at_work && g.walkers[OFFICER_SHORT].at_work);
    }
    CHECK(observed >= 10 && repeated >= 2);
}

int main(void)
{
    officers();
    patrol();
    fishing();
    party();
    street();
    city_events(false);
    city_events(true);
    reactions();
    meals_near_pearl();
    tips();
    delayed_complaint();
    accidental_catch();
    encore();
    chase_routes();
    chase_interruptions();
    chase_traffic();
    return 0;
}
