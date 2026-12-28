/* Script the desktop loop with a hidden window, no audio, and two clocks.
 * The wall clock controls offline time. The frame clock lets a blocked
 * autosave reach its retry deadline without a real wait. */
#include "core/save_file.h"
#include "editor.h"
#include "platform/intro.h"
#include "platform/mixer.h"
#include "platform/storage.h"
#include "platform/wall_clock.h"

static int pressed_key;
#define IsKeyPressed(k) ((k) == pressed_key)
#include "platform/input.c"
#undef IsKeyPressed

// Exercise the real settings writer, including shutdown, with no audio device.
#define InitAudioDevice() ((void)0)
#define IsAudioDeviceReady() false
#include "platform/mixer.c"

#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#define AUDIO BASE ".audio"
static int step, scale = 1;
static time_t wall_seconds = 1700000000;
static double frame_seconds = 1, advance;
static bool display, missing, close_window;
static Art art;
static void (*script)(Game *game, const Mixer *mixer);

bool layout_path(char *dest, size_t capacity)
{
    CHECK(capacity >= sizeof BASE);
    if (missing) {
        *dest = 0;
        return false;
    }
    strcpy(dest, BASE);
    return true;
}

static bool fixed_time(struct timespec *now)
{
    *now = (struct timespec){.tv_sec = wall_seconds};
    return true;
}

#define wall_time fixed_time
#define SetConfigFlags(flags) SetConfigFlags(FLAG_WINDOW_HIDDEN)
#define InitWindow(w,h,title) InitWindow((w)/scale,(h)/scale,title)
#define IsWindowReady() (display = IsWindowReady())
#ifndef IsWindowFocused
#define IsWindowFocused() true
#endif
#define IsWindowMinimized() false
#define WindowShouldClose() close_window
#define GetTime() (step * frame_seconds + advance)
#define editor_update(g,a,dt) script(g,&mixer)
#define available_movies() 0
#define play_intro(s,m) ((void)(m), false)
#include "platform/loop.c"
#undef editor_update

static void key(Game *g, int code)
{
    pressed_key = code;
    editor_update(g,&art,(float)frame_seconds);
    pressed_key = 0;
}

static void press(Game *g, int x, int y, ActionType type)
{
    g->pointer = (Vector2){x,y};
    Action hit = menus(g,&art,false);
    CHECK(hit.type == type);
    editor_action(g,hit);
}
