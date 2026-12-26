#ifndef TOWN_TERRAIN_H
#define TOWN_TERRAIN_H

#include "core/town.h"

#include <stdint.h>

#define TERRAIN_VERSION 1u
enum { TERRAIN_EDGE = 9 };

typedef enum {
    TERRAIN_LEGACY, // [0,36) on both axes: use the original ground and scenery rules.
    TERRAIN_SAND,   // Bare sand, clear for a route or building before player edits.
    TERRAIN_CORAL,
    TERRAIN_KELP,
    TERRAIN_SMALL_ROCK
} TerrainKind;

typedef struct {
    TerrainKind kind;
    uint32_t variant; // Stable per-cell bits for sand grain, sprite choice, scale and facing.
} TerrainSample;

/* Sample the unedited base at an absolute signed cell, including (-1,-1).
 * Coral, kelp and rocks each mark one potential obstacle rooted on sand at
 * this cell. Apply saved removals, roads and objects afterwards. Ownership
 * and movement rules belong to the caller. Legacy cells have variant zero.
 * Each new 9x9 parcel (origin a multiple of 9) has a 5x3 or 3x5 sand site
 * and a connected sand route between all four edge midpoints beside it.
 * A null output or unsupported version returns false without writing. */
bool terrain_sample(uint64_t seed, uint32_t version, Cell cell, TerrainSample *out);
int terrain_plant(TerrainSample sample); // Base catalog kind before the player's edits, or -1.

#endif
