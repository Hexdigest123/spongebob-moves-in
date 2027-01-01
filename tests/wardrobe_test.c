/* HEX-279, HEX-300: the wardrobe through the player's own clicks and keys, from the locked
 * cards and Squidward's search to a change of clothes. HEX-302: the jobs and the wish that
 * come with an outfit. No window, sound or save folder. */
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
static int mouse_button = MOUSE_BUTTON_LEFT;
static float wheel_input;
static int key;
static bool shift;
#define IsMouseButtonPressed(b)  ((b) == mouse_button && mouse == PRESS)
#define IsMouseButtonDown(b)     ((b) == mouse_button && (mouse == PRESS || mouse == HOLD))
#define IsMouseButtonReleased(b) ((b) == mouse_button && mouse == RELEASE)
#define IsKeyPressed(k) ((k) == key)
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) (shift && (k) == KEY_LEFT_SHIFT)
#define GetMouseWheelMove() wheel_input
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
        if (game.discovery_ticks > 0 && game.panel == NO_PANEL && game.tool == BROWSE &&
            !(game.activity_open && (game.new_outfit || game.special_wish))) --game.discovery_ticks;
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

/* ---- what comes with an outfit ---------------------------------------------------------- */

static int job_row(int did)
{
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) if (outfit_job_defs[i].did == did) return i;
    CHECK(!"known job");
    return -1;
}

static int job_worker(int row) { return outfit_defs[outfit_job_defs[row].outfit].who; }

// The free spot closest to here.
static void place(int kind, int x0, int y0)
{
    for (int r = 0; r < 24; ++r)
        for (int y = y0-r; y <= y0+r; ++y)
            for (int x = x0-r; x <= x0+r; ++x) {
                if (abs(x-x0) != r && abs(y-y0) != r) continue;
                if (!day_build(day,&game.town,(Object){kind,x,y})) continue;
                for (int i = 0; i < LOT_COUNT; ++i) day->construction[i] = 0;
                return;
            }
    CHECK(!"room for it");
}

// Both outfits on, a kitchen that knows the special dishes, and the Jail on request.
static void dressed(bool jail)
{
    begin(true);
    day->kitchen.xp = reach(JAIL_LEVEL);
    day->kitchen.coins = 90000;
    CHECK(day_expand(day,2) && day_expand(day,3));
    place(NET_STORE,6,16);
    place(MARKET,20,14);
    if (jail) place(JAIL,26,16);
    for (int i = 0; i < NEPTUNE; ++i) if (day_present(day,i) && !day->wishes[i].served) day->wishes[i].served = 1;
    day->croutons_made = 1;
    day->learned[0] = recipes[CROUTONS].did;
    day->learned[1] = recipes[SEA_SIR_SALAD].did;
    CHECK(outfit_earn(day,OUTFIT_ABRASIVE) && outfit_earn(day,OUTFIT_TUXEDO));
    CHECK(outfit_wear(day,SPONGEBOB,OUTFIT_ABRASIVE) && outfit_wear(day,SQUIDWARD,OUTFIT_TUXEDO));
    day->kitchen.coins = 1000;
    game.outfits_seen = day->outfits;
    CHECK(day_valid(day));
    story_neighbors(&game);
    game.dirty = false;
}

static void rest_ui(void)
{
    CHECK(game.panel == NO_PANEL);
    game.focus_left = 0;
    game.activity_open = false;
}

// Only this job's row is on offer, or none.
static bool only_row(int row)
{
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) if (offered(ACT_OUTFIT_JOB,i) != (i == row)) return false;
    return true;
}

static void rows(void)
{
    static const struct { int width, height; } sizes[] = {{640,360},{2560,1080},{1024,768},{1280,720}};
    dressed(true);
    for (int turn = 0; turn < 2; ++turn) {
        const int who = turn ? SQUIDWARD : SPONGEBOB, outfit = outfit_worn(day,who);
        open_wardrobe(who);
        for (size_t s = 0; s < sizeof sizes/sizeof *sizes; ++s) {
            view = viewport_fit(sizes[s].width,sizes[s].height);
            for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) CHECK(offered(ACT_OUTFIT_JOB,i) == (job_worker(i) == who));
            CHECK(offered(ACT_WEAR,-1) && offered(ACT_CLOSE,0));
        }
        choose(ACT_WEAR,-1);
        CHECK(only_row(-1));
        choose(ACT_WEAR,outfit);
        for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) {
            if (job_worker(i) != who) continue;
            choose(ACT_OUTFIT_JOB,i);
            CHECK(game.panel == WORK_PANEL && game.outfit_job == i+1 && game.worker == who && offered(ACT_OUTFIT_JOB_START,i));
            // Nothing but this start can come out of this panel.
            static FirstDay before;
            before = *day;
            editor_action(&game,(Action){ACT_WORK_START,who});
            editor_action(&game,(Action){ACT_TUXEDO_START,who});
            editor_action(&game,(Action){ACT_OUTFIT_JOB_START,(i+1)%OUTFIT_JOB_COUNT});
            editor_action(&game,(Action){ACT_OUTFIT_JOB_START,-1});
            editor_action(&game,(Action){ACT_OUTFIT_JOB_START,OUTFIT_JOB_COUNT});
            editor_action(&game,(Action){ACT_OUTFIT_JOB_CLAIM,i});
            CHECK(!memcmp(&before,day,sizeof before) && game.panel == WORK_PANEL);
            // He finishes his meal first.
            game.meals[who].left = 5;
            CHECK(!offered(ACT_OUTFIT_JOB_START,ANY));
            editor_action(&game,(Action){ACT_OUTFIT_JOB_START,i});
            CHECK(!memcmp(&before,day,sizeof before));
            game.meals[who].left = 0;
            press(KEY_ESCAPE);
            CHECK(game.panel == WARDROBE_PANEL && game.wardrobe == who);
        }
        close_wardrobe();
        // The ordinary job's panel doesn't start these, and other panels don't open them.
        rest_ui();
        editor_action(&game,(Action){ACT_WORK_PANEL,who});
        CHECK(game.panel == WORK_PANEL && !game.outfit_job && offered(ACT_WORK_START,who));
        for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) editor_action(&game,(Action){ACT_OUTFIT_JOB_START,i});
        CHECK(day_outfit_job(day,who) == -1);
        game.panel = PAUSE_PANEL;
        editor_action(&game,(Action){ACT_OUTFIT_JOB,job_row(turn ? 224 : 12)});
        CHECK(game.panel == PAUSE_PANEL);
        game.panel = NO_PANEL;
    }

    // Without the Jail, its row says so and stays closed.
    dressed(false);
    open_wardrobe(SPONGEBOB);
    CHECK(offered(ACT_OUTFIT_JOB,job_row(12)) && offered(ACT_OUTFIT_JOB,job_row(14)) && !offered(ACT_OUTFIT_JOB,job_row(13)));
    editor_action(&game,(Action){ACT_OUTFIT_JOB,job_row(13)});
    CHECK(game.panel == WARDROBE_PANEL);
    close_wardrobe();
}

static void look_at_place(int place, int who)
{
    game.camera.zoom = ZOOM_HOME;
    if (place == JOB_WANDER) {
        Vector2 p = game.walkers[who].position;
        game.camera.center = project(p.x,p.y);
        return;
    }
    int kind = place == JOB_KRUSTY_KRAB ? KRUSTY_KRAB : lot_kinds[place];
    for (int i = 0; i < game.town.count; ++i)
        if (game.town.objects[i].kind == kind) game.camera.center = project(game.town.objects[i].x+1,game.town.objects[i].y+1);
}

// From the wardrobe to the pickup, on foot, with a change of clothes on the way.
static void whole_job(int row)
{
    const OutfitJobDef *def = &outfit_job_defs[row];
    const int who = job_worker(row);
    const bool wander = def->place == JOB_WANDER;
    dressed(true);
    IndoorJob *job = &day->outfit_jobs[row];
    open_wardrobe(who);
    choose(ACT_OUTFIT_JOB,row);
    choose(ACT_OUTFIT_JOB_START,row);
    CHECK(game.panel == NO_PANEL && game.dirty && day_outfit_job(day,who) == row && strstr(game.message,def->name));

    open_wardrobe(who);
    choose(ACT_WEAR,-1);
    CHECK(outfit_worn(day,who) == -1 && day_outfit_job(day,who) == row && only_row(row));
    choose(ACT_OUTFIT_JOB,row);
    CHECK(game.panel == WORK_PANEL && !offered(ACT_OUTFIT_JOB_START,ANY) && !offered(ACT_OUTFIT_JOB_CLAIM,ANY));
    press(KEY_ESCAPE);
    close_wardrobe();
    rest_ui();

    int steps = 0;
    for (; job->phase == WORK_GOING && steps < 90*SIM_HZ; ++steps) live(1);
    CHECK(job->phase == (wander ? WORK_OUTSIDE : WORK_INSIDE) && wander == !steps && wander == resident_available(&game,who));
    // His timer opens the job again. Nobody can send him anywhere else.
    look_at_place(def->place,who);
    choose(ACT_OUTFIT_JOB,row);
    CHECK(game.panel == WORK_PANEL && !offered(ACT_OUTFIT_JOB_START,ANY));
    press(KEY_ESCAPE);
    editor_action(&game,(Action){ACT_WORK_PANEL,who});
    CHECK(game.panel == WORK_PANEL && !offered(ACT_WORK_START,ANY));
    game.panel = NO_PANEL;

    game.fast = true;
    for (int i = 0; i <= def->ticks/20 && job->phase != WORK_READY; ++i) live(1);
    CHECK(job->phase == WORK_READY);
    for (int i = 0; i < 2*TRIP_LIMIT && (day->visits[who] || !resident_available(&game,who)); ++i) live(1);
    CHECK(resident_available(&game,who) && job->phase == WORK_READY);
    // A full wallet leaves the pickup where it is.
    game.fast = false;
    const int coins = day->kitchen.coins, xp = day->kitchen.xp;
    day->kitchen.coins = INT_MAX;
    look_at_place(JOB_WANDER,who);
    game.discovery_ticks = 0;
    choose(ACT_OUTFIT_JOB_CLAIM,row);
    CHECK(job->phase == WORK_READY);
    day->kitchen.coins = coins;
    game.dirty = false;
    // The view may move on while the button is down.
    Vector2 at;
    CHECK(find(ACT_OUTFIT_JOB_CLAIM,row,&at));
    frame(at,PRESS);
    game.camera.center.x += 300;
    frame(at,RELEASE);
    CHECK(job->phase == WORK_IDLE && job->ticks == ACTIVITY_COOLDOWN_TICKS && game.dirty && game.cue == CUE_COLLECT);
    CHECK(day->kitchen.coins == coins+def->reward.coins && day->kitchen.xp == xp+def->reward.xp);
    CHECK(strstr(game.message,TextFormat("+%d coins   +%d XP",def->reward.coins,def->reward.xp)));
    look_at_place(JOB_WANDER,who);
    CHECK(!offered(ACT_OUTFIT_JOB_CLAIM,ANY) && !offered(ACT_OUTFIT_JOB,ANY));

    // The usual ones are back, and the outfit still has all of its own.
    rest_ui();
    editor_action(&game,(Action){ACT_WORK_PANEL,who});
    CHECK(offered(ACT_WORK_START,who));
    game.panel = NO_PANEL;
    open_wardrobe(who);
    CHECK(only_row(-1));
    choose(ACT_WEAR,def->outfit);
    choose(ACT_OUTFIT_JOB,row);
    CHECK(!offered(ACT_OUTFIT_JOB_START,ANY)); // Resting
    day->outfit_jobs[row].ticks = 0;
    CHECK(offered(ACT_OUTFIT_JOB_START,row) && day_valid(day));
    game.panel = NO_PANEL;
}

// In the panel, and through the building he's in.
static void collect_indoors(void)
{
    dressed(true);
    const int row = job_row(224);
    CHECK(day_outfit_job_start(day,row) && day_work_enter(day,SQUIDWARD));
    walk_reset(&game);
    const int house = day_lot_index(day,SQUIDWARD_LOT);
    story_click(&game,house);
    CHECK(game.panel == WORK_PANEL && game.outfit_job == row+1);
    press(KEY_ESCAPE);
    CHECK(game.panel == NO_PANEL);
    // Rent comes first.
    const int coins = day->kitchen.coins;
    day->squidward_rent = 0;
    story_click(&game,house);
    CHECK(game.panel == NO_PANEL && day->kitchen.coins > coins);
    CHECK(work_step(day,outfit_job_defs[row].ticks));
    story_click(&game,house);
    CHECK(game.panel == WORK_PANEL);
    const int before = day->kitchen.coins;
    choose(ACT_OUTFIT_JOB_CLAIM,row);
    CHECK(game.panel == NO_PANEL && day->kitchen.coins == before+outfit_job_defs[row].reward.coins && day_valid(day));
    // His work at the Krusty Krab isn't at home.
    CHECK(day_outfit_job_start(day,job_row(226)));
    story_click(&game,house);
    CHECK(game.panel == NO_PANEL);
}

static bool line(int who) { return game.discovery_ticks > 0 && game.special_wish == who+1; }

static void crave(int who)
{
    const int food = outfit_wish(outfit_worn(day,who))->food;
    day->wishes[who].food = SALAD;
    day->wishes[who].wait = 0;
    day->kitchen.stock[food] = 2;
    CHECK(day_special_wish(day,who) && day_valid(day));
}

static void wish_line(void)
{
    // A special wish waits for the menu, and gives a new recipe the board first.
    dressed(false);
    day->learned[1] = 0;
    day->wishes[SPONGEBOB] = (Wish){.food=TOAST,.served=1};
    day->kitchen.stock[TOAST] = 1;
    select_resident(PATRICK);
    crave(SQUIDWARD);
    live(1);
    CHECK(game.activity_open && !game.discovery_ticks && !game.wishes_seen);
    rest_ui();
    live(1);
    CHECK(line(SQUIDWARD));
    select_resident(PATRICK);
    game.pointer = (Vector2){640,553};
    Action over = menus(&game,&art,false);
    CHECK(over.type != ACT_RESIDENT || over.value != SQUIDWARD);
    rest_ui();
    game.drag_food = TOAST;
    story_drop(&game,SPONGEBOB);
    CHECK(day_recipe(day,SEA_SIR_SALAD) && game.discovery == SEA_SIR_SALAD);
    CHECK(!game.special_wish && !game.wishes_seen && game.discovery_ticks == 5*SIM_HZ);
    live(5*SIM_HZ);
    CHECK(line(SQUIDWARD));

    static const int lead[] = {SPONGEBOB,SQUIDWARD};
    for (int i = 0; i < 2; ++i) {
        const int who = lead[i];
        dressed(false);
        live(SIM_HZ);
        CHECK(!game.discovery_ticks);
        crave(who);
        live(1);
        CHECK(line(who) && game.discovery_ticks == 8*SIM_HZ && !game.new_outfit);
        // It leads to him, wherever the camera is.
        game.camera.center.x += 4000;
        game.pointer = (Vector2){640,553};
        Action a = menus(&game,&art,false);
        CHECK(a.type == ACT_RESIDENT && a.value == who);
        click((Vector2){640,553});
        const OutfitWish *wish = outfit_wish(outfit_worn(day,who));
        CHECK(CheckCollisionRecs(resident_box(&game,who),view_bounds()) && strstr(game.message,"Special Wish"));
        CHECK(strstr(game.message,recipes[wish->food].name) && strstr(game.message,TextFormat("+%d coins   +%d XP",wish->reward.coins,wish->reward.xp)));
        rest_ui();
        live(8*SIM_HZ);
        CHECK(!game.discovery_ticks && !game.special_wish);
        live(10*SIM_HZ);
        CHECK(!game.discovery_ticks); // Said once per wish.

        // Taken off, he says nothing more. The next one is news again.
        CHECK(outfit_wear(day,who,-1));
        live(1);
        CHECK(outfit_wear(day,who,i ? OUTFIT_TUXEDO : OUTFIT_ABRASIVE));
        crave(who);
        live(1);
        CHECK(line(who));
        open_wardrobe(who);
        choose(ACT_WEAR,-1);
        close_wardrobe();
        live(1);
        CHECK(!game.discovery_ticks && !game.special_wish && !day->usual_wish[who]);
        press(KEY_ONE); // Nothing open, nothing to change.
        CHECK(outfit_worn(day,who) == -1);

        // Loaded again, he repeats it. It waits for a recipe, and for him to come out.
        CHECK(outfit_wear(day,who,i ? OUTFIT_TUXEDO : OUTFIT_ABRASIVE));
        crave(who);
        static uint8_t data[DAY_SAVE_BYTES];
        static FirstDay loaded;
        CHECK(day_decode(&loaded,data,day_encode(day,data)));
        dressed(false);
        *day = loaded;
        story_neighbors(&game);
        game.discovery = CROUTONS;
        game.discovery_ticks = 5;
        live(4);
        CHECK(game.discovery_ticks == 1 && !game.special_wish);
        live(1);
        CHECK(line(who));
        game.discovery_ticks = 0;
        game.special_wish = 0;
        game.wishes_seen = 0;
        day->visits[who] = VISIT_TICKS;
        walk_reset(&game);
        story_outfits(&game);
        CHECK(!resident_available(&game,who) && !game.discovery_ticks);
    }
}

// Dropped on him, and changed before, while and after he eats.
static void serve(void)
{
    static const int lead[] = {SPONGEBOB,SQUIDWARD};
    for (int i = 0; i < 2; ++i) {
        const int who = lead[i], outfit = i ? OUTFIT_TUXEDO : OUTFIT_ABRASIVE;
        const OutfitWish *wish = outfit_wish(outfit);
        dressed(false);
        live(SIM_HZ);
        crave(who);
        day->kitchen.stock[SALAD] = 2;
        const int coins = day->kitchen.coins, served = day->wishes[who].served;
        // The change comes first: his special dish goes back to the tray, unpaid.
        open_wardrobe(who);
        press(KEY_ONE);
        close_wardrobe();
        rest_ui();
        game.drag_food = wish->food;
        story_drop(&game,who);
        CHECK(day->kitchen.stock[wish->food] == 2 && day->kitchen.coins == coins && !game.meals[who].left);
        CHECK(strstr(game.message,"wants Salad") && day->wishes[who].served == served);
        CHECK(outfit_wear(day,who,outfit));
        crave(who);
        rest_ui();
        game.drag_food = SALAD;
        story_drop(&game,who);
        CHECK(day->kitchen.stock[SALAD] == 2 && strstr(game.message,recipes[wish->food].name));
        rest_ui();
        game.drag_food = wish->food;
        story_drop(&game,who);
        CHECK(game.meals[who].left > 0 && game.meals[who].food == wish->food && day->kitchen.stock[wish->food] == 1);
        CHECK(day->kitchen.coins == coins+wish->reward.coins && day->wishes[who].served == served+1 && day_valid(day));
        // In the middle of the meal his menu is closed, but the other's wardrobe leads to his.
        // He goes on eating. It stays paid, and it's paid once.
        const int xp = day->kitchen.xp;
        open_wardrobe(lead[1-i]);
        choose(ACT_OUTFITS,who);
        press(KEY_ONE);
        press(KEY_TWO);
        press(KEY_ONE);
        close_wardrobe();
        CHECK(outfit_worn(day,who) == -1 && game.meals[who].food == wish->food && game.meals[who].left > 0);
        const int stock = day->kitchen.stock[wish->food];
        live(MEAL_TICKS+SIM_HZ);
        CHECK(!game.meals[who].left && day->kitchen.stock[wish->food] == stock);
        CHECK(day->kitchen.coins == coins+wish->reward.coins && day->kitchen.xp == xp && day->wishes[who].served == served+1);
        CHECK(!day->usual_wish[who] && day_valid(day));
    }
}

// Give the windowless banner checks a fixed-width body font.
static void banner_font(void)
{
    static GlyphInfo glyphs[95];
    static Rectangle recs[95];
    for (int i = 0; i < 95; ++i) glyphs[i] = (GlyphInfo){.value=32+i,.advanceX=12};
    art.body = (Font){.baseSize=28,.texture.id=1,.glyphCount=95,.glyphs=glyphs,.recs=recs};
}

static void ten_actions(int width)
{
    dressed(true);
    game.display_width = width;
    game.display_height = width*9/16;
    view = viewport_fit(width,game.display_height);
    day->kitchen.coins = 250000;
    day->fishing_seed = day->fishing_done = 1;
    place(lot_kinds[FIELDS_LOT],14,10);
    place(lot_kinds[SANDY_LOT],6,8);
    place(lot_kinds[SCHOOL_LOT],25,9);
    place(lot_kinds[PUFF_LOT],24,4);
    place(lot_kinds[MUSEUM_LOT],14,26);
    CHECK(day_welcome_neptune(day));
    story_neighbors(&game);
    live(30);
}

// Task 12 takes SpongeBob to level 19 with all ten menu rows unlocked.
static void menu_overlap(int width, bool announcement)
{
    ten_actions(width);
    int job = job_row(12);
    day->kitchen.xp = passport_xp(19)-1;
    CHECK(day_outfit_job_start(day,job) && work_step(day,outfit_job_defs[job].ticks));
    if (announcement) crave(SPONGEBOB);
    story_outfits(&game);
    look_at_place(JOB_WANDER,SPONGEBOB);
    LevelProgress prev = level_progress(day);
    choose(ACT_OUTFIT_JOB_CLAIM,job);
    level_feedback(&game,prev);
    live(1);
    CHECK(game.level_ticks && game.level_bonus.coins == 1000 && line(SPONGEBOB) == announcement);
    Rectangle cloud = meal_cloud_box(&game,SPONGEBOB);
    Vector2 select = announcement ? (Vector2){640,551} : (Vector2){cloud.x+cloud.width/2,cloud.y+cloud.height/2};
    static Game ready;
    ready = game;
    for (int last = 0; last <= 1; ++last) {
        for (int pass = 0; pass < 6; ++pass) {
            game = ready;
            // A tap uses consecutive down/up frames; a click includes a held frame.
            bool held = pass%2;
            frame(select,PRESS);
            CHECK(game.pressed_action.type == ACT_RESIDENT && game.pressed_action.value == SPONGEBOB);
            if (held) frame(select,HOLD);
            frame(select,RELEASE);
            Rectangle box = game.activity_box;
            CHECK(game.focus_hint && game.activity_open && box.height == 370);
            game.pointer = pixel((Vector2){640,138});
            CHECK(menus(&game,&art,false).type == ACT_BLOCK);
            // The hint still intercepts input beside the menu, clear of its title.
            game.pointer = pixel((Vector2){announcement ? 745 : 420,203});
            CHECK(menus(&game,&art,false).type == ACT_BLOCK);
            game.pointer = pixel((Vector2){box.x+box.width/2,box.y+17});
            CHECK(menus(&game,&art,false).type == ACT_POPUP);
            Vector2 row = {box.x+box.width/2,box.y+(last ? box.height-20 : 49)};
            frame(row,PRESS);
            CHECK(game.pressed_action.type == (last ? ACT_OUTFITS : ACT_FISH_PANEL));
            CHECK(game.pressed_action.value == SPONGEBOB);
            if (pass/2 == 1) game.message_time = .01f;
            if (pass/2 == 2) game.level_ticks = 0;
            if (held) frame(row,HOLD);
            CHECK(!memcmp(&game.activity_box,&box,sizeof box) && game.activity_open);
            frame(row,RELEASE);
            CHECK(game.panel == (last ? WARDROBE_PANEL : FISH_PANEL) && !game.activity_open);
            CHECK(!memcmp(day,&ready.day,sizeof *day));
        }
    }
}

// A wish can expire between pressing a pinned button and releasing it.
static void expiry_menu(int width, bool special, bool fast)
{
    ten_actions(width);
    game.fast = fast;
    int job = job_row(12);
    day->kitchen.xp = passport_xp(19)-1;
    day->kitchen.stock[BANANA_BREAD] = day->kitchen.stock[SEA_SIR_SALAD] = 1;
    day->wishes[SPONGEBOB] = (Wish){.food=SALAD,.served=1};
    day->wish_age[SPONGEBOB] = WISH_TICKS-1;
    day->random = 42;
    CHECK(day_outfit_job_start(day,job) && work_step(day,outfit_job_defs[job].ticks));
    CHECK(day_wish_step(day,1) == (1u<<SPONGEBOB) && day->usual_wish[SPONGEBOB] == BANANA_BREAD+1);
    if (!special) CHECK(outfit_wear(day,SPONGEBOB,-1));
    day->wish_age[SPONGEBOB] = WISH_TICKS-25;
    story_outfits(&game);
    look_at_place(JOB_WANDER,SPONGEBOB);
    game.camera.center.x += 128;
    LevelProgress prev = level_progress(day);
    choose(ACT_OUTFIT_JOB_CLAIM,job);
    level_feedback(&game,prev);
    Rectangle cloud = meal_cloud_box(&game,SPONGEBOB);
    click((Vector2){cloud.x+cloud.width/2,cloud.y+cloud.height/2});
    Rectangle b = game.activity_box;
    CHECK(game.level_ticks && game.focus_hint && game.activity_open && b.height == 370);
    static Game pinned;
    pinned = game;
    for (int fields = 0; fields <= 1; ++fields) {
        for (int pass = 0; pass < 3; ++pass) {
            game = pinned;
            Vector2 at = {b.x+b.width/2+(special ? 90 : 0),b.y+49+33*fields};
            if (!pass) frame(at,PRESS);
            CHECK(day_wish_step(day,25) == (1u<<SPONGEBOB));
            int food = day->wishes[SPONGEBOB].food;
            CHECK(food == (special ? BANANA_BREAD : BURGER));
            tray_reveal(&game,food);
            editor_message(&game,TextFormat("Wish expired. SpongeBob now wants %s.",recipes[food].name));
            CHECK(!game.focus_hint);
            if (pass == 2) {
                live(SIM_HZ);
                game.message_time -= 1;
                game.level_ticks -= SIM_HZ;
            }
            CHECK(game.activity_open && !memcmp(&b,&game.activity_box,sizeof b));
            game.pointer = pixel((Vector2){special ? 745 : 420,203});
            CHECK(menus(&game,&art,false).type == ACT_BLOCK);
            game.pointer = pixel((Vector2){b.x+b.width/2,b.y+17});
            CHECK(menus(&game,&art,false).type == ACT_POPUP);
            for (int i = 0; i < 10; ++i) {
                game.pointer = pinned.pointer = pixel((Vector2){b.x+b.width/2,b.y+49+33*i});
                Action before = menus(&pinned,&art,false), after = menus(&game,&art,false);
                CHECK(before.type != ACT_BLOCK && after.type == before.type && after.value == before.value);
            }
            if (pass) frame(at,PRESS);
            CHECK(game.pressed_action.type == (fields ? ACT_FIELDS : ACT_FISH_PANEL));
            if (!pass) frame(at,HOLD);
            frame(at,RELEASE);
            CHECK(!game.activity_open && game.fisher == SPONGEBOB);
            CHECK(fields ? game.panel == DESTINATION_PANEL && game.destination.mode == DEST_FISH &&
                           game.destination.map == MEADOW : game.panel == FISH_PANEL);
            CHECK(day->kitchen.xp == prev.xp+5 && day->kitchen.coins == pinned.day.kitchen.coins);
        }
    }
}

// Level 19 pushes the meal payout down over a ready job. Keep both
// lines inert, including when the message appears during the click.
static void payout_overlap(int width, bool ordinary)
{
    dressed(true);
    game.display_width = width;
    game.display_height = width*9/16;
    view = viewport_fit(width,game.display_height);
    live(30);
    const int who = SQUIDWARD, row = job_row(225);
    const ActionType claim = ordinary ? ACT_WORK_CLAIM : ACT_OUTFIT_JOB_CLAIM;
    day->kitchen.xp = passport_xp(19)-1;
    CHECK(ordinary ? day_work_start(day,who) : day_outfit_job_start(day,row));
    CHECK(work_step(day,outfit_job_defs[row].ticks));
    crave(who);
    story_outfits(&game);
    look_at_place(JOB_WANDER,who);
    tray_reveal(&game,BANANA_BREAD);
    LevelProgress before = level_progress(day);
    frame(meal_center(&game,BANANA_BREAD),PRESS);
    Rectangle box = meal_cloud_box(&game,who);
    Vector2 cloud = {box.x+box.width/2,box.y+box.height/2};
    frame(cloud,HOLD);
    frame(cloud,RELEASE);
    level_feedback(&game,before);
    CHECK(day->wishes[who].served == 2 && game.level_ticks && game.message_time > 0);
    live(1);
    game.camera.center.y += 170/zoom_scale(game.camera.zoom);
    Vector2 at = {622,204}; // (311,102) at half size
    int coins = day->kitchen.coins, xp = day->kitchen.xp, zoom = game.camera.zoom;
    float time = game.message_time;
    game.message_time = 0;
    game.pointer = pixel(at);
    CHECK(menus(&game,&art,false).type == claim);
    frame(at,PRESS);
    game.message_time = time;
    CHECK(menus(&game,&art,false).type == ACT_BLOCK);
    frame(at,RELEASE);
    CHECK(day_job(day,who).phase == WORK_READY);
    for (int b = MOUSE_BUTTON_LEFT; b <= MOUSE_BUTTON_MIDDLE; ++b) {
        mouse_button = b;
        click(at);
    }
    mouse_button = MOUSE_BUTTON_LEFT;
    shift = true;
    click(at);
    shift = false;
    wheel_input = 1;
    frame(at,UP);
    wheel_input = 0;
    CHECK(game.camera.zoom == zoom && !game.over_world);
    frame(meal_center(&game,BANANA_BREAD),PRESS);
    CHECK(game.drag_food == BANANA_BREAD && !game.message_time);
    game.message_time = time; // A new notification during the drag.
    frame(at,HOLD);
    CHECK(menus(&game,&art,false).type == ACT_BLOCK);
    frame(at,RELEASE);
    CHECK(game.drag_food == -1 && day->kitchen.stock[BANANA_BREAD] == 1);
    game.pointer = pixel((Vector2){640,138});
    CHECK(menus(&game,&art,false).type == ACT_BLOCK);
    press(KEY_SPACE);
    CHECK(game.fast);
    CHECK(day->kitchen.coins == coins && day->kitchen.xp == xp && day_job(day,who).phase == WORK_READY);
    // A visible pickup still works during the message, or in its original spot after it fades.
    if (ordinary) {
        frame(at,PRESS);
        game.message_time = 0;
        frame(at,RELEASE);
        CHECK(day_job(day,who).phase == WORK_READY);
        frame(at,PRESS);
        game.camera.center.y -= 90/zoom_scale(game.camera.zoom);
        CHECK(menus(&game,&art,false).type != claim);
        frame(at,RELEASE); // The moving bubble keeps a legitimate stationary click.
    } else choose(claim,row);
    CHECK(day_job(day,who).phase == WORK_IDLE && day->kitchen.coins == coins+(ordinary ? 11 : 65));
}

int main(void)
{
    locked();
    tabs();
    windows();
    search();
    at_work();
    announcements();
    rows();
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) whole_job(i);
    collect_indoors();
    wish_line();
    serve();
    banner_font();
    for (int width = 640; width <= 1280; width *= 2) {
        payout_overlap(width,false);
        payout_overlap(width,true);
        menu_overlap(width,false);
        menu_overlap(width,true);
        for (int fast = 0; fast <= 1; ++fast) {
            expiry_menu(width,false,fast);
            expiry_menu(width,true,fast);
        }
    }
    puts("Wardrobe passed.");
    return 0;
}
