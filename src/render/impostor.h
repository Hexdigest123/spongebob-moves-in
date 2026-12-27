#ifndef TOWN_IMPOSTOR_H
#define TOWN_IMPOSTOR_H

#include "render/art.h"
#include "render/view.h"

// MechaSpongeBob, unit 3049. The review owns the sheet and supplies the
// performance. Nothing in Story schedules a visit or consumes clicks yet.
typedef enum {
    MECHA_IDLE, MECHA_WALK, MECHA_CHEER, MECHA_WISH, MECHA_EATING, MECHA_GIMMIE, MECHA_DENY, MECHA_CLIPS
} MechaClip;

typedef struct Impostor {
    RigData rig;
    Texture2D skin, portrait;
    RenderTexture2D sheet;
    Vector2 position; // Cells, like a walker
    bool left;
    Vector2 shoulder, hand; // Pixels from the feet at 100%, already mirrored
} Impostor;

bool impostor_load(Impostor *actor);
void impostor_free(Impostor *actor);
// Frame is in 30 Hz active ticks. Weight blends a take up from rest.
void impostor_pose(Impostor *actor, const Art *art, MechaClip clip, float frame, float weight);
Vector2 impostor_point(const Impostor *actor, TownCamera camera, Vector2 offset);
bool impostor_shoulder(const Impostor *actor, TownCamera camera, Vector2 point);
void draw_impostor(const Art *art, TownCamera camera, bool mask);

#endif
