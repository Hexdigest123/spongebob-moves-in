/* The boardwalk on the east side of town (HEX-283): supplied planks and beams
 * over painted water. Patchy's town has a smaller one in the west (HEX-280).
 *
 * Points are (a,d): a runs south along the shore and d away from it, in cells
 * from the shore's north end. Everything that rests is built once per column.
 * A frame projects what the camera can see of it and moves the foam. */
#include "render/boardwalk.h"
#include "render/ground.h"
#include "render/lighting.h"
#include "render/patchy.h"
#include "render/scenery.h"
#include "core/scenery.h"

#include <math.h>
#include <rlgl.h>
#include <stddef.h>

#define APRON 1.15f // Open water beyond the beams.
#define TUCK .0625f // The outer tile's planks stop 8 texels short. Slide the beam over the gap.
#define REACH 1.7f // From the beams to the last trace of the bank.

// Flat colors taken from the edge tiles: open water, and the shade under the deck.
static const Color open_water = {16,109,106,255}, shaded_water = {32,60,57,255};

enum { OUTLINE = 640, QUADS = 1300, RUNS = 24, PAINT = -1 };
typedef struct { Vector2 at[4], uv[4]; Color light[4]; float from, to; } Quad; // Spans a = from..to.
typedef struct { int tile, first, count; } Run; // Consecutive quads with one texture.
// In cells. The planks run from the column at the shore to the given side, 1 for
// east. In the west the deck hides its own far side: no beams there.
typedef struct { int shore, top, length, deep, side; } Deck;
// The waterline at rest. No beach where the bank slips under the first planks.
typedef struct { Vector2 at, out; float beach; Color light; } Shore;

static struct {
    Deck deck; // The sand's light depends on the place, too.
    float far; // Where planks and beams end.
    Quad quads[QUADS];
    Run runs[RUNS];
    int quad_count, run_count, above; // Runs from above on cover the bank.
    Shore shore[OUTLINE+1];
    int open; // Outline points before the bank turns in under the shore.
} shape;

// Across the bank, in cells from the waterline: shallows, foam, wet sand and a
// pale rim like the one around bought land. The first five move with the foam.
enum { STOPS = 9, WET = 5 };
static const struct { float at; Color c; } bank[STOPS] = {
    {-.34f,{16,109,106,0}}, {-.05f,{98,166,148,190}},
    {-.05f,{226,235,212,255}}, {.01f,{226,235,212,255}},
    {.01f,{196,168,122,255}}, {.09f,{214,190,152,255}},
    {.09f,{246,226,205,255}}, {.27f,{246,226,205,255}}, {.31f,{246,226,205,0}}
};

Strip boardwalk_state(const Game *game)
{
    if (game->mode != STORY || !game->city) return (Strip){0};
    Boardwalk b = city_boardwalk(game->city);
    return (Strip){b.column*DAY_EDGE,STRIP_DEEP+STRIP_BANK,b.owned};
}

/* ---- geometry, once per column -------------------------------------------- */

static Color mixed(Color light, Color c)
{
    return (Color){light.r*c.r/255,light.g*c.g/255,light.b*c.b/255,c.a};
}

static Color light_at(Vector2 p, Color c)
{
    const Deck *deck = &shape.deck;
    float x = (float)(deck->shore+deck->side*((double)p.y-.5)), y = deck->top-.5f+p.x;
    return sand_light(x,y,mixed(PATH_TINT,c));
}

static void run(int tile)
{
    shape.runs[shape.run_count++] = (Run){tile,shape.quad_count,0};
}

// Takes its corners in either direction. rlgl draws only one of them.
static void quad(const Vector2 at[4], const Vector2 uv[4], const Color c[4])
{
    Quad *q = &shape.quads[shape.quad_count++];
    ++shape.runs[shape.run_count-1].count;
    float area = 0;
    q->from = q->to = at[0].x;
    for (int i = 0; i < 4; ++i) {
        Vector2 p = at[i], n = at[(i+1)%4];
        area += p.x*n.y-n.x*p.y;
        q->from = fminf(q->from,p.x);
        q->to = fmaxf(q->to,p.x);
    }
    for (int i = 0; i < 4; ++i) {
        int j = shape.deck.side*area < 0 ? (4-i)%4 : i; // Both ways fan out from the first corner.
        q->at[i] = at[j];
        q->uv[i] = uv ? uv[j] : (Vector2){0};
        q->light[i] = light_at(at[j],c[j]);
    }
}

static void paint(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color ca, Color cb, Color cc, Color cd)
{
    quad((Vector2[]){a,b,c,d},NULL,(Color[]){ca,cb,cc,cd});
}

/* Planks run away from the shore. A post, and the cut end of a beam, lie along
 * the tile's falling diagonal: they stand upright only where u climbs the
 * screen and v descends. Away from an eastern shore, reverse u for the beams at
 * the south end, and give the long side a quarter turn as well. */
typedef enum { PLANKS, END_BEAM, SIDE_BEAM } Grain;

// Corners are fractions of the tile, so a cropped tile keeps its scale.
static void tile_part(float a, float d, const Vector2 part[4], Grain grain, Color c)
{
    const float h = .5f/128;
    const bool reversed = grain == END_BEAM && shape.deck.side > 0;
    Vector2 at[4], uv[4];
    for (int i = 0; i < 4; ++i) {
        float s = part[i].x, t = part[i].y;
        Vector2 texel = grain == SIDE_BEAM ? (Vector2){1-s,t} : (Vector2){reversed ? 1-t : t,s};
        at[i] = (Vector2){a+s,d+t};
        uv[i] = (Vector2){h+texel.x*(1-2*h),h+texel.y*(1-2*h)};
    }
    quad(at,uv,(Color[]){c,c,c,c});
}

static void tile_box(float a, float d, float s, float t, Grain grain, Color c)
{
    tile_part(a,d,(Vector2[]){{0,0},{s,0},{s,t},{0,t}},grain,c);
}

static BoardwalkTile plank(int a, int d)
{
    // The original map uses the second shore on 16 of 36 cells and the
    // nailed planks on 41 of 144.
    uint32_t h = cell_hash(a*5+17,d*3-29);
    if (!d) return h%9 < 4 ? PLANK_SHORE2 : PLANK_SHORE;
    if (d == shape.deck.deep-1) return PLANK_OUTER;
    return h%7 < 2 ? PLANK_INNER2 : PLANK_INNER;
}

// One texture at a time, or the batch breaks on almost every cell.
static void build_deck(void)
{
    for (BoardwalkTile tile = PLANK_SHORE; tile <= PLANK_OUTER; ++tile) {
        run(tile);
        for (int a = 0; a < shape.deck.length; ++a)
            for (int d = 0; d < shape.deck.deep; ++d)
                if (plank(a,d) == tile) tile_box(a,d,1,1,PLANKS,WHITE);
    }
}

// Posts on every second cell, as in the original.
static void build_beams(void)
{
    const int deep = shape.deck.deep, length = shape.deck.length;
    const float side = deep-TUCK;
    for (int post = 0; post < 2; ++post) {
        run(post ? BEAM_POST : BEAM_PLAIN);
        for (int d = 0; d < deep; ++d)
            if (d%2 != post) tile_box(length,d,1,d == deep-1 ? 1-TUCK : 1,END_BEAM,WHITE);
        if (shape.deck.side < 0) continue;
        for (int a = 1; a < length; ++a)
            if (a%2 == post) tile_box(a,side,1,1,SIDE_BEAM,WHITE);
        // No supplied tile turns the corner nearest the camera. The two beams
        // meet along the upright diagonal of one more cell.
        if (post) continue;
        tile_part(length,side,(Vector2[]){{0,0},{1,0},{1,1},{1,1}},END_BEAM,WHITE);
        tile_part(length,side,(Vector2[]){{0,0},{1,1},{1,1},{0,1}},SIDE_BEAM,WHITE);
    }
    if (shape.deck.side < 0) return;
    run(BEAM_CORNER);
    tile_box(0,side,1,1,SIDE_BEAM,WHITE);
}

// The bank runs under both ends of the shore, and the beam comes out of it at
// the near one. Put those pieces back on top.
static void build_shore_ends(void)
{
    const float w = 16/128.f, h = 27/128.f;
    const int length = shape.deck.length;
    run(plank(0,0));
    tile_box(0,0,1,1,PLANKS,WHITE);
    run(plank(length-1,0));
    tile_box(length-1,0,1,1,PLANKS,WHITE);
    if (shape.deck.side < 0) { // The tile was made for this side.
        run(BEAM_POST_SHORE);
        tile_box(length,0,1,1,END_BEAM,WHITE);
        return;
    }
    // The first post stands in front of the bank: cut it out along its outline.
    static const float post[5][2] = {{27,87},{27,124},{102,49},{102,28},{89,25}};
    Vector2 p[5];
    for (int i = 0; i < 5; ++i) p[i] = (Vector2){post[i][0]/128,1-post[i][1]/128};
    run(BEAM_POST);
    tile_part(length,0,(Vector2[]){p[0],p[1],p[2],p[3]},END_BEAM,WHITE);
    tile_part(length,0,(Vector2[]){p[0],p[3],p[4],p[4]},END_BEAM,WHITE);
    run(BEAM_PLAIN);
    tile_box(length,0,h,1,END_BEAM,WHITE);
    // With u reversed the tile would have its sand at the wrong end. Lay just
    // that corner of it over the beam, the right way round. Its sand is lighter
    // than the shore's; bring it down to the same color.
    run(BEAM_POST_SHORE);
    tile_box(length,0,h,w,PLANKS,(Color){238,238,245,255});
}

// A rounded rectangle around the beams, loosened by two slow waves so that the
// bank never reads as a ruler line.
static void trace_shore(void)
{
    typedef struct { Vector2 at, from, to; float length, radius; } Stretch; // radius 0: straight
    const int length = shape.deck.length;
    const float left = -APRON, right = length+1+APRON, near = .13f;
    const float far = shape.far+APRON, r = 1.7f, s = .6f;
    const Stretch path[] = {
        {{left,near+s},{0,1},{0,0},far-r-near-s,0}, {{left+r,far-r},{-1,0},{0,1},r*PI/2,r},
        {{left+r,far},{1,0},{0,0},right-left-2*r,0}, {{right-r,far-r},{0,1},{1,0},r*PI/2,r},
        {{right,far-r},{0,-1},{0,0},far-r-near-s,0}, {{right-s,near+s},{1,0},{0,-1},s*PI/2,s},
        {{right-s,near},{-1,0},{0,0},right-left-2*s,0}, {{left+s,near+s},{0,-1},{-1,0},s*PI/2,s}
    };
    float total = 0, start = 0, open = 0;
    for (int i = 0; i < 8; ++i) {
        total += path[i].length;
        if (i < 5) open = total;
    }
    shape.open = (int)(OUTLINE*open/total);
    for (int i = 0, k = 0; i <= OUTLINE; ++i) {
        float at = total*i/OUTLINE;
        while (k < 7 && at > start+path[k].length) start += path[k++].length;
        const Stretch *t = &path[k];
        Shore *o = &shape.shore[i];
        float along = at-start;
        if (t->radius) {
            float turn = along/t->radius;
            o->out = (Vector2){t->from.x*cosf(turn)+t->to.x*sinf(turn),t->from.y*cosf(turn)+t->to.y*sinf(turn)};
            o->at = (Vector2){t->at.x+o->out.x*t->radius,t->at.y+o->out.y*t->radius};
        } else {
            o->at = (Vector2){t->at.x+t->from.x*along,t->at.y+t->from.y*along};
            o->out = (Vector2){-t->from.y,t->from.x};
        }
        float turn = 2*PI*i/OUTLINE;
        float wave = .10f*sinf(43*turn)+.05f*sinf(91*turn+1.1f);
        // The deck brings its own shore. Let the bank slip under its first cell.
        bool shore = o->at.y < 1;
        float in = shore ? fminf(o->at.x,length-o->at.x) : -1;
        o->beach = in <= 0 ? 1 : fmaxf(0,1-in*1.2f);
        if (shore) wave *= .45f;
        o->at.x += o->out.x*wave;
        o->at.y += o->out.y*wave;
        o->light = light_at(o->at,WHITE);
    }
}

// The open water reaches a little beyond its line at rest, under the wet sand.
static Vector2 bank_point(const Shore *s, float out)
{
    return (Vector2){s->at.x+s->out.x*out*s->beach,s->at.y+s->out.y*out*s->beach};
}

static Vector2 below_deck(Vector2 p)
{
    return (Vector2){fminf(fmaxf(p.x,.5f),shape.deck.length+.5f),fminf(fmaxf(p.y,.5f),shape.far-.5f)};
}

static void build_water(void)
{
    const Color dark = shaded_water, none = {dark.r,dark.g,dark.b,0}, sea = open_water;
    const int deep = shape.deck.deep;
    const float reach = .75f, end = shape.deck.length+1, fade = .72f, beams = shape.far;
    run(PAINT);
    for (int i = 0; i < OUTLINE; ++i) {
        const Shore *s = &shape.shore[i], *t = &shape.shore[i+1];
        if (!s->beach && !t->beach) continue;
        paint(bank_point(s,.07f),bank_point(t,.07f),below_deck(t->at),below_deck(s->at),sea,sea,sea,sea);
    }
    // The tiles are dark for one whole cell under the deck. Let that shade run
    // out instead of ending on a line.
    const bool open = shape.deck.side > 0;
    for (int a = 1; open && a <= shape.deck.length; ++a)
        paint((Vector2){a,beams},(Vector2){a+1,beams},(Vector2){a+1,beams+reach},(Vector2){a,beams+reach},
              dark,dark,none,none);
    paint((Vector2){end,beams},(Vector2){end+reach,beams},(Vector2){end+reach*.7f,beams+reach*.7f},
          (Vector2){end,beams+reach},dark,none,none,none);
    if (open) paint((Vector2){1-fade,beams},(Vector2){1,beams},(Vector2){1,beams+reach},
                    (Vector2){1-fade*.6f,beams+reach*.6f},none,dark,none,none);
    for (int d = 0; d < deep; ++d) {
        float far = d == deep-1 ? beams : d+1;
        paint((Vector2){end,d},(Vector2){end+reach,d},(Vector2){end+reach,far},(Vector2){end,far},dark,none,none,dark);
    }
}

// The same shade across the bright tile at the far corner.
static void build_corner_shade(void)
{
    const Color dark = shaded_water, none = {dark.r,dark.g,dark.b,0};
    const float lip = 27/128.f, fade = .72f, beams = shape.far;
    if (shape.deck.side < 0) return;
    run(PAINT);
    paint((Vector2){1-fade,beams-1+lip},(Vector2){1,beams-1+lip},(Vector2){1,beams},(Vector2){1-fade,beams},
          none,dark,dark,none);
}

static float far_side(Deck deck) { return deck.deep+(deck.side > 0)-TUCK; }

static void build(Deck deck)
{
    shape.deck = deck;
    shape.far = far_side(deck);
    shape.quad_count = shape.run_count = 0;
    trace_shore();
    build_water();
    build_deck();
    build_beams();
    shape.above = shape.run_count;
    build_corner_shade();
    build_shore_ends();
}

/* ---- drawing ---------------------------------------------------------------- */

typedef struct {
    Basis basis;
    Vector2 corner; // Grid position of (0,0) from the basis' offset.
    Rectangle view;
    float first, last; // Range of a the view can touch.
    int side;
} Sight;

static Vector2 spot(const Sight *s, Vector2 p)
{
    return grid_point(&s->basis,s->corner.x+s->side*p.y,s->corner.y+p.x);
}

// The strip and the view are both parallelograms. They are apart if they are
// apart along the sides of one of them.
static bool in_sight(Deck deck, TownCamera camera, Sight *s)
{
    Cell center;
    if (!landscape_center(camera,&center)) return false;
    const Basis b = s->basis = ground_basis(camera,center);
    const Rectangle v = s->view = view_bounds();
    s->side = deck.side;
    s->corner = (Vector2){(float)((double)deck.shore-b.offset.x)-.5f*deck.side,
                          (float)((double)deck.top-b.offset.y)-.5f};
    const Vector2 lo = {-REACH,-REACH}, hi = {deck.length+1+REACH,far_side(deck)+REACH};

    float det = b.ex.x*b.ey.y-b.ex.y*b.ey.x, d0 = INFINITY, d1 = -INFINITY;
    s->first = INFINITY;
    s->last = -INFINITY;
    for (int i = 0; i < 4; ++i) {
        float x = v.x+(i & 1)*v.width-b.origin.x, y = v.y+(i >> 1)*v.height-b.origin.y;
        float d = deck.side*((x*b.ey.y-y*b.ey.x)/det-s->corner.x), a = (b.ex.x*y-b.ex.y*x)/det-s->corner.y;
        d0 = fminf(d0,d);
        d1 = fmaxf(d1,d);
        s->first = fminf(s->first,a);
        s->last = fmaxf(s->last,a);
    }
    if (d1 < lo.y || d0 > hi.y || s->last < lo.x || s->first > hi.x) return false;
    Vector2 min = {INFINITY,INFINITY}, max = {-INFINITY,-INFINITY};
    for (int i = 0; i < 4; ++i) {
        Vector2 p = spot(s,(Vector2){i & 1 ? hi.x : lo.x,i & 2 ? hi.y : lo.y});
        min = (Vector2){fminf(min.x,p.x),fminf(min.y,p.y)};
        max = (Vector2){fmaxf(max.x,p.x),fmaxf(max.y,p.y)};
    }
    return max.x > v.x && min.x < v.x+v.width && max.y > v.y && min.y < v.y+v.height;
}

static bool outside(const Vector2 p[4], Rectangle v)
{
    int left = 0, right = 0, above = 0, below = 0;
    for (int i = 0; i < 4; ++i) {
        left += p[i].x < v.x;
        right += p[i].x > v.x+v.width;
        above += p[i].y < v.y;
        below += p[i].y > v.y+v.height;
    }
    return left == 4 || right == 4 || above == 4 || below == 4;
}

static void vertex(Vector2 p, Vector2 uv, Color c)
{
    rlColor4ub(c.r,c.g,c.b,c.a);
    rlTexCoord2f(uv.x,uv.y);
    rlVertex2f(p.x,p.y);
}

// Planks have a dark twin for locked sections. The rest passes sections = 0.
// The tint starts from nothing on the shore, where the tiles hold some of the
// town's own sand.
static void draw_run(const Sight *s, Run r, Texture2D tex, unsigned sections, Color tint)
{
    rlSetTexture(tex.id);
    rlBegin(RL_QUADS);
    for (int i = r.first; i < r.first+r.count; ++i) {
        const Quad *q = &shape.quads[i];
        if (q->to < s->first || q->from > s->last) continue;
        if (sections && !(sections >> (int)q->from/DAY_EDGE & 1)) continue;
        Vector2 p[4];
        for (int j = 0; j < 4; ++j) p[j] = spot(s,q->at[j]);
        if (outside(p,s->view)) continue;
        for (int j = 0; j < 4; ++j) vertex(p[j],q->uv[j],q->at[j].y > 0 ? mixed(tint,q->light[j]) : q->light[j]);
    }
    rlEnd();
}

static void draw_runs(const Sight *s, const Art *art, int from, int to, unsigned owned, Color dim)
{
    const unsigned all = (1u << BOARDWALK_SECTIONS)-1;
    for (int i = from; i < to; ++i) {
        Run r = shape.runs[i];
        if (r.tile == PAINT) draw_run(s,r,(Texture2D){.id=rlGetTextureIdDefault()},0,WHITE);
        else if (r.tile > PLANK_OUTER) draw_run(s,r,art->boardwalk[r.tile],0,WHITE);
        else {
            if (owned & all) draw_run(s,r,art->boardwalk[r.tile],owned & all,WHITE);
            if (~owned & all) draw_run(s,r,art->boardwalk[PLANK_DARK+r.tile],~owned & all,dim);
        }
    }
}

// Everything turns a whole number of times per hour, where the clock wraps.
static float turns(int laps, float time)
{
    float t = laps*time/3600;
    return t-floorf(t);
}

// How far the foam stands above its line at rest, in cells. A period of 5 and
// one of 7 seconds never quite repeat; the last term adds the small cusps.
static float swash(int i, float time)
{
    float along = 2*PI*i/OUTLINE;
    return .046f*sinf(2*PI*turns(704,time)+9*along)+.026f*cosf(2*PI*turns(517,time)-29*along)-
           .024f*fabsf(sinf(2*PI*turns(131,time)+61*along))-.012f;
}

static void draw_bank(const Sight *s, float time)
{
    Vector2 rows[2][STOPS] = {0};
    bool linked = false;
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    for (int i = 0; i <= OUTLINE; ++i) {
        const Shore *o = &shape.shore[i], *last = o-(i > 0);
        bool shown = o->at.x > s->first-1 && o->at.x < s->last+1 && (o->beach || last->beach);
        Vector2 *p = rows[i%2], *q = rows[1-i%2];
        if (shown) {
            float foam = swash(i,time);
            for (int j = 0; j < STOPS; ++j) p[j] = spot(s,bank_point(o,bank[j].at+(j < WET ? foam : 0)));
        }
        if (shown && linked && !outside((Vector2[]){q[0],p[0],p[STOPS-1],q[STOPS-1]},s->view)) {
            static const int bands[][2] = {{0,1},{2,3},{4,5},{6,7},{7,8}};
            for (int j = 0; j < 5; ++j) {
                int in = bands[j][0], out = bands[j][1];
                if (shape.deck.side < 0) in = bands[j][1], out = bands[j][0]; // rlgl needs one turn.
                vertex(q[in],(Vector2){0},mixed(last->light,bank[in].c));
                vertex(p[in],(Vector2){0},mixed(o->light,bank[in].c));
                vertex(p[out],(Vector2){0},mixed(o->light,bank[out].c));
                vertex(q[out],(Vector2){0},mixed(last->light,bank[out].c));
            }
        }
        linked = shown;
    }
    rlEnd();
}

static float share(uint32_t bits) { return (bits & 255u)/255.f; }

// Flat glints on the open water. Each drifts for a quarter of a minute at most,
// then comes up somewhere else on its own stretch of the shore.
static void draw_glints(const Sight *s, float time)
{
    enum { GLINTS = 42 };
    const float z = s->basis.ex.x/32;
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    for (int i = 0; i < GLINTS; ++i) {
        uint32_t h = cell_hash(i,71);
        int laps = 240+(int)(h%110);
        float age = laps*time/3600+share(h >> 8), life = age-floorf(age);
        uint32_t k = cell_hash(i,(int)age%laps);
        const Shore *o = &shape.shore[(int)((i+share(k))*shape.open/GLINTS)];
        if (o->at.x < s->first-1 || o->at.x > s->last+1) continue;
        float drift = .7f*(life-.5f), in = .38f+.34f*share(k >> 8);
        Vector2 p = spot(s,(Vector2){o->at.x-o->out.x*in+o->out.y*drift,o->at.y-o->out.y*in-o->out.x*drift});
        float light = sinf(PI*life), w = z*(4+6*share(k >> 16))*(.6f+.4f*light), t = z*(.5f+.6f*light);
        const Rectangle box = {p.x-w,p.y-t,2*w,2*t};
        if (!CheckCollisionRecs(box,s->view)) continue;
        Color c = {181,255,243,(unsigned char)(120*light*light)};
        static const float cut[6][2] = {{-1,0},{-.81f,.59f},{-.31f,.95f},{.31f,.95f},{.81f,.59f},{1,0}};
        for (int j = 0; j < 5; ++j) { // An ellipse in upright slices.
            const float *l = cut[j], *r = cut[j+1];
            vertex((Vector2){p.x+w*l[0],p.y-t*l[1]},(Vector2){0},c);
            vertex((Vector2){p.x+w*l[0],p.y+t*l[1]},(Vector2){0},c);
            vertex((Vector2){p.x+w*r[0],p.y+t*r[1]},(Vector2){0},c);
            vertex((Vector2){p.x+w*r[0],p.y-t*r[1]},(Vector2){0},c);
        }
    }
    rlEnd();
}

Color boardwalk_dim(int sky_ticks)
{
    // By day the dark tiles do it alone. At night the sky adds the same blue to
    // both kinds of planks, which would leave them nearly alike.
    Color dim = ColorLerp(WHITE,(Color){184,184,200,255},night_amount(sky_ticks));
    dim.a = 255; // ColorLerp can round it down, and clutter also masks the lamplight.
    return dim;
}

static bool street_end(const Game *g, const Strip *strip, int a)
{
    if (g->elsewhere) {
        const int y = shape.deck.top+a;
        return a >= 0 && a < shape.deck.length && g->elsewhere->ground[y][shape.deck.shore+1] == '#';
    }
    Cell c = {strip->left,STRIP_TOP+a};
    return boardwalk_deck(strip,c) && boardwalk_owned(strip,c) && landscape_path_mask(g,c) & 1;
}

// The shore tiles start with sand of their own. Carry each street across it, or
// a bright wedge stays between the two.
static void draw_street_ends(const Sight *s, const Game *g, const Strip *strip, const Art *art)
{
    const float side = 7/102.f, h = .5f/102; // The texture has sand beside the street.
    const bool mirrored = shape.deck.side < 0;
    for (int a = (int)fmaxf(0,s->first); a < shape.deck.length && a < s->last; ++a) {
        if (!street_end(g,strip,a)) continue;
        bool north = street_end(g,strip,a-1), south = street_end(g,strip,a+1);
        float top = north ? 0 : side, low = south ? 1 : 1-side, far = plank(a,0) == PLANK_SHORE ? .18f : .26f;
        const Vector2 at[] = {{top,0},{low,0},{low,far},{top,far}};
        rlSetTexture(art->path[5 | (south ? 2 : 0) | (north ? 8 : 0)].id);
        rlBegin(RL_QUADS);
        for (int k = 0; k < 4; ++k) {
            const int i = mirrored ? 3-k : k;
            Vector2 p = {a+at[i].x,at[i].y};
            const float u = mirrored ? 1-at[i].y : at[i].y;
            vertex(spot(s,p),(Vector2){h+u*(1-2*h),h+at[i].x*(1-2*h)},light_at(p,WHITE));
        }
        rlEnd();
    }
}

static Deck town_deck(Strip strip) { return (Deck){strip.left,STRIP_TOP,STRIP_LONG,STRIP_DEEP,1}; }

static Deck pier(const PatchyTown *town)
{
    Deck d = {.side=-1};
    for (int y = 0; y < town->height; ++y) {
        int deep = 0;
        while (town->ground[y][deep] == '=') ++deep;
        if (!deep) continue;
        if (!d.length++) d.top = y;
        d.deep = deep;
        d.shore = deep-1;
    }
    return d;
}

static bool same_deck(Deck a, Deck b)
{
    return a.shore == b.shore && a.top == b.top && a.length == b.length && a.deep == b.deep && a.side == b.side;
}

void draw_boardwalk(const Game *game, Strip strip, const Art *art)
{
    if (!strip.reach && !game->elsewhere) return;
    const Deck deck = game->elsewhere ? pier(game->elsewhere) : town_deck(strip);
    if (game->elsewhere) strip.owned = ~0u;
    Sight s;
    if (!in_sight(deck,game->camera,&s)) return;
    if (!same_deck(deck,shape.deck)) build(deck);
    float time = ((float)(game->clock.ticks % (SIM_HZ*3600))+game->clock.remainder)/SIM_HZ;
    Color dim = boardwalk_dim(game->sky_ticks);
    draw_runs(&s,art,0,shape.above,strip.owned,dim);
    draw_bank(&s,time);
    draw_glints(&s,time);
    draw_runs(&s,art,shape.above,shape.run_count,strip.owned,dim);
    draw_street_ends(&s,game,&strip,art);
    rlSetTexture(0);
}
