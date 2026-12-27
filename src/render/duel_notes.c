#include "game.h"
#include "render/lighting.h"

#include <math.h>
#include <rlgl.h>

/* The notes of the clarinet duel (HEX-324), in the shapes and colors of
 * Squidward's parade. Like the poses they follow from the tick alone: a note
 * keeps to its own path from the bell it left, whatever the player does next.
 * A meal holds up the players. The notes in the air fly on and fade. */

typedef struct {
    Vector2 at; // Street pixels at 100% from the middle between the players' feet.
    float size, tilt, opacity;
    Color hue;
} Note;

enum { MEETING = 116, CLIMB = 93 }; // Heights in the finale: where the streams meet, and on from there.
#define MEET .4f // The share of their life those notes need to get there.

static float mix(float a, float b, float t) { return a+(b-a)*t; }

static float ease(float t, float start, float end)
{
    float u = fmaxf(0,fminf(1,(t-start)/(end-start)));
    return u*u*(3-2*u);
}

// Springs a little past its full size.
static float pop(float t)
{
    float u = fminf(1,t/7)-1;
    return 1+2.7f*u*u*u+1.7f*u*u;
}

static Color hue_of(DuelSide side) { return side == DUEL_HOST ? NOTE_AQUA : NOTE_GOLD; }

static float side_of(DuelSide side) { return side == DUEL_HOST ? 1 : -1; }

// Squidward's notes wobble, and every third one goes flat and sinks.
static Note sour_note(DuelAttack a, int copy, float t, float life)
{
    float u = t/life, wild = 1+.35f*a.round;
    bool flat = a.index%3 == 1;
    Note n = {.size=pop(t)*(flat ? .95f : 1.1f)*(1+.06f*a.round),.hue=NOTE_AQUA};
    n.at.x = 7+(20+14*copy)*u+wild*4*u*sinf(t*.62f+a.index*2.1f+copy);
    n.at.y = -(58+7*a.round-15*copy)*u+(flat ? 42*u*u : 0);
    n.tilt = .26f*wild*sinf(t*.4f+a.index*1.7f+copy*2)+(flat ? .9f*u : 0);
    n.opacity = 1-ease(u,.62f,1);
    return n;
}

// Squilliam's follow one another along the same clean curve.
static Note smooth_note(DuelAttack a, int copy, int copies, float t, float life)
{
    float u = t/life, fan = copy-(copies-1)*.5f;
    Note n = {.size=pop(t)*1.1f*(1+.06f*a.round),.hue=NOTE_GOLD};
    n.at.x = 7+17*u+(9+2*a.round)*sinf(u*4.4f)+fan*30*u;
    n.at.y = -(76+9*a.round)*u-7*sinf(u*PI)+fabsf(fan)*9*u;
    n.tilt = .10f*cosf(u*4.4f)+fan*.22f*u;
    n.opacity = 1-ease(u,.7f,1);
    return n;
}

// In the finale both streams meet in the middle and climb around each other.
static Note braided(DuelAttack a, Vector2 bell, float t, float life)
{
    float meet = MEET*life;
    float u = fminf(1,t/meet), side = side_of(a.side);
    Note n = {.size=pop(t)*1.35f,.hue=hue_of(a.side)};
    // A quadratic curve from the bell, first up and then across.
    Vector2 bend = {bell.x+side*6,bell.y-52};
    float v = u*u*(2-u);
    n.at.x = (1-v)*(1-v)*bell.x+2*v*(1-v)*bend.x;
    n.at.y = (1-v)*(1-v)*bell.y+2*v*(1-v)*bend.y-v*v*MEETING;
    n.opacity = 1-ease(t,.80f*life,life);
    if (t <= meet) return n;
    float climb = (t-meet)/(life-meet), turn = 3*PI*climb;
    n.at.x = side*(16+5*climb)*sinf(turn);
    n.at.y = -MEETING-CLIMB*climb;
    n.tilt = -side*.26f*cosf(turn);
    return n;
}

static float clean_life(const DuelPlan *p) { return (1-DUEL_BREATH)*p->note+p->speechless; }

// Up from the bell, slowly, to a place above them both.
static Note clean_note(Vector2 bell, float t, float life)
{
    float u = t/life, rise = 1-powf(1-fminf(1,u*1.15f),2.2f);
    Note n = {.hue=(Color){151,242,238,255}};
    n.at.x = mix(bell.x+7,0,ease(u,.04f,.72f))+5*sinf(u*7)*(1-u);
    n.at.y = mix(bell.y,-172,rise);
    n.size = mix(.5f,2.7f,ease(u,0,.34f));
    n.tilt = .09f*sinf(u*8);
    n.opacity = ease(t,0,4)*(1-ease(u,.84f,1));
    return n;
}

static Vector2 street(const Game *g, Vector2 at, float *zoom)
{
    Rectangle host = resident_box(g,SQUIDWARD), rival = resident_box(g,g->duel.rival);
    float z = zoom_scale(g->camera.zoom);
    *zoom = z;
    return (Vector2){(host.x+host.width/2+rival.x+rival.width/2)/2+z*at.x,
                     (host.y+host.height+rival.y+rival.height)/2+z*at.y};
}

// Notes and bells are both measured from the middle.
static Vector2 bell(const Game *g, const Art *art, DuelSide side, float born)
{
    Rectangle host = resident_box(g,SQUIDWARD), rival = resident_box(g,g->duel.rival);
    float z = zoom_scale(g->camera.zoom);
    float half = (rival.x+rival.width/2-host.x-host.width/2)/(2*z);
    Vector2 p = duel_mouth(g,art,side == DUEL_HOST ? SQUIDWARD : g->duel.rival,born);
    p.x -= side_of(side)*half;
    return p;
}

// A soft light, brightest in the middle.
static void halo(Vector2 at, float rx, float ry, Color c)
{
    Color rim = {c.r,c.g,c.b,0};
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < 40; ++i) {
        float a = 2*PI*i/40, b = 2*PI*(i+1)/40;
        rlColor4ub(c.r,c.g,c.b,c.a);
        rlVertex2f(at.x,at.y);
        rlColor4ub(rim.r,rim.g,rim.b,rim.a);
        rlVertex2f(at.x+rx*cosf(b),at.y+ry*sinf(b));
        rlVertex2f(at.x+rx*cosf(a),at.y+ry*sinf(a));
    }
    rlEnd();
}

static void glint(Vector2 at, float r, Color c)
{
    for (int i = 0; i < 4; ++i) {
        float a = i*PI/2;
        Vector2 tip = {at.x+r*cosf(a),at.y+r*sinf(a)};
        Vector2 l = {at.x+.2f*r*cosf(a-PI/4),at.y+.2f*r*sinf(a-PI/4)};
        Vector2 k = {at.x+.2f*r*cosf(a+PI/4),at.y+.2f*r*sinf(a+PI/4)};
        DrawTriangle(at,k,tip,c);
        DrawTriangle(at,tip,l,c);
    }
}

// Night takes the color out of the notes. A second coat brings it back.
static void put(const Game *g, Note n, float coat)
{
    float z;
    Vector2 p = street(g,n.at,&z);
    if (coat < 1) halo((Vector2){p.x+2*z,p.y-5*z},15*z,15*z,Fade(n.hue,.32f*coat*n.opacity));
    draw_note(p,z*n.size*(.5f+.5f*n.opacity),n.tilt,n.hue,coat*n.opacity); // They shrink as they fade.
}

static bool waiting(const Game *g)
{
    return reacting(g,SQUIDWARD) || reacting(g,g->duel.rival);
}

static void notes(const Game *g, const Art *art, DuelSide side, float coat)
{
    static const int copies[DUEL_PLAYERS][DUEL_ROUNDS] = {{1,1,2,2},{1,2,2,3}};
    DuelAttack all[DUEL_BREATHS];
    float now = duel_frame(g), waited = waiting(g) ? (float)g->clock.remainder : 0;
    int n = duel_attacks(g->duel.plan,all);
    for (int i = 0; i < n; ++i) {
        DuelAttack a = all[i];
        float phrase = g->duel.plan->phrase[a.round];
        float t = duel_note_age(&g->duel,a.born,now,waited);
        float life = 14+(a.beat == DUEL_TOGETHER ? 1.2f : .36f)*phrase;
        float left = duel_note_left(&g->duel,a.born,waited);
        if (a.side != side || a.beat == DUEL_NOTE || t < 0 || t >= life || left <= 0) continue;
        Vector2 from = bell(g,art,side,a.born);
        if (a.beat == DUEL_TOGETHER) {
            Note note = braided(a,from,t,life);
            note.opacity *= left;
            put(g,note,coat);
            // A spark for every note that reaches the other's stream.
            float z, spark = 1-fabsf(t-MEET*life-3)/6;
            Vector2 middle = street(g,(Vector2){0,-MEETING-5},&z);
            if (spark > 0) glint(middle,z*(a.index%2 ? 13 : 9)*spark,Fade((Color){255,255,238,255},coat*left));
            continue;
        }
        int count = copies[side][a.round];
        for (int k = 0; k < count; ++k) {
            Note note = side == DUEL_HOST ? sour_note(a,k,t,life) : smooth_note(a,k,count,t,life);
            note.at.x = from.x+side_of(side)*note.at.x;
            note.at.y += from.y;
            note.tilt *= side_of(side);
            note.opacity *= left;
            put(g,note,coat);
        }
    }
}

// The same note with round joints and a shine on it.
static void big_note(Vector2 head, float z, float tilt, Color hue, float opacity)
{
    float c = cosf(tilt), s = sinf(tilt);
    Vector2 top = {head.x+z*(2*c+12*s),head.y+z*(2*s-12*c)};
    Vector2 flag = {top.x+z*(5*c-3*s),top.y+z*(5*s+3*c)};
    for (int pass = 0; pass < 2; ++pass) {
        Color ink = Fade(pass ? hue : (Color){24,43,71,255},opacity);
        float w = (pass ? 2 : 3.4f)*z;
        DrawLineEx(head,top,w,ink);
        DrawLineEx(top,flag,w,ink);
        DrawCircleV(top,w/2,ink);
        DrawCircleV(flag,w/2,ink);
        DrawCircleV(head,(pass ? 2.9f : 3.6f)*z,ink);
    }
    DrawCircleV((Vector2){head.x-z,head.y-z},.8f*z,Fade(WHITE,.85f*opacity));
}

// By day a pale shimmer. At night it lights up the street and both faces.
static void clean(const Game *g, Vector2 from, Vector2 bell, float t, float life, float left)
{
    float z, night = night_amount(g->sky_ticks);
    Note n = clean_note(from,t,life);
    n.opacity *= left;
    n.size *= .5f+.5f*left;
    Vector2 at = street(g,n.at,&z), foot = street(g,(Vector2){n.at.x,0},&z);
    at = (Vector2){at.x+3*z*n.size,at.y-5*z*n.size}; // Its middle, not its head.
    float on = n.opacity*(.9f+.1f*sinf(t*.31f));
    halo(at,z*30*n.size,z*30*n.size,Fade((Color){214,255,250,255},.48f*on));
    if (night > .08f) {
        BeginBlendMode(BLEND_ADDITIVE);
        halo(at,z*100,z*100,Fade((Color){70,190,190,255},.42f*night*on));
        halo(foot,z*120,z*52,Fade((Color){60,170,175,255},.42f*night*on));
        EndBlendMode();
    }
    // The sound itself, in rings around the bell.
    bell = street(g,bell,&z);
    for (int i = 0; i < 5; ++i) {
        float u = (t-i*12)/32;
        if (u <= 0 || u >= 1) continue;
        float r = z*(8+42*u);
        DrawRing(bell,r-z*1.2f,r+z*1.2f,-52,34,28,Fade(n.hue,left*(1-u)*(1-u)));
    }
    big_note(street(g,n.at,&z),z*n.size,n.tilt,n.hue,n.opacity);
    // Glints hang in the air where the note has been.
    for (int i = 0; i < 24; ++i) {
        float born = 4+i*life*.034f, age = (t-born)/28;
        if (age <= 0 || age >= 1) continue;
        Note past = clean_note(from,born,life);
        float a = i*2.4f, far = 9+17*past.size;
        Vector2 p = street(g,(Vector2){past.at.x+cosf(a)*far*.8f,past.at.y-8*past.size+sinf(a)*far*.7f+13*age*age},&z);
        glint(p,z*(4+i%3*2)*sinf(PI*age),Fade(i%3 ? (Color){255,255,246,255} : NOTE_GOLD,left));
    }
}

void draw_duelist(const Game *g, const Art *art, int who, Rectangle box)
{
    draw_actor(art,who,box,g->walkers[who].left,WHITE);
    draw_duel_notes(g,art,who);
}

void draw_duel_notes(const Game *g, const Art *art, int who)
{
    notes(g,art,(DuelSide)duel_part(g,who),1);
}

// A meal cuts the clean note short. With breath to spare he plays it again.
static void clean_notes(const Game *g, const Art *art, float born)
{
    const Duel *d = &g->duel;
    const DuelPlan *p = d->plan;
    float now = duel_frame(g), waited = waiting(g) ? (float)g->clock.remainder : 0;
    float over = born+clean_life(p), last = born+(1-DUEL_BREATH)*p->note-15;
    float starts[] = {born,d->gone,d->halt};
    Vector2 here = bell(g,art,DUEL_HOST,now);
    for (int i = 0; i < 3; ++i) {
        float start = starts[i];
        if (start < born || (i && start > last) || (i && start == starts[i-1])) continue;
        float t = duel_note_age(d,start,now,waited), left = duel_note_left(d,start,waited);
        if (t < 0 || t >= over-start || left <= 0) continue;
        clean(g,bell(g,art,DUEL_HOST,start),here,t,over-start,left);
    }
}

void draw_duel_light(const Game *g, const Art *art)
{
    if (!g->duel.plan) return;
    float night = night_amount(g->sky_ticks);
    if (night > .08f)
        for (int side = 0; side < DUEL_PLAYERS; ++side) notes(g,art,(DuelSide)side,.86f*night);
    DuelAttack all[DUEL_BREATHS];
    int n = duel_attacks(g->duel.plan,all);
    for (int i = 0; i < n; ++i)
        if (all[i].beat == DUEL_NOTE) clean_notes(g,art,all[i].born);
}
