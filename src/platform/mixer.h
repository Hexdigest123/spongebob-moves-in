#ifndef TOWN_MIXER_H
#define TOWN_MIXER_H

#include "game.h"

typedef enum { TITLE_THEME, TOWN_THEME, WINTER_THEME, TICKI_THEME, MENU_BED, WATER_BED, TRACK_COUNT } TrackId;
typedef struct {
    Music music;
    float fade;
    bool started;
} LoopTrack;

typedef struct {
    Sound sound;
    bool active, paused;
} TimedVoice;

typedef enum {
    SB_GREETING, SB_LAUGH, SB_FINISHED,
    SB_HAPPY_HOLIDAYS, SB_MERRY_CHRISTMAS,
    RAY_HEY, RAY_WATCH, RAY_TICKLES, RAY_MOVE_IN, RAY_EVIL, RAY_TRANSFORMED, RAY_QUITE_NICE,
    LINE_COUNT
} VoiceLine;
typedef struct {
    Sound lines[LINE_COUNT];
    TimedVoice current;
    VoiceLine playing, next_touch;
    unsigned ray_touch;
    float quiet_left;
    // Busy taps are dropped. Keep distinct earned responses in event order.
    VoiceLine pending[LINE_COUNT];
    int pending_count;
} Speech;

typedef struct {
    LoopTrack tracks[TRACK_COUNT];
    bool on_island;
    struct {
        const SeasonGoal *goal;
        int done;
        bool told;
        AudioCue pending;
    } holiday;
    Sound effects[CUE_COUNT];
    AudioCue street_beat;
    TimedVoice meals[RESIDENT_COUNT], drinks[RESIDENT_COUNT], clarinet;
    TimedVoice gifts[RESIDENT_COUNT][2];
    Sound drums[2];
    TimedVoice bump, inflate;
    int last_drum_tick;
    bool drum_flourish;
    Speech speech;
    Music dance;
    float dance_gain;
    AudioSettings saved; // Last local request, independent of other windows.
    unsigned unsaved; // One pending bit per channel and one for mute.
    float retry_in;
    char settings_path[4096];
    bool ready;
} Mixer;

// Shared recordings retain their existing volume trims. If a clip couldn't
// load, play the original action for this station instead.
static inline AudioCue mixer_action_sound(AudioCue cue, bool available)
{
    switch (cue) {
    case CUE_KRABS_LAUGH: case CUE_PEARL_HEY: return available ? cue : CUE_TAP;
    case CUE_KK_SELECT: return available ? CUE_KK_SELECT : CUE_OPEN;
    case CUE_BOTTLES: return available ? cue : CUE_COLLECT;
    case CUE_HOME_SELECT: return available ? CUE_MEOW : CUE_OPEN;
    case CUE_GRILL_PREP: return available ? CUE_PLANT : CUE_GRILL;
    case CUE_PREP: return available ? CUE_PLANT : CUE_BAKE;
    case CUE_INGREDIENT: return available ? CUE_HARVEST : CUE_COLLECT;
    default: return (unsigned)cue < CUE_COUNT ? cue : CUE_NONE;
    }
}

static inline float mixer_effect_level(const AudioSettings *s, AudioCue sound, bool speaking)
{
    float level = s->muted ? 0 : s->level[MIX_EFFECTS] * .01f;
    if (!speaking) return level;
    switch (sound) {
    case CUE_CAKE_BOOM: return .30f * level;
    case CUE_BOTTLES: case CUE_HOLIDAY_START: case CUE_HOLIDAY_DONE:
    case CUE_HOLIDAY_MULTI_START: case CUE_HOLIDAY_MULTI_DONE:
    case CUE_KK_SELECT: case CUE_OPEN: case CUE_PLANT: case CUE_GRILL: case CUE_BAKE:
    case CUE_HARVEST: case CUE_COLLECT: case CUE_READY: case CUE_MEOW: return .35f * level;
    default: return level;
    }
}

void mixer_open(Mixer *mixer, AudioSettings *settings, const char *layout);
void mixer_restore_path(Mixer *mixer, AudioSettings *settings, const char *layout);
void mixer_update(Mixer *mixer, const Game *game, bool focused, float dt);
void mixer_suspend(Mixer *mixer);
// Releases the audio device once. If false, call again to retry the settings.
bool mixer_close(Mixer *mixer, const AudioSettings *settings);

#endif
