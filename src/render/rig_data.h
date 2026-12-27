#ifndef TOWN_RIG_DATA_H
#define TOWN_RIG_DATA_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float uv[2];
    uint8_t joints[4];
    float local[4][4]; // Preweighted joint-space xyzw; w is the weight.
} RigVertex;

typedef struct { float m[3][4]; } RigMatrix;
typedef struct { int count; RigMatrix *frames; } RigClip;

enum { RIG_CLIPS = 10 };

typedef struct {
    int bones, vertices, body_triangles, triangles;
    char names[48][24];
    RigVertex *points;
    uint16_t *indices;
    RigClip clips[RIG_CLIPS];
} RigData;

// Free a loaded rig before reusing it. Failure leaves out empty.
bool rig_load(RigData *out, const char *path);
void rig_free(RigData *rig);
int rig_joint(const RigData *rig, const char *name);
// Writes bones matrices. Fractional frames loop; missing clips use clip 0.
void rig_sample(const RigData *rig, int clip, float frame, RigMatrix *out);

#endif
