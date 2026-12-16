#ifndef TOWN_SCENERY_H
#define TOWN_SCENERY_H

#include "game.h"

typedef struct {
    Cell cell; // Stable root shared by the main plant (0) and companion (1).
    int part;
    Kind kind;
    Rectangle box;
    bool mirror;
} SceneryHit;

// Only owned Story pieces are selectable. Lookup also works offscreen.
bool pick_scenery(const Game *game, const Art *art, Vector2 point, SceneryHit *hit);
bool scenery_piece(const Game *game, const Art *art, Cell cell, int part, SceneryHit *hit);

#endif
