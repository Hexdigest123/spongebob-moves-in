#ifndef TOWN_MIXER_H
#define TOWN_MIXER_H

#include "game.h"

typedef enum { TITLE_THEME, TOWN_THEME, TICKI_THEME, MENU_BED, WATER_BED, TRACK_COUNT } TrackId;
typedef struct {
    Music music;
    float fade;
    bool started;
} LoopTrack;

typedef struct {
    Sound sound;
    bool active, paused;
} TimedVoice;

typedef enum { SB_GREETING, SB_LAUGH, SB_FINISHED, LINE_COUNT } VoiceLine;
typedef struct {
    Sound lines[LINE_COUNT];
    TimedVoice current;
    VoiceLine next_touch;
    float quiet_left;
    bool finish_pending;
} Speech;

typedef struct {
    LoopTrack tracks[TRACK_COUNT];
    bool on_island;
    Sound effects[CUE_COUNT];
    AudioCue street_beat;
    TimedVoice meals[RESIDENT_COUNT], drinks[RESIDENT_COUNT], clarinet;
    Sound drums[2];
    TimedVoice bump, inflate;
    int last_drum_tick;
    bool drum_flourish;
    Speech speech;
    Music dance;
    float dance_gain;
    AudioSettings saved;
    char settings_path[4096];
    bool ready;
} Mixer;

void mixer_open(Mixer *mixer, AudioSettings *settings, const char *layout);
void mixer_update(Mixer *mixer, const Game *game, bool focused, float dt);
void mixer_suspend(Mixer *mixer);
void mixer_close(Mixer *mixer, const AudioSettings *settings);

#endif
