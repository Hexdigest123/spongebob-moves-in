/* HEX-283: the boardwalk through the player's own controls. Every purchase, job
 * and building here goes from a click or key to the live town and back from disk.
 * The last part reads the panels in a hidden window with the game's fonts.
 * Without a display CTest reports the test as skipped after all other checks. */
#include "core/boardwalk.h"
#include "core/city_internal.h"
#include "core/level.h"
#include "editor.h"
#include "render/boardwalk.h"
#include "render/scenery.h"
#include "ui/widgets.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// One frame of input at a time, without a window or device.
typedef enum { UP, PRESS, HOLD, RELEASE } Button;
static Button mouse;
static int key;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mouse == PRESS)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (mouse == PRESS || mouse == HOLD))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && mouse == RELEASE)
#define IsKeyPressed(k) ((k) == key)
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) false
#define GetMouseWheelMove() 0
#include "platform/input.c"

// Everything the panels and banners write.
typedef struct { char text[96]; Rectangle box; float size; } Line;
static Line lines[400];
static int line_count;
static void say(Font font, const char *text, Vector2 at, float size, float gap, Color tint)
{
    CHECK(line_count < 400);
    Line *l = &lines[line_count++];
    Vector2 area = MeasureTextEx(font,text,size,gap);
    snprintf(l->text,sizeof l->text,"%s",text);
    l->box = (Rectangle){at.x,at.y,area.x,area.y};
    l->size = size;
    DrawTextEx(font,text,at,size,gap,tint);
}
#define DrawTextEx say
#include "ui/widgets.c"
#include "ui/neighborhood.c"
#define inset menu_inset
#include "ui/menus.c"
#undef inset
#undef DrawTextEx

enum { ALL = 0xffff, COINS = 1000000000 };
static const char path[] = "boardwalk-play-test.town1";
static Game game;
static Art art;
static Viewport view;
static FirstDay *const day = &game.day;

/* ---- the player ------------------------------------------------------------- */

static bool same(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }

static void frame(Vector2 at, Button button)
{
    // Small windows only have whole pixels to click on.
    Vector2 pixel = {floorf(view.x+at.x*view.scale),floorf(view.y+at.y*view.scale)};
    game.pointer = viewport_pointer(view,pixel);
    mouse = button;
    editor_update(&game,&art,1.f/60);
    mouse = UP;
}

static void click(Vector2 at)
{
    for (int i = PRESS; i <= RELEASE; ++i) frame(at,(Button)i);
}

static void drag(Vector2 from, Vector2 to)
{
    frame(from,PRESS);
    for (int i = 1; i <= 8; ++i) frame((Vector2){from.x+(to.x-from.x)*i/8,from.y+(to.y-from.y)*i/8},HOLD);
    frame(to,RELEASE);
}

static void press(int k)
{
    key = k;
    editor_update(&game,&art,1.f/60);
    key = 0;
}

// Look for a control the way the pointer would find it.
enum { ANY = INT_MIN };
static bool find(ActionType type, int value, Vector2 *at)
{
    Rectangle v = view_bounds();
    for (float y = v.y+5; y < v.y+v.height; y += 10)
        for (float x = v.x+5; x < v.x+v.width; x += 10) {
            game.pointer = *at = (Vector2){x,y};
            Action a = menus(&game,&art,false);
            if (a.type == type && (value == ANY || a.value == value)) return true;
        }
    return false;
}

static bool offered(ActionType type) { return find(type,ANY,&(Vector2){0}); }

static void choose(ActionType type, int value)
{
    Vector2 at;
    CHECK(find(type,value,&at));
    click(at);
}

static Vector2 middle(Cell parcel) { return cell_screen(game.camera,parcel.x*DAY_EDGE+4,parcel.y*DAY_EDGE+4); }

// Pan the open Land panel to a parcel and click it.
static void pick(Cell parcel)
{
    game.camera.center = project(parcel.x*DAY_EDGE+4,parcel.y*DAY_EDGE+4);
    frame((Vector2){VIEW_W/2,VIEW_H/2},UP); // The view never leaves the coast.
    CHECK(in_view(middle(parcel)));
    click(middle(parcel));
    CHECK(game.panel == LAND_PANEL && game.land_selected && same(game.land_plot,parcel));
}

static void buy(Cell parcel, bool enter)
{
    CityQuote q;
    press(KEY_L);
    pick(parcel);
    CHECK(city_quote(game.city,parcel,&q) && offered(ACT_EXPAND));
    game.dirty = false;
    if (enter) press(KEY_ENTER);
    else choose(ACT_EXPAND,ANY);
    CHECK(game.panel == NO_PANEL && game.dirty && city_owned(game.city,(Cell){parcel.x*DAY_EDGE,parcel.y*DAY_EDGE}));
    CHECK(day->kitchen.coins == q.balance && !strncmp(game.message,q.first_bonus ? "First" : "81 new",5));
    Vector2 here = middle(parcel);
    CHECK(fabsf(here.x-VIEW_W/2) < 1 && fabsf(here.y-VIEW_H/2) < 1);
}

// The first Escape drops the selection, the second one the panel.
static void leave(void)
{
    press(KEY_ESCAPE);
    CHECK(game.panel == LAND_PANEL && !game.land_selected);
    press(KEY_ESCAPE);
    CHECK(game.panel == NO_PANEL);
}

static void refused(Cell parcel, LandStatus why)
{
    press(KEY_L);
    pick(parcel);
    CHECK(city_land_status(game.city,parcel) == why);
    CHECK(!offered(ACT_EXPAND) && !offered(ACT_VISIT));
    static FirstDay before;
    before = *day;
    press(KEY_ENTER);
    CHECK(game.panel == LAND_PANEL && !memcmp(&before,day,sizeof before));
    leave();
}

/* ---- towns -------------------------------------------------------------------- */

static void begin(int sectors)
{
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    day_init(day);
    CHECK(day_town(day,&game.town) && day_build(day,&game.town,(Object){PINEAPPLE,11,22}));
    if (sectors) day->sectors = sectors;
    day->kitchen.coins = COINS;
    game.city = city_import(day,11);
    CHECK(game.city && city_attach(game.city,day) && day_town(day,&game.town));
    story_camera(&game.camera);
    view = viewport_fit(VIEW_W,VIEW_H);
}

static void deal(int x, int y)
{
    CityQuote q;
    CHECK(city_quote(game.city,(Cell){x,y},&q) && city_purchase(game.city,q));
}

static void clear_site(int x, int y, int w, int h)
{
    for (int i = 0; i < w*h; ++i) {
        Cell c = {x+i%w,y+i/w};
        if (city_obstacle(game.city,c)) CHECK(city_clear(game.city,c,0));
    }
    day->outer_cleared = true;
}

// The map shows the same strip and town after a restart.
static void reload(void)
{
    static Town before;
    before = game.town;
    Boardwalk strip = city_boardwalk(game.city);
    Strip drawn = boardwalk_state(&game);
    City *loaded = NULL;
    CHECK(city_slot_save(game.city,path) && city_slot_load(&loaded,path,99) && !remove(path));
    city_free(game.city);
    game.city = loaded;
    CHECK(city_attach(loaded,day) && day_town(day,&game.town) && city_validate_layout(loaded,&game.town));
    Boardwalk again = city_boardwalk(loaded);
    CHECK(again.column == strip.column && again.owned == strip.owned && again.count == strip.count);
    CHECK(!memcmp(&drawn,&(Strip){again.column*DAY_EDGE,STRIP_DEEP+STRIP_BANK,again.owned},sizeof drawn));
    CHECK(before.count == game.town.count && !memcmp(before.paths,game.town.paths,sizeof before.paths));
}

// Everything the first 35 Passport levels bring: houses, shops and cakes.
static void neighborhood(void)
{
    begin(ALL);
    day->kitchen.xp = passport_xp(PASSPORT_LAST);
    day->harvests = 63;
    day->kitchen.stock[BURGER] = 1;
    Town *t = &game.town;
    CHECK(day_build(day,t,(Object){DAVE_HOME,20,21}) && day_deliver(day,DAVE,0,NULL));
    CHECK(day_build(day,t,(Object){BAKERY,20,9}) && day_clear(day,(Cell){26,9},0));
    const Object sites[] = {
        {JAIL,9,9}, {MOAI,10,1}, {ROCK_HOME,15,1}, {NET_STORE,12,5}, {GOO_SIGN,16,4},
        {CINEMA,23,17}, {JUDY_HOME,0,0}, {HARRY_HOME,2,0}, {TREEDOME,18,0},
        {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9},
        {PUFF_HOME,0,16}, {MUSEUM,0,20}, {CHUM_BUCKET,0,29}, {MARKET,31,0}, {FLOWER_SHOP,5,22}
    };
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(day,t,sites[i]));
    day->larry_met = 1;
    day->kelp_harvests = 4;
    day->kitchen.stock[FOOD_KELP] = 8;
    CHECK(day_build(day,t,(Object){GYM,0,25}) && day_build(day,t,(Object){KELPSHAKE,5,0}));
    CHECK(day_welcome_gene(day) && day_welcome_neptune(day) && passport_claim(day,PASSPORT_LAST,NULL));
    CHECK(city_sync_story(game.city,t) && day_housing_status(day) == HOUSING_READY && day_cake_unlocked(day));
}

/* ---- buying -------------------------------------------------------------------- */

static void sales(int width, int height)
{
    begin(0);
    view = viewport_fit(width,height);
    refused((Cell){4,1},LAND_EARLY);
    refused((Cell){5,1},LAND_WATER);
    refused((Cell){0,0},LAND_APART);
    reload();
    buy((Cell){3,1},false);
    refused((Cell){4,0},LAND_APART);

    // Section 3 touches that sand, and each of the others a section before it.
    static const int order[] = {3,2,1,4,5,6};
    unsigned owned = 0;
    for (int i = 0; i < BOARDWALK_SECTIONS; ++i) {
        const Cell at = {BOARDWALK_COLUMN,BOARDWALK_TOP+order[i]-1};
        CHECK(boardwalk_section(game.city,at) == order[i]);
        buy(at,i%2);
        owned |= 1u << (order[i]-1);
        CHECK(city_boardwalk(game.city).owned == owned && boardwalk_state(&game).owned == owned);
        if (i == 0 || i == 2 || i == 5) reload();
    }
    refused((Cell){5,0},LAND_WATER);

    // An owned section can be visited like any other land, but not bought again.
    int coins = day->kitchen.coins;
    press(KEY_L);
    pick((Cell){4,4});
    CHECK(!offered(ACT_EXPAND));
    choose(ACT_VISIT,ANY);
    CHECK(game.panel == NO_PANEL && day->kitchen.coins == coins);

    // Without enough coins the button is there, but dead.
    day->kitchen.coins = 5;
    press(KEY_L);
    pick((Cell){3,2});
    CHECK(game.land_quote.balance < 0 && !offered(ACT_EXPAND));
    press(KEY_ENTER);
    CHECK(!city_owned(game.city,(Cell){27,18}));
}

// Sand an older version sold on the strip pushes it east, one or two columns.
static void older_town(int columns)
{
    begin(ALL);
    for (int x = 4; x < 4+columns; ++x) {
        CHECK(city_extend(game.city,(Cell){x,1}));
        ++day->outer_parcels;
        day->signed_layout = game.city->expanded_save = true;
    }
    reload();
    const int column = city_boardwalk(game.city).column;
    CHECK(column == 4+columns && boardwalk_state(&game).left == column*DAY_EDGE);
    refused((Cell){column,3},LAND_APART);
    refused((Cell){column+1,1},LAND_WATER);
    buy((Cell){column,1},false);
    buy((Cell){column,2},true);
    reload();
    CHECK(city_boardwalk(game.city).column == column && city_boardwalk(game.city).owned == 0xc);
}

// A click on the map itself opens the same panel.
static void from_town(void)
{
    begin(ALL);
    deal(4,2);
    const struct { Cell cell, parcel; } spots[] = {
        {{36,10},{4,1}}, {{37,10},{4,1}}, {{45,20},{5,2}}, {{36,27},{4,3}}
    };
    for (size_t i = 0; i < sizeof spots/sizeof *spots; ++i) {
        game.camera = (TownCamera){project(37,spots[i].cell.y),ZOOM_HOME};
        frame((Vector2){VIEW_W/2,VIEW_H/2},UP);
        click(cell_screen(game.camera,spots[i].cell.x,spots[i].cell.y));
        CHECK(game.panel == LAND_PANEL && game.land_selected && same(game.land_plot,spots[i].parcel));
        leave();
    }
}

/* ---- clearing ------------------------------------------------------------------- */

static Vector2 exposed(Cell c)
{
    game.camera = (TownCamera){project(c.x,c.y),ZOOM_HOME};
    frame((Vector2){VIEW_W/2,VIEW_H/2},UP);
    SceneryHit piece, top;
    CHECK(scenery_piece(&game,&art,c,0,&piece));
    for (int i = 0; i < 49; ++i) {
        Rectangle b = piece.box;
        Vector2 p = {b.x+b.width*(1+i%7)/8,b.y+b.height*(1+i/7)/8};
        if (pick_scenery(&game,&art,p,&top) && same(top.cell,c)) return p;
    }
    CHECK(false);
    return (Vector2){0};
}

static Cell lying(Kind kind)
{
    for (int i = 0; i < STRIP_LONG*STRIP_DEEP; ++i) {
        Cell c = {BOARDWALK_COLUMN*DAY_EDGE+i%STRIP_DEEP,STRIP_TOP+i/STRIP_DEEP};
        if (city_obstacle(game.city,c) && city_root_kind(game.city,c) == (int)kind) return c;
    }
    CHECK(false);
    return (Cell){0};
}

static bool drawn(Cell c)
{
    SceneryHit pieces[CLUTTER_MAX];
    int count = boardwalk_clutter(&game,&art,view_bounds(),true,pieces);
    while (count > 0 && !same(pieces[count-1].cell,c)) --count;
    return count;
}

typedef enum { BY_CLICK, BY_BRUSH, BY_CAKE } Way;

static void clear_piece(Kind kind, Way way)
{
    Cell c = lying(kind);
    Vector2 at = exposed(c);
    if (way == BY_BRUSH) {
        press(KEY_C);
        CHECK(game.tool == CLEAR_BRUSH);
        frame(at,PRESS);
        CHECK(game.brush.count == 1 && same(game.brush.items[0].cell,c) && (Kind)game.brush.items[0].kind == kind);
        frame(at,RELEASE);
        choose(ACT_BRUSH_APPLY,ANY);
        press(KEY_ESCAPE);
    } else {
        click(at);
        CHECK(game.panel == CLEAR_PANEL && same(game.clear_cell,c) && game.clear_kind == kind);
        if (way == BY_CLICK) choose(ACT_CLEAR,ANY);
        else {
            day->jelly = CAKE_JELLY_PRICE;
            choose(ACT_CAKE_PREVIEW,ANY);
            CHECK(game.cake.preview && game.cake.area.parts[CAKE_RADIUS][CAKE_RADIUS]);
            choose(ACT_CAKE_USE,ANY);
            // Paid and cleared, but on screen until the cake lands.
            CHECK(!day->jelly && !city_obstacle(game.city,c) && drawn(c));
            game.clock.ticks += CAKE_BURST_TICKS;
            CHECK(!drawn(c));
        }
    }
    CHECK(game.panel == NO_PANEL && game.tool == BROWSE);
    if (way != BY_CAKE) {
        CHECK(day_clearing(day,c,0) >= 0 && city_obstacle(game.city,c));
        day_step(day,INT_MAX);
        choose(ACT_CLEAR_JOB,ANY); // Its star.
        CHECK(!strncmp(game.message,catalog[kind].name,strlen(catalog[kind].name)));
    }
    CHECK(!city_obstacle(game.city,c) && !scenery_piece(&game,&art,c,0,NULL));
    CHECK(city_step_cost(game.city,c) == 1);
}

static void clearing(void)
{
    for (int way = BY_CLICK; way <= BY_CAKE; ++way) {
        neighborhood();
        deal(3,-1);
        for (int y = -1; y <= 4; ++y) deal(4,y);
        for (int kind = DECK_BUCKET; kind <= DECK_STACK; ++kind) clear_piece((Kind)kind,(Way)way);
        if (way == BY_BRUSH) {
            game.camera = (TownCamera){project(40,13),ZOOM_HOME};
            press(KEY_C);
            click((Vector2){VIEW_W/2,VIEW_H/2});
            CHECK(game.panel == NO_PANEL && !game.brush.count && game.message_time > 0);
            CHECK(strstr(game.message,"crates") && strstr(game.message,"planks"));
            press(KEY_ESCAPE);
        }
        reload();
    }
}

/* ---- building -------------------------------------------------------------------- */

// Move the pointer until the preview stands on this cell.
static Vector2 aim(Cell at)
{
    game.camera = (TownCamera){project(at.x,at.y),ZOOM_HOME};
    for (int i = 0; i < 81; ++i) {
        Vector2 p = cell_screen(game.camera,at.x+i%9-3,at.y+i/9-3);
        frame(p,UP);
        if (game.over_world && same((Cell){game.preview.x,game.preview.y},at)) return p;
        game.camera = (TownCamera){project(at.x,at.y),ZOOM_HOME};
    }
    CHECK(false);
    return (Vector2){0};
}

static PlaceResult try_at(int x, int y)
{
    game.pinned = false;
    click(aim((Cell){x,y}));
    PlaceResult result = preview_result(&game);
    CHECK(game.tool == PLACE && game.pinned == (result == PLACE_OK));
    CHECK(offered(ACT_CONFIRM) == game.pinned);
    return result;
}

static void put(int x, int y)
{
    CHECK(try_at(x,y) == PLACE_OK);
    choose(ACT_CONFIRM,ANY);
    CHECK(game.tool == BROWSE);
}

static void building(void)
{
    neighborhood();
    deal(4,1);
    deal(4,2);
    const Footprint home = footprints[CIVILIAN_HOME], grill = footprints[KRUSTY_KRAB];

    // A house has to wait for the crates, then stands on planks alone. It
    // moves until half of it is on sand, and back.
    game.panel = CITY_PANEL;
    editor_action(&game,(Action){ACT_HOUSES,0});
    CHECK(game.panel == HOUSES_PANEL);
    choose(ACT_HOUSE_BUILD,ANY);
    CHECK(try_at(37,10) == PLACE_OCCUPIED); // Boxes.
    CHECK(try_at(39,8) == PLACE_OUTSIDE);   // Section 2 is still for sale.
    CHECK(try_at(44,13) == PLACE_OUTSIDE);  // Water.
    clear_site(35,9,10,18);
    put(39,13);
    CityId id = city_at(game.city,(Cell){39,13});
    CHECK(id && city_at(game.city,(Cell){38+home.w,12+home.h}) == id);
    reload();
    CHECK(city_at(game.city,(Cell){39,13}) == id);
    city_houses_away(game.city,HOUSE_BUILD,false);
    const Cell spots[] = {{35,14},{40,18}};
    for (int i = 0; i < 2; ++i) {
        story_house_select(&game,id,false);
        choose(ACT_HOUSE_MOVE,ANY);
        put(spots[i].x,spots[i].y);
        CHECK(city_at(game.city,spots[i]) == id);
        reload();
        CHECK(city_at(game.city,spots[i]) == id);
    }
    CHECK(city_ground(game.city,(Cell){35,14}) == GROUND_SAND && city_ground(game.city,(Cell){36,14}) == GROUND_PLANKS);

    // The Krusty Krab goes through the Move tool.
    const Cell shops[] = {{34,9},{38,9},{34,20}};
    for (int i = 0; i < 3; ++i) {
        Object o = game.town.objects[0];
        CHECK(o.kind == KRUSTY_KRAB);
        press(KEY_E);
        game.camera = (TownCamera){project(o.x+1,o.y+1),ZOOM_HOME};
        click(cell_screen(game.camera,o.x+1,o.y+1));
        CHECK(game.tool == PLACE && game.moving == 0);
        put(shops[i].x,shops[i].y);
        CityId shop = city_at(game.city,shops[i]);
        CHECK(shop && city_at(game.city,(Cell){shops[i].x+grill.w-1,shops[i].y+grill.h-1}) == shop);
        CHECK(!city_step_cost(game.city,(Cell){shops[i].x+grill.w-1,shops[i].y}));
        reload();
        CHECK(game.town.objects[0].x == shops[i].x && game.town.objects[0].y == shops[i].y);
    }
}

// Choose a card in the Build menu, whichever page has it.
static void order(int lot)
{
    Vector2 at;
    press(KEY_B);
    for (int page = 0; !find(ACT_LOT,lot,&at); ++page) {
        CHECK(game.panel == BUILD_PANEL && page <= GIFT_PAGE);
        if (find(ACT_BUILD_PAGE,page,&at)) click(at);
    }
    click(at);
    CHECK(game.tool == PLACE && game.moving < 0);
}

// Gardens and trees turn planks down with a reason. So does the Roads tool.
static void sand_only(void)
{
    neighborhood();
    deal(4,1);
    clear_site(33,9,12,9);
    int plot = town_at(&game.town,footprints,day->opening[3]);
    CHECK(game.town.objects[plot].kind == GARDEN);
    for (int i = -1; i <= TREE_TYPES; ++i) {
        if (i < 0) editor_action(&game,(Action){ACT_MOVE,plot});
        else order(i < TREE_TYPES ? TREE_OFFER+i : PLOT_OFFER);
        CHECK(try_at(38,13) == PLACE_PLANKS && try_at(35,13) == PLACE_OK);
        press(KEY_ESCAPE);
        CHECK(game.tool == BROWSE);
    }

    // One stroke across the shore: asphalt up to the planks, and a connection.
    press(KEY_R);
    CHECK(game.tool == ROADS);
    game.camera = (TownCamera){project(35,13),ZOOM_HOME};
    drag(cell_screen(game.camera,33,13),cell_screen(game.camera,39,13));
    CHECK(strstr(game.message,"Planks") && strlen(game.message) < sizeof game.message-1);
    for (int x = 33; x <= 39; ++x) CHECK(city_paved(game.city,(Cell){x,13}) == (x < 36));
    CHECK(landscape_path_mask(&game,(Cell){35,13}) == 5);
    press(KEY_ESCAPE);
    reload();
    CHECK(landscape_path_mask(&game,(Cell){35,13}) == 5 && !city_paved(game.city,(Cell){36,13}));
}

/* ---- residents -------------------------------------------------------------------- */

// They stroll on and off the planks and rest there, never beyond the edge.
static void strolling(void)
{
    neighborhood();
    for (int y = 0; y <= 3; ++y) deal(4,y);
    clear_site(36,0,9,36);
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 30; x < TOWN_SIZE; ++x)
            if (town_at(&game.town,footprints,(Cell){x,y}) < 0) day_clear(day,(Cell){x,y},0);
    game.walk_seed = 1357;
    story_neighbors(&game);
    static const int who[] = {SPONGEBOB,PATRICK,SQUIDWARD,SANDY,DAVE};
    for (int i = 0; i < 5; ++i) game.neighbors[who[i]] = (Cell){37+i,4+7*i};
    walk_reset(&game);
    int walked = 0, rested = 0, ashore = 0;
    for (int t = 0; t < 8*60*SIM_HZ; ++t) {
        walk_step(&game,1);
        for (int i = 0; i < 5; ++i) {
            const Walker *w = &game.walkers[who[i]];
            if (w->at_work || w->offsite) continue;
            Cell under = {(int)floorf(w->position.x+.5f),(int)floorf(w->position.y+.5f)};
            CityGround ground = city_ground(game.city,under);
            CHECK(city_step_cost(game.city,w->cell) && (ground == GROUND_SAND || ground == GROUND_PLANKS));
            // A step ends on the middle of its cell, on planks as on sand.
            if (!w->elapsed) CHECK(w->position.x == w->cell.x && w->position.y == w->cell.y);
            walked += ground == GROUND_PLANKS && w->elapsed;
            rested += ground == GROUND_PLANKS && !w->elapsed;
            ashore += ground == GROUND_SAND;
        }
    }
    CHECK(walked > 1000 && rested > 1000 && ashore > 1000);
}

// A click on a stack reaches whoever stands in front of it, but nobody behind.
static void around_a_stack(void)
{
    neighborhood();
    for (int y = 0; y <= 3; ++y) deal(4,y);
    const Cell c = lying(DECK_STACK);
    walk_reset(&game);
    Walker *w = &game.walkers[SQUIDWARD];
    for (int side = -1; side <= 1; side += 2) {
        const Cell at = {c.x+side,c.y+side};
        game.neighbors[SQUIDWARD] = w->cell = at;
        w->position = (Vector2){at.x,at.y};
        game.camera = (TownCamera){project(c.x,c.y),ZOOM_HOME};
        game.pointer = (Vector2){VIEW_W/2,VIEW_H/2-(side < 0 ? 42 : 20)};
        SceneryHit piece;
        CHECK(pick_scenery(&game,&art,game.pointer,&piece) && same(piece.cell,c));
        CHECK(CheckCollisionPointRec(game.pointer,resident_box(&game,SQUIDWARD)));
        const Action hit = menus(&game,&art,false);
        CHECK(side < 0 ? hit.type == ACT_NONE : hit.type == ACT_RESIDENT && hit.value == SQUIDWARD);
        if (side > 0) continue;
        click(game.pointer);
        CHECK(game.panel == CLEAR_PANEL && same(game.clear_cell,c));
        press(KEY_ESCAPE);
        CHECK(game.panel == NO_PANEL);
    }
}

/* ---- what it says ------------------------------------------------------------------- */

static void flat_art(void)
{
    static Color solid = {255,255,255,255};
    for (int k = 0; k < KIND_COUNT; ++k) {
        art.objects[k] = (Texture2D){.id=1,.width=40,.height=40};
        art.masks[k] = art.rear_masks[k] = (Image){&solid,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    }
}

static void read_screen(void)
{
    line_count = 0;
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    menus(&game,&art,true);
    EndMode2D();
    EndDrawing();
    Rectangle v = view_bounds();
    for (int i = 0; i < line_count; ++i) {
        Rectangle b = lines[i].box;
        CHECK(b.x >= v.x && b.y >= v.y && b.x+b.width <= v.x+v.width && b.y+b.height <= v.y+v.height);
    }
}

static const Line *line(const char *text)
{
    for (int i = 0; i < line_count; ++i)
        if (!strcmp(lines[i].text,text)) return &lines[i];
    fprintf(stderr,"Not on screen: %s\n",text);
    CHECK(false);
    return NULL;
}

// Shrunk by at most a third, and inside the panel's own frame.
static void fits(const char *text, float full)
{
    const Line *l = line(text);
    Rectangle v = view_bounds(), box = l->box;
    bool left = box.x < VIEW_W/2;
    float from = left ? v.x+18 : v.x+v.width-366;
    CHECK(l->size > full*2/3 && box.x >= from+17 && box.x+box.width <= from+348-17);
}

static void words(int width, int height)
{
    begin(0);
    view = viewport_fit(width,height);
    // The last four after buying (3,1) and section 3.
    static const struct { Cell parcel; const char *title, *state, *note; } panels[] = {
        {{4,-1},"Boardwalk  1 of 6","Buy a parcel of sand first.","The boardwalk comes after."},
        {{4,4},"Boardwalk  6 of 6","Buy a parcel of sand first.","The boardwalk comes after."},
        {{4,-2},"Parcel  4, -2","Water and its shore","are never for sale."},
        {{5,2},"Parcel  5, 2","Water and its shore","are never for sale."},
        {{3,0},"Parcel  3, 0","Choose a parcel that shares","an edge with your land."},
        {{1,1},"Parcel  1, 1","Your land   /   9 x 9 tiles","Next parcel: 10 coins"},
        {{4,-1},"Boardwalk  1 of 6","Choose a parcel that shares","an edge with your land."},
        {{4,1},"Boardwalk  3 of 6","Your land   /   9 x 9 tiles","Next parcel: 160 coins"},
        {{4,0},"Boardwalk  2 of 6","After purchase: 999999840 coins","Next parcel: 240 coins"},
        {{3,2},"Parcel  3, 2","After purchase: 999999840 coins","Next parcel: 240 coins"}
    };
    for (int i = 0; i < 10; ++i) {
        if (i == 6) {
            deal(3,1);
            deal(4,1);
            day->kitchen.coins = COINS;
        }
        game.panel = LAND_PANEL;
        game.camera = (TownCamera){project(36,13),ZOOM_MIN};
        game.pointer = middle(panels[i].parcel);
        CHECK(in_view(game.pointer));
        editor_action(&game,(Action){ACT_CITY_PICK,0});
        read_screen();
        fits(panels[i].title,32);
        fits(panels[i].state,24);
        fits(panels[i].note,23);
    }

    // The highest prices the counters can hold.
    game.land_plot = (Cell){4,0};
    CHECK(city_quote(game.city,game.land_plot,&game.land_quote));
    CityQuote *q = &game.land_quote;
    q->cost = q->next_cost = q->balance = INT_MAX;
    day->kitchen.coins = INT_MAX;
    read_screen();
    fits("Boardwalk  2 of 6",32);
    fits("After purchase: 2147483647 coins",27);
    fits("Next parcel: 2147483647 coins",23);
    fits("Buy for 2147483647 coins",32);
    q->balance = -INT_MAX;
    read_screen();
    fits("Need 2147483647 more coins",27);
    game.panel = NO_PANEL;
    game.land_selected = false;

    // The banner names what is in the way.
    clear_site(36,9,9,1);
    game.tool = PLACE;
    game.moving = -1;
    game.over_world = true;
    static const struct { Object at; const char *line; } sites[] = {
        {{BENCH,37,10},"Clear the crates and barrels here first"},
        {{BENCH,-4,10},"Clear the plants or rocks here first"},
        {{GARDEN,38,9},"Plots and trees need sand, not planks"},
        {{BENCH,36,20},"Keep the whole building on your land"}
    };
    deal(0,1);
    deal(-1,1);
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) {
        game.preview = sites[i].at;
        read_screen();
        CHECK(line(sites[i].line)->size > 25*2/3.f);
    }
    game.tool = BROWSE;
}

static bool window(int width, int height)
{
    // raylib caps a new window at the monitor's size, but not a later change.
    for (int i = 0, steady = 0; i < 200 && steady < 5; ++i) {
        bool fits = GetRenderWidth() == width && GetRenderHeight() == height;
        steady = fits ? steady+1 : 0;
        if (!fits) SetWindowSize(width,height);
        BeginDrawing();
        EndDrawing();
        WaitTime(.01);
    }
    return GetRenderWidth() == width && GetRenderHeight() == height;
}

int main(void)
{
    static const int shapes[][2] = {{VIEW_W,VIEW_H},{640,360},{2560,1080},{1024,768}};
    remove(path); // A failed run may have left it behind.
    flat_art();
    for (int i = 0; i < 4; ++i) sales(shapes[i][0],shapes[i][1]);
    older_town(1);
    older_town(2);
    from_town();
    clearing();
    building();
    sand_only();
    strolling();
    around_a_stack();

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Boardwalk");
    if (!IsWindowReady()) {
        city_free(game.city);
        fprintf(stderr,"No display: skipped the checks that read the panels\n");
        return 77;
    }
    art = (Art){0};
    CHECK(art_load(&art));
    for (int i = 0; i < 4; ++i) {
        CHECK(window(shapes[i][0],shapes[i][1]));
        words(shapes[i][0],shapes[i][1]);
    }
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return EXIT_SUCCESS;
}
