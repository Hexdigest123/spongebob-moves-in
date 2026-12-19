#include "core/terrain.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

enum { N = TERRAIN_EDGE, MID = N/2 };
typedef struct { TerrainSample tiles[N][N]; } Parcel;

static TerrainSample sample(uint64_t seed, int x, int y)
{
    TerrainSample s;
    CHECK(terrain_sample(seed,TERRAIN_VERSION,(Cell){x,y},&s));
    return s;
}

static void check_bounds(void)
{
    TerrainSample s = {TERRAIN_KELP, 123};
    CHECK(!terrain_sample(1,TERRAIN_VERSION,(Cell){-1,-1},NULL));
    CHECK(!terrain_sample(1,0,(Cell){0,0},&s));
    CHECK(!terrain_sample(1,2,(Cell){36,36},&s));
    CHECK(!terrain_sample(1,UINT32_MAX,(Cell){-1,-1},&s));
    CHECK(s.kind == TERRAIN_KELP && s.variant == 123);

    for (int y = -1; y <= 36; ++y)
        for (int x = -1; x <= 36; ++x) {
            bool legacy = x >= 0 && x < 36 && y >= 0 && y < 36;
            TerrainSample a = sample(0,x,y), b = sample(UINT64_MAX,x,y);
            CHECK((a.kind == TERRAIN_LEGACY) == legacy);
            CHECK((b.kind == TERRAIN_LEGACY) == legacy);
            if (legacy) CHECK(!a.variant && !b.variant);
        }

    const int edges[] = {INT_MIN,INT_MIN+1,-10,-9,-1,0,35,36,INT_MAX-1,INT_MAX};
    for (size_t i = 0; i < sizeof edges / sizeof edges[0]; ++i)
        for (size_t j = 0; j < sizeof edges / sizeof edges[0]; ++j) {
            int x = edges[i], y = edges[j];
            TerrainSample a = sample(4173,x,y), b = sample(4173,x,y);
            CHECK(a.kind == b.kind && a.variant == b.variant);
            CHECK((a.kind == TERRAIN_LEGACY) == ((unsigned)x < 36 && (unsigned)y < 36));
        }
}

// Pin version 1 independently of generation order, including both seed halves.
static void check_v1(void)
{
    CHECK(TERRAIN_VERSION == 1 && N == 9);
    static const char *const rows[] = {
        "......KKK", "......KK.", ".........", ".........", ".........",
        ".........", "....o....", "...oo.C..", "......CC."
    };
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            TerrainSample s = sample(11,x-N,y-N);
            CHECK(s.kind >= TERRAIN_SAND && s.kind <= TERRAIN_SMALL_ROCK);
            CHECK("?.CKo"[s.kind] == rows[y][x]);
        }
    TerrainSample a = sample(0,-1,-1), b = sample(UINT64_C(1)<<63,-1,-1);
    CHECK(a.kind == TERRAIN_SAND && a.variant == 0xfb941507u);
    CHECK(b.kind == TERRAIN_SMALL_ROCK && b.variant == 0x264f5148u);
    a = sample(4173,35,-1);
    CHECK(a.kind == TERRAIN_KELP && a.variant == 0x7029d299u);
    b = sample(1,36,36);
    CHECK(b.kind == TERRAIN_CORAL && b.variant == 0x4b2fb007u);
}

static const Cell steps[] = {{1,0},{0,1},{-1,0},{0,-1}};

// Occupy a candidate site, then flood only bare sand from the north gate.
static bool connected(const Parcel *p, int left, int top, int w, int h)
{
    for (int y = top; y < top+h; ++y)
        for (int x = left; x < left+w; ++x)
            if (p->tiles[y][x].kind != TERRAIN_SAND) return false;

    bool seen[N][N] = {0}, door = false;
    Cell queue[N*N] = {{MID,0}};
    seen[0][MID] = true;
    int count = 1;
    for (int i = 0; i < count; ++i)
        for (int k = 0; k < 4; ++k) {
            int x = queue[i].x + steps[k].x, y = queue[i].y + steps[k].y;
            if ((unsigned)x >= N || (unsigned)y >= N || seen[y][x] ||
                p->tiles[y][x].kind != TERRAIN_SAND) continue;
            if (x >= left && x < left+w && y >= top && y < top+h) {
                door = true;
                continue;
            }
            seen[y][x] = true;
            queue[count++] = (Cell){x,y};
        }
    return door && seen[MID][0] && seen[MID][N-1] && seen[N-1][MID];
}

static bool accessible_site(const Parcel *p, int width, int height)
{
    for (int y = 1; y < N-height; ++y)
        for (int x = 1; x < N-width; ++x)
            if (connected(p,x,y,width,height)) return true;
    return false;
}

static void check_parcel(const Parcel *p, int counts[])
{
    CHECK(p->tiles[0][MID].kind == TERRAIN_SAND);
    CHECK(accessible_site(p,3,5) || accessible_site(p,5,3));
    int roots = 0;
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            TerrainKind kind = p->tiles[y][x].kind;
            CHECK(kind >= TERRAIN_SAND && kind <= TERRAIN_SMALL_ROCK);
            ++counts[kind];
            if (kind == TERRAIN_SAND) continue;
            ++roots;
            bool paired = false;
            for (int k = 0; k < 4; ++k) {
                int u = x + steps[k].x, v = y + steps[k].y;
                if ((unsigned)u < N && (unsigned)v < N && p->tiles[v][u].kind == kind)
                    paired = true;
            }
            CHECK(paired);
        }
    CHECK(roots >= 6 && roots <= 24);
}

// Visit a 2x2 neighborhood in both orders, reversing cell traversal too.
static void check_block(uint64_t seed, int left, int top, int counts[])
{
    Parcel p[4];
    for (int i = 0; i < 4; ++i)
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
                p[i].tiles[y][x] = sample(seed,left+i%2*N+x,top+i/2*N+y);

    for (int i = 3; i >= 0; --i) {
        bool different_x = false, different_y = false;
        for (int x = N-1; x >= 0; --x)
            for (int y = N-1; y >= 0; --y) {
                TerrainSample a = p[i].tiles[y][x], b = sample(seed,left+i%2*N+x,top+i/2*N+y);
                CHECK(a.kind == b.kind && a.variant == b.variant);
                different_x |= a.kind != p[i^1].tiles[y][x].kind;
                different_y |= a.kind != p[i^2].tiles[y][x].kind;
            }
        CHECK(different_x && different_y);
        check_parcel(&p[i],counts);
    }
}

int main(void)
{
    check_bounds();
    check_v1();
    for (int i = 0; i < 128; ++i) {
        uint64_t seed = i < 64 ? (uint64_t)i : UINT64_MAX - (uint64_t)(i-64);
        int counts[TERRAIN_SMALL_ROCK+1] = {0};
        for (int y = -18; y <= 36; y += 18)
            for (int x = -18; x <= 36; x += 18)
                if (x < 0 || y < 0 || x >= 36 || y >= 36) check_block(seed,x,y,counts);
        int low = INT_MIN/N*N, high = (INT_MAX/N-2)*N;
        check_block(seed,low,high,counts);
        check_block(seed,high,low,counts);
        CHECK(counts[TERRAIN_CORAL] && counts[TERRAIN_KELP] && counts[TERRAIN_SMALL_ROCK]);
    }
    return 0;
}
