#include "rig_data.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(float) == 4 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128,
               "RIG1 requires binary32 floats");

static uint16_t u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static bool floats(const uint8_t *p, float *out, int count)
{
    for (int i = 0; i < count; ++i, p += 4) {
        uint32_t bits = u16(p) | (uint32_t)u16(p + 2) << 16;
        if ((bits & 0x7f800000u) == 0x7f800000u) return false;
        memcpy(out + i, &bits, sizeof bits);
    }
    return true;
}

static bool read_vertex(FILE *f, RigVertex *v, int bones)
{
    uint8_t data[76];
    if (!fread(data, sizeof data, 1, f) || !floats(data, v->uv, 2)) return false;
    memcpy(v->joints, data + 8, 4);
    float sum = 0;
    for (int i = 0; i < 4; ++i) {
        if (v->joints[i] >= bones || !floats(data + 12 + 16*i, v->local[i], 4)) return false;
        float weight = v->local[i][3];
        if (weight < 0 || weight > 1) return false;
        sum += weight;
    }
    return fabsf(sum - 1) <= 0.001f;
}

static bool read_clip(FILE *f, RigData *rig)
{
    uint8_t header[4];
    if (!fread(header, sizeof header, 1, f)) return false;
    int id = u16(header), count = u16(header + 2);
    if (id >= RIG_CLIPS || rig->clips[id].frames || count < 1 || count > 600) return false;
    RigClip *clip = &rig->clips[id];
    clip->count = count;
    int matrices = count * rig->bones;
    clip->frames = malloc((size_t)matrices * sizeof *clip->frames);
    if (!clip->frames) return false;
    for (int i = 0; i < matrices; ++i) {
        uint8_t data[48];
        if (!fread(data, sizeof data, 1, f)) return false;
        for (int row = 0; row < 3; ++row)
            if (!floats(data + 16*row, clip->frames[i].m[row], 4)) return false;
    }
    return true;
}

static bool read_rig(FILE *f, RigData *rig)
{
    uint8_t h[16];
    if (!fread(h, sizeof h, 1, f) || memcmp(h, "RIG1", 4) || u16(h + 14)) return false;
    rig->bones = u16(h + 4);
    rig->vertices = u16(h + 6);
    rig->body_triangles = u16(h + 8);
    rig->triangles = u16(h + 10);
    int clips = u16(h + 12);
    if (rig->bones < 1 || rig->bones > 48 || rig->vertices < 1 || rig->vertices > 2048 ||
        rig->body_triangles < 1 || rig->body_triangles > rig->triangles ||
        rig->triangles > 4096 || clips < 1 || clips > RIG_CLIPS) return false;

    for (int i = 0; i < rig->bones; ++i) {
        char *name = rig->names[i];
        if (!fread(name, 24, 1, f) || !name[0] || name[23]) return false;
        for (int j = 0; j < 23; ++j) {
            if (!name[j] && name[j + 1]) return false;
            if (name[j] && (name[j] < 32 || name[j] > 126)) return false;
        }
        if (rig_joint(rig, name) != i) return false;
    }

    rig->points = malloc((size_t)rig->vertices * sizeof *rig->points);
    rig->indices = malloc((size_t)rig->triangles * 3 * sizeof *rig->indices);
    if (!rig->points || !rig->indices) return false;
    for (int i = 0; i < rig->vertices; ++i)
        if (!read_vertex(f, &rig->points[i], rig->bones)) return false;
    for (int i = 0; i < rig->triangles * 3; ++i) {
        uint8_t data[2];
        if (!fread(data, sizeof data, 1, f) || u16(data) >= rig->vertices) return false;
        rig->indices[i] = u16(data);
    }
    for (int i = 0; i < clips; ++i)
        if (!read_clip(f, rig)) return false;
    return rig->clips[0].count && fgetc(f) == EOF && !ferror(f);
}

bool rig_load(RigData *out, const char *path)
{
    if (!out) return false;
    *out = (RigData){0};
    FILE *f = path ? fopen(path, "rb") : NULL;
    if (!f) return false;
    bool ok = read_rig(f, out);
    if (fclose(f)) ok = false;
    if (!ok) rig_free(out);
    return ok;
}

void rig_free(RigData *rig)
{
    if (!rig) return;
    free(rig->points);
    free(rig->indices);
    for (int i = 0; i < RIG_CLIPS; ++i) free(rig->clips[i].frames);
    *rig = (RigData){0};
}

int rig_joint(const RigData *rig, const char *name)
{
    if (!rig || !name) return -1;
    for (int i = 0; i < rig->bones; ++i)
        if (!strcmp(rig->names[i], name)) return i;
    return -1;
}

void rig_sample(const RigData *rig, int clip, float frame, RigMatrix *out)
{
    if (!rig || !out) return;
    if (clip < 0 || clip >= RIG_CLIPS || !rig->clips[clip].count) clip = 0;
    const RigClip *c = &rig->clips[clip];
    if (!c->count) return;
    double pos = isfinite(frame) ? fmod(frame, c->count) : 0;
    double base = floor(pos), t = pos - base;
    int first = (int)base;
    if (first < 0) first += c->count;
    const RigMatrix *a = c->frames + first * rig->bones;
    const RigMatrix *b = c->frames + ((first + 1) % c->count) * rig->bones;
    for (int i = 0; i < rig->bones; ++i)
        for (int r = 0; r < 3; ++r)
            for (int j = 0; j < 4; ++j)
                out[i].m[r][j] = (float)((1 - t)*a[i].m[r][j] + t*b[i].m[r][j]);
}
