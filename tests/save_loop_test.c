/* Script the desktop loop with a hidden window, no audio, and two clocks.
 * The wall clock advances once while the town is closed. The frame clock
 * lets a blocked autosave reach its retry deadline without a real wait. */
#include "core/save_file.h"
#include "editor.h"
#include "platform/intro.h"
#include "platform/mixer.h"
#include "platform/storage.h"
#include "platform/wall_clock.h"
#include "platform/input.c"

#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#define BASE "save-loop-test.v1"
#define SLOT BASE ".town1"
static int step;
static bool display;
static FirstDay original;
static void script(Game *game);

bool layout_path(char *dest, size_t capacity)
{
    CHECK(capacity >= sizeof BASE);
    strcpy(dest, BASE);
    return true;
}

static bool fixed_time(struct timespec *now)
{
    *now = (struct timespec){.tv_sec = 1700000000};
    return true;
}

#define wall_time fixed_time
#define SetConfigFlags(flags) SetConfigFlags(FLAG_WINDOW_HIDDEN)
#define IsWindowReady() (display = IsWindowReady())
#define IsWindowFocused() true
#define IsWindowMinimized() false
#define WindowShouldClose() false
#define GetTime() ((double)step)
#define editor_update(g,a,dt) script(g)
#define mixer_open(m,s,p) ((void)(m))
#define mixer_update(m,g,f,d) ((void)0)
#define mixer_suspend(m) ((void)(m))
#define mixer_close(m,s) ((void)0)
#define available_movies() 0
#define play_intro(s,m) ((void)(m), false)
#include "platform/loop.c"

static void script(Game *g)
{
    static SaveLock lock;
    FirstDay saved;
    CHECK(day_load(&saved,SLOT));
    switch (++step) {
    case 1:
        CHECK(g->panel == TITLE_PANEL && g->saves[0].state == SLOT_SAVED);
        editor_action(g,(Action){ACT_PLAY,0});
        break;
    case 2:
        CHECK(g->mode == STORY && !g->dirty);
        CHECK(saved.kitchen.jobs[0].ticks == original.kitchen.jobs[0].ticks - SIM_HZ);
        CHECK(saved.saved_at == original.saved_at + SIM_HZ);
        CHECK(save_lock(&lock,SLOT) == SAVE_LOCKED);
        CHECK(day_start(&g->day,1,TOMATO));
        g->dirty = true;
        break;
    case 3:
        CHECK(g->dirty && city_slot_busy(g->city) && !city_slot_conflict(g->city));
        CHECK(g->message_time > 0 && saved.kitchen.coins == original.kitchen.coins);
        editor_action(g,(Action){ACT_TITLE,0});
        break;
    case 4:
        CHECK(g->panel == SAVE_ERROR_PANEL && g->save_switch && g->dirty);
        editor_action(g,(Action){ACT_DISCARD_SWITCH,0});
        CHECK(!g->confirm_discard);
        editor_action(g,(Action){ACT_CLOSE,0});
        save_unlock(&lock);
        break;
    case 5: case 6: case 7: case 8:
        CHECK(g->dirty && saved.kitchen.coins == original.kitchen.coins);
        break;
    case 9:
        CHECK(!g->dirty && !city_slot_busy(g->city) && g->clock.ticks > 0);
        CHECK(saved.kitchen.coins == g->day.kitchen.coins && saved.kitchen.coins < original.kitchen.coins);
        CHECK(saved.kitchen.jobs[1].food == TOMATO);
        editor_action(g,(Action){ACT_TITLE,0});
        break;
    case 10:
        CHECK(g->panel == TITLE_PANEL && g->saves[0].day.kitchen.coins == saved.kitchen.coins);
        g->quit = true;
        break;
    default:
        CHECK(false);
    }
}

static void cleanup(void)
{
    remove(SLOT);
    remove(SLOT ".lck");
    remove(SLOT ".tmp");
}

int main(void)
{
    Town town;
    day_init(&original);
    CHECK(day_town(&original,&town) && day_build(&original,&town,(Object){PINEAPPLE,11,22}));
    CHECK(day_start(&original,0,TOMATO));
    original.saved_at = (INT64_C(1700000000)-1)*SIM_HZ;
    CHECK(day_save_slot(&original,SLOT,true));
    CHECK(!atexit(cleanup));
    int result = run_game();
    if (!display) return 77;
    CHECK(result == EXIT_SUCCESS && step == 10);
    return 0;
}
