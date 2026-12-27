/* HEX-94: a ghost ship's visit without its pictures: the course, whom the captain
 * picks, and the fright. Nothing in the game calls this yet. */
#include "render/flyby.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { PACE = 20, ROW = 20 };

static Game g;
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

    // The one it came for went home. Somebody else is close enough.
    setup();
    flyby_send(&f,&g,SPONGEBOB,false);
    walk(PATRICK,2);
    run_to(FLYBY_LOOK-1);
    g.day.visits[SPONGEBOB] = VISIT_TICKS;
    step();
    CHECK(f.act && f.who == PATRICK);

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

int main(void)
{
    choice();
    visit(false);
    visit(true);
    changes();
    poses();
    puts("flyby: choice, course, fright and reward passed");
    return 0;
}
