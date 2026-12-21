#ifndef TOWN_CLEAR_BRUSH_H
#define TOWN_CLEAR_BRUSH_H

#include "game.h"

// Free workers and free clearing records both limit a selection. Only the
// record stays occupied when its timer finishes and a star appears.
int brush_slots(const Game *g);
void brush_begin(Game *g);
// Both endpoints are on the unobscured map. Use the same point for a click.
void brush_sample(Game *g, const Art *art, Vector2 start, Vector2 finish);
// Start the reviewed jobs together. The caller owns feedback, panel state,
// dirty tracking and resetting the selection after success or cancellation.
bool brush_confirm(Game *g, const Art *art);

#endif
