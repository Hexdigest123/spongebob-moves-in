#include "editor.h"
#include "core/city_internal.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void reset(Game *game)
{
    game_init(game);
    game->town = (Town){0};
    camera_home(&game->camera);
}

static void stroke(Game *game, bool erase, const Vector2 *points, int count)
{
    game->over_world = true;
    game->painting = false;
    game->last_cell = (Cell){-1, -1};
    game->last_pointer = points[0];
    for (int i = 0; i < count; ++i) {
        game->pointer = points[i];
        game->hover_cell = screen_cell(game->camera, game->pointer);
        editor_paint(game, erase);
    }
    game->painting = false;
}

static int path_count(const Town *town)
{
    int count = 0;
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            count += town->paths[y][x];
    return count;
}

static void test_placement(void)
{
    Game game;
    reset(&game);
    editor_action(&game, (Action){ACT_PICK, MOAI});
    editor_preview_at(&game, cell_screen(game.camera, 16.5f, 17.5f));
    CHECK(game.preview.x == 16 && game.preview.y == 17);
    editor_action(&game, (Action){ACT_CONFIRM, 0});
    CHECK(game.tool == PLACE && game.town.count == 0 && game.history_count == 0);
    game.pinned = true;
    editor_action(&game, (Action){ACT_CONFIRM, 0});
    CHECK(game.tool == BROWSE && game.selected == 0 && game.town.count == 1);
    CHECK(game.history_count == 1 && game.town.objects[0].kind == MOAI);

    editor_action(&game, (Action){ACT_MOVE, 0});
    CHECK(game.tool == PLACE && game.moving == 0 && !game.pinned);
    editor_preview_at(&game, cell_screen(game.camera, 22.5f, 17.5f));
    game.pinned = true;
    editor_action(&game, (Action){ACT_CLOSE, 0});
    CHECK(game.tool == BROWSE && game.selected == 0 && game.moving == -1);
    CHECK(game.history_count == 1 && game.town.objects[0].x == 16);
    editor_action(&game, (Action){ACT_REMOVE, 0});
    CHECK(game.town.count == 0 && game.history_count == 2);
    editor_action(&game, (Action){ACT_UNDO, 0});
    CHECK(game.town.count == 1 && game.town.objects[0].kind == MOAI);
    CHECK(game.town.objects[0].x == 16 && game.town.objects[0].y == 17);

    editor_action(&game, (Action){ACT_PICK, BENCH});
    editor_preview_at(&game, cell_screen(game.camera, 17, 18));
    game.pinned = true;
    editor_action(&game, (Action){ACT_CONFIRM, 0});
    CHECK(game.tool == PLACE && game.pinned && game.history_count == 1);
    CHECK(game.town.count == 1 && game.town.objects[0].kind == MOAI);
}

static Action button_at(Game *g, float x, float y)
{
    static Art art;
    g->pointer = (Vector2){x,y};
    return menus(g,&art,false);
}

static void test_settings(void)
{
    Game g;
    reset(&g);
    CHECK(!g.fullscreen && !g.toggle_fullscreen && !g.display_width && !g.display_height);
    g.panel = TITLE_PANEL;
    g.display_width = 1280;
    g.display_height = 720;
    editor_action(&g,button_at(&g,82,628));
    CHECK(g.panel == SOUND_PANEL && g.sound_return == TITLE_PANEL);
    CHECK(button_at(&g,1100,200).type == ACT_BLOCK); // Save card behind the dialog.
    CHECK(button_at(&g,306,184).type == ACT_FULLSCREEN); // F11 chip and switch share a row.
    editor_action(&g,button_at(&g,950,184));
    CHECK(g.toggle_fullscreen && !g.fullscreen && g.panel == SOUND_PANEL);
    CHECK(g.display_width == 1280 && g.display_height == 720);

    // The platform confirms the change while Settings stays open.
    g.toggle_fullscreen = false;
    g.fullscreen = true;
    g.display_width = 2560;
    g.display_height = 1440;
    for (int i = 0; i < MIX_COUNT; ++i) {
        int y = 270 + 80*i;
        CHECK(button_at(&g,540,y).type == ACT_BLOCK);
        g.sound.level[i] = 90;
        editor_action(&g,button_at(&g,860,y));
        CHECK(g.sound.level[i] == 100 && button_at(&g,860,y).type == ACT_BLOCK);
        editor_action(&g,button_at(&g,540,y));
        CHECK(g.sound.level[i] == 90);
    }
    editor_action(&g,button_at(&g,441,600));
    CHECK(g.sound.muted && !g.toggle_fullscreen && g.fullscreen);
    editor_action(&g,button_at(&g,839,600));
    CHECK(g.panel == TITLE_PANEL);

    g.panel = NO_PANEL;
    editor_action(&g,button_at(&g,55,60));
    CHECK(g.panel == PAUSE_PANEL);
    editor_action(&g,button_at(&g,412,104));
    CHECK(g.panel == SOUND_PANEL && g.sound_return == PAUSE_PANEL);
    editor_action(&g,button_at(&g,566,598));
    CHECK(!g.sound.muted && g.sound.level[MIX_MOVIE] == 90);
    editor_action(&g,button_at(&g,950,184));
    CHECK(g.toggle_fullscreen && g.fullscreen && g.panel == SOUND_PANEL);
    editor_action(&g,button_at(&g,1044,100));
    CHECK(g.panel == PAUSE_PANEL && !g.dirty);
}

static Action flip_button(Game *g)
{
    return button_at(g,catalog_rotatable(g->preview.kind) ? 803 : 640,636);
}

static void test_window_edges(void)
{
    Game g;
    reset(&g);
    const int sizes[][2] = {{2560,1440}, {3840,2160}, {3440,1440}, {5120,1440}, {1280,960}};
    for (unsigned i = 0; i < sizeof sizes/sizeof *sizes; ++i) {
        float w = sizes[i][0], h = sizes[i][1];
        Viewport v = viewport_fit(w,h);
        Vector2 gear = viewport_pointer(v,(Vector2){55*v.scale,60*v.scale});
        Vector2 home = viewport_pointer(v,(Vector2){w-55*v.scale,60*v.scale});
        Vector2 build = viewport_pointer(v,(Vector2){w-90*v.scale,h-104*v.scale});
        CHECK(button_at(&g,gear.x,gear.y).type == ACT_PAUSE);
        CHECK(button_at(&g,home.x,home.y).type == ACT_HOME);
        CHECK(button_at(&g,build.x,build.y).type == ACT_BUILD);
        g.tool = ROADS;
        CHECK(button_at(&g,build.x,build.y).type == ACT_ROADS);
        Vector2 erase = viewport_pointer(v,(Vector2){w-253*v.scale,h-78*v.scale});
        CHECK(button_at(&g,erase.x,erase.y).type == ACT_ERASER);
        g.tool = BROWSE;
        g.mode = STORY;
        day_init(&g.day);
        g.panel = DESTINATION_PANEL;
        g.destination.mode = DEST_BROWSE;
        for (int map = 0; map < DESTINATION_COUNT; ++map) {
            g.destination.map = map;
            CHECK(button_at(&g,gear.x,gear.y).type == ACT_DEST_RETURN);
            CHECK(button_at(&g,build.x,build.y).type == ACT_BUILD);
            Vector2 button = viewport_pointer(v,(Vector2){130*v.scale,h-80*v.scale});
            ActionType action = map == MEADOW ? ACT_DEST_FISH : map == LAGOON ? ACT_BEACH_PANEL : ACT_TIKI_PANEL;
            CHECK(button_at(&g,button.x,button.y).type == action);
            g.destination.mode = DEST_BUILD;
            CHECK(button_at(&g,1232,476-view_bounds().y).type == ACT_CLOSE);
            g.destination.mode = DEST_BROWSE;
        }
        reset(&g);
    }
    viewport_fit(VIEW_W,VIEW_H);
}

static void test_direct_flip(Mode mode)
{
    Game g;
    reset(&g);
    g.mode = mode;
    day_init(&g.day);
    g.day.lots[SIGN_LOT] = (Cell){11,22};
    CHECK(day_town(&g.day,&g.town));
    int index = day_lot_index(&g.day,SIGN_LOT);
    CHECK(index >= 0 && g.town.objects[index].kind == SIGN);
    if (mode == STORY) story_neighbors(&g);
    for (int attempt = 0; attempt < 2; ++attempt) {
        Action flip = {ACT_FLIP,0};
        if (mode == STORY) {
            editor_action(&g,(Action){ACT_MOVE,-1});
            editor_action(&g,flip);
            CHECK(g.tool == RELOCATE);
            g.hovered = index;
        } else {
            g.selected = index;
            flip = button_at(&g,640,558);
            CHECK(flip.type == ACT_FLIP);
        }
        editor_action(&g,flip);
        CHECK(g.tool == PLACE && g.moving == index && g.pinned && g.preview_flipped);
        CHECK(g.preview.x == 11 && g.preview.y == 22 && !g.town.flipped[index]);
        CHECK(flip_button(&g).type == ACT_FLIP && !g.dirty);
        if (!attempt) {
            editor_action(&g,(Action){ACT_CLOSE,0});
            CHECK(g.tool == BROWSE && !g.town.flipped[index] && !g.history_count);
        }
    }
    Action confirm = button_at(&g,800,630);
    CHECK(confirm.type == ACT_CONFIRM);
    editor_action(&g,confirm);
    CHECK(g.tool == BROWSE && g.dirty && g.town.flipped[index]);
    if (mode == STORY) {
        CHECK(day_town(&g.day,&g.town) && g.town.flipped[index]);
    } else {
        editor_action(&g,(Action){ACT_UNDO,0});
        CHECK(!g.town.flipped[index]);
    }
}

static void test_story_flip_targets(void)
{
    Game g;
    reset(&g);
    g.mode = STORY;
    day_init(&g.day);
    g.day.lots[PINEAPPLE_LOT] = (Cell){13,23};
    g.day.lots[SIGN_LOT] = (Cell){11,22};
    g.day.lots[POSTER_LOT] = (Cell){20,18};
    g.day.lights[0] = (Object){LANTERN,16,14};
    g.day.light_modes[0] = 8;
    CHECK(day_town(&g.day,&g.town));
    story_neighbors(&g);
    g.hovered = 0;
    g.activity_open = true;
    g.focus_left = 3;
    editor_action(&g,(Action){ACT_FLIP,0});
    CHECK(g.tool == PLACE && g.moving == 0 && g.pinned && g.preview_flipped);
    CHECK(!g.activity_open && !g.focus_left);
    editor_action(&g,(Action){ACT_CLOSE,0});
    CHECK(g.tool == BROWSE && !g.dirty && !g.town.flipped[0]);

    int sign = day_lot_index(&g.day,SIGN_LOT);
    int poster = day_lot_index(&g.day,POSTER_LOT);
    int lamp = g.town.count-1;
    CHECK(sign >= 0 && poster >= 0 && g.town.objects[lamp].kind == LANTERN);
    story_click(&g,poster);
    Action joke = button_at(&g,799,412);
    CHECK(joke.type == ACT_POSTER_FLIP);
    editor_action(&g,joke);
    CHECK(g.poster_flipped && !g.town.flipped[poster] && g.panel == DECOR_PANEL);
    editor_action(&g,button_at(&g,799,565));
    CHECK(g.moving == poster && g.pinned && g.preview_flipped);
    editor_action(&g,(Action){ACT_CLOSE,0});
    CHECK(!g.town.flipped[poster]);

    for (int i = 0; i < 2; ++i) {
        int index = i ? lamp : sign;
        story_click(&g,index);
        CHECK(g.panel == DECOR_PANEL && button_at(&g,i ? 750 : 799,i ? 565 : 490).type == ACT_MOVE);
        g.hovered = 0; // A panel must target its own item, never the map below.
        Action flip = button_at(&g,i ? 600 : 799,565);
        CHECK(flip.type == ACT_FLIP);
        editor_action(&g,flip);
        CHECK(g.panel == NO_PANEL && g.moving == index && g.pinned && g.preview_flipped);
        CHECK(!g.town.flipped[index]);
        editor_action(&g,button_at(&g,800,630));
        CHECK(g.tool == BROWSE && g.town.flipped[index]);
    }
    CHECK(day_town(&g.day,&g.town) && g.town.flipped[sign] && g.town.flipped[lamp]);
    CHECK(g.town.light_mode[lamp] == 8);

    g.day.lots[WISHING_LOT] = (Cell){16,15};
    CHECK(day_town(&g.day,&g.town));
    int well = day_lot_index(&g.day,WISHING_LOT);
    story_click(&g,well);
    CHECK(g.panel == DECOR_PANEL && button_at(&g,886,565).type == ACT_FLIP);
    editor_action(&g,button_at(&g,714,565));
    CHECK(g.moving == well && g.pinned && g.preview_flipped == 3);
    editor_action(&g,button_at(&g,966,630));
    CHECK(day_town(&g.day,&g.town) && g.town.flipped[well] == 3);
}

static void test_quarter_turns(Mode mode)
{
    Game g;
    reset(&g);
    g.mode = mode;
    day_init(&g.day);
    CHECK(day_town(&g.day,&g.town));
    if (mode == STORY) story_neighbors(&g);
    for (int attempt = 0; attempt < 2; ++attempt) {
        Action left = {ACT_TURN_BACK,0};
        if (mode == STORY) {
            if (attempt) editor_action(&g,(Action){ACT_MOVE,-1});
            g.hovered = 0;
        } else {
            g.selected = 0;
            left = button_at(&g,477,558);
            CHECK(left.type == ACT_TURN_BACK && button_at(&g,803,558).type == ACT_FLIP);
        }
        editor_action(&g,left);
        CHECK(g.tool == PLACE && g.moving == 0 && g.pinned);
        // Sweep both directions, including both wraparounds, at the same pivot.
        const int expected[] = {3,2,1,0,3,0,1,2};
        for (int i = 0; i < 8; ++i) {
            if (i) editor_action(&g,button_at(&g,i <= 4 ? 477 : 803,636));
            int odd = expected[i] & 1;
            CHECK(g.preview_flipped == expected[i]);
            CHECK(g.preview.x == 12-odd && g.preview.y == 14+odd);
            CHECK(preview_result(&g) == PLACE_OK && g.pinned && !g.dirty && !g.town.flipped[0]);
        }
        if (!attempt) {
            editor_action(&g,button_at(&g,314,636));
            CHECK(g.tool == BROWSE && !g.dirty && !g.preview_flipped && !g.town.flipped[0]);
        }
    }
    editor_action(&g,button_at(&g,966,630));
    CHECK(g.tool == BROWSE && g.dirty && g.town.flipped[0] == 2);
    if (mode == STORY) {
        CHECK(day_town(&g.day,&g.town) && g.town.flipped[0] == 2);
        editor_action(&g,(Action){ACT_LIST,0});
    }
    editor_action(&g,(Action){ACT_MOVE,0});
    CHECK(g.preview_flipped == 2);
    editor_action(&g,flip_button(&g));
    CHECK(g.pinned && g.preview_flipped == 3 && g.preview.x == 11 && g.preview.y == 15);
    editor_action(&g,(Action){ACT_CLOSE,0});
    CHECK(g.town.flipped[0] == 2 && g.town.objects[0].x == 12);
}

static void test_flip_move(Mode mode)
{
    Game g;
    reset(&g);
    g.mode = mode;
    day_init(&g.day);
    CHECK(day_town(&g.day,&g.town));
    if (mode == STORY) {
        story_neighbors(&g);
        editor_action(&g,(Action){ACT_MOVE,-1});
        story_click(&g,0);
    } else {
        g.selected = 0;
        editor_action(&g,(Action){ACT_MOVE,0});
    }
    CHECK(!g.pinned && g.moving == 0 && flip_button(&g).type == ACT_FLIP);
    editor_action(&g,flip_button(&g));
    CHECK(g.pinned && g.preview_flipped && g.preview.x == 11 && g.preview.y == 15);
    CHECK(preview_result(&g) == PLACE_OK && !g.town.flipped[0]);
    if (mode == STORY) {
        // Clicking an invalid destination releases the pin, but not the facing.
        editor_preview_at(&g,cell_screen(g.camera,18,19));
        g.pinned = preview_result(&g) == PLACE_OK;
        CHECK(!g.pinned);
    }
    editor_action(&g,(Action){ACT_TURN_BACK,0});
    CHECK(!g.preview_flipped && g.preview.x == 12 && g.preview.y == 14);

    // At this pin only the wider orientation crosses the north-south road.
    editor_preview_at(&g,cell_screen(g.camera,16,16));
    CHECK(preview_result(&g) == PLACE_OK);
    editor_action(&g,(Action){ACT_FLIP,0});
    CHECK(g.pinned && preview_result(&g) == PLACE_PATH);
    editor_action(&g,(Action){ACT_CONFIRM,0});
    CHECK(g.tool == PLACE && !g.dirty && !g.town.flipped[0]);
    editor_action(&g,flip_button(&g));
    CHECK(g.pinned && g.preview_flipped == 2 && preview_result(&g) == PLACE_OK);
    editor_action(&g,button_at(&g,477,636));
    CHECK(g.preview_flipped == 1 && preview_result(&g) == PLACE_PATH);
    editor_preview_at(&g,cell_screen(g.camera,12,16));
    CHECK(g.preview.x == 10 && g.preview.y == 15 && preview_result(&g) == PLACE_OK);
    editor_action(&g,(Action){ACT_CONFIRM,0});
    CHECK(g.tool == BROWSE && g.dirty && g.town.flipped[0]);
    CHECK(town_at(&g.town,footprints,(Cell){10,15}) == 0);

    if (mode == STORY) editor_action(&g,(Action){ACT_LIST,0});
    editor_action(&g,(Action){ACT_MOVE,0});
    CHECK(g.preview_flipped && g.pinned == (mode == STORY));
    editor_action(&g,(Action){ACT_FLIP,0});
    editor_action(&g,(Action){ACT_CLOSE,0});
    CHECK(g.town.flipped[0] && g.town.objects[0].x == 10);
    if (mode == SANDBOX) {
        editor_action(&g,(Action){ACT_UNDO,0});
        CHECK(!g.town.flipped[0] && g.town.objects[0].x == 12);
    } else {
        CHECK(day_town(&g.day,&g.town) && g.town.flipped[0] && g.day.opening[0].x == 10);
    }
}

static void test_flip_build(Mode mode)
{
    Game g;
    reset(&g);
    g.mode = mode;
    if (mode == STORY) {
        day_init(&g.day);
        CHECK(day_town(&g.day,&g.town));
        editor_action(&g,(Action){ACT_LOT,PINEAPPLE_LOT});
    } else editor_action(&g,(Action){ACT_PICK,PINEAPPLE});
    int index = g.town.count;
    editor_action(&g,flip_button(&g));
    CHECK(g.preview_flipped == 1 && !g.pinned);
    editor_action(&g,flip_button(&g));
    CHECK(g.preview_flipped == 2 && !g.pinned);
    editor_action(&g,flip_button(&g));
    CHECK(g.preview_flipped == 3 && !g.pinned);
    editor_preview_at(&g,cell_screen(g.camera,11.5f,22.5f));
    g.pinned = true;
    editor_action(&g,(Action){ACT_CONFIRM,0});
    CHECK(g.town.count == index+1 && g.town.flipped[index] == 3);
    if (mode == STORY) {
        story_build_step(&g,SIM_HZ);
        CHECK(g.day.construction[PINEAPPLE_LOT] == 29*SIM_HZ);
    }
    // A square building can change facing without changing a single tile.
    editor_action(&g,(Action){ACT_MOVE,index});
    CHECK(g.preview_flipped == 3);
    editor_action(&g,flip_button(&g));
    editor_action(&g,(Action){ACT_CONFIRM,0});
    CHECK(!g.town.flipped[index] && g.town.objects[index].x == 11 && g.town.objects[index].y == 22);
    if (mode == STORY) {
        CHECK(g.day.construction[PINEAPPLE_LOT] == 29*SIM_HZ && g.day.kitchen.coins == 100);
        editor_action(&g,(Action){ACT_MOVE,-1});
        story_click(&g,index);
        CHECK(g.tool == PLACE && g.moving == index);
        editor_preview_at(&g,cell_screen(g.camera,13.5f,21.5f));
        g.pinned = true;
        editor_action(&g,(Action){ACT_CONFIRM,0});
        CHECK(g.day.lots[PINEAPPLE_LOT].x == 13 && g.day.lots[PINEAPPLE_LOT].y == 21);
        CHECK(g.day.construction[PINEAPPLE_LOT] == 29*SIM_HZ && g.day.kitchen.coins == 100);
        CHECK(!day_present(&g.day,SPONGEBOB) && day_valid(&g.day));
    }
    if (mode == SANDBOX) {
        editor_action(&g,(Action){ACT_UNDO,0});
        CHECK(g.town.flipped[index] == 3);
        editor_action(&g,(Action){ACT_PICK,BENCH});
        editor_action(&g,flip_button(&g));
        CHECK(g.preview_flipped);
        editor_action(&g,flip_button(&g));
        CHECK(!g.preview_flipped);
        editor_action(&g,(Action){ACT_TURN_BACK,0});
        CHECK(g.preview_flipped == 1);
        editor_action(&g,(Action){ACT_PICK,GARDEN});
        CHECK(flip_button(&g).type != ACT_FLIP);
        editor_action(&g,(Action){ACT_FLIP,0});
        CHECK(!g.preview_flipped);
    }
}

static void test_long_stroke(void)
{
    Game game;
    reset(&game);
    CHECK(town_place(&game.town, footprints, (Object){MOAI, 16, 17}, -1));
    editor_action(&game, (Action){ACT_ROADS, 0});
    const Vector2 points[] = {cell_screen(game.camera, 4, 18), cell_screen(game.camera, 11, 18),
                              cell_screen(game.camera, 31, 18)};
    stroke(&game, false, points, 3);
    for (int x = 4; x <= 31; ++x)
        CHECK(game.town.paths[18][x] == (x != 16 && x != 17));
    CHECK(path_count(&game.town) == 26 && game.history_count == 1);
    editor_action(&game, (Action){ACT_UNDO, 0});
    CHECK(path_count(&game.town) == 0 && game.town.count == 1 && game.history_count == 0);
}

static void test_roundtrip(void)
{
    Game game;
    reset(&game);
    editor_action(&game, (Action){ACT_ROADS, 0});
    // Just left of the diamond vertex: cross into (13,14), not (14,13).
    const Vector2 draw[] = {{632, 216}, {632, 232}, {632, 248}};
    const Vector2 erase[] = {draw[2], draw[0]};
    stroke(&game, false, draw, 3);
    CHECK(game.town.paths[13][13] && game.town.paths[14][14]);
    CHECK(game.town.paths[14][13] && !game.town.paths[13][14]);
    CHECK(path_count(&game.town) == 3 && game.history_count == 1);
    stroke(&game, true, erase, 2);
    CHECK(!game.town.paths[14][13]);
    CHECK(path_count(&game.town) == 0 && game.history_count == 2);
}

static void residents(Game *game)
{
    reset(game);
    game->mode = STORY;
    day_init(&game->day);
    game->day.lots[PINEAPPLE_LOT] = (Cell){11,22};
    game->day.lots[DAVE_LOT] = (Cell){20,21};
    game->day.wishes[DAVE].served = 1;
    CHECK(day_town(&game->day, &game->town));
    story_neighbors(game);
    game->hover_cell = (Cell){18,18};
}

static void test_click_away(void)
{
    Game game;
    residents(&game);
    Walker *walker = &game.walkers[KRABS];
    for (int i = 0; i < 10 * SIM_HZ && !walker->elapsed; ++i) walk_step(&game, 1);
    CHECK(walker->elapsed > 0);
    Vector2 before = walker->position;
    editor_action(&game, (Action){ACT_RESIDENT, KRABS});
    walk_step(&game, 1);
    CHECK(walker->position.x == before.x && walker->position.y == before.y);
    CHECK(game.message_time > 0 && resident_foreground(&game, KRABS));
    story_click(&game, -1);
    CHECK(game.message_time == 0 && !resident_foreground(&game, KRABS));
    walk_step(&game, 1);
    CHECK(walker->position.x != before.x || walker->position.y != before.y);

    editor_action(&game, (Action){ACT_RESIDENT, -1});
    CHECK(game.focus_who == SPONGEBOB && resident_foreground(&game, SPONGEBOB));
    editor_action(&game, (Action){ACT_RESIDENT, DAVE});
    CHECK(!resident_foreground(&game, SPONGEBOB) && resident_foreground(&game, DAVE));
    editor_message(&game, "Rent collected!");
    story_click(&game, -1);
    CHECK(game.message_time > 0 && game.focus_left == 0);

    editor_action(&game, (Action){ACT_RESIDENT, KRABS});
    editor_action(&game, (Action){ACT_PANTRY, 0});
    CHECK(game.panel == PANTRY_PANEL && game.focus_left == 0 && game.message_time == 0);
}

static void test_click_away_visit(void)
{
    Game game;
    residents(&game);
    editor_action(&game, (Action){ACT_RESIDENT, DAVE});
    game.day.dave_rent = 1;
    day_step(&game.day, 1);
    walk_step(&game, 1);
    CHECK(game.day.visits[DAVE] == -1 && game.walkers[DAVE].phase == STROLL);
    game.meals[KRABS].left = MEAL_TICKS;
    story_click(&game, -1);
    CHECK(game.day.visits[DAVE] == -1 && game.focus_left == 0);
    walk_step(&game, 1);
    CHECK(game.meals[KRABS].left == MEAL_TICKS - 1 && resident_foreground(&game, KRABS));
    for (int i = 0; i < 30 * SIM_HZ && game.day.visits[DAVE] < 0; ++i) walk_step(&game, 1);
    CHECK(game.day.visits[DAVE] == VISIT_TICKS);
}

static void story_street(void)
{
    static Game g;
    reset(&g);
    g.mode = STORY;
    day_init(&g.day);
    CHECK(day_town(&g.day,&g.town));
    CHECK(day_build(&g.day,&g.town,(Object){PINEAPPLE,11,22}));
    story_neighbors(&g);
    int starter = path_count(&g.town), coins = g.day.kitchen.coins;
    editor_action(&g,(Action){ACT_BUILD,0});
    g.pointer = (Vector2){1002,75};
    static Art art;
    Action button = menus(&g,&art,false);
    CHECK(button.type == ACT_ROADS);
    editor_action(&g,button);
    CHECK(g.tool == ROADS && g.panel == NO_PANEL);
    Vector2 road[] = {cell_screen(g.camera,8,17),cell_screen(g.camera,18,17)};
    stroke(&g,false,road,2);
    CHECK(!g.town.paths[17][8] && g.town.paths[17][9] && !g.town.paths[17][13]);
    CHECK(g.town.paths[17][17] && g.history_count == 1 && day_valid(&g.day));
    CHECK(path_count(&g.town) == starter+6 && g.day.kitchen.coins == coins);
    CHECK(day_start(&g.day,0,LETTUCE));
    day_step(&g.day,12);
    int ticks = g.day.kitchen.jobs[0].ticks;
    editor_action(&g,(Action){ACT_UNDO,0});
    CHECK(path_count(&g.town) == starter && g.day.kitchen.jobs[0].ticks == ticks);
    CHECK(day_valid(&g.day));
    Vector2 remove = cell_screen(g.camera,18,17);
    stroke(&g,true,&remove,1);
    CHECK(!g.town.paths[17][18] && g.history_count == 1);
    editor_action(&g,(Action){ACT_ROADS,0});
    CHECK(g.tool == BROWSE);
}

static void save_button(Game *g, int x, int y, ActionType type)
{
    Action hit = button_at(g,x,y);
    CHECK(hit.type == type);
    editor_action(g,hit);
}

static void test_save_prompt(Mode mode)
{
    static Game g;
    game_init(&g);
    g.mode = mode;
    day_init(&g.day);
    g.day.kitchen.coins = 323;
    g.town_slot = 2;
    g.leave = true;
    g.panel = PAUSE_PANEL;
    editor_save_failed(&g,true);
    CHECK(!g.leave && !g.quit && g.dirty && g.panel == SAVE_ERROR_PANEL && g.save_switch);
    save_button(&g,612,512,ACT_BLOCK);
    editor_action(&g,(Action){ACT_DISCARD_QUIT,0});
    editor_action(&g,(Action){ACT_DISCARD_SWITCH,0});
    CHECK(!g.confirm_discard && !g.quit && !g.leave);
    save_button(&g,817,420,ACT_RETRY_SAVE);
    CHECK(g.leave && !g.quit);
    editor_save_failed(&g,true);
    save_button(&g,465,420,ACT_CLOSE);
    CHECK(g.panel == PAUSE_PANEL && g.dirty && !g.leave && !g.save_switch);

    // The window can be closed from any view. A failed retry and an
    // accidental double click must not hide the original screen or lose data.
    Panel previous = mode == STORY ? PRODUCTION_PANEL : BUILD_PANEL;
    g.panel = previous;
    g.quit = true;
    editor_save_failed(&g,false);
    editor_action(&g,(Action){ACT_DISCARD_QUIT,1});
    editor_action(&g,(Action){ACT_QUIT,0});
    editor_action(&g,(Action){ACT_TITLE,0});
    CHECK(g.panel == SAVE_ERROR_PANEL && !g.quit && !g.leave && !g.confirm_discard);
    save_button(&g,817,420,ACT_RETRY_SAVE);
    CHECK(g.quit && !g.leave && !g.confirm_discard);
    editor_save_failed(&g,false);
    save_button(&g,612,512,ACT_DISCARD_QUIT);
    save_button(&g,612,512,ACT_BLOCK);
    CHECK(!g.quit && g.confirm_discard);
    editor_action(&g,(Action){ACT_CLOSE,0});
    CHECK(!g.quit && !g.confirm_discard && g.panel == SAVE_ERROR_PANEL);
    save_button(&g,465,420,ACT_CLOSE);
    CHECK(g.panel == previous && g.dirty && g.town_slot == 2 && g.day.kitchen.coins == 323);
    editor_save_failed(&g,false);
    save_button(&g,612,512,ACT_DISCARD_QUIT);
    save_button(&g,465,420,ACT_DISCARD_QUIT);
    CHECK(g.quit && g.confirm_discard && !g.leave);
}

static void test_save_conflict(bool switching)
{
    static Game g;
    game_init(&g);
    g.mode = STORY;
    g.panel = PAUSE_PANEL;
    day_init(&g.day);
    g.city = city_import(&g.day,1);
    CHECK(g.city && city_attach(g.city,&g.day));

    // Both lock failures allow retry. The next attempt discovers a changed slot.
    for (int i = 0; i < 2; ++i) {
        g.city->slot_lock = i ? SAVE_BUSY : SAVE_LOCK_ERROR;
        editor_save_failed(&g,switching);
        CHECK(button_at(&g,612,512).type == (switching ? ACT_BLOCK : ACT_DISCARD_QUIT));
        save_button(&g,817,420,ACT_RETRY_SAVE);
        CHECK(g.leave == switching && g.quit == !switching);
    }
    g.city->slot_lock = SAVE_LOCKED;
    g.city->slot_conflict = true;
    editor_save_failed(&g,switching);
    ActionType discard = switching ? ACT_DISCARD_SWITCH : ACT_DISCARD_QUIT;
    ActionType other = switching ? ACT_DISCARD_QUIT : ACT_DISCARD_SWITCH;
    editor_action(&g,(Action){ACT_RETRY_SAVE,0});
    editor_action(&g,(Action){other,0});
    editor_action(&g,(Action){discard,1});
    CHECK(!g.confirm_discard && !g.leave && !g.quit);

    save_button(&g,817,420,discard);
    Action confirm = button_at(&g,465,420);
    CHECK(confirm.type == discard && confirm.value == 1);
    editor_action(&g,(Action){other,1});
    editor_action(&g,(Action){discard,0});
    CHECK(g.confirm_discard && !g.leave && !g.quit);
    save_button(&g,817,420,ACT_CLOSE); // A double-click lands on Go back.
    editor_action(&g,confirm);
    CHECK(g.panel == SAVE_ERROR_PANEL && !g.confirm_discard && !g.leave && !g.quit);
    save_button(&g,465,420,ACT_CLOSE);
    editor_action(&g,confirm);
    CHECK(g.panel == PAUSE_PANEL && g.dirty && !g.save_switch && !g.leave && !g.quit);

    editor_save_failed(&g,switching);
    save_button(&g,817,420,discard);
    if (switching) {
        g.city->slot_conflict = false;
        editor_action(&g,confirm);
        CHECK(!g.leave && !g.quit);
        g.city->slot_conflict = true;
    }
    save_button(&g,465,420,discard);
    CHECK(g.panel == SAVE_ERROR_PANEL && g.save_switch == switching && g.confirm_discard);
    CHECK(g.leave == switching && g.quit == !switching && g.dirty);
    city_free(g.city);
}

int main(void)
{
    test_save_prompt(STORY);
    test_save_prompt(SANDBOX);
    test_save_conflict(true);
    test_save_conflict(false);
    test_settings();
    test_window_edges();
    test_placement();
    test_direct_flip(SANDBOX);
    test_direct_flip(STORY);
    test_story_flip_targets();
    test_quarter_turns(SANDBOX);
    test_quarter_turns(STORY);
    test_flip_move(SANDBOX);
    test_flip_move(STORY);
    test_flip_build(SANDBOX);
    test_flip_build(STORY);
    test_long_stroke();
    test_roundtrip();
    story_street();
    test_click_away();
    test_click_away_visit();
    return EXIT_SUCCESS;
}
