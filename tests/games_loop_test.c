/* HEX-309, HEX-305: run the actual Story loop from the slot selector to the City save.
 * Only the devices, clock, drawing and save location are substitutes. In
 * particular the test never splits the elapsed time or calls season_round. */
#include "dialogue.h"
#include "editor.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/games.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "platform/intro.h"
#include "platform/mixer.h"
#include "platform/storage.h"
#include "platform/wall_clock.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "render/hunt.h"
#include "render/outfit_art.h"
#include "render/party.h"
#include "render/sports.h"
#include "city_menu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { JAN7 = 20270107, MAY23 = 20270523, FIRST = 20270619, FINAL = 20270623, END = 20270624 };
static int date, frame, launches;
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: launch %d, date %d, frame %d: %s\n", \
            __FILE__,__LINE__,launches,date,frame,#expr); exit(EXIT_FAILURE); \
} } while (0)
#include "games_town.h"

typedef enum { UP, PRESS, HOLD, RELEASE } Button;
typedef struct {
    double tick; // Relative to local midnight. The first entry also launches the town.
    int key;
    Button mouse;
    bool away;
    double offset; // Offset of the monotonic clock from wall time, in ticks.
} Frame;
static Frame input;
static const Frame *script;
static int length;
static int64_t midnight;
static bool finish_button;
static Vector2 pointer;
static SimClock clock_at_exit;
static int panel_at_exit;

static bool closing(void)
{
    CHECK(frame <= length);
    if (frame == length) return true;
    // Click Story slot one, then process the requested frames.
    input = script[frame < 0 ? 0 : frame];
    if (frame < 0) {
        input.mouse = frame == -2 ? PRESS : RELEASE;
        input.key = 0;
        pointer = (Vector2){900,234};
    } else {
        pointer = finish_button ? (Vector2){830,524} : (Vector2){1180,624};
    }
    ++frame;
    return false;
}

static bool wall(struct timespec *now)
{
    int64_t half = 2*midnight + (int)(2*input.tick);
    int hz = 2*SIM_HZ;
    now->tv_sec = (time_t)(half/hz);
    now->tv_nsec = (long)(((half%hz)*1000000000+hz-1)/hz);
    return true;
}

#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && input.mouse == PRESS)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (input.mouse == PRESS || input.mouse == HOLD))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && input.mouse == RELEASE)
#define IsKeyPressed(k) ((k) == input.key)
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) false
#define GetMouseWheelMove() 0
#include "platform/input.c"

static void controls(Game *g, const Art *art, float dt)
{
    if (frame > 0) {
        CHECK(g->mode == STORY);
        if (input.tick >= 0) {
            CHECK(g->local_date == date);
            if (date == JAN7) CHECK(g->day.season.closed || g->day.season.over);
            else if (date == MAY23) CHECK(g->day.season.id == SEASON_GAMES);
            else if (date == END) CHECK(g->day.season.closed);
            else CHECK(g->day.games.round == date-FIRST+1);
        }
        if (finish_button && frame == 1) {
            for (int i = 0; i < g->town.count; ++i)
                if (g->town.objects[i].kind == ROCK_HOME) story_click(g,i);
            CHECK(g->panel == CONSTRUCTION_PANEL);
        }
    }
    editor_update(g,art,dt);
    if (frame > 0 && (input.mouse == PRESS || input.mouse == HOLD)) {
        CHECK(g->pressed);
        CHECK(g->pressed_action.type == (finish_button ? ACT_SKIP_BUILD : ACT_BUILD));
    }
    if (input.mouse == RELEASE) CHECK(!g->pressed);
}

static Action observe(const Game *g)
{
    if (frame >= 0) {
        CHECK(g->mode == STORY && !g->quit);
        clock_at_exit = g->clock;
        panel_at_exit = g->panel;
    }
    return (Action){0};
}

static bool art_ready(Art *a) { return a != NULL; }

#define BASE "games-loop-test"
#define SLOT BASE ".town1"
#define layout_path(dest,size) (snprintf(dest,size,"%s",BASE) == (int)sizeof(BASE)-1)
#define SetTraceLogLevel(...) ((void)0)
#define SetConfigFlags(...) ((void)0)
#define InitWindow(...) ((void)0)
#define IsWindowReady() true
#define SetWindowMinSize(...) ((void)0)
#define SetExitKey(...) ((void)0)
#define SetTargetFPS(...) ((void)0)
#define CloseWindow() ((void)0)
#define GetScreenWidth() 1280
#define GetScreenHeight() 720
#define GetRenderWidth() 1280
#define GetRenderHeight() 720
#define GetMousePosition() pointer
#define IsWindowState(...) false
#define IsWindowFocused() (!input.away)
#define IsWindowMinimized() false
#define IsWindowResized() false
#define GetRandomValue(...) 77
#define art_load(a) ((void)(a),true)
#define art_unload(a) ((void)(a))
#define art_sync_civilians(a,...) art_ready(a)
#define outfit_art_sync(a,...) ((void)(a))
#define unload_outline() ((void)0)
#define available_movies() 0
#define play_intro(a,m) ((void)(a),(void)(m),true)
#define mixer_open(m,...) ((void)(m))
#define mixer_close(m,...) ((void)(m))
#define mixer_suspend(m) ((void)(m))
#define mixer_update(...) ((void)0)
#define pose_actors(g,a) ((void)(a))
#define pose_sports(...) ((void)0)
#define BeginDrawing() ((void)0)
#define EndDrawing() ((void)0)
#define ClearBackground(...) ((void)0)
#define BeginScissorMode(x,y,...) ((void)(x),(void)(y))
#define EndScissorMode() ((void)0)
#define BeginMode2D(...) ((void)0)
#define EndMode2D() ((void)0)
#define draw_landscape(...) ((void)0)
#define draw_boardwalk(...) ((void)0)
#define draw_scenery(...) ((void)0)
#define draw_town(...) ((void)0)
#define menus(g,...) observe(g)
#define editor_update controls
#define WindowShouldClose() closing()
#define wall_time(s) wall(s)
#define GetTime() (42.0+(input.tick+input.offset)/SIM_HZ)
#include "platform/loop.c"

static FirstDay base, initial, result;
static Town town;

static void prepare(int cutoff, bool fast, int lead, int due)
{
    date = cutoff;
    midnight = season_midnight(date);
    CHECK(midnight != INT64_MAX);
    FirstDay *d = &initial;
    *d = base;
    CHECK(day_town(d,&town));
    int start = date == END ? FINAL-1 : date-1;
    CHECK(season_date(d,start) == SEASON_STARTED);
    CHECK(season_scene_done(d,TALK_GAMES_STORE));
    for (int y = 0; y < TOWN_SIZE && !d->season.placed; ++y)
        for (int x = 0; x < TOWN_SIZE && !d->season.placed; ++x)
            season_place(d,&town,(Object){FULL_OF_HEALTH,x,y});
    CHECK(d->season.placed);
    CHECK(season_scene_done(d,TALK_GAMES_CANS));
    if (start == FIRST) CHECK(season_scene_done(d,TALK_GAMES_OPEN));
    CHECK(games_eat(d,DAVE,CAN_MILK,start,NULL));
    if (date == END) CHECK(season_date(d,FINAL) == SEASON_SAME);
    CHECK(day_begin_build(d,&town,(Object){ROCK_HOME,15,1},0));
    int left = (lead+due)*(fast ? 20 : 1);
    CHECK(!day_build_step(d,build_ticks(PATRICK_LOT)-left));
    CHECK(d->construction[PATRICK_LOT] == left);
    CHECK(day_start(d,0,ONION) && day_work_start(d,DAVE));
    d->saved_fast = fast;
    day_checkpoint(d,midnight-lead);
    CHECK(day_valid(d));
}

static void play(const Frame *frames, int count, int live, int panel, int checkpoint)
{
    ++launches;
    script = frames;
    length = count;
    frame = -2;
    CHECK(run_game() == EXIT_SUCCESS && frame == length);
    if (clock_at_exit.ticks != (unsigned)live || panel_at_exit != panel)
        fprintf(stderr,"live %llu (expected %d), panel %d (expected %d)\n",
                clock_at_exit.ticks,live,panel_at_exit,panel);
    CHECK(clock_at_exit.ticks == (unsigned)live && panel_at_exit == panel);
    CHECK(city_slot_summary(&result,SLOT) && day_valid(&result));
    CHECK(result.saved_at == midnight+checkpoint);
}
#define PLAY(frames,ticks,panel,checkpoint) \
    play(frames,(int)(sizeof(frames)/sizeof *(frames)),ticks,panel,checkpoint)

static void remove_slot(void)
{
    CHECK(remove(SLOT) == 0);
    remove(SLOT ".lck");
}

static void run(const Frame *frames, int count, int live, int panel)
{
    CHECK(day_save_slot(&initial,SLOT,true));
    play(frames,count,live,panel,(int)floor(frames[count-1].tick));
    remove_slot();
}
#define RUN(frames,ticks,panel) run(frames,(int)(sizeof(frames)/sizeof *(frames)),ticks,panel)

static void timers(int production, int real)
{
    CHECK(result.kitchen.jobs[0].ticks == initial.kitchen.jobs[0].ticks-production);
    CHECK(result.work[DAVE].phase == WORK_OUTSIDE);
    CHECK(result.work[DAVE].ticks == initial.work[DAVE].ticks-production);
    CHECK(result.games.eaters[DAVE].full == initial.games.eaters[DAVE].full-real);
    CHECK(result.games.filling == initial.games.filling-real && games_cans(&result) == 15);
}

static void outcome(bool early)
{
    FirstDay *d = &result;
    CHECK(day_present(d,PATRICK) && d->games.round == 2);
    CHECK(d->games.eaters[PATRICK].place == (early ? 4 : 0));
    const GamesReport *news = games_read(d);
    CHECK(news && news->round == 2 && news->rows[0].resident == DAVE+1);
    CHECK(news->rows[3].resident == (early ? PATRICK : SQUIDWARD)+1);
    GamesReport first = *news;
    CHECK(games_eat(d,PATRICK,CAN_FLAKES,date,NULL));
    CHECK(d->games.eaters[PATRICK].today == (early ? 10 : 0));
    CHECK(d->games.eaters[PATRICK].total == 10 && d->season.count == 15);
    CHECK(day_save_slot(d,SLOT,true) && day_load(d,SLOT));
    remove_slot();
    day_elapsed(d,season_midnight(FINAL));
    CHECK(season_date(d,FINAL) == SEASON_SAME);
    CHECK(!memcmp(&d->games.reading,&first,sizeof first));
    CHECK(games_winner(d) == (early ? PATRICK : DAVE));
    CHECK(prizes_stored(d,GILDED_TORCH) == 1 && day_valid(d));
}

static void qualification(int rate)
{
    const Frame reopen[] = {{.tick=1}};
    const Frame single[] = {{-3,.key=KEY_B},{.tick=-2},{.tick=-1},{.tick=0},{.tick=1}};
    const Frame grouped[] = {{-3,.key=KEY_B},{.tick=0},{.tick=1}};
    const Frame held[] = {{-3,.mouse=PRESS},{0,.mouse=HOLD},{1,.mouse=RELEASE}};
    const Frame focus[] = {{-3,.key=KEY_B},{.tick=-2,.away=true},{.tick=1}};
    const Frame fraction[] = {{-3,.key=KEY_B},{.tick=-2.5},{.tick=.5},{.tick=1}};
    for (int due = -2; due <= 1; ++due) {
        prepare(FIRST+1,rate == 20,3,due);
        RUN(reopen,0,NO_PANEL);
        timers(4*rate,4);
        Games away = result.games;
        outcome(due < 0);
        for (int route = 0; route < 5; ++route) {
            switch (route) {
            case 0: RUN(single,4,BUILD_PANEL); break;
            case 1: RUN(grouped,4,BUILD_PANEL); break;
            case 2: RUN(held,4,BUILD_PANEL); break;
            case 3: RUN(focus,0,BUILD_PANEL); break;
            case 4: RUN(fraction,4,BUILD_PANEL); break;
            }
            CHECK(clock_at_exit.remainder < 1e-6);
            timers(4*rate,4);
            CHECK(!memcmp(&away,&result.games,sizeof away));
            outcome(due < 0);
        }
        printf("%dx, due %+d: six paths agree; fourth %s, winner %s\n",rate,due,
               resident_names[due < 0 ? PATRICK : SQUIDWARD],resident_names[games_winner(&result)]);
    }
}

static void interactions(int rate)
{
    // The last whole tick lands at +0.5. Save its UTC tick, not the poll at +1.
    const Frame offset[] = {{-2.5,.key=KEY_B},{.tick=-1},{.tick=0},{.tick=1}};
    prepare(FIRST+1,rate == 20,3,-1);
    CHECK(day_save_slot(&initial,SLOT,true));
    PLAY(offset,3,BUILD_PANEL,0);
    remove_slot();
    timers(3*rate,3);
    CHECK(fabs(clock_at_exit.remainder-.5) < 1e-6);
    outcome(true);

    // The price is paid on release. A press on June 19 cannot backdate it.
    finish_button = true;
    const Frame finish[] = {{-3,.mouse=PRESS},{0,.mouse=RELEASE},{.tick=1}};
    prepare(FIRST+1,rate == 20,3,5);
    // The movie after release makes the fourth tick a focus catch-up.
    RUN(finish,3,NO_PANEL);
    CHECK(result.jelly == initial.jelly-1);
    timers(4*rate,4);
    outcome(false);
    finish_button = false;

    // Speed changes apply only to the remaining ticks of this frame.
    const Frame change[] = {{.tick=-3},{0,.key=KEY_SPACE},{.tick=1}};
    prepare(FIRST+1,rate == 20,3,-1);
    RUN(change,3,NO_PANEL);
    CHECK(result.saved_fast != initial.saved_fast);
    timers(2*rate+2*(rate == 1 ? 20 : 1),4);
    outcome(true);

    const Frame pause[] = {{-3,.key=KEY_ESCAPE},{.tick=0},{1,.key=KEY_ESCAPE}};
    RUN(pause,0,NO_PANEL);
    timers(0,0);
    CHECK(result.construction[PATRICK_LOT] == 2*rate && result.games.eaters[SQUIDWARD].place == 4);

    // A long focused stall credits the dropped interval offline and keeps
    // five live ticks. Their pre-midnight portion still affects qualification.
    const Frame stall[] = {{-40,.key=KEY_B},{.tick=1}};
    prepare(FIRST+1,rate == 20,40,-1);
    RUN(stall,5,BUILD_PANEL);
    timers(41*rate,41);
    outcome(true);
}

static void calendar(int rate)
{
    const Frame grouped[] = {{-3,.key=KEY_B},{.tick=1}};
    for (int cutoff = FIRST; cutoff <= END; ++cutoff) {
        for (int due = -1; due <= 1; ++due) {
            prepare(cutoff,rate == 20,3,due);
            static FirstDay away;
            away = initial;
            day_elapsed(&away,midnight+1);
            if (cutoff < END) season_date(&away,cutoff);
            RUN(grouped,4,BUILD_PANEL);
            timers(4*rate,cutoff == END ? 3 : 4);
            CHECK(!memcmp(&away.games,&result.games,sizeof away.games));
            CHECK(result.season.closed == (cutoff == END) && result.season.placed);
            CHECK(prize_count(&result,GILDED_TORCH) == (cutoff >= FINAL));
            if (cutoff > FIRST && cutoff < END)
                CHECK((result.games.eaters[PATRICK].place != 0) == (due < 0));
        }
    }
}

static void interrupted_report(int rate)
{
    const Frame grouped[] = {{-3,.key=KEY_B},{.tick=1}};
    prepare(FIRST+1,rate == 20,3,-1);
    // Two spaces on the shelf, one refill exactly at the finish.
    season_run(&initial,CAN_TICKS-3);
    CHECK(games_eat(&initial,KRABS,CAN_BREAD,FIRST,NULL));
    RUN(grouped,4,BUILD_PANEL);
    CHECK(games_cans(&result) == 15 && result.games.filling == CAN_TICKS-1);
    CHECK(result.games.eaters[KRABS].full == 240*SIM_HZ-4);
    CHECK(games_read(&result) && result.games.reading.round == 2);
    GamesReport first = result.games.reading;
    CHECK(games_eat(&result,PATRICK,CAN_FLAKES,date,NULL));
    for (++date; date <= END; ++date) {
        midnight = season_midnight(date);
        initial = result;
        day_elapsed(&initial,midnight-3);
        RUN(grouped,4,BUILD_PANEL);
        CHECK(!memcmp(&result.games.reading,&first,sizeof first));
        CHECK(result.games.round == (date >= FINAL ? GAMES_OVER : date-FIRST+1));
        CHECK(prize_count(&result,GILDED_TORCH) == (date >= FINAL));
    }
    CHECK(games_winner(&result) == PATRICK && result.season.closed);
    CHECK(games_seen(&result,2) && games_read(&result) && result.games.reading.round == GAMES_OVER);
}

// A 60 Hz poll crosses a UTC tick without completing a simulation tick.
// Leave the real City file in place between the two launches.
static void interrupt(int route)
{
    const Frame grouped[] = {{-2.5,.key=KEY_B},{.tick=-2},{.tick=.5},{.tick=1.5}};
    const Frame focus[] = {{-2.5,.key=KEY_B},{.tick=-2},{-1.5,.away=true},{.tick=.5},{.tick=1.5}};
    const Frame quit[] = {{-2.5,.key=KEY_B},{.tick=-2}};
    const Frame reopen[] = {{.tick=.5},{.tick=1.5}};
    CHECK(day_save_slot(&initial,SLOT,true));
    if (route == 0) PLAY(grouped,4,BUILD_PANEL,1);
    if (route == 1) PLAY(focus,1,BUILD_PANEL,1);
    if (route == 2) {
        PLAY(quit,0,BUILD_PANEL,-3);
        CHECK(result.work[DAVE].ticks == initial.work[DAVE].ticks);
        CHECK(result.construction[PATRICK_LOT] == initial.construction[PATRICK_LOT]);
        CHECK(result.season.loading == initial.season.loading);
        // Patrick's queued move-in movie makes the last frame a refocus.
        PLAY(reopen,date == JAN7 ? 1 : 0,NO_PANEL,1);
    }
}

static void fractional(int rate)
{
    for (int due = -1; due <= 0; ++due) {
        prepare(FIRST+1,rate == 20,3,due);
        for (int route = 0; route < 3; ++route) {
            interrupt(route);
            remove_slot();
            timers(4*rate,4);
            CHECK(result.patrick_rent == initial.patrick_rent-(1-due)*rate);
            outcome(due < 0);
        }
    }
}

static void winter(int rate)
{
    FirstDay *d = &initial;
    *d = base;
    CHECK(day_town(d,&town) && day_build(d,&town,(Object){ROCK_HOME,15,1}));
    CHECK(season_date(d,JAN7-1) == SEASON_STARTED);
    CHECK(outfit_earn(d,OUTFIT_TREE) && outfit_earn(d,OUTFIT_SANTA));
    d->season.goal = 7; // Place the Bottle Shooter.
    season_told(d);
    for (int y = 0; y < TOWN_SIZE && !d->season.placed; ++y)
        for (int x = 0; x < TOWN_SIZE && !d->season.placed; ++x)
            season_place(d,&town,(Object){BOTTLE_SHOOTER,x,y});
    d->season.goal = 14; // No suit job to make up for a lost bottle.
    d->season.count = 118;
    season_told(d);
    CHECK(season_claim(d,0) && !season_task(d,SQUIDWARD));
    season_run(d,600*SIM_HZ-3);
    CHECK(d->season.loaded == 1 && d->season.loading == 3 && day_work_start(d,DAVE));
    d->saved_fast = rate == 20;
    for (int route = 0; route < 4; ++route) {
        date = JAN7;
        midnight = season_midnight(date);
        d->season.loading = route == 3 ? 29 : 3;
        d->saved_at = midnight-d->season.loading;
        CHECK(day_valid(d));
        if (route == 3) {
            const Frame stall[] = {{-29,.key=KEY_B},{.tick=1}};
            CHECK(day_save_slot(d,SLOT,true));
            PLAY(stall,5,BUILD_PANEL,1);
        } else interrupt(route);
        CHECK(result.work[DAVE].ticks == d->work[DAVE].ticks-(route == 3 ? 30 : 4)*rate);
        if (route != 2) {
            CHECK(result.season.closed && result.season.loaded == 2);
            const Frame collect[] = {{.tick=1.5}};
            PLAY(collect,0,NO_PANEL,1);
        }
        CHECK(result.season.over && result.season.count == 120);
        CHECK(result.kitchen.coins == d->kitchen.coins+12 && prizes_stored(&result,-1) == 2);
        date = MAY23;
        midnight = season_midnight(date);
        const Frame may[] = {{.tick=1},{.tick=2}};
        PLAY(may,1,NO_PANEL,2);
        CHECK(!result.season.count && result.kitchen.coins == d->kitchen.coins+12);
        CHECK(prizes_stored(&result,WINTER_PLANT_2) == 1 && prizes_stored(&result,WINTER_PLANT_5) == 1);
        remove_slot();
    }
}

static void hitches(int rate)
{
    for (int due = -1; due <= 0; ++due) {
        for (int gap = 6; gap <= 31; ++gap) {
            prepare(FIRST+1,rate == 20,gap,due);
            const Frame stall[] = {{-gap,.key=KEY_B},{.tick=0}};
            RUN(stall,5,BUILD_PANEL);
            timers(gap*rate,gap);
            CHECK(result.wishes[SQUIDWARD].wait == initial.wishes[SQUIDWARD].wait-5*rate);
            CHECK(result.patrick_rent == initial.patrick_rent+due*rate);
            outcome(due < 0);
        }
        // A whole tick after opening, in the same live group or after an
        // earlier catch-up that itself crosses midnight.
        for (int after = 1; after <= 7; after += 6) {
            prepare(FIRST+1,rate == 20,3,due);
            const Frame group[] = {{-3,.key=KEY_B},{.tick=after}};
            RUN(group,after == 1 ? 4 : 5,BUILD_PANEL);
            timers((3+after)*rate,3+after);
            CHECK(result.patrick_rent == initial.patrick_rent-(after-due)*rate);
            outcome(due < 0);
        }
        // Carry the last half tick across a capped frame. A subsequent
        // refocus must not credit the dropped steps a second time.
        const Frame part[] = {{-7.5,.key=KEY_B},{.tick=-7},{.tick=0},{.tick=.5},
                              {1,.away=true},{.tick=1.5}};
        prepare(FIRST+1,rate == 20,8,due);
        RUN(part,6,BUILD_PANEL);
        timers(9*rate,9);
        outcome(due < 0);

        const Frame repeated[] = {{-40.5,.key=KEY_B},{.tick=-10},{.tick=0},{.tick=.5},
                                  {1,.away=true},{.tick=1.5}};
        prepare(FIRST+1,rate == 20,41,due);
        RUN(repeated,11,BUILD_PANEL);
        timers(42*rate,42);
        CHECK(result.patrick_rent == initial.patrick_rent-(1-due)*rate);
        outcome(due < 0);
    }
}

static void clocks(int rate)
{
    // Small wall corrections leave the monotonic live clock in charge.
    prepare(FIRST+1,rate == 20,40,-1);
    const Frame correction[] = {{-40,.key=KEY_B},{-29,.offset=-10}};
    RUN(correction,1,BUILD_PANEL);
    timers(rate,1);
    // A wall sample one tick behind cannot turn an ordinary frame into
    // a seasonal rollback or suppress part of a capped frame.
    const Frame late[] = {{-40,.key=KEY_B},{-34,.offset=1}};
    RUN(late,5,BUILD_PANEL);
    timers(7*rate,7);
    const Frame rewind[] = {{-40,.key=KEY_B},{-41,.offset=2}};
    RUN(rewind,1,BUILD_PANEL);
    timers(rate,1);
    CHECK(result.season.credited_until == midnight-40);
    day_elapsed(&result,midnight-40);
    timers(2*rate,1);
    CHECK(!result.season.credited_until);

    // Suspend can stop the monotonic clock while a wall second passes.
    const Frame suspend[] = {{-40,.key=KEY_B},{0,.offset=-39}};
    RUN(suspend,1,BUILD_PANEL);
    timers(40*rate,40);
    outcome(true);

    // The skipped prefix and the live steps before midnight use the old
    // speed. Only the remaining steps see a speed change on this frame.
    prepare(FIRST+1,rate == 20,10,-1);
    const Frame change[] = {{.tick=-10},{0,.key=KEY_SPACE}};
    RUN(change,5,NO_PANEL);
    timers(9*rate+(rate == 1 ? 20 : 1),10);
    outcome(true);

    // Even an arrival during the omitted prefix belongs to live play:
    // the movie waits for Build, and the speed change still takes effect.
    prepare(FIRST+1,rate == 20,10,-7);
    const Frame build[] = {{.tick=-10},{0,.key=KEY_B}};
    RUN(build,5,BUILD_PANEL);
    timers(10*rate,10);
    outcome(true);
    RUN(change,5,NO_PANEL);
    timers(9*rate+(rate == 1 ? 20 : 1),10);
    outcome(true);

    prepare(FIRST+1,rate == 20,10,-1);
    const Frame paused[] = {{-9.5,.key=KEY_ESCAPE},{.tick=-9},{0,.key=KEY_ESCAPE},{.tick=1}};
    RUN(paused,1,NO_PANEL);
    timers(rate,1);
}

int main(void)
{
    before_tower(&base);
    CHECK(day_town(&base,&town) && day_build(&base,&town,(Object){TOWER_HOME,12,33}));
    base.kitchen.xp = passport_xp(PASSPORT_LAST);
    base.newcomer_line[0] = base.newcomer_line[1] = LINES_DONE;
    for (int rate = 1; rate <= 20; rate *= 20) {
        qualification(rate);
        interactions(rate);
        calendar(rate);
        interrupted_report(rate);
        fractional(rate);
        winter(rate);
        hitches(rate);
        clocks(rate);
    }
    printf("%d Story launches; Games, winter, clocks, input and reports passed.\n",launches);
    return 0;
}
