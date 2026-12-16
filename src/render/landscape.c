/* Ground renderer (HEX-56): town sand, roads, the boundary strip and the darker
 * outskirts that fill the rest of the viewport. Objects, grid and cursor are drawn
 * by the town renderer on top of this.
 *
 * Every cell is a textured quad whose corners are the projected corners of the
 * square cell, so neighbouring diamonds share bit-identical vertices and never
 * show seams at any zoom. The texture rectangle maps TL -> top, TR -> right,
 * BR -> bottom, BL -> left, i.e. texture u follows grid +x and v follows grid +y. */
#include "render/scenery.h"

#include <math.h>
#include <rlgl.h>
#include <stddef.h>
#include <stdint.h>

/* Path tiles carry a slightly lighter sand (246,226,205) than sand.png
 * (238,222,197); this multiply tint makes the two meet without a visible box. */
static const Color PATH_TINT = {247, 250, 245, 255};

/* Light boundary width in edge-texture pixels at the cell corners, used to fill
 * the small gap where two boundary strips meet at a town corner. */
#define CORNER_PATCH (6.0f / 128.0f)

/* Orientation flags: swap local s/t, then mirror u and/or v. */
enum { O_SWAP = 1, O_FLIP_U = 2, O_FLIP_V = 4 };

typedef struct {
    Vector2 origin, ex, ey; // Screen position of grid point (gx,gy) = origin + ex*gx + ey*gy.
} Basis;

static Vector2 grid_point(const Basis *b, float gx, float gy)
{
    return (Vector2){b->origin.x + b->ex.x * gx + b->ey.x * gy,
                     b->origin.y + b->ex.y * gx + b->ey.y * gy};
}

static uint32_t cell_hash(int x, int y)
{
    uint32_t h = (uint32_t)x * 0x8da6b343u ^ (uint32_t)y * 0xd8163841u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    h *= 0x297a2d39u;
    h ^= h >> 15;
    return h;
}

static float fraction(uint32_t bits)
{
    return (bits & 255u) / 255.0f;
}

// Broad, bent bands of warm sand and cooler hollows. Evaluate in world space
// at the shared vertices, including the road shoulders and parcel trim.
static Color sand_light(float x, float y, Color tint)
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
        float gx = x - .5f + ls[i], gy = y - .5f + lt[i];
        Vector2 p = grid_point(b, gx, gy);
        Color light = sand_light(gx, gy, tint);
        rlColor4ub(light.r, light.g, light.b, light.a);
        rlTexCoord2f(minu + uv.x * (maxu - minu), minv + uv.y * (maxv - minv));
        rlVertex2f(p.x, p.y);
    }
    rlEnd();
}

// Vary grain size and placement without stretching boundary or street art.
static void sand_cell(const Basis *b, Texture2D tex, int x, int y)
{
    uint32_t h = cell_hash(x + 33, y - 71);
    float inset = .42f * fraction(h >> 8);
    Vector2 start = {inset * fraction(h >> 16), inset * fraction(h >> 24)};
    Vector2 end = {start.x + 1 - inset, start.y + 1 - inset};
    cell_quad(b, tex, WHITE, x, y, 0, 0, 1, 1, (int)(h & 7u), start, end);
}

static void full_cell(const Basis *b, Texture2D tex, Color tint, int x, int y, int o)
{
    cell_quad(b, tex, tint, x, y, 0.0f, 0.0f, 1.0f, 1.0f, o,
              (Vector2){0.0f, 0.0f}, (Vector2){1.0f, 1.0f});
}

static void draw_cell(const Basis *b, const Game *game, const Art *art, int x, int y)
{
    Cell cell = {x, y};
    if (town_land(game, cell)) {
        if (game->town.paths[y][x]) {
            int mask = town_path_mask(&game->town, cell) & 15;
            full_cell(b, art->path[mask], PATH_TINT, x, y, 0);
        } else {
            sand_cell(b, art->sand, x, y);
        }
        return;
    }

    // Only the perimeter of each 9x9 parcel can touch owned sand. Two
    // touching sides form a concave corner in an expanded neighborhood.
    int dx = x % DAY_EDGE == 0 ? -1 : (x+1) % DAY_EDGE == 0 ? 1 : 0;
    int dy = y % DAY_EDGE == 0 ? -1 : (y+1) % DAY_EDGE == 0 ? 1 : 0;
    bool side_x = dx && town_land(game, (Cell){x+dx,y});
    bool side_y = dy && town_land(game, (Cell){x,y+dy});
    if (side_x && side_y) {
        full_cell(b, art->corner, WHITE, x, y, (dx > 0 ? O_FLIP_U : 0) | (dy > 0 ? O_FLIP_V : 0));
        return;
    }
    if (side_x || side_y) {
        // The wavy light strip is at u=0. Alternate v to meet end to end.
        int o = side_x ? (dx > 0 ? O_FLIP_U : 0) | ((y & 1) ? O_FLIP_V : 0)
                       : O_SWAP | (dy > 0 ? O_FLIP_U : 0) | ((x & 1) ? O_FLIP_V : 0);
        full_cell(b, art->edge, WHITE, x, y, o);
        return;
    }

    sand_cell(b, art->outskirts, x, y);
    if (dx && dy && town_land(game, (Cell){x+dx,y+dy})) {
        /* Diagonal neighbour of a town corner: fill the tiny notch where the two
         * boundary strips meet, sampled from the solid light corner of the
         * corner tile. */
        float s0 = dx > 0 ? 1.0f - CORNER_PATCH : 0.0f;
        float t0 = dy > 0 ? 1.0f - CORNER_PATCH : 0.0f;
        Texture2D tex = art->corner.id ? art->corner : art->edge;
        float span = 3.0f / (float)(tex.width > 0 ? tex.width : 128);
        cell_quad(b, tex, WHITE, x, y, s0, t0, s0 + CORNER_PATCH, t0 + CORNER_PATCH, 0,
                  (Vector2){0.0f, 0.0f}, (Vector2){span, span});
    }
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

void draw_landscape(const Game *game, const Art *art)
{
    Basis b;
    b.origin = cell_screen(game->camera, 0.0f, 0.0f);
    Vector2 px = cell_screen(game->camera, 1.0f, 0.0f);
    Vector2 py = cell_screen(game->camera, 0.0f, 1.0f);
    b.ex = (Vector2){px.x - b.origin.x, px.y - b.origin.y};
    b.ey = (Vector2){py.x - b.origin.x, py.y - b.origin.y};
    float det = b.ex.x * b.ey.y - b.ex.y * b.ey.x;
    if (fabsf(det) < 1e-6f) return;

    /* Grid range covering the design screen plus a margin for letterboxing. */
    const float margin = 96.0f;
    const Vector2 corners[4] = {
        {-margin, -margin}, {VIEW_W + margin, -margin},
        {-margin, VIEW_H + margin}, {VIEW_W + margin, VIEW_H + margin},
    };
    float gx0 = INFINITY, gx1 = -INFINITY, gy0 = INFINITY, gy1 = -INFINITY;
    for (int i = 0; i < 4; i++) {
        float dx = corners[i].x - b.origin.x, dy = corners[i].y - b.origin.y;
        float gx = (dx * b.ey.y - dy * b.ey.x) / det;
        float gy = (b.ex.x * dy - b.ex.y * dx) / det;
        gx0 = fminf(gx0, gx); gx1 = fmaxf(gx1, gx);
        gy0 = fminf(gy0, gy); gy1 = fmaxf(gy1, gy);
    }
    const float limit = 4096.0f;
    int x0 = (int)floorf(fmaxf(gx0, -limit)) - 1, x1 = (int)ceilf(fminf(gx1, limit)) + 1;
    int y0 = (int)floorf(fmaxf(gy0, -limit)) - 1, y1 = (int)ceilf(fminf(gy1, limit)) + 1;

    /* A diamond covers |sx|/hw + |sy|/hh <= 1 around its center; skip cells whose
     * diamond misses the padded screen rectangle (half the rectangle's bounding
     * cells are off-screen in an isometric view). */
    float hw = (fabsf(b.ex.x) + fabsf(b.ey.x)) * 0.5f;
    float hh = (fabsf(b.ex.y) + fabsf(b.ey.y)) * 0.5f;
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            Vector2 c = grid_point(&b, (float)x, (float)y);
            if (c.x + hw < -margin || c.x - hw > VIEW_W + margin ||
                c.y + hh < -margin || c.y - hh > VIEW_H + margin) continue;
            draw_cell(&b, game, art, x, y);
        }
    }
    rlSetTexture(0);

    // Batch the occasional paired ripple separately from the textured ground.
    float z = zoom_scale(game->camera.zoom);
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    rlTexCoord2f(0, 0);
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            uint32_t h = cell_hash(x - 213, y + 67);
            if (h % 13 || (town_inside((Cell){x,y}) && game->town.paths[y][x])) continue;
            Vector2 p = grid_point(&b, x, y);
            if (p.x < -hw || p.x > VIEW_W + hw || p.y < -hh || p.y > VIEW_H + hh) continue;
            p.x += (fraction(h >> 8) - .5f) * 13 * z;
            p.y += (fraction(h >> 16) - .5f) * 6 * z;
            float radius = (8 + 8 * fraction(h >> 24)) * z;
            float bend = (h & 1 ? .13f : -.13f) * radius;
            ripple(p, radius, bend);
            if (h & 2) {
                p.x += (h & 4 ? 5 : -5) * z;
                p.y += 4 * z;
                ripple(p, radius * .6f, bend * .55f);
            }
        }
    }
    rlEnd();
    rlSetTexture(0);
}

// Scenery never reserves plots. A street or building clears the plants beneath
// it, and undo restores them because their positions depend only on the grid.
static void plant(const Game *game, const Art *art, Cell cell, int part, Kind kind,
                  float x, float y, float size, bool mirror, SceneryHit pieces[2], int *count)
{
    if (game->mode == STORY && day_cleared(&game->day, cell, part)) return;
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

// Cumulative bands per thousand cells. Only the middle bands between
// REEF_END and OWNED_END survive when a parcel is bought.
enum {
    REEF_END = 36, RARE_END = 44, CLUMP_END = 112, OWNED_END = 192,
    SMALL_END = 248, WILD_END = 300
};

static uint32_t root_hash(int x, int y) { return cell_hash(x + 97, y + 149); }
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
static int cluster(const Game *game, const Art *art, Cell cell, SceneryHit pieces[2])
{
    int x = cell.x, y = cell.y;
    if (town_inside(cell) && game->town.paths[y][x]) return 0;
    if (game->day.work[SANDY].phase == WORK_SPAR) {
        Cell a = game->walkers[SPONGEBOB].spar_mark;
        if (a.y && ((x == a.x && y == a.y) || (x == a.x+1 && y == a.y-1))) return 0;
    }
    uint32_t h = root_hash(x, y);
    int roll = (int)(h % 1000);
    if (roll >= WILD_END) return 0;
    if (town_land(game, cell) && (roll < REEF_END || roll >= OWNED_END)) return 0;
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
        if (town_inside((Cell){x-d, y-d}) && game->town.paths[y-d][x-d]) {
            if (game->mode != STORY) return 0;
            over_road = true;
            break;
        }
    }

    int count = 0;
    float gx = x + .4f * (fraction(seed >> 8) - .5f);
    float gy = y + .4f * (fraction(seed >> 16) - .5f);
    if (!over_road || day_clearing(&game->day, cell, 0) >= 0)
        plant(game, art, cell, 0, kind, gx, gy, scale, h & 1, pieces, &count);
    if (roll < CLUMP_END && fraction(h >> 16) < .44f &&
        (!over_road || day_clearing(&game->day, cell, 1) >= 0)) {
        Kind companion = small[(h >> 24) % (sizeof small / sizeof *small)];
        float side = (h & 2) ? .28f : -.28f;
        plant(game, art, cell, 1, companion, x + .12f + side, y + .12f - side,
              .5f + .36f * fraction(h >> 8), h & 4, pieces, &count);
    }
    return count;
}

bool scenery_piece(const Game *game, const Art *art, Cell cell, int part, SceneryHit *hit)
{
    if (game->mode != STORY || part < 0 || part > 1 || !town_land(game, cell) ||
        town_at(&game->town, footprints, cell) >= 0) return false;
    SceneryHit pieces[2];
    int count = cluster(game, art, cell, pieces);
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

// Draw back to front; for a pointer, walk exactly the reverse order and
// stop on the first opaque pixel, even if its root is outside owned land.
static bool visit_scenery(const Game *game, const Art *art, const Vector2 *point, SceneryHit *hit)
{
    bool occupied[TOWN_SIZE][TOWN_SIZE] = {0};
    for (int i = 0; i < game->town.count; i++) {
        Object o = game->town.objects[i];
        Footprint f = town_footprint(&game->town, footprints, i);
        for (int y = o.y; y < o.y + f.h; y++)
            for (int x = o.x; x < o.x + f.w; x++) occupied[y][x] = true;
    }

    // Visit diagonals including the apron beyond the editable
    // diamond. At the smallest zoom the camera can see 34 cells past an edge.
    Cell center = screen_cell(game->camera, (Vector2){VIEW_W/2, VIEW_H/2});
    int rows = (int)ceilf(VIEW_H / (32 * zoom_scale(game->camera.zoom))) + 11;
    int columns = (int)ceilf(VIEW_W / (64 * zoom_scale(game->camera.zoom))) + 5;
    // A pick needs just the columns around the pointer, using the same
    // overhang allowance as the viewport. Keep the full height for tall kelp.
    int left = -columns, right = columns;
    if (point) {
        Cell at = screen_cell(game->camera, *point);
        int col = (at.x - at.y) - (center.x - center.y);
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
            SceneryHit pieces[2];
            int count = cluster(game, art, cell, pieces);
            for (int i = 0; i < count; i++) {
                SceneryHit piece = pieces[point ? count - 1 - i : i];
                if (point) {
                    if (!opaque(art->masks[piece.kind], piece, *point)) continue;
                    if (!town_land(game, cell)) return false;
                    if (hit) *hit = piece;
                    return true;
                }
                Rectangle box = piece.box;
                if (box.x > VIEW_W || box.y > VIEW_H ||
                    box.x + box.width < 0 || box.y + box.height < 0) continue;
                Texture2D tex = art->objects[piece.kind];
                Rectangle src = {0, 0, piece.mirror ? -tex.width : tex.width, tex.height};
                DrawTexturePro(tex, src, box, (Vector2){0}, 0, WHITE);
            }
        }
    }
    return false;
}

void draw_scenery(const Game *game, const Art *art)
{
    visit_scenery(game, art, NULL, NULL);
}

bool pick_scenery(const Game *game, const Art *art, Vector2 point, SceneryHit *hit)
{
    return game->mode == STORY && in_view(point) && visit_scenery(game, art, &point, hit);
}
