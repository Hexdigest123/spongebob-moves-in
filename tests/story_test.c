/* Story integration: exercise real HUD hit areas without opening a window. */
#include "editor.h"
#include "core/level.h"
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

static void act(ActionType type, int value)
{
    editor_action(&game,(Action){type,value});
}

static void check_placement(void)
{
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    CHECK(day_town(&game.day,&game.town));
    story_camera(&game.camera);
    camera_pan(&game.camera,(Vector2){83,-36});
    TownCamera before = game.camera;
    act(ACT_GUIDE,0);
    CHECK(game.panel == TASK_PANEL && game.tool == BROWSE && game.town.count == DAY_OPENING);
    game.pointer = (Vector2){980,289};
    Ui ui = {&game,&art,false,true,{0}};
    task_panel(&ui);
    editor_action(&game,ui.act);
    CHECK(game.tool == PLACE && !game.pinned && game.preview.kind == PINEAPPLE);
    CHECK(game.camera.center.x == before.center.x && game.camera.center.y == before.center.y);
    act(ACT_CONFIRM,0);
    CHECK(!day_built(&game.day,PINEAPPLE_LOT));
    editor_preview_at(&game,cell_screen(game.camera,11.5f,22.5f));
    game.pinned = true;
    act(ACT_CONFIRM,0);
    CHECK(game.tool == BROWSE && game.day.lots[PINEAPPLE_LOT].x == 11);
    CHECK(game.day.lots[PINEAPPLE_LOT].y == 22 && game.day.kitchen.coins == 100);
    CHECK(day_lot_index(&game.day,PINEAPPLE_LOT) == DAY_OPENING);
    CHECK(!day_unlocked(&game.day,PINEAPPLE_LOT) && !day_present(&game.day,SPONGEBOB));
    act(ACT_LOT,PINEAPPLE_LOT);
    CHECK(game.tool == BROWSE && game.town.count == DAY_OPENING+1);
    story_build_step(&game,30*SIM_HZ-1);
    CHECK(game.day.construction[PINEAPPLE_LOT] == 1 && !game.day.kitchen.xp);
    CHECK(!day_start(&game.day,0,LETTUCE) && day_rent_left(&game.day,SPONGEBOB) == -1);
    story_build_step(&game,1);
    CHECK(day_present(&game.day,SPONGEBOB) && game.day.kitchen.coins == 110);
    CHECK(game.panel == TALK_PANEL);
    act(ACT_TALK_SKIP,0);
    act(ACT_MOVE,-1);
    CHECK(game.tool == RELOCATE);
    game.pointer = cell_screen(game.camera,11.5f,22.5f);
    story_click(&game,DAY_OPENING);
    CHECK(game.moving == DAY_OPENING && !game.pinned && preview_result(&game) == PLACE_OK);
    editor_preview_at(&game,cell_screen(game.camera,3.5f,4.5f));
    CHECK(preview_result(&game) == PLACE_OUTSIDE);
    act(ACT_CLOSE,0);
    CHECK(game.moving == -1 && game.selected == -1 && game.tool == BROWSE);
    CHECK(game.day.lots[PINEAPPLE_LOT].x == 11);
}

static void build_through_bakery(void)
{
    FirstDay *d = &game.day;
    d->harvests = 63;
    d->kitchen.coins = 250;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&game.town,(Object){BAKERY,20,9}));
}

static void check_home_spots(void)
{
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    build_through_bakery();
    story_neighbors(&game);
    CHECK(game.neighbors[SPONGEBOB].x == 14 && game.neighbors[SPONGEBOB].y == 23);

    // The turned shop's 5x3 footprint hides the old spot. Its origin alone
    // would leave that cell clear. Check the original scan's choices with
    // and without a City, including the tie on either side of the road cut.
    CHECK(game.town.objects[2].kind == SEED_SHOP);
    CHECK(day_move_facing(d,&game.town,2,(Cell){10,24},1));
    CHECK(story_layout_changed(&game,SEED_SHOP));
    CHECK(game.neighbors[SPONGEBOB].x == 14 && game.neighbors[SPONGEBOB].y == 22);
    CHECK(game.neighbors[KRABS].x == 16 && game.neighbors[KRABS].y == 19);
    game.city = city_import(d,42);
    CHECK(game.city && city_attach(game.city,d));
    CHECK(day_road(d,&game.town,(Cell){16,19},false));
    CHECK(story_layout_changed(&game,-1));
    CHECK(game.neighbors[KRABS].x == 15 && game.neighbors[KRABS].y == 19);
    CHECK(game.neighbors[SPONGEBOB].x == 14 && game.neighbors[SPONGEBOB].y == 22);
    CHECK(game.neighbors[DAVE].x == 23 && game.neighbors[DAVE].y == 19);
    city_free(game.city);
    game.city = NULL;
}

static void check_parcels(void)
{
    FirstDay *d = &game.day;
    build_through_bakery();
    int coins = d->kitchen.coins, xp = d->kitchen.xp;
    act(ACT_LAND,0);
    game.pointer = (Vector2){548,325};
    Ui ui = {&game,&art,false,true,{0}};
    land_panel(&ui);
    editor_action(&game,ui.act);
    CHECK(game.panel == LAND_PANEL && game.parcel == 1 && day_expansions(d) == 0);
    act(ACT_EXPAND,2); // A stale confirmation cannot buy another parcel.
    CHECK(!day_expansions(d));
    game.pointer = (Vector2){985,570};
    land_panel(&ui);
    editor_action(&game,ui.act);
    CHECK(day_expansions(d) == 1 && d->kitchen.coins == coins && d->kitchen.xp == xp+25);
    CHECK(game.panel == NO_PANEL && game.dirty && day_price(d) == 50);
    act(ACT_MOVE,DAY_OPENING);
    editor_preview_at(&game,cell_screen(game.camera,12.5f,3.5f));
    game.pinned = true;
    act(ACT_CONFIRM,0);
    CHECK(d->lots[PINEAPPLE_LOT].y == 3 && d->kitchen.coins == coins && d->kitchen.xp == xp+25);
    Cell sponge = game.neighbors[SPONGEBOB];
    CHECK(sponge.y < DAY_EDGE && town_at(&game.town,footprints,sponge) == -1);
}

static void check_bubbles(void)
{
    FirstDay *d = &game.day;
    const int jobs[START_JOBS] = {LETTUCE,TOMATO,ONION,PATTY,KETCHUP,BUN,BUN,BUN};
    for (int i = 0; i < START_JOBS; ++i) CHECK(day_start(d,i,jobs[i]));
    day_step(d,RENT_TICKS);
    CHECK(day_valid(d));
    act(ACT_MOVE,4);
    editor_preview_at(&game,cell_screen(game.camera,22,23));
    game.pinned = true;
    act(ACT_CONFIRM,0);
    CHECK(game.tool == BROWSE && d->opening[4].y == 23);
    camera_home(&game.camera);
    game.camera.zoom = ZOOM_MIN;
    // At low zoom all nine targets must be individually hittable, including
    // all three oven jobs. Scan in design units without assuming a layout.
    Ui ui = {&game,&art,false,true,{0}};
    Vector2 targets[START_JOBS+1] = {0};
    for (int y = 124; y < 570; y += 20) {
        for (int x = 10; x < VIEW_W; x += 20) {
            game.pointer = (Vector2){x,y};
            ui.act = (Action){0};
            pickup_bubbles(&ui);
            if (ui.act.type == ACT_COLLECT) {
                CHECK(ui.act.value >= 0 && ui.act.value < START_JOBS);
                targets[ui.act.value] = game.pointer;
            }
            if (ui.act.type == ACT_RENT) targets[START_JOBS] = game.pointer;
        }
    }
    for (int i = 0; i <= START_JOBS; ++i) CHECK(targets[i].x > 0);
    game.pointer = targets[1];
    ui.act = (Action){0};
    pickup_bubbles(&ui);
    CHECK(ui.act.type == ACT_COLLECT && ui.act.value == 1);
    int stock = d->kitchen.stock[TOMATO];
    editor_action(&game,ui.act);
    editor_action(&game,ui.act);
    CHECK(game.pickups.count == 1 && game.pickups.bursts[0].food == TOMATO);
    CHECK(d->kitchen.stock[TOMATO] == stock+2 && d->kitchen.jobs[0].food == LETTUCE);
    CHECK(d->kitchen.jobs[1].food == -1 && d->kitchen.jobs[2].food == ONION);
    int coins = d->kitchen.coins;
    act(ACT_RENT,0);
    act(ACT_RENT,0);
    CHECK(game.pickups.count == 2 && d->kitchen.coins == coins+10 && d->rent == RENT_TICKS);
    FirstDay before = *d;
    act(ACT_GUIDE,0);
    CHECK(game.panel == TASK_PANEL && memcmp(d,&before,sizeof before) == 0);
}

static void check_stations(void)
{
    act(ACT_FIND,KRUSTY_KRAB);
    CHECK(game.panel == NO_PANEL && game.find_left > 0);
    story_click(&game,game.find_index);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == GRILL);
    // Clicks on the former tab row must not switch buildings.
    Ui ui = {&game,&art,false,true,{ACT_BLOCK,0}};
    game.pointer = (Vector2){196,119};
    production_panel(&ui);
    CHECK(ui.act.type == ACT_BLOCK);
    act(ACT_COLLECT,5);
    CHECK(game.day.kitchen.jobs[5].food == BUN);
    act(ACT_CLOSE,0);
    story_click(&game,3);
    CHECK(game.panel == PRODUCTION_PANEL && game.slot == 0 && available_slot(&game) == -1);
    act(ACT_START_JOB,TOMATO);
    CHECK(game.day.kitchen.jobs[1].food == -1);
    act(ACT_COLLECT,0);
    CHECK(available_slot(&game) == 0);
    act(ACT_START_JOB,TOMATO);
    CHECK(game.day.kitchen.jobs[0].food == TOMATO && available_slot(&game) == -1);
    act(ACT_CLOSE,0);
    story_click(&game,2);
    CHECK(game.station == FARM && available_slot(&game) == 1);
    act(ACT_CLOSE,0);
    story_click(&game,day_lot_index(&game.day,BAKERY_LOT));
    CHECK(game.station == OVEN && game.panel == PRODUCTION_PANEL);
    act(ACT_CLOSE,0);
}

static void check_serving(void)
{
    FirstDay *d = &game.day;
    act(ACT_MEAL,SALAD);
    CHECK(game.drag_food < 0);
    d->kitchen.stock[BURGER] = d->kitchen.stock[SALAD] = 2;
    day_step(d,d->wishes[DAVE].wait);
    CHECK(day_hungry(d,DAVE));
    int meal = d->wishes[DAVE].food;
    int other = meal == SALAD ? BURGER : SALAD;
    FirstDay before = *d;
    act(ACT_RESIDENT,DAVE);
    CHECK(game.panel == NO_PANEL && game.focus_who == DAVE);
    act(ACT_MEAL,other);
    story_drop(&game,DAVE);
    CHECK(game.drag_food < 0 && !memcmp(d,&before,sizeof before));
    act(ACT_MEAL,meal);
    story_drop(&game,-1);
    CHECK(game.drag_food < 0 && !memcmp(d,&before,sizeof before));
    Ui ui = {&game,&art,false,true,{0}};
    if (meal_center(&game,meal).x < 0) tray_reveal(&game,meal);
    game.pointer = meal_center(&game,meal);
    meal_tray(&ui);
    CHECK(ui.act.type == ACT_MEAL && ui.act.value == meal);
    editor_action(&game,ui.act);
    CHECK(game.drag_food == meal && d->kitchen.stock[meal] == 2);
    // A tall sprite can obscure a street. Dragging brings recipients to
    // the front, so the body remains just as usable as the wish itself.
    game.walkers[DAVE].position = (Vector2){13,15};
    Rectangle body = resident_box(&game,DAVE);
    game.pointer = (Vector2){body.x+body.width/2,body.y+body.height/2};
    CHECK(pick_object(&game,&art,game.pointer) >= 0);
    wish_markers(&ui);
    CHECK(ui.act.type == ACT_RESIDENT && ui.act.value == DAVE);
    Rectangle wish = wish_box(&game,DAVE);
    game.pointer = (Vector2){wish.x+wish.width/2,wish.y+wish.height/2};
    wish_markers(&ui);
    CHECK(ui.act.type == ACT_RESIDENT && ui.act.value == DAVE);
    story_drop(&game,ui.act.value);
    story_drop(&game,ui.act.value);
    CHECK(d->wishes[DAVE].served == before.wishes[DAVE].served+1 && !day_hungry(d,DAVE));
    CHECK(d->kitchen.coins > before.kitchen.coins && d->kitchen.stock[meal] == 1);
    CHECK(game.meals[DAVE].left == MEAL_TICKS && game.meals[DAVE].food == meal);
    CHECK(game.drag_food < 0 && game.panel == NO_PANEL);
    // Serving again mid-bite must not cut off the first resident, switch
    // the food to the next wish or release either walker prematurely.
    game.fast = true;
    walk_step(&game,12);
    int second = d->wishes[KRABS].food;
    act(ACT_MEAL,second);
    story_drop(&game,KRABS);
    CHECK(game.meals[KRABS].left == MEAL_TICKS && game.meals[KRABS].food == second);
    CHECK(game.meals[DAVE].left == MEAL_TICKS-12 && game.meals[DAVE].food == meal);
    walk_step(&game,MEAL_TICKS-12);
    CHECK(!game.meals[DAVE].left && game.meals[KRABS].left == 12);
    walk_step(&game,12);
    CHECK(!game.meals[KRABS].left);
}

// Find an enabled control through the same modal/HUD hit pass as input.
static Action find_control(ActionType type, int value)
{
    for (int y = 10; y < VIEW_H; y += 20)
        for (int x = 10; x < VIEW_W; x += 20) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type == type && (value < 0 || hit.value == value)) return hit;
        }
    fprintf(stderr,"No enabled control for action %d, value %d\n",type,value);
    exit(EXIT_FAILURE);
}

static void check_land_journal(void)
{
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    day_init(d);
    game.city = city_import(d,1234);
    CHECK(city_attach(game.city,d));
    CHECK(day_town(d,&game.town));
    act(ACT_GUIDE,0);
    act(ACT_QUEST_PAGE,2); // Sandy's land goal is available from the start.
    editor_action(&game,find_control(ACT_LAND,0));
    CHECK(game.panel == LAND_PANEL);
    act(ACT_PARCEL,1);
    editor_action(&game,find_control(ACT_EXPAND,-1));
    CHECK(game.panel == NO_PANEL && day_expansions(d) == 1 && d->kitchen.coins == 100 && d->kitchen.xp == 25);
    act(ACT_GUIDE,0);
    editor_action(&game,find_control(ACT_LOT,PINEAPPLE_LOT));
    CHECK(game.tool == PLACE && game.preview.kind == PINEAPPLE);
    act(ACT_CLOSE,0);

    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    build_through_bakery();
    d->kitchen.coins = 100000;
    for (int y = -1; y >= -12; --y) {
        CityQuote quote;
        CHECK(city_quote(game.city,(Cell){1,y},&quote) && city_purchase(game.city,quote));
    }
    CHECK(day_expansions(d) == 13 && day_price(d) > 0);
    d->kitchen.xp = passport_xp(PASSPORT_FIRST);
    act(ACT_LEVEL,0);
    act(ACT_PASSPORT,0);
    editor_action(&game,find_control(ACT_GUIDE,0));
    CHECK(game.panel == TASK_PANEL);
    editor_action(&game,find_control(ACT_FIND_SCENERY,0));
    CHECK(game.locate_scenery && game.panel == NO_PANEL);
    act(ACT_GUIDE,0);
    editor_action(&game,find_control(ACT_LAND,0));
    CHECK(game.panel == LAND_PANEL);
    city_free(game.city);
    game.city = NULL;
}

static void check_clearing(void)
{
    // Use the exposed clam and its sprout from the picking fixture.
    const Cell root = {26,9};
    static unsigned char pixel[] = {255,255,255,255};
    art.objects[CLAM] = art.objects[SPROUT] = (Texture2D){.id=1,.width=1,.height=1};
    art.masks[CLAM] = art.masks[SPROUT] =
        (Image){pixel,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    FirstDay expanded = game.day;
    game_init(&game);
    game.mode = STORY;
    game.camera = (TownCamera){project(root.x,root.y),ZOOM_MAX};
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    SceneryHit piece;
    CHECK(scenery_piece(&game,&art,root,0,&piece));
    Rectangle b = piece.box;
    Vector2 clam = {b.x+b.width/2,b.y+b.height/2};
    game.pointer = clam;
    CHECK(story_scenery(&game,&art,true));
    CHECK(game.panel == NO_PANEL && game.message_time > 0 && !day_has_cleared(d));

    *d = expanded;
    CHECK(day_town(d,&game.town));
    CHECK(pick_object(&game,&art,clam) < 0 && menus(&game,&art,false).type == ACT_NONE);
    CHECK(story_scenery(&game,&art,true));
    CHECK(game.panel == CLEAR_PANEL && game.clear_kind == CLAM && game.clear_part == 0);
    game.pointer = (Vector2){1,1}; // Outside the offer cancels.
    Action cancel = menus(&game,&art,false);
    CHECK(cancel.type == ACT_CLOSE);
    editor_action(&game,cancel);
    CHECK(game.panel == NO_PANEL && !memcmp(d,&expanded,sizeof expanded));

    game.pointer = clam;
    CHECK(story_scenery(&game,&art,true));
    Action confirm = find_control(ACT_CLEAR,-1);
    editor_action(&game,confirm);
    editor_action(&game,confirm);
    CHECK(game.panel == NO_PANEL && day_cleared(d,root,0) && !day_cleared(d,root,1));
    CHECK(expanded.kitchen.xp < 155 && d->kitchen.xp >= 155);
    CHECK(d->kitchen.coins == expanded.kitchen.coins-5+25+115 && d->kitchen.xp == expanded.kitchen.xp+30);
    CHECK(d->jelly >= expanded.jelly+11 && d->jelly <= expanded.jelly+12);
    CHECK(game.pickups.count == 1 && game.pickups.bursts[0].jelly == d->jelly-expanded.jelly-10);
    level_feedback(&game,level_progress(&expanded));
    CHECK(game.level_ticks == 4*SIM_HZ && game.level_bonus.coins == 115 && game.level_bonus.jelly == 10);

    CHECK(scenery_piece(&game,&art,root,1,&piece));
    b = piece.box;
    game.pointer = (Vector2){b.x+b.width/2,b.y+b.height/2};
    CHECK(story_scenery(&game,&art,true));
    CHECK(game.panel == CLEAR_PANEL && game.clear_kind == SPROUT && game.clear_part == 1);
    int coins = d->kitchen.coins, xp = d->kitchen.xp, jelly = d->jelly;
    editor_action(&game,find_control(ACT_CLEAR,-1));
    int slot = day_clearing(d,root,1);
    CHECK(game.panel == NO_PANEL && slot >= 0 && d->clearing[slot].ticks == 15*SIM_HZ);
    CHECK(d->kitchen.coins == coins-5 && d->kitchen.xp == xp && d->jelly == jelly);
    Action timer = find_control(ACT_CLEAR_JOB,slot);
    CHECK(timer.value == slot);
    game.message_time = 0;
    editor_action(&game,timer);
    CHECK(game.message_time > 0 && !day_cleared(d,root,1) && game.pickups.count == 1);
    day_step(d,15*SIM_HZ);
    CHECK(!d->clearing[slot].ticks && !day_cleared(d,root,1) && d->kitchen.xp == xp);
    Action ready = menus(&game,&art,false); // Same target after the timer expires.
    CHECK(ready.type == ACT_CLEAR_JOB && ready.value == slot);
    editor_action(&game,ready);
    CHECK(day_cleared(d,root,1) && day_clearing(d,root,1) == -1);
    CHECK(d->kitchen.coins == coins-5 && d->kitchen.xp == xp+5);
    CHECK(d->jelly >= jelly && d->jelly <= jelly+1);
    CHECK(menus(&game,&art,false).type != ACT_CLEAR_JOB);
    FirstDay collected = *d;
    editor_action(&game,ready);
    CHECK(!memcmp(d,&collected,sizeof collected) && game.pickups.count == 2);
}

static int confirm_at(int kind, Cell cell, int cost, int arrival)
{
    CHECK(game.tool == PLACE && !game.pinned && game.preview.kind == kind);
    CHECK(!game.arrivals);
    int coins = game.day.kitchen.coins, old_xp = game.day.kitchen.xp;
    game.camera.center = project(cell.x,cell.y);
    editor_preview_at(&game,cell_screen(game.camera,cell.x+(footprints[kind].w-1)*.5f,
                                                    cell.y+(footprints[kind].h-1)*.5f));
    CHECK(preview_result(&game) == PLACE_OK);
    game.pinned = true;
    editor_action(&game,find_control(ACT_CONFIRM,0));
    CHECK(!game.arrivals && game.day.kitchen.coins == coins-cost);
    if (arrival) {
        int lot = day_home_lot(arrival);
        CHECK(!day_present(&game.day,arrival) && game.day.kitchen.xp == old_xp);
        CHECK(day_lot_index(&game.day,lot) >= 0 && !day_unlocked(&game.day,lot));
        story_build_step(&game,build_ticks(lot));
        CHECK(day_present(&game.day,arrival) && game.day.kitchen.xp == old_xp+10);
    }
    CHECK(game.tool == BROWSE && game.day.kitchen.coins == coins-cost+level_rewards(old_xp,game.day.kitchen.xp).coins);
    CHECK(game.arrivals == (arrival ? 1u<<arrival : 0) && day_valid(&game.day));
    game.arrivals = 0; // Consume the queued events as the desktop loop would.
    int index = town_at(&game.town,footprints,cell);
    CHECK(index >= 0 && game.town.objects[index].kind == kind);
    return index;
}

static int purchase(int offer, int kind, Cell cell, int price, int arrival)
{
    int coins = game.day.kitchen.coins;
    act(ACT_BUILD,0);
    editor_action(&game,find_control(ACT_LOT,offer));
    CHECK(game.moving == -1 && game.day.kitchen.coins == coins && price > 0);
    return confirm_at(kind,cell,price,arrival);
}

static void fill_station(int kind, Station station, int first, int count, int food)
{
    act(ACT_FIND,kind);
    story_click(&game,game.find_index);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == station);
    CHECK(day_slots(&game.day,station) == count);
    for (int i = first; i < count; ++i) {
        int slot = job_slot(station,i);
        CHECK(slot >= 0 && available_slot(&game) == slot);
        editor_action(&game,find_control(ACT_START_JOB,food));
        CHECK(game.day.kitchen.jobs[slot].food == food);
    }
    CHECK(available_slot(&game) == -1);
    act(ACT_CLOSE,0);
}

static void collect_station(int kind, Station station)
{
    Kitchen *k = &game.day.kitchen;
    act(ACT_FIND,kind);
    story_click(&game,game.find_index);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == station);
    for (int i = day_slots(&game.day,station)-1; i >= 0; --i) {
        int slot = job_slot(station,i);
        CHECK(slot >= 0 && k->jobs[slot].food >= 0 && !k->jobs[slot].ticks);
        int food = k->jobs[slot].food, stock = k->stock[food];
        editor_action(&game,find_control(ACT_COLLECT,slot));
        CHECK(k->jobs[slot].food == -1 && k->stock[food] == stock+recipes[food].yield);
    }
    act(ACT_CLOSE,0);
}

static void check_growth(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    build_through_bakery();
    d->kitchen.coins = 10000;
    CHECK(day_expand(d,1));
    CHECK(!day_unlocked(d,SQUIDWARD_LOT) && !day_unlocked(d,PATRICK_LOT));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_has_cleared(d) && day_plot_limit(d) == 3);
    story_neighbors(&game);
    editor_action(&game,find_control(ACT_LEVEL,0));
    CHECK(game.panel == LEVEL_PANEL);
    editor_action(&game,find_control(ACT_GUIDE,0));
    CHECK(game.panel == TASK_PANEL);
    act(ACT_CLOSE,0);
    editor_action(&game,find_control(ACT_LEVEL,0));
    CHECK(game.panel == LEVEL_PANEL);
    editor_action(&game,find_control(ACT_BUILD,0));
    CHECK(game.panel == BUILD_PANEL);
    act(ACT_CLOSE,0);
    fill_station(KRUSTY_KRAB,GRILL,0,2,PATTY);
    fill_station(BAKERY,OVEN,0,3,BUN);

    int house = purchase(SQUIDWARD_LOT,MOAI,(Cell){10,1},SQUIDWARD_PRICE,SQUIDWARD);
    CHECK(day_lot_index(d,SQUIDWARD_LOT) == house && day_lot_index(d,PATRICK_LOT) == -1);
    CHECK(day_present(d,SQUIDWARD) && !day_present(d,PATRICK));
    CHECK(day_plot_limit(d) == 4 && day_slots(d,FARM) == 3);
    fill_station(KRUSTY_KRAB,GRILL,2,3,PATTY);
    CHECK(day_slots(d,OVEN) == 3);
    day_step(d,SIM_HZ);
    int rent = day_rent_left(d,SQUIDWARD);
    act(ACT_BUILD,0);
    editor_action(&game,find_control(ACT_MOVE,house));
    confirm_at(MOAI,(Cell){12,1},0,0);
    CHECK(day_rent_left(d,SQUIDWARD) == rent);

    int plot = purchase(PLOT_OFFER,GARDEN,(Cell){9,5},day_plot_price(d),0);
    int fourth = job_slot(FARM,3);
    CHECK(day_slots(d,FARM) == 4 && fourth >= 0);
    story_click(&game,plot);
    CHECK(game.panel == PRODUCTION_PANEL && game.slot == fourth && available_slot(&game) == fourth);
    editor_action(&game,find_control(ACT_START_JOB,ONION));
    CHECK(available_slot(&game) == -1);
    act(ACT_START_JOB,TOMATO);
    CHECK(d->kitchen.jobs[0].food == -1);
    act(ACT_CLOSE,0);
    day_step(d,SIM_HZ);
    Job growing = d->kitchen.jobs[fourth];
    CHECK(growing.food == ONION && growing.ticks > 0);
    act(ACT_MOVE,-1);
    story_click(&game,plot);
    Cell moved = {9,6};
    confirm_at(GARDEN,moved,0,0);

    // Inserting Patrick can change both live object indices. Reopen by map position.
    house = purchase(PATRICK_LOT,ROCK_HOME,(Cell){15,1},PATRICK_PRICE,PATRICK);
    CHECK(day_lot_index(d,PATRICK_LOT) == house && day_present(d,PATRICK));
    CHECK(day_plot_limit(d) == 5 && day_slots(d,FARM) == 4);
    act(ACT_MOVE,-1);
    story_click(&game,house);
    confirm_at(ROCK_HOME,(Cell){15,3},0,0);
    story_click(&game,town_at(&game.town,footprints,moved));
    CHECK(game.panel == PRODUCTION_PANEL && game.slot == fourth && available_slot(&game) == -1);
    CHECK(d->kitchen.jobs[fourth].food == ONION && d->kitchen.jobs[fourth].ticks == growing.ticks);
    act(ACT_CLOSE,0);
    fill_station(KRUSTY_KRAB,GRILL,3,4,PATTY);
    fill_station(BAKERY,OVEN,3,4,BUN);
    purchase(PLOT_OFFER,GARDEN,(Cell){10,6},day_plot_price(d),0);

    const int milestones[] = {25,40,55,75,100,125,150};
    for (int limit = 6; limit <= PLOT_COUNT; ++limit) {
        int wishes = milestones[limit-6];
        Wish *wish = &d->wishes[KRABS];
        day_step(d,wish->wait);
        d->growth_orders = wishes-1;
        wish->served = d->growth_orders;
        CHECK(day_plot_limit(d) == limit-1);
        ++d->kitchen.stock[wish->food];
        CHECK(day_deliver(d,KRABS,wish->served,NULL));
        CHECK(d->growth_orders == wishes && day_fulfilled(d) == wishes+1);
        CHECK(day_plot_limit(d) == limit && day_slots(d,FARM) == limit-1);
        if (limit == 8 || limit == 12) {
            int count = limit == 8 ? 5 : 6;
            fill_station(KRUSTY_KRAB,GRILL,count-1,count,PATTY);
            fill_station(BAKERY,OVEN,count-1,count,BUN);
        }
        purchase(PLOT_OFFER,GARDEN,(Cell){5+limit,6},day_plot_price(d),0);
    }
    CHECK(day_slots(d,FARM) == PLOT_COUNT && day_plot_price(d) == 0);
    day_step(d,180*SIM_HZ);
    story_click(&game,town_at(&game.town,footprints,moved));
    CHECK(game.slot == fourth);
    editor_action(&game,find_control(ACT_COLLECT,fourth));
    CHECK(available_slot(&game) == fourth);
    act(ACT_CLOSE,0);
    fill_station(SEED_SHOP,FARM,0,PLOT_COUNT,TOMATO);
    day_step(d,40*SIM_HZ);
    collect_station(SEED_SHOP,FARM);
    collect_station(KRUSTY_KRAB,GRILL);
    collect_station(BAKERY,OVEN);
    CHECK(day_valid(d));
}

static void check_celebrations(void)
{
    game_init(&game);
    game.mode = STORY;
    game.fast = true;
    FirstDay *d = &game.day;
    day_init(d);
    d->lots[BAKERY_LOT] = (Cell){10,10};
    d->neptune_joined = 1;
    d->gene_joined = 1;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        int lot = day_home_lot(i);
        if (lot >= 0) d->lots[lot] = (Cell){12+i%4*4,12+i/4*4};
    }
    // Serve Dave first to open the other wishes, then overlap all the meals.
    for (int n = 0; n < RESIDENT_COUNT; ++n) {
        int i = (DAVE+n)%RESIDENT_COUNT;
        int food = d->wishes[i].food;
        game.drag_food = food;
        d->kitchen.stock[food] = 1;
        story_drop(&game,i);
        CHECK(game.meals[i].left == MEAL_TICKS && !game.celebration_left[i]);
    }
    FirstDay paid = *d;
    game.panel = TASK_PANEL; // Holds strolling, but the live clock still runs.
    walk_step(&game,MEAL_TICKS);
    CHECK(game.clarinet_left == CLARINET_TICKS);
    CHECK(celebration_frame(&game,KRABS) == 0);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        bool ordinary = i == DAVE || i == JUDY || i == HARRY || i == SQUIDWARD ||
                        is_bot(i) || is_officer(i) || is_household(i);
        CHECK(!game.meals[i].left && game.celebration_left[i] == (ordinary ? 0 : 54));
        if (!ordinary) CHECK(!ui_activity_available(&game,i));
    }
    walk_step(&game,0);
    game.clock.remainder = .5;
    walk_step(&game,53);
    CHECK(celebration_frame(&game,KRABS) == 53.5f && enjoying_meal(&game,KRABS));
    walk_step(&game,1);
    CHECK(ui_activity_available(&game,KRABS) && !memcmp(d,&paid,sizeof paid));
    game.meals[KRABS].left = MEAL_TICKS;
    walk_step(&game,MEAL_TICKS);
    CHECK(!enjoying_meal(&game,KRABS)); // A delay alone cannot replay a delivery.
}

static void check_daily_card(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    game.local_date = 20261231;
    int coins = d->kitchen.coins;
    act(ACT_DAILY_CLAIM,game.local_date);
    CHECK(!d->daily.date && d->kitchen.coins == coins);
    editor_action(&game,find_control(ACT_LEVEL,0));
    editor_action(&game,find_control(ACT_DAILY,0));
    CHECK(game.panel == DAILY_PANEL && !d->daily.date);
    Action pending = find_control(ACT_DAILY_CLAIM,game.local_date);
    game.local_date = 20270101;
    editor_action(&game,pending); // A press that spanned midnight is stale.
    CHECK(!d->daily.date && d->kitchen.coins == coins);
    game.fast = true;
    editor_action(&game,find_control(ACT_DAILY_CLAIM,game.local_date));
    CHECK(game.dirty && game.cue == CUE_COINS && d->daily.date == game.local_date);
    CHECK(d->kitchen.coins == coins+30 && game.pickups.count == 1 && day_valid(d));
    game.dirty = false;
    game.sky_ticks = DAYLIGHT_TICKS;
    act(ACT_DAILY_CLAIM,game.local_date);
    CHECK(!game.dirty && d->kitchen.coins == coins+30 && game.pickups.count == 1);
    act(ACT_CLOSE,0);
    CHECK(game.panel == LEVEL_PANEL);
    act(ACT_CLOSE,0);
    CHECK(game.panel == NO_PANEL);
}

static ActionType hud_at(float x, float y)
{
    game.pointer = (Vector2){x,y};
    return menus(&game,&art,false).type;
}

static void check_adaptive_hud(void)
{
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    CHECK(day_town(&game.day,&game.town));
    game.day.wishes[DAVE].served = 1;
    game.local_date = 20261231;
    Vector2 burger = meal_center(&game,BURGER);
    int grill = job_slot(GRILL,0);
    game.day.kitchen.jobs[grill] = (Job){PATTY,0};
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle targets[PICKUP_CAPACITY];
    for (int wide = 0; wide <= 1; ++wide) {
        viewport_fit(wide ? 2560 : 1280,wide ? 720 : 960);
        float side = wide ? 640 : 0, end = wide ? 0 : 120;
        CHECK(hud_at(432,60-end) == ACT_BLOCK && hud_at(776,60-end) == ACT_BLOCK);
        CHECK(hud_at(604,60-end) == ACT_LEVEL && hud_at(716,28-end) == ACT_LEVEL);
        CHECK(hud_at(960+side,60-end) == ACT_SKY);
        CHECK(hud_at(180-side,640+end) == ACT_GUIDE);
        CHECK(hud_at(460-side,648+end) == ACT_SPEED);
        CHECK(hud_at(809+side,635+end) == ACT_FINDS);
        CHECK(hud_at(925+side,635+end) == ACT_MOVE);
        CHECK(hud_at(1044+side,635+end) == ACT_PANTRY);
        CHECK(hud_at(1180+side,624+end) == ACT_BUILD);
        CHECK(hud_at(1044,635) != ACT_PANTRY);
        Vector2 row = meal_center(&game,BURGER);
        CHECK(row.x == burger.x-side && row.y == burger.y && CheckCollisionPointRec(row,tray_box()));
        CHECK(hud_at(row.x,row.y) == ACT_MEAL);
        game.panel = FINDS_PANEL;
        CHECK(hud_at(1050,128) == ACT_CLOSE); // Modal stays centered.
        game.panel = NO_PANEL;

        // The grill bubble follows its roof into the extra map area, even
        // if the base is just below the bottom edge.
        game.camera = (TownCamera){project(13,16),ZOOM_HOME};
        if (wide) game.camera.center.x += 960;
        else game.camera.center.y -= 500;
        CHECK(pickup_targets(&ui,targets) == 1);
        Rectangle b = targets[0];
        CHECK(wide ? b.x+b.width < 0 : b.y > 566);
        CHECK(hud_at(b.x+b.width/2,b.y+b.height/2) == ACT_COLLECT);
        viewport_fit(VIEW_W,VIEW_H);
        CHECK(!pickup_targets(&ui,targets));
    }
}

int main(void)
{
    check_home_spots();
    check_placement();
    check_parcels();
    check_bubbles();
    check_stations();
    check_serving();
    check_clearing();
    check_land_journal();
    check_growth();
    check_celebrations();
    check_daily_card();
    check_adaptive_hud();
    return EXIT_SUCCESS;
}
