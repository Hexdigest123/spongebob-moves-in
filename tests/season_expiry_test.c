/* Production winter board: midnight with a held control, a pinned first
 * placement or Pause, both continuously focused and on return to the game. */
#include "core/prizes.h"
#include "dialogue.h"
#include "editor.h"
#include "ui/season.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static enum { BOARD, PREVIEW, PAUSED } route;
static bool city, fast, refocus;
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: width %d city %d fast %d route %d refocus %d frame %d: %s\n", \
            __FILE__,__LINE__,width,city,fast,route,refocus,frame,#expr); exit(EXIT_FAILURE); \
} } while (0)
#include "season_loop.h"

static bool closed, last_day;
static void observe(const Ui *ui, Font font, const char *s, Vector2 p, float size, Color ink)
{
    if (ui->draw && ui->game->panel == SEASON_PANEL) {
        closed |= !strcmp(s,"The holidays are over");
        last_day |= !strcmp(s,"Last day!");
    }
    ui_text(ui,font,s,p,size,ink);
}
#define ui_text observe
#include "ui/season.c"
#undef ui_text

static const Object site = {BOTTLE_SHOOTER,19,21};

static void start(Game *g)
{
    prepare_town(g,city);
    g->fast = g->day.saved_fast = fast;
    g->local_date = 20270106;
    FirstDay *d = &g->day;
    CHECK(season_date(d,g->local_date) == SEASON_STARTED && d->season.id == SEASON_WINTER);
    const SeasonDef *def = season_def(d);
    while (d->season.goal < def->goal_count && def->goals[d->season.goal].type != GOAL_PLACE)
        ++d->season.goal;
    season_told(d);
    CHECK(season_can_place(d));
    if (route != PREVIEW) {
        CHECK(season_place(d,&g->town,site) && story_layout_changed(g,site.kind));
        season_told(d);
        CHECK(season_launch(d,NULL));
        season_told(d);
        // One in the shooter, one due exactly at midnight on the live board.
        // Pause stops the live clock. A refocus still gets its last away tick.
        d->season.count = 58;
        d->season.loaded = 1;
        d->season.loading = route == PAUSED ? 1 : 3;
    }
    CHECK(day_valid(d));
    season_opened(g);
    if (route == PREVIEW) {
        story_place_season(g);
        g->preview = site;
        g->pinned = true;
    }
}

static int coins, xp;
static bool next_frame(Game *g, bool *writable)
{
    const Vector2 badge = {1226,148}, goal = {1060,162}, confirm = {714,636};
    Vector2 at = badge;
    FirstDay *d = &g->day;
    Season *s = &d->season;
    int pieces = route == PREVIEW ? 0 : route == PAUSED && !refocus ? 1 : 2;
    mouse_state = test_key = 0;
    ++frame;
    has_focus = !(refocus && frame == 5);
    elapsed_frames = frame + (refocus && frame >= 6 ? 180 : 0);
    if (!frame) {
        CHECK(IsWindowHidden());
        start(g);
        *writable = true;
        coins = d->kitchen.coins;
        xp = d->kitchen.xp;
        if (route == PAUSED) test_key = KEY_ESCAPE;
    }
    if (route == BOARD && frame < 2) mouse_state = frame+1;
    if (frame == 4) {
        if (route == BOARD) CHECK(g->panel == SEASON_PANEL && last_day && !closed);
        if (route == PREVIEW) CHECK(g->season_prop && g->pinned);
        if (route == PAUSED) CHECK(g->panel == PAUSE_PANEL && !g->clock.ticks);
    }
    if (route != PAUSED && frame >= 4 && frame <= 6) {
        at = route == BOARD ? goal : confirm;
        if (frame == 5) CHECK(g->pressed && g->pressed_action.type ==
                               (route == BOARD ? ACT_SEASON_FIND : ACT_CONFIRM));
        if (frame == 6 && refocus) test_key = KEY_KP_ENTER;
        else mouse_state = frame == 4 ? 1 : frame == 5 ? 3 : 2;
    }
    if (frame >= 7 && frame <= 11) {
        CHECK(d->season.closed && !s->over && s->loaded == pieces && day_valid(d));
        CHECK(s->placed == (route != PREVIEW) && !g->season_prop && !g->pinned);
        CHECK((season_index(d,&g->town) >= 0) == s->placed);
        if (city) CHECK(!!city_at(g->city,(Cell){site.x,site.y}) == s->placed);
        CHECK(s->count == (pieces ? 58 : 0) && d->kitchen.coins == coins && d->kitchen.xp == xp);
        if (pieces == 2) CHECK(s->loading == 600*SIM_HZ);
        if (route == PAUSED && frame == 7) {
            CHECK(g->panel == PAUSE_PANEL && !g->clock.ticks);
            test_key = KEY_ESCAPE;
        } else if (route == PAUSED && frame < 10) {
            CHECK(g->panel == NO_PANEL);
            mouse_state = frame-7;
        } else {
            CHECK(g->panel == SEASON_PANEL && !g->pressed && closed && !last_day);
            if (frame == 11) test_key = KEY_ESCAPE;
        }
    }
    if (frame == 16) {
        CHECK(s->over && !s->closed && !s->placed && season_index(d,&g->town) < 0);
        CHECK(s->count == (pieces ? 58+pieces : 0) && prizes_stored(d,-1) == (pieces == 2));
        CHECK(d->kitchen.coins == coins+6*pieces && d->kitchen.xp == xp+pieces);
        CHECK(day_valid(d) && (!city || (city_validate_layout(g->city,&g->town) &&
                                       !city_at(g->city,(Cell){site.x,site.y}))));
        city_free(g->city);
        g->city = NULL;
        *writable = false;
        return true;
    }
    closed = last_day = false;
    pointer = (Vector2){floorf(at.x*width/VIEW_W),floorf(at.y*width/VIEW_W)};
    return false;
}

int main(void)
{
    struct tm day = {.tm_year=127,.tm_mon=0,.tm_mday=7,.tm_isdst=-1};
    midnight = mktime(&day);
    CHECK(midnight > 0);
    for (int id = 1; id < SEASON_COUNT; ++id)
        CHECK(!!season_defs[id].name == (id == SEASON_WINTER || id == SEASON_GAMES));
    const char *names[] = {"held Find","pinned Confirm","Pause"};
    for (width = 640; width <= 1280; width *= 2) for (route = BOARD; route <= PAUSED; ++route) {
        for (int i = 0; i < 8; ++i) {
            city = i & 1;
            refocus = i & 2;
            fast = i & 4;
            frame = -1;
            elapsed_frames = 0;
            CHECK(run_game() == EXIT_SUCCESS && frame == 16);
            printf("%d %s %dx %s %s: closed panel, safe removal and single settlement\n",
                   width,city ? "City" : "Story",fast ? 20 : 1,names[route],refocus ? "refocus" : "live");
        }
    }
    return 0;
}
