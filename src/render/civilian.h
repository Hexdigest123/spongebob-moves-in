#ifndef TOWN_CIVILIAN_H
#define TOWN_CIVILIAN_H

#include "render/art.h"

typedef enum { FISH_WAIT, FISH_WALK, FISH_ENTER, FISH_EAT, FISH_SIP } FishPose;

// One cycle per stride or 50-tick meal. The caller draws the served texture
// over the fins, with the bite edge or straw tip at civilian_mouth().
enum { FISH_FRAMES = 18, FISH_WIDTH = 112, FISH_HEIGHT = 160, FISH_ROWS = 4,
       CROWD_PER_SHEET = 5 };
extern const char *const civilian_sheets[STREET_SHEET_COUNT];
int civilian_sheet(int look);
// After upload, validate the layout and keep only alpha for the crowd.
bool civilian_prepare_mask(int sheet, Image *image);
Vector2 civilian_foot(int look, bool left); // Fraction of the display box.
float civilian_width(int look); // Width at the nominal 78-pixel street height.
Rectangle civilian_frame(int look, FishPose pose, float phase);
void draw_civilian(const Art *art, Rectangle box, int look, bool left, FishPose pose, float phase, Color tint);
Vector2 civilian_mouth(Rectangle box, int look, bool left, FishPose pose, float phase);

#endif
