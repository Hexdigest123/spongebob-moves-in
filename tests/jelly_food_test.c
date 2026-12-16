/* Headless Story integration: Net Store, three kitchens and the Wishes tray. */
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

static Action find(ActionType type, int value)
{
    for (int y = 10; y < VIEW_H; y += 20)
        for (int x = 10; x < VIEW_W; x += 20) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type == type && hit.value == value) return hit;
        }
    return (Action){ACT_NONE,0};
}

static Action click(ActionType type, int value)
{
    Action hit = find(type,value);
    if (hit.type != type) {
        fprintf(stderr,"Missing action %d:%d in panel %d\n",type,value,game.panel);
        exit(EXIT_FAILURE);
    }
    editor_action(&game,hit);
    return hit;
}

static void building(int kind)
{
    CHECK(game.panel == NO_PANEL);
    for (int i = 0; i < game.town.count; ++i) {
        Object o = game.town.objects[i];
        if (o.kind != kind) continue;
        Footprint f = footprints[kind];
        game.camera.center = project(o.x+(f.w-1)*.5f,o.y+(f.h-1)*.5f);
        for (int y = 360; y >= 180; y -= 20)
            for (int x = 520; x <= 760; x += 20) {
                game.pointer = (Vector2){x,y};
                int hit = pick_object(&game,&art,game.pointer);
                if (hit != i || menus(&game,&art,false).type != ACT_NONE) continue;
                story_click(&game,hit);
                return;
            }
    }
    fprintf(stderr,"No map target for %s\n",catalog[kind].name);
    exit(EXIT_FAILURE);
}

static void close_panel(void)
{
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == NO_PANEL);
}

static void before_store(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 5000;
    d->kitchen.stock[BURGER] = 3;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(!day_recipe(d,TOAST));
    CHECK(day_build(d,&game.town,(Object){BAKERY,20,9}));
    CHECK(day_recipe(d,TOAST));
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&game.town,(Object){MOAI,10,1}));
    CHECK(day_build(d,&game.town,(Object){ROCK_HOME,15,1}));
    story_neighbors(&game);
    CHECK(day_valid(d) && day_unlocked(d,NET_LOT) && !day_built(d,NET_LOT));
    CHECK(!day_recipe(d,JELLIED_TOAST) && !day_recipe(d,JELLY_PATTY));
    CHECK(!day_slots(d,HOME_KITCHEN));
    building(PINEAPPLE);
    CHECK(game.panel == NO_PANEL);
    CHECK(find(ACT_MEAL,JELLIED_TOAST).type == ACT_NONE);
    CHECK(find(ACT_MEAL,JELLY_PATTY).type == ACT_NONE);
    building(KRUSTY_KRAB);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == GRILL);
    CHECK(find(ACT_START_JOB,JELLY_PATTY).type == ACT_NONE);
    close_panel();
}

static void collect(int slot, int food, int xp)
{
    Kitchen *k = &game.day.kitchen;
    int coins = k->coins, old_xp = k->xp, jelly = game.day.jelly;
    int bursts = game.pickups.count;
    CHECK(k->jobs[slot].food == food && !k->jobs[slot].ticks && !k->stock[food]);
    Action hit = click(ACT_COLLECT,slot);
    CHECK(k->jobs[slot].food == -1 && k->stock[food] == 1);
    CHECK(k->coins == coins && k->xp == old_xp+xp && game.day.jelly == jelly);
    FirstDay after = game.day;
    editor_action(&game,hit);
    CHECK(!memcmp(&game.day,&after,sizeof after) && game.pickups.count == bursts+1);
    CHECK(day_valid(&game.day));
}

static void cook(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    CHECK(day_build(d,&game.town,(Object){NET_STORE,12,5}));
    story_neighbors(&game);
    CHECK(day_recipe(d,TOAST) && day_recipe(d,JELLIED_TOAST) && !day_recipe(d,JELLY_PATTY));
    CHECK(day_slots(d,HOME_KITCHEN) == 1 && job_slot(HOME_KITCHEN,0) == 24);
    int coins = k->coins, xp = k->xp;
    d->jelly = 2;
    building(BAKERY);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == OVEN);
    int oven = job_slot(OVEN,0);
    click(ACT_START_JOB,TOAST);
    CHECK(k->jobs[oven].food == TOAST && k->jobs[oven].ticks == 30*SIM_HZ);
    CHECK(k->coins == coins-10 && k->xp == xp && d->jelly == 2);
    day_step(d,30*SIM_HZ);
    collect(oven,TOAST,7);
    CHECK(find(ACT_START_JOB,JELLIED_TOAST).type == ACT_NONE);
    close_panel();

    // Both Pineapple bubbles come due on the same tick.
    day_step(d,d->rent-30*SIM_HZ);
    building(PINEAPPLE);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == HOME_KITCHEN);
    CHECK(available_slot(&game) == 24);
    d->jelly = 0;
    CHECK(find(ACT_START_JOB,JELLIED_TOAST).type == ACT_NONE);
    editor_action(&game,(Action){ACT_START_JOB,JELLIED_TOAST});
    CHECK(k->stock[TOAST] == 1 && k->jobs[24].food == -1);
    d->jelly = 2;
    click(ACT_START_JOB,JELLIED_TOAST);
    CHECK(k->jobs[24].food == JELLIED_TOAST && k->jobs[24].ticks == 30*SIM_HZ);
    CHECK(k->coins == coins-10 && k->xp == xp+7 && !k->stock[TOAST] && d->jelly == 1);
    CHECK(available_slot(&game) == -1 && !day_recipe(d,JELLY_PATTY));
    day_step(d,30*SIM_HZ-1);
    CHECK(d->rent == 1 && k->jobs[24].ticks == 1);
    CHECK(find(ACT_COLLECT,24).type == ACT_NONE);
    day_step(d,1);
    CHECK(!d->rent && !d->jelly_toast_made && !day_recipe(d,JELLY_PATTY));
    CHECK(find(ACT_RENT,PINEAPPLE_LOT).type == ACT_RENT);
    CHECK(find(ACT_COLLECT,24).type == ACT_COLLECT);
    close_panel();
    CHECK(find(ACT_MEAL,JELLY_PATTY).type == ACT_NONE);
    CHECK(find(ACT_COLLECT,24).type == ACT_COLLECT);
    Action rent = click(ACT_RENT,PINEAPPLE_LOT);
    editor_action(&game,rent);
    CHECK(d->rent == RENT_TICKS && k->coins == coins && k->xp == xp+8);
    CHECK(!d->jelly_toast_made && !day_recipe(d,JELLY_PATTY));
    collect(24,JELLIED_TOAST,8);
    CHECK(d->rent == RENT_TICKS && d->jelly_toast_made && day_recipe(d,JELLY_PATTY));
    CHECK(day_slots(d,HOME_KITCHEN) == 2);

    building(KRUSTY_KRAB);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == GRILL);
    int grill = job_slot(GRILL,0);
    click(ACT_START_JOB,JELLY_PATTY);
    CHECK(k->jobs[grill].food == JELLY_PATTY && k->jobs[grill].ticks == 30*SIM_HZ);
    CHECK(k->stock[BURGER] == 1 && !d->jelly && k->coins == coins && k->xp == xp+16);
    CHECK(find(ACT_START_JOB,JELLY_PATTY).type == ACT_NONE);
    day_step(d,30*SIM_HZ);
    collect(grill,JELLY_PATTY,10);
    close_panel();
}

static void full_kitchen(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    k->coins = 5000;
    k->xp = 800;
    CHECK(day_expand(d,2));
    CHECK(day_build(d,&game.town,(Object){JUDY_HOME,24,0}));
    CHECK(day_slots(d,HOME_KITCHEN) == 3);
    CHECK(day_build(d,&game.town,(Object){HARRY_HOME,24,2}));
    CHECK(day_slots(d,HOME_KITCHEN) == 4);
    CHECK(day_build(d,&game.town,(Object){TREEDOME,18,0}));
    CHECK(day_slots(d,HOME_KITCHEN) == 5);
    d->growth_orders = 54;
    d->wishes[KRABS].served = 54;
    k->stock[d->wishes[KRABS].food] = 1;
    CHECK(day_deliver(d,KRABS,54,NULL));
    CHECK(day_slots(d,HOME_KITCHEN) == 6 && day_valid(d));
    story_neighbors(&game);
    building(PINEAPPLE);
    k->stock[TOAST] = d->jelly = HOME_COUNT+1;
    for (int i = 0; i < HOME_COUNT; ++i) {
        CHECK(available_slot(&game) == job_slot(HOME_KITCHEN,i));
        click(ACT_START_JOB,JELLIED_TOAST);
    }
    CHECK(available_slot(&game) == -1 && find(ACT_START_JOB,JELLIED_TOAST).type == ACT_NONE);
    CHECK(k->stock[TOAST] == 1 && d->jelly == 1);
    CHECK(day_step(d,RENT_TICKS));
    for (int i = 0; i < HOME_COUNT; ++i)
        CHECK(find(ACT_COLLECT,job_slot(HOME_KITCHEN,i)).type == ACT_COLLECT);
    CHECK(find(ACT_RENT,PINEAPPLE_LOT).type == ACT_RENT);
    close_panel();

    // All seven map targets must be exposed simultaneously.
    for (int i = 0; i < HOME_COUNT; ++i)
        CHECK(find(ACT_COLLECT,job_slot(HOME_KITCHEN,i)).type == ACT_COLLECT);
    CHECK(find(ACT_RENT,PINEAPPLE_LOT).type == ACT_RENT);
    int coins = k->coins, xp = k->xp, stock = k->stock[JELLIED_TOAST];
    for (int i = HOME_COUNT-1; i >= 0; --i) {
        click(ACT_COLLECT,job_slot(HOME_KITCHEN,i));
        ++stock;
        CHECK(!d->rent && k->coins == coins && k->stock[JELLIED_TOAST] == stock);
    }
    CHECK(k->xp == xp+8*HOME_COUNT);
    click(ACT_RENT,PINEAPPLE_LOT);
    CHECK(d->rent == RENT_TICKS && k->coins == coins+10 && k->xp == xp+8*HOME_COUNT+1);
    CHECK(day_valid(d));
}

static void drop(int food, int who)
{
    if (meal_center(&game,food).x < 0) tray_reveal(&game,food);
    game.pointer = meal_center(&game,food);
    Action tray = menus(&game,&art,false);
    CHECK(tray.type == ACT_MEAL && tray.value == food);
    editor_action(&game,tray);
    CHECK(game.drag_food == food && day_hungry(&game.day,who));
    Vector2 p = game.walkers[who].position;
    game.camera.center = project(p.x,p.y);
    Rectangle cloud = wish_box(&game,who);
    game.pointer = (Vector2){cloud.x+cloud.width/2,cloud.y+cloud.height/2};
    Action target = menus(&game,&art,false);
    CHECK(target.type == ACT_RESIDENT && target.value == who);
    story_drop(&game,target.value);
    CHECK(game.drag_food == -1);
}

static void plain_toast(void)
{
    before_store();
    FirstDay *d = &game.day;
    Wish *w = &d->wishes[KRABS];
    ++d->kitchen.stock[w->food];
    CHECK(day_deliver(d,KRABS,0,NULL) && w->food == TOAST);
    day_step(d,w->wait);
    building(BAKERY);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == OVEN);
    click(ACT_START_JOB,TOAST);
    day_step(d,30*SIM_HZ);
    collect(job_slot(OVEN,0),TOAST,7);
    close_panel();
    CHECK(day_valid(d));
    drop(TOAST,KRABS);
    CHECK(game.meals[KRABS].food == TOAST && w->served == 2);
    CHECK(day_recipe(d,CROUTONS) && !day_recipe(d,SEA_SIR_SALAD));
    CHECK(!d->kitchen.stock[TOAST] && !d->jelly_toast_made && !day_recipe(d,JELLIED_TOAST));
}

static void feed(int who, int food)
{
    FirstDay *d = &game.day;
    // Generate a genuine repeat wish. Supply earlier requests separately so
    // the two meals from the production panels are still in the tray.
    Wish *w = &d->wishes[who];
    for (int i = 0; i < 128 && w->food != food; ++i) {
        CHECK(wish_food(w->food));
        ++d->kitchen.stock[w->food];
        CHECK(day_deliver(d,who,w->served,NULL));
        day_step(d,w->wait);
    }
    CHECK(w->food == food && d->kitchen.stock[food] == 1);
    CHECK(day_valid(d));
    Payout offer = day_offer(d,who);
    CHECK(offer.coins == 50 && offer.xp == 1);
    FirstDay before = *d;
    drop(food,who);
    story_drop(&game,who);
    Meal m = game.meals[who];
    CHECK(m.food == food && m.left == MEAL_TICKS && m.paid.coins == 50);
    CHECK(!d->kitchen.stock[food] && d->kitchen.coins == before.kitchen.coins+50);
    CHECK(d->kitchen.xp == before.kitchen.xp+m.paid.xp && d->jelly == before.jelly+m.paid.jelly);
    CHECK(w->served == before.wishes[who].served+1 && !day_hungry(d,who));
    CHECK(w->wait > 240*SIM_HZ && w->wait <= 243*SIM_HZ);
    CHECK(day_valid(d));
}

int main(void)
{
    plain_toast();
    before_store();
    cook();
    FirstDay before = game.day;
    drop(JELLY_PATTY,SQUIDWARD);
    drop(BURGER,SQUIDWARD);
    CHECK(!memcmp(&game.day,&before,sizeof before) && !game.meals[SQUIDWARD].left);
    // Sample successive actual repeat orders, including after both unlocks.
    FirstDay repeat = before;
    for (int i = 0; i < 128; ++i) {
        Wish *w = &repeat.wishes[SQUIDWARD];
        CHECK(w->food == SALAD || w->food == TOAST || w->food == JELLIED_TOAST);
        ++repeat.kitchen.stock[w->food];
        CHECK(day_deliver(&repeat,SQUIDWARD,w->served,NULL));
        day_step(&repeat,w->wait);
    }
    feed(SQUIDWARD,JELLIED_TOAST);
    feed(PATRICK,JELLY_PATTY);
    full_kitchen();
    return 0;
}
