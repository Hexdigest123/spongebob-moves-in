/* HEX-93: what a bolt does to whoever it hits, for the review only. Nobody has a model of
 * their own for it: residents are drawn from their usual rig, small fish from their usual
 * sprite, and both go through the same shader. */
#ifndef KING_JELLY_ZAPPED_H
#define KING_JELLY_ZAPPED_H

#include "king_jelly_art.h"
#include "king_jelly_flight.h"

// Set this before pose_actors. The rest of the town needs no hooks.
typedef struct {
    int who, home; // A resident, or the id of a small fish's home. The other one is -1.
    float frame;   // Ticks since the bolt struck.
} Zapped;
extern Zapped zapped;

bool zapped_load(const KingArt *king, const char *skeleton);
void zapped_unload(void);
// Just the finished figure, standing at a point on the screen.
void draw_zapped_cell(const Art *art, Vector2 feet, float zoom);
// Sparks, smoke and soot around the victim. box: where they stand on the screen.
void draw_zap_effects(const Art *art, Rectangle box, float frame);

#endif
