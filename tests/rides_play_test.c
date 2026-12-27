/* HEX-301: the Glove World rides through the player's own controls, from the shop to
 * a visitor's pay, with a restart in every phase. The last two parts need a hidden
 * window. One reads the screens, the other lets the game's own loop run, at 20x and
 * with time away. Without a display CTest reports the test as skipped after all
 * other checks. */
#include "platform/wall_clock.h"
#include "core/boardwalk.h"
#include "core/city_internal.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "core/quests.h"
#include "editor.h"
#include "platform/intro.h"
#include "platform/mixer.h"
#include "platform/storage.h"
#include "render/boardwalk.h"
#include "render/homes.h"
#include "render/outfit_art.h"
#include "render/rides.h"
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

// Everything the panels, banners and timers write.
typedef struct { char text[128]; Rectangle box; float size; } Line;
static Line lines[600];
static int line_count;
static void say(Font font, const char *text, Vector2 at, float size, float gap, Color tint)
{
    // The strokes of an outline come first, a few pixels off.
    Line *l = &lines[line_count ? line_count-1 : 0];
    if (!line_count || strcmp(l->text,text) || fabsf(l->box.x-at.x) > 5 || fabsf(l->box.y-at.y) > 6) {
        CHECK(line_count < 600);
        l = &lines[line_count++];
    }
    Vector2 area = MeasureTextEx(font,text,size,gap);
    snprintf(l->text,sizeof l->text,"%s",text);
    l->box = (Rectangle){at.x,at.y,area.x,area.y};
    l->size = size;
    DrawTextEx(font,text,at,size,gap,tint);
}
#define DrawTextEx say
#include "ui/widgets.c"
#include "ui/activities.c"
#include "ui/neighborhood.c"
#define caption ride_caption
#include "ui/rides.c"
#undef caption
#define inset menu_inset
#include "ui/menus.c"
#undef inset
#undef DrawTextEx

enum { ALL = 0xffff, COINS = 1000000, ANY = INT_MIN };
static const char path[] = "rides-play-test.town1";
static Game game;
static Art art;
static Viewport view;
static FirstDay *const day = &game.day;

// As in prizes_test: these two kinds are fixtures, not a new event.
const bool prize_kinds[MAX_KINDS] = {[BENCH]=true,[MAILBOX]=true};

/* ---- the player ------------------------------------------------------------- */

// Small windows only have whole pixels to click on.
static Vector2 pixel(Vector2 at)
{
    return viewport_pointer(view,(Vector2){floorf(view.x+at.x*view.scale),floorf(view.y+at.y*view.scale)});
}

static void frame(Vector2 at, Button button)
{
    game.pointer = pixel(at);
    mouse = button;
    editor_update(&game,&art,1.f/60);
    mouse = UP;
}

static void click(Vector2 at)
{
    for (int i = PRESS; i <= RELEASE; ++i) frame(at,(Button)i);
}

static void press(int k)
{
    key = k;
    editor_update(&game,&art,1.f/60);
    key = 0;
}

// Look for a control the way the pointer would find it.
static bool find_in(Game *g, const Art *a, ActionType type, int value, Vector2 *at)
{
    Rectangle v = view_bounds();
    for (float y = v.y+5; y < v.y+v.height; y += 10)
        for (float x = v.x+5; x < v.x+v.width; x += 10) {
            g->pointer = *at = pixel((Vector2){x,y});
            Action hit = menus(g,a,false);
            if (hit.type == type && (value == ANY || hit.value == value)) return true;
        }
    return false;
}

static bool offered(ActionType type, int value) { return find_in(&game,&art,type,value,&(Vector2){0}); }

static void choose_button(ActionType type, int value)
{
    Vector2 p;
    if (!find_in(&game,&art,type,value,&p)) {
        fprintf(stderr,"No button for action %d (%d) in panel %d, page %d\n",type,value,game.panel,game.build_page);
        CHECK(false);
    }
    click(p);
}

static bool says(const char *text) { return game.message_time > 0 && strstr(game.message,text); }

/* ---- towns -------------------------------------------------------------------- */

static const Ride *ride(RideKind kind) { return city_ride_kind(game.city,kind); }
static CityId at(Cell c) { return city_at(game.city,c); }
static bool same(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }

static void deal(int section)
{
    CityQuote q;
    CHECK(city_quote(game.city,(Cell){BOARDWALK_COLUMN,BOARDWALK_TOP+section-1},&q) && q.section == section);
    CHECK(city_purchase(game.city,q));
}

// Leaves so many pieces lying there.
static void clean(int section, int keep)
{
    for (int i = 0; i < CITY_CELLS; ++i) {
        Cell c = {BOARDWALK_COLUMN*DAY_EDGE+i%DAY_EDGE,(BOARDWALK_TOP+section-1)*DAY_EDGE+i/DAY_EDGE};
        if (city_obstacle(game.city,c) && keep-- <= 0) CHECK(city_clear(game.city,c,0));
    }
    day->outer_cleared = true;
}

// The later households haven't moved in. With the pier, sections 2 and 3
// are finished, 4 isn't and 5 is for sale.
static void neighborhood(bool pier)
{
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    day_init(day);
    Town *t = &game.town;
    CHECK(day_town(day,t) && day_build(day,t,(Object){PINEAPPLE,11,22}));
    day->sectors = ALL;
    day->kitchen.coins = COINS;
    game.city = city_import(day,11);
    CHECK(game.city && city_attach(game.city,day) && day_town(day,t));
    day->kitchen.xp = passport_xp(PASSPORT_LAST);
    day->harvests = 63;
    day->kitchen.stock[BURGER] = 1;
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
    day->pearl_line = day->police_welcome = day->workshop_welcome = 0; // Everybody has said hello.
    day->newcomer_line[0] = LINES_DONE; // Bill visits when the Bakery opens.
    day->kelp_harvests = 4;
    day->kitchen.stock[FOOD_KELP] = 8;
    CHECK(day_build(day,t,(Object){GYM,0,25}) && day_build(day,t,(Object){KELPSHAKE,5,0}));
    CHECK(day_welcome_gene(day) && day_welcome_neptune(day) && passport_claim(day,PASSPORT_LAST,NULL));
    CHECK(city_sync_story(game.city,t) && day_housing_status(day) == HOUSING_READY);
    for (int section = 2; pier && section <= 4; ++section) deal(section);
    for (int section = 2; pier && section <= 3; ++section) clean(section,0);
    story_neighbors(&game);
    story_camera(&game.camera);
    view = viewport_fit(VIEW_W,VIEW_H);
}

// The same rides after a restart. Whoever is on the way starts over from home.
static void reload(void)
{
    const size_t count = city_ride_count(game.city);
    Ride before[RIDE_KINDS];
    for (size_t i = 0; i < count; ++i) before[i] = *city_ride(game.city,i);
    City *loaded = NULL;
    CHECK(city_slot_save(game.city,path) && city_slot_load(&loaded,path,99) && !remove(path));
    city_free(game.city);
    game.city = loaded;
    CHECK(city_attach(loaded,day) && day_town(day,&game.town) && city_validate_layout(loaded,&game.town));
    CHECK(city_ride_count(loaded) == count);
    for (size_t i = 0; i < count; ++i) {
        const Ride *r = city_ride(loaded,i);
        CHECK(r->id == before[i].id && r->kind == before[i].kind && same(r->at,before[i].at) && r->facing == before[i].facing);
        CHECK(r->phase == before[i].phase && r->visitor == before[i].visitor && r->ticks == before[i].ticks);
    }
    story_neighbors(&game);
}

/* ---- buying ---------------------------------------------------------------------- */

static void rides_page(void)
{
    press(KEY_B);
    CHECK(game.panel == BUILD_PANEL);
    if (game.build_page != RIDES_PAGE) {
        if (game.build_page != 1) choose_button(ACT_BUILD_PAGE,1);
        choose_button(ACT_BUILD_PAGE,RIDES_PAGE);
    }
    CHECK(game.panel == BUILD_PANEL && game.build_page == RIDES_PAGE);
}

static void close_all(void)
{
    for (int i = 0; i < 4 && (game.panel != NO_PANEL || game.tool != BROWSE); ++i) press(KEY_ESCAPE);
    CHECK(game.panel == NO_PANEL && game.tool == BROWSE);
}

// Without a finished section and the coins there is nothing to press.
static void shop(void)
{
    neighborhood(false);
    rides_page();
    CHECK(!offered(ACT_RIDE_BUY,ANY));
    close_all();
    deal(3);
    for (int left = 2; left >= 0; --left) {
        clean(3,left);
        CHECK(boardwalk_left(game.city,3) == left);
        rides_page();
        for (int kind = 0; kind < RIDE_KINDS; ++kind) CHECK(offered(ACT_RIDE_BUY,kind) == !left);
        CHECK(!offered(ACT_RIDE_FIND,ANY) && !offered(ACT_RIDE_MOVE,ANY));
        close_all();
    }
    const int wallets[] = {0,WHEEL_PRICE-1,WHEEL_PRICE,COASTER_PRICE-1,COASTER_PRICE};
    for (int i = 0; i < 5; ++i) {
        const int coins = day->kitchen.coins = wallets[i];
        rides_page();
        for (int kind = 0; kind < RIDE_KINDS; ++kind) CHECK(offered(ACT_RIDE_BUY,kind) == (coins >= ride_price(kind)));
        // Not even for whoever finds a way around the button.
        for (int kind = 0; kind < RIDE_KINDS; ++kind) {
            if (coins >= ride_price(kind)) continue;
            editor_action(&game,(Action){ACT_RIDE_BUY,kind});
            CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
        }
        close_all();
    }
    editor_action(&game,(Action){ACT_RIDE_BUY,FERRIS_WHEEL}); // Without the menu.
    CHECK(game.tool == BROWSE);

    // Escape goes back to the page, and costs nothing.
    rides_page();
    choose_button(ACT_RIDE_BUY,ROLLERCOASTER);
    CHECK(placing_ride(&game) && game.ride_kind == ROLLERCOASTER && !game.pinned);
    const Cell middle = screen_cell(game.camera,(Vector2){VIEW_W/2,VIEW_H/2});
    CHECK(boardwalk_section(game.city,city_parcel(middle)) == 3); // Right where it can go.
    press(KEY_ESCAPE);
    CHECK(game.panel == BUILD_PANEL && game.build_page == RIDES_PAGE && game.tool == BROWSE);
    CHECK(day->kitchen.coins == COASTER_PRICE && !city_ride_count(game.city));
    close_all();
}

// Move the pointer to where the preview stands on this cell.
static Vector2 aim(Cell cell)
{
    const Footprint f = placing_ride(&game) ? ride_size(game.ride_kind,game.preview_flipped) :
                                              oriented(footprints[game.preview.kind],game.preview_flipped);
    Vector2 p = {VIEW_W/2,VIEW_H/2};
    game.camera = (TownCamera){project(cell.x,cell.y),ZOOM_HOME};
    frame(p,UP); // The view stops near the coast.
    p = cell_screen(game.camera,cell.x+(f.w-1)*.5f,cell.y+(f.h-1)*.5f);
    frame(p,UP);
    CHECK(game.over_world && same((Cell){game.preview.x,game.preview.y},cell));
    return p;
}

static PlaceResult try_at(int x, int y)
{
    game.pinned = false;
    click(aim((Cell){x,y}));
    const PlaceResult result = preview_result(&game);
    CHECK(game.tool == PLACE && game.pinned == (result == PLACE_OK) && offered(ACT_CONFIRM,ANY) == game.pinned);
    return result;
}

static void refused(int x, int y, PlaceResult why)
{
    static FirstDay before;
    before = *day;
    const size_t count = city_ride_count(game.city);
    CHECK(try_at(x,y) == why);
    press(KEY_ENTER);
    CHECK(says("Choose a free spot on a finished boardwalk section.") && placing_ride(&game));
    editor_action(&game,(Action){ACT_CONFIRM,(int)game.ride_kind+1});
    CHECK(placing_ride(&game) && city_ride_count(game.city) == count && !memcmp(&before,day,sizeof before));
}

static void confirm(bool enter)
{
    CHECK(game.pinned && preview_result(&game) == PLACE_OK);
    game.dirty = false;
    // A click on the button of another preview, a moment too late.
    editor_action(&game,(Action){ACT_CONFIRM,(int)game.ride_kind+2});
    CHECK(placing_ride(&game));
    if (enter) press(KEY_ENTER);
    else choose_button(ACT_CONFIRM,ANY);
    CHECK(game.tool == BROWSE && game.panel == NO_PANEL && !game.pinned && game.dirty);
}

static void stands(RideKind kind, int x, int y, int facing)
{
    const Ride *r = ride(kind);
    const Footprint f = ride_size(kind,facing);
    CHECK(r && same(r->at,(Cell){x,y}) && r->facing == facing);
    CHECK(at((Cell){x,y}) == r->id && at((Cell){x+f.w-1,y+f.h-1}) == r->id && at((Cell){x+f.w,y}) != r->id);
}

static void buying(int width, int height)
{
    neighborhood(true);
    view = viewport_fit(width,height);
    rides_page();
    choose_button(ACT_RIDE_BUY,FERRIS_WHEEL);
    refused(30,13,PLACE_BOARDWALK); // Sand.
    refused(35,13,PLACE_BOARDWALK); // Half of it on planks.
    refused(44,13,PLACE_BOARDWALK); // Half of it over the water.
    refused(43,13,PLACE_GATE);      // Only its doorstep.
    refused(38,16,PLACE_DEBRIS);    // One row into section 4.
    refused(38,28,PLACE_FOR_SALE);
    CHECK(try_at(38,10) == PLACE_OK);
    for (int turn = 1; turn <= 3; ++turn) {
        if (width == VIEW_W) press(KEY_F);
        else choose_button(ACT_FLIP,ANY);
        CHECK(game.preview_flipped == turn%2 && game.pinned && same((Cell){game.preview.x,game.preview.y},(Cell){38,10}));
    }
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    confirm(width == VIEW_W);
    CHECK(says("Ferris Wheel is open!") && day->kitchen.coins == coins-WHEEL_PRICE && day->kitchen.xp == xp+1);
    stands(FERRIS_WHEEL,38,10,1);
    reload();
    stands(FERRIS_WHEEL,38,10,1);

    // The coaster has writing on it and only one side to show.
    rides_page();
    CHECK(!offered(ACT_RIDE_BUY,FERRIS_WHEEL));
    choose_button(ACT_RIDE_BUY,ROLLERCOASTER);
    CHECK(!offered(ACT_FLIP,ANY));
    refused(36,7,PLACE_OCCUPIED);
    refused(39,12,PLACE_GATE); // On the wheel's doorstep.
    refused(40,5,PLACE_GATE);
    CHECK(try_at(37,3) == PLACE_OK);
    press(KEY_F);
    CHECK(!game.preview_flipped && game.pinned);
    coins = day->kitchen.coins;
    confirm(width != VIEW_W);
    CHECK(says("Fiery Fist O' Pain is open!") && day->kitchen.coins == coins-COASTER_PRICE && day->kitchen.xp == xp+2);
    stands(ROLLERCOASTER,37,3,0);
    reload();
    rides_page();
    CHECK(!offered(ACT_RIDE_BUY,ANY)); // One of each per town.
    for (int kind = 0; kind < RIDE_KINDS; ++kind) {
        editor_action(&game,(Action){ACT_RIDE_BUY,kind});
        CHECK(game.tool == BROWSE && offered(ACT_RIDE_FIND,kind) && offered(ACT_RIDE_MOVE,kind));
    }
    close_all();
}

/* ---- in town --------------------------------------------------------------------- */

static void fairground(void)
{
    neighborhood(true);
    CHECK(city_ride_buy(game.city,&game.town,FERRIS_WHEEL,(Cell){38,10},0));
    CHECK(city_ride_buy(game.city,&game.town,ROLLERCOASTER,(Cell){36,3},0));
    CHECK(story_layout_changed(&game,-1));
}

// A spot to click a ride on, with neither a person nor a timer in front of it.
static Vector2 front(Game *g, const Art *a, RideKind kind)
{
    const Ride *r = city_ride_kind(g->city,kind);
    const Vector2 foot = ride_ground(g,r);
    const float zoom = zoom_scale(g->camera.zoom);
    const int height = kind == ROLLERCOASTER ? 60 : 40; // Above the neighboring wheel's timer.
    for (int i = 0; i < 40; ++i) {
        g->pointer = pixel((Vector2){foot.x+(i%5-2)*20*zoom,foot.y-(height+20*(i/5))*zoom});
        if (pick_house(g,a,g->pointer,NULL) == r->id && menus(g,a,false).type == ACT_NONE) return g->pointer;
    }
    CHECK(false);
    return (Vector2){0};
}

static void go_to(RideKind kind)
{
    game.camera.zoom = ZOOM_HOME;
    ride_center(&game,ride(kind));
}

static void open(RideKind kind)
{
    go_to(kind);
    click(front(&game,&art,kind));
    CHECK(game.panel == RIDE_PANEL && game.ride_kind == kind && game.ride_visitor == -1);
}

static void simulate(int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        game.lagoon_delay = INT_MAX; // Nobody leaves for the beach in between.
        walk_step(&game,1);
        city_rides_step(game.city,1,game.fast);
        ++game.clock.ticks;
    }
}

static void send(RideKind kind, int who)
{
    open(kind);
    choose_button(ACT_RIDE_VISITOR,who);
    choose_button(ACT_RIDE_START,who);
    CHECK(game.panel == NO_PANEL && ride(kind)->phase == RIDE_COMING && ride(kind)->visitor == who);
}

static void arrive(RideKind kind)
{
    for (int t = 0; ride(kind)->phase == RIDE_COMING; ++t) {
        CHECK(t < 5*60*SIM_HZ);
        simulate(1);
    }
    CHECK(ride(kind)->phase == RIDE_ABOARD);
}

typedef enum { BY_PANEL, BY_TOOL, BY_KEY, BY_CARD, WAYS } Way;

// Pick a ride up. False if there is nothing to press.
static bool grab(RideKind kind, Way way)
{
    go_to(kind);
    if (way == BY_PANEL) {
        open(kind);
        if (!offered(ACT_RIDE_MOVE,kind)) return false;
        choose_button(ACT_RIDE_MOVE,kind);
    } else if (way == BY_TOOL) {
        press(KEY_E);
        CHECK(game.tool == RELOCATE);
        const Cell c = ride(kind)->at; // Its lot counts here, too.
        click(cell_screen(game.camera,c.x+1,c.y+1));
    } else if (way == BY_KEY) {
        frame(front(&game,&art,kind),UP);
        CHECK(game.house_hover == ride(kind)->id);
        press(KEY_F);
    } else {
        rides_page();
        if (!offered(ACT_RIDE_MOVE,kind)) return false;
        choose_button(ACT_RIDE_MOVE,kind);
    }
    return true;
}

static void moving(void)
{
    fairground();
    static const struct { int x, y; } spots[RIDE_KINDS][WAYS] = {
        {{36,14},{40,12},{42,10},{38,10}}, {{36,1},{39,2},{0,0},{38,3}}
    };
    for (int kind = 0; kind < RIDE_KINDS; ++kind)
        for (int way = 0; way < WAYS; ++way) {
            const Ride old = *ride(kind);
            if (way == BY_KEY && kind == ROLLERCOASTER) {
                CHECK(grab(kind,way) && game.tool == BROWSE && game.panel == NO_PANEL); // Nothing to mirror.
                continue;
            }
            static FirstDay before;
            before = *day;
            for (int again = 0; again < 2; ++again) {
                CHECK(grab(kind,way) && placing_ride(&game) && game.ride_kind == (RideKind)kind && game.pinned);
                CHECK(same((Cell){game.preview.x,game.preview.y},old.at));
                CHECK(game.preview_flipped == (way == BY_KEY ? !old.facing : old.facing));
                if (again) break;
                press(KEY_ESCAPE); // Back to its panel, and everything as it was.
                CHECK(game.panel == RIDE_PANEL && game.ride_kind == (RideKind)kind && game.tool == BROWSE);
                CHECK(same(ride(kind)->at,old.at) && ride(kind)->facing == old.facing);
                close_all();
            }
            refused(38,17,PLACE_DEBRIS);
            const int facing = game.preview_flipped;
            CHECK(try_at(spots[kind][way].x,spots[kind][way].y) == PLACE_OK);
            confirm(way%2);
            CHECK(says("moved for free.") && !memcmp(&before,day,sizeof before)); // Free.
            stands(kind,spots[kind][way].x,spots[kind][way].y,facing);
            const Cell gone = {old.at.x,old.at.y};
            if (abs(gone.x-spots[kind][way].x) > 5 || abs(gone.y-spots[kind][way].y) > 5) CHECK(!at(gone));
            reload();
            stands(kind,spots[kind][way].x,spots[kind][way].y,facing);
        }

    // Not from the visitor's first step to the end of the ride.
    for (int kind = 0; kind < RIDE_KINDS; ++kind) {
        send(kind,PATRICK);
        for (int phase = RIDE_COMING; phase <= RIDE_ABOARD; ++phase) {
            for (int way = 0; way < WAYS; ++way) {
                const bool pressed = grab(kind,way);
                CHECK(pressed == (way == BY_TOOL || way == BY_KEY) && !placing_ride(&game));
                if (pressed && (way != BY_KEY || kind == FERRIS_WHEEL))
                    CHECK(says(kind ? "You can move the Fiery Fist O' Pain once Patrick is back." :
                                      "You can move the Ferris Wheel once Patrick is back."));
                editor_action(&game,(Action){ACT_RIDE_MOVE,kind});
                CHECK(!placing_ride(&game));
                close_all();
            }
            if (phase == RIDE_COMING) arrive(kind);
        }
        // The pay moves along.
        CHECK(city_rides_step(game.city,RIDE_TICKS,false) && ride(kind)->phase == RIDE_PAYS);
        simulate(DOOR_TICKS);
        CHECK(grab(kind,BY_PANEL) && try_at(40-3*kind,13-12*kind) == PLACE_OK);
        confirm(true);
        const int coins = day->kitchen.coins;
        go_to(kind);
        choose_button(ACT_RIDE_CLAIM,kind);
        CHECK(day->kitchen.coins == coins+11 && ride(kind)->phase == RIDE_OPEN);
    }
}

// Houses and shops keep off the doorstep, through their own placement.
static void doorsteps(void)
{
    fairground();
    for (int kind = 0; kind < RIDE_KINDS; ++kind) {
        const Ride *r = ride(kind);
        const Cell step = ride_step(kind,r->at,r->facing);
        game.panel = CITY_PANEL;
        editor_action(&game,(Action){ACT_HOUSES,0});
        choose_button(ACT_HOUSE_BUILD,ANY);
        CHECK(try_at(step.x,step.y) == PLACE_GATE && try_at(step.x-1,step.y) == PLACE_OCCUPIED);
        CHECK(try_at(step.x,step.y+1) == PLACE_OK);
        close_all();

        const Object o = game.town.objects[0];
        CHECK(o.kind == KRUSTY_KRAB);
        press(KEY_E);
        game.camera = (TownCamera){project(o.x+1,o.y+1),ZOOM_HOME};
        click(cell_screen(game.camera,o.x+1,o.y+1));
        CHECK(game.tool == PLACE && game.moving == 0 && !placing_ride(&game));
        CHECK(try_at(step.x,step.y-1) == PLACE_GATE);
        close_all();
    }
}

/* ---- visitors --------------------------------------------------------------------- */

static bool big(int who) { return who == LARRY || who == NEPTUNE || who == PEARL || who == MAN_RAY; }

static void inviting(void)
{
    fairground();
    int seen = 0;
    for (int kind = 0; kind < RIDE_KINDS; ++kind) {
        open(kind);
        press(KEY_SPACE);
        CHECK(game.fast);
        press(KEY_SPACE);
        CHECK(!game.fast && !offered(ACT_RIDE_START,ANY));
        for (int who = 0; who < RESIDENT_COUNT; ++who) {
            const bool welcome = day_present(day,who) && !is_officer(who) && !is_bot(who) &&
                                 (kind == ROLLERCOASTER || !big(who));
            CHECK(offered(ACT_RIDE_VISITOR,who) == welcome);
            seen += welcome;
            if (!welcome) {
                editor_action(&game,(Action){ACT_RIDE_VISITOR,who});
                CHECK(game.ride_visitor == -1);
                continue;
            }
            // One at a time. A second click takes it back.
            choose_button(ACT_RIDE_VISITOR,who);
            CHECK(game.ride_visitor == who && offered(ACT_RIDE_START,who));
            choose_button(ACT_RIDE_VISITOR,who == KRABS ? SPONGEBOB : KRABS);
            CHECK(game.ride_visitor == (who == KRABS ? SPONGEBOB : KRABS) && !offered(ACT_RIDE_START,who));
            choose_button(ACT_RIDE_VISITOR,game.ride_visitor);
            CHECK(game.ride_visitor == -1 && !offered(ACT_RIDE_START,ANY));
        }
        // Somebody starts to eat or work after the choice: no ride, but still removable.
        for (int i = 0; i < 2; ++i) {
            static Game before;
            before = game;
            choose_button(ACT_RIDE_VISITOR,KRABS);
            if (i) CHECK(day_work_start(day,KRABS));
            else game.meals[KRABS] = (Meal){.food=BURGER,.left=2};
            CHECK(!offered(ACT_RIDE_START,ANY));
            editor_action(&game,(Action){ACT_RIDE_START,KRABS});
            CHECK(ride(kind)->phase == RIDE_OPEN && game.panel == RIDE_PANEL);
            choose_button(ACT_RIDE_VISITOR,KRABS);
            CHECK(game.ride_visitor == -1 && !offered(ACT_RIDE_VISITOR,KRABS));
            game = before;
        }
        // Gene starts inspecting after selection, before the Start click.
        choose_button(ACT_RIDE_VISITOR,GENE);
        CHECK(day_critic_start(day) && !offered(ACT_RIDE_START,GENE));
        editor_action(&game,(Action){ACT_RIDE_START,GENE});
        CHECK(ride(kind)->phase == RIDE_OPEN && game.panel == RIDE_PANEL);
        choose_button(ACT_RIDE_VISITOR,GENE);
        CHECK(!offered(ACT_RIDE_VISITOR,GENE));
        day->critic = (CriticVisit){0};
        choose_button(ACT_RIDE_VISITOR,SQUIDWARD);
        CHECK(day_tuxedo_start(day) && !offered(ACT_RIDE_START,SQUIDWARD));
        editor_action(&game,(Action){ACT_RIDE_START,SQUIDWARD});
        CHECK(ride(kind)->phase == RIDE_OPEN && game.panel == RIDE_PANEL);
        choose_button(ACT_RIDE_VISITOR,SQUIDWARD);
        CHECK(!offered(ACT_RIDE_VISITOR,SQUIDWARD));
        day->tuxedo = (IndoorJob){0};
        // The choice doesn't last beyond the panel.
        choose_button(ACT_RIDE_VISITOR,PATRICK);
        close_all();
    }
    CHECK(seen > 20);
}

static void collect(RideKind kind, bool by_panel)
{
    const int coins = day->kitchen.coins, xp = day->kitchen.xp;
    if (by_panel) open(kind);
    else go_to(kind);
    Vector2 p;
    CHECK(find_in(&game,&art,ACT_RIDE_CLAIM,kind,&p));
    day->kitchen.coins = INT_MAX-10;
    if (by_panel) CHECK(!offered(ACT_RIDE_CLAIM,ANY));
    else {
        click(p);
        CHECK(says("No room for coins. The pay is waiting."));
    }
    CHECK(ride(kind)->phase == RIDE_PAYS);
    day->kitchen.coins = coins;
    game.dirty = false;
    click(p);
    CHECK(day->kitchen.coins == coins+11 && day->kitchen.xp == xp+5 && ride(kind)->phase == RIDE_OPEN && game.dirty);
    CHECK(says(kind ? "Fiery Fist O' Pain   +11 coins   +5 XP" : "Ferris Wheel   +11 coins   +5 XP"));
    CHECK(!offered(ACT_RIDE_CLAIM,ANY));
    editor_action(&game,(Action){ACT_RIDE_CLAIM,kind});
    CHECK(day->kitchen.coins == coins+11 && day->kitchen.xp == xp+5);
    close_all();
}

// The whole trip by clicks. With restarts, one in each phase.
static void trips(void)
{
    fairground();
    for (int i = 0; i < 4; ++i) {
        const RideKind kind = i%2;
        const bool restart = i >= 2;
        const int who = kind ? LARRY : SQUIDWARD;
        if (restart) reload();
        send(kind,who);
        CHECK(says(kind ? "Larry is on the way to the Fiery Fist O' Pain!" : "Squidward is on the way to the Ferris Wheel!"));
        if (restart) reload();
        go_to(kind);
        choose_button(ACT_RIDE_PANEL,kind); // Its timer.
        CHECK(game.panel == RIDE_PANEL && game.ride_kind == kind);
        CHECK(!offered(ACT_RIDE_VISITOR,ANY) && !offered(ACT_RIDE_START,ANY) && !offered(ACT_RIDE_CLAIM,ANY));
        close_all();

        // The camera follows them there and then stays with the ride.
        game.following = who+1;
        arrive(kind);
        game.camera.center = project(10,10);
        story_follow_camera(&game);
        const Vector2 centre = game.camera.center;
        go_to(kind);
        CHECK(!game.following && centre.x == game.camera.center.x && centre.y == game.camera.center.y);
        if (restart) reload();
        CHECK(!offered(ACT_RESIDENT,who));
        game.camera.center = project(10,10);
        editor_action(&game,(Action){ACT_RESIDENT,who});
        CHECK(centre.x == game.camera.center.x && centre.y == game.camera.center.y);
        CHECK(says("Click the timer to check on them.") && game.house_highlight > 0 && game.house_selected == ride(kind)->id);
        choose_button(ACT_RIDE_PANEL,kind);
        CHECK(!offered(ACT_RIDE_START,ANY) && !offered(ACT_RIDE_CLAIM,ANY));
        close_all();

        // Somebody else on the other one, at the same time.
        send(!kind,HARRY);
        arrive(!kind);
        CHECK(day->riders == (resident_bit(who)|resident_bit(HARRY)) && day->aboard == day->riders);
        CHECK(city_rides_step(game.city,ride(kind)->ticks,false) && ride(kind)->phase == RIDE_PAYS && ride(!kind)->phase == RIDE_ABOARD);
        if (restart) reload();
        simulate(DOOR_TICKS);
        CHECK(resident_available(&game,who) && !resident_available(&game,HARRY));
        collect(kind,restart);
        CHECK(city_rides_step(game.city,INT_MAX,false));
        collect(!kind,!restart);
        simulate(5*SIM_HZ);
        CHECK(!day->riders && !day->aboard && resident_available(&game,HARRY));
    }
    CHECK(remove(path));
}

// A lane one cell wide along the water, open at its south end only, with the doorstep
// in the middle and people on both sides of it. The visitor squeezes past. Nobody stays
// stuck in there, even if the way closes at the worst moment.
static void narrow_lane(void)
{
    neighborhood(true);
    CHECK(city_ride_buy(game.city,&game.town,FERRIS_WHEEL,(Cell){42,10},0));
    const Ride *r = ride(FERRIS_WHEEL);
    const Cell step = ride_step(FERRIS_WHEEL,r->at,0);
    CHECK(step.x == 44 && step.y == 11 && !city_owned(game.city,(Cell){45,step.y}));
    const Cell lamps[] = {{44,8},{43,9},{43,13},{43,14}};
    for (int i = 0; i < 4; ++i) CHECK(day_build(day,&game.town,(Object){STREET_LIGHT,lamps[i].x,lamps[i].y}));
    CHECK(story_layout_changed(&game,-1));
    static const struct { int who, y; } people[] = {{HARRY,9},{JUDY,11},{KRABS,13},{SQUIDWARD,16}};
    const Walker *visitor = &game.walkers[SQUIDWARD], *krabs = &game.walkers[KRABS];
    for (int closed = 0; closed < 2; ++closed) {
        for (int i = 0; i < 4; ++i) {
            Walker *w = &game.walkers[people[i].who];
            w->remaining = w->elapsed = w->passing = 0;
            w->cell = (Cell){step.x,people[i].y};
            w->position = (Vector2){w->cell.x,w->cell.y};
            w->rest = i < 3 ? 10*SIM_HZ : 0;
        }
        CHECK(city_ride_start(game.city,r->id,SQUIDWARD));
        if (closed) {
            for (int t = 0; !same(visitor->cell,krabs->cell); ++t) {
                CHECK(t < 9*SIM_HZ);
                simulate(1);
            }
            CHECK(day_build(day,&game.town,(Object){STREET_LIGHT,step.x,step.y+1}) && story_layout_changed(&game,STREET_LIGHT));
            simulate(TRIP_LIMIT+SIM_HZ);
        } else simulate(9*SIM_HZ);
        CHECK(r->phase == (closed ? RIDE_OPEN : RIDE_ABOARD));
        const uint64_t everybody = closed ? resident_bit(KRABS)|resident_bit(SQUIDWARD) :
                                           resident_bit(HARRY)|resident_bit(JUDY)|resident_bit(KRABS);
        uint64_t out = 0;
        for (int t = 0; t < 60*SIM_HZ; ++t) {
            simulate(1);
            for (int i = 0; i < 4; ++i)
                if (game.walkers[people[i].who].cell.x < step.x) out |= resident_bit(people[i].who);
        }
        CHECK((out & everybody) == everybody);
        if (closed) break;
        CHECK(city_rides_step(game.city,RIDE_TICKS,false) && city_ride_claim(game.city,r->id,NULL));
        simulate(DOOR_TICKS);
    }
}

/* ---- what it says ----------------------------------------------------------------- */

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
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    menus(&game,&art,true);
    EndMode2D();
    EndDrawing();
}

static int count_lines(const char *text)
{
    int n = 0;
    for (int i = 0; i < line_count; ++i) n += !strcmp(lines[i].text,text);
    return n;
}

// Shrunk by at most a third, and inside its part of the screen.
static void reads(const char *text, float full, Rectangle area)
{
    int found = 0;
    for (int i = 0; i < line_count; ++i) {
        const Rectangle b = lines[i].box;
        if (strcmp(lines[i].text,text) || b.x < area.x || b.y < area.y || b.x+b.width > area.x+area.width ||
            b.y+b.height > area.y+area.height) continue;
        CHECK(lines[i].size > full*2/3);
        ++found;
    }
    if (!found) fprintf(stderr,"Not on screen: %s\n",text);
    CHECK(found);
}

static const char *const names[RIDE_KINDS] = {"Ferris Wheel","Fiery Fist O' Pain"};
static const Rectangle cards[RIDE_KINDS] = {{139,188,495,428},{646,188,495,428}};
static const Rectangle left_card = {161,138,358,462}, right_card = {533,138,588,462};

static void on_card(RideKind kind, const char *state, const char *hint, const char *button)
{
    game.panel = BUILD_PANEL;
    game.build_page = RIDES_PAGE;
    game.pointer = (Vector2){640,20};
    read_screen();
    reads(names[kind],34,cards[kind]);
    reads(state,26,cards[kind]);
    reads(hint,24,cards[kind]);
    reads(button,30,cards[kind]);
    reads("One visitor at a time",24,cards[kind]);
    reads("5:00 per ride",24,cards[kind]);
    reads("+11 coins   +5 XP",24,cards[kind]);
    game.panel = NO_PANEL;
}

static void on_both(const char *hint, const char *button)
{
    on_card(FERRIS_WHEEL,"3600 coins   +1 XP",hint,button);
    on_card(ROLLERCOASTER,"4000 coins   +1 XP",hint,button);
}

static void on_banner(const char *title, const char *text)
{
    const Rectangle plank = {402,view_bounds().y+20,476,100};
    read_screen();
    reads(title,38,plank);
    reads(text,25,plank);
}

// The cell of a resident among the visitors to choose from.
static Rectangle seat_of(int who)
{
    int n = 0;
    for (int i = 0; i < who; ++i) n += ride_carries(ROLLERCOASTER,i);
    return (Rectangle){548+94*(n%6),181+58*(n/6),89,53};
}

static void on_toast(const char *text)
{
    read_screen();
    CHECK(says(text));
    reads(game.message,28,(Rectangle){200,view_bounds().y+60,880,160});
}

// Click through the real menus and input adapter at whole display pixels.
// These overlaps include (643,364) at 1280x720 on the wheel and (313,175)
// at 640x360 on Larry beside the reversed Krusty Krab, both at 100%.
static void street_clicks(int width, int height)
{
    for (int kind = 0; kind < RIDE_KINDS; ++kind) {
        neighborhood(true);
        view = viewport_fit(width,height);
        Cell lot = {kind ? 37 : 38,10};
        CityId id = city_ride_buy(game.city,&game.town,kind,lot,0);
        CHECK(id && story_layout_changed(&game,-1));
        Walker *w = game.walkers+KRABS;
        w->cell = (Cell){lot.x-1,lot.y-1};
        w->position = (Vector2){w->cell.x,w->cell.y};
        day->wishes[KRABS].wait = 0;
        day->wishes[KRABS].food = BURGER;
        CHECK(day_hungry(day,KRABS));
        for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
            game.camera.zoom = z;
            ride_center(&game,ride(kind));
            story_bounds(&game);
            float scale = zoom_scale(z);
            Vector2 foot = cell_screen(game.camera,w->cell.x,w->cell.y);
            Vector2 p = pixel((Vector2){foot.x+(kind ? 0 : -13)*scale,foot.y-(kind ? 34 : 35)*scale});
            CHECK(CheckCollisionPointRec(p,resident_box(&game,KRABS)) && pick_house(&game,&art,p,NULL) == id);
            game.pointer = p;
            CHECK(menus(&game,&art,false).type == ACT_NONE);
            // Focus and a matching meal lift the intended recipient above the ride.
            game.focus_who = KRABS;
            game.focus_left = 1;
            Action hit = menus(&game,&art,false);
            CHECK(hit.type == ACT_RESIDENT && hit.value == KRABS);
            game.focus_left = 0;
            game.drag_food = BURGER;
            hit = menus(&game,&art,false);
            CHECK(hit.type == ACT_RESIDENT && hit.value == KRABS);
            game.drag_food = -1;
            click(p);
            CHECK(game.panel == RIDE_PANEL && game.ride_kind == (RideKind)kind);
            close_all();
            w->sign_wait = 1;
            game.gary = (GaryState){.visible=true,.position=w->position};
            game.pointer = pixel((Vector2){foot.x,foot.y-20*scale});
            CHECK(CheckCollisionPointRec(game.pointer,gary_box(&game)));
            CHECK(menus(&game,&art,false).type == ACT_NONE && pick_house(&game,&art,game.pointer,NULL) == id);
            game.gary.departure = w->position;
            game.gary.transfer = GARY_TRANSFER;
            CHECK(menus(&game,&art,false).type == ACT_GARY);
            game.gary.visible = false;
            w->sign_wait = 0;
            if (kind == FERRIS_WHEEL) {
                // In front of a normal wheel, but behind the Find highlight.
                Vector2 back = w->position;
                w->position = (Vector2){40,11};
                Vector2 near = cell_screen(game.camera,40,11);
                game.pointer = pixel((Vector2){near.x-12*scale,near.y-46*scale});
                CHECK(ride_hit(&game,&art,ride(kind),game.pointer));
                CHECK(menus(&game,&art,false).type == ACT_RESIDENT && !pick_house(&game,&art,game.pointer,NULL));
                game.house_selected = id;
                game.house_highlight = 5;
                CHECK(menus(&game,&art,false).type == ACT_NONE && pick_house(&game,&art,game.pointer,NULL) == id);
                game.house_highlight = 0;
                game.house_selected = 0;
                w->position = back;
            }
        }
    }

    neighborhood(true);
    view = viewport_fit(width,height);
    CHECK(game.town.objects[0].kind == KRUSTY_KRAB);
    CHECK(day_move_facing(day,&game.town,0,(Cell){38,10},2) && story_layout_changed(&game,KRUSTY_KRAB));
    Walker *l = game.walkers+LARRY;
    l->cell = (Cell){41,10};
    l->position = (Vector2){41,10};
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        game.camera = (TownCamera){project(41,10),z};
        story_bounds(&game);
        Vector2 foot = cell_screen(game.camera,41,10);
        float scale = zoom_scale(z);
        Vector2 p = pixel((Vector2){foot.x-14*scale,foot.y-10*scale});
        CHECK(pick_object(&game,&art,p) == 0 && !resident_foreground(&game,LARRY));
        click(p);
        CHECK(game.panel == NO_PANEL && game.focus_who == LARRY && game.focus_left > 0);
        game.focus_left = 0;
        l->sign_wait = 1;
        game.gary = (GaryState){.visible=true,.position=l->position};
        click(p);
        CHECK(game.panel == NO_PANEL && game.gary.reaction == SIM_HZ);
        game.gary.visible = false;
        l->sign_wait = 0;
    }
}

static void screens(int width, int height)
{
    neighborhood(false);
    view = viewport_fit(width,height);
    on_both("Buy a boardwalk section under Land first","Locked");
    for (int section = 2; section <= 4; ++section) deal(section);
    clean(3,12);
    clean(2,3);
    on_both("Boardwalk 2 of 6: clear 3 more pieces","Locked");
    clean(2,1);
    on_both("Boardwalk 2 of 6: clear 1 more piece","Locked");
    clean(2,0);
    clean(3,0);
    on_both("Only on finished boardwalk sections","Choose spot");
    day->kitchen.coins = 1;
    on_card(FERRIS_WHEEL,"3600 coins   +1 XP","Only on finished boardwalk sections","Need 3599 more coins");
    on_card(ROLLERCOASTER,"4000 coins   +1 XP","Only on finished boardwalk sections","Need 3999 more coins");
    day->kitchen.coins = COINS;

    static const struct { int x, y; const char *why; } spots[] = {
        {30,13,"Rides only go on the boardwalk"}, {43,10,"The doorstep of a ride has to stay free"},
        {38,17,"Clear this whole boardwalk section first"}, {38,28,"Buy this boardwalk section first"}
    };
    for (int kind = 0; kind < RIDE_KINDS; ++kind) {
        const Cell home = {36,kind ? 3 : 10};
        rides_page();
        choose_button(ACT_RIDE_BUY,kind);
        const char *title = kind ? "Place Fiery Fist O' Pain" : "Place Ferris Wheel";
        for (int i = 0; i < 4; ++i) {
            aim((Cell){spots[i].x-3*(kind && i == 1),spots[i].y});
            on_banner(title,spots[i].why);
        }
        if (kind) {
            aim((Cell){36,8});
            on_banner(title,"Something is already there");
        }
        const Vector2 p = aim(home);
        on_banner(title,kind ? "4000 coins  -  Click to pin" : "3600 coins  -  Click to pin");
        click(p);
        on_banner(title,kind ? "4000 coins  -  Confirm or pick another spot" : "3600 coins  -  Confirm or pick another spot");
        press(KEY_ENTER);
        on_toast("is open! Click it to invite a visitor.   +1 XP");
        on_card(kind,"In town","Click it in town to invite a visitor","Move");
        reads("Find",30,cards[kind]);
        CHECK(grab(kind,BY_PANEL));
        on_banner(kind ? "Move Fiery Fist O' Pain" : "Move Ferris Wheel","Free move  -  Confirm or pick another spot");
        frame((Vector2){640,view_bounds().y+60},UP);
        game.pinned = false;
        frame((Vector2){640,view_bounds().y+60},UP);
        on_banner(kind ? "Move Fiery Fist O' Pain" : "Move Ferris Wheel","Move the pointer over the boardwalk");
        aim((Cell){home.x+1,home.y});
        on_banner(kind ? "Move Fiery Fist O' Pain" : "Move Ferris Wheel","Free move  -  Click to pin");
        close_all();
    }

    for (int kind = 0; kind < RIDE_KINDS; ++kind) {
        open(kind);
        read_screen();
        reads(names[kind],42,(Rectangle){395,47,490,79});
        reads("5:00 aboard at 1x",24,left_card);
        reads("+11",27,left_card);
        reads("+5",27,left_card);
        reads("Move for free",30,left_card);
        reads("Choose a visitor",29,right_card);
        reads(kind ? "One visitor at a time." : "Too big for a glove? Try the Fiery Fist O' Pain!",23,right_card);
        reads("Start the ride",30,right_card);
        for (int who = 0; who < RESIDENT_COUNT; ++who)
            if (ride_carries(ROLLERCOASTER,who)) reads(resident_names[who],19,seat_of(who));
        reads("Not in town",19,seat_of(FRANK));
        if (!kind) reads("Too big",19,seat_of(NEPTUNE));
        CHECK(count_lines("Too big") == (kind ? 0 : 4) && count_lines("Not in town") == RESIDENT_COUNT-FRANK);

        // Dave is on the wheel by now.
        if (kind) reads("On a ride",19,seat_of(DAVE));
        const int who = kind ? NEPTUNE : DAVE;
        choose_button(ACT_RIDE_VISITOR,who);
        read_screen();
        reads(kind ? "King Neptune is ready to go!" : "Dave is ready to go!",23,right_card);
        game.meals[who] = (Meal){.food=BURGER,.left=2};
        read_screen();
        reads(kind ? "King Neptune: Eating" : "Dave: Eating",23,right_card);
        reads("Eating",19,seat_of(who));
        game.meals[who] = (Meal){0};
        choose_button(ACT_RIDE_START,who);
        on_toast(kind ? "King Neptune is on the way to the Fiery Fist O' Pain!" : "Dave is on the way to the Ferris Wheel!");
        CHECK(count_lines("Walking") == 1);
        on_card(kind,"In town",kind ? "King Neptune is on the way" : "Dave is on the way","Move");
        open(kind);
        read_screen();
        reads(kind ? "King Neptune is on the way" : "Dave is on the way",34,right_card);
        reads("The ride starts at the doorstep.",26,right_card);
        reads("Move later",30,left_card);
        close_all();
        grab(kind,BY_TOOL);
        on_toast("You can move the ");
        close_all();

        CHECK(city_ride_enter(game.city,ride(kind)->id) && !city_rides_step(game.city,60*SIM_HZ,false));
        game.message_time = 0;
        go_to(kind);
        read_screen();
        CHECK(count_lines("4:00") == 1);
        on_card(kind,"In town",kind ? "King Neptune is aboard" : "Dave is aboard","Move");
        open(kind);
        read_screen();
        reads(kind ? "King Neptune is aboard" : "Dave is aboard",34,right_card);
        reads("Time left  4:00",30,right_card);
        press(KEY_SPACE);
        read_screen();
        reads("Time left  0:12",30,right_card);
        reads("0:15 aboard at 20x",24,left_card);
        press(KEY_SPACE);
        close_all();
        editor_action(&game,(Action){ACT_RESIDENT,who});
        on_toast("Click the timer to check on them.");
    }
    CHECK(city_rides_step(game.city,RIDE_TICKS,false));
    for (int kind = 0; kind < RIDE_KINDS; ++kind) {
        open(kind);
        read_screen();
        reads(kind ? "King Neptune is back!" : "Dave is back!",34,right_card);
        reads("Collect 11 coins + 5 XP",30,right_card);
        day->kitchen.coins = INT_MAX;
        read_screen();
        reads("Balance full",30,right_card);
        day->kitchen.coins = COINS;
        choose_button(ACT_RIDE_CLAIM,kind);
        close_all();
        on_toast("   +11 coins   +5 XP");
    }
}

static bool resize(int width, int height)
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

/* ---- the game's own loop ------------------------------------------------------------ */

static double seconds; // On the clock on the wall, too. Every frame is four ticks long.
static bool focus = true, closing;
static Vector2 cursor;
static Game *live; // The loop's.
static const Art *live_art;

static bool wall(struct timespec *now)
{
    now->tv_sec = (time_t)(1798372980+(long long)seconds);
    now->tv_nsec = (long)((seconds-floor(seconds))*1e9);
    return true;
}

static void spy(Game *g, const Art *a, float dt)
{
    live = g;
    live_art = a;
    g->lagoon_delay = INT_MAX;
    editor_update(g,a,dt);
}

static void end_frame(void)
{
    EndDrawing();
    line_count = 0;
    seconds += 4./SIM_HZ;
}

static void hidden(unsigned flags) { SetConfigFlags(flags | FLAG_WINDOW_HIDDEN); }

#define wall_time wall
#define GetTime() seconds
#define GetMousePosition() cursor
#define GetRandomValue(low,high) (low)
#define IsWindowFocused() focus
#define IsWindowMinimized() false
#define WindowShouldClose() closing
#define SetConfigFlags hidden
#define SetTargetFPS(fps) ((void)0)
#define EndDrawing end_frame
#define editor_update spy
#include "platform/loop.c"
#undef editor_update
#undef EndDrawing

bool layout_path(char *dest, size_t capacity) { return snprintf(dest,capacity,"rides-play-test") < (int)capacity; }
bool play_intro(AudioSettings *settings, Movie movie) { (void)settings; (void)movie; return true; }
unsigned available_movies(void) { return 0; }
void mixer_open(Mixer *m, AudioSettings *settings, const char *file) { (void)settings; (void)file; *m = (Mixer){0}; }
void mixer_suspend(Mixer *m) { (void)m; }
void mixer_close(Mixer *m, const AudioSettings *settings) { (void)m; (void)settings; }

static const Ride *wheel(void) { return city_ride_kind(live->city,FERRIS_WHEEL); }
static bool in_town(void) { return live->mode == STORY && live->panel == NO_PANEL; }
static bool in_menu(void) { return live->panel == BUILD_PANEL; }
static bool in_panel(void) { return live->panel == RIDE_PANEL && live->ride_kind == FERRIS_WHEEL; }
static bool in_pause(void) { return live->panel == PAUSE_PANEL; }
static bool fast(void) { return live->fast; }
static bool slow(void) { return !live->fast; }

static double since;
static int wallet, left_then;

static bool gets_aboard(void)
{
    if (wheel()->phase != RIDE_ABOARD) return false;
    since = seconds;
    wallet = live->day.kitchen.coins;
    return true;
}

// Five minutes at 20x, and the bell on the very frame they come back.
static bool back_at_20x(void)
{
    if (wheel()->phase != RIDE_PAYS) return false;
    CHECK(fabs(seconds-since-RIDE_TICKS/20./SIM_HZ) < .2 && live->cue == CUE_READY);
    CHECK(live->day.kitchen.coins == wallet);
    return true;
}

static bool paid(void)
{
    if (wheel()->phase != RIDE_OPEN) return false;
    CHECK(live->day.kitchen.coins == wallet+11 && !live->day.riders);
    return true;
}

static bool some_steps(void) { return live->walkers[SPONGEBOB].ride && live->walkers[SPONGEBOB].remaining < 20; }

// What the file says while the title is on screen.
static bool saved_as(RidePhase phase)
{
    if (live->panel != TITLE_PANEL) return false;
    static FirstDay d;
    City *file = NULL;
    CHECK(city_slot_load(&file,path,1) && city_attach(file,&d));
    const Ride *r = city_ride_kind(file,FERRIS_WHEEL);
    CHECK(r && r->phase == phase && r->visitor == SPONGEBOB);
    left_then = r->ticks;
    city_free(file);
    return true;
}

static bool saved_coming(void) { return saved_as(RIDE_COMING); }
static bool saved_aboard(void) { return saved_as(RIDE_ABOARD); }
static bool saved_pays(void) { return saved_as(RIDE_PAYS); }

static bool starts_over(void)
{
    if (!in_town()) return false;
    const Cell home = live->neighbors[SPONGEBOB], now = live->walkers[SPONGEBOB].cell;
    CHECK(wheel()->phase == RIDE_COMING && abs(home.x-now.x) <= 1 && abs(home.y-now.y) <= 1);
    return true;
}

static bool remembers(void) { left_then = wheel()->ticks; return true; }

// A hundred seconds passed while nobody looked, and a few more on the title screen.
static bool missed_some(void)
{
    if (!in_town() || !live->day.saved_at) return false;
    CHECK(wheel()->phase == RIDE_ABOARD && abs(left_then-101*SIM_HZ-wheel()->ticks) < 2*SIM_HZ);
    return true;
}

static bool missed_the_end(void)
{
    CHECK(wheel()->phase == RIDE_PAYS && resident_available(live,SPONGEBOB) == false);
    return true;
}

static bool still_pays(void)
{
    if (!in_town()) return false;
    CHECK(wheel()->phase == RIDE_PAYS);
    return true;
}

// A lamp on either side of its doorstep, which is the last cell before the water.
static bool fenced(void)
{
    const Cell step = ride_step(FERRIS_WHEEL,wheel()->at,wheel()->facing);
    for (int side = -1; side <= 1; side += 2)
        CHECK(day_build(&live->day,&live->town,(Object){STREET_LIGHT,step.x,step.y+side}));
    CHECK(story_layout_changed(live,STREET_LIGHT));
    since = seconds;
    wallet = live->day.kitchen.coins;
    return true;
}

static bool gives_up(void)
{
    if (wheel()->phase != RIDE_OPEN) return false;
    CHECK(seconds-since > TRIP_LIMIT/SIM_HZ-1 && !live->day.riders && live->day.kitchen.coins == wallet);
    CHECK(!strcmp(live->message,"Patrick couldn't get through. Clear a path and try again."));
    return true;
}

typedef enum { WAIT, CLICK, MAP, KEYS, AWAY, CLOSE } Input;
typedef struct { Input what; int a, b; bool (*until)(void); } Step;

#define GO_THERE {KEYS,KEY_B,0,in_menu}, {CLICK,ACT_BUILD_PAGE,1,NULL}, {CLICK,ACT_BUILD_PAGE,RIDES_PAGE,NULL}, \
                 {CLICK,ACT_RIDE_FIND,FERRIS_WHEEL,in_town}
#define SWITCH_TOWN {KEYS,KEY_ESCAPE,0,in_pause}, {CLICK,ACT_TITLE,0,NULL}

static const Step script[] = {
    {CLICK,ACT_PLAY,0,in_town}, GO_THERE, {MAP,0,0,in_panel},
    {CLICK,ACT_RIDE_VISITOR,PATRICK,NULL}, {KEYS,KEY_SPACE,0,fast}, {CLICK,ACT_RIDE_START,PATRICK,in_town},
    {WAIT,0,0,gets_aboard}, {WAIT,0,0,back_at_20x}, {CLICK,ACT_RIDE_CLAIM,FERRIS_WHEEL,paid},

    // The next one with the game closed on the way, aboard and before the pay.
    {MAP,0,0,in_panel}, {KEYS,KEY_SPACE,0,slow}, {CLICK,ACT_RIDE_VISITOR,SPONGEBOB,NULL},
    {CLICK,ACT_RIDE_START,SPONGEBOB,in_town}, {WAIT,0,0,some_steps},
    SWITCH_TOWN, {WAIT,0,0,saved_coming}, {AWAY,3600,0,NULL}, {CLICK,ACT_PLAY,0,starts_over}, {WAIT,0,0,gets_aboard},
    {WAIT,0,0,remembers}, {AWAY,100,0,missed_some},
    SWITCH_TOWN, {WAIT,0,0,saved_aboard}, {AWAY,100,0,NULL}, {CLICK,ACT_PLAY,0,missed_some},
    {AWAY,300,0,missed_the_end},
    SWITCH_TOWN, {WAIT,0,0,saved_pays}, {CLICK,ACT_PLAY,0,still_pays},
    GO_THERE, {MAP,0,0,in_panel}, {CLICK,ACT_RIDE_CLAIM,FERRIS_WHEEL,paid}, {KEYS,KEY_ESCAPE,0,in_town},

    // Nobody gets through to the doorstep, so the visitor gives up without pay.
    {MAP,0,0,in_panel}, {CLICK,ACT_RIDE_VISITOR,PATRICK,NULL}, {CLICK,ACT_RIDE_START,PATRICK,fenced},
    {WAIT,0,0,gives_up}, {CLOSE,0,0,NULL}
};

// Called at the end of every frame, before it is drawn.
void mixer_update(Mixer *m, const Game *g, bool focused, float dt)
{
    (void)m; (void)g; (void)focused; (void)dt;
    static int step, stage;
    static Game probe;
    if (!live || closing) return; // The first frame has yet to pass.
    const Step *s = &script[step];
    mouse = UP;
    key = 0;
    if (stage < 3) {
        if (s->what == CLOSE) closing = true;
        if (s->what == KEYS && !stage) key = s->a;
        if (s->what == AWAY) {
            focus = stage == 2;
            if (stage == 1) seconds += s->a;
        }
        if (s->what == CLICK || s->what == MAP) {
            Vector2 p = {0};
            probe = *live;
            view = viewport_fit(GetScreenWidth(),GetScreenHeight());
            if (!stage && s->what == MAP) p = front(&probe,live_art,FERRIS_WHEEL);
            else if (!stage && !find_in(&probe,live_art,(ActionType)s->a,s->b,&p)) {
                fprintf(stderr,"Step %d: no button for action %d (%d) in panel %d\n",step,s->a,s->b,live->panel);
                CHECK(false);
            }
            if (!stage) cursor = (Vector2){floorf(view.x+p.x*view.scale),floorf(view.y+p.y*view.scale)};
            mouse = !stage ? PRESS : stage == 1 ? RELEASE : UP;
        }
        ++stage;
        return;
    }
    if (s->until && !s->until()) {
        if (++stage < 9000) return;
        fprintf(stderr,"Step %d never ends, panel %d\n",step,live->panel);
        CHECK(false);
    }
    ++step;
    stage = 0;
}

// The wardrobe remains usable through both phases, even when the visitor
// isn't available on the street. Changing clothes never restarts the ride.
static void changing(void)
{
    fairground();
    CHECK(outfit_earn(day,OUTFIT_TREE) && outfit_earn(day,OUTFIT_MUMMY));
    send(FERRIS_WHEEL,PATRICK);
    for (int i = 0; i < 2; ++i) {
        int outfit = i ? OUTFIT_TREE : OUTFIT_MUMMY;
        if (i) arrive(FERRIS_WHEEL);
        int left = ride(FERRIS_WHEEL)->ticks;
        editor_action(&game,(Action){ACT_OUTFITS,PATRICK});
        CHECK(game.panel == WARDROBE_PANEL);
        press(KEY_SPACE);
        CHECK(game.fast);
        press(KEY_SPACE);
        CHECK(!game.fast);
        game.dirty = false;
        choose_button(ACT_WEAR,outfit);
        CHECK(game.dirty && outfit_worn(day,PATRICK) == outfit);
        close_all();
        reload();
        CHECK(outfit_worn(day,PATRICK) == outfit && ride(FERRIS_WHEEL)->ticks == left);
        CHECK(ride(FERRIS_WHEEL)->phase == (i ? RIDE_ABOARD : RIDE_COMING));
        CHECK(day->riders == (1u<<PATRICK) && day->aboard == (i ? day->riders : 0));
        open(FERRIS_WHEEL);
        read_screen();
        CHECK(resident_dress(&art,&game,PATRICK).outfit == outfit);
        close_all();
    }
}

// Use the title screen's real slots, loader and versioned save. Keep a second
// ride occupied while a ride and a tuxedo pay. A recipe owns the discovery
// board, and a second outfit is queued behind it.
static void recover_rewards(void)
{
    SavePaths paths = {0};
    Mixer silent = {0};
    int starting_xp[SAVE_COUNT];
    CHECK(SAVE_COUNT == 3 && PRIZE_LIMIT == 256);
    city_free(game.city);
    choose_town(&game,&paths);
    for (int i = 0; i < SAVE_COUNT; ++i) {
        fairground();
        CHECK(city_ride_start(game.city,ride(FERRIS_WHEEL)->id,PATRICK));
        CHECK(city_ride_enter(game.city,ride(FERRIS_WHEEL)->id));
        CHECK(city_rides_step(game.city,RIDE_TICKS,false));
        CHECK(city_ride_start(game.city,ride(ROLLERCOASTER)->id,KRABS));
        CHECK(city_ride_enter(game.city,ride(ROLLERCOASTER)->id));
        CHECK(day_tuxedo_start(day) && day_work_enter(day,SQUIDWARD) && work_step(day,TUXEDO_TICKS));
        CHECK(day_critic_start(day) && outfit_earn(day,OUTFIT_TREE) && outfit_wear(day,PATRICK,OUTFIT_TREE));
        for (int j = 0; j < PRIZE_LIMIT; ++j) CHECK(prize_win(day,j == i ? MAILBOX : BENCH));
        Object last = {BENCH,36,14};
        CHECK(city_check_story(game.city,&game.town,last,-1,0) == PLACE_OK);
        CHECK(prize_place(day,&game.town,255,last,0) && story_layout_changed(&game,BENCH));
        CHECK(at((Cell){36,14}) == 4095);
        day->kitchen.coins = INT_MAX;
        starting_xp[i] = day->kitchen.xp;
        day->saved_fast = i == 1;
        day->saved_at = utc_ticks();
        CHECK(city_slot_save(game.city,paths.towns[i]));
    }
    city_free(game.city);
    for (int pass = 0; pass < 3; ++pass)
        for (int i = 0; i < SAVE_COUNT; ++i) {
            choose_town(&game,&paths);
            game.town_slot = i;
            game.next_mode = STORY;
            CHECK(launch(&game,&paths,&silent,&art) && game.fast == (i == 1));
            CHECK(!game.discovery_ticks && game.outfits_seen == day->outfits);
            CHECK(prize_count(day,-1) == 256 && day->prizes[i].kind == MAILBOX && prize_count(day,MAILBOX) == 1);
            CHECK(day->prizes[255].placed && at((Cell){36,14}) == 4095);
            CHECK(ride(FERRIS_WHEEL)->id == CITY_DYNAMIC && ride(ROLLERCOASTER)->id == CITY_DYNAMIC+1);
            CHECK(day->riders == (1u<<KRABS) && day->aboard == day->riders && day->critic.phase == CRITIC_GOING);
            CHECK(outfit_worn(day,PATRICK) == OUTFIT_TREE);
            int xp = starting_xp[i];
            CHECK(day->kitchen.xp == xp+(pass == 2 ? 19 : 0));
            CHECK(ride(FERRIS_WHEEL)->phase == (pass == 2 ? RIDE_OPEN : RIDE_PAYS));
            CHECK(day->tuxedo.phase == (pass == 2 ? WORK_IDLE : WORK_READY));
            CHECK(outfit_owned(day,OUTFIT_TUXEDO) == (pass == 2));
            CHECK(day->kitchen.coins == (pass == 2 ? COINS+i+76 : INT_MAX));
            if (pass == 2) {
                CHECK(!city_ride_claim(game.city,ride(FERRIS_WHEEL)->id,NULL) && !day_tuxedo_claim(day,NULL));
                continue;
            }
            game.discovery = CROUTONS;
            game.discovery_ticks = 5*SIM_HZ;
            story_outfits(&game);
            CHECK(outfit_owned(day,OUTFIT_ABRASIVE));
            if (pass) day->kitchen.coins = COINS+i;
            editor_action(&game,(Action){ACT_TUXEDO_CLAIM,SQUIDWARD});
            editor_action(&game,(Action){ACT_RIDE_CLAIM,FERRIS_WHEEL});
            CHECK(day->kitchen.coins == (pass ? COINS+i+76 : INT_MAX) && day->kitchen.xp == xp+(pass ? 19 : 0));
            CHECK(game.discovery_ticks == 5*SIM_HZ && game.discovery == CROUTONS && !game.new_outfit);
            if (pass) {
                game.discovery_ticks = 0;
                story_outfits(&game);
                CHECK(game.new_outfit == OUTFIT_TUXEDO+1);
            }
            CHECK(save_game(&game,&paths));
        }
    choose_town(&game,&paths);
    for (int i = 0; i < SAVE_COUNT; ++i) CHECK(city_slot_delete(paths.towns[i],paths.revisions[i]));
}

// At 20x the first visitor has already left the glove. In the next
// town the same ID and visitor still have six seconds to go.
static void switch_riders(void)
{
    SavePaths paths = {0};
    Mixer silent = {0};
    seconds = 0;
    for (int i = 0; i < SAVE_COUNT; ++i) {
        neighborhood(true);
        day->saved_at = utc_ticks();
        day->saved_fast = true;
        if (i != 2) {
            CityId wheel_id = city_ride_buy(game.city,&game.town,FERRIS_WHEEL,(Cell){38+i,10},0);
            CHECK(wheel_id == 4096 && city_ride_start(game.city,wheel_id,PATRICK));
            CHECK(city_ride_enter(game.city,wheel_id));
            CHECK(!city_rides_step(game.city,(i ? 8 : 13)*SIM_HZ,true));
            int outfit = i ? OUTFIT_TREE : OUTFIT_MUMMY;
            CHECK(outfit_earn(day,outfit) && outfit_wear(day,PATRICK,outfit));
        }
        char slot[64];
        snprintf(slot,sizeof slot,"rides-play-test.town%d",i+1);
        CHECK(city_slot_save(game.city,slot));
    }
    city_free(game.city);
    choose_town(&game,&paths);
    Image reference = {0};
    for (int pass = 0; pass < 2; ++pass) {
        seconds = 0;
        game.town_slot = pass ? 0 : 2;
        game.next_mode = STORY;
        CHECK(launch(&game,&paths,&silent,&art));
        game.panel = PAUSE_PANEL;
        if (pass) go_to(FERRIS_WHEEL);
        pose_actors(&game,&art);
        choose_town(&game,&paths);
        seconds = 1;
        game.town_slot = 1;
        game.next_mode = STORY;
        CHECK(launch(&game,&paths,&silent,&art) && game.fast);
        go_to(FERRIS_WHEEL);
        CHECK(ride(FERRIS_WHEEL)->ticks == 6*20*SIM_HZ && !resident_available(&game,PATRICK));
        pose_actors(&game,&art);
        CHECK(resident_dress(&art,&game,PATRICK).outfit == OUTFIT_TREE);
        Image scene = LoadImageFromTexture(art.cast->ride_sheet[FERRIS_WHEEL].texture);
        CHECK(scene.data && scene.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        if (!pass) reference = scene;
        else {
            CHECK(scene.width == reference.width && scene.height == reference.height);
            CHECK(!memcmp(scene.data,reference.data,(size_t)scene.width*scene.height*4));
            UnloadImage(scene);
        }
        simulate(6*SIM_HZ);
        CHECK(ride(FERRIS_WHEEL)->phase == RIDE_PAYS);
        CHECK(city_ride_claim(game.city,4096,NULL) && !city_ride_claim(game.city,4096,NULL));
        choose_town(&game,&paths);
    }
    UnloadImage(reference);
    for (int i = 0; i < SAVE_COUNT; ++i) CHECK(city_slot_delete(paths.towns[i],paths.revisions[i]));
    seconds = 0;
}

// Frames of five end right at boarding, four straddle it. The coaster is
// occupied from the start and must keep counting while the wheel waits.
static void boarding_clock(void)
{
    const int batches[] = {1,4,5};
    for (int i = 0; i < 3; ++i)
        for (int speed = 1; speed <= 20; speed *= 20) {
            fairground();
            game.fast = speed == 20;
            const Ride *wheel_ride = ride(FERRIS_WHEEL), *coaster = ride(ROLLERCOASTER);
            CHECK(city_ride_start(game.city,coaster->id,LARRY) && city_ride_enter(game.city,coaster->id));
            CHECK(city_ride_start(game.city,wheel_ride->id,KRABS));
            Walker *w = game.walkers+KRABS;
            w->cell = ride_step(wheel_ride->kind,wheel_ride->at,wheel_ride->facing);
            w->position = (Vector2){w->cell.x,w->cell.y};
            int coins = day->kitchen.coins;
            for (int t = batches[i]; t <= 60; t += batches[i]) {
                CHECK(!walk_and_ride(&game,batches[i]));
                CHECK(coaster->ticks == RIDE_TICKS-t*speed);
                if (t < DOOR_TICKS) CHECK(wheel_ride->phase == RIDE_COMING && !wheel_ride->ticks);
                else CHECK(wheel_ride->phase == RIDE_ABOARD && wheel_ride->ticks == RIDE_TICKS-(t-DOOR_TICKS+1)*speed);
            }
            CHECK(!walk_and_ride(&game,0) && day->aboard == ((1u<<KRABS)|(1u<<LARRY)));
            if (speed == 1) continue;
            CHECK(wheel_ride->ticks == 8080);
            CHECK(walk_and_ride(&game,390) && coaster->phase == RIDE_PAYS && wheel_ride->ticks == 280);
            CHECK(!walk_and_ride(&game,13) && wheel_ride->ticks == 20);
            CHECK(walk_and_ride(&game,1) && wheel_ride->phase == RIDE_PAYS);
            CHECK(day->kitchen.coins == coins && city_ride_claim(game.city,wheel_ride->id,NULL));
            CHECK(day->kitchen.coins == coins+11 && !city_ride_claim(game.city,wheel_ride->id,NULL));
        }
}

// Let rent bring them home, including the walk all the way off the pier.
static void home_again(int who)
{
    const Walker *w = game.walkers+who;
    Cell start = w->cell;
    int index = day_lot_index(day,day_home_lot(who));
    CHECK(index >= 0);
    Vector2 sill = building_door(game.town.objects[index],game.town.flipped[index]);
    day->household_rent[who-FRANK] = 1;
    CHECK(day_rent_step(day,1) && day->visits[who] == -1);
    bool moved = false;
    for (int t = 0; day->visits[who] <= 0; ++t) {
        CHECK(t < 6*TRIP_LIMIT && day->visits[who] < 0);
        simulate(1);
        if (w->phase == RETURN_HOME && !same(start,w->cell)) moved = true;
    }
    CHECK(moved && hypotf(w->position.x-sill.x,w->position.y-sill.y) < .01f);
    simulate(VISIT_TICKS+DOOR_TICKS);
    CHECK(resident_available(&game,who) && city_step_cost(game.city,w->cell));
    CHECK(day_take_rent(day,who) && day_valid(day));
}

static void move_home(int who, Cell to, int facing)
{
    int lot = day_home_lot(who), from = day_lot_index(day,lot);
    Object o = {lot_kinds[lot],to.x,to.y};
    CHECK(city_check_story(game.city,&game.town,o,from,facing) == PLACE_OK);
    CHECK(day_move_facing(day,&game.town,from,to,facing) && story_layout_changed(&game,o.kind));
    CHECK(same(day->lots[lot],to) && day_lot_facing(day,lot) == facing);
}

// Fill the remaining addresses before opening the rides.
static void complete_roster(void)
{
    const int sites[] = {CHUMINATOR,WORKSHOP,BILL_HOME,HAMMOCK,TOWER_HOME,JELLY_STAND,SALTY_SPITOON};
    day->fishing_done = KEVIN_CATCHES;
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) {
        int kind = sites[i];
        if (kind == WORKSHOP) {
            day->chum_made = day->chum_served = day->wishes[PLANKTON].served = 1;
            day->lab_done = day->work_done[PLANKTON] = 1;
        }
        if (kind == TOWER_HOME) {
            day->wishes[SQUIDWARD].served = 2;
            for (int j = 0; j < QUEST_STEPS; ++j) CHECK(day_quest_claim(day,QUEST_STEPS*PEACE_AT_LAST+j,NULL));
        }
        for (int n = 0; ; ++n) {
            CHECK(n < TOWN_SIZE*TOWN_SIZE);
            Object o = {kind,n%TOWN_SIZE,n/TOWN_SIZE};
            if (city_check_story(game.city,&game.town,o,-1,0) != PLACE_OK) continue;
            CHECK(day_build(day,&game.town,o) && city_sync_story(game.city,&game.town));
            break;
        }
    }
    day->workshop_welcome = 0;
    day->newcomer_line[SQUILLIAM-BILL] = LINES_DONE;
    for (int who = 0; who < RESIDENT_COUNT; ++who) CHECK(day_present(day,who));
    CHECK(day_valid(day));
}

// Follow both walkers concurrently, from their own streets to the two gates.
// Checking only the saved masks would miss a transfer straight onto a ride.
static void walk_to_pier(void)
{
    Cell last[] = {game.neighbors[LENNY],game.neighbors[BOB]};
    for (int t = 0; !day_away(day,LENNY) || !day_away(day,BOB); ++t) {
        CHECK(t < 5*60*SIM_HZ);
        simulate(1);
        for (int who = LENNY; who <= BOB; ++who) {
            Cell *prev = &last[who-LENNY];
            Cell here = game.walkers[who].cell;
            CHECK(ride_busy(day,who) && abs(prev->x-here.x)+abs(prev->y-here.y) <= 1);
            *prev = here;
        }
    }
    for (int kind = 0; kind < RIDE_KINDS; ++kind) {
        const Ride *r = ride(kind);
        CHECK(r->phase == RIDE_ABOARD && (r->visitor == LENNY || r->visitor == BOB));
        CHECK(same(last[r->visitor-LENNY],ride_step(r->kind,r->at,r->facing)));
    }
}

// Use the last row of the picker. First live on the original streets, then
// buy the pier. On the second run, move both homes across the western seam.
static void later_trips(bool outer)
{
    neighborhood(false);
    const Object homes[] = {
        {FRANK_HOME,3,33}, {MARTHA_HOME,8,33}, {TOMMY_HOME,13,33},
        {JOHN_HOME,18,33}, {SUSIE_HOME,23,33}, {TYLER_HOME,28,33},
        {SOPHIE_HOME,3,28}, {LENNY_HOME,23,26}, {BOB_HOME,31,26}
    };
    for (size_t i = 0; i < sizeof homes/sizeof *homes; ++i) {
        Object o = homes[i];
        CHECK(city_check_story(game.city,&game.town,o,-1,0) == PLACE_OK);
        CHECK(day_build(day,&game.town,o) && city_sync_story(game.city,&game.town));
    }
    reload();
    CHECK(!street_layout(&game) && day_present(day,LENNY) && day_present(day,BOB));
    Cell lenny = day->lots[LENNY_LOT], bob = day->lots[BOB_LOT];
    simulate(10*SIM_HZ);
    home_again(LENNY);
    home_again(BOB);
    complete_roster();
    if (outer) {
        CityQuote q;
        CHECK(city_quote(game.city,(Cell){-1,2},&q) && city_purchase(game.city,q));
        for (int y = 18; y < 27; ++y)
            for (int x = -9; x < 0; ++x) {
                Cell c = {x,y};
                if (city_obstacle(game.city,c)) CHECK(city_clear(game.city,c,0));
            }
        day->outer_cleared = true;
        move_home(LENNY,(Cell){-7,20},2);
        move_home(BOB,(Cell){-4,24},3);
    }
    deal(2);
    deal(3);
    clean(2,0);
    clean(3,0);
    CHECK(street_layout(&game));
    CHECK(city_ride_buy(game.city,&game.town,FERRIS_WHEEL,(Cell){38,10},0) == 4096);
    CHECK(city_ride_buy(game.city,&game.town,ROLLERCOASTER,(Cell){36,3},0) == 4097);
    story_neighbors(&game);
    for (int pass = 0; pass < 2; ++pass) {
        int first = pass ? BOB : LENNY, second = pass ? LENNY : BOB;
        const uint64_t both = UINT64_C(0x180000000);
        send(FERRIS_WHEEL,first);
        CHECK(day->riders == resident_bit(first) && !ride_busy(day,second));
        send(ROLLERCOASTER,second);
        CHECK(day->riders == both && !day->aboard && !ride_busy(day,KRABS) && !ride_busy(day,SPONGEBOB));
        simulate(3*SIM_HZ);
        reload();
        for (int who = LENNY; who <= BOB; ++who) {
            CHECK(same(game.walkers[who].cell,game.neighbors[who]));
            CHECK((game.neighbors[who].x < 0) == outer);
        }
        day->saved_at = 100000;
        day->saved_fast = pass;
        catch_up(&game,day->saved_at+SIM_HZ);
        CHECK(day->riders == both && !day->aboard);
        walk_to_pier();
        CHECK(day->aboard == both && day->riders == both);
        int a = ride(FERRIS_WHEEL)->ticks, b = ride(ROLLERCOASTER)->ticks;
        reload();
        CHECK(ride(FERRIS_WHEEL)->visitor == first && ride(ROLLERCOASTER)->visitor == second);
        CHECK(day_away(day,first) && day_away(day,second) && day->aboard == both);
        for (int kind = 0; kind < RIDE_KINDS; ++kind) {
            const Ride *r = ride(kind);
            game.camera.center = project(10,10);
            editor_action(&game,(Action){ACT_RESIDENT,r->visitor});
            CHECK(game.house_selected == r->id && game.house_highlight > 0);
        }
        int elapsed = SIM_HZ*(pass ? 20 : 1);
        catch_up(&game,day->saved_at+SIM_HZ);
        CHECK(ride(FERRIS_WHEEL)->ticks == a-elapsed && ride(ROLLERCOASTER)->ticks == b-elapsed);
        CHECK(city_rides_step(game.city,RIDE_TICKS,false));
        simulate(DOOR_TICKS);
        CHECK(!day->riders && !day->aboard && resident_available(&game,first) && resident_available(&game,second));
        int coins = day->kitchen.coins, xp = day->kitchen.xp;
        go_to(FERRIS_WHEEL);
        choose_button(ACT_RIDE_CLAIM,FERRIS_WHEEL);
        CHECK(day->kitchen.coins == coins+11 && day->kitchen.xp == xp+5);
        CHECK(ride(FERRIS_WHEEL)->phase == RIDE_OPEN && ride(ROLLERCOASTER)->phase == RIDE_PAYS);
        collect(ROLLERCOASTER,!pass);
        home_again(first);
        home_again(second);
        reload();
        CHECK(!city_ride_claim(game.city,4096,NULL) && !city_ride_claim(game.city,4097,NULL));
    }
    for (int kind = 0; kind < RIDE_KINDS; ++kind) {
        Ride old = *ride(kind);
        Cell to = kind ? (Cell){39,2} : (Cell){42,10};
        CHECK(city_ride_move(game.city,&game.town,old.id,to,0) && story_layout_changed(&game,-1));
        reload();
        CHECK(ride(kind)->id == old.id && same(ride(kind)->at,to));
        CHECK(city_ride_move(game.city,&game.town,old.id,old.at,old.facing) && story_layout_changed(&game,-1));
        reload();
        CHECK(ride(kind)->id == old.id && same(ride(kind)->at,old.at));
    }
    if (outer) {
        move_home(LENNY,lenny,0);
        move_home(BOB,bob,0);
        reload();
        CHECK(same(day->lots[LENNY_LOT],lenny) && same(day->lots[BOB_LOT],bob));
    }
}

static void whole_visits(void)
{
    neighborhood(true);
    CHECK(city_ride_buy(game.city,&game.town,FERRIS_WHEEL,(Cell){42,10},0));
    struct timespec now;
    CHECK(wall(&now));
    day->saved_at = (int64_t)now.tv_sec*SIM_HZ;
    CHECK(city_slot_save(game.city,path));
    CHECK(run_game() == EXIT_SUCCESS && closing);
    City *file = NULL;
    CHECK(city_slot_load(&file,path,1) && !remove(path));
    CHECK(city_ride_count(file) == 1 && city_ride(file,0)->phase == RIDE_OPEN);
    city_free(file);
}

int main(void)
{
    static const int shapes[][2] = {{VIEW_W,VIEW_H},{640,360},{2560,1080},{1024,768}};
    remove(path); // A failed run may have left it behind.
    flat_art();
    shop();
    for (int i = 0; i < 4; ++i) buying(shapes[i][0],shapes[i][1]);
    moving();
    doorsteps();
    inviting();
    trips();
    narrow_lane();
    later_trips(false);
    later_trips(true);
    boarding_clock();
    remove("rides-play-test.town1.lck");

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Rides");
    if (!IsWindowReady()) {
        city_free(game.city);
        fprintf(stderr,"No display: skipped the screens and the game's own loop\n");
        return 77;
    }
    art = (Art){0};
    CHECK(art_load(&art));
    changing();
    recover_rewards();
    switch_riders();
    for (int i = 0; i < 4; ++i) {
        CHECK(resize(shapes[i][0],shapes[i][1]));
        street_clicks(shapes[i][0],shapes[i][1]);
        screens(shapes[i][0],shapes[i][1]);
    }
    art_unload(&art);
    CloseWindow();
    whole_visits();
    city_free(game.city);
    remove("rides-play-test.town1.lck");
    return EXIT_SUCCESS;
}
