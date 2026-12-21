#ifndef TOWN_CIVILIAN_H
#define TOWN_CIVILIAN_H

#include "render/art.h"
#include <stdint.h>

typedef enum { FISH_WAIT, FISH_WALK, FISH_ENTER, FISH_EAT, FISH_SIP } FishPose;

// One cycle per stride or 50-tick meal. The caller draws the served texture
// over the fins, with the bite edge or straw tip at civilian_mouth().
enum { FISH_FRAMES = 18, FISH_WIDTH = 112, FISH_HEIGHT = 160, FISH_ROWS = 4 };
extern const char *const civilian_sheets[STREET_FISH_COUNT];
int civilian_model(uint32_t appearance);
float civilian_foot_x(uint32_t appearance, bool left);
Rectangle civilian_frame(FishPose pose, float phase);
void draw_civilian(const Art *art, Rectangle box, uint32_t appearance, bool left, FishPose pose, float phase, Color tint);
Vector2 civilian_mouth(Rectangle box, uint32_t appearance, bool left, FishPose pose, float phase);

#endif
