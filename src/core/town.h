/* Headless town model: grid occupancy, paths, persistence and the fixed-step clock.
 * Pure C11, no rendering or platform dependencies. */
#ifndef TOWN_H
#define TOWN_H

#include <stdbool.h>
#include <stdint.h>

#define TOWN_SIZE 36
// Story includes the expanded orchard and 256 prizes. Keep Sandbox files within their original limit.
#define SANDBOX_LIMIT 512
#define MAX_OBJECTS 896
#define MAX_KINDS 255 // One byte per root in a parcel
#define SIM_HZ 30

typedef struct { int x, y; } Cell;

/* x,y is the minimum cell; the object covers x..x+w-1, y..y+h-1. */
typedef struct { int kind, x, y; } Object;

/* Indexed by kind. A kind is valid when 0 <= kind < MAX_KINDS and w,h > 0. */
typedef struct { int w, h; } Footprint;
static inline Footprint oriented(Footprint f, int flipped)
{
    return (flipped & 1) ? (Footprint){f.h, f.w} : f;
}

/* `Town t = {0};` is an empty world. paths is indexed [y][x]. */
typedef struct {
    Object objects[MAX_OBJECTS];
    unsigned char light_mode[MAX_OBJECTS]; // indexed like objects; 0 uses the original fixture color
    unsigned char flipped[MAX_OBJECTS]; // 0..3; bit 0 swaps axes, bit 1 faces rear
    int count;
    bool paths[TOWN_SIZE][TOWN_SIZE];
    // Optional per-object size, derived from the layout and never serialized.
    int expanded_index_plus1;
    Footprint expanded_size;
} Town;

typedef enum {
    PLACE_OK,
    PLACE_OUTSIDE,
    PLACE_OCCUPIED,
    PLACE_PATH,
    PLACE_FULL,
    PLACE_INVALID,
    PLACE_PLANKS, // Garden plots and fruit trees need sand, not a boardwalk section.
    PLACE_GATE,   // The doorstep of a ride has to stay free, from rides and anything else.
    // Only rides ask for the rest. They report the last one from PLACE_GATE on.
    PLACE_DEBRIS,   // Something is left to clear on this boardwalk section.
    PLACE_FOR_SALE, // The town doesn't own this boardwalk section yet.
    PLACE_BOARDWALK // Off the boardwalk.
} PlaceResult;

bool town_inside(Cell cell);
/* Current oriented size, including a layout-specific expansion. */
Footprint town_footprint(const Town *t, const Footprint *sizes, int index);
/* Check a proposed, already oriented footprint against the Sandbox layout. */
PlaceResult town_check_footprint(const Town *t, const Footprint *sizes, Object obj, int moving, Footprint size);
/* Story can use all MAX_OBJECTS even with zero margin and can extend the
 * bounds by margin cells on each side. Paths stay on the original grid. */
PlaceResult town_check_extended(const Town *t, const Footprint *sizes, Object obj, int moving,
                                Footprint size, int margin);
/* Fold signed cells into a temporary bitmap. A clear bit rules out overlap;
 * a repeated bit requires an exact check since distant cells can share it. */
enum { COVERAGE_SIZE = 128 };
typedef struct { uint64_t bits[COVERAGE_SIZE*COVERAGE_SIZE/64]; } TownCoverage;
static inline bool town_mark_cell(TownCoverage *coverage, Cell c)
{
    unsigned i = (unsigned)c.y % COVERAGE_SIZE * COVERAGE_SIZE + (unsigned)c.x % COVERAGE_SIZE;
    uint64_t bit = UINT64_C(1) << (i%64);
    bool hit = (coverage->bits[i/64] & bit) != 0;
    coverage->bits[i/64] |= bit;
    return hit;
}
/* Rebuilding in order: zero coverage with the empty Town and check each addition
 * before appending it. Discard on failure or any move, removal or resize. */
PlaceResult town_check_append(const Town *t, const Footprint *sizes, Object obj, Footprint size,
                             int margin, TownCoverage *coverage);
/* Index of the object covering cell, or -1 when empty. */
int town_at(const Town *t, const Footprint *sizes, Cell cell);
/* moving = -1 checks an addition; moving >= 0 checks replacing that object,
 * ignoring its current cells. Default calls retain facing on moves. */
PlaceResult town_check_facing(const Town *t, const Footprint *sizes, Object obj, int moving, int flipped);
PlaceResult town_check(const Town *t, const Footprint *sizes, Object obj, int moving);
/* Applies town_check; on failure the town is left unchanged. */
bool town_place(Town *t, const Footprint *sizes, Object obj, int moving);
bool town_place_facing(Town *t, const Footprint *sizes, Object obj, int moving, int flipped);
/* Removes an object; later objects shift down one index, keeping their order. */
bool town_remove(Town *t, int index);
/* Sets or clears a path. Refuses outside or occupied cells.
 * Returns true only when the cell changed. */
bool town_path(Town *t, const Footprint *sizes, Cell cell, bool enabled);
/* Neighbouring path cells: west(-x)=1, south(+y)=2, east(+x)=4, north(-y)=8.
 * Returns 0 for cells outside the town. */
int town_path_mask(const Town *t, Cell cell);

/* Validates against the Sandbox catalog before atomically replacing path. */
bool town_save(const Town *t, const char *path);
/* Fully validates the file before replacing *t; on failure *t is unchanged. */
bool town_load(Town *t, const Footprint *sizes, const char *path);

/* remainder is the fraction of the next tick (0..1), usable as a render alpha. */
typedef struct {
    unsigned long long ticks;
    double remainder;
} SimClock;

/* Returns the number of fixed ticks to run this frame (at most 5).
 * Pausing, or a frame longer than the cap, discards pending time: no catch-up. */
int sim_advance(SimClock *clock, double frame_seconds, bool paused);

#endif
