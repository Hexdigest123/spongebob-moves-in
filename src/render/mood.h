#ifndef TOWN_MOOD_H
#define TOWN_MOOD_H

#include <stdint.h>

typedef enum { FACE_NORMAL, FACE_HAPPY, FACE_CURIOUS, FACE_ANNOYED, FACE_COUNT } Face;

typedef struct {
    Face face;
    int left, hungry_ticks; // Active animation ticks, independent of production speed.
    uint32_t random;
} Mood;

#endif
