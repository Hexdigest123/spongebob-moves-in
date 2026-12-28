/* Decode the supplied recordings offline. Run the real mixer against silent
 * cursors; this test never opens a device, window or settings file. */
#include "platform/mixer.h"
#include "core/outfits.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { CLARINET_SOUND = CUE_COUNT+LINE_COUNT };
static bool sounding[CLARINET_SOUND+1];
static int plays[CLARINET_SOUND+1];
typedef struct { int starts, resumes; bool playing; float pos, gain; } Cursor;
static Cursor cursors[TRACK_COUNT];

#define IsSoundValid(s) ((s).frameCount != 0)
#define IsSoundPlaying(s) sounding[(s).frameCount]
#define SetSoundVolume(s,v) ((void)(s), (void)(v))
#define PlaySound(s) (++plays[(s).frameCount], sounding[(s).frameCount] = true)
#define ResumeSound(s) (sounding[(s).frameCount] = true)
#define PauseSound(s) (sounding[(s).frameCount] = false)
#define StopSound(s) PauseSound(s)
#define CURSOR(m) cursors[(m).frameCount-1]
#define IsMusicValid(m) ((m).frameCount != 0)
#define SetMusicVolume(m,v) (CURSOR(m).gain = (v))
#define PlayMusicStream(m) (++CURSOR(m).starts, CURSOR(m).playing = true)
#define ResumeMusicStream(m) (++CURSOR(m).resumes, CURSOR(m).playing = true)
#define PauseMusicStream(m) (CURSOR(m).playing = false)
#define StopMusicStream(m) PauseMusicStream(m)
#define SeekMusicStream(m,t) (CURSOR(m).pos = (t))
#define UpdateMusicStream(m) CHECK(CURSOR(m).playing)
#define GetMusicTimePlayed(m) CURSOR(m).pos
#define GetMusicTimeLength(m) ((void)(m), 490.f)
#include "platform/mixer.c"

static Game game;
static Mixer mixer;

static void decode(const char *file, int channels, float seconds)
{
    char path[512];
    CHECK(media_path(path,sizeof path,file));
    Wave wave = LoadWave(path);
    CHECK(IsWaveValid(wave) && wave.channels == (unsigned)channels && wave.sampleRate == 44100);
    CHECK(wave.frameCount > wave.sampleRate*seconds);
    UnloadWave(wave);
}

static void frames(int n)
{
    for (int i = 0; i < n; ++i) {
        mixer_update(&mixer,&game,true,.1f);
        game.cue = CUE_NONE;
    }
}

static void music(void)
{
    const Cursor *track = cursors;
    frames(8);
    CHECK(track[TOWN_THEME].playing && !track[WINTER_THEME].playing);
    game.day.lots[PINEAPPLE_LOT] = (Cell){11,21};
    game.day.lots[PATRICK_LOT] = (Cell){15,21};
    CHECK(season_date(&game.day,20261201) == SEASON_STARTED);
    frames(1);
    CHECK(track[TOWN_THEME].playing && track[WINTER_THEME].playing);
    frames(7);
    CHECK(!track[TOWN_THEME].playing && track[WINTER_THEME].playing);
    CHECK(track[WINTER_THEME].pos == 20.8f);
    float full = track[WINTER_THEME].gain;
    CHECK(full > 0);
    game.sound.level[MIX_MUSIC] = 50;
    frames(1);
    CHECK(track[WINTER_THEME].gain == full*.5f);
    game.panel = SOUND_PANEL;
    game.sound_return = PAUSE_PANEL;
    frames(8);
    CHECK(track[WINTER_THEME].gain > 0 && track[WINTER_THEME].gain < full*.5f);
    game.sound.level[MIX_MUSIC] = 0;
    frames(1);
    CHECK(!track[WINTER_THEME].playing);
    game.panel = NO_PANEL;
    game.sound.level[MIX_MUSIC] = 100;
    frames(8);
    game.sound.muted = true;
    frames(1);
    CHECK(!track[WINTER_THEME].playing);
    game.sound.muted = false;
    frames(8);
    mixer_update(&mixer,&game,false,0);
    CHECK(!track[WINTER_THEME].playing);
    frames(8);
    CHECK(track[WINTER_THEME].starts == 1 && track[WINTER_THEME].resumes == 3);
    game.panel = DESTINATION_PANEL;
    game.destination.map = TICKI;
    frames(8);
    CHECK(!track[WINTER_THEME].playing && track[TICKI_THEME].playing && !track[TOWN_THEME].playing);
    game.panel = TITLE_PANEL;
    frames(8);
    CHECK(!track[WINTER_THEME].playing && track[TITLE_THEME].playing && !track[TICKI_THEME].playing);
    game.panel = NO_PANEL;
    frames(8);
    CHECK(track[WINTER_THEME].playing && !track[TITLE_THEME].playing);
}

static void goals(void)
{
    FirstDay *d = &game.day;
    season_told(d);
    frames(3);
    CHECK(plays[CUE_HOLIDAY_START] == 1);
    sounding[CUE_HOLIDAY_START] = false;
    CHECK(season_task_start(d,season_goal(d)->tasks[0]-1));
    CHECK(season_run(d,120*SIM_HZ));
    CHECK(season_task_claim(d,SPONGEBOB,NULL));
    frames(1);
    CHECK(plays[CUE_HOLIDAY_DONE] == 1);
    season_told(d);
    frames(2);
    CHECK(plays[CUE_HOLIDAY_START] == 1);
    sounding[CUE_HOLIDAY_DONE] = false;
    frames(1);
    CHECK(plays[CUE_HOLIDAY_START] == 2);
    game.panel = TITLE_PANEL;
    frames(1);
    CHECK(!sounding[CUE_HOLIDAY_START]);

    // Load the treats goal, then collect one at a time and in a batch.
    game.panel = NO_PANEL;
    d->season.goal = 3;
    d->season.told = 0;
    frames(1);
    CHECK(plays[CUE_HOLIDAY_DONE] == 1);
    season_told(d);
    frames(1);
    CHECK(plays[CUE_HOLIDAY_MULTI_START] == 1);
    sounding[CUE_HOLIDAY_MULTI_START] = false;
    season_treat(d,TOAST);
    frames(2);
    CHECK(plays[CUE_COUNT+SB_HAPPY_HOLIDAYS] == 1);
    for (int i = 1; i < 10; ++i) season_treat(d,TOAST);
    frames(2);
    CHECK(plays[CUE_HOLIDAY_MULTI_DONE] == 1 && !plays[CUE_COUNT+SB_MERRY_CHRISTMAS]);
    sounding[CUE_COUNT+SB_HAPPY_HOLIDAYS] = false;
    frames(9);
    CHECK(plays[CUE_COUNT+SB_MERRY_CHRISTMAS] == 1);
    game.sound.level[MIX_EFFECTS] = 0;
    game.cue = CUE_BOTTLES;
    season_told(d);
    frames(1);
    game.sound.level[MIX_EFFECTS] = 100;
    frames(1);
    CHECK(!plays[CUE_BOTTLES] && plays[CUE_HOLIDAY_MULTI_START] == 1);
    game.cue = CUE_BOTTLES;
    frames(5);
    CHECK(plays[CUE_BOTTLES] == 1);
    CHECK(season_date(d,20270107) == SEASON_ENDED);
    frames(8);
    CHECK(cursors[TOWN_THEME].playing && !cursors[WINTER_THEME].playing);
    CHECK(cursors[TOWN_THEME].starts == 1 && cursors[TOWN_THEME].resumes == 1);
}

static void clarinet(void)
{
    FirstDay *d = &game.day;
    mixer.clarinet.sound.frameCount = CLARINET_SOUND;
    d->work[SQUIDWARD] = (IndoorJob){WORK_OUTSIDE,work_duration(SQUIDWARD)};
    frames(1);
    CHECK(mixer.clarinet.active && plays[CLARINET_SOUND] == 1);
    d->work[SQUIDWARD] = (IndoorJob){0};

    // Swagger continues in his usual clothes. Only a meal can interrupt it with a flourish.
    int row = 0;
    while (row < OUTFIT_JOB_COUNT && outfit_job_defs[row].did != 225) ++row;
    CHECK(row < OUTFIT_JOB_COUNT);
    d->outfit_jobs[row] = (IndoorJob){WORK_OUTSIDE,outfit_job_defs[row].ticks};
    frames(1);
    CHECK(!mixer.clarinet.active);
    game.clarinet_left = CLARINET_TICKS;
    frames(1);
    CHECK(mixer.clarinet.active && plays[CLARINET_SOUND] == 2);
    game.clarinet_left = 0;
    frames(1);
    CHECK(!mixer.clarinet.active);
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    decode(tracks[WINTER_THEME],2,490);
    for (int i = CUE_BOTTLES; i <= CUE_HOLIDAY_MULTI_DONE; ++i) decode(effects[i].file,2,.8f);
    decode(lines[SB_HAPPY_HOLIDAYS].file,1,1);
    decode(lines[SB_MERRY_CHRISTMAS].file,1,1);
    for (int i = 1; i < CUE_COUNT; ++i) mixer.effects[i].frameCount = i;
    for (int i = 0; i < LINE_COUNT; ++i) mixer.speech.lines[i].frameCount = CUE_COUNT+i;
    for (int i = 0; i < TRACK_COUNT; ++i) mixer.tracks[i].music.frameCount = i+1;
    mixer.ready = true;
    day_init(&game.day);
    game.mode = STORY;
    game.sound.level[MIX_MUSIC] = game.sound.level[MIX_EFFECTS] = 100;
    music();
    goals();
    clarinet();
    return 0;
}
