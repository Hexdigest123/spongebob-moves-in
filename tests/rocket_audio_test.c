/* Run the mixer without opening an audio device or reading player settings. */
#include "platform/mixer.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// Tag effects by cue. Treat every voice as loaded so even a new dedicated
// sound (untagged) will fail the test if the mixer tries to start it.
static int plays[CUE_COUNT];
static void record_play(Sound sound)
{
    CHECK(sound.frameCount > 0 && sound.frameCount < CUE_COUNT);
    ++plays[sound.frameCount];
}

#define IsSoundValid(s) ((void)(s), true)
#define IsSoundPlaying(s) ((void)(s), false)
#define SetSoundVolume(s,v) ((void)(s), (void)(v))
#define PlaySound(s) record_play(s)
#define ResumeSound(s) record_play(s)
#define PauseSound(s) ((void)(s))
#define StopSound(s) ((void)(s))
#define IsMusicValid(m) ((void)(m), false)
#include "platform/mixer.c"

static Game game;
static Mixer mixer;

static void frame(void)
{
    ++game.clock.ticks;
    work_step(&game.day,1);
    mixer_update(&mixer,&game,true,1.f/SIM_HZ);
    for (int i = 1; i < CUE_COUNT; ++i) {
        bool expected = i == (int)game.cue || (i == CUE_CAKE_BOOM && game.cake.impact);
        CHECK(plays[i] == expected);
        plays[i] = 0;
    }
    game.cue = CUE_NONE;
    game.cake.impact = false;
}

int main(void)
{
    mixer.ready = true;
    for (int i = 1; i < CUE_COUNT; ++i) mixer.effects[i].frameCount = i;
    game.mode = STORY;
    game.moving = game.hovered = game.drag_food = -1;
    game.sound.level[MIX_EFFECTS] = 100;
    day_init(&game.day);
    game.day.lots[PINEAPPLE_LOT] = (Cell){11,21};
    game.day.lots[PATRICK_LOT] = (Cell){15,21};
    game.day.lots[ROCKET_LOT] = (Cell){17,17};
    game.camera = (TownCamera){project(17.5f,17.5f),ZOOM_HOME};
    CHECK(day_outing_start(&game.day,MARS_TRIP));
    game.cue = CUE_TAP;
    frame();
    CHECK(day_outing_enter(&game.day,PATRICK));
    frame();
    CHECK(day_outing_enter(&game.day,SPONGEBOB));
    CHECK(game.day.outing.inside == OUTING_PAIR);
    frame();

    camera_pan(&game.camera,(Vector2){-800,0});
    CHECK(!in_view(cell_screen(game.camera,17.5f,17.5f)));
    for (int i = 0; i < 2*SIM_HZ; ++i) frame();
    camera_pan(&game.camera,(Vector2){700,0});
    game.hovered = day_lot_index(&game.day,ROCKET_LOT);
    game.pointer = cell_screen(game.camera,17.5f,17.5f);
    CHECK(game.hovered >= 0 && in_view(game.pointer));
    frame();
    // Repeat the wheel's zoom step on the rocket, including at the limit.
    for (int i = 0; i < ZOOM_MAX-ZOOM_HOME+2; ++i) {
        camera_zoom(&game.camera,1,game.pointer);
        frame();
    }
    CHECK(game.camera.zoom == ZOOM_MAX);
    camera_zoom(&game.camera,-1,game.pointer);
    frame();

    // A landing and a UI action can still both play during the trip.
    game.cake.impact = true;
    game.cue = CUE_OPEN;
    frame();
    frame();
    return 0;
}
