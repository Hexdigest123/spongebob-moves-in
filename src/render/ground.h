#ifndef TOWN_GROUND_H
#define TOWN_GROUND_H

#include "render/view.h"

// Sand, streets and the boardwalk share one projection, so neighboring cells
// have bit-identical corners at every zoom.
typedef struct {
    Vector2 origin, ex, ey; // Screen position of grid point (gx,gy) = origin + ex*gx + ey*gy.
    Cell offset; // World cell at the local projection origin.
} Basis;

/* Path tiles carry a slightly lighter sand (246,226,205) than sand.png
 * (238,222,197); this multiply tint makes the two meet without a visible box. */
static const Color PATH_TINT = {247, 250, 245, 255};

Basis ground_basis(TownCamera camera, Cell center);
// Broad bands of light in world cells, mixed into every ground vertex.
Color sand_light(float x, float y, Color tint);

static inline Vector2 grid_point(const Basis *b, float gx, float gy)
{
    return (Vector2){b->origin.x + b->ex.x * gx + b->ey.x * gy,
                     b->origin.y + b->ex.y * gx + b->ey.y * gy};
}

#endif
