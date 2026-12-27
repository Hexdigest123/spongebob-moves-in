/* HEX-279, HEX-300: the wardrobe through the player's own clicks and keys, from the locked
 * cards and Squidward's search to a change of clothes. No window, sound or save folder. */
#include "core/city.h"
#include "core/day_codec.h"
#include "core/level.h"
#include "core/outfits.h"
#include "editor.h"
#include "ui/widgets.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// One frame of input at a time.
typedef enum { UP, PRESS, HOLD, RELEASE } Button;
static Button mouse;
static int key;
static bool shift;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mouse == PRESS)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (mouse == PRESS || mouse == HOLD))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && mouse == RELEASE)
#define IsKeyPressed(k) ((k) == key)
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) (shift && (k) == KEY_LEFT_SHIFT)
#define GetMouseWheelMove() 0
#include "platform/input.c"

static Game game;
static Art art;
static Viewport view;
static FirstDay *const day = &game.day;

/* ---- the player ------------------------------------------------------------------ */

// A mouse only ever stands on a whole pixel of the window.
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
enum { ANY = INT_MIN };
static bool find(ActionType type, int value, Vector2 *at)
{
    for (float y = 5; y < VIEW_H; y += 10)
        for (float x = 5; x < VIEW_W; x += 10) {
            *at = (Vector2){x,y};
            game.pointer = pixel(*at);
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

static void select_resident(int who)
{
    CHECK(game.panel == NO_PANEL);
    editor_action(&game,(Action){ACT_RESIDENT,who});
}

// Through the row in the action menu, which is the last one.
static void open_wardrobe(int who)
{
    select_resident(who);
    CHECK(game.activity_open);
    Rectangle b = game.activity_box;
    CHECK(b.y >= 167 && b.y+b.height <= 548);
    game.pointer = (Vector2){b.x+b.width/2,b.y+b.height-20};
    Action row = menus(&game,&art,false);
    CHECK(row.type == ACT_OUTFITS && row.value == who);
    click(game.pointer);
    CHECK(game.panel == WARDROBE_PANEL && game.wardrobe == who && !game.activity_open);
}

static void close_wardrobe(void)
{
    press(KEY_ESCAPE);
    CHECK(game.panel == NO_PANEL);
}

// What one live step does with the clock, the walkers and the announcements.
static void live(int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        if (game.discovery_ticks > 0 && game.panel == NO_PANEL && game.tool == BROWSE && game.drag_food < 0)
            --game.discovery_ticks;
        walk_step(&game,1);
        day_advance(day,1,game.fast);
        game.cue = CUE_NONE;
        story_outfits(&game);
    }
}

static bool board(int outfit)
{
    return game.discovery_ticks > 0 && game.new_outfit == outfit+1;
}

/* ---- towns ------------------------------------------------------------------------ */

static int reach(int level)
{
    int xp = 0;
    while (town_level(xp).number < level) ++xp;
    return xp;
}

static void begin(bool neighbors)
{
    game_init(&game);
    game.mode = STORY;
    day_init(day);
    Town *t = &game.town;
    CHECK(day_town(day,t) && day_build(day,t,(Object){PINEAPPLE,11,22}));
    day->kitchen.coins = 50000;
    if (neighbors) {
        day->harvests = 63;
        day->kitchen.stock[BURGER] = 1;
        CHECK(day_build(day,t,(Object){DAVE_HOME,20,21}) && day_deliver(day,DAVE,0,NULL));
        CHECK(day_build(day,t,(Object){BAKERY,20,9}) && day_expand(day,1));
        CHECK(day_start_clearing(day,(Cell){26,9},0,CLAM,NULL));
        CHECK(day_build(day,t,(Object){ROCK_HOME,15,1}) && day_build(day,t,(Object){MOAI,10,1}));
    }
    CHECK(day_valid(day) && town_level(day->kitchen.xp).number < ABRASIVE_LEVEL);
    story_neighbors(&game);
    story_camera(&game.camera);
    game.outfits_seen = day->outfits;
    game.dirty = false;
    view = viewport_fit(VIEW_W,VIEW_H);
}

/* ---- the panel --------------------------------------------------------------------- */

static void locked(void)
{
    begin(false);
    // Mr. Krabs has nothing to show yet.
    select_resident(KRABS);
    CHECK(!offered(ACT_OUTFITS,ANY));
    open_wardrobe(SPONGEBOB);
    static FirstDay before;
    before = *day;
    CHECK(!offered(ACT_WEAR,ANY) && !offered(ACT_OUTFITS,ANY) && !offered(ACT_TUXEDO_PANEL,ANY));
    CHECK(wardrobe_card(&game,0).type == ACT_BLOCK && wardrobe_card(&game,1).type == ACT_BLOCK);
    CHECK(wardrobe_card(&game,2).type == ACT_NONE && wardrobe_card(&game,-1).type == ACT_NONE);
    // Neither key nor an action sent past the panel puts on a locked outfit.
    static const int keys[] = {KEY_ONE,KEY_TWO,KEY_THREE,KEY_KP_2,KEY_TAB,KEY_ENTER};
    for (size_t i = 0; i < sizeof keys/sizeof *keys; ++i) press(keys[i]);
    editor_action(&game,(Action){ACT_WEAR,OUTFIT_ABRASIVE});
    editor_action(&game,(Action){ACT_WEAR,OUTFIT_COUNT});
    editor_action(&game,(Action){ACT_WEAR,INT_MIN});
    CHECK(game.panel == WARDROBE_PANEL && !game.dirty && !memcmp(&before,day,sizeof before));
    // The town runs on, and Space still changes its speed.
    press(KEY_SPACE);
    CHECK(game.fast && game.panel == WARDROBE_PANEL);
    choose(ACT_CLOSE,0);
    CHECK(game.panel == NO_PANEL);
    // Actions for other panels, tools and modes don't open it.
    game.panel = PAUSE_PANEL;
    editor_action(&game,(Action){ACT_OUTFITS,SPONGEBOB});
    CHECK(game.panel == PAUSE_PANEL);
    game.panel = NO_PANEL;
    static const int others[] = {PATRICK,SQUIDWARD,KRABS,DAVE,RESIDENT_COUNT,-1};
    for (size_t i = 0; i < sizeof others/sizeof *others; ++i) {
        editor_action(&game,(Action){ACT_OUTFITS,others[i]});
        editor_action(&game,(Action){ACT_TUXEDO_PANEL,others[i]});
        CHECK(game.panel == NO_PANEL);
    }
}

static void tabs(void)
{
    begin(true);
    select_resident(PATRICK);
    CHECK(!offered(ACT_OUTFITS,ANY));
    open_wardrobe(SPONGEBOB);
    choose(ACT_OUTFITS,SQUIDWARD);
    CHECK(game.wardrobe == SQUIDWARD);
    press(KEY_TAB);
    CHECK(game.wardrobe == SPONGEBOB);
    static const int order[] = {SPONGEBOB,PATRICK,SQUIDWARD,KRABS,SPONGEBOB};
    for (int i = 0; i < OUTFIT_COUNT; ++i) CHECK(outfit_earn(day,i));
    for (int i = 1; i < 5; ++i) {
        press(KEY_TAB);
        CHECK(game.wardrobe == order[i]);
    }
    shift = true;
    for (int i = 3; i >= 0; --i) {
        press(KEY_TAB);
        CHECK(game.wardrobe == order[i]);
    }
    shift = false;
    close_wardrobe();
}

// Every card and tab can be hit on whole pixels, from the smallest window to a wide one.
static void windows(void)
{
    static const struct { int width, height; } sizes[] = {{1280,720},{640,360},{2560,1080},{1024,768},{1366,768}};
    static const int who[] = {SPONGEBOB,PATRICK,SQUIDWARD,KRABS};
    begin(true);
    for (int i = 0; i < OUTFIT_COUNT; ++i) CHECK(outfit_earn(day,i));
    open_wardrobe(KRABS);
    for (size_t s = 0; s < sizeof sizes/sizeof *sizes; ++s) {
        view = viewport_fit(sizes[s].width,sizes[s].height);
        for (int i = 0; i < 4; ++i) {
            choose(ACT_OUTFITS,who[i]);
            CHECK(game.wardrobe == who[i]);
            int list[OUTFIT_COUNT], n = outfits_shown(day,who[i],list);
            CHECK(n == (i == 0 ? 5 : i == 1 ? 3 : i == 2 ? 2 : 1));
            for (int k = 0; k < n; ++k) {
                choose(ACT_WEAR,list[k]);
                CHECK(outfit_worn(day,who[i]) == list[k] && !offered(ACT_WEAR,list[k]));
            }
            choose(ACT_WEAR,-1);
            CHECK(outfit_worn(day,who[i]) == -1);
            // The keys pick the same cards.
            for (int k = n; k >= 0; --k) {
                press(k%2 ? KEY_ONE+k : KEY_KP_1+k);
                CHECK(outfit_worn(day,who[i]) == (k ? list[k-1] : -1));
            }
        }
    }
    view = viewport_fit(VIEW_W,VIEW_H);
    choose(ACT_CLOSE,0);
    CHECK(game.panel == NO_PANEL && !day->outfits_worn);
}

/* ---- from the search to the change of clothes ---------------------------------------- */

static void look_home(void)
{
    game.camera = (TownCamera){project(11,2),ZOOM_HOME};
}

static void search(void)
{
    begin(true);
    // The row in his menu and the card in his wardrobe lead to the same job.
    select_resident(SQUIDWARD);
    CHECK(offered(ACT_WORK_PANEL,SQUIDWARD));
    choose(ACT_TUXEDO_PANEL,SQUIDWARD);
    CHECK(game.panel == WORK_PANEL && game.worker == SQUIDWARD && game.tuxedo_preview);
    press(KEY_ESCAPE);
    CHECK(game.panel == NO_PANEL);
    open_wardrobe(SQUIDWARD);
    choose(ACT_TUXEDO_PANEL,SQUIDWARD);
    CHECK(game.panel == WORK_PANEL);
    press(KEY_ESCAPE);
    CHECK(game.panel == WARDROBE_PANEL && game.wardrobe == SQUIDWARD);
    press(KEY_TWO);
    CHECK(game.panel == WORK_PANEL && game.tuxedo_preview);
    // An ordinary start or claim can't slip through this panel, and the other way round.
    editor_action(&game,(Action){ACT_WORK_START,SQUIDWARD});
    editor_action(&game,(Action){ACT_TUXEDO_CLAIM,SQUIDWARD});
    editor_action(&game,(Action){ACT_TUXEDO_START,SPONGEBOB});
    CHECK(!day->work[SQUIDWARD].phase && !day->tuxedo.phase && game.panel == WORK_PANEL);
    // He finishes his meal first.
    game.meals[SQUIDWARD].left = 5;
    CHECK(!offered(ACT_TUXEDO_START,SQUIDWARD));
    editor_action(&game,(Action){ACT_TUXEDO_START,SQUIDWARD});
    CHECK(!day->tuxedo.phase && game.panel == WORK_PANEL);
    game.meals[SQUIDWARD].left = 0;
    choose(ACT_TUXEDO_START,SQUIDWARD);
    CHECK(game.panel == NO_PANEL && game.dirty && day->tuxedo.phase == WORK_GOING && strstr(game.message,"tuxedo"));

    // His menu still opens on the way: the parade has to wait, the outfits don't.
    select_resident(SQUIDWARD);
    CHECK(!offered(ACT_WORK_PANEL,SQUIDWARD) && offered(ACT_OUTFITS,SQUIDWARD));
    choose(ACT_TUXEDO_PANEL,SQUIDWARD);
    CHECK(game.panel == WORK_PANEL && !offered(ACT_TUXEDO_START,ANY));
    press(KEY_ESCAPE);
    game.focus_left = 0;
    game.activity_open = false;
    int steps = 0;
    while (day->tuxedo.phase == WORK_GOING && steps < 60*SIM_HZ) live(1), ++steps;
    CHECK(day->tuxedo.phase == WORK_INSIDE && steps > SIM_HZ && !resident_available(&game,SQUIDWARD));

    // The timer and his house open the job. Rent that's due comes first.
    look_home();
    choose(ACT_TUXEDO_PANEL,SQUIDWARD);
    CHECK(game.panel == WORK_PANEL && !offered(ACT_TUXEDO_START,ANY) && !offered(ACT_TUXEDO_CLAIM,ANY));
    press(KEY_ESCAPE);
    int house = day_lot_index(day,SQUIDWARD_LOT);
    story_click(&game,house);
    CHECK(game.panel == WORK_PANEL && game.tuxedo_preview);
    press(KEY_ESCAPE);
    int left = day->squidward_rent, coins = day->kitchen.coins;
    CHECK(left > 0);
    day->squidward_rent = 0;
    story_click(&game,house);
    CHECK(game.panel == NO_PANEL && day->kitchen.coins > coins && day->squidward_rent > 0);

    game.fast = true;
    for (int i = 0; i <= TUXEDO_TICKS/20 && day->tuxedo.phase == WORK_INSIDE; ++i) live(1);
    CHECK(day->tuxedo.phase == WORK_READY && !day->outfits);
    // His next rent fell due during that hour, so he goes back in for it once.
    for (int i = 0; i < 2*TRIP_LIMIT && (day->visits[SQUIDWARD] || !resident_available(&game,SQUIDWARD)); ++i) live(1);
    CHECK(resident_available(&game,SQUIDWARD) && day->tuxedo.phase == WORK_READY);
    // The pickup waits at his house. With a full wallet it stays there.
    coins = day->kitchen.coins;
    int xp = day->kitchen.xp;
    day->kitchen.coins = INT_MAX;
    look_home();
    game.focus_left = 0;
    game.activity_open = false;
    choose(ACT_TUXEDO_CLAIM,SQUIDWARD);
    CHECK(day->tuxedo.phase == WORK_READY && !day->outfits);
    day->kitchen.coins = coins;
    game.dirty = false;
    // The view may move on while the button is down.
    Vector2 at;
    CHECK(find(ACT_TUXEDO_CLAIM,SQUIDWARD,&at));
    frame(at,PRESS);
    game.camera.center.x += 300;
    frame(at,RELEASE);
    CHECK(!day->tuxedo.phase && outfit_owned(day,OUTFIT_TUXEDO) && game.dirty && game.cue == CUE_COLLECT);
    CHECK(day->kitchen.coins == coins+65 && day->kitchen.xp == xp+14 && strstr(game.message,"+65 coins   +14 XP"));
    CHECK(!offered(ACT_TUXEDO_CLAIM,ANY) && !offered(ACT_TUXEDO_PANEL,ANY));

    // The board leads straight to the new clothes, and trying them on isn't automatic.
    CHECK(!game.discovery_ticks);
    live(1);
    CHECK(board(OUTFIT_TUXEDO) && outfit_worn(day,SQUIDWARD) == -1);
    game.pointer = (Vector2){640,553};
    CHECK(menus(&game,&art,false).type == ACT_OUTFITS);
    click((Vector2){640,553});
    CHECK(game.panel == WARDROBE_PANEL && game.wardrobe == SQUIDWARD && !game.discovery_ticks);
    game.dirty = false;
    press(KEY_TWO);
    CHECK(outfit_worn(day,SQUIDWARD) == OUTFIT_TUXEDO && game.dirty && game.cue == CUE_TAP);
    game.dirty = false;
    press(KEY_TWO);
    editor_action(&game,(Action){ACT_WEAR,OUTFIT_TUXEDO});
    CHECK(outfit_worn(day,SQUIDWARD) == OUTFIT_TUXEDO && !game.dirty);
    press(KEY_ONE);
    CHECK(outfit_worn(day,SQUIDWARD) == -1 && game.dirty);
    choose(ACT_WEAR,OUTFIT_TUXEDO);
    CHECK(outfit_worn(day,SQUIDWARD) == OUTFIT_TUXEDO && day_valid(day));
    close_wardrobe();
    // Found once, the search is gone from his menu.
    select_resident(SQUIDWARD);
    CHECK(offered(ACT_OUTFITS,SQUIDWARD) && offered(ACT_WORK_PANEL,SQUIDWARD) && !offered(ACT_TUXEDO_PANEL,ANY));
    editor_action(&game,(Action){ACT_TUXEDO_PANEL,SQUIDWARD});
    CHECK(game.panel == NO_PANEL);
    live(10*SIM_HZ);
    CHECK(!game.discovery_ticks);
}

// Clothes change while somebody works indoors, where nobody can click them.
static void at_work(void)
{
    begin(true);
    CHECK(outfit_earn(day,OUTFIT_SQUIDWARD_SANTA));
    game.outfits_seen = day->outfits;
    CHECK(day_tuxedo_start(day) && day_work_enter(day,SQUIDWARD));
    walk_reset(&game);
    CHECK(!resident_available(&game,SQUIDWARD) && day_away(day,SQUIDWARD));
    static FirstDay before;
    before = *day;
    open_wardrobe(SPONGEBOB);
    press(KEY_TAB);
    CHECK(game.wardrobe == SQUIDWARD && wardrobe_card(&game,1).type == ACT_TUXEDO_PANEL);
    choose(ACT_WEAR,OUTFIT_SQUIDWARD_SANTA);
    CHECK(outfit_worn(day,SQUIDWARD) == OUTFIT_SQUIDWARD_SANTA && day_valid(day));
    before.outfits_worn = day->outfits_worn;
    CHECK(!memcmp(&before,day,sizeof before)); // Nothing else has changed.
    // Collected from the job's own panel. The reward and the board show in the town.
    CHECK(work_step(day,TUXEDO_TICKS));
    press(KEY_TWO);
    CHECK(game.panel == WORK_PANEL);
    choose(ACT_TUXEDO_CLAIM,SQUIDWARD);
    CHECK(outfit_owned(day,OUTFIT_TUXEDO) && outfit_worn(day,SQUIDWARD) == OUTFIT_SQUIDWARD_SANTA);
    CHECK(game.panel == NO_PANEL && day_valid(day));
    live(1);
    CHECK(board(OUTFIT_TUXEDO));
    choose(ACT_OUTFITS,SQUIDWARD);
    CHECK(game.panel == WARDROBE_PANEL && offered(ACT_WEAR,OUTFIT_TUXEDO) && offered(ACT_WEAR,-1));
}

/* ---- announcements --------------------------------------------------------------------- */

static void announcements(void)
{
    // An old town that has long passed level 8 gets its outfit on the first tick.
    begin(true);
    day->kitchen.xp = reach(ABRASIVE_LEVEL+2);
    static uint8_t data[DAY_SAVE_BYTES];
    size_t size = day_encode(day,data);
    CHECK(size && memcmp(data,"BBF",3) && !board(OUTFIT_ABRASIVE));
    live(1);
    CHECK(board(OUTFIT_ABRASIVE) && game.dirty && !game.cue == !CUE_COLLECT);
    live(5*SIM_HZ-1);
    CHECK(board(OUTFIT_ABRASIVE));
    live(1);
    CHECK(!game.discovery_ticks);
    live(20*SIM_HZ);
    CHECK(!game.discovery_ticks);
    // Loaded again, it's no news.
    static FirstDay loaded;
    CHECK((size = day_encode(day,data)) && day_decode(&loaded,data,size));
    begin(true);
    *day = loaded;
    game.outfits_seen = day->outfits;
    live(SIM_HZ);
    CHECK(!game.discovery_ticks && outfit_owned(day,OUTFIT_ABRASIVE));

    // Both on the same tick, while a recipe is on the board.
    begin(true);
    game.discovery = CROUTONS;
    game.discovery_ticks = 5*SIM_HZ;
    day->kitchen.xp = reach(ABRASIVE_LEVEL);
    CHECK(outfit_earn(day,OUTFIT_TUXEDO));
    live(5*SIM_HZ-1);
    CHECK(game.discovery_ticks == 1 && !game.new_outfit);
    game.pointer = (Vector2){640,553};
    CHECK(menus(&game,&art,false).type == ACT_BLOCK);
    live(1);
    CHECK(board(OUTFIT_ABRASIVE));
    // The time only runs with the town in view.
    game.panel = PANTRY_PANEL;
    live(20*SIM_HZ);
    game.panel = NO_PANEL;
    CHECK(board(OUTFIT_ABRASIVE) && game.discovery_ticks == 5*SIM_HZ);
    // A look at somebody else's clothes leaves the board alone.
    open_wardrobe(SQUIDWARD);
    CHECK(board(OUTFIT_ABRASIVE));
    press(KEY_TAB);
    CHECK(game.wardrobe == SPONGEBOB && !game.discovery_ticks);
    close_wardrobe();
    live(1);
    CHECK(board(OUTFIT_TUXEDO));
    live(5*SIM_HZ);
    CHECK(!game.discovery_ticks && game.outfits_seen == day->outfits);

    // An event may be faster than the resident it dresses.
    begin(false);
    CHECK(outfit_earn(day,OUTFIT_TREE) && outfit_earn(day,OUTFIT_SANTA));
    live(1);
    CHECK(board(OUTFIT_SANTA));
    live(6*SIM_HZ);
    CHECK(!game.discovery_ticks);
    day->lots[PATRICK_LOT] = (Cell){15,1};
    story_neighbors(&game);
    live(1);
    CHECK(board(OUTFIT_TREE));

    // Not over an open menu, where it would take the click for the lowest row.
    begin(true);
    select_resident(PATRICK);
    CHECK(game.activity_open && outfit_earn(day,OUTFIT_TREE));
    live(1);
    CHECK(!game.discovery_ticks);
    game.activity_open = false;
    live(1);
    CHECK(board(OUTFIT_TREE));

    // A meal that teaches a recipe has priority. The outfit is announced again afterwards.
    live(SIM_HZ);
    day->wishes[KRABS] = (Wish){.food=TOAST,.served=1};
    day->kitchen.stock[TOAST] = 1;
    CHECK(day_valid(day) && board(OUTFIT_TREE) && !day_recipe(day,CROUTONS));
    game.drag_food = TOAST;
    story_drop(&game,KRABS);
    CHECK(day_recipe(day,CROUTONS) && game.discovery == CROUTONS && !game.new_outfit);
    live(5*SIM_HZ);
    CHECK(board(OUTFIT_TREE));
    live(5*SIM_HZ);
    CHECK(!game.discovery_ticks);
}

int main(void)
{
    locked();
    tabs();
    windows();
    search();
    at_work();
    announcements();
    puts("Wardrobe passed.");
    return 0;
}
