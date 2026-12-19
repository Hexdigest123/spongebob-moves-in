#include "game.h"

#include <math.h>

enum { RELEASE_TICKS = 2*SIM_HZ };

static float seconds(const Game *g)
{
    return (g->clock.ticks % (SIM_HZ*600)+g->clock.remainder)/SIM_HZ;
}

static Vector2 swimmer(const Game *g, Rectangle body, float z)
{
    float t = seconds(g);
    float tug = powf(fmaxf(0,cosf(t*1.35f)),10);
    float side = g->jelly_tethered ? g->jelly_side : g->walkers[SPONGEBOB].left ? -1 : 1;
    float x = side*(65+26*tug)+8*sinf(t*2.7f);
    float lift = 85+11*sinf(t*3.4f)+22*tug+47*(1-fabsf(side));
    return (Vector2){body.x+body.width*.5f+x*z,body.y+body.height-lift*z};
}

void companion_step(Game *g, int ticks)
{
    if (ticks <= 0) return;
    if (g->day.leash.kind == LEASH_JELLY && g->day.leash.ticks > 0) {
        float target = g->walkers[SPONGEBOB].left ? -1 : 1;
        if (!g->jelly_tethered) g->jelly_side = target;
        // A reversal takes half a second. The bell arcs over the head.
        float step = ticks*(4.f/SIM_HZ);
        g->jelly_side += fminf(step,fmaxf(-step,target-g->jelly_side));
        g->jelly_tethered = true;
        g->jelly_release = 0;
        Vector2 p = swimmer(g,resident_box(g,SPONGEBOB),zoom_scale(g->camera.zoom));
        g->jelly_departure = screen_grid(g->camera,p);
    } else if (g->jelly_tethered) {
        g->jelly_tethered = false;
        g->jelly_release = RELEASE_TICKS;
    } else if (g->jelly_release > 0) {
        g->jelly_release = ticks >= g->jelly_release ? 0 : g->jelly_release-ticks;
    }
}

void draw_released_jelly(const Game *g)
{
    if (!g->jelly_release) return;
    float z = zoom_scale(g->camera.zoom);
    float u = 1-g->jelly_release/(float)RELEASE_TICKS;
    Vector2 p = cell_screen(g->camera,g->jelly_departure.x,g->jelly_departure.y);
    p.x += z*(g->jelly_side*87*u+11*sinf(9*u));
    p.y -= z*(115*u+45*u*u);
    draw_jelly(p,(38-12*u)*z,13*sinf(u*9),seconds(g)*7,JELLY_PINK,1-u*u);
}

void draw_companion(const Game *g, const Art *art, Rectangle body)
{
    if (!g->day.leash.ticks) return;
    bool jelly = g->day.leash.kind == LEASH_JELLY;
    if (!jelly && (!g->gary.visible || g->gary.transfer)) return;
    float z = zoom_scale(g->camera.zoom);
    Vector2 hand = actor_anchor(art,SPONGEBOB,body,g->walkers[SPONGEBOB].left);
    Vector2 pet = jelly ? swimmer(g,body,z) : gary_anchor(art,gary_box(g),g->gary.left);
    Vector2 end = pet;
    end.y += (jelly ? 7 : 2)*z;
    float distance = hypotf(hand.x-end.x,hand.y-end.y)/z;
    float sag = fmaxf(4,(jelly ? 54 : 31)-distance*.31f);
    if (!jelly) sag = fminf(sag,3+distance*.44f);
    Vector2 bend = {(hand.x+end.x)*.5f,(hand.y+end.y)*.5f+sag*z};
    Color ink = {75,34,41,255}, rope = {255,151,46,255};
    DrawSplineSegmentBezierQuadratic(hand,bend,end,4*z,ink);
    DrawSplineSegmentBezierQuadratic(hand,bend,end,1.9f*z,rope);
    DrawCircleV(hand,2.7f*z,ink);
    DrawCircleV(hand,1.5f*z,rope);
    if (jelly) {
        float t = seconds(g);
        draw_jelly(pet,38*z,12*cosf(t*2.7f),t*7,JELLY_PINK,1);
    }
    DrawRing(end,1*z,4*z,0,360,16,ink);
    DrawRing(end,1.6f*z,3.2f*z,0,360,16,GOLD);
}
