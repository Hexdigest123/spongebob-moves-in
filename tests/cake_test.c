#include "editor.h"
#include "render/scenery.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static const Cell clam = {26,9};
// Seven roots on the border between parcels 1 and 2, three with companions.
static const CakeArea patch = {
    .center={18,6}, .count=10,
    .parts={{0,0,3,0,0}, {0}, {0,0,1,0,0}, {0,3,1,0,3}, {1,0,0,1,0}}
};

static void select_piece(Cell cell, int part)
{
    SceneryHit hit;
    CHECK(scenery_piece(&game,&art,cell,part,&hit));
    game.clear_cell = cell;
    game.clear_part = part;
    game.clear_kind = hit.kind;
    game.panel = CLEAR_PANEL;
}

static void setup(void)
{
    game_init(&game);
    game.mode = STORY;
    for (int kind = KELP; kind <= DRIFTWOOD; ++kind)
        art.objects[kind] = (Texture2D){.id=1,.width=1,.height=1};
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t) && day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 5000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,t,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}) && day_expand(d,2));
    d->kitchen.xp = 1875;
    d->jelly = 2*CAKE_JELLY_PRICE;
    CHECK(day_valid(d));
    select_piece(patch.center,0);
}

static void unlocked(void)
{
    setup();
    CHECK(day_start_clearing(&game.day,(Cell){10,24},0,CLAM,NULL));
    CHECK(day_expand(&game.day,1) && day_valid(&game.day));
}

static void reject(CakeArea area)
{
    FirstDay before = game.day;
    CHECK(!day_use_cake(&game.day,&game.town,&area));
    CHECK(!memcmp(&game.day,&before,sizeof before));
}

static void unavailable(void)
{
    static Game before;
    memcpy(&before,&game,sizeof before);
    CHECK(!story_cake_area(&game,&art).count && !story_use_cake(&game,&art));
    CHECK(!memcmp(&game,&before,sizeof before));
}

static void confirm(void)
{
    editor_cake(&game,&art,ACT_CAKE_PREVIEW);
    CHECK(game.cake.preview);
    editor_cake(&game,&art,ACT_CAKE_USE);
    CHECK(!game.cake.preview && game.cake.until && game.dirty && game.panel == NO_PANEL);
}

static void gates(void)
{
    setup();
    FirstDay *d = &game.day;
    CakeArea one = {.center=patch.center,.count=1,.parts={[2][2]=1}};
    CHECK(CAKE_JELLY_PRICE == 25 && !day_has_cleared(d) && !day_cake_unlocked(d));
    unavailable();
    reject(one);
    Payout paid;
    CHECK(day_start_clearing(d,(Cell){10,24},0,CLAM,&paid));
    CHECK(paid.coins == 25 && paid.xp == 30 && paid.jelly >= 1);
    select_piece(clam,1);
    d->sectors &= ~(1<<2);
    unavailable();
    reject((CakeArea){.center=clam,.count=2,.parts={[2][2]=3}});
    d->sectors |= 1<<2;
    d->kitchen.xp = 1874;
    unavailable();
    reject(one);
    d->kitchen.xp = 1875;
    d->construction[BAKERY_LOT] = 1;
    unavailable();
    reject(one);
    d->construction[BAKERY_LOT] = 0;
    CHECK(day_cake_unlocked(d));
    game.mode = SANDBOX;
    unavailable();
    game.mode = STORY;
    game.tool = ROADS;
    unavailable();
    game.tool = BROWSE;
    game.panel = NO_PANEL;
    unavailable();
    game.panel = CLEAR_PANEL;
    game.clear_kind = CLAM; // The selected part is the sprout.
    unavailable();
    game.clear_part = 2;
    unavailable();
    game.clear_part = 0;
    game.clear_cell = (Cell){INT_MAX,INT_MIN};
    unavailable();
    select_piece(clam,1);
    d->jelly = CAKE_JELLY_PRICE-1;
    CakeArea area = story_cake_area(&game,&art);
    CHECK(area.count == 5 && area.parts[2][2] == 3);
    reject(area);
    editor_cake(&game,&art,ACT_CAKE_PREVIEW);
    CHECK(game.cake.preview && !story_use_cake(&game,&art) && !game.dirty && game.panel == CLEAR_PANEL);
}

static void protection(void)
{
    unlocked();
    FirstDay *d = &game.day;
    Town *t = &game.town;
    CakeArea bad = patch;
    ++bad.count;
    reject(bad);
    bad = patch;
    bad.parts[2][2] = 0;
    --bad.count;
    reject(bad);
    bad = patch;
    bad.parts[4][3] |= 4;
    reject(bad);
    bad = patch;
    bad.center.x = INT_MAX;
    reject(bad);
    bad = patch;
    bad.parts[2][2] |= 2; // The solitary Sea Bulb has no companion.
    ++bad.count;
    reject(bad);
    bad = patch;
    bad.parts[4][4] = 1; // Bare sand, after the last valid piece in scan order.
    ++bad.count;
    reject(bad);

    d->sectors &= ~(1<<1);
    CHECK(story_cake_area(&game,&art).count == 7);
    reject(patch);
    d->sectors |= 1<<1;
    CHECK(day_road(d,t,(Cell){18,4},true));
    CHECK(!story_cake_area(&game,&art).parts[0][2]);
    reject(patch);
    CHECK(day_road(d,t,(Cell){18,4},false));
    CHECK(day_move(d,t,3,(Cell){17,7}));
    CHECK(!story_cake_area(&game,&art).parts[3][1]);
    reject(patch);
    CHECK(day_move(d,t,3,(Cell){23,15}));
    // Even an unexpected collision with a find must protect the whole root.
    d->finds.item[FIND_WOOD].tile = 1+7*TOWN_SIZE+20;
    CHECK(!story_cake_area(&game,&art).parts[3][4]);
    reject(patch);
    d->finds.item[FIND_WOOD].tile = 0;
    CHECK(day_clear(d,(Cell){20,7},0));
    CHECK(story_cake_area(&game,&art).parts[3][4] == 2);
    reject(patch);

    select_piece(clam,1);
    CHECK(day_road(d,t,(Cell){25,8},true)); // Canopy hides both pieces above the road.
    unavailable();
    CHECK(day_road(d,t,(Cell){25,8},false));
    art.objects[SPROUT].id = 0;
    unavailable();
    select_piece(clam,0);
    CHECK(story_cake_area(&game,&art).parts[2][2] == 1);
    art.objects[SPROUT].id = 1;
    CHECK(day_clear(d,clam,0));
    unavailable(); // The sprout survives; the clicked clam is gone.
    select_piece(clam,1);
    CHECK(story_cake_area(&game,&art).parts[2][2] == 2);
    confirm();
    CHECK(day_cleared(d,clam,1));
}

static void reload(void)
{
    FirstDay before = game.day;
    const char *path = "cake-test.town";
    CHECK(day_save(&before,path) && day_load(&game.day,path) && !remove(path));
    CHECK(day_valid(&game.day) && day_town(&game.day,&game.town));
    CHECK(before.jelly == game.day.jelly);
    CHECK(!memcmp(before.cleared,game.day.cleared,sizeof before.cleared));
    CHECK(!memcmp(before.clearing,game.day.clearing,sizeof before.clearing));
    CHECK(!memcmp(&before.kitchen,&game.day.kitchen,sizeof before.kitchen));
}

static void use(void)
{
    unlocked();
    FirstDay *d = &game.day;
    d->kitchen.coins = 0;
    d->jelly = 2*CAKE_JELLY_PRICE;
    FirstDay expected = *d;
    CakeArea area = story_cake_area(&game,&art);
    CHECK(area.center.x == 18 && area.center.y == 6 && area.count == patch.count);
    CHECK(!memcmp(area.parts,patch.parts,sizeof patch.parts));
    CHECK(!memcmp(&expected,d,sizeof expected));
    for (int y = 0; y < CAKE_SIDE; ++y)
        for (int x = 0; x < CAKE_SIDE; ++x)
            for (int part = 0; part < 2; ++part)
                if (patch.parts[y][x] & (1<<part))
                    CHECK(day_clear(&expected,(Cell){16+x,4+y},part));
    expected.jelly -= CAKE_JELLY_PRICE;
    confirm();
    CHECK(!memcmp(&expected,d,sizeof expected) && day_valid(d));
    CHECK(game.dirty && game.panel == NO_PANEL && game.cue == CUE_TAP && !game.pickups.count);
    CHECK(game.message_time > 0 && strstr(game.message,"10"));
    CHECK(scenery_piece(&game,&art,(Cell){18,3},0,NULL)); // One row beyond the blast.
    editor_cake(&game,&art,ACT_CAKE_USE);
    CHECK(!story_use_cake(&game,&art) && !memcmp(&expected,d,sizeof expected));
    game.panel = CLEAR_PANEL;
    unavailable();
    reject(area);
    reload();

    select_piece((Cell){14,0},0); // Actual town edge, not just a parcel boundary.
    area = story_cake_area(&game,&art);
    CHECK(area.count == 4 && area.parts[4][2] == 3);
    CakeArea bad = area;
    bad.parts[0][2] = 1;
    ++bad.count;
    reject(bad);
    confirm();
    CHECK(!d->jelly);
    reload();
    CHECK(day_cleared(d,(Cell){14,2},1) && day_cleared(d,patch.center,0));
}

static void jobs(void)
{
    unlocked();
    FirstDay *d = &game.day;
    Cell running = {18,4}, ready = {17,7};
    CHECK(day_start_clearing(d,running,1,BROAD_LEAF,NULL));
    CHECK(day_start_clearing(d,ready,0,BLUE_ROCK,NULL));
    CHECK(day_step(d,d->clearing[1].ticks));
    CHECK(d->clearing[0].ticks && !d->clearing[1].ticks);
    reject(patch);
    select_piece(running,0);
    unavailable();
    select_piece(ready,1);
    unavailable();
    select_piece(patch.center,0);
    CakeArea area = story_cake_area(&game,&art);
    CHECK(area.count == 6 && !area.parts[0][2] && !area.parts[3][1]);
    FirstDay before = *d;
    confirm();
    CHECK(!memcmp(before.clearing,d->clearing,sizeof before.clearing));
    CHECK(!day_start_clearing(d,patch.center,0,SEA_BULB,NULL));
    CHECK(day_start_clearing(d,(Cell){18,3},0,BLUE_ROCK,NULL));
    reload();
    CHECK(day_collect_clearing(d,1,NULL) && !day_collect_clearing(d,1,NULL));
    CHECK(!day_cleared(d,ready,1) && !day_cleared(d,running,0));
    CHECK(day_step(d,d->clearing[0].ticks));
    CHECK(day_collect_clearing(d,0,NULL) && day_collect_clearing(d,2,NULL) && day_valid(d));
}

static void preview(void)
{
    unlocked();
    game.panel = NO_PANEL;
    game.camera = (TownCamera){project(clam.x,clam.y),ZOOM_HOME};
    static unsigned char pixel[] = {255,255,255,255};
    art.masks[SPROUT] = (Image){pixel,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    SceneryHit sprout;
    CHECK(scenery_piece(&game,&art,clam,1,&sprout));
    Rectangle b = sprout.box;
    game.pointer = (Vector2){b.x+b.width/2,b.y+b.height/2};
    CHECK(story_scenery(&game,&art,true) && game.panel == CLEAR_PANEL);
    CHECK(game.clear_kind == SPROUT && game.clear_part == 1);
    // The full preview is free, even with no jelly.
    game.pointer = (Vector2){b.x-230,b.y+b.height/2+99};
    if (b.x+b.width/2 <= VIEW_W/2) game.pointer.x = b.x+b.width+230;
    game.day.jelly = 0;
    Action button = menus(&game,&art,false);
    CHECK(button.type == ACT_CAKE_PREVIEW);
    FirstDay before = game.day;
    TownCamera camera = game.camera;
    editor_cake(&game,&art,button.type);
    CHECK(game.cake.preview && game.cake.area.count == 5);
    game.pointer = (Vector2){1060,525};
    CHECK(menus(&game,&art,false).type == ACT_BLOCK);
    editor_cake(&game,&art,ACT_CAKE_USE);
    CHECK(game.cake.preview && !game.dirty && !memcmp(&game.day,&before,sizeof before));
    game.day.jelly = CAKE_JELLY_PRICE-1;
    CHECK(menus(&game,&art,false).type == ACT_BLOCK);
    game.day.jelly = CAKE_JELLY_PRICE;
    CHECK(menus(&game,&art,false).type == ACT_CAKE_USE);
    before = game.day;
    game.pointer = (Vector2){410,390};
    CHECK(menus(&game,&art,false).type == ACT_BLOCK);
    game.pointer = (Vector2){851,527};
    CHECK(menus(&game,&art,false).type == ACT_CLOSE);
    editor_action(&game,menus(&game,&art,false));
    CHECK(!game.cake.preview && game.panel == CLEAR_PANEL && !game.dirty);
    editor_cake(&game,&art,ACT_CAKE_USE);
    CHECK(!story_use_cake(&game,&art));
    CHECK(game.camera.center.x == camera.center.x && game.camera.center.y == camera.center.y &&
          game.camera.zoom == camera.zoom && !memcmp(&game.day,&before,sizeof before));
    editor_cake(&game,&art,button.type);
    CHECK(game.cake.preview && game.cake.area.count == 5 && !game.dirty);
    art.objects[SHELL].id = 0; // A neighbor disappeared between preview and confirmation.
    game.pointer = (Vector2){1060,525};
    CHECK(menus(&game,&art,false).type == ACT_CAKE_USE);
    editor_cake(&game,&art,menus(&game,&art,false).type);
    CHECK(!game.cake.preview && !game.dirty && !game.cake.until && game.panel == CLEAR_PANEL);
    CHECK(!memcmp(&game.day,&before,sizeof before));
    // A purchase must leave all available Bakery ingredients intact.
    for (int food = 0; food < FOOD_COUNT; ++food)
        if (recipes[food].station == OVEN && day_recipe(&game.day,food)) game.day.kitchen.stock[food] = 1;
    before = game.day;
    editor_cake(&game,&art,ACT_CAKE_PREVIEW);
    CHECK(game.cake.preview && game.cake.area.count == 4);
    CHECK(menus(&game,&art,false).type == ACT_CAKE_USE);
    editor_cake(&game,&art,ACT_CAKE_USE);
    CHECK(!game.cake.preview && game.cake.until && game.dirty && game.panel == NO_PANEL);
    CHECK(cake_airborne(&game) && !scenery_piece(&game,&art,clam,1,NULL));
    game.clock.ticks += CAKE_TOSS_TICKS;
    CHECK(!cake_airborne(&game) && !scenery_piece(&game,&art,clam,1,NULL));
    CHECK(day_cleared(&game.day,clam,0) && day_cleared(&game.day,clam,1));
    CHECK(!day_cleared(&game.day,(Cell){25,11},0) && !game.day.jelly);
    CHECK(!memcmp(&before.kitchen,&game.day.kitchen,sizeof before.kitchen));
}

int main(void)
{
    gates();
    protection();
    use();
    jobs();
    preview();
    return 0;
}
