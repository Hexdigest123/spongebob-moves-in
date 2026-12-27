#ifndef TOWN_SHADOWS_H
#define TOWN_SHADOWS_H

#include "render/rides.h"

// Coordinates in the ground plane have twice the screen-space y scale.
typedef struct {
    Vector2 foot, direction;
    float width, length, height, opacity;
    int kind;
    int facing;
    const Ride *ride; // In place of a kind and its still mask.
    int picture; // Likewise in Patchy's town, plus 1.
} CastShadow;

typedef struct {
    CastShadow casts[3*MAX_OBJECTS]; // sky and up to two local sources per object
    int count;
} Shadows;

Image shadow_mask(int kind, Image image);
Image soft_shadow(Image image); // The same for any picture.
void plan_shadows(Shadows *out, const Game *g, const Art *art);
void draw_shadows(const Shadows *shadows, const Art *art);
float shade_at(const Shadows *shadows, Vector2 foot, float elevation);
void draw_jellies(const Game *g, const Shadows *shadows);
bool quiet_sign_base(const Game *g, Vector2 *point);
void draw_quiet_sign(const Game *g, const Art *art, const Shadows *shadows, Vector2 point);

#endif
