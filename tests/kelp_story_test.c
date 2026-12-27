/* HEX-455/456/458/459/521: follow the Story controls from plot to shake. */
#include "editor.h"
#include "ui/widgets.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static bool click(ActionType type, int value)
{
    for (int y = 8; y < VIEW_H; y += 16)
        for (int x = 8; x < VIEW_W; x += 16) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type != type || hit.value != value) continue;
            editor_action(&game,hit);
            return true;
        }
    return false;
}

static void services(void)
{
    CHECK(click(ACT_BUILD,0));
    CHECK(click(ACT_BUILD_PAGE,6));
}

static void confirm(int x, int y)
{
    CHECK(game.tool == PLACE && game.preview.kind == KELPSHAKE);
    game.preview = (Object){KELPSHAKE,x,y};
    CHECK(preview_result(&game) == PLACE_OK);
    game.pinned = true;
    CHECK(click(ACT_CONFIRM,0));
    CHECK(game.tool == BROWSE && game.day.lots[KELPSHAKE_LOT].x == x);
}

static void garden(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    k->coins = 50000;
    k->stock[BURGER] = 1;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&game.town,(Object){BAKERY,20,9}));
    d->newcomer_line[0] = LINES_DONE; // Bill came by when the Bakery opened.
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&game.town,(Object){MOAI,10,1}));
    CHECK(day_build(d,&game.town,(Object){ROCK_HOME,15,1}));
    CHECK(!day_recipe(d,FOOD_KELP));
    CHECK(day_build(d,&game.town,(Object){NET_STORE,12,5}));
    CHECK(day_build(d,&game.town,(Object){CHUM_BUCKET,13,1}));
    story_neighbors(&game);
    services();
    CHECK(!click(ACT_LOT,KELPSHAKE_LOT));
    CHECK(click(ACT_CLOSE,0));

    int coins = k->coins;
    story_click(&game,4); // Second garden plot
    CHECK(click(ACT_START_JOB,FOOD_KELP));
    CHECK(k->jobs[game.slot].ticks == 600*SIM_HZ && k->coins == coins-12);
    CHECK(click(ACT_CLOSE,0));
    story_click(&game,2); // Seed Shop
    game.batch_shift = true;
    CHECK(click(ACT_START_ALL,FOOD_KELP));
    CHECK(k->coins == coins-36 && available_slot(&game) == -1);
    day_step(d,600*SIM_HZ);
    CHECK(!day_unlocked(d,KELPSHAKE_LOT));
    CHECK(click(ACT_COLLECT_ALL,job_slot(FARM,2)));
    CHECK(k->stock[FOOD_KELP] == 6 && d->kelp_harvests == 3);
    game.batch_shift = false;
    CHECK(click(ACT_CLOSE,0));
}

static void restaurant(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    services();
    k->coins = 999;
    CHECK(!click(ACT_LOT,KELPSHAKE_LOT));
    k->coins = 1000;
    CHECK(click(ACT_LOT,KELPSHAKE_LOT));
    int xp = k->xp;
    confirm(9,5);
    CHECK(!k->coins && d->construction[KELPSHAKE_LOT] == 300*SIM_HZ);
    CHECK(!day_slots(d,SHAKE_BAR) && !day_recipe(d,KELP_SHAKE));
    services();
    CHECK(click(ACT_FIND,KELPSHAKE));
    int index = day_lot_index(d,KELPSHAKE_LOT);
    CHECK(game.panel == NO_PANEL && game.find_index == index);
    story_click(&game,index);
    CHECK(game.panel == CONSTRUCTION_PANEL);
    story_build_step(&game,300*SIM_HZ);
    CHECK(k->xp == xp+10 && day_slots(d,SHAKE_BAR) == 2);
    story_click(&game,index);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == SHAKE_BAR);
    game.batch_shift = true;
    CHECK(click(ACT_START_ALL,KELP_SHAKE));
    game.batch_shift = false;
    int a = job_slot(SHAKE_BAR,0), b = job_slot(SHAKE_BAR,1);
    CHECK(k->stock[FOOD_KELP] == 2 && k->jobs[a].ticks == 180*SIM_HZ && k->jobs[b].ticks == 180*SIM_HZ);
    d->jelly = 60;
    CHECK(click(ACT_UPGRADE_PANEL,SHAKE_BAR));
    CHECK(click(ACT_UPGRADE,SHAKE_BAR));
    CHECK(click(ACT_UPGRADE_PANEL,SHAKE_BAR));
    CHECK(click(ACT_BOOST_5,SHAKE_BAR));
    CHECK(!d->jelly && !d->boost[JUICER] && !d->upgrades[JUICER]);
    CHECK(click(ACT_CLOSE,0));
    services();
    CHECK(click(ACT_MOVE,index));
    confirm(15,5);
    CHECK(k->jobs[a].ticks == 162*SIM_HZ && k->jobs[b].ticks == 162*SIM_HZ);
    day_step(d,81*SIM_HZ);
    services();
    CHECK(click(ACT_FIND,KELPSHAKE));
    CHECK(game.panel == NO_PANEL && game.find_index == index);
    CHECK(click(ACT_COLLECT,b)); // Bubble above the moved restaurant
    CHECK(k->stock[KELP_SHAKE] == 1 && d->shakes_made == 1);
    story_click(&game,index);
    CHECK(click(ACT_START_JOB,KELP_SHAKE));
    CHECK(!k->stock[FOOD_KELP]);
    day_step(d,81*SIM_HZ);
    game.batch_shift = true;
    CHECK(click(ACT_COLLECT_ALL,a));
    CHECK(k->stock[KELP_SHAKE] == 3 && d->shakes_made == 3);
    CHECK(click(ACT_CLOSE,0));
    game.batch_shift = false;
    tray_reveal(&game,KELP_SHAKE);
    CHECK(click(ACT_MEAL,KELP_SHAKE) && game.drag_food == KELP_SHAKE);
    story_drop(&game,-1);
    CHECK(k->stock[KELP_SHAKE] == 3 && day_valid(d));
    d->wishes[DAVE].food = KELP_SHAKE;
    d->wishes[DAVE].wait = 0;
    CHECK(click(ACT_MEAL,KELP_SHAKE));
    story_drop(&game,DAVE);
    CHECK(game.cue == CUE_DRINK && game.meals[DAVE].food == KELP_SHAKE);
    CHECK(k->stock[KELP_SHAKE] == 2 && d->shakes_served == 1 && day_valid(d));
}

int main(void)
{
    garden();
    restaurant();
    return 0;
}
