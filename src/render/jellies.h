#ifndef TOWN_JELLIES_H
#define TOWN_JELLIES_H

#include "core/day.h"
#include <raylib.h>
#include <stdint.h>

typedef struct {
    Vector2 position, target, velocity; // Fractional grid cells, cells per second.
    float width, height, phase, pulse, speed;
    JellyColor palette;
    int left, age, lifetime; // Motion segment remaining and visitor timing in ticks.
    uint32_t random;
} Jelly;

typedef struct {
    uint32_t seed;
    Jelly swimmers[(TOWN_SIZE / DAY_EDGE) * (TOWN_SIZE / DAY_EDGE)];
} JellySchool;

float jelly_opacity(const Jelly *j);

// Bell center and width in design units; tilt in degrees, pulse in radians.
void draw_jelly(Vector2 center, float size, float angle, float phase, int palette, float opacity);
void draw_shaded_jelly(Vector2 center, float size, float angle, float phase, int palette, float opacity, float light);

#endif
