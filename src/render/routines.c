#include "game.h"

#include <math.h>
#include <rlgl.h>

static float ramp(float t, float a, float b)
{
    float u = fminf(1,fmaxf(0,(t-a)/(b-a)));
    return u*u*(3-2*u);
}

static float beat(float t, float a, float b, float c, float d)
{
    return ramp(t,a,b)*(1-ramp(t,c,d));
}

float rock_lift(const Game *g)
{
    IndoorJob job = g->day.work[PATRICK];
    if (g->mode != STORY || job.phase != WORK_OUTSIDE ||
        g->moving == day_lot_index(&g->day,PATRICK_LOT)) return 0;
    float time = g->lift_ticks + (float)g->clock.remainder;
    float t = fmodf(time,82);
    float push = beat(t,10,27,50,79);
    float height = 61-4*beat(t,0,9,10,16)+18*push+5*beat(t,19,25,26,32);
    height += 1.4f*sinf(t*1.6f)*push;
    if (enjoying_meal(g,PATRICK)) height = 84;
    float left = job.ticks/(g->fast ? 20.f : 1);
    return height*ramp(time,0,10)*ramp(left,0,12);
}

void draw_lift(const Game *g, const Art *art, Rectangle box, Color tint, bool preview)
{
    if (preview) {
        Texture2D cheer = art->ui[UI_PATRICK_CHEER];
        box.y -= 19;
        box.height += 19;
        DrawTexturePro(cheer,(Rectangle){0,0,cheer.width,cheer.height},box,(Vector2){0},0,tint);
        return;
    }
    float z = box.height/78;
    float lift = rock_lift(g);
    Vector2 feet = {box.x+box.width*.5f,box.y+box.height};
    int facing = day_lot_facing(&g->day,PATRICK_LOT);
    bool flip = facing == 1 || facing == 2;
    draw_actor(art,PATRICK,box,flip,ColorAlpha(tint,ramp(lift,8,28)));
    if (lift > 73) {
        for (int i = -1; i <= 1; i += 2) {
            for (int j = 0; j < 3; ++j) {
                Vector2 a = {feet.x+i*z*(34+j*4),feet.y-z*(37+j*4)};
                Vector2 b = {a.x+i*z*(7+j),a.y-z*12};
                DrawLineEx(a,b,z*2,ColorAlpha(tint,ramp(lift,73,79)));
            }
        }
    }
}

static void stroke(Vector2 a, Vector2 b, float width, Color color)
{
    DrawLineEx(a,b,width,color);
    DrawCircleV(a,width*.5f,color);
    DrawCircleV(b,width*.5f,color);
}

static void sightseeing(float t, float s, Color tint)
{
    Color ink = ColorTint((Color){25,31,53,255},tint);
    float aim = beat(t,63,76,97,110);
    float flash = beat(t,81,82,83,89);
    float x = s*(81+7*sinf(t*PI/20)+15*aim);
    float y = 133+3*cosf(t*PI/10)-30*aim-4*flash;
    stroke((Vector2){48*s,90},(Vector2){x-24*s,y},5,ink);
    stroke((Vector2){103*s,94},(Vector2){x+24*s,y},5,ink);
    DrawRectangleRounded((Rectangle){x-32,y-21,64,43},.28f,4,ink);
    DrawRectangleRounded((Rectangle){x-28,y-17,56,35},.22f,4,
                         ColorTint((Color){242,102,64,255},tint));
    DrawRectangleRec((Rectangle){x-28,y-16,56,9},ColorTint((Color){255,231,173,255},tint));
    Vector2 bulb = {x+17*s,y-22};
    DrawRectangleRounded((Rectangle){bulb.x-11,bulb.y-7,22,14},.3f,4,ink);
    DrawRectangleRec((Rectangle){bulb.x-7,bulb.y-4,14,8},tint);
    Vector2 lens = {x+3*s,y+2};
    DrawCircleV(lens,17,ink);
    DrawCircleV(lens,13,ColorTint((Color){123,226,240,255},tint));
    DrawCircleV(lens,9,ink);
    DrawCircleV((Vector2){lens.x-4,lens.y-4},4,tint);
    if (flash > 0) {
        Color glow = Fade(tint,flash*tint.a/255);
        DrawCircleV(bulb,23*flash,glow);
        for (int i = 0; i < 8; ++i) {
            float a = i*PI/4, r = (i%2 ? 32 : 48)*flash;
            stroke(bulb,(Vector2){bulb.x+r*cosf(a),bulb.y+r*sinf(a)},6,glow);
        }
    }
}

static void fresh_buns(const Art *art, float t, float s, Color tint)
{
    float sniff = beat(t,13,25,30,40)+beat(t,41,50,54,66);
    Texture2D bun = art->food[BUN];
    float x = 124-7*sniff, y = 129-9*sniff;
    DrawTexturePro(bun,(Rectangle){0,0,s*bun.width,bun.height},
                   (Rectangle){s*x,y,66,61},(Vector2){33,30},-8*s,tint);
    for (int i = 0; i < 2; ++i) {
        Vector2 p = {s*(x+17*i),y-23};
        for (int j = 1; j <= 14; ++j) {
            float u = j/14.f;
            float curl = 6*sinf(2*PI*u-t*PI/15+i*2);
            Vector2 q = {s*(x+17*i+curl-10*u*sniff),y-23-u*(45+10*i)};
            stroke(p,q,5-2*u,Fade(tint,(1-u*u)*tint.a/255));
            p = q;
        }
    }
    float love = beat(t,50,57,76,88);
    if (love > 0) {
        Texture2D heart = art->ui[UI_HEART];
        float size = 38*love;
        DrawTexturePro(heart,(Rectangle){0,0,heart.width,heart.height},
                       (Rectangle){s*(139+5*sinf(t*.2f)),61-(t-50)*1.6f,size,size},
                       (Vector2){size/2,size/2},12*s,tint);
    }
}

static void scowl(float t, float s, Color tint)
{
    float glare = beat(t,8,21,48,62);
    Color ink = ColorTint((Color){23,35,62,255},tint);
    for (int i = 0; i < 2; ++i) {
        float dir = i ? 1 : -1;
        Vector2 outer = {s*(i ? 114 : 70),21-5*glare-3*i};
        Vector2 inner = {s*(93+dir*2),23+5*glare-3*i};
        stroke(outer,inner,4+2*glare,ink);
        float u = (t-23-i*4)/31;
        if (u <= 0 || u >= 1) continue;
        Color steam = Fade(tint,beat(u,0,.1f,.57f,1)*tint.a/255);
        Vector2 root = {s*(i ? 121 : 34),50};
        Vector2 tip = {root.x+s*dir*(12+39*u),root.y-8-45*u*u};
        stroke(root,tip,6*(1-u),steam);
        float r = 6+12*u;
        DrawCircleV(tip,r,steam);
        DrawCircleV((Vector2){tip.x-r*.8f,tip.y-r*.5f},r*.72f,steam);
        DrawCircleV((Vector2){tip.x+r*.7f,tip.y-r*.7f},r*.85f,steam);
    }
}

static void routine(const Game *g, const Art *art, int who, int slot, Rectangle box, Color tint)
{
    bool left = slot != PREVIEW_JOB && g->walkers[who].left;
    draw_actor(art,slot,box,left,tint);
    if (who == SANDY || who == PLANKTON || is_bot(who)) return;
    // The citizens' illustrated heads and torsos share their hip joint.
    // Anchor props there rather than to an independently bobbing portrait.
    Vector2 hip = actor_anchor(art,slot,box,left);
    float s = left ? -1 : 1;
    int period = who == DAVE ? 120 : who == JUDY ? 90 : 75;
    float t = (float)(g->clock.ticks%period+g->clock.remainder);
    rlPushMatrix();
    rlTranslatef(hip.x,hip.y,0);
    rlScalef(box.width/128,box.height/256,1);
    rlTranslatef(-s*60,who == JUDY ? -150 : -142,0);
    if (who == DAVE) sightseeing(t,s,tint);
    if (who == JUDY) fresh_buns(art,t,s,tint);
    if (who == HARRY) scowl(t,s,tint);
    rlPopMatrix();
}

void draw_routine(const Game *g, const Art *art, int who, Rectangle box, Color tint)
{
    routine(g,art,who,who,box,tint);
}

void routine_preview(const Game *g, const Art *art, int who, Rectangle box)
{
    routine(g,art,who,PREVIEW_JOB,box,WHITE);
}

void draw_sparring(const Game *g, const Art *art)
{
    (void)art;
    if (enjoying_meal(g,SANDY) || enjoying_meal(g,SPONGEBOB)) return;
    float t = (float)(g->spar_ticks%120+g->clock.remainder);
    Rectangle box = resident_box(g,SPONGEBOB);
    float z = box.height/68;
    const int hits[] = {10,25,40,54,70,94};
    for (int i = 0; i < 6; ++i) {
        float u = (t-hits[i])/6;
        if (u < 0 || u >= 1) continue;
        Vector2 p = {box.x+box.width/2+z*(i%2 ? 42 : 27),box.y+z*(i == 0 ? 21 : 29)};
        for (int j = 0; j < 7; ++j) {
            float a = j*2*PI/7+.3f*i;
            float r = z*(8+13*u), end = r+z*(1-u)*(j%2 ? 7 : 12);
            Vector2 v = {cosf(a),sinf(a)};
            stroke((Vector2){p.x+v.x*r,p.y+v.y*r},(Vector2){p.x+v.x*end,p.y+v.y*end},
                   z*2.6f*(1-u),j%2 ? GOLD : WHITE);
        }
    }
}
