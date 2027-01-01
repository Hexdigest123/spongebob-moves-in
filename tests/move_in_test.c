/* Run the desktop loop with a hidden window, scripted actions and clocks.
 * Neither the player nor the mixer is linked into this test. */
#include "core/save_file.h"
#include "platform/intro.h"
#include "platform/mixer.h"
#include "platform/storage.h"
#include "platform/wall_clock.h"
#include "platform/input.c"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#define BASE "move-in-test"
#define CHUM BASE ".town1"
#define ROCK BASE ".town2"

static int scale, frame, calls;
static bool display, closing, interrupt;
static double seconds;
static time_t wall = 1700000000;
static Action next;
static Movie movies[8];
static const Game *current;
static void (*observe)(const Game *);

static bool fixed_time(struct timespec *now)
{
    *now = (struct timespec){.tv_sec = wall};
    return true;
}

static bool close_requested(void)
{
    CHECK(++frame < 80);
    seconds += .2; // Five live ticks, regardless of production speed.
    return closing;
}

static void input(Game *g)
{
    if (next.type) editor_action(g,next);
    next = (Action){0};
}

#define GetTime() seconds
#define wall_time fixed_time
#define WindowShouldClose() close_requested()
#define SetTargetFPS(n) ((void)0)
#define SetConfigFlags(f) SetConfigFlags(FLAG_WINDOW_HIDDEN)
#define InitWindow(w,h,t) InitWindow((w)/scale,(h)/scale,t)
#define IsWindowReady() (display = IsWindowReady())
#define IsWindowFocused() true
#define IsWindowMinimized() false
#define editor_update(g,a,t) input(g)
#include "platform/loop.c"

bool layout_path(char *dest, size_t capacity)
{
    CHECK(capacity >= sizeof BASE);
    strcpy(dest,BASE);
    return true;
}

void mixer_open(Mixer *m, AudioSettings *a, const char *path)
{
    *m = (Mixer){0};
    a->muted = true;
    CHECK(!strcmp(path,BASE));
}
void mixer_suspend(Mixer *m) { (void)m; }
void mixer_close(Mixer *m, const AudioSettings *a) { (void)m; (void)a; }
void mixer_update(Mixer *m, const Game *g, bool focused, float dt)
{
    (void)m;
    (void)dt;
    CHECK(IsWindowHidden() && GetScreenWidth() == VIEW_W/scale && GetScreenHeight() == VIEW_H/scale);
    current = g;
    if (focused) observe(g);
}

unsigned available_movies(void) { return (1u<<MOVIE_COUNT)-1; }

bool play_intro(AudioSettings *a, Movie movie)
{
    CHECK(a->muted && calls < 8 && film_unlocked(&current->day,movie));
    FirstDay saved;
    CHECK(city_slot_summary(&saved,current->town_slot ? ROCK : CHUM));
    CHECK(saved.pending_movies == current->day.pending_movies);
    CHECK(current->panel == FILMS_PANEL || (saved.pending_movies && current->panel == NO_PANEL));
    movies[calls++] = movie;
    return !interrupt; // False is window close; Skip and missing media return true.
}

static void prepare(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.kitchen.coins = 40000;
    d.harvests = 63;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&t,(Object){BAKERY,20,9}) && day_expand(&d,1));
    CHECK(day_start_clearing(&d,(Cell){26,9},0,CLAM,NULL));
    d.saved_at = utc_ticks();
    CHECK(day_begin_build(&d,&t,(Object){ROCK_HOME,15,1},0));
    CHECK(day_begin_build(&d,&t,(Object){MOAI,10,1},0));
    d.construction[PATRICK_LOT] = d.construction[SQUIDWARD_LOT] = 5;
    CHECK(day_save_slot(&d,ROCK,true));

    CHECK(day_build_step(&d,5) && day_build(&d,&t,(Object){NET_STORE,10,5}));
    CHECK(day_expand(&d,2) && day_begin_build(&d,&t,(Object){TREEDOME,18,0},0));
    CHECK(day_begin_build(&d,&t,(Object){CHUM_BUCKET,13,5},0));
    d.construction[CHUM_LOT] = 5;
    d.construction[SANDY_LOT] = 10;
    d.kitchen.xp = 475;
    d.talk_moment = talk_bit(TALK_POLICE);
    d.talk_page = 1;
    d.talks = talk_bit(TALK_BAKERY) | d.talk_moment;
    City *city = city_import(&d,815);
    CHECK(city && city_attach(city,&d) && city_slot_save(city,CHUM));
    city_free(city);
}

static void police(const Game *g)
{
    CHECK(g->panel == TALK_PANEL && g->talk_scene == TALK_POLICE && !g->talk_index);
    CHECK(talk_resume(&g->day) == TALK_POLICE && g->day.talk_page == 1);
}

static void blocked(const Game *g)
{
    if (frame == 1) { next = (Action){ACT_PLAY,0}; return; }
    police(g);
    CHECK(!calls);
    if (frame < 4) return;
    FirstDay saved;
    CHECK(city_slot_summary(&saved,CHUM) && saved.kitchen.xp == 495 && saved.karen_line == 1);
    CHECK(saved.pending_movies == (resident_bit(SANDY) | resident_bit(PLANKTON)));
    closing = true;
}

static void welcome(const Game *g)
{
    if (frame == 1) { next = (Action){ACT_PLAY,0}; return; }
    CHECK(g->day.kitchen.xp == 495 && talk_resume(&g->day) == TALK_POLICE);
    if (frame == 2) { CHECK(g->panel == NO_PANEL); return; }
    if (calls == 1) {
        CHECK(movies[0] == MOVIE_SANDY && g->day.pending_movies == resident_bit(PLANKTON));
        closing = true; // Close between the two callbacks.
        return;
    }
    CHECK(calls == 3 && movies[1] == MOVIE_PLANKTON && movies[2] == MOVIE_PLANKTON);
    CHECK(!g->day.pending_movies && g->panel == TALK_PANEL && g->talk_scene == TALK_KAREN);
    if (!g->talk_index) next = (Action){ACT_TALK_NEXT,0};
    else closing = true;
}

static void resume(const Game *g)
{
    switch (frame) {
    case 1: next = (Action){ACT_PLAY,0}; return;
    case 2:
        CHECK(g->panel == TALK_PANEL && g->talk_scene == TALK_KAREN && g->talk_index == 1);
        next = (Action){ACT_TALK_SKIP,0};
        return;
    case 3: next = (Action){ACT_FILMS,0}; return;
    case 4: next = (Action){ACT_PLAY_FILM,MOVIE_PLANKTON}; return;
    case 5:
        CHECK(calls == 4 && movies[3] == MOVIE_PLANKTON && g->panel == FILMS_PANEL);
        next = (Action){ACT_CLOSE,0};
        return;
    }
    CHECK(!g->day.karen_line && !g->day.pending_movies && calls == 4);
    if (g->panel == NO_PANEL) return;
    police(g);
    CHECK(g->day.kitchen.xp == 495);
    closing = true;
}

static void journal(const Game *g)
{
    static SaveLock lock;
    switch (frame) {
    case 1: next = (Action){ACT_PLAY,1}; break;
    case 2:
        CHECK(save_lock(&lock,ROCK) == SAVE_LOCKED);
        next = (Action){ACT_GUIDE,0};
        break;
    case 3:
        CHECK(g->panel == TASK_PANEL && g->dirty && city_slot_busy(g->city));
        CHECK(g->day.pending_movies == (resident_bit(PATRICK) | resident_bit(SQUIDWARD)));
        save_unlock(&lock);
        next = (Action){ACT_CLOSE,0};
        break;
    case 4:
        CHECK(g->panel == NO_PANEL && g->dirty && !calls);
        CHECK(!g->day.talk_moment);
        seconds += 5;
        break;
    case 5:
        CHECK(calls == 1 && movies[0] == MOVIE_PATRICK);
        CHECK(g->day.pending_movies == resident_bit(SQUIDWARD));
        break;
    case 6:
        CHECK(calls == 2 && movies[1] == MOVIE_SQUIDWARD && !g->day.pending_movies);
        next = (Action){ACT_PAUSE,0};
        break;
    case 7:
        CHECK(g->panel == PAUSE_PANEL);
        next = (Action){ACT_TITLE,0};
        break;
    case 8:
        CHECK(g->panel == TITLE_PANEL && !g->day.pending_movies);
        CHECK(!g->saves[1].day.pending_movies);
        CHECK(g->saves[0].day.pending_movies == (resident_bit(SANDY) | resident_bit(PLANKTON)));
        next = (Action){ACT_PLAY,0};
        break;
    case 9:
        CHECK(g->panel == NO_PANEL && calls == 2 && g->day.karen_line == 1);
        CHECK(g->day.pending_movies == (resident_bit(SANDY) | resident_bit(PLANKTON)));
        CHECK(talk_resume(&g->day) == TALK_POLICE && g->day.talk_page == 1);
        closing = true;
        break;
    }
}

static void cleanup(void)
{
    remove(CHUM);
    remove(ROCK);
    remove(CHUM ".lck");
    remove(ROCK ".lck");
}

static void run(void (*script)(const Game *))
{
    frame = 0;
    closing = false;
    observe = script;
    int status = run_game();
    if (!display) exit(77);
    CHECK(!status && (closing || interrupt));
}

int main(void)
{
    CHECK(!FileExists(CHUM) && !FileExists(ROCK) && !FileExists(BASE ".town3"));
    CHECK(!FileExists(CHUM ".lck") && !FileExists(ROCK ".lck"));
    CHECK(atexit(cleanup) == 0);
    for (scale = 2; scale; --scale) {
        prepare();
        calls = 0;
        run(blocked);
        run(journal); // Play the other town's shorts first, then switch back.
        calls = 0;
        run(welcome);
        interrupt = true;
        run(welcome);
        interrupt = false;
        run(welcome);
        run(resume);
        cleanup();
    }
    return 0;
}
