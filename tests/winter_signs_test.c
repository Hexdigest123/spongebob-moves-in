/* HEX-285 / HEX-792: a holiday timer, then a passing meal wish, on the
 * market countdown. Use the real HUD, art and release gesture. No mixer. */
#include "core/day_codec.h"
#include "core/level.h"
#include "core/outfits.h"
#include "editor.h"
#include "ui/sites.h"
#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { UP, PRESS, HOLD, RELEASE };
static int mouse, key;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mouse == PRESS)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (mouse == PRESS || mouse == HOLD))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && mouse == RELEASE)
#define IsKeyPressed(k) ((k) == key)
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) false
#define GetMouseWheelMove() 0
#include "platform/input.c"

static Game game;
static FirstDay *const day = &game.day;
static Art art;
static Viewport view;
static const int lots[] = {MARKET_LOT,CHUM_LOT};
#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr,"%s:%d: %s (tick %llu zoom %d panel %d: %s)\n",__FILE__,__LINE__,#x, \
            (unsigned long long)game.clock.ticks,game.camera.zoom,game.panel,game.message); \
    exit(EXIT_FAILURE); } } while (0)

static void frame(Vector2 p, int button)
{
    game.pointer = viewport_pointer(view,(Vector2){roundf(view.x+p.x*view.scale),roundf(view.y+p.y*view.scale)});
    mouse = button;
    editor_update(&game,&art,1.f/60);
    mouse = UP;
}

static void click(Vector2 p)
{
    frame(p,PRESS);
    frame(p,HOLD);
    frame(p,RELEASE);
}

static void close_panel(void)
{
    key = KEY_ESCAPE;
    editor_update(&game,&art,1.f/60);
    key = 0;
    CHECK(game.panel == NO_PANEL);
}

static Vector2 control(ActionType type, int value)
{
    for (int y = 16; y < VIEW_H; y += 24)
        for (int x = 16; x < VIEW_W; x += 24) {
            game.pointer = (Vector2){x,y};
            Action a = menus(&game,&art,false);
            if (a.type == type && a.value == value) return game.pointer;
        }
    fprintf(stderr,"Missing action %d for %d\n",type,value);
    CHECK(false);
    return (Vector2){0};
}

static void camera(int zoom)
{
    game.camera = (TownCamera){project(19,20),zoom};
    game.camera.center.y -= 52;
}

static void advance(int ticks)
{
    while (ticks--) {
        ++game.clock.ticks;
        if (game.message_time > 0) game.message_time -= 1.f/SIM_HZ;
        mood_step(&game,1);
        season_live(&game,1,false);
        animate_steps(&game,1);
        day_wish_step(day,1);
        city_street_step(game.city,1,game.fast);
        day_advance_meal(day,1,game.fast,0);
        companion_step(&game,1);
        story_build_step(&game,production_ticks(1,game.fast));
        encounter_step(&game,1);
        story_outfits(&game);
    }
}

static void attach(City *city)
{
    game.city = city;
    CHECK(city && city_attach(city,day) && day_town(day,&game.town));
    game.mode = STORY;
    game.bubbles = false;
    game.walk_seed = 1357;
    game.local_date = 20261223;
    game.outfits_seen = day->outfits;
    story_neighbors(&game);
    season_opened(&game);
    camera(ZOOM_HOME);
}

static void reload(void)
{
    const char *path = "winter-signs-test.town1";
    City *copy = NULL;
    int market = day->construction[MARKET_LOT], chum = day->construction[CHUM_LOT];
    CHECK(city_slot_save(game.city,path));
    CHECK(city_slot_load(&copy,path,11) && !remove(path));
    city_free(game.city);
    game_init(&game);
    attach(copy);
    CHECK(day->construction[MARKET_LOT] == market && day->construction[CHUM_LOT] == chum);
}

static void street(bool tree)
{
    city_free(game.city);
    game_init(&game);
    day_init(day);
    day->sectors = 0xffff;
    day->random = 111;
    day->kitchen.coins = 200000;
    day->kitchen.xp = passport_xp(18);
    day->jelly = 80;
    Town starter;
    starter_town(&starter);
    CHECK(day_town(day,&game.town) && day_build(day,&game.town,(Object){PINEAPPLE,11,22}));
    for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i) {
        int x = i%TOWN_SIZE, y = i/TOWN_SIZE;
        if (game.town.paths[y][x] != starter.paths[y][x]) day->paving[i/8] ^= 1u<<(i%8);
    }
    day->lots[PINEAPPLE_LOT] = (Cell){17,18};
    Cell opening[] = {{22,11},{30,18},{8,26},{12,26},{12,27},{13,27}};
    memcpy(day->opening,opening,sizeof opening);
    CHECK(day_town(day,&game.town));
    day->harvests = 63;
    day->kitchen.stock[BURGER] = 4;
    CHECK(day_build(day,&game.town,(Object){DAVE_HOME,14,14}) && day_deliver(day,DAVE,0,NULL));
    CHECK(day_build(day,&game.town,(Object){BAKERY,9,12}) && day_clear(day,(Cell){26,9},0));
    Object places[] = {{ROCK_HOME,9,18},{MOAI,13,18},{NET_STORE,22,6},{STREET_LIGHT,12,20},
                       {STREET_LIGHT,21,17},{STREET_LIGHT,16,22},{STREET_LIGHT,26,15},
                       {STREET_LIGHT,26,22},{SIGN,18,27}};
    for (size_t i = 0; i < sizeof places/sizeof *places; ++i)
        CHECK(day_build(day,&game.town,places[i]));
    if (tree) {
        outfit_earn(day,OUTFIT_TREE);
        CHECK(outfit_wear(day,PATRICK,OUTFIT_TREE));
    }
    outfits_step(day);
    attach(city_import(day,11));
    game.neighbors[PATRICK] = (Cell){24,22};
    walk_reset(&game);
    season_told(day);
    CHECK(season_task_start(day,0) && season_run(day,120*SIM_HZ));
    CHECK(season_task_claim(day,SPONGEBOB,NULL));
    season_told(day);
    game.outfits_seen = day->outfits;
    CHECK(day_valid(day) && season_task_open(day,1));
    CHECK(city_begin_build(game.city,day,&game.town,(Object){MARKET,22,17},1));
    CHECK(story_layout_changed(&game,MARKET));
    advance(6);
    CHECK(city_begin_build(game.city,day,&game.town,(Object){CHUM_BUCKET,15,23},1));
    CHECK(story_layout_changed(&game,CHUM_BUCKET) && !city_work_slots(game.city,day));
}

// Independently aim at the stripes and digits, not at a layout candidate.
static Vector2 sign_center(int lot)
{
    int i = day_lot_index(day,lot);
    CHECK(i >= 0 && i < game.town.count);
    Object o = game.town.objects[i];
    Rectangle b = object_box(&game,&art,o,game.town.flipped[i]);
    float scale = .72f+.28f*zoom_scale(game.camera.zoom);
    Vector2 p = {b.x+b.width/2,b.y+b.height*catalog[o.kind].anchor+.18f*b.width-29*scale};
    CHECK(pick_object(&game,&art,p) == i);
    return p;
}

static void open_site(int lot, bool stripe)
{
    Vector2 p = sign_center(lot);
    if (stripe) p.y -= 19*(.72f+.28f*zoom_scale(game.camera.zoom));
    click(p);
    CHECK(game.panel == CONSTRUCTION_PANEL && game.construction_lot == lot);
}

static void signs(void)
{
    for (int i = 0; i < 2; ++i)
        for (int stripe = 0; stripe <= 1; ++stripe) {
            open_site(lots[i],stripe);
            close_panel();
        }
}

// Compare the painted countdowns before and after the HUD in the same frame.
static void exposed(Vector2 pointer)
{
    uint8_t before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    size_t n = day_encode(day,before);
    CHECK(n && game.panel == NO_PANEL);
    game.pointer = pointer;
    game.hovered = -1;
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    draw_town(&game,&art);
    rlDrawRenderBatchActive();
    Image a = LoadImageFromScreen();
    Action hit = menus(&game,&art,true);
    EndMode2D();
    Image b = LoadImageFromScreen();
    EndDrawing();
    Action probe = menus(&game,&art,false);
    CHECK(hit.type == probe.type && hit.value == probe.value);
    CHECK(a.data && b.data && a.width == view.width && b.height == view.height);
    CHECK(day_encode(day,after) == n && !memcmp(before,after,n));
    float s = (.72f+.28f*zoom_scale(game.camera.zoom))*view.scale;
    for (int i = 0; i < 2; ++i) {
        Vector2 p = sign_center(lots[i]);
        int cx = roundf(view.x+view.scale*p.x), cy = roundf(view.y+view.scale*p.y);
        // The fixed tray and Pantry touch the outer trim at 2x.
        for (int y = cy-24*s; y <= cy+10*s; ++y)
            for (int x = cx-38*s; x <= cx+38*s; ++x)
                CHECK(ColorToInt(GetImageColor(a,x,y)) == ColorToInt(GetImageColor(b,x,y)));
    }
    UnloadImage(a);
    UnloadImage(b);
}

static void holiday(bool tree)
{
    street(tree);
    click(control(ACT_SEASON,0));
    click(control(ACT_SEASON_START,1));
    close_panel();
    advance(2);
    CHECK(heading_home(&game,PATRICK) && day_job(day,PATRICK).ticks == 360*SIM_HZ-2);
    Vector2 market = sign_center(MARKET_LOT);
    CHECK(fabsf(market.x-848) < .1f && fabsf(market.y-454.32f) < .1f);
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        camera(z);
        Vector2 timer = control(ACT_SEASON,PATRICK);
        exposed(timer);
        signs();
        click(timer);
        CHECK(game.panel == SEASON_PANEL);
        close_panel();
    }
    camera(ZOOM_HOME);
    Vector2 end = {market.x+85,market.y-37}, old = game.camera.center;
    frame(market,PRESS);
    frame(end,HOLD);
    CHECK(game.panning);
    frame(end,RELEASE);
    CHECK(!game.pressed && game.camera.center.x != old.x && game.panel == NO_PANEL);
    signs();
    game.sky_ticks = 745*SIM_HZ;
    game.local_date = 20261224;
    advance(1);
    exposed(control(ACT_SEASON,PATRICK));
    reload();
    CHECK(day_job(day,PATRICK).ticks == 360*SIM_HZ-3);
    signs();
    // Let the six-minute job finish independently so both shorter sites
    // are still occupied when we click the reward.
    CHECK(season_run(day,day_job(day,PATRICK).ticks));
    day->rent = 0;
    Vector2 reward = control(ACT_SEASON_CLAIM,PATRICK);
    exposed(reward);
    signs();
    int coins = day->kitchen.coins;
    click(reward);
    CHECK(!season_task(day,PATRICK) && day->kitchen.coins == coins+70);
    season_told(day); // Skip the next goal's dialogue during the walk to work.
    click(control(ACT_RENT,PINEAPPLE_LOT));
    CHECK(day->rent > 0 && day->kitchen.coins == coins+80);
    advance(60);
    if (game.panel != NO_PANEL) close_panel();
    open_site(MARKET_LOT,false);
    click(control(ACT_BUILDER,MARKET_LOT));
    CHECK(day->builder == -(MARKET_LOT+1));
    signs();
    for (int i = 0; i < 1000 && day->builder < 0; ++i) advance(1);
    CHECK(day->builder == MARKET_LOT+1);
    int left = day->construction[MARKET_LOT], other = day->construction[CHUM_LOT];
    advance(1);
    CHECK(day->construction[MARKET_LOT] == left-2 && day->construction[CHUM_LOT] == other-1);
    reload();
    CHECK(day->builder == MARKET_LOT+1);
    signs();
    open_site(MARKET_LOT,true);
    click(control(ACT_BUILDER,MARKET_LOT));
    CHECK(!day->builder);
    game.local_date = 20270107;
    advance(1);
    CHECK(!season_running(day));
    signs();
}

static void meal(void)
{
    street(false);
    Ui ui = {.game=&game,.art=&art};
    Vector2 last[ZOOM_MAX+1] = {0};
    while (game.clock.ticks < 179) {
        advance(1);
        for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
            camera(z);
            SiteLayout sites = site_layout(&ui);
            Rectangle cloud, gift;
            street_clouds(&game,&sites,PATRICK,&cloud,&gift);
            CHECK(sites.count == 2 && cloud.width && !gift.width);
            for (int i = 0; i < 2; ++i) CHECK(!CheckCollisionRecs(cloud,sites.signs[i]));
            if (last[z].x) CHECK(hypotf(cloud.x-last[z].x,cloud.y-last[z].y) < 20);
            last[z] = (Vector2){cloud.x,cloud.y};
            free_home_view(sites.roofs);
        }
    }
    camera(ZOOM_HOME);
    CHECK(CheckCollisionPointRec(sign_center(MARKET_LOT),meal_cloud_box(&game,PATRICK)));
    Vector2 target = {last[ZOOM_HOME].x+43,last[ZOOM_HOME].y+30};
    exposed(target);
    signs();
    click(target);
    CHECK(game.focus_left > 0 && game.focus_who == PATRICK);
    story_deselect(&game);
    int food = day->wishes[PATRICK].food, stock = day->kitchen.stock[food];
    CHECK(stock > 0);
    frame(meal_center(&game,food),PRESS);
    CHECK(game.drag_food == food);
    frame(target,HOLD);
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == ACT_RESIDENT && hit.value == PATRICK);
    frame(target,RELEASE);
    CHECK(game.drag_food < 0 && game.meals[PATRICK].left && day->kitchen.stock[food] == stock-1);
    signs();
}

static int check_window(int width, int height, bool tree)
{
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(width,height,"Winter construction signs");
    if (!IsWindowReady()) return 77;
    CHECK(IsWindowHidden() && art_load(&art));
    view = viewport_fit(width,height);
    holiday(tree);
    meal();
    city_free(game.city);
    game.city = NULL;
    art_unload(&art);
    art = (Art){0};
    CloseWindow();
    return EXIT_SUCCESS;
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    int status = check_window(VIEW_W,VIEW_H,false);
    return status ? status : check_window(VIEW_W/2,VIEW_H/2,true);
}
