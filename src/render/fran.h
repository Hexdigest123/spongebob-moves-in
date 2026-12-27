#ifndef TOWN_FRAN_H
#define TOWN_FRAN_H

#include "render/art.h"
#include "render/view.h"

// Unit 3045 is disabled in Units.csv. The art review owns the visitor.
typedef enum { FRAN_NORMAL, FRAN_IRRITABLE, FRAN_MOODS } FranMood;
typedef enum {
    FRAN_IDLE, FRAN_WALK, FRAN_CHEER, FRAN_WISH, FRAN_EATING, FRAN_GIMMIE, FRAN_DENY, FRAN_CLIPS
} FranClip;

typedef struct Fran {
    RigData rig[FRAN_MOODS];
    Texture2D skin[FRAN_MOODS], cheer;
    RenderTexture2D sheet, portrait[FRAN_MOODS];
    Vector2 position; // Feet, in cells
    bool left;
    Vector2 hand, mouth; // Offsets from the feet at 100%, including facing
} Fran;

bool fran_load(Fran *a, const Art *art);
void fran_free(Fran *a);
// Sample in active 30 Hz ticks. Blend into the selected rig's own idle stance.
void fran_pose(Fran *a, const Art *art, FranMood mood, FranClip clip, float frame, float weight);
void draw_fran(const Art *art, TownCamera camera, bool mask);
void draw_fran_portrait(const Art *art, FranMood mood, Rectangle box);

#endif
