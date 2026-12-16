#include "editor.h"
#include "platform/intro.h"
#include "ui/widgets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static Action hit(int x, int y)
{
    game.pointer = (Vector2){x,y};
    return menus(&game,&art,false);
}

static void check_collection(unsigned unlocked)
{
    static const struct { Movie movie; int x, y; } buttons[] = {
        {MOVIE_INTRO,199,344}, {MOVIE_SPONGEBOB,493,344},
        {MOVIE_KRABS,787,344}, {MOVIE_PATRICK,1081,344},
        {MOVIE_SQUIDWARD,346,632}, {MOVIE_SANDY,640,632}, {MOVIE_PLANKTON,934,632}
    };
    _Static_assert(sizeof buttons / sizeof buttons[0] == MOVIE_COUNT, "Expected seven films");
    FirstDay before;
    memcpy(&before, &game.day, sizeof before);
    for (int i = 0; i < MOVIE_COUNT; ++i) {
        int movie = buttons[i].movie;
        unsigned bit = 1u << movie;
        CHECK(film_unlocked(&game.day,movie) == !!(unlocked & bit));
        Action action = hit(buttons[i].x,buttons[i].y);
        if (unlocked & game.films_available & bit) {
            CHECK(action.type == ACT_PLAY_FILM && action.value == movie);
            editor_action(&game,action);
            CHECK(game.replay == movie+1);
            editor_action(&game,(Action){ACT_PLAY_FILM,MOVIE_INTRO});
            CHECK(game.replay == movie+1);
            game.replay = 0; // platform consumes the request
        } else {
            CHECK(action.type == ACT_BLOCK);
            editor_action(&game,(Action){ACT_PLAY_FILM,movie}); // stale request
            CHECK(!game.replay);
        }
        CHECK(game.panel == FILMS_PANEL && !game.dirty);
        CHECK(!memcmp(&game.day,&before,sizeof before));
    }
}

int main(void)
{
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    CHECK(day_town(&game.day,&game.town));
    story_camera(&game.camera);
    CHECK(!film_unlocked(&game.day,-1) && !film_unlocked(&game.day,MOVIE_COUNT));
    editor_action(&game,(Action){ACT_FILMS,0});
    CHECK(game.panel == FILMS_PANEL);
    CHECK(hit(5,5).type == ACT_BLOCK && hit(199,195).type == ACT_BLOCK);
    unsigned unlocked = 1u << MOVIE_INTRO;
    check_collection(unlocked); // no playback support
    game.films_available = (1u << MOVIE_COUNT)-1;
    editor_action(&game,(Action){ACT_PLAY_FILM,-1});
    editor_action(&game,(Action){ACT_PLAY_FILM,MOVIE_COUNT});
    CHECK(!game.replay);
    game.day.harvests = FIRST_BURGER-1;
    check_collection(unlocked);
    game.day.larry_met = 1;
    check_collection(unlocked);
    CHECK(!film_unlocked(&game.day,7));
    game.day.harvests |= FIRST_BURGER;
    unlocked |= 1u << MOVIE_KRABS;
    check_collection(unlocked);

    static const struct { Lot lot; Movie movie; } moves[] = {
        {PINEAPPLE_LOT,MOVIE_SPONGEBOB}, {SQUIDWARD_LOT,MOVIE_SQUIDWARD},
        {PATRICK_LOT,MOVIE_PATRICK}, {CHUM_LOT,MOVIE_PLANKTON}, {SANDY_LOT,MOVIE_SANDY}
    };
    for (size_t i = 0; i < sizeof moves / sizeof moves[0]; ++i) {
        Lot lot = moves[i].lot;
        game.day.lots[lot] = (Cell){12,12};
        game.day.construction[lot] = 1;
        check_collection(unlocked);
        game.day.construction[lot] = 0;
        unlocked |= 1u << moves[i].movie;
        check_collection(unlocked);
    }
    CHECK(hit(199,632).type == ACT_BLOCK && hit(1081,632).type == ACT_BLOCK);
    game.day.larry_met = 0;
    check_collection(unlocked);
    game.films_available &= ~(1u << MOVIE_KRABS);
    check_collection(unlocked);

    Action close = hit(1220,56);
    CHECK(close.type == ACT_CLOSE);
    editor_action(&game,close);
    CHECK(game.panel == NO_PANEL);
    editor_action(&game,(Action){ACT_PAUSE,0});
    CHECK(game.panel == PAUSE_PANEL);
    for (int y = 10; y < VIEW_H && game.panel == PAUSE_PANEL; y += 20)
        for (int x = 10; x < VIEW_W; x += 20) {
            Action action = hit(x,y);
            if (action.type == ACT_FILMS) {
                editor_action(&game,action);
                break;
            }
        }
    CHECK(game.panel == FILMS_PANEL);
    check_collection(unlocked);
    editor_action(&game,close);
    CHECK(game.panel == PAUSE_PANEL);
    return 0;
}
