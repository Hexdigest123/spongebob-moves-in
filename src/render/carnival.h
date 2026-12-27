#ifndef TOWN_RENDER_CARNIVAL_H
#define TOWN_RENDER_CARNIVAL_H

#include "render/shadows.h"

// Call once the skins are loaded: gives the live kinds their picture,
// their lights and their click mask in Art.
bool carnival_init(Art *art);
LiveLot *carnival_lot(Cast *cast, int kind); // NULL unless the kind keeps moving.
void carnival_free(Art *art); // Before the other textures of Art.
void pose_carnival(const Game *g, const Art *art); // Called by pose_actors.
bool carnival_hit(const Game *g, const Art *art, int kind, int facing, Rectangle box, Vector2 point);

// What shines at night on a picture or a skin, as light over a clear ground.
// A mirrored picture has its lettering the right way round.
Image carnival_lights(int kind, Image picture, bool mirrored);
// The alpha of a live skin's lights also has to say where the skin has holes.
void carnival_lamps(Image lights, Image skin);
Color carnival_glow(int kind); // What falls on the ground and the neighbors; alpha is its strength.
void draw_carnival_lights(const Art *art, int kind, int facing, Rectangle box, float power);
void draw_carnival_shadow(const Art *art, CastShadow s, Color shade); // Of one that keeps moving.

#endif
