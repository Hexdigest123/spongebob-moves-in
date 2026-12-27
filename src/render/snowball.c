/* Snow Wars (HEX-790). The clock knows the two ends of a throw in cells.
 * The picture supplies the actual wall, whichever way the house faces. */
#include "game.h"
#include "render/lighting.h"

#include <limits.h>
#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <string.h>

// Last frame in the hand, counted from zero in the two matching source clips.
static const struct { const char *name; int release; } clips[] = {
    [SPONGEBOB] = {"spongebob",43}, [PATRICK] = {"patrick",35}, [SQUIDWARD] = {"squidward",34},
    [PLANKTON] = {"plankton",35}, [SANDY] = {"sandy",31}, [KRABS] = {"krabs",31}
};
enum { SNOW_SLOTS = sizeof clips/sizeof *clips };
_Static_assert(SNOW_SLOTS <= sizeof(unsigned)*CHAR_BIT, "Snowball depth mask needs one bit per thrower");
static const int homes[SNOW_HOUSES] = {PINEAPPLE,ROCK_HOME,MOAI,CHUM_BUCKET,FORT_SQUIDWARD};
enum { BURST = 16, MELT = 60*SIM_HZ, SPLAT_LIFE = 12*SIM_HZ };

bool snow_thrower(int who)
{
    return (unsigned)who < SNOW_SLOTS && clips[who].name;
}

int snow_release(int who)
{
    return snow_thrower(who) ? clips[who].release : -1;
}

int snow_house(int kind)
{
    for (int i = 0; i < SNOW_HOUSES; ++i)
        if (homes[i] == kind) return i;
    return -1;
}

static int find_house(const Game *g, int kind)
{
    for (int i = 0; i < g->town.count; ++i)
        if (g->town.objects[i].kind == kind) return i;
    return -1;
}

static Vector2 center(Object o)
{
    return (Vector2){o.x+.5f,o.y+.5f};
}

float snow_spot_cost(const Game *g, int kind, Cell c)
{
    int i = snow_house(kind) < 0 ? -1 : find_house(g,kind);
    if (i < 0) return INFINITY;
    Vector2 q = center(g->town.objects[i]);
    Vector2 p = project(c.x-q.x,c.y-q.y);
    float x = fabsf(p.x);
    if (x < 96 || x > 320 || p.y < 0 || p.y > 112) return INFINITY;
    float dx = x-176, dy = p.y-24;
    return dx*dx+dy*dy+(p.x > 0 ? 100 : 0);
}

float snow_fight_cost(Cell a, Cell b)
{
    Vector2 p = project((float)b.x-a.x,(float)b.y-a.y);
    float x = fabsf(p.x);
    if (x < 128 || x > 288 || fabsf(p.y) > 48) return INFINITY;
    return (x-192)*(x-192)+3*p.y*p.y;
}

static uint32_t mix_seed(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}

static float unit(uint32_t seed)
{
    return (mix_seed(seed) & 65535)/65535.f;
}

static float ramp(float x)
{
    x = fminf(1,fmaxf(0,x));
    return x*x*(3-2*x);
}

static void melt(Game *g)
{
    for (int i = 0; i < SNOW_HOUSES; ++i) {
        SnowyHouse *h = &g->snowballs.houses[i];
        if (!h->depth && !h->due && !h->splats[0].ticks) continue;
        if (!g->winter.snow || ++h->calm >= MELT || find_house(g,homes[i]) < 0) {
            *h = (SnowyHouse){0};
            continue;
        }
        for (int j = 0; j < SNOW_SPLATS && h->splats[j].ticks; ++j)
            if (++h->splats[j].ticks > SPLAT_LIFE) h->splats[j].ticks = 0;
        float falling = fminf(h->due,.009f);
        h->due -= falling;
        h->depth = fminf(1,h->depth+falling);
        if (h->calm > 5*SIM_HZ) h->depth = fmaxf(0,h->depth-1.f/(MELT-5*SIM_HZ));
    }
}

static void advance_ball(Game *g, Thrower *t)
{
    Snowball *b = &t->ball;
    if (!b->ticks) return;
    if (++b->ticks > b->flight+BURST) {
        *b = (Snowball){0};
        return;
    }
    if (b->aim == AT_HOUSE) {
        int i = find_house(g,b->target);
        // A moved house keeps its snow, but can't drag an airborne ball along.
        if (i < 0 || center(g->town.objects[i]).x != b->to.x || center(g->town.objects[i]).y != b->to.y)
            b->miss = true;
        if (snow_landed(t) && !b->miss && g->winter.snow) {
            SnowyHouse *h = &g->snowballs.houses[snow_house(b->target)];
            memmove(h->splats+1,h->splats,(SNOW_SPLATS-1)*sizeof *h->splats);
            h->splats[0].seed = b->seed;
            h->splats[0].ticks = 1;
            h->splats[0].left = b->from.x-b->from.y < b->to.x-b->to.y;
            h->calm = 0;
            h->due = fminf(1-h->depth,h->due+.15f);
        }
    } else if (snow_landed(t) && !b->miss) {
        g->snowballs.throwers[b->target].struck = 1;
        t->cheer = 1;
    }
}

static bool rival(const Thrower *all, int who)
{
    int other = all[who].target;
    return all[who].aim == AT_RIVAL && other != who && snow_thrower(other) &&
           all[other].aim == AT_RIVAL && all[other].target == who;
}

// End both sides of an interrupted duel before either can land a hit or
// compare turn counts with a new partner. House shots finish independently.
static Vector2 choose(Game *g, int who)
{
    Thrower *all = g->snowballs.throwers, *t = &all[who];
    bool duel = rival(all,who);
    int house = t->aim == AT_HOUSE && snow_house(t->target) >= 0 ? find_house(g,t->target) : -1;
    if ((!duel && house < 0) || t->throwing != t->aim || t->goal != t->target) {
        Snowball last = t->ball;
        *t = (Thrower){.aim=t->aim,.target=t->target};
        if (last.aim == AT_HOUSE) t->ball = last;
        if (!duel && house < 0) return (Vector2){0};
        t->throwing = t->aim;
        t->goal = t->target;
        if (!duel) t->pause = who*7%16;
    }
    return duel ? g->walkers[t->goal].position : center(g->town.objects[house]);
}

static void play(Game *g, int who, Vector2 q)
{
    Thrower *all = g->snowballs.throwers, *t = &all[who];
    bool duel = t->throwing == AT_RIVAL;
    Walker *w = &g->walkers[who];
    Vector2 p = w->position;
    Vector2 span = project(q.x-p.x,q.y-p.y);
    w->left = span.x < 0;
    w->uphill = false;
    if (t->frame == (who == PATRICK ? 55 : 60)) {
        t->frame = 0;
        t->pause = 6+t->ball.seed%13;
    }
    if (t->pause) {
        --t->pause;
        return;
    }
    if (!t->frame && duel) {
        const Thrower *other = &all[t->goal];
        if (t->struck || other->struck || other->frame || other->ball.ticks || t->ball.ticks ||
            t->throws > other->throws || (t->throws == other->throws && who > t->goal)) return;
    }
    if (++t->frame == clips[who].release+2) {
        uint32_t seed = mix_seed((++t->throws)*173u+who*41u+t->goal*11u);
        int flight = 11+(int)fminf(12,hypotf(span.x,span.y)/23);
        // In each three throws by a player there is one chance to duck.
        bool dodge = duel && (t->throws+who)%3 == 0;
        t->ball = (Snowball){1,flight,t->aim,t->target,dodge,p,q,seed};
    }
}

void snow_step(Game *g)
{
    if (g->mode != STORY) return;
    melt(g);
    Thrower *all = g->snowballs.throwers;
    Vector2 end[SNOW_SLOTS];
    for (int i = 0; i < SNOW_SLOTS; ++i) {
        Thrower *t = &all[i];
        if ((t->aim || t->throwing) && snow_thrower(i)) end[i] = choose(g,i);
        if (t->struck && ++t->struck > STRUCK_TICKS) t->struck = 0;
        if (t->cheer && ++t->cheer > 51) t->cheer = 0;
    }
    for (int i = 0; i < SNOW_SLOTS; ++i)
        if (all[i].ball.ticks) advance_ball(g,&all[i]);
    for (int i = 0; i < SNOW_SLOTS; ++i)
        if (all[i].throwing && snow_thrower(i)) play(g,i,end[i]);
}

bool snow_busy(const Game *g, int who)
{
    return snow_thrower(who) && g->mode == STORY && g->snowballs.throwers[who].throwing;
}

float snow_duck(const Game *g, int who)
{
    const Thrower *all = g->snowballs.throwers;
    if (!snow_thrower(who) || !rival(all,who)) return 0;
    const Snowball *b = &all[all[who].target].ball;
    if (!b->ticks || b->aim != AT_RIVAL || !b->miss) return 0;
    float time = b->ticks-b->flight+g->clock.remainder;
    return ramp((time+12)/9)*ramp((14-time)/10);
}

Rectangle snow_shake(const Game *g, int kind, Rectangle box)
{
    int i = snow_house(kind);
    if (i < 0 || g->mode != STORY || !g->winter.snow) return box;
    const SnowyHouse *h = &g->snowballs.houses[i];
    if (h->splats[0].ticks && h->calm < 10) {
        float t = h->calm+g->clock.remainder;
        float kick = sinf(t*.98f)*ramp(1-t/10);
        box.x += box.width*(h->splats[0].left ? .023f : -.023f)*kick;
    }
    return box;
}

/* ---- painted snow -------------------------------------------------------- */

static const Color rim = {96,152,200,255}, ice = {168,216,248,255}, frost = {222,244,255,255};

static void dot(Vector2 p, float size)
{
    DrawCircleV(p,size,rim);
    DrawCircleV((Vector2){p.x,p.y-size*.07f},.80f*size,ice);
    DrawCircleV((Vector2){p.x+.07f*size,p.y-.18f*size},.66f*size,WHITE);
}

// Each lobe shares the outline and shaded lower edge with the rest of the splash.
static void splat(Vector2 p, float r, uint32_t seed)
{
    if (r < .45f) return;
    for (int layer = 0; layer < 3; ++layer) {
        Color c = !layer ? rim : layer == 1 ? ice : WHITE;
        float edge = r*(1-.09f*layer);
        Vector2 q = {p.x,p.y-.08f*r*layer};
        DrawCircleV(q,edge,c);
        for (int i = 0; i < 9; ++i) {
            float a = 2*PI*(i+unit(seed+i)*.6f)/9;
            float size = (.38f+.25f*unit(seed+10+i))*r;
            float reach = (.76f+.28f*unit(seed+20+i))*r;
            Vector2 v = {q.x+reach*cosf(a),q.y+reach*sinf(a)*.83f};
            DrawCircleV(v,size+edge-r,c);
        }
        float x = q.x+(.64f*unit(seed+36)-.32f)*r;
        float drop = r*(1.45f+.55f*unit(seed+38));
        float radius = (.27f-.08f*layer)*r;
        DrawLineEx((Vector2){x,q.y+.7f*r},(Vector2){x,q.y+drop},2*radius,c);
        DrawCircleV((Vector2){x,q.y+drop},radius,c);
    }
    dot((Vector2){p.x+1.6f*r,p.y-.6f*r},r*.21f);
    dot((Vector2){p.x-1.42f*r,p.y-r},r*.24f);
}

void draw_struck(const Thrower *t, Vector2 foot, float height, float scale)
{
    float time = t->struck, h = scale*height;
    float cover = ramp(time/4)*ramp((72-time)/27);
    if (!cover) return;
    // Keep the alpha already written by the body, even through the shake.
    rlDisableDepthTest();
    rlSetBlendFactorsSeparate(RL_DST_ALPHA,RL_ONE_MINUS_SRC_ALPHA,RL_ZERO,RL_ONE,RL_FUNC_ADD,RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    float sway = .12f*sinf(time*1.17f)*ramp((time-38)/9);
    float slip = ramp((time-6)/20);
    Vector2 head = {foot.x+h*(.07f+sway),foot.y-h*(.66f-.16f*slip)};
    splat(head,h*(.20f-.065f*slip)*cover,17);
    splat((Vector2){foot.x-h*.08f,foot.y-.37f*h},h*.115f*cover,41);
    splat((Vector2){foot.x+h*(.2f+sway),foot.y-.83f*h},h*.075f*cover,72);
    EndBlendMode();
    rlEnableDepthTest();
}

// Use the original illustration's coordinates, even on a mirrored wall. The
// same deterministic point anchors a flying ball, its burst and its deposit.
static Vector2 wall_point(const Image *mask, int kind, uint32_t seed)
{
    float top = kind == PINEAPPLE ? 86 : kind == MOAI ? 35 : kind == CHUM_BUCKET ? 65 : 56;
    for (int n = 0; n < 16; ++n) {
        float x = 28+164*unit(seed+2*n), y = top+(175-top)*unit(seed+2*n+1);
        bool solid = true;
        for (int j = -1; j <= 1; ++j) {
            int u = (int)((x+10*j)*mask->width/220);
            int v = (int)(y*mask->height/220);
            if (GetImageColor(*mask,u,v).a < 180) solid = false;
        }
        if (solid) return (Vector2){x,y};
    }
    return (Vector2){110,130};
}

// Roof lines and projecting ledges traced on the 220 grid of lighting.c.
// The signed bend is the sag in the middle; the cap follows its curved lip.
typedef struct { int kind; float x,y,end,bottom,bend,r; bool front; } Ledge;
static const Ledge ledges[] = {
    {PINEAPPLE,18,119,57,82,-4,7,false}, {PINEAPPLE,157,83,200,115,-5,7,false},
    {PINEAPPLE,46,49,150,55,14,5,false}, {PINEAPPLE,72,123,110,122,-5,3,false},
    {PINEAPPLE,145,176,178,171,-6,3,true},
    {MOAI,61,23,176,23,-19,10,false}, {MOAI,45,104,75,103,-4,4,false},
    {MOAI,99,94,196,76,6,6,true},
    {ROCK_HOME,36,95,184,99,-40,12,false}, {ROCK_HOME,77,32,142,8,-2,3,true},
    {CHUM_BUCKET,55,12,135,12,-9,7,false}, {CHUM_BUCKET,7,92,211,91,-18,8,false},
    {CHUM_BUCKET,22,105,202,105,14,4,false},
    {FORT_SQUIDWARD,38,73,170,73,-20,11,false}, {FORT_SQUIDWARD,35,83,174,84,10,5,false},
    {FORT_SQUIDWARD,150,190,188,190,-5,4,false}
};

static Vector2 on_picture(Rectangle b, Vector2 v, bool flip)
{
    return (Vector2){b.x+b.width*(flip ? 220-v.x : v.x)/220,b.y+b.height*v.y/220};
}

static void roof(int kind, int facing, Rectangle b, float depth, float scale)
{
    if (depth <= .12f) return;
    float size = sqrtf((depth-.12f)/.88f);
    for (size_t j = 0; j < sizeof ledges/sizeof *ledges; ++j) {
        Ledge l = ledges[j];
        if (l.kind != kind || (l.front && (facing & 2))) continue;
        for (int layer = 0; layer < 4; ++layer) {
            Color c = layer == 0 ? rim : layer == 1 ? ice : layer == 2 ? frost : WHITE;
            for (int i = 0; i <= 48; ++i) {
                float u = i/48.f;
                float x = l.x+(l.end-l.x)*u;
                float y = l.y+(l.bottom-l.y)*u+4*u*(1-u)*l.bend;
                Vector2 p = on_picture(b,(Vector2){x,y},false);
                float r = l.r*scale*size*(.84f+.17f*cosf(i*.785f)+.12f*sinf(i*.285f));
                r *= .55f+.45f*ramp(fminf(i,48-i)/8.f);
                p.y -= r*.114f*layer;
                DrawCircleV(p,r*(1-layer*.10f),c);
            }
        }
    }
}

static void paint_house(const Game *g, const Art *art, Object o, int facing, int index)
{
    const SnowyHouse *h = &g->snowballs.houses[index];
    const Image *mask = object_mask(g,art,o,facing);
    if (!mask->data || mask->width <= 0 || mask->height <= 0) return;
    Cast *cast = art->cast;
    RenderTexture2D *sheet = &cast->snow_sheet[index];
    if (!sheet->id) {
        int width = (int)(catalog[o.kind].width*3);
        *sheet = LoadRenderTexture(width,width*mask->height/mask->width);
        if (!IsRenderTextureValid(*sheet)) {
            if (sheet->id) UnloadRenderTexture(*sheet);
            *sheet = (RenderTexture2D){0};
            return;
        }
        SetTextureFilter(sheet->texture,TEXTURE_FILTER_BILINEAR);
    }
    cast->snow_visible[index] = true;
    Rectangle b = {0,0,sheet->texture.width,sheet->texture.height};
    float scale = b.width/catalog[o.kind].width;
    BeginTextureMode(*sheet);
    ClearBackground(BLANK);
    roof(o.kind,facing,b,h->depth,scale);
    for (int i = SNOW_SPLATS-1; i >= 0; --i) {
        if (!h->splats[i].ticks) continue;
        float t = h->splats[i].ticks-1+g->clock.remainder;
        uint32_t seed = h->splats[i].seed;
        float size = scale*(5.8f+unit(seed+61)*3);
        float swell = .7f+.55f*ramp(t/4)-.25f*ramp((t-4)/8);
        Vector2 p = on_picture(b,wall_point(mask,o.kind,seed),false);
        p.y += scale*(4+unit(seed+79)*9)*ramp((t-7)/82);
        splat(p,size*swell*ramp((SPLAT_LIFE-t)/120),seed);
    }
    if (h->depth > .18f) {
        Vector2 p = on_picture(b,snow_threshold(o.kind,facing),false);
        float w = scale*42*sqrtf((h->depth-.18f)/.82f);
        DrawTexturePro(cast->snow_heap,(Rectangle){0,0,cast->snow_heap.width,cast->snow_heap.height},
                       (Rectangle){p.x-.5f*w,p.y-.42f*w,w,w*.57f},(Vector2){0},0,WHITE);
    }
    // Destination-in: preserve only snow inside this particular elevation.
    Texture2D texture = (facing & 2) ? art->rear[o.kind] : art->objects[o.kind];
    if (o.kind == FORT_SQUIDWARD) texture = cast->tower; // Ignore the flakes crossing the roof.
    if (o.kind == ROCK_HOME && mask != &art->masks[o.kind] && mask != &art->rear_masks[o.kind])
        texture = (facing & 2) ? art->lifted_rear : art->lifted_rock;
    rlSetBlendFactorsSeparate(RL_ZERO,RL_SRC_ALPHA,RL_ZERO,RL_SRC_ALPHA,RL_FUNC_ADD,RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    DrawTexturePro(texture,(Rectangle){0,0,texture.width,texture.height},b,(Vector2){0},0,WHITE);
    EndBlendMode();
    EndTextureMode();
}

void draw_house_snow(const Art *art, int kind, int facing, Rectangle box)
{
    int i = snow_house(kind);
    if (i < 0 || !art->cast || !art->cast->snow_visible[i]) return;
    Texture2D snow = art->cast->snow_sheet[i].texture;
    DrawTexturePro(snow,(Rectangle){0,0,(facing & 1) ? -snow.width : snow.width,-snow.height},box,(Vector2){0},0,WHITE);
}

/* ---- flight and impact --------------------------------------------------- */

static void burst(Vector2 p, float z, float age, uint32_t seed)
{
    float u = age/BURST;
    if (u >= 1) return;
    for (int i = 0; i < 13; ++i) {
        float angle = 2*PI*(i+unit(seed+i))/13;
        float distance = z*(6+(23+23*unit(seed+i+13))*u);
        float radius = z*(1-u)*(1.7f+3.8f*unit(seed+i+26));
        Vector2 v = {p.x+cosf(angle)*distance,p.y+sinf(angle)*distance+z*(38*u*u-19*u)};
        dot(v,radius);
    }
}

static Vector2 landing(const Game *g, const Art *art, const Snowball *b, Vector2 q, float z)
{
    if (b->aim == AT_HOUSE) {
        int i = find_house(g,b->target);
        if (b->miss || i < 0) return q;
        Object o = g->town.objects[i];
        int facing = g->town.flipped[i];
        const Image *mask = object_mask(g,art,o,facing);
        if (!mask->data) return q;
        return on_picture(object_box(g,art,o,facing),wall_point(mask,o.kind,b->seed),facing & 1);
    }
    Rectangle body = resident_box(g,b->target);
    if (b->miss) {
        float dir = b->from.x-b->from.y < b->to.x-b->to.y ? 1 : -1;
        return (Vector2){q.x+dir*z*98,q.y+z*13};
    }
    return (Vector2){q.x,q.y-body.height*.64f};
}

static void flight(const Game *g, const Art *art, int who, Vector2 q, float u, float age)
{
    const Snowball *b = &g->snowballs.throwers[who].ball;
    float z = zoom_scale(g->camera.zoom);
    Vector2 end = landing(g,art,b,q,z);
    if (age >= 0) {
        burst(end,z,age,b->seed);
        return;
    }
    Rectangle hand = art->cast->release[who];
    Vector2 p = cell_screen(g->camera,b->from.x,b->from.y);
    float dir = p.x < q.x ? 1 : -1;
    p.x += dir*z*(hand.x+.5f*hand.width);
    p.y += z*(hand.y+.5f*hand.height);
    float arc = b->miss && b->aim == AT_RIVAL ? 91*z : 24*z+.11f*fabsf(end.x-p.x);
    Vector2 at = {p.x+(end.x-p.x)*u,p.y+(end.y-p.y)*u-4*arc*u*(1-u)};
    float size = z*fminf(16,hand.height)*(1+.12f*sinf(PI*u));
    for (int i = 1; i < 4; ++i) {
        float f = fmaxf(0,u-i*.043f);
        if (f > 0) {
            Vector2 v = {p.x+(end.x-p.x)*f,p.y+(end.y-p.y)*f-4*arc*f*(1-f)};
            DrawCircleV(v,(4-i)*size*.088f,Fade(frost,1-i*.22f));
        }
    }
    Texture2D tex = art->cast->wand;
    Rectangle src = {0,0,tex.width*.169027f,tex.height*.15733f};
    DrawTexturePro(tex,src,(Rectangle){at.x,at.y,size*1.07f,size},(Vector2){size*.535f,size*.5f},
                   dir*u*400,WHITE);
}

// One bit per thrower. The street and light pass use the same point below
// the arc, with a tie in front of the destination for the impact.
unsigned snow_ahead(const Game *g, float depth)
{
    if (g->mode != STORY) return 0;
    unsigned mask = 0;
    for (int i = 0; i < SNOW_SLOTS; ++i) {
        const Thrower *t = &g->snowballs.throwers[i];
        const Snowball *b = &t->ball;
        float base;
        if (b->ticks) {
            float u = fminf(1,(b->ticks+g->clock.remainder)/b->flight);
            Vector2 from = cell_screen(g->camera,b->from.x,b->from.y);
            Vector2 to = cell_screen(g->camera,b->to.x,b->to.y);
            base = from.y+(to.y-from.y)*u;
        } else if (t->struck >= 43 && t->struck < 72 && g->winter.snow) {
            Rectangle body = resident_box(g,i);
            base = body.y+body.height;
        } else continue;
        if (base+.5f > depth) mask |= 1u << i;
    }
    return mask;
}

void draw_snowballs(const Game *g, const Art *art, unsigned mask)
{
    if (!mask || !art->cast) return;
    for (int i = 0; i < SNOW_SLOTS; ++i) {
        if (!(mask & (1u << i))) continue;
        const Thrower *t = &g->snowballs.throwers[i];
        const Snowball *b = &t->ball;
        if (b->ticks) {
            float age = b->ticks-b->flight+g->clock.remainder;
            float u = fminf(1,1+age/b->flight);
            flight(g,art,i,cell_screen(g->camera,b->to.x,b->to.y),u,age);
        } else {
            Rectangle body = resident_box(g,i);
            Vector2 p = {body.x+.5f*body.width,body.y+.4f*body.height};
            float age = t->struck-43+g->clock.remainder;
            burst(p,zoom_scale(g->camera.zoom)*.83f,fmodf(age,15),i+(int)(age/15));
        }
    }
}

/* ---- assets and offscreen sheets ---------------------------------------- */

static bool load_rig(RigData *r, const char *name, const char *suffix, int count)
{
    char path[1024];
    snprintf(path,sizeof path,"%sassets/desktop/rigs/%s%s.rig",GetApplicationDirectory(),name,suffix);
    if (rig_load(r,path) && r->clips[0].count == count) return true;
    TraceLog(LOG_WARNING,"Missing or invalid Snow Wars model: %s",path);
    return false;
}

bool snow_init(Cast *cast)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!snow_thrower(i)) continue;
        RigData *r = &cast->throw_rig[i], *body = &cast->models[i];
        if (!load_rig(r,clips[i].name,"-snow",i == PATRICK ? 55 : 60) || r->vertices != 5 ||
            r->bones-1 > body->bones || rig_joint(r,"BN_SNOWBALL") != r->bones-1) return false;
        for (int j = 0; j < r->bones-1; ++j)
            if (strcmp(r->names[j],body->names[j])) return false;
    }
    if (!load_rig(&cast->fort,"fort-squidward","",60)) return false;
    cast->fort_sheet = LoadRenderTexture(292,816);
    if (!IsRenderTextureValid(cast->fort_sheet)) return false;
    GenTextureMipmaps(&cast->fort_sheet.texture);
    SetTextureFilter(cast->fort_sheet.texture,TEXTURE_FILTER_TRILINEAR);
    cast->fort_frame = -1;
    return true;
}

void snow_free(Cast *cast)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) rig_free(&cast->throw_rig[i]);
    for (int i = 0; i < SNOW_HOUSES; ++i)
        if (cast->snow_sheet[i].id) UnloadRenderTexture(cast->snow_sheet[i]);
    rig_free(&cast->fort);
    if (cast->fort_sheet.id) UnloadRenderTexture(cast->fort_sheet);
    if (cast->tower.id) UnloadTexture(cast->tower);
    if (cast->fort_parts.id) UnloadTexture(cast->fort_parts);
    if (cast->snow_heap.id) UnloadTexture(cast->snow_heap);
}

static void pose_fort(const Game *g, Cast *cast)
{
    int frame = g->clock.ticks%60;
    if (cast->fort_frame == frame || (cast->fort_frame >= 0 && find_house(g,FORT_SQUIDWARD) < 0 &&
                                      !(g->tool == PLACE && g->preview.kind == FORT_SQUIDWARD))) return;
    cast->fort_frame = frame;
    RigMatrix pose[48];
    rig_sample(&cast->fort,0,frame,pose);
    // The cloud and eight falling flakes from the parts sheet go behind the
    // dome, so each flake disappears as soon as it reaches the curved roof.
    pose_sheet(&cast->fort,pose,cast->fort_parts,cast->cutout,cast->fort_sheet,
               (Vector2){152,6},(Vector2){-125,125});
    BeginTextureMode(cast->fort_sheet);
    DrawTexturePro(cast->tower,(Rectangle){0,164,292,-652},(Rectangle){0,0,292,652},(Vector2){0},0,WHITE);
    EndTextureMode();
    GenTextureMipmaps(&cast->fort_sheet.texture);
}

void pose_snowballs(const Game *g, const Art *art)
{
    Cast *cast = art->cast;
    pose_fort(g,cast);
    for (int i = 0; i < SNOW_HOUSES; ++i) {
        cast->snow_visible[i] = false;
        const SnowyHouse *h = &g->snowballs.houses[i];
        if (g->mode != STORY || !g->winter.snow || (!h->splats[0].ticks && h->depth <= .12f)) continue;
        int id = find_house(g,homes[i]);
        if (id >= 0) paint_house(g,art,g->town.objects[id],g->town.flipped[id],i);
    }
}
