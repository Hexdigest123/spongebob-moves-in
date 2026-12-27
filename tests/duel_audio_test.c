/* HEX-324: the sound of the clarinet duel, mixed into a buffer. Never opens a device. */
#include "platform/mixer.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// The four voices that matter here, told apart by their frame count. Nothing else is loaded.
enum { PARADE = 1, HOST, RIVAL, CLEAN, VOICES };
static struct { const float *data; int frames, starts; double at; float pitch, gain; bool playing; } voice[VOICES];

static bool sounding(Sound s) { return voice[s.frameCount].playing; }
static void start(Sound s)
{
    CHECK(s.frameCount && s.frameCount < VOICES && voice[s.frameCount].data);
    voice[s.frameCount].at = 0;
    voice[s.frameCount].playing = true;
    ++voice[s.frameCount].starts;
}

#define IsSoundValid(s) ((s).frameCount != 0)
#define IsSoundPlaying(s) sounding(s)
#define SetSoundVolume(s,v) (voice[(s).frameCount].gain = (v))
#define SetSoundPitch(s,p) (voice[(s).frameCount].pitch = (p))
#define PlaySound(s) start(s)
#define ResumeSound(s) (voice[(s).frameCount].playing = true)
#define PauseSound(s) (voice[(s).frameCount].playing = false)
#define StopSound(s) (voice[(s).frameCount].playing = false)
#define IsMusicValid(m) ((void)(m), false)
#include "platform/mixer.c"

enum { RATE = HOLD_RATE, FPS = 60, STEP = RATE/FPS, TICK = RATE/SIM_HZ };
static Game game;
static Mixer mixer;
static float *mixed; // Everything since begin().
static int length;

static void begin(void)
{
    if (mixer.ready) mixer_update(&mixer,&(Game){.panel=TITLE_PANEL,.drag_food=-1},true,0);
    mixer = (Mixer){.last_drum_tick=-1,.ready=true};
    mixer.clarinet.sound.frameCount = PARADE;
    mixer.duel[DUEL_HOST].voice.sound.frameCount = HOST;
    mixer.duel[DUEL_RIVAL].voice.sound.frameCount = RIVAL;
    mixer.clean.voice.sound.frameCount = CLEAN;
    for (int i = 1; i < VOICES; ++i) {
        voice[i].playing = false;
        voice[i].starts = 0;
        voice[i].pitch = 1;
    }
    game = (Game){.mode=STORY,.drag_food=-1};
    game.sound.level[MIX_EFFECTS] = 100;
    day_init(&game.day);
    game.walkers[SQUIDWARD].position = (Vector2){17,20};
    game.walkers[SQUILLIAM].position = (Vector2){19,18};
    game.camera = (TownCamera){project(18,19),ZOOM_HOME};
    length = 0;
}

// One frame of the game, and what a loudspeaker would have had to play meanwhile.
static void frame(bool focused)
{
    mixer_update(&mixer,&game,focused,1.f/FPS);
    CHECK(length+STEP <= 120*RATE);
    memset(mixed+length,0,STEP*sizeof *mixed);
    for (int i = 1; i < VOICES; ++i)
        for (int k = 0; k < STEP && voice[i].playing; ++k) {
            int at = (int)voice[i].at;
            if (at+1 >= voice[i].frames) voice[i].playing = false;
            else {
                float u = (float)(voice[i].at-at);
                mixed[length+k] += voice[i].gain*(voice[i].data[at]*(1-u)+voice[i].data[at+1]*u);
                voice[i].at += voice[i].pitch;
            }
        }
    length += STEP;
}

static void at_tick(float t)
{
    game.duel = (Duel){.plan=&duel_show,.tick=(int)t,.rival=SQUILLIAM};
    game.clock.remainder = t-(int)t;
}

static void play(float from, float to)
{
    for (float t = from; t < to; t += (float)SIM_HZ/FPS) {
        at_tick(t);
        frame(true);
    }
}

static float level(int from, int to) // Ticks into the mix
{
    double sum = 0;
    for (int i = from*TICK; i < to*TICK; ++i) sum += mixed[i]*mixed[i];
    return (float)sqrt(sum/((to-from)*TICK));
}

static float peak(int from, int to)
{
    float top = 0;
    for (int i = from*TICK; i < to*TICK; ++i) top = fmaxf(top,fabsf(mixed[i]));
    return top;
}

static float parade_level, parade_peak;

static void parade(void)
{
    begin();
    game.walkers[SQUIDWARD].position = (Vector2){18,19}; // As far away as the middle of the duel.
    game.day.work[SQUIDWARD] = (IndoorJob){WORK_OUTSIDE,1000};
    for (int i = 0; i < 90*FPS/SIM_HZ; ++i) {
        game.parade_ticks = i*SIM_HZ/FPS;
        frame(true);
    }
    parade_level = level(0,90);
    parade_peak = peak(0,90);
    CHECK(voice[PARADE].starts == 1 && voice[PARADE].pitch == 1 && parade_level > .03f && !voice[HOST].starts);
}

static void whole_show(void)
{
    begin();
    play(0,duel_length(&duel_show)+30);
    CHECK(!voice[PARADE].starts && voice[HOST].starts == 8 && voice[RIVAL].starts == 7 && voice[CLEAN].starts == 1);
    static const struct { int from, to; const char *what; } parts[] = {
        {45,135,"Squidward 1"}, {141,231,"Squilliam 1"}, {279,354,"Squidward 2"}, {360,435,"Squilliam 2"},
        {483,543,"Squidward 3"}, {549,609,"Squilliam 3"}, {663,713,"Squidward 4"}, {719,769,"Squilliam 4"},
        {829,1029,"finale"}, {1092,1179,"clean note"}
    };
    printf("%-12s %8s %8s\n%-12s %8.4f %8.4f\n","","level","peak","parade",parade_level,parade_peak);
    for (size_t i = 0; i < sizeof parts/sizeof *parts; ++i) {
        float l = level(parts[i].from,parts[i].to), p = peak(parts[i].from,parts[i].to);
        printf("%-12s %8.4f %8.4f\n",parts[i].what,l,p);
        CHECK(l > .6f*parade_level && l < 1.05f*parade_level && p < 1.1f*parade_peak);
    }
    // The pauses in between are really silent: bows, stomping, the breath, the rest of the show.
    static const int quiet[][2] = {{0,45},{139,141},{231,279},{358,360},{435,483},{547,549},{609,663},{717,719},{769,829},
                                   {1031,1092},{1180,1335},{1335,1365}};
    for (size_t i = 0; i < sizeof quiet/sizeof *quiet; ++i) CHECK(!peak(quiet[i][0],quiet[i][1]));
    // Each phrase begins with its first note on screen and lasts as long as its beat.
    DuelAttack all[DUEL_BREATHS];
    int n = duel_attacks(&duel_show,all);
    for (int i = 0; i < n; ++i) {
        DuelSound s;
        CHECK(duel_sound(&duel_show,all[i].side,all[i].born+.01f,&s) && s.clean == (all[i].beat == DUEL_NOTE));
        float into = duel_attack(all[i].index%DUEL_ATTACKS,duel_show.phrase[all[i].round]);
        CHECK(fabsf(all[i].born-(all[i].beat == DUEL_NOTE ? 0 : into)-s.start) < .51f);
    }
}

static void long_note(const float *in)
{
    const int n = voice[CLEAN].frames;
    const float *out = voice[CLEAN].data;
    CHECK(n == 87*TICK); // 2.9 seconds
    float bound = 0, step = 0;
    for (int i = HOLD_ON; i < HOLD_FROM+HOLD_TURN; ++i) bound = fmaxf(bound,fabsf(in[i+1]-in[i]));
    for (int i = 1; i < n; ++i) step = fmaxf(step,fabsf(out[i]-out[i-1]));
    CHECK(step <= 1.02f*bound && fabsf(out[0]) < .001f && fabsf(out[n-1]) < .001f); // No click anywhere
    // Around each seam the change is no bigger than within the tone itself.
    int seams = 0;
    for (int i = HOLD_FROM+HOLD_TURN-HOLD_ON; i < n; i += HOLD_TURN, ++seams)
        for (int k = -20; k <= 20; ++k) if (i+k > 1 && i+k < n-1)
            CHECK(fabsf(out[i+k+1]-2*out[i+k]+out[i+k-1]) < .06f);
    CHECK(seams > 8);
    float low = INFINITY, high = 0;
    for (int i = RATE/8; i+480 < n-HOLD_RELEASE; i += 480) {
        double sum = 0;
        for (int k = 0; k < 480; ++k) sum += out[i+k]*out[i+k];
        low = fminf(low,(float)sqrt(sum/480));
        high = fmaxf(high,(float)sqrt(sum/480));
    }
    printf("clean note   %.4f to %.4f, largest step %.4f of %.4f, %d turns\n",low,high,step,bound,seams);
    CHECK(high/low < 1.25f);
}

static void settings(void)
{
    // Half the volume is half as loud, muted or turned down is nothing at all.
    begin();
    play(45,135);
    float full = level(0,90);
    begin();
    game.sound.level[MIX_EFFECTS] = 50;
    play(45,135);
    CHECK(fabsf(level(0,90)-full/2) < .001f);
    for (int off = 0; off < 2; ++off) {
        begin();
        game.sound.level[MIX_EFFECTS] = off ? 0 : 100;
        game.sound.muted = !off;
        play(0,1335);
        CHECK(!peak(0,1335) && voice[HOST].starts == 8);
        // Switched on in the middle of a phrase, it's where the show is.
        begin();
        game.sound.muted = true;
        play(45,90);
        game.sound.muted = false;
        play(90,135);
        CHECK(!peak(0,45) && level(45,90) > .5f*full && fabs(voice[HOST].at-90*TICK*.97) < 2*STEP);
    }
    // Panning away fades it like the parade.
    begin();
    game.camera.center.x += 590;
    play(45,135);
    CHECK(fabsf(level(0,90)-full/5) < .001f);
    // From another map it can't be heard.
    begin();
    game.panel = DESTINATION_PANEL;
    play(45,135);
    CHECK(!peak(0,90));
}

static void stops(void)
{
    // Leaving for the title or another town ends it at once, in any part of the show.
    static const int parts[][2] = {{45,60},{141,160},{663,700},{829,870},{979,1000},{1092,1120}};
    for (int way = 0; way < 3; ++way)
        for (int i = 0; i < 6; ++i) {
            begin();
            play(parts[i][0],parts[i][1]);
            CHECK(peak(length/TICK-10,length/TICK) > 0);
            int before = length/TICK;
            if (way == 0) game.panel = TITLE_PANEL;
            if (way == 1) game.duel = (Duel){0};
            if (way == 2) game.mode = SANDBOX;
            for (int f = 0; f < 30; ++f) frame(true);
            CHECK(!peak(before,length/TICK) && !voice[HOST].playing && !voice[RIVAL].playing && !voice[CLEAN].playing);
        }

    // A meal, a paused game or another window holds it, and it goes on in step with the notes.
    static const float phrases[][2] = {{45,HOST},{360,RIVAL},{1092,CLEAN}};
    for (int way = 0; way < 4; ++way)
        for (int i = 0; i < 3; ++i) {
            int who = (int)phrases[i][1], begins = (int)phrases[i][0];
            begin();
            play(begins,begins+30);
            double at = voice[who].at;
            CHECK(voice[who].playing);
            at_tick(begins+30);
            game.meals[way ? SQUILLIAM : SQUIDWARD].left = way < 2 ? 50 : 0;
            game.panel = way == 2 ? PAUSE_PANEL : NO_PANEL;
            for (int f = 0; f < 100; ++f) frame(way != 3);
            CHECK(!voice[who].playing && voice[who].at == at && !peak(31,80));
            game.meals[SQUIDWARD].left = game.meals[SQUILLIAM].left = 0;
            game.panel = NO_PANEL;
            play(begins+30,begins+45);
            CHECK(voice[who].playing && voice[who].starts == 1 && fabs(voice[who].at-1.5*at) < 2*STEP*voice[who].pitch);
        }

    // After a load in the middle it waits for the next phrase, and so it does after a jump in time.
    begin();
    play(80,300);
    CHECK(voice[HOST].starts == 1 && voice[RIVAL].starts == 1 && !peak(0,60) && peak(61,150) > 0);
    begin();
    play(45,60);
    play(90,135);
    CHECK(voice[HOST].starts == 1 && !peak(16,60));
    play(135,231);
    CHECK(voice[RIVAL].starts == 1 && level(66,156) > .8f*parade_level);
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    char path[4096];
    CHECK(media_path(path,sizeof path,"desktop/clarinet.wav"));
    Wave wave = LoadWave(path); // Only decodes.
    CHECK(IsWaveValid(wave) && wave.sampleRate == RATE && wave.channels == 1 && wave.frameCount == 90*TICK);
    float *in = LoadWaveSamples(wave);
    float *out = malloc((size_t)duel_clean_ticks(&duel_show)*TICK*sizeof *out);
    mixed = malloc(120*RATE*sizeof *mixed);
    CHECK(in && out && mixed);
    hold_note(in,out,duel_clean_ticks(&duel_show)*TICK);
    for (int i = PARADE; i <= RIVAL; ++i) {
        voice[i].data = in;
        voice[i].frames = (int)wave.frameCount;
    }
    voice[CLEAN].data = out;
    voice[CLEAN].frames = duel_clean_ticks(&duel_show)*TICK;
    parade();
    whole_show();
    long_note(in);
    settings();
    stops();
    free(mixed);
    free(out);
    UnloadWaveSamples(in);
    UnloadWave(wave);
    puts("duel audio: ok");
    return EXIT_SUCCESS;
}
