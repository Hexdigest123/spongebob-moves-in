/* The clarinet duel (HEX-324): its course, its notes, every pose of both men and
 * their place in the running game. */
#include "game.h"
#include "core/day.h"
#include "ui/widgets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// render/actors.c draws both at this size, into cells that reach this far from the feet.
#define SCALE 11.6f
#define FLOOR -.10f
enum { ASIDE = 72, ABOVE = 120, BELOW = 24 };

static void check_course(const DuelPlan *plan)
{
    DuelBeat order[1+3*DUEL_ROUNDS+6];
    int beats = 0, last_round = -1, total = duel_length(plan);
    float expected = 0;
    for (int t = 0; t < total; ++t) {
        DuelMoment m = duel_moment(plan,t);
        CHECK(m.beat != DUEL_OVER && m.length > 0 && m.at < m.length);
        if (!beats || m.beat != order[beats-1] || m.round != last_round) {
            CHECK(beats < (int)(sizeof order/sizeof *order) && m.at == 0);
            order[beats++] = m.beat;
            last_round = m.round;
            expected = 0;
        }
        CHECK(m.at == expected++);
        // Between two ticks it's still the same beat.
        DuelMoment half = duel_moment(plan,t+.5f);
        CHECK(half.beat == m.beat && half.at == m.at+.5f);
    }
    CHECK(beats == 1+3*DUEL_ROUNDS+6 && order[0] == DUEL_READY);
    for (int i = 0; i < 3*DUEL_ROUNDS; ++i) CHECK(order[1+i] == (DuelBeat)(DUEL_FIRST+i%3));
    for (int i = 0; i < 6; ++i) CHECK(order[1+3*DUEL_ROUNDS+i] == (DuelBeat)(DUEL_TOGETHER+i));
    CHECK(duel_moment(plan,total).beat == DUEL_OVER && duel_moment(plan,total+1e4f).beat == DUEL_OVER);
    CHECK(duel_moment(plan,-3).beat == DUEL_READY);
    for (int i = 1; i < DUEL_ROUNDS; ++i) CHECK(plan->phrase[i] < plan->phrase[i-1]);
}

static void check_notes(const DuelPlan *plan)
{
    DuelAttack all[DUEL_BREATHS];
    int n = duel_attacks(plan,all), turns[DUEL_ROUNDS][DUEL_PLAYERS] = {{0}}, clean = 0;
    float last[DUEL_PLAYERS] = {0};
    CHECK(n > 0 && n <= DUEL_BREATHS);
    for (int i = 0; i < n; ++i) {
        DuelAttack a = all[i];
        DuelMoment m = duel_moment(plan,a.born+.001f);
        CHECK(m.beat == a.beat && m.round == a.round);
        if (a.beat == DUEL_FIRST || a.beat == DUEL_ANSWER) {
            CHECK(a.side == (a.beat == DUEL_FIRST ? DUEL_HOST : DUEL_RIVAL));
            ++turns[a.round][a.side];
        } else if (a.beat == DUEL_TOGETHER) last[a.side] = fmaxf(last[a.side],a.born);
        else {
            CHECK(a.beat == DUEL_NOTE && a.side == DUEL_HOST);
            ++clean;
        }
    }
    for (int r = 0; r < DUEL_ROUNDS; ++r)
        CHECK(turns[r][DUEL_HOST] == DUEL_ATTACKS && turns[r][DUEL_RIVAL] == DUEL_ATTACKS);
    // Squilliam stops first, and nobody disturbs the one clean note.
    CHECK(last[DUEL_RIVAL] > 0 && last[DUEL_RIVAL] < last[DUEL_HOST] && clean == 1);
}

// A meal stops the players. What has left the bell by then rises and fades on time.
static void check_stops(const DuelPlan *plan)
{
    Duel d = {0};
    duel_hold(&d); // Nobody is playing.
    CHECK(!d.rest && !d.halt && !d.gone);
    d = (Duel){.plan=plan,.tick=200};
    CHECK(duel_note_age(&d,190,200.5f,0) == 10.5f && duel_note_left(&d,190,0) == 1);
    float age = 10, left = 1;
    for (int i = 1; i <= 2*DUEL_FADE; ++i) {
        // Halfway to the next tick it's between the two.
        float next_age = duel_note_age(&d,190,200,.5f), next_left = duel_note_left(&d,190,.5f);
        duel_hold(&d);
        CHECK(d.halt == 200 && !d.gone && d.rest == (i < DUEL_FADE ? i : DUEL_FADE));
        CHECK(duel_note_age(&d,190,200,0) == 10+d.rest && (i == 1 || next_age == age+.5f));
        CHECK(duel_note_left(&d,190,0) <= left && (i == 1 || next_left <= left));
        CHECK(fabsf(duel_note_left(&d,190,0)-left) < .06f); // It fades, it doesn't blink out.
        age = duel_note_age(&d,190,200,0);
        left = duel_note_left(&d,190,0);
        CHECK((left > 0) == (i < DUEL_FADE));
    }
    // Then the show goes on with new notes, and the old ones stay gone.
    d.tick = 230;
    CHECK(!duel_note_left(&d,199,0) && duel_note_left(&d,200,0) == 1 && duel_note_age(&d,200,230,0) == 30);
    duel_hold(&d);
    CHECK(d.gone == 200 && d.halt == 230 && d.rest == 1);
    CHECK(!duel_note_left(&d,199,0) && duel_note_left(&d,229,0) == 1 && duel_note_age(&d,229,230,0) == 2);
    // Everything that can stop them lasts long enough for that.
    const int stops[] = {MEAL_TICKS,GIFT_TICKS};
    for (int i = 0; i < 2; ++i) CHECK(stops[i] >= DUEL_FADE);
}

static void place(const RigData *r, const RigMatrix *pose, int i, float *x, float *y)
{
    const RigVertex *v = &r->points[i];
    float a = 0, b = 0;
    for (int j = 0; j < 4; ++j)
        for (int k = 0; k < 4; ++k) {
            a += pose[v->joints[j]].m[0][k]*v->local[j][k];
            b += pose[v->joints[j]].m[1][k]*v->local[j][k];
        }
    *x = SCALE*a;
    *y = SCALE*(b-FLOOR);
}

static bool named(const RigData *r, int i, const char *part)
{
    return strstr(r->names[r->points[i].joints[0]],part) != NULL;
}

// Eyes and mouths are cards that get swapped, and the open mouth brings its own neck.
static bool face(const RigData *r, int i)
{
    return named(r,i,"EYES") || named(r,i,"MOUTH") || named(r,i,"NECK");
}

static bool foot(const RigData *r, int i) { return named(r,i,"FOOT") || named(r,i,"TOE"); }

static void check_poses(const DuelPlan *plan, DuelSide side, const char *path)
{
    RigData rig;
    CHECK(rig_load(&rig,path) && duel_rig(&rig,side) && !duel_rig(&rig,DUEL_PLAYERS-1-side));
    int reed = rig_joint(&rig,"BN_HAND_CLARINET"), head = rig_joint(&rig,"BN_HEAD");
    float (*old)[2] = malloc(rig.vertices*sizeof *old);
    CHECK(old);
    for (int half = 0; half <= 2*duel_length(plan); ++half) {
        DuelMoment m = duel_moment(plan,half*.5f);
        RigMatrix pose[48];
        duel_pose(plan,side,half*.5f,&rig,NULL,pose);
        bool spins = m.beat == DUEL_TOGETHER || (m.beat == DUEL_ANSWER && m.round == DUEL_ROUNDS-1);
        float floor = INFINITY, lips = INFINITY;
        float hx = SCALE*pose[head].m[0][3], hy = SCALE*(pose[head].m[1][3]-FLOOR);
        for (int i = 0; i < rig.vertices; ++i) {
            float x, y;
            place(&rig,pose,i,&x,&y);
            CHECK(isfinite(x) && isfinite(y));
            CHECK(fabsf(x) < ASIDE-2 && y < ABOVE-2 && y > 2-BELOW);
            if (half && !face(&rig,i)) CHECK(hypotf(x-old[i][0],y-old[i][1]) < (spins ? 12 : 7.5f));
            old[i][0] = x;
            old[i][1] = y;
            if (foot(&rig,i)) floor = fminf(floor,y);
            if (rig.points[i].joints[0] == reed) lips = fminf(lips,hypotf(x-hx,y-hy));
        }
        // Only the finale lifts him off the street.
        if (m.beat != DUEL_TOGETHER && m.beat != DUEL_HUSH) CHECK(floor > -1.5f && floor < 1);
        bool plays = m.beat == (side == DUEL_HOST ? DUEL_FIRST : DUEL_ANSWER) ||
                     (side == DUEL_HOST && m.beat == DUEL_NOTE);
        if (plays && m.at > 10 && m.at < m.length-12) CHECK(lips < 6.5f); // The reed is at his mouth.
        float bx, by;
        CHECK(duel_bell(&rig,pose,&bx,&by) && isfinite(bx) && isfinite(by));
    }
    free(old);

    // He comes out of whatever pose he is in and returns to it, with empty hands.
    RigMatrix rest[48], pose[48];
    rig_sample(&rig,0,31,rest);
    const float ends[] = {0,(float)duel_length(plan),1e4f};
    for (int e = 0; e < 3; ++e) {
        duel_pose(plan,side,ends[e],&rig,rest,pose);
        for (int i = 0; i < rig.vertices; ++i) {
            float x, y, u, v;
            place(&rig,pose,i,&x,&y);
            if (rig.points[i].joints[0] == reed) {
                CHECK(fabsf(x-SCALE*pose[reed].m[0][3]) < .1f && fabsf(y-SCALE*(pose[reed].m[1][3]-FLOOR)) < .1f);
                continue;
            }
            if (named(&rig,i,"HAND_NOTE") || named(&rig,i,"MIRROR")) continue;
            place(&rig,rest,i,&u,&v);
            CHECK(hypotf(x-u,y-v) < .5f);
        }
    }
    rig_free(&rig);
}

static void check_town(void)
{
    enum { RIVAL = HARRY }; // Anybody will do here.
    static Game g;
    for (int who = 0; who < RESIDENT_COUNT; ++who) CHECK(duel_part(&g,who) == -1); // Until the rules set it.
    g.duel = (Duel){.plan=&duel_show,.tick=200,.rival=RIVAL};
    CHECK(duel_part(&g,SQUIDWARD) == DUEL_HOST && duel_part(&g,RIVAL) == DUEL_RIVAL && duel_part(&g,PATRICK) == -1);

    // A meal, the cheer after it or a gift for one of them holds up both.
    const int players[] = {SQUIDWARD,RIVAL};
    g.clock.remainder = .5;
    CHECK(duel_frame(&g) == 200.5f);
    for (int i = 0; i < 2; ++i) {
        int *const busy[] = {&g.meals[players[i]].left,&g.celebration_left[players[i]],&g.receiving[players[i]].left};
        for (int k = 0; k < 3; ++k) {
            *busy[k] = 5;
            CHECK(duel_frame(&g) == 200);
            *busy[k] = 0;
        }
    }
    g.meals[PATRICK].left = 5; // Anybody else may eat.
    CHECK(duel_frame(&g) == 200.5f);

    // Their wishes leave the air between them to the notes, at every zoom.
    g.walkers[SQUIDWARD].position = (Vector2){17,20};
    g.walkers[RIVAL].position = (Vector2){19,18};
    g.walkers[RIVAL].left = true;
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
        g.camera = (TownCamera){project(18,19),zoom};
        Rectangle a = resident_box(&g,SQUIDWARD), b = resident_box(&g,RIVAL);
        Rectangle left = wish_box(&g,SQUIDWARD), right = wish_box(&g,RIVAL);
        float middle = (a.x+a.width/2+b.x+b.width/2)/2, free_air = 33.5f*zoom_scale(zoom);
        CHECK(left.x+left.width < middle-free_air && right.x > middle+free_air);
    }
}

int main(void)
{
    CHECK(duel_length(&duel_show) == DUEL_TICKS); // The saved clock knows only the number.
    check_town();
    check_course(&duel_show);
    check_notes(&duel_show);
    check_stops(&duel_show);
    check_poses(&duel_show,DUEL_HOST,"assets/desktop/rigs/squidward.rig");
    check_poses(&duel_show,DUEL_RIVAL,"assets/desktop/rigs/squilliam.rig");
    puts("duel: ok");
    return EXIT_SUCCESS;
}
