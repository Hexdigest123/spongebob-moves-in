/* Headless Story: buy two batches, press both drinks and serve from the HUD. */
#include "editor.h"
#include "ui/widgets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void click(ActionType type, int value)
{
    for (int y = 10; y < VIEW_H; y += 20)
        for (int x = 10; x < VIEW_W; x += 20) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type != type || hit.value != value) continue;
            editor_action(&game,hit);
            return;
        }
    fprintf(stderr,"Missing action %d:%d in panel %d\n",type,value,game.panel);
    exit(EXIT_FAILURE);
}

static void locate(int lot, Station station)
{
    click(ACT_PANTRY,0);
    click(ACT_FIND,lot_kinds[lot]);
    CHECK(game.panel == NO_PANEL && game.find_index == day_lot_index(&game.day,lot));
    story_click(&game,game.find_index);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == station);
}

static void shops(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 50000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&game.town,(Object){BAKERY,20,9}));
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&game.town,(Object){MOAI,10,1}));
    CHECK(day_build(d,&game.town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(d,&game.town,(Object){NET_STORE,12,5}));
    d->jelly_toast_made = 1;
    CHECK(!day_slots(d,FRUIT) && !day_start(d,25,APPLE));
    CHECK(day_build(d,&game.town,(Object){MARKET,15,5}));
    CHECK(day_slots(d,FRUIT) == 2 && !day_slots(d,JUICER));
    CHECK(!day_recipe(d,APPLE_JUICE) && !day_recipe(d,ORANGE_JUICE));
    CHECK(day_build(d,&game.town,(Object){JUICE_BAR,9,5}));
    CHECK(day_slots(d,JUICER) == 2 && day_valid(d));
    story_neighbors(&game);
}

static void production(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    int coins = k->coins, xp = k->xp;
    k->coins = 7;
    CHECK(!day_start(d,25,FOOD_ORANGE) && k->coins == 7);
    k->coins = coins;
    locate(MARKET_LOT,FRUIT);
    for (int batch = 1; batch <= 2; ++batch) {
        click(ACT_START_JOB,APPLE);
        click(ACT_START_JOB,FOOD_ORANGE);
        CHECK(k->coins == coins-18*batch && available_slot(&game) == -1);
        CHECK(!day_start(d,25,APPLE) && !day_start(d,27,APPLE_JUICE));
        day_step(d,10*SIM_HZ-1);
        CHECK(!day_collect(d,25) && !day_collect(d,26));
        CHECK(day_step(d,1));
        if (batch == 2) click(ACT_CLOSE,0); // Collect from map bubbles this time.
        click(ACT_COLLECT,25);
        click(ACT_COLLECT,26);
        CHECK(k->stock[APPLE] == 2*batch && k->stock[FOOD_ORANGE] == 2*batch);
    }

    locate(JUICE_LOT,JUICER);
    click(ACT_START_JOB,APPLE_JUICE);
    CHECK(!k->stock[APPLE] && k->stock[FOOD_ORANGE] == 4 && !day_start(d,28,APPLE_JUICE));
    click(ACT_START_JOB,ORANGE_JUICE);
    CHECK(!k->stock[FOOD_ORANGE] && k->coins == coins-36);
    CHECK(k->jobs[27].ticks == 120*SIM_HZ && k->jobs[28].ticks == 60*SIM_HZ);
    day_step(d,60*SIM_HZ);
    CHECK(!day_collect(d,27) && k->jobs[27].ticks == 60*SIM_HZ);
    click(ACT_COLLECT,28);
    click(ACT_CLOSE,0);
    CHECK(day_step(d,60*SIM_HZ));
    click(ACT_COLLECT,27);
    CHECK(k->stock[APPLE_JUICE] == 1 && k->stock[ORANGE_JUICE] == 1);
    CHECK(k->xp == xp+4+12+14 && day_valid(d));
}

static void market_specials(void)
{
    shops();
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    k->xp = 1875; // A returning town with five residents and both shops.
    CHECK(day_slots(d,FRUIT) == 3 && day_slots(d,JUICER) == 3);
    MarketOffer offer = day_market_offer(d,0);
    Action order = {ACT_MARKET_BUY,0};
    int coins = k->coins, have = k->stock[offer.food];
    editor_action(&game,order);
    CHECK(k->coins == coins);
    locate(MARKET_LOT,FRUIT);
    game.batch_shift = true;
    game.dirty = false;
    click(order.type,order.value);
    CHECK(game.dirty && k->stock[offer.food] == have+1 && k->coins == coins-offer.price);
    CHECK(day_market_offer(d,0).left == offer.left-1);
    click(ACT_START_ALL,APPLE);
    CHECK(available_slot(&game) == -1 && k->jobs[job_slot(FRUIT,2)].food == APPLE);
    CHECK(day_advance(d,SIM_HZ,true));
    click(ACT_COLLECT_ALL,job_slot(FRUIT,2));
    CHECK(k->stock[APPLE] == 6 && d->market.elapsed == SIM_HZ);
    coins = k->coins;
    day_advance(d,MARKET_TICKS-SIM_HZ,false);
    editor_action(&game,order); // A held click from the old shelf cannot buy the new goods.
    CHECK(k->coins == coins && d->market.round != 0 && !d->market.elapsed);
    order.value = d->market.round*MARKET_OFFERS;
    click(ACT_CLOSE,0);
    locate(JUICE_LOT,JUICER);
    editor_action(&game,order);
    CHECK(k->coins == coins && day_valid(d));
}

static void level_notifications(void)
{
    shops();
    FirstDay *d = &game.day;
    d->kitchen.xp = 1149;
    LevelProgress before = level_progress(d);
    d->kitchen.xp = 1875; // Cross three eligible stations in a single transaction.
    level_feedback(&game,before);
    CHECK(game.level_slots == 7 && game.level_bonus.coins == 750 && game.level_bonus.jelly == 15);
    game.level_ticks = 0;
    level_feedback(&game,level_progress(d));
    CHECK(!game.level_ticks);

    // The resident gate can be met later, without another level or currency payout.
    CHECK(day_expand(d,2));
    CHECK(day_build(d,&game.town,(Object){CHUM_BUCKET,20,5}));
    d->kitchen.xp = 2925;
    CHECK(day_begin_build(d,&game.town,(Object){JUDY_HOME,23,1},0));
    int coins = d->kitchen.coins;
    story_build_step(&game,build_ticks(JUDY_LOT)-1);
    CHECK(!game.level_ticks && day_slots(d,GRILL) == 4);
    story_build_step(&game,1);
    CHECK(game.level_ticks && game.level_slots == (1u<<4) && day_slots(d,GRILL) == 5);
    CHECK(!game.level_bonus.coins && !game.level_bonus.jelly && d->kitchen.coins == coins);
}

static void batch_plots(void)
{
    shops();
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    story_click(&game,4);
    CHECK(game.panel == PRODUCTION_PANEL && game.slot == job_slot(FARM,1));
    int lettuce = k->stock[LETTUCE], tomatoes = k->stock[TOMATO];
    click(ACT_START_JOB,LETTUCE);
    CHECK(k->jobs[0].food == -1 && k->jobs[2].food == -1);
    int coins = k->coins;
    game.pointer = (Vector2){310,430}; // Tomato name with three or four crops, not the Plant button
    CHECK(menus(&game,&art,false).type == ACT_BLOCK);
    game.batch_shift = true;
    Action row = menus(&game,&art,false);
    CHECK(row.type == ACT_START_ALL && row.value == TOMATO);
    editor_action(&game,row);
    CHECK(k->jobs[0].food == TOMATO && k->jobs[1].food == LETTUCE && k->jobs[2].food == TOMATO);
    CHECK(k->coins == coins-2*recipes[TOMATO].price);
    day_step(d,40*SIM_HZ);
    int xp = k->xp;
    editor_action(&game,(Action){ACT_COLLECT_ALL,0}); // Not the selected plot
    CHECK(k->xp == xp);
    click(ACT_COLLECT_ALL,1);
    CHECK(k->stock[LETTUCE] == lettuce+2 && k->stock[TOMATO] == tomatoes+4 && k->xp == xp+3);
    CHECK(game.pickups.count == 3 && game.cue == CUE_HARVEST);
    k->coins = recipes[TOMATO].price;
    click(ACT_START_ALL,TOMATO);
    CHECK(k->jobs[1].food == TOMATO && k->jobs[0].food == -1 && k->jobs[2].food == -1);
    CHECK(!k->coins && game.message_time > 0 && strstr(game.message,"1 of 3"));
}

static void batch_stations(void)
{
    shops();
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    game.batch_shift = true;
    locate(MARKET_LOT,FRUIT);
    click(ACT_START_ALL,APPLE);
    CHECK(k->jobs[25].food == APPLE && k->jobs[26].food == APPLE);
    click(ACT_CLOSE,0);
    locate(JUICE_LOT,JUICER);
    k->stock[FOOD_ORANGE] = 8;
    click(ACT_START_ALL,ORANGE_JUICE);
    CHECK(!k->stock[FOOD_ORANGE] && available_slot(&game) == -1);
    day_step(d,60*SIM_HZ);
    editor_action(&game,(Action){ACT_COLLECT_ALL,25});
    CHECK(!k->stock[APPLE]);
    click(ACT_CLOSE,0);
    int xp = k->xp;
    Action claim = {ACT_COLLECT_ALL,28};
    game.panel = PAUSE_PANEL;
    editor_action(&game,claim);
    game.panel = NO_PANEL;
    game.drag_food = BURGER;
    editor_action(&game,claim);
    game.drag_food = -1;
    CHECK(k->xp == xp);
    editor_action(&game,claim);
    editor_action(&game,claim);
    CHECK(k->stock[ORANGE_JUICE] == 2 && k->xp == xp+2*recipes[ORANGE_JUICE].xp);
    CHECK(!k->stock[APPLE] && k->jobs[25].food == APPLE);
    editor_action(&game,(Action){ACT_COLLECT_ALL,25});
    CHECK(k->stock[APPLE] == 4);

    story_click(&game,day_lot_index(d,BAKERY_LOT));
    editor_action(&game,(Action){ACT_START_JOB,BUN});
    click(ACT_START_ALL,TOAST);
    day_step(d,30*SIM_HZ);
    int bun = job_slot(OVEN,0);
    editor_action(&game,(Action){ACT_COLLECT_ALL,bun});
    CHECK(!k->stock[TOAST]);
    click(ACT_COLLECT_ALL,job_slot(OVEN,1));
    CHECK(k->stock[TOAST] == day_slots(d,OVEN)-1 && k->jobs[bun].ticks == 150*SIM_HZ);
    click(ACT_CLOSE,0);
    story_click(&game,day_lot_index(d,PINEAPPLE_LOT));
    d->jelly = 1;
    click(ACT_START_ALL,JELLIED_TOAST);
    CHECK(!d->jelly && k->jobs[24].food == JELLIED_TOAST && k->jobs[29].food == -1);
    click(ACT_CLOSE,0);
    story_click(&game,0);
    CHECK(game.station == GRILL);
    int count = day_slots(d,GRILL);
    k->stock[LETTUCE] = k->stock[TOMATO] = count;
    click(ACT_START_ALL,SALAD);
    CHECK(available_slot(&game) == -1 && !k->stock[LETTUCE] && !k->stock[TOMATO]);
    day_step(d,45*SIM_HZ);
    click(ACT_COLLECT_ALL,job_slot(GRILL,count-1));
    CHECK(k->stock[SALAD] == count && day_valid(d));
}

static Action tray(int food)
{
    if (meal_center(&game,food).x < 0) tray_reveal(&game,food);
    game.pointer = meal_center(&game,food);
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == ACT_MEAL && hit.value == food);
    return hit;
}

static void check_rows(int first)
{
    const int foods[] = {APPLE_JUICE,ORANGE_JUICE,BURGER,TOAST,SALAD,SEA_SIR_SALAD,
                         JELLIED_TOAST,JELLY_PATTY};
    CHECK(game.tray_scroll == first);
    Vector2 top = meal_center(&game,foods[first]);
    float previous = 0;
    for (int i = 0; i < 8; ++i) {
        Vector2 p = meal_center(&game,foods[i]);
        if (i < first || i >= first+6) {
            CHECK(p.x == -1 && p.y == -1);
            continue;
        }
        CHECK(p.x == top.x && p.y > previous && CheckCollisionPointRec(p,tray_box()));
        previous = p.y;
        // Both the icon and the count must select the same meal.
        for (int side = -1; side <= 1; side += 2) {
            game.pointer = (Vector2){p.x+side*45,p.y};
            Action hit = menus(&game,&art,false);
            CHECK(hit.type == ACT_MEAL && hit.value == foods[i]);
        }
    }
}

static void scrolling(void)
{
    shops();
    FirstDay *d = &game.day;
    // The locked salad leaves room for Jellied Toast on the first page.
    CHECK(meal_center(&game,SEA_SIR_SALAD).x < 0);
    CHECK(meal_center(&game,JELLIED_TOAST).x > 0);
    CHECK(meal_center(&game,JELLY_PATTY).x < 0);
    d->learned[0] = recipes[CROUTONS].did;
    d->learned[1] = recipes[SEA_SIR_SALAD].did;
    d->kitchen.stock[APPLE_JUICE] = 123;
    d->kitchen.stock[JELLY_PATTY] = 7;
    Action up = {ACT_TRAY_SCROLL,-1}, down = {ACT_TRAY_SCROLL,1};
    editor_action(&game,up);
    check_rows(0);
    viewport_fit(2560,720);
    check_rows(0);
    game.pointer = (Vector2){113-640,557};
    Action scroll = menus(&game,&art,false);
    CHECK(scroll.type == ACT_TRAY_SCROLL && scroll.value == 1);
    viewport_fit(VIEW_W,VIEW_H);
    click(ACT_TRAY_SCROLL,1);
    check_rows(1);
    click(ACT_TRAY_SCROLL,1);
    check_rows(2);
    editor_action(&game,down);
    check_rows(2);

    // Put a real map target under the bottom row, then press via the full HUD.
    game.pointer = meal_center(&game,JELLY_PATTY);
    Rectangle cloud = wish_box(&game,KRABS);
    float scale = zoom_scale(game.camera.zoom);
    game.camera.center.x += (cloud.x+cloud.width/2-game.pointer.x)/scale;
    game.camera.center.y += (cloud.y+cloud.height/2-game.pointer.y)/scale;
    Ui map = {.game=&game,.art=&art,.live=true};
    wish_markers(&map);
    CHECK(map.act.type == ACT_RESIDENT && map.act.value == KRABS);
    editor_action(&game,tray(JELLY_PATTY));
    CHECK(game.drag_food == JELLY_PATTY);
    editor_action(&game,up);
    CHECK(game.tray_scroll == 2 && game.drag_food == JELLY_PATTY);
    story_drop(&game,-1);
    click(ACT_TRAY_SCROLL,-1);
    check_rows(1);
    click(ACT_TRAY_SCROLL,-1);
    check_rows(0);
    CHECK(d->kitchen.stock[APPLE_JUICE] == 123 && d->kitchen.stock[JELLY_PATTY] == 7);
}

static void serve(int who, int food, int coins, int fullness)
{
    FirstDay *d = &game.day;
    Wish *w = &d->wishes[who];
    for (int i = 0; i < 256 && w->food != food; ++i) {
        ++d->kitchen.stock[w->food];
        CHECK(day_deliver(d,who,w->served,NULL));
        day_step(d,w->wait);
    }
    CHECK(w->food == food && day_hungry(d,who));
    int balance = d->kitchen.coins;
    editor_action(&game,tray(food));
    CHECK(game.drag_food == food);
    story_drop(&game,who);
    story_drop(&game,who);
    CHECK(!d->kitchen.stock[food] && d->kitchen.coins == balance+coins);
    CHECK(game.meals[who].food == food && game.meals[who].left == MEAL_TICKS);
    CHECK(game.cue == CUE_DRINK);
    CHECK(w->wait > fullness*SIM_HZ && w->wait <= (fullness+3)*SIM_HZ && day_valid(d));
}

static void drag_delivery(void)
{
    shops();
    FirstDay *d = &game.day;
    d->kitchen.stock[SALAD] = 2;
    game.walkers[SPONGEBOB].position = screen_grid(game.camera,(Vector2){550,450});
    Rectangle cloud = wish_box(&game,SPONGEBOB);
    game.pointer = (Vector2){cloud.x+43,cloud.y+30};
    FirstDay before = *d;
    Action wish = menus(&game,&art,false);
    CHECK(wish.type == ACT_RESIDENT && wish.value == SPONGEBOB);
    editor_action(&game,wish);
    story_drop(&game,SPONGEBOB);
    CHECK(game.activity_open && !game.meals[SPONGEBOB].left && !memcmp(d,&before,sizeof before));
    editor_action(&game,tray(SALAD));
    game.pointer = (Vector2){cloud.x+43,cloud.y+30};
    Action drop = menus(&game,&art,false);
    CHECK(drop.type == ACT_RESIDENT && drop.value == SPONGEBOB);
    story_drop(&game,drop.value);
    CHECK(d->wishes[SPONGEBOB].served == 1 && d->kitchen.stock[SALAD] == 1);
    CHECK(game.meals[SPONGEBOB].left == MEAL_TICKS && game.cue == CUE_FEED && day_valid(d));
}

int main(void)
{
    shops();
    production();
    for (int food = 0; food < FOOD_COUNT; ++food)
        if (wish_food(food) && day_recipe(&game.day,food)) tray(food);
    // Imported older wishes stay servable even outside the new default list.
    game.day.wishes[KRABS] = (Wish){APPLE_JUICE,0,1};
    serve(KRABS,APPLE_JUICE,83,360);
    serve(PATRICK,ORANGE_JUICE,70,420);
    scrolling();
    market_specials();
    level_notifications();
    batch_plots();
    batch_stations();
    drag_delivery();
    return 0;
}
