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
static inline int64_t clutter_depth(SceneryHit piece) // Like object_depth().
{
    return 2*((int64_t)piece.cell.x+piece.cell.y);
}

// The terrain and grid need the same safe apron around the visible cells.
bool landscape_center(TownCamera camera, Cell *cell);
// Same direction bits as town_path_mask, including streets across the original boundary.
int landscape_path_mask(const Game *game, Cell cell);
// Signed footprint-center order in half cells; break ties by Town index.
int64_t object_depth(const Town *town, int index);
void draw_cake_targets(const Game *game, const Art *art);

// Somebody else's town: rows of '.' sand, '#' street, '=' planks and ' ' outside.
// Its pier runs along the west side.
typedef struct { const char *const *rows; int width, height; } GroundMap;
static inline char map_ground(GroundMap m, int x, int y)
{
    return x >= 0 && y >= 0 && x < m.width && y < m.height ? m.rows[y][x] : ' ';
}
void draw_map_landscape(TownCamera camera, const Art *art, GroundMap map);
void draw_map_plants(TownCamera camera, const Art *art, GroundMap map); // Only outside.

#endif
