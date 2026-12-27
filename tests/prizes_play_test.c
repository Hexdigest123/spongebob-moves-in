/* HEX-285, HEX-324: prizes through the player's own controls, from the storage
 * page to the street and back from disk. The last part reads the panels in a
 * hidden window with the game's fonts. Without a display CTest reports the test
 * as skipped after all other checks. */
#include "core/boardwalk.h"
#include "core/city_internal.h"
#include "core/drops.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "editor.h"
#include "render/flyby.h"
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

// This table takes the place of prize_kinds.c: things the Story doesn't sell.
// The clam is the one that can't be turned.
const bool prize_kinds[MAX_KINDS] = {
    [BENCH]=true, [MAILBOX]=true, [HOSPITAL]=true, [CORAL]=true, [LIGHTHOUSE]=true, [CLAM]=true
};

// One frame of input at a time, without a window or device.
typedef enum { UP, PRESS, HOLD, RELEASE } Button;
static Button mouse;
static int key;
static bool shift;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mouse == PRESS)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (mouse == PRESS || mouse == HOLD))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && mouse == RELEASE)
#define IsKeyPressed(k) ((k) == key)
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) ((k) == KEY_LEFT_SHIFT && shift)
#define GetMouseWheelMove() 0
#include "platform/input.c"

// Everything the panels write.
typedef struct { char text[96]; Rectangle box; float size; } Line;
static Line lines[1500]; // An outline alone takes a dozen passes.
static int line_count;
static void say(Font font, const char *text, Vector2 at, float size, float gap, Color tint)
{
    CHECK(line_count < 1500);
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

enum { ALL = 0xffff, DECOR_PAGE = 2 };
static const char path[] = "prizes-play-test.town1";
static Game game;
static Art art;
static Viewport view;
static FirstDay *const day = &game.day;

/* ---- the player ------------------------------------------------------------- */

static bool same(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }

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
            game.pointer = pixel(*at = (Vector2){x,y});
            Action a = menus(&game,&art,false);
            if (a.type == type && (value == ANY || a.value == value)) return true;
        }
    return false;
}

static bool offered(ActionType type, int value) { return find(type,value,&(Vector2){0}); }

static void choose(ActionType type, int value)
{
    Vector2 at;
    CHECK(find(type,value,&at));
    click(at);
}

// B, Decor, Storage.
static void shelf(void)
{
    CHECK(game.panel == NO_PANEL && game.tool == BROWSE);
    press(KEY_B);
    choose(ACT_BUILD_PAGE,DECOR_PAGE);
    choose(ACT_BUILD_PAGE,STORAGE_PAGE);
    CHECK(game.panel == BUILD_PANEL && game.build_page == STORAGE_PAGE && !game.storage_page);
}

// Pick a prize's card, on whichever page it is.
static void take(int slot)
{
    if (game.panel != BUILD_PANEL) shelf();
    while (!offered(ACT_RESTORE_DECOR,PRIZE_OFFER+slot)) choose(ACT_STORAGE_PAGE,game.storage_page+1);
    int facing = day->prizes[slot].facing;
    choose(ACT_RESTORE_DECOR,PRIZE_OFFER+slot);
    CHECK(game.tool == PLACE && game.panel == NO_PANEL && game.moving < 0 && !game.pinned);
    CHECK(game.preview.kind == day->prizes[slot].kind && game.preview_flipped == facing);
}

// The view never leaves the coast, so let one frame pass before aiming.
static void show(Cell c)
{
    game.camera = (TownCamera){project(c.x,c.y),ZOOM_HOME};
    frame((Vector2){VIEW_W/2,VIEW_H/2},UP);
}

// Move the pointer until the preview stands on this cell.
static Vector2 aim(Cell at)
{
    show(at);
    for (int i = 0; i < 81; ++i) {
        Vector2 p = cell_screen(game.camera,at.x+i%9-3,at.y+i/9-3);
        frame(p,UP);
        if (game.over_world && same((Cell){game.preview.x,game.preview.y},at)) return p;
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
    CHECK(offered(ACT_CONFIRM,ANY) == game.pinned);
    return result;
}

static bool stands(int slot, int x, int y, int facing)
{
    Prize p = day->prizes[slot];
    int index = prize_index(day,&game.town,slot);
    return p.placed == 1 && p.x == x && p.y == y && p.facing == facing && index >= 0 &&
           game.town.flipped[index] == facing && town_at(&game.town,footprints,(Cell){x,y}) == index &&
           city_at(game.city,(Cell){x,y});
}

static void put(int slot, int x, int y)
{
    CHECK(try_at(x,y) == PLACE_OK);
    int facing = game.preview_flipped;
    game.dirty = false;
    choose(ACT_CONFIRM,ANY);
    CHECK(game.tool == BROWSE && game.panel == NO_PANEL && game.dirty && stands(slot,x,y,facing));
}

// A point where the prize's own picture answers a click.
static Vector2 on_prize(int slot)
{
    int index = prize_index(day,&game.town,slot);
    CHECK(index >= 0);
    Object o = game.town.objects[index];
    show((Cell){o.x,o.y});
    Rectangle b = object_box(&game,&art,o,game.town.flipped[index]);
    for (int i = 0; i < 49; ++i) {
        Vector2 p = {b.x+b.width*(1+i%7)/8,b.y+b.height*(1+i/7)/8};
        game.pointer = pixel(p);
        if (pick_object(&game,&art,game.pointer) == index && menus(&game,&art,false).type == ACT_NONE) return p;
    }
    CHECK(false);
    return (Vector2){0};
}

static void look_at(int slot)
{
    click(on_prize(slot));
    CHECK(game.panel == DECOR_PANEL && game.decor_index == prize_index(day,&game.town,slot));
}

/* ---- towns -------------------------------------------------------------------- */

static void found(int sectors, bool home)
{
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    day_init(day);
    CHECK(day_town(day,&game.town) && (!home || day_build(day,&game.town,(Object){PINEAPPLE,11,22})));
    if (sectors) day->sectors = sectors;
    day->kitchen.coins = 100000;
    game.city = city_import(day,11);
    CHECK(game.city && city_attach(game.city,day) && day_town(day,&game.town));
    view = viewport_fit(VIEW_W,VIEW_H);
}

static void begin(int sectors) { found(sectors,true); }

static int win(int kind)
{
    CHECK(prize_win(day,kind));
    return prize_count(day,-1)-1;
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

// Everything the first 35 Passport levels bring, so that festivals have started.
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
        {PUFF_HOME,0,16}, {MUSEUM,0,20}, {CHUM_BUCKET,0,29}
    };
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(day,t,sites[i]));
    day->larry_met = 1;
    CHECK(day_build(day,t,(Object){GYM,0,25}) && day_welcome_gene(day) && day_welcome_neptune(day));
    CHECK(passport_claim(day,PASSPORT_LAST,NULL) && day_housing_status(day) == HOUSING_READY);
    CHECK(city_sync_story(game.city,t));
}

static FirstDay kept_day;
static Town kept_town;
static void keep(void) { kept_day = *day, kept_town = game.town; }
static bool untouched(void)
{
    return !memcmp(&kept_day,day,sizeof kept_day) && !memcmp(&kept_town,&game.town,sizeof kept_town);
}

// The same prizes in the same places after a restart.
static void reload(void)
{
    static Town before;
    static Prize prizes[PRIZE_LIMIT];
    before = game.town;
    memcpy(prizes,day->prizes,sizeof prizes);
    City *loaded = NULL;
    CHECK(city_slot_save(game.city,path) && city_slot_load(&loaded,path,99) && !remove(path));
    city_free(game.city);
    game.city = loaded;
    CHECK(city_attach(loaded,day) && day_town(day,&game.town) && city_validate_layout(loaded,&game.town));
    CHECK(!memcmp(prizes,day->prizes,sizeof prizes) && before.count == game.town.count);
    CHECK(!memcmp(before.objects,game.town.objects,(size_t)before.count*sizeof(Object)));
    CHECK(!memcmp(before.flipped,game.town.flipped,(size_t)before.count));
    CHECK(!memcmp(before.paths,game.town.paths,sizeof before.paths));
}

/* ---- one prize's life ------------------------------------------------------------ */

static void everyday(int width, int height)
{
    begin(0);
    view = viewport_fit(width,height);
    enum { FIRST, SECOND, LETTERS, THIRD, CLINIC, ROCK };
    const int won[] = {BENCH,BENCH,MAILBOX,BENCH,HOSPITAL,CLAM};
    for (int i = 0; i < 6; ++i) CHECK(win(won[i]) == i);
    const int coins = day->kitchen.coins, xp = day->kitchen.xp;

    // One card for each kind, and it hands out the oldest copy.
    shelf();
    CHECK(offered(ACT_RESTORE_DECOR,PRIZE_OFFER+FIRST) && offered(ACT_RESTORE_DECOR,PRIZE_OFFER+LETTERS));
    CHECK(offered(ACT_RESTORE_DECOR,PRIZE_OFFER+CLINIC) && offered(ACT_RESTORE_DECOR,PRIZE_OFFER+ROCK));
    CHECK(!offered(ACT_RESTORE_DECOR,PRIZE_OFFER+SECOND) && !offered(ACT_RESTORE_DECOR,PRIZE_OFFER+THIRD));
    CHECK(!offered(ACT_STORAGE_PAGE,ANY));
    keep();
    take(FIRST);
    CHECK(try_at(13,15) == PLACE_OCCUPIED && try_at(18,20) == PLACE_PATH && try_at(8,15) == PLACE_OUTSIDE);
    press(KEY_ENTER); // Nothing is pinned.
    CHECK(game.tool == PLACE && untouched());
    press(KEY_ESCAPE);
    CHECK(game.panel == BUILD_PANEL && game.build_page == STORAGE_PAGE && untouched());
    take(FIRST);
    press(KEY_F);
    CHECK(game.preview_flipped == 1);
    put(FIRST,16,15);
    CHECK(!strcmp(game.message,"Bench placed!") && stands(FIRST,16,15,1));
    take(SECOND);
    put(SECOND,16,17);
    reload();

    // Its panel moves, turns and stores it. Escape leaves everything as it was.
    keep();
    look_at(SECOND);
    CHECK(offered(ACT_FLIP,0) && offered(ACT_STORE_DECOR,PRIZE_OFFER+SECOND));
    CHECK(!offered(ACT_STORE_DECOR,PRIZE_OFFER+FIRST) && !offered(ACT_STORE_DECOR,-1));
    choose(ACT_MOVE,ANY);
    CHECK(try_at(16,15) == PLACE_OCCUPIED && try_at(23,20) == PLACE_OK && untouched());
    press(KEY_ESCAPE);
    CHECK(game.tool == BROWSE && untouched());
    look_at(SECOND);
    choose(ACT_FLIP,0);
    CHECK(game.tool == PLACE && game.pinned && game.preview_flipped == 1 && untouched());
    press(KEY_ESCAPE);
    CHECK(untouched());
    look_at(SECOND);
    choose(ACT_MOVE,ANY);
    put(SECOND,23,20);
    CHECK(!strcmp(game.message,"Moved to a new spot!") && stands(FIRST,16,15,1));

    // F over the bench, then the Move tool.
    frame(on_prize(SECOND),UP);
    press(KEY_F);
    CHECK(game.tool == PLACE && game.pinned && game.preview_flipped == 1);
    press(KEY_ENTER);
    CHECK(game.tool == BROWSE && stands(SECOND,23,20,1) && !strcmp(game.message,"Facing changed!"));
    press(KEY_E);
    show((Cell){23,20});
    click(cell_screen(game.camera,23,20));
    CHECK(game.tool == PLACE && game.moving == prize_index(day,&game.town,SECOND));
    put(SECOND,24,20);
    reload();

    // Put away and taken out again it looks the way it did. The first bench is
    // older than the third, so its card comes back in front.
    look_at(FIRST);
    choose(ACT_STORE_DECOR,PRIZE_OFFER+FIRST);
    CHECK(game.panel == NO_PANEL && !day->prizes[FIRST].placed && day->prizes[FIRST].facing == 1);
    CHECK(!strcmp(game.message,"Bench stored. Find it in Build > Decor > Storage.") && game.dirty);
    CHECK(stands(SECOND,24,20,1) && town_at(&game.town,footprints,(Cell){16,15}) < 0 && !city_at(game.city,(Cell){16,15}));
    reload();
    shelf();
    CHECK(offered(ACT_RESTORE_DECOR,PRIZE_OFFER+FIRST) && !offered(ACT_RESTORE_DECOR,PRIZE_OFFER+THIRD));
    take(FIRST);
    put(FIRST,16,15);
    CHECK(stands(FIRST,16,15,1));

    // Four facings, left and right.
    take(CLINIC);
    put(CLINIC,20,21);
    for (int turn = 0; turn < 8; ++turn) {
        shift = turn >= 4;
        look_at(CLINIC);
        choose(shift ? ACT_TURN_BACK : ACT_FLIP,0);
        press(KEY_ENTER);
        CHECK(day->prizes[CLINIC].facing == (shift ? 7-turn : turn+1)%4 && day_valid(day));
        frame(on_prize(CLINIC),UP);
        press(KEY_F); // Changed our mind.
        CHECK(game.preview_flipped == (day->prizes[CLINIC].facing+(shift ? 3 : 1))%4);
        press(KEY_ESCAPE);
    }
    shift = false;
    CHECK(!day->prizes[CLINIC].facing);
    reload();

    // The clam can't be turned, so nothing offers it.
    take(ROCK);
    press(KEY_F);
    CHECK(!game.preview_flipped && !offered(ACT_FLIP,ANY));
    put(ROCK,25,25);
    frame(on_prize(ROCK),UP);
    press(KEY_F);
    CHECK(game.tool == BROWSE);
    look_at(ROCK);
    CHECK(!offered(ACT_FLIP,ANY) && !offered(ACT_TURN_BACK,ANY) && offered(ACT_MOVE,ANY));
    choose(ACT_STORE_DECOR,PRIZE_OFFER+ROCK);
    CHECK(day->kitchen.coins == coins && day->kitchen.xp == xp && prize_count(day,-1) == 6);
}

// A prize can come before the Pineapple is open, and waits for it like any decoration.
static void early(void)
{
    found(0,false);
    const int slot = win(BENCH);
    for (int i = 0; i < 2; ++i) {
        shelf();
        CHECK(!offered(ACT_RESTORE_DECOR,ANY));
        editor_action(&game,(Action){ACT_RESTORE_DECOR,PRIZE_OFFER+slot});
        CHECK(game.tool == BROWSE && game.panel == BUILD_PANEL);
        press(KEY_ESCAPE);
        if (!i) CHECK(city_begin_build(game.city,day,&game.town,(Object){PINEAPPLE,11,22},0));
        CHECK(!day_built(day,PINEAPPLE_LOT));
    }
    reload();
    CHECK(day_skip_build(day,PINEAPPLE_LOT) && city_sync_story(game.city,&game.town));
    take(slot);
    put(slot,16,15);
}

/* ---- a full shelf ------------------------------------------------------------------- */

// Story decorations, prizes and festival pennants share the pages.
static void pages(void)
{
    neighborhood();
    const int won[] = {BENCH,MAILBOX,CORAL,BENCH,HOSPITAL,LIGHTHOUSE,CLAM,CORAL,BENCH};
    for (int i = 0; i < 9; ++i) win(won[i]);
    CHECK(day_build(day,&game.town,(Object){WANTED_POSTER,20,18}) && day_store_decor(day,&game.town,POSTER_LOT));
    CHECK(city_sync_story(game.city,&game.town) && city_pennant_award(game.city));
    CHECK(decoration_count(&game) == 11 && storage_cards(&game) == 8);
    shelf();
    CHECK(offered(ACT_RESTORE_DECOR,POSTER_LOT) && offered(ACT_RESTORE_DECOR,PRIZE_OFFER+5));
    CHECK(!offered(ACT_RESTORE_DECOR,PRIZE_OFFER+6) && !offered(ACT_PENNANT_RESTORE,ANY));
    CHECK(!offered(ACT_STORAGE_PAGE,-1) && offered(ACT_STORAGE_PAGE,1));
    choose(ACT_STORAGE_PAGE,1);
    CHECK(offered(ACT_RESTORE_DECOR,PRIZE_OFFER+6) && offered(ACT_PENNANT_RESTORE,1));
    CHECK(!offered(ACT_RESTORE_DECOR,POSTER_LOT) && !offered(ACT_STORAGE_PAGE,2));
    press(KEY_ESCAPE);
    // The festival's button opens the page with the pennants, behind all prizes.
    press(KEY_B);
    choose(ACT_CITY,ANY);
    choose(ACT_CITY_TAB,CITY_PROJECTS);
    choose(ACT_FESTIVAL_STORAGE,ANY);
    CHECK(game.panel == BUILD_PANEL && game.build_page == STORAGE_PAGE && game.storage_page == 1);
    CHECK(offered(ACT_PENNANT_RESTORE,1));
    // Escape from a preview leads back to the same page.
    take(6);
    press(KEY_ESCAPE);
    CHECK(game.panel == BUILD_PANEL && game.storage_page == 1);
    take(6);
    put(6,22,22);

    // The pennants are alone on the second page now. Their card still works.
    shelf();
    choose(ACT_STORAGE_PAGE,1);
    choose(ACT_PENNANT_RESTORE,1);
    CHECK(game.tool == PLACE && game.preview.kind == FESTIVAL_PENNANTS);
    CHECK(try_at(24,22) == PLACE_OK);
    choose(ACT_CONFIRM,ANY);
    CHECK(city_pennant(game.city,0)->placed && !stored_pennants(&game));
    shelf();
    CHECK(!offered(ACT_STORAGE_PAGE,ANY) && storage_cards(&game) == 6);

    // With only prizes left the last card goes with its last copy.
    choose(ACT_RESTORE_DECOR,POSTER_LOT);
    CHECK(try_at(20,18) == PLACE_OK);
    choose(ACT_CONFIRM,ANY);
    const int rest[] = {0,3,8,1,2,7,4,5};
    for (int i = 0; i < 8; ++i) {
        take(rest[i]);
        put(rest[i],9+3*i,30);
    }
    CHECK(!decoration_count(&game) && !storage_cards(&game));
    shelf();
    CHECK(!offered(ACT_RESTORE_DECOR,ANY) && day_valid(day));

    // Winning more fills the page while it's open, the whole list at once.
    while (prize_win(day,CORAL)) {}
    CHECK(prize_count(day,-1) == PRIZE_LIMIT && storage_cards(&game) == 1);
    take(9);
    put(9,9,34);
    CHECK(decoration_count(&game) == PRIZE_LIMIT-10);
}

// The last prize has the highest number a button can name. Everything else is in town.
static void full_list(void)
{
    begin(ALL);
    const int last = PRIZE_LIMIT-1;
    while (prize_win(day,CORAL)) {}
    for (int i = 0, next = 0; next < last; ++i) {
        const Object o = {CORAL,i%TOWN_SIZE,i/TOWN_SIZE};
        CHECK(i < 34*TOWN_SIZE);
        if (city_check_story(game.city,&game.town,o,-1,0) != PLACE_OK) continue;
        CHECK(prize_place(day,&game.town,next++,o,0) && city_sync_story(game.city,&game.town));
    }
    CHECK(decoration_count(&game) == 1 && storage_cards(&game) == 1);
    take(last);
    put(last,20,34);
    reload();
    CHECK(stands(last,20,34,0) && !decoration_count(&game));
    look_at(last);
    choose(ACT_STORE_DECOR,PRIZE_OFFER+last);
    CHECK(!day->prizes[last].placed && prizes_placed(day) == last && decoration_count(&game) == 1);

    // No other number does anything.
    shelf();
    keep();
    const int none[] = {INT_MIN,-1,PRIZE_OFFER-1,PRIZE_OFFER,PRIZE_OFFER+PRIZE_LIMIT,INT_MAX};
    for (int i = 0; i < 6; ++i) {
        editor_action(&game,(Action){ACT_RESTORE_DECOR,none[i]});
        CHECK(game.tool == BROWSE && !game.restore_lot);
        editor_action(&game,(Action){ACT_STORE_DECOR,none[i]});
        CHECK(game.panel == BUILD_PANEL && untouched());
    }
}

/* ---- the edges of the town -------------------------------------------------------------- */

static void street_pickup(void)
{
    neighborhood();
    int clinic = win(HOSPITAL);
    deal(-1,0);
    clear_site(-9,0,9,9);
    CHECK(outfit_earn(day,OUTFIT_ABRASIVE) && outfit_wear(day,SPONGEBOB,OUTFIT_ABRASIVE));
    CHECK(day_tuxedo_start(day) && day_critic_start(day));
    day->ship_start = INT64_C(51000000000);
    day->ship_ms = INT64_C(5000000000);
    Cell at = {-4,3};
    CHECK(drop_offer(day,&game.town,game.city,at,51,0));
    day->drops[0].item = FOOD_KELP; // Rolled by the earlier writer, before any harvest.
    CHECK(drop_claim(day,game.city,51,NULL) && !day->kelp_harvests);
    CHECK(drop_offer(day,&game.town,game.city,at,52,0) && same(day->drops[0].at,at));
    take(clinic);
    put(clinic,at.x,at.y);
    CHECK(!day->drops[0].stored && same(day->drops[0].at,(Cell){-4,2}));
    CHECK(day_critic_arrive(day));
    reload();
    CHECK(stands(clinic,at.x,at.y,0) && same(day->drops[0].at,(Cell){-4,2}));
    CHECK(day->supply.kelp == 1 && day->ship_ms == INT64_C(5000000000));
    CHECK(outfit_worn(day,SPONGEBOB) == OUTFIT_ABRASIVE && day->critic.phase == CRITIC_LOOKING);
    CHECK(day_tuxedo_running(day) && !street_stroller(&game,SQUIDWARD) && !street_stroller(&game,GENE));
    CHECK(day_work_enter(day,SQUIDWARD) && !street_stroller(&game,SQUIDWARD));
    CHECK(drop_claim(day,game.city,52,NULL) && !drop_claim(day,game.city,51,NULL));
    reload();
    CHECK(day->tuxedo.phase == WORK_INSIDE && !drop_count(day) && !drop_claim(day,game.city,52,NULL));
}

static void edges(void)
{
    begin(ALL);
    int clinic = win(HOSPITAL), bench = win(BENCH);
    deal(-1,0);
    deal(4,1);
    clear_site(-9,0,9,9);
    take(clinic);
    CHECK(try_at(-10,3) == PLACE_OUTSIDE);
    put(clinic,-1,3); // One column of it is on the old map.
    reload();
    CityId id = city_at(game.city,(Cell){-1,3});
    CHECK(id && city_at(game.city,(Cell){0,5}) == id);
    look_at(clinic);
    choose(ACT_FLIP,0);
    press(KEY_ENTER);
    CHECK(day->prizes[clinic].facing == 1 && !day_owned(day,(Cell){day->prizes[clinic].x,3}));
    reload();

    // Crates are in the way on the boardwalk. Next to them it's half on sand, half on planks.
    int crate = 10;
    while (!city_obstacle(game.city,(Cell){36,crate})) ++crate;
    CHECK(crate < 18);
    look_at(clinic);
    choose(ACT_MOVE,ANY);
    CHECK(try_at(35,crate-1) == PLACE_OCCUPIED && try_at(44,12) == PLACE_OUTSIDE);
    clear_site(36,9,9,9);
    CHECK(game.preview_flipped == 1);
    put(clinic,34,13);
    CHECK(city_ground(game.city,(Cell){35,13}) == GROUND_SAND && city_ground(game.city,(Cell){36,13}) == GROUND_PLANKS);
    CHECK(city_at(game.city,(Cell){36,14}) == city_at(game.city,(Cell){34,13}));
    reload();
    take(bench);
    CHECK(try_at(36,13) == PLACE_OCCUPIED);
    put(bench,44,17);
    reload();
    look_at(clinic);
    choose(ACT_STORE_DECOR,PRIZE_OFFER+clinic);
    CHECK(!city_at(game.city,(Cell){36,13}) && stands(bench,44,17,0));
    reload();
}

/* ---- roads, plants and jobs beside it ------------------------------------------------------ */

static void neighbors(void)
{
    begin(ALL);
    CHECK(day_clear(day,(Cell){26,9},0));
    int bench = win(BENCH), box = win(MAILBOX);
    take(bench);
    put(bench,25,22);

    // A stroke goes up to the bench and carries on behind it. Undo takes back only that.
    keep();
    press(KEY_R);
    show((Cell){25,22});
    drag(cell_screen(game.camera,22,22),cell_screen(game.camera,28,22));
    for (int x = 22; x <= 28; ++x) CHECK(game.town.paths[22][x] == (x != 25));
    CHECK(stands(bench,25,22,0) && day_valid(day));
    choose(ACT_UNDO,ANY);
    CHECK(untouched());
    drag(cell_screen(game.camera,22,22),cell_screen(game.camera,28,22));
    press(KEY_ESCAPE);
    CHECK(game.tool == BROWSE);
    reload();

    // Streets on both sides keep the mailbox out, and it keeps the next one away.
    take(box);
    CHECK(try_at(24,22) == PLACE_PATH);
    put(box,25,23);
    press(KEY_R);
    drag(cell_screen(game.camera,25,25),cell_screen(game.camera,25,22));
    CHECK(game.town.paths[25][25] && game.town.paths[24][25] && !game.town.paths[23][25]);
    press(KEY_ESCAPE);

    // Whatever grows under a prize waits there. A click finds the prize, and the
    // brush only takes the pieces around it.
    begin(ALL);
    CHECK(day_clear(day,(Cell){26,9},0));
    bench = win(BENCH);
    Cell c = {-1,-1};
    SceneryHit under, beside;
    for (int i = 0; i < 6*6 && c.x < 0; ++i) {
        Cell a = {26+i%6,26+i/6}, b = {a.x+1,a.y};
        if (scenery_piece(&game,&art,a,0,&under) && scenery_piece(&game,&art,b,0,&beside)) c = a;
    }
    CHECK(c.x >= 0);
    take(bench);
    put(bench,c.x,c.y);
    CHECK(!scenery_piece(&game,&art,c,0,NULL) && scenery_piece(&game,&art,(Cell){c.x+1,c.y},0,NULL));
    look_at(bench);
    press(KEY_ESCAPE);
    press(KEY_C);
    CHECK(game.tool == CLEAR_BRUSH);
    show(c);
    drag(cell_screen(game.camera,c.x-1,c.y),cell_screen(game.camera,c.x+2,c.y));
    CHECK(game.brush.count > 0);
    for (int i = 0; i < game.brush.count; ++i) CHECK(!same(game.brush.items[i].cell,c));
    choose(ACT_BRUSH_APPLY,ANY);
    press(KEY_ESCAPE);
    CHECK(game.tool == BROWSE && stands(bench,c.x,c.y,0) && !day_cleared(day,c,0));
    look_at(bench);
    choose(ACT_STORE_DECOR,PRIZE_OFFER+bench);
    CHECK(scenery_piece(&game,&art,c,0,&beside) && beside.kind == under.kind);
}

/* ---- residents ------------------------------------------------------------------------------- */

// They step aside for a prize and walk around it, never through it.
static void strolling(void)
{
    enum { WALKERS = 5, WON = 24, MINUTES = 8 };
    static const int who[WALKERS] = {SPONGEBOB,PATRICK,SQUIDWARD,SANDY,DAVE};
    neighborhood();
    for (int i = 0; i < WON; ++i) win(i%6 ? BENCH : i%4 ? HOSPITAL : LIGHTHOUSE);
    game.walk_seed = 1357;
    story_neighbors(&game);
    for (int i = 0; i < WALKERS; ++i) game.neighbors[who[i]] = (Cell){12+4*i,27+i%2};
    walk_reset(&game);

    // The first five land right on the residents, the others all around them.
    for (int i = 0, site = 0; i < WON; ++i) {
        Cell c = game.walkers[who[i%WALKERS]].cell;
        if (i >= WALKERS) do {
            c = (Cell){10+site%8*3,26+site/8*3};
            CHECK(++site < 8*4);
        } while (city_check_story(game.city,&game.town,(Object){day->prizes[i].kind,c.x,c.y},-1,0) != PLACE_OK);
        take(i);
        put(i,c.x,c.y);
        for (int k = 0; k < WALKERS; ++k) {
            Cell at = game.walkers[who[k]].cell;
            CHECK(town_at(&game.town,footprints,at) < 0 && city_step_cost(game.city,at));
        }
    }
    int walked = 0, beside = 0;
    for (int t = 0; t < MINUTES*60*SIM_HZ; ++t) {
        walk_step(&game,1);
        for (int k = 0; k < WALKERS; ++k) {
            const Walker *w = &game.walkers[who[k]];
            if (w->at_work || w->offsite || w->phase != STROLL) continue;
            Cell at = {(int)floorf(w->position.x+.5f),(int)floorf(w->position.y+.5f)};
            CHECK(town_at(&game.town,footprints,at) < 0);
            walked += w->elapsed > 0;
            bool near = false;
            for (int i = 0; i < 4; ++i) {
                Cell side = {at.x+(i == 0)-(i == 1),at.y+(i == 2)-(i == 3)};
                near |= prize_slot(day,&game.town,town_at(&game.town,footprints,side)) >= 0;
            }
            beside += near;
        }
    }
    CHECK(walked > 1000 && beside > 1000);
}

/* ---- what it says ------------------------------------------------------------------------------ */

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

// Shrunk by at most a third, and inside its part of the panel.
static void reads(const char *text, float full, Rectangle area)
{
    for (int i = 0; i < line_count; ++i) {
        Rectangle b = lines[i].box;
        if (strcmp(lines[i].text,text)) continue;
        if (lines[i].size > full*2/3 && b.x >= area.x && b.y >= area.y &&
            b.x+b.width <= area.x+area.width && b.y+b.height <= area.y+area.height) return;
        fprintf(stderr,"%s: size %g at %g,%g to %g,%g\n",text,lines[i].size,b.x,b.y,b.x+b.width,b.y+b.height);
        CHECK(false);
    }
    fprintf(stderr,"Not on screen: %s\n",text);
    CHECK(false);
}

// Beside the picture on card number i of six.
static Rectangle card_text(int i) { return (Rectangle){640+(i%3-1)*340-30,247+185*(i/3)+12,184,88}; }

static void words(int width, int height)
{
    found(0,false);
    view = viewport_fit(width,height);
    win(BENCH);
    shelf();
    read_screen();
    reads("Bench",28,(Rectangle){610,281,184,88});
    reads("1 x 1   /   1 left",24,(Rectangle){610,281,184,88});
    reads("Finish the Pineapple",25,(Rectangle){614,371,176,54});

    begin(ALL);
    view = viewport_fit(width,height);
    const int won[] = {BENCH,MAILBOX,CORAL,BENCH,HOSPITAL,LIGHTHOUSE,CLAM,CORAL,BENCH};
    for (int i = 0; i < 9; ++i) win(won[i]);
    while (prize_win(day,CORAL)) {}
    day->prizes[4].facing = 1; // Wider than deep.
    CHECK(day_build(day,&game.town,(Object){WANTED_POSTER,20,18}) && day_store_decor(day,&game.town,POSTER_LOT));
    CHECK(city_sync_story(game.city,&game.town) && city_pennant_award(game.city));
    shelf();
    read_screen();
    reads("Storage (258)",28,(Rectangle){901,625,238,50});
    reads("Decoration storage    1 / 2",32,(Rectangle){340,185,600,52});
    static const char *const cards[][2] = {
        {"Wanted Poster","1 x 1"}, {"Bench","1 x 1   /   3 left"}, {"Mailbox","1 x 1   /   1 left"},
        {"Tube Coral","1 x 1   /   249 left"}, {"Hospital","3 x 2   /   1 left"}, {"Lighthouse","2 x 2   /   1 left"},
        {"Giant Clam","1 x 1   /   1 left"}, {"Festival Pennants","1 x 1   /   #1"}
    };
    for (int i = 0; i < 6; ++i) {
        reads(cards[i][0],28,card_text(i));
        reads(cards[i][1],24,card_text(i));
    }
    choose(ACT_STORAGE_PAGE,1);
    read_screen();
    for (int i = 0; i < 2; ++i) {
        Rectangle area = {640+(i-.5f)*340-30,269+12,184,88};
        reads(cards[6+i][0],28,area);
        reads(cards[6+i][1],24,area);
    }

    // The banner while placing, then the panel in town.
    const Rectangle banner = {400,view_bounds().y+18,480,100};
    take(6);
    try_at(22,22);
    read_screen();
    reads("Place Giant Clam",40,banner);
    choose(ACT_CONFIRM,ANY);
    look_at(6);
    read_screen();
    reads("Giant Clam",42,(Rectangle){420,79,440,86});
    reads("You earned it!",39,(Rectangle){630,220,340,70});
    reads("Now the whole town can see it.",31,(Rectangle){630,290,340,66});
    reads("Put away",31,(Rectangle){808,492,164,66});
    press(KEY_ESCAPE);
    look_at(6);
    choose(ACT_MOVE,ANY);
    try_at(23,22);
    read_screen();
    reads("Move Giant Clam",40,banner);
    press(KEY_ESCAPE);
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
    for (int i = 0; i < 4; ++i) everyday(shapes[i][0],shapes[i][1]);
    early();
    pages();
    full_list();
    street_pickup();
    edges();
    neighbors();
    strolling();

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Prizes");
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
