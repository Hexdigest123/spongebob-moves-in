#ifndef TOWN_RENDER_PATCHY_H
#define TOWN_RENDER_PATCHY_H

#include "game.h"
#include "core/patchy_town.h"

/* Everything the visit needs to show Patchy's town (HEX-280). patchy.c is only a
 * stand-in so far: the catalog's sprites, and a bare lot where it has none. */

// Called after every frame of a visit, first behind the crossing. Be quick once
// the pictures are there. False sends the player back home with a message.
bool patchy_load(Art *art);

// The town for this frame as a stand-in Game: the given camera, the player's
// clock and sky, and the walkers with their gait. Goes through pose_actors, too.
const Game *patchy_stage(const Game *g, TownCamera camera);
void draw_patchy(const Game *stage, const Art *art);
// The foremost thing under the pointer, or NULL.
const PatchyThing *patchy_pick(const Game *stage, const Art *art, Vector2 point);

// These three can come before patchy_load(): two belong to the player's own town.
void draw_patchy_button(const Art *art, Vector2 center, float radius);
void draw_patchy_speaker(const Art *art, int face, Rectangle box); // Standing on its lower edge
void draw_patchy_crossing(const Art *art, bool home, float done);  // The whole view, done from 0 to 1

#endif
