/* HEX-339: Old Man Jenkins only holds up what the player sees of the traffic.
 * An empty street shows short roads, dead ends, the line and the way past him.
 * Long runs in two towns look for anybody in the boat or left behind, and one
 * scene is cut short in every way. camera_sim_test compares a town with and
 * without him at every tick. No window, devices or wall-clock time. */
#include "editor.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/quests.h"
#include "render/homes.h"
#include "render/outfit_art.h"
#include "ui/widgets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { MINUTE = 60*SIM_HZ, LEAVE = SIM_HZ, BACK = 31*SIM_HZ, DUE = 5*MINUTE/10 };
static Game game, saved, other;
static const Jenkins *const jenkins = &game.jenkins;

/* ---- rules that hold at every tick ----------------------------------------- */

static struct {
    Vector2 before[RESIDENT_COUNT];
    bool followed[RESIDENT_COUNT], behind[RESIDENT_COUNT];
    int late;                       // Ticks since he left.
    int scenes, most, passed, fish; // What there was to see.
    JenkinsPhase phase;
} seen;

static bool driving(void)
{
    return jenkins->phase == JENKINS_ARRIVING || jenkins->phase == JENKINS_DRIVING;
}

// Cells ahead of him and to his right.
static Vector2 beside(Vector2 p)
{
    Cell d = jenkins->dir;
    float x = p.x-jenkins->from.x-jenkins->at*d.x, y = p.y-jenkins->from.y-jenkins->at*d.y;
    return (Vector2){x*d.x+y*d.y,y*d.x-x*d.y};
}

static void outside(Vector2 p)
{
    Vector2 b = beside(p);
    CHECK(fabsf(b.x) > 1.2f || fabsf(b.y) > .6f);
}

static bool at_home(void)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        Vector2 a = resident_position(&game,i), b = game.walkers[i].position;
        if (a.x != b.x || a.y != b.y) return false;
    }
    return !jenkins->count;
}

static bool popping(Vector2 p)
{
    for (int i = 0; i < JENKINS_PUFFS; ++i) {
        Vector2 q = jenkins->puffs[i].at;
        if (jenkins->puffs[i].left && hypotf(p.x-q.x,p.y-q.y) < .3f) return true;
    }
    return false;
}

static void begin(void)
{
    memset(&seen,0,sizeof seen);
    for (int i = 0; i < RESIDENT_COUNT; ++i) seen.before[i] = resident_position(&game,i);
}

static void check(int ticks)
{
    if (jenkins->phase == JENKINS_ARRIVING && seen.phase != JENKINS_ARRIVING) ++seen.scenes;
    seen.phase = jenkins->phase;
    int line = 0;
    for (int i = 0; i < jenkins->count; ++i) {
        const JenkinsFigure *f = &jenkins->figures[i];
        CHECK(!f->who != !f->fish && f->corners <= JENKINS_TRAIL && fabsf(f->side) <= 1);
        if (critic_busy(&game.day,f->who-1))
            CHECK(critic_walking(&game.day,GENE) && !f->errand && f->place < 0 && !f->wait);
        line += f->place >= 0 && f->wait > 0;
        seen.fish += f->fish && f->place >= 0;
        if (!f->who || !f->lane) continue;
        bool behind = beside(f->at).x < 0;
        seen.passed += seen.behind[f->who-1] && !behind;
        seen.behind[f->who-1] = behind;
    }
    CHECK(line <= JENKINS_QUEUE);
    if (line > seen.most) seen.most = line;
    if (jenkins->phase && game.winter.visitor) outside(game.winter.position); // Including the fade.
    if (driving()) {
        CHECK(!game.encounters.left && jenkins->at < jenkins->length-1.5f);
        for (int i = 0; i < RESIDENT_COUNT; ++i)
            if (resident_available(&game,i)) outside(resident_position(&game,i));
        for (size_t i = 0; i < city_home_count(game.city); ++i) {
            const CityHome *h = city_home(game.city,i);
            if (!h->construction && (h->phase == HOUSE_STROLL || h->phase == HOUSE_RETURN))
                outside(fish_position(&game,h));
        }
    }
    // Nobody is left behind.
    seen.late = driving() ? 0 : seen.late+ticks;
    CHECK(seen.late <= BACK || at_home());
    // Nobody jumps, except out of one bubble and into another.
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        Vector2 a = seen.before[i], b = resident_position(&game,i);
        bool follows = jenkins_figure(&game,i) != NULL;
        if ((follows || seen.followed[i]) && resident_available(&game,i))
            CHECK(hypotf(a.x-b.x,a.y-b.y) < .2f*ticks || (popping(a) && popping(b)));
        seen.before[i] = b;
        seen.followed[i] = follows;
    }
}

/* ---- a street to ourselves ------------------------------------------------- */

static Cell start, dir;
static const struct { int who, lot; } crowd[] = {
    {SPONGEBOB,PINEAPPLE_LOT},{PATRICK,PATRICK_LOT},{SQUIDWARD,SQUIDWARD_LOT},
    {SANDY,SANDY_LOT},{PEARL,ANCHOR_LOT},{DAVE,DAVE_LOT},{GENE,CINEMA_LOT}
};
enum { CROWD = sizeof crowd/sizeof *crowd, CRITIC = CROWD-1 };

static Cell tile(int along, int side)
{
    return (Cell){start.x+along*dir.x-side*dir.y,start.y+along*dir.y+side*dir.x};
}

// One straight street across an empty town, and he's due.
static void pave(int way, int length)
{
    const Cell ways[] = {{1,0},{0,1},{-1,0},{0,-1}};
    dir = ways[way];
    start = (Cell){dir.x ? (dir.x > 0 ? 0 : TOWN_SIZE-1) : 17,dir.y ? (dir.y > 0 ? 0 : TOWN_SIZE-1) : 17};
    game = (Game){.mode=STORY,.drag_food=-1,.walk_seed=1357};
    day_init(&game.day);
    game.day.sectors = 0xffff;
    for (int i = 0; i < length; ++i) game.town.paths[tile(i,0).y][tile(i,0).x] = true;
    game.encounters = (Encounters){.random=1,.quiet=10*MINUTE};
    for (int i = 0; i < RESIDENT_COUNT; ++i) game.walkers[i].offsite = true;
    jenkins_reset(&game);
    CHECK(jenkins->next >= 4*MINUTE);
    game.jenkins.next = 0;
}

static void block(int along, int side)
{
    Cell c = tile(along,side);
    game.town.objects[game.town.count++] = (Object){BENCH,c.x,c.y};
}

static void send(int i, int from, int to)
{
    CHECK(i < CROWD);
    game.day.lots[crowd[i].lot] = (Cell){33,2+3*i}; // They have a home, far from the street.
    game.day.gene_joined = 1;
    Walker *w = &game.walkers[crowd[i].who];
    Cell c = tile(from,0);
    *w = (Walker){.cell=c,.position={c.x,c.y},.duration=20,.remaining=to-from};
    for (int k = from+1; k <= to; ++k) w->route[to-k] = tile(k,0);
    seen.before[crowd[i].who] = w->position; // Not a jump: they start over.
    seen.followed[crowd[i].who] = false;
    CHECK(resident_available(&game,crowd[i].who));
}

static void stand(int i, int along, int side)
{
    send(i,0,0);
    Walker *w = &game.walkers[crowd[i].who];
    w->cell = tile(along,side);
    w->position = seen.before[crowd[i].who] = (Vector2){w->cell.x,w->cell.y};
}

// Real steps, one cell after the other, without plans of their own.
static void march(void)
{
    for (int i = 0; i < CROWD; ++i) {
        Walker *w = &game.walkers[crowd[i].who];
        float *weight = &game.gait[crowd[i].who].weight;
        *weight = fmaxf(0,fminf(1,*weight+(w->remaining ? .22f : -.16f)));
        if (!w->remaining) continue;
        Cell to = w->route[w->remaining-1];
        float t = (float)++w->elapsed/w->duration;
        w->position = (Vector2){w->cell.x+t*(to.x-w->cell.x),w->cell.y+t*(to.y-w->cell.y)};
        if (w->elapsed < w->duration) continue;
        w->cell = to;
        w->elapsed = 0;
        --w->remaining;
    }
}

static void step(void)
{
    ++game.clock.ticks;
    march();
    jenkins_step(&game);
    check(1);
}

// He needs eight cells of open street, four cells ahead of somebody.
static void lengths(int way)
{
    for (int length = 10; length <= 13; ++length) {
        pave(way,length);
        game.jenkins.looks = DUE; // Any follower will do.
        begin();
        for (int t = 0; t < 2*MINUTE && !jenkins->phase; ++t) {
            if (!game.walkers[SPONGEBOB].remaining) send(0,0,length-1);
            step();
        }
        CHECK((length >= 12) == (jenkins->phase == JENKINS_ARRIVING));
        if (length >= 12) CHECK(jenkins->dir.x == dir.x && jenkins->dir.y == dir.y && jenkins->length >= 8);
    }
}

// He'd rather wait for a proper jam, and nobody wants to be stuck behind him.
static void patience(void)
{
    pave(0,20);
    begin();
    for (int t = 0; !jenkins->phase; ++t) {
        CHECK(t < 6*MINUTE);
        if (!game.walkers[SPONGEBOB].remaining) send(0,0,19);
        step();
        CHECK(!jenkins->phase || t >= 5*MINUTE);
    }
    pave(0,20);
    for (int i = -1; i <= 1; i += 2) for (int k = 0; k < 20; ++k) block(k,i);
    game.jenkins.looks = DUE;
    for (int t = 0; t < 2*MINUTE; ++t) {
        if (!game.walkers[SPONGEBOB].remaining) send(0,0,19);
        step();
        CHECK(!jenkins->phase); // No room to pass anywhere.
    }
}

// People walk up behind him, two cells apart. One stands and waits longest. Four
// pass him from the front, and a fifth makes him turn off.
static void line(int way, int people, int blocked)
{
    enum { STREET = 24, BEYOND = 35 }; // The street ends on open sand, and the walkers go on.
    pave(way,STREET);
    for (int k = 0; blocked && k < TOWN_SIZE; ++k) block(k,blocked);
    for (int i = 0; i < people; ++i) {
        send(i,2*(people-1-i),BEYOND-i);
        game.moods[crowd[i].who].face = FACE_HAPPY;
    }
    game.jenkins.looks = DUE;
    begin();
    int order = 0, lane[CROWD] = {0}, longest = 0;
    for (int t = 0; t < 2*MINUTE; ++t) {
        step();
        for (int i = 0; i < people; ++i) {
            const JenkinsFigure *f = jenkins_figure(&game,crowd[i].who);
            if (f && f->wait > longest) longest = f->wait;
            CHECK(jenkins_annoys(&game,crowd[i].who) == (f && f->wait >= SIM_HZ));
            CHECK(resident_face(&game,crowd[i].who) == (f && f->wait >= SIM_HZ ? FACE_ANNOYED : FACE_HAPPY));
            if (!f || !f->lane || lane[i]) continue;
            lane[i] = f->lane;
            CHECK(order++ == i);
        }
    }
    CHECK(seen.scenes == 1 && !jenkins->phase && at_home());
    CHECK(jenkins->next >= 3*MINUTE);
    CHECK(seen.most == (people < JENKINS_QUEUE ? people : JENKINS_QUEUE));
    bool jam = people <= JENKINS_QUEUE;
    CHECK(longest < 15*SIM_HZ && (!jam || longest >= 4*SIM_HZ));
    CHECK(order == (jam ? people : 0));
    for (int i = 0; i < order; ++i) CHECK(lane[i] == (blocked < 0 ? 1 : -1)); // On his left if they can.
}

// A walker turns onto the road halfway along a full line. The last waiter
// already has time on the clock when the order changes.
static void cutting_in(int way)
{
    pave(way,24);
    for (int i = 0; i < JENKINS_QUEUE; ++i) send(i,6-2*i,35-i);
    game.jenkins.looks = DUE;
    begin();
    for (int t = 0; seen.most < JENKINS_QUEUE; ++t) {
        CHECK(t < 15*SIM_HZ);
        step();
    }
    const JenkinsFigure *last = jenkins_figure(&game,SANDY);
    CHECK(last && last->place == JENKINS_QUEUE-1 && last->wait);
    int from = (jenkins->from.x-start.x)*dir.x+(jenkins->from.y-start.y)*dir.y;
    send(JENKINS_QUEUE,from+(int)roundf(jenkins->at)-4,31);
    step(); // The newcomer is now tracked.
    CHECK(driving() && jenkins_figure(&game,PEARL));
    step(); // No tick with five waiting, even before anyone has pulled out.
    CHECK(jenkins->phase == JENKINS_LEAVING);
    for (int t = 0; t < BACK; ++t) step();
    CHECK(at_home());
}

// Whoever has a job to get to walks around him and the line at once. So does the
// critic, whose inspection has a record of its own.
static void hurry(int way, int i)
{
    int who = crowd[i].who;
    pave(way,24);
    send(0,4,35);
    send(i,0,34);
    if (i == CRITIC) game.day.critic.phase = CRITIC_GOING;
    else game.day.work[who].phase = WORK_GOING;
    game.jenkins.looks = DUE;
    begin();
    bool waited = false, passed = false;
    for (int t = 0; t < 2*MINUTE; ++t) {
        step();
        const JenkinsFigure *f = jenkins_figure(&game,who), *g = jenkins_figure(&game,SPONGEBOB);
        waited |= g && g->wait >= SIM_HZ;
        passed |= f && f->lane && g && g->place == 0;
        CHECK(!jenkins_annoys(&game,who));
        Vector2 a = resident_position(&game,who), b = game.walkers[who].position;
        CHECK(hypotf(a.x-b.x,a.y-b.y) < 1.6f); // The sidestep, and hardly any delay.
    }
    CHECK(waited && passed && at_home());
}

// Neighbors who stand around nearby are shown joining the line. Once past him
// they go back around the boat and the line, never through them.
static void visitors(int way)
{
    pave(way,24);
    send(0,0,35);
    stand(1,6,6); // One on either side of the street.
    stand(2,7,-4);
    game.jenkins.looks = DUE;
    begin();
    for (int t = 0; t < 2*MINUTE; ++t) {
        step();
        CHECK(!jenkins->stopped);
    }
    CHECK(seen.scenes == 1 && seen.most == 3 && seen.passed == 3 && !jenkins->phase && at_home());
}

// Patrick can reach the tail in three steps either way. He must come
// around behind SpongeBob rather than step into the line and double back.
static void side_street(int way)
{
    pave(way,24);
    send(0,0,35);
    stand(1,2,2);
    game.jenkins.looks = DUE;
    begin();
    Cell tail = tile(1,0);
    for (int t = 0; ; ++t) {
        CHECK(t < 4*SIM_HZ);
        step();
        const JenkinsFigure *f = jenkins_figure(&game,PATRICK);
        CHECK(f && f->errand);
        Vector2 p = resident_position(&game,PATRICK);
        if (beside(p).y >= .9f) continue;
        CHECK(fabsf((p.x-tail.x)*dir.x+(p.y-tail.y)*dir.y) < .1f);
        break;
    }
}

// Nobody asks the critic along on his way to the Krusty Krab. Once the player has
// sent him, he leaves the line, and nothing shifts him while he takes his notes.
static void inspection(int way)
{
    const JenkinsFigure *f;
    for (int sent = 0; sent <= 1; ++sent) {
        pave(way,24);
        send(0,0,35);
        stand(CRITIC,6,6);
        if (sent) game.day.critic.phase = CRITIC_GOING;
        game.jenkins.looks = DUE;
        begin();
        int called = 0;
        for (int t = 0; t < 2*MINUTE; ++t) {
            step();
            f = jenkins_figure(&game,GENE);
            if (sent) CHECK(!f);
            else if (called) {
                CHECK(!f || (!f->errand && f->place < 0));
                CHECK(t < called+15*SIM_HZ || !f);
            } else if (f && f->wait >= SIM_HZ) {
                game.day.critic.phase = CRITIC_GOING;
                called = t;
            }
        }
        CHECK(seen.scenes == 1 && !sent == !!called && !jenkins->phase && at_home());
    }
    for (int side = 0; side <= 1; ++side) {
        pave(way,24);
        send(0,0,35);
        stand(CRITIC,10,side);
        game.day.critic = (CriticVisit){.phase=CRITIC_LOOKING,.ticks=CRITIC_LOOK_TICKS};
        game.jenkins.looks = DUE;
        begin();
        float closest = 9;
        for (int t = 0; t < 2*MINUTE; ++t) {
            step();
            CHECK(!jenkins_figure(&game,GENE));
            if (driving()) closest = fminf(closest,fabsf(beside(game.walkers[GENE].position).x));
        }
        // Beside the street he drives past him. On it he turns off well before.
        CHECK(seen.scenes == 1 && (side ? closest < .1f : closest > 3 && closest < 4) && at_home());
    }
}

// Somebody stands right where he wants to go. He gives up, and they move on.
static void obstructed(int way)
{
    pave(way,24);
    for (int i = -1; i <= 1; i += 2) for (int k = 11; k < 16; ++k) block(k,i);
    send(0,0,35);
    send(1,13,13);
    game.jenkins.looks = DUE;
    begin();
    int stopped = 0;
    for (int t = 0; t < 2*MINUTE; ++t) {
        step();
        if (jenkins->stopped > stopped) stopped = jenkins->stopped;
    }
    CHECK(seen.scenes == 1 && stopped > 3*SIM_HZ && stopped < 6*SIM_HZ && !jenkins->phase && at_home());
}

static void empty_street(void)
{
    patience();
    for (int way = 0; way < 4; ++way) {
        lengths(way);
        for (int people = 1; people < CROWD; ++people) line(way,people,0);
        line(way,2,-1);
        line(way,2,1);
        cutting_in(way);
        hurry(way,1);
        hurry(way,CRITIC);
        visitors(way);
        side_street(way);
        inspection(way);
        obstructed(way);
    }
}

// Stan can cross the street even when Build holds the walkers. He must
// reach the same post on the same tick, with a full fade for the boat.
static void stan_crossing(void)
{
    for (int held = 0; held <= 1; ++held) {
        pave(0,16);
        game.jenkins = (Jenkins){.phase=JENKINS_DRIVING,.from=tile(0,0),.dir=dir,.length=16,.at=5};
        if (held) game.panel = BUILD_PANEL;
        stan_send(&game.winter,(Vector2){5,15},(Vector2){5,19},false);
        Winter alone = game.winter;
        int fade = 0;
        for (int t = 0; t < 180; ++t) {
            winter_step(&alone);
            winter_step(&game.winter);
            jenkins_step(&game);
            CHECK(!memcmp(&alone,&game.winter,sizeof alone));
            if (jenkins->phase) outside(game.winter.position);
            if (jenkins->phase == JENKINS_LEAVING) ++fade;
            if (held) CHECK(jenkins->at == 5);
        }
        CHECK(stan_ready(&game.winter) && fade == 15 && !jenkins->phase);
    }

    // A layout edit can start a new walk inside an existing fade.
    pave(0,16);
    game.jenkins = (Jenkins){.phase=JENKINS_DRIVING,.from=tile(0,0),.dir=dir,.length=16,.at=5};
    jenkins_layout_changed(&game);
    CHECK(jenkins->phase == JENKINS_LEAVING);
    stan_send(&game.winter,(Vector2){5,17},(Vector2){8,17},false);
    winter_step(&game.winter);
    jenkins_step(&game);
    CHECK(!jenkins->phase && jenkins->next >= 5*MINUTE && game.winter.position.x > 5);
}

/* ---- the real thing -------------------------------------------------------- */

static void place(int kind)
{
    for (int y = 1; y < TOWN_SIZE; ++y)
        for (int x = 1; x < TOWN_SIZE; ++x) {
            Object object = {kind,x,y};
            if (day_check(&game.day,&game.town,object,-1) != PLACE_OK) continue;
            CHECK(day_build(&game.day,&game.town,object));
            return;
        }
    CHECK(false);
}

// The two towns of camera_sim_test: 25 residents, and 36 homes in the west.
static void town(bool homes)
{
    Game *g = &game;
    FirstDay *d = &g->day;
    game_init(g);
    g->mode = STORY;
    g->walk_seed = 1357;
    day_init(d);
    d->random = 4173;
    CHECK(day_town(d,&g->town));
    CHECK(day_build(d,&g->town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 200000;
    d->kitchen.stock[BURGER] = 4;
    CHECK(day_build(d,&g->town,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&g->town,(Object){BAKERY,20,9}));
    d->sectors = 0xffff;
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&g->town,(Object){MOAI,10,16}));
    CHECK(day_build(d,&g->town,(Object){ROCK_HOME,15,21}));
    CHECK(day_build(d,&g->town,(Object){NET_STORE,12,6}));
    d->kitchen.xp = 754075;
    const int sites[] = {BOATING_SCHOOL,PUFF_HOME,MUSEUM,MARKET,JUICE_BAR,APPLE_TREE,LEMON_TREE,
                         LIME_TREE,ICE_CREAM,FLOWER_SHOP,FLOWER_POT,PERFUME_SHOP,JUDY_HOME,
                         HARRY_HOME,TREEDOME,POLICE_STATION,CHUM_BUCKET,CHUMINATOR,GOO_SIGN,
                         ANCHOR_HOME,CINEMA,JAIL,FRANK_HOME,MARTHA_HOME,TOMMY_HOME,
                         BILL_HOME,HAMMOCK};
    for (size_t i = 0; i < sizeof sites/sizeof sites[0]; ++i) place(sites[i]);
    d->wishes[SQUIDWARD].served = 2;
    for (int i = 0; i < QUEST_STEPS; ++i) CHECK(day_quest_claim(d,QUEST_STEPS*PEACE_AT_LAST+i,NULL));
    place(TOWER_HOME);
    d->chum_made = d->chum_served = d->wishes[PLANKTON].served = 1;
    d->lab_done = d->work_done[PLANKTON] = d->larry_met = 1;
    place(WORKSHOP);
    place(GYM);
    CHECK(day_welcome_neptune(d) && day_welcome_gene(d));
    d->police_welcome = d->workshop_welcome = d->pearl_line = 0;
    for (int i = 0; i < NEWCOMERS; ++i) d->newcomer_line[i] = LINES_DONE;
    if (homes) {
        CHECK(passport_claim(d,35,NULL));
        g->city = city_import(d,9981);
        CHECK(g->city && city_attach(g->city,d));
        for (int x = -1; x >= -4; --x) {
            CityQuote q;
            CHECK(city_quote(g->city,(Cell){x,1},&q) && city_purchase(g->city,q));
            for (int j = 0; j < DAY_EDGE*DAY_EDGE; ++j) {
                Cell c = {x*DAY_EDGE+j%DAY_EDGE,DAY_EDGE+j/DAY_EDGE};
                if (!city_obstacle(g->city,c)) continue;
                CHECK(city_clear(g->city,c,0));
                d->outer_cleared = true;
            }
            for (int j = 0; j < 9; ++j) {
                if (!city_work_slots(g->city,d)) city_houses_away(g->city,HOUSE_BUILD,false);
                CHECK(city_house_buy(g->city,&g->town,(Cell){x*DAY_EDGE+3*(j%3),DAY_EDGE+3*(j/3)},j%2));
            }
        }
        city_houses_away(g->city,HOUSE_BUILD,false);
        for (int x = -36; x < 10; ++x) city_pave(g->city,(Cell){x,14},true);
        for (int x = 0; x <= 10; ++x) day_road(d,&g->town,(Cell){x,14},true);
        for (int y = 12; y <= 14; ++y) day_road(d,&g->town,(Cell){10,y},true);
    }
    CHECK(day_valid(d) && day_population(d) == RESIDENT_COUNT);
    story_neighbors(g);
}

// Exercise the same tick boundary as the desktop loop.
static StreetFrame frame(int ticks)
{
    CHECK(sim_advance(&game.clock,(double)ticks/SIM_HZ,false) == ticks);
    season_live(&game,ticks,false);
    StreetFrame changes = story_street_step(&game,ticks);
    story_outfits(&game);
    return changes;
}

// Start each view from its own town, including a separate City attached to
// its own FirstDay. Inspect the active slots, including the last tick of work.
static void winter_clocks(void)
{
    for (int fast = 0; fast <= 1; ++fast) {
        for (int n = 1; n <= 5; n += 4) {
            town(true);
            FirstDay *d = &game.day;
            game.local_date = 20261201;
            game.fast = fast;
            game.sound.muted = n > 1;
            game.camera = (TownCamera){project(n > 1 ? 80 : 15,17),ZOOM_HOME};
            season_opened(&game);
            season_told(d);
            game.panel = SEASON_PANEL;
            CHECK(!walk_held(&game) && season_task_start(d,0));
            IndoorJob *work = season_errand(d,SPONGEBOB);
            CHECK(work == &d->season.jobs[0].job && work->ticks == 3600 && !d->work[SPONGEBOB].ticks);
            int slot = job_slot(recipes[TOAST].station,0);
            CHECK(day_start(d,slot,TOAST) && d->kitchen.jobs[slot].ticks == 900);
            for (int t = n; t <= 30; t += n) {
                frame(n);
                CHECK(work->ticks == 3600-t && d->kitchen.jobs[slot].ticks == 900-production_ticks(t,fast));
                CHECK(!jenkins_figure(&game,SPONGEBOB) && !resident_available(&game,SPONGEBOB));
            }
            CHECK(game.clock.ticks == 30 && game.winter.snow && day_valid(d));
            if (n == 1) {
                other.day = *d;
                other.jenkins = game.jenkins;
            } else {
                CHECK(!memcmp(&other.day,d,sizeof *d));
                CHECK(!memcmp(&other.jenkins,jenkins,sizeof *jenkins));
            }
            work->ticks = 2;
            FirstDay before = *d;
            CHECK(frame(5).ready && season_became_ready(&before,d));
            CHECK(work->phase == WORK_READY && !work->ticks && !day_idle(d,SPONGEBOB));
            CHECK(season_task_claim(d,SPONGEBOB,NULL) && !season_task_claim(d,SPONGEBOB,NULL));
            CHECK(outfit_owned(d,OUTFIT_SANTA));
            city_free(game.city);
            game.city = NULL;
        }
    }
}

// A cheer on the fifth tick must leave the preceding four steps alone.
// The job still reserves the walker while its reward waits for collection.
static void winter_cheer(void)
{
    for (int n = 1; n <= 5; n += 4) {
        town(false);
        game.local_date = 20261220;
        season_opened(&game);
        game.day.season.goal = 2; // Dress up and cheer!
        season_told(&game.day);
        CHECK(season_task_start(&game.day,2) && day_valid(&game.day));
        IndoorJob *work = season_errand(&game.day,SPONGEBOB);
        CHECK(work && work->phase == WORK_OUTSIDE);
        game.clock.ticks = 8*SIM_HZ-5;
        work->ticks = 5;
        for (int t = 0; t < 5; t += n) frame(n);
        CHECK(game.celebration_left[SPONGEBOB] == CELEBRATION_TICKS-1);
        CHECK(work->phase == WORK_READY && !work->ticks);
        if (n == 1) other = game;
        else CHECK(!memcmp(game.walkers,other.walkers,sizeof game.walkers));

    }

    // On an isolated road, only the reservation keeps him off the trail.
    pave(0,12);
    stand(0,1,0);
    stand(1,11,0);
    CHECK(season_date(&game.day,20261220) == SEASON_STARTED);
    game.day.season.goal = 2;
    season_told(&game.day);
    CHECK(season_task_start(&game.day,2));
    game.jenkins = (Jenkins){.phase=JENKINS_DRIVING,.from=tile(0,0),.dir=dir,.length=12,.at=5};
    jenkins_step(&game);
    CHECK(driving() && !jenkins_figure(&game,SPONGEBOB));
    CHECK(season_run(&game.day,day_job(&game.day,SPONGEBOB).ticks));
    jenkins_step(&game);
    CHECK(driving() && !jenkins_figure(&game,SPONGEBOB));
    CHECK(season_task_claim(&game.day,SPONGEBOB,NULL));
    jenkins_step(&game);
    CHECK(jenkins_figure(&game,SPONGEBOB));
}

// The lantern forces the alternate post on the westbound road. On the
// eastbound road Stan stands at the crank. The third post is well clear.
static void winter_traffic(void)
{
    static const struct { Cell site; Vector2 post; int first, direction; } cases[] = {
        {{16,20},{16.6f,18.9f},9406,-1},
        {{20,18},{18.9f,18.6f},7935,1},
        {{19,21},{17.9f,21.6f},11324,-1}
    };
    for (int fast = 0; fast <= 1; ++fast) {
        for (int i = 0; i < 3; ++i) {
            town(false);
            FirstDay *d = &game.day;
            d->kitchen.stock[SALAD] = 1;
            game.walk_seed = 86;
            game.fast = d->saved_fast = fast;
            story_neighbors(&game);
            if (!i) CHECK(day_build(d,&game.town,(Object){LANTERN,15,20}));
            game.local_date = 20261220;
            day_checkpoint(d,1797768000LL*SIM_HZ);
            season_opened(&game);
            d->season.goal = 7;
            season_told(d);
            Cell c = cases[i].site;
            CHECK(season_place(d,&game.town,(Object){BOTTLE_SHOOTER,c.x,c.y}));
            CHECK(story_layout_changed(&game,BOTTLE_SHOOTER));
            season_told(d);
            CHECK(season_launch(d,NULL));
            season_told(d);
            outfits_step(d);
            game.outfits_seen = d->outfits;
            game.message_time = 0;
            begin();
            int first = 0, fade = 0;
            float closest = 100;
            for (int t = 1; t <= 18000; ++t) {
                frame(1);
                check(1);
                CHECK(game.winter.visitor);
                if (!jenkins->phase) {
                    if (first && at_home()) break;
                    continue;
                }
                CHECK(stan_ready(&game.winter) && game.winter.position.x == cases[i].post.x &&
                      game.winter.position.y == cases[i].post.y);
                if (!first) {
                    first = t;
                    if (!fast) CHECK(t == cases[i].first && jenkins->dir.x == cases[i].direction);
                }
                if (jenkins->phase == JENKINS_LEAVING) ++fade;
                closest = fminf(closest,fabsf(beside(game.winter.position).x));
            }
            CHECK(first && fade == 15 && !jenkins->phase && at_home() && day_valid(d));
            if (i == 2) CHECK(closest < .1f); // Pass a distant post.
            else if (!fast) CHECK(closest > 1.2f && closest < 2.5f);
            if (i == 1 && fast) CHECK(first > 11077); // Previously arrived on top of Stan.
        }
    }
}

// The search is due on the first tick of this frame. Reusing the final
// positions for that search used to start a drive instead of retrying.
static void slow_frame(void)
{
    town(false);
    game.walk_seed = 6;
    story_neighbors(&game);
    for (int t = 0; t < 7778; ++t) frame(1);
    CHECK(!jenkins->phase && !jenkins->next);
    game.clock.remainder = .25;
    saved = game;
    for (int q = 1; q <= 5; ++q) {
        game = saved;
        frame(q);
        for (int t = q; t < 5; ++t) frame(1);
        CHECK(game.clock.ticks == 7783 && game.clock.remainder == .25);
        if (q == 1) other = game;
        CHECK(!jenkins->phase && jenkins->next == 9);
        CHECK(!memcmp(jenkins,&other.jenkins,sizeof *jenkins));
        CHECK(!memcmp(game.walkers,other.walkers,sizeof game.walkers));
        CHECK(!memcmp(&game.encounters,&other.encounters,sizeof game.encounters));
        CHECK(!memcmp(&game.day,&other.day,sizeof game.day));
    }

    // Both sides of the production boundary fall inside one frame.
    for (int fast = 0; fast <= 1; ++fast) {
        town(false);
        game.fast = fast;
        game.day.wishes[DAVE].wait = production_ticks(2,fast);
        game.day.wish_age[KRABS] = WISH_TICKS-2;
        game.day.rent = production_ticks(10,fast);
        CHECK(!outfit_owned(&game.day,OUTFIT_ABRASIVE));
        StreetFrame result = frame(5);
        CHECK(result.ready && result.refreshed == resident_bit(KRABS));
        CHECK(game.day.wish_age[DAVE] == 3 && game.day.wish_age[KRABS] == 3);
        CHECK(game.day.rent == production_ticks(5,fast));
        CHECK(game.new_outfit == OUTFIT_ABRASIVE+1 && game.discovery_ticks == 5*SIM_HZ);
        frame(5);
        CHECK(!game.day.rent && game.discovery_ticks == 5*SIM_HZ-5);
    }
}

static void city_scene(int tick)
{
    town(true);
    game.day.kitchen.stock[SALAD] = 1;
    for (int t = 0; t < tick; ++t) frame(1);
    CHECK(jenkins->phase == JENKINS_DRIVING);
}

static void house_card(void)
{
    city_scene(56182);
    const CityHome *h = city_address(game.city,4105);
    CHECK(h && jenkins_fish(&game,h->fish));
    Vector2 start = civilian_position(h);
    story_house_select(&game,h->id,false);
    CHECK(game.panel == HOUSE_PANEL && walk_held(&game));
    frame(1);
    CHECK(!jenkins->phase && at_home());
    int next = jenkins->next;
    unsigned random = jenkins->random;
    CHECK(next >= 5*MINUTE && next <= 8*MINUTE);
    for (int t = 1; t < 101; t += 5) frame(5);
    CHECK(jenkins->next == next && jenkins->random == random);
    Vector2 from = fish_position(&game,h);
    CHECK(hypotf(start.x-from.x,start.y-from.y) > 2);
    editor_action(&game,(Action){ACT_HOUSE_FOLLOW,0});
    CHECK(!game.panel && game.house_follow == h->id);
    Vector2 camera = game.camera.center;
    frame(1);
    story_follow_camera(&game);
    Vector2 to = fish_position(&game,h);
    CHECK(hypotf(from.x-to.x,from.y-to.y) < .2f);
    CHECK(hypotf(camera.x-game.camera.center.x,camera.y-game.camera.center.y) < 8);
    CHECK(!jenkins->phase && at_home() && jenkins->next == next-1);
    city_free(game.city);
    game.city = NULL;
}

static void wish_overlap(void)
{
    static Art art;
    city_scene(84585);
    const CityHome *h = city_address(game.city,4099);
    CHECK(h && civilian_hungry(h) && h->wish.food == BURGER);
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_HOME; zoom += 2) {
        if (zoom == ZOOM_HOME) for (int i = 0; i < 9; ++i) frame(1);
        CHECK(jenkins_fish(&game,h->fish) && jenkins_figure(&game,MAN_RAY));
        float back = jenkins->at-2;
        game.camera = (TownCamera){project(jenkins->from.x+back*jenkins->dir.x,
                                           jenkins->from.y+back*jenkins->dir.y),zoom};
        game.camera.center.y -= 50;
        game.pointer = zoom == ZOOM_HOME ? (Vector2){600,280} : (Vector2){606,300};
        Rectangle toast = meal_cloud_box(&game,MAN_RAY);
        CHECK(CheckCollisionPointRec(game.pointer,toast));
        Action a = menus(&game,&art,false);
        CHECK(a.type == ACT_CIVILIAN && city_home(game.city,a.value) == h);
        game.drag_food = BURGER;
        a = menus(&game,&art,false);
        CHECK(a.type == ACT_CIVILIAN && city_home(game.city,a.value) == h);
        game.drag_food = -1;
        game.pointer = (Vector2){toast.x+toast.width/2,toast.y+toast.height/2};
        a = menus(&game,&art,false);
        CHECK(a.type == ACT_RESIDENT && a.value == MAN_RAY);
    }
    // A return trail can outlive the boat. Clearing it must not reroll the delay.
    for (int i = 0; jenkins->phase; ++i) {
        CHECK(i < 45*SIM_HZ);
        frame(1);
    }
    CHECK(jenkins->count);
    int next = jenkins->next;
    unsigned random = jenkins->random;
    game.panel = BUILD_PANEL;
    frame(5);
    CHECK(at_home() && jenkins->next == next && jenkins->random == random);

    // Isolate both displayed figures away from the rest of the town.
    // At minimum zoom the centers are y=266.25 and 289.75.
    game.panel = NO_PANEL;
    game.camera = (TownCamera){project(80,80),ZOOM_MIN};
    game.jenkins.count = 2;
    game.jenkins.figures[0] = (JenkinsFigure){.who=MAN_RAY+1,.at={80,80}};
    game.jenkins.figures[1] = (JenkinsFigure){.fish=h->fish,.at={80,80}};
    game.pointer = (Vector2){640,278};
    Action a = menus(&game,&art,false);
    CHECK(a.type == ACT_RESIDENT && a.value == MAN_RAY);
    game.pointer.y += 1;
    a = menus(&game,&art,false);
    CHECK(a.type == ACT_CIVILIAN && city_home(game.city,a.value) == h);
    game.jenkins.figures[0].at = (Vector2){78,78};
    CHECK(CheckCollisionPointRec(game.pointer,resident_box(&game,MAN_RAY)));
    a = menus(&game,&art,false);
    CHECK(a.type == ACT_CIVILIAN && city_home(game.city,a.value) == h);
    city_free(game.city);
    game.city = NULL;
}

static void pick_order(void)
{
    static Art art;
    pave(0,12);
    stand(0,2,0);
    stand(1,8,0);
    game.camera = (TownCamera){project(6,17),ZOOM_HOME};
    game.pointer = (Vector2){640,340};
    game.jenkins.count = 2;
    game.jenkins.figures[0] = (JenkinsFigure){.who=SPONGEBOB+1,.at={6,17}};
    game.jenkins.figures[1] = (JenkinsFigure){.who=PATRICK+1,.at={5.5f,16.5f}};
    game.gary = (GaryState){.visible=true,.position={6,17}};
    game.winter = (Winter){.visitor=true,.position={6,17}};
    CHECK(CheckCollisionPointRec(game.pointer,gary_box(&game)));
    CHECK(CheckCollisionPointRec(game.pointer,stan_box(&game)));
    CHECK(CheckCollisionPointRec(game.pointer,resident_box(&game,PATRICK)));
    // Gary is drawn first on a tie. Focus raises a walker above both.
    Action a = menus(&game,&art,false);
    CHECK(a.type == ACT_RESIDENT && a.value == SPONGEBOB);
    game.gary.position = (Vector2){6.25f,17.25f};
    CHECK(menus(&game,&art,false).type == ACT_GARY);
    game.winter.position = game.gary.position;
    CHECK(menus(&game,&art,false).type == ACT_STAN);
    game.focus_who = PATRICK;
    game.focus_left = 1;
    a = menus(&game,&art,false);
    CHECK(a.type == ACT_RESIDENT && a.value == PATRICK);
}

// The trail can face the other way from the real walk. Changing clothes
// must move the hit area immediately, even before another animation tick.
static void dressed_picks(void)
{
    static Art art;
    for (int left = 0; left <= 1; ++left) {
        pave(0,12);
        stand(0,1,0);
        game.walkers[SPONGEBOB].left = !left;
        game.jenkins.count = 1;
        game.jenkins.figures[0] = (JenkinsFigure){.who=SPONGEBOB+1,.at={6,17},.left=left};
        CHECK(outfit_earn(&game.day,OUTFIT_CUPID));
        CHECK(outfit_earn(&game.day,OUTFIT_SANTA));
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
            game.camera = (TownCamera){project(6,17),zoom};
            float z = zoom_scale(zoom);
            Rectangle body = resident_box(&game,SPONGEBOB);
            Vector2 wing = {640+(left ? 36 : -36)*z,360-55*z};
            Vector2 hat = {640,360-82*z};
            CHECK(!CheckCollisionPointRec(wing,body) && !CheckCollisionPointRec(hat,body));
            for (int i = 0; i < 3; ++i) {
                int outfit = i == 0 ? OUTFIT_CUPID : i == 1 ? OUTFIT_SANTA : -1;
                CHECK(outfit_wear(&game.day,SPONGEBOB,outfit));
                for (int point = 0; point < 2; ++point) {
                    game.pointer = point ? hat : wing;
                    Action a = menus(&game,&art,false);
                    CHECK((a.type == ACT_RESIDENT && a.value == SPONGEBOB) == (point == i));
                }
            }
        }
    }
}

static void traffic(bool homes, int pace)
{
    town(homes);
    begin();
    // Neither the opening minutes nor two scenes in a row.
    int first = 0;
    while (!jenkins->phase) {
        frame(pace);
        check(pace);
        first += pace;
        CHECK(first < 12*MINUTE);
    }
    CHECK(first >= 4*MINUTE);
    while (jenkins->phase) {
        frame(pace);
        check(pace);
    }
    CHECK(jenkins->next >= 5*MINUTE-pace);
    // Then as often as he fits in.
    for (int t = 0; t < 15*MINUTE; t += pace) {
        if (jenkins->next > SIM_HZ) game.jenkins.next = SIM_HZ;
        frame(pace);
        check(pace);
    }
    printf("%s, %d ticks per frame: %d scenes, up to %d in line, %d passed him\n",
           homes ? "25 residents and 36 homes" : "25 residents",pace,seen.scenes,seen.most,seen.passed);
    CHECK(seen.scenes >= 8 && seen.most >= 3 && seen.passed >= 8 && (!homes || seen.fish));
    if (homes) CHECK(city_validate_layout(game.city,&game.town));
    CHECK(day_valid(&game.day));
    if (game.city) city_free(game.city);
    game.city = NULL;
}

// The real critic. The player always sends him while he is shown in the line.
static void inspections(void)
{
    town(false);
    begin();
    int sent = 0, arrived = 0;
    for (int t = 0; t < 40*MINUTE; ++t) {
        CriticVisit *v = &game.day.critic;
        const JenkinsFigure *f = jenkins_figure(&game,GENE);
        if (!v->phase && f && f->errand && f->place >= 0) sent += day_critic_start(&game.day);
        if (jenkins->next > SIM_HZ) game.jenkins.next = SIM_HZ;
        frame(1);
        check(1);
        if (v->phase != CRITIC_ENTERING) continue;
        *v = (CriticVisit){0}; // He has seen enough for this test.
        ++arrived;
    }
    CHECK(sent >= 2 && arrived >= sent-1 && day_valid(&game.day));
}

/* ---- cut short ------------------------------------------------------------- */

static Cell street(int ahead)
{
    int along = (int)roundf(jenkins->at)+ahead;
    return (Cell){jenkins->from.x+along*jenkins->dir.x,jenkins->from.y+along*jenkins->dir.y};
}

static int waiting(void)
{
    int line = 0;
    for (int i = 0; i < jenkins->count; ++i) line += jenkins->figures[i].wait >= SIM_HZ;
    return line;
}

// He's off within a second. Everybody else is back within half a minute, and the
// town goes on for a while before he turns up again.
static void over(void)
{
    begin();
    for (int t = 0; t < BACK+LEAVE; ++t) {
        if (t > LEAVE) CHECK(!jenkins->phase);
        frame(1);
        check(1);
    }
    CHECK(at_home() && jenkins->next >= 3*MINUTE && day_valid(&game.day));
}

static void resume(void)
{
    memcpy(&game,&saved,sizeof game);
    CHECK(jenkins->phase == JENKINS_DRIVING && waiting() >= 2 && !at_home());
}

static void asphalt(void)
{
    for (int ahead = -4; ahead <= 3; ++ahead) {
        resume();
        Cell c = street(ahead);
        CHECK(game.town.paths[c.y][c.x] && day_road(&game.day,&game.town,c,false));
        CHECK(story_layout_changed(&game,-1));
        CHECK(jenkins->phase == JENKINS_LEAVING && at_home()); // Before the next picture.
        over();
        CHECK(!game.town.paths[c.y][c.x]);
    }
    // Asphalt can also go without a word. He never drives onto the sand.
    resume();
    Cell c = street(2);
    CHECK(day_road(&game.day,&game.town,c,false));
    for (int t = 0; jenkins->phase == JENKINS_DRIVING; ++t) {
        CHECK(t < 5*SIM_HZ && beside((Vector2){c.x,c.y}).x > 1.4f);
        frame(1);
    }
    over();
}

static void building(void)
{
    resume();
    int lot = day_lot_index(&game.day,MARTHA_LOT);
    CHECK(lot >= 0);
    bool moved = false;
    for (int y = 0; !moved && y < TOWN_SIZE; ++y)
        for (int x = 0; !moved && x < TOWN_SIZE; ++x) {
            // Somewhere along his street, in the way of whoever wants to pass.
            Vector2 b = beside((Vector2){x,y});
            if (fabsf(b.x) > 4 || fabsf(b.y) > 3) continue;
            moved = day_move(&game.day,&game.town,lot,(Cell){x,y});
        }
    CHECK(moved && story_layout_changed(&game,game.town.objects[lot].kind));
    CHECK(jenkins->phase == JENKINS_LEAVING && at_home());
    over();
}

static void loading(void)
{
    static uint8_t with[DAY_SAVE_BYTES], without[DAY_SAVE_BYTES];
    static FirstDay day;
    resume();
    size_t size = day_encode(&game.day,with);
    memset(&game.jenkins,0,sizeof game.jenkins);
    CHECK(size && day_encode(&game.day,without) == size && !memcmp(with,without,size));
    CHECK(day_decode(&day,with,size));

    // A reload, and the same for a switch to another town.
    resume();
    game.day = day;
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    CHECK(!jenkins->phase && at_home() && jenkins->next >= 4*MINUTE);
    over();
}

static void visiting(void)
{
    resume();
    game.panel = DESTINATION_PANEL;
    frame(1);
    CHECK(!jenkins->phase && at_home());
    for (int t = 0; t < 10*MINUTE; ++t) {
        frame(1);
        CHECK(!jenkins->phase);
    }
    game.panel = NO_PANEL;
    frame(1);
    CHECK(!jenkins->phase && at_home());
}

static void tools(void)
{
    resume();
    editor_action(&game,(Action){ACT_OUTFITS,SPONGEBOB});
    CHECK(game.panel == WARDROBE_PANEL && !walk_held(&game));
    editor_action(&game,(Action){ACT_WEAR,OUTFIT_ABRASIVE});
    CHECK(outfit_worn(&game.day,SPONGEBOB) == OUTFIT_ABRASIVE);
    int before = jenkins->ticks;
    frame(5);
    CHECK(jenkins->ticks == before+5 && jenkins->phase == JENKINS_DRIVING);

    resume();
    editor_action(&game,(Action){ACT_ROADS,0});
    CHECK(game.tool == ROADS);
    frame(1);
    CHECK(jenkins->phase == JENKINS_LEAVING);
    over();
    CHECK(game.tool == ROADS);

    // Placing something stops the walkers. The others still finish their way.
    resume();
    game.tool = RELOCATE;
    frame(1);
    CHECK(jenkins->phase == JENKINS_LEAVING);
    over();

    // A panel that stops the walkers stops him and the line as well.
    resume();
    game.panel = BUILD_PANEL;
    CHECK(walk_held(&game));
    float at = jenkins->at;
    int count = jenkins->count;
    begin();
    for (int t = 0; t < MINUTE; ++t) {
        frame(1);
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            Vector2 a = seen.before[i], b = resident_position(&game,i);
            CHECK(a.x == b.x && a.y == b.y);
        }
    }
    CHECK(jenkins->phase == JENKINS_DRIVING && jenkins->at == at && jenkins->count == count);
    game.panel = NO_PANEL;
    while (jenkins->phase) {
        frame(1);
        check(1);
    }
    over();
}

// He makes room for anything else, and never comes while it lasts.
static void events(void)
{
    resume();
    game.panel = FILMS_PANEL;
    game.jenkins.puffs[0].left = 3;
    game.jenkins.stride[DAVE] = 1;
    jenkins_retire(&game);
    CHECK(!jenkins->phase && at_home() && !jenkins->puffs[0].left && !jenkins->stride[DAVE]);
    CHECK(jenkins->next >= 5*MINUTE && jenkins->next <= 8*MINUTE);
    int next = jenkins->next;
    unsigned random = jenkins->random;
    jenkins_retire(&game);
    CHECK(jenkins->next == next && jenkins->random == random);

    enum { NAP, MOVIE, CLASS, OUTING, SPAR, DASH, EVENTS };
    for (int k = 0; k < EVENTS; ++k)
        for (int due = 0; due <= 1; ++due) {
            resume();
            if (due) {
                jenkins_reset(&game);
                game.jenkins.next = 0;
                game.jenkins.looks = DUE;
                game.encounters.quiet = 10*MINUTE;
            }
            if (k == NAP) game.encounters.left = 5*SIM_HZ;
            if (k == MOVIE) game.day.movie = 5*SIM_HZ;
            if (k == CLASS) game.day.school.ticks = 5*SIM_HZ;
            if (k == OUTING) game.day.outing.ticks = 5*SIM_HZ;
            if (k == SPAR) game.day.work[SANDY].phase = WORK_SPAR;
            if (k == DASH) game.coin.left = 5*SIM_HZ;
            for (int t = 0; t < (due ? 5*SIM_HZ : 1); ++t) {
                jenkins_step(&game);
                CHECK(jenkins->phase == (due ? JENKINS_AWAY : JENKINS_LEAVING));
            }
        }
    // His own way out, with nothing in between.
    resume();
    int t = 0;
    while (jenkins->phase == JENKINS_DRIVING) {
        CHECK(++t < 45*SIM_HZ);
        frame(1);
    }
    over();
}

// Whoever can't follow, because the player has just picked them, takes a bubble.
static void held_back(void)
{
    resume();
    int who = -1;
    for (int i = 0; i < jenkins->count; ++i)
        if (jenkins->figures[i].who && jenkins->figures[i].wait) who = jenkins->figures[i].who-1;
    CHECK(who >= 0);
    game.focus_who = who;
    game.focus_left = 60;
    Vector2 a = resident_position(&game,who), b = game.walkers[who].position;
    CHECK(hypotf(a.x-b.x,a.y-b.y) > 1);
    game.encounters.left = 1; // Something else comes up, and he leaves.
    jenkins_step(&game);
    over();
}

// Every click goes where it would without him, and people are where they're shown.
static void clicks(void)
{
    static Art art;
    enum { GRID = 8 };
    resume();
    game.camera = (TownCamera){project(jenkins->from.x+jenkins->at*jenkins->dir.x,
                                       jenkins->from.y+jenkins->at*jenkins->dir.y),ZOOM_HOME};
    memcpy(&other,&game,sizeof other);
    other.jenkins.phase = JENKINS_AWAY;
    CHECK(jenkins_visible(&game) && !jenkins_visible(&other));
    for (int y = GRID/2; y < VIEW_H; y += GRID)
        for (int x = GRID/2; x < VIEW_W; x += GRID) {
            game.pointer = other.pointer = (Vector2){x,y};
            Action a = menus(&game,&art,false), b = menus(&other,&art,false);
            CHECK(a.type == b.type && a.value == b.value);
        }
    int found = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!jenkins_figure(&game,i) || !waiting()) continue;
        Rectangle box = resident_box(&game,i);
        bool hit = false;
        for (int k = 1; !hit && k < 20; ++k) {
            game.pointer = (Vector2){box.x+box.width/2,box.y+box.height*k/20};
            Action a = menus(&game,&art,false);
            hit = a.type == ACT_RESIDENT && a.value == i;
        }
        found += hit;
    }
    CHECK(found >= 2);
}

static void cut_short(void)
{
    town(false);
    while (jenkins->phase != JENKINS_DRIVING || waiting() < 2 || jenkins->at < 1 ||
           jenkins->at > jenkins->length-4) {
        if (jenkins->next > SIM_HZ) game.jenkins.next = SIM_HZ;
        frame(1);
        CHECK(game.clock.ticks < 60*MINUTE);
    }
    memcpy(&saved,&game,sizeof saved);
    asphalt();
    building();
    loading();
    visiting();
    tools();
    events();
    held_back();
    clicks();
}

int main(void)
{
    viewport_fit(VIEW_W,VIEW_H);
    // The 33rd resident must never alias Krabs, even in a smaller cast.
    Encounters group = {.audience=resident_bit(32),.last_pair=resident_bit(32)|resident_bit(KRABS)};
    CHECK(group.audience == UINT64_C(0x100000000) && group.last_pair == UINT64_C(0x100000001));
    slow_frame();
    winter_clocks();
    winter_cheer();
    winter_traffic();
    stan_crossing();
    house_card();
    wish_overlap();
    pick_order();
    dressed_picks();
    empty_street();
    for (int homes = 0; homes <= 1; ++homes) traffic(homes,1);
    traffic(false,3); // Ten frames a second.
    inspections();
    cut_short();
    puts("Old Man Jenkins held up the traffic and nobody was left behind.");
    return EXIT_SUCCESS;
}
