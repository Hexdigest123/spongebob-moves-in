/* HEX-285, HEX-305: the winter event through the player's own controls, from the first
 * snow to the last gift.
 *
 *   season_play_test                      silent checks, the last ones in a hidden window
 *   season_play_test --pictures FOLDER    review images
 *   season_play_test --clip FOLDER        frames of a launch, 30 a second
 *
 * No audio device. Its save lies in the working directory and is removed. Without a
 * display CTest reports the test as skipped after all checks that need none. */
#include "core/boardwalk.h"
#include "core/city_internal.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "dialogue.h"
#include "editor.h"
#include "render/boardwalk.h"
#include "render/scenery.h"
#include "ui/widgets.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) fail(__LINE__,#expr); } while (0)
static void fail(int line, const char *what);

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

// Everything the panels write.
typedef struct { char text[128]; Rectangle box; float size; } Line;
static Line lines[4000]; // An outline alone takes a dozen passes.
static int line_count;
static void say(Font font, const char *text, Vector2 at, float size, float gap, Color tint)
{
    CHECK(line_count < 4000);
    Line *l = &lines[line_count++];
    Vector2 area = MeasureTextEx(font,text,size,gap);
    snprintf(l->text,sizeof l->text,"%s",text);
    l->box = (Rectangle){at.x,at.y,area.x,area.y};
    l->size = size;
    DrawTextEx(font,text,at,size,gap,tint);
}
#define DrawTextEx say
#include "ui/widgets.c"
#include "ui/season.c"
#include "ui/menus.c"
#undef DrawTextEx

enum { MINUTE = 60*SIM_HZ, MIDDAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };
// The goals as they come, see season_table.c.
enum { G_ATTIC, G_OUTFIT, G_CHEER, G_TREATS, G_AGAIN, G_BASEMENT, G_IDEA, G_PLACE, G_LAUNCH, G_FIRST,
       G_HIDE, G_WOOD, G_CRAFT, G_FETCH, G_SUIT, G_SQUID, G_ALL, G_END };
static const char *const slots[SAVE_COUNT] = {
    "season-play-test.town1","season-play-test.town2","season-play-test.town3"
};
static int seed = 1357; // Who walks where
static const Cell SITE = {19,21}; // Where the shooter goes in most of these towns.
static const Cell YARD = {21,22}; // In the pictures nobody walks through it.
static const SeasonDef *const winter = &season_defs[SEASON_WINTER];
static Game game;
static Art art;
static Viewport view;
static FirstDay *const day = &game.day;

static void fail(int line, const char *what)
{
    fprintf(stderr,"%s:%d: %s\nPanel %d, scene %d, tool %d, goal %d, %d bottles, message \"%s\"\n",__FILE__,line,what,
            game.panel,game.talk_scene,game.tool,day->season.goal,day->season.count,game.message);
    exit(EXIT_FAILURE);
}

/* ---- the player ------------------------------------------------------------- */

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
    Rectangle v = view_bounds();
    for (float y = v.y+4; y < v.y+v.height; y += 8)
        for (float x = v.x+4; x < v.x+v.width; x += 8) {
            game.pointer = pixel(*at = (Vector2){x,y});
            Action a = menus(&game,&art,false);
            if (a.type == type && (value == ANY || a.value == value)) return true;
        }
    return false;
}

// The view never leaves the coast, so let one frame pass before aiming.
static void show(float x, float y, int zoom)
{
    game.camera = (TownCamera){project(x,y),zoom};
    frame((Vector2){VIEW_W/2,VIEW_H/2},UP);
}

static bool offered(ActionType type, int value) { return find(type,value,&(Vector2){0}); }

static void choose(ActionType type, int value)
{
    Vector2 at;
    if (!find(type,value,&at)) {
        fprintf(stderr,"No control %d with %d in panel %d\n",type,value,game.panel);
        CHECK(false);
    }
    click(at);
}

// Solid pictures, for as long as there is no window
static void flat_art(void)
{
    static Color solid = {255,255,255,255};
    for (int k = 0; k < KIND_COUNT; ++k) {
        art.objects[k] = (Texture2D){.id=1,.width=40,.height=40};
        art.masks[k] = art.rear_masks[k] = (Image){&solid,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    }
}

/* ---- time --------------------------------------------------------------------- */

// The live step of platform/loop.c, as far as the event is concerned.
static bool called; // Something rang.
static void live(int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        ++game.clock.ticks;
        if (game.message_time > 0) game.message_time -= 1.f/SIM_HZ;
        if (game.level_ticks) --game.level_ticks;
        if (game.panel == NO_PANEL && game.tool == BROWSE && game.discovery_ticks &&
            !(game.activity_open && (game.new_outfit || game.special_wish))) --game.discovery_ticks;
        FirstDay before = *day;
        mood_step(&game,1);
        season_live(&game,1,false);
        animate_steps(&game,1);
        day_wish_step(day,1);
        city_street_step(game.city,1,game.fast);
        day_advance_meal(day,1,game.fast,0);
        companion_step(&game,1);
        encounter_step(&game,1);
        story_outfits(&game);
        called |= season_became_ready(&before,day);
        CHECK(season_valid(day));
    }
}

static bool live_until(bool (*done)(void), int ticks)
{
    for (int i = 0; i < ticks && !done(); ++i) live(1);
    return done();
}

/* ---- towns -------------------------------------------------------------------- */

static void found(bool patrick, bool squidward)
{
    city_free(game.city);
    game.city = NULL;
    game_init(&game);
    game.mode = STORY;
    game.bubbles = false;
    game.walk_seed = seed;
    game.sky_ticks = MIDDAY;
    game.local_date = 20261110;
    day_init(day);
    day->random = 4711;
    day->kitchen.coins = 5000;
    day->kitchen.xp = 900;
    day->harvests = 63;
    day->lots[PINEAPPLE_LOT] = (Cell){11,21};
    day->lots[DAVE_LOT] = (Cell){16,13};
    day->wishes[DAVE].served = 1;
    day->lots[BAKERY_LOT] = (Cell){20,9};
    day->sectors |= 1<<1;
    CHECK(day_clear(day,(Cell){10,2},0));
    if (patrick) day->lots[PATRICK_LOT] = (Cell){15,21};
    if (squidward) day->lots[SQUIDWARD_LOT] = (Cell){13,5};
    CHECK(day_valid(day));
    game.city = city_import(day,11);
    CHECK(game.city && city_attach(game.city,day) && day_town(day,&game.town));
    story_neighbors(&game);
    story_camera(&game.camera);
    view = viewport_fit(VIEW_W,VIEW_H);
    called = false;
}

static void save_town(int slot) { CHECK(city_slot_save(game.city,slots[slot])); }

static void open_town(int slot, int date)
{
    City *loaded = NULL;
    CHECK(city_slot_load(&loaded,slots[slot],99) && !remove(slots[slot]));
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    game.bubbles = false;
    game.walk_seed = seed;
    game.sky_ticks = MIDDAY;
    game.city = loaded;
    CHECK(city_attach(loaded,day) && day_town(day,&game.town) && city_validate_layout(loaded,&game.town));
    game.outfits_seen = day->outfits;
    story_neighbors(&game);
    story_camera(&game.camera);
    game.local_date = date;
    season_opened(&game);
    CHECK(season_valid(day) && day_valid(day));
}

// Close the game and open the town again on this date.
static void reopen(int date)
{
    FirstDay before = *day;
    bool same = season_running(day) && date/100 != 202701 && date < 20270107;
    save_town(0);
    open_town(0,date);
    CHECK(before.outfits == day->outfits && before.outfits_worn == day->outfits_worn);
    if (same) CHECK(!memcmp(&before.season,&day->season,sizeof before.season) &&
                    !memcmp(before.prizes,day->prizes,sizeof before.prizes));
}

/* ---- the event ------------------------------------------------------------------ */

static bool talking(void) { return game.panel == TALK_PANEL; }

// Wait for the scene of the current goal and hear it out.
static void listen(int scene)
{
    if (game.panel == SEASON_PANEL) press(KEY_ESCAPE);
    CHECK(live_until(talking,20*SIM_HZ) && game.talk_scene == scene);
    int count = 0;
    while (story_line(scene,count)) ++count;
    for (int i = 0; i < count; ++i) {
        CHECK(talking() && game.talk_index == i);
        press(KEY_ENTER);
    }
    CHECK(!talking() && day->season.told);
}

static int waiting_who;
static bool collectable(void)
{
    IndoorJob job = day_job(day,waiting_who);
    return season_task(day,waiting_who) && job.phase == WORK_READY && resident_available(&game,waiting_who);
}
static bool idle(void) { return !season_busy(&game,waiting_who) && day_idle(day,waiting_who) &&
                                resident_available(&game,waiting_who) && !reacting(&game,waiting_who); }

static void open_event(void)
{
    if (game.panel == SEASON_PANEL) return;
    CHECK(game.panel == NO_PANEL);
    choose(ACT_SEASON,ANY);
    CHECK(game.panel == SEASON_PANEL);
}

static void start(int who, bool story)
{
    waiting_who = who;
    CHECK(live_until(idle,120*SIM_HZ));
    open_event();
    int task = -1;
    for (int i = 0; i < winter->task_count; ++i)
        if (winter->tasks[i].who == who && !winter->tasks[i].opens == story && season_task_open(day,i)) task = i;
    CHECK(task >= 0);
    choose(ACT_SEASON_START,task);
    CHECK(season_task(day,who) == &winter->tasks[task] && game.panel == SEASON_PANEL && game.dirty);
}

static bool settled(void)
{
    const Walker *w = &game.walkers[waiting_who];
    return day_job(day,waiting_who).phase == WORK_OUTSIDE ? w->phase == STROLL : w->at_work;
}

// Out of the panel, let most of the time pass, then click the reward above their head.
static void collect(int who)
{
    waiting_who = who;
    if (game.panel == SEASON_PANEL) press(KEY_ESCAPE);
    const SeasonTask *task = season_task(day,who);
    if (day_job(day,who).ticks) {
        CHECK(live_until(settled,TRIP_LIMIT+5*SIM_HZ));
        int left = day_job(day,who).ticks;
        if (left > SIM_HZ) season_run(day,left-SIM_HZ);
        called = false;
        CHECK(!called && live_until(collectable,12*SIM_HZ) && called);
    }
    CHECK(live_until(collectable,12*SIM_HZ));
    int count = day->season.count, coins = day->kitchen.coins;
    Vector2 p = game.walkers[who].position;
    show(p.x,p.y,ZOOM_HOME);
    CHECK(!offered(ACT_WORK_CLAIM,who));
    choose(ACT_SEASON_CLAIM,who);
    CHECK(game.cue == (task->count ? CUE_BOTTLES : CUE_COLLECT));
    CHECK(!season_task(day,who) && day->season.count == count+task->count && day->kitchen.coins >= coins+task->reward.coins);
}

static void perform(int who)
{
    start(who,true);
    collect(who);
}

// Straight to a goal that hasn't been told yet, with everything before it done.
static void skip_to(int goal)
{
    game.local_date = 20261205;
    live(1);
    CHECK(season_running(day));
    game.message_time = 0;
    Season *s = &day->season;
    s->goal = goal;
    s->told = s->done = 0;
    if (goal > G_PLACE) {
        s->placed = 1;
        s->x = SITE.x;
        s->y = SITE.y;
        s->loaded = 1;
        s->loading = 10*MINUTE;
    }
    if (goal > G_LAUNCH) s->count = 1;
    if (goal > G_FIRST) s->count = 60;
    if (goal > G_HIDE) s->count += 9;
    if (goal > G_CRAFT) s->count += 12;
    if (goal > G_FETCH) s->count += 7;
    if (goal > G_SUIT) s->count += 7;
    if (goal > G_SQUID) s->count += 7;
    if (goal > G_ALL) s->count = 1080;
    CHECK(season_valid(day) && day_town(day,&game.town) && story_layout_changed(&game,BOTTLE_SHOOTER));
}

/* ---- the shooter --------------------------------------------------------------- */

static bool same(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }
static Cell shooter_cell(void) { return (Cell){day->season.x,day->season.y}; }
static void away(void) { game.pointer = (Vector2){-50,-50}; }

// Move the pointer until the preview stands on this cell.
static Vector2 aim(Cell at)
{
    show(at.x,at.y,ZOOM_HOME);
    for (int i = 0; i < 81; ++i) {
        Vector2 p = cell_screen(game.camera,at.x+i%9-3,at.y+i/9-3);
        frame(p,UP);
        if (game.over_world && same((Cell){game.preview.x,game.preview.y},at)) return p;
    }
    CHECK(!"no such cell");
    return (Vector2){0};
}

// Free ground for the shooter with room for Stan at its crank.
static bool roomy(Cell c)
{
    if (day_check_facing(day,&game.town,(Object){.x=c.x,.y=c.y,.kind=BOTTLE_SHOOTER},-1,0) != PLACE_OK) return false;
    for (int i = 0; i < 9; ++i)
        if (!town_land(&game,(Cell){c.x+i%3-1,c.y+i/3-1}) ||
            town_at(&game.town,footprints,(Cell){c.x+i%3-1,c.y+i/3-1}) >= 0) return false;
    return true;
}

static void put_shooter(Cell at)
{
    open_event();
    choose(ACT_SEASON_PLACE,ANY);
    CHECK(game.tool == PLACE && game.panel == NO_PANEL && game.season_prop && game.preview.kind == BOTTLE_SHOOTER);
    click(aim(at));
    CHECK(game.pinned && !day->season.placed);
    choose(ACT_CONFIRM,ANY);
    CHECK(game.tool == BROWSE && !game.season_prop && day->season.placed && same(shooter_cell(),at) && game.dirty);
    CHECK(!strcmp(game.message,"Bottle Shooter placed!") && city_at(game.city,at));
}

// On the machine itself, below its bubble. Whoever stands in front of it moves on sooner or later.
static void click_shooter(void)
{
    Cell c = shooter_cell();
    show(c.x,c.y,ZOOM_HOME);
    Vector2 p = cell_screen(game.camera,c.x,c.y);
    for (int tries = 0; tries < 60; ++tries, live(10))
        for (int y = 0; y < 30; y += 6)
            for (int x = -12; x <= 12; x += 6) {
                Vector2 at = {p.x+x,p.y-y};
                frame(at,UP);
                if (!game.over_world || game.hovered != season_index(day,&game.town)) continue;
                click(at);
                return;
            }
    CHECK(!"the shooter is out of reach");
}

static bool shown(void) { return !game.winter.due && !game.winter.firing && !game.winter.flight; }
static bool at_post(void) { return game.winter.visitor && stan_ready(&game.winter) && !game.winter.faint; }
static bool gone(void) { return !game.winter.visitor; }

/* ---- checks -------------------------------------------------------------------- */

static void bake(int food, int batches)
{
    for (int i = 0; i < batches; ++i) {
        int slot = job_slot(recipes[food].station,0);
        day->kitchen.coins += 100;
        day->kitchen.stock[food] = 0;
        CHECK(day_start(day,slot,food));
        day_advance(day,recipes[food].seconds*SIM_HZ,false);
        CHECK(day_collect(day,slot));
    }
}

static void opening(void)
{
    found(true,true);
    season_opened(&game);
    live(5*SIM_HZ);
    CHECK(!season_running(day) && !game.winter.snow && !game.winter.flurry && !offered(ACT_SEASON,ANY) && !game.dirty);
    // December comes while a panel is open. It waits until the player is back in town.
    press(KEY_B);
    CHECK(game.panel == BUILD_PANEL);
    game.local_date = 20261201;
    live(SIM_HZ);
    CHECK(!season_running(day));
    press(KEY_ESCAPE);
    live(1);
    CHECK(season_running(day) && game.dirty && game.winter.snow && !strcmp(game.message,winter->opening));
    CHECK(offered(ACT_SEASON,ANY) && live_until(talking,20*SIM_HZ) && game.talk_scene == TALK_WINTER);
    press(KEY_ENTER);
    CHECK(talking() && !day->season.told);
    // A town that's closed in the middle of a scene hears it again.
    reopen(20261201);
    CHECK(game.panel == NO_PANEL && game.winter.flurry == 1 && !game.message_time);
    listen(TALK_WINTER);
    CHECK(game.panel == SEASON_PANEL);
}

static int cheers;
static bool both_cheered(void)
{
    for (int i = 0; i < 2; ++i) if (game.celebration_left[i ? PATRICK : SPONGEBOB]) cheers |= 1<<i;
    return cheers == 3;
}
static bool indoors(void) { return game.walkers[waiting_who].at_work; }
static bool past_him(void) { return !talking() && game.winter.act == STAN_CHEER; }
static void keep(const char *folder, const char *name);

// A goal gives the clothes, but each resident changes only on the player's click.
static void try_on(int outfit, const char *folder, const char *name)
{
    int who = outfit_defs[outfit].who;
    CHECK(outfit_owned(day,outfit) && outfit_worn(day,who) == -1);
    story_outfits(&game);
    CHECK(game.discovery_ticks > 0 && game.new_outfit == outfit+1);
    choose(ACT_OUTFITS,who);
    CHECK(game.panel == WARDROBE_PANEL && game.wardrobe == who && !game.discovery_ticks);
    choose(ACT_WEAR,outfit);
    CHECK(outfit_worn(day,who) == outfit);
    if (folder) {
        away();
        keep(folder,name);
    }
    press(KEY_ESCAPE);
    CHECK(game.panel == NO_PANEL);
}

static void story(void)
{
    opening();
    // The clock starts at once. The way home is only for the eye, and nobody can disturb it.
    start(SPONGEBOB,true);
    CHECK(!offered(ACT_SEASON_START,ANY) && heading_home(&game,SPONGEBOB) && !resident_available(&game,SPONGEBOB));
    press(KEY_ESCAPE);
    int from = day_job(day,SPONGEBOB).ticks;
    CHECK(live_until(indoors,TRIP_LIMIT+5*SIM_HZ) && day_job(day,SPONGEBOB).ticks < from);
    reopen(20261202);
    CHECK(season_task(day,SPONGEBOB) && !heading_home(&game,SPONGEBOB) && indoors());
    collect(SPONGEBOB);
    try_on(OUTFIT_SANTA,NULL,NULL);
    listen(TALK_WINTER+1);
    perform(PATRICK);
    try_on(OUTFIT_TREE,NULL,NULL);
    listen(TALK_WINTER+2);

    // Both up and down the street, with a cheer now and then.
    start(SPONGEBOB,true);
    start(PATRICK,true);
    press(KEY_ESCAPE);
    CHECK(live_until(both_cheered,60*SIM_HZ));
    reopen(20261202);
    CHECK(day_job(day,PATRICK).phase == WORK_OUTSIDE && !game.walkers[PATRICK].lifting);
    collect(PATRICK);
    CHECK(day->season.goal == G_CHEER && !season_untold(day));
    collect(SPONGEBOB);
    listen(TALK_WINTER+3);

    choose(ACT_FIND,BAKERY);
    CHECK(game.panel == NO_PANEL && game.find_index >= 0 && game.town.objects[game.find_index].kind == BAKERY);
    bake(BUN,1);
    CHECK(!day->season.done);
    bake(TOAST,10);
    CHECK(day->season.goal == G_AGAIN);
    listen(TALK_WINTER+4);
    perform(SPONGEBOB);
    perform(PATRICK);
    listen(TALK_WINTER+5);
    perform(PATRICK);
    listen(TALK_WINTER+6);
    perform(SPONGEBOB);
    listen(TALK_WINTER+7);

    // Escape leads back to the panel, and a path or another house is no place for it.
    CHECK(!day->season.count && !offered(ACT_SEASON_START,ANY));
    choose(ACT_SEASON_PLACE,ANY);
    press(KEY_ESCAPE);
    CHECK(game.panel == SEASON_PANEL && game.tool == BROWSE && !game.season_prop && !day->season.placed);
    choose(ACT_SEASON_PLACE,ANY);
    click(aim((Cell){18,20}));
    CHECK(!game.pinned && preview_result(&game) == PLACE_PATH);
    click(aim((Cell){13,15}));
    CHECK(!game.pinned && preview_result(&game) == PLACE_OCCUPIED);
    press(KEY_ENTER);
    CHECK(game.tool == PLACE && !day->season.placed);
    press(KEY_ESCAPE);
    CHECK(roomy(SITE));
    put_shooter(SITE);

    // Stan comes on foot. A click on the shooter starts his scene without the wait.
    live(2);
    CHECK(game.winter.visitor && game.winter.faint > 0 && !stan_ready(&game.winter));
    CHECK(live_until(at_post,12*SIM_HZ) || talking());
    if (!talking()) {
        click_shooter();
        CHECK(talking());
    }
    CHECK(!day->season.count);
    listen(TALK_WINTER+8);
    CHECK(game.panel == NO_PANEL && live_until(at_post,12*SIM_HZ));
    click_shooter();
    CHECK(game.cue == CUE_BOTTLES);
    CHECK(day->season.count == 1 && !day->season.loaded && !strcmp(game.message,"+1 Holiday Spirit Bottle   +6 coins   +1 XP"));
    CHECK(live_until(past_him,10*SIM_HZ) && game.winter.flight);
    int waited = 0;
    while (!talking()) {
        CHECK(++waited < 10*SIM_HZ);
        live(1);
    }
    CHECK(shown()); // Nobody talks while the bottle is on its way.
    listen(TALK_WINTER+9);

    // Empty: Stan shakes his head, and the message has the time.
    press(KEY_ESCAPE);
    int coins = day->kitchen.coins;
    live(60);
    click_shooter();
    CHECK(day->season.count == 1 && day->kitchen.coins == coins && !strncmp(game.message,"The next Holiday Spirit Bottle is ready in ",43));
    CHECK(game.winter.act == STAN_DENY || game.winter.next == STAN_DENY);

    // The first gift
    day->season.count = 55;
    CHECK(!season_gift_ready(&game));
    start(PATRICK,false);
    CHECK(offered(ACT_SEASON_START,ANY) && !offered(ACT_SEASON_REWARD,ANY) && !offered(ACT_SEASON_STORAGE,ANY));
    collect(PATRICK);
    CHECK(day->season.count >= 60 && season_gift_ready(&game) && day->season.goal == G_HIDE);
    listen(TALK_WINTER+10);
    choose(ACT_SEASON_REWARD,0);
    CHECK(prize_count(day,WINTER_PLANT_2) == 1 && !strcmp(game.message,"New in your prize storage: Festive Coral!"));
    CHECK(!offered(ACT_SEASON_REWARD,ANY) && !season_gift_ready(&game));
    choose(ACT_SEASON_STORAGE,ANY);
    CHECK(game.panel == BUILD_PANEL && game.build_page == STORAGE_PAGE);
    choose(ACT_RESTORE_DECOR,PRIZE_OFFER);
    click(aim((Cell){21,22}));
    choose(ACT_CONFIRM,ANY);
    CHECK(prizes_placed(day) == 1 && prizes_stored(day,-1) == 0 && season_index(day,&game.town) >= 0);
    reopen(20261204);

    perform(SQUIDWARD);
    listen(TALK_WINTER+11);
    choose(ACT_FINDS,ANY);
    CHECK(game.panel == FINDS_PANEL);
    press(KEY_ESCAPE);
    season_wood(day,25);
    listen(TALK_WINTER+12);
    perform(SPONGEBOB);
    listen(TALK_WINTER+13);
    perform(SPONGEBOB);
    listen(TALK_WINTER+14);
    perform(SQUIDWARD);
    CHECK(day->season.goal == G_SQUID);
    try_on(OUTFIT_SQUIDWARD_SANTA,NULL,NULL);
    // This goal has no scene of its own.
    live(5*SIM_HZ);
    CHECK(day->season.told && !talking());
    start(SQUIDWARD,true);
    press(KEY_ESCAPE);
    CHECK(parading(&game,SQUIDWARD));
    collect(SQUIDWARD);
    listen(TALK_WINTER+16);

    day->season.count = 1080;
    listen(TALK_WINTER_WON);
    for (int i = 1; i < winter->reward_count; ++i) choose(ACT_SEASON_REWARD,i);
    CHECK(prize_count(day,-1) == 14 && prize_count(day,NUTCRACKER_PLANKTON) == 1 && !offered(ACT_SEASON_REWARD,ANY));
    CHECK(offered(ACT_SEASON_START,ANY) && !season_goal(day)); // The jobs go on until the end.
    reopen(20270106);
    CHECK(season_running(day) && prize_count(day,-1) == 14);
    game.local_date = 20270107;
    live(1);
    CHECK(day->season.over && !strcmp(game.message,"The event is over!"));
    listen(TALK_WINTER_END);
    CHECK(game.panel == NO_PANEL && prizes_placed(day) == 1);
}

// The Move tool and the list take the shooter, but it has only one side.
static void moving(void)
{
    found(true,true);
    skip_to(G_FIRST);
    listen(TALK_WINTER+9);
    press(KEY_ESCAPE);
    CHECK(live_until(at_post,12*SIM_HZ));
    const Vector2 post = game.winter.post;
    const Season before = day->season;
    press(KEY_E);
    show(SITE.x,SITE.y,ZOOM_HOME);
    click(cell_screen(game.camera,SITE.x,SITE.y));
    CHECK(game.tool == PLACE && game.moving == season_index(day,&game.town) && !game.season_prop);
    press(KEY_F);
    CHECK(!game.preview_flipped && !offered(ACT_FLIP,ANY));
    click(aim((Cell){20,23}));
    choose(ACT_CONFIRM,ANY);
    CHECK(same(shooter_cell(),(Cell){20,23}) && !strcmp(game.message,"Moved to a new spot!") && game.dirty);
    CHECK(!city_at(game.city,SITE) && city_at(game.city,(Cell){20,23}));
    CHECK(before.loaded == day->season.loaded && before.count == day->season.count);
    live(3);
    CHECK((game.winter.post.x != post.x || game.winter.post.y != post.y) && live_until(at_post,20*SIM_HZ));
    reopen(20261205);
    CHECK(at_post() && same(shooter_cell(),(Cell){20,23}));

    press(KEY_M);
    if (game.panel != LIST_PANEL) editor_action(&game,(Action){ACT_LIST,0});
    CHECK(game.panel == LIST_PANEL);
    int index = season_index(day,&game.town);
    while (!offered(ACT_MOVE,index)) choose(ACT_MOVE_PAGE,game.move_page+1);
    choose(ACT_MOVE,index);
    CHECK(game.tool == PLACE && game.moving == index);
    press(KEY_ESCAPE);
    if (game.panel != NO_PANEL) press(KEY_ESCAPE);
    CHECK(game.tool == BROWSE && same(shooter_cell(),(Cell){20,23}));

    // The bubble launches, and so does the machine. Stan himself opens the panel.
    CHECK(live_until(at_post,20*SIM_HZ));
    day->season.loaded = 3;
    show(20,23,ZOOM_HOME);
    choose(ACT_SEASON_LAUNCH,ANY);
    CHECK(day->season.count == before.count+3 && game.winter.due == 3 && !offered(ACT_SEASON_LAUNCH,ANY));
    int shots = 0;
    for (int i = 0; i < 20*SIM_HZ && !(shown() && shots); ++i) {
        live(1);
        shots += shooter_launched(&game.winter);
    }
    CHECK(shots == 3 && shown());
    CHECK(live_until(at_post,SIM_HZ));
    choose(ACT_STAN,ANY);
    CHECK(game.panel == SEASON_PANEL);
    choose(ACT_SEASON_FIND,ANY);
    CHECK(game.panel == NO_PANEL && game.find_index == season_index(day,&game.town));
}

static void enclosed_shooter(const char *folder)
{
    found(true,true);
    skip_to(G_PLACE);
    listen(TALK_WINTER+G_PLACE);
    CHECK(roomy(YARD));
    for (int i = 0; i < 9; ++i) {
        if (i == 4) continue;
        Object pot = {WINTER_PLANT_2,YARD.x+i%3-1,YARD.y+i/3-1};
        CHECK(prize_win(day,pot.kind) && prize_place(day,&game.town,prize_count(day,-1)-1,pot,0));
    }
    CHECK(story_layout_changed(&game,WINTER_PLANT_2));
    put_shooter(YARD);
    listen(TALK_WINTER+G_LAUNCH);
    for (int i = 0; i < 2; ++i) {
        if (i) reopen(20261205);
        live(20*SIM_HZ);
        show(YARD.x,YARD.y,ZOOM_HOME);
        CHECK(game.winter.visitor && offered(ACT_STAN,ANY) && offered(ACT_SEASON_LAUNCH,ANY));
    }
    if (folder) {
        away();
        keep(folder,"73-stan-enclosed");
    }
    choose(ACT_STAN,ANY);
    CHECK(game.panel == SEASON_PANEL);
    press(KEY_ESCAPE);
    choose(ACT_SEASON_LAUNCH,ANY);
    CHECK(day->season.count == 1 && day_valid(day));
}

// Three jobs are running and a gift is waiting.
static void evening(void)
{
    found(true,true);
    skip_to(G_FIRST);
    listen(TALK_WINTER+9);
    day->season.count = 100;
    listen(TALK_WINTER+10);
    start(SPONGEBOB,false);
    start(PATRICK,false);
    start(SQUIDWARD,false);
    press(KEY_ESCAPE);
    CHECK(day->season.loaded == 1 && season_gift_ready(&game));
}

static void after_the_end(void)
{
    CHECK(!season_running(day) && day->season.over && season_index(day,&game.town) < 0 && !game.winter.snow);
    CHECK(!city_at(game.city,SITE) && prize_count(day,WINTER_PLANT_2) == 1 && prize_count(day,-1) == 1);
    CHECK(!strcmp(game.message,"The event is over! 1 gift is in Build > Decor > Storage.") && game.dirty);
    CHECK(!offered(ACT_SEASON,ANY) && !offered(ACT_SEASON_LAUNCH,ANY) && !offered(ACT_STAN,ANY));
    listen(TALK_WINTER_SHORT);
    CHECK(game.panel == NO_PANEL);
    live(5*SIM_HZ);
    CHECK(!game.winter.flurry); // The last flakes have fallen.
    // The reward is still there for everyone, wherever the end found them.
    collect(PATRICK);
    collect(SQUIDWARD);
    CHECK(day->season.count == 101+12 && prize_count(day,-1) == 1);
    collect(SPONGEBOB); // With these seven even the second gift is reached.
    CHECK(day->season.count == 120 && prize_count(day,WINTER_PLANT_5) == 1 && prize_count(day,-1) == 2);
    CHECK(!strcmp(game.message,"+7 Holiday Spirit Bottles and a new gift in Build > Decor > Storage!"));
    int year = game.local_date/10000;
    reopen(year*10000+801);
    live(5*SIM_HZ);
    CHECK(game.panel == NO_PANEL && !season_running(day) && prize_count(day,-1) == 2);
}

static void midnight(void)
{
    evening();
    game.local_date = 20270106;
    live(5*SIM_HZ);
    CHECK(season_running(day));
    // Midnight, with the panel open: it says so, and the end comes once it's closed.
    open_event();
    game.local_date = 20270107;
    live(SIM_HZ);
    CHECK(season_running(day) && game.panel == SEASON_PANEL && offered(ACT_SEASON_REWARD,0));
    CHECK(day->season.closed && !offered(ACT_SEASON_START,ANY) && offered(ACT_SEASON_CLAIM,PATRICK));
    CHECK(!season_run(day,120*MINUTE) && day->season.loaded == 1 && day_valid(day));
    press(KEY_ESCAPE);
    // Not in the middle of moving a house either.
    press(KEY_E);
    live(SIM_HZ);
    CHECK(season_running(day));
    press(KEY_ESCAPE);
    CHECK(game.tool == BROWSE);
    live(1);
    CHECK(game.winter.leaving && live_until(gone,2*SIM_HZ) && game.message_time > 0);
    after_the_end();
}

static void placement_cutoff(bool pinned, bool refocus, bool enter, const char *folder)
{
    found(true,true);
    skip_to(G_PLACE);
    listen(TALK_WINTER+G_PLACE);
    game.local_date = 20270106;
    choose(ACT_SEASON_PLACE,ANY);
    Vector2 at = aim(YARD);
    if (pinned) {
        click(at);
        CHECK(find(ACT_CONFIRM,ANY,&at));
    }
    live(1);
    CHECK(game.tool == PLACE && game.season_prop && game.pinned == pinned && season_can_place(day));
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    // A held click straddles midnight. On refocus the first input arrives
    // after the loop's calendar check but before any simulation tick.
    if (!refocus && !enter) {
        frame(at,PRESS);
        CHECK(game.pressed);
    }
    game.local_date = 20270107;
    if (refocus) {
        editor_cancel_pointer(&game);
        CHECK(season_close(day,game.local_date,0));
    } else {
        live(1);
        CHECK(game.panel == SEASON_PANEL && !game.pressed && !offered(ACT_CONFIRM,ANY));
    }
    if (enter) press(KEY_ENTER);
    else if (refocus) click(at);
    else frame(at,RELEASE);
    CHECK(day->season.closed && !season_can_place(day) && !day->season.placed);
    CHECK(game.panel == SEASON_PANEL && game.tool == BROWSE && !game.season_prop && !game.pinned);
    CHECK(!game.pressed && !game.message_time && !offered(ACT_CONFIRM,ANY) && !offered(ACT_SEASON_PLACE,ANY));
    CHECK(offered(ACT_CLOSE,ANY) && !city_at(game.city,YARD));
    if (folder) {
        away();
        keep(folder,"75-expired-placement");
    }
    press(KEY_ESCAPE);
    live(1);
    CHECK(day->season.over && !day->season.placed && !day->season.count && day_valid(day));
    CHECK(day->kitchen.coins == coins && day->kitchen.xp == xp && !prize_count(day,-1));
}

static void move_at_midnight(void)
{
    found(true,true);
    skip_to(G_FIRST);
    listen(TALK_WINTER+G_FIRST);
    press(KEY_ESCAPE);
    press(KEY_E);
    show(SITE.x,SITE.y,ZOOM_HOME);
    click(cell_screen(game.camera,SITE.x,SITE.y));
    CHECK(game.tool == PLACE && game.moving == season_index(day,&game.town) && !game.season_prop);
    click(aim(YARD));
    game.local_date = 20270107;
    live(1);
    CHECK(game.pinned && day->season.closed && offered(ACT_CONFIRM,ANY));
    press(KEY_ENTER);
    CHECK(game.tool == BROWSE && same(shooter_cell(),YARD) && city_at(game.city,YARD));
    live(1);
    CHECK(day->season.over && !city_at(game.city,YARD) && day_valid(day));
}

static void panel_cutoff(const char *folder)
{
    found(true,true);
    skip_to(G_HIDE);
    listen(TALK_WINTER+G_HIDE);
    game.local_date = 20270106;
    live(1);
    CHECK(offered(ACT_SEASON_START,ANY));
    game.local_date = 20270107;
    live(2*SIM_HZ);
    CHECK(game.panel == SEASON_PANEL && !offered(ACT_SEASON_START,ANY));
    if (folder) {
        away();
        keep(folder,"74-midnight-panel");
    }
    int coins = day->kitchen.coins;
    for (int i = 0; i < winter->task_count; ++i) {
        CHECK(!season_task_start(day,i));
        season_action(&game,(Action){ACT_SEASON_START,i});
    }
    CHECK(day_valid(day) && !season_run(day,120*MINUTE) && !season_launch(day,NULL));
    CHECK(!offered(ACT_SEASON_CLAIM,ANY) && day->kitchen.coins == coins && day->season.loaded == 1);
    reopen(20270107);
    CHECK(day->season.over && day->season.count == 61 && day->kitchen.coins >= coins+6);
}

static void summer(void)
{
    evening();
    reopen(20270715);
    CHECK(gone() && !game.winter.flurry);
    after_the_end();
    // And the next winter starts from the beginning.
    game.message_time = 0;
    game.local_date = 20271201;
    live(1);
    CHECK(season_running(day) && !day->season.count && !day->season.goal && !day->season.placed && prize_count(day,-1) == 2);
    listen(TALK_WINTER);
    // A clock that was set back changes nothing, and the panel shows no more than the whole window.
    Season now = day->season;
    game.local_date = 20261224;
    press(KEY_ESCAPE);
    live(SIM_HZ);
    CHECK(!memcmp(&now,&day->season,sizeof now) && season_days_left(day,20261224) == 37);
}

// A closed winter can still owe the tenth treat. Save the debt even if no coins fit.
static void ended_treats(void)
{
    found(true,true);
    skip_to(G_TREATS);
    day->season.over = 1;
    day->season.done = 10;
    day->kitchen.coins = INT_MAX;
    int xp = day->kitchen.xp;
    uint32_t *due = &day->season.owed[SEASON_WINTER][SEASON_GOAL_PAY+G_TREATS];
    save_town(0);
    open_town(0,20270107);
    CHECK(game.dirty && day->season.goal == G_AGAIN && !day->season.done && *due == 1);
    CHECK(day->kitchen.coins == INT_MAX && day->kitchen.xp == xp);
    reopen(20271201);
    CHECK(day->season.goal == G_ATTIC && *due == 1);
    day->kitchen.coins -= 250;
    game.dirty = false;
    live(1);
    CHECK(game.dirty && !*due && day->kitchen.coins == INT_MAX && day->kitchen.xp == xp+25);
    reopen(20271201);
    CHECK(!*due && day->kitchen.coins == INT_MAX && day->kitchen.xp == xp+25);
}

static void opening_gift(const char *folder)
{
    found(true,true);
    skip_to(G_SUIT);
    listen(TALK_WINTER+G_SUIT);
    while (day->season.count < 112) {
        if (!day->season.loaded) season_run(day,10*MINUTE);
        CHECK(season_launch(day,NULL));
    }
    CHECK(day->season.count == 112);
    start(SQUIDWARD,true);
    press(KEY_ESCAPE);
    season_run(day,10*MINUTE);
    CHECK(day->season.loaded == 1);
    game.local_date = 20270107;
    live(1);
    CHECK(day->season.over && day->season.count == 113 && prize_count(day,-1) == 1);
    CHECK(season_task(day,SQUIDWARD) && !outfit_owned(day,OUTFIT_SQUIDWARD_SANTA));
    save_town(2);
    open_town(2,20271201);
    live(1);
    CHECK(day->season.opened == 20271201 && !day->season.count && !season_task(day,SQUIDWARD));
    CHECK(prizes_stored(day,WINTER_PLANT_2) == 1 && prizes_stored(day,WINTER_PLANT_5) == 1);
    CHECK(game.message_time > 0 && !strcmp(game.message,"1 gift is in Build > Decor > Storage."));
    CHECK(game.discovery_ticks > 0 && game.new_outfit == OUTFIT_SQUIDWARD_SANTA+1);
    if (folder) keep(folder,"76-opening-gift");
    try_on(OUTFIT_SQUIDWARD_SANTA,NULL,NULL);
    reopen(20271201);
    live(1);
    CHECK(prize_count(day,-1) == 2 && outfit_worn(day,SQUIDWARD) == OUTFIT_SQUIDWARD_SANTA);
    CHECK(!game.discovery_ticks && !game.message_time && !season_task_claim(day,SQUIDWARD,NULL));
}

// A winter award, a recipe and a special wish share one discovery board.
static void wardrobe_news(bool automatic)
{
    found(true,true);
    skip_to(G_SUIT);
    listen(TALK_WINTER+G_SUIT);
    day->season.count = 112;
    start(SQUIDWARD,true);
    press(KEY_ESCAPE);
    game.local_date = 20270107;
    live(1);
    CHECK(day->season.over && day->season.count == 113 && prize_count(day,-1) == 1);
    if (!automatic) {
        listen(TALK_WINTER_SHORT);
        waiting_who = SQUIDWARD;
        CHECK(live_until(collectable,12*SIM_HZ));
    }
    CHECK(outfit_earn(day,OUTFIT_ABRASIVE) && outfit_wear(day,SPONGEBOB,OUTFIT_ABRASIVE));
    game.outfits_seen = day->outfits;
    day->wishes[KRABS].served = day->wishes[SPONGEBOB].served = 1;
    day->croutons_made = 1;
    day->learned[0] = recipes[CROUTONS].did;
    day->learned[1] = recipes[SEA_SIR_SALAD].did;
    day->wishes[SPONGEBOB].food = SALAD;
    CHECK(day_special_wish(day,SPONGEBOB) && day_valid(day));
    if (automatic) {
        save_town(2);
        open_town(2,20271201);
    } else collect(SQUIDWARD);
    CHECK(prize_count(day,-1) == 2 && !season_task_claim(day,SQUIDWARD,NULL));
    CHECK(game.message_time > 0 && strstr(game.message,"Build > Decor > Storage"));
    game.discovery = SEA_SIR_SALAD;
    game.discovery_ticks = 2;
    live(1);
    CHECK(game.discovery_ticks == 1 && !game.new_outfit && !game.special_wish);
    live(1);
    CHECK(game.new_outfit == OUTFIT_SQUIDWARD_SANTA+1 && !game.special_wish);
    try_on(OUTFIT_SQUIDWARD_SANTA,NULL,NULL);
    live(1);
    CHECK(game.special_wish == SPONGEBOB+1 && game.discovery_ticks == 8*SIM_HZ && !game.new_outfit);
    CHECK(outfit_wear(day,SPONGEBOB,-1));
    live(1);
    CHECK(!game.special_wish && !game.discovery_ticks && day->wishes[SPONGEBOB].food == SALAD);
}

// On a direct return the load retires the shooter. The next tick pays the suit job.
static void direct_return(int bottles, bool claimed, bool expired)
{
    found(true,true);
    skip_to(G_SUIT);
    listen(TALK_WINTER+G_SUIT);
    day->season.count = bottles;
    if (claimed) CHECK(season_claim(day,0));
    start(SQUIDWARD,true);
    CHECK(day->season.loaded == 1);
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    save_town(2);
    open_town(2,20271201);
    CHECK(day->season.over && day->season.count == bottles+1);
    CHECK(prize_count(day,-1) == (bottles == 119 ? 2 : 1));
    CHECK(!strcmp(game.message,bottles == 112 && claimed ? "The event is over!" :
                  bottles == 119 && !claimed ? "The event is over! 2 gifts are in Build > Decor > Storage." :
                                               "The event is over! 1 gift is in Build > Decor > Storage."));
    if (expired) game.message_time = 0;
    float left = game.message_time;
    live(1);
    CHECK(day->season.opened == 20271201 && !day->season.count && !season_task(day,SQUIDWARD));
    CHECK(game.new_outfit == OUTFIT_SQUIDWARD_SANTA+1 && game.discovery_ticks == 5*SIM_HZ);
    if (bottles == 119 && expired) CHECK(!strcmp(game.message,winter->opening));
    else {
        const char *total = claimed || expired ? "1 gift is in Build > Decor > Storage." :
                                                "2 gifts are in Build > Decor > Storage.";
        CHECK(game.message_time > 0 && strstr(game.message,total));
        if (bottles == 119) CHECK(game.message_time < left); // No repeat or timer restart.
        live(2*SIM_HZ);
        CHECK(game.message_time > 0 && strstr(game.message,total));
        if (claimed) {
            editor_message(&game,"Another pickup");
            live(SIM_HZ);
            CHECK(!strcmp(game.message,"Another pickup"));
        }
        live(SIM_HZ*2);
        CHECK(game.message_time > 0 && !strcmp(game.message,winter->opening));
    }
    live(3*SIM_HZ);
    CHECK(game.message_time <= 0 && !season_task_claim(day,SQUIDWARD,NULL));
    CHECK(prizes_stored(day,WINTER_PLANT_2) == 1 && prizes_stored(day,WINTER_PLANT_5) == 1);
    CHECK(day->kitchen.coins == coins+76 && day->kitchen.xp == xp+19);
    reopen(20271201);
    CHECK(!game.message_time && prize_count(day,-1) == 2 && outfit_owned(day,OUTFIT_SQUIDWARD_SANTA));
    CHECK(day->kitchen.coins == coins+76 && day->kitchen.xp == xp+19);
}

static void full_storage(void)
{
    found(true,true);
    skip_to(G_FIRST);
    listen(TALK_WINTER+9);
    while (prize_win(day,HOLIDAY_TREE)) {}
    day->season.count = 130;
    listen(TALK_WINTER+10);
    CHECK(prize_count(day,-1) == PRIZE_LIMIT);
    for (int i = 0; i < 2; ++i) {
        choose(ACT_SEASON_REWARD,i);
        CHECK(!season_claimed(day,i) && season_can_claim(day,i) &&
              strstr(game.message,TextFormat("You own %d prizes",PRIZE_LIMIT)));
    }
    press(KEY_ESCAPE);
    game.local_date = 20270107;
    live(1);
    uint32_t *due = day->season.owed[SEASON_WINTER];
    CHECK(day->season.over && !strcmp(game.message,"The event is over!") && due[0] == 1 && due[1] == 1);
    reopen(20270108);
    CHECK(due[0] == 1 && due[1] == 1);
    // Room at last, on any later day.
    listen(TALK_WINTER_SHORT);
    day->prizes[PRIZE_LIMIT-1] = (Prize){0};
    CHECK(city_sync_story(game.city,&game.town));
    live(1);
    CHECK(prize_count(day,WINTER_PLANT_2) == 1 && !due[0] && due[1] == 1);
    CHECK(!strcmp(game.message,"1 gift is in Build > Decor > Storage."));
}

static void neighbors(void)
{
    // Nothing happens before Patrick lives here, and everything the moment he does.
    found(false,false);
    game.local_date = 20261210;
    season_opened(&game);
    live(10*SIM_HZ);
    CHECK(!season_running(day) && !offered(ACT_SEASON,ANY) && !game.winter.snow && !game.dirty);
    day->lots[PATRICK_LOT] = (Cell){15,21};
    CHECK(day_town(day,&game.town) && story_layout_changed(&game,ROCK_HOME));
    live(1);
    CHECK(season_running(day) && day->season.opened == 20261201);

    // Without Squidward the story waits, and the rest goes on.
    found(true,false);
    skip_to(G_HIDE);
    live(20*SIM_HZ);
    CHECK(!talking() && !season_untold(day) && season_missing(day) == SQUIDWARD);
    start(SPONGEBOB,false);
    CHECK(offered(ACT_SEASON_START,ANY) && offered(ACT_SEASON_REWARD,0) && offered(ACT_SEASON_FIND,ANY));
    press(KEY_ESCAPE);
    day->lots[SQUIDWARD_LOT] = (Cell){13,5};
    CHECK(day_town(day,&game.town) && story_layout_changed(&game,MOAI));
    listen(TALK_WINTER+10);
}

// One thing at a time, here and in the other panels.
static void busy(void)
{
    found(true,true);
    skip_to(G_FIRST);
    listen(TALK_WINTER+9);
    int first = -1;
    for (int i = winter->task_count-1; i >= 0; --i) if (winter->tasks[i].who == SPONGEBOB && winter->tasks[i].opens) first = i;
    CHECK(first >= 0 && offered(ACT_SEASON_START,first) && ui_activity_available(&game,SPONGEBOB));
    game.meals[SPONGEBOB].left = 100;
    CHECK(!offered(ACT_SEASON_START,first));
    game.meals[SPONGEBOB].left = 0;
    day->leash = (LeashJob){.kind=LEASH_GARY,.ticks=10*SIM_HZ};
    CHECK(!offered(ACT_SEASON_START,first));
    day->leash = (LeashJob){0};
    day->work[SPONGEBOB].phase = WORK_READY;
    CHECK(!offered(ACT_SEASON_START,first));
    day->work[SPONGEBOB].phase = WORK_IDLE;
    choose(ACT_SEASON_START,first);
    CHECK(!ui_activity_available(&game,SPONGEBOB) && season_busy(&game,SPONGEBOB) == winter->tasks[first].name);
    season_run(day,2*60*MINUTE);
    CHECK(!ui_activity_available(&game,SPONGEBOB) && !strcmp(season_busy(&game,SPONGEBOB),"Collect the event reward first"));
    // The same pickup is in the panel.
    choose(ACT_SEASON_CLAIM,SPONGEBOB);
    CHECK(!season_task(day,SPONGEBOB) && game.panel == SEASON_PANEL);

    // Neither of Squidward's other panels can start a job or take his event reward.
    found(true,true);
    skip_to(G_HIDE);
    listen(TALK_WINTER+G_HIDE);
    start(SQUIDWARD,true);
    press(KEY_ESCAPE);
    CHECK(season_run(day,10*MINUTE));
    story_action(&game,(Action){ACT_WORK_PANEL,SQUIDWARD});
    CHECK(game.panel == WORK_PANEL && !offered(ACT_WORK_CLAIM,SQUIDWARD) && !offered(ACT_WORK_START,SQUIDWARD));
    press(KEY_ESCAPE);
    story_action(&game,(Action){ACT_TUXEDO_PANEL,SQUIDWARD});
    CHECK(game.panel == WORK_PANEL && !offered(ACT_TUXEDO_CLAIM,SQUIDWARD) && !offered(ACT_TUXEDO_START,SQUIDWARD));
    press(KEY_ESCAPE);
    open_event();
    choose(ACT_SEASON_CLAIM,SQUIDWARD);
    CHECK(!season_task(day,SQUIDWARD) && day->season.goal == G_WOOD);
}

// Rent can come due while a worker finishes offline. A pending reward
// must leave the visit free to finish, including after the holidays.
static void offline_rent(void)
{
    const int helpers[] = {SPONGEBOB,PATRICK,SQUIDWARD};
    for (int i = 0; i < 3; ++i) {
        int who = helpers[i];
        found(true,true);
        skip_to(G_FIRST);
        listen(TALK_WINTER+G_FIRST);
        if (i == 2) {
            int j = 0;
            while (j < winter->task_count && !(winter->tasks[j].who == who && winter->tasks[j].opens &&
                                                 winter->tasks[j].indoors)) ++j;
            choose(ACT_SEASON_START,j);
        } else start(who,false);
        press(KEY_ESCAPE);
        day->saved_at = INT64_C(1798372800)*SIM_HZ;
        day_elapsed(day,day->saved_at+12*60*MINUTE);
        CHECK(day_job(day,who).phase == WORK_READY && day->visits[who] < 0);
        reopen(i == 2 ? 20270111 : 20261228);
        if (i == 2) listen(TALK_WINTER_SHORT);
        int entries = 0, inside = 0;
        for (int j = 0; j < 120*SIM_HZ; ++j) {
            int phase = game.walkers[who].phase;
            live(1);
            entries += phase != ENTER_HOUSE && game.walkers[who].phase == ENTER_HOUSE;
            inside += day->visits[who] > 0;
        }
        CHECK(entries <= 1 && inside && !day->visits[who] && !heading_home(&game,who));
        CHECK(day_valid(day) && season_task(day,who));
        collect(who);
    }
}

// Without a way through he is simply home after a while.
static void walled_in(void)
{
    found(true,true);
    skip_to(G_ATTIC);
    listen(TALK_WINTER);
    waiting_who = SPONGEBOB;
    Walker *w = &game.walkers[SPONGEBOB];
    start(SPONGEBOB,true);
    press(KEY_ESCAPE);
    while (heading_home(&game,SPONGEBOB)) {
        w->rest = 2; // He never gets to take a step.
        if (w->phase != ENTER_HOUSE) w->remaining = 0;
        live(1);
        CHECK(season_task(day,SPONGEBOB));
    }
    CHECK(indoors());
}

// On the land the City sells, outside of the first map
static void outskirts(void)
{
    found(true,true);
    day->kitchen.coins = 100000;
    day->sectors = 0xffff;
    CHECK(day_town(day,&game.town));
    city_free(game.city);
    game.city = city_import(day,12);
    CityQuote quote;
    CHECK(game.city && city_attach(game.city,day) && city_quote(game.city,(Cell){-1,1},&quote) &&
          city_purchase(game.city,quote) && day_town(day,&game.town));
    story_neighbors(&game);
    skip_to(G_PLACE);
    listen(TALK_WINTER+7);
    Cell at = {0,0};
    for (int i = 0; i < TOWN_SIZE*7 && !at.x; ++i) {
        Cell c = {-8+i%7,i/7};
        if (city_check_story(game.city,&game.town,(Object){BOTTLE_SHOOTER,c.x,c.y},-1,0) == PLACE_OK) at = c;
    }
    CHECK(at.x < 0);
    put_shooter(at);
    CHECK(live_until(talking,20*SIM_HZ));
    listen(TALK_WINTER+8);
    CHECK(live_until(at_post,20*SIM_HZ));
    reopen(20261205);
    CHECK(at_post() && same(shooter_cell(),at));
    click_shooter();
    CHECK(day->season.count == 1);
    game.message_time = 0;
    game.local_date = 20270107;
    live(1);
    CHECK(day->season.over && !city_at(game.city,at) && city_validate_layout(game.city,&game.town));
}

// Three towns, each with its own event. Opening one leaves nothing in the next.
static void three_towns(void)
{
    static const int goals[SAVE_COUNT] = {G_CHEER,G_FIRST,-1};
    Season kept[SAVE_COUNT];
    for (int i = 0; i < SAVE_COUNT; ++i) {
        found(goals[i] >= 0,true);
        if (goals[i] >= 0) skip_to(goals[i]);
        kept[i] = day->season;
        save_town(i);
    }
    for (int i = 0; i < SAVE_COUNT; ++i) {
        open_town(i,20261206);
        CHECK(!memcmp(&kept[i],&day->season,sizeof kept[i]));
        CHECK(game.winter.snow == (goals[i] >= 0) && game.winter.visitor == (goals[i] > G_PLACE));
        CHECK(game.winter.flurry == (goals[i] >= 0) && offered(ACT_SEASON,ANY) == (goals[i] >= 0));
    }
}

/* ---- what the panel says ------------------------------------------------------- */

static Image shot(void);

// Letters don't fill the height of their line.
static Rectangle ink(const Line *l)
{
    Rectangle b = l->box;
    return (Rectangle){b.x,b.y+.18f*b.height,b.width,.64f*b.height};
}

// Check from the panel title onwards, or from the level banner back in town.
static void read_panel(void)
{
    Rectangle board = game.level_ticks ? (Rectangle){62,0,1156,720} : (Rectangle){62,16,1156,692};
    const char *title = game.panel == NO_PANEL ? "Level up!" : winter->name;
    UnloadImage(shot());
    int first = 0;
    while (first < line_count && strcmp(lines[first].text,title)) ++first;
    CHECK(first < line_count);
    for (int i = first; i < line_count; ++i) {
        Rectangle a = lines[i].box;
        bool in = a.x >= board.x && a.y >= board.y && a.x+a.width <= board.x+board.width && a.y+a.height <= board.y+board.height;
        if (!in || lines[i].size < 14) {
            fprintf(stderr,"%s: size %g at %g,%g to %g,%g\n",lines[i].text,lines[i].size,a.x,a.y,a.x+a.width,a.y+a.height);
            CHECK(!"readable");
        }
        for (int j = first; j < i; ++j) {
            if (!strcmp(lines[i].text,lines[j].text) || !CheckCollisionRecs(ink(&lines[i]),ink(&lines[j]))) continue;
            fprintf(stderr,"%s runs into %s\n",lines[i].text,lines[j].text);
            CHECK(!"apart");
        }
    }
}

static bool says(const char *text)
{
    for (int i = 0; i < line_count; ++i) if (!strcmp(lines[i].text,text)) return true;
    return false;
}

// Check the actual lettering, including the payout and level strip drawn after the panel.
static void level_claim(int bottles)
{
    found(true,true);
    int goal = bottles == 53 ? G_FIRST : G_HIDE;
    skip_to(goal);
    listen(TALK_WINTER+goal);
    day->season.count = bottles;
    start(SPONGEBOB,false);
    const SeasonTask *task = season_task(day,SPONGEBOB);
    CHECK(task && task->count == 7);
    season_run(day,task->seconds*SIM_HZ);
    day->kitchen.xp = passport_xp(19)-1;
    LevelProgress prev = level_progress(day);
    int coins = day->kitchen.coins, jelly = day->jelly;
    choose(ACT_SEASON_CLAIM,SPONGEBOB);
    level_feedback(&game,prev);
    CHECK(day->season.count == bottles+7 && game.level_ticks == 4*SIM_HZ && game.message_time > 0);
    if (bottles == 53) CHECK(game.panel == NO_PANEL && season_untold(day));
    else CHECK(game.panel == SEASON_PANEL);
    read_panel();
    CHECK(says("+7 Holiday Spirit Bottles   +65 coins   +14 XP") && says("Level up!") && says("Lv 19"));
    live(SIM_HZ/2);
    open_event();
    choose(ACT_SEASON_REWARD,0);
    read_panel();
    CHECK(says("New in your prize storage: Festive Coral!") && says("+1000 coins") && says("+5 jelly"));
    CHECK(offered(ACT_SEASON_STORAGE,0) && !offered(ACT_SEASON_REWARD,0));
    CHECK(prizes_stored(day,WINTER_PLANT_2) == 1 && !season_task_claim(day,SPONGEBOB,NULL));
    CHECK(day->kitchen.coins == coins+1065 && day->kitchen.xp == prev.xp+14 && day->jelly == jelly+5);
    live(2*SIM_HZ);
    read_panel();
    CHECK(says("New in your prize storage: Festive Coral!") && says("Lv 19"));
    live(SIM_HZ);
    CHECK(game.message_time <= 0 && game.level_ticks);
    press(KEY_ESCAPE);
    CHECK(game.panel == NO_PANEL);
    if (bottles == 53) {
        // A waiting town conversation still goes first.
        game.pending_talk = TALK_CLEAR;
        live(game.level_ticks+1);
        CHECK(game.panel == NO_PANEL && season_untold(day));
        story_milestone(&game,story_stage(day));
        CHECK(talking() && game.talk_scene == TALK_CLEAR);
        press(KEY_ESCAPE);
        listen(TALK_WINTER+G_HIDE);
    }
}

static void readable(void)
{
    // Every goal, before and after its scene. The hint always names the next step.
    for (int goal = 0; goal <= G_END; ++goal)
        for (int told = 0; told < 2; ++told) {
            found(true,true);
            skip_to(goal);
            day->season.told = told;
            game.panel = SEASON_PANEL;
            read_panel();
            CHECK(says("Everyone has something to say about this.") == !told);
        }
    found(true,true);
    skip_to(G_ATTIC);
    listen(TALK_WINTER);
    read_panel();
    CHECK(says("Start the green job below. It earns an outfit: Santa!"));
    start(SPONGEBOB,true);
    read_panel();
    CHECK(says("The job is under way. The story goes on after it.") && says("On the way home"));
    season_run(day,2*MINUTE);
    read_panel();
    CHECK(says("All done! Collect the reward below.") && says("Collect"));

    // Without Squidward, then with a full shooter, large numbers and every gift under the pointer
    found(true,false);
    skip_to(G_HIDE);
    game.panel = SEASON_PANEL;
    read_panel();
    CHECK(says("Squidward doesn't live here yet."));
    found(true,true);
    skip_to(G_ALL);
    day->season.told = 1;
    day->season.loaded = 8;
    day->season.loading = 0;
    day->season.count = 1066;
    while (prize_win(day,HOLIDAY_TREE)) {}
    game.panel = SEASON_PANEL;
    read_panel();
    CHECK(says("Shooter full") && says(TextFormat("Prize storage (%d)",PRIZE_LIMIT)));
    for (int i = 0; i < winter->reward_count; ++i) {
        game.pointer = pixel((Vector2){142+i*76.6f,560});
        read_panel();
        const char *name = i < 13 ? catalog[winter->rewards[i].kind].name : "The big Secret Decoration";
        bool named = false;
        for (int j = 0; j < line_count; ++j) named |= !strncmp(lines[j].text,name,strlen(name));
        CHECK(named);
    }
    // Everything someone can be busy with
    const int jobs[] = {WORK_READY,WORK_GOING,WORK_OUTSIDE};
    for (int i = 0; i < 3; ++i) {
        day->work[SQUIDWARD].phase = jobs[i];
        read_panel();
    }
    day->work[SQUIDWARD].phase = WORK_IDLE;
    day->builder = 1;
    game.meals[SPONGEBOB].left = 100;
    read_panel();
    CHECK(says("Helping at a building site") && says("Enjoying a meal"));
    // The last day, and midnight with the panel open
    game.local_date = 20270106;
    read_panel();
    CHECK(says("Last day!"));
    game.local_date = 20270107;
    read_panel();
    CHECK(says("The holidays are over"));
}

/* ---- pictures ------------------------------------------------------------------- */

static void draw_world(void)
{
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
}

static Image shot(void)
{
    line_count = 0;
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    draw_world();
    menus(&game,&art,true);
    EndMode2D();
    Image image = LoadImageFromScreen();
    EndDrawing();
    return image;
}

static void keep(const char *folder, const char *name)
{
    char file[1024];
    snprintf(file,sizeof file,"%s/%s.png",folder,name);
    game.pointer = game.panel == NO_PANEL ? (Vector2){-50,-50} : game.pointer;
    Image image = shot();
    CHECK(ExportImage(image,file));
    UnloadImage(image);
}

static void shot_at(const char *folder, const char *name, float x, float y, int zoom, int sky)
{
    show(x,y,zoom);
    away();
    game.sky_ticks = sky;
    keep(folder,name);
    game.sky_ticks = MIDDAY;
}

static void skip_talk(void)
{
    while (talking()) press(KEY_ENTER);
    away();
}

// Gifts between and in front of what stands there already
static void decorate(void)
{
    static const struct { int kind; Cell at; } spots[] = {
        {HOLIDAY_TREE,{22,17}}, {GIFT_STACK_2,{24,19}}, {SNOW_SNORKELER,{16,16}}, {CANDY_ARCH,{20,22}},
        {LAWN_REINDEER,{10,18}}, {NUTCRACKER_2,{13,20}}, {NUTCRACKER_1,{13,24}}, {SNOW_GLOBE,{23,23}},
        {GARLAND_POLE,{16,24}}, {WINTER_PLANT_2,{17,23}}, {WINTER_PLANT_5,{26,17}}, {SANTA_TRAP,{22,21}},
        {GIFT_STACK_3,{14,10}}, {NUTCRACKER_PLANKTON,{20,18}}
    };
    for (int i = 0; i < (int)(sizeof spots/sizeof *spots); ++i) {
        CHECK(prize_win(day,spots[i].kind));
        Cell c = spots[i].at;
        // The nearest free place to the one in mind, with room for Stan
        Object best = {spots[i].kind,-1,-1};
        for (int j = 0, near = INT_MAX; j < TOWN_SIZE*TOWN_SIZE; ++j) {
            Object o = {spots[i].kind,j%TOWN_SIZE,j/TOWN_SIZE};
            int far = (o.x-c.x)*(o.x-c.x)+(o.y-c.y)*(o.y-c.y);
            if (far >= near || (abs(o.x-day->season.x) < 3 && abs(o.y-day->season.y) < 3) ||
                day_check_facing(day,&game.town,o,-1,0) != PLACE_OK) continue;
            near = far;
            best = o;
        }
        CHECK(prize_place(day,&game.town,i,best,0));
    }
    CHECK(story_layout_changed(&game,HOLIDAY_TREE));
}

static void until_flight(int ticks)
{
    for (int i = 0; i < 300 && game.winter.flight != ticks; ++i) live(1);
    CHECK(game.winter.flight == ticks);
    away();
}

// The first three speakers after Squidward's parade are the three helpers.
static void holiday_clothes(const char *folder)
{
    found(true,true);
    skip_to(G_ALL);
    const int outfits[] = {OUTFIT_SANTA,OUTFIT_TREE,OUTFIT_SQUIDWARD_SANTA};
    const char *cards[] = {"60-santa","61-tree","62-squidward-santa"};
    for (int i = 0; i < 3; ++i) {
        CHECK(outfit_earn(day,outfits[i]));
        story_outfits(&game);
        away();
        if (!i) keep(folder,"59-new-outfit");
        try_on(outfits[i],folder,cards[i]);
    }
    reopen(20261205);
    CHECK(live_until(talking,20*SIM_HZ) && game.talk_scene == TALK_WINTER+G_ALL);
    const char *scenes[] = {"63-scene-squidward","64-scene-spongebob","65-scene-patrick"};
    for (int i = 0; i < 3; ++i) {
        away();
        keep(folder,scenes[i]);
        press(KEY_ENTER);
    }
    skip_talk();
    CHECK(game.panel == SEASON_PANEL);
    keep(folder,"66-panel-dressed");
    press(KEY_ESCAPE);
    CHECK(season_launch(day,NULL));
    CHECK(live_until(at_post,20*SIM_HZ));
    live(5*SIM_HZ);
    // Hold the three walkers side by side, clear of the shooter pickup at every zoom.
    for (int i = 0; i < 3; ++i) {
        int who = outfit_defs[outfits[i]].who;
        Walker *w = &game.walkers[who];
        w->position = (Vector2){21+2*i,25-2*i};
        w->cell = game.neighbors[who] = (Cell){21+2*i,25-2*i};
        w->phase = STROLL;
        game.gait[who] = (Gait){0};
    }
    shot_at(folder,"67-street-day",23,23,ZOOM_HOME,MIDDAY);
    shot_at(folder,"68-street-night",23,23,ZOOM_HOME,NIGHT);
    shot_at(folder,"69-street-62",23,23,ZOOM_MIN,MIDDAY);
    shot_at(folder,"70-street-200",23,23,ZOOM_MAX,MIDDAY);
    shot_at(folder,"71-street-200-night",23,23,ZOOM_MAX,NIGHT);
    for (int i = 0; i < 3; ++i) start(outfit_defs[outfits[i]].who,false);
    press(KEY_ESCAPE);
    shot_at(folder,"72-street-jobs",23,23,ZOOM_MAX,MIDDAY);
}

static void pictures(const char *folder)
{
    seed = 2718;
    found(true,true);
    away();
    game.local_date = 20261205;
    live(SIM_HZ);
    keep(folder,"01-first-snow");
    CHECK(live_until(talking,20*SIM_HZ));
    live(3*SIM_HZ);
    keep(folder,"02-invitation");
    skip_talk();
    live(5);
    keep(folder,"03-panel-first-day");
    start(SPONGEBOB,true);
    away();
    live(20);
    keep(folder,"04-panel-running");
    press(KEY_ESCAPE);
    live(SIM_HZ);
    CHECK(heading_home(&game,SPONGEBOB));
    keep(folder,"05-on-the-way-home");
    waiting_who = SPONGEBOB;
    CHECK(live_until(settled,TRIP_LIMIT));
    away();
    keep(folder,"06-at-home");
    CHECK(live_until(collectable,8*MINUTE));
    keep(folder,"07-reward-ready");
    choose(ACT_SEASON_CLAIM,SPONGEBOB);
    live(8);
    away();
    keep(folder,"08-collected");

    found(true,true);
    skip_to(G_PLACE);
    CHECK(live_until(talking,20*SIM_HZ));
    skip_talk();
    live(5*SIM_HZ); // Until the snow falls as thick as it will
    away();
    keep(folder,"10-panel-shooter");
    choose(ACT_SEASON_PLACE,ANY);
    CHECK(roomy(YARD));
    click(aim(YARD));
    away();
    keep(folder,"11-placing");
    choose(ACT_CONFIRM,ANY);
    live(SIM_HZ);
    shot_at(folder,"12-stan-comes",YARD.x,YARD.y,ZOOM_HOME,MIDDAY);
    CHECK(live_until(talking,20*SIM_HZ));
    press(KEY_ENTER);
    show(YARD.x,YARD.y+1,ZOOM_HOME);
    away();
    keep(folder,"13-stan-speaks");
    skip_talk();
    CHECK(live_until(at_post,20*SIM_HZ));
    day->season.loaded = 5;
    day->season.loading = 5*MINUTE;
    live(4*SIM_HZ);
    shot_at(folder,"14-loaded",YARD.x,YARD.y,ZOOM_HOME,MIDDAY);
    show(YARD.x,YARD.y-2,ZOOM_HOME);
    choose(ACT_SEASON_LAUNCH,ANY);
    until_flight(5);
    keep(folder,"15-launch");
    show(YARD.x,YARD.y-2,ZOOM_MAX);
    until_flight(5);
    keep(folder,"16-launch-200");
    until_flight(12);
    keep(folder,"16-stan-cheers-200");
    show(YARD.x,YARD.y-2,ZOOM_HOME);
    game.sky_ticks = NIGHT;
    until_flight(5);
    keep(folder,"17-launch-night");
    game.sky_ticks = MIDDAY;

    found(true,true);
    skip_to(G_CRAFT);
    CHECK(live_until(talking,20*SIM_HZ));
    skip_talk();
    day->season.count = 327;
    for (int i = 0; i < 3; ++i) prize_win(day,winter->rewards[i].kind);
    day->season.claimed = 7;
    live(9);
    away();
    keep(folder,"20-panel-gifts");
    start(PATRICK,false);
    live(9);
    away();
    keep(folder,"21-panel-street");
    choose(ACT_SEASON_REWARD,3);
    live(9);
    away();
    keep(folder,"22-gift-claimed");
    choose(ACT_SEASON_STORAGE,ANY);
    away();
    keep(folder,"23-storage");
    choose(ACT_RESTORE_DECOR,PRIZE_OFFER+3);
    click(aim((Cell){22,20}));
    away();
    keep(folder,"24-placing-a-gift");

    // The whole track in town, then the same town after January 6.
    found(true,true);
    skip_to(G_ALL);
    day->season.told = 1;
    day->season.count = 1080;
    day->season.claimed = (1<<14)-1;
    day->season.goal = G_END;
    day->season.x = YARD.x;
    day->season.y = YARD.y;
    day->season.loaded = 6;
    CHECK(day_town(day,&game.town));
    decorate();
    CHECK(season_valid(day) && live_until(at_post,20*SIM_HZ));
    live(6*SIM_HZ);
    shot_at(folder,"30-gifts-day",18,19,ZOOM_HOME,MIDDAY);
    shot_at(folder,"31-gifts-night",18,19,ZOOM_HOME,NIGHT);
    shot_at(folder,"32-gifts-62",18,19,ZOOM_MIN,MIDDAY);
    shot_at(folder,"33-gifts-200",YARD.x-1,YARD.y,ZOOM_MAX,MIDDAY);
    shot_at(folder,"34-gifts-200-night",YARD.x-1,YARD.y,ZOOM_MAX,NIGHT);
    game.local_date = 20270107;
    live(4);
    shot_at(folder,"40-last-day-over",18,19,ZOOM_HOME,MIDDAY);
    CHECK(live_until(talking,20*SIM_HZ));
    live(2*SIM_HZ);
    keep(folder,"41-farewell");
    skip_talk();
    live(4*SIM_HZ);
    shot_at(folder,"42-january-day",18,19,ZOOM_HOME,MIDDAY);
    shot_at(folder,"43-january-night",18,19,ZOOM_HOME,NIGHT);
    game.panel = DECOR_PANEL;
    for (int i = 0; i < winter->reward_count; ++i) {
        int kind = winter->rewards[i].kind;
        game.decor_index = 0;
        while (game.decor_index < game.town.count && game.town.objects[game.decor_index].kind != kind)
            ++game.decor_index;
        CHECK(game.decor_index < game.town.count);
        keep(folder,kind == NUTCRACKER_1 ? "44-spongecracker" : TextFormat("44-gift-%02d",i+1));
        CHECK(says(winter->name) && !says("You earned it!"));
        if (kind == NUTCRACKER_1) CHECK(says("Note: Sponge nutcrackers") && says("may not actually work"));
    }

    // Without Squidward, and with something to say
    found(true,false);
    skip_to(G_HIDE);
    live(4*SIM_HZ);
    open_event();
    away();
    keep(folder,"50-panel-without-squidward");
    found(true,true);
    skip_to(G_FIRST);
    CHECK(live_until(talking,20*SIM_HZ));
    skip_talk();
    day->season.count = 59;
    start(PATRICK,false);
    day->season.count = 66;
    live(2);
    away();
    keep(folder,"51-panel-listen");
    holiday_clothes(folder);
    enclosed_shooter(folder);
    panel_cutoff(folder);
    placement_cutoff(true,true,false,folder);
    opening_gift(folder);
}

// A launch of three bottles, 30 frames a second
static void film(const char *folder)
{
    seed = 2718;
    found(true,true);
    skip_to(G_FIRST);
    CHECK(live_until(talking,20*SIM_HZ));
    skip_talk();
    press(KEY_ESCAPE);
    day->season.x = YARD.x;
    day->season.y = YARD.y;
    day->season.loaded = 3;
    CHECK(day_town(day,&game.town) && story_layout_changed(&game,BOTTLE_SHOOTER));
    CHECK(live_until(at_post,20*SIM_HZ));
    live(5*SIM_HZ);
    show(YARD.x,YARD.y-2,ZOOM_MAX);
    for (int i = 0; i < 12*SIM_HZ; ++i) {
        if (i == 20) choose(ACT_SEASON_LAUNCH,ANY);
        live(1);
        away();
        keep(folder,TextFormat("%04d",i));
    }
}

int main(int argc, char **argv)
{
    const bool review = argc == 3 && !strcmp(argv[1],"--pictures"), clip = argc == 3 && !strcmp(argv[1],"--clip");
    CHECK(argc == 1 || review || clip);
    SetTraceLogLevel(LOG_WARNING);
    if (argc == 1) {
        flat_art();
        story();
        moving();
        midnight();
        for (int i = 0; i < 8; ++i) placement_cutoff(i&1,i&2,i&4,NULL);
        move_at_midnight();
        panel_cutoff(NULL);
        summer();
        ended_treats();
        opening_gift(NULL);
        wardrobe_news(false);
        wardrobe_news(true);
        for (int count = 112; count <= 119; count += 7) {
            direct_return(count,true,false);
            direct_return(count,false,false);
            direct_return(count,false,true);
        }
        full_storage();
        neighbors();
        busy();
        offline_rent();
        enclosed_shooter(NULL);
        walled_in();
        outskirts();
        three_towns();
        city_free(game.city);
        game.city = NULL;
        art = (Art){0};
    }
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Season");
    if (!IsWindowReady()) return 77;
    CHECK(art_load(&art));
    if (argc == 1) {
        readable();
        level_claim(60);
        level_claim(53);
    }
    if (review) pictures(argv[2]);
    if (clip) film(argv[2]);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return EXIT_SUCCESS;
}
