#ifndef SIGNAGE_H
#define SIGNAGE_H

#include "raylib.h"

// Destination artwork has no town catalog kind.
enum { SIGNAGE_STADIUM = -1 };

// Owned, mirrored RGBA8 frame, or an empty image for ordinary GPU flipping.
Image facing_image(int kind, Image source);

#endif
