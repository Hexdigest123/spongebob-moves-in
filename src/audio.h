#ifndef TOWN_AUDIO_H
#define TOWN_AUDIO_H

#include <stdbool.h>

typedef enum { MIX_MUSIC, MIX_AMBIENCE, MIX_EFFECTS, MIX_MOVIE, MIX_COUNT } AudioChannel;
typedef struct {
    int level[MIX_COUNT]; // 0..100 per channel
    bool muted;
} AudioSettings;

typedef enum {
    CUE_NONE, CUE_OPEN, CUE_CLOSE, CUE_TAP, CUE_PLACE, CUE_PATH, CUE_STASH,
    CUE_PLANT, CUE_GRILL, CUE_BAKE, CUE_HARVEST, CUE_COLLECT, CUE_READY,
    CUE_FEED, CUE_COINS, CUE_NET, CUE_DRINK, CUE_MEOW, CUE_OUCH,
    CUE_MONEY, CUE_CHASE, CUE_INFLATE, CUE_POP, CUE_JIG, CUE_SNORE,
    CUE_HELLO, CUE_REPLY, CUE_FLOWERS, CUE_SPRITZ, CUE_KK_SELECT, CUE_CAKE_BOOM,
    CUE_KRABS_LAUGH, CUE_PEARL_HEY, CUE_JAIL_CLOSE,
    // Station events that reuse a recording but have a different fallback.
    CUE_HOME_SELECT, CUE_GRILL_PREP, CUE_PREP, CUE_INGREDIENT,
    CUE_SWOOP, CUE_DROP, CUE_COUNT
} AudioCue;

// A click and a simulation event can land in the same frame.
enum {
    SPEECH_NONE = 0, SPEECH_SELECT = 1, SPEECH_FINISH = 2,
    SPEECH_RAY_SELECT = 4, SPEECH_RAY_ENTER = 8, SPEECH_RAY_FINISH = 16,
    SPEECH_RAY_FED = 32, SPEECH_RAY_WELCOME = 64
};

#endif
