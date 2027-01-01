/* Headless Story: use the actual pantry hit targets, replay stale actions separately. */
#include "core/city_internal.h"
#include "core/level.h"
#include "core/quests.h"
#include "core/selling.h"
#include "editor.h"
#include "render/homes.h"
#include "render/scenery.h"
#include "ui/widgets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

// The towns below are fitted around the first sixteen rents, tile by tile and
// step by step. They leave out the later homes. Only the largest has them.
static bool later_home(int lot) { return lot >= FRANK_LOT && lot < FIRST_CITY_POT; }

static bool button(ActionType type, int value)
{
    for (int y = 8; y < VIEW_H; y += 16)
        for (int x = 8; x < VIEW_W; x += 16) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type == type && hit.value == value) return true;
        }
    return false;
}

static void click(ActionType type, int value)
{
    if (!button(type,value)) {
        fprintf(stderr,"Missing action %d:%d in panel %d\n",type,value,game.panel);
        exit(EXIT_FAILURE);
    }
    editor_action(&game,menus(&game,&art,false));
}

static void reopen(const char *format)
{
    const char *path = "pantry-test.town";
    FirstDay before = game.day;
    CHECK(day_save(&before,path));
    FILE *file = fopen(path,"rb");
    char magic[4];
    CHECK(file && fread(magic,1,sizeof magic,file) == sizeof magic);
    CHECK(!fclose(file) && !memcmp(magic,format,sizeof magic));
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    CHECK(day_load(&game.day,path) && !remove(path));
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    CHECK(!memcmp(&game.day.kitchen,&before.kitchen,sizeof before.kitchen));
    CHECK(!memcmp(&game.day.market,&before.market,sizeof before.market));
    CHECK(!memcmp(game.day.upgrades,before.upgrades,sizeof before.upgrades));
    CHECK(!memcmp(game.day.boost,before.boost,sizeof before.boost));
    CHECK(game.day.jelly == before.jelly && game.day.random == before.random);
    CHECK(game.panel == NO_PANEL && !game.selling && !game.dirty);
}

static void locate(int kind)
{
    click(ACT_FIND,kind);
    CHECK(game.panel == NO_PANEL && game.find_left > 0);
    CHECK(game.find_index >= 0 && game.find_index < game.town.count);
    CHECK(game.town.objects[game.find_index].kind == kind);
}

static void select_recipe(int food)
{
    int page = BOOK_PAGED ? food / PRODUCTS_PER_PAGE : 0;
    int step = page > game.book_page ? 1 : -1;
    for (int p = game.book_page; p != page; p += step) click(ACT_BOOK_PAGE,p+step);
    click(ACT_BOOK_SELECT,recipes[food].did);
    CHECK(game.panel == RECIPES_PANEL && game.book_product == recipes[food].did);
}

static void old_town(void)
{
    game_init(&game);
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    d->jelly = 50;
    CHECK(!day_upgrade_cost(d,FARM) && !day_upgrade(d,FARM));
    CHECK(!day_upgrade_cost(d,GRILL) && !day_upgrade(d,GRILL));
    CHECK(!day_boost(d,FARM,5) && d->jelly == 50);
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 50000;
    d->kitchen.stock[BURGER] = 6;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,20,21}));
    reopen("BBD3");

    FirstDay before = *d;
    editor_action(&game,(Action){ACT_PANTRY,0}); // I shortcut
    CHECK(game.panel == PANTRY_PANEL && !button(ACT_SELL_MODE,0));
    editor_action(&game,(Action){ACT_SELL_MODE,0});
    editor_action(&game,(Action){ACT_SALE_OPEN,BURGER});
    CHECK(!game.selling && game.panel == PANTRY_PANEL);
    click(ACT_RECIPES,0);
    CHECK(game.panel == RECIPES_PANEL && game.book_product == 1);
    CHECK(!button(ACT_START_JOB,BURGER));
    select_recipe(CROUTONS);
    CHECK(!day_recipe(d,CROUTONS) && !button(ACT_FIND,BAKERY));
    select_recipe(SALAD);
    CHECK(day_can_start(d,job_slot(GRILL,0),SALAD) && !button(ACT_START_JOB,SALAD));
    editor_action(&game,(Action){ACT_START_JOB,SALAD});
    click(ACT_CLOSE,0);
    CHECK(game.panel == PANTRY_PANEL);
    locate(SEED_SHOP);
    CHECK(!memcmp(&before,d,sizeof before) && !game.dirty);
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(d->kitchen.stock[BURGER] == 5);
}

static void offer(void)
{
    if (!game.selling) click(ACT_SELL_MODE,0);
    CHECK(game.selling);
    click(ACT_SALE_OPEN,BURGER);
    CHECK(game.panel == SALE_PANEL && game.sale_food == BURGER && game.sale_quantity == 1);
}

static void tray(bool stocked)
{
    if (meal_center(&game,BURGER).x < 0) tray_reveal(&game,BURGER);
    game.pointer = meal_center(&game,BURGER);
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == ACT_MEAL && hit.value == BURGER);
    editor_action(&game,hit);
    CHECK(game.drag_food == (stocked ? BURGER : -1));
    if (stocked) story_drop(&game,-1);
}

static void sales(void)
{
    FirstDay expected = game.day;
    int price = sale_price(&game.day,BURGER);
    CHECK(price > 0 && sale_quote(&game.day,BURGER,2) == 2*price);
    click(ACT_PANTRY,0);
    CHECK(!game.selling);
    click(ACT_SELL_MODE,0);
    CHECK(game.selling && !button(ACT_SALE_OPEN,PATTY));
    click(ACT_SELL_MODE,0);
    CHECK(!game.selling);
    offer();
    // On the 8-item layout a double click on the last row used to sell
    // the selected item. Check that the two hit regions stay separate.
    for (int y = 0; y < VIEW_H; y += 2)
        for (int x = 0; x < VIEW_W; x += 8) {
            game.pointer = (Vector2){x,y};
            if (menus(&game,&art,false).type != ACT_SALE_CONFIRM) continue;
            game.panel = PANTRY_PANEL;
            CHECK(menus(&game,&art,false).type != ACT_SALE_OPEN);
            game.panel = SALE_PANEL;
        }
    editor_action(&game,(Action){ACT_SALE_DELTA,-1});
    CHECK(game.sale_quantity == 1);
    click(ACT_SALE_ALL,0);
    CHECK(game.sale_quantity == 5);
    editor_action(&game,(Action){ACT_SALE_DELTA,1});
    CHECK(game.sale_quantity == 5);
    click(ACT_CLOSE,0);
    CHECK(game.panel == PANTRY_PANEL);
    editor_action(&game,(Action){ACT_SALE_CONFIRM,0});
    CHECK(!memcmp(&expected,&game.day,sizeof expected) && !game.dirty);

    offer();
    click(ACT_SALE_DELTA,1);
    click(ACT_SALE_DELTA,1);
    CHECK(game.sale_quantity == 3);
    click(ACT_SALE_DELTA,-1);
    CHECK(game.sale_quantity == 2);
    click(ACT_SALE_CONFIRM,0);
    CHECK(game.panel == PANTRY_PANEL && game.dirty);
    expected.kitchen.coins += 2*price;
    expected.kitchen.stock[BURGER] -= 2;
    CHECK(!memcmp(&expected,&game.day,sizeof expected));
    editor_action(&game,(Action){ACT_SALE_CONFIRM,0}); // Enough left for a duplicate.
    CHECK(!memcmp(&expected,&game.day,sizeof expected));
    reopen("BBD3");
    tray(true);

    click(ACT_PANTRY,0);
    offer();
    // Stock changed after opening the offer, but there is still enough to sell one.
    --game.day.kitchen.stock[BURGER];
    expected = game.day;
    editor_action(&game,(Action){ACT_SALE_CONFIRM,0});
    CHECK(!memcmp(&expected,&game.day,sizeof expected) && !game.dirty);
    reopen("BBD3");
    click(ACT_PANTRY,0);
    offer();
    click(ACT_SALE_ALL,0);
    CHECK(game.sale_quantity == 2);
    click(ACT_SALE_CONFIRM,0);
    CHECK(game.panel == PANTRY_PANEL && game.dirty);
    expected.kitchen.coins += 2*price;
    expected.kitchen.stock[BURGER] = 0;
    CHECK(!memcmp(&expected,&game.day,sizeof expected));
    CHECK(!button(ACT_SALE_OPEN,BURGER));
    click(ACT_CLOSE,0);
    tray(false);
    reopen("BBD3");
    tray(false);
}

static void recipes_by_stage(void)
{
    FirstDay *d = &game.day;
    CHECK(day_begin_build(d,&game.town,(Object){BAKERY,20,9},false));
    story_click(&game,day_lot_index(d,BAKERY_LOT));
    CHECK(game.panel == CONSTRUCTION_PANEL && !button(ACT_UPGRADE_PANEL,OVEN));
    int jelly = d->jelly;
    CHECK(!day_upgrade_cost(d,OVEN) && !day_upgrade(d,OVEN) && d->jelly == jelly);
    CHECK(!day_boost(d,OVEN,10) && d->jelly == jelly);
    click(ACT_CLOSE,0);
    CHECK(day_build_step(d,build_ticks(BAKERY_LOT)) == (1u << BAKERY_LOT));
    CHECK(day_upgrade_cost(d,OVEN) == 50);
    CHECK(day_stock_limit(d,BURGER) == 10 && day_stock_limit(d,TOAST) == 20);
    d->wishes[KRABS].served = 1;
    d->learned[0] = recipes[CROUTONS].did;
    CHECK(day_stock_limit(d,CROUTONS) == 24);
    reopen("BBDF");
    FirstDay before = *d;
    click(ACT_PANTRY,0);
    click(ACT_RECIPES,0);
    CHECK(game.book_product == 1);
    select_recipe(CROUTONS);
    CHECK(!d->kitchen.stock[TOAST] && !day_can_start(d,job_slot(OVEN,0),CROUTONS));
    select_recipe(SEA_SIR_SALAD);
    CHECK(!day_recipe(d,SEA_SIR_SALAD));
    // Follow the missing Croutons card in the detail pane, not the list entry.
    game.pointer = (Vector2){1037,390};
    Action ingredient = menus(&game,&art,false);
    CHECK(ingredient.type == (BOOK_PAGED ? ACT_BOOK_LINK : ACT_BOOK_SELECT) &&
          ingredient.value == recipes[CROUTONS].did);
    editor_action(&game,ingredient);
    CHECK(game.book_product == recipes[CROUTONS].did);
    locate(BAKERY);
    CHECK(!memcmp(&before,d,sizeof before));

    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&game.town,(Object){MOAI,10,1}));
    CHECK(day_stock_limit(d,BURGER) == 15 && day_stock_limit(d,TOAST) == 20);
    CHECK(day_build(d,&game.town,(Object){ROCK_HOME,15,1}));
    CHECK(day_stock_limit(d,BURGER) == 20 && day_stock_limit(d,TOAST) == 25);
    CHECK(day_stock_limit(d,CROUTONS) == 32);
    CHECK(day_build(d,&game.town,(Object){NET_STORE,12,5}));
    CHECK(day_stock_limit(d,JELLIED_TOAST) == 10);
    CHECK(day_build(d,&game.town,(Object){MARKET,15,5}));
    CHECK(day_build(d,&game.town,(Object){JUICE_BAR,9,5}));
    d->jelly_toast_made = d->croutons_made = 1;
    CHECK(day_stock_limit(d,JELLIED_TOAST) == 15);
    d->wishes[SPONGEBOB].served = 1;
    d->learned[1] = recipes[SEA_SIR_SALAD].did;
    reopen("BBDF");
    before = *d;
    click(ACT_PANTRY,0);
    click(ACT_RECIPES,0);
    for (int food = 0; food < FOOD_COUNT; ++food) {
        bool learned = food < CHUM_CHUNKS || food == FOOD_KELP;
        CHECK(day_recipe(d,food) == learned);
        select_recipe(food);
        if (!learned) {
            CHECK(!button(ACT_FIND,CHUMINATOR) && !button(ACT_FIND,CHUM_BUCKET));
            CHECK(!sale_price(d,food));
        }
    }
    select_recipe(SEA_SIR_SALAD);
    CHECK(!day_can_start(d,job_slot(GRILL,0),SEA_SIR_SALAD));
    locate(KRUSTY_KRAB);
    click(ACT_PANTRY,0);
    click(ACT_RECIPES,0);
    select_recipe(APPLE_JUICE);
    locate(JUICE_BAR);
    CHECK(!memcmp(&before,d,sizeof before) && !game.dirty);
}

static void open_station(int kind, Station station)
{
    click(ACT_PANTRY,0);
    locate(kind);
    story_click(&game,game.find_index);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == station);
}

// Both grills can fill with surplus meals before the Sell button unlocks.
// Make a real slot available again and finish Dave's first request.
static void early_grill_recovery(void)
{
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 3;
    d->kitchen.coins = 400;
    d->kitchen.stock[LETTUCE] = 3;
    d->kitchen.stock[SALAD] = 10;
    d->kitchen.stock[PATTY] = d->kitchen.stock[KETCHUP] = 1;
    int a = job_slot(GRILL,0), b = job_slot(GRILL,1);
    CHECK(day_start(d,a,SALAD) && day_start(d,b,SALAD));
    CHECK(day_step(d,45*SIM_HZ));
    reopen("BBD3");
    open_station(KRUSTY_KRAB,GRILL);
    click(ACT_COLLECT,a);
    CHECK(game.panel == FULL_PANEL);
    click(ACT_DISCARD_BATCH,a);
    CHECK(d->kitchen.stock[SALAD] == 10 && d->kitchen.jobs[b].food == SALAD);
    click(ACT_START_JOB,BURGER);
    CHECK(day_step(d,120*SIM_HZ));
    click(ACT_COLLECT,a);
    CHECK(d->kitchen.stock[BURGER] == 1 && day_build(d,&game.town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL) && day_valid(d));
}

static void capacity_recovery(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    int tomato = job_slot(FARM,0), first = job_slot(FARM,1), second = job_slot(FARM,2);
    CHECK(day_stock_limit(d,TOMATO) == 40);
    CHECK(day_start(d,tomato,TOMATO) && day_start(d,first,LETTUCE) && day_start(d,second,LETTUCE));
    CHECK(day_step(d,40*SIM_HZ));
    // An older town can already have more than the limit and a harvest waiting.
    k->stock[TOMATO] = 43;
    reopen("BBD3");
    CHECK(day_sell(d,TOMATO,4) && k->stock[TOMATO] == 39 && !day_batch_fits(d,TOMATO));
    FirstDay before = *d;
    editor_action(&game,(Action){ACT_COLLECT,tomato});
    CHECK(game.panel == FULL_PANEL && game.full_return == NO_PANEL);
    CHECK(game.full_slot == tomato && game.full_food == TOMATO);
    click(ACT_CLOSE,0);
    CHECK(game.panel == NO_PANEL);
    editor_action(&game,(Action){ACT_DISCARD_BATCH,tomato});
    CHECK(!memcmp(d,&before,sizeof before) && !game.dirty);

    // Shift-click the blocked crop first. Both neighboring harvests still fit.
    open_station(SEED_SHOP,FARM);
    game.batch_shift = true;
    click(ACT_COLLECT_ALL,tomato);
    game.batch_shift = false;
    CHECK(game.panel == PRODUCTION_PANEL && game.dirty);
    CHECK(k->stock[LETTUCE] == before.kitchen.stock[LETTUCE]+4 && k->stock[TOMATO] == 39);
    CHECK(k->jobs[first].food == -1 && k->jobs[second].food == -1);
    CHECK(k->jobs[tomato].food == TOMATO && !k->jobs[tomato].ticks);
    CHECK(k->xp == before.kitchen.xp+2*recipes[LETTUCE].xp);
    click(ACT_CLOSE,0);
    click(ACT_PANTRY,0);
    click(ACT_SELL_MODE,0);
    click(ACT_SALE_OPEN,TOMATO);
    click(ACT_SALE_CONFIRM,0);
    click(ACT_CLOSE,0);
    CHECK(k->stock[TOMATO] == 38 && day_batch_fits(d,TOMATO));
    int xp = k->xp;
    editor_action(&game,(Action){ACT_COLLECT,tomato});
    CHECK(game.panel == NO_PANEL && k->stock[TOMATO] == 40 && k->jobs[tomato].food == -1);
    CHECK(k->xp == xp+recipes[TOMATO].xp);
}

static void discard_batches(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    int first = job_slot(FARM,0), second = job_slot(FARM,1), active = job_slot(FARM,2);
    CHECK(day_sell(d,TOMATO,4));
    CHECK(day_start(d,first,TOMATO) && day_start(d,second,TOMATO) && day_start(d,active,ONION));
    CHECK(day_step(d,40*SIM_HZ));
    k->stock[TOMATO] = 40;
    k->stock[ONION] = day_stock_limit(d,ONION);
    reopen("BBD3");
    FirstDay expected = *d;
    CHECK(!day_discard(d,active,ONION));
    open_station(SEED_SHOP,FARM);
    click(ACT_COLLECT,first);
    CHECK(game.panel == FULL_PANEL && game.full_return == PRODUCTION_PANEL);
    CHECK(game.full_slot == first && game.full_food == TOMATO);
    editor_action(&game,(Action){ACT_DISCARD_BATCH,second});
    CHECK(!memcmp(d,&expected,sizeof expected) && !game.dirty);
    click(ACT_DISCARD_BATCH,first);
    expected.kitchen.jobs[first] = (Job){-1,0};
    CHECK(game.panel == PRODUCTION_PANEL && game.dirty && !memcmp(d,&expected,sizeof expected));
    CHECK(day_start(d,first,LETTUCE));
    click(ACT_CLOSE,0);
    editor_action(&game,(Action){ACT_COLLECT,active});
    CHECK(game.panel == NO_PANEL && k->jobs[active].ticks == 80*SIM_HZ);

    // Even another blocked recipe in the same slot is not the batch we saw.
    editor_action(&game,(Action){ACT_COLLECT,second});
    CHECK(game.panel == FULL_PANEL && game.full_slot == second);
    CHECK(day_sell(d,TOMATO,2) && day_collect(d,second));
    CHECK(day_start(d,second,LETTUCE) && day_step(d,20*SIM_HZ));
    k->stock[LETTUCE] = day_stock_limit(d,LETTUCE);
    expected = *d;
    editor_action(&game,(Action){ACT_DISCARD_BATCH,second});
    CHECK(!memcmp(d,&expected,sizeof expected));
    reopen("BBD3");
    editor_action(&game,(Action){ACT_COLLECT,second});
    CHECK(game.panel == FULL_PANEL && game.full_food == LETTUCE);
    click(ACT_DISCARD_BATCH,second);
    expected.kitchen.jobs[second] = (Job){-1,0};
    CHECK(game.panel == NO_PANEL && game.dirty && !memcmp(d,&expected,sizeof expected));
}

static void growing_capacity(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    int crop = job_slot(FARM,0);
    CHECK(day_start(d,crop,TOMATO) && day_step(d,40*SIM_HZ));
    k->stock[TOMATO] = 43;
    d->wishes[DAVE].served += 55;
    d->growth_orders = 55;
    CHECK(day_stock_limit(d,BURGER) == 25 && day_stock_limit(d,TOAST) == 30);
    CHECK(day_stock_limit(d,CROUTONS) == 40 && day_stock_limit(d,JELLIED_TOAST) == 20);
    d->wishes[DAVE].served += 95;
    d->growth_orders = 150;
    reopen("BBDS"); // The market clock has advanced alongside the crop.
    CHECK(day_stock_limit(d,BURGER) == 30 && day_stock_limit(d,TOAST) == 35);
    CHECK(day_stock_limit(d,CROUTONS) == 48 && day_slots(d,OVEN) == 6);
    CHECK(day_stock_limit(d,APPLE) == 40 && day_stock_limit(d,APPLE_JUICE) == 10);

    // All plots are unlocked, but only placing one can rescue this harvest.
    CHECK(day_plot_limit(d) == 12 && day_slots(d,FARM) == 3);
    CHECK(day_stock_limit(d,TOMATO) == 40 && !day_batch_fits(d,TOMATO));
    CHECK(!day_collect(d,crop) && k->stock[TOMATO] == 43 && k->jobs[crop].food == TOMATO);
    CHECK(day_build(d,&game.town,(Object){GARDEN,9,8}));
    reopen("BBDS");
    CHECK(day_stock_limit(d,TOMATO) == 50 && day_batch_fits(d,TOMATO));
    CHECK(!day_discard(d,crop,TOMATO) && day_collect(d,crop));
    CHECK(k->stock[TOMATO] == 45 && k->jobs[crop].food == -1);
    CHECK(day_build(d,&game.town,(Object){GARDEN,10,8}));
    CHECK(day_stock_limit(d,LETTUCE) == 60 && day_stock_limit(d,ONION) == 60);
    CHECK(day_stock_limit(d,FOOD_ORANGE) == 40 && day_stock_limit(d,ORANGE_JUICE) == 10);
    for (int i = 5; i < PLOT_COUNT; ++i) {
        int x = i < 9 ? i+6 : i+3;
        CHECK(day_build(d,&game.town,(Object){GARDEN,x,i < 9 ? 8 : 7}));
        CHECK(day_stock_limit(d,TOMATO) == 40+10*(i+1-START_PLOTS));
    }
    // Collecting the full twelve-plot garden uses 24 places in one press.
    k->stock[TOMATO] = 106;
    open_station(SEED_SHOP,FARM);
    game.batch_shift = true;
    click(ACT_START_ALL,TOMATO);
    CHECK(day_step(d,40*SIM_HZ));
    click(ACT_COLLECT_ALL,job_slot(FARM,11));
    game.batch_shift = false;
    CHECK(k->stock[TOMATO] == 130 && !day_batch_fits(d,TOMATO));
    for (int i = 0; i < PLOT_COUNT; ++i) CHECK(k->jobs[job_slot(FARM,i)].food == -1);
    click(ACT_CLOSE,0);

    // Six full batches must fit even though the usual oven limit is only 35.
    k->stock[TOAST] = 6;
    for (int i = 0; i < 6; ++i) CHECK(day_start(d,job_slot(OVEN,i),CROUTONS));
    CHECK(day_step(d,80*SIM_HZ));
    open_station(BAKERY,OVEN);
    game.batch_shift = true;
    click(ACT_COLLECT_ALL,job_slot(OVEN,5));
    game.batch_shift = false;
    CHECK(game.panel == PRODUCTION_PANEL && k->stock[CROUTONS] == 48);
    CHECK(!day_batch_fits(d,CROUTONS) && d->croutons_made == 7);
    for (int i = 0; i < 6; ++i) CHECK(k->jobs[job_slot(OVEN,i)].food == -1);
}

static void chum_pantry(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    click(ACT_CLOSE,0);
    CHECK(day_build(d,&game.town,(Object){CHUM_BUCKET,13,1}));
    click(ACT_PANTRY,0);
    locate(CHUM_BUCKET); // Only the robot parts card links here so far.
    click(ACT_PANTRY,0);
    click(ACT_RECIPES,0);
    select_recipe(CHUM_CHUNKS);
    CHECK(!day_recipe(d,CHUM_CHUNKS) && !button(ACT_FIND,CHUMINATOR));
    locate(CHUM_BUCKET); // The Bucket offers placement of the missing mill.
    CHECK(day_begin_build(d,&game.town,(Object){CHUMINATOR,13,21},false));
    click(ACT_PANTRY,0);
    click(ACT_RECIPES,0);
    for (int i = CHUM_CHUNKS; i <= CHUM_BURGER; ++i) {
        select_recipe(i);
        CHECK(!day_recipe(d,i) && !sale_price(d,i));
    }
    locate(CHUM_BUCKET);
    CHECK(day_build_step(d,build_ticks(CHUMINATOR_LOT)));
    CHECK(day_slots(d,CHUM_MILL) == 2 && day_slots(d,CHUM_GRILL) == 2);
    CHECK(day_stock_limit(d,CHUM_CHUNKS) == 21 && day_stock_limit(d,CHUM_PATTY) == 20);
    CHECK(day_stock_limit(d,CHUM_BURGER) == 10 && day_stock_limit(d,TOMATO) == 130);
    CHECK(day_stock_limit(d,CROUTONS) == 48);
    d->robot_parts = PARTS_LIMIT;
    d->chum_made = 1;
    k->stock[CHUM_CHUNKS] = 19; // Two free places cannot hold a batch of three.
    k->stock[CHUM_PATTY] = 20;
    k->stock[CHUM_BURGER] = 10;
    CHECK(!day_batch_fits(d,CHUM_CHUNKS));
    click(ACT_PANTRY,0);
    click(ACT_RECIPES,0);
    CHECK(button(ACT_GUIDE,0));
    for (int i = 0; i <= CHUM_BURGER; ++i) {
        CHECK(day_recipe(d,i));
        select_recipe(i);
        CHECK(game.pointer.x < 590); // List entry, not an ingredient shortcut.
    }
    CHECK(button(ACT_FIND,CHUM_BUCKET));
    select_recipe(CHUM_PATTY);
    game.pointer = (Vector2){891,390};
    Action chunks = menus(&game,&art,false);
    CHECK(chunks.type == (BOOK_PAGED ? ACT_BOOK_LINK : ACT_BOOK_SELECT) &&
          chunks.value == recipes[CHUM_CHUNKS].did);
    editor_action(&game,chunks);
    locate(CHUMINATOR);
    click(ACT_PANTRY,0);
    CHECK(button(ACT_FIND,CHUMINATOR) && button(ACT_FIND,NET_STORE));
    // Last card, immediately right of jelly. It must not alias a food or footer button.
    game.pointer = (Vector2){925,505};
    Action parts = menus(&game,&art,false);
    CHECK(parts.type == ACT_FIND && parts.value == CHUM_BUCKET);
    click(ACT_SELL_MODE,0);
    game.pointer = (Vector2){925,505};
    CHECK(menus(&game,&art,false).type != ACT_SALE_OPEN);
    for (int i = CHUM_CHUNKS; i <= CHUM_BURGER; ++i) {
        int stock = k->stock[i], coins = k->coins, price = sale_price(d,i);
        click(ACT_SALE_OPEN,i);
        CHECK(game.panel == SALE_PANEL && game.sale_food == i && game.sale_stock == stock);
        click(ACT_SALE_CONFIRM,0);
        CHECK(price > 0 && k->stock[i] == stock-1 && k->coins == coins+price);
        CHECK(day_batch_fits(d,i) && d->robot_parts == PARTS_LIMIT);
    }
}

static void orchard_menus(void)
{
    FirstDay *d = &game.day;
    click(ACT_CLOSE,0);
    d->kitchen.xp = 84175;
    d->kitchen.coins += 6500;
    d->kelp_harvests = 15; // Five shakes, five fries and five unspent kelp.
    bool built = false;
    for (int y = 0; !built && y < TOWN_SIZE; ++y)
        for (int x = 0; !built && x < TOWN_SIZE; ++x)
            built = day_build(d,&game.town,(Object){KELPSHAKE,x,y});
    CHECK(built);
    d->shakes_made = 5;
    built = false;
    for (int y = 0; !built && y < TOWN_SIZE; ++y)
        for (int x = 0; !built && x < TOWN_SIZE; ++x)
            built = day_build(d,&game.town,(Object){ICE_CREAM,x,y});
    CHECK(built);
    for (int kind = ORANGE_TREE; kind <= LIME_TREE; ++kind) {
        bool planted = false;
        for (int y = 0; !planted && y < TOWN_SIZE; ++y)
            for (int x = 0; !planted && x < TOWN_SIZE; ++x)
                planted = day_build(d,&game.town,(Object){kind,x,y});
        CHECK(planted);
    }
    d->kitchen.xp = 329075;
    d->kitchen.coins += 18500;
    const int gift_lots[] = {JUDY_LOT,FLOWER_LOT,FIRST_POT,PERFUME_LOT};
    for (int i = 0; i < 4; ++i) {
        int lot = gift_lots[i];
        built = day_built(d,lot);
        for (int y = 0; !built && y < TOWN_SIZE; ++y)
            for (int x = 0; !built && x < TOWN_SIZE; ++x)
                built = day_build(d,&game.town,(Object){lot_kinds[lot],x,y});
        CHECK(built);
    }
    for (int i = 0; i < FOOD_COUNT; ++i) {
        CHECK(day_recipe(d,i));
        d->kitchen.stock[i] = 5;
    }
    click(ACT_PANTRY,0);
    locate(LEMON_TREE);
    click(ACT_PANTRY,0);
    click(ACT_RECIPES,0);
    select_recipe(LIMEADE);
    game.pointer = (Vector2){891,390};
    Action fruit = menus(&game,&art,false);
    CHECK(fruit.type == (BOOK_PAGED ? ACT_BOOK_LINK : ACT_BOOK_SELECT) &&
          fruit.value == recipes[FOOD_LIME].did);
    editor_action(&game,fruit);
    CHECK(!button(ACT_FIND,MARKET));
    locate(LIME_TREE);

    click(ACT_PANTRY,0);
    bool paged = FOOD_COUNT + 2 > PANTRY_CAPACITY;
    if (paged) {
        for (int page = 1; page <= FOOD_COUNT / PRODUCTS_PER_PAGE; ++page)
            click(ACT_PANTRY_PAGE,page);
        CHECK(button(ACT_FIND,NET_STORE));
        if ((FOOD_COUNT+1) % PRODUCTS_PER_PAGE == 0) click(ACT_PANTRY_PAGE,game.pantry_page+1);
        CHECK(button(ACT_FIND,CHUM_BUCKET));
    } else CHECK(!button(ACT_PANTRY_PAGE,1));
    click(ACT_RECIPES,0);
    if (BOOK_PAGED) {
        click(ACT_BOOK_PAGE,1);
        CHECK(game.book_product == recipes[BURGER].did);
        select_recipe(CITRUS_SLURVEY);
        click(ACT_BOOK_LINK,recipes[LEMONADE].did);
        CHECK(game.book_page == 0 && game.book_product == recipes[LEMONADE].did);
        click(ACT_BOOK_BACK,0);
        CHECK(game.book_page == 1 && game.book_product == recipes[CITRUS_SLURVEY].did);
        select_recipe(KELP_SHAKE);
        click(ACT_BOOK_LINK,recipes[FOOD_KELP].did);
        CHECK(game.book_page == 1 && game.book_product == recipes[FOOD_KELP].did);
        click(ACT_BOOK_BACK,0);
        CHECK(game.book_product == recipes[KELP_SHAKE].did && button(ACT_FIND,KELPSHAKE));
        select_recipe(SALTY_BANANA);
        click(ACT_BOOK_LINK,recipes[BANANA_ICE].did);
        CHECK(button(ACT_FIND,ICE_CREAM));
        click(ACT_BOOK_LINK,recipes[BANANA].did);
        CHECK(button(ACT_FIND,MARKET));
        select_recipe(BANANA_BREAD);
        click(ACT_BOOK_LINK,recipes[SPONGE_CAKE].did);
        CHECK(button(ACT_FIND,BAKERY));
        select_recipe(KELP_FRIES);
        click(ACT_BOOK_LINK,recipes[POTATO].did);
        CHECK(button(ACT_FIND,SEED_SHOP));
        select_recipe(CAPSIZE);
        CHECK(button(ACT_FIND,PERFUME_SHOP));
        click(ACT_BOOK_LINK,recipes[CUP_CORAL].did);
        CHECK(button(ACT_FIND,FLOWER_POT));
    } else CHECK(!button(ACT_BOOK_PAGE,1));
    click(ACT_CLOSE,0);
    click(ACT_SELL_MODE,0);
    if (paged) {
        for (int p = game.pantry_page; p > 1; --p) click(ACT_PANTRY_PAGE,p-1);
        click(ACT_SALE_OPEN,CITRUS_SLURVEY);
        click(ACT_CLOSE,0);
        click(ACT_PANTRY_PAGE,0);
    }
    for (int i = 0; i < FOOD_COUNT; ++i) {
        if (paged && i && i % PRODUCTS_PER_PAGE == 0)
            click(ACT_PANTRY_PAGE,i / PRODUCTS_PER_PAGE);
        CHECK(button(ACT_SALE_OPEN,i));
        CHECK(game.pointer.y < 554);
    }
    click(ACT_CLOSE,0);
    open_station(MARKET,FRUIT);
    CHECK(button(ACT_START_JOB,BANANA));
    CHECK(button(ACT_START_JOB,APPLE) && button(ACT_START_JOB,FOOD_ORANGE));
    CHECK(!button(ACT_START_JOB,LEMON) && !button(ACT_START_JOB,FOOD_LIME));
    click(ACT_CLOSE,0);
    open_station(JUICE_BAR,JUICER);
    for (int i = 0; i < FOOD_COUNT; ++i)
        if (recipes[i].station == JUICER) CHECK(button(ACT_START_JOB,i));
    CHECK(!button(ACT_START_JOB,KELP_SHAKE));
    click(ACT_CLOSE,0);
    click(ACT_PANTRY,0);
    if (paged) click(ACT_PANTRY_PAGE,1);
    locate(KELPSHAKE);
    story_click(&game,game.find_index);
    CHECK(game.station == SHAKE_BAR && button(ACT_START_JOB,KELP_SHAKE));
    CHECK(!button(ACT_START_JOB,APPLE_JUICE));
    click(ACT_CLOSE,0);
    for (int i = 0; i < FOOD_COUNT; ++i) {
        tray_reveal(&game,i);
        game.pointer = meal_center(&game,i);
        CHECK((game.pointer.x >= 0) == wish_food(i));
        if (wish_food(i)) {
            Action meal = menus(&game,&art,false);
            CHECK(meal.type == ACT_MEAL && meal.value == i);
        }
    }
}

static void boost_clock(void)
{
    FirstDay d = game.day;
    int crop = job_slot(FARM,0), grill = job_slot(GRILL,0);
    d.jelly = 30;
    CHECK(!day_boost(&d,STATION_COUNT,5) && !day_boost(&d,FARM,7));
    CHECK(day_boost(&d,FARM,5) && d.jelly == 20 && d.boost[FARM] == 300*SIM_HZ);
    day_step(&d,295*SIM_HZ);
    CHECK(d.boost[FARM] == 5*SIM_HZ);
    CHECK(!day_boost(&d,FARM,10) && d.jelly == 20 && d.boost[FARM] == 5*SIM_HZ);
    CHECK(day_start(&d,crop,ONION) && day_start(&d,grill,PATTY));
    int ticks = d.kitchen.jobs[crop].ticks;
    CHECK(ticks == 120*SIM_HZ);
    // ETA is in production ticks, but the boost expires in active ticks.
    CHECK(day_production_eta(&d,ONION,ticks,false) == 115*SIM_HZ);
    CHECK(day_production_eta(&d,ONION,ticks,true) == 60*SIM_HZ);
    CHECK(day_production_eta(&d,PATTY,30*SIM_HZ,true) == 30*SIM_HZ);
    FirstDay fast = d;
    day_advance(&fast,SIM_HZ,true);
    CHECK(fast.boost[FARM] == 4*SIM_HZ && fast.kitchen.jobs[crop].ticks == 80*SIM_HZ);
    CHECK(fast.kitchen.jobs[grill].ticks == 10*SIM_HZ);
    day_advance(&fast,2*SIM_HZ,true);
    CHECK(!fast.kitchen.jobs[crop].ticks && fast.boost[FARM] == 2*SIM_HZ);

    // A single step crosses expiry: five seconds doubled, then two at 1x.
    day_advance(&d,7*SIM_HZ,false);
    CHECK(!d.boost[FARM] && d.kitchen.jobs[crop].ticks == 108*SIM_HZ);
    CHECK(d.kitchen.jobs[grill].ticks == 23*SIM_HZ);
    CHECK(day_boost(&d,FARM,10) && !d.jelly && d.boost[FARM] == 600*SIM_HZ);
    day_advance(&d,599*SIM_HZ,true);
    CHECK(d.boost[FARM] == SIM_HZ);
    day_step(&d,SIM_HZ);
    CHECK(!d.boost[FARM]);
}

static void upgrades(void)
{
    FirstDay *d = &game.day;
    Job *jobs = d->kitchen.jobs;
    int ripe = job_slot(FARM,0), last = job_slot(FARM,1), growing = job_slot(FARM,2);
    int grill = job_slot(GRILL,0);
    CHECK(day_start(d,ripe,LETTUCE) && day_start(d,last,TOMATO) && day_start(d,growing,ONION));
    CHECK(day_step(d,40*SIM_HZ-1));
    CHECK(day_start(d,grill,PATTY));
    d->jelly = 500;
    FirstDay before = *d;
    CHECK(!day_upgrade(d,(Station)-1) && !day_upgrade(d,STATION_COUNT));
    open_station(SEED_SHOP,FARM);
    click(ACT_UPGRADE_PANEL,FARM);
    CHECK(game.panel == UPGRADE_PANEL);
    editor_action(&game,(Action){ACT_UPGRADE,GRILL});
    CHECK(game.panel == UPGRADE_PANEL);
    click(ACT_CLOSE,0);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == FARM);
    editor_action(&game,(Action){ACT_UPGRADE,FARM});
    CHECK(!memcmp(d,&before,sizeof before) && !game.dirty);

    click(ACT_UPGRADE_PANEL,FARM);
    CHECK(button(ACT_UPGRADE,FARM));
    d->jelly = 49;
    CHECK(!button(ACT_UPGRADE,FARM));
    editor_action(&game,(Action){ACT_UPGRADE,FARM});
    before.jelly = 49;
    CHECK(!memcmp(d,&before,sizeof before) && !game.dirty);
    d->jelly = 500;
    const int cost[] = {50,100,150}, balance[] = {450,350,200};
    const int lettuce_seconds[] = {18,16,14}, onion_left[] = {72,64,56};
    for (int i = 0; i < 3; ++i) {
        CHECK(day_upgrade_cost(d,FARM) == cost[i]);
        if (i) click(ACT_UPGRADE_PANEL,FARM);
        click(ACT_UPGRADE,FARM);
        CHECK(game.panel == PRODUCTION_PANEL && game.dirty && d->upgrades[FARM] == i+1);
        editor_action(&game,(Action){ACT_UPGRADE,FARM});
        CHECK(d->jelly == balance[i] && d->kitchen.coins == before.kitchen.coins);
        CHECK(day_recipe_ticks(d,LETTUCE) == lettuce_seconds[i]*SIM_HZ);
        CHECK(jobs[ripe].food == LETTUCE && !jobs[ripe].ticks);
        CHECK(jobs[last].food == TOMATO && jobs[last].ticks == 1);
        CHECK(jobs[growing].food == ONION && jobs[growing].ticks == onion_left[i]*SIM_HZ+1);
        CHECK(jobs[grill].ticks == 30*SIM_HZ && day_upgrade_cost(d,GRILL) == 50);
    }
    CHECK(!day_upgrade_cost(d,FARM) && !day_upgrade(d,FARM) && d->jelly == 200);
    click(ACT_UPGRADE_PANEL,FARM);
    CHECK(game.panel == UPGRADE_PANEL && !button(ACT_UPGRADE,FARM));
    CHECK(button(ACT_BOOST_5,FARM) && button(ACT_BOOST_10,FARM));
    click(ACT_CLOSE,0);
    reopen("BBDS");
    CHECK(day_collect(d,ripe) && day_start(d,ripe,LETTUCE));
    CHECK(jobs[ripe].ticks == 14*SIM_HZ);

    const int kinds[] = {KRUSTY_KRAB,BAKERY,PINEAPPLE,MARKET,JUICE_BAR};
    const int foods[] = {PATTY,TOAST,JELLIED_TOAST,APPLE,APPLE_JUICE};
    d->jelly = 250;
    for (int i = 0; i < 5; ++i) {
        Station station = recipes[foods[i]].station;
        open_station(kinds[i],station);
        CHECK(day_upgrade_cost(d,station) == 50);
        click(ACT_UPGRADE_PANEL,station);
        click(ACT_UPGRADE,station);
        CHECK(game.panel == PRODUCTION_PANEL && d->jelly == 200-50*i);
        CHECK(day_recipe_ticks(d,foods[i]) == recipes[foods[i]].seconds*SIM_HZ*9/10);
        click(ACT_CLOSE,0);
    }
    CHECK(jobs[grill].ticks == 27*SIM_HZ && jobs[ripe].ticks == 14*SIM_HZ);
    reopen("BBDS");
}

static void boost_menu(void)
{
    FirstDay *d = &game.day;
    Job *jobs = d->kitchen.jobs;
    int lettuce = job_slot(FARM,0), tomato = job_slot(FARM,1), grill = job_slot(GRILL,0);
    open_station(SEED_SHOP,FARM);
    click(ACT_UPGRADE_PANEL,FARM);
    d->jelly = 9;
    CHECK(!button(ACT_BOOST_5,FARM) && !button(ACT_BOOST_10,FARM));
    editor_action(&game,(Action){ACT_BOOST_5,FARM});
    CHECK(!d->boost[FARM] && d->jelly == 9 && !game.dirty);
    d->jelly = 19;
    CHECK(button(ACT_BOOST_5,FARM) && !button(ACT_BOOST_10,FARM));
    editor_action(&game,(Action){ACT_BOOST_10,FARM});
    editor_action(&game,(Action){ACT_BOOST_5,GRILL});
    CHECK(!d->boost[FARM] && !d->boost[GRILL] && d->jelly == 19 && !game.dirty);

    d->jelly = 30;
    click(ACT_BOOST_5,FARM);
    CHECK(game.panel == PRODUCTION_PANEL && game.dirty && d->jelly == 20);
    CHECK(d->upgrades[FARM] == 3 && d->boost[FARM] == 300*SIM_HZ);
    click(ACT_UPGRADE_PANEL,FARM);
    CHECK(!button(ACT_BOOST_5,FARM) && !button(ACT_BOOST_10,FARM));
    editor_action(&game,(Action){ACT_BOOST_10,FARM});
    CHECK(d->jelly == 20 && d->boost[FARM] == 300*SIM_HZ);
    click(ACT_CLOSE,0);
    click(ACT_CLOSE,0);

    day_step(d,SIM_HZ);
    CHECK(jobs[lettuce].ticks == 12*SIM_HZ && jobs[grill].ticks == 26*SIM_HZ);
    CHECK(day_collect(d,tomato) && day_start(d,tomato,TOMATO));
    open_station(KRUSTY_KRAB,GRILL);
    click(ACT_UPGRADE_PANEL,GRILL);
    click(ACT_BOOST_10,GRILL);
    CHECK(game.panel == PRODUCTION_PANEL && !d->jelly && d->boost[GRILL] == 600*SIM_HZ);
    day_step(d,SIM_HZ);
    CHECK(jobs[tomato].ticks == 26*SIM_HZ && jobs[grill].ticks == 24*SIM_HZ);
    CHECK(d->boost[FARM] == 298*SIM_HZ && d->boost[GRILL] == 599*SIM_HZ);
    reopen("BBDS");
    day_step(d,SIM_HZ);
    CHECK(jobs[tomato].ticks == 24*SIM_HZ && jobs[grill].ticks == 22*SIM_HZ);
}

static Vector2 center(Rectangle box)
{
    return (Vector2){box.x+box.width/2,box.y+box.height/2};
}

static void shop_grid(int lot, int food)
{
    game_init(&game);
    game.mode = STORY;
    game.camera = (TownCamera){project(14,14),ZOOM_MIN};
    FirstDay *d = &game.day;
    day_init(d);
    d->kitchen.xp = 754075;
    d->lots[PINEAPPLE_LOT] = (Cell){15,16};
    if (gift_item(food)) {
        d->lots[FLOWER_LOT] = (Cell){14,22};
        d->lots[FIRST_POT] = (Cell){19,17};
    }
    d->lots[lot] = (Cell){11,22};
    CHECK(day_town(d,&game.town));
    Station s = recipes[food].station;
    CityBranch shops[] = {
        {.id=CITY_DYNAMIC,.station=GRILL,.number=2,.at={20,20},.slots=2},
        {.id=CITY_DYNAMIC+3,.station=s,.number=2,.at={22,11}}
    };
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < BRANCH_JOB_COUNT; ++j) shops[i].jobs[j].food = -1;
    City city = {.story=d,.attached=true,.branches=shops,.branch_count=2,.branch_capacity=2};
    game.city = &city;
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle boxes[PICKUP_CAPACITY];
    CityBranch *b = &shops[1];
    // Both roofs are at the same height and 440 design units apart.
    for (int n = 1; n <= 7; ++n) {
        if (s == FREEZER) d->extra_freezers = n-1;
        else d->gifts[s-FLORIST].extra_slots = n-1;
        b->slots = n;
        b->jobs[n-1] = d->kitchen.jobs[job_slot(s,n-1)] = (Job){food,0};
        CHECK(pickup_targets(&ui,boxes) == 2*n);
        for (int j = 0; j < n; ++j) {
            CHECK(boxes[n+j].x == boxes[j].x+440 && boxes[n+j].y == boxes[j].y);
            CHECK((boxes[n+j].y == boxes[n].y) == (j < (n == 7 ? 4 : 3)));
            game.pointer = center(boxes[n+j]);
            Action hit = menus(&game,&art,false);
            CHECK(hit.type == ACT_BRANCH_PICKUP && hit.value == BRANCH_JOB_COUNT+j);
        }
    }

    // Leave holes in both rows and a job still running. Reuse the old centers.
    b->jobs[1] = (Job){-1,0};
    b->jobs[4].ticks = 1;
    CHECK(city_branch_jobs_valid(&city,b));
    game.pointer = center(boxes[7]);
    editor_action(&game,menus(&game,&art,false));
    CHECK(b->jobs[0].food == -1 && game.pickups.count == 1);
    game.pointer = center(boxes[13]);
    game.batch_shift = true;
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == ACT_BRANCH_PICKUP && hit.value == BRANCH_JOB_COUNT+6);
    editor_action(&game,hit);
    CHECK(game.pickups.count == 5 && d->kitchen.stock[food] == 5*recipes[food].yield);
    for (int j = 0; j < 7; ++j) {
        CHECK(b->jobs[j].food == (j == 4 ? food : -1));
        CHECK(d->kitchen.jobs[job_slot(s,j)].food == food);
    }
    game.city = NULL;
}

// Keep every production site visible together at the ordinary 16:9 minimum zoom.
static Cell place_site(Town *town, int kind)
{
    for (int y = 4; y < 32; ++y)
        for (int x = 4; x < 32; ++x)
            if (town_place(town,footprints,(Object){kind,x,y},-1)) return (Cell){x,y};
    CHECK(false);
    return (Cell){-1,-1};
}

// Exercise the real menus at the nearest lower physical mouse pixel, including
// the extra map area outside the central design rectangle on wide/tall screens.
static Action pixel_hit(Viewport window, Vector2 p)
{
    game.pointer = viewport_pointer(window,(Vector2){(int)(window.x+p.x*window.scale),
                                                    (int)(window.y+p.y*window.scale)});
    return menus(&game,&art,false);
}

// At minimum size a bubble needs a five-pixel hit radius and one more
// pixel for the bobbing rim. Check the gaps against the actual HUD geometry.
static void check_hud_edges(Rectangle v, Vector2 p, float margin)
{
    if (p.y-margin < v.y+96) {
        CHECK(p.y-margin >= v.y && p.y+margin <= v.y+96);
        CHECK(!CheckCollisionCircles(p,margin,(Vector2){716,v.y+28},15));
        if (p.y == v.y+14) return;
        const float buttons[] = {v.x+55,973-v.x,1057-v.x,1141-v.x,1225-v.x};
        for (size_t i = 0; i < sizeof buttons/sizeof *buttons; ++i)
            CHECK(!CheckCollisionCircles(p,margin,(Vector2){buttons[i],v.y+60},i ? 31 : 33));
        CHECK(!CheckCollisionCircleRec(p,margin,(Rectangle){v.x+70,v.y+29,309,62}));
        CHECK(!CheckCollisionCircleRec(p,margin,(Rectangle){917-v.x,v.y+29,56,62}));
        for (int x = 404; x <= 748; x += 172) {
            CHECK(!CheckCollisionCircleRec(p,margin,(Rectangle){x-3,v.y+29,119,66}));
            CHECK(!CheckCollisionCircles(p,margin,(Vector2){x+116,v.y+60},31));
        }
    } else if (p.y+margin > 576-v.y) {
        CHECK(p.y-margin > 572-v.y && p.y+margin <= VIEW_H-v.y);
        CHECK(!CheckCollisionCircleRec(p,margin,(Rectangle){405+v.x,614-v.y,110,71}));
        CHECK(!CheckCollisionCircles(p,margin,(Vector2){841-v.x,604-v.y},17));
        const struct { int x,y,r; Rectangle label; } buttons[] = {
            {809,635,48,{775,664,68,31}}, {925,635,48,{891,664,68,31}},
            {1044,635,51,{1001,665,86,34}}, {1180,624,63,{1134,661,92,42}}
        };
        Vector2 q = {p.x+v.x,p.y+v.y};
        for (size_t i = 0; i < sizeof buttons/sizeof *buttons; ++i) {
            float radius = 1.06f*buttons[i].r;
            Vector2 button = {buttons[i].x,buttons[i].y};
            CHECK(!CheckCollisionCircles(q,margin,button,radius));
            button.y += .1f*radius;
            CHECK(!CheckCollisionCircles(q,margin,button,radius));
            CHECK(!CheckCollisionCircleRec(q,margin,buttons[i].label));
        }
    }
}

static Vector2 pickup_point(Viewport window, const Rectangle *boxes, int index)
{
    Rectangle view = view_bounds();
    Vector2 p = center(boxes[index]);
    float r = boxes[index].width/2-2;
    CHECK(2*r*window.scale >= (game.day.city_plots < 108 ? 10 : 9));
    CHECK(p.x-r >= view.x && p.x+r <= view.x+view.width);
    CHECK(!CheckCollisionCircleRec(p,r,(Rectangle){view.x+4,518,138,55})); // Gifts
    if (game.day.city_plots < 72) {
        CHECK(p.y-r >= view.y+118 && p.y+r <= 566-view.y);
    } else {
        // A full street can reach the edges of the HUD.
        // Include the shadows and bobbing artwork, beyond the hit radius.
        float margin = r+2;
        CHECK(p.x-margin >= view.x && p.x+margin <= view.x+view.width);
        if (p.y-margin < view.y+96 || p.y+margin > 576-view.y) {
            CHECK(r == 10);
            check_hud_edges(view,p,margin);
        }
        CHECK(!CheckCollisionCircleRec(p,margin,(Rectangle){520+view.x,572-view.y,233-2*view.x,140}));
        CHECK(!CheckCollisionCircleRec(p,margin,(Rectangle){view.x+12,580-view.y,384,127}));
        CHECK(!CheckCollisionCircleRec(p,margin,(Rectangle){view.x+408,617-view.y,104,64}));
        CHECK(!CheckCollisionCircles(p,margin,(Vector2){809-view.x,635-view.y},48));
        CHECK(!CheckCollisionCircles(p,margin,(Vector2){925-view.x,635-view.y},48));
        CHECK(!CheckCollisionCircles(p,margin,(Vector2){1044-view.x,635-view.y},51));
        CHECK(!CheckCollisionCircles(p,margin,(Vector2){1180-view.x,624-view.y},63));
    }
    CHECK(!CheckCollisionCircleRec(p,r,tray_box()));
    // At full harvest also check the actual fitted strip in check_toast.
    float width = game.day.city_plots > 96 ? 384 : 756;
    CHECK(!CheckCollisionCircleRec(p,r,(Rectangle){640-width/2,view.y+110,width,52}));
    CHECK(!CheckCollisionCircles(p,r,(Vector2){1180-view.x,624-view.y},63));
    if (game.activity_open) {
        Rectangle b = game.activity_box;
        CHECK(!CheckCollisionCircleRec(p,r,(Rectangle){b.x-3,b.y-3,b.width+6,b.height+6}));
    }
    if (game.discovery_ticks && CheckCollisionCircleRec(p,r,discovery_box(false))) {
        Ui ui = {.game=&game,.art=&art,.live=true};
        PickupHud hud;
        CHECK(pickup_layout(&ui,NULL,&hud) > index && hud.compact_discovery);
        CHECK(!CheckCollisionCircleRec(p,r+2,discovery_box(true)));
    }
    for (int i = 0; i < FIND_COUNT; ++i)
        if (game.day.finds.item[i].tile) CHECK(!CheckCollisionCircleRec(p,r,ground_find_box(&game,i)));
    for (int i = 0; i < index; ++i)
        CHECK(!CheckCollisionCircles(p,r,center(boxes[i]),boxes[i].width/2-2));
    return p;
}

static Action pickup_hit(Viewport window, const Rectangle *boxes, int index)
{
    return pixel_hit(window,pickup_point(window,boxes,index));
}

static float check_toast(Ui *ui, const Rectangle *boxes, int n)
{
    PickupHud hud;
    CHECK(pickup_layout(ui,NULL,&hud) == n);
    float text = hud.toast_text;
    CHECK(text >= 328 && text <= 700);
    if (n <= 794 || !game.discovery_ticks) CHECK(!hud.compact_discovery);
    Rectangle toast = {640-text/2-28,view_bounds().y+110,text+56,52};
    for (int i = 0; i < n; ++i) {
        CHECK(!CheckCollisionCircleRec(center(boxes[i]),boxes[i].width/2,toast));
        if (game.discovery_ticks)
            CHECK(!CheckCollisionCircleRec(center(boxes[i]),boxes[i].width/2,discovery_box(hud.compact_discovery)));
    }
    return text;
}

static void pinned_pickups(Ui *ui, Viewport window, const Action *hits, int n)
{
    Rectangle boxes[PICKUP_CAPACITY];
    CHECK(game.activity_open && pickup_targets(ui,boxes) == n);
    check_toast(ui,boxes,n);
    for (int i = 0; i < n; ++i) {
        Action hit = pickup_hit(window,boxes,i);
        CHECK(hit.type == hits[i].type && hit.value == hits[i].value);
    }
}

static const int workers[] = {KRABS,SQUIDWARD,DAVE,SANDY,PATRICK};
enum { WORKERS = sizeof workers/sizeof *workers };

static void ready_workers(void)
{
    const Vector2 positions[WORKERS] = {{14,16},{20,14},{12,24},{18,24},{10,18}};
    for (int i = 0; i < WORKERS; ++i) {
        int who = workers[i];
        game.day.work[who] = (IndoorJob){WORK_READY,0};
        game.walkers[who].position = positions[i];
        CHECK(day_work_unlocked(&game.day,who) && resident_available(&game,who));
        CHECK(CheckCollisionRecs(resident_box(&game,who),view_bounds()));
    }
}

// Find every active worker against the actual pickup bounds, confirming each
// through the full menu at a physical mouse pixel. Leave the last one hovered.
static Action work_targets(Ui *ui, Viewport window, const Rectangle *boxes, int n)
{
    ActionType pending[RESIDENT_COUNT] = {0};
    int left = 0;
    for (int i = 0; i < WORKERS; ++i) {
        int who = workers[i], phase = game.day.work[who].phase;
        if (phase == WORK_IDLE) continue;
        pending[who] = phase == WORK_READY ? ACT_WORK_CLAIM : ACT_WORK_PANEL;
        ++left;
    }
    Rectangle v = view_bounds();
    for (float y = v.y+v.height-16; y > v.y+110; y -= 32)
        for (float x = v.x+16; x < v.x+v.width; x += 32) {
            Ui probe = *ui;
            probe.act = (Action){0};
            game.pointer = (Vector2){x,y};
            activity_hud_avoiding(&probe,boxes,n);
            if (probe.act.type != ACT_WORK_CLAIM && probe.act.type != ACT_WORK_PANEL) continue;
            CHECK((unsigned)probe.act.value < RESIDENT_COUNT);
            if (pending[probe.act.value] != probe.act.type) continue;
            Action hit = pixel_hit(window,game.pointer);
            if (hit.type != probe.act.type || hit.value != probe.act.value) continue;
            pending[hit.value] = ACT_NONE;
            if (!--left) return hit;
        }
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (pending[i]) fprintf(stderr,"Missing work target %d for %s among %d pickups\n",
                                pending[i],resident_names[i],n);
    CHECK(false);
    return (Action){0};
}

// At 2x the view spans 20 diagonals. Shift the last rows right to keep
// both corner trees inside the window, leaving the starter road clear.
static Cell orchard_cell(int i, int trees)
{
    // At 192, start with four columns across the road, then use the same 168 sites.
    if (trees == 192) {
        if (i < 24) return (Cell){19+i%4,20+i/4};
        i -= 24;
    }
    if (trees == 168 || trees == 192) {
        // Six rows beside the road, then taper both ends to keep the
        // remaining 84 crowns in view. Leave (18,31) for the last lime.
        if (i < 84) return (Cell){4+i%14,20+i/14};
        i -= 84;
        int row = 0;
        for (int width = 19; i >= width; width -= 2) {
            i -= width;
            ++row;
        }
        return (Cell){4+row+i,26+row};
    }
    if (trees == 144) {
        int y = 20+i/12;
        return (Cell){6+i%12+(y > 28 ? y-28 : 0),y};
    }
    if (trees == 120) return (Cell){8+i%10+(i/10 == 11),20+i/10};
    return (Cell){9+i%8,20+i/8};
}

static Vector2 orchard_center(const FirstDay *d, int trees)
{
    if (trees == 168) return project(11.25f,23.75f);
    // At 144 trees the outer diagonals are -22 and -3, even after moving the last lime.
    if (trees == 144) return project(12.25f,24.75f);
    const FruitTree *first = &d->trees[0], *last = &d->trees[trees-1];
    return project((first->x+last->x)*.5f,(first->y+last->y)*.5f);
}

static void orchard_work(int trees)
{
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    day_init(d);
    d->sectors = 0xffff;
    game.city = city_import(d,44);
    Town sites;
    CHECK(game.city && city_attach(game.city,d) && day_town(d,&sites));
    d->kitchen.xp = passport_xp(PASSPORT_LAST);
    d->wishes[DAVE].served = 1;
    d->tree_seed = 1;
    int per_kind = trees/TREE_TYPES;
    for (int i = 0; i < trees; ++i) {
        int kind = APPLE_TREE+i/per_kind;
        Cell c = orchard_cell(i,trees);
        CHECK(town_place(&sites,footprints,(Object){kind,c.x,c.y},-1));
        d->trees[i] = (FruitTree){kind,c.x,c.y,0,2+i%5};
    }
    for (int lot = 0; lot < LOT_COUNT; ++lot)
        if (build_ticks(lot)) d->lots[lot] = place_site(&sites,lot_kinds[lot]);
    CHECK(passport_claim(d,PASSPORT_LAST,NULL));
    CHECK(day_town(d,&game.town));
    CHECK(city_sync_story(game.city,&game.town));
    story_neighbors(&game);
    for (int i = 0; i < TREE_TYPES; ++i) {
        int food = tree_defs[i].food;
        d->kitchen.stock[food] = city_stock_limit(game.city,d,food);
        CHECK(day_trees(d,APPLE_TREE+i) == per_kind && d->kitchen.stock[food] == 6*per_kind);
        CHECK(!story_product_fits(&game,food));
    }
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle boxes[PICKUP_CAPACITY];
    const int sizes[][2] = {{1024,768},{2560,720},{1280,720}};
    Viewport window;
    for (size_t s = 0; s < sizeof sizes/sizeof *sizes; ++s) {
        window = viewport_fit(sizes[s][0],sizes[s][1]);
        game.camera = (TownCamera){project(12.5f,20),ZOOM_HOME};
        ready_workers();
        for (int z = ZOOM_HOME; z <= ZOOM_HOME+1; ++z) {
            game.camera.zoom = z;
            for (int ripe = trees-TREE_TYPES; ripe <= trees; ripe += TREE_TYPES) {
                if (ripe == trees) CHECK(orchard_step(d,1));
                else for (int i = per_kind-1; i < trees; i += per_kind) d->trees[i].ticks = 1;
                CHECK(pickup_targets(&ui,boxes) == ripe);
                for (int i = 0; i < ripe; ++i) {
                    Action hit = pickup_hit(window,boxes,i);
                    CHECK(hit.type == ACT_HARVEST_TREE && hit.value == (ripe < trees ? i+i/(per_kind-1) : i));
                }
                work_targets(&ui,window,boxes,ripe);
            }
        }
    }
    // Reacquire as the remaining rewards move. Full fruit stacks don't
    // require the player to sell or harvest anything to claim a work reward.
    for (int i = 0; i < WORKERS; ++i) {
        CHECK(pickup_targets(&ui,boxes) == trees);
        Action hit = work_targets(&ui,window,boxes,trees);
        CHECK(hit.type == ACT_WORK_CLAIM);
        editor_action(&game,hit);
        CHECK(d->work[hit.value].phase == WORK_IDLE && game.pickups.count == i+1);
    }
    CHECK(pickup_targets(&ui,NULL) == trees);
    city_free(game.city);
    game.city = NULL;
}

// Exercise the drawing pass without a window. Compare each face, icon and
// label with the action reached by the real menu in that hit cell.
static struct {
    const Rectangle *boxes;
    const Action *hits;
    int count, faces, icons, warnings, yields;
} paint;

static void record_image(const Ui *ui, Texture2D image, Rectangle dst, Color tint, bool shadow)
{
    const Art *a = ui->art;
    if (shadow && image.id == a->ui[UI_BUBBLE].id) return; // Trail.
    CHECK(ui->draw && tint.a && dst.width > 0 && dst.height > 0);
    if (!shadow) {
        CHECK(image.id == a->ui[UI_BUBBLE].id && paint.faces < paint.count);
        CHECK(paint.faces == paint.icons);
        ++paint.faces;
    } else {
        CHECK(paint.faces);
        Action hit = paint.hits[paint.faces-1];
        int v = hit.value;
        if (paint.icons == paint.faces) {
            CHECK(hit.type == ACT_POLICE_RENT && image.id == a->people[v].id);
            return;
        }
        int food = -1;
        if (hit.type == ACT_COLLECT) food = game.day.kitchen.jobs[v].food;
        if (hit.type == ACT_BRANCH_PICKUP)
            food = city_branch(game.city,v/BRANCH_JOB_COUNT)->jobs[v%BRANCH_JOB_COUNT].food;
        if (hit.type == ACT_HARVEST_TREE) food = tree_defs[game.day.trees[v].kind-APPLE_TREE].food;
        Texture2D icon = food >= 0 ? a->food[food] : a->ui[hit.type == ACT_CLEAR_JOB ? UI_XP : UI_COINS];
        CHECK(image.id == icon.id);
        ++paint.icons;
    }
    Rectangle box = paint.boxes[paint.faces-1];
    CHECK(dst.x >= box.x && dst.x+dst.width <= box.x+box.width);
    CHECK(dst.y >= box.y && dst.y+dst.height <= box.y+box.height);
}

static void record_label(const Ui *ui, Font font, const char *text, Vector2 at, float size, Color tint)
{
    (void)font;
    CHECK(ui->draw && size > 0 && tint.a && paint.faces);
    Rectangle box = paint.boxes[paint.faces-1];
    Action hit = paint.hits[paint.faces-1];
    CHECK(CheckCollisionPointRec(at,box));
    if (!strcmp(text,"!")) {
        CHECK((hit.type == ACT_COLLECT && job_station(hit.value) == POTS) ||
              (hit.type == ACT_HARVEST_TREE && game.day.trees[hit.value].kind == LIME_TREE));
        CHECK(at.y < center(box).y);
        ++paint.warnings;
    } else {
        CHECK(hit.type == ACT_HARVEST_TREE && at.y > center(box).y);
        CHECK(text[0] == '0'+game.day.trees[hit.value].yield && !text[1]);
        ++paint.yields;
    }
}

// Count actual placement work without a timing threshold.
static unsigned placement_checks;
static bool check_reservation(Vector2 p, float r, Rectangle box)
{
    ++placement_checks;
    return CheckCollisionCircleRec(p,r,box);
}

static void skip_shape(Vector2 p, ...) { (void)p; }
#define CheckCollisionCircleRec check_reservation
#define DrawCircleV skip_shape
#define DrawTriangle skip_shape
#define DrawRing skip_shape
#define ui_image record_image
#define ui_text record_label
#include "ui/pickups.c"
#undef ui_text
#undef ui_image
#undef DrawRing
#undef DrawTriangle
#undef DrawCircleV
#undef CheckCollisionCircleRec

static int check_placement(const Layout *input, bool reuse)
{
    Layout expected = *input, actual = *input;
    place_markers(&expected);
    placement_checks = 0;
    place_cached(&actual);
    CHECK((placement_checks == 0) == reuse);
    CHECK(actual.count == expected.count);
    CHECK(!memcmp(actual.reserved,expected.reserved,sizeof(Rectangle)));
    int board = input->discovery;
    if (board) CHECK(!memcmp(&actual.reserved[board],&expected.reserved[board],sizeof(Rectangle)));
    CHECK(!memcmp(actual.markers,expected.markers,actual.count*sizeof *actual.markers));
    return actual.count;
}

// The full street test uses only as many gaps as it needs. Check every
// remaining position too, including the last pair on either side of Pantry.
static void edge_clearance(void)
{
    const int screens[][2] = {{640,360},{640,480},{853,480},{2560,720}};
    for (size_t pass = 0; pass < 2*sizeof screens/sizeof *screens; ++pass) {
        size_t s = pass/2;
        bool tight = pass%2;
        viewport_fit(screens[s][0],screens[s][1]);
        Rectangle v = view_bounds();
        Layout l = {.count=PICKUP_CAPACITY,.occupied=3};
        l.reserved[0] = (Rectangle){262,v.y+110,756,52};
        l.reserved[2] = (Rectangle){1117-v.x,561-v.y,126,126};
        use_margins(&l);
        Vector2 cells[PICKUP_CAPACITY];
        int n = above_rail(&l,cells,0);
        CHECK(n > 55);
        int rail = n;
        n = beside_build(&l,cells,n,tight);
        CHECK(n == rail+(tight ? 7 : 6));
        int first = n;
        n = rail_gaps(&l,cells,n);
        CHECK(n == first+15);
        n = lower_gaps(&l,cells,n,tight);
        int lower = first+(tight ? 43 : 41);
        CHECK(n == lower);
        n = beside_toast(&l,cells,n);
        CHECK(n == lower+54 && l.reserved[0].width == 384);
        n = last_gaps(&l,cells,n);
        CHECK(n == lower+54+12);
        Rectangle small = discovery_box(true), full = discovery_box(false);
        CHECK(small.x > full.x && small.x*2+small.width == VIEW_W && small.y > full.y);
        CHECK(small.y+small.height == full.y+full.height);
        for (int i = rail; i < n; ++i) {
            Vector2 p = cells[i];
            CHECK(p.x-12 >= v.x && p.x+12 <= VIEW_W-v.x);
            check_hud_edges(v,p,12);
            CHECK(!CheckCollisionCircleRec(p,14.5f,l.reserved[0]));
            CHECK(!CheckCollisionCircleRec(p,12,(Rectangle){459,v.y+104,362,50}));
            CHECK(!CheckCollisionCircleRec(p,12,(Rectangle){v.x+12,580-v.y,384,127}));
            CHECK(!CheckCollisionCircleRec(p,12,(Rectangle){520+v.x,572-v.y,233-2*v.x,140}));
            if (!CheckCollisionCircleRec(p,12,full)) CHECK(!CheckCollisionCircleRec(p,12,small));
            for (int j = 0; j < i; ++j) CHECK(!CheckCollisionCircles(p,10,cells[j],10));
        }
    }
    viewport_fit(640,360);
}

// Once full spacing runs out, the whole street closes up evenly. Ask for more
// rewards than any town can have, with signs in the street and on the rail.
static void closed_street(void)
{
    const int screens[][2] = {{640,360},{640,480},{853,480},{2560,720}};
    for (size_t s = 0; s < sizeof screens/sizeof *screens; ++s) {
        viewport_fit(screens[s][0],screens[s][1]);
        Rectangle v = view_bounds(), sign = {884,v.y+4,40,34};
        Layout l = {.count=PICKUP_CAPACITY,.occupied=5,.discovery=3,.edge_signs=1};
        l.reserved[0] = (Rectangle){262,v.y+110,756,52};
        l.reserved[2] = (Rectangle){1117-v.x,561-v.y,126,126};
        l.reserved[3] = discovery_box(false);
        l.reserved[4] = (Rectangle){700,300,52,34};
        l.reserved[MAX_RESERVED-1] = sign;
        Layout full = l;
        full.area = (Rectangle){v.x+5,v.y+118,v.width-10,566-118-2*v.y};
        Vector2 cells[2*PICKUP_CAPACITY];
        float spacing;
        int n = close_up(&l,cells,&spacing);
        // The tall and the wide window still have room at full spacing.
        CHECK(n >= l.count && (s%2 ? spacing == 20 : spacing >= 17 && spacing < 20));
        CHECK(l.reserved[0].x == 448 && l.reserved[0].y == v.y+110 && l.reserved[0].width == 384);
        Rectangle board = discovery_box(true);
        CHECK(!memcmp(&l.reserved[3],&board,sizeof board));
        for (int i = 0; i < n; ++i) {
            Vector2 p = cells[i];
            CHECK(p.x-12 >= v.x && p.x+12 <= VIEW_W-v.x && p.y-12 >= v.y && p.y+12 <= VIEW_H-v.y);
            for (int j = 0; j < l.occupied; ++j) CHECK(!CheckCollisionCircleRec(p,12,l.reserved[j]));
            CHECK(!CheckCollisionCircleRec(p,12,sign));
            if (p.y < v.y+96 || p.y > 576-v.y) check_hud_edges(v,p,12);
            for (int j = 0; j < i; ++j) CHECK(!CheckCollisionCircles(p,spacing/2,cells[j],spacing/2));
        }
        // Only the street shrinks. The rim keeps its full hit circles.
        for (int i = 0; i < full.count; ++i) full.markers[i] = (Marker){.target=cells[i],.radius=24};
        place_markers(&full);
        CHECK(full.count == l.count);
        int rim = 0;
        for (int i = 0; i < full.count; ++i) {
            Vector2 p = full.markers[i].center;
            float r = full.markers[i].radius;
            bool edge = p.y < v.y+96 || p.y > 576-v.y;
            CHECK(spacing == 20 ? r >= 5 : r == (edge ? 5 : spacing/2-5));
            rim += edge;
            for (int j = 0; j < i; ++j)
                CHECK(!CheckCollisionCircles(p,r+5,full.markers[j].center,full.markers[j].radius+5));
        }
        CHECK(spacing == 20 || rim > 80);
        // Nothing left to close up: stop short instead of searching forever.
        l.reserved[4] = v;
        CHECK(close_up(&l,cells,&spacing) < l.count);
    }
    viewport_fit(640,360);
}

// Compare the fractional sweep with a full scan of all signs and all rows.
// The bonus on a row outside the last circle can change across a band edge.
static void check_sweep(const Layout *l, int steps, bool bottom, float diameter)
{
    Vector2 cells[PICKUP_CAPACITY];
    int count = gap_cells(l,cells,steps,bottom,diameter);
    CHECK(count > 40 && count < l->count);
    float pitch = diameter/steps, dy = bottom ? -pitch : pitch;
    Rectangle a = l->area;
    float y = bottom ? a.y+a.height-12 : a.y+12, right = a.x+a.width-12;
    int rows = (int)((a.height-24)/pitch)+1;
    float next[SCAN_ROWS];
    for (int i = 0; i < rows; ++i) next[i] = a.x+12;
    for (int hit = 0; hit <= count; ++hit) {
        for (int i = 0; i < rows; ++i) {
            Vector2 p = {next[i],y+i*dy};
            for (int j = 0; j < l->occupied && p.x <= right; ++j) {
                Rectangle b = l->reserved[j];
                if (!CheckCollisionCircleRec(p,12,b)) continue;
                float h = fmaxf(0,fmaxf(b.y-p.y,p.y-b.y-b.height));
                p.x = fmaxf(p.x,b.x+b.width+sqrtf(fmaxf(0,144-h*h)))+.01f;
                j = -1; // A jump can land on an earlier sign.
            }
            next[i] = p.x;
        }
        float best = INFINITY;
        int row = -1;
        for (int i = 0; i < rows; ++i) {
            float t = next[i];
            if (t > right || t >= best+6) continue;
            if (i == 0 || i == rows-1 || next[i-1] > t+4 || next[i+1] > t+4) t -= 6;
            if (t < best) { row = i; best = t; }
        }
        if (hit == count) { CHECK(row < 0); break; }
        CHECK(row >= 0 && cells[hit].x == next[row] && cells[hit].y == y+row*dy);
        for (int i = 0; i < rows; ++i) {
            if (abs(i-row) >= steps) continue;
            float d = (i-row)*pitch;
            next[i] = fmaxf(next[i],cells[hit].x+sqrtf(diameter*diameter-d*d));
        }
    }
}

static void sweep_edges(void)
{
    // Overfill a bin with overlapping signs. Later reservations still
    // matter, and overlapping hits must select the first sign in order.
    Layout l = {.count=PICKUP_CAPACITY,.area={-73,95,297,162},.occupied=BIN_SIZE+5};
    for (int i = 0; i < BIN_SIZE; ++i) l.reserved[i] = (Rectangle){-47,120,7,5};
    l.reserved[BIN_SIZE] = (Rectangle){-48,134,8,7};
    l.reserved[BIN_SIZE+1] = (Rectangle){-49,135,22,10};
    l.reserved[BIN_SIZE+2] = (Rectangle){-63,141,9,13};
    l.reserved[BIN_SIZE+3] = (Rectangle){47.375f,125.5f,33,90};
    l.reserved[BIN_SIZE+4] = (Rectangle){135,167,48,32};
    ScanBand band;
    CHECK(scan_bands(&l,&band,BAND_ROWS,120,1) == 1);
    CHECK(band.bins[scan_bin(-44)].count > BIN_SIZE);
    CHECK(scan_hit(&l,&band,(Vector2){-44,140}) == &l.reserved[BIN_SIZE]);
    CHECK(scan_hit(&l,&band,(Vector2){-44,125}) == &l.reserved[0]);
    CHECK(!scan_hit(&l,&band,(Vector2){-635,140}));
    CHECK(!scan_hit(&l,&band,(Vector2){1919,140}));
    for (int i = 0; i < 2; ++i) {
        check_sweep(&l,40,i,20.01f);
        check_sweep(&l,60,i,20.01f);
        check_sweep(&l,38,i,19.01f);
    }
}

static void placement_reuse(void)
{
    // Leave a narrow strip at the right edge, even on the last sweep.
    viewport_fit(640,360);
    Layout l = {.area={1200,0,80,30},.reserved={{262,110,756,52},{0},{0},{0,0,1248,720}},
                .plate_width={0,0,0,1246},.occupied=4,.radius=24};
    for (int i = 0; i < 80; ++i)
        add_marker(&l,(Vector2){10,10},(Vector2){1264,100+i},ACT_COLLECT,i,LETTUCE);
    int n = check_placement(&l,false);
    CHECK(n > 0 && n < l.count);
    // Another town may have different rewards at the same targets.
    l.markers[0].source.x += 1;
    l.markers[0].action = (Action){ACT_BRANCH_PICKUP,7};
    l.markers[0].food = PATTY;
    check_placement(&l,true);
    // Compare the entire request, including the truncated tail, at full precision.
    l.markers[79].target.x = nextafterf(l.markers[79].target.x,INFINITY);
    check_placement(&l,false);
    l.markers[79].target.y = nextafterf(l.markers[79].target.y,INFINITY);
    check_placement(&l,false);
    l.markers[79].radius -= 1;
    check_placement(&l,false);
    l.plate_width[3] += 1;
    check_placement(&l,false);
    l.reserved[3].x += 1;
    check_placement(&l,false);
    l.area.width += 1;
    check_placement(&l,false);
    ++l.occupied;
    check_placement(&l,false);
    l.edge_signs = 1;
    check_placement(&l,false);
    l.reserved[MAX_RESERVED-1] = (Rectangle){1248,96,32,21};
    check_placement(&l,false);
    check_placement(&l,true);
    l.reserved[MAX_RESERVED-1].x = 1200;
    check_placement(&l,false);
    l.plate_width[MAX_RESERVED-1] = 25;
    check_placement(&l,false);
    check_placement(&l,true);
    viewport_fit(640,480);
    check_placement(&l,false);
    viewport_fit(640,360);
    check_placement(&l,false);
    --l.count;
    check_placement(&l,false);
    check_placement(&l,true);
}

static void painted_pickups(const Rectangle *boxes, const Action *hits, int n)
{
    Ui ui = {.game=&game,.art=&art,.draw=true,.live=true};
    paint.boxes = boxes;
    paint.hits = hits;
    paint.count = n;
    paint.faces = paint.icons = paint.warnings = paint.yields = 0;
    game.pointer = center(boxes[n-1]);
    CHECK(pickup_targets(&ui,NULL) == n && paint.faces == n && paint.icons == n);
    CHECK(ui.act.type == hits[n-1].type && ui.act.value == hits[n-1].value);
    CHECK(paint.yields == day_trees(&game.day,-1));
    CHECK(paint.warnings == day_slots(&game.day,POTS)+day_trees(&game.day,LIME_TREE));
    paint.boxes = NULL;
    paint.hits = NULL;
}

static void clear_plate(ShopBadge plate, const Rectangle *boxes, int n, bool whole)
{
    float width = n >= 572 ? shop_plate_limit(plate) : plate.max_width;
    float w = width*plate.scale, h = (plate.kind == KELPSHAKE ? 40 : 34)*plate.scale;
    Rectangle label = {plate.center.x-w/2,plate.center.y-h/2,w,h};
    if (whole && plate.number >= 9) {
        Rectangle view = view_bounds();
        CHECK(label.x >= view.x && label.x+w <= view.x+view.width);
        CHECK(label.y >= view.y && label.y+h <= view.y+view.height);
    }
    for (int j = 0; j < n; ++j)
        CHECK(!CheckCollisionCircleRec(center(boxes[j]),boxes[j].width/2,label));
}

static void check_labels(const Rectangle *boxes, int n, bool whole)
{
    int originals = 0;
    for (int i = 0; i < game.town.count; ++i) {
        Object o = game.town.objects[i];
        int facing = game.town.flipped[i];
        Rectangle box = object_box(&game,&art,o,facing);
        ShopBadge plate = shop_badge(&game,o.kind,box,facing,NULL,false);
        if (!plate.number) continue;
        CHECK(plate.number == 1 && !plate.branch && o.kind != KRUSTY_KRAB);
        clear_plate(plate,boxes,n,whole);
        ++originals;
    }
    HomeView view = scene_homes(&game,&art);
    CHECK(view.count == city_branch_count(game.city));
    CHECK(originals == (view.count ? 7 : 0));
    int locations = city_locations(game.city,GRILL,true);
    CHECK(view.count == 8u*(locations-1));
    int ninth = 0, tenth = 0, eleventh = 0, twelfth = 0;
    for (size_t i = 0; i < view.count; ++i) {
        const CityBranch *b = view.items[i].branch;
        CHECK(b && city_locations(game.city,b->station,true) == locations);
        CHECK(city_locations(game.city,b->station,false) == locations);
        CHECK(city_numbered(game.city,b->station,b->number) == b);
        Rectangle box = view.items[i].box;
        if (grill_marquee(b)) {
            // Protect the entire painted 2, including both ends of the stroke.
            float x = b->facing & 1 ? 127 : 413;
            Rectangle digit = {box.x+box.width*x/682,box.y+box.height*12/546,
                               box.width*142/682,box.height*176/546};
            for (int j = 0; j < n; ++j)
                CHECK(!CheckCollisionCircleRec(center(boxes[j]),boxes[j].width/2,digit));
            continue;
        }
        ShopBadge plate = shop_badge(&game,chain_kind(b->station),box,b->facing,b,false);
        CHECK(plate.number == b->number && plate.branch == b);
        if (plate.number == 9) ++ninth;
        if (plate.number >= 10) {
            CHECK(shop_plate_limit(plate) == plate.max_width);
            if (plate.number == 10) ++tenth;
            if (plate.number == 11) ++eleventh;
            if (plate.number == 12) ++twelfth;
        }
        clear_plate(plate,boxes,n,whole);
    }
    CHECK(ninth == (locations >= 9 ? 8 : 0) && tenth == (locations >= 10 ? 8 : 0));
    CHECK(eleventh == (locations >= 11 ? 8 : 0) && twelfth == (locations >= 12 ? 8 : 0));
    free_home_view(view);
}

static void shop_labels(const Rectangle *boxes, int n)
{
    check_labels(boxes,n,true);
}

static void activity_rows(Viewport window)
{
    const Action rows[] = {
        {ACT_FISH_PANEL,SPONGEBOB}, {ACT_FIELDS,SPONGEBOB}, {ACT_WORK_PANEL,SPONGEBOB},
        {ACT_COOKOFF,NEPTUNE}, {ACT_SPAR_PANEL,SANDY}, {ACT_SCHOOL_PANEL,DRIVING},
        {ACT_LEASH_PANEL,LEASH_GARY}, {ACT_LEASH_PANEL,LEASH_JELLY}, {ACT_OUTING_PANEL,0},
        {ACT_OUTFITS,SPONGEBOB}
    };
    Rectangle b = game.activity_box;
    int count = sizeof rows/sizeof *rows;
    for (int i = 0; i < count; ++i) {
        Vector2 p = {center(b).x,b.y+34+(i+.5f)*(b.height-40)/count};
        Action hit = pixel_hit(window,p);
        CHECK(hit.type == rows[i].type && hit.value == rows[i].value);
    }
}

// Pack the numbered shops into the middle of the screen and plant the
// orchard around them. At 0.8x, opening SpongeBob's full menu used to hide the
// last seven clear jobs at five locations, then even ripe trees at six.
static void central_shops(Ui *ui, Viewport window, const Action *hits, int n)
{
    // One row per outlet number, in the same station order as offline_pickups.
    static const Cell blocks[] = {
        {15,20},{15,16},{12,20},{9,16},{19,20},{23,17},{7,17},{10,20},
        {15,25},{22,20},{19,23},{12,24},{25,16},{8,20},{5,17},{10,22},
        {2,16},{28,17},{5,20},{25,20},{22,23},{7,15},{8,22},{24,14},
        {12,27},{18,27},{15,30},{9,25},{28,14},{5,15},{31,17},{26,14},
        {1,5},{1,10},{33,26},{32,11},{33,20},{34,15},{34,17},{33,23}
    };
    // At 498 and 572, turn shops so more of their numbers face the open grid.
    // At 572 the staggered grid lost 28 ripe trees and all sixteen stars.
    static const struct { int x,y,facing; } turned[] = {
        {15,20,2},{15,16,3},{12,20,2},{9,16,0},{19,20,2},{23,17,1},{6,17,2},{10,28,1},
        {15,25,2},{22,20,0},{20,23,0},{12,24,3},{25,16,3},{8,20,2},{4,17,2},{10,22,0},
        {1,19,2},{28,17,3},{5,20,2},{25,20,0},{23,24,0},{18,25,1},{8,22,2},{18,31,1},
        {12,28,2},{18,27,0},{15,30,0},{9,25,0},{28,14,2},{6,24,1},{31,17,2},{26,14,0},
        {32,20,2},{28,20,2},{21,27,1},{20,30,1},{18,33,0},{7,15,3},{1,16,3},{24,14,1},
        {8,30,2},{32,11,3},{6,26,2},{11,33,3},{31,14,2},{26,23,1},{26,25,2},{10,20,0}
    };
    FirstDay *d = &game.day;
    Town sites = game.town;
    FruitTree trees[TREE_LIMIT];
    memcpy(trees,d->trees,sizeof trees);
    for (int i = sites.count-1; i >= 0; --i)
        if (orchard_kind(sites.objects[i].kind)) CHECK(town_remove(&sites,i));
    int planted = 0, orchard = day_trees(d,-1);
    CityBranch old[sizeof turned/sizeof *turned];
    int locations = city_locations(game.city,GRILL,true);
    CHECK(city_branch_count(game.city) == 8u*(locations-1));
    if (orchard >= 144) CHECK(city_branch_count(game.city) == (orchard == 168 ? 48 : 40));
    else CHECK(city_branch_count(game.city) <= sizeof blocks/sizeof *blocks);
    for (size_t i = 0; i < city_branch_count(game.city); ++i) {
        CityBranch *b = &game.city->branches[i];
        old[i] = *b;
        if (orchard >= 144) {
            b->at = (Cell){turned[i].x,turned[i].y};
            b->facing = turned[i].facing;
            int kind = chain_kind(b->station);
            CHECK(!b->facing || catalog_flippable(kind));
            CHECK(b->facing < 2 || catalog_rotatable(kind));
        } else b->at = blocks[i];
        CHECK(day_check_facing(d,&sites,branch_object(b),-1,b->facing) == PLACE_OK);
        CHECK(town_place_facing(&sites,footprints,branch_object(b),-1,b->facing));
    }

    Vector2 focus = orchard >= 144 ? (Vector2){17.5f,16} :
                    locations == 6 ? (Vector2){16.6875f,15.625f} : (Vector2){19,14};
    game.camera = (TownCamera){project(focus.x,focus.y),ZOOM_MIN+1};
    TownCamera pan = {orchard >= 144 ? project(18.5f,17) : project(17.25f,15.75f),ZOOM_MIN+1};
    for (int y = 1; y < TOWN_SIZE && planted < orchard; ++y)
        for (int x = 1; x < TOWN_SIZE && planted < orchard; ++x) {
            if (!in_view(cell_screen(game.camera,x,y)) || !in_view(cell_screen(pan,x,y))) continue;
            FruitTree *t = &d->trees[planted];
            Object tree = {t->kind,x,y};
            if (day_check(d,&sites,tree,-1) != PLACE_OK) continue;
            CHECK(town_place(&sites,footprints,tree,-1));
            t->x = x;
            t->y = y;
            ++planted;
        }
    CHECK(planted == orchard && day_town(d,&game.town));
    game.walkers[SPONGEBOB].position = locations >= 6 ? (Vector2){focus.x+6,focus.y-6} : (Vector2){23,10};
    game.activity_open = false;
    CHECK(pickup_targets(ui,NULL) == n);
    pin_activity_popup(&game);
    Rectangle boxes[PICKUP_CAPACITY];
    int visible = pickup_targets(ui,boxes);
    if (visible != n) fprintf(stderr,"Pinned activity menu: %d of %d pickup targets\n",visible,n);
    CHECK(visible == n);
    shop_labels(boxes,n);
    painted_pickups(boxes,hits,n);
    pinned_pickups(ui,window,hits,n);
    work_targets(ui,window,boxes,n);
    activity_rows(window);
    CHECK(pixel_hit(window,(Vector2){640,554}).type == ACT_BLOCK);

    // One clearing scrolls out of view. Opening the menu at the far
    // right must leave all remaining targets, including the last star.
    game.camera = pan;
    game.walkers[SPONGEBOB].position = (Vector2){23.25f,9.75f};
    game.activity_open = false;
    CHECK(pickup_targets(ui,NULL) == n-1);
    pin_activity_popup(&game);
    CHECK(game.activity_open && pickup_targets(ui,boxes) == n-1);
    Action last = pickup_hit(window,boxes,n-2);
    CHECK(last.type == ACT_CLEAR_JOB && last.value == 15);

    if (orchard == 144) {
        // Finds on open sand block more cells. With the menu and discovery
        // banner open, ten clearing stars used to disappear here.
        TownFinds finds = d->finds;
        d->finds.item[FIND_CHEST].tile = 1+16*TOWN_SIZE+11;
        d->finds.item[FIND_WOOD].tile = 1+21*TOWN_SIZE+14;
        CHECK(finds_valid(d) && game.discovery_ticks);
        game.camera = (TownCamera){project(18.0164f,16.5358f),ZOOM_MIN+1};
        game.walkers[SPONGEBOB].position = (Vector2){31.124f,17.628f};
        pin_activity_popup(&game);
        pinned_pickups(ui,window,hits,n);
        d->finds = finds;
    }

    for (size_t i = 0; i < city_branch_count(game.city); ++i) game.city->branches[i] = old[i];
    memcpy(d->trees,trees,sizeof trees);
    CHECK(day_town(d,&game.town));
}

// Match the review capture's roof, crown and scenery bounds without a window.
static void pickup_dimensions(int kind)
{
    const char *path = catalog[kind].path;
    const char *root = strncmp(path,"desktop/",8) ? "assets/moves-in" : "assets";
    Image image = LoadImage(TextFormat("%s/%s",root,path));
    CHECK(IsImageValid(image));
    art.objects[kind] = (Texture2D){.id=1,.width=image.width,.height=image.height};
    UnloadImage(image);
}

// Check every pickup with the activity menu, both ground finds and the
// discovery banner open. Block the pot ingredients and limes without losing hits.
static int crowded_pickups(Ui *ui, const Town *sites, Action *hits, int n)
{
    FirstDay before = game.day;
    int initial = n, orchard = day_trees(&before,-1);
    int locations = city_locations(game.city,GRILL,true);
    bool fields = locations >= 5;
    CHECK(day_built(&game.day,FIELDS_LOT) == fields);
    CHECK(n+CLEAR_JOB_COUNT <= PICKUP_CAPACITY);
    CHECK(city_finds_step(game.city,&game.day,sites,30*SIM_HZ) == 3);
    for (int i = 0; i < UI_COUNT; ++i) art.ui[i].id = i+1;
    for (int i = 0; i < FOOD_COUNT; ++i) art.food[i].id = UI_COUNT+i+1;
    game.day.kitchen.stock[SEA_FLOWER] = day_stock_limit(&before,SEA_FLOWER);
    game.day.kitchen.stock[CUP_CORAL] = day_stock_limit(&before,CUP_CORAL);
    game.day.kitchen.stock[FOOD_LIME] = day_stock_limit(&before,FOOD_LIME);
    CHECK(!story_product_fits(&game,SEA_FLOWER) && !story_product_fits(&game,CUP_CORAL));
    CHECK(!story_product_fits(&game,FOOD_LIME));
    game.discovery = CROUTONS;
    game.discovery_ticks = 5*SIM_HZ;
    TownCamera home = game.camera;
    Vector2 actor = game.walkers[SPONGEBOB].position;
    Vector2 positions[WORKERS];
    for (int i = 0; i < WORKERS; ++i) positions[i] = game.walkers[workers[i]].position;
    ready_workers();
    const struct { int width, height; TownCamera camera; Vector2 walker; } poses[] = {
        {640,360,home,actor}, {1024,768,home,actor}, {1280,720,home,actor}, {2560,720,home,actor},
        // All targets still fit at 0.8x on the smallest window and 1x on the widest.
        {640,360,{project(18,16),ZOOM_MIN+1},{31,6}},
        {2560,720,{project(18,13),ZOOM_HOME},{4,30}}
    };
    for (size_t s = 0; s < sizeof poses/sizeof *poses; ++s) {
        Viewport window = viewport_fit(poses[s].width,poses[s].height);
        game.camera = poses[s].camera;
        game.walkers[SPONGEBOB].position = poses[s].walker;
        pin_activity_popup(&game);
        Rectangle boxes[PICKUP_CAPACITY];
        CHECK(pickup_targets(ui,boxes) == n);
        shop_labels(boxes,n);
        painted_pickups(boxes,hits,n);
        work_targets(ui,window,boxes,n);
        // Check every hit circle at each size. Save repeated full-menu
        // passes in the largest towns for the layouts with all 16 stars.
        if (orchard >= 144) {
            for (int i = 0; i < n-1; ++i) pickup_point(window,boxes,i);
            Action last = pickup_hit(window,boxes,n-1);
            CHECK(last.type == ACT_HARVEST_TREE && last.value == orchard-1);
        } else pinned_pickups(ui,window,hits,n);
        if (fields) activity_rows(window);
        CHECK(pixel_hit(window,(Vector2){640,554}).type == ACT_BLOCK);
        if (s == 0) {
            // A running timer must also stay clear of the discovery banner.
            game.day.work[DAVE] = (IndoorJob){WORK_OUTSIDE,120*SIM_HZ};
            work_targets(ui,window,boxes,n);
            game.day.work[DAVE] = (IndoorJob){WORK_READY,0};
        }
        // The discovery banner used to intercept the final row of the menu.
        // The same physical pixel must still work when the banner fades.
        Rectangle b = game.activity_box;
        Vector2 last = {center(b).x,b.y+b.height-26};
        CHECK(pixel_hit(window,last).type == ACT_OUTFITS);
        CHECK(!CheckCollisionRecs(b,(Rectangle){392,510,496,87}) && !CheckCollisionRecs(b,tray_box()));
        game.discovery_ticks = 0;
        CHECK(pixel_hit(window,last).type == ACT_OUTFITS);
        if (fields) activity_rows(window);
        CHECK(pickup_targets(ui,boxes) == n);
        shop_labels(boxes,n);
        painted_pickups(boxes,hits,n);
        game.discovery_ticks = 5*SIM_HZ;
    }
    game.camera = home;
    game.walkers[SPONGEBOB].position = actor;

    // All sixteen clearings can also be ready. These are the last bubbles
    // added to the grid, so a layout that runs out of cells loses their stars.
    for (int kind = KELP; kind <= DRIFTWOOD; ++kind) {
        if (orchard == 168) pickup_dimensions(kind);
        else art.objects[kind] = (Texture2D){.id=1,.width=64,.height=64};
    }
    int extra = 0;
    // Include the outer rows of sand once the shops occupy the interior.
    int margin = orchard >= 144 ? 0 : fields ? 2 : 4;
    for (int y = margin; y < TOWN_SIZE-margin && extra < CLEAR_JOB_COUNT; ++y)
        for (int x = margin; x < TOWN_SIZE-margin && extra < CLEAR_JOB_COUNT; ++x) {
            // Keep the new edge shops clear and the eastern roots inside the 0.8x view.
            if (orchard == 168) {
                // Include the free western edge, but avoid the two clipped corners.
                if (y-x > 22 || x-y > 25 || (x < 4 && y < 5)) continue;
            } else if (locations == 6 && (x < 4 || x-y > 25)) continue;
            Cell cell = {x,y};
            SceneryHit piece;
            if (town_at(sites,footprints,cell) >= 0 || day_find_at(&game.day,cell) >= 0 ||
                !scenery_piece(&game,&art,cell,0,&piece)) continue;
            // The first clear is instant. Only subsequent jobs pay out on a click.
            if (!day_has_cleared(&game.day)) {
                CHECK(day_clear(&game.day,cell,0));
                continue;
            }
            game.day.clearing[extra] = (ClearingJob){cell,0,piece.kind,0};
            hits[n++] = (Action){ACT_CLEAR_JOB,extra++};
        }
    CHECK(n == initial+16);
    if (orchard == 168) CHECK(n == 572);
    else if (orchard == 144) CHECK(n == 498);
    else if (orchard == 120) CHECK(n == (locations == 6 ? 456 : 424));
    else CHECK(n == (fields ? 382 : 350));
    // At higher zoom some shops leave the view. All trees still fit,
    // including the leftmost roots behind the tray and the top row under the HUD.
    Rectangle boxes[PICKUP_CAPACITY];
    Viewport window = viewport_fit(640,360);
    if (fields) {
        // Pan clear of the popup so both ground finds can be clicked too.
        int x = orchard == 120 ? 15 : 19;
        game.camera = (TownCamera){locations >= 6 ? project(20,22) : project(x,11),ZOOM_MIN};
        game.walkers[SPONGEBOB].position = locations >= 6 ? (Vector2){24,18} : (Vector2){x-5,16};
        pin_activity_popup(&game);
        CHECK(pickup_targets(ui,boxes) == n);
        shop_labels(boxes,n);
        painted_pickups(boxes,hits,n);
        pinned_pickups(ui,window,hits,n);
        work_targets(ui,window,boxes,n);
        activity_rows(window);
        for (int i = 0; i < FIND_COUNT; ++i) {
            Action hit = pixel_hit(window,center(ground_find_box(&game,i)));
            CHECK(hit.type == ACT_CLAIM_FIND && hit.value == i);
        }
        if (orchard >= 120) central_shops(ui,window,hits,n);
        game.camera = home;
        game.walkers[SPONGEBOB].position = actor;
    }
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        if (z > ZOOM_MIN) game.camera = (TownCamera){orchard_center(&game.day,orchard),z};
        game.activity_open = false;
        int visible = pickup_targets(ui,NULL);
        if (z == ZOOM_MIN) CHECK(visible == n);
        pin_activity_popup(&game);
        CHECK(game.activity_open && pickup_targets(ui,boxes) == visible);
        if (z == ZOOM_MIN) {
            shop_labels(boxes,n);
            painted_pickups(boxes,hits,n);
            work_targets(ui,window,boxes,visible);
            if (fields) activity_rows(window);
        }
        int trees = 0, next = 0;
        for (int i = 0; i < visible; ++i) {
            Action hit = pickup_hit(window,boxes,i);
            while (next < n && (hit.type != hits[next].type || hit.value != hits[next].value)) ++next;
            CHECK(next < n);
            ++next;
            if (hit.type == ACT_HARVEST_TREE) CHECK(hit.value == trees++);
        }
        CHECK(trees == orchard);
        if (z == ZOOM_MIN) {
            memcpy(game.day.work,before.work,sizeof before.work);
            for (int i = 0; i < WORKERS; ++i) game.walkers[workers[i]].position = positions[i];
        }
    }
    game.day.kitchen = before.kitchen;
    game.day.finds = before.finds;
    memset(art.ui,0,sizeof art.ui);
    memset(art.food,0,sizeof art.food);
    game.discovery_ticks = 0;
    game.camera = home;
    return n; // Replay the clearing rewards alongside production and rent.
}

static void orchard_locator(int trees, int limit)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    for (int i = 0; i < TREE_TYPES; ++i) {
        int food = tree_defs[i].food;
        CHECK(k->stock[food] == limit && !story_product_fits(&game,food));
        CHECK(ui_recipe_ready(&game,food) == (food == APPLE || food == FOOD_ORANGE));
    }

    // Two places can fit a market order even with a larger ripe crop waiting.
    int apple = trees-TREE_TYPES;
    d->trees[apple].ticks = 0;
    d->trees[apple].yield = 6;
    CHECK(day_sell(d,APPLE,2) && story_product_fits(&game,APPLE));
    CHECK(!city_harvest_tree(game.city,d,apple) && recipe_source(APPLE) == MARKET);
    int order = job_slot(FRUIT,0);
    CHECK(day_start(d,order,APPLE) && kitchen_step(k,10*SIM_HZ));
    CHECK(city_original_collect(game.city,d,order) && k->stock[APPLE] == limit && !d->trees[apple].ticks);
    CHECK(day_sell(d,APPLE,6) && city_harvest_tree(game.city,d,apple) && k->stock[APPLE] == limit);

    // The pantry finds the first blocked lime. Free one more place and the
    // recipe book should find the last tree, the only harvest that will fit.
    FruitTree *last = &d->trees[trees-1];
    Cell old = {last->x,last->y}, moved = {last->x+1,last->y};
    int index = town_at(&game.town,footprints,old);
    CHECK(index >= 0 && last->kind == LIME_TREE && day_move(d,&game.town,index,moved));
    CHECK(day_tree_at(d,moved) == trees-1 && day_tree_at(d,old) == -1);
    d->trees[3].ticks = last->ticks = 0;
    d->trees[3].yield = 6;
    last->yield = 3;
    CHECK(day_sell(d,FOOD_LIME,2) && city_batch_fits(game.city,d,FOOD_LIME));
    CHECK(!story_product_fits(&game,FOOD_LIME));
    editor_action(&game,(Action){ACT_PANTRY,0});
    locate(LIME_TREE);
    CHECK(game.find_index == town_at(&game.town,footprints,(Cell){d->trees[3].x,d->trees[3].y}));
    CHECK(day_sell(d,FOOD_LIME,1) && story_product_fits(&game,FOOD_LIME));
    editor_action(&game,(Action){ACT_PANTRY,0});
    click(ACT_RECIPES,0);
    select_recipe(FOOD_LIME);
    locate(LIME_TREE);
    CHECK(game.find_index == index && k->stock[FOOD_LIME] == limit-3);
    game.batch_shift = true;
    story_click(&game,index);
    game.batch_shift = false;
    CHECK(last->ticks && !d->trees[3].ticks && k->stock[FOOD_LIME] == limit);
    CHECK(day_sell(d,FOOD_LIME,6) && city_harvest_tree(game.city,d,3));
    camera_home(&game.camera);
    game.camera.zoom = ZOOM_MIN;
}

static void orchard_regrowth(Ui *ui, int fruit_limit)
{
    FirstDay *d = &game.day;
    int trees = day_trees(d,-1), last = trees-1;
    for (int i = 0; i < trees; ++i) {
        FruitTree tree = d->trees[i];
        CHECK(tree.ticks == tree_defs[tree.kind-APPLE_TREE].seconds*SIM_HZ);
        CHECK(tree.yield >= 2 && tree.yield <= 6);
    }
    // Limes are the last crop back. Nothing else should have respawned.
    CHECK(orchard_step(d,d->trees[last].ticks-1));
    CHECK(pickup_targets(ui,NULL) == trees-day_trees(d,LIME_TREE));
    CHECK(orchard_step(d,1));
    Rectangle boxes[PICKUP_CAPACITY];
    Vector2 middle = orchard_center(d,trees);
    Viewport window = viewport_fit(640,360);
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        game.camera = (TownCamera){middle,z};
        CHECK(pickup_targets(ui,boxes) == trees);
        game.clock.ticks += SIM_HZ;
        for (int i = 0; i < trees; ++i) {
            Action hit = pickup_hit(window,boxes,i);
            CHECK(hit.type == ACT_HARVEST_TREE && hit.value == i);
        }
    }

    // One place short on the newest tree: keep the rolled crop and seed until it fits.
    CHECK(day_sell(d,FOOD_LIME,d->trees[last].yield-1));
    FirstDay before = *d;
    int count = game.pickups.count;
    game.pointer = center(boxes[last]);
    editor_action(&game,menus(&game,&art,false));
    CHECK(strstr(game.message,"Pantry full") && !memcmp(d,&before,sizeof before));
    CHECK(game.pickups.count == count && pickup_targets(ui,NULL) == trees);
    CHECK(day_sell(d,FOOD_LIME,1));
    editor_action(&game,menus(&game,&art,false));
    CHECK(d->trees[last].ticks && d->kitchen.stock[FOOD_LIME] == fruit_limit);
    CHECK(game.pickups.count == count+1 && d->kitchen.xp == before.kitchen.xp+1);

    for (int i = 0; i < TREE_TYPES; ++i) {
        int food = tree_defs[i].food;
        CHECK(day_sell(d,food,d->kitchen.stock[food]));
    }
    // Reacquire the last visible bubble as the remaining targets spread out.
    for (int i = last-1; i >= 0; --i) {
        CHECK(pickup_targets(ui,boxes) == i+1);
        game.pointer = center(boxes[i]);
        Action hit = menus(&game,&art,false);
        CHECK(hit.type == ACT_HARVEST_TREE && hit.value == i);
        editor_action(&game,hit);
    }
    CHECK(game.pickups.count == count+trees && !pickup_targets(ui,NULL));
}

static void garden_vacancies(const FirstDay *d, uint64_t low, uint64_t high)
{
    PlotMask empty = planting_mask(d,FARM);
    CHECK(plot_mask_equal(empty,(PlotMask){{low,high,0}}) && empty_planting_slots(d,FARM) == low);
}

static void full_garden_pickups(Ui *ui, int plots, int limit)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    const int last_job[] = {[4]=113,[5]=137,[6]=155,[7]=173,[8]=191};
    int slot = last_job[plots/12];
    CHECK(job_slot(FARM,plots-1) == slot && day_slots(d,FARM) == plots);
    for (int i = 0; i < 6; ++i) CHECK(job_slot(POTS,6+i) == 84+i);
    for (int i = 0; i < 24; ++i) CHECK(job_slot(FARM,24+i) == 90+i);
    // Bracket the newest garden jobs with the adjacent pot jobs.
    int flower = plots >= 72 ? slot-12 : 84, coral = plots >= 72 ? slot+1 : 89;
    CHECK(day_start(d,flower,SEA_FLOWER) && day_start(d,coral,CUP_CORAL));
    const int crops[] = {LETTUCE,TOMATO,ONION,FOOD_KELP};
    for (int i = 0; i < plots-1; ++i) CHECK(day_start(d,job_slot(FARM,i),crops[i%4]));

    // The last plot is the only vacancy. Its running job must follow a move, and
    // the recipe book must still find its timer at the shared Seed Shop.
    uint64_t last_bit = UINT64_C(1)<<((plots-1)%64);
    if (plots >= 72) garden_vacancies(d,0,last_bit);
    else garden_vacancies(d,last_bit,0);
    CHECK(ui_recipe_ready(&game,POTATO));
    Cell old = d->extra_plots[plots-START_PLOTS-1];
    Cell moved = plots == 96 ? (Cell){0,31} : (Cell){28,plots >= 60 ? 30 : 24};
    int last = town_at(&game.town,footprints,old);
    CHECK(last >= 0 && garden_number(&game,last) == plots);
    story_click(&game,last);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == FARM && game.slot == slot);
    CHECK(available_slot(&game) == slot);
    click(ACT_START_JOB,POTATO);
    click(ACT_CLOSE,0);
    CHECK(day_move(d,&game.town,last,moved));
    if (plots == 96) CHECK(city_sync_story(game.city,&game.town));
    CHECK(town_at(&game.town,footprints,old) == -1 && town_at(&game.town,footprints,moved) == last);
    CHECK(garden_number(&game,last) == plots && k->jobs[slot].food == POTATO && !ui_recipe_ready(&game,POTATO));
    garden_vacancies(d,0,0);
    story_click(&game,last);
    CHECK(game.panel == PRODUCTION_PANEL && game.slot == slot && available_slot(&game) == -1);
    click(ACT_CLOSE,0);
    int seconds;
    Action target = ui_producer_target(&game,POTATO,&seconds);
    CHECK(target.type == ACT_FIND && target.value == SEED_SHOP && seconds == 1200);
    click(ACT_PANTRY,0);
    click(ACT_RECIPES,0);
    select_recipe(POTATO);
    locate(SEED_SHOP);

    // Isolate the moved plot at maximum zoom, then zoom out to every plot and both pots.
    Rectangle boxes[PICKUP_CAPACITY];
    game.camera = (TownCamera){project(moved.x,moved.y),ZOOM_MAX};
    CHECK(kitchen_step(k,1200*SIM_HZ-1) && !pickup_targets(ui,NULL));
    CHECK(k->jobs[slot].ticks == 1 && ui_producer_target(&game,POTATO,&seconds).value == SEED_SHOP && seconds == 1);
    CHECK(kitchen_step(k,1) && pickup_targets(ui,boxes) == 1);
    CHECK(ui_producer_target(&game,POTATO,&seconds).value == SEED_SHOP && !seconds);
    // Leave room for all but the last onion batch; potatoes are one place short.
    k->stock[LETTUCE] = k->stock[TOMATO] = limit-(plots/4)*2;
    k->stock[ONION] = k->stock[FOOD_KELP] = limit-(plots/4-1)*2;
    d->kelp_harvests += k->stock[FOOD_KELP]/2;
    k->stock[POTATO] = limit-1;
    game.pointer = center(boxes[0]);
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == ACT_COLLECT && hit.value == slot);
    int count = game.pickups.count;
    editor_action(&game,hit);
    CHECK(game.panel == FULL_PANEL && game.full_return == NO_PANEL);
    CHECK(game.full_slot == slot && game.full_food == POTATO);
    click(ACT_CLOSE,0);
    CHECK(k->jobs[slot].food == POTATO && game.pickups.count == count);

    camera_home(&game.camera);
    game.camera.zoom = ZOOM_MIN;
    CHECK(pickup_targets(ui,boxes) == plots+2);
    // The two pot bubbles precede all purchased plots in town order.
    for (int i = 84; i < plots; ++i) {
        game.pointer = center(boxes[i+2]);
        Action crop = menus(&game,&art,false);
        CHECK(crop.type == ACT_COLLECT && crop.value == 180+(i-84));
    }
    game.pointer = center(boxes[plots+1]);
    hit = menus(&game,&art,false);
    CHECK(hit.type == ACT_COLLECT && hit.value == slot);
    editor_action(&game,(Action){ACT_COLLECT_ALL,hit.value});
    CHECK(game.panel == NO_PANEL && game.pickups.count == count+plots-2 && strstr(game.message,"2 waiting"));
    CHECK(k->stock[POTATO] == limit-1 && k->jobs[slot].food == POTATO && k->jobs[slot-1].food == ONION);
    CHECK(k->jobs[flower].food == SEA_FLOWER && k->jobs[coral].food == CUP_CORAL);
    if (plots >= 72) garden_vacancies(d,UINT64_MAX,last_bit/2-1);
    CHECK(pickup_targets(ui,boxes) == 4);
    CHECK(day_sell(d,POTATO,1));
    game.pointer = center(boxes[3]);
    editor_action(&game,menus(&game,&art,false));
    CHECK(k->jobs[slot].food == -1 && game.pickups.count == count+plots-1);
    if (plots >= 72) garden_vacancies(d,UINT64_MAX,last_bit | (last_bit/2-1));
    CHECK(ui_producer_target(&game,POTATO,&seconds).value == SEED_SHOP && seconds == -1);
    for (int food = 0; food < FOOD_COUNT; ++food)
        if (recipes[food].station == FARM)
            CHECK(k->stock[food] == limit && !story_product_fits(&game,food));
    CHECK(pickup_targets(ui,boxes) == 3);
    game.pointer = center(boxes[2]);
    editor_action(&game,menus(&game,&art,false));
    CHECK(game.panel == FULL_PANEL && game.full_slot == slot-1 && game.full_food == ONION);
    FirstDay expected = *d;
    click(ACT_DISCARD_BATCH,slot-1);
    expected.kitchen.jobs[slot-1] = (Job){-1,0};
    CHECK(!memcmp(d,&expected,sizeof expected) && pickup_targets(ui,NULL) == 2);
    if (plots >= 72) garden_vacancies(d,UINT64_MAX,2*last_bit-1);
}

static void offline_pickups(int locations, int plots, int trees, int pots, int fruit_limit, int expected_targets)
{
    CHECK(locations <= BRANCH_LIMIT && plots >= PLOT_COUNT && plots <= PLOT_COUNT+CITY_PLOTS);
    CHECK(trees > 0 && trees <= TREE_LIMIT && trees%8 == 0);
    CHECK(pots >= 12 && pots <= POT_LIMIT);
    int per_kind = trees/TREE_TYPES;
    game_init(&game);
    game.mode = STORY;
    game.camera.zoom = ZOOM_MIN;
    Viewport window = viewport_fit(640,360);
    FirstDay *d = &game.day;
    day_init(d);
    d->sectors = 0xffff;
    Town sites;
    CHECK(day_town(d,&sites));
    for (int lot = 0; lot < LOT_COUNT; ++lot)
        if (!later_home(lot) && (build_ticks(lot) || (lot_kinds[lot] == FLOWER_POT && lot <= pot_lot(pots-1))))
            d->lots[lot] = place_site(&sites,lot_kinds[lot]);
    d->kitchen.xp = 754075;
    d->stamps = 1u << (STAMP_COUNT-1);
    d->gene_joined = d->neptune_joined = 1;
    d->wishes[DAVE].served = 1;
    d->growth_orders = 150;
    d->kelp_harvests = 2*locations; // One harvest per occupied blender.
    d->extra_freezers = FREEZER_COUNT-1;
    d->gifts[0].extra_slots = d->gifts[1].extra_slots = GIFT_SLOTS-1;
    d->city_plots = plots-PLOT_COUNT;
    int edge_plots = plots == 84 ? 36 : plots == 72 ? 18 : 0;
    for (int i = 0; i < plots-START_PLOTS; ++i) {
        // Keep the central shop sites clear as each new garden and pot run opens.
        if (i < edge_plots) {
            Cell c = {8+i%18,1+i/18};
            CHECK(town_place(&sites,footprints,(Object){GARDEN,c.x,c.y},-1));
            d->extra_plots[i] = c;
        } else d->extra_plots[i] = place_site(&sites,GARDEN);
    }
    // Reserve the orchard before fitting the last shops around it.
    int orchard = sites.count;
    for (int i = 0; i < trees; ++i) {
        Cell c = orchard_cell(i,trees);
        Object tree = {APPLE_TREE+i%TREE_TYPES,c.x,c.y};
        CHECK(town_place(&sites,footprints,tree,-1));
    }
    const int foods[STATION_COUNT] = {LETTUCE,PATTY,BUN,JELLIED_TOAST,APPLE,APPLE_JUICE,
        CHUM_CHUNKS,CHUM_PATTY,KELP_SHAKE,SEA_SALT,SEA_FLOWER,BOUQUET,CAPSIZE};
    int total = trees;
    for (int s = 0; s < STATION_COUNT; ++s) {
        int slots = day_slots(d,s);
        for (int i = 0; i < slots; ++i) {
            int slot = job_slot(s,i);
            CHECK(slot >= 0 && slot < JOB_COUNT && job_station(slot) == (Station)s);
            if (s == FARM && i >= 72) CHECK(slot == 162+(i-72));
            else if (s == FARM && i >= 60) CHECK(slot == 144+(i-60));
            else if (s == FARM && i >= 48) CHECK(slot == 126+(i-48));
            if (s == POTS && i >= 36) CHECK(slot == 174+(i-36) && pot_lot(i) == 87+(i-36));
            else if (s == POTS && i >= 30) CHECK(slot == 156+(i-30) && pot_lot(i) == 81+(i-30));
            else if (s == POTS && i >= 24) CHECK(slot == 138+(i-24) && pot_lot(i) == 75+(i-24));
            CHECK(d->kitchen.jobs[slot].food == -1);
            // Both ingredients can be blocked at once. Keep the first twelve
            // Flower jobs unchanged and grow Cup Coral in the additional pots.
            int food = s == POTS && i >= 12 ? CUP_CORAL : foods[s];
            d->kitchen.jobs[slot] = (Job){food,1};
            ++total;
        }
    }
    CityBranch shops[(BRANCH_LIMIT-1)*STATION_COUNT] = {0};
    City city = {.story=d,.attached=true,.branches=shops,.branch_capacity=sizeof shops/sizeof *shops};
    game.city = &city;
    CityHome homes[65] = {0};
    if (locations == 7) {
        // Finished civilian homes earn the seventh address. Keep their rent
        // offscreen so only the sixteen Story rents share the pickup grid.
        city.homes = homes;
        city.home_count = city.home_capacity = sizeof homes/sizeof *homes;
        for (size_t i = 0; i < city.home_count; ++i) {
            Cell at = {96+3*(i%13),3*(i/13)};
            homes[i] = (CityHome){.id=CITY_DYNAMIC+2*i,.fish=CITY_DYNAMIC+2*i+1,
                                  .at=at,.cell=at,.next=at,.phase=HOUSE_INSIDE};
        }
        homes[0].wish.served = 600;
        CityProgress progress = city_progress(&city);
        CHECK(progress.homes == 65 && progress.meals == 600);
        CHECK(city_plot_limit(&city,d) == 84 && city_orchard_capacity(&city,d) == 168);
        CHECK(city_pot_limit(&city,d) == 42);
        for (int i = 0; i < TREE_TYPES; ++i) CHECK(city_tree_limit(&city,d,APPLE_TREE+i) == 42);
        for (int s = 0; s < STATION_COUNT; ++s)
            if (branch_slots(s)) CHECK(city_allowance(progress,s) == 7);
    }
    for (int number = 2; number <= locations; ++number) {
        for (int s = 0; s < STATION_COUNT; ++s) {
            if (!branch_slots(s)) continue;
            CityBranch *b = &shops[city.branch_count++];
            b->id = CITY_DYNAMIC+2*(city.home_count+city.branch_count);
            b->number = number;
            b->station = s;
            if (trees == 168) {
                // Fit all 48 branches around the orchard, leaving the two move
                // destinations clear. Each row is one address in station order.
                static const Cell ring[] = {
                    {1,5},{26,1},{1,10},{32,11},{1,14},{6,2},{25,14},{27,14},
                    {29,14},{32,14},{4,16},{7,15},{15,15},{10,15},{27,16},{1,17},
                    {32,17},{1,19},{26,19},{29,19},{19,20},{10,17},{22,20},{23,17},
                    {1,22},{29,22},{32,22},{19,23},{22,23},{25,17},{24,20},{7,18},
                    {25,23},{28,25},{31,26},{22,27},{25,28},{28,28},{20,29},{22,30},
                    {24,31},{27,31},{11,32},{14,32},{17,32},{20,32},{22,32},{20,34}
                };
                CHECK(city.branch_count <= sizeof ring/sizeof *ring);
                b->at = ring[city.branch_count-1];
                CHECK(town_place(&sites,footprints,branch_object(b),-1));
            } else if (trees == 144 && number == 5 && gift_item(foods[s])) {
                // The next free site at (4,28) is outside the 0.8x view.
                b->at = s == FLORIST ? (Cell){32,11} : (Cell){25,29};
                CHECK(town_place(&sites,footprints,branch_object(b),-1));
            } else if (number == 6) {
                // Use both edges so the orchard and both move destinations stay clear.
                static const Cell edge[STATION_COUNT] = {
                    [GRILL]={1,5}, [OVEN]={1,10}, [FRUIT]={1,13}, [JUICER]={1,17},
                    [SHAKE_BAR]={1,20}, [FREEZER]={34,15}, [FLORIST]={34,17}, [PERFUMERY]={34,20}
                };
                b->at = edge[s];
                CHECK(town_place(&sites,footprints,branch_object(b),-1));
            } else b->at = place_site(&sites,chain_kind(s));
            b->slots = s == FREEZER ? FREEZER_COUNT : gift_item(foods[s]) ? GIFT_SLOTS : branch_slots(s);
            for (int j = 0; j < BRANCH_JOB_COUNT; ++j)
                b->jobs[j] = j < b->slots ? (Job){foods[s],1} : (Job){-1,0};
            total += b->slots;
        }
    }
    CHECK(city.branch_count == 8u*(locations-1) && city_slots(&city,d,FARM) == plots);
    CHECK(day_plot_limit(d) == 12 && day_slots(d,FARM) == plots);
    for (int food = 0; food < FOOD_COUNT; ++food)
        if (recipes[food].station == FARM) {
            int limit = 40+10*(plots-START_PLOTS);
            CHECK(day_stock_limit(d,food) == limit && city_stock_limit(&city,d,food) == limit);
        }
    CHECK(city_slots(&city,d,FREEZER) == 7*locations);
    CHECK(city_slots(&city,d,FLORIST) == 7*locations && city_slots(&city,d,PERFUMERY) == 7*locations);
    CHECK(city_slots(&city,d,GRILL) == 7+2*(locations-1) && city_slots(&city,d,OVEN) == 7+3*(locations-1));
    int market_slots = 3+2*(locations-1);
    int market_limit = 40+10*(market_slots-2);
    CHECK(city_slots(&city,d,FRUIT) == market_slots && city_slots(&city,d,JUICER) == market_slots);
    CHECK(city_slots(&city,d,SHAKE_BAR) == 2*locations);
    if (locations >= 5) {
        // Enable the ninth activity row and use the real roof proportions.
        d->lots[FIELDS_LOT] = place_site(&sites,FIELDS_SIGN);
        for (int s = 0; s < STATION_COUNT; ++s)
            if (chain_kind(s) >= 0) pickup_dimensions(chain_kind(s));
        if (trees == 168) {
            for (int i = 0; i < TREE_TYPES; ++i) pickup_dimensions(APPLE_TREE+i);
            for (size_t i = 0; i < city.branch_count; ++i) CHECK(city_branch_jobs_valid(&city,&shops[i]));
        }
        const struct { int food, five, six, seven; } limits[] = {
            {BURGER,75,85,95},{PATTY,85,95,105},{BUN,100,115,130},{CROUTONS,152,176,200},
            {BANANA_BREAD,90,105,120},{BANANA,130,150,170},{APPLE_JUICE,55,65,75},
            {KELP_SHAKE,50,60,70},{SEA_SALT,180,215,250},{BANANA_ICE,190,225,260},
            {BOUQUET,180,215,250},{CAPSIZE,180,215,250}
        };
        for (size_t i = 0; i < sizeof limits/sizeof *limits; ++i) {
            int limit = locations == 7 ? limits[i].seven : locations == 6 ? limits[i].six : limits[i].five;
            CHECK(city_stock_limit(&city,d,limits[i].food) == limit);
        }
    }
    int pot_limit = 40+10*(pots-1);
    CHECK(day_slots(d,POTS) == pots && day_stock_limit(d,SEA_FLOWER) == pot_limit &&
          day_stock_limit(d,CUP_CORAL) == pot_limit);
    CHECK(city_slots(&city,d,POTS) == pots && city_stock_limit(&city,d,SEA_FLOWER) == pot_limit &&
          city_stock_limit(&city,d,CUP_CORAL) == pot_limit);
    // Market orders and tree harvests should fill both stacks exactly.
    d->kitchen.stock[APPLE] = fruit_limit-per_kind*5-2*market_slots;
    d->kitchen.stock[FOOD_LIME] = fruit_limit-per_kind*6;
    d->tree_seed = 1;
    for (int i = 0; i < trees; ++i) {
        Object tree = sites.objects[orchard+i];
        d->trees[i] = (FruitTree){tree.kind,tree.x,tree.y,1,tree.kind == APPLE_TREE ? 5 : 6};
        // At 18 matching trees the orchard supplies 108 spaces. Four markets
        // already give 110; the next matching tree raises only its own fruit.
        int food = tree_defs[i%TREE_TYPES].food;
        int harvest = 6*(1+i/TREE_TYPES);
        CHECK(day_stock_limit(d,food) == (harvest > 50 ? harvest : 50));
        CHECK(city_stock_limit(&city,d,food) == (harvest > market_limit ? harvest : market_limit));
    }
    CHECK(city_stock_limit(&city,d,BANANA) == market_limit);
    CHECK(day_trees(d,-1) == trees && day_town(d,&game.town));
    int stock[FOOD_COUNT];
    memcpy(stock,d->kitchen.stock,sizeof stock);
    for (int s = 0; s < STATION_COUNT; ++s)
        stock[foods[s]] += city_slots(&city,d,s)*recipes[foods[s]].yield;
    stock[SEA_FLOWER] -= pots-12;
    stock[CUP_CORAL] += pots-12;
    for (int i = 0; i < TREE_TYPES; ++i) {
        int food = tree_defs[i].food;
        CHECK(day_trees(d,APPLE_TREE+i) == per_kind);
        CHECK(day_tree_limit(d,APPLE_TREE+i) == 6);
        CHECK(day_stock_limit(d,food) == (per_kind*6 > 50 ? per_kind*6 : 50));
        CHECK(city_stock_limit(&city,d,food) == fruit_limit);
        stock[food] += per_kind*(food == APPLE ? 5 : 6);
    }
    d->saved_at = 1;
    city_houses_away(&city,86400*SIM_HZ,false);
    day_elapsed(d,d->saved_at+86400*SIM_HZ);
    for (int who = 0; who < RESIDENT_COUNT; ++who) total += day_rent_left(d,who) == 0;
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle boxes[PICKUP_CAPACITY];
    int n = pickup_targets(&ui,boxes);
    if (n != total) fprintf(stderr,"Offline pickup targets: %d of %d\n",n,total);
    CHECK(n == total && n == expected_targets);
    shop_labels(boxes,n);
    // At minimum window size every marker must also be reachable on a physical pixel.
    Action hits[PICKUP_CAPACITY];
    int plot = 0, pot = 0, branch = 0, local = 0;
    int originals = 0, batches = 0, rents = 0;
    for (int i = 0; i < n; ++i) {
        hits[i] = pickup_hit(window,boxes,i);
        for (int j = 0; j < i; ++j)
            CHECK(hits[i].type != hits[j].type || hits[i].value != hits[j].value);
        if (hits[i].type == ACT_COLLECT) ++originals;
        if (hits[i].type == ACT_RENT || hits[i].type == ACT_POLICE_RENT) ++rents;
        if (hits[i].type == ACT_COLLECT && job_station(hits[i].value) == FARM) {
            CHECK(plot < plots);
            Cell c = plot < START_PLOTS ? d->opening[DAY_OPENING-START_PLOTS+plot] :
                                          d->extra_plots[plot-START_PLOTS];
            int index = town_at(&game.town,footprints,c);
            CHECK(index >= 0 && game.town.objects[index].kind == GARDEN && garden_number(&game,index) == plot+1);
            CHECK(hits[i].value == job_slot(FARM,plot++));
        }
        if (hits[i].type == ACT_COLLECT && job_station(hits[i].value) == POTS) {
            CHECK(pot < pots);
            CHECK(pot_number(&game,day_lot_index(d,pot_lot(pot))) == pot+1);
            CHECK(hits[i].value == job_slot(POTS,pot++));
        }
        if (hits[i].type == ACT_BRANCH_PICKUP) {
            ++batches;
            CHECK((size_t)branch < city.branch_count && hits[i].value == branch*BRANCH_JOB_COUNT+local);
            if (++local == shops[branch].slots) {
                ++branch;
                local = 0;
            }
        }
        if (i >= n-trees)
            CHECK(hits[i].type == ACT_HARVEST_TREE && hits[i].value == i-(n-trees));
    }
    CHECK(plot == plots && pot == pots && (size_t)branch == city.branch_count);
    if (plots == 72) CHECK(originals == 162 && batches == 160 && rents == 16);
    if (plots == 84) {
        CHECK(originals == 180 && batches == 192 && rents == 16);
        CHECK(hits[n-trees-1].value == 335 && branch_target(PERFUMERY,7) == LOT_COUNT+48);
    }
    if (locations >= 6) {
        // The last perfume batch belongs to the newest shop. Dragging a meal suppresses
        // pickups; a full pantry must keep that exact batch and its XP pending.
        int i = n-trees-1;
        const CityBranch *last = city_numbered(&city,PERFUMERY,locations);
        CHECK(last == &shops[city.branch_count-1] && hits[i].type == ACT_BRANCH_PICKUP);
        game.drag_food = BURGER;
        CHECK(pixel_hit(window,center(boxes[i])).type != ACT_BRANCH_PICKUP);
        game.drag_food = -1;
        int xp = d->kitchen.xp;
        d->kitchen.stock[CAPSIZE] = city_stock_limit(&city,d,CAPSIZE);
        editor_action(&game,pickup_hit(window,boxes,i));
        CHECK(game.panel == FULL_PANEL && game.branch_selected == last->id && game.full_food == CAPSIZE);
        CHECK(game.full_slot == branch_target(PERFUMERY,locations)*JOB_COUNT+job_slot(PERFUMERY,6));
        CHECK(last->jobs[6].food == CAPSIZE && d->kitchen.xp == xp && !game.pickups.count);
        click(ACT_CLOSE,0);
        d->kitchen.stock[CAPSIZE] = 0;
        CHECK(game.panel == NO_PANEL && pickup_targets(&ui,NULL) == n);
    }
    // A pinned activity menu reduces the available grid. Keep every identity
    // clickable when the bubbles have to move around it.
    if (plots >= 48) {
        game.walkers[SPONGEBOB].position = (Vector2){17,17};
        editor_action(&game,(Action){ACT_RESIDENT,SPONGEBOB});
        pinned_pickups(&ui,window,hits,n);
        if (pots >= 24) n = crowded_pickups(&ui,&sites,hits,n);
        story_deselect(&game);
        CHECK(pickup_targets(&ui,boxes) == n);
    }
    // Replay the snapshot in one frame. A missing or duplicate identity
    // would leave a ready job behind or fail to start its reward flight.
    int rent_xp = 0;
    for (int i = 0; i < n; ++i) {
        game.pointer = center(boxes[i]);
        int coins = d->kitchen.coins, xp = d->kitchen.xp;
        int clear_xp = 0;
        if (hits[i].type == ACT_CLEAR_JOB)
            clear_xp = day_clear_offer(d,d->clearing[hits[i].value].kind).xp;
        if (hits[i].type == ACT_BRANCH_PICKUP && hits[i].value%BRANCH_JOB_COUNT == 0) {
            // Ready batches outrank vacancies at every earlier location.
            int index = hits[i].value/BRANCH_JOB_COUNT, seconds;
            int food = shops[index].jobs[0].food;
            Action target = ui_producer_target(&game,food,&seconds);
            CHECK(!seconds && target.type == ACT_BRANCH_FIND && target.value == index);
            CHECK(city_suggest_branch(&city,food) == &shops[index]);
        }
        editor_action(&game,hits[i]);
        CHECK(game.pickups.count == i+1);
        PickupBurst b = game.pickups.bursts[i];
        CHECK(b.coins == d->kitchen.coins-coins && b.xp == d->kitchen.xp-xp && b.xp > 0);
        if (hits[i].type == ACT_COLLECT) {
            int slot = hits[i].value;
            CHECK((unsigned)slot < JOB_COUNT);
            Station station = job_station(slot);
            CHECK(b.food == (station == POTS && slot >= 114 ? CUP_CORAL : foods[station]));
            CHECK(d->kitchen.jobs[slot].food == -1);
        }
        if (hits[i].type == ACT_CLEAR_JOB) {
            CHECK(hits[i].value == i-expected_targets && (unsigned)hits[i].value < CLEAR_JOB_COUNT);
            CHECK(!d->clearing[hits[i].value].kind);
            CHECK(b.food == -1 && !b.coins && b.xp == clear_xp);
        }
        if (hits[i].type == ACT_BRANCH_PICKUP) {
            int slot = hits[i].value;
            const CityBranch *branch = city_branch(&city,slot/BRANCH_JOB_COUNT);
            CHECK(branch && b.food == foods[branch->station]);
            CHECK(b.xp == recipes[b.food].xp && !b.coins);
            CHECK(branch->jobs[slot%BRANCH_JOB_COUNT].food == -1);
        }
        if (hits[i].type == ACT_RENT || hits[i].type == ACT_POLICE_RENT) rent_xp += b.xp;
        if (hits[i].type == ACT_HARVEST_TREE)
            CHECK(b.food == tree_defs[hits[i].value%TREE_TYPES].food && b.xp == 1 && !b.coins);
    }
    CHECK(rent_xp == 150 && !memcmp(stock,d->kitchen.stock,sizeof stock) && !pickup_targets(&ui,NULL));
    if (trees >= 96) orchard_locator(trees,fruit_limit);
    if (plots == 48 && trees == 48) full_garden_pickups(&ui,48,490);
    else orchard_regrowth(&ui,fruit_limit);
    if (plots == 60) full_garden_pickups(&ui,60,610);
    if (plots == 72) full_garden_pickups(&ui,72,730);
    if (plots == 84) full_garden_pickups(&ui,84,850);
    memset(art.objects,0,sizeof art.objects);
    game.city = NULL;
}

// Regroup the paid plots beside the starter patch in the just-collected town.
static void garden_pickups(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    for (int i = 0; i < 24-START_PLOTS; ++i) d->extra_plots[i] = (Cell){20+i%7,20+i/7};
    CHECK(day_town(d,&game.town) && day_slots(d,FARM) == 24);
    for (int i = 0; i < 24; ++i)
        CHECK(day_start(d,job_slot(FARM,i),i%2 ? TOMATO : LETTUCE));
    CHECK(day_step(d,40*SIM_HZ));

    d->work[KRABS].phase = WORK_READY;
    game.walkers[KRABS].position = (Vector2){23,19};
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle boxes[PICKUP_CAPACITY];
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        game.camera = (TownCamera){project(23,19),z};
        CHECK(pickup_targets(&ui,boxes) == 24);
        game.clock.ticks += SIM_HZ;
        for (int i = 0; i < 24; ++i) {
            game.pointer = center(boxes[i]);
            Action hit = menus(&game,&art,false);
            CHECK(hit.type == ACT_COLLECT && hit.value == job_slot(FARM,i));
        }
    }
    CHECK(button(ACT_WORK_CLAIM,KRABS));

    // Click plots 19 and 18 at their original centers, then replant only 19.
    for (int i = 18; i >= 17; --i) {
        game.pointer = center(boxes[i]);
        editor_action(&game,menus(&game,&art,false));
    }
    CHECK(k->jobs[77].food == -1 && day_start(d,78,ONION));
    // The last perfume slot precedes the City crops in the save and must
    // survive Shift-collect on plot 24.
    k->jobs[71] = (Job){CAPSIZE,0};
    int lettuce = k->stock[LETTUCE], tomato = k->stock[TOMATO];
    camera_home(&game.camera);
    game.camera.zoom = ZOOM_MIN;
    CHECK(pickup_targets(&ui,boxes) == 23);
    game.pointer = center(boxes[22]);
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == ACT_COLLECT && hit.value == 83);
    editor_action(&game,(Action){ACT_COLLECT_ALL,hit.value});
    CHECK(k->stock[LETTUCE] == lettuce+22 && k->stock[TOMATO] == tomato+22);
    CHECK(k->jobs[78].food == ONION && k->jobs[78].ticks == 120*SIM_HZ);
    CHECK(pickup_targets(&ui,boxes) == 1);
    game.pointer = center(boxes[0]);
    hit = menus(&game,&art,false);
    CHECK(hit.type == ACT_COLLECT && hit.value == 71 && k->jobs[71].food == CAPSIZE);
}

// After collecting the last pot, fill every earlier vacancy with Cup Coral.
// The moved pot is the only place to grow a Flower and then the only
// matching harvest, even with both ingredient stacks full.
static void pot_locator(Ui *ui, Viewport window, int last, int pots, int limit)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    const int last_job[] = {[4]=125,[5]=143,[6]=161,[7]=179,[8]=197};
    int slot = last_job[pots/6];
    for (int i = 0; i < pots; i += 2) CHECK(day_start(d,job_slot(POTS,i),CUP_CORAL));
    CHECK(empty_planting_slots(d,POTS) == (UINT64_C(1)<<(pots-1)));
    CHECK(story_pot_target(&game,SEA_FLOWER) == pots-1 && ui_recipe_ready(&game,SEA_FLOWER));
    story_click(&game,last);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == POTS && game.slot == slot);
    CHECK(available_slot(&game) == slot);
    click(ACT_START_JOB,SEA_FLOWER);
    CHECK(!empty_planting_slots(d,POTS) && available_slot(&game) == -1);
    click(ACT_CLOSE,0);
    CHECK(k->jobs[slot].food == SEA_FLOWER && !ui_recipe_ready(&game,SEA_FLOWER));
    int seconds;
    Action target = ui_producer_target(&game,SEA_FLOWER,&seconds);
    CHECK(target.type == ACT_FIND && target.value == FLOWER_POT && seconds == 300);
    editor_action(&game,(Action){ACT_PANTRY,0});
    click(ACT_RECIPES,0);
    select_recipe(SEA_FLOWER);
    locate(FLOWER_POT);
    CHECK(game.find_index == last);

    day_production_step(d,300*SIM_HZ-1,false);
    CHECK(k->jobs[slot].ticks == 1 && ui_producer_target(&game,SEA_FLOWER,&seconds).value == FLOWER_POT && seconds == 1);
    CHECK(day_production_step(d,1,false) && story_pot_target(&game,SEA_FLOWER) == pots-1);
    CHECK(ui_producer_target(&game,SEA_FLOWER,&seconds).value == FLOWER_POT && !seconds);
    CHECK(day_production_step(d,600*SIM_HZ,false));
    CHECK(!story_product_fits(&game,SEA_FLOWER) && !story_product_fits(&game,CUP_CORAL));
    editor_action(&game,(Action){ACT_PANTRY,0});
    int items[PANTRY_ITEMS], count = pantry_items(d,items);
    if (count > PANTRY_CAPACITY) click(ACT_PANTRY_PAGE,1);
    click(ACT_FIND_POT,SEA_FLOWER);
    CHECK(game.panel == NO_PANEL && game.find_left && game.find_index == last);
    game.camera.zoom = ZOOM_MAX;
    game.walkers[SPONGEBOB].position = (Vector2){23,20};
    editor_action(&game,(Action){ACT_RESIDENT,SPONGEBOB});
    Action hits[POT_LIMIT];
    for (int i = 0; i < pots; ++i) hits[i] = (Action){ACT_COLLECT,job_slot(POTS,i)};
    pinned_pickups(ui,window,hits,pots);
    story_deselect(&game);
    FirstDay before = *d;
    int pickups = game.pickups.count;
    editor_action(&game,(Action){ACT_COLLECT_ALL,hits[pots-1].value});
    CHECK(game.panel == FULL_PANEL && game.full_slot == slot && game.full_food == SEA_FLOWER);
    CHECK(!memcmp(d,&before,sizeof before) && game.pickups.count == pickups);
    CHECK(day_sell(d,SEA_FLOWER,1) && story_product_fits(&game,SEA_FLOWER));
    click(ACT_COLLECT,slot);
    CHECK(game.panel == NO_PANEL && k->stock[SEA_FLOWER] == limit && k->stock[CUP_CORAL] == limit);
    CHECK(k->jobs[slot].food == -1 && game.pickups.count == pickups+1 && pickup_targets(ui,NULL) == pots-1);
    CHECK(empty_planting_slots(d,POTS) == (UINT64_C(1)<<(pots-1)));
    CHECK(ui_producer_target(&game,SEA_FLOWER,&seconds).value == FLOWER_POT && seconds == -1);
}

// Continue in the 75-home town. The first 47 pots hold ready Cup Coral.
static void last_garden_pickups(Ui *ui, Viewport window)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    // Three rows above the shops leave the western edge clear for the move.
    for (int i = 0; i < 96-START_PLOTS; ++i) {
        Object plot = {GARDEN,2+i%31,1+i/31};
        CHECK(city_begin_build(game.city,d,&game.town,plot,0));
    }
    CHECK(city_sync_story(game.city,&game.town) && day_slots(d,FARM) == 96 && !city_plot_price(game.city,d));
    CHECK(city_stock_limit(game.city,d,LETTUCE) == 970 && !city_branch_count(game.city));
    garden_vacancies(d,UINT64_MAX,UINT32_MAX);

    // Shift on pot 48 must skip plot 96, even though its job sits between pots 42 and 43.
    CHECK(day_sell(d,CUP_CORAL,48) && day_start(d,197,CUP_CORAL) && day_start(d,191,LETTUCE));
    CHECK(day_production_step(d,900*SIM_HZ,false));
    camera_home(&game.camera);
    game.camera.zoom = ZOOM_MIN;
    Rectangle boxes[PICKUP_CAPACITY];
    CHECK(pickup_targets(ui,boxes) == 49);
    Action hit = pickup_hit(window,boxes,47);
    CHECK(hit.type == ACT_COLLECT && hit.value == 197);
    int count = game.pickups.count;
    editor_action(&game,(Action){ACT_COLLECT_ALL,hit.value});
    CHECK(game.pickups.count == count+48 && k->stock[CUP_CORAL] == 510);
    CHECK(empty_planting_slots(d,POTS) == (UINT64_C(1)<<48)-1);
    CHECK(pickup_targets(ui,boxes) == 1 && k->jobs[191].food == LETTUCE);
    hit = pickup_hit(window,boxes,0);
    CHECK(hit.type == ACT_COLLECT && hit.value == 191);
    editor_action(&game,hit);
    CHECK(game.pickups.count == count+49 && !pickup_targets(ui,NULL));
    full_garden_pickups(ui,96,970);
}

static void grower_limits(const City *city, const FirstDay *d, int plots, int trees, int pots)
{
    CHECK(city_plot_limit(city,d) == plots && city_orchard_capacity(city,d) == trees);
    CHECK(city_pot_limit(city,d) == pots && !city_branch_count(city));
    for (int i = 0; i < TREE_TYPES; ++i) CHECK(city_tree_limit(city,d,APPLE_TREE+i) == trees/TREE_TYPES);
}

static void pot_pickups(int homes, int meals, int pots, int limit)
{
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    day_init(d);
    d->sectors = 0xffff;
    City *city = game.city = city_import(d,44);
    CHECK(city && city_attach(city,d) && day_town(d,&game.town));
    // Keep Anchor House and Jail between the two runs of pots in the live town.
    for (int lot = 0; lot < LOT_COUNT; ++lot)
        if (build_ticks(lot) && !later_home(lot)) d->lots[lot] = place_site(&game.town,lot_kinds[lot]);
    k->xp = passport_xp(PASSPORT_LAST);
    k->coins = 100000;
    d->growth_orders = 150;
    d->wishes[DAVE].served = 1;
    CHECK(passport_claim(d,PASSPORT_LAST,NULL));
    CHECK(day_town(d,&game.town) && city_sync_story(city,&game.town));
    for (int i = 0; i < homes; ++i) {
        // Three rows of 17, then two rows of 12 split around the road and pot bed.
        int row = i < 51 ? i/17 : 3+(i-51)/12;
        int col = i < 51 ? i%17 : (i-51)%12;
        int x = row >= 3 && col >= 8 ? 28+2*(col-8) : 1+2*col;
        CHECK(city_house_buy(city,&game.town,(Cell){x,33-3*row},1));
        if (i == 44 || i == 54 || i == 64 || i == 74) {
            city->homes[0].wish.served = 10*(i-4);
            CHECK(city_progress(city).homes == (size_t)i); // Last house still under construction.
            int previous = 6*((i-4)/10);
            grower_limits(city,d,2*previous,4*previous,previous);
        }
        city_houses_away(city,HOUSE_BUILD,false);
    }
    if (homes >= 45) {
        city->homes[0].wish.served = meals-1;
        grower_limits(city,d,2*(pots-6),4*(pots-6),pots-6);
    }
    city->homes[0].wish.served = meals;
    grower_limits(city,d,2*pots,4*pots,pots);
    CHECK(POT_LIMIT == 72 && LOT_COUNT == 123 && JOB_COUNT == 270);
    CHECK(pot_lot(72) == -1 && job_slot(POTS,72) == -1 && job_slot(FARM,144) == -1);
    int width = pots == 48 ? 7 : 6;
    for (int i = 0; i < pots; ++i) {
        Object pot = {FLOWER_POT,20+i%width,20+i/width};
        CHECK(city_begin_build(city,d,&game.town,pot,0));
        if (i >= 42) CHECK(pot_lot(i) == 93+(i-42) && job_slot(POTS,i) == 192+(i-42));
        else if (i >= 36) CHECK(pot_lot(i) == 87+(i-36) && job_slot(POTS,i) == 174+(i-36));
        else if (i >= 30) CHECK(pot_lot(i) == 81+(i-30) && job_slot(POTS,i) == 156+(i-30));
        else if (i >= 24) CHECK(pot_lot(i) == 75+(i-24) && job_slot(POTS,i) == 138+(i-24));
        else if (i >= 12) CHECK(pot_lot(i) == 63+(i-12) && job_slot(POTS,i) == 114+(i-12));
        CHECK(day_slots(d,POTS) == i+1);
        CHECK(day_stock_limit(d,SEA_FLOWER) == 40+10*i && day_stock_limit(d,CUP_CORAL) == 40+10*i);
        CHECK(day_start(d,job_slot(POTS,i),i%2 ? CUP_CORAL : SEA_FLOWER));
    }
    CHECK(city_sync_story(city,&game.town));
    Object extra = {FLOWER_POT,20+width,20};
    CHECK(city_check_story(city,&game.town,extra,-1,0) == PLACE_OK);
    CHECK(!city_begin_build(city,d,&game.town,extra,0) && day_slots(d,POTS) == pots);
    CHECK(city_stock_limit(city,d,SEA_FLOWER) == limit && city_stock_limit(city,d,CUP_CORAL) == limit);
    CHECK(day_production_step(d,300*SIM_HZ,false));
    Ui ui = {.game=&game,.art=&art,.live=true};
    Viewport window = viewport_fit(640,360);
    game.camera = (TownCamera){project(23,20),ZOOM_MIN};
    CHECK(pickup_targets(&ui,NULL) == pots/2);
    int lot = pot_lot(pots-1), slot = job_slot(POTS,pots-1);
    int last = day_lot_index(d,lot);
    Cell old = d->lots[lot], moved = {26,old.y};
    CHECK(day_move_facing(d,&game.town,last,moved,1) && city_sync_story(city,&game.town));
    CHECK(day_lot_facing(d,lot) == 1 && day_pot_at(d,old) == -1 && day_pot_at(d,moved) == pots-1);
    CHECK(pot_number(&game,last) == pots && k->jobs[slot].ticks == 600*SIM_HZ);
    CHECK(day_production_step(d,600*SIM_HZ,false));

    // Dave walks alongside the pots. His timer and each ready batch must
    // remain clickable even as he passes through the row of bubbles.
    CHECK(day_work_start(d,DAVE));
    story_neighbors(&game);
    Walker *w = &game.walkers[DAVE];
    w->cell = (Cell){21,19};
    w->position = (Vector2){21,19};
    w->route[0] = (Cell){22,19};
    w->remaining = 1;
    w->duration = SIM_HZ;
    Rectangle boxes[PICKUP_CAPACITY];
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        game.camera.zoom = z;
        CHECK(pickup_targets(&ui,boxes) == pots);
        animate_steps(&game,1);
        ++game.clock.ticks;
        for (int i = 0; i < pots; ++i) {
            Action hit = pickup_hit(window,boxes,i);
            CHECK(hit.type == ACT_COLLECT && hit.value == job_slot(POTS,i));
        }
    }
    CHECK(w->position.x > 21 && button(ACT_WORK_PANEL,DAVE));

    k->stock[SEA_FLOWER] = limit-pots/2;
    k->stock[CUP_CORAL] = limit;
    Action hit = pickup_hit(window,boxes,pots-1);
    CHECK(hit.type == ACT_COLLECT && hit.value == slot);
    FirstDay before = *d;
    editor_action(&game,hit);
    CHECK(game.panel == FULL_PANEL && game.full_slot == slot && game.full_food == CUP_CORAL);
    click(ACT_CLOSE,0);
    CHECK(!memcmp(d,&before,sizeof before) && !game.pickups.count);
    editor_action(&game,(Action){ACT_COLLECT_ALL,hit.value});
    CHECK(k->stock[SEA_FLOWER] == limit && k->stock[CUP_CORAL] == limit);
    CHECK(game.pickups.count == pots/2 && pickup_targets(&ui,boxes) == pots/2);
    for (int i = 0; i < pots; ++i) CHECK(k->jobs[job_slot(POTS,i)].food == (i%2 ? CUP_CORAL : -1));
    CHECK(day_sell(d,CUP_CORAL,1));
    editor_action(&game,pickup_hit(window,boxes,pots/2-1));
    CHECK(k->jobs[slot].food == -1 && k->stock[CUP_CORAL] == limit && game.pickups.count == pots/2+1);
    CHECK(pickup_targets(&ui,NULL) == pots/2-1);
    if (pots >= 24) pot_locator(&ui,window,last,pots,limit);
    if (pots == 48) last_garden_pickups(&ui,window);
    city_free(city);
    game.city = NULL;
}

// At 0.8x up to 95 shop numbers split the space between the tray and the
// right-hand activity menu into small gaps. Put the orchard around them.
typedef struct {
    int locations, plots, pots, trees, jobs, targets, fruit, flowers, xp;
    bool homes;
} SevenTown;

static Cell seven_site(Town *sites, int kind)
{
    Footprint f = footprints[kind];
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            if (!in_view(cell_screen(game.camera,x+(f.w-1)*.5f,y+(f.h-1)*.5f))) continue;
            Object o = {kind,x,y};
            if (day_check(&game.day,sites,o,-1) != PLACE_OK) continue;
            CHECK(town_place(sites,footprints,o,-1));
            return (Cell){x,y};
        }
    CHECK(false);
    return (Cell){-1,-1};
}

static City *harvest_city(const City *layout, int locations);

// A narrow sand path reaches a resident beside the eight-shop street.
static const Cell sand_walk[] = {
    {18,10},{18,9},{17,9},{16,9},{16,8},{16,7},{16,6},{16,5},{17,5},{18,5}
};

// Fill the visible rows around the new shops, keeping the tree centers
// and crowns in view through the fractional pans at 0.8x. The 288-tree
// orchard also needs the outermost diagonals (edge 1).
static Cell outer_tree(int *next, int edge)
{
    enum { SIDE = TOWN_SIZE+2*DAY_EDGE };
    while (*next < SIDE*SIDE) {
        int i = (*next)++, x = i%SIDE-DAY_EDGE, y = i/SIDE-DAY_EDGE;
        if (x+y < 9-edge || x+y > 67+edge || x-y < -23 || x-y > 25+edge) continue;
        // Leave room to turn Grill 10, Market 11 and both florists in
        // crowded_edges without moving a tree or changing an earlier pose.
        if (x >= 39 && x <= 40 && y >= 13 && y <= 15) continue;
        if (x == 39 && y >= 28 && y <= 30) continue;
        if ((x == 41 || x == 44) && (y == 21 || y == 22)) continue;
        Cell c = {x,y};
        if (!town_inside(c) && city_owned(game.city,c) && !city_at(game.city,c)) return c;
    }
    CHECK(false);
    return (Cell){0};
}

// These poses need the sand east of the original town. A town can have it
// from before the boardwalk, but it is no longer sold.
static bool old_sand(City *city, Cell at)
{
    if (!city_extend(city,at)) return false;
    ++city->story->outer_parcels;
    return city->story->signed_layout = city->expanded_save = true;
}

static void harvest_layout(City *city, SevenTown size, bool sand)
{
    CHECK(size.plots <= PLOT_COUNT+CITY_PLOTS && size.pots <= POT_LIMIT && size.trees <= TREE_LIMIT);
    // One row per location. The opening grill already occupies its site.
    static const Cell blocks[][8] = {
        {{-1,-1},{1,19},{24,31},{11,11},{24,28},{16,8},{8,15},{14,12}},
        {{12,26},{7,22},{4,18},{21,25},{12,22},{15,28},{18,33},{19,22}},
        {{18,28},{19,10},{24,21},{26,17},{15,15},{21,7},{22,10},{16,10}},
        {{9,26},{27,20},{30,16},{15,21},{21,32},{16,12},{16,31},{21,20}},
        {{25,12},{16,25},{33,18},{7,18},{24,25},{23,13},{19,25},{24,17}},
        {{20,1},{21,22},{24,8},{18,7},{30,20},{10,15},{28,14},{13,20}},
        {{4,22},{21,28},{23,0},{13,31},{27,23},{10,17},{10,22},{19,20}},
        {{30,23},{27,27},{30,28},{33,23},{27,30},{2,16},{4,15},{6,15}},
        {{0,22},{33,8},{6,27},{9,31},{30,32},{12,34},{33,29},{34,27}},
        {{36,13},{36,18},{36,21},{36,25},{39,16},{39,19},{39,21},{39,24}},
        {{17,36},{14,36},{36,28},{42,18},{42,24},{27,36},{42,21},{39,26}},
        {{20,36},{20,41},{20,-4},{23,36},{23,39},{18,-4},{-2,18},{18,-2}}
    };
    static const Cell narrow[][8] = {
        {{-1,-1},{32,6},{32,24},{2,5},{29,4},{20,0},{8,16},{5,27}},
        {{12,26},{7,23},{4,18},{21,25},{12,22},{15,27},{19,33},{19,21}},
        {{18,28},{20,10},{24,21},{26,17},{15,13},{17,7},{23,12},{16,32}},
        {{9,27},{28,20},{28,13},{15,20},{21,33},{16,11},{16,29},{19,23}},
        {{25,12},{15,24},{33,18},{7,19},{24,25},{24,6},{19,25},{24,17}},
        {{19,2},{21,21},{2,11},{19,7},{29,17},{10,14},{6,1},{12,20}},
        {{4,22},{21,28},{22,0},{13,31},{27,23},{10,17},{10,22},{16,16}},
        {{26,30},{27,27},{30,28},{26,1},{23,9},{12,11},{2,19},{21,31}}
    };
    CHECK(!sand || size.targets == 604);
    const struct { Station station; int lot, slots; } chains[] = {
        {GRILL,-1,2},{OVEN,BAKERY_LOT,3},{FRUIT,MARKET_LOT,2},{JUICER,JUICE_LOT,2},
        {SHAKE_BAR,KELPSHAKE_LOT,2},{FREEZER,ICE_CREAM_LOT,7},{FLORIST,FLOWER_LOT,7},{PERFUMERY,PERFUME_LOT,7}
    };
    const int foods[STATION_COUNT] = {LETTUCE,PATTY,BUN,JELLIED_TOAST,APPLE,APPLE_JUICE,
        CHUM_CHUNKS,CHUM_PATTY,KELP_SHAKE,SEA_SALT,SEA_FLOWER,BOUQUET,CAPSIZE};
    FirstDay *d = city->story;
    day_init(d);
    d->sectors = 0xffff;
    bool paid = size.locations >= 9;
    if (paid) {
        // The cone house and Seed Shop pay no rent. Leave both above the
        // east edge to leave room for the paid growers at 0.8x.
        d->opening[1] = (Cell){31,0};
        d->opening[2] = (Cell){33,0};
    }
    Town sites;
    CHECK(day_town(d,&sites));
    d->kitchen.xp = 754075;
    d->harvests = 63; // First-harvest bonuses have already been paid.
    d->stamps = 1u << (STAMP_COUNT-1);
    d->gene_joined = d->neptune_joined = 1;
    d->wishes[DAVE].served = size.locations >= 8 ? 150 : 1;
    d->growth_orders = 150;
    d->kelp_harvests = 2*size.locations;
    if (size.locations >= 8) {
        d->chum_made = d->chum_served = d->wishes[PLANKTON].served = 1;
        d->lab_done = d->work_done[PLANKTON] = d->larry_met = 1;
        d->fishing_seed = d->fishing_done = 1;
        d->gifts[0].recipient = SPONGEBOB+1;
        d->gifts[1].recipient = JUDY+1;
    }
    d->extra_freezers = d->gifts[0].extra_slots = d->gifts[1].extra_slots = 6;
    if (!paid) d->city_plots = size.plots-PLOT_COUNT;
    CHECK(size.locations >= 7 && size.locations <= (int)(sizeof blocks/sizeof *blocks) && size.locations <= BRANCH_LIMIT);
    for (int row = 0; row < size.locations; ++row)
        for (int j = row ? 0 : 1; j < 8; ++j) {
            Station station = chains[j].station;
            Cell at = sand ? narrow[row][j] : blocks[row][j];
            Object o = {chain_kind(station),at.x,at.y};
            // Shops on purchased land are checked in harvest_city.
            if (town_inside(at)) CHECK(day_check(d,&sites,o,-1) == PLACE_OK && town_place(&sites,footprints,o,-1));
            if (!row) {
                d->lots[chains[j].lot] = at;
                continue;
            }
            CityBranch *b = &city->branches[city->branch_count++];
            b->id = CITY_DYNAMIC+2*city->branch_count;
            b->station = station;
            b->at = at;
            b->number = row+1;
            b->slots = chains[j].slots;
            for (int i = 0; i < BRANCH_JOB_COUNT; ++i)
                b->jobs[i] = i < b->slots ? (Job){foods[station],1} : (Job){-1,0};
        }
    CHECK(city->branch_count == 8u*(size.locations-1));
    // Reserve the walk in the scratch layout only, like the move site below.
    if (sand)
        for (size_t i = 0; i < sizeof sand_walk/sizeof *sand_walk; ++i) {
            Object space = {GARDEN,sand_walk[i].x,sand_walk[i].y};
            CHECK(day_check(d,&sites,space,-1) == PLACE_OK && town_place(&sites,footprints,space,-1));
        }
    // Use real image proportions without opening a window or loading textures.
    for (int kind = 0; kind < KIND_COUNT; ++kind) {
        if (!branch_slots(building_station(kind)) && !orchard_kind(kind) &&
            !(kind >= KELP && kind <= DRIFTWOOD && kind != DAVE_HOME)) continue;
        pickup_dimensions(kind);
    }
    // Keep both finds on open sand between the two possible popup positions.
    CHECK(day_finds_step(d,&sites,30*SIM_HZ) == 3);
    d->finds.item[FIND_CHEST].tile = 1+20*TOWN_SIZE+(sand ? 26 : 16);
    d->finds.item[FIND_WOOD].tile = sand ? 1+12*TOWN_SIZE+19 : 1+17*TOWN_SIZE+23;
    CHECK(finds_valid(d));
    for (int i = 0; i < FIND_COUNT; ++i)
        CHECK(town_at(&sites,footprints,find_cell(&d->finds.item[i])) < 0);
    game.town = sites;
    int clears = 0;
    for (int y = 0; y < TOWN_SIZE && clears < CLEAR_JOB_COUNT; ++y)
        for (int x = 0; x < TOWN_SIZE && clears < CLEAR_JOB_COUNT; ++x) {
            Cell c = {x,y};
            SceneryHit piece;
            if (!in_view(cell_screen(game.camera,x,y)) || day_find_at(d,c) >= 0 ||
                !scenery_piece(&game,&art,c,0,&piece)) continue;
            if (!day_has_cleared(d)) CHECK(day_clear(d,c,0));
            else d->clearing[clears++] = (ClearingJob){c,0,piece.kind,1};
        }
    CHECK(clears == 16);
    if (paid) {
        // Move the destinations without rewards into the two unused corners.
        d->lots[LAGOON_LOT] = (Cell){29,0};
        d->lots[FIELDS_LOT] = (Cell){30,0};
        d->lots[NET_LOT] = (Cell){6,32};
        d->lots[SCHOOL_LOT] = (Cell){0,30};
    } else if (size.locations == 8) {
        // Larry needs the Lagoon. Reserve the full driving course before
        // filling the remaining sand with homes, plots and trees.
        d->lots[LAGOON_LOT] = seven_site(&sites,GOO_SIGN);
        d->lots[SCHOOL_LOT] = seven_site(&sites,BOATING_SCHOOL);
        sites.expanded_index_plus1 = sites.count;
        sites.expanded_size = (Footprint){CAMPUS_SIZE,CAMPUS_SIZE};
    }
    int end = paid ? FIRST_CITY_POT : pot_lot(size.pots-1)+1;
    for (int lot = 0; lot < end; ++lot)
        if (!day_placed(d,lot) && !later_home(lot) &&
            (build_ticks(lot) || lot == FIELDS_LOT || lot_kinds[lot] == FLOWER_POT))
            d->lots[lot] = seven_site(&sites,lot_kinds[lot]);
    d->saved_at = 1;
    if (paid) {
        // Release both crews, then buy every paid pot, plot and tree on
        // the actual city grid. The first six pots are in the base town.
        day_elapsed(d,d->saved_at+CLEAR_JOB_COUNT);
        if (size.homes) {
            // Squilliam's tower waits for Squidward's quest. A stored hammock counts too.
            d->stored_decor = 1u << HAMMOCK_LOT;
            d->wishes[SQUIDWARD].served = 2;
            d->quests = 7 << (QUEST_STEPS*PEACE_AT_LAST);
        }
        CHECK(day_town(d,&game.town) && game.town.expanded_index_plus1);
        game.city = harvest_city(city,size.locations);
        // Every visible tile is taken. The later homes stand just below the
        // screen, where only their roofs and rent bubbles reach into it.
        static const Cell yards[] = {{34,35},{30,40},{36,34},{27,43},{40,33}};
        for (int i = 0; size.homes && i < FIRST_CITY_POT-FRANK_LOT; ++i) {
            int lot = FRANK_LOT+i;
            CHECK(city_begin_build(game.city,d,&game.town,(Object){lot_kinds[lot],yards[i].x,yards[i].y},0));
            CHECK(day_build_step(d,build_ticks(lot)) == UINT64_C(1) << lot);
        }
        for (int i = POT_COUNT; i < size.pots; ++i) {
            Cell c = seven_site(&sites,FLOWER_POT);
            CHECK(city_begin_build(game.city,d,&game.town,(Object){FLOWER_POT,c.x,c.y},0));
        }
    }
    for (int i = 0; i < size.plots-START_PLOTS; ++i) {
        Cell c = seven_site(&sites,GARDEN);
        if (paid) CHECK(city_begin_build(game.city,d,&game.town,(Object){GARDEN,c.x,c.y},0));
        else d->extra_plots[i] = c;
    }
    if (size.trees >= 192) {
        // Keep Flower Shop 6's move destination free in the expanded orchard.
        // This footprint only reserves space in the scratch town.
        Object spare = {FLOWER_SHOP,28,33};
        CHECK(day_check(d,&sites,spare,-1) == PLACE_OK && town_place(&sites,footprints,spare,-1));
    }
    if (!paid) d->tree_seed = 1;
    // At ten locations, use the south edge for the overflow orchard to
    // leave the east side free for the eight new shops.
    int extra = size.plots >= 108 ? 42*(size.plots/12-8) : 0;
    if (extra) {
        CityQuote quote;
        if (size.locations == 10)
            CHECK(city_quote(game.city,(Cell){2,4},&quote) && city_purchase(game.city,quote));
        if (size.locations < 10) for (int row = 1; row <= 2; ++row)
            CHECK(old_sand(game.city,(Cell){4,row}));
        if (extra >= 84 && size.locations < 12) for (int row = 1; row <= 2; ++row)
            CHECK(city_quote(game.city,(Cell){-1,row},&quote) && city_purchase(game.city,quote));
        if (extra >= 126 && size.locations < 12) for (int x = 1; x <= 2; ++x)
            CHECK(city_quote(game.city,(Cell){x,-1},&quote) && city_purchase(game.city,quote));
    }
    int next_tree = 0;
    for (int i = 0; i < size.trees; ++i) {
        int kind = APPLE_TREE+i%TREE_TYPES;
        int j = i-(size.trees-extra);
        Cell c = j < 0 ? seven_site(&sites,kind) : (Cell){TOWN_SIZE+j%7,18+j/7};
        if (j >= 0 && size.locations >= 10) c = (Cell){(size.locations == 11 ? 20 : 19)+j%7,TOWN_SIZE+j/7};
        if (j >= 0 && size.locations >= 12) c = outer_tree(&next_tree,size.trees > 264);
        else if (j >= 42) {
            // Taper the west and north orchards to keep the outermost
            // crowns in view after the fractional camera pans.
            static const int first[] = {0,12,22,30,36,40};
            int column = 5, k = j%42;
            while (k < first[column]) --column;
            int along = 10+column+k-first[column];
            c = j < 84 ? (Cell){-1-column,along} : (Cell){along,-1-column};
        }
        if (j >= 0 && city_obstacle(game.city,c)) {
            CHECK(city_clear(game.city,c,0));
            d->outer_cleared = true;
        }
        if (paid) CHECK(city_begin_build(game.city,d,&game.town,(Object){kind,c.x,c.y},0));
        // Fix the pending yields to fill each fruit stack exactly.
        d->trees[i] = (FruitTree){kind,c.x,c.y,1,kind == APPLE_TREE ? 5 : 6};
    }
    CHECK(day_slots(d,FARM) == size.plots && day_slots(d,POTS) == size.pots && day_town(d,&game.town));
    for (int s = 0; s < STATION_COUNT; ++s)
        for (int i = 0; i < day_slots(d,s); ++i) {
            int slot = job_slot(s,i);
            CHECK((unsigned)slot < JOB_COUNT && job_station(slot) == (Station)s);
            if (s == FARM && i >= 132) CHECK(slot == 252+(i-132));
            else if (s == FARM && i >= 120) CHECK(slot == 234+(i-120));
            else if (s == FARM && i >= 108) CHECK(slot == 216+(i-108));
            else if (s == FARM && i >= 96) CHECK(slot == 198+(i-96));
            else if (s == FARM && i >= 84) CHECK(slot == 180+(i-84));
            else if (s == FARM && i >= 72) CHECK(slot == 162+(i-72));
            else if (s == FARM && i >= 60) CHECK(slot == 144+(i-60));
            if (s == POTS && i >= 66) CHECK(slot == 264+(i-66) && pot_lot(i) == 117+(i-66));
            else if (s == POTS && i >= 60) CHECK(slot == 246+(i-60) && pot_lot(i) == 111+(i-60));
            else if (s == POTS && i >= 54) CHECK(slot == 228+(i-54) && pot_lot(i) == 105+(i-54));
            else if (s == POTS && i >= 48) CHECK(slot == 210+(i-48) && pot_lot(i) == 99+(i-48));
            else if (s == POTS && i >= 42) CHECK(slot == 192+(i-42) && pot_lot(i) == 93+(i-42));
            else if (s == POTS && i >= 36) CHECK(slot == 174+(i-36) && pot_lot(i) == 87+(i-36));
            else if (s == POTS && i >= 30) CHECK(slot == 156+(i-30) && pot_lot(i) == 81+(i-30));
            CHECK(d->kitchen.jobs[slot].food == -1);
            d->kitchen.jobs[slot] = (Job){s == POTS && i >= 12 ? CUP_CORAL : foods[s],1};
        }
    day_elapsed(d,d->saved_at+86400*SIM_HZ);
    if (size.locations == 8) game.city = harvest_city(city,size.locations);
}

static void seven_town(City *city, SevenTown size)
{
    harvest_layout(city,size,false);
}

static void seven_limits(const City *city, SevenTown size)
{
    FirstDay *d = city->story;
    // Two apples per market order plus five per tree fill the last spaces.
    int orders = 2*size.locations+1;
    CHECK(city_slots(city,d,FRUIT) == orders);
    d->kitchen.stock[APPLE] = size.fruit-2*orders-5*(size.trees/TREE_TYPES);
    const struct { int food, capacity[6]; } limits[] = {
        {BURGER,{95,105,115,125,135,145}},{PATTY,{105,115,125,135,145,155}},{BUN,{130,145,160,175,190,205}},
        {CROUTONS,{200,224,248,272,296,320}},{BANANA_BREAD,{120,135,150,165,180,195}},
        {BANANA,{170,190,210,230,250,270}},{APPLE_JUICE,{75,85,95,105,115,125}},
        {KELP_SHAKE,{70,80,90,100,110,120}},{SEA_SALT,{250,285,320,355,390,425}},
        {BANANA_ICE,{260,295,330,365,400,435}},{BOUQUET,{250,285,320,355,390,425}},
        {CAPSIZE,{250,285,320,355,390,425}}
    };
    for (size_t i = 0; i < sizeof limits/sizeof *limits; ++i)
        CHECK(city_stock_limit(city,d,limits[i].food) == limits[i].capacity[size.locations-7]);
    int farm = 10*size.plots+10;
    for (int i = 0; i < FOOD_COUNT; ++i) {
        if (recipes[i].station == FARM) CHECK(city_stock_limit(city,d,i) == farm);
        if (recipes[i].station == POTS) CHECK(city_stock_limit(city,d,i) == size.flowers);
    }
    for (int i = 0; i < TREE_TYPES; ++i)
        CHECK(day_trees(d,APPLE_TREE+i) == size.trees/TREE_TYPES && city_stock_limit(city,d,tree_defs[i].food) == size.fruit);
    for (size_t i = 0; i < city->branch_count; ++i) CHECK(city_branch_jobs_valid(city,&city->branches[i]));
}

// Earn locations eight through twelve in a real city. Keep the civilian homes offscreen
// so only the sixteen Story rents compete with the production and clearing jobs.
static City *harvest_city(const City *layout, int locations)
{
    FirstDay *d = layout->story;
    CHECK(day_valid(d));
    City *city = city_import(d,44);
    CHECK(city && city_attach(city,d));
    d->kitchen.coins = locations >= 11 ? 1600000 : locations == 10 ? 1200000 : 1000000;
    int homes = 5+10*(locations-1), meals = 100*(locations-1);
    int columns = (homes+2)/3;
    for (int x = 4; x*DAY_EDGE < 54+2*columns; ++x) CHECK(old_sand(city,(Cell){x,0}));
    for (int y = 0; y < 9; ++y)
        for (int x = 54; x < 54+2*columns; ++x) {
            Cell c = {x,y};
            if (!city_obstacle(city,c)) continue;
            CHECK(city_clear(city,c,0));
            d->outer_cleared = true;
        }
    for (int i = 0; i < homes; ++i) {
        CHECK(city_house_buy(city,&game.town,(Cell){54+2*(i%columns),3*(i/columns)},1));
        city_houses_away(city,HOUSE_BUILD,false);
    }
    city_wishes_init(city);
    CivilianWish *wish = &city->homes[0].wish;
    wish->served = meals;
    wish->offer = meals+1;
    wish->previous = city->homes[0].favorite;
    CityProgress progress = city_progress(city);
    CHECK(city_wish_valid(d,&city->homes[0]) && progress.homes == (size_t)homes && progress.meals == (size_t)meals);
    for (int s = 0; s < STATION_COUNT; ++s)
        if (branch_slots(s)) CHECK(city_allowance(progress,s) == (uint64_t)locations);
    grower_limits(city,d,12*locations,24*locations,6*locations);
    if (locations >= 10) {
        const Cell land[] = {{4,1},{4,2},{4,3},{1,4},{2,4},{3,4},{-1,1},{-1,2},{1,-1},{2,-1}};
        for (int parcel = 0; parcel < (locations == 10 ? 3 : locations == 11 ? 6 : 10); ++parcel) {
            Cell at = land[parcel];
            CHECK(old_sand(city,at));
            for (int i = 0; i < CITY_CELLS; ++i) {
                Cell c = {at.x*DAY_EDGE+i%DAY_EDGE,at.y*DAY_EDGE+i/DAY_EDGE};
                if (city_obstacle(city,c)) CHECK(city_clear(city,c,0));
            }
        }
    }
    d->jelly = (locations-1)*6*(FREEZER_SLOT_PRICE+2*GIFT_SLOT_PRICE);
    for (size_t i = 0; i < layout->branch_count; ++i) {
        const CityBranch *b = layout->branches+i;
        int coins = d->kitchen.coins;
        CityId id = city_branch_buy(city,&game.town,b->station,b->number,b->at,0);
        CHECK(id && d->kitchen.coins == coins-branch_price(b->station));
        city_houses_away(city,branch_duration(b->station),false);
        if (!i) CHECK(city_branch_welcome(city,id));
        for (int j = branch_slots(b->station); j < b->slots; ++j) {
            if (b->station == FREEZER) CHECK(branch_add_freezer(city,id,j));
            else CHECK(branch_add_gift_slot(city,id,b->station,j));
        }
        CHECK(city->branches[i].slots == b->slots);
    }
    CHECK(!d->jelly && city_branch_count(city) == 8u*(locations-1));
    for (size_t i = 0; i < layout->branch_count; ++i)
        memcpy(city->branches[i].jobs,layout->branches[i].jobs,sizeof city->branches[i].jobs);
    CHECK(city_houses_valid(city,&game.town) && city_branches_valid(city,&game.town));
    CHECK(day_valid(d) && city_validate_layout(city,&game.town));
    return city;
}

static void street_position(int who, Vector2 p)
{
    Cell c = {(int)p.x,(int)p.y};
    CHECK(city_step_cost(game.city,c) == 1);
    game.walkers[who].cell = c;
    game.walkers[who].position = p;
}

// Tap a visible part of the wish through the live menu. Pickup bubbles have
// priority and may cover the middle of the cloud as the camera moves.
static void pin_from_street(Viewport window)
{
    Rectangle cloud = meal_cloud_box(&game,SPONGEBOB);
    for (int y = 8; y < cloud.height-6; y += 8)
        for (int x = 8; x < cloud.width-6; x += 8) {
            Action hit = pixel_hit(window,(Vector2){cloud.x+x,cloud.y+y});
            if (hit.type != ACT_RESIDENT || hit.value != SPONGEBOB) continue;
            editor_action(&game,hit);
            return;
        }
    CHECK(false);
}

static void turn_shops(int locations, bool turned)
{
    // Keep the four original mirrors. Turn every shop from number nine on, using
    // half turns for the rectangular sites so their footprints stay fixed.
    static const int mirror[] = {19,37,39,41};
    int count = 4+(locations > 8 ? (locations-8)*8 : 0);
    for (int i = 0; i < count; ++i) {
        CityBranch *b = &game.city->branches[i < 4 ? mirror[i] : 56+i-4];
        int kind = chain_kind(b->station);
        bool square = footprints[kind].w == footprints[kind].h;
        CHECK(catalog_flippable(kind) && (i < 4 ? square : b->number == 9+(i-4)/8));
        int facing = turned ? (square ? 1 : 2) : 0;
        if (locations >= 8) CHECK(city_branch_move(game.city,&game.town,b->id,b->at,facing));
        else b->facing = facing;
        CHECK(b->facing == facing);
    }
}

// Turn the shops in place with Flower Shop 6 at (28,33). The last two
// streets hid clearing stars when the menu nearly touched the right edge.
static void crowded_edges(Ui *ui, Viewport window, const Action *hits, Rectangle *boxes, int n)
{
    static const struct {
        Vector2 camera;
        float x;
        int popup;
        const char *turns;
    } streets[] = {
        {{40.61f,572.23f},28,993, "00000000" "03000000" "00002201" "01000200"
                                  "03003000" "03003300" "00000000" "00000000"},
        {{49.33f,577.2f},29,1012,"00033001" "00010000" "00013301" "00002000"
                                  "01001201" "00002101" "00000000" "00000000"},
        {{32.89f,570.73f},28.401f,1010,"01213101" "20000000" "22203300" "20220301"
                                       "03200200" "02013000" "20233101" "01011221"
                                       "30030210" "01302130"},
        {{34.49f,565.84f},28.427f,1009,"00213320" "02212000" "21230200" "01032300"
                                       "02221101" "03021101" "02232021" "20023201"
                                       "13000221" "03320010"}
    };
    for (size_t s = 0; s < sizeof streets/sizeof *streets; ++s) {
        if (s >= 2 && n < 868) break;
        story_deselect(&game);
        const char *turns = streets[s].turns;
        CHECK(strlen(turns) <= city_branch_count(game.city));
        for (size_t i = 0; turns[i]; ++i) {
            const CityBranch *b = city_branch(game.city,i);
            if (turns[i] != '0') CHECK(city_branch_move(game.city,&game.town,b->id,b->at,turns[i]-'0'));
        }
        CHECK(day_valid(&game.day) && city_branches_valid(game.city,&game.town));
        game.camera.center = streets[s].camera;
        game.discovery_ticks = 5*SIM_HZ;
        Cell c = {(int)streets[s].x,15};
        CHECK(city_step_cost(game.city,c) > 0);
        game.walkers[SPONGEBOB].cell = c;
        game.walkers[SPONGEBOB].position = (Vector2){streets[s].x,c.y};
        pin_from_street(window);
        CHECK(game.activity_open && game.activity_box.x == streets[s].popup);
        CHECK(pickup_targets(ui,boxes) == n);
        if (n >= 826) {
            Layout request = {0};
            gather_markers(&request,ui);
            CHECK(request.discovery && check_placement(&request,true) == n);
            PickupHud hud;
            CHECK(pickup_layout(ui,NULL,&hud) == n);
            if (s == 1) CHECK(hud.compact_discovery);
            Rectangle board = discovery_box(hud.compact_discovery);
            CHECK(pixel_hit(window,(Vector2){board.x+6,board.y+6}).type == ACT_BLOCK);
            CHECK(pixel_hit(window,(Vector2){board.x+board.width-6,board.y+board.height-6}).type == ACT_BLOCK);
            game.discovery = SEA_SIR_SALAD;
            CHECK(check_placement(&request,true) == n);
            CHECK(pixel_hit(window,(Vector2){640,554}).type == ACT_BLOCK);
            game.discovery = CROUTONS;
        }
        pinned_pickups(ui,window,hits,n);
        shop_labels(boxes,n);
        painted_pickups(boxes,hits,n);
        activity_rows(window);
        work_targets(ui,window,boxes,n);
        CHECK(pixel_hit(window,(Vector2){1180,624}).type == ACT_BUILD);
        CHECK(pixel_hit(window,(Vector2){1240,624}).type == ACT_BUILD);
        for (int i = 0; i < FIND_COUNT; ++i) {
            Action hit = pixel_hit(window,center(ground_find_box(&game,i)));
            CHECK(hit.type == ACT_CLAIM_FIND && hit.value == i);
        }
        for (size_t i = 0; turns[i]; ++i) {
            const CityBranch *b = city_branch(game.city,i);
            if (turns[i] != '0') CHECK(city_branch_move(game.city,&game.town,b->id,b->at,0));
        }
    }
    game.discovery_ticks = 0;
}

// Swap live addresses without changing the displayed geometry. A cached hit
// must follow the tree or pot at that cell, even before a view rebuild.
static void reordered_growers(Viewport window, const Action *hits, const Rectangle *boxes, SevenTown size)
{
    FirstDay *d = &game.day;
    int last = size.trees-TREE_TYPES, pot = pot_lot(size.pots-1);
    FruitTree first = d->trees[0];
    Cell origin = d->lots[FIRST_POT];
    CHECK(first.kind == d->trees[last].kind);
    d->trees[0] = d->trees[last];
    d->trees[last] = first;
    d->lots[FIRST_POT] = d->lots[pot];
    d->lots[pot] = origin;
    int checked = 0;
    for (int i = 0; i < size.targets; ++i) {
        Action old = hits[i];
        int end = old.type == ACT_HARVEST_TREE ? last : job_slot(POTS,size.pots-1);
        int start = old.type == ACT_HARVEST_TREE ? 0 : job_slot(POTS,0);
        if ((old.type != ACT_HARVEST_TREE && old.type != ACT_COLLECT) ||
            (old.value != start && old.value != end)) continue;
        Action live = pickup_hit(window,boxes,i);
        CHECK(live.type == old.type && live.value == (old.value == start ? end : start));
        ++checked;
    }
    CHECK(checked == 4);
    d->trees[last] = d->trees[0];
    d->trees[0] = first;
    d->lots[pot] = d->lots[FIRST_POT];
    d->lots[FIRST_POT] = origin;
}

// A pan leaves a strip too narrow for a column of pickups beside the menu.
// Keep the menu pinned and the last clearing star available through the fade.
typedef struct { int shop, x, y, facing; } ShopMove;

static void move_shops(const ShopMove *moves, int count, CityBranch *old)
{
    story_deselect(&game);
    for (int i = 0; i < count; ++i) {
        old[i] = game.city->branches[moves[i].shop];
        CHECK(city_branch_move(game.city,&game.town,old[i].id,(Cell){moves[i].x,moves[i].y},moves[i].facing));
    }
    CHECK(day_valid(&game.day) && city_validate_layout(game.city,&game.town));
    CHECK(city_branches_valid(game.city,&game.town));
}

static void restore_shops(const CityBranch *old, int count)
{
    story_deselect(&game);
    while (count--) CHECK(city_branch_move(game.city,&game.town,old[count].id,old[count].at,old[count].facing));
}

static void panned_menu(Ui *ui, Viewport window, const Action *hits, Rectangle *boxes, SevenTown size)
{
    static const ShopMove moves[] = {
        {3,21,25,3},{7,19,22,1},{12,15,15,1},{19,15,21,1},{20,21,32,2},
        {29,23,13,3},{33,21,22,1},{35,18,7,3},{39,13,20,1},{47,19,20,1}
    };
    enum { MOVES = sizeof moves/sizeof *moves };
    CityBranch old[MOVES];
    move_shops(moves,MOVES,old);
    game.camera.center = (Vector2){-202.875f,581.375f};
    game.discovery_ticks = 5*SIM_HZ;
    street_position(SPONGEBOB,(Vector2){18,12});
    pin_from_street(window);
    Rectangle menu = game.activity_box;
    story_pan(&game.camera,(Vector2){-192,0});
    CHECK(game.activity_open && game.camera.center.x == 37.125f);
    for (int banner = 1; banner >= 0; --banner) {
        CHECK(pickup_targets(ui,boxes) == size.targets);
        pinned_pickups(ui,window,hits,size.targets);
        shop_labels(boxes,size.targets);
        painted_pickups(boxes,hits,size.targets);
        activity_rows(window);
        work_targets(ui,window,boxes,size.targets);
        CHECK(!memcmp(&menu,&game.activity_box,sizeof menu));
        game.discovery_ticks = 0;
    }
    restore_shops(old,MOVES);
}

// The menu stays where it was opened while the street moves on below it. With
// these shops moved and the notice up, full spacing leaves up to six clearing
// stars out.
static void panned_harvest(Ui *ui, Viewport window, const Action *hits, Rectangle *boxes, int n)
{
    static const ShopMove moves[] = {
        {15,28,14,0},{21,16,10,0},{68,32,37,0},{69,40,16,1},{70,39,13,2},{76,42,27,3},{78,42,23,0},
        {52,39,29,2},{65,37,18,1},{1,7,22,1},{4,12,22,2},{5,15,28,1},{7,19,22,1},{12,15,15,3},
        {13,21,7,3},{17,27,20,1},{19,15,21,1},{23,21,20,1},{25,16,25,1},{28,24,25,1},{31,24,17,1},
        {36,30,20,1},{37,10,15,1},{41,21,28,1},{45,10,17,1},{47,19,20,1},{53,2,16,1},{55,6,15,1},
        {67,36,25,1},{77,27,36,1},{85,18,-4,2}
    };
    enum { MOVES = sizeof moves/sizeof *moves };
    CityBranch old[MOVES];
    move_shops(moves,MOVES,old);
    game.camera.center = (Vector2){-269,560};
    game.discovery_ticks = 5*SIM_HZ;
    street_position(SPONGEBOB,(Vector2){23,19});
    pin_from_street(window);
    CHECK(game.activity_open && game.activity_box.x == 1011);
    const Vector2 streets[] = {{39,571},{35.5f,571},{33,569.5f},{38,574}};
    for (size_t s = 0; s < sizeof streets/sizeof *streets; ++s) {
        game.camera.center = streets[s];
        pinned_pickups(ui,window,hits,n);
        // The view may cut off a sign after a pan.
        check_labels(boxes,pickup_targets(ui,boxes),false);
    }
    for (int i = 0; i < 32; ++i) {
        story_pan(&game.camera,(Vector2){i/8%2 ? 2 : -2,i%4 ? 0 : 1});
        CHECK(pickup_targets(ui,NULL) == n);
    }
    // This view has room for exactly 834 rewards. Don't close up too early.
    game.camera.center = streets[0];
    int plots = day_slots(&game.day,FARM), kept = plots-(n-834);
    for (int i = kept; i < plots; ++i) game.day.kitchen.jobs[job_slot(FARM,i)].ticks = 1;
    int ripe = pickup_targets(ui,boxes);
    CHECK(ripe == 834);
    for (int i = 0; i < ripe; ++i) CHECK(boxes[i].width/2-2 == 10);
    for (int i = kept; i < plots; ++i) game.day.kitchen.jobs[job_slot(FARM,i)].ticks = 0;
    game.discovery_ticks = 0;
    restore_shops(old,MOVES);
}

// Use a disposable copy so the new houses don't spend the harvest's coins.
// Adjacent countdowns share part of their trim at minimum zoom.
static void holiday_sites(Ui *ui, Viewport window, const Action *hits, int n)
{
    static Game saved;
    saved = game;
    const char *path = "pantry-sites.town";
    City *copy = NULL;
    CHECK(city_slot_save(game.city,path) && city_slot_load(&copy,path,0) && !remove(path));
    game.city = copy;
    CHECK(city_attach(copy,&game.day));
    game.day.work[PATRICK] = (IndoorJob){0};
    game.day.visits[PATRICK] = 0;
    CHECK(season_task_start(&game.day,16)); // Patrick spreads holiday spirit outside.
    street_position(PATRICK,(Vector2){20,19});
    CityId a = city_house_buy(copy,&game.town,(Cell){3,28},0);
    CityId b = city_house_buy(copy,&game.town,(Cell){1,28},2);
    CHECK(a && b && city_slot_save(copy,path) && !remove(path));
    game.camera.zoom = ZOOM_MIN;
    game.camera.center.x -= 140;
    game.discovery_ticks = 5*SIM_HZ;
    street_position(SPONGEBOB,(Vector2){18,15});
    pin_from_street(window);
    pinned_pickups(ui,window,hits,n);
    CHECK(button(ACT_SEASON,PATRICK)); // Even if the timer had to use the overflow strip.
    Rectangle signs[TOWN_WORK_LIMIT];
    CHECK(construction_signs(&game,&art,signs) == 2);
    for (int i = 0; i < 2; ++i) {
        CHECK(pixel_hit(window,center(signs[i])).type == ACT_NONE);
        bool fish;
        CHECK(pick_house(&game,&art,game.pointer,&fish) == (i ? b : a) && !fish);
    }
    city_free(copy);
    game = saved;
}

// The same harvest in the middle of an event: a full launcher adds a bubble, and
// the event's button takes a piece of the street.
static void holiday_harvest(Ui *ui, Viewport window, const Action *hits, Rectangle *boxes, int n)
{
    FirstDay *d = &game.day, before = *d;
    // Only the top of it reaches into the view, like the homes of the last residents.
    Cell yard = {-1,-1};
    for (int sum = 64; sum < 68 && yard.x < 0; ++sum)
        for (int x = 28; x <= 40; ++x) {
            Object o = {BOTTLE_SHOOTER,x,sum-x};
            if (city_check_story(game.city,&game.town,o,-1,0) == PLACE_OK) yard = (Cell){o.x,o.y};
        }
    CHECK(yard.x >= 0);
    d->season = (Season){.id=SEASON_WINTER,.opened=20261201,.goal=16,.told=1,.count=1066,
                         .placed=1,.x=yard.x,.y=yard.y,.loaded=8};
    CHECK(day_valid(d) && day_town(d,&game.town) && city_sync_story(game.city,&game.town));
    story_deselect(&game);
    game.camera.center = project(18.75f,17.25f);
    Action winter[PICKUP_CAPACITY];
    for (int banner = 1; banner >= 0; --banner) {
        game.discovery_ticks = banner ? 5*SIM_HZ : 0;
        for (int menu = 0; menu < 2; ++menu) {
            if (menu) pin_from_street(window);
            CHECK(game.activity_open == (menu == 1) && pickup_targets(ui,boxes) == n+1);
            check_toast(ui,boxes,n+1);
            int launcher = -1;
            for (int i = 0, k = 0; i <= n; ++i) {
                Action hit = pickup_hit(window,boxes,i);
                winter[i] = hit;
                CHECK(!CheckCollisionCircleRec(center(boxes[i]),boxes[i].width/2,season_button_box()));
                if (hit.type == ACT_SEASON_LAUNCH) {
                    CHECK(launcher < 0);
                    launcher = i;
                    continue;
                }
                CHECK(hit.type == hits[k].type && hit.value == hits[k].value);
                ++k;
            }
            CHECK(launcher >= 0);
            Rectangle b = season_button_box();
            CHECK(pixel_hit(window,(Vector2){b.x+b.width/2,b.y+44}).type == ACT_SEASON);
            story_deselect(&game);
        }
    }
    holiday_sites(ui,window,winter,n+1);
    *d = before;
    CHECK(day_town(d,&game.town) && city_sync_story(game.city,&game.town));
}

static void seven_layouts(Ui *ui, Viewport window, Action *hits, Rectangle *boxes, SevenTown size)
{
    FirstDay *d = &game.day;
    Kitchen before = d->kitchen;
    d->kitchen.stock[SEA_FLOWER] = d->kitchen.stock[CUP_CORAL] = size.flowers;
    d->kitchen.stock[FOOD_LIME] = size.fruit;
    for (int i = 0; i < UI_COUNT; ++i) art.ui[i].id = i+1;
    for (int i = 0; i < FOOD_COUNT; ++i) art.food[i].id = UI_COUNT+i+1;
    game.discovery = CROUTONS;
    ready_workers();
    // Both sides of the banner, then a fractional pan with four mirrored
    // signs. At seven locations the last pose leaves only 529 whole-unit positions.
    struct { Vector2 camera, actor; } poses[] = {
        {project(18.75f,17.25f),{24.75f,11.25f}},
        {project(18.75f,17.25f),{18.75f,17.25f}},
        {{35.625f,575.25f},{24.625f,11.375f}}
    };
    if (size.locations >= 8) {
        poses[0].actor = poses[2].actor = (Vector2){18,15};
        poses[1].actor = (Vector2){18,19};
        for (int i = 0; i < WORKERS; ++i) street_position(workers[i],(Vector2){11+3*i,19});
        // After reload Neptune can stand over the driftwood. Keep the
        // ground-find check independent of the moving resident hit boxes.
        if (size.locations >= 9) street_position(NEPTUNE,(Vector2){18,11});
    } else {
        game.walkers[SPONGEBOB].position = poses[0].actor;
        editor_action(&game,(Action){ACT_RESIDENT,SPONGEBOB});
    }
    for (size_t s = 0; s < sizeof poses/sizeof *poses; ++s) {
        game.camera.center = poses[s].camera;
        if (size.locations >= 8) street_position(SPONGEBOB,poses[s].actor);
        else game.walkers[SPONGEBOB].position = poses[s].actor;
        if (s == 2) turn_shops(size.locations,true);
        game.discovery_ticks = 5*SIM_HZ;
        game.activity_open = false;
        if (size.locations >= 8) CHECK(day_valid(d) && city_branches_valid(game.city,&game.town));
        CHECK(pickup_targets(ui,NULL) == size.targets);
        if (size.locations >= 8) pin_from_street(window);
        else pin_activity_popup(&game);
        CHECK(game.activity_open && (s == 1 ? game.activity_box.x < 200 :
                                     game.activity_box.x >= (size.locations >= 8 ? 893 : 980)));
        for (int banner = 1; banner >= 0; --banner) {
            int n = pickup_targets(ui,boxes);
            if (n != size.targets) fprintf(stderr,"%d locations: %d of %d with popup x=%.0f, banner %d\n",
                                           size.locations,n,size.targets,game.activity_box.x,banner);
            CHECK(n == size.targets);
            float text = check_toast(ui,boxes,n);
            if (size.targets <= 752) CHECK(text == 700);
            if (size.targets >= 794 && !s && banner) {
                CHECK(text < 700);
                // Changing the message or its opacity must leave the entire
                // click map and the drawing width unchanged on a cache hit.
                Rectangle again[PICKUP_CAPACITY];
                float held = game.message_time;
                int following = game.following;
                game.following = SPONGEBOB+1;
                game.message_time = 0;
                CHECK(pixel_hit(window,(Vector2){640,view_bounds().y+130}).type == ACT_CLOSE);
                CHECK(pickup_targets(ui,again) == n && check_toast(ui,again,n) == text);
                CHECK(!memcmp(boxes,again,n*sizeof *boxes));
                game.following = following;
                game.message_time = held;
            }
            if (!s && banner) {
                placement_checks = 0;
                for (int i = 0; i < n; ++i) {
                    Action hit = pickup_hit(window,boxes,i);
                    if (size.locations >= 9) CHECK(hit.type == hits[i].type && hit.value == hits[i].value);
                    hits[i] = hit;
                    for (int j = 0; j < i; ++j)
                        CHECK(hits[i].type != hits[j].type || hits[i].value != hits[j].value);
                }
                reordered_growers(window,hits,boxes,size);
                CHECK(!placement_checks);
            } else pinned_pickups(ui,window,hits,n);
            shop_labels(boxes,n);
            painted_pickups(boxes,hits,n);
            activity_rows(window);
            work_targets(ui,window,boxes,n);
            if (!s && banner) {
                d->work[DAVE] = (IndoorJob){WORK_OUTSIDE,120*SIM_HZ};
                work_targets(ui,window,boxes,n);
                d->work[DAVE] = (IndoorJob){WORK_READY,0};
            }
            if (banner) CHECK(pixel_hit(window,(Vector2){640,554}).type == ACT_BLOCK);
            for (int i = 0; i < FIND_COUNT; ++i) {
                Action hit = pixel_hit(window,center(ground_find_box(&game,i)));
                CHECK(hit.type == ACT_CLAIM_FIND && hit.value == i);
            }
            game.discovery_ticks = 0;
        }
    }
    turn_shops(size.locations,false);
    if (size.locations >= 8) {
        // Moving this shop exposes more numbers around the right menu.
        // At (28,15) the wider, two-digit reservations hid six stars.
        const CityBranch *b = city_numbered(game.city,FLORIST,6);
        CHECK(b);
        CityId id = b->id;
        Cell previous = b->at;
        CHECK(city_branch_move(game.city,&game.town,id,(Cell){28,33},0));
        CHECK(city_validate_layout(game.city,&game.town) && city_branches_valid(game.city,&game.town));
        story_deselect(&game);
        game.camera.center = poses[0].camera;
        game.discovery_ticks = 5*SIM_HZ;
        // The shop left this tile as walkable ground, off the paved street.
        Cell ground = {28,15};
        CHECK(city_step_cost(game.city,ground) == 3);
        game.walkers[SPONGEBOB].cell = ground;
        game.walkers[SPONGEBOB].position = (Vector2){ground.x,ground.y};
        pin_from_street(window);
        CHECK(game.activity_open && game.activity_box.x == 987);
        int n = pickup_targets(ui,boxes);
        if (n != size.targets) fprintf(stderr,"%d locations: %d of %d after moving Flower Shop 6, popup x=%.0f\n",
                                       size.locations,n,size.targets,game.activity_box.x);
        CHECK(n == size.targets);
        if (size.locations >= 9) {
            int above = 0;
            for (int i = 0; i < n; ++i) above += center(boxes[i]).y < view_bounds().y+27;
            CHECK(above > 0);
        }
        pinned_pickups(ui,window,hits,size.targets);
        shop_labels(boxes,size.targets);
        painted_pickups(boxes,hits,size.targets);
        activity_rows(window);
        work_targets(ui,window,boxes,size.targets);
        game.discovery_ticks = 0;
        if (size.locations >= 9) {
            // Repeat after the banner fades and leave this shop at its
            // new address for the second complete collection.
            pinned_pickups(ui,window,hits,size.targets);
            activity_rows(window);
            if (size.plots >= 108) crowded_edges(ui,window,hits,boxes,size.targets);
            if (size.targets >= 900) panned_harvest(ui,window,hits,boxes,size.targets);
        } else CHECK(city_branch_move(game.city,&game.town,id,previous,0));
    }
    if (size.targets == 646) panned_menu(ui,window,hits,boxes,size);
    if (size.homes) holiday_harvest(ui,window,hits,boxes,size.targets);
    for (int i = 0; i < WORKERS; ++i) d->work[workers[i]] = (IndoorJob){0};
    d->kitchen = before;
    story_deselect(&game);
    game.camera.center = poses[0].camera;
    CHECK(pickup_targets(ui,boxes) == size.targets);
}

static void seven_rewards(Ui *ui, const Action *hits, const Rectangle *boxes, SevenTown size)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    int stock[FOOD_COUNT];
    memcpy(stock,k->stock,sizeof stock);
    int plots = 0, pots = 0, jobs = 0, branches = 0, index = 0, local = 0;
    int trees = 0, clears = 0, rents = 0, rent_xp = 0, rent_coins = 0;
    for (int i = 0; i < size.targets; ++i) {
        Action h = hits[i];
        int v = h.value, food = -1, who = -1;
        Payout expected = {0};
        const Job *job = NULL;
        if (h.type == ACT_COLLECT) {
            CHECK((unsigned)v < JOB_COUNT);
            job = &k->jobs[v];
            ++jobs;
            if (job_station(v) == FARM) {
                CHECK(plots < size.plots && v == job_slot(FARM,plots));
                Cell c = plots < START_PLOTS ? d->opening[DAY_OPENING-START_PLOTS+plots] :
                                             d->extra_plots[plots-START_PLOTS];
                int garden = town_at(&game.town,footprints,c);
                CHECK(garden >= 0 && game.town.objects[garden].kind == GARDEN && garden_number(&game,garden) == plots+1);
                ++plots;
            } else if (job_station(v) == POTS) {
                CHECK(pots < size.pots && v == job_slot(POTS,pots));
                CHECK(pot_number(&game,day_lot_index(d,pot_lot(pots))) == pots+1);
                ++pots;
            }
        } else if (h.type == ACT_BRANCH_PICKUP) {
            const CityBranch *b = city_branch(game.city,index);
            CHECK(b && b->number == 2+index/8 && v == 7*index+local);
            job = &b->jobs[local];
            if (!local) {
                // A ready batch outranks vacancies at all earlier locations.
                int seconds;
                Action target = ui_producer_target(&game,job->food,&seconds);
                CHECK(!seconds && target.type == ACT_BRANCH_FIND && target.value == index);
                CHECK(city_suggest_branch(game.city,job->food) == b);
            }
            if (++local == b->slots) {
                ++index;
                local = 0;
            }
            ++branches;
        } else if (h.type == ACT_HARVEST_TREE) {
            CHECK(v == trees++ && v < size.trees && !d->trees[v].ticks);
            food = tree_defs[v%TREE_TYPES].food;
            stock[food] += d->trees[v].yield;
            expected.xp = 1;
        } else if (h.type == ACT_CLEAR_JOB) {
            CHECK(v == clears++ && v < 16 && !d->clearing[v].ticks);
            // Predict the seeded jelly roll without consuming the live star.
            FirstDay preview = *d;
            CHECK(day_collect_clearing(&preview,v,&expected));
            CHECK(expected.xp == day_clear_offer(d,d->clearing[v].kind).xp && !expected.coins);
        } else {
            CHECK(h.type == ACT_RENT || h.type == ACT_POLICE_RENT);
            who = h.type == ACT_RENT ? day_tenant(v) : v;
            FirstDay preview = *d;
            CHECK(day_rent_left(d,who) == 0 && day_take_rent(&preview,who));
            expected.coins = preview.kitchen.coins-k->coins;
            expected.xp = preview.kitchen.xp-k->xp;
            ++rents;
        }
        if (job) {
            CHECK((unsigned)job->food < FOOD_COUNT && !job->ticks);
            food = job->food;
            stock[food] += recipes[food].yield;
            expected.xp = recipes[food].xp;
        }
        game.pointer = center(boxes[i]);
        int coins = k->coins, start = k->xp, jelly = d->jelly;
        editor_action(&game,h);
        CHECK(game.pickups.count == i+1);
        PickupBurst b = game.pickups.bursts[i];
        CHECK(b.food == food && b.xp == k->xp-start && b.coins == k->coins-coins && b.jelly == d->jelly-jelly);
        CHECK(b.xp == expected.xp && b.coins == expected.coins && b.jelly == expected.jelly);
        CHECK(b.xp > 0);
        if (h.type == ACT_RENT || h.type == ACT_POLICE_RENT) {
            CHECK(b.coins > 0 && day_rent_left(d,who) > 0);
            rent_xp += b.xp;
            rent_coins += b.coins;
        }
        if (job) CHECK(job->food == -1);
        if (h.type == ACT_CLEAR_JOB) CHECK(!d->clearing[v].kind);
        if (h.type == ACT_HARVEST_TREE) CHECK(d->trees[v].ticks == tree_defs[v%TREE_TYPES].seconds*SIM_HZ);
        CHECK(!memcmp(k->stock,stock,sizeof stock));
    }
    CHECK(jobs == size.jobs && plots == size.plots && pots == size.pots && !local);
    CHECK(branches == 32*(size.locations-1) && index == 8*(size.locations-1));
    CHECK(trees == size.trees && clears == 16 && rents == (size.homes ? 21 : 16));
    CHECK(rent_xp == (size.homes ? 179 : 150) && rent_coins == (size.homes ? 1455 : 1165));
    CHECK(stock[SEA_FLOWER] == 12 && stock[CUP_CORAL] == size.pots-12);
    CHECK(stock[BOUQUET] == 7*size.locations && stock[CAPSIZE] == 7*size.locations && !pickup_targets(ui,NULL));
    for (int i = 0; i < TREE_TYPES; ++i) CHECK(stock[tree_defs[i].food] == size.fruit);
}

// Collect the original layout, then resume its saved ready state for the
// street turns and move. Both collections must pay exactly the same rewards.
static void replay_harvest(Ui *ui, Viewport window, Action *hits, Rectangle *boxes, SevenTown size)
{
    const char *path = "pantry-harvest.town";
    CHECK(city_slot_save(game.city,path));
    FILE *file = fopen(path,"rb");
    char magic[4];
    CHECK(file && fread(magic,1,sizeof magic,file) == sizeof magic);
    const char *version = size.plots == 144 ? "BBCf" : size.locations == 12 ? "BBCe" :
                          size.plots == 132 ? "BBCd" : size.locations == 11 ? "BBCc" :
                          size.plots == 120 ? "BBCb" : size.locations == 10 ? "BBCa" :
                          size.plots == 108 ? "BBCZ" : "BBCY";
    CHECK(!fclose(file) && !memcmp(magic,version,4));
    City *saved = NULL;
    CHECK(city_slot_load(&saved,path,0) && !remove(path));
    CityProgress progress = city_progress(saved);
    size_t tiers = size.locations-1;
    CHECK(progress.homes == 5+10*tiers && progress.meals == 100*tiers && city_branch_count(saved) == 8*tiers);
    CHECK(!memcmp(&city_story(saved)->kitchen,&game.day.kitchen,sizeof game.day.kitchen));
    for (size_t i = 0; i < 8*tiers; ++i) {
        const CityBranch *before = city_branch(game.city,i), *after = city_branch(saved,i);
        CHECK(before->id == after->id && before->number == after->number && before->station == after->station);
        CHECK(before->at.x == after->at.x && before->at.y == after->at.y && before->slots == after->slots);
        CHECK(!memcmp(before->jobs,after->jobs,sizeof before->jobs));
    }
    CHECK(pickup_targets(ui,boxes) == size.targets);
    shop_labels(boxes,size.targets);
    for (int i = 0; i < size.targets; ++i) hits[i] = pickup_hit(window,boxes,i);
    int xp = game.day.kitchen.xp;
    seven_rewards(ui,hits,boxes,size);
    CHECK(game.day.kitchen.xp == xp+size.xp && day_valid(&game.day) && city_branches_valid(game.city,&game.town));
    city_free(game.city);
    TownCamera camera = game.camera;
    game_init(&game);
    game.mode = STORY;
    game.camera = camera;
    game.city = saved;
    CHECK(city_attach(saved,&game.day) && day_town(&game.day,&game.town));
    CHECK(day_valid(&game.day) && city_validate_layout(saved,&game.town) && city_houses_valid(saved,&game.town));
    story_neighbors(&game);
    CHECK(game.day.kitchen.xp == xp && !game.pickups.count && pickup_targets(ui,NULL) == size.targets);
}

// Keep each home, plot, pot and tree in place unless a moved shop needs its tile.
static Cell resite(Town *sites, int kind, Cell at)
{
    Object o = {kind,at.x,at.y};
    if (day_check(&game.day,sites,o,-1) != PLACE_OK) return seven_site(sites,kind);
    CHECK(town_place(sites,footprints,o,-1));
    return at;
}

// Two earlier arrangements left 527 of 530 and 556 of 572 rewards exposed
// with both the menu and the discovery banner open. Check the original
// actions, including each of the sixteen clearing stars, at physical pixels.
static void turned_signs(Ui *ui, Viewport window, const Action *hits, int n)
{
    static const struct { int branch, x, y, facing; } turns[] = {
        {3,18,33,1},{6,19,6,0},{11,26,17,1},{12,15,15,2},{17,27,20,3},{19,15,21,3},{21,16,12,1},{23,21,20,1},
        {25,16,25,3},{28,24,25,1},{29,23,13,1},{35,21,25,0},{37,10,15,1},{39,13,20,1},{47,19,20,1}
    };
    static const struct { int x,y,facing; } moved[] = {
        {25,12,2},{21,25,3},{30,16,0},{26,17,2},{15,15,1},{16,28,0},{16,30,0},{22,20,0},
        {18,28,2},{15,21,1},{24,8,0},{7,22,0},{30,20,3},{23,13,3},{18,33,2},{16,13,0},
        {13,31,0},{19,10,2},{4,18,2},{7,18,1},{27,23,2},{20,20,2},{28,14,1},{19,23,0},
        {19,1,0},{21,30,3},{24,21,2},{18,25,2},{12,22,2},{13,20,3},{10,22,0},{10,15,0},
        {4,22,2},{21,22,3},{15,24,2},{18,7,3},{24,25,3},{10,17,3},{22,9,2},{24,17,0},
        {9,26,2},{33,19,3},{22,0,1},{12,26,0},{21,33,0},{21,7,0},{27,20,2},{16,10,1}
    };
    enum { SHOPS = sizeof moved/sizeof *moved };
    static Game saved;
    CityBranch old[SHOPS], *shops = game.city->branches;
    FirstDay *d = &game.day;
    CHECK(city_branch_count(game.city) == SHOPS && (n == 530 || n == 572));
    saved = game;
    memcpy(old,shops,sizeof old);
    if (n == 530) {
        for (size_t i = 0; i < sizeof turns/sizeof *turns; ++i) {
            CityBranch *b = &shops[turns[i].branch];
            b->at = (Cell){turns[i].x,turns[i].y};
            b->facing = turns[i].facing;
        }
        d->finds.item[FIND_WOOD].tile = 1+18*TOWN_SIZE+22;
    } else {
        for (int i = 0; i < SHOPS; ++i) {
            shops[i].at = (Cell){moved[i].x,moved[i].y};
            shops[i].facing = moved[i].facing;
        }
        d->lots[MARKET_LOT] = (Cell){28,27};
        d->finds.item[FIND_CHEST].tile = 596;
        d->finds.item[FIND_WOOD].tile = 665;
        memset(d->clearing,0,sizeof d->clearing);
    }
    CHECK(finds_valid(d));
    Town sites = game.town;
    for (int i = sites.count-1; i >= DAY_OPENING; --i) CHECK(town_remove(&sites,i));
    for (int i = 0; i < SHOPS; ++i) {
        Object o = branch_object(&shops[i]);
        CHECK(day_check_facing(d,&sites,o,-1,shops[i].facing) == PLACE_OK);
        CHECK(town_place_facing(&sites,footprints,o,-1,shops[i].facing));
    }
    for (int lot = 0; lot < LOT_COUNT; ++lot) {
        if (!day_placed(d,lot) || !branch_slots(building_station(lot_kinds[lot]))) continue;
        Cell at = resite(&sites,lot_kinds[lot],d->lots[lot]);
        CHECK(at.x == d->lots[lot].x && at.y == d->lots[lot].y);
    }
    if (n == 572) {
        game.town = sites;
        int count = 0;
        for (int y = 0; y < TOWN_SIZE && count < CLEAR_JOB_COUNT; ++y)
            for (int x = 0; x < TOWN_SIZE && count < CLEAR_JOB_COUNT; ++x) {
                Cell c = {x,y};
                SceneryHit piece;
                if (!in_view(cell_screen(game.camera,x,y)) || town_at(&sites,footprints,c) >= 0 ||
                    day_find_at(d,c) >= 0 || !scenery_piece(&game,&art,c,0,&piece)) continue;
                d->clearing[count++] = (ClearingJob){c,0,piece.kind,0};
            }
        CHECK(count == CLEAR_JOB_COUNT);
    }
    for (int lot = 0; lot < LOT_COUNT; ++lot)
        if (day_placed(d,lot) && !branch_slots(building_station(lot_kinds[lot])))
            d->lots[lot] = resite(&sites,lot_kinds[lot],d->lots[lot]);
    for (int i = 0; i < day_slots(d,FARM)-START_PLOTS; ++i)
        d->extra_plots[i] = resite(&sites,GARDEN,d->extra_plots[i]);
    for (int i = 0; i < day_trees(d,-1); ++i) {
        FruitTree *t = &d->trees[i];
        Cell at = resite(&sites,t->kind,(Cell){t->x,t->y});
        t->x = at.x;
        t->y = at.y;
    }
    for (int i = 0; i < FIND_COUNT; ++i)
        CHECK(town_at(&sites,footprints,find_cell(&d->finds.item[i])) < 0);
    CHECK(day_town(d,&game.town));
    ready_workers();
    editor_action(&game,(Action){ACT_RESIDENT,SPONGEBOB});
    game.camera.center = n == 530 ? project(18.245f,17.185f) : project(18.44f,17.43f);
    game.walkers[SPONGEBOB].position = n == 530 ? (Vector2){21.005f,7.785f} : (Vector2){18.68f,5.53f};
    game.discovery_ticks = 5*SIM_HZ;
    game.activity_open = false;
    CHECK(pickup_targets(ui,NULL) == n);
    pin_activity_popup(&game);
    CHECK(game.activity_open && (n != 530 || game.activity_box.x == 1004));
    Rectangle boxes[PICKUP_CAPACITY];
    CHECK(pickup_targets(ui,boxes) == n);
    pinned_pickups(ui,window,hits,n);
    shop_labels(boxes,n);
    activity_rows(window);
    for (int i = 0; i < FIND_COUNT; ++i) {
        Action hit = pixel_hit(window,center(ground_find_box(&game,i)));
        CHECK(hit.type == ACT_CLAIM_FIND && hit.value == i);
    }
    memcpy(shops,old,sizeof old);
    game = saved;
}

// With these two finds and the last menu row, the first eight sweeps left
// the sixteenth clearing star off the map. Exercise the expanded margins.
static void sand_pickups(void)
{
    const SevenTown size = {8,84,42,168,180,604,252,450,3741,false};
    game_init(&game);
    game.mode = STORY;
    game.camera = (TownCamera){project(18.75f,17.25f),ZOOM_MIN+1};
    Viewport window = viewport_fit(640,360);
    CityBranch shops[BRANCH_SITE_COUNT] = {0};
    City layout = {.story=&game.day,.attached=true,.branches=shops,.branch_capacity=BRANCH_SITE_COUNT};
    game.city = &layout;
    harvest_layout(&layout,size,true);
    story_neighbors(&game);
    seven_limits(game.city,size);
    city_houses_away(game.city,86400*SIM_HZ,false);
    CHECK(day_valid(&game.day) && city_validate_layout(game.city,&game.town));
    CHECK(city_step_cost(game.city,(Cell){18,11}) == 1);
    for (size_t i = 0; i < sizeof sand_walk/sizeof *sand_walk; ++i)
        CHECK(city_step_cost(game.city,sand_walk[i]) == 3);
    game.walkers[SPONGEBOB].cell = (Cell){18,5};
    game.walkers[SPONGEBOB].position = (Vector2){18,5};
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle boxes[PICKUP_CAPACITY];
    Action hits[PICKUP_CAPACITY];
    CHECK(pickup_targets(&ui,boxes) == size.targets);
    for (int i = 0; i < size.targets; ++i) hits[i] = pickup_hit(window,boxes,i);
    game.discovery = CROUTONS;
    game.discovery_ticks = 5*SIM_HZ;
    pin_from_street(window);
    CHECK(game.activity_open && game.activity_box.x == 987);
    CHECK(pickup_targets(&ui,boxes) == size.targets);
    pinned_pickups(&ui,window,hits,size.targets);
    shop_labels(boxes,size.targets);
    activity_rows(window);
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        Action h = hits[size.targets-CLEAR_JOB_COUNT+i];
        CHECK(h.type == ACT_CLEAR_JOB && h.value == i);
    }
    city_free(game.city);
    game.city = NULL;
    memset(&art,0,sizeof art);
}

static void seven_pickups(SevenTown size)
{
    game_init(&game);
    game.mode = STORY;
    game.camera = (TownCamera){project(18.75f,17.25f),ZOOM_MIN+1};
    Viewport window = viewport_fit(640,360);
    CityBranch shops[BRANCH_SITE_COUNT] = {0};
    City city = {.story=&game.day,.attached=true,.branches=shops,.branch_capacity=BRANCH_SITE_COUNT};
    game.city = &city;
    seven_town(&city,size);
    if (size.locations >= 8) story_neighbors(&game);
    seven_limits(game.city,size);
    city_houses_away(game.city,86400*SIM_HZ,false);
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle boxes[PICKUP_CAPACITY];
    Action hits[PICKUP_CAPACITY];
    if (size.locations >= 9) replay_harvest(&ui,window,hits,boxes,size);
    seven_layouts(&ui,window,hits,boxes,size);
    if (size.locations == 7) turned_signs(&ui,window,hits,size.targets);

    // The map encodes the branch index and local job. The full panel uses
    // a different address: the last perfume builder and Story slot.
    int last = size.targets-16-size.trees-1;
    int code = 56*(size.locations-1)-1;
    int builder = branch_target(PERFUMERY,size.locations);
    int maximum = 5+35*size.locations;
    const CityBranch *shop = city_numbered(game.city,PERFUMERY,size.locations);
    CHECK(hits[last].type == ACT_BRANCH_PICKUP && hits[last].value == code);
    CHECK(shop && shop == city_branch(game.city,code/BRANCH_JOB_COUNT) && builder == LOT_COUNT+8*(size.locations-1));
    game.drag_food = BURGER;
    CHECK(pixel_hit(window,center(boxes[last])).type != ACT_BRANCH_PICKUP);
    editor_action(&game,hits[last]);
    CHECK(shop->jobs[6].food == CAPSIZE && !game.pickups.count && game.panel == NO_PANEL);
    game.drag_food = -1;
    Kitchen *k = &game.day.kitchen;
    int xp = k->xp;
    k->stock[CAPSIZE] = maximum;
    Action hit = pickup_hit(window,boxes,last);
    CHECK(hit.type == ACT_BRANCH_PICKUP && hit.value == code);
    editor_action(&game,hit);
    CHECK(game.panel == FULL_PANEL && game.branch_selected == shop->id && game.full_food == CAPSIZE);
    CHECK(game.full_slot == builder*JOB_COUNT+job_slot(PERFUMERY,6));
    CHECK(game.full_slot == (LOT_COUNT+8*(size.locations-1))*JOB_COUNT+71 && game.full_return == NO_PANEL);
    CHECK(pixel_hit(window,center(boxes[last])).type == ACT_BLOCK);
    CHECK(button(ACT_DISCARD_BATCH,game.full_slot));
    click(ACT_CLOSE,0);
    CHECK(shop->jobs[6].food == CAPSIZE && k->stock[CAPSIZE] == maximum && k->xp == xp && !game.pickups.count);
    k->stock[CAPSIZE] = 0;
    seven_rewards(&ui,hits,boxes,size);
    CHECK(k->xp == xp+size.xp);
    if (size.locations >= 8) {
        CHECK(day_valid(&game.day) && city_branches_valid(game.city,&game.town));
        city_free(game.city);
    }
    memset(&art,0,sizeof art);
    game.city = NULL;
}

int main(void)
{
    early_grill_recovery();
    old_town();
    sales();
    FirstDay starter = game.day;
    capacity_recovery();
    discard_batches();
    game.day = starter;
    reopen("BBD3");
    recipes_by_stage();
    FirstDay expanded = game.day;
    growing_capacity();
    chum_pantry();
    orchard_menus();
    game.day = expanded;
    reopen("BBDF");
    boost_clock();
    upgrades();
    boost_menu();
    shop_grid(ICE_CREAM_LOT,SEA_SALT);
    shop_grid(FLOWER_LOT,BOUQUET);
    shop_grid(PERFUME_LOT,CAPSIZE);
    edge_clearance();
    closed_street();
    sweep_edges();
    placement_reuse();
    seven_pickups((SevenTown){7,72,36,144,162,530,216,390,3327,false});
    seven_pickups((SevenTown){7,84,42,168,180,572,252,450,3381,false});
    seven_pickups((SevenTown){8,84,42,168,180,604,252,450,3741,false});
    sand_pickups();
    seven_pickups((SevenTown){8,96,48,192,198,646,288,510,3795,false});
    seven_pickups((SevenTown){9,96,48,192,198,678,288,510,4155,false});
    seven_pickups((SevenTown){9,108,54,216,216,720,324,570,4209,false});
    seven_pickups((SevenTown){10,108,54,216,216,752,324,570,4569,false});
    seven_pickups((SevenTown){10,120,60,240,234,794,360,630,4623,false});
    seven_pickups((SevenTown){11,120,60,240,234,826,360,630,4983,false});
    seven_pickups((SevenTown){11,132,66,264,252,868,396,690,5037,false});
    seven_pickups((SevenTown){12,132,66,264,252,900,396,690,5397,false});
    seven_pickups((SevenTown){12,144,72,288,270,942,432,750,5451,false});
    seven_pickups((SevenTown){12,144,72,288,270,947,432,750,5480,true}); // All 25 residents.
    offline_pickups(1,12,24,12,50,118);
    offline_pickups(3,24,48,12,90,218);
    offline_pickups(4,24,48,12,110,250);
    garden_pickups();
    offline_pickups(4,48,48,12,110,274);
    offline_pickups(3,36,72,12,108,254);
    offline_pickups(3,36,72,18,108,260);
    offline_pickups(4,48,96,12,144,322);
    offline_pickups(4,48,96,24,144,334);
    offline_pickups(5,48,96,24,144,366);
    offline_pickups(5,60,120,30,180,408); // 424 with all 16 clear jobs.
    offline_pickups(6,60,120,30,180,440); // 456 with all 16 clear jobs.
    offline_pickups(6,72,144,36,216,482); // 498 with all 16 clear jobs.
    offline_pickups(7,84,168,42,252,556); // 572 with all 16 clear jobs.
    pot_pickups(15,100,12,150);
    pot_pickups(25,200,18,210);
    pot_pickups(35,300,24,270);
    pot_pickups(45,400,30,330);
    pot_pickups(55,500,36,390);
    pot_pickups(65,600,42,450);
    pot_pickups(75,700,48,510);
    orchard_work(96);
    orchard_work(120);
    orchard_work(192);
    return 0;
}
