#ifndef TOWN_CIVILIAN_H
#define TOWN_CIVILIAN_H

#include <raylib.h>
#include <stdint.h>

typedef enum { FISH_WAIT, FISH_WALK, FISH_ENTER, FISH_EAT, FISH_SIP } FishPose;

// One cycle per stride or 50-tick meal. The caller draws the served texture
// over the fins, with the bite edge or straw tip at civilian_mouth().
void draw_civilian(Rectangle box, uint32_t appearance, bool left, FishPose pose, float phase, Color tint);
Vector2 civilian_mouth(Rectangle box, uint32_t appearance, bool left, FishPose pose, float phase);

#endif
