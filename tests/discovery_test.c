/* Headless Story: follow both Toast lessons, deferring journal claims. */
#include "core/city_internal.h"
#include "core/quests.h"
#include "core/talk.h"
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

static void act(ActionType type, int value)
{
    editor_action(&game,(Action){type,value});
}

static void reopen(const char *format)
{
    const char *path = "discovery-test.town";
    FirstDay before = game.day;
    CHECK(day_save(&before,path));
    FILE *file = fopen(path,"rb");
    // The cook has opened the Bakery. Check the original discovery image
    // inside the optional parts wrapper as well as the saved conversation.
    char header[12];
    CHECK(file && fread(header,1,sizeof header,file) == sizeof header);
    CHECK(!fclose(file) && !memcmp(header,"BBF1",4) && !memcmp(header+8,format,4));
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    CHECK(day_load(d,path) && !remove(path));
    CHECK(d->talks == before.talks && d->talks == talk_bit(TALK_BAKERY));
    CHECK(day_town(d,&game.town));
    story_neighbors(&game);
    CHECK(d->quests == before.quests && d->extra_quests == before.extra_quests);
    CHECK(d->kitchen.coins == before.kitchen.coins && d->kitchen.xp == before.kitchen.xp);
    CHECK(d->jelly == before.jelly && d->random == before.random);
    CHECK(!memcmp(d->kitchen.stock,before.kitchen.stock,sizeof d->kitchen.stock));
    CHECK(!memcmp(d->learned,before.learned,sizeof d->learned));
    CHECK(d->croutons_made == before.croutons_made && d->salads_made == before.salads_made);
}

static void drop(int who, int food)
{
    CHECK(day_hungry(&game.day,who));
    if (meal_center(&game,food).x < 0) tray_reveal(&game,food);
    game.pointer = meal_center(&game,food);
    Action tray = menus(&game,&art,false);
    CHECK(tray.type == ACT_MEAL && tray.value == food);
    editor_action(&game,tray);
    CHECK(game.drag_food == food);
    Vector2 p = game.walkers[who].position;
    game.camera.center = project(p.x,p.y);
    Rectangle cloud = wish_box(&game,who);
    game.pointer = (Vector2){cloud.x+cloud.width/2,cloud.y+cloud.height/2};
    Action target = menus(&game,&art,false);
    CHECK(target.type == ACT_RESIDENT && target.value == who);
    story_drop(&game,target.value);
    CHECK(game.drag_food == -1);
}

static void serve(int who)
{
    FirstDay *d = &game.day;
    Wish old = d->wishes[who];
    int stock = d->kitchen.stock[old.food], coins = d->kitchen.coins;
    drop(who,old.food);
    CHECK(d->wishes[who].served == old.served+1 && d->wishes[who].wait > 0);
    CHECK(d->kitchen.stock[old.food] == stock-1 && d->kitchen.coins > coins);
    CHECK(game.meals[who].food == old.food && game.meals[who].left == MEAL_TICKS);
    CHECK(day_valid(d));
    FirstDay after = *d;
    story_drop(&game,who);
    CHECK(!memcmp(&after,d,sizeof after));
}

static void lesson(int who, int product)
{
    FirstDay *d = &game.day;
    CHECK(d->wishes[who].food != TOAST);
    serve(who);
    CHECK(!day_learned(d,product) && d->wishes[who].food == TOAST);
    int wait = d->wishes[who].wait;
    reopen("BBDF");
    CHECK(d->wishes[who].food == TOAST && d->wishes[who].wait == wait);
    day_step(d,wait);
    FirstDay before = *d;
    drop(who,BURGER);
    CHECK(!day_deliver(d,who,d->wishes[who].served-1,NULL));
    CHECK(!memcmp(&before,d,sizeof before));
    serve(who);
    CHECK(day_learned(d,product));
    reopen("BBDF");
    CHECK(day_learned(d,product) && !day_hungry(d,who));
}

static void journal(void)
{
    act(ACT_GUIDE,0);
    act(ACT_QUEST_PAGE,4);
    CHECK(game.panel == TASK_PANEL && game.quest_page == 4);
}

static void reject_claim(int id)
{
    FirstDay before = game.day;
    act(ACT_QUEST_CLAIM,id);
    CHECK(!memcmp(&before,&game.day,sizeof before));
}

static void claim(int step)
{
    FirstDay *d = &game.day;
    CHECK(bakery_ready(d,step));
    int xp = d->kitchen.xp;
    act(ACT_QUEST_CLAIM,BAKERY_FIRST+step);
    CHECK(d->kitchen.xp == xp+bakery_rewards[step].xp && d->quests == 1);
    CHECK(d->extra_quests == (1 << (step+1))-1 && day_valid(d));
    reject_claim(BAKERY_FIRST+step);
}

static void bakery_at(int x, int y)
{
    FirstDay *d = &game.day;
    bool moving = day_built(d,BAKERY_LOT);
    if (moving) act(ACT_MOVE,day_lot_index(d,BAKERY_LOT));
    else act(ACT_LOT,BAKERY_LOT);
    CHECK(game.tool == PLACE && game.preview.kind == BAKERY);
    editor_preview_at(&game,cell_screen(game.camera,x+1,y+1));
    CHECK(preview_result(&game) == PLACE_OK);
    game.pinned = true;
    act(ACT_CONFIRM,0);
    CHECK(game.tool == BROWSE && d->lots[BAKERY_LOT].x == x && d->lots[BAKERY_LOT].y == y);
    if (!moving) {
        CHECK(!bakery_ready(d,0) && !day_recipe(d,TOAST) && !day_slots(d,OVEN));
        story_click(&game,day_lot_index(d,BAKERY_LOT));
        CHECK(game.panel == CONSTRUCTION_PANEL);
        act(ACT_CLOSE,0);
        story_build_step(&game,build_ticks(BAKERY_LOT));
        CHECK(game.panel == TALK_PANEL);
        act(ACT_TALK_SKIP,0);
    }
    CHECK(day_built(d,BAKERY_LOT));
}

static void older_town(void)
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
    d->kitchen.stock[BURGER] = 4;
    d->kitchen.stock[SALAD] = 2;
    d->kitchen.stock[LETTUCE] = 12;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,20,21}));
    story_neighbors(&game);
    serve(DAVE);
    act(ACT_GUIDE,0);
    act(ACT_QUEST_PAGE,1);
    act(ACT_QUEST_CLAIM,0);
    CHECK(d->quests == 1 && !day_recipe(d,TOAST));
    journal();
    reject_claim(BAKERY_FIRST);
    bakery_at(20,9);
    reopen("BBD7");
    CHECK(d->wishes[KRABS].food == BURGER && d->wishes[SPONGEBOB].food == SALAD);
    CHECK(day_recipe(d,TOAST) && !day_recipe(d,JELLIED_TOAST));
    CHECK(!day_recipe(d,CROUTONS) && !day_recipe(d,SEA_SIR_SALAD));
    CHECK(!d->extra_quests && bakery_ready(d,0));
    journal();
    reject_claim(0);
    reject_claim(BAKERY_FIRST+1);
    act(ACT_CLOSE,0);
}

static void cook(int food, int seconds, int yield)
{
    Kitchen *k = &game.day.kitchen;
    int kind = food == SEA_SIR_SALAD ? KRUSTY_KRAB : BAKERY;
    act(ACT_FIND,kind);
    story_click(&game,game.find_index);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == (kind == BAKERY ? OVEN : GRILL));
    int slot = available_slot(&game), stock = k->stock[food];
    CHECK(slot >= 0);
    act(ACT_START_JOB,food);
    CHECK(k->jobs[slot].food == food && k->jobs[slot].ticks == seconds*SIM_HZ);
    day_step(&game.day,seconds*SIM_HZ-1);
    act(ACT_COLLECT,slot);
    CHECK(k->jobs[slot].ticks == 1 && k->stock[food] == stock);
    CHECK(day_step(&game.day,1));
    if (food == CROUTONS && !stock) CHECK(!game.day.croutons_made);
    if (food == SEA_SIR_SALAD) CHECK(!game.day.salads_made);
    act(ACT_COLLECT,slot);
    CHECK(k->jobs[slot].food == -1 && k->stock[food] == stock+yield);
    FirstDay after = game.day;
    act(ACT_COLLECT,slot);
    CHECK(!memcmp(&after,&game.day,sizeof after));
    act(ACT_CLOSE,0);
}

static Action guide_button(ActionType type, int value)
{
    int step = bakery_current(&game.day);
    CHECK(game.panel == TASK_PANEL && game.quest_page == 4 && step >= 0);
    game.pointer = (Vector2){995,277+step*72};
    Action button = menus(&game,&art,false);
    CHECK(button.type == type && button.value == value);
    return button;
}

static void branch_journal(void)
{
    older_town();
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    CityBranch shops[] = {
        {.id=CITY_DYNAMIC,.station=GRILL,.number=2,.at={10,10},.slots=2,.opening=true},
        {.id=CITY_DYNAMIC+1,.station=OVEN,.number=2,.at={23,9},.slots=3,.construction=1}
    };
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < BRANCH_JOB_COUNT; ++j) shops[i].jobs[j].food = -1;
    City city = {.story=d,.attached=true,.branches=shops,.branch_count=2,.branch_capacity=2};
    game.city = &city;
    CityBranch *grill = &shops[0], *oven = &shops[1];
    journal();
    claim(0);
    guide_button(ACT_RESIDENT,KRABS);
    CHECK(day_deliver(d,KRABS,0,NULL) && d->wishes[KRABS].food == TOAST);
    day_step(d,d->wishes[KRABS].wait);
    for (int i = 0; i < day_slots(d,OVEN); ++i) CHECK(day_start(d,job_slot(OVEN,i),BUN));
    guide_button(ACT_FIND,BAKERY);
    oven->construction = 0;
    Action locate = guide_button(ACT_BRANCH_FIND,1);
    act(ACT_QUEST_PAGE,1);
    editor_action(&game,locate);
    CHECK(game.panel == TASK_PANEL && game.quest_page == 1);
    act(ACT_QUEST_PAGE,4);
    act(ACT_BRANCH_FIND,0); // Wrong address on the right page.
    CHECK(game.panel == TASK_PANEL);
    CHECK(branch_start(&city,oven->id,2,TOAST) && branch_jobs_step(oven,30*SIM_HZ,false));
    FirstDay before = *d;
    editor_action(&game,guide_button(ACT_BRANCH_FIND,1));
    CHECK(game.panel == NO_PANEL && game.house_highlight && game.house_selected == oven->id);
    CHECK(!memcmp(&before,d,sizeof before) && !oven->jobs[2].ticks && oven->jobs[2].food == TOAST);
    CHECK(branch_collect(&city,oven->id,2) && !day_recipe(d,CROUTONS));
    journal();
    editor_action(&game,locate); // Now the journal points to the teacher.
    guide_button(ACT_RESIDENT,KRABS);
    CHECK(day_deliver(d,KRABS,1,NULL));
    claim(1);

    // Both bakeries are baking Croutons. A local boost changes the first pickup.
    k->stock[TOAST] = 3;
    guide_button(ACT_BRANCH_FIND,1);
    int slot = job_slot(OVEN,0);
    CHECK(day_production_step(d,180*SIM_HZ,false) && day_collect(d,slot));
    CHECK(day_start(d,slot,CROUTONS) && branch_start(&city,oven->id,1,CROUTONS));
    guide_button(ACT_FIND,BAKERY);
    CHECK(day_collect(d,job_slot(OVEN,2))); // A free slot should not divert a running batch.
    CHECK(branch_boost(&city,oven->id,5));
    guide_button(ACT_BRANCH_FIND,1);
    CHECK(branch_jobs_step(oven,40*SIM_HZ,false));
    guide_button(ACT_BRANCH_FIND,1);
    CHECK(branch_collect(&city,oven->id,1) && !branch_collect(&city,oven->id,1));
    CHECK(d->croutons_made == 1 && !day_recipe(d,SEA_SIR_SALAD));
    claim(2);
    guide_button(ACT_RESIDENT,SPONGEBOB);
    CHECK(day_deliver(d,SPONGEBOB,0,NULL) && d->wishes[SPONGEBOB].food == TOAST);
    day_step(d,d->wishes[SPONGEBOB].wait);
    guide_button(ACT_RESIDENT,SPONGEBOB);
    CHECK(day_deliver(d,SPONGEBOB,1,NULL));
    claim(3);

    CHECK(day_collect(d,slot));
    --k->stock[LETTUCE];
    guide_button(ACT_FIND,SEED_SHOP);
    ++k->stock[LETTUCE];
    for (int i = 0; i < day_slots(d,GRILL); ++i) CHECK(day_start(d,job_slot(GRILL,i),PATTY));
    guide_button(ACT_FIND,KRUSTY_KRAB);
    CHECK(city_branch_welcome(&city,grill->id));
    guide_button(ACT_BRANCH_FIND,0);
    CHECK(branch_start(&city,grill->id,1,SEA_SIR_SALAD));
    guide_button(ACT_BRANCH_FIND,0); // Ingredients are committed to the running job.
    CHECK(branch_jobs_step(grill,900*SIM_HZ,false));
    editor_action(&game,guide_button(ACT_BRANCH_FIND,0));
    CHECK(game.panel == NO_PANEL && game.house_highlight && game.house_selected == grill->id);
    CHECK(branch_collect(&city,grill->id,1) && !branch_collect(&city,grill->id,1));
    CHECK(d->salads_made == 1 && k->stock[SEA_SIR_SALAD] == 1);
    journal();
    claim(4);
    act(ACT_BRANCH_FIND,0);
    CHECK(game.panel == TASK_PANEL && bakery_current(d) == -1);
    game.city = NULL;
}

int main(void)
{
    older_town();
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    for (int i = 0; i < 4; ++i) cook(TOAST,30,1);
    CHECK(!day_can_start(d,job_slot(OVEN,0),CROUTONS));
    lesson(KRABS,93);
    CHECK(day_recipe(d,CROUTONS) && !day_learned(d,31) && !d->extra_quests);
    journal();
    reject_claim(BAKERY_FIRST+1); // Learned, but the previous claim is pending.
    claim(0);
    claim(1);
    reject_claim(BAKERY_FIRST+2);
    act(ACT_CLOSE,0);
    cook(CROUTONS,80,8);
    CHECK(k->stock[TOAST] == 2 && d->croutons_made == 1);
    CHECK(d->wishes[SPONGEBOB].food == SALAD && !day_recipe(d,SEA_SIR_SALAD));
    reopen("BBDF");
    lesson(SPONGEBOB,31); // Last eligible recipe, even with step 2 unclaimed.
    CHECK(d->learned[0] == 93 && d->learned[1] == 31 && day_recipe(d,SEA_SIR_SALAD));
    CHECK(!day_can_start(d,job_slot(GRILL,0),SEA_SIR_SALAD));
    cook(CROUTONS,80,8);
    CHECK(!k->stock[TOAST] && d->croutons_made == 2);
    journal();
    claim(2);
    claim(3);
    reject_claim(BAKERY_FIRST+4);
    act(ACT_CLOSE,0);
    cook(SEA_SIR_SALAD,900,1);
    CHECK(!k->stock[LETTUCE] && k->stock[CROUTONS] == 4 && d->salads_made == 1);
    bakery_at(23,9);
    reopen("BBDF");
    journal();
    claim(4);
    act(ACT_CLOSE,0);
    bakery_at(20,9);
    reopen("BBDF");
    journal();
    CHECK(bakery_current(d) == -1);
    for (int i = 0; i < BAKERY_STEPS; ++i) reject_claim(BAKERY_FIRST+i);
    act(ACT_CLOSE,0);

    // Replay a matching Toast request with an empty discovery pool.
    cook(TOAST,30,1);
    d->wishes[KRABS].food = TOAST;
    CHECK(day_valid(d));
    serve(KRABS);
    CHECK(d->learned[0] == 93 && d->learned[1] == 31 && bakery_current(d) == -1);
    CHECK(!k->stock[TOAST] && k->stock[SEA_SIR_SALAD] == 1 && k->stock[CROUTONS] == 4);
    branch_journal();
    return 0;
}
