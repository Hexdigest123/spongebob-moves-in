#include "game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game, other;

static void setup(Game *g)
{
    *g = (Game){.mode=STORY, .walk_seed=739, .drag_food=-1};
    day_init(&g->day);
    for (int lot = 0; lot < LOT_COUNT; ++lot) g->day.lots[lot] = (Cell){12,12};
    g->day.wishes[DAVE].served = 1;
    g->day.larry_met = 1;
    g->day.neptune_joined = 1;
    g->day.gene_joined = 1;
}

static void check_variety(void)
{
    setup(&game);
    unsigned random = game.day.random;
    game.walkers[KRABS].random = 123;
    int first[RESIDENT_COUNT] = {0}, seen[RESIDENT_COUNT] = {0};
    int annoyed[RESIDENT_COUNT] = {0};
    bool staggered = false;
    for (int t = 1; t <= 180*SIM_HZ; ++t) {
        mood_step(&game,1);
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            Mood m = game.moods[i];
            CHECK(m.face >= FACE_NORMAL && m.face < FACE_COUNT);
            if (t == 1 && m.left != game.moods[KRABS].left) staggered = true;
            if (m.face == FACE_ANNOYED) {
                if (!first[i]) first[i] = t;
                ++annoyed[i];
            } else if (t < 25*SIM_HZ) seen[i] |= 1 << m.face;
        }
    }
    CHECK(staggered);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        int expected = (1 << FACE_NORMAL) | (1 << FACE_CURIOUS);
        if (i != SQUIDWARD) expected |= 1 << FACE_HAPPY;
        CHECK((seen[i] & expected) == expected);
        CHECK(first[i] >= 25*SIM_HZ && first[i] <= 60*SIM_HZ);
        CHECK(annoyed[i] > 3*SIM_HZ && annoyed[i] < 60*SIM_HZ);
    }
    CHECK(first[SQUIDWARD] == 25*SIM_HZ && first[SQUIDWARD] < first[KRABS]);
    CHECK(first[KRABS] < first[DAVE] && first[KRABS] < first[PATRICK]);
    CHECK(first[KRABS] < first[SPONGEBOB]);
    CHECK(first[HARRY] == 30*SIM_HZ);
    CHECK(first[PLANKTON] == 27*SIM_HZ);
    CHECK(first[LARRY] == 42*SIM_HZ);
    CHECK(first[PUFF] == 32*SIM_HZ);
    CHECK(first[PEARL] == 34*SIM_HZ);
    CHECK(first[GENE] == 29*SIM_HZ);
    CHECK(first[MAN_RAY] == 26*SIM_HZ);
    CHECK(first[SANDY] == 40*SIM_HZ);
    CHECK(first[JUDY] == 48*SIM_HZ);
    CHECK(game.day.random == random && game.walk_seed == 739);
    CHECK(game.walkers[KRABS].random == 123 && !game.dirty);
}

static void check_squidward_moods(void)
{
    // Measure time on screen, not the number of rolls. Hold hunger fixed
    // to exercise both the full and impatient distributions independently.
    enum { RUNS = 8, TICKS = 10*60*SIM_HZ };
    for (int hungry = 0; hungry <= 1; ++hungry) {
        int smiles = 0;
        for (int run = 0; run < RUNS; ++run) {
            setup(&game);
            game.walk_seed = 739+7919*run;
            game.day.wishes[SQUIDWARD].wait = hungry ? 0 : SIM_HZ;
            CHECK(day_hungry(&game.day,SQUIDWARD) == hungry);
            int streak = 0;
            for (int t = 0; t < TICKS; ++t) {
                mood_step(&game,1);
                Face face = game.moods[SQUIDWARD].face;
                if (t < SIM_HZ-1) CHECK(face == FACE_NORMAL); // Fresh session.
                if (face == FACE_HAPPY) {
                    ++smiles;
                    CHECK(++streak < SIM_HZ);
                } else streak = 0;
            }
        }
        CHECK(smiles*100 >= 2*RUNS*TICKS && smiles*100 <= 5*RUNS*TICKS);
    }

    Mood *m = &game.moods[SQUIDWARD];
    m->face = FACE_HAPPY;
    game.walkers[SQUIDWARD].phase = EXIT_HOUSE;
    mood_step(&game,1);
    CHECK(m->face == FACE_NORMAL);
    game.walkers[SQUIDWARD].phase = STROLL;
    game.day.lots[SQUIDWARD_LOT] = (Cell){-1,-1};
    mood_step(&game,1);
    CHECK(!m->random);
    game.day.lots[SQUIDWARD_LOT] = (Cell){12,12};
    mood_step(&game,1);
    CHECK(m->random && m->face == FACE_NORMAL);
}

static bool squidward_smiles(const RigData *r, int clip, float frame)
{
    RigMatrix pose[48];
    rig_sample(r,clip,frame,pose);
    rig_mood(&game,SQUIDWARD,r,pose);
    int happy = rig_joint(r,"BN_MOUTH_HAPPY"), frown = rig_joint(r,"BN_MOUTH_FROWN");
    CHECK(happy >= 0 && frown >= 0);
    // The active mouth sits in front of the unused drawing.
    return pose[happy].m[2][3] > pose[frown].m[2][3];
}

static void check_squidward_rig(void)
{
    setup(&game);
    RigData r;
    CHECK(rig_load(&r,"assets/desktop/rigs/squidward.rig"));
    for (int clip = 0; clip <= 1; ++clip)
        for (int face = 0; face < FACE_COUNT; ++face) {
            game.moods[SQUIDWARD].face = (Face)face;
            for (int f = 0; f < r.clips[clip].count; ++f)
                CHECK(squidward_smiles(&r,clip,f+.5f) == (face == FACE_HAPPY));
        }

    // Encounters can override the ordinary face for several seconds.
    game.walkers[SPONGEBOB] = (Walker){.cell={18,19},.position={18,19}};
    game.walkers[SQUIDWARD] = (Walker){.cell={21,19},.position={21,19}};
    game.walkers[MAN_RAY] = (Walker){.cell={24,19},.position={24,19}};
    game.town.paths[19][21] = game.town.paths[19][24] = true;
    game.moods[SQUIDWARD].face = FACE_HAPPY;
    Encounters events[] = {
        {.kind=STREET_HELLO,.left=HELLO_TICKS,.lead=SPONGEBOB,.audience=1u<<SQUIDWARD},
        {.kind=STREET_JIG,.left=JIG_TICKS,.lead=SQUIDWARD},
        {.kind=GIANT_BUBBLE,.left=BUBBLE_TICKS,.rider=SQUIDWARD+1},
        {.kind=GOOD_DEED,.left=GOOD_DEED_TICKS,.lead=MAN_RAY,.audience=1u<<SQUIDWARD},
        {.kind=NET_COMPLAINT,.left=COMPLAINT_TICKS_LIVE,.snag=true}
    };
    for (unsigned i = 0; i < sizeof events/sizeof *events; ++i) {
        game.encounters = events[i];
        CHECK(encounter_holds(&game,SQUIDWARD));
        for (; game.encounters.left; --game.encounters.left)
            CHECK(!squidward_smiles(&r,0,game.encounters.left));
    }
    rig_free(&r);
}

static void check_pearl_blink(void)
{
    setup(&game);
    RigData rig;
    CHECK(rig_load(&rig,"assets/desktop/rigs/pearl.rig"));
    int head = rig_joint(&rig,"BN_HEAD"), eye = rig_joint(&rig,"BN_EYES_OPEN");
    CHECK(head >= 0 && eye >= 0);
    // Holding a closed-eye stride frame must still allow the eye to reopen.
    int closed = 0;
    for (int t = 0; t < 8*SIM_HZ; ++t) {
        RigMatrix pose[48];
        rig_sample(&rig,1,37,pose);
        game.clock.ticks = t;
        rig_mood(&game,PEARL,&rig,pose);
        closed += pose[eye].m[2][3] < pose[head].m[2][3];
    }
    CHECK(closed > 0 && closed <= 6);
    rig_free(&rig);
}

static void check_gene_gesture(void)
{
    setup(&game);
    RigData r;
    CHECK(rig_load(&r,"assets/desktop/rigs/gene.rig"));
    int head = rig_joint(&r,"BN_HEAD"), elbow = rig_joint(&r,"BN_ELBOW_L");
    int foot = rig_joint(&r,"BN_FOOT_R");
    CHECK(head >= 0 && elbow >= 0 && foot >= 0 && r.vertices >= 25);
    for (int clip = 0; clip <= 1; ++clip) {
        for (int f = 0; f < r.clips[clip].count; ++f) {
            RigMatrix pose[48];
            rig_sample(&r,clip,f,pose);
            RigMatrix step = pose[foot];
            game.moods[GENE] = (Mood){.face=FACE_CURIOUS,.left=15};
            rig_mood(&game,GENE,&r,pose);
            CHECK(!memcmp(&step,&pose[foot],sizeof step));
            CHECK(pose[elbow].m[2][3] > pose[head].m[2][3]+.17f);
            // The four corners of the fin surround the chin pivot.
            for (int axis = 0; axis < 2; ++axis) {
                float fin = 0;
                for (int i = 21; i < 25; ++i) {
                    CHECK(r.points[i].joints[0] == elbow);
                    for (int j = 0; j < 4; ++j)
                        fin += .25f*pose[elbow].m[axis][j]*r.points[i].local[0][j];
                }
                CHECK(fabsf(fin-pose[head].m[axis][3]) < .15f);
            }
        }
    }
    rig_free(&r);
}

static void check_man_ray_jig(void)
{
    setup(&game);
    RigData r;
    CHECK(rig_load(&r,"assets/desktop/rigs/manray.rig"));
    game.encounters = (Encounters){.kind=STREET_JIG,.lead=MAN_RAY};
    // Either beat can coincide with the widest spread of the idle arms.
    // Check both gloves against the adjacent cells at each peak.
    for (int beat = 18; beat <= 30; beat += 12) {
        game.encounters.left = JIG_TICKS-beat;
        CHECK(street_reaction(&game,MAN_RAY));
        for (int f = 0; f < r.clips[0].count; ++f) {
            RigMatrix pose[48];
            rig_sample(&r,0,f,pose);
            rig_mood(&game,MAN_RAY,&r,pose);
            for (int i = 0; i < r.vertices; ++i) {
                const RigVertex *v = r.points+i;
                float x = 0, y = 0;
                for (int j = 0; j < 4; ++j)
                    for (int k = 0; k < 4; ++k) {
                        x += pose[v->joints[j]].m[0][k]*v->local[j][k];
                        y += pose[v->joints[j]].m[1][k]*v->local[j][k];
                    }
                float scale = 10.4f*MAN_RAY_STAGE;
                CHECK(fabsf(x)*scale < 72 && y*scale < 120 && y*scale > -24);
            }
        }
    }
    rig_free(&r);
}

static void check_allowance(int who)
{
    bool pearl = who == PEARL;
    RigData r;
    CHECK(rig_load(&r,pearl ? "assets/desktop/rigs/pearl.rig" : "assets/desktop/rigs/krabs.rig"));
    int head = rig_joint(&r,"BN_HEAD"), eye = rig_joint(&r,pearl ? "BN_EYES_OPEN" : "BN_EYEOPEN");
    int tip = pearl ? 0 : 128;
    int foot = rig_joint(&r,"BN_KNEE_L");
    CHECK(head >= 0 && eye >= 0 && foot >= 0 && tip < r.vertices);
    CHECK(r.points[tip].joints[0] == rig_joint(&r,pearl ? "BN_ELBOW_R" : "BN_WRIST_R"));
    for (int line = 0; line < ALLOWANCE_LINES; ++line) {
        int talking = 0, closed = 0;
        float low = INFINITY, high = -INFINITY;
        for (int tick = 0; tick < 6*SIM_HZ; ++tick) {
            RigMatrix pose[48], idle[48];
            float f = tick+.5f;
            AllowanceFace face = rig_allowance(&r,pose,who,line,f);
            rig_sample(&r,0,f,idle);
            CHECK(!memcmp(&pose[foot],&idle[foot],sizeof pose[foot]));
            if (tick >= 75) {
                CHECK(!face.open); // No repeating speech while waiting for Next.
                if (line == ALLOWANCE_LINES-1) CHECK(face.grin == !pearl);
                continue;
            }
            talking += face.open > .65f;
            closed += pose[eye].m[2][3] < pose[head].m[2][3];
            // Check the posed silhouette against the neighboring sheet cells.
            for (int v = 0; v < r.vertices; ++v) {
                const RigVertex *p = &r.points[v];
                Vector2 pos = {0};
                for (int j = 0; j < 4; ++j)
                    for (int k = 0; k < 4; ++k) {
                        pos.x += pose[p->joints[j]].m[0][k]*p->local[j][k];
                        pos.y += pose[p->joints[j]].m[1][k]*p->local[j][k];
                    }
                float scale = pearl ? 10.4f : 8.2f;
                CHECK(fabsf(pos.x)*scale < 72 && pos.y*scale < 119 && pos.y*scale > -23);
                if (v == tip) {
                    low = fminf(low,pos.y);
                    high = fmaxf(high,pos.y);
                }
            }
        }
        CHECK((talking > 0) == (pearl == !(line%2)));
        CHECK(closed > 0 && closed < 8);
        CHECK(high-low > .5f); // Even the listener gestures with a fin or claw.
    }
    rig_free(&r);
}

static void check_clocks(void)
{
    setup(&game);
    setup(&other);
    game.fast = true;
    game.day.lots[PATRICK_LOT] = (Cell){-1,-1};
    game.day.visits[DAVE] = VISIT_TICKS;
    game.walkers[SPONGEBOB].phase = ENTER_HOUSE;
    game.day.wishes[KRABS].wait = SIM_HZ;
    mood_step(&game,0);
    CHECK(!game.moods[SQUIDWARD].random);
    mood_step(&game,70*SIM_HZ);
    for (int t = 0; t < 70*SIM_HZ; ++t) mood_step(&other,1);
    Mood a = game.moods[SQUIDWARD], b = other.moods[SQUIDWARD];
    CHECK(a.face == b.face && a.left == b.left && a.random == b.random);
    CHECK(!game.moods[PATRICK].random && !game.moods[DAVE].hungry_ticks);
    CHECK(!game.moods[SPONGEBOB].hungry_ticks && !game.moods[KRABS].hungry_ticks);
    game.day.visits[DAVE] = 0;
    mood_step(&game,SIM_HZ);
    game.walkers[DAVE].phase = EXIT_HOUSE;
    mood_step(&game,SIM_HZ);
    CHECK(game.moods[DAVE].hungry_ticks == SIM_HZ);
}

static void check_meal(int who, int patience)
{
    setup(&game);
    mood_step(&game,patience*SIM_HZ);
    Mood *m = &game.moods[who];
    CHECK(m->face == FACE_ANNOYED);
    Wish *wish = &game.day.wishes[who];
    game.day.kitchen.stock[wish->food] = 1;
    CHECK(day_deliver(&game.day,who,wish->served,NULL));
    game.meals[who].left = MEAL_TICKS;
    game.pressed = true;
    for (int t = 1; t <= MEAL_TICKS; ++t) {
        mood_step(&game,1);
        walk_step(&game,1);
        if (who == SQUIDWARD && t < MEAL_TICKS-SIM_HZ/2) CHECK(m->face != FACE_HAPPY);
    }
    CHECK(!game.meals[who].left && !m->hungry_ticks && m->face == FACE_HAPPY);
    if (who == SQUIDWARD) {
        CHECK(game.clarinet_left == CLARINET_TICKS);
        mood_step(&game,SIM_HZ/2);
        CHECK(m->face != FACE_HAPPY && !m->hungry_ticks);
    } else {
        mood_step(&game,2*SIM_HZ);
        CHECK(m->face == FACE_HAPPY && !m->hungry_ticks);
    }
    wish->wait = 0;
    mood_step(&game,24*SIM_HZ);
    CHECK(m->face != FACE_ANNOYED && m->hungry_ticks == 24*SIM_HZ);
}

int main(void)
{
    check_variety();
    check_squidward_moods();
    check_squidward_rig();
    check_pearl_blink();
    check_gene_gesture();
    check_man_ray_jig();
    check_allowance(PEARL);
    check_allowance(KRABS);
    check_clocks();
    check_meal(SQUIDWARD,25);
    check_meal(SANDY,40);
    check_meal(JUDY,48);
    check_meal(HARRY,30);
    check_meal(PLANKTON,27);
    check_meal(LARRY,42);
    check_meal(PUFF,32);
    check_meal(PEARL,34);
    check_meal(GENE,29);
    check_meal(MAN_RAY,26);
    return 0;
}
