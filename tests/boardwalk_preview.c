/* HEX-283: review-only look at the six-section boardwalk.
 *
 *   boardwalk-preview OUTPUT_FOLDER     render the review images
 *   boardwalk-preview --check           color step at the shore, gaps at every zoom level
 *   boardwalk-preview --time            frame time with and without the strip
 *
 * Built by hand (EXCLUDE_FROM_ALL): not a CTest, not part of the game and never
 * installed. Hidden window, no audio device, no save files. The strip is paint
 * only; the simulation knows nothing about planks, water or edge cells. */
#include "editor.h"
#include "core/city_internal.h"
#include "core/scenery.h"
#include "render/civilian.h"
#include "render/homes.h"
#include "render/scenery.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

/* ---- where the strip lies ------------------------------------------------ */

// East and south are the two proposals. The original game had the land in front
// and the water behind, which is the north side here.
typedef enum { EAST_SIDE, SOUTH_SIDE, NORTH_SIDE } Side;
enum { SECTIONS = 6, DEEP = DAY_EDGE, LONG = SECTIONS*DAY_EDGE, START = -DAY_EDGE };
#define APRON 1.15f // Open water beyond the edge cells.
#define TUCK .0625f // The water tile's planks stop 8 texels short. Slide the beam over the gap.

static struct {
    Side side;
    unsigned owned; // One bit per section.
    bool visible, dry; // dry: supplied tiles only, no painted water or bank.
    bool flat; // Edge tiles exactly as stored, for comparison.
} strip;

// a runs along the shore and d away from it, in cells from the first corner.
static Vector2 strip_point(float a, float d)
{
    switch (strip.side) {
    case EAST_SIDE: return (Vector2){TOWN_SIZE-.5f+d,START-.5f+a};
    case SOUTH_SIDE: return (Vector2){START-.5f+a,TOWN_SIZE-.5f+d};
    default: return (Vector2){START-.5f+a,-.5f-d};
    }
}

static void strip_cell(Cell c, int *a, int *d)
{
    *a = (strip.side == EAST_SIDE ? c.y : c.x)-START;
    *d = strip.side == EAST_SIDE ? c.x-TOWN_SIZE : strip.side == SOUTH_SIDE ? c.y-TOWN_SIZE : -1-c.y;
}

static bool on_deck(Cell c)
{
    int a, d;
    strip_cell(c,&a,&d);
    return strip.visible && a >= 0 && a < LONG && d >= 0 && d < DEEP;
}

// The long outer side faces the camera everywhere but in the original layout.
static bool open_side(void) { return strip.side != NORTH_SIDE; }

// Outskirts next to the deck get the usual pale rim, and nothing grows on
// planks, in the water or on its shore.
static bool preview_owned(const City *city, Cell c) { return city_owned(city,c) || on_deck(c); }
static bool preview_cleared(const City *city, Cell c, int part)
{
    int a, d;
    strip_cell(c,&a,&d);
    return (strip.visible && a >= -2 && a < LONG+3 && d >= 0 && d < DEEP+3) || city_cleared(city,c,part);
}

#define city_owned preview_owned
#define city_cleared preview_cleared
#include "render/landscape.c"
#undef city_cleared
#undef city_owned
#include "render/projection.c"

/* ---- supplied tiles ------------------------------------------------------ */

enum { SHORE, SHORE2, INNER, INNER2, OUTER, DARK, // DARK + one of the five above
       CORNER = 2*DARK, PLAIN, POST, POST_SHORE, TILES };
static const char *const tile_names[TILES] = {
    "sand", "sand2", "interior", "interior2", "water",
    [DARK] = "sand_dark", "sand2_dark", "interior_dark", "interior2_dark", "water_dark",
    [CORNER] = "edge_corner", "edge_plain", "edge_post", "edge_post_sand"
};
static Texture2D tiles[TILES];

// The same filtering as sprites.c gives the other terrain.
static void load_tiles(void)
{
    for (int i = 0; i < TILES; ++i) {
        if (!tile_names[i]) continue;
        Texture2D t = LoadTexture(TextFormat("%s/boardwalk_%s.png",BOARDWALK_TILES,tile_names[i]));
        CHECK(IsTextureValid(t));
        GenTextureMipmaps(&t);
        SetTextureFilter(t,TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(t,TEXTURE_WRAP_CLAMP);
        rlTextureParameters(t.id,RL_TEXTURE_MIPMAP_BIAS_RATIO,-50);
        rlTextureParameters(t.id,RL_TEXTURE_FILTER_ANISOTROPIC,4);
        tiles[i] = t;
    }
}

/* Planks run away from the shore. A pole, and the cut end of the beam, are drawn
 * along the tile's falling diagonal: they stand upright only where u climbs the
 * screen and v descends. That holds as stored in the original layout. The other
 * two need u reversed at the end, and quarter turned along the outer side. */
typedef enum { PLANKS, END_BEAM, SIDE_BEAM } Grain;
static Vector2 texel(Grain grain, float a, float d)
{
    if (grain == SIDE_BEAM) return (Vector2){strip.flat ? a : 1-a,d};
    return (Vector2){grain == END_BEAM && open_side() && !strip.flat ? 1-d : d,a};
}

static void triangle_fan(const Vector2 *p, const Vector2 *uv, const Color *c, int n)
{
    float turn = (p[1].x-p[0].x)*(p[2].y-p[0].y)-(p[1].y-p[0].y)*(p[2].x-p[0].x);
    for (int i = 1; i < n-1; ++i) {
        int order[] = {0,turn < 0 ? i : i+1,turn < 0 ? i+1 : i};
        for (int j = 0; j < 3; ++j) {
            int k = order[j];
            rlColor4ub(c[k].r,c[k].g,c[k].b,c[k].a);
            rlTexCoord2f(uv ? uv[k].x : 0,uv ? uv[k].y : 0);
            rlVertex2f(p[k].x,p[k].y);
        }
    }
}

static Vector2 on_screen_at(const Basis *b, float a, float d, Vector2 *world)
{
    Vector2 g = strip_point(a,d);
    if (world) *world = g;
    return grid_point(b,g.x-b->offset.x,g.y-b->offset.y);
}

// Corners are fractions of the tile, so a cropped tile keeps its scale.
static void tile_part(const Basis *b, int which, float a, float d, const Vector2 *part, int n, Grain grain, Color tint)
{
    Texture2D tex = tiles[which];
    Vector2 p[5], uv[5];
    Color c[5];
    float h = .5f/tex.width;
    for (int i = 0; i < n; ++i) {
        Vector2 g, t = texel(grain,part[i].x,part[i].y);
        p[i] = on_screen_at(b,a+part[i].x,d+part[i].y,&g);
        uv[i] = (Vector2){h+t.x*(1-2*h),h+t.y*(1-2*h)};
        c[i] = sand_light(g.x,g.y,tint);
    }
    rlSetTexture(tex.id);
    rlBegin(RL_TRIANGLES);
    triangle_fan(p,uv,c,n);
    rlEnd();
}

static void tile(const Basis *b, int which, float a, float d, Grain grain)
{
    static const Vector2 whole[] = {{0,0},{1,0},{1,1},{0,1}};
    tile_part(b,which,a,d,whole,4,grain,PATH_TINT);
}

static bool tile_in_view(const Basis *b, float a, float d)
{
    Vector2 p = on_screen_at(b,a+.5f,d+.5f,NULL);
    Rectangle v = view_bounds();
    float w = b->ex.x-b->ey.x, h = b->ex.y+b->ey.y;
    return p.x+w > v.x && p.x-w < v.x+v.width && p.y+h > v.y && p.y-h < v.y+v.height;
}

static int plank(int a, int d)
{
    uint32_t h = cell_hash(a*5+17,d*3-29);
    int dark = strip.owned & (1u << a/DAY_EDGE) ? 0 : DARK;
    // The original map uses the second shore on 16 of 36 cells and the
    // nailed planks on 41 of 144.
    if (!d) return dark+(h%9 < 4 ? SHORE2 : SHORE);
    if (d == DEEP-1) return dark+OUTER;
    return dark+(h%7 < 2 ? INNER2 : INNER);
}

// One texture at a time, or the batch breaks on almost every cell.
static void draw_planks(const Basis *b)
{
    for (int which = 0; which < 2*DARK; ++which)
        for (int d = 0; d < DEEP; ++d) {
            int row = !d ? SHORE : d == DEEP-1 ? OUTER : INNER;
            if (which%DARK < row || which%DARK > row+(row != OUTER)) continue;
            for (int a = 0; a < LONG; ++a)
                if (plank(a,d) == which && tile_in_view(b,a,d)) tile(b,which,a,d,PLANKS);
        }
}

static void draw_edges(const Basis *b)
{
    // The short end. Posts on every second cell, as in the original.
    for (int post = 0; post < 2; ++post)
        for (int d = 0; d < DEEP; ++d) {
            if (d%2 == post || !tile_in_view(b,LONG,d)) continue;
            if (!open_side() || strip.flat) {
                tile(b,!d ? POST_SHORE : d == DEEP-1 ? CORNER : post ? POST : PLAIN,LONG,d,END_BEAM);
                continue;
            }
            float end = d == DEEP-1 ? 1-TUCK : 1;
            tile_part(b,post ? POST : PLAIN,LONG,d,(Vector2[]){{0,0},{1,0},{1,end},{0,end}},4,END_BEAM,PATH_TINT);
        }
    if (!open_side() || strip.flat) return;

    float side = DEEP-TUCK;
    for (int post = 0; post < 2; ++post)
        for (int a = 1; a < LONG; ++a)
            if (a%2 == post && tile_in_view(b,a,side)) tile(b,post ? POST : PLAIN,a,side,SIDE_BEAM);
    if (tile_in_view(b,0,side)) tile(b,CORNER,0,side,SIDE_BEAM);
    // No supplied tile turns the corner nearest the camera. The two beams
    // meet along the upright diagonal of one more cell.
    tile_part(b,PLAIN,LONG,side,(Vector2[]){{0,0},{1,0},{1,1}},3,END_BEAM,PATH_TINT);
    tile_part(b,PLAIN,LONG,side,(Vector2[]){{0,0},{1,1},{0,1}},3,SIDE_BEAM,PATH_TINT);
}

// The bank runs under both ends of the shore, and the beam comes out of it at
// the near one. Put those pieces back on top.
static void draw_shore_ends(const Basis *b)
{
    const float w = 16/128.f, h = 27/128.f;
    if (tile_in_view(b,0,0)) tile(b,plank(0,0),0,0,PLANKS);
    if (!tile_in_view(b,LONG,0)) return;
    tile(b,plank(LONG-1,0),LONG-1,0,PLANKS);
    if (strip.flat) return;
    // The first post stands in front of the bank: cut it out along its outline.
    static const float post[5][2] = {{27,87},{27,124},{102,49},{102,28},{89,25}};
    Vector2 part[5];
    for (int i = 0; i < 5; ++i)
        part[i] = (Vector2){post[i][0]/128,open_side() ? 1-post[i][1]/128 : post[i][1]/128};
    tile_part(b,POST,LONG,0,part,5,END_BEAM,PATH_TINT);
    tile_part(b,PLAIN,LONG,0,(Vector2[]){{0,0},{h,0},{h,1},{0,1}},4,END_BEAM,PATH_TINT);
    // With u reversed the tile would have its sand at the wrong end. Lay just
    // that corner of it over the beam, the right way round. Its sand is lighter
    // than the shore's; bring it down to the same color.
    strip.flat = true;
    tile_part(b,POST_SHORE,LONG,0,(Vector2[]){{0,0},{h,0},{h,w},{0,w}},4,END_BEAM,(Color){238,238,245,255});
    strip.flat = false;
}

/* ---- water around the deck ----------------------------------------------- */

// Flat colors taken from the edge tiles: open water, and the shade under the deck.
static const Color open_water = {16,109,106,255}, shaded_water = {32,60,57,255};

enum { OUTLINE = 640, PATCHES = 7*OUTLINE };
typedef struct { Vector2 p, n; float beach; } Shore;
typedef struct { Vector2 at, from, to; float length, radius; } Stretch; // radius 0: straight
// World corners with their light mixed in. Only the camera changes per frame.
typedef struct { Vector2 at[4]; Color c[4]; } Patch;
typedef struct { Patch item[PATCHES]; int count; } Paint;
static Shore outline[OUTLINE+1];
static Paint water, bank; // Below and above the edge tiles.

// A rounded rectangle around the edge cells, loosened by two slow waves so
// that the bank never reads as a ruler line.
static void trace_outline(void)
{
    const float left = -APRON, right = LONG+1+APRON, near = .13f;
    const float far = DEEP+(open_side() ? 1-TUCK : 0)+APRON, r = 1.7f, s = .6f;
    const Stretch path[] = {
        {{left,near+s},{0,1},{0,0},far-r-near-s,0}, {{left+r,far-r},{-1,0},{0,1},r*PI/2,r},
        {{left+r,far},{1,0},{0,0},right-left-2*r,0}, {{right-r,far-r},{0,1},{1,0},r*PI/2,r},
        {{right,far-r},{0,-1},{0,0},far-r-near-s,0}, {{right-s,near+s},{1,0},{0,-1},s*PI/2,s},
        {{right-s,near},{-1,0},{0,0},right-left-2*s,0}, {{left+s,near+s},{0,-1},{-1,0},s*PI/2,s}
    };
    float total = 0, start = 0;
    for (int i = 0; i < 8; ++i) total += path[i].length;
    for (int i = 0, k = 0; i <= OUTLINE; ++i) {
        float at = total*i/OUTLINE;
        while (k < 7 && at > start+path[k].length) start += path[k++].length;
        const Stretch *t = &path[k];
        Shore *o = &outline[i];
        if (t->radius) {
            float turn = (at-start)/t->radius;
            o->n = (Vector2){t->from.x*cosf(turn)+t->to.x*sinf(turn),t->from.y*cosf(turn)+t->to.y*sinf(turn)};
            o->p = (Vector2){t->at.x+o->n.x*t->radius,t->at.y+o->n.y*t->radius};
        } else {
            o->p = (Vector2){t->at.x+t->from.x*(at-start),t->at.y+t->from.y*(at-start)};
            o->n = (Vector2){-t->from.y,t->from.x};
        }
        float turn = 2*PI*i/OUTLINE;
        float wave = .10f*sinf(43*turn)+.05f*sinf(91*turn+1.1f);
        // The deck brings its own shore. Let the bank slip under its first cell.
        bool shore = o->p.y < 1;
        float in = shore ? fminf(o->p.x,LONG-o->p.x) : -1;
        o->beach = in <= 0 ? 1 : fmaxf(0,1-in*1.2f);
        if (shore) wave *= .45f;
        o->p.x += o->n.x*wave;
        o->p.y += o->n.y*wave;
    }
}

static void add(Paint *paint, const Vector2 *at, const Color *c)
{
    CHECK(paint->count < PATCHES);
    Patch *p = &paint->item[paint->count++];
    for (int i = 0; i < 4; ++i) {
        // PATH_TINT keeps the open water equal to the sliver in the tiles.
        Color t = {c[i].r*PATH_TINT.r/255,c[i].g*PATH_TINT.g/255,c[i].b*PATH_TINT.b/255,c[i].a};
        p->at[i] = strip_point(at[i].x,at[i].y);
        p->c[i] = sand_light(p->at[i].x,p->at[i].y,t);
    }
}

// Between two outline points, from one distance beyond them to another.
static void add_band(const Shore *s, const Shore *t, float in, float out, Color from, Color to)
{
    float a = s->beach, b = t->beach;
    add(&bank,(Vector2[]){{s->p.x+s->n.x*in*a,s->p.y+s->n.y*in*a},{t->p.x+t->n.x*in*b,t->p.y+t->n.y*in*b},
                          {t->p.x+t->n.x*out*b,t->p.y+t->n.y*out*b},{s->p.x+s->n.x*out*a,s->p.y+s->n.y*out*a}},
        (Color[]){from,from,to,to});
}

static void mix_water(void)
{
    // A pale rim like the one around bought land, wet sand, foam and shallows.
    static const struct { float in, out; Color from, to; } band[] = {
        {-.34f,-.05f,{16,109,106,0},{98,166,148,190}}, {-.05f,.01f,{226,235,212,255},{226,235,212,255}},
        {.01f,.09f,{196,168,122,255},{214,190,152,255}}, {.09f,.27f,{246,226,205,255},{246,226,205,255}},
        {.27f,.31f,{246,226,205,255},{246,226,205,0}}
    };
    const float deep = DEEP+(open_side() ? 1-TUCK : 0), reach = .75f, end = LONG+1;
    water.count = bank.count = 0;
    trace_outline();
    for (int i = 0; i < OUTLINE; ++i) {
        const Shore *s = &outline[i], *t = &outline[i+1];
        if (!s->beach && !t->beach) continue;
        // From the bank to the nearest point just under the deck.
        Vector2 in[2] = {{fminf(fmaxf(s->p.x,.5f),LONG+.5f),fminf(fmaxf(s->p.y,.5f),deep-.5f)},
                         {fminf(fmaxf(t->p.x,.5f),LONG+.5f),fminf(fmaxf(t->p.y,.5f),deep-.5f)}};
        add(&water,(Vector2[]){s->p,t->p,in[1],in[0]},(Color[]){open_water,open_water,open_water,open_water});
        for (size_t j = 0; j < sizeof band/sizeof *band; ++j)
            add_band(s,t,band[j].in,band[j].out,band[j].from,band[j].to);
    }

    // The tiles are dark for one whole cell under the deck. Let that shade run
    // out instead of ending on a line, also across the bright corner tile.
    Color none = shaded_water;
    none.a = 0;
    const Color dark = shaded_water;
    const float lip = 27/128.f, fade = .72f;
    if (open_side()) {
        for (int a = 1; a <= LONG; ++a)
            add(&water,(Vector2[]){{a,deep},{a+1,deep},{a+1,deep+reach},{a,deep+reach}},(Color[]){dark,dark,none,none});
        add(&water,(Vector2[]){{end,deep},{end+reach,deep},{end+reach*.7f,deep+reach*.7f},{end,deep+reach}},
            (Color[]){dark,none,none,none});
        add(&water,(Vector2[]){{1-fade,deep},{1,deep},{1,deep+reach},{1-fade*.6f,deep+reach*.6f}},(Color[]){none,dark,none,none});
        add(&bank,(Vector2[]){{1-fade,deep-1+lip},{1,deep-1+lip},{1,deep},{1-fade,deep}},(Color[]){none,dark,dark,none});
    } else {
        add(&water,(Vector2[]){{end,DEEP-1},{end+reach,DEEP-1},{end+reach*.6f,DEEP-1+fade*.6f},{end,DEEP-1+fade}},
            (Color[]){dark,none,none,none});
        add(&bank,(Vector2[]){{LONG+lip,DEEP-1},{end,DEEP-1},{end,DEEP-1+fade},{LONG+lip,DEEP-1+fade}},
            (Color[]){dark,dark,none,none});
    }
    for (int d = 0; d < (open_side() ? DEEP : DEEP-1); ++d) {
        float far = open_side() && d == DEEP-1 ? deep : d+1;
        add(&water,(Vector2[]){{end,d},{end+reach,d},{end+reach,far},{end,far}},(Color[]){dark,none,none,dark});
    }
}

static void draw_paint(const Basis *b, const Paint *paint)
{
    Rectangle v = view_bounds();
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < paint->count; ++i) {
        const Patch *p = &paint->item[i];
        Vector2 q[4];
        int left = 0, right = 0, above = 0, below = 0;
        for (int j = 0; j < 4; ++j) {
            q[j] = grid_point(b,p->at[j].x-b->offset.x,p->at[j].y-b->offset.y);
            left += q[j].x < v.x;
            right += q[j].x > v.x+v.width;
            above += q[j].y < v.y;
            below += q[j].y > v.y+v.height;
        }
        if (left < 4 && right < 4 && above < 4 && below < 4) triangle_fan(q,NULL,p->c,4);
    }
    rlEnd();
    rlSetTexture(0);
}

static void draw_boardwalk(TownCamera camera)
{
    Cell center;
    if (!strip.visible || !landscape_center(camera,&center)) return;
    Basis b = ground_basis(camera,center);
    if (!strip.dry) draw_paint(&b,&water);
    draw_planks(&b);
    draw_edges(&b);
    if (!strip.dry) draw_paint(&b,&bank);
    draw_shore_ends(&b);
    rlSetTexture(0);
}

/* ---- a real town to stand it in ------------------------------------------ */

static Game game;
static Art art;

static int free_lot(const FirstDay *day, int kind)
{
    for (int i = 0; i < LOT_COUNT; ++i)
        if (lot_kinds[i] == kind && !day_placed(day,i)) return i;
    return -1;
}

static void decorate(int kind, Cell c)
{
    CHECK(game.town.count < MAX_OBJECTS && town_at(&game.town,footprints,c) < 0 && !city_at(game.city,c));
    game.town.flipped[game.town.count] = catalog_flippable(kind) && strip.side != EAST_SIDE;
    game.town.objects[game.town.count++] = (Object){kind,c.x,c.y};
}

// World origin of a lot given in strip cells, for its size on the ground.
static Cell lot_origin(int a, int d, Footprint f)
{
    switch (strip.side) {
    case EAST_SIDE: return (Cell){TOWN_SIZE+d,START+a};
    case SOUTH_SIDE: return (Cell){START+a,TOWN_SIZE+d};
    default: return (Cell){START+a,-d-f.h};
    }
}

static void stage_shop(Station station, int number, int a, int d)
{
    City *city = game.city;
    int facing = strip.side == EAST_SIDE ? 0 : 1, kind = chain_kind(station);
    Footprint f = oriented(footprints[kind],facing);
    CityBranch b = {.id=city->next_id,.station=station,.number=number,.at=lot_origin(a,d,f),
                    .facing=facing,.slots=branch_slots(station)};
    CHECK(city_dynamic_site(city,&game.town,b.at,f,0,false) == PLACE_OK);
    for (int i = 0; i < BRANCH_JOB_COUNT; ++i) b.jobs[i].food = -1;
    CHECK(city->branches = realloc(city->branches,++city->branch_count*sizeof b));
    city->branches[city->branch_count-1] = b;
    city->branch_capacity = city->branch_count;
    city->next_id = b.id+1;
    city_occupy(city,(Object){kind,b.at.x,b.at.y},f,b.id);
}

// The household's fish strolls from one strip cell to the next.
static void stage_home(int a, int d, int fish_a, int fish_d, bool left)
{
    City *city = game.city;
    size_t n = city->home_count;
    CityHome h = {.id=city->next_id,.fish=city->next_id+1,.at=lot_origin(a,d,footprints[CIVILIAN_HOME]),
                  .facing=strip.side == EAST_SIDE ? 0 : 1,.rent=HOUSE_RENT,.appearance=27+31*(uint32_t)n,.random=1,
                  .name=(int)n,.favorite=BURGER,.phase=HOUSE_STROLL,.look=city_next_fish_look(city),.left=left == (strip.side == EAST_SIDE)};
    CHECK(city_dynamic_site(city,&game.town,h.at,footprints[CIVILIAN_HOME],0,false) == PLACE_OK);
    h.cell = lot_origin(fish_a,fish_d,(Footprint){1,1});
    h.next = lot_origin(fish_a+(left ? 1 : -1),fish_d,(Footprint){1,1});
    h.elapsed = (int)(n*7%HOUSE_STEP);
    CHECK(city->homes = realloc(city->homes,(n+1)*sizeof h));
    city->homes[n] = h;
    city->home_count = city->home_capacity = n+1;
    city->next_id = h.fish+1;
    city_house_occupy(city,h.at,h.id);
}

static void visitor(int who, int a, int d)
{
    Cell c = lot_origin(a,d,(Footprint){1,1});
    game.neighbors[who] = c;
    game.walkers[who].cell = c;
    game.walkers[who].position = (Vector2){c.x,c.y};
}

// The Sandbox starter streets, rebuilt as a fully bought Story town, with the
// two main streets carried on to the shore.
static void stage(Side side, unsigned owned)
{
    if (game.city) city_free(game.city);
    game_init(&game);
    static Town plan, starter;
    plan = game.town;
    for (int i = 0; i < TOWN_SIZE; ++i) plan.paths[21][i] |= i > 31, plan.paths[i][20] = true;

    FirstDay *day = &game.day;
    day_init(day);
    CHECK(day_town(day,&starter));
    game.mode = STORY;
    game.walk_seed = 1357;
    game.bubbles = false;
    day->sectors = 0xffff;
    int plot = 3, lights = 0, extras = 0;
    static Object extra[MAX_OBJECTS];
    for (int i = 0; i < plan.count; ++i) {
        Object o = plan.objects[i];
        Cell at = {o.x,o.y};
        int lot = free_lot(day,o.kind);
        if (o.kind == KRUSTY_KRAB) day->opening[0] = at;
        else if (o.kind == CONE_HOME) day->opening[1] = at;
        else if (o.kind == SEED_SHOP) day->opening[2] = at;
        else if (o.kind == GARDEN) { if (plot < DAY_OPENING) day->opening[plot++] = at; }
        else if (light_type(o.kind) >= 0) day->lights[lights++] = o;
        else if (lot >= 0) day->lots[lot] = at;
        else extra[extras++] = o;
    }
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (plan.paths[y][x] != starter.paths[y][x]) {
                int bit = y*TOWN_SIZE+x;
                day->paving[bit/8] ^= (unsigned char)(1u << bit%8);
            }
    CHECK(day_town(day,&game.town));

    strip.side = side;
    strip.owned = owned;
    strip.visible = true;
    mix_water();
    // An import checks that every lot was earned. Adopt an empty town with
    // the same land and then lay out the stage.
    static FirstDay staged, empty;
    staged = *day;
    day_init(&empty);
    empty.sectors = 0xffff;
    City *city = game.city = city_import(&empty,11);
    CHECK(city && city_attach(city,day));
    *day = staged;
    // Index every section so that shops can stand on it; ownership is only paint
    // here. The outermost two reach past the old map and touch nothing but the
    // strip, so today's neighbor rule accepts them last.
    static const int order[SECTIONS] = {1,2,3,4,0,5};
    for (int i = 0; i < SECTIONS; ++i) {
        int p = START/DAY_EDGE+order[i];
        CHECK(city_extend(city,side == EAST_SIDE ? (Cell){4,p} : side == SOUTH_SIDE ? (Cell){p,4} : (Cell){p,-1}));
        CityParcel *parcel = &city->parcels[city->count-1];
        memset(parcel->roots,0,sizeof parcel->roots); // No plants on planks.
        ++day->outer_parcels;
        day->signed_layout = true;
    }
    story_neighbors(&game);
    for (int i = 0; i < extras; ++i) decorate(extra[i].kind,(Cell){extra[i].x,extra[i].y});
}

// Three sections in the middle: 18 to 44 along the shore. The street arrives at
// cell 29 or 30, so leave the planks open there. With the water in front, the
// shops back onto the town and the promenade runs along the outer side.
enum { LIT_MIDDLE = 0x1c };
static void furnish(void)
{
    bool front = open_side();
    int row = front ? 1 : 4, walk = front ? 5 : 2, rail = front ? 7 : 1;
    stage_home(18,row+1,19,walk,true);
    stage_shop(GRILL,2,21,row);
    stage_home(27,row+1,30,walk-1,false);
    stage_shop(SHAKE_BAR,2,35,row);
    stage_home(39,row+1,38,walk-1,true);
    stage_shop(FREEZER,2,42,row+1);
    const struct { int kind, a; } fittings[] = {
        {STREET_LIGHT,19}, {BENCH,22}, {STREET_LIGHT,25}, {TWIN_LIGHT,31}, {BENCH,35},
        {STREET_LIGHT,37}, {BEACH_UMBRELLA,40}, {STREET_LIGHT,44}
    };
    for (size_t i = 0; i < sizeof fittings/sizeof *fittings; ++i)
        decorate(fittings[i].kind,lot_origin(fittings[i].a,rail,(Footprint){1,1}));
    visitor(SPONGEBOB,front ? 28 : 26,front ? walk+1 : walk);
    visitor(PATRICK,33,walk);
    // On the street to the shore, clear of the shops' roofs.
    visitor(LARRY,strip.side == EAST_SIDE ? 30 : 29,strip.side == EAST_SIDE ? -7 : -4);
    game.clock.ticks = 36; // Patrick dances while idle. Catch him with a foot on the planks.
    CHECK(art_sync_civilians(&art,game.city,false));
}

/* ---- pictures ------------------------------------------------------------ */

enum { MIDDAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

static void world(void)
{
    draw_landscape(&game,&art);
    draw_boardwalk(game.camera);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
}

// shrink < 1 shows more than the widest zoom the game offers.
static Image shoot(float a, float d, int zoom, float shrink, int ticks)
{
    Vector2 p = strip_point(a,d);
    game.camera = (TownCamera){project(p.x,p.y),zoom};
    game.sky_ticks = ticks;
    viewport_fit(VIEW_W,VIEW_H);
    float w = VIEW_W/shrink, h = VIEW_H/shrink;
    visible = (Rectangle){(VIEW_W-w)/2,(VIEW_H-h)/2,w,h};
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    BeginMode2D((Camera2D){.offset={-visible.x*shrink,-visible.y*shrink},.zoom=shrink});
    world();
    EndMode2D();
    rlDrawRenderBatchActive();
    Image image = LoadImageFromScreen();
    EndDrawing();
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(image.width == VIEW_W && image.height == VIEW_H);
    return image;
}

static void keep(Image image, const char *folder, const char *name)
{
    CHECK(ExportImage(image,TextFormat("%s/%s.png",folder,name)));
    UnloadImage(image);
}

// The two outer corners are 54 cells apart. Set the far one into the empty
// ground below the near one, at the same scale.
static Image shoot_joins(void)
{
    Image near = shoot(53.4f,4.9f,ZOOM_MAX,1,MIDDAY), far = shoot(.6f,8.6f,ZOOM_MAX,1,MIDDAY);
    Rectangle from = {VIEW_W/2-200,VIEW_H/2-112,370,224};
    ImageDrawRectangle(&near,18,474,378,232,(Color){10,52,72,255});
    ImageDrawImageRec(&near,far,from,(Vector2){22,478},WHITE);
    UnloadImage(far);
    return near;
}

static void strip_at(Vector2 pixel, float *a, float *d)
{
    Vector2 g = screen_grid(game.camera,pixel);
    *a = (strip.side == EAST_SIDE ? g.y : g.x)-START+.5f;
    *d = strip.side == EAST_SIDE ? g.x-TOWN_SIZE+.5f : strip.side == SOUTH_SIDE ? g.y-TOWN_SIZE+.5f : -.5f-g.y;
}

static int median(const int *count)
{
    int total = 0, seen = 0, i = 0;
    for (int j = 0; j < 256; ++j) total += count[j];
    while (i < 255 && (seen += count[i]) <= total/2) ++i;
    return i;
}

// The town's sand against the sand drawn into the shore tiles.
static void shore_step(void)
{
    static const char *const sides[] = {"east","south","north"};
    for (int side = EAST_SIDE; side <= NORTH_SIDE; ++side) {
        stage(side,LIT_MIDDLE);
        Vector2 p = strip_point(20,0);
        game.camera = (TownCamera){project(p.x,p.y),ZOOM_MAX};
        BeginDrawing();
        draw_landscape(&game,&art);
        draw_boardwalk(game.camera);
        rlDrawRenderBatchActive();
        Image image = LoadImageFromScreen();
        EndDrawing();
        const Color *pixels = image.data;
        int count[2][3][256] = {0};
        for (int y = 0; y < VIEW_H; ++y)
            for (int x = 0; x < VIEW_W; ++x) {
                float a, d;
                strip_at((Vector2){x+.5f,y+.5f},&a,&d);
                int tile = d > .01f && d < .045f;
                if (!tile && (d < -.12f || d > -.04f)) continue;
                Color c = pixels[y*VIEW_W+x];
                ++count[tile][0][c.r];
                ++count[tile][1][c.g];
                ++count[tile][2][c.b];
            }
        UnloadImage(image);
        printf("%-5s shore: town sand %d %d %d, sand in the tiles %d %d %d\n",sides[side],
               median(count[0][0]),median(count[0][1]),median(count[0][2]),
               median(count[1][0]),median(count[1][1]),median(count[1][2]));
    }
}

// Tiles alone on magenta. Any of it left between the shore and the outer
// edge is a gap. Fractional pans move the joins across the pixel grid.
static int gaps(void)
{
    int found = 0, looked = 0;
    strip.dry = true;
    for (int side = EAST_SIDE; side <= NORTH_SIDE; ++side) {
        stage(side,LIT_MIDDLE);
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom)
            for (int k = 0; k < 24; ++k) {
                Vector2 p = strip_point(k%8*LONG/7.f,k%3*DEEP/2.f);
                game.camera = (TownCamera){project(p.x,p.y),zoom};
                game.camera.center.x += k*.37f;
                game.camera.center.y += k*.61f;
                BeginDrawing();
                ClearBackground(MAGENTA);
                draw_boardwalk(game.camera);
                rlDrawRenderBatchActive();
                Image image = LoadImageFromScreen();
                EndDrawing();
                const Color *pixels = image.data;
                for (int y = 0; y < VIEW_H; ++y)
                    for (int x = 0; x < VIEW_W; ++x) {
                        float a, d;
                        strip_at((Vector2){x+.5f,y+.5f},&a,&d);
                        float deep = DEEP+(open_side() ? 1-TUCK : 0), m = .06f/zoom_scale(zoom);
                        if (a < m || a > LONG+1-m || d < m || d > deep-m) continue;
                        if (a > LONG-m && !open_side() && d > DEEP-m) continue;
                        ++looked;
                        Color c = pixels[y*VIEW_W+x];
                        if (c.r > c.g+60 && c.b > c.g+60) {
                            if (!found++) printf("first gap: side %d zoom %d at %.2f along, %.2f out\n",side,zoom,a,d);
                        }
                    }
                UnloadImage(image);
            }
    }
    strip.dry = false;
    printf("%d of %d deck and edge pixels show a gap\n",found,looked);
    return found;
}

static int compare_times(const void *p, const void *q)
{
    double x = *(const double *)p, y = *(const double *)q;
    return (x > y)-(x < y);
}

// Reading one pixel back waits for the GPU, so this is the cost of the whole frame.
static void timings(void)
{
    enum { FRAMES = 400 }; // Of each kind, taken in turns.
    static double ms[3][FRAMES];
    stage(EAST_SIDE,LIT_MIDDLE);
    furnish();
    const struct { const char *name; float a, d; int zoom; } views[] = {
        {"minimum zoom, whole strip",27,4.5f,ZOOM_MIN}, {"100%, middle",31,4.5f,ZOOM_HOME},
        {"200%, near corner",51,6,ZOOM_MAX}
    };
    for (int v = 0; v < 3; ++v) {
        Vector2 p = strip_point(views[v].a,views[v].d);
        game.camera = (TownCamera){project(p.x,p.y),views[v].zoom};
        game.sky_ticks = MIDDAY;
        for (int i = 0; i < 3*FRAMES; ++i) {
            pose_actors(&game,&art);
            strip.visible = i%3;
            strip.dry = i%3 == 1;
            double from = GetTime();
            BeginDrawing();
            ClearBackground(BLACK);
            world();
            rlDrawRenderBatchActive();
            free(rlReadScreenPixels(1,1));
            ms[i%3][i/3] = 1000*(GetTime()-from);
            EndDrawing();
        }
        for (int i = 0; i < 3; ++i) qsort(ms[i],FRAMES,sizeof ms[i][0],compare_times);
        printf("%-26s without %.3f ms, tiles only %.3f ms, tiles and water %.3f ms (medians); 95th %.3f, %.3f, %.3f\n",
               views[v].name,ms[0][FRAMES/2],ms[1][FRAMES/2],ms[2][FRAMES/2],
               ms[0][FRAMES*95/100],ms[1][FRAMES*95/100],ms[2][FRAMES*95/100]);
    }
    strip.dry = false;
    strip.visible = true;
}

int main(int argc, char **argv)
{
    static const char *const sides[] = {"east","south","north"};
    if (argc != 2 && argc < 7) {
        fprintf(stderr,"usage: %s OUTPUT_FOLDER | --check | --time\n"
                       "       %s FOLDER NAME east|south|north ALONG OUT ZOOM [night]\n",argv[0],argv[0]);
        return EXIT_FAILURE;
    }
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Boardwalk preview");
    CHECK(IsWindowReady() && GetRenderWidth() == VIEW_W && GetRenderHeight() == VIEW_H);
    CHECK(art_load(&art));
    load_tiles();
    viewport_fit(VIEW_W,VIEW_H);

    int result = EXIT_SUCCESS;
    if (argc >= 7) {
        int side = EAST_SIDE;
        while (side < NORTH_SIDE && strcmp(argv[3],sides[side])) ++side;
        strip.flat = argc > 7 && !strcmp(argv[7],"flat");
        stage(side,LIT_MIDDLE);
        furnish();
        keep(shoot((float)atof(argv[4]),(float)atof(argv[5]),atoi(argv[6]),1,
                   argc > 7 && !strcmp(argv[7],"night") ? NIGHT : MIDDAY),argv[1],argv[2]);
    } else if (!strcmp(argv[1],"--check")) {
        shore_step();
        result = gaps() ? EXIT_FAILURE : EXIT_SUCCESS;
    } else if (!strcmp(argv[1],"--time")) timings();
    else {
        const char *folder = argv[1];
        stage(EAST_SIDE,LIT_MIDDLE);
        furnish();
        keep(shoot(27,2.5f,ZOOM_MIN,.8f,MIDDAY),folder,"1-position-a-east");
        keep(shoot(31.5f,4,ZOOM_HOME,1,MIDDAY),folder,"3-position-a-100");
        keep(shoot(31.5f,4,ZOOM_HOME,1,NIGHT),folder,"4-position-a-night");
        stage(EAST_SIDE,0x2c); // The last section lit, the one before it not.
        keep(shoot_joins(),folder,"5-position-a-200");
        stage(SOUTH_SIDE,LIT_MIDDLE);
        furnish();
        keep(shoot(27,2.5f,ZOOM_MIN,.8f,MIDDAY),folder,"2-position-b-south");
        stage(NORTH_SIDE,LIT_MIDDLE);
        furnish();
        keep(shoot(27,2.5f,ZOOM_MIN,.8f,MIDDAY),folder,"extra-original-side");
    }
    art_sync_civilians(&art,NULL,false);
    for (int i = 0; i < TILES; ++i) UnloadTexture(tiles[i]);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return result;
}
