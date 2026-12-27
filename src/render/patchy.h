#ifndef TOWN_RENDER_PATCHY_H
#define TOWN_RENDER_PATCHY_H

#include "render/homes.h"

/* Patchy's town (HEX-280) is drawn like the player's own: draw_landscape,
 * draw_boardwalk, draw_scenery and draw_town take a separate Game that has
 * `elsewhere` set. Its things and strollers come in as HomeSprites. */

// Called after every frame of a visit, first behind the crossing. Only the first
// call loads. False sends the player back home with a message.
bool patchy_load(Art *art);
void patchy_unload(Art *art);

// The visit shares the player's sky and clock.
const Game *patchy_stage(const Game *g, TownCamera camera);
void draw_patchy(const Game *stage, const Art *art);
// The foremost thing under the pointer, or NULL.
const PatchyThing *patchy_pick(const Game *stage, const Art *art, Vector2 point);
// Repeat a click to inspect the next solid object underneath, wrapping at the back.
const PatchyThing *patchy_pick_after(const Game *stage, const Art *art, Vector2 point, const PatchyThing *after);

const Ride *patchy_ride(const PatchyThing *thing);
bool patchy_walks(const Game *stage, int who);
void draw_patchy_picture(const Art *art, const PatchyPicture *p, bool flipped, Rectangle box);
bool patchy_picture_hit(const Art *art, const PatchyPicture *p, bool flipped, Rectangle box, Vector2 point);
// The soft silhouette for cast shadows, in a cell like those of the catalog.
Rectangle patchy_shadow_cell(int picture);

// These three can come before patchy_load(): two belong to the player's own town.
void draw_patchy_button(const Art *art, Vector2 center, float radius);
void draw_patchy_speaker(const Art *art, int face, Rectangle box); // Standing on its lower edge
void draw_patchy_crossing(const Art *art);

static inline const PatchyPicture *home_sprite_picture(const Game *g, HomeSprite s)
{
    return s.thing && s.thing->kind == PATCHY_PICTURE ? &g->elsewhere->pictures[s.thing->picture] : NULL;
}

// Where a sprite stands, as a fraction from its left edge.
static inline float home_sprite_across(const Game *g, HomeSprite s)
{
    const PatchyPicture *p = home_sprite_picture(g,s);
    if (p) return .5f+(s.thing->flipped ? -p->foot : p->foot);
    return s.thing && s.thing->kind >= 0 ? foot_across(s.thing->kind,s.thing->flipped) : .5f;
}

#endif
