#ifndef TOWN_SCENERY_H
#define TOWN_SCENERY_H

#include "game.h"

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
// The terrain and grid need the same safe apron around the visible cells.
bool landscape_center(TownCamera camera, Cell *cell);
// Same direction bits as town_path_mask, including streets across the original boundary.
int landscape_path_mask(const Game *game, Cell cell);
// Signed footprint-center order in half cells; break ties by Town index.
int64_t object_depth(const Town *town, int index);
void draw_cake_targets(const Game *game, const Art *art);

#endif
