#ifndef TOWN_SCENERY_H
#define TOWN_SCENERY_H

#include "game.h"
#include "core/boardwalk.h"

typedef struct {
    Cell cell; // Signed root. Exterior terrain has just the main plant (0).
    int part;
    Kind kind;
    Rectangle box;
    bool mirror;
    double depth; // Only for crates and barrels, see street_depth().
} SceneryHit;

// Only owned Story pieces are selectable. Lookup also works offscreen.
// Check town_inside(hit.cell) before starting a classic clearing job.
bool pick_scenery(const Game *game, const Art *art, Vector2 point, SceneryHit *hit);
bool scenery_piece(const Game *game, const Art *art, Cell cell, int part, SceneryHit *hit);

// Plants lie below everything else. Crates and barrels on the boardwalk are solid:
// they stand among the residents and buildings, back to front, on locked sections too.
enum { CLUTTER_MAX = BOARDWALK_SECTIONS*DAY_EDGE*DAY_EDGE };
int boardwalk_clutter(const Game *game, const Art *art, Rectangle area, bool drawing, SceneryHit out[CLUTTER_MAX]);
bool pick_clutter(const Game *game, const Art *art, Vector2 point, SceneryHit *hit); // The frontmost.

// The terrain and grid need the same safe apron around the visible cells.
bool landscape_center(TownCamera camera, Cell *cell);
// Same direction bits as town_path_mask, including streets across the original boundary.
int landscape_path_mask(const Game *game, Cell cell);
// Signed footprint-center order in half cells; break ties by Town index.
int64_t object_depth(const Town *town, int index);
// The same for a crate, a ride or somebody's feet. Beside the end of a long building the
// centers can say the opposite of what is in front, so there the side decides.
double street_depth(const City *city, double x, double y, Footprint f);
// The same for the lower edge of a walker's box on the screen.
float street_line(const Game *g, Rectangle box, Vector2 at);
// At this pointer, is a pedestrian ahead of lots, clutter and City sprites?
// Use INFINITY for poses drawn in front of ordinary buildings.
bool walker_visible(const Game *g, const Art *art, Vector2 point, float line);
void draw_cake_targets(const Game *game, const Art *art);

#endif
