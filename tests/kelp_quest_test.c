#include "dish_town.h"
#include "core/selling.h"
#include "editor.h"
#include "ui/widgets.h"

#include <limits.h>
#include <string.h>

static Game game;
static Art art;

static Action hit(int x, int y)
{
    game.pointer = (Vector2){x,y};
    return menus(&game,&art,false);
}

static void click(int x, int y, ActionType type, int value)
{
    Action button = hit(x,y);
    CHECK(button.type == type && button.value == value);
    editor_action(&game,button);
}

static void journal(void)
{
    editor_action(&game,(Action){ACT_GUIDE,0});
    CHECK(game.panel == TASK_PANEL && game.quest_page == (request_progress(&game.day) >= 0 ? REQUEST_PAGE : 0));
    click(280,75,ACT_QUEST_PAGE,KELP_PAGE);
    CHECK(game.quest_page == KELP_PAGE);
}

static void reload(void)
{
    const char *path = "kelp-quest-test.town";
    CHECK(day_save(&game.day,path));
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    CHECK(day_load(&game.day,path) && !remove(path));
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
}

static void make(int food)
{
    int slot = job_slot(recipes[food].station,0);
    CHECK(day_start(&game.day,slot,food));
    CHECK(day_step(&game.day,game.day.kitchen.jobs[slot].ticks));
    CHECK(day_collect(&game.day,slot));
}

static void setup(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t));
    CHECK(day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->kitchen.coins = 10000;
    make(LETTUCE);
    make(TOMATO);
    make(PATTY);
    make(KETCHUP);
    make(BURGER);
    CHECK(day_build(d,t,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}));
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(d,t,(Object){MOAI,10,1}));
    CHECK(day_begin_build(d,t,(Object){NET_STORE,10,5},false));
    editor_action(&game,(Action){ACT_GUIDE,0});
    CHECK(hit(280,75).type == ACT_BLOCK);
    editor_action(&game,(Action){ACT_QUEST_PAGE,KELP_PAGE});
    CHECK(!game.quest_page);
    CHECK(day_build_step(d,build_ticks(NET_LOT)));
    click(280,75,ACT_QUEST_PAGE,KELP_PAGE);
    click(1000,475,ACT_LOT,CHUM_LOT);
    CHECK(game.tool == PLACE && game.preview.kind == CHUM_BUCKET);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(day_build(d,t,(Object){CHUM_BUCKET,13,5}));
    CHECK(day_build(d,t,(Object){GOO_SIGN,16,6}));
    story_neighbors(&game);
}

static void serve(bool shake)
{
    FirstDay *d = &game.day;
    Wish w = d->wishes[DAVE];
    CHECK((w.food == KELP_SHAKE) == shake);
    if (!shake) d->kitchen.stock[w.food] = 1;
    day_step(d,w.wait);
    CHECK(day_deliver(d,DAVE,w.served,NULL));
}

static void timing_hint(void)
{
    FirstDay before = game.day;
    FirstDay *d = &game.day;
    d->wishes[DAVE].food = SALAD;
    d->wishes[DAVE].wait = 0;
    d->shake_window[DAVE] = 318*SIM_HZ+1;
    CHECK(strstr(ui_tasting_hint(&game),"Serve his Salad"));
    --d->shake_window[DAVE];
    CHECK(strstr(ui_tasting_hint(&game),"5:18") && strstr(ui_tasting_hint(&game),"20x"));
    d->shake_window[DAVE] = 212*SIM_HZ;
    CHECK(strstr(ui_tasting_hint(&game),"retry"));
    game.fast = true;
    CHECK(strstr(ui_tasting_hint(&game),"Serve his Salad"));
    d->shake_window[DAVE] = 477;
    CHECK(strstr(ui_tasting_hint(&game),"0:16") && strstr(ui_tasting_hint(&game),"retry"));
    game.fast = false;
    CHECK(!strstr(ui_tasting_hint(&game),"20x"));
    d->wishes[DAVE].food = KELP_SHAKE;
    d->wishes[DAVE].wait = d->shake_window[DAVE] = 7290;
    CHECK(strstr(ui_tasting_hint(&game),"4:03") && strstr(ui_tasting_hint(&game),"retry"));
    day_advance(d,7290,false);
    CHECK(strstr(ui_tasting_hint(&game),"new pair") && !d->kelp_furry);
    game.day = before;
}

static void no_drag(const char *text)
{
    FirstDay before = game.day;
    const char *hint = ui_tasting_hint(&game);
    CHECK(strstr(hint,text) && !strstr(hint,"Drag"));
    CHECK(!memcmp(&before,&game.day,sizeof before));
}

static FirstDay shake_wish(void)
{
    FirstDay ready = dish_town();
    ready.kelp_furry = ready.kelp_recovered = 0;
    ready.shakes_served = ready.kitchen.stock[KELP_SHAKE] = 1;
    ready.shake_window[DAVE] = SHAKE_WINDOW;
    ready.wishes[DAVE].food = KELP_SHAKE;
    return ready;
}

static void away_hint(void)
{
    FirstDay ready = shake_wish();
    FirstDay *d = &game.day;
    *d = ready;
    d->dave_rent = 0;
    d->visits[DAVE] = VISIT_TICKS;
    reload();
    journal();
    CHECK(day_hungry(d,DAVE) && !resident_available(&game,DAVE));
    no_drag("at home");
    click(1000,569,ACT_RESIDENT,DAVE);
    CHECK(game.panel == TASK_PANEL);

    *d = ready;
    CHECK(day_movie_start(d) && day_work_enter(d,DAVE));
    reload();
    journal();
    no_drag("cinema");
    *d = ready;
    CHECK(day_school_start(d,FIELD_TRIP,1<<DAVE));
    no_drag("field trip");
    *d = ready;
    CHECK(day_lagoon_visit(d,DAVE));
    no_drag("reach Goo Lagoon");
    CHECK(day_step(d,LAGOON_TRAVEL));
    no_drag("Goo Lagoon sign");
    CHECK(day_lagoon_return(d));
    no_drag("return from Goo Lagoon");

    *d = ready;
    reload();
    journal();
    game.walkers[DAVE].phase = EXIT_HOUSE;
    no_drag("come outside");
    game.walkers[DAVE].phase = STROLL;
    game.receiving[DAVE].left = 1;
    no_drag("gift");
    game.receiving[DAVE].left = 0;
    d->kitchen.coins = INT_MAX;
    no_drag("reward");
}

static void restock_hint(void)
{
    FirstDay *d = &game.day;
    *d = shake_wish();
    // Lunch for Two holds the wish even after the last drink is sold.
    unsigned pair = (1u<<KRABS) | (1u<<DAVE);
    d->kitchen.stock[d->wishes[KRABS].food] = 1;
    CHECK(day_request_accept(d,pair,request_preview(d,pair,NULL)));
    CHECK(day_sell(d,KELP_SHAKE,1));
    reload();
    journal();
    FirstDay empty = *d;
    d->kitchen.coins = 0;
    no_drag("12 coins");
    *d = empty;
    for (int i = 0; i < day_slots(d,FARM); ++i) CHECK(day_start(d,job_slot(FARM,i),LETTUCE));
    no_drag("Free a garden plot");
    *d = empty;
    no_drag("Find Seed Shop");
    int plot = job_slot(FARM,0);
    CHECK(day_start(d,plot,FOOD_KELP));
    no_drag("grow");
    CHECK(day_step(d,d->kitchen.jobs[plot].ticks));
    no_drag("Harvest");
    CHECK(day_collect(d,plot));
    no_drag("blend a Kelp Shake");
    click(1000,475,ACT_FIND,KELPSHAKE);
    story_click(&game,game.find_index);
    click(1064,358,ACT_START_JOB,KELP_SHAKE);
    int slot = job_slot(SHAKE_BAR,0);
    reload();
    journal();
    no_drag("Wait for the blender");
    CHECK(day_step(d,d->kitchen.jobs[slot].ticks));
    no_drag("collect Dave's Kelp Shake");
    CHECK(day_collect(d,slot));
    reload();
    journal();
    CHECK(civilian_reserved(d,KELP_SHAKE) && request_pending(d,DAVE));
    CHECK(strstr(ui_tasting_hint(&game),"Drag a Kelp Shake"));
    click(1000,569,ACT_RESIDENT,DAVE);
    CHECK(game.panel == NO_PANEL && game.focus_who == DAVE);
    Vector2 shake = meal_center(&game,KELP_SHAKE);
    click(shake.x,shake.y,ACT_MEAL,KELP_SHAKE);
    story_drop(&game,DAVE);
    CHECK(d->kelp_furry && !d->kitchen.stock[KELP_SHAKE] && request_progress(d) == 1);
}

int main(void)
{
    setup();
    FirstDay *d = &game.day;
    journal();
    for (int i = 0; i < 6; ++i) {
        click(230+165*i,135,ACT_QUEST_PAGE,i);
        CHECK(game.quest_page == i);
    }
    click(280,75,ACT_QUEST_PAGE,KELP_PAGE);
    CHECK(hit(1000,475).type == ACT_BLOCK);
    click(1000,287,ACT_FIND,CHUM_BUCKET);
    CHECK(game.panel == NO_PANEL && game.find_index == day_lot_index(d,CHUM_LOT));
    journal();
    click(1000,381,ACT_FIND,SEED_SHOP);
    CHECK(game.panel == NO_PANEL && game.town.objects[game.find_index].kind == SEED_SHOP);
    make(FOOD_KELP);
    journal();
    click(1000,475,ACT_LOT,KELPSHAKE_LOT);
    CHECK(game.tool == PLACE && game.preview.kind == KELPSHAKE);
    for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i) {
        game.preview = (Object){KELPSHAKE,i%TOWN_SIZE,i/TOWN_SIZE};
        if (preview_result(&game) == PLACE_OK) break;
    }
    CHECK(preview_result(&game) == PLACE_OK);
    game.pinned = true;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(d->construction[KELPSHAKE_LOT]);
    journal();
    click(1000,475,ACT_FIND,KELPSHAKE);
    CHECK(game.panel == NO_PANEL && game.find_index == day_lot_index(d,KELPSHAKE_LOT));
    CHECK(day_build_step(d,build_ticks(KELPSHAKE_LOT)));
    make(FOOD_KELP);
    journal();
    click(1000,475,ACT_FIND,KELPSHAKE);
    CHECK(game.panel == NO_PANEL);
    editor_action(&game,(Action){ACT_START_JOB,KELP_SHAKE});
    CHECK(d->kitchen.stock[FOOD_KELP] == 4);
    story_click(&game,game.find_index);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == SHAKE_BAR);
    editor_action(&game,(Action){ACT_START_ALL,KELP_SHAKE});
    int slot = job_slot(SHAKE_BAR,0);
    CHECK(day_step(d,d->kitchen.jobs[slot].ticks));
    CHECK(!d->shakes_made);
    editor_action(&game,(Action){ACT_COLLECT_ALL,slot});
    CHECK(d->shakes_made == 2 && !d->shakes_served);
    editor_action(&game,(Action){ACT_CLOSE,0});
    journal();
    click(1000,569,ACT_RESIDENT,DAVE);
    CHECK(game.panel == NO_PANEL && game.focus_who == DAVE);
    serve(false);
    serve(true);
    reload();
    CHECK(d->shake_window[DAVE] == SHAKE_WINDOW);
    timing_hint();
    serve(false);
    serve(true);
    CHECK(d->kelp_furry && d->fur_ticks[DAVE] == FUR_TICKS);
    journal();
    day_advance(d,FUR_TICKS-1,true);
    CHECK(hit(1000,634).type == ACT_BLOCK);
    editor_action(&game,(Action){ACT_KELP_CLAIM,0});
    CHECK(!d->kelp_reward);
    day_advance(d,1,true);
    reload();
    CHECK(day_kelp_ready(d));
    editor_action(&game,(Action){ACT_KELP_CLAIM,0});
    CHECK(!d->kelp_reward);
    click(180,650,ACT_GUIDE,KELP_PAGE);
    CHECK(game.panel == TASK_PANEL && game.quest_page == KELP_PAGE);
    int coins = d->kitchen.coins, xp = d->kitchen.xp, jelly = d->jelly;
    click(1000,634,ACT_KELP_CLAIM,0);
    CHECK(game.dirty && d->kelp_reward);
    reload();
    journal();
    CHECK(hit(1000,634).type == ACT_BLOCK);
    editor_action(&game,(Action){ACT_KELP_CLAIM,0});
    CHECK(d->kelp_reward && d->kitchen.coins == coins+100 && d->kitchen.xp == xp+25 && d->jelly == jelly+1);
    away_hint();
    restock_hint();
    return 0;
}
