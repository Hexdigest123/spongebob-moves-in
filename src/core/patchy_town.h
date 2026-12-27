#ifndef TOWN_PATCHY_TOWN_H
#define TOWN_PATCHY_TOWN_H

#include "core/day.h"

/* HEX-280: the finished town that came with the original game. It's there to look
 * at: nothing in it is saved or ever changes. tools/patchy_town.py writes
 * patchy_town.c and assets/desktop/patchy-town.png from the supplied files. */
enum { PATCHY_PICTURE = -1, PATCHY_RIDE = -2 };
enum { PATCHY_THINGS = 256, PATCHY_WALKERS = 32, PATCHY_SIDE = 64 }; // At most

typedef struct {
    short x, y, w, h;                  // In the shared picture sheet
    float width, anchor, shadow, foot; // As in Definition, see catalog.h
} PatchyPicture;

typedef struct {
    short kind;       // From the catalog, PATCHY_PICTURE or PATCHY_RIDE
    short picture;    // Index into pictures, or a RideKind
    short x, y, w, h; // Cells, the way it lies there
    bool flipped;
    const char *name;
} PatchyThing;

typedef struct { short who; Cell start; } PatchyWalker; // Resident, first street cell

typedef struct PatchyTown {
    int width, height;         // Cells
    const char *const *ground; // Rows of ' ' outside, '.' sand, '#' street and '=' planks
    const PatchyPicture *pictures;
    int picture_count;
    const PatchyThing *things; // Back to front. Streets run on underneath them.
    int thing_count;
    const PatchyWalker *walkers;
    int walker_count;
    const Cell *chests;        // Open sand for the day's chests
    int chest_count;
} PatchyTown;

extern const PatchyTown patchy_town;

#endif
