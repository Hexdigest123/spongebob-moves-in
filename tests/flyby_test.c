/* HEX-94: a ghost ship's visit without its pictures: the course, whom the captain
 * picks, and the fright. */
#include "render/flyby.h"
#include "core/day_codec.h"
#include "core/drops.h"
#include "core/level.h"
#include "editor.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { PACE = 20, ROW = 20 };

static Game g;
static Game far;
static Flyby f;

// Send somebody down a street, from this column towards +x.
static void walk(int who, int x)
{
    Walker *w = &g.walkers[who];
    *w = (Walker){.cell={x,ROW},.position={x,ROW},.duration=PACE,.remaining=30};
    for (int i = 0; i < 30; ++i) w->route[29-i] = (Cell){x+1+i,ROW};
    g.day.visits[who] = 0;
}

// Only SpongeBob is out.
static void setup(void)
{
    g = (Game){.mode=STORY,.drag_food=-1};
    day_init(&g.day);
    for (int lot = 0; lot < LOT_COUNT; ++lot) g.day.lots[lot] = (Cell){2,2};
    for (int i = 0; i < RESIDENT_COUNT; ++i) g.day.visits[i] = VISIT_TICKS;
    walk(SPONGEBOB,4);
    f = (Flyby){.who=-1};
}

static void step(void)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        Walker *w = &g.walkers[i];
        if (!w->remaining || flyby_holds(&f,i)) continue;
        Cell to = w->route[w->remaining-1];
        float t = (float)++w->elapsed/w->duration;
        w->position = (Vector2){w->cell.x+t*(to.x-w->cell.x),w->cell.y+t*(to.y-w->cell.y)};
        if (w->elapsed < w->duration) continue;
        w->elapsed = 0;
        w->cell = to;
        --w->remaining;
    }
    flyby_step(&f,&g);
}

static void run_to(int ticks) { while (f.ticks < ticks) step(); }

static bool near(float a, float b) { return fabsf(a-b) < .01f; }

static Vector2 on_street(Flight s)
{
    Vector2 p = project(s.at.x,s.at.y);
    return (Vector2){p.x,p.y-s.height};
}

static Vector2 moved(Flight from, Flight to)
{
    Vector2 p = on_street(from), q = on_street(to);
    return (Vector2){q.x-p.x,q.y-p.y};
}

static void choice(void)
{
    for (unsigned seed = 0; seed < 8; ++seed) {
        setup();
        CHECK(flyby_start(&f,&g,seed));
        CHECK(f.ticks == 1 && f.who == SPONGEBOB && f.left == (seed & 1));
        // It goes to where he'll be, not to where he was.
        run_to(FLYBY_HUSH);
        CHECK(near(g.walkers[SPONGEBOB].position.x,4+(FLYBY_HUSH-1.f)/PACE));
        CHECK(f.act && f.who == SPONGEBOB && flyby_holds(&f,SPONGEBOB));
        Flight s = flyby_ship(&f,0);
        CHECK(hypotf(s.at.x-f.spot.x,s.at.y-f.spot.y) < 7);
    }

    setup();
    g.day.visits[SPONGEBOB] = VISIT_TICKS;
    CHECK(!flyby_start(&f,&g,0) && !f.ticks);
    setup();
    g.day.work[SPONGEBOB].phase = WORK_GOING;
    CHECK(!flyby_start(&f,&g,0));
    setup();
    g.receiving[SPONGEBOB].left = 5;
    CHECK(!flyby_start(&f,&g,0));
    setup();
    g.day.visits[SPONGEBOB] = -1;
    CHECK(!street_stroller(&g,SPONGEBOB));
    setup();
    g.day.school.members = 1<<SPONGEBOB;
    CHECK(!street_stroller(&g,SPONGEBOB));
    setup();
    g.lagoon_walker = SPONGEBOB+1;
    CHECK(!street_stroller(&g,SPONGEBOB));
    setup();
    g.day.critic.phase = CRITIC_LOOKING;
    g.day.gene_joined = 1;
    walk(GENE,4);
    CHECK(!street_stroller(&g,GENE));
    setup();
    g.startled[SPONGEBOB] = 1;
    CHECK(!street_stroller(&g,SPONGEBOB));
    flyby_tick(&g);
    CHECK(street_stroller(&g,SPONGEBOB));
    setup();
    g.encounters = (Encounters){.kind=STREET_JIG,.left=JIG_TICKS,.lead=SPONGEBOB};
    CHECK(encounter_holds(&g,SPONGEBOB) && !flyby_start(&f,&g,0));

    // A house hides the end of his way, but not where he is now.
    setup();
    g.town.count = 1;
    g.town.objects[0] = (Object){PINEAPPLE,16,ROW+2};
    CHECK(!walk_obscured(&g.town,project(4,ROW)) && walk_obscured(&g.town,project(15,ROW)));
    CHECK(!flyby_start(&f,&g,0));
}

static void visit(bool left)
{
    setup();
    flyby_send(&f,&g,SPONGEBOB,left);
    Flight ship = flyby_ship(&f,0), reward;
    Captain captain = flyby_captain(&f,0);
    Fright fright, first = {.frame=1}, last = {0};
    CHECK(near(ship.fade,0));
    int held = 0, dropped = 0, seen = 0;
    Walker before = {0};
    Vector2 speed = {0};
    for (int t = 1; t < FLYBY_TICKS; ++t) {
        CHECK(f.ticks == t);
        // Only straight along a street, never back, and in small steps.
        for (int i = 1; i <= 4; ++i) {
            Flight s = flyby_ship(&f,i*.25f);
            Captain c = flyby_captain(&f,i*.25f);
            CHECK(left ? near(s.at.x,ship.at.x) && s.at.y > ship.at.y : near(s.at.y,ship.at.y) && s.at.x > ship.at.x);
            Vector2 v = moved(ship,s);
            CHECK(s.left == left && s.height > 120 && s.height < 160 && hypotf(v.x,v.y) < 3 && s.path > ship.path);
            // The captain is quick, but he never jerks or stops dead.
            if (c.flight.fade > .01f && captain.flight.fade > .01f) {
                v = moved(captain.flight,c.flight);
                CHECK(!seen++ || hypotf(v.x-speed.x,v.y-speed.y) < .8f);
                CHECK(fabsf(c.size-captain.size) < .08f && c.flight.height > -1);
                CHECK(c.size > .8f && c.size < 1.7f && c.stretch > .7f && c.stretch < 1.4f);
                speed = v;
            }
            ship = s;
            captain = c;
        }
        if (flyby_fright(&f,SPONGEBOB,0,&fright)) {
            if (!held++) first = fright;
            CHECK(fabsf(fright.hop) < 60 && fright.stretch > .6f && fright.stretch < 1.4f);
            flyby_fright(&f,SPONGEBOB,1,&last);
        }
        CHECK(!flyby_fright(&f,PATRICK,0,&fright));
        if (flyby_reward(&f,1,&reward)) ++dropped;
        else CHECK(!dropped);
        step();
        if (t+1 == FLYBY_RELEASE-1) CHECK(near(g.walkers[SPONGEBOB].position.x,f.spot.x));
        if (t+1 == FLYBY_HUSH) before = g.walkers[SPONGEBOB];
        if (t+1 == FLYBY_RELEASE) CHECK(!memcmp(&before,&g.walkers[SPONGEBOB],sizeof before)); // Mid-stride.
    }
    CHECK(seen > 4*(FLYBY_ABOARD-FLYBY_DIVE) && held == FLYBY_RELEASE-FLYBY_HUSH);
    CHECK(near(first.hop,0) && near(first.stretch,1) && near(first.tilt,0) && near(first.shiver,0) &&
          near(first.arms,0) && near(first.kick,0) && !first.scared);
    CHECK(near(last.hop,0) && near(last.stretch,1) && near(last.tilt,0) && near(last.shiver,0) &&
          near(last.arms,0) && near(last.kick,0) && !last.scared);
    // It lies in front of the place, and stays.
    CHECK(dropped == FLYBY_TICKS-(FLYBY_BOO+7) && near(reward.height,0) && near(reward.path,1));
    CHECK(hypotf(reward.at.x-f.spot.x,reward.at.y-f.spot.y) < 1);
    CHECK(flyby_ship(&f,1).fade < .01f);
    CHECK(g.walkers[SPONGEBOB].position.x > f.spot.x+2); // He walked on.
    CHECK(f.ticks == FLYBY_TICKS);
    step();
    CHECK(!f.ticks && f.who == -1 && !f.act);
}

static void changes(void)
{
    // Work comes first, even in the middle of it. The captain still goes home.
    setup();
    flyby_send(&f,&g,SPONGEBOB,false);
    run_to(FLYBY_BOO+5);
    CHECK(flyby_holds(&f,SPONGEBOB));
    g.day.work[SPONGEBOB].phase = WORK_GOING;
    step();
    Fright fright;
    CHECK(f.who == -1 && !flyby_holds(&f,SPONGEBOB) && !flyby_fright(&f,SPONGEBOB,0,&fright));
    CHECK(f.act && flyby_captain(&f,0).flight.fade > .9f);
    run_to(FLYBY_TICKS);
    CHECK(flyby_captain(&f,0).flight.fade == 0);

    // The one it came for went home. Never switch to a bystander.
    setup();
    flyby_send(&f,&g,SPONGEBOB,false);
    walk(PATRICK,2);
    run_to(FLYBY_LOOK-1);
    g.day.visits[SPONGEBOB] = VISIT_TICKS;
    step();
    CHECK(!f.act && f.who == -1);

    // Or nobody is: it just sails past.
    setup();
    flyby_send(&f,&g,SPONGEBOB,false);
    g.day.visits[SPONGEBOB] = VISIT_TICKS;
    Flight reward;
    for (int t = 1; t < FLYBY_TICKS; ++t) {
        step();
        CHECK(!f.act && flyby_captain(&f,.5f).flight.fade == 0 && !flyby_reward(&f,.5f,&reward));
    }
}

// Bots have no arms and Neptune has no legs, so models may leave out joints.
static void poses(void)
{
    static const char *const names[] = {"spongebob","squidward","plankton","toasterbot","neptune","pearl"};
    for (unsigned i = 0; i < sizeof names/sizeof *names; ++i) {
        RigData r;
        char path[128];
        snprintf(path,sizeof path,"assets/desktop/rigs/%s.rig",names[i]);
        CHECK(rig_load(&r,path));
        RigMatrix calm[48], pose[48];
        rig_sample(&r,0,0,calm);
        size_t size = (size_t)r.bones*sizeof *pose;
        memcpy(pose,calm,size);
        flyby_pose(&r,pose,&(Fright){.stretch=1});
        for (int b = 0; b < r.bones; ++b)
            for (int k = 0; k < 12; ++k) CHECK(near(pose[b].m[k/4][k%4],calm[b].m[k/4][k%4]));
        flyby_pose(&r,pose,&(Fright){.frame=9,.stretch=1.1f,.tilt=.1f,.arms=1,.kick=1,.scared=true});
        CHECK(memcmp(pose,calm,size));
        for (int b = 0; b < r.bones; ++b)
            for (int k = 0; k < 12; ++k) CHECK(isfinite(pose[b].m[k/4][k%4]));
        rig_free(&r);
    }
}

// Vary both the layout and the walks. Use normal movement, including
// shoulder passes and replanning, instead of the straight path above.
static void neighborhood(unsigned seed, bool trio)
{
    game_init(&g);
    g.mode = STORY;
    g.walk_seed = seed;
    FirstDay *d = &g.day;
    day_init(d);
    d->kitchen.coins = 50000;
    CHECK(day_town(d,&g.town) && day_build(d,&g.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.stock[BURGER] = 4;
    CHECK(day_build(d,&g.town,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&g.town,(Object){BAKERY,20,9}));
    if (!trio) {
        d->sectors = 0xffff;
        CHECK(day_clear(d,(Cell){26,9},0));
        int n = 1+seed%2;
        for (int i = 0; i < n; ++i) {
            int kind = i ? MOAI : ROCK_HOME;
            for (int j = 0; j < TOWN_SIZE*TOWN_SIZE; ++j) {
                unsigned k = (seed+j*17)%(TOWN_SIZE*TOWN_SIZE);
                Object o = {kind,k%TOWN_SIZE,k/TOWN_SIZE};
                if (day_check(d,&g.town,o,-1) != PLACE_OK) continue;
                CHECK(day_build(d,&g.town,o));
                break;
            }
        }
        CHECK(day_population(d) == 3+n);
        if (seed & 2) {
            CHECK(day_work_start(d,DAVE));
            CHECK(day_start(d,job_slot(FARM,0),TOMATO));
        }
    }
    story_neighbors(&g);
    g.sky_ticks = DAYLIGHT_TICKS+30*SIM_HZ;
    g.uptime_ms = INT64_C(5000000000);
    d->saved_at = (int64_t)(seed%100000+1)*SKY_TICKS+g.sky_ticks;
    g.fast = d->saved_fast = seed & 1;
    CHECK(day_valid(d));
}

static void schedule(void)
{
    neighborhood(37,true);
    flyby_resume(&g);
    CHECK(!g.last_ship);
    animate_steps(&g,60);
    CHECK(!g.flyby.ticks);
    neighborhood(37,false);
    CHECK(ship_captain(&g) == DUTCHMAN);
    int night = g.sky_ticks;
    g.sky_ticks = DAYLIGHT_TICKS-1;
    animate_steps(&g,2);
    CHECK(!g.flyby.ticks);
    g.sky_ticks = night;
    g.panel = TALK_PANEL;
    animate_steps(&g,2);
    g.panel = NO_PANEL;
    g.tool = ROADS;
    animate_steps(&g,2);
    g.tool = BROWSE;
    g.replay = 1;
    animate_steps(&g,2);
    g.replay = 0;
    CHECK(!g.flyby.ticks);
    animate_steps(&g,1);
    CHECK(g.flyby.ticks == 1 && g.last_ship == g.day.saved_at && !street_stroller(&g,g.flyby.who));
    int64_t first = g.last_ship;
    g.sky_ticks = 0;
    animate_steps(&g,FLYBY_TICKS);
    CHECK(!g.flyby.ticks && !drop_count(&g.day));
    g.sky_ticks = night;
    g.day.saved_at = first-SKY_TICKS;
    animate_steps(&g,60);
    g.day.saved_at = first;
    animate_steps(&g,60);
    CHECK(!g.flyby.ticks && g.last_ship == first);
    g.day.saved_at = first+SKY_TICKS;
    g.uptime_ms += 479999;
    animate_steps(&g,60);
    CHECK(!g.flyby.ticks); // Different night, less than eight minutes.
    ++g.uptime_ms;
    animate_steps(&g,60);
    CHECK(g.flyby.ticks);
}

// Only the cue is camera-dependent. Moving the view back mid-beat can't
// play it again. The test only reads the event, never opens an audio device.
static void cues(void)
{
    setup();
    flyby_send(&g.flyby,&g,SPONGEBOB,false);
    g.sky_ticks = DAYLIGHT_TICKS;
    g.day.saved_at = g.last_ship = g.sky_ticks;
    g.camera = (TownCamera){project(80,80),ZOOM_HOME};
    while (g.flyby.ticks < FLYBY_DIVE) flyby_tick(&g);
    encounter_step(&g,1);
    CHECK(g.encounters.cue == CUE_SWOOP && g.encounters.cue_offscreen);
    g.camera.center = project(g.flyby.spot.x,g.flyby.spot.y);
    flyby_tick(&g);
    encounter_step(&g,1);
    CHECK(g.encounters.cue_offscreen);
    while (g.flyby.ticks < FLYBY_BOO+21) flyby_tick(&g);
    encounter_step(&g,1);
    CHECK(g.encounters.cue == CUE_DROP && !g.encounters.cue_offscreen);
}

static void abort_dive(void)
{
    for (int i = 0; i < 6; ++i) {
        setup();
        flyby_send(&g.flyby,&g,SPONGEBOB,false);
        g.sky_ticks = DAYLIGHT_TICKS;
        g.day.saved_at = g.last_ship = g.sky_ticks;
        while (g.flyby.ticks < FLYBY_BOO-1) flyby_tick(&g);
        CHECK(flyby_holds(&g.flyby,SPONGEBOB));
        switch (i) {
        case 0: g.meals[SPONGEBOB].left = 5; break;
        case 1: g.day.work[SPONGEBOB].phase = WORK_GOING; break;
        case 2: g.sky_ticks = 0; break;
        case 3: g.panel = PRODUCTION_PANEL; break;
        case 4: g.day.sectors = 0; break;
        case 5: encounter_greet(&g,SPONGEBOB); break;
        }
        flyby_tick(&g);
        CHECK(g.flyby.returning && g.flyby.who < 0 && !g.flyby.drop && !drop_count(&g.day));
        Flight reward;
        while (g.flyby.ticks) {
            CHECK(!flyby_holds(&g.flyby,SPONGEBOB) && !flyby_reward(&g.flyby,0,&reward));
            flyby_tick(&g);
        }
        CHECK(!drop_count(&g.day) && !g.startled[SPONGEBOB]);
    }
}

static void speed(void)
{
    // At 20x Dave finishes sightseeing during the visit; at 1x he is
    // still working. Compare both to the same timers with no encounter.
    for (unsigned seed = 3; seed < 100; seed += 4) {
        neighborhood(seed,false);
        far = g;
        g.fast = g.day.saved_fast = false;
        FirstDay slow = g.day, fast = far.day;
        for (int i = 0; i <= FLYBY_TICKS; ++i) {
            animate_steps(&g,1);
            animate_steps(&far,1);
            CHECK(g.flyby.ticks == far.flyby.ticks && g.flyby.who == far.flyby.who);
            day_advance(&g.day,1,g.fast);
            day_advance(&far.day,1,far.fast);
            day_advance(&slow,1,false);
            day_advance(&fast,1,true);
            ++g.day.saved_at;
            ++far.day.saved_at;
        }
        CHECK(!memcmp(&g.day.work,&slow.work,sizeof slow.work));
        CHECK(!memcmp(&far.day.work,&fast.work,sizeof fast.work));
        CHECK(!memcmp(&g.day.kitchen,&slow.kitchen,sizeof slow.kitchen));
        CHECK(!memcmp(&far.day.kitchen,&fast.kitchen,sizeof fast.kitchen));
        CHECK(!memcmp(g.day.wishes,slow.wishes,sizeof slow.wishes));
        CHECK(!memcmp(far.day.wishes,fast.wishes,sizeof fast.wishes));
        CHECK(!memcmp(g.day.drops,far.day.drops,sizeof g.day.drops));
        CHECK(g.day.work[DAVE].phase == WORK_OUTSIDE && far.day.work[DAVE].phase == WORK_READY);
        if (drop_count(&g.day)) return;
    }
    CHECK(false);
}

static void replay_checkpoint(void)
{
    uint8_t bytes[DAY_SAVE_BYTES];
    FirstDay back;
    size_t size = day_encode(&g.day,bytes);
    CHECK(size && day_decode(&back,bytes,size));
    game_init(&far);
    far.day = back;
    far.mode = STORY;
    far.sky_ticks = g.sky_ticks;
    CHECK(day_town(&far.day,&far.town));
    story_neighbors(&far);
    flyby_resume(&far);
    int id = g.flyby.drop;
    if (id) {
        CHECK(drop_slot(&back,id) >= 0 && drop_claim(&far.day,NULL,id,NULL));
        size = day_encode(&far.day,bytes);
        CHECK(size && day_decode(&far.day,bytes,size) && !drop_claim(&far.day,NULL,id,NULL));
        flyby_resume(&far);
    }
    far.day.saved_at -= 2*SIM_HZ;
    animate_steps(&far,90);
    far.day.saved_at += 5*SIM_HZ;
    animate_steps(&far,90);
    CHECK(!far.flyby.ticks && !drop_count(&far.day));
}

static void visits(void)
{
    unsigned seed = 1153;
    int completed = 0, resumed = 0;
    for (int i = 0; i < 1000; ++i) {
        seed = seed*1664525u+1013904223u;
        neighborhood(seed,false);
        far = g;
        far.camera = (TownCamera){project(75,-30),ZOOM_MIN};
        g.camera = (TownCamera){project(18,18),ZOOM_MAX};
        g.clock.remainder = .8;
        far.clock.remainder = .2;
        for (int j = 0; j < 5*SIM_HZ && !g.flyby.ticks; ++j) {
            animate_steps(&g,1);
            animate_steps(&far,1);
        }
        int who = g.flyby.who;
        CHECK(g.flyby.ticks && who >= 0 && far.flyby.who == who);
        CHECK(!(seed & 2) || who != DAVE);
        FirstDay before = g.day;
        Walker held = {0};
        bool stopped = false;
        for (int t = 1; t <= FLYBY_TICKS; ++t) {
            CHECK(g.flyby.ticks == t && (g.flyby.who < 0 || g.flyby.who == who));
            if (t == FLYBY_HUSH && flyby_holds(&g.flyby,who)) {
                held = g.walkers[who];
                stopped = true;
            }
            if (t == FLYBY_RELEASE && stopped && g.flyby.drop) {
                CHECK(!memcmp(&held,&g.walkers[who],sizeof held));
                CHECK(g.startled[who] && !street_stroller(&g,who));
            }
            if (t == FLYBY_BOO) {
                Flyby paused = g.flyby;
                animate_steps(&g,0);
                CHECK(!memcmp(&paused,&g.flyby,sizeof paused));
            }
            ++g.day.saved_at;
            animate_steps(&g,1);
            if (t%5 == 0) {
                far.day.saved_at += 5;
                animate_steps(&far,5);
                CHECK(far.flyby.who == g.flyby.who && far.flyby.drop == g.flyby.drop);
            }
        }
        CHECK(!g.flyby.ticks && !far.flyby.ticks && day_valid(&g.day));
        CHECK(!memcmp(g.walkers,far.walkers,sizeof g.walkers));
        CHECK(!memcmp(&g.day,&far.day,sizeof g.day));
        CHECK(!memcmp(before.wishes,g.day.wishes,sizeof before.wishes));
        CHECK(!memcmp(before.work,g.day.work,sizeof before.work));
        CHECK(!memcmp(&before.kitchen,&g.day.kitchen,sizeof before.kitchen));
        if (!drop_count(&g.day)) continue;
        CHECK(stopped && drop_count(&g.day) == 1);
        ++completed;
        if (memcmp(&held,&g.walkers[who],sizeof held)) ++resumed;
        if (completed == 1) {
            neighborhood(seed,false);
            for (int j = 0; j < 5*SIM_HZ && !g.flyby.ticks; ++j) animate_steps(&g,1);
            CHECK(g.flyby.ticks);
            for (int t = 1; t <= FLYBY_TICKS; ++t) {
                if (t == 1 || t == FLYBY_DIVE || t == FLYBY_BOO-1 || t == FLYBY_BOO ||
                    t == FLYBY_BOO+14 || t == FLYBY_RELEASE || t == FLYBY_TICKS) replay_checkpoint();
                animate_steps(&g,1);
            }
        }
    }
    printf("1,000 visits: %d completed, %d interrupted, %d resumed\n",completed,1000-completed,resumed);
    CHECK(completed > 500 && resumed == completed);
}

int main(void)
{
    choice();
    visit(false);
    visit(true);
    changes();
    poses();
    schedule();
    cues();
    abort_dive();
    speed();
    visits();
    puts("flyby: choice, course, fright and reward passed");
    return 0;
}
