#ifndef TOWN_RENDER_HAUNTS_H
#define TOWN_RENDER_HAUNTS_H

#include "game.h"
#include "core/haunts.h"

// Who is about in town, at most one of each kind, and the picture of what's in
// their hand during a meal, or {0}. The event supplies all three.
int haunt_count(const Game *g);
Haunt haunt_at(const Game *g, int index);
Texture2D haunt_dish(const Game *g, const Art *art, int index);
void haunts_refresh(Game *g); // On load, roster or layout changes
void haunts_step(Game *g);
bool haunt_serve(Game *g, int guest); // Commits first, then plays at most once
bool haunt_hit(const Game *g, const Art *art, const Haunt *h, Vector2 point);
int pick_haunt(const Game *g, const Art *art, Vector2 point); // Kind or -1

bool haunts_init(Cast *cast);
void haunts_free(Cast *cast);
void pose_haunts(const Game *g, const Art *art); // Called by pose_actors.
void slasher_meal(const RigData *r, RigMatrix *pose, float f, bool drink, bool left);
Vector2 angler_lamp(const Game *g, const Art *art, const Haunt *h);

Vector2 haunt_foot(const Game *g, const Haunt *h); // The point on the ground below the figure.
Rectangle haunt_box(const Game *g, const Haunt *h); // Body bounds for the shadow and signs.
Rectangle haunt_reach(const Game *g, const Haunt *h); // Everything drawn, the aura included.
// The current pose. A mask pass keeps its own shader.
void draw_haunt(const Game *g, const Art *art, const Haunt *h, Color tint);
void draw_haunt_card(const Art *art, const Haunt *h, Vector2 foot);
// A soft rim around the figure, for additive blending.
void draw_haunt_aura(const Game *g, const Art *art, const Haunt *h, Color tint);
void draw_haunt_outline(const Game *g, const Art *art, const Haunt *h, Color tint);
// On the screen, in the current pose.
Vector2 haunt_hand(const Game *g, const Art *art, const Haunt *h);
Vector2 haunt_mouth(const Game *g, const Art *art, const Haunt *h);
Rectangle haunt_dish_box(const Game *g, const Art *art, int index); // Empty without a dish.
void draw_haunt_dish(const Game *g, const Art *art, int index, Color tint);

// The bubbles of the witch's cauldron. box is where its picture goes.
void draw_brew(const Game *g, int facing, Rectangle box, float alpha);

#endif
