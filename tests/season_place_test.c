/* HEX-285: run the frame loop through midnight and the first placement.
 * The window is hidden, the mixer and saves are disconnected, and a scripted
 * clock and pointer supply input to the real editor, simulation and drawing. */
#include "dialogue.h"
#include "editor.h"
#include "platform/intro.h"
#include "platform/mixer.h"
#include "platform/storage.h"
#include "platform/wall_clock.h"
#include "ui/season.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int width, frame, mouse_state, test_key, calls, date_seen, choices;
static bool city, refocus, has_focus;
static int elapsed_frames;
static time_t midnight;
static Vector2 pointer;
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: width %d city %d refocus %d frame %d: %s\n", \
            __FILE__,__LINE__,width,city,refocus,frame,#expr); exit(EXIT_FAILURE); \
} } while (0)

// Make a second payment or a second conversation observable.
static const SeasonGoal rounds[] = {
    {.name="Place the Bubble Stand",.type=GOAL_PLACE},
    {.name="Wait for the Games",.type=GOAL_DATE,.date=619,.reward={7,0,0}},
    {.name="The Games",.type=GOAL_DATE,.date=623}
};
static void visit(FirstDay *d, int today, SeasonChange change)
{
    CHECK(d->season.id == SEASON_GAMES && change != SEASON_ENDED);
    date_seen = today;
    ++calls;
}
const SeasonDef season_defs[SEASON_COUNT] = {
    [SEASON_GAMES]={.name="Bikini Bottom Games",.opens=523,.closes=623,.resident=SPONGEBOB,
        .units={"Gilded Doorknob","Gilded Doorknobs"},.prop=BUBBLE_STAND,.goals=rounds,.goal_count=3,.rules=visit}
};
static const StoryLine *scene(const FirstDay *d, int index)
{
    if (d->season.goal == 0 || (city && d->season.goal == 2))
        return index < 2 ? story_line(TALK_INTRO,index) : NULL;
    return NULL;
}
static void standings(Ui *ui)
{
    ui_bar_button(ui,UI_GREEN,(Rectangle){440,320,400,80},"Test choice",(Action){ACT_SEASON_OPTION,42},true);
}
static void choose(Game *g, int value)
{
    CHECK(g->season_menu && value == 42 && ++choices == 1);
    CHECK(date_seen == 20270619 && g->local_date == date_seen && calls == 1);
    CHECK(g->day.season.goal == 2 && season_untold(&g->day) && g->day.kitchen.coins == 5007);
}
const SeasonLook season_looks[SEASON_COUNT] = {
    [SEASON_GAMES]={.label="Games",.button=UI_STADIUM,.unit=UI_TREASURE,.menu_label="Standings",
        .menu=standings,.option=choose,.scene=scene}
};

static bool days_drawn, goal_drawn, title_drawn, hint_drawn;
static void observe(const Ui *ui, Font font, const char *s, Vector2 p, float size, Color ink)
{
    if (ui->draw && ui->game->panel == SEASON_PANEL && !ui->game->season_menu) {
        days_drawn |= !strcmp(s,"5 days left");
        goal_drawn |= !strcmp(s,"Goal 3 of 3");
        title_drawn |= !strcmp(s,"The Games");
        hint_drawn |= !strcmp(s,city ? "Everyone has something to say about this." : "Return to town for the next goal.");
    }
    ui_text(ui,font,s,p,size,ink);
}
#define ui_text observe
#include "ui/season.c"
#undef ui_text

static void start(Game *g)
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
    g->local_date = 20270618;
    day_checkpoint(d,(int64_t)midnight*SIM_HZ-3);
    season_opened(g);
    g->message_time = 0;
    choices = 0;
}

static bool clock_read(struct timespec *now)
{
    // At 60 fps the sixth frame lands on local midnight.
    int since_last_second = 60-6+elapsed_frames;
    now->tv_sec = midnight-1+since_last_second/60;
    now->tv_nsec = (long)((int64_t)(since_last_second%60)*1000000000/60);
    return true;
}

static bool next_frame(Game *g, bool *writable)
{
    const Vector2 badge = {1226,148}, goal = {1060,162}, menu = {640,431}, choice = {640,360};
    Vector2 at = badge;
    FirstDay *d = &g->day;
    mouse_state = test_key = 0;
    has_focus = true;
    ++frame;
    if (!frame) {
        CHECK(IsWindowHidden());
        start(g);
        *writable = true;
    }
    elapsed_frames = frame;
    switch (frame) {
    case 3:
        CHECK(g->panel == TALK_PANEL && g->talk_scene == TALK_EVENT);
        test_key = KEY_ESCAPE;
        break;
    case 6:
        CHECK(g->panel == SEASON_PANEL && season_can_place(d));
        calls = 0;
        break;
    case 66: case 67: // Leave Choose spot open for a second after midnight.
        CHECK(date_seen == 20270619 && calls == 1 && season_can_place(d));
        at = goal;
        mouse_state = frame-65;
        break;
    case 68: case 69:
        CHECK(g->season_prop && g->tool == PLACE);
        at = cell_screen(g->camera,19,21.5f);
        mouse_state = frame-67;
        break;
    case 71: // Between ticks 35 and 36, with the pointer already over Games.
        CHECK(g->pinned && g->preview.x == 19 && g->preview.y == 21 && g->clock.ticks == 35);
        test_key = KEY_ENTER;
        break;
    case 72:
        CHECK(g->clock.ticks == 35 && d->season.placed && g->tool == BROWSE && !g->pressed);
        CHECK(day_valid(d) && (!city || city_validate_layout(g->city,&g->town)));
        has_focus = !refocus;
        break;
    }
    // Press on the next frame, or on the zero-dt frame three seconds later.
    int step = frame-72-refocus;
    if (step == 0) {
        mouse_state = 1;
    } else if (step >= 1 && step <= 9) {
        CHECK(g->pressed && g->pressed_action.type == ACT_SEASON);
        mouse_state = step == 9 ? 2 : 3;
    } else if (step == 10) {
        CHECK(g->panel == SEASON_PANEL && !g->pressed && !g->season_menu);
        CHECK(days_drawn && goal_drawn && title_drawn && hint_drawn);
        CHECK(calls == 1 && !choices && d->season.goal == 2 && season_untold(d));
        at = menu;
        test_key = KEY_KP_ENTER;
    } else if (step == 11 || step == 12) {
        CHECK(g->season_menu);
        at = choice;
        if (refocus) test_key = step == 11 ? KEY_ENTER : 0;
        else mouse_state = step-10;
    } else if (step == 13) {
        CHECK(choices == 1 && calls == 1);
        test_key = KEY_ESCAPE;
    } else if (step == 14) {
        CHECK(goal_drawn && hint_drawn && !g->season_menu && season_untold(d));
        at = goal;
        test_key = KEY_ENTER;
    } else if (step >= 16) {
        if (city && step <= 17) {
            CHECK(g->panel == TALK_PANEL && g->talk_scene == TALK_EVENT && g->talk_index == step-16);
            test_key = KEY_ENTER;
        } else if (city && step == 18) {
            CHECK(g->panel == SEASON_PANEL && d->season.told);
            test_key = KEY_ESCAPE;
        } else {
            CHECK(g->panel == NO_PANEL && d->season.told && choices == 1);
            CHECK(day_valid(d) && d->kitchen.coins == 5007);
            if (step == 21) {
                city_free(g->city);
                g->city = NULL;
                *writable = false;
                return true;
            }
        }
    }
    if (refocus && step >= 0) elapsed_frames += 3*60-2; // Two frames since confirmation.
    days_drawn = goal_drawn = title_drawn = hint_drawn = false;
    pointer = (Vector2){floorf(at.x*width/VIEW_W),floorf(at.y*width/VIEW_W)};
    return false;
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

int main(void)
{
    struct tm day = {.tm_year=127,.tm_mon=5,.tm_mday=19,.tm_isdst=-1};
    midnight = mktime(&day);
    CHECK(midnight > 0);
    for (width = 640; width <= 1280; width *= 2) for (int i = 0; i < 4; ++i) {
        city = i & 1;
        refocus = i & 2;
        frame = -1;
        elapsed_frames = 0;
        CHECK(run_game() == EXIT_SUCCESS && frame == 93+refocus);
        printf("%d %s %s: first draw and choice 42 on June 19 goal 3, +7 once, %s\n",
               width,city ? "City" : "Story",refocus ? "refocus" : "press",
               city ? "two lines and dismissal" : "Continue");
    }
    return 0;
}
