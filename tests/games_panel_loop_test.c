/* June 19, three real ticks to midnight. Use the actual frame loop, controls,
 * calendar, construction and drawing. The device clock, saves and mixer are off. */
#include "core/games.h"
#include "core/prizes.h"
#include "dialogue.h"
#include "editor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool early, fast, refocus;
static const char *folder, *shot;
static void finish_frame(void)
{
    if (shot) {
        Image image = LoadImageFromScreen();
        const char *path = TextFormat("%s/%s-%s-%d.png",folder,early ? "early" : "midnight",shot,image.width);
        if (!ExportImage(image,path)) exit(EXIT_FAILURE);
        UnloadImage(image);
        shot = NULL;
    }
    EndDrawing();
}
#define EndDrawing finish_frame
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %d early %d fast %d refocus %d frame %d: %s\n", \
            __FILE__,__LINE__,width,early,fast,refocus,frame,#expr); exit(EXIT_FAILURE); \
} } while (0)
#include "season_loop.h"
#include "games_town.h"

static void start(Game *g)
{
    game_init(g);
    g->mode = STORY;
    g->local_date = 20270619;
    FirstDay *d = &g->day;
    before_tower(d);
    CHECK(day_town(d,&g->town) && day_build(d,&g->town,(Object){TOWER_HOME,12,33}));
    CHECK(season_date(d,g->local_date) == SEASON_STARTED);
    CHECK(season_scene_done(d,TALK_GAMES_STORE));
    for (int y = 0; y < TOWN_SIZE && !d->season.placed; ++y)
        for (int x = 0; x < TOWN_SIZE && !d->season.placed; ++x)
            season_place(d,&g->town,(Object){FULL_OF_HEALTH,x,y});
    CHECK(d->season.placed && season_scene_done(d,TALK_GAMES_CANS) && season_scene_done(d,TALK_GAMES_OPEN));
    CHECK(day_begin_build(d,&g->town,(Object){ROCK_HOME,15,1},0));
    int left = (3-early)*(fast ? 20 : 1);
    CHECK(!day_build_step(d,build_ticks(PATRICK_LOT)-left));
    CHECK(d->construction[PATRICK_LOT] == left && !day_present(d,PATRICK));
    g->fast = d->saved_fast = fast;
    day_checkpoint(d,(int64_t)midnight*SIM_HZ-3);
    CHECK(day_valid(d));
    story_camera(&g->camera);
    story_neighbors(g);
    season_opened(g);
}

static bool next_frame(Game *g, bool *writable)
{
    const Vector2 badge = {1226,148}, menu = {640,431}, serve = {1000,604};
    const Vector2 dave = {290,360}, krabs = {290,286}, flakes = {1000,400};
    Vector2 at = serve;
    FirstDay *d = &g->day;
    Games *j = &d->games;
    ++frame;
    // Hold the wall clock still for input. Either group the last three ticks
    // into the release frame, or deliver them in catch-up before that release.
    elapsed_frames = frame < 16 ? 0 : frame < 26 ? 6 : 6+3*86400*60;
    has_focus = !(refocus && frame == 15) && frame != 25;
    mouse_state = frame%2+1;
    if (!frame) {
        CHECK(IsWindowHidden());
        start(g);
        *writable = true;
    }
    bool capture = folder && fast && !refocus;
    if (frame < 2) at = badge;
    else if (frame < 4) at = menu;
    else if (frame < 6) {
        CHECK(g->season_menu && j->reading.round == 1 && !j->reading.rows[0].resident);
    } else if (frame < 8) at = dave;
    else if (frame < 10) {
        CHECK(g->games_panel.diner == DAVE+1 && !j->eaten && !games_roster_date(d));
    } else if (frame < 12) {
        CHECK(j->eaten == 1 && j->eaters[DAVE].today == 5 && games_roster_date(d) == 20270620);
        at = krabs;
    } else if (frame < 14) at = flakes;
    else if (frame <= 16) {
        CHECK(g->games_panel.diner == KRABS+1 && g->games_panel.can == CAN_FLAKES);
        if (frame == 15) CHECK(g->pressed && g->pressed_action.type == ACT_SEASON_OPTION);
        mouse_state = frame == 14 ? 1 : frame == 15 ? 3 : 2;
        if (capture && frame == 16) shot = "qualifiers";
    } else if (frame == 17) {
        CHECK(!g->pressed && g->season_menu && j->eaten == 1 && !j->eaters[KRABS].total);
        CHECK(j->round == 2 && !games_roster_date(d) && day_present(d,PATRICK));
        CHECK(j->eaters[PATRICK].place == (early ? 4 : 0) && games_racing(d,PATRICK) == early);
        CHECK(j->reading.round == 2 && j->reading.rows[0].resident == DAVE+1);
        CHECK(j->reading.rows[3].resident == (early ? PATRICK : SQUIDWARD)+1);
        CHECK(j->filling == CAN_TICKS-3 && j->eaters[DAVE].full == 240*SIM_HZ-3);
        CHECK(g->clock.ticks == (refocus ? 0u : 3u) && day_valid(d));
        mouse_state = 0;
    } else if (frame < 20) {
        CHECK(j->reading.round == 2);
    } else if (frame < 22) {
        CHECK(!j->reading.round && j->shown == 2);
        at = (Vector2){290,early ? 432 : 504};
    } else if (frame < 24) {
        CHECK(g->games_panel.diner == PATRICK+1 && g->games_panel.can == CAN_FLAKES && j->eaten == 1);
        if (capture && frame == 23) shot = "boxing";
    } else if (frame < 26) {
        CHECK(j->eaten == 2 && d->season.count == 15 && j->eaters[PATRICK].total == 10);
        CHECK(j->eaters[PATRICK].today == (early ? 10 : 0) && games_cans(d) == 14 && day_valid(d));
        mouse_state = 0;
    } else if (frame == 26) {
        mouse_state = 0;
        if (capture) shot = "winner";
    } else {
        CHECK(g->local_date == 20270623 && games_winner(d) == (early ? PATRICK : DAVE));
        CHECK(j->reading.round == GAMES_OVER && j->reading.rows[0].resident == games_winner(d)+1);
        CHECK(prizes_stored(d,GILDED_TORCH) == 1 && day_valid(d));
        *writable = false;
        return true;
    }
    pointer = (Vector2){floorf(at.x*width/VIEW_W),floorf(at.y*width/VIEW_W)};
    return false;
}

int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1],"--pictures")) folder = argv[2];
    struct tm june = {.tm_year=127,.tm_mon=5,.tm_mday=20,.tm_isdst=-1};
    midnight = mktime(&june);
    CHECK(midnight > 0);
    for (width = 640; width <= 1280; width *= 2) {
        for (int i = 0; i < 8; ++i) {
            early = i & 1;
            fast = i & 2;
            refocus = i & 4;
            if (folder && (!fast || refocus)) continue;
            frame = -1;
            elapsed_frames = 0;
            CHECK(run_game() == EXIT_SUCCESS && frame == 27);
            printf("%d %dx %s Rock %d: held Serve canceled, Patrick 10 total / %d Boxing, %s wins, one Torch\n",
                   width,fast ? 20 : 1,refocus ? "refocus" : "grouped",early ? -1 : 0,
                   early ? 10 : 0,early ? "Patrick" : "Dave");
        }
    }
    return EXIT_SUCCESS;
}
