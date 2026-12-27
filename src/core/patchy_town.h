#ifndef TOWN_PATCHY_TOWN_H
#define TOWN_PATCHY_TOWN_H

#include "core/day.h"

/* HEX-280: the finished town that came with the original game. It's there to look
 * at: nothing in it is saved or ever changes. tools/patchy_town.py writes
 * patchy_town.c and assets/desktop/patchy-town.png from the supplied files,
 * core/patchy_map.h answers questions about it and src/render/patchy.c draws it. */
enum { PATCHY_PICTURE = -1, PATCHY_RIDE = -2 };
enum { PATCHY_THINGS = 256, PATCHY_PICTURES = 256, PATCHY_WALKERS = 32, PATCHY_SIDE = 64 }; // At most

typedef struct {
    short x, y, w, h;            // In the shared picture sheet
    float width, anchor, shadow; // As in Definition, see catalog.h
    float foot;                  // From the picture's middle to its base's, in widths
} PatchyPicture;

typedef struct {
    short kind;       // From the catalog, PATCHY_PICTURE or PATCHY_RIDE
    short picture;    // Index into pictures, or a RideKind
    short x, y, w, h; // Cells, the way it lies there. The catalog may use another size.
    bool flipped;
    const char *name;
} PatchyThing;

typedef struct { short who; Cell start; } PatchyWalker; // Resident, first street cell

typedef struct {
    const char *speaker;
    int face; // Handed on to draw_patchy_speaker().
    const char *text;
} PatchyLine;

typedef struct PatchyTown {
    int width, height;         // Cells
    const char *const *ground; // Rows of ' ' outside, '.' sand, '#' street, '=' planks and '~' water
    const PatchyPicture *pictures;
    int picture_count;
    const PatchyThing *things; // Back to front. Streets run on underneath them.
    int thing_count;
    const PatchyWalker *walkers;
    int walker_count;
    const Cell *chests;        // Open cells where a chest can lie, at least nine
    int chest_count;

    // The words that go with it. The visit also works without any of them.
    const char *title, *enter, *leave; // Above the town and on the two crossings
    const PatchyLine *invitation;      // At home, once
    int invitation_count;
    const PatchyLine *arrival;         // On the first visit
    int arrival_count;
    const PatchyLine *homecoming;      // At home again, once, before the reward
    int homecoming_count;
} PatchyTown;

extern const PatchyTown patchy_town;

#endif
