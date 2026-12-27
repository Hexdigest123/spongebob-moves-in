/* HEX-93: how King Jellyfish looks, for the review only. One body plan carries both
 * versions: A grew out of the supplied pink jellyfish, B is tall, violet and see-through.
 * Units are pixels at 100% zoom. */
#ifndef KING_JELLY_ART_H
#define KING_JELLY_ART_H

#include "king_jelly_flight.h"
#include "render/art.h"

typedef enum { PINK_KING, GLASS_KING, KING_LOOKS } KingLook;

// How he holds himself in one picture. Everything here comes from ticks.
typedef struct {
    float pulse;   // Radians. He squeezes from 0 to 2, and opens again until 2 pi.
    float turn;    // Degrees to the side he swims to, from -90 to 90.
    float lean;    // Degrees, clockwise.
    Vector2 drift; // Units per second across the screen.
    float charge;  // Drawing up his arms before a zap, 0 to 1.
    float snap;    // Throwing them out, 1 to 0.
    float night;   // 0 to 1. His spots light up in the dark.
    float seconds;
} KingPose;

typedef struct {
    Texture2D sheet;
    RenderTexture2D stage;
} KingArt;

// assets/desktop/king-jelly.png, drawn by tools/king_jelly.py. The same cells as in PARTS there.
typedef enum { PINK_BELL, GLASS_BELL, PINK_ARM, GLASS_ARM, PINK_SPOT, GLASS_SPOT, PINK_SHINE, GLASS_SHINE,
               KEVIN_CROWN, NEPTUNE_CROWN, GLASS_FRILL, GLOW, STAR,
               BONE, BONE_HAND, BONE_FOOT, SOCKET, NOSE_HOLE, TEETH, RIBS, FISH_SKULL, FISH_BONES,
               KING_PARTS } KingPart;
extern const Rectangle king_parts[KING_PARTS];
enum { UNIT = 3, KING_SHEET_W = 1152, KING_SHEET_H = 784 }; // Three pixels in the sheet to a unit.

bool king_load(KingArt *k, const char *sheet);
void king_unload(KingArt *k);
// Build him up on his stage, before anything is drawn to the screen.
void pose_king(const KingArt *k, KingLook look, const KingPose *pose);
// at: the middle of his lip on the screen.
void draw_king(const KingArt *k, const Art *art, const KingPose *pose, Vector2 at, float zoom, float opacity);
// On the sand and streets, before the buildings. By night he lights them instead.
void king_shadow(const Art *art, Vector2 ground, float zoom, float strength);
void king_light(const Art *art, KingLook look, const KingPose *pose, Vector2 ground, Vector2 lip, float zoom, float opacity);
// The tip of one tentacle, from the middle of his lip.
Vector2 king_tip(KingLook look, const KingPose *pose, int arm);
// The tentacle in front that is closest to this side: -1 is left, 1 is right.
int king_near_arm(KingLook look, const KingPose *pose, int side);
KingPose king_pose(const KingFlight *k, float alpha, float seconds, float night);

// The town's own soft kernel and its rule for adding light: less where it is bright already.
void begin_glow(void);
void glow_at(const Art *art, Vector2 at, float rx, float ry, Color color, float power);
// One part of the sheet around a point, in premultiplied colors.
void draw_part(const KingArt *k, KingPart part, Vector2 at, Vector2 pivot, Vector2 scale, float angle, Color tint);
// A jagged bolt like the four on the supplied shock effect: white inside, cyan outside.
void draw_bolt(Vector2 from, Vector2 to, float width, unsigned seed);

#endif
