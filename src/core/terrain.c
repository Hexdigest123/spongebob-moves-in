#include "core/terrain.h"
#include "catalog.h"

_Static_assert(TOWN_SIZE == 4 * TERRAIN_EDGE, "Preserve the original 36x36 town");

// SplitMix64 finalizer. All mixing wraps in unsigned arithmetic; there is no
// stream to advance when a parcel is revisited or a neighbor is generated.
static uint64_t mix(uint64_t v)
{
    v = (v ^ (v >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    v = (v ^ (v >> 27)) * UINT64_C(0x94d049bb133111eb);
    return v ^ (v >> 31);
}

static uint64_t at(uint64_t seed, int x, int y)
{
    return mix(seed + (uint64_t)x * UINT64_C(0x9e3779b97f4a7c15)
                    + (uint64_t)y * UINT64_C(0xd1b54a32d192ed03));
}

// Floor division without negating INT_MIN or forming an out-of-range origin.
static int parcel(int coordinate, int *local)
{
    int r = coordinate % TERRAIN_EDGE;
    *local = r < 0 ? r + TERRAIN_EDGE : r;
    return coordinate / TERRAIN_EDGE - (r < 0);
}

// Grow a ragged fringe around a pair of adjacent roots. Each corner has its
// own orientation, density and species; the pair always fits inside its patch.
static TerrainKind clump(uint64_t patch, uint8_t fringe, int x, int y,
                         unsigned width, unsigned height)
{
    unsigned horizontal = patch & 1;
    int dx = x - (int)((patch >> 8) % (width - horizontal));
    int dy = y - (int)((patch >> 16) % (height - !horizontal));
    // Measure distance to the nearer of the two roots.
    if (horizontal && dx > 0) --dx;
    if (!horizontal && dy > 0) --dy;
    int d2 = dx*dx + dy*dy;
    unsigned density = 64 + ((patch >> 24) & 127u);
    if (d2 > 1 || (d2 && fringe >= density)) return TERRAIN_SAND;
    return (TerrainKind)(TERRAIN_CORAL + (patch >> 32) % 3);
}

static TerrainKind terrain_v1(uint64_t layout, uint8_t fringe, int x, int y)
{
    // Reflect and transpose the plan per parcel. The middle of every edge
    // still meets the next parcel's crossing. Before these transforms the
    // 5x3 site is (0..4,1..3); column 5 links the north and south gates
    // to the middle row even with a building on the site.
    if (layout & 1) x = 8 - x;
    if (layout & 2) y = 8 - y;
    if (layout & 4) {
        int t = x;
        x = y;
        y = t;
    }
    if (x > 5 && y < 4) return clump(mix(layout + 1), fringe, x-6, y, 3, 4);
    if (x > 5 && y > 4) return clump(mix(layout + 2), fringe, x-6, y-5, 3, 4);
    if (x < 5 && y > 4 && y < 8) return clump(mix(layout + 3), fringe, x, y-5, 5, 3);
    return TERRAIN_SAND;
}

bool terrain_sample(uint64_t seed, uint32_t version, Cell cell, TerrainSample *out)
{
    if (!out || version != TERRAIN_VERSION) return false;
    if ((unsigned)cell.x < TOWN_SIZE && (unsigned)cell.y < TOWN_SIZE) {
        *out = (TerrainSample){TERRAIN_LEGACY, 0};
        return true;
    }
    int x, y;
    int px = parcel(cell.x, &x), py = parcel(cell.y, &y);
    uint64_t layout = at(seed, px, py);
    uint64_t detail = at(~seed, cell.x, cell.y);
    TerrainKind kind = terrain_v1(layout, (uint8_t)(detail >> 32), x, y);
    *out = (TerrainSample){kind, (uint32_t)detail};
    return true;
}

int terrain_plant(TerrainSample sample)
{
    static const Kind variants[][3] = {
        [TERRAIN_CORAL] = {PINK_CORAL,FAN_CORAL,BLUE_CORAL},
        [TERRAIN_KELP] = {DARK_KELP,SEAWEED,KELP},
        [TERRAIN_SMALL_ROCK] = {BLUE_ROCK,PURPLE_ROCK,KELP_ROCK}
    };
    if (sample.kind < TERRAIN_CORAL || sample.kind > TERRAIN_SMALL_ROCK) return -1;
    return variants[sample.kind][sample.variant%3];
}
