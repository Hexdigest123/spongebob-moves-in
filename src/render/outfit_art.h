#ifndef TOWN_OUTFIT_ART_H
#define TOWN_OUTFIT_ART_H

#include "core/outfits.h"
#include "game.h"
#include "render/net.h"

// An outfit is the usual model in another skin, for some with stiff parts on
// its joints. Its files are read when somebody has it on, its portraits when
// something shows them. A town without outfits reads none of them.

// Load what the residents wear and drop the skins nobody wears anymore. Without
// a town, drop everything.
void outfit_art_sync(const Art *art, const FirstDay *day);

// What a resident has on in the scene that's playing.
typedef struct {
    int outfit;          // -1 in the usual clothes, also when a file can't be used
    Texture2D skin, wand;
    const RigData *meal; // Eating clip for those who have drawings of it in their usual clothes only
    const RigData *walk; // Clip 1 of a wandering job, even after changing clothes
    // Hat, wings, sleeves or skirt. The joints are numbered as in the resident's own rig.
    const RigData *rig;
    Texture2D sheet;
    int vertex, vertices, first, end; // Points and triangles of the parts in rig
    bool hat;            // The parts are where a head guard goes.
    Texture2D grin;      // For the one skin that has a beard in its place
    HandColors hand;     // Around a net. Zero is the bare hand.
} Dress;
Dress resident_dress(const Art *art, const Game *g, int who);

// An outfit can reach past the box of the resident's body: a star on the head or
// wings on the back. The shape is the box around all of it, for shadows and
// whatever goes above the head. In the usual clothes it's the body.
Rectangle resident_shape(const Game *g, int who, Rectangle body);
// The same in a scene that turns them around itself.
Rectangle resident_shape_facing(const Game *g, int who, Rectangle body, bool left);
// How far the middle of the shape is from the middle of the body.
static inline float shape_shift(Rectangle shape, Rectangle body)
{
    return (shape.x+shape.width*.5f)-(body.x+body.width*.5f);
}
// Is a point on the body or what reaches past it? Not in the corners between them.
bool resident_hit(const Game *g, int who, Rectangle body, Vector2 point, float margin);
// Street hover and input follow the last drawn throw, including the outfit.
bool street_hit(const Game *g, const Art *art, int who, Rectangle body, Vector2 point, float margin);

// The supplied portrait of an outfit, for the wardrobe. Also for one that's still locked.
Texture2D outfit_picture(const Art *art, int outfit);
// The portrait of a resident the way they're dressed now.
Texture2D resident_picture(const Art *art, const FirstDay *day, int who, Face face);
// The usual portraits are squeezed into powers of two, so each place gives the box
// for their true shape. A picture of an outfit has its own: same height, centered.
Rectangle picture_frame(const Art *art, int who, Texture2D picture, Rectangle usual);
// The same where a portrait stands for the resident in town: as tall as they are, plus the hat.
Rectangle picture_body(const Art *art, const FirstDay *day, int who, Texture2D picture, Rectangle usual);
// The part with the face in the normal portrait, or an empty box in the usual clothes.
Rectangle picture_face(const FirstDay *day, int who);

#endif
