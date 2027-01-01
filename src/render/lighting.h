#ifndef TOWN_LIGHTING_H
#define TOWN_LIGHTING_H

#include "game.h"

// Periodic weights in [0,1]. Twilight peaks at both dusk and dawn.
float night_amount(int sky_ticks);
float dusk_amount(int sky_ticks);
// World-space bubbles are drawn above the lit street and below the HUD.
Color bubble_tint(int sky_ticks);
void draw_lighting(const Game *g, const Art *art);
void preview_light(const Game *g, const Art *art, Rectangle box);
// The Treedome and North Pole also mask closer lots, using the source's town index.
enum { MASK_STREET = -1, MASK_FOREGROUND = -2 };
void draw_light_blockers(const Game *g, const Art *art, Rectangle box, int town_index);
void draw_driving_mask(const Game *g, const Art *art, Object o, int size, int facing);
void draw_sky(int ticks);
void island_light(const Game *g, const Art *art, int kind, Rectangle box, bool flipped);
float light_source(const Game *g, const Art *art, Object o, int index, int facing, Vector2 *foot, float *range);
Color fixture_color(int kind, int mode);
Image light_mask(int kind, Image source);
Image transport_light_mask(Image source);
Image rear_light_mask(int kind, Image source);
Image spill_gradient(void);
void lamp_preview(const Art *art, int kind, int mode, Rectangle box, bool flipped);

#endif
