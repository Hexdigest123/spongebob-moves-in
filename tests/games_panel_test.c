/* Drive the production Games menu through the two supported window sizes.
 * The save check is an in-memory Story round trip. No sound device or slot. */
#include "ui/games.h"
#include "core/day_codec.h"
#include "core/games.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "dialogue.h"
#include "editor.h"
#include "render/boardwalk.h"
#include "render/outfit_art.h"
#include "render/scenery.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)
#include "games_town.h"

static int mock_mouse, mock_key, mock_wheel;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mock_mouse == 1)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (mock_mouse == 1 || mock_mouse == 3))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && mock_mouse == 2)
#define IsKeyPressed(k) ((k) == mock_key)
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) false
#define GetMouseWheelMove() mock_wheel
#include "platform/input.c"

enum { START = 20270523, FIRST = 20270619, FINAL = 20270623 };
static Game game;
static FirstDay base;
static FirstDay *const d = &game.day;
static Art art;
static Viewport view;
static const char *folder;
static const Vector2 badge = {1226,148}, goal = {1060,162}, menu = {640,431}, serve = {1000,604},
                     results = {1060,102}, cross = {1192,70}, prev = {156,620}, next = {424,620};
static Vector2 row(int i) { return (Vector2){290,214+72*i}; }
static Vector2 can(int i) { return (Vector2){1002,254+72*i}; }
static Vector2 gift(int i) { return (Vector2){104+1072.f*(i+.5f)/GAMES_TORCH,566}; }

static void point(Vector2 p)
{
    game.pointer = viewport_pointer(view,(Vector2){floorf(p.x*view.scale),floorf(p.y*view.scale)});
}

static void input(Vector2 p, int state, int code, int scroll)
{
    point(p);
    mock_mouse = state;
    mock_key = code;
    mock_wheel = scroll;
    editor_update(&game,&art,1.f/60);
    mock_mouse = mock_key = mock_wheel = 0;
}

static void click(Vector2 at) { input(at,1,0,0); input(at,2,0,0); }
static void press(int code) { input(game.pointer,0,code,0); }
static Action hit(Vector2 at) { point(at); return menus(&game,&art,false); }

static void picture(const char *name)
{
    static FirstDay before;
    before = *d;
    CHECK(day_valid(d));
    Action check = menus(&game,&art,false);
    outfit_art_sync(&art,d);
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(UI_SEA);
    BeginMode2D((Camera2D){.zoom=view.scale});
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    Action drawn = menus(&game,&art,true);
    EndMode2D();
    Image shot = LoadImageFromScreen();
    EndDrawing();
    CHECK(check.type == drawn.type && check.value == drawn.value);
    CHECK(!memcmp(&before,d,sizeof before) && shot.width == GetScreenWidth() && shot.height == GetScreenHeight());
    if (folder) CHECK(ExportImage(shot,TextFormat("%s/%s-%d.png",folder,name,shot.width)));
    UnloadImage(shot);
}

static void init(int date)
{
    game_init(&game);
    game.mode = STORY;
    game.local_date = date;
    game.sky_ticks = 300*SIM_HZ;
    *d = base;
    CHECK(day_town(d,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
    season_opened(&game);
    game.message_time = 0;
}

static Object site(void)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object o = {FULL_OF_HEALTH,x,y};
            if (day_check_facing(d,&game.town,o,-1,0) == PLACE_OK) return o;
        }
    CHECK(false);
    return (Object){0};
}

static void open_store(int date)
{
    init(date);
    CHECK(season_scene_done(d,TALK_GAMES_STORE));
    CHECK(season_place(d,&game.town,site()) && story_layout_changed(&game,FULL_OF_HEALTH));
    CHECK(season_scene_done(d,TALK_GAMES_CANS));
    if (date == FIRST) CHECK(season_scene_done(d,TALK_GAMES_OPEN));
    CHECK(day_valid(d) && games_menu_ready(d));
    click(badge);
    CHECK(game.panel == SEASON_PANEL && !game.season_menu);
    click(menu);
    CHECK(game.season_menu);
}

static void placement(void)
{
    init(START);
    season_live(&game,1,false);
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_GAMES_STORE);
    picture("greeting");
    press(KEY_ESCAPE);
    CHECK(game.panel == SEASON_PANEL && !season_menu_ready(d));
    picture("place");
    click(goal);
    CHECK(game.tool == PLACE && game.season_prop);
    press(KEY_ESCAPE);
    CHECK(game.panel == SEASON_PANEL && !game.season_menu && season_can_place(d));
    click(goal);
    game.preview = site();
    game.pinned = true;
    int coins = d->kitchen.coins;
    press(KEY_F);
    CHECK(game.preview_flipped == 0);
    press(KEY_ENTER);
    CHECK(game.panel == NO_PANEL && d->season.placed && d->kitchen.coins == coins && games_cans(d) == 16);
    click(badge);
    CHECK(!season_menu_ready(d) && hit(menu).type != ACT_SEASON_MENU);
    click(goal);
    game.message_time = 0;
    season_live(&game,1,false);
    CHECK(game.talk_scene == TALK_GAMES_CANS && game.panel == TALK_PANEL);
    press(KEY_ESCAPE);
    CHECK(game.panel == SEASON_PANEL && season_menu_ready(d));
    picture("board");
    click(menu);
    CHECK(game.season_menu && !d->games.reading.round);
}

static void all_diners(void)
{
    CHECK(outfit_earn(d,OUTFIT_TREE) && outfit_wear(d,PATRICK,OUTFIT_TREE));
    CHECK(outfit_earn(d,OUTFIT_NAVY) && outfit_wear(d,KRABS,OUTFIT_NAVY));
    int count = 0;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (!games_eater(d,who)) continue;
        if (count && !(count%5)) click(next);
        click(row(count%5));
        CHECK(game.games_panel.diner == who+1 && who != SQUILLIAM);
        for (int i = 0; i < CAN_COUNT; ++i) {
            click(can(i));
            CHECK(game.games_panel.can == i && hit(serve).type == ACT_SEASON_OPTION);
            // Compare each possible click with a single rules transaction on
            // an independent copy. Reset so the next diner gets the same shelf.
            static FirstDay before, expected;
            before = expected = *d;
            CHECK(games_eat(&expected,who,i,START,NULL));
            input(serve,1,0,0);
            CHECK(!memcmp(&before,d,sizeof before));
            input(serve,2,0,0);
            CHECK(!memcmp(&expected,d,sizeof expected));
            *d = before;
            game.message_time = 0;
        }
        if (who == PATRICK) picture("outfits");
        ++count;
    }
    CHECK(count == 24 && game.games_panel.diner == BILL+1 && !games_page(&game,1));
    CHECK(hit(next).type == ACT_BLOCK);
    picture("last");
    click(prev);
    CHECK(game.games_panel.diner == 16);
    press(KEY_LEFT);
    CHECK(game.games_panel.diner == 11);
    input(next,0,0,-1);
    CHECK(game.games_panel.diner == 16);
    press(KEY_PAGE_DOWN);
    click(row(3));
    CHECK(game.games_panel.diner == BILL+1 && game.games_panel.can == CAN_FLAKES);
    CHECK(!d->games.eaten && !d->season.count);
    // Both stock and resident are checked again at release.
    Action request = hit(serve);
    click(can(CAN_MILK));
    editor_action(&game,request);
    CHECK(!d->games.eaten);
    click(can(CAN_FLAKES));
    click(row(0));
    editor_action(&game,request);
    CHECK(!d->games.eaten);
    click(row(3));
    input(serve,1,0,0);
    d->visits[BILL] = 2;
    input(serve,2,0,0);
    CHECK(!d->games.eaten && hit(serve).type == ACT_BLOCK);
    d->visits[BILL] = 0;
    int coins = d->kitchen.coins;
    d->kitchen.coins = INT_MAX;
    click(serve);
    CHECK(!d->games.eaten && games_cans(d) == CAN_LIMIT);
    d->kitchen.coins = coins;
    input(serve,1,0,0);
    CHECK(game.pressed && game.pressed_action.type == ACT_SEASON_OPTION);
    editor_save_failed(&game,false);
    CHECK(game.panel == SAVE_ERROR_PANEL && !game.pressed);
    press(KEY_ESCAPE);
    input(serve,2,0,0);
    CHECK(game.panel == SEASON_PANEL && game.season_menu && game.games_panel.diner == BILL+1 && !d->games.eaten);
    game.message_time = 0;
    input(serve,1,0,0);
    game.local_date = FIRST;
    season_round(&game);
    input(serve,2,0,0);
    CHECK(!d->games.eaten && d->games.reading.round == 1 && !d->games.shown && !game.pressed);
    picture("introduction");
    click(serve);
    CHECK(!d->games.reading.round && d->games.shown == 1 && game.games_panel.diner == BILL+1);
    CHECK(!games_page(&game,1) && game.games_panel.can == CAN_FLAKES);
    editor_action(&game,request);
    CHECK(!d->games.eaten);
    game.dirty = false;
    int xp = d->kitchen.xp;
    Wish wish = d->wishes[BILL];
    input(serve,1,0,0);
    input(serve,3,KEY_ENTER,0);
    CHECK(game.pressed && !d->games.eaten);
    input(serve,2,0,0);
    CHECK(d->games.eaten == 1 && game.dirty && d->games.cans[CAN_FLAKES] == 4 && d->games.filling == CAN_TICKS);
    CHECK(d->kitchen.coins == coins+32 && d->kitchen.xp == xp+1 && !memcmp(&wish,&d->wishes[BILL],sizeof wish));
    CHECK(d->games.eaters[BILL].today == 10 && d->games.eaters[BILL].total == 10 && d->season.count == 10);
    CHECK(game.games_panel.diner == BILL+1 && !games_page(&game,-1) && games_page(&game,1));
    click(serve);
    CHECK(hit(serve).type == ACT_BLOCK && d->games.eaten == 1 && d->games.eaters[BILL].full == 420*SIM_HZ);
    picture("served");
}

static void empty_shelves(void)
{
    open_store(FIRST);
    click(serve);
    for (int i = 0; i < CAN_LIMIT; ++i) CHECK(games_eat(d,i,i%CAN_COUNT,FIRST,NULL));
    CHECK(!games_cans(d) && d->games.filling == CAN_TICKS);
    click(next);
    click(can(CAN_BREAD));
    CHECK(hit(serve).type == ACT_BLOCK);
    picture("empty");
    // A refill while the disabled button is held is not an order.
    input(serve,1,0,0);
    season_run(d,CAN_TICKS);
    input(serve,2,0,0);
    CHECK(games_cans(d) == 1 && d->games.eaten == CAN_LIMIT && hit(serve).type == ACT_SEASON_OPTION);
    press(KEY_KP_ENTER);
    CHECK(!games_cans(d) && d->games.eaten == CAN_LIMIT+1 && day_valid(d));
}

static void reports(void)
{
    open_store(FIRST);
    click(serve);
    // Move the fifth diner above the cut and tie fourth and fifth on both
    // columns. The later can loses. Bread is the smallest way past 5 from 0.
    for (int i = 0; i < 5; ++i) {
        click(row(i));
        click(can(i < 3 ? CAN_FLAKES : CAN_MILK));
        click(serve);
    }
    CHECK(d->games.eaten == 5 && games_line(d) == LINE_FIRST);
    GamesPlace list[RESIDENT_COUNT];
    CHECK(games_ranking(d,list) == 24 && list[5].gap == 6 && games_target(d,list[5].gap) == 7);
    game.message_time = 0;
    picture("tie");
    click(next);
    click(can(CAN_BREAD));
    picture("gap");
    click(serve);
    CHECK(d->games.eaten == 6 && !games_page(&game,-1) && games_line(d) == LINE_TODAY);
    game.message_time = 0;
    picture("cut");
    game.dirty = false;
    game.local_date = FIRST+1;
    season_round(&game);
    CHECK(game.dirty && d->games.reading.round == 2 && d->games.shown == 1);
    GamesReport fixed = d->games.reading;
    CHECK(fixed.rows[3].resident == SANDY+1 && fixed.rows[4].resident == PATRICK+1);
    picture("round");
    click(cross);
    CHECK(!game.season_menu && d->games.shown == 1);
    click(menu);
    editor_save_failed(&game,false);
    game.local_date = FIRST+2;
    season_round(&game);
    press(KEY_ESCAPE);
    CHECK(game.season_menu && d->games.round == 3 && !memcmp(&d->games.reading,&fixed,sizeof fixed));
    static uint8_t bytes[DAY_SAVE_BYTES];
    size_t n = day_encode(d,bytes);
    CHECK(n);
    init(FIRST+2);
    CHECK(day_decode(d,bytes,n) && day_town(d,&game.town));
    season_opened(&game);
    season_live(&game,SIM_HZ,false);
    CHECK(game.panel == SEASON_PANEL && game.season_menu && !memcmp(&d->games.reading,&fixed,sizeof fixed));
    picture("suspended");
    game.dirty = false;
    Action old = hit(serve);
    click(serve);
    CHECK(game.dirty && d->games.shown == 2 && d->games.reading.round == 3);
    editor_action(&game,old);
    CHECK(d->games.shown == 2 && d->games.reading.round == 3);
    picture("next");
    click(serve);
    CHECK(!games_news(d) && d->games.shown == 3);
    games_run(d,420*SIM_HZ);
    click(row(2));
    click(can(CAN_FLAKES));
    click(serve);
    CHECK(d->games.eaters[DAVE].total == 20 && d->games.eaters[DAVE].today == 10);
    click(results);
    CHECK(game.games_panel.replay.rows[2].total == 10 && game.games_panel.replay.rows[2].score == 0);
    CHECK(!games_news(d));
    click(serve);
    CHECK(!game.games_panel.replay.round && !d->games.reading.round);
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(d,WINTER_PLANT_5));
    game.local_date = FINAL;
    season_round(&game);
    CHECK(games_winner(d) == DAVE && season_can_claim(d,GAMES_TORCH) && !prize_count(d,GILDED_TORCH));
    game.message_time = 0;
    picture("pending");
    click(cross);
    picture("winner-board");
    click(menu);
    click(serve);
    click(row(1));
    click(can(CAN_BREAD));
    click(serve);
    CHECK(d->games.eaten == 8 && games_winner(d) == DAVE && games_valid(d));
    game.local_date = FINAL+1;
    season_live(&game,1,false);
    CHECK(d->season.closed && !game.season_menu);
    press(KEY_ESCAPE);
    season_live(&game,1,false);
    CHECK(d->season.over && d->season.owed[SEASON_GAMES][GAMES_TORCH] == 1);
}

static void rewards(void)
{
    open_store(START);
    for (int half = 1; half <= 2; ++half) {
        for (int i = 0; i < 204; ++i) {
            CHECK(games_eat(d,DAVE,i < 201 ? d->games.next : CAN_BREAD,START,NULL));
            CHECK(games_run(d,CAN_TICKS));
        }
        CHECK(d->season.count == half*1500-5);
        int which = half == 1 ? GAMES_ARMS : GAMES_COLISEUM;
        CHECK(!season_can_claim(d,which));
        click(row(0));
        CHECK(game.games_panel.diner == DAVE+1);
        click(can(CAN_MILK));
        click(serve);
        CHECK(d->season.count == half*1500 && season_can_claim(d,which));
        press(KEY_ESCAPE);
        CHECK(hit(gift(which)).type == ACT_SEASON_REWARD);
        game.message_time = 0;
        picture(half == 1 ? "arms" : "coliseum");
        if (half == 1) {
            static FirstDay original;
            original = *d;
            CHECK(outfit_earn(d,OUTFIT_ANCHOR));
            d->kitchen.coins = INT_MAX-449;
            click(gift(which));
            CHECK(!season_claimed(d,which) && season_coins(d,which) == 450);
            picture("wallet");
            --d->kitchen.coins;
            click(gift(which));
            CHECK(season_claimed(d,which) && d->kitchen.coins == INT_MAX);
            *d = original;
        }
        click(gift(which));
        CHECK(season_claimed(d,which) && hit(gift(which)).type != ACT_SEASON_REWARD);
        if (half == 1) {
            CHECK(outfit_owned(d,OUTFIT_ANCHOR) && outfit_wear(d,SPONGEBOB,OUTFIT_ANCHOR));
            CHECK(games_run(d,CAN_TICKS));
            click(menu);
            click(row(2));
            CHECK(game.games_panel.diner == SPONGEBOB+1);
            picture("anchor");
        }
    }
    CHECK(prizes_stored(d,COLISEUM) == 1 && !prize_count(d,GILDED_TORCH) && day_valid(d));
}

int main(int argc, char **argv)
{
    CHECK(argc == 1 || (argc == 3 && !strcmp(argv[1],"--pictures")));
    if (argc == 3) folder = argv[2];
    SetTraceLogLevel(LOG_WARNING);
    before_tower(&base);
    Town town;
    CHECK(day_town(&base,&town) && day_build(&base,&town,(Object){TOWER_HOME,12,33}));
    games_full_town(&base);
    for (int width = 640; width <= 1280; width *= 2) {
        SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
        InitWindow(width,width*9/16,"Games menu");
        if (!IsWindowReady()) return 77;
        CHECK(IsWindowHidden() && art_load(&art));
        view = viewport_fit(width,width*9/16);
        placement();
        all_diners();
        empty_shelves();
        reports();
        rewards();
        outfit_art_sync(&art,NULL);
        art_unload(&art);
        CloseWindow();
        printf("%d: store, 24 diners, 3 cans, last page, tie, gaps, saved reports, prizes\n",width);
    }
    return EXIT_SUCCESS;
}
