/* CPU-only: use the actual scenery masks, paid jobs and collection paths. */
#include "clear_brush.h"
#include "core/city_clear.h"
#include "core/housing.h"
#include "render/scenery.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static const Cell clam = {26,9};

static void setup(bool west)
{
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    game.tool = CLEAR_BRUSH;
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town) && day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->sectors = 0xffff;
    d->kitchen.coins = 250000;
    if (west) {
        game.city = city_import(d,11);
        CHECK(game.city && city_attach(game.city,d));
        CityQuote q;
        CHECK(city_quote(game.city,(Cell){-1,1},&q) && city_purchase(game.city,q));
    }
    CHECK(day_town(d,&game.town) && day_valid(d));
    game.camera = (TownCamera){west ? project(0,13) : project(26,9),ZOOM_HOME};
}

static void tutorial(void)
{
    Payout paid;
    CHECK(day_start_clearing(&game.day,(Cell){10,24},0,CLAM,&paid));
    CHECK(paid.coins == 25 && paid.xp == 30 && day_has_cleared(&game.day));
    for (int kind = KELP; kind <= DRIFTWOOD; ++kind) {
        if (kind == DAVE_HOME) continue;
        ClearOffer offer = day_clear_offer(&game.day,kind);
        CHECK(offer.cost > 0 && offer.seconds > 0);
    }
}

static void reject(void)
{
    static Game before;
    memcpy(&before,&game,sizeof before);
    CHECK(!brush_confirm(&game,&art) && !memcmp(&before,&game,sizeof before));
}

static Vector2 center(Cell cell, int part)
{
    SceneryHit hit;
    CHECK(scenery_piece(&game,&art,cell,part,&hit));
    return (Vector2){hit.box.x+hit.box.width/2,hit.box.y+hit.box.height/2};
}

static void classic(void)
{
    setup(false);
    Vector2 main = center(clam,0), sprout = center(clam,1);
    brush_begin(&game);
    brush_sample(&game,&art,main,main);
    CHECK(!game.brush.count && !game.brush.cost); // First clear stays single.
    tutorial();
    FirstDay before = game.day;
    game.mode = SANDBOX;
    brush_sample(&game,&art,main,main);
    game.mode = STORY;
    game.tool = BROWSE;
    brush_sample(&game,&art,main,main);
    game.tool = CLEAR_BRUSH;
    game.day.finds.item[FIND_WOOD].tile = 1+clam.y*TOWN_SIZE+clam.x;
    brush_sample(&game,&art,main,main);
    game.day.finds.item[FIND_WOOD].tile = 0;
    CHECK(town_place(&game.town,footprints,(Object){PINEAPPLE,27,10},-1));
    CHECK(pick_scenery(&game,&art,main,NULL) && pick_object(&game,&art,main) >= 0);
    brush_sample(&game,&art,main,main);
    CHECK(day_town(&game.day,&game.town));
    CHECK(!game.brush.count);

    brush_sample(&game,&art,main,main);
    brush_sample(&game,&art,main,main);
    CHECK(game.brush.count == 1 && game.brush.cost == 50);
    brush_sample(&game,&art,sprout,sprout);
    CHECK(game.brush.count == 2 && game.brush.cost == 55 && game.brush.full);
    CHECK(!memcmp(&before,&game.day,sizeof before));
    reject(); // No review panel yet.
    game.panel = BRUSH_PANEL;
    CHECK(brush_confirm(&game,&art));
    CHECK(game.brush.count == 2 && game.brush.cost == 55 && game.panel == BRUSH_PANEL);
    CHECK(!game.dirty && !game.cue && !game.message_time);
    CHECK(day_start_clearing(&before,clam,0,CLAM,NULL));
    CHECK(day_start_clearing(&before,clam,1,SPROUT,NULL));
    CHECK(!memcmp(&before,&game.day,sizeof before) && day_valid(&game.day));
    CHECK(game.day.clearing[0].ticks == 600*SIM_HZ && game.day.clearing[1].ticks == 15*SIM_HZ);
    reject(); // A second confirmation cannot start or charge either job.
    game.panel = NO_PANEL;
    brush_begin(&game);
    day_step(&game.day,15*SIM_HZ-1);
    CHECK(!day_collect_clearing(&game.day,1,NULL) && !brush_slots(&game));
    CHECK(day_step(&game.day,1) && brush_slots(&game) == 1);
    brush_sample(&game,&art,main,main);
    brush_sample(&game,&art,sprout,sprout);
    CHECK(!game.brush.count && !game.brush.cost); // Running and ready.
    Payout paid;
    CHECK(day_collect_clearing(&game.day,1,&paid) && paid.xp == 5 && !paid.coins);
    CHECK(brush_slots(&game) == 1);
    CHECK(day_cleared(&game.day,clam,1) && !day_cleared(&game.day,clam,0));
    CHECK(day_step(&game.day,585*SIM_HZ) && day_collect_clearing(&game.day,0,&paid));
    CHECK(paid.xp == 25 && !paid.coins && day_valid(&game.day));
}

static void canopy(void)
{
    setup(true);
    tutorial();
    Cell root = {-4,10};
    Vector2 p = {0};
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
        game.camera.zoom = zoom;
        p = cell_screen(game.camera,root.x,root.y);
        p.y -= 20*zoom_scale(zoom);
        Cell below = screen_cell(game.camera,p);
        CHECK(below.x != root.x && below.y != root.y);
        brush_begin(&game);
        brush_sample(&game,&art,p,p);
        CHECK(game.brush.count == 1 && game.brush.cost == 25);
        ClearingJob j = game.brush.items[0];
        CHECK(j.cell.x == root.x && j.cell.y == root.y && j.kind == BLUE_CORAL);
    }
    game.panel = BRUSH_PANEL;
    CHECK(city_start_clearing(game.city,&game.day,root,0,BLUE_CORAL,NULL));
    reject();
    game.panel = NO_PANEL;
    brush_begin(&game);
    brush_sample(&game,&art,p,p);
    CHECK(day_step(&game.day,300*SIM_HZ));
    brush_sample(&game,&art,p,p);
    CHECK(!game.brush.count && !game.brush.cost);
}

// One fast west-to-east sweep crosses three generated corals and one
// classic broad leaf. Neither endpoint is on a piece of selected scenery.
static void sweep(bool reverse)
{
    Vector2 a = cell_screen(game.camera,-10,10), b = cell_screen(game.camera,8,10);
    a.y -= 8;
    b.y -= 8;
    brush_sample(&game,&art,reverse ? b : a,reverse ? a : b);
}

static void mixed(void)
{
    setup(true);
    tutorial();
    FirstDay *d = &game.day;
    Cell coral = {-4,10}, leaf = {6,10};
    int coins = d->kitchen.coins;
    brush_begin(&game);
    sweep(false);
    CHECK(game.brush.count == 2 && game.brush.full && game.brush.cost == 50);
    sweep(true);
    CHECK(game.brush.count == 2 && game.brush.cost == 50 && d->kitchen.coins == coins);
    CHECK(brush_slots(&game) == 2);
    game.panel = BRUSH_PANEL;
    ClearingJob second = game.brush.items[1];
    game.brush.items[1] = game.brush.items[0];
    reject(); // Duplicate coral, same total price.
    game.brush.items[1] = second;
    CHECK(brush_confirm(&game,&art) && !brush_slots(&game) && d->kitchen.coins == coins-50);
    CHECK(d->clearing[0].ticks == 300*SIM_HZ && d->clearing[1].ticks == 300*SIM_HZ);
    CHECK(!city_collect_clearing(game.city,d,0,NULL));
    CHECK(day_step(d,300*SIM_HZ) && city_obstacle(game.city,coral) && brush_slots(&game) == 2);

    // Leave both stars in place. The next sweep reaches the remaining
    // generated coral and the classic leaf, in that order.
    game.panel = NO_PANEL;
    brush_begin(&game);
    sweep(false);
    CHECK(game.brush.count == 2 && game.brush.full && game.brush.cost == 125);
    game.panel = BRUSH_PANEL;
    d->kitchen.coins = 124;
    reject();
    d->kitchen.coins = coins-50;
    ++game.brush.cost;
    reject();
    --game.brush.cost;
    ClearingJob last = game.brush.items[1];
    CHECK(last.kind == BROAD_LEAF && last.cell.x == leaf.x && last.cell.y == leaf.y);
    --game.brush.items[1].ticks;
    reject();
    game.brush.items[1] = last;
    d->finds.item[FIND_WOOD].tile = 1+leaf.x+TOWN_SIZE*leaf.y;
    reject();
    d->finds.item[FIND_WOOD].tile = 0;
    // A stale rendered town still shows the leaf. The authoritative start
    // rejects the leaf, so the new coral start and charge must roll back.
    Town changed = game.town;
    CHECK(day_road(d,&changed,leaf,true));
    reject();
    CHECK(city_obstacle(game.city,game.brush.items[0].cell) && brush_slots(&game) == 2);
    CHECK(day_road(d,&changed,leaf,false));

    CHECK(brush_confirm(&game,&art) && day_valid(d));
    CHECK(d->kitchen.coins == coins-175 && !brush_slots(&game));
    for (int i = 0; i < 4; ++i) {
        ClearingJob j = d->clearing[i];
        CHECK(day_clearing(d,j.cell,j.part) == i);
        if (i < 3) CHECK(city_root_kind(game.city,j.cell) == (int)j.kind && j.cell.x == i-4);
    }
    CHECK(!d->clearing[0].ticks && !d->clearing[1].ticks);
    CHECK(d->clearing[2].ticks == 300*SIM_HZ && d->clearing[3].ticks == 6000*SIM_HZ);
    CHECK(day_step(d,300*SIM_HZ) && city_obstacle(game.city,coral) && brush_slots(&game) == 1);
    Payout paid;
    for (int i = 0; i < 3; ++i) {
        Cell c = d->clearing[i].cell;
        CHECK(city_collect_clearing(game.city,d,i,&paid));
        CHECK(paid.xp == 25 && !paid.jelly && !paid.coins && !city_obstacle(game.city,c));
        CHECK(!city_collect_clearing(game.city,d,i,NULL));
    }
    CHECK(d->outer_cleared && d->clearing[3].ticks == 5700*SIM_HZ);
    CHECK(day_step(d,5700*SIM_HZ) && day_collect_clearing(d,3,&paid));
    CHECK(paid.xp == 25 && day_cleared(d,leaf,0) && day_valid(d));
    reject();
}

static void construction(void)
{
    setup(true);
    tutorial();
    FirstDay *d = &game.day;
    d->harvests = 63;
    d->kitchen.stock[BURGER] = 1;
    brush_begin(&game);
    sweep(false);
    CHECK(game.brush.count == 2 && game.brush.cost == 50);
    game.panel = BRUSH_PANEL;
    CHECK(city_begin_build(game.city,d,&game.town,(Object){DAVE_HOME,24,13},0));
    CHECK(brush_slots(&game) == 1);
    reject(); // The reviewed pair no longer fits, even with all 16 records free.

    int coins = d->kitchen.coins;
    game.panel = NO_PANEL;
    brush_begin(&game);
    sweep(true);
    CHECK(game.brush.count == 1 && game.brush.full && game.brush.cost == 100);
    CHECK(game.brush.items[0].kind == BROAD_LEAF);
    game.panel = BRUSH_PANEL;
    CHECK(brush_confirm(&game,&art) && !brush_slots(&game) && d->kitchen.coins == coins-100);
    CHECK(day_build_step(d,45*SIM_HZ) && brush_slots(&game) == 1 && day_valid(d));
}

static void limits(void)
{
    setup(true);
    tutorial();
    FirstDay *d = &game.day;
    int n = 0;
    for (int y = 0; y < 9 && n < CLEAR_JOB_COUNT-2; ++y)
        for (int x = 0; x < TOWN_SIZE && n < CLEAR_JOB_COUNT-2; ++x) {
            SceneryHit h;
            if (!scenery_piece(&game,&art,(Cell){x,y},0,&h)) continue;
            CHECK(day_start_clearing(d,h.cell,h.part,h.kind,NULL));
            if (++n % 2 == 0) CHECK(day_step(d,43200*SIM_HZ));
        }
    CHECK(n == CLEAR_JOB_COUNT-2 && brush_slots(&game) == 2);
    brush_begin(&game);
    sweep(false);
    CHECK(game.brush.count == 2 && game.brush.full && game.brush.cost == 50);
    game.panel = BRUSH_PANEL;
    CHECK(city_start_clearing(game.city,d,(Cell){-2,10},0,BLUE_CORAL,NULL));
    CHECK(brush_slots(&game) == 1);
    reject();
    CHECK(day_collect_clearing(d,0,NULL) && brush_slots(&game) == 1);
    reject(); // Freeing another record doesn't finish the running coral.
    CHECK(day_step(d,300*SIM_HZ) && brush_slots(&game) == 2 && brush_confirm(&game,&art));
    CHECK(!brush_slots(&game) && day_valid(d));
    CHECK(day_step(d,300*SIM_HZ) && city_work_slots(game.city,d) == 2 && !brush_slots(&game));
    game.panel = NO_PANEL;
    brush_begin(&game);
    sweep(false);
    CHECK(!game.brush.count && !game.brush.cost && game.brush.full);
    CHECK(day_collect_clearing(d,1,NULL) && brush_slots(&game) == 1);
    sweep(false);
    CHECK(game.brush.count == 1 && game.brush.cost == 100 && game.brush.full);
}

int main(void)
{
    SetTraceLogLevel(LOG_NONE);
    for (int k = KELP; k <= DRIFTWOOD; ++k) {
        if (k == DAVE_HOME) continue;
        Image m = LoadImage(TextFormat("assets/moves-in/%s",catalog[k].path));
        CHECK(m.data);
        art.masks[k] = m;
        art.objects[k] = (Texture2D){.id=1,.width=m.width,.height=m.height};
    }
    classic();
    canopy();
    mixed();
    construction();
    limits();
    city_free(game.city);
    for (int k = KELP; k <= DRIFTWOOD; ++k)
        if (art.masks[k].data) UnloadImage(art.masks[k]);
    return 0;
}
