#include "game.h"
#include "render/outfit_art.h"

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
        if (resident_dress(art,g,PATRICK).outfit >= 0) {
            draw_actor(art,PREVIEW_JOB,box,false,tint);
            return;
        }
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

static float camera_flash(float t)
{
    return beat(t,81,82,83,89);
}

static float routine_time(const Game *g, int who)
{
    int period = who == DAVE ? 120 : who == JUDY ? 90 : 75;
    return (float)(g->clock.ticks%period+g->clock.remainder);
}

static float bun_sniff(float t)
{
    return beat(t,13,25,30,40)+beat(t,41,50,54,66);
}

Vector2 carry_grip(const Game *g, int who)
{
    float t = routine_time(g,who);
    if (who == JUDY) {
        float sniff = bun_sniff(t);
        return (Vector2){20-2.5f*sniff,1.5f-6*sniff};
    }
    float raise = beat(t,63,76,97,110);
    return (Vector2){5.5f+.8f*sinf(t*PI/20)+5.5f*raise,
                     -1+.9f*cosf(t*PI/10)-20*raise-camera_flash(t)};
}

// Draw between the shirt and the near fin, in the unmirrored cast cell.
static void held_sprite(Texture2D tex, Rectangle box)
{
    rlSetTexture(tex.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    for (int i = 0; i < 4; ++i) {
        float u = i >= 2, v = i == 1 || i == 2;
        rlTexCoord2f(u,v);
        rlVertex3f(box.x+u*box.width,box.y+v*box.height,-.41f);
    }
    rlEnd();
    rlSetTexture(0);
}

static void camera_straps(float x, float y)
{
    // Let the two straps go slack as the camera rises past the collar.
    float slack = ramp(y,1,20);
    rlCheckRenderBatchLimit(64);
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    rlColor4ub(39,35,55,255);
    for (int side = -1; side <= 1; side += 2) {
        Vector2 a = {x+3+side*8,y-16}, b = {6+side*10,-6};
        Vector2 p = a, normal = {0};
        for (int i = 0; i <= 8; ++i) {
            float u = i/8.f, bow = 4*u*(1-u)*slack, slope = 4*(1-2*u)*slack;
            Vector2 q = {a.x+(b.x-a.x)*u+side*bow*2,a.y+(b.y-a.y)*u+bow*7};
            float dx = b.x-a.x+side*slope*2, dy = b.y-a.y+slope*7;
            float w = .82f/fmaxf(.01f,hypotf(dx,dy));
            Vector2 n = {-dy*w,dx*w};
            if (i) {
                rlVertex3f(p.x+normal.x,p.y+normal.y,-.44f);
                rlVertex3f(p.x-normal.x,p.y-normal.y,-.44f);
                rlVertex3f(q.x-n.x,q.y-n.y,-.44f);
                rlVertex3f(q.x+n.x,q.y+n.y,-.44f);
            }
            p = q;
            normal = n;
        }
    }
    rlEnd();
    rlSetTexture(0);
}

void held_prop(const Cast *cast, int who, Vector2 hip, Vector2 grip, float scale)
{
    Texture2D tex = who == DAVE ? cast->camera : cast->bun;
    if (!tex.id) return;
    rlPushMatrix();
    rlTranslatef(grip.x,grip.y,0);
    rlScalef(scale,scale,1);
    if (who == DAVE) {
        // Only the straps use solid vertex color. Keep the case and roll
        // in the same cutout pass as the body for clean supersampled edges.
        EndShaderMode();
        camera_straps((hip.x-grip.x)/scale,(hip.y-grip.y)/scale);
        BeginShaderMode(cast->cutout);
        held_sprite(tex,(Rectangle){-6,-12,24,18});
    } else held_sprite(tex,(Rectangle){-11,-15,21.6f,16});
    rlPopMatrix();
}

// Follow the ruled lines of the supplied clipboard, with a little scribble.
enum { BOARD_TILT = -8 };
Vector2 pencil_tip(CriticPose p)
{
    float row = floorf(p.lines), u = p.lines-row;
    float along = u < .86f ? u/.86f : (1-u)/.14f;
    float x = -9+10.5f*along+.5f*sinf(p.lines*61);
    float y = -5+2.8f*row+(u < .86f ? .8f*sinf(p.lines*47) : 2.8f*(1-along));
    float c = cosf(BOARD_TILT*DEG2RAD), s = sinf(BOARD_TILT*DEG2RAD);
    return (Vector2){c*x-s*y,s*x+c*y};
}

static void pencil_part(Vector2 tip, float from, float to, float width, Color color)
{
    // Up and to the left, out of the closed fin.
    static const Vector2 along = {-.56f,-.83f};
    Vector2 a = {tip.x+from*along.x,tip.y+from*along.y}, b = {tip.x+to*along.x,tip.y+to*along.y};
    Vector2 n = {-along.y*width*.5f,along.x*width*.5f};
    rlColor4ub(color.r,color.g,color.b,color.a);
    rlVertex3f(a.x-n.x,a.y-n.y,-.385f);
    rlVertex3f(a.x+n.x,a.y+n.y,-.385f);
    rlVertex3f(b.x+n.x,b.y+n.y,-.385f);
    rlVertex3f(b.x-n.x,b.y-n.y,-.385f);
}

// The far fin holds the board from behind, the near one closes around the pencil.
void held_clipboard(const Cast *cast, Texture2D board, Vector2 grip, CriticPose p, float scale)
{
    if (!board.id || p.notes <= .02f) return;
    rlCheckRenderBatchLimit(32);
    rlPushMatrix();
    rlTranslatef(grip.x,grip.y,0);
    rlScalef(scale*p.notes,scale*p.notes,1);
    rlPushMatrix();
    rlRotatef(BOARD_TILT+30*(1-p.notes),0,0,1);
    held_sprite(board,(Rectangle){-13,-14,20,27.1f});
    rlPopMatrix();
    // The cast's shader ignores plain colors.
    EndShaderMode();
    Vector2 tip = pencil_tip(p);
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    pencil_part(tip,-.4f,11.4f,2.9f,(Color){60,39,48,255});
    pencil_part(tip,1.7f,8.8f,1.6f,(Color){255,196,46,255});
    pencil_part(tip,8.8f,10.8f,1.6f,(Color){238,122,137,255});
    rlEnd();
    rlSetTexture(0);
    BeginShaderMode(cast->cutout);
    rlPopMatrix();
}

static void sightseeing(float t, float s, Color tint)
{
    float flash = camera_flash(t);
    Vector2 bulb = {s*10.4f,-8};
    if (flash > 0) {
        Color glow = Fade(tint,flash*tint.a/255);
        DrawCircleV(bulb,10*flash,Fade(glow,.3f*glow.a/255));
        DrawCircleV(bulb,4.2f*flash,glow);
        for (int i = 0; i < 8; ++i) {
            float a = i*PI/4, r = (i%2 ? 9 : 14)*flash;
            stroke(bulb,(Vector2){bulb.x+r*cosf(a),bulb.y+r*sinf(a)},1.7f,glow);
        }
    }
}

static void fresh_buns(const Art *art, float t, float s, Color tint)
{
    float sniff = bun_sniff(t);
    for (int i = 0; i < 2; ++i) {
        float x = -2+5*i;
        Vector2 p = {s*x,-13};
        for (int j = 1; j <= 14; ++j) {
            float u = j/14.f;
            float curl = 1.8f*sinf(2*PI*u-t*PI/15+i*2);
            Vector2 q = {s*(x+curl-3*u*sniff),-13-u*(13+3*i)};
            stroke(p,q,1.5f-.6f*u,Fade(tint,(1-u*u)*tint.a/255));
            p = q;
        }
    }
    float love = beat(t,50,57,76,88);
    if (love > 0) {
        Texture2D heart = art->ui[UI_HEART];
        float size = 11*love;
        DrawTexturePro(heart,(Rectangle){0,0,heart.width,heart.height},
                       (Rectangle){s*(6+1.5f*sinf(t*.2f)),-28-(t-50)*.5f,size,size},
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
    Vector2 anchor = actor_anchor(art,slot,box,left);
    float s = left ? -1 : 1;
    float t = routine_time(g,who);
    rlPushMatrix();
    rlTranslatef(anchor.x,anchor.y,0);
    if (who == HARRY) {
        rlScalef(box.width/128,box.height/256,1);
        rlTranslatef(-s*60,-142,0);
    } else rlScalef(box.height/75,box.height/75,1);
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
