/* Exercise real mixer decisions with a silent playback cursor per recording. */
#include "platform/mixer.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { START = CUE_COUNT, COUNT = START+LINE_COUNT };
static int starts[COUNT], resumes[COUNT];
static bool sounding[COUNT];
static float applied_gain[COUNT];

static void record_play(Sound sound)
{
    unsigned tag = sound.frameCount;
    CHECK(tag && tag < COUNT);
    if (tag >= START)
        for (int i = START; i < COUNT; ++i) CHECK(!sounding[i]);
    sounding[tag] = true;
    ++starts[tag];
}

#define IsSoundValid(s) ((s).frameCount != 0)
#define IsSoundPlaying(s) sounding[(s).frameCount]
#define SetSoundVolume(s,v) (applied_gain[(s).frameCount] = (v))
#define PlaySound(s) record_play(s)
#define ResumeSound(s) (++resumes[(s).frameCount], sounding[(s).frameCount] = true)
#define PauseSound(s) (sounding[(s).frameCount] = false)
#define StopSound(s) (sounding[(s).frameCount] = false)
#define IsMusicValid(m) ((void)(m), false)
#include "platform/mixer.c"

static Game game;
static Mixer mixer;

static void frame(int event, float seconds)
{
    game.speech = event;
    mixer_update(&mixer,&game,true,seconds);
    game.speech = SPEECH_NONE;
    game.cue = CUE_NONE;
}

static void finish(VoiceLine line)
{
    CHECK(sounding[START+line]);
    sounding[START+line] = false;
    frame(SPEECH_NONE,.01f);
    CHECK(!mixer.speech.current.active);
    frame(SPEECH_NONE,.41f);
}

static void check_wav(const char *file)
{
    char path[512];
    CHECK(media_path(path,sizeof path,file));
    Wave wave = LoadWave(path);
    CHECK(IsWaveValid(wave) && wave.frameCount && wave.sampleRate);
    UnloadWave(wave);
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    day_init(&game.day);
    game.mode = STORY;
    game.panel = NO_PANEL;
    game.drag_food = -1;
    game.sound.level[MIX_EFFECTS] = 60;
    mixer.ready = true;
    for (int i = 0; i < LINE_COUNT; ++i) {
        check_wav(lines[i].file);
        mixer.speech.lines[i].frameCount = START+i;
    }
    check_wav(effects[CUE_JAIL_CLOSE].file);
    for (int i = 1; i < CUE_COUNT; ++i) mixer.effects[i].frameCount = i;

    frame(SPEECH_RAY_WELCOME,0);
    CHECK(starts[START+RAY_MOVE_IN] == 1);
    finish(RAY_MOVE_IN);
    frame(SPEECH_RAY_SELECT,0);
    for (int i = 0; i < 10; ++i) frame(SPEECH_RAY_SELECT,.05f);
    CHECK(starts[START+RAY_HEY] == 1 && !starts[START+RAY_WATCH]);
    CHECK(fabsf(applied_gain[START+RAY_HEY]-.6f) < .001f);
    finish(RAY_HEY);
    frame(SPEECH_SELECT,0);
    CHECK(starts[START+SB_GREETING] == 1);
    finish(SB_GREETING);
    frame(SPEECH_RAY_SELECT,0);
    CHECK(starts[START+RAY_WATCH] == 1);
    // Pause and focus loss resume the same take, without a second onset.
    game.panel = SAVE_ERROR_PANEL;
    frame(SPEECH_NONE,.1f);
    CHECK(!sounding[START+RAY_WATCH]);
    game.panel = NO_PANEL;
    mixer_update(&mixer,&game,false,0);
    CHECK(!sounding[START+RAY_WATCH]);
    frame(SPEECH_NONE,0);
    CHECK(resumes[START+RAY_WATCH] == 1 && starts[START+RAY_WATCH] == 1);
    frame(SPEECH_RAY_FED,.1f);
    CHECK(!starts[START+RAY_QUITE_NICE]);
    finish(RAY_WATCH);
    CHECK(starts[START+RAY_QUITE_NICE] == 1);
    finish(RAY_QUITE_NICE);
    frame(SPEECH_RAY_SELECT,0);
    finish(RAY_TICKLES);
    frame(SPEECH_SELECT,0);
    finish(SB_LAUGH);

    // Arrival has a separate sound from UI actions, then one line. The
    // current work phase alone must never cause a new sound after a reload.
    game.day.work[MAN_RAY].phase = WORK_INSIDE;
    game.cue = CUE_TAP;
    frame(SPEECH_RAY_ENTER,.1f);
    CHECK(starts[CUE_TAP] == 1 && starts[CUE_JAIL_CLOSE] == 1 && !starts[START+RAY_EVIL]);
    frame(SPEECH_NONE,.8f);
    CHECK(!starts[START+RAY_EVIL]);
    frame(SPEECH_NONE,.11f);
    for (int i = 0; i < 60; ++i) frame(SPEECH_NONE,1.f/SIM_HZ);
    CHECK(starts[CUE_JAIL_CLOSE] == 1 && starts[START+RAY_EVIL] == 1);
    frame(SPEECH_FINISH,.1f);
    frame(SPEECH_RAY_FINISH,.1f);
    CHECK(!starts[START+SB_FINISHED] && !starts[START+RAY_TRANSFORMED]);
    finish(RAY_EVIL);
    finish(SB_FINISHED);
    finish(RAY_TRANSFORMED);
    CHECK(!mixer.speech.current.active && mixer.speech.pending_count == 0);

    // A recorded street reaction postpones a meal response. Muting or
    // switching towns clears the queue, even if the old sound is paused.
    game.encounters.cue = CUE_CHASE;
    frame(SPEECH_RAY_FED,.1f);
    CHECK(sounding[CUE_CHASE] && starts[START+RAY_QUITE_NICE] == 1);
    game.encounters.cue = CUE_NONE;
    game.sound.muted = true;
    frame(SPEECH_RAY_ENTER,2);
    game.sound.muted = false;
    frame(SPEECH_NONE,2);
    CHECK(starts[CUE_JAIL_CLOSE] == 1 && !mixer.speech.current.active);
    frame(SPEECH_RAY_SELECT,.5f);
    CHECK(starts[START+RAY_HEY] == 2);
    frame(SPEECH_RAY_FINISH,.1f);
    game.panel = TITLE_PANEL;
    frame(SPEECH_NONE,0);
    game.panel = NO_PANEL;
    frame(SPEECH_NONE,2);
    CHECK(!mixer.speech.current.active && !mixer.speech.pending_count);
    game.sound.level[MIX_EFFECTS] = 0;
    frame(SPEECH_RAY_ENTER,1);
    game.sound.level[MIX_EFFECTS] = 100;
    frame(SPEECH_NONE,2);
    CHECK(starts[CUE_JAIL_CLOSE] == 1 && starts[START+RAY_EVIL] == 1);
    CHECK(starts[START+RAY_TRANSFORMED] == 1 && starts[START+RAY_QUITE_NICE] == 1);
    frame(SPEECH_RAY_FINISH | SPEECH_RAY_FED,.1f);
    finish(RAY_TRANSFORMED);
    finish(RAY_QUITE_NICE);
    CHECK(starts[START+RAY_TRANSFORMED] == 2 && starts[START+RAY_QUITE_NICE] == 2);
    frame(SPEECH_RAY_ENTER | SPEECH_FINISH,.1f);
    CHECK(starts[CUE_JAIL_CLOSE] == 2);
    frame(SPEECH_NONE,1);
    finish(SB_FINISHED);
    finish(RAY_EVIL);
    return 0;
}
