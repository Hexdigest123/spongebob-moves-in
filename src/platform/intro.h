#ifndef TOWN_INTRO_H
#define TOWN_INTRO_H

#include "audio.h"

typedef enum {
    MOVIE_INTRO, MOVIE_PATRICK, MOVIE_SQUIDWARD, MOVIE_SANDY, MOVIE_PLANKTON,
    MOVIE_KRABS, MOVIE_SPONGEBOB, MOVIE_COUNT
} Movie;

// Bit (1u << movie) indicates an installed file in a video-enabled build.
unsigned available_movies(void);

// Decode and convert a video frame and audio samples without playback.
bool check_movies(void);

// False only when the window was closed. Missing movies are skipped.
bool play_intro(AudioSettings *settings, Movie movie);

#endif
