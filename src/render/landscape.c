/* Ground renderer (HEX-56): town sand, roads, the boundary strip and the darker
 * outskirts that fill the rest of the viewport. Objects, grid and cursor are drawn
 * by the town renderer on top of this.
 *
 * Every cell is a textured quad whose corners are the projected corners of the
 * square cell, so neighbouring diamonds share bit-identical vertices and never
 * show seams at any zoom. The texture rectangle maps TL -> top, TR -> right,
 * BR -> bottom, BL -> left, i.e. texture u follows grid +x and v follows grid +y. */
#include "render/scenery.h"
#include "render/boardwalk.h"
#include "render/ground.h"
#include "render/homes.h"
#include "render/patchy.h"
#include "core/scenery.h"
#include "core/terrain.h"

#include <limits.h>
#include <math.h>
#include <rlgl.h>
#include <stddef.h>
#include <stdint.h>

/* Light boundary width in edge-texture pixels at the cell corners, used to fill
 * the small gap where two boundary strips meet at a town corner. */
#define CORNER_PATCH (6.0f / 128.0f)

/* Orientation flags: swap local s/t, then mirror u and/or v. */
enum { O_SWAP = 1, O_FLIP_U = 2, O_FLIP_V = 4 };

// A City may have a snapshot of the original parcels. The live town always
// wins within that square, including on the inside of a cross-border road.
static bool expanded(const Game *g)
{
    return g->mode == STORY && g->city;
}

static bool land(const Game *g, const Strip *strip, Cell c)
{
    if (town_inside(c)) return g->mode != STORY || day_owned(&g->day,c);
    if (boardwalk_deck(strip,c)) return boardwalk_owned(strip,c);
    return expanded(g) && city_owned(g->city,c);
}

// Sand ends in a pale rim at bought land and at every plank.
static bool rimmed(const Game *g, const Strip *strip, Cell c)
{
    return boardwalk_deck(strip,c) || land(g,strip,c);
}

static bool paved(const Game *g, Cell c)
{
    if (town_inside(c)) return g->town.paths[c.y][c.x];
    return expanded(g) && city_paved(g->city,c);
}

// The only side of the planks that touches land is their west.
static bool planks_east(const Game *g, Cell c)
{
    return city_ground(g->city,(Cell){c.x+1,c.y}) == GROUND_PLANKS;
}

int landscape_path_mask(const Game *g, Cell c)
{
    if (!expanded(g)) return town_path_mask(&g->town,c);
    return (c.x > INT_MIN && paved(g,(Cell){c.x-1,c.y}) ? 1 : 0)
         | (c.y < INT_MAX && paved(g,(Cell){c.x,c.y+1}) ? 2 : 0)
         | (c.x < INT_MAX && (paved(g,(Cell){c.x+1,c.y}) || planks_east(g,c)) ? 4 : 0)
         | (c.y > INT_MIN && paved(g,(Cell){c.x,c.y-1}) ? 8 : 0);
}

static bool exterior_sample(const Game *g, Cell c, TerrainSample *sample)
{
    return expanded(g) && !town_inside(c) &&
           terrain_sample(city_seed(g->city),city_generation(g->city),c,sample);
}

// Reserve space for the widest view, its apron and the legacy hash salts.
bool landscape_center(TownCamera camera, Cell *c)
{
    Vector2 center = {VIEW_W/2,VIEW_H/2};
    if (!c || !in_view(center)) return false;
    *c = screen_cell(camera,center);
    return c->x >= INT_MIN+512 && c->x <= INT_MAX-512 &&
           c->y >= INT_MIN+512 && c->y <= INT_MAX-512;
}

static float fraction(uint32_t bits)
{
    return (bits & 255u) / 255.0f;
}

// Broad, bent bands of warm sand and cooler hollows. Evaluate in world space
// at the shared vertices, including the road shoulders and parcel trim.
Color sand_light(float x, float y, Color tint)
{
    float along = x - y, across = x + y;
    float drift = sinf(.53f * across + 1.65f * sinf(.34f * along));
    float pool = sinf(.46f * along - .27f * across + .83f * drift);
    float shade = .5f + .29f * drift + .21f * pool;
    tint.r = (unsigned char)(tint.r * (1 - .115f * shade));
    tint.g = (unsigned char)(tint.g * (.99f - .062f * shade));
    tint.b = (unsigned char)(tint.b * (.89f + .11f * shade));
    return tint;
}

static Vector2 orient(int o, float s, float t)
{
    float u = (o & O_SWAP) ? t : s;
    float v = (o & O_SWAP) ? s : t;
    if (o & O_FLIP_U) u = 1.0f - u;
    if (o & O_FLIP_V) v = 1.0f - v;
    return (Vector2){u, v};
}

/* Draws the local sub-square [s0,s1]x[t0,t1] of cell (x,y) (0..1 across the cell),
 * sampling texture coordinates through orientation o, optionally squeezed into the
 * texture sub-rectangle uv0..uv1. UVs are inset half a texel to avoid edge bleed. */
static void cell_quad(const Basis *b, Texture2D tex, Color tint, int x, int y,
                      float s0, float t0, float s1, float t1, int o,
                      Vector2 uv0, Vector2 uv1)
{
    if (tex.id == 0) return;
    const float ls[4] = {s0, s0, s1, s1}; // top, left, bottom, right in screen order
    const float lt[4] = {t0, t1, t1, t0};
    float hu = 0.5f / (float)tex.width, hv = 0.5f / (float)tex.height;
    float minu = fmaxf(uv0.x, hu), maxu = fminf(uv1.x, 1.0f - hu);
    float minv = fmaxf(uv0.y, hv), maxv = fminf(uv1.y, 1.0f - hv);

    rlSetTexture(tex.id);
    rlBegin(RL_QUADS);
    rlNormal3f(0.0f, 0.0f, 1.0f);
    for (int i = 0; i < 4; i++) {
        Vector2 uv = orient(o, ls[i], lt[i]);
        float gx = (x-b->offset.x) - .5f + ls[i], gy = (y-b->offset.y) - .5f + lt[i];
        Vector2 p = grid_point(b, gx, gy);
        Color light = sand_light((double)b->offset.x+gx,(double)b->offset.y+gy,tint);
        rlColor4ub(light.r, light.g, light.b, light.a);
        rlTexCoord2f(minu + uv.x * (maxu - minu), minv + uv.y * (maxv - minv));
        rlVertex2f(p.x, p.y);
    }
    rlEnd();
}

// Vary grain size and placement without stretching boundary or street art.
static void grain(const Basis *b, Texture2D tex, Cell cell, uint32_t h)
{
    float inset = .42f * fraction(h >> 8);
    Vector2 start = {inset * fraction(h >> 16), inset * fraction(h >> 24)};
    Vector2 end = {start.x + 1 - inset, start.y + 1 - inset};
    cell_quad(b, tex, WHITE, cell.x, cell.y, 0, 0, 1, 1, (int)(h & 7u), start, end);
}

static void sand_cell(const Basis *b, const Game *game, Texture2D tex, Cell cell)
{
    TerrainSample sample;
    grain(b, tex, cell, exterior_sample(game,cell,&sample) ? sample.variant : cell_hash(cell.x+33,cell.y-71));
}

static void full_cell(const Basis *b, Texture2D tex, Color tint, int x, int y, int o)
{
    cell_quad(b, tex, tint, x, y, 0.0f, 0.0f, 1.0f, 1.0f, o,
              (Vector2){0.0f, 0.0f}, (Vector2){1.0f, 1.0f});
}

// Outside the town, next to its sand on one side or on two.
static bool rim(const Basis *b, const Art *art, int x, int y, int dx, int dy)
{
    if (dx && dy) {
        full_cell(b, art->corner, WHITE, x, y, (dx > 0 ? O_FLIP_U : 0) | (dy > 0 ? O_FLIP_V : 0));
        return true;
    }
    if (!dx && !dy) return false;
    // The wavy light strip is at u=0. Alternate v to meet end to end.
    int o = dx ? (dx > 0 ? O_FLIP_U : 0) | ((y & 1) ? O_FLIP_V : 0)
               : O_SWAP | (dy > 0 ? O_FLIP_U : 0) | ((x & 1) ? O_FLIP_V : 0);
    full_cell(b, art->edge, WHITE, x, y, o);
    return true;
}

/* Diagonal neighbour of a town corner: fill the tiny notch where the two
 * boundary strips meet, sampled from the solid light corner of the corner tile. */
static void notch(const Basis *b, const Art *art, int x, int y, int dx, int dy)
{
    float s0 = dx > 0 ? 1.0f - CORNER_PATCH : 0.0f;
    float t0 = dy > 0 ? 1.0f - CORNER_PATCH : 0.0f;
    Texture2D tex = art->corner.id ? art->corner : art->edge;
    float span = 3.0f / (float)(tex.width > 0 ? tex.width : 128);
    cell_quad(b, tex, WHITE, x, y, s0, t0, s0 + CORNER_PATCH, t0 + CORNER_PATCH, 0,
              (Vector2){0.0f, 0.0f}, (Vector2){span, span});
}

static void draw_cell(const Basis *b, const Game *game, const Art *art, const Strip *strip, int x, int y)
{
    Cell cell = {x, y};
    if (boardwalk_deck(strip, cell)) return; // Planks cover all of it.
    if (land(game, strip, cell)) {
        if (paved(game,cell)) {
            int mask = landscape_path_mask(game,cell);
            full_cell(b, art->path[mask], PATH_TINT, x, y, 0);
        } else {
            sand_cell(b, game, art->sand, cell);
        }
        return;
    }

    // Only the perimeter of each 9x9 parcel can touch owned sand. Two
    // touching sides form a concave corner in an expanded neighborhood.
    int dx = x % DAY_EDGE == 0 ? -1 : (x+1) % DAY_EDGE == 0 ? 1 : 0;
    int dy = y % DAY_EDGE == 0 ? -1 : (y+1) % DAY_EDGE == 0 ? 1 : 0;
    bool side_x = dx && rimmed(game, strip, (Cell){x+dx,y});
    bool side_y = dy && rimmed(game, strip, (Cell){x,y+dy});
    if (rim(b, art, x, y, side_x ? dx : 0, side_y ? dy : 0)) return;
    sand_cell(b, game, art->outskirts, cell);
    if (dx && dy && rimmed(game, strip, (Cell){x+dx,y+dy})) notch(b, art, x, y, dx, dy);
}

// A low crescent of sand: a bright lip above a tapered shadow. Both strokes
// stay within their diamond, so no road or parcel clipping is needed.
static void ripple(Vector2 p, float radius, float bend)
{
    Vector2 last = {p.x - radius, p.y};
    float depth = 0;
    for (int i = 1; i <= 8; i++) {
        float t = i * .25f - 1;
        float weight = 1 - t * t;
        Vector2 next = {p.x + radius * t, p.y + bend * weight};
        float width = radius * .095f * weight;
        rlColor4ub(255, 249, 215, 115);
        rlVertex2f(last.x, last.y - depth);
        rlVertex2f(last.x, last.y);
        rlVertex2f(next.x, next.y);
        rlVertex2f(next.x, next.y - width);
        rlColor4ub(151, 91, 51, 60);
        rlVertex2f(last.x, last.y);
        rlVertex2f(last.x, last.y + depth);
        rlVertex2f(next.x, next.y + width);
        rlVertex2f(next.x, next.y);
        last = next;
        depth = width;
    }
}

Basis ground_basis(TownCamera camera, Cell center)
{
    Basis b = {0};
    // Keep the original vertex arithmetic anywhere the old grid is visible.
    if (center.x < -128 || center.x > TOWN_SIZE+128 ||
        center.y < -128 || center.y > TOWN_SIZE+128) {
        b.offset = center;
        b.origin = cell_screen(camera,center.x,center.y);
    } else b.origin = cell_screen(camera, 0.0f, 0.0f);
    // Project the basis itself: subtracting two rounded screen points
    // accumulated a small camera-dependent drift across a row at 80%.
    float z = zoom_scale(camera.zoom);
    b.ex = project(z,0);
    b.ey = project(0,z);
    return b;
}

// The cells of a frame, including the outskirts on wider views. A diamond covers
// |sx|/hw + |sy|/hh <= 1 around its center. Skip those that miss the padded
// screen: half the bounding cells are off it in an isometric view.
typedef struct {
    Basis basis;
    float left, right, top, bottom, hw, hh;
    int x0, y0, x1, y1;
} Field;

static bool visible_field(TownCamera camera, Field *f)
{
    Cell center;
    if (!landscape_center(camera,&center)) return false;
    const Basis b = f->basis = ground_basis(camera,center);
    float det = b.ex.x * b.ey.y - b.ex.y * b.ey.x;
    if (fabsf(det) < 1e-6f) return false;

    /* Invert the padded visible corners, including the outskirts on wider views. */
    const Rectangle view = view_bounds();
    const float margin = 96.0f;
    f->left = view.x-margin;
    f->right = view.x+view.width+margin;
    f->top = view.y-margin;
    f->bottom = view.y+view.height+margin;
    const Vector2 corners[4] = {
        {f->left, f->top}, {f->right, f->top}, {f->left, f->bottom}, {f->right, f->bottom},
    };
    float gx0 = INFINITY, gx1 = -INFINITY, gy0 = INFINITY, gy1 = -INFINITY;
    for (int i = 0; i < 4; i++) {
        float dx = corners[i].x - b.origin.x, dy = corners[i].y - b.origin.y;
        float gx = (dx * b.ey.y - dy * b.ey.x) / det;
        float gy = (b.ex.x * dy - b.ex.y * dx) / det;
        gx0 = fminf(gx0, gx); gx1 = fmaxf(gx1, gx);
        gy0 = fminf(gy0, gy); gy1 = fmaxf(gy1, gy);
    }
    f->x0 = (int)floorf(gx0) - 1;
    f->x1 = (int)ceilf(gx1) + 1;
    f->y0 = (int)floorf(gy0) - 1;
    f->y1 = (int)ceilf(gy1) + 1;
    f->hw = (fabsf(b.ex.x) + fabsf(b.ey.x)) * 0.5f;
    f->hh = (fabsf(b.ex.y) + fabsf(b.ey.y)) * 0.5f;
    return true;
}

static bool in_field(const Field *f, int x, int y)
{
    Vector2 c = grid_point(&f->basis, (float)x, (float)y);
    return c.x + f->hw >= f->left && c.x - f->hw <= f->right &&
           c.y + f->hh >= f->top && c.y - f->hh <= f->bottom;
}

// The occasional paired ripple in a cell. Call it between rlBegin and rlEnd.
static void cell_ripples(const Field *f, int x, int y, uint32_t h, float z, bool exterior)
{
    Vector2 p = grid_point(&f->basis, x, y);
    p.x += (fraction(h >> 8) - .5f) * 13 * z;
    p.y += (fraction(h >> 16) - .5f) * 6 * z;
    float radius = (8 + 8 * fraction(h >> 24)) * z;
    float bend = (h & 1 ? .13f : -.13f) * radius;
    ripple(p, radius, bend);
    if (h & 2) {
        // Every seed must keep the second crescent within its tile.
        p.x += (h & 4 ? 1 : -1) * (exterior ? 3 : 5) * z;
        p.y += (exterior ? 3 : 4) * z;
        ripple(p, radius * .6f, bend * .55f);
    }
}

static GroundMap elsewhere(const Game *g)
{
    return (GroundMap){g->elsewhere->ground,g->elsewhere->width,g->elsewhere->height};
}

void draw_landscape(const Game *game, const Art *art)
{
    if (game->elsewhere) {
        draw_map_landscape(game->camera,art,elsewhere(game));
        return;
    }
    Field f;
    if (!visible_field(game->camera,&f)) return;
    const Basis b = f.basis;
    const Strip strip = boardwalk_state(game);
    const float z = zoom_scale(game->camera.zoom);
    const Rectangle view = view_bounds();
    for (int y = f.y0; y <= f.y1; y++)
        for (int x = f.x0; x <= f.x1; x++)
            if (in_field(&f,x,y)) draw_cell(&b, game, art, &strip, x+b.offset.x, y+b.offset.y);
    rlSetTexture(0);

    // Batch the occasional paired ripple separately from the textured ground.
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    rlTexCoord2f(0, 0);
    for (int y = f.y0; y <= f.y1; y++) {
        for (int x = f.x0; x <= f.x1; x++) {
            Vector2 p = grid_point(&b, x, y);
            if (p.x < view.x-f.hw || p.x > view.x+view.width+f.hw ||
                p.y < view.y-f.hh || p.y > view.y+view.height+f.hh) continue;
            Cell cell = {x+b.offset.x,y+b.offset.y};
            if (boardwalk_near(&strip,cell)) continue;
            TerrainSample sample;
            bool exterior = exterior_sample(game,cell,&sample);
            uint32_t h = exterior ? sample.variant : cell_hash(cell.x-213,cell.y+67);
            if (h % 13 || paved(game,cell) || (expanded(game) && city_at(game->city,cell))) continue;
            cell_ripples(&f,x,y,h,z,exterior);
        }
    }
    rlEnd();
    rlSetTexture(0);
}

// Crates, barrels and rope on the planks.
static int clutter(const Game *game, const Art *art, Cell cell, SceneryHit *piece, bool pending)
{
    int kind = city_base_kind(game->city,cell);
    if (kind < 0 || (!pending && city_cleared(game->city,cell,0)) ||
        city_paved(game->city,cell) || city_at(game->city,cell)) return 0;
    Texture2D tex = art->objects[kind];
    if (!tex.id || tex.width <= 0 || tex.height <= 0) return 0;
    Vector2 p = cell_screen(game->camera,cell.x,cell.y);
    float w = catalog[kind].width*zoom_scale(game->camera.zoom), h = w*tex.height/tex.width;
    Rectangle box = {p.x-w/2,p.y-h*catalog[kind].anchor,w,h};
    *piece = (SceneryHit){cell,0,kind,box,false};
    return 1;
}

// The signed terrain has one persistent obstacle per non-sand sample. Fit
// the same sprite to a square for both drawing and selection, and
// keep the fitted bounds (not the enclosing square) for alpha picking.
static int exterior_plant(const Game *game, const Art *art, const Strip *strip, Cell cell,
                          SceneryHit *piece, bool pending)
{
    if (boardwalk_near(strip,cell))
        return boardwalk_deck(strip,cell) ? clutter(game,art,cell,piece,pending) : 0;
    TerrainSample sample;
    if (!exterior_sample(game,cell,&sample)) return 0;
    // The City has no roots on the strip's water parcels. Beyond the bank the
    // wild ones stand there just for show, as nobody can ever own them.
    int kind = terrain_plant(sample);
    if (kind < 0 || (!pending && city_cleared(game->city,cell,0)) ||
        city_paved(game->city,cell) || city_at(game->city,cell)) return 0;
    Texture2D tex = art->objects[kind];
    if (!tex.id || tex.width <= 0 || tex.height <= 0) return 0;
    Vector2 p = cell_screen(game->camera,cell.x,cell.y);
    float side = zoom_scale(game->camera.zoom)*(30+(sample.variant>>8)%18);
    float scale = fminf(side/tex.width,side/tex.height);
    float w = tex.width*scale, h = tex.height*scale;
    Rectangle box = {p.x-side/2+(side-w)/2,p.y-side*.84f+(side-h)/2,w,h};
    *piece = (SceneryHit){cell,0,kind,box,false};
    return 1;
}

// Classic scenery never reserves plots. A street or building clears the
// plants beneath it, and undo restores them at their original positions.
static void plant(const Game *game, const Art *art, Cell cell, int part, Kind kind,
                  float x, float y, float size, bool mirror, int pending, SceneryHit pieces[2], int *count)
{
    if (game->mode == STORY && !(pending & (1<<part)) && day_cleared(&game->day,cell,part)) return;
    const Definition def = catalog[kind];
    Texture2D tex = art->objects[kind];
    if (!tex.id || tex.width <= 0 || tex.height <= 0) return;
    Vector2 base = cell_screen(game->camera, x, y);
    float width = def.width * size * zoom_scale(game->camera.zoom);
    float height = width * tex.height / tex.width;
    Rectangle box = {base.x - width * .5f, base.y - height * def.anchor, width, height};
    pieces[(*count)++] = (SceneryHit){cell, part, kind, box, mirror};
}

static const Kind small[] = {SEA_GRASS, SHELL, SPROUT, SEA_BULB, CUP_FLOWER,
                             SEAWEED, FLOWERS, BROAD_LEAF};

static uint32_t plant_hash(int x, int y) { return cell_hash(x - 137, y + 251); }

static Kind species(int roll, unsigned pick)
{
    static const Kind clumps[] = {BLUE_ROCK, DARK_KELP, PINK_CORAL, TEAL_WEED, BLUE_CORAL,
                                  PURPLE_ROCK, KELP, BLUE_WEED, AQUA_WEED, LIME_LETTUCE,
                                  AMBER_KELP, BLUE_SPIRE, OLIVE_CORAL, KELP_ROCK};
    static const Kind reefs[] = {TALL_KELP, FAN_CORAL, REEF, ORANGE_CORAL,
                                 FOREST_KELP, BLOOM_ROCK, REEF_ARCH};
    if (roll < REEF_END) return reefs[pick % (sizeof reefs / sizeof *reefs)];
    if (roll < RARE_END) return (pick & 1) ? CLAM : DRIFTWOOD;
    if (roll < CLUMP_END || roll >= SMALL_END) return clumps[pick % (sizeof clumps / sizeof *clumps)];
    return small[pick % (sizeof small / sizeof *small)];
}

// Give the earlier root priority over nearby duplicates and overlapping
// canopies. Check the original population, never camera bounds or ownership.
static bool crowded(int x, int y, Kind kind, int roll)
{
    for (int dy = -2; dy <= 0; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            if (!dy && dx >= 0) break;
            int other = (int)(root_hash(x + dx, y + dy) % 1000);
            if (other >= WILD_END) continue;
            if (roll < REEF_END && other < REEF_END) return true;
            if (dx == -1 && dy == -1 && roll < CLUMP_END && other < CLUMP_END) return true;
            if (species(other, plant_hash(x + dx, y + dy) >> 24) == kind) return true;
        }
    }
    return false;
}

// Crowding and road clearance depend on the original main plant even when
// only its companion survives. Apply individual removals last, in plant().
static int cluster(const Game *game, const Art *art, const Strip *strip, Cell cell,
                   SceneryHit pieces[2], bool drawing)
{
    // Both sides of a boundary stay visible until impact. Picking and
    // persistence reflect the confirmed transaction immediately.
    int pending = 0;
    if (drawing && cake_airborne(game)) {
        const CakeArea *a = &game->cake.area;
        int64_t col = (int64_t)cell.x-a->center.x+CAKE_RADIUS;
        int64_t row = (int64_t)cell.y-a->center.y+CAKE_RADIUS;
        if (col >= 0 && col < CAKE_SIDE && row >= 0 && row < CAKE_SIDE)
            pending = a->parts[row][col];
    }
    if (expanded(game) && !town_inside(cell)) return exterior_plant(game,art,strip,cell,pieces,pending & 1);
    int x = cell.x, y = cell.y;
    if (town_inside(cell) && game->town.paths[y][x]) return 0;
    if (game->day.work[SANDY].phase == WORK_SPAR && game->walkers[SPONGEBOB].spar_reserved) {
        Cell a = game->walkers[SPONGEBOB].spar_mark;
        Cell b = game->walkers[SANDY].spar_mark;
        if ((x == a.x && y == a.y) || (x == b.x && y == b.y)) return 0;
    }
    uint32_t h = root_hash(x, y);
    int roll = (int)(h % 1000);
    if (roll >= WILD_END) return 0;
    if (land(game,strip,cell) && (roll < REEF_END || roll >= OWNED_END)) return 0;
    // The Town occupancy mask covers the fixed slots. A civilian site or
    // home can hide both parts of a classic root, even during a cake toss.
    if (expanded(game) && city_at(game->city,cell)) return 0;
    uint32_t seed = plant_hash(x, y);
    Kind kind = species(roll, seed >> 24);
    if (crowded(x, y, kind, roll)) return 0;
    Texture2D tex = art->objects[kind];
    if (!tex.id || tex.width <= 0 || tex.height <= 0) return 0;
    float scale = .64f + .56f * fraction(seed);
    float rise = catalog[kind].width * scale * tex.height / tex.width * catalog[kind].anchor;
    // A road behind the canopy hides idle pieces, but each clearing job
    // keeps its own sprite until collection, including after a town reload.
    bool over_road = false;
    for (int d = 1; d * 32 - 10 < rise; d++) {
        if (paved(game,(Cell){x-d,y-d})) {
            if (game->mode != STORY) return 0;
            over_road = true;
            break;
        }
    }

    int count = 0;
    float gx = x + .4f * (fraction(seed >> 8) - .5f);
    float gy = y + .4f * (fraction(seed >> 16) - .5f);
    if (!over_road || day_clearing(&game->day, cell, 0) >= 0)
        plant(game, art, cell, 0, kind, gx, gy, scale, h & 1, pending, pieces, &count);
    if (roll < CLUMP_END && fraction(h >> 16) < .44f &&
        (!over_road || day_clearing(&game->day, cell, 1) >= 0)) {
        Kind companion = small[(h >> 24) % (sizeof small / sizeof *small)];
        float side = (h & 2) ? .28f : -.28f;
        plant(game, art, cell, 1, companion, x + .12f + side, y + .12f - side,
              .5f + .36f * fraction(h >> 8), h & 4, pending, pieces, &count);
    }
    return count;
}

bool scenery_piece(const Game *game, const Art *art, Cell cell, int part, SceneryHit *hit)
{
    const Strip strip = boardwalk_state(game);
    if (game->mode != STORY || part < 0 || part > 1 || !land(game,&strip,cell) ||
        (town_inside(cell) && town_at(&game->town,footprints,cell) >= 0)) return false;
    SceneryHit pieces[2];
    int count = cluster(game, art, &strip, cell, pieces, false);
    for (int i = 0; i < count; i++) {
        if (pieces[i].part != part) continue;
        if (hit) *hit = pieces[i];
        return true;
    }
    return false;
}

static bool opaque(Image mask, SceneryHit piece, Vector2 point)
{
    Rectangle box = piece.box;
    if (!mask.data || !CheckCollisionPointRec(point, box)) return false;
    int x = (int)((point.x - box.x) / box.width * mask.width);
    int y = (int)((point.y - box.y) / box.height * mask.height);
    if (x < 0 || y < 0 || x >= mask.width || y >= mask.height) return false;
    if (piece.mirror) x = mask.width - 1 - x;
    return GetImageColor(mask, x, y).a >= 48; // Same threshold as pick_object.
}

int boardwalk_clutter(const Game *game, const Art *art, Rectangle area, bool drawing, SceneryHit out[CLUTTER_MAX])
{
    const Strip strip = boardwalk_state(game);
    Cell center;
    if (!strip.reach || !landscape_center(game->camera,&center)) return 0;
    // Count diagonals from the center: x+y runs down the screen and x-y to the
    // right. The highest stack reaches almost five rows up from its root.
    const Vector2 p = cell_screen(game->camera,center.x,center.y);
    const float w = 32*zoom_scale(game->camera.zoom), h = w/2;
    const int top = (int)floorf((area.y-p.y)/h)-1, low = (int)ceilf((area.y+area.height-p.y)/h)+5;
    const int left = (int)floorf((area.x-p.x)/w)-1, right = (int)ceilf((area.x+area.width-p.x)/w)+1;
    const int64_t x = (int64_t)strip.left-center.x, y = (int64_t)STRIP_TOP-center.y;
    if (x-y+STRIP_DEEP <= left || x-y-STRIP_LONG >= right) return 0;
    int count = 0;
    for (int64_t row = x+y > top ? x+y : top; row <= low && row < x+y+STRIP_DEEP+STRIP_LONG-1; ++row)
        for (int d = 0; d < STRIP_DEEP; ++d) {
            const int64_t a = row-x-y-d, col = x+d-y-a;
            if (a < 0 || a >= STRIP_LONG || col < left || col > right) continue;
            SceneryHit piece[2];
            if (cluster(game,art,&strip,(Cell){strip.left+d,STRIP_TOP+(int)a},piece,drawing) &&
                CheckCollisionRecs(piece->box,area)) out[count++] = *piece;
        }
    return count;
}

bool pick_clutter(const Game *game, const Art *art, Vector2 point, SceneryHit *hit)
{
    SceneryHit pieces[CLUTTER_MAX];
    for (int i = boardwalk_clutter(game,art,(Rectangle){point.x-1,point.y-1,2,2},false,pieces); i-- > 0;) {
        if (!opaque(art->masks[pieces[i].kind],pieces[i],point)) continue;
        if (hit) *hit = pieces[i];
        return true;
    }
    return false;
}

// Unlike idle classic plants, an uncleared obstacle next to a new road
// must stay visible and selectable. Exclude only the pixels that would
// cover a road or lot. Inside the old town, keep the original overlaps
// except where a frond crosses a City object's footprint.
static bool protected_tile(const Game *g, Cell root, Cell tile)
{
    if (!town_inside(tile)) return city_paved(g->city,tile) || city_at(g->city,tile);
    if (town_inside(root)) return city_sprite_at(g->city,tile) != 0;
    return g->town.paths[tile.y][tile.x] || city_at(g->city,tile) || town_at(&g->town,footprints,tile) >= 0;
}

// Clip one convex polygon against an axis-aligned sprite edge. Each edge
// adds at most one vertex, so the diamond/rectangle intersection fits in 8.
static int clip_edge(const Vector2 *in, int count, Vector2 *out, bool vertical, float edge, bool lower)
{
    int n = 0;
    for (int i = 0, j = count-1; i < count; j = i++) {
        Vector2 a = in[j], b = in[i];
        float u = (vertical ? a.x : a.y)-edge, v = (vertical ? b.x : b.y)-edge;
        if (u*v < 0) {
            float t = u/(u-v);
            out[n++] = (Vector2){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y)};
        }
        if (lower ? v >= 0 : v <= 0) out[n++] = b;
    }
    return n;
}

static void draw_fragment(const Basis *b, int x, int y, SceneryHit piece, Texture2D texture)
{
    Rectangle box = piece.box;
    Vector2 a[8] = {grid_point(b,x-.5f,y-.5f),grid_point(b,x-.5f,y+.5f),
                    grid_point(b,x+.5f,y+.5f),grid_point(b,x+.5f,y-.5f)}, tmp[8];
    int n = clip_edge(a,4,tmp,true,box.x,true);
    n = clip_edge(tmp,n,a,true,box.x+box.width,false);
    n = clip_edge(a,n,tmp,false,box.y,true);
    n = clip_edge(tmp,n,a,false,box.y+box.height,false);
    if (n < 3) return;
    rlCheckRenderBatchLimit(3*(n-2));
    rlSetTexture(texture.id);
    rlBegin(RL_TRIANGLES);
    rlColor4ub(255,255,255,255);
    for (int i = 1; i < n-1; ++i) {
        Vector2 triangle[] = {a[0],a[i],a[i+1]};
        for (int j = 0; j < 3; ++j) {
            Vector2 p = triangle[j];
            float u = (p.x-box.x)/box.width;
            rlTexCoord2f(piece.mirror ? 1-u : u,(p.y-box.y)/box.height);
            rlVertex2f(p.x,p.y);
        }
    }
    rlEnd();
    rlSetTexture(0);
}

static bool draw_clipped(const Game *g, const Basis *b, SceneryHit piece, Texture2D tex)
{
    // Invert the sprite bounds into a small range of local grid cells.
    Rectangle box = GetCollisionRec(piece.box,view_bounds());
    float left = (box.x-b->origin.x)/(2*b->ex.x), right = left+box.width/(2*b->ex.x);
    float top = (box.y-b->origin.y)/(2*b->ex.y), bottom = top+box.height/(2*b->ex.y);
    int x0 = (int)floorf(top+left+.5f), x1 = (int)floorf(bottom+right+.5f);
    int y0 = (int)floorf(top-right+.5f), y1 = (int)floorf(bottom-left+.5f);
    if (!has_city_sprites(g) && town_inside(piece.cell) &&
        town_inside((Cell){b->offset.x+x0,b->offset.y+y0}) &&
        town_inside((Cell){b->offset.x+x1,b->offset.y+y1})) return false;
    bool clip = false;
    for (int y = y0; !clip && y <= y1; ++y)
        for (int x = x0; !clip && x <= x1; ++x)
            clip = protected_tile(g,piece.cell,(Cell){b->offset.x+x,b->offset.y+y});
    if (!clip) return false;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            if (!protected_tile(g,piece.cell,(Cell){b->offset.x+x,b->offset.y+y}))
                draw_fragment(b,x,y,piece,tex);
    return true;
}

// Draw back to front; for a pointer, walk exactly the reverse order and
// stop on the first opaque pixel, even if its root is outside owned land.
static bool visit_scenery(const Game *game, const Art *art, const Vector2 *point, SceneryHit *hit)
{
    bool occupied[TOWN_SIZE][TOWN_SIZE] = {0};
    for (int i = 0; i < game->town.count; i++) {
        Object o = game->town.objects[i];
        // A shop can start outside and still cover classic roots. Intersect
        // its oriented footprint with the original grid before indexing it.
        Footprint f = town_footprint(&game->town, footprints, i);
        int left = o.x < 0 ? 0 : o.x, top = o.y < 0 ? 0 : o.y;
        for (int y = top; y < TOWN_SIZE && (int64_t)y-o.y < f.h; y++)
            for (int x = left; x < TOWN_SIZE && (int64_t)x-o.x < f.w; x++) occupied[y][x] = true;
    }

    // Visit diagonals around the fixed projection center, including the
    // full visible apron beyond the editable diamond at every zoom.
    Rectangle view = view_bounds();
    Cell center, at = {0};
    if (!landscape_center(game->camera,&center)) return false;
    Basis b = ground_basis(game->camera,center);
    const Strip strip = boardwalk_state(game);
    float z = zoom_scale(game->camera.zoom);
    int rows = (int)ceilf(view.height / (32*z)) + 11;
    int columns = (int)ceilf(view.width / (64*z)) + 5;
    // A pick needs just the columns around the pointer, using the same
    // overhang allowance as the viewport. Keep the full height for tall kelp.
    int left = -columns, right = columns;
    if (point) {
        at = screen_cell(game->camera,*point);
        int col = (at.x - center.x) - (at.y - center.y);
        if (col - 5 > left) left = col - 5;
        if (col + 5 < right) right = col + 5;
    }
    int step = point ? -1 : 1;
    for (int row = -step * rows; row != step * (rows + 1); row += step) {
        for (int col = point ? right : left; col >= left && col <= right; col += step) {
            if ((row + col) % 2 != 0) continue;
            int x = center.x + (row + col) / 2, y = center.y + (row - col) / 2;
            Cell cell = {x,y};
            if (town_inside(cell) && occupied[y][x]) continue;
            const bool deck = boardwalk_deck(&strip,cell);
            if (deck && !point) continue; // See boardwalk_clutter().
            SceneryHit pieces[2];
            int count = cluster(game, art, &strip, cell, pieces, !point);
            for (int i = 0; i < count; i++) {
                SceneryHit piece = pieces[point ? count - 1 - i : i];
                if (point) {
                    if (!opaque(art->masks[piece.kind], piece, *point)) continue;
                    if (expanded(game) && !deck && protected_tile(game,cell,at)) continue;
                    if (!land(game,&strip,cell)) return false;
                    // Above the footprint, an opaque roof can still cover
                    // an otherwise selectable plant or brush sample.
                    if (pick_house(game,art,*point,NULL)) return false;
                    if (hit) *hit = piece;
                    return true;
                }
                Rectangle box = piece.box;
                if (!CheckCollisionRecs(box,view)) continue;
                Texture2D tex = art->objects[piece.kind];
                if (expanded(game) && draw_clipped(game,&b,piece,tex)) continue;
                Rectangle src = {0, 0, piece.mirror ? -tex.width : tex.width, tex.height};
                DrawTexturePro(tex, src, box, (Vector2){0}, 0, WHITE);
            }
        }
    }
    return false;
}

void draw_scenery(const Game *game, const Art *art)
{
    if (game->elsewhere) {
        draw_map_plants(game->camera,art,elsewhere(game));
        return;
    }
    visit_scenery(game, art, NULL, NULL);
}

bool pick_scenery(const Game *game, const Art *art, Vector2 point, SceneryHit *hit)
{
    return game->mode == STORY && in_view(point) && visit_scenery(game, art, &point, hit);
}

/* ---- somebody else's town ------------------------------------------------ */

static bool map_land(GroundMap m, int x, int y) { return map_ground(m,x,y) != ' '; }

static void map_cell(const Basis *b, const Art *art, GroundMap m, int x, int y)
{
    char c = map_ground(m,x,y);
    uint32_t h = cell_hash(x+33,y-71);
    if (c == '#') {
        const char shore = map_ground(m,x-1,y); // Streets run on to the planks.
        int mask = (shore == '#' || shore == '=' ? 1 : 0) | (map_ground(m,x,y+1) == '#' ? 2 : 0) |
                   (map_ground(m,x+1,y) == '#' ? 4 : 0) | (map_ground(m,x,y-1) == '#' ? 8 : 0);
        full_cell(b, art->path[mask], PATH_TINT, x, y, 0);
        return;
    }
    if (c != ' ') {
        grain(b, art->sand, (Cell){x,y}, h);
        return;
    }
    int dx = map_land(m,x-1,y) ? -1 : map_land(m,x+1,y) ? 1 : 0;
    int dy = map_land(m,x,y-1) ? -1 : map_land(m,x,y+1) ? 1 : 0;
    if (rim(b, art, x, y, dx, dy)) return;
    grain(b, art->outskirts, (Cell){x,y}, h);
    for (int i = 0; i < 4; ++i) {
        int sx = i & 1 ? 1 : -1, sy = i & 2 ? 1 : -1;
        if (map_land(m,x+sx,y+sy)) notch(b, art, x, y, sx, sy);
    }
}

void draw_map_landscape(TownCamera camera, const Art *art, GroundMap map)
{
    Field f;
    if (!visible_field(camera,&f)) return;
    const Basis b = f.basis;
    for (int y = f.y0; y <= f.y1; y++)
        for (int x = f.x0; x <= f.x1; x++)
            if (in_field(&f,x,y)) map_cell(&b, art, map, x+b.offset.x, y+b.offset.y);
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    rlTexCoord2f(0, 0);
    for (int y = f.y0; y <= f.y1; y++)
        for (int x = f.x0; x <= f.x1; x++) {
            Cell c = {x+b.offset.x,y+b.offset.y};
            uint32_t h = cell_hash(c.x-213,c.y+67);
            if (h % 13 || map_ground(map,c.x,c.y) == '#' || !in_field(&f,x,y)) continue;
            cell_ripples(&f,x,y,h,zoom_scale(camera.zoom),false);
        }
    rlEnd();
    rlSetTexture(0);
}

// Water lies three cells around the planks, and a little sand after that.
static bool near_pier(GroundMap m, int x, int y)
{
    for (int dy = -4; dy <= 4; ++dy)
        for (int dx = -1; dx <= 4; ++dx)
            if (map_ground(m,x+dx,y+dy) == '=') return true;
    return false;
}

// The same wild plants as around the player's town, on the same kind of cells.
void draw_map_plants(TownCamera camera, const Art *art, GroundMap map)
{
    Field f;
    if (!visible_field(camera,&f)) return;
    const Rectangle view = view_bounds();
    const float z = zoom_scale(camera.zoom);
    for (int row = f.x0+f.y0; row <= f.x1+f.y1; ++row)
        for (int x = f.x0; x <= f.x1; ++x) {
            int y = row-x;
            if (y < f.y0 || y > f.y1 || !in_field(&f,x,y)) continue;
            Cell c = {x+f.basis.offset.x,y+f.basis.offset.y};
            uint32_t h = root_hash(c.x,c.y), seed = plant_hash(c.x,c.y);
            int roll = (int)(h % 1000);
            if (roll >= WILD_END || map_land(map,c.x,c.y) || near_pier(map,c.x,c.y)) continue;
            Kind kind = species(roll, seed >> 24);
            Texture2D tex = art->objects[kind];
            if (tex.id == 0 || tex.width <= 0 || crowded(c.x,c.y,kind,roll)) continue;
            Vector2 p = cell_screen(camera,c.x+.4f*(fraction(seed >> 8)-.5f),c.y+.4f*(fraction(seed >> 16)-.5f));
            float w = catalog[kind].width*(.64f+.56f*fraction(seed))*z, tall = w*tex.height/tex.width;
            Rectangle box = {p.x-w*.5f,p.y-tall*catalog[kind].anchor,w,tall};
            if (!CheckCollisionRecs(box,view)) continue;
            DrawTexturePro(tex,(Rectangle){0,0,(h & 1) ? -tex.width : tex.width,tex.height},box,(Vector2){0},0,WHITE);
        }
}
