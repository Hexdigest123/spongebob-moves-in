/* Script the clock, focus and primary pointer for the hidden Story loop tests.
 * The test supplies next_frame; no settings, player slot or sound device. */
#include "platform/intro.h"
#include "platform/mixer.h"
#include "platform/storage.h"
#include "platform/wall_clock.h"

static int width, frame, mouse_state, test_key, elapsed_frames;
static bool has_focus;
static time_t midnight;
static Vector2 pointer;
static bool next_frame(Game *g, bool *writable);

static inline void prepare_town(Game *g, bool city)
{
    game_init(g);
    g->mode = STORY;
    FirstDay *d = &g->day;
    day_init(d);
    d->lots[PINEAPPLE_LOT] = (Cell){11,21};
    d->lots[DAVE_LOT] = (Cell){16,13};
    d->lots[BAKERY_LOT] = (Cell){20,9};
    d->lots[PATRICK_LOT] = (Cell){15,21};
    d->wishes[DAVE].served = 1;
    d->harvests = 63;
    d->kitchen.coins = 5000;
    d->kitchen.xp = 900;
    d->sectors |= 1<<1;
    d->newcomer_line[0] = LINES_DONE;
    CHECK(day_clear(d,(Cell){10,2},0) && day_valid(d) && day_town(d,&g->town));
    if (city) {
        g->city = city_import(d,11);
        CHECK(g->city && city_attach(g->city,d));
    }
    story_camera(&g->camera);
    story_neighbors(g);
    day_checkpoint(d,(int64_t)midnight*SIM_HZ-3);
}

static bool clock_read(struct timespec *now)
{
    // At 60 fps the sixth frame lands on local midnight.
    int since_last_second = 60-6+elapsed_frames;
    now->tv_sec = midnight-1+since_last_second/60;
    // utc_ticks truncates. Represent a frame on a tick boundary by the
    // first nanosecond of that tick, never the last nanosecond of the prior one.
    now->tv_nsec = (long)(((int64_t)(since_last_second%60)*1000000000+59)/60);
    return true;
}

bool layout_path(char *dest, size_t capacity) { (void)dest; (void)capacity; return false; }
unsigned available_movies(void) { return 0; }
bool play_intro(AudioSettings *s, Movie movie) { (void)s; (void)movie; return false; }
void mixer_open(Mixer *m, AudioSettings *s, const char *path) { (void)m; (void)s; (void)path; }
void mixer_suspend(Mixer *m) { (void)m; }
void mixer_close(Mixer *m, const AudioSettings *s) { (void)m; (void)s; }
void mixer_update(Mixer *m, const Game *g, bool focus, float dt) { (void)m; (void)g; (void)focus; (void)dt; }

static void hidden_window(const char *title)
{
    InitWindow(width,width*9/16,title);
    if (!IsWindowReady()) exit(77);
}

#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mouse_state == 1)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (mouse_state == 1 || mouse_state == 3))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && mouse_state == 2)
#define IsKeyPressed(k) ((k) == test_key)
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) false
#define GetMouseWheelMove() 0
#include "platform/input.c"
#define city_slot_update(c,p) true
#define wall_time clock_read
#define GetTime() (elapsed_frames/60.)
#define GetMousePosition() pointer
#define IsWindowFocused() has_focus
#define IsWindowMinimized() false
#define IsWindowResized() false
#define WindowShouldClose() next_frame(&game,&writable)
#define SetTargetFPS(fps) ((void)0)
#define SetConfigFlags(flags) SetConfigFlags((flags) | FLAG_WINDOW_HIDDEN)
#define InitWindow(w,h,title) hidden_window(title)
#include "platform/loop.c"
