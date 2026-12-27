#ifndef TOWN_RENDER_SPORTS_H
#define TOWN_RENDER_SPORTS_H

#include "game.h"

// The places of the Bikini Bottom Games (HEX-309). All but the dojo, the shop and the
// torch are supplied models that keep moving. Their current pose is the picture of the
// kind in Art, so the street, menus, shadows and clicks treat it like any other building.
static inline bool sports_model(int kind)
{
    return kind >= CLIMBING_WALL && kind <= SWIMMING_POOL && kind != KARATE_DOJO;
}

bool sports_init(Art *art);
void sports_free(Art *art); // The pictures belong to Art.
// Take the sheet of parts of a model, load its rig and lay out its pictures. An empty
// reverse has no writing on it, otherwise it's from facing_image().
bool sports_add(Art *art, int kind, Image sheet, Image reverse);

// Pose what is in view. Call this before BeginDrawing, in every mode. All places of a
// kind show the same moment of the town's clock.
void pose_sports(const Game *g, const Art *art);

// Whether a point in the box of a placed model is on it at this moment.
bool sports_hit(const Game *g, const Art *art, int kind, int facing, Rectangle box, Vector2 point);

// The parts that shine at night, in their own colors, and clear everywhere else. Works
// on a sheet of parts and on a finished picture. Empty for a place without lights.
Image sports_lamps(int kind, Image sheet);

#endif
