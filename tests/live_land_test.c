#include "core/day_codec.h"
#include "core/elapsed.h"
#include "editor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// Exercise the platform shortcut and pointer cancellation without a window.
static int pressed_key;
#define IsKeyPressed(k) ((k) == pressed_key)
#define IsKeyPressedRepeat(k) false
#include "platform/input.c"

static Game game;
static Art art;
static const char *path = "live-land-test.town1";
static const uint64_t seed = UINT64_C(0xb9c00722);

static void check_magic(const char *magic)
{
    FILE *f = fopen(path,"rb");
    char actual[4];
    CHECK(f && fread(actual,1,4,f) == 4 && !fclose(f) && !memcmp(magic,actual,4));
}

static void reopen(uint64_t fallback)
{
    City *city = NULL;
    CHECK(city_slot_load(&city,path,fallback));
    CHECK(city_seed(city) == seed);
    city_free(game.city);
    game_init(&game);
    CHECK(city_attach(city,&game.day) && !city_attach(city,&game.day));
    game.city = city;
    game.mode = STORY;
    CHECK(city_story(city) == &game.day && day_town(&game.day,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
}

static void action(ActionType type)
{
    editor_action(&game,(Action){type,0});
}

static void press(int key)
{
    pressed_key = key;
    editor_update(&game,&art,0);
    pressed_key = 0;
}

static void choose(int x, int y)
{
    action(ACT_LAND);
    CHECK(game.panel == LAND_PANEL && !game.land_selected);
    game.camera.center = project(x*9+4,y*9+4);
    game.pointer = (Vector2){640,360};
    action(ACT_CITY_PICK);
    CHECK(game.land_selected && game.land_plot.x == x && game.land_plot.y == y);
}

static void buy(int x, int y, int cost)
{
    choose(x,y);
    size_t count = city_purchases(game.city);
    CHECK(game.land_quote.cost == cost && game.land_quote.purchased == count);
    int after = game.land_quote.balance;
    press(KEY_ENTER);
    action(ACT_EXPAND); // Releasing a second click on the same spot is harmless.
    CHECK(!game.land_selected && game.panel == NO_PANEL && game.dirty);
    CHECK(city_owned(game.city,(Cell){x*9,y*9}));
    CHECK((size_t)day_expansions(&game.day) == count+1 && city_purchases(game.city) == count+1);
    CHECK(game.day.kitchen.coins == after);
}

static void land_keys(void)
{
    CHECK(day_start_clearing(&game.day,(Cell){10,24},0,CLAM,NULL));
    FirstDay before;
    memcpy(&before,&game.day,sizeof before);
    size_t purchases = city_purchases(game.city);
    const int keys[] = {KEY_R,KEY_C};
    for (int i = 0; i < 2; ++i) {
        Tool tool = i ? CLEAR_BRUSH : ROADS;
        choose(-1,-1);
        game.camera.center = project(0,0);
        game.pressed = game.panning = true;
        press(keys[i]);
        CHECK(game.panel == NO_PANEL && game.tool == tool && !game.land_selected);
        CHECK(!game.pressed && !game.panning && game.camera.zoom == ZOOM_HOME);
        Vector2 center = project(-5,-5);
        CHECK(game.camera.center.x == center.x && game.camera.center.y == center.y);

        press(KEY_L);
        CHECK(game.panel == LAND_PANEL && !game.land_selected && game.tool == BROWSE);
        game.camera = (TownCamera){project(-3.5f,14),ZOOM_MAX};
        TownCamera camera = game.camera;
        press(keys[i]);
        CHECK(game.panel == NO_PANEL && game.tool == tool && game.camera.zoom == camera.zoom);
        CHECK(game.camera.center.x == camera.center.x && game.camera.center.y == camera.center.y);
        press(keys[i]);
        CHECK(game.tool == BROWSE);

        choose(-2,1);
        CHECK(game.land_quote.cost > 0 && game.land_quote.balance >= 0);
        game.pressed = true;
        game.pressed_action = (Action){ACT_EXPAND,0};
        press(keys[i]);
        CHECK(game.panel == LAND_PANEL && game.land_selected && !game.pressed);
        CHECK(game.message_time > 0 && strstr(game.message,"own"));
        press(KEY_L);
        CHECK(game.panel == NO_PANEL && !game.land_selected && !game.message_time);
    }

    press(KEY_G);
    CHECK(game.grid);
    press(KEY_G);
    game.activity_open = game.focus_hint = game.pressed = true;
    game.focus_left = game.find_left = 3;
    game.drag_food = LETTUCE;
    press(KEY_L);
    CHECK(game.panel == LAND_PANEL && !game.activity_open && !game.focus_left && !game.find_left);
    CHECK(game.drag_food < 0 && !game.pressed);
    press(KEY_R);
    action(ACT_ERASER);
    CHECK(game.erasing);
    press(KEY_C);
    CHECK(game.tool == CLEAR_BRUSH && !game.erasing);
    game.panel = BRUSH_PANEL;
    game.brush.count = 1;
    game.brush.cost = 50;
    press(KEY_R);
    CHECK(game.panel == NO_PANEL && game.tool == ROADS && !game.brush.count && !game.brush.cost);
    press(KEY_R);
    CHECK(game.tool == BROWSE && !game.dirty && city_purchases(game.city) == purchases);
    CHECK(!memcmp(&before,&game.day,sizeof before));

    pressed_key = KEY_L;
    game.panel = TALK_PANEL;
    CHECK(shortcut(&game) == ACT_NONE);
    game.panel = PAUSE_PANEL;
    CHECK(shortcut(&game) == ACT_NONE);
    game.panel = SAVE_ERROR_PANEL;
    CHECK(shortcut(&game) == ACT_NONE);
    game.panel = NO_PANEL;
    pressed_key = 0;
}

static void paint(Cell c, bool erase)
{
    game.pointer = cell_screen(game.camera,c.x,c.y);
    game.hover_cell = c;
    game.over_world = true;
    editor_paint(&game,erase);
}

static void release(void)
{
    game.painting = game.stroke_cell = false;
    game.last_cell = (Cell){-1,-1};
}

static void roads(void)
{
    action(ACT_ROADS);
    CHECK(game.tool == ROADS);
    game.camera = (TownCamera){project(0,13),ZOOM_HOME};
    paint((Cell){-9,13},false);
    paint((Cell){3,13},false);
    press(KEY_L);
    CHECK(game.panel == LAND_PANEL && !game.painting && !game.stroke_cell);
    press(KEY_R);
    CHECK(game.tool == ROADS && game.history_count == 1);
    for (int x = -9; x < 0; ++x) CHECK(city_paved(game.city,(Cell){x,13}));
    for (int x = 0; x <= 3; ++x) CHECK(game.town.paths[13][x]);
    action(ACT_UNDO);
    CHECK(!game.history_count && !game.town.paths[13][3] && !city_paved(game.city,(Cell){-9,13}));
    for (int i = 0; i < 21; ++i) {
        paint((Cell){-6,13},i%2);
        paint((Cell){1,13},i%2);
        release();
    }
    CHECK(game.history_count == 16);
    for (int i = 0; i < 16; ++i) {
        action(ACT_UNDO);
        CHECK(game.town.paths[13][0] == !!(i%2));
        CHECK(city_paved(game.city,(Cell){-1,13}) == !!(i%2));
    }
    CHECK(!game.history_count);
    action(ACT_ROADS);
    CHECK(city_slot_save(game.city,path));
    reopen(0);
    CHECK(game.town.paths[13][1] && city_paved(game.city,(Cell){-6,13}));
}

static void check_slot(void)
{
    FirstDay d;
    day_init(&d);
    CHECK(day_save_slot(&d,path,true));
    reopen(seed);
    CHECK(city_slot_save(game.city,path));
    check_magic("BBD3");
    choose(0,0);
    CHECK(!game.land_quote.cost);
    action(ACT_EXPAND);
    CHECK(!day_expansions(&game.day));
    press(KEY_ESCAPE);
    CHECK(game.panel == LAND_PANEL && !game.land_selected);
    press(KEY_ESCAPE);
    CHECK(game.panel == NO_PANEL);
    choose(0,1);
    --game.day.kitchen.coins;
    action(ACT_EXPAND);
    CHECK(!day_expansions(&game.day) && game.panel == LAND_PANEL && game.land_quote.balance == 99);
    action(ACT_CLOSE);
    action(ACT_CLOSE);
    buy(0,1,10);
    CHECK(game.day.kitchen.xp == 25 && game.day.kitchen.coins == 99);
    CHECK(day_owned(&game.day,(Cell){0,13}) && !day_built(&game.day,PINEAPPLE_LOT));
    buy(-1,1,50);
    CHECK(game.day.outer_parcels == 1 && day_price(&game.day) == 160);
    CHECK(!day_owned(&game.day,(Cell){-1,13}) && city_owned(game.city,(Cell){-1,13}));
    CHECK(city_slot_save(game.city,path));
    check_magic("BBC2");
    CHECK(!day_load(&d,path) && !day_save_slot(&d,path,false));
    CHECK(city_slot_summary(&d,path) && d.kitchen.coins == 49 && d.kitchen.xp == 25);
    CHECK(!day_save(&d,path));
    City *preview = NULL;
    CHECK(!city_load(&preview,path,1) && !preview);
    reopen(123);
    CHECK(city_purchases(game.city) == 2 && game.day.kitchen.coins == 49);
    choose(-1,1);
    press(KEY_R);
    CHECK(game.panel == LAND_PANEL && game.land_selected && strstr(game.message,"Pineapple"));
    press(KEY_C);
    CHECK(game.panel == LAND_PANEL && game.land_selected && strstr(game.message,"Clear one"));
    press(KEY_L);
    CHECK(game.panel == NO_PANEL && !game.dirty);
    game.day.kitchen.coins = 4000000;
    CHECK(day_build(&game.day,&game.town,(Object){PINEAPPLE,11,22}));
    CHECK(day_start(&game.day,0,LETTUCE));
    buy(-1,0,160);
    buy(-1,-1,240);
    buy(0,-1,400);
    buy(1,-1,700);
    buy(2,-1,1200);
    // The northeast corner is accessible only through a signed street.
    buy(3,-1,2200);
    buy(3,0,3200);
    CHECK(game.day.outer_parcels == 7 && day_valid(&game.day));
    game.day.saved_at = 1800000000LL*SIM_HZ;
    game.day.saved_fast = true;
    CHECK(city_slot_save(game.city,path));
    reopen(1);
    CHECK(day_owned(&game.day,(Cell){35,0}) && city_owned(game.city,(Cell){-1,-1}));
    CHECK(game.day.saved_fast && day_expansions(&game.day) == 9);
    CHECK(game.day.kitchen.jobs[0].food == LETTUCE && game.day.kitchen.jobs[0].ticks);
    day_elapsed(&game.day,game.day.saved_at+60*SIM_HZ);
    CHECK(day_collect(&game.day,0) && !day_collect(&game.day,0));
    land_keys();
    roads();
    // A changed file in an active slot must survive autosave and retry.
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite("BBC9",1,4,f) == 4 && !fclose(f));
    CHECK(!city_slot_save(game.city,path) && !city_slot_load(&game.city,path,0));
    CHECK(city_story(game.city) == &game.day && city_purchases(game.city) == 9);
    check_magic("BBC9");
    CHECK(!remove(path));
    city_free(game.city);
    game.city = NULL;
}

int main(void)
{
    viewport_fit(VIEW_W,VIEW_H);
    check_slot();
    return 0;
}
