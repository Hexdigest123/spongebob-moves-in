#include "editor.h"
#include "dialogue.h"
#include "core/level.h"
#include "core/elapsed.h"
#include "ui/widgets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void press(int x, int y, ActionType type)
{
    game.pointer = (Vector2){x,y};
    Action a = menus(&game,&art,false);
    CHECK(a.type == type);
    editor_action(&game,a);
}

static void reload(void)
{
    const char *path = "pearl-story-test.town";
    CHECK(day_save(&game.day,path));
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 145;
    CHECK(day_load(&game.day,path) && !remove(path));
    game.talk_past = talk_past(&game.day);
    CHECK(day_town(&game.day,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
    story_milestone(&game,story_stage(&game.day));
}

static void place(void)
{
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 4000;
    d->kitchen.stock[BURGER] = 4;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,24,13}));
    CHECK(day_deliver(d,DAVE,0,NULL) && day_build(d,&game.town,(Object){BAKERY,20,9}));
    d->newcomer_line[0] = LINES_DONE; // Bill came by when the Bakery opened.
    d->kitchen.xp = 799;
    story_neighbors(&game);
    editor_action(&game,(Action){ACT_BUILD,0});
    press(568,145,ACT_BUILD_PAGE);
    CHECK(game.build_page == 1);
    press(400,650,ACT_BUILD_PAGE);
    CHECK(game.build_page == HOMES_PAGE);
    press(640,400,ACT_BLOCK);
    d->kitchen.xp = 800;
    int coins = d->kitchen.coins;
    press(640,400,ACT_LOT);
    CHECK(game.tool == PLACE && game.preview.kind == ANCHOR_HOME);
    game.preview = (Object){ANCHOR_HOME,15,14};
    game.pinned = true;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(d->construction[ANCHOR_LOT] == 300*SIM_HZ && !day_present(d,PEARL));
    CHECK(!d->pearl_line && d->kitchen.coins == coins-ANCHOR_PRICE && day_population(d) == 3);
    CHECK(day_valid(d));
}

static void welcome(void)
{
    place();
    FirstDay *d = &game.day;
    int index = day_lot_index(d,ANCHOR_LOT);
    story_click(&game,index);
    CHECK(game.panel == CONSTRUCTION_PANEL);
    story_build_step(&game,300*SIM_HZ);
    CHECK(!game.arrivals && game.panel == TALK_PANEL && game.talk_scene == TALK_PEARL);
    CHECK(d->pearl_line == 1 && day_population(d) == 4 && d->kitchen.xp == 810);
    CHECK(game.walkers[PEARL].phase == EXIT_HOUSE && !resident_available(&game,PEARL));
    CHECK(story_line(TALK_PEARL,0)->who == PEARL && story_line(TALK_PEARL,1)->who == KRABS);
    CHECK(story_line(TALK_PEARL,PEARL_LINES-1) && !story_line(TALK_PEARL,PEARL_LINES));
    game.dirty = false;
    press(1080,554,ACT_TALK_NEXT);
    CHECK(game.dirty && d->pearl_line == 2);
    reload();
    CHECK(game.panel == TALK_PANEL && game.talk_index == 1 && game.talk_scene == TALK_PEARL);
    while (game.panel == TALK_PANEL) press(1080,554,ACT_TALK_NEXT);
    CHECK(!d->pearl_line && game.dirty && game.panel == NO_PANEL);
    reload();
    CHECK(!game.arrivals && game.panel == NO_PANEL && d->kitchen.xp == 810);
    CHECK(day_hungry(d,PEARL) && d->wishes[PEARL].food == BURGER);
    int stock = d->kitchen.stock[BURGER];
    Vector2 tray = meal_center(&game,BURGER);
    press((int)tray.x,(int)tray.y,ACT_MEAL);
    story_drop(&game,PEARL);
    CHECK(game.meals[PEARL].left && d->wishes[PEARL].served == 1);
    CHECK(d->kitchen.stock[BURGER] == stock-1 && !d->wishes[KRABS].served);
    walk_step(&game,MEAL_TICKS+CELEBRATION_TICKS);
    int coins = d->kitchen.coins, xp = d->kitchen.xp;
    editor_action(&game,(Action){ACT_LIST,0});
    editor_action(&game,(Action){ACT_MOVE,index});
    CHECK(game.tool == PLACE && game.moving == index);
    game.preview = (Object){ANCHOR_HOME,19,20};
    game.pinned = true;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    reload();
    CHECK(game.panel == NO_PANEL && !d->pearl_line && !game.arrivals && day_population(d) == 4);
    CHECK(d->lots[ANCHOR_LOT].x == 19 && d->lots[ANCHOR_LOT].y == 20);
    CHECK(d->kitchen.coins == coins && d->kitchen.xp == xp && d->wishes[PEARL].served == 1);
    story_click(&game,0);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == GRILL && game.cue == CUE_KK_SELECT);
    editor_action(&game,(Action){ACT_CLOSE,0});
    d->pearl_rent = 1;
    CHECK(day_step(d,1));
    CHECK(day_rent_left(d,PEARL) == 0 && day_rent_left(d,KRABS) < 0);
    bool inside = false;
    for (int i = 0; i < 50*SIM_HZ && (!inside || !resident_available(&game,PEARL)); ++i) {
        walk_step(&game,1);
        if (d->visits[PEARL] > 0) {
            inside = true;
            CHECK(!resident_available(&game,PEARL));
        }
    }
    CHECK(inside && resident_available(&game,PEARL));
    story_click(&game,index);
    story_click(&game,index);
    CHECK(d->pearl_rent == PEARL_RENT_TICKS && d->kitchen.coins == coins+60 && d->kitchen.xp == xp+8);
    CHECK(day_valid(d));
}

static void away(void)
{
    place();
    FirstDay *d = &game.day;
    d->saved_at = 100;
    int stage = story_stage(d);
    LevelProgress before = level_progress(d);
    game.panel = PANTRY_PANEL;
    game.talk_pause = TALK_PAUSE;
    uint64_t completed = day_elapsed(d,100+301*SIM_HZ);
    CHECK(completed == (UINT64_C(1)<<ANCHOR_LOT));
    story_build_feedback(&game,completed,before,stage);
    CHECK(game.panel == PANTRY_PANEL && d->pearl_line == 1 && d->kitchen.xp == 810);
    CHECK(d->pearl_rent == PEARL_RENT_TICKS-SIM_HZ);
    story_talk_step(&game,TALK_PAUSE);
    CHECK(game.talk_pause == TALK_PAUSE);
    editor_action(&game,(Action){ACT_CLOSE,0});
    story_milestone(&game,stage);
    CHECK(game.panel == NO_PANEL && d->pearl_line == 1);
    story_talk_step(&game,TALK_PAUSE);
    story_milestone(&game,stage);
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_PEARL);
    press(1090,635,ACT_TALK_SKIP);
    CHECK(!d->pearl_line && game.panel == NO_PANEL);
    reload();
    CHECK(game.panel == NO_PANEL && !game.arrivals && d->kitchen.xp == 810);
}

int main(void)
{
    welcome();
    away();
    return 0;
}
