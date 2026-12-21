#ifndef TOWN_CIVILIAN_H
#define TOWN_CIVILIAN_H

#include "render/art.h"
#include "core/housing.h"

typedef enum { FISH_WAIT, FISH_WALK, FISH_ENTER, FISH_EAT, FISH_SIP } FishPose;

// One cycle per stride or 50-tick meal. The caller draws the served texture
// over the fins, with the bite edge or straw tip at civilian_mouth().
enum { FISH_FRAMES = 18, FISH_WIDTH = 112, FISH_HEIGHT = 160, FISH_ROWS = 4,
       CROWD_PER_SHEET = 5 };
extern const char *const civilian_sheets[STREET_SHEET_COUNT];
int civilian_sheet(int look);
// These masks use the same threshold for all sheets, including the first four.
unsigned char *civilian_mask(int sheet, Image image);
bool civilian_mask_hit(const unsigned char *mask, int x, int y);
// Reconcile only on town or purchase-preview changes. NULL releases the set.
bool art_sync_civilians(Art *art, const City *city, bool preview);
Vector2 civilian_foot(int look, bool left); // Fraction of the display box.
float civilian_width(int look); // Width at the nominal 78-pixel street height.
Rectangle civilian_frame(int look, FishPose pose, float phase);
// The raw frame also supplies the silhouette for the lighting pass. Visible
// fish use their own household's shake timer, even when sharing a look.
void draw_civilian(const Art *art, Rectangle box, int look, bool left, FishPose pose, float phase, Color tint);
void draw_home_fish(const Art *art, Rectangle box, const CityHome *home, bool left,
                    FishPose pose, float phase, Color tint);
void draw_civilian_portrait(const Art *art, const CityHome *home, SimClock clock,
                            Vector2 center, float width, float height);
Vector2 civilian_mouth(Rectangle box, int look, bool left, FishPose pose, float phase);

#endif
