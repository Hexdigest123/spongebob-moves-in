#ifndef TOWN_RENDER_PATCHY_H
#define TOWN_RENDER_PATCHY_H

#include "render/homes.h"

/* Patchy's town (HEX-280) is drawn like the player's own: draw_landscape,
 * draw_boardwalk, draw_scenery and draw_town take a stand-in Game that has
 * `elsewhere` set. Its things and strollers come in as HomeSprites. */

bool patchy_load(Art *art); // The pictures, before the first visit is drawn.
void patchy_unload(Art *art);

// The stand-in for this frame. The sky and the clock are the player's.
const Game *patchy_stage(const Game *g, TownCamera camera);
// The foremost thing under the pointer, or NULL.
const PatchyThing *patchy_pick(const Game *stage, const Art *art, Vector2 point);

const Ride *patchy_ride(const PatchyThing *thing);
bool patchy_walks(const Game *stage, int who);
void draw_patchy_picture(const Art *art, const PatchyPicture *p, bool flipped, Rectangle box);
bool patchy_picture_hit(const Art *art, const PatchyPicture *p, bool flipped, Rectangle box, Vector2 point);
// The soft silhouette for cast shadows, in a cell like those of the catalog.
Rectangle patchy_shadow_cell(int picture);

static inline const PatchyPicture *home_sprite_picture(const Game *g, HomeSprite s)
{
    return s.thing && s.thing->kind == PATCHY_PICTURE ? &g->elsewhere->pictures[s.thing->picture] : NULL;
}

// Where a sprite stands, as a fraction from its left edge.
static inline float home_sprite_across(const Game *g, HomeSprite s)
{
    const PatchyPicture *p = home_sprite_picture(g,s);
    return p ? .5f+(s.thing->flipped ? -p->foot : p->foot) : .5f;
}

#endif
