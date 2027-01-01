/* Signed Story clearing, using the live actions and CPU hit tests only. */
#include "core/city_clear.h"
#include "core/elapsed.h"
#include "core/housing.h"
#include "editor.h"
#include "render/scenery.h"
#include "ui/widgets.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static const char *path = "outer-clear-test.town1";
static const Cell first = {-4,10}, coral = {-3,10}, clam = {26,9};

static void buy(int x, int y)
{
    CityQuote quote;
    CHECK(city_quote(game.city,(Cell){x,y},&quote) && city_purchase(game.city,quote));
}

static void setup(void)
{
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    game.city = city_import(&game.day,11);
    CHECK(city_attach(game.city,&game.day));
    buy(0,1);
    buy(-1,1);
    CHECK(day_town(&game.day,&game.town) && game.day.outer_parcels == 1);
    CHECK(game.day.kitchen.coins == 50 && game.day.kitchen.xp == 25);
    game.camera = (TownCamera){project(-5,13),ZOOM_HOME};
}

static void reload(void)
{
    City *loaded = NULL;
    CHECK(city_slot_save(game.city,path) && city_slot_load(&loaded,path,123) && !remove(path));
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    game.city = loaded;
    CHECK(city_attach(loaded,&game.day) && day_valid(&game.day) && day_town(&game.day,&game.town));
}

static void select_root(Cell c)
{
    game.camera = (TownCamera){project(c.x,c.y),ZOOM_HOME};
    SceneryHit hit;
    CHECK(scenery_piece(&game,&art,c,0,&hit));
    game.pointer = (Vector2){hit.box.x+hit.box.width/2,hit.box.y+hit.box.height/2};
    CHECK(story_scenery(&game,&art,true) && game.panel == CLEAR_PANEL);
    CHECK(game.clear_cell.x == c.x && game.clear_cell.y == c.y && game.clear_part == 0);
    CHECK((int)game.clear_kind == city_root_kind(game.city,c));
}

static Action button(ActionType type)
{
    Ui ui = {.game=&game,.art=&art,.live=true};
    for (int y = 150; y < 570; y += 20) {
        for (int x = 10; x < VIEW_W; x += 20) {
            game.pointer = (Vector2){x,y};
            clearing_panel(&ui);
            if (ui.act.type == type) return ui.act;
        }
    }
    return (Action){0};
}

static void reject_start(Cell c, int part, Kind kind)
{
    FirstDay before = game.day;
    bool cleared = city_cleared(game.city,c,0);
    game.clear_cell = c;
    game.clear_part = part;
    game.clear_kind = kind;
    game.panel = CLEAR_PANEL;
    game.dirty = false;
    editor_action(&game,(Action){ACT_CLEAR,0});
    CHECK(!game.dirty && game.panel == CLEAR_PANEL && !memcmp(&before,&game.day,sizeof before));
    CHECK(cleared == city_cleared(game.city,c,0));
    game.panel = NO_PANEL;
}

static void first_outside(void)
{
    setup();
    FirstDay *d = &game.day;
    unsigned random = d->random;
    CHECK(city_root_kind(game.city,first) == BLUE_CORAL);
    CHECK(!city_owned(game.city,(Cell){19,41}) && city_obstacle(game.city,(Cell){19,41}));
    reject_start((Cell){19,41},0,PINK_CORAL);
    reject_start((Cell){-5,13},0,BLUE_CORAL); // Bare sand.
    reject_start((Cell){INT_MIN,INT_MAX},0,BLUE_CORAL);
    reject_start(first,1,BLUE_CORAL);
    reject_start(first,0,SPROUT);
    CHECK(!day_start_clearing(d,first,0,BLUE_CORAL,NULL));
    FirstDay detached = *d;
    CHECK(!city_start_clearing(game.city,&detached,first,0,BLUE_CORAL,NULL));
    CHECK(!city_cleared(game.city,first,0));
    d->kitchen.coins = 4;
    reject_start(first,0,BLUE_CORAL);
    d->kitchen.coins = 50;
    d->jelly = INT_MAX;
    reject_start(first,0,BLUE_CORAL);
    d->jelly = 10;
    story_locate_scenery(&game,&art);
    CHECK(game.find_left > 0 && game.clear_cell.x < 0);
    select_root(first);
    Action action = button(ACT_CLEAR);
    CHECK(action.type == ACT_CLEAR && button(ACT_CAKE_PREVIEW).type == ACT_NONE);
    editor_action(&game,action);
    CHECK(game.panel == NO_PANEL && game.dirty && game.pickups.count == 1);
    CHECK(day_has_cleared(d) && d->outer_cleared && city_cleared(game.city,first,0));
    CHECK(!city_obstacle(game.city,first) && !scenery_piece(&game,&art,first,0,NULL));
    CHECK(d->kitchen.coins == 70 && d->kitchen.xp == 55 && (d->jelly == 11 || d->jelly == 12));
    CHECK(!day_unlocked(d,PATRICK_LOT) && !day_unlocked(d,SQUIDWARD_LOT));
    reject_start(first,0,BLUE_CORAL);
    reload();
    CHECK(d->outer_cleared && city_cleared(game.city,first,0) && day_clear_offer(d,CLAM).seconds == 600);

    // Both maps share the sixteen slots. Keep an empty slot before the
    // signed job on reload to catch compaction and duplicate payments.
    CHECK(day_start_clearing(d,(Cell){0,14},0,SPROUT,NULL));
    d->kitchen.coins = 24;
    reject_start(coral,0,PINK_CORAL);
    d->kitchen.coins = 65;
    select_root(coral);
    editor_action(&game,button(ACT_CLEAR));
    CHECK(game.dirty && day_clearing(d,coral,0) == 1 && day_clearing(d,coral,1) < 0);
    CHECK(d->clearing[1].ticks == 300*SIM_HZ && d->kitchen.coins == 40 && d->kitchen.xp == 55);
    CHECK(city_obstacle(game.city,coral) && !city_pave(game.city,coral,true));
    reject_start(coral,0,PINK_CORAL);
    Cell next = {-2,10};
    select_root(next);
    CHECK(game.clear_kind == BLUE_CORAL && button(ACT_CLEAR).type == ACT_NONE);
    FirstDay before = *d;
    CHECK(!city_start_clearing(game.city,d,next,0,BLUE_CORAL,NULL));
    CHECK(!memcmp(&before,d,sizeof before) && city_obstacle(game.city,next));
    reject_start(next,0,BLUE_CORAL);
    FirstDay bad = *d;
    bad.clearing[1].part = 1;
    CHECK(!day_valid(&bad) && !day_town(&bad,&game.town));
    bad = *d;
    bad.clearing[2] = bad.clearing[1];
    CHECK(!day_valid(&bad));
    bad = *d;
    bad.outer_cleared = false;
    CHECK(!day_valid(&bad) && !day_town(&bad,&game.town));
    bad = *d;
    bad.outer_parcels = 0;
    CHECK(!day_valid(&bad) && !day_town(&bad,&game.town));
    CHECK(day_step(d,15*SIM_HZ) && city_work_slots(game.city,d) == 1);
    select_root(next);
    CHECK(button(ACT_CLEAR).type == ACT_CLEAR); // The sprout's star is still waiting.
    CHECK(day_collect_clearing(d,0,NULL));
    d->saved_at = 100;
    d->saved_fast = true;
    reload();
    CHECK(day_clearing(d,coral,0) == 1 && d->clearing[1].ticks == 285*SIM_HZ);
    CHECK(!day_elapsed(d,100+14*SIM_HZ) && d->clearing[1].ticks == 5*SIM_HZ);
    CHECK(!city_collect_clearing(game.city,d,1,NULL));
    CHECK(day_advance(d,SIM_HZ,true) && !d->clearing[1].ticks);
    reload();
    CHECK(!day_collect_clearing(d,1,NULL) && !city_pave(game.city,coral,true));
    d->clearing[1].kind = SEAWEED;
    CHECK(!city_collect_clearing(game.city,d,1,NULL) && !city_slot_save(game.city,path));
    d->clearing[1].kind = PINK_CORAL;
    d->kitchen.xp = INT_MAX;
    CHECK(!city_collect_clearing(game.city,d,1,NULL) && city_obstacle(game.city,coral));
    d->kitchen.xp = 60;
    game.camera = (TownCamera){project(coral.x,coral.y),ZOOM_HOME};
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle bounds[PICKUP_CAPACITY];
    CHECK(pickup_targets(&ui,bounds) == 1);
    game.pointer = (Vector2){bounds[0].x+bounds[0].width/2,bounds[0].y+bounds[0].height/2};
    pickup_bubbles(&ui);
    CHECK(ui.act.type == ACT_CLEAR_JOB && ui.act.value == 1);
    editor_action(&game,ui.act);
    editor_action(&game,ui.act);
    CHECK(!d->clearing[1].kind && city_cleared(game.city,coral,0) && game.pickups.count == 1);
    CHECK(d->kitchen.coins == 40 && d->kitchen.xp == 85 && d->random == random);
    CHECK(city_pave(game.city,coral,true));
    reload();
    CHECK(city_paved(game.city,coral) && city_cleared(game.city,coral,0) && !d->clearing[1].kind);
    city_free(game.city);
}

static void first_inside(void)
{
    setup();
    FirstDay *d = &game.day;
    CHECK(day_start_clearing(d,clam,0,CLAM,NULL));
    CHECK(!d->outer_cleared && d->kitchen.coins == 70);
    CHECK(city_start_clearing(game.city,d,first,0,BLUE_CORAL,NULL));
    CHECK(!d->outer_cleared && d->kitchen.coins == 45 && d->kitchen.xp == 55);
    reload();
    CHECK(!d->outer_cleared && day_clearing(d,first,0) == 0);
    CHECK(day_step(d,300*SIM_HZ) && city_collect_clearing(game.city,d,0,NULL));
    CHECK(d->outer_cleared && d->kitchen.coins == 45 && d->kitchen.xp == 80);

    d->kitchen.coins = 100000;
    buy(1,3);
    buy(1,4);
    ClearingJob legacy[CLEAR_JOB_COUNT];
    int n = 0;
    for (int x = -9; x < 18 && n < CLEAR_JOB_COUNT; ++x) {
        for (int y = 9; y < 45 && n < CLEAR_JOB_COUNT; ++y) {
            Cell c = {x,y};
            int kind = city_root_kind(game.city,c);
            if (kind < 0 || !city_owned(game.city,c)) continue;
            CHECK(city_start_clearing(game.city,d,c,0,(Kind)kind,NULL));
            CHECK(day_clearing(d,c,0) == n);
            legacy[n] = d->clearing[n];
            if (++n % 2 == 0) CHECK(day_step(d,INT_MAX));
        }
    }
    CHECK(n == CLEAR_JOB_COUNT && d->clearing[n-1].cell.y >= TOWN_SIZE);
    CHECK(city_work_slots(game.city,d) == 2 && !day_start_clearing(d,clam,1,SPROUT,NULL));
    reject_start((Cell){12,42},0,PINK_CORAL);
    // Older towns could save all sixteen roots with time still remaining.
    memcpy(d->clearing,legacy,sizeof legacy);
    reload();
    CHECK(!memcmp(d->clearing,legacy,sizeof legacy) && day_valid(d));
    CHECK(city_work_slots(game.city,d) == 0 && day_step(d,INT_MAX));
    CHECK(city_work_slots(game.city,d) == 2 && city_collect_clearing(game.city,d,n-1,NULL));
    CHECK(day_start_clearing(d,clam,1,SPROUT,NULL) && day_clearing(d,clam,1) == n-1);
    city_free(game.city);
}

static void open_bakery(void)
{
    FirstDay *d = &game.day;
    d->kitchen.coins = 5000;
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&game.town,(Object){BAKERY,20,9}));
    d->kitchen.xp = 1875;
    d->jelly = CAKE_JELLY_PRICE;
}

static void signed_jelly(void)
{
    setup();
    FirstDay *d = &game.day;
    CHECK(city_start_clearing(game.city,d,first,0,BLUE_CORAL,NULL));
    d->kitchen.coins = 210;
    buy(-1,0);
    unsigned random = d->random;
    int jelly = d->jelly;
    // Two seaweed roots in the same clump roll different results using
    // the same town seed. Reverse collection order after a reload.
    for (int i = 0; i < 2; ++i) {
        CHECK(city_start_clearing(game.city,d,(Cell){-7+i,0},0,SEAWEED,NULL));
        CHECK(d->clearing[i].ticks == 60*SIM_HZ);
    }
    CHECK(!d->kitchen.coins && day_step(d,60*SIM_HZ));
    reload();
    Payout paid;
    CHECK(city_collect_clearing(game.city,d,1,&paid) && !paid.jelly && paid.xp == 5);
    CHECK(city_collect_clearing(game.city,d,0,&paid) && paid.jelly == 1 && paid.xp == 5);
    CHECK(d->random == random && d->jelly == jelly+1 && d->kitchen.xp == 65);
    open_bakery();
    CHECK(day_unlocked(d,PATRICK_LOT) && day_unlocked(d,SQUIDWARD_LOT) && day_cake_unlocked(d));
    city_free(game.city);
}

static void mixed_cake(void)
{
    setup();
    FirstDay *d = &game.day;
    Town *t = &game.town;
    CHECK(day_start_clearing(d,clam,0,CLAM,NULL));
    open_bakery();
    Cell center = {-2,11}, inside = {0,9};
    game.panel = CLEAR_PANEL;
    game.clear_cell = inside;
    game.clear_kind = BLUE_ROCK;
    CakeArea from_inside = story_cake_area(&game,&art);
    CHECK(from_inside.count == 3 && from_inside.parts[3][0] && from_inside.parts[4][0]);
    game.panel = NO_PANEL;
    CHECK(city_start_clearing(game.city,d,first,0,BLUE_CORAL,NULL));
    CHECK(day_step(d,300*SIM_HZ));
    CHECK(city_start_clearing(game.city,d,coral,0,PINK_CORAL,NULL));
    select_root(center);
    CHECK(button(ACT_CAKE_PREVIEW).type == ACT_CAKE_PREVIEW);
    editor_cake(&game,&art,ACT_CAKE_PREVIEW);
    CHECK(game.cake.preview && game.cake.area.count == 5 && game.cake.area.parts[0][4] == 1);
    CHECK(!game.cake.area.parts[1][0] && !game.cake.area.parts[1][1]);
    FirstDay before = *d;
    CakeArea bad = game.cake.area;
    bad.parts[4][4] = 1;
    ++bad.count;
    CHECK(!city_use_cake(game.city,d,t,&bad));
    CHECK(!memcmp(&before,d,sizeof before) && city_obstacle(game.city,center));
    d->jelly--;
    CHECK(!story_use_cake(&game,&art) && !day_cleared(d,inside,0) && city_obstacle(game.city,center));
    ++d->jelly;
    // A changed target invalidates the complete preview on both maps.
    CHECK(city_start_clearing(game.city,d,(Cell){-2,10},0,BLUE_CORAL,NULL));
    before = *d;
    editor_cake(&game,&art,ACT_CAKE_USE);
    CHECK(!game.cake.preview && !memcmp(&before,d,sizeof before) && city_obstacle(game.city,center));
    editor_cake(&game,&art,ACT_CAKE_PREVIEW);
    CHECK(game.cake.preview && game.cake.area.count == 4);
    editor_cake(&game,&art,ACT_CAKE_USE);
    CHECK(!game.cake.preview && game.dirty && game.panel == NO_PANEL && !d->jelly);
    CHECK(day_cleared(d,inside,0) && d->outer_cleared && city_cleared(game.city,center,0));
    CHECK(city_obstacle(game.city,first) && city_obstacle(game.city,coral));
    CHECK(!memcmp(d->clearing,before.clearing,sizeof d->clearing));
    CHECK(!memcmp(&d->kitchen,&before.kitchen,sizeof d->kitchen) && d->random == before.random);
    reload();
    CHECK(day_cleared(d,inside,0) && city_cleared(game.city,center,0) && !d->jelly);
    CHECK(!d->clearing[0].ticks && d->clearing[1].ticks && d->clearing[2].ticks);
    city_free(game.city);
}

int main(void)
{
    static unsigned char pixel[4] = {255,255,255,255};
    for (int kind = KELP; kind <= DRIFTWOOD; ++kind) {
        art.objects[kind] = (Texture2D){.id=1,.width=1,.height=1};
        art.masks[kind] = (Image){pixel,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    }
    first_outside();
    first_inside();
    signed_jelly();
    mixed_cake();
    return 0;
}
