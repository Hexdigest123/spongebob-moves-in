#include "editor.h"
#include "ui/widgets.h"
#include "core/city_internal.h"
#include "core/demand.h"
#include "core/level.h"
#include "core/selling.h"
#include "pots.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

// Exercise the real drag and release handler without opening a device.
static int mouse_phase, held_shift;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mouse_phase == 1)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && mouse_phase != 3)
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && mouse_phase == 3)
#define IsKeyPressed(k) false
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) ((k) == held_shift)
#define GetMouseWheelMove() 0
#include "platform/input.c"

static Action button_at(int x, int y, ActionType type)
{
    game.pointer = (Vector2){x,y};
    Action hit = menus(&game,&art,false);
    if (hit.type != type)
        fprintf(stderr,"At (%d, %d), panel %d: expected action %d, got %d (%d)\n",
                x,y,game.panel,type,hit.type,hit.value);
    CHECK(hit.type == type);
    return hit;
}

static void press(int x, int y, ActionType type)
{
    editor_action(&game,button_at(x,y,type));
}

static void place(int kind)
{
    for (int y = 1; y < TOWN_SIZE; ++y)
        for (int x = 1; x < TOWN_SIZE; ++x) {
            Object object = {kind,x,y};
            if (day_check(&game.day,&game.town,object,-1) != PLACE_OK) continue;
            CHECK(day_build(&game.day,&game.town,object));
            return;
        }
    CHECK(0);
}

static void starter(void)
{
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 1357;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 200000;
    d->kitchen.stock[BURGER] = 4;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&game.town,(Object){BAKERY,20,9}));
    d->sectors = 0xffff;
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&game.town,(Object){MOAI,10,16}));
    CHECK(day_build(d,&game.town,(Object){ROCK_HOME,15,21}));
    CHECK(day_build(d,&game.town,(Object){NET_STORE,12,6}));
    d->kitchen.xp = 3725;
    CHECK(day_valid(d));
}

static void reload(bool stamped)
{
    const char *path = "passport-test.town";
    FirstDay before = game.day;
    CHECK(day_save(&before,path));
    FILE *f = fopen(path,"rb");
    unsigned char data[6460];
    CHECK(f);
    size_t size = fread(data,1,sizeof data,f);
    CHECK(!fclose(f));
    if (stamped) CHECK(size == 6459 && !memcmp(data,"BBE9",4));
    else CHECK(size < 6459 && memcmp(data,"BBE9",4));
    day_init(&game.day);
    CHECK(day_load(&game.day,path) && !remove(path));
    CHECK(game.day.stamps == before.stamps && game.day.jelly == before.jelly);
    CHECK(!memcmp(&game.day.kitchen,&before.kitchen,sizeof before.kitchen));
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
}

static void middle(void)
{
    starter();
    FirstDay *d = &game.day;
    CHECK(!passport_goal(INT_MIN) && !passport_goal(10) && !passport_goal(36));
    CHECK(!passport_claim(d,INT_MAX,NULL) && !passport_claim(NULL,11,NULL));
    CHECK(passport_state(d,11) == STAMP_OPEN && !passport_claim(d,11,NULL));
    place(JUDY_HOME);
    place(MARKET);
    place(JUICE_BAR);
    d->jelly_toast_made = 1;
    d->kitchen.xp = 4774;
    reload(false);
    CHECK(!d->stamps && passport_count(d,STAMP_READY) == 1 && !day_tree_limit(d,APPLE_TREE));
    int jelly = d->jelly, coins = d->kitchen.coins;
    LevelProgress before = level_progress(d);
    CHECK(day_credit(d,(Payout){.xp=7975-4774}));
    level_feedback(&game,before);
    CHECK(game.level_first == 12 && game.level_bonus.coins == 1500 && game.level_bonus.jelly == 15);
    CHECK(d->jelly == jelly+15 && d->kitchen.coins == coins+1500);
    CHECK(flower_learned(d) && !day_recipe(d,SEA_FLOWER) && day_tree_limit(d,APPLE_TREE) == 1);
    CHECK(passport_state(d,13) == STAMP_READY && passport_state(d,14) == STAMP_OPEN);
    CHECK(passport_state(d,15) == STAMP_LOCKED && day_present(d,JUDY));
    editor_action(&game,(Action){ACT_LEVEL,0});
    press(900,600,ACT_PASSPORT);
    CHECK(game.panel == PASSPORT_PANEL && game.passport_level == 11);
    editor_action(&game,(Action){ACT_STAMP_CLAIM,12}); // stale claim from another card
    CHECK(!d->stamps);
    press(990,557,ACT_STAMP_CLAIM);
    CHECK(game.dirty && d->jelly == jelly+16 && passport_state(d,11) == STAMP_TAKEN);
    press(990,557,ACT_STAMP_SELECT);
    CHECK(game.passport_level == 12);
    press(845,312,ACT_STAMP_SELECT);
    press(990,557,ACT_BUILD);
    CHECK(game.panel == BUILD_PANEL && game.build_page == 7);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == PASSPORT_PANEL && game.passport_level == 14);
    editor_action(&game,(Action){ACT_CLOSE,0});
    place(APPLE_TREE);
    CHECK(passport_claim(d,14,NULL));
    reload(true);
    CHECK(!passport_claim(d,11,NULL) && !passport_claim(d,14,NULL));
    d->kitchen.xp = 10375;
    editor_action(&game,(Action){ACT_CLOSE,0});
    editor_action(&game,(Action){ACT_LEVEL,0});
    press(900,600,ACT_PASSPORT);
    press(1058,310,ACT_STAMP_SELECT);
    press(990,557,ACT_STAMP_RECIPE);
    CHECK(game.panel == RECIPES_PANEL && game.book_product == recipes[APPLE_JUICE].did);
    press(990,70,ACT_CLOSE);
    CHECK(game.panel == PASSPORT_PANEL && game.passport_level == 15);
    d->kitchen.stock[APPLE] = 4;
    int slot = job_slot(JUICER,0);
    CHECK(day_start(d,slot,APPLE_JUICE) && day_step(d,120*SIM_HZ));
    CHECK(!passport_claim(d,15,NULL) && day_collect(d,slot));
    press(990,557,ACT_STAMP_CLAIM);
    CHECK(d->kitchen.stock[APPLE_JUICE] == 1 && day_sell(d,APPLE_JUICE,1));
    reload(true);
    CHECK(!d->kitchen.stock[APPLE_JUICE] && !passport_claim(d,15,NULL));
    d->stamps |= 1u << STAMP_COUNT;
    CHECK(!day_valid(d));
    d->stamps = 1u << (17-PASSPORT_FIRST);
    CHECK(!day_valid(d));
}

static void shops(void)
{
    starter();
    FirstDay *d = &game.day;
    const int level[] = {23,27,30};
    const int lot[] = {ICE_CREAM_LOT,FLOWER_LOT,PERFUME_LOT};
    for (int i = 0; i < 3; ++i) {
        d->kitchen.xp = passport_xp(level[i])-1;
        CHECK(!day_unlocked(d,lot[i]) && passport_state(d,level[i]) == STAMP_LOCKED);
        CHECK(day_credit(d,(Payout){.xp=1}));
        CHECK(passport_state(d,level[i]) == STAMP_OPEN && !passport_claim(d,level[i],NULL));
        if (i == 2) {
            CHECK(!day_unlocked(d,PERFUME_LOT));
            place(FLOWER_POT);
            CHECK(!day_unlocked(d,PERFUME_LOT));
            place(JUDY_HOME);
        }
        CHECK(day_unlocked(d,lot[i]));
        place(lot_kinds[lot[i]]);
        CHECK(passport_state(d,level[i]) == STAMP_READY && passport_claim(d,level[i],NULL));
        reload(true);
        CHECK(!passport_claim(d,level[i],NULL));
    }
    CHECK(!day_recipe(d,SALTY_BANANA) && day_recipe(d,CAPSIZE));
    CHECK(passport_state(d,31) == STAMP_LOCKED);
    d->kitchen.xp = 754075;
    CHECK(!passport_claim(d,31,NULL) && !passport_claim(d,35,NULL));
    CHECK(day_valid(d));
}

static void full_town(void)
{
    starter();
    FirstDay *d = &game.day;
    d->kitchen.xp = 754075;
    const int sites[] = {BOATING_SCHOOL,PUFF_HOME,MUSEUM,MARKET,JUICE_BAR,APPLE_TREE,LEMON_TREE,
                         LIME_TREE,ICE_CREAM,FLOWER_SHOP,FLOWER_POT,PERFUME_SHOP,JUDY_HOME,
                         HARRY_HOME,TREEDOME,POLICE_STATION,CHUM_BUCKET,CHUMINATOR,GOO_SIGN};
    for (size_t i = 0; i < sizeof sites/sizeof sites[0]; ++i) place(sites[i]);
    d->chum_made = d->chum_served = d->wishes[PLANKTON].served = 1;
    d->lab_done = d->work_done[PLANKTON] = d->larry_met = 1;
    place(WORKSHOP);
    place(GYM);
    CHECK(day_population(d) == 16 && day_housing_status(d) == HOUSING_NEEDS_RESIDENTS);
    CHECK(!passport_claim(d,35,NULL));
    CHECK(day_welcome_neptune(d));
    d->jelly_toast_made = d->museum_done = d->stash_done = d->work_done[NEPTUNE] = 1;
    d->kitchen.stock[LEMONADE] = d->kitchen.stock[APPLE_JUICE] = d->kitchen.stock[SALTY_BANANA] = 1;
    d->gifts[0].delivered = d->gifts[1].delivered = 1;
    CHECK(day_population(d) == FULL_TOWN && day_valid(d));
}

static void finale(void)
{
    full_town();
    FirstDay *d = &game.day;
    d->kitchen.xp = 754074;
    CHECK(day_population(d) == 17 && town_level(d->kitchen.xp).number == 34);
    CHECK(day_housing_status(d) == HOUSING_NEEDS_XP && !passport_claim(d,35,NULL));
    CHECK(day_credit(d,(Payout){.xp=1}));
    reload(false);
    CHECK(!d->stamps && passport_count(d,STAMP_READY) == 25);
    CHECK(day_housing_status(d) == HOUSING_NEEDS_STAMP);
    FirstDay other = *d;
    CHECK(passport_claim(&other,34,NULL) && day_housing_status(&other) == HOUSING_NEEDS_STAMP);
    d->jelly = INT_MAX-4;
    CHECK(!passport_claim(d,35,NULL) && !d->stamps);
    CHECK(day_housing_status(d) == HOUSING_NEEDS_STAMP && d->jelly == INT_MAX-4);
    d->jelly = 10;
    Payout paid;
    CHECK(passport_claim(d,35,&paid) && paid.jelly == 5 && !paid.coins && !paid.xp);
    CHECK(day_housing_status(d) == HOUSING_READY && !passport_claim(d,35,NULL) && d->jelly == 15);
    reload(true); // BBE9 with only Full house stamped.
    CHECK(d->stamps == (1u<<24) && day_housing_status(d) == HOUSING_READY);
    CHECK(!passport_claim(d,35,NULL) && d->jelly == 15);
    for (int level = 34; level >= 11; --level) {
        CHECK(passport_claim(d,level,NULL) && !passport_claim(d,level,NULL));
        CHECK(day_valid(d));
    }
    CHECK(d->jelly == 39 && d->kitchen.xp == 754075);
    reload(true);
    CHECK(passport_count(d,STAMP_TAKEN) == 25 && !passport_count(d,STAMP_READY));
    CHECK(day_credit(d,(Payout){.xp=100}) && d->jelly == 39 && !passport_claim(d,35,NULL));
    CHECK(town_level(d->kitchen.xp).number == 35 && !town_level(d->kitchen.xp).next_xp);
    place(ANCHOR_HOME);
    CHECK(day_population(d) == 18 && day_housing_status(d) == HOUSING_READY);
}

static void housing_preview(void)
{
    full_town();
    game.city = city_import(&game.day,881);
    CHECK(game.city && city_attach(game.city,&game.day));
    game.panel = BUILD_PANEL;
    game.day.kitchen.xp = passport_xp(35)-1;
    press(344,74,ACT_HOUSES);
    CHECK(game.panel == PASSPORT_PANEL && game.passport_level == 35 && game.tool == BROWSE);
    game.day.kitchen.xp++;
    int jelly = game.day.jelly;
    press(990,557,ACT_STAMP_CLAIM);
    CHECK(game.day.jelly == jelly+5 && game.panel == HOUSES_PANEL);
    game.dirty = false;
    FirstDay before = game.day;
    Town town = game.town;
    press(384,593,ACT_CLOSE); // Later
    CHECK(game.panel == PASSPORT_PANEL && !city_home_count(game.city));
    press(990,557,ACT_HOUSES);
    CHECK(game.panel == HOUSES_PANEL);
    press(735,593,ACT_HOUSE_BUILD);
    CHECK(game.tool == PLACE && game.panel == NO_PANEL && game.preview.kind == CIVILIAN_HOME);
    game.pinned = true;
    editor_action(&game,(Action){ACT_FLIP,0});
    CHECK(game.preview_flipped == 1);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == HOUSES_PANEL);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == PASSPORT_PANEL && game.tool == BROWSE && !game.dirty);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == LEVEL_PANEL);
    press(991,77,ACT_HOUSES);
    CHECK(game.panel == HOUSES_PANEL);
    press(384,593,ACT_CLOSE);
    CHECK(game.tool == BROWSE && game.panel == LEVEL_PANEL);
    editor_action(&game,(Action){ACT_BUILD,0});
    press(344,74,ACT_HOUSES);
    CHECK(game.panel == HOUSES_PANEL);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.tool == BROWSE && game.panel == BUILD_PANEL && !game.dirty);
    CHECK(!memcmp(&game.day,&before,sizeof before) && !memcmp(&game.town,&town,sizeof town));
    city_free(game.city);
    game.city = NULL;
}

static void check_house_actions(void)
{
    full_town();
    FirstDay *d = &game.day;
    CHECK(passport_claim(d,35,NULL));
    game.city = city_import(d,991);
    CHECK(game.city && city_attach(game.city,d));
    CityQuote q;
    CHECK(city_quote(game.city,(Cell){-1,2},&q) && city_purchase(game.city,q));
    for (int x = -9; x < 0; ++x)
        for (int y = 18; y < 27; ++y) {
            if (!city_obstacle(game.city,(Cell){x,y})) continue;
            CHECK(city_clear(game.city,(Cell){x,y},0));
            d->outer_cleared = true;
        }
    story_neighbors(&game);
    CHECK(day_population(d) == 17 && !city_home_count(game.city));
    int coins = d->kitchen.coins;
    for (int i = 0; i < 2; ++i) {
        editor_action(&game,(Action){ACT_BUILD,0});
        press(344,74,ACT_HOUSES);
        press(710,588,ACT_HOUSE_BUILD);
        CHECK(game.panel == NO_PANEL && game.tool == PLACE && !game.house_moving);
        game.pinned = true;
        game.preview = (Object){CIVILIAN_HOME,-10,19};
        editor_action(&game,(Action){ACT_CONFIRM,0});
        CHECK(game.tool == PLACE && city_home_count(game.city) == (size_t)i);
        game.preview.x = -8+4*i;
        CHECK(preview_result(&game) == PLACE_OK);
        press(958,634,ACT_CONFIRM);
        CHECK(game.tool == BROWSE && game.dirty && game.panel == NO_PANEL);
        CHECK(city_home_count(game.city) == (size_t)i+1 && !city_occupied_homes(game.city));
        CHECK(d->kitchen.coins == coins-HOUSE_PRICE*(i+1));
        if (!i) city_houses_step(game.city,SIM_HZ,true);
    }
    CityId a = city_home(game.city,0)->id, b = city_home(game.city,1)->id;
    CHECK(a != b && city_at(game.city,(Cell){-8,19}) == a);
    story_house_select(&game,a,false);
    CHECK(game.panel == HOUSE_PANEL);
    press(477,534,ACT_HOUSE_MOVE);
    CHECK(game.pinned && game.house_moving == a);
    game.preview.x = -4;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.tool == PLACE && city_at(game.city,(Cell){-4,19}) == b);
    game.preview.y = 23;
    editor_action(&game,(Action){ACT_FLIP,0});
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.tool == BROWSE && !game.house_moving && !city_at(game.city,(Cell){-8,19}));
    CHECK(city_at(game.city,(Cell){-4,23}) == a && city_address(game.city,a)->facing == 1);
    CHECK(city_address(game.city,a)->construction == HOUSE_BUILD-20*SIM_HZ);
    CHECK(city_houses_step(game.city,2*SIM_HZ,true));
    CHECK(city_occupied_homes(game.city) == 1);
    city_houses_away(game.city,SIM_HZ,true);
    CHECK(city_occupied_homes(game.city) == 2 && day_population(d) == 17);
    CHECK(passport_count(d,STAMP_TAKEN) == 1);
    city_houses_away(game.city,HOUSE_RENT,false);
    CHECK(!city_address(game.city,a)->rent && !city_address(game.city,b)->rent);
    editor_action(&game,(Action){ACT_LEVEL,0});
    press(991,77,ACT_HOUSES);
    press(518,276,ACT_HOUSE_SELECT);
    CHECK(game.house_selected == a && game.panel == HOUSE_PANEL);
    press(914,540,ACT_HOUSE_RENT);
    editor_action(&game,(Action){ACT_HOUSE_RENT,0});
    CHECK(d->kitchen.coins == coins-2*HOUSE_PRICE+HOUSE_COINS);
    CHECK(city_address(game.city,a)->rent == HOUSE_RENT && !city_address(game.city,b)->rent);
    press(669,536,ACT_HOUSE_FOLLOW);
    CHECK(game.house_follow == a && game.panel == NO_PANEL);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(!game.house_follow && game.panel == NO_PANEL);
    story_house_select(&game,b,false);
    press(290,538,ACT_HOUSE_VIEW);
    CHECK(in_view(cell_screen(game.camera,-4,19)));
    editor_action(&game,(Action){ACT_ROADS,0});
    game.over_world = true;
    game.hover_cell = (Cell){-4,19};
    editor_paint(&game,false);
    CHECK(!city_paved(game.city,game.hover_cell) && !game.history_count);
    editor_action(&game,(Action){ACT_ROADS,0});
    const char *path = "passport-homes.town3";
    CHECK(city_slot_save(game.city,path));
    CHECK(city_slot_load(&game.city,path,1) && city_attach(game.city,d) && day_town(d,&game.town));
    CHECK(city_address(game.city,a)->rent == HOUSE_RENT && !city_address(game.city,b)->rent);
    CHECK(city_occupied_homes(game.city) == 2 && day_population(d) == 17 && !remove(path));
    city_free(game.city);
    game.city = NULL;
}

static void drag(int phase, Vector2 target)
{
    mouse_phase = phase;
    game.pointer = target;
    editor_update(&game,&art,0);
}

static void lunch_town(void)
{
    full_town();
    FirstDay *d = &game.day;
    CHECK(passport_claim(d,35,NULL));
    game.city = city_import(d,709);
    CHECK(game.city && city_attach(game.city,d));
    for (int x = -1; x >= -4; --x) {
        CityQuote q;
        CHECK(city_quote(game.city,(Cell){x,1},&q) && city_purchase(game.city,q));
    }
    for (int x = -36; x < -27; ++x)
        for (int y = 9; y < 18; ++y) {
            if (!city_obstacle(game.city,(Cell){x,y})) continue;
            CHECK(city_clear(game.city,(Cell){x,y},0));
            d->outer_cleared = true;
        }
    CityId a = city_house_buy(game.city,&game.town,(Cell){-35,12},0);
    CityId b = city_house_buy(game.city,&game.town,(Cell){-29,15},2);
    CHECK(a && b);
    story_neighbors(&game);
    city_houses_away(game.city,HOUSE_BUILD,false);
    city_street_step(game.city,HOUSE_DOOR,false);
    game.camera.zoom = ZOOM_HOME;
    story_house_select(&game,a,false);
    editor_action(&game,(Action){ACT_HOUSE_FOLLOW,0});
    CHECK(game.house_follow == a && game.drag_food < 0);
}

static Vector2 fish_point(const CityHome *h, int above_feet)
{
    Vector2 pos = civilian_position(h);
    Vector2 p = cell_screen(game.camera,pos.x,pos.y);
    p.y -= above_feet*zoom_scale(game.camera.zoom);
    return p;
}

static void feed_civilian(void)
{
    lunch_town();
    FirstDay *d = &game.day;
    const CityHome *home = city_home(game.city,0);
    CHECK(civilian_hungry(home) && !home->wish.served);
    int meal = home->wish.food;
    int wrong = meal == SALAD ? BURGER : SALAD;
    d->kitchen.stock[meal] = d->kitchen.stock[wrong] = 1;
    Vector2 body = fish_point(home,39), cloud = fish_point(home,104);
    for (int i = 0; i < 2; ++i) {
        int food = i ? meal : wrong;
        tray_reveal(&game,food);
        Vector2 start = meal_center(&game,food);
        CHECK(start.y > 0);
        drag(1,start);
        CHECK(game.drag_food == food && d->kitchen.stock[food] == 1);
        drag(2,cloud);
        CHECK(game.drag_fish == home->fish && game.drag_offer == home->wish.offer);
        if (i) {
            // The serial captured on hover is stale by release time.
            --game.drag_offer;
        }
        drag(3,cloud);
        CHECK(game.drag_food < 0 && !city_served(game.city) && d->kitchen.stock[food] == 1);
    }
    uint64_t offer = home->wish.offer;
    int coins = d->kitchen.coins;
    unsigned random = d->random;
    drag(1,meal_center(&game,meal));
    drag(2,body);
    CHECK(game.drag_fish == home->fish);
    drag(3,body);
    CHECK(home->wish.served == 1 && home->wish.eating == CIVILIAN_MEAL_TICKS);
    CHECK(!city_home(game.city,1)->wish.served && city_served(game.city) == 1);
    CHECK(d->kitchen.coins == coins+meal_coins(meal) && d->random == random);
    CHECK(!d->kitchen.stock[meal] && d->kitchen.stock[wrong] == 1);
    CHECK(!city_deliver(game.city,home->fish,offer,meal,NULL));
    city_street_step(game.city,CIVILIAN_MEAL_TICKS,true);
    CHECK(!home->wish.eating && home->wish.wait > 0 && city_served(game.city) == 1);

    // Pick up the queued meal while still full. Its age starts only after
    // the wait ends, long after the pointer went down.
    meal = home->wish.food;
    offer = home->wish.offer;
    d->kitchen.stock[meal] = 1;
    tray_reveal(&game,meal);
    drag(1,meal_center(&game,meal));
    int ticks = (home->wish.wait+19)/20+3;
    city_street_step(game.city,ticks,true);
    game.clock.ticks += ticks;
    story_follow_camera(&game);
    CHECK(civilian_hungry(home) && home->wish.age == 3 && home->wish.offer == offer);
    CHECK(game.clock.ticks-game.drag_started > (unsigned)home->wish.age);
    cloud = fish_point(home,104);
    drag(2,cloud);
    CHECK(game.drag_fish == home->fish && game.drag_offer == offer);
    drag(3,cloud);
    CHECK(home->wish.served == 2 && !d->kitchen.stock[meal]);
    city_free(game.city);
    game.city = NULL;
}

static void visiting_and_expired(void)
{
    lunch_town();
    const CityHome *home = city_home(game.city,0);
    int meal = home->wish.food;
    memset(game.day.kitchen.stock,0,sizeof game.day.kitchen.stock);
    game.day.kitchen.stock[meal] = 1;
    tray_reveal(&game,meal);
    Vector2 start = meal_center(&game,meal);
    Vector2 cloud = fish_point(home,104);
    // With just two common choices, the same dish comes back after two
    // expirations. Reject it even if the pointer first arrives after both.
    for (int hover = 0; hover < 2; ++hover) {
        uint64_t offer = home->wish.offer;
        drag(1,start);
        if (hover) drag(2,cloud);
        CHECK(city_wishes_step(game.city,2*WISH_TICKS,false));
        game.clock.ticks += 2*WISH_TICKS;
        CHECK(home->wish.food == meal && home->wish.offer == offer+2);
        drag(2,cloud);
        CHECK(game.drag_offer == offer && !civilian_match(&game,0,home));
        drag(3,cloud);
        CHECK(strstr(game.message,"changed") && !city_served(game.city) && game.day.kitchen.stock[meal] == 1);
    }

    // Rent sends the fish indoors at the doorstep. The serial survives.
    uint64_t offer = home->wish.offer;
    int age = home->wish.age;
    city_houses_away(game.city,HOUSE_RENT,false);
    CHECK(home->phase == HOUSE_RETURN);
    drag(1,start);
    city_street_step(game.city,HOUSE_DOOR,false);
    CHECK(home->phase == HOUSE_INSIDE && !civilian_hungry(home));
    city_street_step(game.city,HOUSE_VISIT+HOUSE_DOOR,false);
    game.clock.ticks += HOUSE_VISIT+2*HOUSE_DOOR;
    story_follow_camera(&game);
    CHECK(civilian_hungry(home) && home->wish.offer == offer && home->wish.age == age+1);
    drag(3,fish_point(home,104)); // First contact on release.
    CHECK(home->wish.served == 1 && !game.day.kitchen.stock[meal]);
    city_free(game.city);
    game.city = NULL;
}

static bool raised(const CityHome *home)
{
    HomeView view = scene_homes(&game,&art);
    bool found = false, front = false;
    for (size_t i = 0; i < view.count; ++i) {
        HomeSprite s = view.items[i];
        if (!s.fish || s.home != home) continue;
        found = true;
        front = s.foreground;
    }
    free_home_view(view);
    CHECK(found);
    return front;
}

static void shared_meal(void)
{
    lunch_town();
    game.house_follow = 0;
    CityHome *home = game.city->homes;
    FirstDay *d = &game.day;
    home->wish.food = APPLE_JUICE;
    d->wishes[JUDY] = (Wish){APPLE_JUICE,SIM_HZ,1};
    d->kitchen.stock[APPLE_JUICE] = 1;
    tray_reveal(&game,APPLE_JUICE);
    Vector2 start = meal_center(&game,APPLE_JUICE);
    Vector2 cloud = fish_point(home,104);
    drag(1,start);
    drag(2,cloud);
    CHECK(game.drag_fish == home->fish && !civilian_match(&game,0,home) && !raised(home));
    const char *why = civilian_drop_blocker(&game,home,game.drag_offer);
    CHECK(why && strstr(why,"reserved") && strstr(why,"Story"));
    drag(3,cloud);
    CHECK(!strcmp(game.message,why) && d->kitchen.stock[APPLE_JUICE] == 1 && !city_served(game.city));

    // Judy's body center is 16 pixels right of the civilian's. With one
    // serving she has priority even at the fish's center. With two, the
    // nearest matching center wins and the midpoint goes to Judy.
    d->wishes[JUDY].wait = 0;
    Vector2 body = fish_point(home,39);
    game.walkers[JUDY].position = screen_grid(game.camera,
        (Vector2){body.x+16,body.y+resident_box(&game,JUDY).height/2});
    CHECK(day_hungry(d,JUDY));
    drag(1,start);
    drag(2,body);
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == ACT_RESIDENT && hit.value == JUDY);
    editor_cancel_pointer(&game);
    CHECK(!game.drag_wishes && !game.drag_wish_count && !game.drag_fish && game.drag_food < 0);
    d->kitchen.stock[APPLE_JUICE] = 2;
    drag(1,start);
    CHECK(raised(home));
    for (int dx = 7; dx <= 9; ++dx) {
        drag(2,(Vector2){body.x+dx,body.y});
        hit = menus(&game,&art,false);
        if (dx == 7) CHECK(hit.type == ACT_CIVILIAN && hit.value == 0);
        else CHECK(hit.type == ACT_RESIDENT && hit.value == JUDY);
    }
    drag(3,body);
    CHECK(home->wish.served == 1 && d->wishes[JUDY].served == 1 && d->kitchen.stock[APPLE_JUICE] == 1);
    city_free(game.city);
    game.city = NULL;
}

static void rent_under_wish(void)
{
    lunch_town();
    game.house_follow = 0;
    CityHome *roof = game.city->homes, *fish = roof+1;
    roof->rent = 0;
    fish->cell = fish->next = (Cell){roof->at.x-1,roof->at.y-1};
    Vector2 p = fish_point(fish,90);
    bool person;
    CHECK(pick_house(&game,&art,p,&person) == roof->id && !person);
    int coins = game.day.kitchen.coins;
    // The menu paints the wish over the coin. Clicking it opens the fish's
    // address even when the underlying roof belongs to someone else.
    drag(1,p);
    CHECK(game.house_press == fish->id && !game.rent_press);
    drag(3,p);
    CHECK(game.panel == HOUSE_PANEL && game.house_selected == fish->id);
    CHECK(!roof->rent && game.day.kitchen.coins == coins);
    editor_action(&game,(Action){ACT_CLOSE,0});
    fish->phase = HOUSE_INSIDE;
    drag(1,p);
    CHECK(game.house_press == roof->id && game.rent_press);
    drag(3,p);
    CHECK(roof->rent == HOUSE_RENT && game.day.kitchen.coins == coins+HOUSE_COINS);
    city_free(game.city);
    game.city = NULL;
}

static void second_grill_special(void)
{
    FirstDay *d = &game.day;
    int limit = city_stock_limit(game.city,d,PATTY);
    CHECK(limit > day_stock_limit(d,PATTY) && d->kitchen.stock[PATTY] == limit);
    story_click(&game,day_lot_index(d,MARKET_LOT));
    market_step(d,2*MARKET_TICKS);
    MarketOffer offer = day_market_offer(d,1);
    CHECK(offer.food == PATTY && offer.price == 7 && offer.left == 3);
    --d->kitchen.stock[PATTY];
    CHECK(!day_market_buy(d,1)); // A standalone kitchen has no second grill.
    int coins = d->kitchen.coins;
    game.dirty = false;
    press(720,624,ACT_MARKET_BUY);
    CHECK(game.dirty && d->kitchen.stock[PATTY] == limit && d->kitchen.coins == coins-offer.price);
    CHECK(day_market_offer(d,1).left == offer.left-1);
    CHECK(strstr(game.message,TextFormat("Pantry: %d / %d",limit,limit)));

    // Replaying the enabled action after taking the last space must also fail.
    game.dirty = false;
    press(720,624,ACT_BLOCK);
    FirstDay before;
    memcpy(&before,d,sizeof before);
    editor_action(&game,(Action){ACT_MARKET_BUY,d->market.round*MARKET_OFFERS+1});
    CHECK(!game.dirty && !memcmp(&before,d,sizeof before));
}

// Exercise the City controls through the same full Story fixture as feeding.
static void second_grill(void)
{
    lunch_town();
    editor_action(&game,(Action){ACT_CLOSE,0});
    FirstDay *d = &game.day;
    City *city = game.city;
    d->jelly = 200;
    for (int x = -27; x < -9; ++x)
        for (int y = 9; y < 18; ++y)
            if (city_obstacle(city,(Cell){x,y})) CHECK(city_clear(city,(Cell){x,y},0));
    for (int x = -26; x <= -18; x += 4) {
        CHECK(city_house_buy(city,&game.town,(Cell){x,10},1));
        city_houses_away(city,HOUSE_BUILD,false);
    }
    city_wishes_init(city);
    CivilianWish *wish = &city->homes[0].wish;
    wish->served = 19;
    wish->offer = 20;
    wish->previous = wish->food;
    d->kitchen.stock[wish->food] = 3;
    editor_action(&game,(Action){ACT_BUILD,0});
    press(425,75,ACT_CITY);
    editor_action(&game,(Action){ACT_BRANCH_BUILD,GRILL});
    CHECK(game.panel == CITY_PANEL && !game.branch_preview);
    CHECK(city_deliver(city,city->homes[0].fish,wish->offer,wish->food,NULL));
    int coins = d->kitchen.coins;
    press(1058,342,ACT_BRANCH_BUILD);
    CHECK(game.tool == PLACE && game.branch_preview);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == CITY_PANEL && !game.branch_preview && d->kitchen.coins == coins);
    press(1058,342,ACT_BRANCH_BUILD);
    game.pinned = true;
    game.preview = (Object){KRUSTY_KRAB,-15,11};
    game.preview_flipped = 0;
    CHECK(preview_result(&game) == PLACE_OK);
    press(958,634,ACT_CONFIRM);
    CHECK(game.tool == BROWSE && game.panel == NO_PANEL && !game.branch_preview);
    const CityBranch *b = city_branch(city,0);
    CHECK(b && b->construction && d->kitchen.coins == coins-SECOND_GRILL_PRICE);
    restaurant_select(&game,b->id);
    press(650,520,ACT_BRANCH_BUILDER);
    CHECK(d->builder == -GRILL_BUILDER && game.panel == NO_PANEL);
    for (int i = 0; i < 2*TRIP_LIMIT && d->builder < 0; ++i) walk_step(&game,1);
    CHECK(d->builder == GRILL_BUILDER && game.walkers[PATRICK].cell.x < 0);
    CHECK(!day_work_start(d,PATRICK));
    city_street_step(city,10,false);
    CHECK(b->construction == SECOND_GRILL_BUILD-20);
    restaurant_select(&game,b->id);
    press(650,520,ACT_BRANCH_BUILDER);
    CHECK(!d->builder && !game.branch_selected);
    restaurant_select(&game,b->id);
    int price = branch_skip_cost(b), jelly = d->jelly;
    press(880,521,ACT_BRANCH_FINISH);
    CHECK(!b->construction && b->opening && d->jelly == jelly-price);
    CHECK(!branch_can_start(city,b->id,0,PATTY) && !branch_boost(city,b->id,5));
    press(873,521,ACT_BRANCH_WELCOME);
    CHECK(!b->opening && game.panel == PRODUCTION_PANEL && game.station == GRILL);
    CHECK(game.branch_selected == b->id && game.production_index == -1);
    editor_action(&game,(Action){ACT_COOKOFF,NEPTUNE});
    CHECK(game.panel == PRODUCTION_PANEL);
    game.batch_shift = true;
    press(1060,325,ACT_START_ALL);
    game.batch_shift = false;
    CHECK(b->jobs[0].ticks && b->jobs[1].ticks && d->kitchen.jobs[job_slot(GRILL,0)].food == -1);
    press(632,132,ACT_UPGRADE_PANEL);
    press(450,540,ACT_BOOST_5);
    CHECK(b->boost && !d->boost[GRILL]);
    press(326,133,ACT_BRANCH_MOVE);
    CHECK(game.branch_moving == b->id && game.pinned);
    editor_action(&game,(Action){ACT_FLIP,0});
    game.preview = (Object){KRUSTY_KRAB,-25,14};
    press(960,634,ACT_CONFIRM);
    CHECK(b->at.x == -25 && b->facing == 1 && b->boost);
    CHECK(game.tool == BROWSE && !game.branch_selected && !game.branch_preview);
    game.house_hover = 0;
    story_click(&game,0);
    CHECK(game.panel == PRODUCTION_PANEL && !game.branch_selected);
    editor_action(&game,(Action){ACT_START_JOB,PATTY});
    int first = job_slot(GRILL,0);
    press(632,132,ACT_UPGRADE_PANEL);
    press(800,363,ACT_UPGRADE);
    CHECK(d->upgrades[GRILL] == 1 && b->jobs[0].ticks == day_recipe_ticks(d,PATTY));
    CHECK(d->kitchen.jobs[first].ticks == b->jobs[0].ticks);
    editor_action(&game,(Action){ACT_CLOSE,0});
    city_street_step(city,21,true);
    day_advance(d,21,true);
    CHECK(!b->jobs[0].ticks && d->kitchen.jobs[first].ticks);
    CityDemand orders;
    city_demand(city,d,DEMAND_ALL,&orders);
    CHECK(orders.dish[PATTY].ready == 2 && orders.dish[PATTY].cooking == 1);
    CHECK(city_suggest_branch(city,PATTY) == b && !city_suggest_branch(city,BURGER));
    d->kitchen.stock[PATTY] = city_stock_limit(city,d,PATTY);
    editor_action(&game,(Action){ACT_BRANCH_PICKUP,0});
    CHECK(game.panel == FULL_PANEL && game.branch_selected == b->id);
    press(837,604,ACT_DISCARD_BATCH);
    CHECK(game.panel == NO_PANEL && !game.branch_selected && b->jobs[0].food == -1 && b->jobs[1].food == PATTY);
    --d->kitchen.stock[PATTY];
    editor_action(&game,(Action){ACT_BRANCH_PICKUP,1});
    CHECK(b->jobs[1].food == -1 && d->kitchen.jobs[first].food == PATTY);
    CHECK(d->kitchen.stock[PATTY] == city_stock_limit(city,d,PATTY) && day_valid(d));
    second_grill_special();
    city_free(city);
    game.city = NULL;
}

static void shake_town(void)
{
    lunch_town();
    editor_action(&game,(Action){ACT_CLOSE,0});
    FirstDay *d = &game.day;
    City *city = game.city;
    d->jelly = 200;
    for (int x = -27; x < 0; ++x)
        for (int y = 9; y < 18; ++y)
            if (city_obstacle(city,(Cell){x,y})) CHECK(city_clear(city,(Cell){x,y},0));
    for (int x = -26; x <= -14; x += 4)
        for (int y = 10; y <= 14; y += 4) {
            CHECK(city_house_buy(city,&game.town,(Cell){x,y},0));
            city_houses_away(city,HOUSE_BUILD,false);
        }
    city_wishes_init(city);
    CivilianWish *wish = &city->homes[0].wish;
    wish->served = 50;
    wish->offer = 51;
    wish->previous = wish->food;
    CHECK(city_occupied_homes(city) == 10 && city_served(city) == 50);
}

static void second_shake(void)
{
    shake_town();
    FirstDay *d = &game.day;
    City *city = game.city;
    editor_action(&game,(Action){ACT_BUILD,0});
    press(425,75,ACT_CITY);
    editor_action(&game,(Action){ACT_BRANCH_BUILD,SHAKE_BAR});
    CHECK(game.panel == CITY_PANEL && !game.branch_preview);
    press(1058,412,ACT_CITY_SHOP);
    CHECK(game.panel == BUILD_PANEL && game.build_page == 6);
    editor_action(&game,(Action){ACT_CLOSE,0});
    d->kelp_harvests = 4;
    d->kitchen.stock[FOOD_KELP] = 8;
    CHECK(day_build(d,&game.town,(Object){KELPSHAKE,-9,10}));
    CHECK(city_sync_story(city,&game.town));
    editor_action(&game,(Action){ACT_BUILD,0});
    press(425,75,ACT_CITY);
    int coins = d->kitchen.coins;
    press(1058,412,ACT_BRANCH_BUILD);
    CHECK(game.branch_preview && game.branch_station == SHAKE_BAR && game.preview.kind == KELPSHAKE);
    game.pinned = true;
    game.preview = (Object){KELPSHAKE,-5,10};
    CHECK(preview_result(&game) == PLACE_OK);
    press(958,634,ACT_CONFIRM);
    const CityBranch *b = city_second(city,SHAKE_BAR);
    CHECK(b && !city_second(city,GRILL) && d->kitchen.coins == coins-2500);
    CHECK(b->construction == 300*SIM_HZ && city_slots(city,d,SHAKE_BAR) == 2);
    restaurant_select(&game,b->id);
    press(650,520,ACT_BRANCH_BUILDER);
    CHECK(d->builder == -SHAKE_BUILDER);
    for (int i = 0; i < 2*TRIP_LIMIT && d->builder < 0; ++i) walk_step(&game,1);
    CHECK(d->builder == SHAKE_BUILDER && game.walkers[PATRICK].cell.x < 0);
    restaurant_select(&game,b->id);
    city_street_step(city,150*SIM_HZ,false);
    CHECK(!d->builder && !b->construction && !b->opening && city_slots(city,d,SHAKE_BAR) == 4);
    press(873,521,ACT_BRANCH_WELCOME);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == SHAKE_BAR);
    game.batch_shift = true;
    press(1060,325,ACT_START_ALL);
    game.batch_shift = false;
    CHECK(b->jobs[0].ticks == 180*SIM_HZ && b->jobs[1].ticks && d->kitchen.stock[FOOD_KELP] == 4);
    press(632,132,ACT_UPGRADE_PANEL);
    press(450,540,ACT_BOOST_5);
    CHECK(b->boost && !d->boost[SHAKE_BAR]);
    press(326,133,ACT_BRANCH_MOVE);
    CHECK(game.branch_moving == b->id && game.branch_station == SHAKE_BAR);
    editor_action(&game,(Action){ACT_FLIP,0});
    game.preview.y = 14;
    press(960,634,ACT_CONFIRM);
    CHECK(b->at.y == 14 && b->facing == 1 && b->boost && b->jobs[1].ticks);
    int original = 0;
    while (original < game.town.count && game.town.objects[original].kind != KELPSHAKE) ++original;
    CHECK(original < game.town.count);
    story_click(&game,original);
    CHECK(game.panel == PRODUCTION_PANEL && !game.branch_selected && game.station == SHAKE_BAR);
    editor_action(&game,(Action){ACT_START_ALL,KELP_SHAKE});
    CHECK(!d->kitchen.stock[FOOD_KELP]);
    press(632,132,ACT_UPGRADE_PANEL);
    press(800,363,ACT_UPGRADE);
    int first = job_slot(SHAKE_BAR,0);
    CHECK(b->jobs[0].ticks == 162*SIM_HZ && d->kitchen.jobs[first].ticks == b->jobs[1].ticks);
    editor_action(&game,(Action){ACT_CLOSE,0});
    city_street_step(city,81*SIM_HZ,false);
    day_advance(d,81*SIM_HZ,false);
    CHECK(!b->jobs[1].ticks && d->kitchen.jobs[first].ticks == 81*SIM_HZ);
    CHECK(city_suggest_branch(city,KELP_SHAKE) == b);
    editor_action(&game,(Action){ACT_GUIDE,0});
    editor_action(&game,(Action){ACT_QUEST_PAGE,KELP_PAGE});
    press(995,475,ACT_BRANCH_FIND);
    CHECK(game.house_selected == b->id && game.panel == NO_PANEL && game.house_highlight);
    editor_action(&game,(Action){ACT_BRANCH_PICKUP,1});
    CHECK(d->shakes_made == 1 && b->jobs[1].food == -1 && b->jobs[0].food == KELP_SHAKE);
    editor_action(&game,(Action){ACT_BUILD,0});
    press(425,75,ACT_CITY);
    press(1058,412,ACT_CITY_LOCATIONS);
    press(1058,446,ACT_BRANCH_FIND);
    CHECK(game.house_selected == b->id && game.panel == NO_PANEL && game.house_highlight);
    restaurant_select(&game,b->id);
    game.batch_shift = true;
    press(445,202,ACT_COLLECT_ALL);
    game.batch_shift = false;
    CHECK(d->shakes_made == 2 && d->kitchen.jobs[first].ticks && b->jobs[0].food == -1);
    day_advance(d,81*SIM_HZ,false);
    editor_action(&game,(Action){ACT_CLOSE,0});
    editor_action(&game,(Action){ACT_COLLECT_ALL,first});
    CHECK(d->shakes_made == 4 && d->kitchen.stock[KELP_SHAKE] == 4 && !d->shakes_served);
    CHECK(day_valid(d) && city_branches_valid(city,&game.town) && !d->kelp_reward);
    city_free(city);
    game.city = NULL;
}

static void city_garden(void)
{
    shake_town();
    FirstDay *d = &game.day;
    d->growth_orders = d->wishes[SPONGEBOB].served = 149;
    CHECK(city_plot_limit(game.city,d) == 17 && day_plot_limit(d) == 11);
    for (int i = 3; i < 18; ++i) {
        if (i == 11) {
            // Earn the final Story plot with all six City plots still unbought.
            game.drag_food = d->wishes[SPONGEBOB].food = SALAD;
            d->kitchen.stock[SALAD] = 1;
            story_drop(&game,SPONGEBOB);
            CHECK(city_plot_limit(game.city,d) == 18 && !d->city_plots);
            CHECK(strstr(game.message,"+1 garden plot") && strstr(game.message,"+1 grill and oven slot"));
        }
        int coins = d->kitchen.coins;
        editor_action(&game,(Action){ACT_BUILD,0});
        if (i == 12) {
            press(425,75,ACT_CITY);
            press(260,80,ACT_BUILD);
            CHECK(game.panel == BUILD_PANEL && !game.build_page);
        }
        press(1015,589,ACT_LOT);
        CHECK(game.tool == PLACE && game.preview.kind == GARDEN && game.plot_number == i+1);
        game.pinned = true;
        game.preview = (Object){GARDEN,-10+(i-3)%5,10+(i-3)/5};
        if (i == 12) {
            CHECK(game.plot_cost == 400);
            d->kitchen.coins = 399;
            editor_action(&game,(Action){ACT_CONFIRM,0});
            CHECK(game.tool == PLACE && day_slots(d,FARM) == 12 && d->kitchen.coins == 399);
            d->kitchen.coins = coins;
        }
        press(714,630,ACT_CONFIRM);
        CHECK(game.tool == BROWSE && day_slots(d,FARM) == i+1);
        CHECK(d->kitchen.coins == coins-game.plot_cost);
    }
    CHECK(d->city_plots == 6);
    int coins = d->kitchen.coins;
    story_click(&game,2); // Seed Shop
    CHECK(game.panel == PRODUCTION_PANEL && game.station == FARM && game.slot == -1);
    game.batch_shift = true;
    editor_action(&game,(Action){ACT_START_ALL,FOOD_KELP});
    CHECK(game.panel == PLANT_PANEL && game.planting.count == 18 && d->kitchen.coins == coins);
    int stale = game.planting.serial;
    press(408,480,ACT_CLOSE);
    CHECK(game.panel == PRODUCTION_PANEL && d->kitchen.coins == coins);
    editor_action(&game,(Action){ACT_START_ALL,FOOD_KELP});
    editor_action(&game,(Action){ACT_PLANT_CONFIRM,stale});
    CHECK(game.panel == PLANT_PANEL && d->kitchen.coins == coins);
    --d->kitchen.coins;
    editor_action(&game,(Action){ACT_PLANT_CONFIRM,game.planting.serial});
    CHECK(game.panel == PRODUCTION_PANEL && d->kitchen.coins == coins-1 && available_slot(&game) == 0);
    ++d->kitchen.coins;
    editor_action(&game,(Action){ACT_START_ALL,FOOD_KELP});
    for (int i = 0; i < 5; ++i) press(462,264,ACT_PLANT_DELTA);
    press(919,264,ACT_PLANT_DELTA);
    CHECK(game.planting.count == 14);
    press(807,480,ACT_PLANT_CONFIRM);
    CHECK(game.panel == PRODUCTION_PANEL && d->kitchen.coins == coins-14*12);
    CHECK(available_slot(&game) == job_slot(FARM,14));
    editor_action(&game,(Action){ACT_CLOSE,0});
    int last = town_at(&game.town,footprints,d->extra_plots[14]);
    story_click(&game,last);
    CHECK(game.slot == 77 && game.panel == PRODUCTION_PANEL);
    editor_action(&game,(Action){ACT_START_JOB,ONION});
    CHECK(d->kitchen.jobs[77].food == ONION && d->kitchen.jobs[76].food == -1);
    editor_action(&game,(Action){ACT_START_ALL,TOMATO});
    CHECK(game.panel == PLANT_PANEL && game.planting.count == 3);
    press(807,480,ACT_PLANT_CONFIRM);
    CHECK(d->kitchen.jobs[76].food == TOMATO && d->kitchen.jobs[77].food == ONION);
    editor_action(&game,(Action){ACT_CLOSE,0});
    const char *path = "passport-garden.town3";
    CHECK(city_slot_save(game.city,path));
    CHECK(city_slot_load(&game.city,path,5) && city_attach(game.city,d) && day_town(d,&game.town));
    CHECK(!remove(path) && d->extra_plots[14].x == -6);
    CHECK(day_advance(d,30*SIM_HZ,true));
    story_click(&game,2);
    press(1115,260,ACT_COLLECT_ALL);
    CHECK(d->kelp_harvests == 14 && d->kitchen.stock[FOOD_KELP] == 28);
    CHECK(d->kitchen.stock[ONION] == 3 && d->kitchen.stock[TOMATO] == 9);
    CHECK(day_valid(d) && available_slot(&game) == 0);
    city_free(game.city);
    game.city = NULL;
}

static void counter_controls(void)
{
    shake_town();
    City *city = game.city;
    FirstDay *d = &game.day;
    int *stock = d->kitchen.stock;
    stock[BURGER] = 24;
    CityId id = city_branch_buy(city,&game.town,GRILL,2,(Cell){-8,11},0);
    CHECK(id);
    city_houses_away(city,SECOND_GRILL_BUILD,false);
    story_click(&game,0);
    editor_action(&game,(Action){ACT_COUNTER,1});
    CHECK(game.panel == PRODUCTION_PANEL && !counter_open(city));
    CHECK(city_branch_welcome(city,id));
    press(1114,35,ACT_COUNTER);
    CHECK(game.panel == COUNTER_PANEL && selected_counter(&game) == 1);
    int coins = d->kitchen.coins, jelly = d->jelly;
    game.dirty = false;
    press(915,257,ACT_COUNTER_STOCK);
    CHECK(game.panel == COUNTER_EDIT_PANEL && game.counter.food == BURGER && game.counter.maximum == 4);
    editor_action(&game,(Action){ACT_SPEED,0});
    CHECK(game.fast && game.panel == COUNTER_EDIT_PANEL && counter_review_current(&game));
    editor_action(&game,(Action){ACT_SPEED,0});
    int first = game.counter.serial;
    press(798,290,ACT_COUNTER_DELTA);
    editor_action(&game,(Action){ACT_COUNTER_CONFIRM,first});
    CHECK(game.panel == COUNTER_EDIT_PANEL && game.counter.count == 2 && !game.dirty);
    press(526,543,ACT_CLOSE);
    CHECK(game.panel == COUNTER_PANEL && !counter_held(city,BURGER) && stock[BURGER] == 24);
    press(915,257,ACT_COUNTER_STOCK);
    --stock[BURGER];
    CHECK(!counter_review_current(&game));
    editor_action(&game,(Action){ACT_COUNTER_CONFIRM,game.counter.serial});
    CHECK(game.panel == COUNTER_EDIT_PANEL && !counter_held(city,-1) && !game.dirty);
    ++stock[BURGER];
    press(526,543,ACT_CLOSE);
    press(915,257,ACT_COUNTER_STOCK);
    press(798,290,ACT_COUNTER_DELTA);
    press(732,543,ACT_COUNTER_CONFIRM);
    CHECK(game.panel == COUNTER_PANEL && counter_count(city,1,BURGER) == 2 && game.dirty);
    CHECK(!counter_count(city,2,-1) && stock[BURGER] == 22);
    CHECK(d->kitchen.coins == coins && d->jelly == jelly);
    press(1170,106,ACT_CLOSE);
    CHECK(game.panel == PRODUCTION_PANEL && !game.branch_selected);
    editor_action(&game,(Action){ACT_CLOSE,0});
    restaurant_select(&game,id);
    press(1114,35,ACT_COUNTER);
    press(915,257,ACT_COUNTER_STOCK);
    CHECK(selected_counter(&game) == 2);
    press(732,543,ACT_COUNTER_CONFIRM);
    CHECK(counter_count(city,1,BURGER) == 2 && counter_count(city,2,BURGER) == 1);
    CHECK(counter_held(city,-1) == 3 && stock[BURGER] == 21);
    press(1067,257,ACT_COUNTER_WITHDRAW);
    CHECK(game.counter.withdraw && game.counter.maximum == 1);
    press(732,543,ACT_COUNTER_CONFIRM);
    CHECK(counter_held(city,BURGER) == 2 && stock[BURGER] == 22);
    press(1170,106,ACT_CLOSE);
    CHECK(game.panel == PRODUCTION_PANEL && game.branch_selected == id);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CityHome *fred = city->homes;
    if (fred->wish.excluded == BURGER) {
        fred->wish.excluded = fred->wish.fallback;
        fred->wish.fallback = BURGER;
    }
    fred->wish.food = BURGER;
    fred->wish.age = 100*SIM_HZ;
    city_street_step(city,2,false);
    CHECK(counter_assigned(city,fred->fish) == 1);
    story_click(&game,0);
    press(1114,35,ACT_COUNTER);
    press(1067,257,ACT_COUNTER_WITHDRAW);
    CHECK(counter_review_current(&game));
    counter_release(city,fred->fish);
    CHECK(!counter_review_current(&game));
    editor_action(&game,(Action){ACT_COUNTER_CONFIRM,game.counter.serial});
    CHECK(counter_held(city,BURGER) == 2 && stock[BURGER] == 22);
    press(526,543,ACT_CLOSE);
    press(1067,257,ACT_COUNTER_WITHDRAW);
    press(798,290,ACT_COUNTER_DELTA);
    press(732,543,ACT_COUNTER_CONFIRM);
    CHECK(!counter_held(city,-1) && stock[BURGER] == 24 && counters_valid(city));
    city_free(city);
    game.city = NULL;
}

static void stock_portion(int index, int food, int y)
{
    int before = game.day.kitchen.stock[food];
    CHECK(game.panel == COUNTER_PANEL && selected_counter(&game) == index);
    press(915,y,ACT_COUNTER_STOCK);
    CHECK(counter_review_current(&game) && game.counter.food == food && game.counter.count == 1);
    press(732,543,ACT_COUNTER_CONFIRM);
    CHECK(game.panel == COUNTER_PANEL && counter_count(game.city,index,food) == 1);
    CHECK(game.day.kitchen.stock[food] == before-1);
}

static void leave_counter(int footer)
{
    press(245,footer,ACT_CLOSE);
    CHECK(game.panel == PRODUCTION_PANEL);
    press(1170,106,ACT_CLOSE);
    CHECK(game.panel == NO_PANEL);
}

static void shared_specials(CityId market)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    MarketOffer offer = day_market_offer(d,0);
    int coins = k->coins, stock = k->stock[offer.food];
    restaurant_select(&game,market);
    press(1114,35,ACT_BLOCK);
    game.batch_shift = true;
    press(365,624,ACT_MARKET_BUY);
    game.batch_shift = false;
    CHECK(k->coins == coins-offer.price && k->stock[offer.food] == stock+1);
    CHECK(day_market_offer(d,0).left == offer.left-1);
    press(1170,106,ACT_CLOSE);
    story_click(&game,day_lot_index(d,MARKET_LOT));
    for (int i = 1; i < offer.left; ++i) press(365,624,ACT_MARKET_BUY);
    CHECK(k->coins == coins-offer.left*offer.price && k->stock[offer.food] == stock+offer.left);
    press(1170,106,ACT_CLOSE);
    restaurant_select(&game,market);
    press(365,624,ACT_BLOCK);
    game.pointer = (Vector2){720,624};
    Action stale = menus(&game,&art,false);
    CHECK(stale.type == ACT_MARKET_BUY);
    market_step(d,MARKET_TICKS);
    coins = k->coins;
    game.dirty = false;
    editor_action(&game,stale);
    CHECK(k->coins == coins && !game.dirty);
    offer = day_market_offer(d,0);
    press(365,624,ACT_MARKET_BUY);
    CHECK(day_market_offer(d,0).left == offer.left-1 && k->coins == coins-offer.price);
    press(1170,106,ACT_CLOSE);
}

static void local_orders(Station station, int food, int lot, int slots)
{
    FirstDay *d = &game.day;
    City *city = game.city;
    const CityBranch *b = city_second(city,station);
    CHECK(b && b->slots == slots && !b->construction && !b->opening);
    Job *original = d->kitchen.jobs+job_slot(station,0);
    int stock = d->kitchen.stock[food], coins = d->kitchen.coins;
    restaurant_select(&game,b->id);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == station && !selected_counter(&game));
    game.batch_shift = true;
    press(1060,325,ACT_START_ALL);
    if (gift_item(food)) CHECK(game.cue == CUE_PREP);
    CHECK(original->food == -1 && d->kitchen.coins == coins-slots*recipes[food].price);
    for (int i = 0; i < slots; ++i) CHECK(b->jobs[i].food == food && b->jobs[i].ticks);
    press(632,132,ACT_UPGRADE_PANEL);
    press(450,540,ACT_BOOST_5);
    CHECK(b->boost && !d->boost[station]);
    press(1170,106,ACT_CLOSE);
    story_click(&game,day_lot_index(d,lot));
    editor_action(&game,(Action){ACT_START_JOB,food});
    press(632,132,ACT_UPGRADE_PANEL);
    press(800,363,ACT_UPGRADE);
    CHECK(d->upgrades[station] == 1 && original->ticks == day_recipe_ticks(d,food));
    for (int i = 0; i < slots; ++i) CHECK(b->jobs[i].ticks == original->ticks);
    press(1170,106,ACT_CLOSE);
    // Gift recipes run longer than the five-minute boost.
    int ticks = production_eta(b->boost,original->ticks,false);
    city_houses_away(city,ticks,false);
    day_advance(d,ticks,false);
    CHECK(original->ticks > 0 && !b->jobs[slots-1].ticks);
    editor_action(&game,(Action){ACT_PANTRY,0});
    editor_action(&game,(Action){ACT_RECIPES,0});
    editor_action(&game,(Action){ACT_BOOK_SELECT,recipes[food].did});
    press(1058,603,ACT_BRANCH_FIND);
    CHECK(game.panel == NO_PANEL && game.house_highlight && game.house_selected == b->id);
    int gift_y = food == BOUQUET ? 310 : 483;
    if (gift_item(food)) {
        CHECK(!stock);
        if (!showing_gifts(&game)) press(73,544,ACT_GIFT_TRAY);
        // Empty shelf: the branch pickup wins over the running original.
        game.house_highlight = 0;
        game.house_selected = 0;
        press(72,gift_y,ACT_BRANCH_FIND);
        CHECK(game.panel == NO_PANEL && game.house_highlight && game.house_selected == b->id);
    }
    // Both addresses have pickups. Shift stays at the address under the pointer.
    day_advance(d,original->ticks,false);
    CHECK(!original->ticks);
    if (station != FRUIT) {
        restaurant_select(&game,b->id);
        press(1050,202,ACT_COLLECT_ALL);
        if (gift_item(food)) CHECK(game.cue == CUE_INGREDIENT);
        press(1170,106,ACT_CLOSE);
    } else {
        Ui ui = {.game=&game,.art=&art,.live=true};
        Rectangle boxes[PICKUP_CAPACITY];
        int n = pickup_targets(&ui,boxes);
        for (int i = 0; i < n; ++i) {
            game.pointer = (Vector2){boxes[i].x+boxes[i].width/2,boxes[i].y+boxes[i].height/2};
            Action a = menus(&game,&art,false);
            if (a.type != ACT_BRANCH_PICKUP || a.value != (int)(b-city_branch(city,0))*BRANCH_JOB_COUNT+1) continue;
            editor_action(&game,a);
            break;
        }
    }
    game.batch_shift = false;
    CHECK(original->food == food && d->kitchen.stock[food] == stock+slots*recipes[food].yield);
    for (int i = 0; i < slots; ++i) CHECK(b->jobs[i].food == -1);
    if (gift_item(food)) {
        CHECK(showing_gifts(&game) && game.gift_focus == food);
        press(72,gift_y,ACT_GIFT_FIND);
        CHECK(game.focus_left && game.focus_who == gift_recipient(d,food));
    }
}

// Leave Expansion on page two at the shared 15-home, 100-meal goal.
static void expansion_town(void)
{
    shake_town();
    City *city = game.city;
    CityQuote q;
    CHECK(city_quote(city,(Cell){-5,1},&q) && city_purchase(city,q));
    for (int x = -45; x < -36; ++x)
        for (int y = 9; y < 18; ++y)
            if (city_obstacle(city,(Cell){x,y})) CHECK(city_clear(city,(Cell){x,y},0));
    for (int i = 0; i < 5; ++i) {
        CHECK(city_house_buy(city,&game.town,(Cell){-44+3*(i%3),10+4*(i/3)},0));
        if (i < 4) city_houses_away(city,HOUSE_BUILD,false);
    }
    CivilianWish *wish = &city->homes[0].wish;
    wish->served = 100;
    wish->offer = 101;
    editor_action(&game,(Action){ACT_BUILD,0});
    press(425,75,ACT_CITY);
    editor_action(&game,(Action){ACT_BRANCH_BUILD,OVEN});
    editor_action(&game,(Action){ACT_BRANCH_BUILD,JUICER});
    CHECK(city_occupied_homes(city) == 14 && !game.branch_preview);
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    wish->served = 99;
    press(780,625,ACT_CITY_PAGE);
    editor_action(&game,(Action){ACT_BRANCH_BUILD,FRUIT});
    editor_action(&game,(Action){ACT_BRANCH_BUILD,FREEZER});
    editor_action(&game,(Action){ACT_BRANCH_BUILD,FLORIST});
    editor_action(&game,(Action){ACT_BRANCH_BUILD,PERFUMERY});
    CHECK(city_occupied_homes(city) == 15 && !game.branch_preview);
    wish->served = 100;
}

static void clear_parcel(int x, int y)
{
    CityQuote q;
    CHECK(city_quote(game.city,(Cell){x,y},&q) && city_purchase(game.city,q));
    for (int i = 0; i < DAY_EDGE*DAY_EDGE; ++i) {
        Cell c = {x*DAY_EDGE+i%DAY_EDGE,y*DAY_EDGE+i/DAY_EDGE};
        if (city_obstacle(game.city,c)) CHECK(city_clear(game.city,c,0));
    }
}

// Extend the 15/100 town one milestone at a time, without another store.
static void add_ten_homes(int step)
{
    City *city = game.city;
    int west = -7-2*step;
    clear_parcel(west+1,1);
    clear_parcel(west,1);
    for (int i = 0; i < 10; ++i) {
        CHECK(city_house_buy(city,&game.town,(Cell){west*9+1+3*(i%5),10+4*(i/5)},0));
        city_houses_away(city,HOUSE_BUILD,false);
    }
    city_wishes_init(city);
    city->homes[0].wish.served = 200+step*100;
    city->homes[0].wish.offer = 201+step*100;
}

// Resume expanded suppliers and numbered shops in the expected save format.
static void reload_expansion(const char *format)
{
    const char *path = "passport-suppliers.town3";
    CHECK(city_slot_save(game.city,path));
    FILE *f = fopen(path,"rb");
    char magic[4];
    CHECK(f && fread(magic,1,sizeof magic,f) == sizeof magic && !fclose(f));
    CHECK(!memcmp(magic,format,4));
    CHECK(city_slot_load(&game.city,path,5) && city_attach(game.city,&game.day));
    CHECK(!remove(path) && day_town(&game.day,&game.town));
}

static void orchard_room(int per_kind)
{
    FirstDay *d = &game.day, before = *d;
    int limit = 6*per_kind;
    for (int i = 0; i < TREE_TYPES; ++i) {
        int kind = APPLE_TREE+i, food = tree_defs[i].food;
        FruitTree *first = NULL, *last = NULL;
        for (int j = 0; j < TREE_LIMIT; ++j) {
            if (d->trees[j].kind != kind) continue;
            if (!first) first = &d->trees[j];
            last = &d->trees[j];
        }
        CHECK(first && last != first && city_stock_limit(game.city,d,food) == limit);
        d->kitchen.stock[food] = limit-2;
        first->ticks = 0;
        first->yield = 6;
        last->yield = 2;
        // A growing pair cannot clear the warning. Apple and Orange still have market orders.
        bool market = food == APPLE || food == FOOD_ORANGE;
        CHECK(city_batch_fits(game.city,d,food) && story_product_fits(&game,food) == market);
        CHECK((int)recipe_source(food) == (market ? MARKET : kind));
        last->ticks = 0;
        CHECK(story_product_fits(&game,food));
        d->kitchen.stock[food] = limit-1;
        CHECK(!story_product_fits(&game,food));
        d->kitchen.stock[food] = limit-2;
        press(259+254*i,531,ACT_FIND);
        int index = town_at(&game.town,footprints,(Cell){last->x,last->y});
        CHECK(index >= 0 && game.find_left && game.find_index == index);
        if (!market) {
            editor_action(&game,(Action){ACT_PANTRY,0});
            editor_action(&game,(Action){ACT_RECIPES,0});
            editor_action(&game,(Action){ACT_BOOK_SELECT,recipes[food].did});
            press(1058,603,ACT_FIND);
            CHECK(game.find_index == index && d->kitchen.stock[food] == limit-2);
        }
        *d = before;
        editor_action(&game,(Action){ACT_BUILD,0});
        press(830,148,ACT_BUILD_PAGE);
    }
}

static void full_city_orchard(int per_kind)
{
    expansion_town();
    City *city = game.city;
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    CHECK(!city_branch_count(city) && day_trees(d,-1) == 3);
    k->coins = 1000000;
    for (int n = 12; n < per_kind; n += 6) add_ten_homes((n-12)/6);
    if (per_kind > 12) clear_parcel(-1,2);
    if (per_kind > 30) clear_parcel(-1,3);
    if (per_kind == 48) {
        clear_parcel(-1,0);
        clear_parcel(-1,-1);
    }
    int capacity = per_kind*TREE_TYPES;
    CHECK(city_orchard_capacity(city,d) == capacity);
    size_t home = city_home_count(city)-1;
    uint64_t meals = city_served(city);
    Action shortcut = button_at(914,80,ACT_BUILD);
    CHECK(shortcut.value == ORCHARD_PAGE);
    d->construction[MARKET_LOT] = 1;
    editor_action(&game,shortcut);
    CHECK(game.panel == CITY_PANEL && city_orchard_capacity(city,d) == STORY_TREES);
    d->construction[MARKET_LOT] = 0;
    press(914,80,ACT_BUILD);
    CHECK(game.panel == BUILD_PANEL && game.build_page == ORCHARD_PAGE);
    for (int i = 0; i < TREE_TYPES; ++i) {
        int kind = APPLE_TREE+i, x = 259+254*i;
        CHECK(city_tree_limit(city,d,kind) == per_kind);
        for (int n = day_trees(d,kind); n < per_kind; ++n) {
            int coins = k->coins, xp = k->xp, slot = day_trees(d,-1);
            int price = tree_defs[i].price;
            bool new_tier = !i && n == per_kind-6;
            if (new_tier) {
                // The first apple of a new tier can precede the old overall limit.
                CHECK(slot < capacity-24);
                Action plant = button_at(x,593,ACT_LOT);
                CHECK(plant.value == TREE_OFFER+i);
                press(704,148,ACT_BUILD_PAGE);
                editor_action(&game,plant);
                CHECK(game.panel == BUILD_PANEL && game.build_page == 6);
                press(830,148,ACT_BUILD_PAGE);
                unsigned stamps = d->stamps;
                d->stamps = 0;
                press(x,593,ACT_BLOCK);
                d->stamps = stamps;
                drag(1,(Vector2){x,593});
                CHECK(game.pressed_action.type == ACT_LOT);
                city->homes[home].construction = 1;
                drag(3,(Vector2){x,593});
                CHECK(city_orchard_capacity(city,d) == capacity-24 && game.tool == BROWSE);
                press(x,593,ACT_BLOCK);
                city->homes[home].construction = 0;
                city->homes[0].wish.served = meals-1;
                press(x,593,ACT_BLOCK);
                editor_action(&game,plant);
                CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
                city->homes[0].wish.served = meals;
                k->coins = price-1;
                press(x,593,ACT_BLOCK);
                k->coins = coins;
            }
            drag(1,(Vector2){x,593});
            drag(3,(Vector2){x,593});
            CHECK(game.tool == PLACE && game.preview.kind == kind && k->coins == coins);
            Cell at = slot < 48 ? (Cell){-10+(slot-3)%9,10+(slot-3)/9} :
                                  (Cell){-9+(slot-48)%9,18+(slot-48)/9};
            game.camera.center = project(at.x,at.y);
            drag(1,(Vector2){640,360});
            drag(3,(Vector2){640,360});
            CHECK(game.pinned && game.preview.x == at.x && game.preview.y == at.y && tree_offer_current(&game));
            if (new_tier) {
                drag(1,(Vector2){714,630});
                Action confirm = game.pressed_action;
                CHECK(confirm.type == ACT_CONFIRM);
                city->homes[0].wish.served = meals-1;
                drag(3,(Vector2){714,630});
                CHECK(!tree_offer_current(&game) && preview_result(&game) == PLACE_INVALID);
                press(714,630,ACT_BLOCK);
                editor_action(&game,confirm);
                CHECK(game.tool == PLACE && k->coins == coins && day_trees(d,kind) == n);
                city->homes[0].wish.served = meals;
                city->homes[home].construction = 1;
                editor_action(&game,(Action){ACT_CONFIRM,0}); // Enter also checks the live allowance.
                CHECK(game.tool == PLACE && k->coins == coins && k->xp == xp);
                city->homes[home].construction = 0;
            }
            drag(1,(Vector2){714,630});
            drag(3,(Vector2){714,630});
            CHECK(game.tool == BROWSE && k->coins == coins-price && k->xp == xp+1);
            CHECK(day_trees(d,kind) == n+1 && d->trees[slot].kind == kind);
            editor_action(&game,(Action){ACT_BUILD,0});
            press(830,148,ACT_BUILD_PAGE);
        }
        press(x,593,ACT_BLOCK);
        editor_action(&game,(Action){ACT_LOT,TREE_OFFER+i});
        CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE && day_trees(d,kind) == per_kind);
    }

    CHECK(day_trees(d,-1) == capacity && !city_branch_count(city) && day_valid(d));
    orchard_room(per_kind);
    int end = capacity-1;
    FruitTree *last = &d->trees[end], *previous = &d->trees[end-1];
    Cell old = {last->x,last->y}, moved = {-1,per_kind == 48 ? -1 : 16};
    CityId address = city_at(city,old);
    int index = town_at(&game.town,footprints,old), xp = k->xp;
    CHECK(index >= 0 && address && last->kind == LIME_TREE);
    int ticks = last->ticks, yield = last->yield;
    editor_action(&game,(Action){ACT_CLOSE,0});
    k->coins = 0;
    press(925,635,ACT_MOVE);
    story_click(&game,index);
    CHECK(game.tool == PLACE && game.moving == index);
    game.camera.center = project(moved.x,moved.y);
    drag(1,(Vector2){640,360});
    drag(3,(Vector2){640,360});
    press(714,630,ACT_CONFIRM);
    CHECK(city_at(city,moved) == address && !city_at(city,old) && day_tree_at(d,moved) == end);
    CHECK(!k->coins && k->xp == xp && last->ticks == ticks && last->yield == yield);
    if (per_kind >= 36) {
        reload_expansion(per_kind == 36 ? "BBCT" : per_kind == 42 ? "BBCV" : "BBCX");
        city = game.city;
        CHECK(day_tree_at(d,moved) == capacity-1 && city_at(city,moved) == address);
        CHECK(last->ticks == ticks && last->yield == yield);
    }

    // Find the only ripe lime, even when its entire harvest can't fit.
    last->ticks = 1;
    previous->ticks = 2;
    CHECK(orchard_step(d,1));
    int limit = city_stock_limit(city,d,FOOD_LIME);
    k->stock[FOOD_LIME] = limit-yield+1;
    CHECK(!story_product_fits(&game,FOOD_LIME));
    editor_action(&game,(Action){ACT_BUILD,0});
    press(830,148,ACT_BUILD_PAGE);
    press(1021,531,ACT_FIND);
    CHECK(game.panel == NO_PANEL && game.find_left && game.find_index == index);
    story_click(&game,index);
    CHECK(strstr(game.message,"Pantry full") && !last->ticks && last->yield == yield && k->xp == xp);
    CHECK(k->stock[FOOD_LIME] == limit-yield+1);
    CHECK(orchard_step(d,1));
    k->stock[FOOD_LIME] = 0;
    game.batch_shift = true;
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle boxes[PICKUP_CAPACITY];
    int count = pickup_targets(&ui,boxes);
    for (int i = 0; i < count; ++i) {
        game.pointer = (Vector2){boxes[i].x+boxes[i].width/2,boxes[i].y+boxes[i].height/2};
        Action a = menus(&game,&art,false);
        if (a.type != ACT_HARVEST_TREE || a.value != end) continue;
        editor_action(&game,a);
        break;
    }
    game.batch_shift = false;
    CHECK(last->ticks == ticks && !previous->ticks && k->stock[FOOD_LIME] == yield && k->xp == xp+1);
    editor_action(&game,(Action){ACT_PANTRY,0});
    editor_action(&game,(Action){ACT_RECIPES,0});
    editor_action(&game,(Action){ACT_BOOK_SELECT,recipes[FOOD_LIME].did});
    press(1058,603,ACT_FIND);
    CHECK(game.find_left && game.find_index >= 0);
    Object next = game.town.objects[game.find_index];
    CHECK(day_tree_at(d,(Cell){next.x,next.y}) == end-1);
    k->stock[FOOD_LIME] = limit-previous->yield;
    story_click(&game,game.find_index);
    CHECK(k->stock[FOOD_LIME] == limit && k->xp == xp+2 && day_valid(d));
    city_free(city);
    game.city = NULL;
}

static Action seed_hit(Viewport view, int x, int y)
{
    // Round down to a physical mouse pixel, including at the minimum window size.
    game.pointer = viewport_pointer(view,(Vector2){(int)(x*view.scale),(int)(y*view.scale)});
    return menus(&game,&art,false);
}

// Exercise the real press, modifier capture and release at the minimum window
// size. Let go of Shift before mouse-up, as a player can on any row or pickup.
static Action garden_click(int x, int y, ActionType type, int shift)
{
    Vector2 point = viewport_pointer(viewport_fit(640,360),(Vector2){x/2,y/2});
    held_shift = shift;
    drag(1,point);
    Action button = game.pressed_action;
    CHECK(game.pressed && button.type == type);
    held_shift = 0;
    drag(3,point);
    CHECK(!game.pressed);
    return button;
}

// A Shift-click anywhere on a recipe row can bring the confirmation up
// directly under the pointer. Only a separate gesture should spend coins.
static void repeat_review(int y, int food)
{
    Kitchen before = game.day.kitchen;
    for (int x = 984; x >= 800; x -= 184) {
        CHECK(garden_click(x,y,ACT_START_ALL,KEY_LEFT_SHIFT).value == food);
        CHECK(game.panel == PLANT_PANEL && planting_current(&game));
        int serial = game.planting.serial;
        // A series can drift beyond the first click a few pixels at a time.
        const int drift[] = {4,8,12,6};
        for (int i = 0; i < 4; ++i) {
            editor_update(&game,&art,.28f);
            garden_click(x-drift[i],y+2,ACT_BLOCK,i%2 ? 0 : KEY_LEFT_SHIFT);
        }
        CHECK(game.panel == PLANT_PANEL && game.planting.serial == serial);
        CHECK(!memcmp(&game.day.kitchen,&before,sizeof before));
        CHECK(button_at(660,480,ACT_PLANT_CONFIRM).value == serial);
        // A held repeat stays blocked even if the guard expires before release.
        drag(1,(Vector2){x,y});
        CHECK(game.pressed_action.type == ACT_BLOCK);
        mouse_phase = 3;
        editor_update(&game,&art,.6f);
        CHECK(game.panel == PLANT_PANEL && !memcmp(&game.day.kitchen,&before,sizeof before));
        drag(1,(Vector2){x,y});
        CHECK(game.pressed_action.type == ACT_PLANT_CONFIRM);
        drag(3,(Vector2){408,480});
        garden_click(408,480,ACT_CLOSE,0);
        CHECK(game.panel == PRODUCTION_PANEL);
    }
    // Reduce a two-plant order to one. Another click on Pay must not
    // spend the remaining coins through Plant or reopen the order.
    int price = recipes[food].price;
    game.day.kitchen.coins = 2*price;
    garden_click(984,y,ACT_START_ALL,KEY_LEFT_SHIFT);
    garden_click(462,264,ACT_PLANT_DELTA,0);
    CHECK(game.planting.count == 1 && game.planting.maximum == 2);
    garden_click(984,y,ACT_PLANT_CONFIRM,0);
    CHECK(game.panel == PRODUCTION_PANEL && game.day.kitchen.coins == price);
    Kitchen after = game.day.kitchen;
    garden_click(978,y,ACT_BLOCK,0);
    garden_click(972,y,ACT_BLOCK,KEY_RIGHT_SHIFT);
    CHECK(game.panel == PRODUCTION_PANEL && !memcmp(&game.day.kitchen,&after,sizeof after));
    editor_update(&game,&art,.6f);
    CHECK(garden_click(984,y,ACT_START_JOB,0).value == food);
    CHECK(!game.day.kitchen.coins);
    game.day.kitchen = before;
}

static void check_seed_shop(bool ripe)
{
    static const int crops[] = {LETTUCE,TOMATO,ONION,FOOD_KELP,POTATO};
    for (int scale = 1; scale <= 2; ++scale) {
        Viewport view = viewport_fit(640*scale,360*scale);
        CHECK(seed_hit(view,630,132).type == ACT_UPGRADE_PANEL && seed_hit(view,1010,120).type == ACT_SPEED);
        for (int shift = 0; shift <= 1; ++shift) {
            game.batch_shift = shift;
            for (int i = 0; i < 24; ++i) {
                Action card = seed_hit(view,269+78*(i%12),192+68*(i/12));
                if (!ripe) CHECK(card.type == ACT_BLOCK);
                else {
                    CHECK(card.type == (shift ? ACT_COLLECT_ALL : ACT_COLLECT));
                    CHECK(card.value == job_slot(FARM,i));
                }
            }
            CHECK(seed_hit(view,1127,226).type == ACT_BLOCK && seed_hit(view,1127,310).type == ACT_BLOCK);
            for (int i = 0; i < 5; ++i) {
                Action plant = seed_hit(view,1064,376+68*i);
                if (ripe) CHECK(plant.type == ACT_BLOCK);
                else CHECK(plant.type == (shift ? ACT_START_ALL : ACT_START_JOB) && plant.value == crops[i]);
            }
        }
    }
    game.batch_shift = false;
}

static void full_city_garden(void)
{
    expansion_town();
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    d->growth_orders = d->wishes[SPONGEBOB].served = 100;
    CHECK(day_plot_limit(d) == 10 && city_plot_limit(game.city,d) == 22);
    press(260,80,ACT_BUILD);
    for (int i = 3; i < 24; ++i) {
        if (i == 19) d->growth_orders = d->wishes[SPONGEBOB].served = 150;
        if (i != 3) editor_action(&game,(Action){i == 23 ? ACT_GUIDE : ACT_BUILD,0});
        if (i == 23) press(995,475,ACT_LOT);
        else press(1015,589,ACT_LOT);
        int coins = k->coins;
        Object plot = {GARDEN,-10+(i-3)%5,10+(i-3)/5};
        game.pinned = true;
        game.preview = plot;
        if (i == 18) {
            // A newly earned Story plot takes priority over a quoted City plot.
            CHECK(game.plot_cost == 400 && d->city_plots == 8);
            d->growth_orders = d->wishes[SPONGEBOB].served = 125;
            CHECK(!plot_offer_current(&game) && city_plot_price(game.city,d) == 300);
            press(714,630,ACT_BLOCK);
            editor_action(&game,(Action){ACT_CONFIRM,0});
            CHECK(game.tool == PLACE && day_slots(d,FARM) == 18 && k->coins == coins);
            editor_action(&game,(Action){ACT_CLOSE,0});
            editor_action(&game,(Action){ACT_BUILD,0});
            press(1015,589,ACT_LOT);
            game.pinned = true;
            game.preview = plot;
        }
        int price = i < 10 ? day_plot_price(d) : i == 18 ? 300 : 400;
        CHECK(game.plot_cost == price && game.plot_number == i+1 && plot_offer_current(&game));
        press(714,630,ACT_CONFIRM);
        CHECK(game.tool == BROWSE && day_slots(d,FARM) == i+1 && k->coins == coins-price);
    }
    CHECK(d->city_plots == 12 && day_valid(d) && city_stock_limit(game.city,d,POTATO) == 250);
    int coins = k->coins;
    story_click(&game,2);
    check_seed_shop(false);
    game.batch_shift = true;
    CHECK(!strcmp(ui_planting_caption(&game,1,24),"Review x24"));
    press(1064,580,ACT_START_ALL);
    CHECK(game.panel == PLANT_PANEL && game.planting.maximum == 24 && game.planting.empty.words[0] == 0xffffffu);
    // Same balance, only the highest ordinal changed. Don't redirect a stale order.
    CHECK(day_start(d,83,POTATO));
    k->coins = coins;
    CHECK(!planting_current(&game));
    press(807,480,ACT_BLOCK);
    editor_action(&game,(Action){ACT_PLANT_CONFIRM,game.planting.serial});
    CHECK(game.panel == PRODUCTION_PANEL && k->coins == coins && empty_planting_slots(d,FARM) == 0x7fffffu);
    editor_action(&game,(Action){ACT_CLOSE,0});
    int last = town_at(&game.town,footprints,d->extra_plots[20]);
    CityId address = city_at(game.city,d->extra_plots[20]);
    CHECK(last >= 0 && address && garden_number(&game,last) == 24);
    editor_action(&game,(Action){ACT_MOVE,last});
    game.pinned = true;
    game.preview = (Object){GARDEN,-1,16};
    press(714,630,ACT_CONFIRM);
    CHECK(city_at(game.city,(Cell){-1,16}) == address && k->coins == coins);
    story_click(&game,last);
    CHECK(game.slot == 83 && k->jobs[83].food == POTATO && k->jobs[83].ticks == 1200*SIM_HZ);
    editor_action(&game,(Action){ACT_CLOSE,0});

    story_click(&game,2);
    press(1064,580,ACT_START_ALL);
    CHECK(game.panel == PLANT_PANEL && game.planting.maximum == 23 && game.planting.food == FOOD_KELP);
    int stale = game.planting.serial;
    press(462,264,ACT_PLANT_DELTA);
    editor_action(&game,(Action){ACT_PLANT_CONFIRM,stale});
    CHECK(game.panel == PLANT_PANEL && game.planting.count == 22 && k->coins == coins);
    press(807,480,ACT_PLANT_CONFIRM);
    CHECK(k->coins == coins-22*12 && available_slot(&game) == 82 && k->jobs[81].food == FOOD_KELP);
    game.batch_shift = false;
    // Plot 23 is next, but none of the 24 cards display a number.
    CHECK(!strcmp(ui_planting_caption(&game,23,1),"Plant"));
    press(1064,376,ACT_START_JOB);
    CHECK(k->jobs[82].food == LETTUCE && k->jobs[83].food == POTATO && !empty_planting_slots(d,FARM));
    int seconds;
    Action target = ui_producer_target(&game,POTATO,&seconds);
    CHECK(target.type == ACT_FIND && target.value == SEED_SHOP && seconds == 1200);
    press(1010,120,ACT_SPEED);
    CHECK(game.fast && ui_producer_target(&game,POTATO,&seconds).value == SEED_SHOP && seconds == 60);
    CHECK(day_advance(d,60*SIM_HZ-1,game.fast));
    CHECK(!k->jobs[82].ticks && k->jobs[83].ticks == 20);
    for (int scale = 1; scale <= 2; ++scale) {
        Viewport view = viewport_fit(640*scale,360*scale);
        CHECK(seed_hit(view,1049,270).type == ACT_COLLECT && seed_hit(view,1127,270).type == ACT_BLOCK);
    }
    CHECK(day_advance(d,1,game.fast));
    k->stock[POTATO] = 249;
    check_seed_shop(true);
    press(1127,260,ACT_COLLECT);
    CHECK(game.panel == FULL_PANEL && game.full_slot == 83);
    press(405,602,ACT_CLOSE);
    press(1049,260,ACT_COLLECT);
    CHECK(k->stock[LETTUCE] == 3 && k->jobs[82].food == -1 && k->jobs[81].food == FOOD_KELP);
    game.batch_shift = true;
    press(1127,260,ACT_COLLECT_ALL);
    CHECK(d->kelp_harvests == 22 && k->stock[FOOD_KELP] == 44 && empty_planting_slots(d,FARM) == 0x7fffffu);
    CHECK(k->stock[POTATO] == 249 && k->jobs[83].food == POTATO && strstr(game.message,"1 waiting"));
    --k->stock[POTATO];
    game.batch_shift = false;
    press(1127,260,ACT_COLLECT);
    CHECK(k->stock[POTATO] == 250 && empty_planting_slots(d,FARM) == 0xffffffu && day_valid(d));
    editor_action(&game,(Action){ACT_CLOSE,0});
    story_click(&game,last);
    CHECK(!strcmp(ui_planting_caption(&game,garden_number(&game,last),1),"Plant on 24"));
    k->coins = 17;
    game.batch_shift = true;
    editor_action(&game,(Action){ACT_START_ALL,ONION});
    CHECK(game.panel == PLANT_PANEL && game.planting.maximum == 2 && game.planting.slot == 83);
    press(807,480,ACT_PLANT_CONFIRM);
    CHECK(k->coins == 1 && k->jobs[83].food == ONION && k->jobs[0].food == ONION && k->jobs[1].food < 0);
    city_free(game.city);
    game.city = NULL;
}

static void second_market_and_bakery(void)
{
    expansion_town();
    City *city = game.city;
    FirstDay *d = &game.day;
    editor_action(&game,(Action){ACT_BRANCH_BUILD,OVEN}); // Stale first-page action.
    CHECK(!game.branch_preview);
    d->construction[MARKET_LOT] = 1;
    editor_action(&game,(Action){ACT_BRANCH_BUILD,FRUIT});
    CHECK(!game.branch_preview);
    d->construction[MARKET_LOT] = 0;
    int coins = d->kitchen.coins;
    press(1058,412,ACT_BRANCH_BUILD);
    CHECK(game.branch_preview && game.preview.kind == MARKET);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == CITY_PANEL && game.overview.page == 1 && d->kitchen.coins == coins);
    press(1058,412,ACT_BRANCH_BUILD);
    game.pinned = true;
    game.preview = (Object){MARKET,-9,10};
    game.preview_flipped = 0;
    press(958,634,ACT_CONFIRM);
    CHECK(d->kitchen.coins == coins-2500 && city_branch_count(city) == 1);
    CHECK(city_branch(city,0)->station == FRUIT && city_branch(city,0)->construction == 120*SIM_HZ);
    editor_action(&game,(Action){ACT_BUILD,0});
    press(425,75,ACT_CITY);
    editor_action(&game,(Action){ACT_BRANCH_BUILD,FREEZER}); // Stale second-page action.
    CHECK(!game.branch_preview);
    d->construction[BAKERY_LOT] = 1;
    editor_action(&game,(Action){ACT_BRANCH_BUILD,OVEN});
    CHECK(!game.branch_preview);
    d->construction[BAKERY_LOT] = 0;
    press(1058,484,ACT_BRANCH_BUILD);
    CHECK(game.branch_preview && game.preview.kind == BAKERY);
    game.pinned = true;
    game.preview = (Object){BAKERY,-5,10};
    game.preview_flipped = 0;
    press(958,634,ACT_CONFIRM);
    CHECK(d->kitchen.coins == coins-4500 && city_branch_count(city) == 2);
    CHECK(city_branch(city,1)->station == OVEN && city_branch(city,1)->construction == 60*SIM_HZ);
    CityId bakery = city_branch(city,1)->id, market = city_branch(city,0)->id;
    restaurant_select(&game,bakery);
    press(880,521,ACT_BRANCH_FINISH);
    CHECK(branch_sites_equal(game.pending_branch_open,branch_site_bit(OVEN,2)) && !counter_open(city));
    press(873,521,ACT_BRANCH_WELCOME);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == OVEN);
    game.station = FRUIT; // A mismatched address can't buy even a current special.
    editor_action(&game,(Action){ACT_MARKET_BUY,d->market.round*MARKET_OFFERS});
    CHECK(d->kitchen.coins == coins-4500 && !d->market.sold[0]);
    game.station = OVEN;
    press(1170,106,ACT_CLOSE);
    city_houses_away(city,120*SIM_HZ,false);
    editor_action(&game,(Action){ACT_BUILD,0});
    press(425,75,ACT_CITY);
    press(780,625,ACT_CITY_PAGE);
    press(1058,412,ACT_CITY_LOCATIONS);
    CHECK(game.overview.tab == CITY_SHOPS && game.overview.page == 1);
    press(1058,540,ACT_BRANCH_FIND);
    CHECK(game.house_selected == market && game.house_highlight);
    shared_specials(market);
    local_orders(FRUIT,APPLE,MARKET_LOT,2);
    local_orders(OVEN,BUN,BAKERY_LOT,3);

    // Orchard-only recipes still point to trees and can fill the enlarged pantry.
    editor_action(&game,(Action){ACT_PANTRY,0});
    editor_action(&game,(Action){ACT_RECIPES,0});
    editor_action(&game,(Action){ACT_BOOK_SELECT,recipes[LEMON].did});
    press(1058,603,ACT_FIND);
    Object tree = game.town.objects[game.find_index];
    CHECK(tree.kind == LEMON_TREE);
    int index = day_tree_at(d,(Cell){tree.x,tree.y});
    CHECK(index >= 0);
    d->trees[index].ticks = 0;
    d->kitchen.stock[LEMON] = city_stock_limit(city,d,LEMON)-d->trees[index].yield;
    CHECK(d->kitchen.stock[LEMON] > day_stock_limit(d,LEMON));
    editor_action(&game,(Action){ACT_HARVEST_TREE,index});
    CHECK(d->trees[index].ticks && d->kitchen.stock[LEMON] == city_stock_limit(city,d,LEMON));

    CHECK(!counter_open(city));
    CityId grill = city_branch_buy(city,&game.town,GRILL,2,(Cell){-5,14},1);
    CHECK(grill);
    city_houses_away(city,SECOND_GRILL_BUILD,false);
    CHECK(city_branch_welcome(city,grill) && counter_open(city));
    restaurant_select(&game,market);
    press(1114,35,ACT_BLOCK);
    press(1170,106,ACT_CLOSE);
    d->kitchen.stock[TOAST] = 10;
    restaurant_select(&game,bakery);
    press(1114,35,ACT_COUNTER);
    stock_portion(COUNTER_BAKERY_2,TOAST,257);
    CHECK(!counter_count(city,COUNTER_BAKERY,TOAST) && counters_valid(city));
    CHECK(day_valid(d) && city_branches_valid(city,&game.town));
    city_free(city);
    game.city = NULL;
}

static void local_freezers(void)
{
    FirstDay *d = &game.day;
    const CityBranch *ice = city_second(game.city,FREEZER);
    int original = day_lot_index(d,ICE_CREAM_LOT);
    Vector2 add = {999,614};
    int jelly = d->jelly;
    CHECK(ice && ice->slots == 1 && day_slots(d,FREEZER) == 1);
    game.dirty = false;
    story_click(&game,original);
    drag(1,add);
    Action first = game.pressed_action;
    CHECK(first.type == ACT_ADD_FREEZER && first.value == 1);
    editor_action(&game,(Action){ACT_CLOSE,0});
    restaurant_select(&game,ice->id);
    drag(3,add); // Same count and button, different shop.
    editor_action(&game,first);
    drag(1,add);
    Action second = game.pressed_action;
    CHECK(second.type == ACT_ADD_FREEZER && second.value != first.value);
    editor_action(&game,(Action){ACT_CLOSE,0});
    story_click(&game,original);
    drag(3,add);
    editor_action(&game,second);
    game.production_index = day_lot_index(d,JUICE_LOT);
    editor_action(&game,first);
    CHECK(!game.dirty && d->jelly == jelly && ice->slots == 1 && day_slots(d,FREEZER) == 1);
    game.production_index = original;
    press(999,614,ACT_ADD_FREEZER);
    editor_action(&game,first); // Stale count.
    CHECK(d->jelly == jelly-25 && day_slots(d,FREEZER) == 2 && ice->slots == 1);
    CHECK(strstr(game.message,"Ice Cream Shop 1"));
    press(1170,106,ACT_CLOSE);

    restaurant_select(&game,ice->id);
    game.dirty = false;
    game.production_index = original;
    editor_action(&game,second); // A branch must not have a Story index.
    game.production_index = -1;
    editor_action(&game,(Action){ACT_ADD_FREEZER,INT_MIN});
    CHECK(!game.dirty && d->jelly == jelly-25 && ice->slots == 1);
    d->jelly = 24;
    press(999,614,ACT_BLOCK);
    editor_action(&game,second);
    CHECK(!game.dirty && d->jelly == 24 && ice->slots == 1);
    d->jelly = jelly-25;
    for (int slots = 2; slots <= FREEZER_COUNT; ++slots) {
        game.dirty = false;
        press(999,614,ACT_ADD_FREEZER);
        editor_action(&game,second);
        CHECK(game.dirty && ice->slots == slots && d->jelly == jelly-25*slots);
        CHECK(strstr(game.message,"Ice Cream Shop 2") && day_slots(d,FREEZER) == 2);
    }
    press(999,614,ACT_BLOCK);
    CHECK(city_slots(game.city,d,FREEZER) == 9 && city_stock_limit(game.city,d,SEA_SALT) == 50);
    press(1170,106,ACT_CLOSE);
}

static void finish_quotes(void)
{
    expansion_town();
    editor_action(&game,(Action){ACT_CLOSE,0});
    editor_action(&game,(Action){ACT_CLOSE,0});
    City *city = game.city;
    CHECK(city_branch_buy(city,&game.town,JUICER,2,(Cell){-5,10},0));
    CHECK(city_branch_buy(city,&game.town,FREEZER,2,(Cell){-9,10},0));
    const CityBranch *juice = city_second(city,JUICER), *ice = city_second(city,FREEZER);
    int jelly = game.day.jelly, price = branch_skip_cost(juice);
    CHECK(price == 10 && branch_skip_cost(ice) == price);
    game.dirty = false;
    Vector2 finish = {880,521};
    restaurant_select(&game,juice->id);
    drag(1,finish);
    Action first = game.pressed_action;
    CHECK(first.type == ACT_BRANCH_FINISH);
    editor_action(&game,(Action){ACT_CLOSE,0});
    restaurant_select(&game,ice->id);
    drag(3,finish); // Same button and price, different site.
    editor_action(&game,first);
    CHECK(!game.dirty && game.day.jelly == jelly && juice->construction && ice->construction);

    Action second = menus(&game,&art,false);
    CHECK(second.type == ACT_BRANCH_FINISH && second.value != first.value);
    game.panel = PRODUCTION_PANEL;
    editor_action(&game,second);
    game.panel = RESTAURANT_PANEL;
    game.station = JUICER;
    editor_action(&game,second);
    game.station = FREEZER;
    game.production_index = day_lot_index(&game.day,ICE_CREAM_LOT);
    editor_action(&game,second);
    game.production_index = -1;
    CHECK(!game.dirty && game.day.jelly == jelly && !branch_sites_any(game.pending_branch_open));

    drag(1,finish);
    city_branches_step(city,30*SIM_HZ,false);
    drag(3,finish);
    CHECK(strstr(game.message,"Check the jelly cost"));
    editor_action(&game,second);
    CHECK(!game.dirty && game.day.jelly == jelly && branch_skip_cost(ice) == price-1);
    drag(1,finish);
    city_branches_step(city,1,false); // The displayed price stays the same.
    drag(3,finish);
    CHECK(game.dirty && !ice->construction && juice->construction && game.day.jelly == jelly-(price-1));
    CHECK(branch_sites_equal(game.pending_branch_open,branch_site_bit(FREEZER,2)));
    city_free(city);
    game.city = NULL;
}

static void second_juice_and_ice(bool ice_first)
{
    expansion_town();
    City *city = game.city;
    FirstDay *d = &game.day;
    d->jelly = 500;
    for (int i = 0; i < 2; ++i) {
        bool ice = i ? !ice_first : ice_first;
        Station station = ice ? FREEZER : JUICER;
        int lot = ice ? ICE_CREAM_LOT : JUICE_LOT;
        int price = ice ? 6500 : 3000;
        int y = ice ? 340 : 556;
        if (i) {
            editor_action(&game,(Action){ACT_BUILD,0});
            press(425,75,ACT_CITY);
        }
        if (game.overview.page != (ice ? 1u : 0u)) press(ice ? 780 : 490,625,ACT_CITY_PAGE);
        d->construction[lot] = 1;
        editor_action(&game,(Action){ACT_BRANCH_BUILD,station});
        CHECK(!game.branch_preview);
        d->construction[lot] = 0;
        int coins = d->kitchen.coins;
        d->kitchen.coins = price-1;
        press(1058,y,ACT_BLOCK);
        d->kitchen.coins = coins;
        press(1058,y,ACT_BRANCH_BUILD);
        CHECK(game.branch_preview && game.branch_station == station && game.preview.kind == lot_kinds[lot]);
        game.pinned = true;
        game.preview = (Object){lot_kinds[lot],ice ? -9 : -5,10};
        game.preview_flipped = 0;
        press(958,634,ACT_CONFIRM);
        const CityBranch *b = city_branch(city,i);
        CHECK(b && b->station == station && b->construction == 300*SIM_HZ && d->kitchen.coins == coins-price);
    }
    CHECK(!city_work_slots(city,d));
    city_houses_away(city,300*SIM_HZ,false);
    CHECK(!counter_open(city) && !branch_sites_any(d->branch_sites) && !d->stash && d->stash_done == 1);
    CHECK(!d->kelp_furry && !d->shakes_made && !d->shakes_served);
    local_freezers();
    d->kitchen.stock[APPLE] = 12;
    local_orders(JUICER,APPLE_JUICE,JUICE_LOT,2);
    CHECK(!d->kitchen.stock[APPLE] && city_stock_limit(city,d,APPLE_JUICE) == 25);
    local_orders(FREEZER,SEA_SALT,ICE_CREAM_LOT,7);

    CityId grill = city_branch_buy(city,&game.town,GRILL,2,(Cell){-5,14},1);
    CHECK(grill);
    city_houses_away(city,SECOND_GRILL_BUILD,false);
    CHECK(city_branch_welcome(city,grill) && counter_open(city));
    restaurant_select(&game,city_second(city,JUICER)->id);
    press(1114,35,ACT_COUNTER);
    stock_portion(COUNTER_JUICE_2,APPLE_JUICE,257);
    leave_counter(621);
    restaurant_select(&game,city_second(city,FREEZER)->id);
    editor_action(&game,(Action){ACT_STASH_PANEL,PATRICK});
    CHECK(game.panel == PRODUCTION_PANEL && !d->stash);
    press(1114,35,ACT_COUNTER);
    stock_portion(COUNTER_ICE_2,SEA_SALT,257);
    leave_counter(405);
    CHECK(!counter_count(city,COUNTER_ICE,-1) && !counter_count(city,COUNTER_JUICE,-1));
    CHECK(counters_valid(city) && day_valid(d) && city_branches_valid(city,&game.town));
    city_free(city);
    game.city = NULL;
}

static void gifts_page(void)
{
    editor_action(&game,(Action){ACT_BUILD,0});
    press(910,75,ACT_BUILD_PAGE);
    CHECK(game.panel == BUILD_PANEL && game.build_page == GIFT_PAGE);
}

static void original_gift_cards(void)
{
    full_town();
    FirstDay *d = &game.day;
    d->gifts[1] = (GiftOrder){0};
    d->construction[PERFUME_LOT] = build_ticks(PERFUME_LOT);
    game.city = city_import(d,881);
    CHECK(game.city && city_attach(game.city,d));
    gifts_page();
    press(385,566,ACT_BLOCK); // The tutorial stays until Full house is stamped.
    press(896,566,ACT_BLOCK);
    press(913,369,ACT_FIND);
    CHECK(game.panel == NO_PANEL && game.find_index == day_lot_index(d,PERFUME_LOT));
    CHECK(passport_claim(d,35,NULL));
    int coins = d->kitchen.coins;
    // Both shortcuts work before the first house or the original perfume opening.
    for (int i = 0; i < 2; ++i) {
        gifts_page();
        press(i ? 896 : 385,566,ACT_GIFT_EXPANSION);
        CHECK(game.panel == CITY_PANEL && game.overview.page == 1);
        press(1058,i ? 556 : 484,ACT_CITY_SHOP);
        CHECK(game.panel == NO_PANEL && game.find_index == day_lot_index(d,i ? PERFUME_LOT : FLOWER_LOT));
        CHECK(!city_branch_count(game.city) && d->kitchen.coins == coins);
    }
    city_free(game.city);
    game.city = NULL;
}

static void find_gift_card(Station s)
{
    const CityBranch *b = city_second(game.city,s);
    CHECK(b);
    gifts_page();
    press(s == FLORIST ? 267 : 778,566,ACT_BRANCH_FIND);
    CHECK(game.panel == NO_PANEL && game.tool == BROWSE && !game.branch_selected);
    CHECK(game.house_highlight && game.house_selected == b->id && !game.find_left);
    Footprint f = oriented(footprints[chain_kind(s)],b->facing);
    Vector2 center = project(b->at.x+(f.w-1)*.5f,b->at.y+(f.h-1)*.5f);
    CHECK(game.camera.center.x == center.x && game.camera.center.y == center.y-52);
}

static void gift_cards(bool perfume_first)
{
    expansion_town();
    City *city = game.city;
    FirstDay *d = &game.day;
    editor_action(&game,(Action){ACT_CLOSE,0});
    editor_action(&game,(Action){ACT_CLOSE,0});
    // Vary both the purchase order and the starting branch index.
    if (perfume_first) {
        CHECK(city_branch_buy(city,&game.town,OVEN,2,(Cell){-5,14},0));
        city_houses_away(city,SECOND_OVEN_BUILD,false);
    }
    int coins = d->kitchen.coins, jelly = d->jelly;
    for (int i = 0; i < 2; ++i) {
        bool perfume = i ? !perfume_first : perfume_first;
        Station s = perfume ? PERFUMERY : FLORIST;
        gifts_page();
        game.pointer = (Vector2){perfume ? 896 : 385,566};
        Action expand = menus(&game,&art,false);
        CHECK(expand.type == ACT_GIFT_EXPANSION && expand.value == (int)s);
        editor_action(&game,expand);
        CHECK(game.panel == CITY_PANEL && game.overview.tab == CITY_GROWTH && game.overview.page == 1);
        press(1058,perfume ? 556 : 484,ACT_BRANCH_BUILD);
        CHECK(game.branch_preview && game.branch_station == s && d->kitchen.coins == coins);
        game.pinned = true;
        game.preview = (Object){chain_kind(s),perfume ? -5 : -9,10};
        game.preview_flipped = 0;
        press(perfume ? 800 : 958,634,ACT_CONFIRM);
        coins -= branch_price(s);
        CHECK(city_second(city,s) && city_second(city,s)->construction);
        find_gift_card(s);
        CHECK(d->kitchen.coins == coins && d->jelly == jelly);
    }

    // A card cannot be replayed on another Build tab or used for another chain.
    int first = perfume_first ? 1 : 0;
    editor_action(&game,(Action){ACT_BUILD,0});
    editor_action(&game,(Action){ACT_BRANCH_FIND,first});
    editor_action(&game,(Action){ACT_GIFT_MOVE,first});
    CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
    press(910,75,ACT_BUILD_PAGE);
    editor_action(&game,(Action){ACT_BRANCH_FIND,first-1});
    editor_action(&game,(Action){ACT_GIFT_MOVE,first-1});
    CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
    press(503,566,ACT_GIFT_MOVE);
    CHECK(game.branch_moving == city_second(city,FLORIST)->id && game.pinned);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == RESTAURANT_PANEL && game.branch_selected == city_second(city,FLORIST)->id);
    editor_action(&game,(Action){ACT_GIFT_MOVE,first});
    CHECK(game.panel == RESTAURANT_PANEL && !game.branch_preview);
    editor_action(&game,(Action){ACT_CLOSE,0});
    city_houses_away(city,300*SIM_HZ,false);
    d->kitchen.stock[SEA_FLOWER] = 7;
    d->kitchen.stock[CUP_CORAL] = 2;
    for (int i = 0; i < 2; ++i) {
        Station s = i ? PERFUMERY : FLORIST;
        int original = day_lot_index(d,i ? PERFUME_LOT : FLOWER_LOT);
        gifts_page();
        press(i ? 913 : 231,369,ACT_FIND);
        CHECK(game.panel == NO_PANEL && game.find_left && game.find_index == original);
        gifts_page();
        press(i ? 1063 : 381,369,ACT_MOVE);
        CHECK(game.tool == PLACE && game.moving == original && !game.branch_preview);
        editor_action(&game,(Action){ACT_CLOSE,0});

        const CityBranch *b = city_second(city,s);
        CityId id = b->id;
        int food = i ? CAPSIZE : BOUQUET;
        CHECK(!b->construction && branch_start(city,id,0,food));
        int ticks = b->jobs[0].ticks;
        gifts_page();
        press(i ? 1014 : 503,566,ACT_GIFT_MOVE);
        CHECK(game.branch_moving == id && game.branch_station == s && game.pinned);
        editor_action(&game,(Action){ACT_FLIP,0});
        game.preview.y = 12;
        press(i ? 800 : 958,634,ACT_CONFIRM);
        CHECK(game.tool == BROWSE && !game.branch_preview && city_second(city,s)->id == id);
        CHECK(b->at.y == 12 && b->facing == 1 && b->jobs[0].food == food && b->jobs[0].ticks == ticks);
        find_gift_card(s);
        CHECK(d->kitchen.coins == coins && d->jelly == jelly);
    }
    gifts_page();
    press(640,369,ACT_LOT);
    CHECK(game.preview.kind == FLOWER_POT && game.tool == PLACE && !game.branch_preview);
    CHECK(day_slots(d,POTS) == 1 && city_branches_valid(city,&game.town));
    city_free(city);
    game.city = NULL;
}

static void open_gift_shop(Station s, bool second)
{
    if (second) restaurant_select(&game,city_second(game.city,s)->id);
    else story_click(&game,day_lot_index(&game.day,s == FLORIST ? FLOWER_LOT : PERFUME_LOT));
    CHECK(game.panel == PRODUCTION_PANEL && game.station == s && !selected_counter(&game));
    CHECK(game.branch_selected == (second ? city_second(game.city,s)->id : 0));
    press(1114,35,ACT_BLOCK);
}

static void check_pot_grid(int pots, bool ready)
{
    CHECK(game.station == POTS && game.slot == -1 && day_slots(&game.day,POTS) == pots);
    bool paged = pots > 36;
    int first = paged && game.garden_page ? 24 : 0;
    int count = paged && !first ? 24 : pots-first;
    int columns = count > 7 ? (count+1)/2 : count;
    if (count > 24) columns = count <= 30 ? 10 : count <= 33 ? 11 : 12;
    for (int scale = 1; scale <= 2; ++scale) {
        Viewport view = viewport_fit(640*scale,360*scale);
        for (int shift = 0; shift <= 1; ++shift) {
            game.batch_shift = shift;
            Action add = seed_hit(view,1040,614);
            if (pots == city_pot_limit(game.city,&game.day)) CHECK(add.type == ACT_BLOCK);
            else CHECK(add.type == ACT_LOT && add.value == pot_lot(pots));
            CHECK(seed_hit(view,820,614).type == ACT_FLOWER_STATION);
            CHECK(seed_hit(view,1040,578).type == ACT_BLOCK);
            for (int i = 0; i < 2; ++i) {
                Action plant = seed_hit(view,1064,paged ? 444+98*i : pots > 24 ? 456+90*i : 388+130*i);
                if (ready) CHECK(plant.type == ACT_BLOCK);
                else CHECK(plant.type == (shift ? ACT_START_ALL : ACT_START_JOB) && plant.value == SEA_FLOWER+i);
            }
            for (int i = 0; i < count; ++i) {
                int x = 230+468*(2*(i%columns)+1)/columns;
                int y = (paged ? 244 : 192)+68*(i/columns);
                Action card = seed_hit(view,x,y);
                if (!ready) CHECK(card.type == ACT_BLOCK);
                else {
                    CHECK(card.type == (shift ? ACT_COLLECT_ALL : ACT_COLLECT));
                    const int bases[] = {52,84,114,120,138,156,174,192};
                    int ordinal = first+i;
                    CHECK(card.value == bases[ordinal/6]+ordinal%6);
                    if (pots > 30 && scale == 1) {
                        // Opposite corners of a 36 x 30 physical pixel target at 640 x 360.
                        Action top = seed_hit(view,x-34,y-30), bottom = seed_hit(view,x+36,y+28);
                        CHECK(top.type == card.type && top.value == card.value);
                        CHECK(bottom.type == card.type && bottom.value == card.value);
                    }
                }
            }
            if (paged) {
                CHECK(seed_hit(view,1120,278).type == ACT_BLOCK);
                if (count%2) CHECK(seed_hit(view,1120,312).type == ACT_BLOCK);
                Action tab = seed_hit(view,first ? 320 : 920,182);
                CHECK(tab.type == ACT_GARDEN_PAGE && tab.value == !first);
            } else if (pots > 24) {
                if (pots < 3*columns) CHECK(seed_hit(view,1120,328).type == ACT_BLOCK);
                CHECK(seed_hit(view,1120,226).type == ACT_BLOCK && seed_hit(view,1120,294).type == ACT_BLOCK);
                CHECK(seed_hit(view,1120,378).type == ACT_BLOCK && seed_hit(view,1064,488).type == ACT_BLOCK);
            } else if (pots > 7)
                CHECK(seed_hit(view,1127,226).type == ACT_BLOCK && seed_hit(view,1127,306).type == ACT_BLOCK);
        }
    }
    game.batch_shift = false;
}

static void place_city_pots(int capacity)
{
    expansion_town();
    City *city = game.city;
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    editor_action(&game,(Action){ACT_CLOSE,0});
    editor_action(&game,(Action){ACT_CLOSE,0});
    if (capacity > 12) {
        // Full house and the first Flower Shop suffice, even without perfume.
        d->lots[PERFUME_LOT] = (Cell){-1,-1};
        d->gifts[1] = (GiftOrder){0};
        CHECK(day_valid(d) && day_town(d,&game.town) && city_sync_story(city,&game.town));
        k->coins = 500000;
        clear_parcel(-1,0);
        clear_parcel(-1,-1);
    }
    GiftOrder gifts[2];
    memcpy(gifts,d->gifts,sizeof gifts);
    // Both intervening lots are occupied, so no index subtraction can identify pot 7.
    place(ANCHOR_HOME);
    place(JAIL);
    CHECK(city_sync_story(city,&game.town) && !city_branch_count(city));
    int coins = k->coins, xp = k->xp;
    k->coins = 0;
    for (int i = 1; i < POT_COUNT-1; ++i) {
        gifts_page();
        press(640,369,ACT_LOT);
        game.preview = (Object){FLOWER_POT,-10+i,10};
        game.pinned = true;
        press(800,630,ACT_CONFIRM);
        CHECK(day_slots(d,POTS) == i+1 && !k->coins && k->xp == xp+5*i);
    }
    // The last free pot is placed elsewhere while its preview is pinned.
    gifts_page();
    press(640,369,ACT_LOT);
    game.preview = (Object){FLOWER_POT,-10,11};
    game.pinned = true;
    game.pointer = (Vector2){800,630};
    Action free_pot = menus(&game,&art,false);
    CHECK(free_pot.type == ACT_CONFIRM && free_pot.value == LAST_POT);
    CHECK(city_begin_build(city,d,&game.town,(Object){FLOWER_POT,-5,10},0) && city_sync_story(city,&game.town));
    k->coins = coins;
    game.dirty = false;
    CHECK(preview_result(&game) == PLACE_INVALID && !pot_offer_current(&game));
    press(800,630,ACT_BLOCK);
    editor_action(&game,free_pot);
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(!game.dirty && game.tool == PLACE && day_slots(d,POTS) == 6 && k->coins == coins);
    editor_action(&game,(Action){ACT_CLOSE,0});
    gifts_page();
    editor_action(&game,(Action){ACT_LOT,LAST_POT});
    CHECK(game.panel == BUILD_PANEL);
    unsigned stamps = d->stamps;
    d->stamps = 0;
    press(640,369,ACT_BLOCK);
    d->stamps = stamps;
    city->homes[14].construction = 1;
    press(640,369,ACT_BLOCK);
    city->homes[14].construction = 0;
    city->homes[0].wish.served = 99;
    press(640,369,ACT_BLOCK);
    editor_action(&game,(Action){ACT_LOT,FIRST_CITY_POT});
    CHECK(game.panel == BUILD_PANEL && !game.dirty);
    city->homes[0].wish.served = 100;
    k->coins = 399;
    press(640,369,ACT_BLOCK);
    k->coins = coins;
    Action previous = free_pot;
    for (int i = POT_COUNT; i < capacity; ++i) {
        bool new_tier = i%CITY_POT_STEP == 0;
        if (new_tier && i > POT_COUNT) {
            // The old grid stays full until both requirements are met.
            open_gift_shop(FLORIST,false);
            press(945,475,ACT_FLOWER_STATION);
            CHECK(city_pot_limit(city,d) == i);
            check_pot_grid(i,false);
            editor_action(&game,(Action){ACT_LOT,pot_lot(i)});
            CHECK(game.panel == PRODUCTION_PANEL && game.tool == BROWSE);
            press(1170,106,ACT_CLOSE);
            int step = (i-12)/CITY_POT_STEP;
            add_ten_homes(step);
            coins = k->coins;
            CHECK(city_pot_limit(city,d) == i+CITY_POT_STEP);
            CHECK(city_occupied_homes(city) == 25u+10u*step);
            CHECK(city_served(city) == 200u+100u*step);
        }
        size_t home = city_home_count(city)-1;
        uint64_t meals = city_served(city);
        if (i == POT_COUNT) press(640,369,ACT_LOT);
        else {
            open_gift_shop(FLORIST,false);
            press(945,475,ACT_FLOWER_STATION);
            check_pot_grid(i,false);
            if (i > 36) {
                press(920,182,ACT_GARDEN_PAGE);
                check_pot_grid(i,false);
            }
            if (i > 24) {
                Kitchen before = *k;
                for (int j = 0; j < i; ++j) k->jobs[job_slot(POTS,j)] = (Job){SEA_FLOWER,0};
                check_pot_grid(i,true);
                *k = before;
            }
            if (new_tier) {
                game.dirty = false;
                drag(1,(Vector2){1040,614});
                Action add = game.pressed_action;
                CHECK(add.type == ACT_LOT && add.value == pot_lot(i));
                city->homes[home].construction = 1;
                drag(3,(Vector2){1040,614});
                press(1040,614,ACT_BLOCK);
                city->homes[home].construction = 0;
                city->homes[0].wish.served = meals-1;
                press(1040,614,ACT_BLOCK);
                editor_action(&game,add);
                city->homes[0].wish.served = meals;
                k->coins = 399;
                press(1040,614,ACT_BLOCK);
                editor_action(&game,add);
                CHECK(game.panel == PRODUCTION_PANEL && game.tool == BROWSE && !game.dirty);
                k->coins = coins;
            }
            drag(1,(Vector2){1040,614});
            drag(3,(Vector2){1040,614});
        }
        CHECK(pot_offer_current(&game) && game.pot_offer == pot_lot(i));
        CHECK(!placement_needs_work(&game) && !build_ticks(pot_lot(i)) && lot_prices[pot_lot(i)] == 400);
        Cell at = {-10+i%6,10+i/6};
        game.camera.center = project(at.x,at.y);
        drag(1,(Vector2){640,360});
        drag(3,(Vector2){640,360});
        CHECK(game.pinned && game.preview.x == at.x && game.preview.y == at.y);
        if (new_tier && i > POT_COUNT) press(640,636,ACT_FLIP);
        editor_action(&game,previous); // No earlier checkmark can buy this pot.
        CHECK(game.tool == PLACE && k->coins == coins && day_slots(d,POTS) == i);
        previous = button_at(800,630,ACT_CONFIRM);
        CHECK(previous.value == pot_lot(i));
        if (new_tier) {
            drag(1,(Vector2){800,630});
            city->homes[0].wish.served = meals-1;
            drag(3,(Vector2){800,630});
            CHECK(preview_result(&game) == PLACE_INVALID && !pot_offer_current(&game));
            press(800,630,ACT_BLOCK);
            editor_action(&game,previous);
            city->homes[0].wish.served = meals;
            city->homes[home].construction = 1;
            editor_action(&game,(Action){ACT_CONFIRM,0});
            city->homes[home].construction = 0;
            CHECK(game.tool == PLACE && k->coins == coins && !game.dirty);
            k->coins = 399;
            CHECK(preview_result(&game) == PLACE_INVALID && !pot_offer_current(&game));
            press(800,630,ACT_BLOCK);
            editor_action(&game,(Action){ACT_CONFIRM,0});
            CHECK(game.tool == PLACE && k->coins == 399 && !game.dirty);
            k->coins = coins;
        }
        drag(1,(Vector2){800,630});
        drag(3,(Vector2){800,630});
        coins -= 400;
        CHECK(game.tool == BROWSE && day_slots(d,POTS) == i+1 && k->coins == coins && k->xp == xp+5*i);
        CHECK(day_built(d,pot_lot(i)) && day_lot_facing(d,pot_lot(i)) == (new_tier && i > POT_COUNT));
    }
    CHECK(city_pot_limit(city,d) == capacity && !city_branch_count(city) && day_valid(d));
    CHECK(!memcmp(gifts,d->gifts,sizeof gifts) && (capacity == 12 || !day_placed(d,PERFUME_LOT)));
    CHECK(city_stock_limit(city,d,SEA_FLOWER) == 30+10*capacity);
    gifts_page();
    press(640,369,ACT_BLOCK);
    editor_action(&game,(Action){ACT_LOT,LAST_CITY_POT});
    CHECK(game.panel == BUILD_PANEL && day_slots(d,POTS) == capacity && k->coins == coins);
    editor_action(&game,(Action){ACT_CLOSE,0});
}

static void locate_pot(int food, int number, bool pantry)
{
    Kitchen before = game.day.kitchen;
    editor_action(&game,(Action){ACT_PANTRY,0});
    if (pantry) {
        int items[PANTRY_ITEMS], count = pantry_items(&game.day,items);
        int i = PRODUCTS_PER_PAGE;
        while (i < count && items[i] != food) ++i;
        CHECK(count > PANTRY_CAPACITY && i < count);
        press(340,139,ACT_PANTRY_PAGE);
        i -= PRODUCTS_PER_PAGE;
        press(160+190*(i%6),212+98*(i/6),ACT_FIND_POT);
    } else {
        press(258,580,ACT_RECIPES);
        press(353,650,ACT_BOOK_PAGE);
        press(food == SEA_FLOWER ? 204 : 450,390,ACT_BOOK_SELECT);
        CHECK(game.book_product == recipes[food].did);
        press(1058,603,ACT_FIND);
    }
    CHECK(game.panel == NO_PANEL && game.find_left && game.find_index == day_lot_index(&game.day,pot_lot(number-1)));
    CHECK(pot_number(&game,game.find_index) == number && !memcmp(&before,&game.day.kitchen,sizeof before));
}

static void pot_locations(int pots)
{
    Kitchen *k = &game.day.kitchen, before = *k;
    int last = job_slot(POTS,pots-1);
    for (int i = 0; i < pots-1; ++i) CHECK(day_start(&game.day,job_slot(POTS,i),CUP_CORAL));
    locate_pot(SEA_FLOWER,pots,false);
    locate_pot(CUP_CORAL,pots,true); // Growing coral, but still room to plant another.
    CHECK(day_start(&game.day,last,CUP_CORAL));
    locate_pot(SEA_FLOWER,1,false); // All occupied, no matching batch.
    k->jobs[last].ticks = 1;
    locate_pot(CUP_CORAL,pots,false); // Earliest matching batch.
    k->jobs[last].ticks = 0;
    k->jobs[84] = (Job){-1,0};
    locate_pot(CUP_CORAL,pots,false); // Ready coral wins over a vacant pot.
    locate_pot(SEA_FLOWER,7,true); // Ignore the book's previous recipe.
    locate_pot(CUP_CORAL,pots,true);
    k->stock[CUP_CORAL] = city_stock_limit(game.city,&game.day,CUP_CORAL);
    locate_pot(CUP_CORAL,pots,false);
    k->jobs[last].ticks = 1;
    locate_pot(CUP_CORAL,pots,true); // Full storage: keep the growing match over empty pot 7.
    k->stock[SEA_FLOWER] = city_stock_limit(game.city,&game.day,SEA_FLOWER);
    locate_pot(SEA_FLOWER,7,false); // No Flowers planted: find the vacancy even when full.
    k->stock[SEA_FLOWER] = 0;
    k->coins = 0;
    locate_pot(SEA_FLOWER,7,true);
    *k = before;
}

static void blocked_pot_pickup(int lot, int slot)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    press(1170,106,ACT_CLOSE);
    CHECK(day_production_step(d,900*SIM_HZ,false));
    int limit = city_stock_limit(game.city,d,CUP_CORAL);
    k->stock[CUP_CORAL] = limit;
    game.camera.center = project(d->lots[lot].x,d->lots[lot].y);
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle boxes[PICKUP_CAPACITY];
    int count = pickup_targets(&ui,boxes);
    for (int i = 0; i < count; ++i) {
        int x = boxes[i].x+boxes[i].width/2, y = boxes[i].y+boxes[i].height/2;
        Action pickup = seed_hit(viewport_fit(640,360),x,y);
        if (pickup.type != ACT_COLLECT || pickup.value != slot) continue;
        garden_click(x,y,ACT_COLLECT_ALL,KEY_RIGHT_SHIFT);
        break;
    }
    CHECK(game.panel == FULL_PANEL && game.full_slot == slot && game.full_return == NO_PANEL);
    CHECK(k->jobs[slot].food == CUP_CORAL && !k->jobs[slot].ticks && k->stock[CUP_CORAL] == limit);
    Action discard = button_at(837,604,ACT_DISCARD_BATCH);
    --k->stock[CUP_CORAL]; // Newly available room makes the old discard button stale.
    editor_action(&game,discard);
    CHECK(game.panel == FULL_PANEL && k->jobs[slot].food == CUP_CORAL);
    garden_click(764,429,ACT_COLLECT,0);
    CHECK(game.panel == NO_PANEL && k->jobs[slot].food < 0 && k->stock[CUP_CORAL] == limit);
}

// Only one pot can occupy (-1,-1). Flipping it must preserve every other facing.
static void move_and_flip_pot(int number, Cell to)
{
    FirstDay *d = &game.day;
    int lot = pot_lot(number-1), index = day_lot_index(d,lot);
    Cell old = d->lots[lot];
    CityId address = city_at(game.city,old);
    uint64_t flips = late_pots(d->pot_flips);
    editor_action(&game,(Action){ACT_MOVE,index});
    game.preview = (Object){FLOWER_POT,to.x,to.y};
    game.pinned = true;
    press(640,636,ACT_FLIP);
    press(800,630,ACT_CONFIRM);
    CHECK(address && city_at(game.city,to) == address && !city_at(game.city,old));
    CHECK(pot_number(&game,index) == number && day_pot_at(d,to) == number-1 && day_valid(d));
    if (number > POT_COUNT+CITY_POT_STEP) {
        uint64_t bit = UINT64_C(1) << (number-13);
        CHECK(late_pots(d->pot_seams) == (to.x == -1 && to.y == -1 ? bit : 0));
        CHECK(late_pots(d->pot_flips) == (flips ^ bit));
    }
}

static void full_city_pots(int pots)
{
    place_city_pots(pots);
    pot_locations(pots);
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    int coins = k->coins, lot = pot_lot(pots-1), slot = job_slot(POTS,pots-1);
    int limit = city_stock_limit(game.city,d,SEA_FLOWER);
    int x = pots > 24 ? 1120 : 1166-936/pots, y = pots > 36 ? 312 : pots > 24 ? 326 : 258;
    int plant_y = pots > 36 ? 444 : pots > 24 ? 456 : 400;
    uint64_t all = (UINT64_C(1)<<pots)-1;
    GiftOrder gifts[2];
    memcpy(gifts,d->gifts,sizeof gifts);
    open_gift_shop(FLORIST,false);
    press(945,475,ACT_FLOWER_STATION);
    check_pot_grid(pots,false);
    if (pots >= 30) repeat_review(466,SEA_FLOWER);
    if (pots >= 30) {
        // A disappearing last pot must not redirect a held planting click
        // or let a stale Shift pickup collect from the remaining pots.
        FirstDay before = *d;
        drag(1,(Vector2){1064,plant_y});
        CHECK(game.pressed_action.type == ACT_START_JOB);
        d->lots[lot] = (Cell){-1,-1};
        drag(3,(Vector2){1064,plant_y});
        CHECK(day_slots(d,POTS) == pots-1 && k->coins == coins && available_slot(&game) == 52);
        *d = before;
        k->jobs[52] = k->jobs[slot] = (Job){SEA_FLOWER,0};
        if (pots > 36) press(920,182,ACT_GARDEN_PAGE);
        game.batch_shift = true;
        Action stale = button_at(x,y,ACT_COLLECT_ALL);
        CHECK(stale.value == slot);
        d->lots[lot] = (Cell){-1,-1};
        press(x,y,ACT_BLOCK);
        editor_action(&game,stale);
        CHECK(k->jobs[52].food == SEA_FLOWER && k->stock[SEA_FLOWER] == before.kitchen.stock[SEA_FLOWER]);
        game.batch_shift = false;
        *d = before;
        garden_click(820,614,ACT_FLOWER_STATION,0);
        CHECK(game.station == FLORIST);
        garden_click(945,475,ACT_FLOWER_STATION,0);
        CHECK(game.station == POTS && game.slot == -1);
    }
    garden_click(1064,plant_y,ACT_START_ALL,KEY_LEFT_SHIFT);
    CHECK(game.panel == PLANT_PANEL && game.planting.empty.words[0] == all && !game.planting.empty.words[1]);
    CHECK(game.planting.count == pots && planting_current(&game));
    CHECK(day_start(d,slot,CUP_CORAL));
    k->coins = coins; // Only the highest ordinal changed; do not redirect this order.
    press(807,480,ACT_BLOCK);
    editor_action(&game,(Action){ACT_PLANT_CONFIRM,game.planting.serial});
    CHECK(game.panel == PRODUCTION_PANEL && k->coins == coins && empty_planting_slots(d,POTS) == all/2);
    editor_action(&game,(Action){ACT_CLOSE,0});
    int last = day_lot_index(d,lot);
    CHECK(last == day_lot_index(d,FIRST_POT)+pots+1 && pot_number(&game,last) == pots);
    story_click(&game,last);
    CHECK(game.slot == slot && available_slot(&game) == -1);
    game.batch_shift = false;
    press(1064,379,ACT_BLOCK);
    CHECK(day_production_step(d,900*SIM_HZ,false));
    press(724,202,ACT_COLLECT);
    CHECK(k->stock[CUP_CORAL] == 1 && available_slot(&game) == slot);
    k->coins = 100;
    k->stock[SEA_FLOWER] = limit-1; // Room for one; the warning must still allow planting five.
    CHECK(planting_room(&game,SEA_FLOWER) == 1);
    game.batch_shift = true;
    press(1064,379,ACT_START_ALL);
    CHECK(game.planting.maximum == 5 && game.planting.slot == slot && k->coins == 100);
    int stale = game.planting.serial;
    press(462,264,ACT_PLANT_DELTA);
    editor_action(&game,(Action){ACT_PLANT_CONFIRM,stale});
    CHECK(game.panel == PLANT_PANEL && game.planting.count == 4 && k->coins == 100);
    press(919,264,ACT_PLANT_DELTA);
    press(807,480,ACT_PLANT_CONFIRM);
    CHECK(!k->coins && k->jobs[slot].food == SEA_FLOWER && k->jobs[55].food == SEA_FLOWER && k->jobs[56].food < 0);
    CHECK(!planting_room(&game,SEA_FLOWER) && planting_room(&game,CUP_CORAL) == limit-1);
    int cost = 30*(pots-5);
    k->coins = cost;
    press(1064,518,ACT_START_ALL); // Shift from the busy last pot fills the other vacancies.
    CHECK(game.planting.count == pots-5 && game.planting.food == CUP_CORAL && k->coins == cost);
    --k->coins;
    press(807,480,ACT_BLOCK);
    editor_action(&game,(Action){ACT_PLANT_CONFIRM,game.planting.serial});
    CHECK(game.panel == PRODUCTION_PANEL && k->coins == cost-1 && k->jobs[56].food == -1);
    ++k->coins;
    press(1064,518,ACT_START_ALL);
    press(807,480,ACT_PLANT_CONFIRM);
    CHECK(!k->coins && k->jobs[56].food == CUP_CORAL && k->jobs[slot-1].food == CUP_CORAL && game.cue == CUE_PLANT);
    CHECK(planting_room(&game,CUP_CORAL) == limit-(pots-4));
    editor_action(&game,(Action){ACT_CLOSE,0});
    if (pots == 48) {
        // Cross bits 31 and 32 in both directions before saving pot 48 at bit 35.
        for (int n = 44; n <= 45; ++n) {
            Cell old = d->lots[pot_lot(n-1)];
            move_and_flip_pot(n,(Cell){-1,-1});
            move_and_flip_pot(n,old);
        }
    }
    move_and_flip_pot(pots,(Cell){-1,pots > 12 ? -1 : 16});
    CHECK(day_lot_facing(d,lot) == 1 && k->jobs[slot].ticks == 300*SIM_HZ && !k->coins);
    if (pots >= 36) {
        CityId address = city_at(game.city,(Cell){-1,-1});
        PlotMask flips = d->pot_flips;
        reload_expansion(pots == 36 ? "BBCT" : pots == 42 ? "BBCV" : "BBCX");
        CHECK(address && city_at(game.city,(Cell){-1,-1}) == address);
        CHECK(late_pots(d->pot_seams) == (UINT64_C(1) << (pots-13)) && plot_mask_equal(d->pot_flips,flips));
        CHECK(day_pot_at(d,(Cell){-1,-1}) == pots-1 && day_lot_facing(d,lot) == 1);
        CHECK(k->jobs[slot].food == SEA_FLOWER && k->jobs[slot].ticks == 300*SIM_HZ);
    }
    CHECK(day_production_step(d,900*SIM_HZ,false));
    open_gift_shop(pots == 12 ? PERFUMERY : FLORIST,false);
    press(945,475,ACT_FLOWER_STATION);
    check_pot_grid(pots,true);
    if (pots > 36) {
        press(920,182,ACT_GARDEN_PAGE);
        check_pot_grid(pots,true);
    }
    CHECK(garden_click(x,y,ACT_COLLECT_ALL,KEY_RIGHT_SHIFT).value == slot);
    CHECK(k->stock[SEA_FLOWER] == limit && k->stock[CUP_CORAL] == pots-4 && game.cue == CUE_HARVEST);
    CHECK(strstr(game.message,TextFormat("Collected %d jobs",pots-4)) && strstr(game.message,"4 waiting"));
    game.batch_shift = false;
    press(x,y,ACT_COLLECT);
    CHECK(game.panel == FULL_PANEL && game.full_slot == slot);
    Action discard = button_at(837,604,ACT_DISCARD_BATCH);
    CHECK(discard.value == slot);
    press(405,602,ACT_CLOSE);
    editor_action(&game,discard);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == POTS && k->jobs[slot].food == SEA_FLOWER);
    k->stock[SEA_FLOWER] = limit-4;
    game.batch_shift = true;
    press(x,y,ACT_COLLECT_ALL);
    CHECK(k->stock[SEA_FLOWER] == limit && empty_planting_slots(d,POTS) == all && day_valid(d));
    editor_action(&game,(Action){ACT_CLOSE,0});
    story_click(&game,last);
    game.batch_shift = false;
    k->coins = 100;
    press(1064,518,ACT_START_JOB);
    CHECK(game.panel == PRODUCTION_PANEL && k->coins == 70 && k->jobs[slot].food == CUP_CORAL);
    CHECK(empty_planting_slots(d,POTS) == all/2 && day_valid(d));
    blocked_pot_pickup(lot,slot);
    // Both ingredients are at capacity. The warning still permits planting.
    open_gift_shop(FLORIST,false);
    press(945,475,ACT_FLOWER_STATION);
    int remaining = pots;
    if (pots > 36) {
        // Even from page two, a limited Shift order starts at pot one.
        press(920,182,ACT_GARDEN_PAGE);
        CHECK(game.garden_page == 1 && available_slot(&game) == job_slot(POTS,24));
        k->coins = 60;
        garden_click(1064,plant_y,ACT_START_ALL,KEY_RIGHT_SHIFT);
        CHECK(game.planting.count == 3 && game.planting.empty.words[0] == all && planting_current(&game));
        garden_click(807,480,ACT_PLANT_CONFIRM,0);
        all &= ~UINT64_C(7);
        remaining -= 3;
        CHECK(!k->coins && game.garden_page == 1 && empty_planting_slots(d,POTS) == all);
    }
    k->coins = 20*remaining;
    garden_click(1064,plant_y,ACT_START_ALL,KEY_LEFT_SHIFT);
    CHECK(game.planting.count == remaining && game.planting.empty.words[0] == all && planting_current(&game));
    garden_click(807,480,ACT_PLANT_CONFIRM,0);
    CHECK(!k->coins && !empty_planting_slots(d,POTS) && k->jobs[slot].food == SEA_FLOWER && day_valid(d));
    CHECK(!memcmp(gifts,d->gifts,sizeof gifts));
    city_free(game.city);
    game.city = NULL;
}

static void first_pot_at_second_shop(void)
{
    expansion_town();
    FirstDay *d = &game.day;
    City *city = game.city;
    // Full house does not require the other stamps. Start with only the
    // original Flower Shop, before anyone has placed a pot or given a gift.
    d->lots[PERFUME_LOT] = d->lots[FIRST_POT] = (Cell){-1,-1};
    d->gifts[0].delivered = 0;
    d->gifts[1] = (GiftOrder){0};
    CHECK(day_valid(d) && day_town(d,&game.town) && city_sync_story(city,&game.town));
    press(1058,484,ACT_BRANCH_BUILD);
    game.pinned = true;
    game.preview = (Object){FLOWER_SHOP,-9,10};
    game.preview_flipped = 0;
    press(958,634,ACT_CONFIRM);
    city_houses_away(city,300*SIM_HZ,false);
    CHECK(!day_slots(d,POTS) && !day_unlocked(d,PERFUME_LOT));
    int coins = d->kitchen.coins;
    open_gift_shop(FLORIST,true);
    press(965,490,ACT_LOT);
    CHECK(!game.branch_selected && !game.branch_preview && game.preview.kind == FLOWER_POT);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.tool == BROWSE && game.panel == NO_PANEL && !day_slots(d,POTS));
    open_gift_shop(FLORIST,true);
    press(965,490,ACT_LOT);
    game.preview = (Object){FLOWER_POT,-9,17};
    game.pinned = true;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(day_slots(d,POTS) == 1 && day_unlocked(d,PERFUME_LOT) && d->kitchen.coins == coins);
    open_gift_shop(FLORIST,false);
    press(945,475,ACT_FLOWER_STATION);
    press(1060,379,ACT_START_JOB);
    CHECK(d->kitchen.jobs[job_slot(POTS,0)].food == SEA_FLOWER);
    press(820,611,ACT_FLOWER_STATION);
    CHECK(game.station == FLORIST && !game.branch_selected && day_valid(d));
    city_free(city);
    game.city = NULL;
}

static void gift_slot_quotes(void)
{
    FirstDay *d = &game.day;
    Vector2 add = {965,601};
    int jelly = d->jelly;
    Action quotes[4];
    game.dirty = false;
    // Same button and count at all four addresses. Change either station
    // or location between mouse-down and release, then replay each quote.
    for (int i = 0; i < 4; ++i) {
        Station s = i < 2 ? FLORIST : PERFUMERY;
        open_gift_shop(s,i%2);
        drag(1,add);
        quotes[i] = game.pressed_action;
        CHECK(quotes[i].type == ACT_GIFT_SLOT);
        editor_action(&game,(Action){ACT_CLOSE,0});
        open_gift_shop(i%2 ? (s == FLORIST ? PERFUMERY : FLORIST) : s,true);
        drag(3,add);
        editor_action(&game,quotes[i]);
        CHECK(!game.dirty && d->jelly == jelly);
        press(1170,106,ACT_CLOSE);
    }
    for (int i = 0; i < 4; ++i) {
        Station s = i < 2 ? FLORIST : PERFUMERY;
        const CityBranch *b = city_second(game.city,s);
        open_gift_shop(s,i%2);
        game.dirty = false;
        for (int j = 0; j < 4; ++j) if (j != i) editor_action(&game,quotes[j]);
        int index = game.production_index;
        game.production_index = day_lot_index(d,FIRST_POT);
        editor_action(&game,quotes[i]);
        game.production_index = index;
        editor_action(&game,(Action){ACT_GIFT_SLOT,INT_MIN});
        CHECK(!game.dirty && d->jelly == jelly);
        d->jelly = 24;
        press(965,601,ACT_BLOCK);
        editor_action(&game,quotes[i]);
        CHECK(!game.dirty && d->jelly == 24);
        d->jelly = jelly;
        int limit = i%2 ? GIFT_SLOTS : 2;
        for (int slots = 2; slots <= limit; ++slots) {
            press(965,601,ACT_GIFT_SLOT);
            editor_action(&game,quotes[i]); // Old count.
            jelly -= 25;
            CHECK(game.dirty && d->jelly == jelly && strstr(game.message,chain_name(s)));
            CHECK(day_slots(d,s) == 2 && b->slots == (i%2 ? slots : 1));
            CHECK(strstr(game.message,i%2 ? "Shop 2:" : "Shop 1:"));
        }
        if (i%2) press(965,601,ACT_BLOCK);
        press(1170,106,ACT_CLOSE);
    }
}

static void second_gift_shops(void)
{
    expansion_town();
    City *city = game.city;
    FirstDay *d = &game.day;
    d->jelly = 500;
    GiftOrder before[2];
    memcpy(before,d->gifts,sizeof before);
    // Buy in reverse page order. Both take a worker and open automatically.
    for (int i = 0; i < 2; ++i) {
        Station s = i ? FLORIST : PERFUMERY;
        int lot = i ? FLOWER_LOT : PERFUME_LOT;
        int price = i ? 7000 : 10000, y = i ? 484 : 556;
        if (i) {
            editor_action(&game,(Action){ACT_BUILD,0});
            press(425,75,ACT_CITY);
            editor_action(&game,(Action){ACT_BRANCH_BUILD,s});
            CHECK(!game.branch_preview);
            press(780,625,ACT_CITY_PAGE);
        }
        d->construction[lot] = 1;
        editor_action(&game,(Action){ACT_BRANCH_BUILD,s});
        CHECK(!game.branch_preview);
        d->construction[lot] = 0;
        int coins = d->kitchen.coins;
        d->kitchen.coins = price-1;
        press(1058,y,ACT_BLOCK);
        d->kitchen.coins = coins;
        press(1058,y,ACT_BRANCH_BUILD);
        CHECK(game.branch_preview && game.branch_station == s && game.preview.kind == lot_kinds[lot]);
        game.pinned = true;
        game.preview = (Object){lot_kinds[lot],i ? -9 : -5,10};
        game.preview_flipped = 0;
        press(i ? 958 : 800,634,ACT_CONFIRM);
        const CityBranch *b = city_second(city,s);
        CHECK(b && b->construction == 300*SIM_HZ && b->slots == 1 && d->kitchen.coins == coins-price);
    }
    CHECK(!city_work_slots(city,d));
    city_houses_away(city,300*SIM_HZ,false);
    CHECK(!counter_open(city) && !branch_sites_any(d->branch_sites) && !memcmp(before,d->gifts,sizeof before));
    CHECK(day_slots(d,POTS) == 1);
    for (int i = 0; i < 2; ++i) {
        Station s = i ? PERFUMERY : FLORIST;
        const CityBranch *b = city_second(city,s);
        editor_action(&game,(Action){ACT_BUILD,0});
        press(425,75,ACT_CITY);
        press(780,625,ACT_CITY_PAGE);
        press(1058,i ? 556 : 484,ACT_CITY_LOCATIONS);
        CHECK(game.overview.page == (i ? 2u : 1u));
        press(1058,i ? 352 : 540,ACT_BRANCH_FIND);
        CHECK(game.panel == NO_PANEL && game.house_highlight && game.house_selected == b->id);
        open_gift_shop(s,true);
        press(945,475,ACT_FLOWER_STATION);
        CHECK(game.station == POTS && !game.branch_selected && game.slot == -1);
        CHECK(available_slot(&game) == job_slot(POTS,0));
        press(820,611,ACT_FLOWER_STATION);
        CHECK(game.station == s && game.branch_selected == b->id && game.production_index == -1);
        press(i ? 965 : 655,i ? 524 : 601,ACT_GIFT_TRAY);
        CHECK(game.panel == NO_PANEL && !game.branch_selected && showing_gifts(&game));
        CHECK(game.gift_focus == (i ? CAPSIZE : BOUQUET));
    }
    int coins = d->kitchen.coins;
    for (int i = 1; i < POT_COUNT; ++i) {
        open_gift_shop(FLORIST,true);
        press(965,524,ACT_LOT);
        CHECK(game.tool == PLACE && !game.branch_preview && !game.branch_selected && game.preview.kind == FLOWER_POT);
        game.preview = (Object){FLOWER_POT,-10+i,17};
        game.pinned = true;
        editor_action(&game,(Action){ACT_CONFIRM,0});
        CHECK(game.tool == BROWSE && day_slots(d,POTS) == i+1 && d->kitchen.coins == coins);
    }
    open_gift_shop(FLORIST,true);
    for (int scale = 1; scale <= 2; ++scale) {
        Viewport view = viewport_fit(640*scale,360*scale);
        CHECK(seed_hit(view,655,601).type == ACT_GIFT_TRAY);
        CHECK(seed_hit(view,965,524).type == ACT_LOT && seed_hit(view,965,524).value == FIRST_CITY_POT);
    }
    press(655,601,ACT_GIFT_TRAY); // The next pot now has a coin price.
    CHECK(!game.branch_selected && day_slots(d,POTS) == POT_COUNT);
    for (int i = 0; i < CITY_POT_STEP; ++i) {
        Station s = i < 4 ? FLORIST : PERFUMERY;
        open_gift_shop(s,!(i%2));
        if (i < 2) press(965,524,ACT_LOT); // Both Flower Shop addresses.
        else {
            press(945,475,ACT_FLOWER_STATION);
            press(1040,614,ACT_LOT);
        }
        CHECK(game.pot_offer == pot_lot(POT_COUNT+i) && !game.branch_selected && !game.branch_preview);
        game.preview = (Object){FLOWER_POT,-11,10+i};
        game.pinned = true;
        press(800,630,ACT_CONFIRM);
        coins -= CITY_POT_PRICE;
        CHECK(game.tool == BROWSE && day_slots(d,POTS) == POT_COUNT+i+1 && d->kitchen.coins == coins);
    }
    for (int i = 0; i < 4; ++i) {
        Station s = i < 2 ? FLORIST : PERFUMERY;
        open_gift_shop(s,i%2);
        CityId id = game.branch_selected;
        press(945,475,ACT_FLOWER_STATION);
        CHECK(!game.branch_selected && game.station == POTS && game.slot == -1);
        game.batch_shift = true;
        press(1064,518,ACT_START_ALL);
        CHECK(game.planting.count == 12 && game.planting.food == CUP_CORAL && planting_current(&game));
        CHECK(game.planting.shop == id);
        game.house_selected = id ? 0 : city_second(city,s)->id;
        CHECK(!planting_current(&game));
        press(807,480,ACT_BLOCK);
        game.house_selected = id;
        game.batch_shift = false;
        press(408,480,ACT_CLOSE);
        press(1040,614,ACT_BLOCK);
        press(820,611,ACT_FLOWER_STATION);
        CHECK(game.station == s && game.branch_selected == id && d->kitchen.coins == coins);
        press(965,524,ACT_GIFT_TRAY);
    }
    gift_slot_quotes();
    d->kitchen.stock[SEA_FLOWER] = 56;
    d->kitchen.stock[CUP_CORAL] = 16;
    local_orders(FLORIST,BOUQUET,FLOWER_LOT,GIFT_SLOTS);
    local_orders(PERFUMERY,CAPSIZE,PERFUME_LOT,GIFT_SLOTS);
    CHECK(!d->kitchen.stock[SEA_FLOWER] && !d->kitchen.stock[CUP_CORAL]);
    CHECK(city_stock_limit(city,d,BOUQUET) == 50 && city_stock_limit(city,d,CAPSIZE) == 50);
    // The usual meal counters are available elsewhere. No gift shop gains one.
    CityId grill = city_branch_buy(city,&game.town,GRILL,2,(Cell){-5,14},1);
    CHECK(grill);
    city_houses_away(city,SECOND_GRILL_BUILD,false);
    CHECK(city_branch_welcome(city,grill) && counter_open(city));
    for (int i = 0; i < 2; ++i) {
        Station s = i ? PERFUMERY : FLORIST;
        int food = i ? CAPSIZE : BOUQUET;
        CHECK(!counter_food(d,food) && d->gifts[i].recipient == before[i].recipient);
        CHECK(d->gifts[i].delivered == before[i].delivered && !d->gifts[i].cooldown);
        open_gift_shop(s,false);
        editor_action(&game,(Action){ACT_COLLECT,job_slot(s,0)});
        CHECK(d->kitchen.stock[food] == GIFT_SLOTS+1);
        press(1170,106,ACT_CLOSE);
        int who = gift_recipient(d,food);
        press(60,i ? 400 : 228,ACT_GIFT_DRAG);
        story_drop(&game,who);
        CHECK(d->gifts[i].delivered == before[i].delivered+1 && gift_recipient(d,food) != who);
        open_gift_shop(s,true);
        press(965,524,ACT_GIFT_TRAY);
        CHECK(d->gifts[i].cooldown == ACTIVITY_COOLDOWN_TICKS && d->kitchen.stock[food] == GIFT_SLOTS);
        CHECK(!gift_target(&game,gift_recipient(d,food),food));
    }
    CHECK(city_served(city) == 100 && counters_valid(city) && day_valid(d) && city_branches_valid(city,&game.town));
    city_free(city);
    game.city = NULL;
}

static void shop_counters(void)
{
    shake_town();
    City *city = game.city;
    FirstDay *d = &game.day;
    int *stock = d->kitchen.stock;
    place(ORANGE_TREE); // Unlock the sixth Juice Bar recipe.
    d->kelp_harvests = 6;
    CHECK(day_build(d,&game.town,(Object){KELPSHAKE,-9,10}) && city_sync_story(city,&game.town));
    CityId second = city_branch_buy(city,&game.town,SHAKE_BAR,2,(Cell){-5,10},0);
    CHECK(second && !counter_open(city));
    city_houses_away(city,SECOND_SHAKE_BUILD,false);
    CHECK(counter_open(city) && !city_second(city,GRILL));
    story_click(&game,0);
    CHECK(selected_counter(&game) == COUNTER_GRILL);
    press(1170,106,ACT_CLOSE);

    // Both shake counters wait for Dave even after the second shop opens.
    int first = day_lot_index(d,KELPSHAKE_LOT);
    story_click(&game,first);
    press(1114,35,ACT_BLOCK);
    press(1170,106,ACT_CLOSE);
    restaurant_select(&game,second);
    press(1114,35,ACT_BLOCK);
    d->shakes_made = 6;
    d->shakes_served = 2;
    d->wishes[DAVE].served = 3;
    d->kelp_furry = 1;
    d->fur_ticks[DAVE] = FUR_TICKS;
    stock[KELP_SHAKE] = 4;
    CHECK(day_valid(d));
    press(1114,35,ACT_COUNTER);
    press(915,257,ACT_COUNTER_STOCK);
    CHECK(counter_review_current(&game) && game.counter.location == second);
    int stale = game.counter.serial;
    game.branch_selected = 0;
    game.production_index = first;
    CHECK(!counter_review_current(&game));
    editor_action(&game,(Action){ACT_COUNTER_CONFIRM,stale});
    CHECK(!counter_held(city,-1) && stock[KELP_SHAKE] == 4);
    press(640,395,ACT_CLOSE);
    CHECK(game.panel == NO_PANEL);
    story_click(&game,first);
    press(1114,35,ACT_COUNTER);
    stock_portion(COUNTER_SHAKE,KELP_SHAKE,257);
    leave_counter(333);
    restaurant_select(&game,second);
    press(1114,35,ACT_COUNTER);
    stock_portion(COUNTER_SHAKE_2,KELP_SHAKE,257);
    CHECK(counter_count(city,COUNTER_SHAKE,KELP_SHAKE) == 1 && stock[KELP_SHAKE] == 2);
    leave_counter(333);

    story_click(&game,day_lot_index(d,JUICE_LOT));
    editor_action(&game,(Action){ACT_COUNTER,COUNTER_ICE});
    CHECK(game.panel == PRODUCTION_PANEL);
    game.station = FREEZER; // The selected building is still the Juice Bar.
    CHECK(!selected_counter(&game));
    game.station = JUICER;
    press(1114,35,ACT_COUNTER);
    editor_action(&game,(Action){ACT_COUNTER_STOCK,KELP_SHAKE});
    CHECK(game.panel == COUNTER_PANEL && stock[KELP_SHAKE] == 2);
    const int drinks[] = {APPLE_JUICE,ORANGE_JUICE,LEMONADE,LIMEADE,ORANGE_NUT,CITRUS_SLURVEY};
    for (int i = 0; i < 6; ++i) {
        stock[drinks[i]] = 5;
        game.pointer = (Vector2){915,257+64*i};
        Action hit = menus(&game,&art,false);
        CHECK(hit.type == ACT_COUNTER_STOCK && hit.value == drinks[i]);
    }
    stock_portion(COUNTER_JUICE,CITRUS_SLURVEY,577);
    press(915,257,ACT_COUNTER_STOCK);
    CHECK(game.counter.maximum == 3);
    press(798,290,ACT_COUNTER_DELTA);
    press(798,290,ACT_COUNTER_DELTA);
    press(732,543,ACT_COUNTER_CONFIRM);
    CHECK(counter_count(city,COUNTER_JUICE,-1) == 4 && stock[APPLE_JUICE] == 2);
    press(915,321,ACT_BLOCK);
    press(1067,577,ACT_COUNTER_WITHDRAW);
    press(732,543,ACT_COUNTER_CONFIRM);
    CHECK(stock[CITRUS_SLURVEY] == 5 && counter_count(city,COUNTER_JUICE,-1) == 3);
    leave_counter(645);

    story_click(&game,day_lot_index(d,ICE_CREAM_LOT));
    press(1114,35,ACT_COUNTER);
    stock[SALTY_BANANA] = 3;
    stock_portion(COUNTER_ICE,SALTY_BANANA,329);
    leave_counter(405);

    // Barg'N-Mart must include the serving left on the Bakery counter.
    int limit = city_stock_limit(city,d,TOAST);
    d->wishes[KRABS].served = 1;
    d->learned[0] = recipes[CROUTONS].did;
    stock[BANANA_BREAD] = 3;
    stock[TOAST] = limit;
    story_click(&game,day_lot_index(d,BAKERY_LOT));
    press(1114,35,ACT_COUNTER);
    stock_portion(COUNTER_BAKERY,TOAST,257);
    stock_portion(COUNTER_BAKERY,BANANA_BREAD,329);
    leave_counter(405);
    story_click(&game,day_lot_index(d,MARKET_LOT));
    press(1114,35,ACT_BLOCK);
    market_step(d,2*MARKET_TICKS);
    CHECK(day_market_offer(d,0).food == TOAST);
    press(365,624,ACT_BLOCK);
    --stock[TOAST];
    press(365,624,ACT_MARKET_BUY);
    CHECK(stock[TOAST] == limit-1 && counter_held(city,TOAST) == 1);
    CHECK(strstr(game.message,TextFormat("Pantry: %d / %d",limit,limit)));
    press(365,624,ACT_BLOCK);
    editor_action(&game,(Action){ACT_MARKET_BUY,d->market.round*MARKET_OFFERS});
    CHECK(stock[TOAST] == limit-1 && day_market_offer(d,0).left == 1);
    CHECK(counters_valid(city) && day_valid(d));
    city_free(city);
    game.city = NULL;
}

static void place_big_garden(int plots)
{
    expansion_town();
    editor_action(&game,(Action){ACT_CLOSE,0});
    editor_action(&game,(Action){ACT_CLOSE,0});
    FirstDay *d = &game.day;
    City *city = game.city;
    d->growth_orders = d->wishes[SPONGEBOB].served = 150;
    d->kitchen.coins = 500000;
    for (int step = 0; step < (plots-24)/12; ++step) {
        add_ten_homes(step);
        int limit = 36+12*step;
        if (limit == 84) clear_parcel(-1,2);
        CHECK(!city_branch_count(city) && city_plot_limit(city,d) == limit);
        for (int n = day_slots(d,FARM)+1; n <= limit; ++n) {
            editor_action(&game,(Action){ACT_BUILD,0});
            press(1015,589,ACT_LOT);
            CHECK(game.plot_number == n && game.preview.kind == GARDEN);
            game.pinned = true;
            game.preview = (Object){GARDEN,-9+(n-4)%9,10+(n-4)/9};
            press(714,630,ACT_CONFIRM);
            CHECK(day_slots(d,FARM) == n);
            if (n <= 24) continue;

            // Every partial page, including a single plot, has a reachable
            // last pickup. A ripe crop takes priority over an empty page.
            int slot = job_slot(FARM,n-1), page = (n-1)/24;
            const int bases[] = {90,102,126,144,162,180};
            CHECK(slot == bases[(n-25)/12]+(n-25)%12);
            CHECK(day_start(d,slot,TOMATO));
            d->kitchen.jobs[slot].ticks = 0;
            story_click(&game,2);
            CHECK(game.garden_page == page && garden_status(&game,page).empty == (n-1)%24);
            Viewport view = viewport_fit(640,360);
            int x = 1130;
            while (x > 230 && seed_hit(view,x,312).type != ACT_COLLECT) x -= 30;
            CHECK(x > 230 && garden_click(x,312,ACT_COLLECT,0).value == slot);
            CHECK(d->kitchen.jobs[slot].food == -1 && game.garden_page == page);
            if (n == 25 || n == 49 || n == 73) {
                CHECK(available_slot(&game) == slot);
                CHECK(!strcmp(ui_planting_caption(&game,n,1),TextFormat("Plant on %d",n)));
                garden_click(210,182,ACT_GARDEN_PAGE,0);
                CHECK(!strcmp(ui_planting_caption(&game,1,1),"Plant on 1"));
            }
            garden_click(1170,106,ACT_CLOSE,0);
            CHECK(game.panel == NO_PANEL && !game.garden_page);
        }
    }
    CHECK(day_valid(d) && day_slots(d,FARM) == plots && city_stock_limit(city,d,POTATO) == 10+10*plots);
}

static void paged_garden(void)
{
    place_big_garden(48);
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    uint64_t all = (UINT64_C(1)<<48)-1;
    // Forty onion plots across both pages are already spoken for. Only
    // five of the next eight whole batches fit, even with 91 empty spaces.
    Kitchen before = *k;
    k->stock[ONION] = city_stock_limit(game.city,d,ONION)-91;
    for (int i = 0; i < 40; ++i) CHECK(day_start(d,job_slot(FARM,i),ONION));
    k->jobs[job_slot(FARM,39)].ticks = 0;
    CHECK(planting_room(&game,ONION) == 10);
    CHECK(city_original_collect(game.city,d,job_slot(FARM,39)));
    CHECK(planting_room(&game,ONION) == 10);
    k->stock[ONION] -= 5;
    CHECK(planting_room(&game,ONION) == 16);
    *k = before;
    story_click(&game,2);
    CHECK(!game.garden_page && available_slot(&game) == 0);
    Action right = garden_click(910,182,ACT_GARDEN_PAGE,KEY_LEFT_SHIFT);
    CHECK(game.garden_page == 1 && available_slot(&game) == 90);
    Action left = button_at(210,182,ACT_GARDEN_PAGE);
    editor_action(&game,(Action){ACT_GARDEN_PAGE,INT_MIN});
    editor_action(&game,(Action){ACT_GARDEN_PAGE,INT_MAX});
    CHECK(game.garden_page == 1);
    garden_click(625,132,ACT_UPGRADE_PANEL,0);
    editor_action(&game,left);
    garden_click(1026,52,ACT_CLOSE,0);
    CHECK(game.panel == PRODUCTION_PANEL && game.garden_page == 1);

    // Plot 48 is Next here even with earlier vacancies on the other page.
    CHECK(day_start(d,83,TOMATO));
    for (int i = 24; i < 47; ++i) CHECK(day_start(d,job_slot(FARM,i),POTATO));
    CHECK(available_slot(&game) == 113 && !game.fast);
    CHECK(garden_click(1064,652,ACT_START_JOB,0).value == POTATO);
    CHECK(k->jobs[113].food == POTATO && k->jobs[0].food < 0);
    CHECK(day_production_step(d,1200*SIM_HZ,game.fast));
    garden_click(1127,312,ACT_COLLECT_ALL,KEY_LEFT_SHIFT);
    CHECK(k->stock[POTATO] == 48 && empty_planting_slots(d,FARM) == all);

    // Same price, quantity and low bits. Even one new high job invalidates
    // the confirmation that was already under the pointer.
    int coins = k->coins;
    k->coins = 36;
    garden_click(756,592,ACT_START_ALL,KEY_RIGHT_SHIFT);
    CHECK(game.panel == PLANT_PANEL && game.planting.empty.words[0] == all && game.planting.maximum == 3);
    editor_action(&game,left);
    CHECK(game.garden_page == 1 && planting_current(&game));
    Vector2 confirm = {804,484};
    drag(1,confirm);
    Action stale = game.pressed_action;
    CHECK(stale.type == ACT_PLANT_CONFIRM);
    for (int i = 31; i < 48; ++i) {
        int slot = job_slot(FARM,i);
        CHECK(day_start(d,slot,POTATO));
        k->coins = 36;
        CHECK(empty_planting_slots(d,FARM) == (all ^ (UINT64_C(1)<<i)) && !planting_current(&game));
        if (i < 47) k->jobs[slot] = (Job){-1,0};
    }
    drag(3,confirm);
    CHECK(game.panel == PLANT_PANEL && k->coins == 36);
    editor_action(&game,stale);
    CHECK(game.panel == PRODUCTION_PANEL && game.garden_page == 1 && k->coins == 36);
    CHECK(empty_planting_slots(d,FARM) == all>>1 && k->jobs[113].food == POTATO);
    k->jobs[113] = (Job){-1,0};
    k->coins = coins;

    garden_click(1064,592,ACT_START_ALL,KEY_LEFT_SHIFT);
    CHECK(game.planting.food == FOOD_KELP && game.planting.maximum == 48 && k->coins == coins);
    stale = button_at(804,484,ACT_PLANT_CONFIRM);
    garden_click(466,264,ACT_PLANT_DELTA,0);
    editor_action(&game,stale);
    CHECK(game.panel == PLANT_PANEL && game.planting.count == 47 && k->coins == coins);
    garden_click(916,264,ACT_PLANT_DELTA,0);
    garden_click(804,484,ACT_PLANT_CONFIRM,0);
    CHECK(k->coins == coins-576 && !empty_planting_slots(d,FARM) && game.garden_page == 1);
    CHECK(k->jobs[83].food == FOOD_KELP && k->jobs[84].food < 0 && k->jobs[89].food < 0);
    garden_click(625,132,ACT_UPGRADE_PANEL,0);
    garden_click(480,542,ACT_BOOST_5,0);
    CHECK(d->boost[FARM] && game.garden_page == 1 && !game.fast);
    int seconds;
    CHECK(ui_producer_target(&game,FOOD_KELP,&seconds).value == SEED_SHOP && seconds == 300);
    day_production_step(d,SIM_HZ,false);
    CHECK(garden_status(&game,0).next_ticks == 598*SIM_HZ && garden_status(&game,1).next_ticks == 598*SIM_HZ);
    garden_click(1010,120,ACT_SPEED,0);
    CHECK(game.fast && ui_producer_target(&game,FOOD_KELP,&seconds).value == SEED_SHOP && seconds == 15);
    CHECK(day_production_step(d,15*SIM_HZ,true));
    for (int page = 1; page >= 0; --page) {
        CHECK(game.garden_page == page && garden_status(&game,page).ready == 24);
        for (int scale = 1; scale <= 2; ++scale) {
            Viewport view = viewport_fit(640*scale,360*scale);
            CHECK(seed_hit(view,640,182).type == ACT_BLOCK && seed_hit(view,1127,210).type == ACT_BLOCK);
            CHECK(seed_hit(view,1127,278).type == ACT_BLOCK && seed_hit(view,1127,352).type == ACT_BLOCK);
            for (int i = 0; i < 24; ++i) {
                Action card = seed_hit(view,269+78*(i%12),244+68*(i/12));
                CHECK(card.type == ACT_COLLECT && card.value == job_slot(FARM,page*24+i));
            }
        }
        if (page) {
            stale = button_at(1127,312,ACT_COLLECT);
            garden_click(210,182,ACT_GARDEN_PAGE,0);
            editor_action(&game,stale);
            CHECK(k->jobs[113].food == FOOD_KELP);
        }
    }
    garden_click(269,244,ACT_COLLECT_ALL,KEY_RIGHT_SHIFT);
    CHECK(k->stock[FOOD_KELP] == 96 && d->kelp_harvests == 48 && empty_planting_slots(d,FARM) == all);

    // Ordinary clicks stay on the displayed page. Shift can reach every
    // vacancy even from a full page, or from the last individual plot.
    garden_click(1064,412,ACT_START_JOB,0);
    CHECK(k->jobs[0].food == LETTUCE);
    for (int i = 1; i < 24; ++i) CHECK(day_start(d,job_slot(FARM,i),POTATO));
    garden_click(1064,532,ACT_BLOCK,0);
    garden_click(1064,532,ACT_START_ALL,KEY_RIGHT_SHIFT);
    CHECK(game.panel == PLANT_PANEL && game.planting.count == 24 && game.planting.empty.words[0] == all-(all>>24));
    garden_click(408,480,ACT_CLOSE,0);
    garden_click(1170,106,ACT_CLOSE,0);
    story_click(&game,2);
    CHECK(game.garden_page == 1);
    garden_click(1064,472,ACT_START_JOB,0);
    CHECK(k->jobs[90].food == TOMATO && k->jobs[91].food < 0);
    CHECK(day_start(d,113,POTATO));
    k->stock[POTATO] = 489;
    k->jobs[83].ticks = k->jobs[113].ticks = k->jobs[90].ticks = 0;
    garden_click(210,182,ACT_GARDEN_PAGE,0);
    garden_click(1170,106,ACT_CLOSE,0);
    story_click(&game,2);
    GardenStatus s = garden_status(&game,1);
    CHECK(game.garden_page == 1 && s.ready == 1 && s.full == 1 && s.empty == 22);
    garden_click(1127,312,ACT_COLLECT,0);
    CHECK(game.panel == FULL_PANEL && game.full_slot == 113);
    editor_action(&game,left);
    garden_click(405,602,ACT_CLOSE,0);
    CHECK(game.panel == PRODUCTION_PANEL && game.garden_page == 1);
    CHECK(day_production_step(d,SIM_HZ,game.fast));
    CHECK(garden_status(&game,0).ready == 1 && game.garden_page == 1);
    garden_click(1170,106,ACT_CLOSE,0);
    int last = town_at(&game.town,footprints,d->extra_plots[44]);
    story_click(&game,last);
    editor_action(&game,right);
    CHECK(game.slot == 113 && !game.garden_page && available_slot(&game) == -1);
    int tomatoes = k->stock[TOMATO];
    garden_click(730,202,ACT_COLLECT_ALL,KEY_LEFT_SHIFT);
    CHECK(k->jobs[0].food < 0 && k->jobs[90].food < 0 && k->stock[TOMATO] == tomatoes+2);
    CHECK(k->jobs[83].food == POTATO && k->jobs[113].food == POTATO && strstr(game.message,"2 waiting"));
    CHECK(k->jobs[1].ticks && k->stock[POTATO] == 489);
    garden_click(1064,486,ACT_START_ALL,KEY_RIGHT_SHIFT);
    CHECK(game.panel == PLANT_PANEL && game.planting.count == 24 && game.planting.slot == 113);
    garden_click(408,480,ACT_CLOSE,0);
    --k->stock[POTATO];
    garden_click(730,202,ACT_COLLECT,0);
    k->coins = 17;
    garden_click(1064,486,ACT_START_ALL,KEY_LEFT_SHIFT);
    CHECK(game.planting.maximum == 2 && game.planting.food == ONION && k->coins == 17);
    garden_click(804,484,ACT_PLANT_CONFIRM,0);
    CHECK(k->coins == 1 && k->jobs[113].food == ONION && k->jobs[0].food == ONION && k->jobs[90].food < 0);
    CHECK(day_valid(d));
    city_free(game.city);
    game.city = NULL;
}

static void check_plot_vacancies(uint64_t low, uint64_t high)
{
    PlotMask empty = planting_mask(&game.day,FARM);
    CHECK(empty.words[0] == low && empty.words[1] == high);
}

// Fill plots 1–64, then change a vacancy on the third page during confirmation.
static void high_plot_vacancies(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen, before = *k;
    k->coins = 64*12;
    garden_click(1064,592,ACT_START_ALL,KEY_RIGHT_SHIFT);
    CHECK(game.planting.maximum == 64 && game.planting.empty.words[0] == UINT64_MAX && game.planting.empty.words[1] == 0xff);
    garden_click(804,484,ACT_PLANT_CONFIRM,0);
    check_plot_vacancies(0,0xff);
    CHECK(!k->coins && available_slot(&game) == 148 && !strcmp(ui_planting_caption(&game,65,1),"Plant on 65"));

    k->coins = 8*12;
    drag(1,(Vector2){1064,592});
    CHECK(game.pressed_action.type == ACT_START_JOB && day_start(d,148,FOOD_KELP));
    drag(3,(Vector2){1064,592});
    CHECK(available_slot(&game) == 149 && k->coins == 7*12);
    garden_click(210,182,ACT_GARDEN_PAGE,0);
    garden_click(1064,592,ACT_BLOCK,0);
    garden_click(1064,592,ACT_START_ALL,KEY_LEFT_SHIFT);
    CHECK(game.planting.count == 7 && !game.planting.empty.words[0] && game.planting.empty.words[1] == 0xfe);
    Vector2 confirm = {804,484};
    drag(1,confirm);
    Action stale = game.pressed_action;
    CHECK(stale.type == ACT_PLANT_CONFIRM && planting_current(&game));
    // Swap 65 and 72. Price, balance, quantity, low bits and visible page are unchanged.
    k->jobs[155] = k->jobs[148];
    k->jobs[148] = (Job){-1,0};
    check_plot_vacancies(0,0x7f);
    CHECK(!planting_current(&game));
    drag(3,confirm);
    CHECK(game.panel == PLANT_PANEL);
    editor_action(&game,stale);
    CHECK(game.panel == PRODUCTION_PANEL && !game.garden_page && k->coins == 7*12);
    check_plot_vacancies(0,0x7f);
    garden_click(1064,592,ACT_START_ALL,KEY_LEFT_SHIFT);
    CHECK(game.planting.count == 7 && game.planting.empty.words[1] == 0x7f && planting_current(&game));
    garden_click(804,484,ACT_PLANT_CONFIRM,0);
    check_plot_vacancies(0,0);
    CHECK(!k->coins && k->jobs[148].food == FOOD_KELP && k->jobs[154].food == FOOD_KELP);
    *k = before;
    garden_click(990,182,ACT_GARDEN_PAGE,0);
}

static void third_garden_page(int plots)
{
    place_big_garden(plots);
    FirstDay *d = &game.day, empty = *d;
    Kitchen *k = &d->kitchen;
    int coins = k->coins, slot = job_slot(FARM,plots-1), span = plots-48;
    PlotMask all = planting_mask(d,FARM), except_last = all;
    plot_mask_set(&except_last,plots-1,false);
    CHECK(all.words[0] == (plots == 60 ? (UINT64_C(1)<<60)-1 : UINT64_MAX) && all.words[1] == (plots == 60 ? 0 : 0xff));
    CHECK(city_occupied_homes(game.city) == (plots == 60 ? 45u : 55u));
    CHECK(city_served(game.city) == (plots == 60 ? 400u : 500u));
    story_click(&game,2);
    CHECK(!game.garden_page && garden_status(&game,1).empty == 24 && garden_status(&game,2).empty == span);
    repeat_review(472,TOMATO);
    CHECK(!garden_status(&game,3).empty && !garden_status(&game,INT_MIN).empty);
    Action third = garden_click(990,182,ACT_GARDEN_PAGE,0);
    CHECK(third.value == 2 && game.garden_page == 2 && available_slot(&game) == 126);
    editor_action(&game,(Action){ACT_GARDEN_PAGE,3});
    CHECK(game.garden_page == 2);

    // A held click on Plant on 49 must not become Plant on 25 if the last
    // page disappears. The visible page and its Next use the same fallback.
    drag(1,(Vector2){1064,592});
    CHECK(game.pressed_action.type == ACT_START_JOB);
    for (int i = 48; i < plots; ++i) d->extra_plots[i-START_PLOTS] = (Cell){-1,-1};
    d->city_plots -= span;
    drag(3,(Vector2){1064,592});
    CHECK(k->coins == coins && game.garden_page == 1 && available_slot(&game) == 90);
    press(910,182,ACT_BLOCK);
    garden_click(210,182,ACT_GARDEN_PAGE,0);
    editor_action(&game,third);
    CHECK(!game.garden_page && available_slot(&game) == 0);
    *d = empty;

    // A changed Next also cancels a held click when the plot count stays
    // the same. Filling page two cannot make an ordinary click use page three.
    garden_click(640,182,ACT_GARDEN_PAGE,0);
    drag(1,(Vector2){1064,592});
    CHECK(game.pressed_action.type == ACT_START_JOB && day_start(d,90,POTATO));
    drag(3,(Vector2){1064,592});
    CHECK(available_slot(&game) == 91 && k->coins == coins-18);
    for (int i = 25; i < 48; ++i) CHECK(day_start(d,job_slot(FARM,i),POTATO));
    CHECK(available_slot(&game) == -1 && garden_status(&game,2).empty == span);
    garden_click(1064,592,ACT_BLOCK,0);
    garden_click(1064,592,ACT_START_ALL,KEY_LEFT_SHIFT);
    CHECK(game.planting.maximum == plots-24 && planting_current(&game));
    garden_click(408,480,ACT_CLOSE,0);
    CHECK(game.garden_page == 1 && k->jobs[126].food < 0);
    *d = empty;
    garden_click(990,182,ACT_GARDEN_PAGE,0);
    if (plots == 72) high_plot_vacancies();

    // Removing a busy plot leaves both the balance and the vacancy mask unchanged.
    CHECK(day_start(d,slot,POTATO));
    garden_click(1064,592,ACT_START_ALL,KEY_RIGHT_SHIFT);
    Action confirm = button_at(804,484,ACT_PLANT_CONFIRM);
    CHECK(game.planting.maximum == plots-1 && game.planting.empty.words[0] == except_last.words[0] &&
          game.planting.empty.words[1] == except_last.words[1]);
    d->extra_plots[plots-1-START_PLOTS] = (Cell){-1,-1};
    --d->city_plots;
    k->jobs[slot] = (Job){-1,0};
    check_plot_vacancies(game.planting.empty.words[0],game.planting.empty.words[1]);
    CHECK(!planting_current(&game));
    press(804,484,ACT_BLOCK);
    editor_action(&game,confirm);
    CHECK(game.panel == PRODUCTION_PANEL && game.garden_page == 2 && k->coins == coins-18);
    *d = empty;

    // A reduced Seed Shop order starts in purchase order, from any page.
    garden_click(1064,592,ACT_START_ALL,KEY_LEFT_SHIFT);
    CHECK(game.planting.empty.words[1] == all.words[1] && planting_current(&game));
    CHECK(!strcmp(ui_planting_caption(&game,49,game.planting.count),plots == 60 ? "Review x60" : "Review x72"));
    game.planting.empty.words[1] ^= 1u << 7; // A stale vacancy at ordinal 71, with identical low bits.
    CHECK(!planting_current(&game));
    editor_action(&game,(Action){ACT_PLANT_CONFIRM,game.planting.serial});
    CHECK(game.panel == PRODUCTION_PANEL && k->coins == coins);
    garden_click(1064,592,ACT_START_ALL,KEY_LEFT_SHIFT);
    CHECK(game.planting.empty.words[1] == all.words[1] && planting_current(&game));
    CHECK(game.planting.maximum == plots && game.planting.empty.words[0] == all.words[0] && k->coins == coins);
    garden_click(466,264,ACT_PLANT_DELTA,0);
    garden_click(804,484,ACT_PLANT_CONFIRM,0);
    CHECK(k->coins == coins-(plots-1)*12);
    check_plot_vacancies(all.words[0] ^ except_last.words[0],all.words[1] ^ except_last.words[1]);
    CHECK(k->jobs[113].food == FOOD_KELP && k->jobs[126].food == FOOD_KELP && k->jobs[136].food == FOOD_KELP);
    CHECK(k->jobs[114].food < 0 && k->jobs[125].food < 0 && k->jobs[138].food < 0);
    if (plots == 72) CHECK(k->jobs[143].food < 0 && k->jobs[144].food == FOOD_KELP && k->jobs[156].food < 0);
    garden_click(1170,106,ACT_CLOSE,0);
    story_click(&game,2);
    CHECK(game.garden_page == 2 && available_slot(&game) == slot);
    CHECK(!strcmp(ui_planting_caption(&game,plots,1),plots == 60 ? "Plant on 60" : "Plant on 72"));
    garden_click(1064,592,ACT_START_JOB,0);
    CHECK(k->coins == coins-plots*12 && k->jobs[slot].ticks == 600*SIM_HZ);
    k->jobs[slot].ticks = 1;
    garden_click(1170,106,ACT_CLOSE,0);
    if (plots == 72) {
        clear_parcel(-1,0);
        clear_parcel(-1,-1);
        Cell old = d->extra_plots[71-START_PLOTS];
        CityId address = city_at(game.city,old);
        editor_action(&game,(Action){ACT_MOVE,town_at(&game.town,footprints,old)});
        game.preview = (Object){GARDEN,-1,-1};
        game.pinned = true;
        garden_click(714,630,ACT_CONFIRM,0);
        reload_expansion("BBCT");
        CHECK(address && city_at(game.city,(Cell){-1,-1}) == address && !city_at(game.city,old));
        CHECK(!d->seam_plots.words[0] && d->seam_plots.words[1] == (1u<<4) && k->jobs[155].ticks == 1);
    }
    story_click(&game,2);
    CHECK(game.garden_page == 2 && garden_status(&game,2).next_ticks == 1);
    CHECK(day_production_step(d,1,false));
    int limit = city_stock_limit(game.city,d,FOOD_KELP);
    k->stock[FOOD_KELP] = limit-2*plots-9;
    CHECK(planting_room(&game,FOOD_KELP) == 8); // Reserve all growing and ripe pairs before rounding.
    k->stock[FOOD_KELP] = limit-1;
    CHECK(garden_status(&game,2).full == 1 && !garden_status(&game,1).full);
    Job growing = k->jobs[0];
    k->jobs[0] = (Job){-1,0};
    garden_click(1170,106,ACT_CLOSE,0);
    story_click(&game,2);
    CHECK(game.garden_page == 2); // A blocked harvest outranks an earlier vacancy.
    k->jobs[0] = growing;
    garden_click(1166-936/span,312,ACT_COLLECT,0);
    CHECK(game.panel == FULL_PANEL && game.full_slot == slot);
    garden_click(405,602,ACT_CLOSE,0);
    garden_click(625,132,ACT_UPGRADE_PANEL,0);
    garden_click(1026,52,ACT_CLOSE,0);
    CHECK(game.panel == PRODUCTION_PANEL && game.garden_page == 2);
    k->stock[FOOD_KELP] = 0;
    CHECK(day_production_step(d,600*SIM_HZ,false));
    for (int page = 2; page >= 0; --page) {
        int cols = page == 2 ? span/2 : 12;
        CHECK(game.garden_page == page && garden_status(&game,page).ready == 2*cols);
        for (int scale = 1; scale <= 2; ++scale) {
            Viewport view = viewport_fit(640*scale,360*scale);
            for (int p = 0; p < 3; ++p) {
                Action tab = seed_hit(view,288+353*p,182);
                if (p == page) CHECK(tab.type == ACT_BLOCK);
                else CHECK(tab.type == ACT_GARDEN_PAGE && tab.value == p);
            }
            for (int shift = 0; shift <= 1; ++shift) {
                game.batch_shift = shift;
                for (int i = 0; i < 2*cols; ++i) {
                    Action card = seed_hit(view,230+468*(2*(i%cols)+1)/cols,244+68*(i/cols));
                    CHECK(card.type == (shift ? ACT_COLLECT_ALL : ACT_COLLECT));
                    CHECK(card.value == job_slot(FARM,page*24+i));
                }
            }
            game.batch_shift = false;
        }
        if (page) {
            Action stale = button_at(1120,312,ACT_COLLECT);
            garden_click(page == 2 ? 640 : 210,182,ACT_GARDEN_PAGE,0);
            editor_action(&game,stale);
            editor_action(&game,(Action){ACT_COLLECT_ALL,stale.value});
            CHECK(!k->stock[FOOD_KELP]);
            check_plot_vacancies(0,0);
        }
    }

    garden_click(1170,106,ACT_CLOSE,0);
    int last = town_at(&game.town,footprints,d->extra_plots[plots-1-START_PLOTS]);
    story_click(&game,last);
    editor_action(&game,third);
    CHECK(game.slot == slot && !game.garden_page && available_slot(&game) == -1);
    garden_click(730,202,ACT_COLLECT_ALL,KEY_RIGHT_SHIFT);
    CHECK(k->stock[FOOD_KELP] == 2*plots && d->kelp_harvests == plots);
    check_plot_vacancies(all.words[0],all.words[1]);
    garden_click(1064,486,ACT_START_JOB,0);
    CHECK(k->jobs[slot].food == ONION && k->jobs[0].food < 0 && day_production_step(d,120*SIM_HZ,false));
    CHECK(garden_click(730,202,ACT_COLLECT,0).value == slot && available_slot(&game) == slot);
    k->coins = 17;
    garden_click(1064,486,ACT_START_ALL,KEY_LEFT_SHIFT);
    CHECK(game.planting.maximum == 2 && game.planting.slot == slot);
    garden_click(804,484,ACT_PLANT_CONFIRM,0);
    CHECK(k->coins == 1 && k->jobs[slot].food == ONION && k->jobs[0].food == ONION && k->jobs[1].food < 0);
    CHECK(day_valid(d));
    city_free(game.city);
    game.city = NULL;
}

static void fourth_garden_page(int plots)
{
    place_big_garden(plots);
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    bool full = plots == 96;
    int slot = full ? 191 : 173, x = full ? 1127 : 1088, limit = full ? 970 : 850;
    uint64_t high = full ? UINT32_MAX : 0xfffff;
    CHECK(city_occupied_homes(game.city) == (full ? 75u : 65u) && city_served(game.city) == (full ? 700u : 600u));
    CHECK(city_stock_limit(game.city,d,FOOD_KELP) == limit);
    clear_parcel(-1,0);
    clear_parcel(-1,-1);
    Cell old = d->extra_plots[plots-1-START_PLOTS];
    CityId address = city_at(game.city,old);
    editor_action(&game,(Action){ACT_MOVE,town_at(&game.town,footprints,old)});
    game.preview = (Object){GARDEN,-1,-1};
    game.pinned = true;
    garden_click(714,630,ACT_CONFIRM,0);
    story_click(&game,2);
    garden_click(1050,182,ACT_GARDEN_PAGE,0);
    CHECK(game.garden_page == 3 && available_slot(&game) == 162);
    repeat_review(472,TOMATO);
    check_plot_vacancies(UINT64_MAX,high);
    CHECK(day_start(d,162,FOOD_KELP));
    garden_click(1064,592,ACT_START_ALL,KEY_LEFT_SHIFT);
    CHECK(game.planting.count == plots-1 && game.planting.empty.words[1] == (high ^ (1u<<8)));
    Action order = button_at(804,484,ACT_PLANT_CONFIRM);
    int coins = k->coins;
    // Swapping plot 73 with the last one changes only the high vacancy word.
    k->jobs[slot] = k->jobs[162];
    k->jobs[162] = (Job){-1,0};
    check_plot_vacancies(UINT64_MAX,high>>1);
    CHECK(!planting_current(&game));
    editor_action(&game,order);
    CHECK(k->coins == coins && game.garden_page == 3 && available_slot(&game) == 162);
    garden_click(1064,592,ACT_START_ALL,KEY_LEFT_SHIFT);
    garden_click(804,484,ACT_PLANT_CONFIRM,0);
    CHECK(k->coins == coins-(plots-1)*12 && k->jobs[161].food < 0 && k->jobs[174].food < 0);
    if (full) {
        CHECK(k->jobs[173].food == FOOD_KELP && k->jobs[179].food < 0);
        CHECK(k->jobs[180].food == FOOD_KELP && k->jobs[192].food < 0);
    }
    check_plot_vacancies(0,0);
    garden_click(1170,106,ACT_CLOSE,0);
    k->jobs[slot].ticks = 1;
    reload_expansion(full ? "BBCX" : "BBCV");
    CHECK(address && city_at(game.city,(Cell){-1,-1}) == address && !city_at(game.city,old));
    CHECK(!d->seam_plots.words[0] && d->seam_plots.words[1] == (1u << (full ? 28 : 16)));
    CHECK(k->jobs[slot].food == FOOD_KELP && k->jobs[slot].ticks == 1);
    story_click(&game,2);
    CHECK(game.garden_page == 3 && garden_status(&game,3).next_ticks == 1);
    CHECK(day_production_step(d,600*SIM_HZ,false));
    k->stock[FOOD_KELP] = limit-2*(plots-1);
    d->kelp_harvests = k->stock[FOOD_KELP]/recipes[FOOD_KELP].yield;
    CHECK(day_valid(d));
    CHECK(garden_click(x,312,ACT_COLLECT_ALL,KEY_RIGHT_SHIFT).value == slot);
    CHECK(k->stock[FOOD_KELP] == limit && garden_status(&game,3).full == 1);
    check_plot_vacancies(UINT64_MAX,high>>1);
    CHECK(day_sell(d,FOOD_KELP,2));
    CHECK(garden_click(x,312,ACT_COLLECT,0).value == slot);
    check_plot_vacancies(UINT64_MAX,high);
    CHECK(day_valid(d) && k->stock[FOOD_KELP] == limit && d->kelp_harvests == limit/2+1);
    city_free(game.city);
    game.city = NULL;
}

static void numbered_town(int last)
{
    expansion_town();
    editor_action(&game,(Action){ACT_CLOSE,0});
    editor_action(&game,(Action){ACT_CLOSE,0});
    FirstDay *d = &game.day;
    City *city = game.city;
    d->kitchen.coins = 1000000;
    d->jelly = 1000;
    d->kelp_harvests = 10;
    place(ANCHOR_HOME);
    d->pearl_line = 0;
    CHECK(day_build(d,&game.town,(Object){KELPSHAKE,-9,10}) && city_sync_story(city,&game.town));
    add_ten_homes(0);
    CHECK(city_occupied_homes(city) == 25 && city_served(city) == 200);
    for (int x = -1; x >= -4; --x) clear_parcel(x,2);
    const Station order[] = {GRILL,PERFUMERY,JUICER,OVEN,FLORIST,FRUIT,FREEZER,SHAKE_BAR};
    for (int i = 0; i < 8; ++i) {
        Station s = order[i];
        int x = -35+8*(i%4), y = i < 4 ? 18 : 23;
        CityId two = city_branch_buy(city,&game.town,s,2,(Cell){x,y},0);
        CityId three = city_branch_buy(city,&game.town,s,3,(Cell){x+4,y},0);
        CHECK(two && three && city_numbered(city,s,3)->id == three);
        if (s == GRILL) {
            Vector2 finish = {880,521};
            int jelly = d->jelly;
            restaurant_select(&game,two);
            drag(1,finish);
            Action stale = game.pressed_action;
            CHECK(stale.type == ACT_BRANCH_FINISH);
            editor_action(&game,(Action){ACT_CLOSE,0});
            restaurant_select(&game,three);
            drag(3,finish);
            editor_action(&game,stale);
            CHECK(d->jelly == jelly && city_location(city,two)->construction && city_location(city,three)->construction);
            press(880,521,ACT_BRANCH_FINISH);
            CHECK(city_location(city,two)->construction && !city_location(city,three)->opening);
            CHECK(branch_sites_equal(game.pending_branch_open,branch_site_bit(s,3)) && counter_open(city));
            editor_action(&game,(Action){ACT_CLOSE,0});
            restaurant_select(&game,three);
            CHECK(game.panel == PRODUCTION_PANEL && selected_counter(&game) == 11);
            CHECK(!counter_location(city,COUNTER_GRILL_2) && !city_branch_welcome(city,three));
            editor_action(&game,(Action){ACT_COOKOFF,NEPTUNE});
            editor_action(&game,(Action){ACT_ALLOWANCE,PEARL});
            CHECK(game.panel == PRODUCTION_PANEL);
            press(1170,106,ACT_CLOSE);
        }
        city_houses_away(city,branch_duration(s),false);
        if (s == GRILL) CHECK(city_branch_welcome(city,two));
        CHECK(city_locations(city,s,false) == 3 && !city_location(city,three)->opening);
    }
    CHECK(day_valid(d) && city_branches_valid(city,&game.town) && city_branch_count(city) == 16);
    // Two parcels hold each new tier. Keep both workers busy until the pair opens.
    for (int n = 4; n <= last; ++n) {
        add_ten_homes(n-3);
        int west = -4-2*(n-3);
        clear_parcel(west+1,2);
        clear_parcel(west,2);
        for (int i = 0; i < 8; ++i) {
            Cell at = {west*DAY_EDGE+1+4*(i%4),i < 4 ? 18 : 23};
            CityId id = city_branch_buy(city,&game.town,order[i],n,at,0);
            CHECK(id);
            if (n == 7 && !i) {
                // One paid site already requires BBCU, before opening or stocking it.
                reload_expansion("BBCU");
                city = game.city;
                const CityBranch *site = city_location(city,id);
                CHECK(site && site->number == 7 && site->construction == branch_duration(order[i]));
                CHECK(branch_site_has(d->branch_sites,order[i],7) && !counter_location(city,31));
            }
            if (i%2) {
                BranchSites sites = branch_site_bit(order[i-1],n);
                branch_site_set(&sites,order[i],n,true);
                CHECK(branch_sites_equal(d->branch_sites,sites));
                city_houses_away(city,300*SIM_HZ,false);
            }
        }
        CHECK(!branch_sites_any(d->branch_sites) && city_branch_count(city) == (size_t)8*(n-1));
        CHECK(day_valid(d) && city_branches_valid(city,&game.town));
    }
}

static void numbered_slot(Station s, int last)
{
    FirstDay *d = &game.day;
    const CityBranch *prior = city_numbered(game.city,s,last-1), *shop = city_numbered(game.city,s,last);
    Vector2 add = s == FREEZER ? (Vector2){999,614} : (Vector2){965,601};
    ActionType type = s == FREEZER ? ACT_ADD_FREEZER : ACT_GIFT_SLOT;
    int jelly = d->jelly;
    CHECK(prior->slots == 1 && shop->slots == 1 && day_slots(d,s) == 1);
    restaurant_select(&game,prior->id);
    drag(1,add);
    Action stale = game.pressed_action;
    CHECK(stale.type == type);
    press(1170,106,ACT_CLOSE);
    restaurant_select(&game,shop->id);
    drag(3,add); // Same count, same pointer, different address.
    editor_action(&game,stale);
    CHECK(d->jelly == jelly && prior->slots == 1 && shop->slots == 1);
    Action buy = button_at(add.x,add.y,type);
    CHECK(buy.value != stale.value);
    editor_action(&game,buy);
    editor_action(&game,buy);
    CHECK(strstr(game.message,TextFormat("%s %d:",chain_name(s),last)) && shop->slots == 2);
    press(1170,106,ACT_CLOSE);
    restaurant_select(&game,prior->id);
    editor_action(&game,buy);
    CHECK(d->jelly == jelly-25 && prior->slots == 1 && day_slots(d,s) == 1 && city_slots(game.city,d,s) == last+1);
    if (s != FREEZER) {
        Action pots = button_at(945,475,ACT_FLOWER_STATION);
        editor_action(&game,pots);
        Action back = button_at(820,611,ACT_FLOWER_STATION);
        press(1170,106,ACT_CLOSE);
        restaurant_select(&game,shop->id);
        editor_action(&game,pots);
        CHECK(game.station == s && game.branch_selected == shop->id);
        press(945,475,ACT_FLOWER_STATION);
        editor_action(&game,back);
        CHECK(game.station == POTS && !game.branch_selected && game.house_selected == shop->id);
        if (last >= 6) {
            check_pot_grid(36,false);
            garden_click(1064,456,ACT_START_ALL,KEY_RIGHT_SHIFT);
            CHECK(game.planting.shop == shop->id && game.planting.count == 36 && planting_current(&game));
            CHECK(!strcmp(ui_planting_caption(&game,1,game.planting.count),"Review x36"));
            game.house_selected = prior->id;
            CHECK(!planting_current(&game));
            press(807,480,ACT_BLOCK);
            game.house_selected = shop->id;
            garden_click(408,480,ACT_CLOSE,0);
        }
        press(632,132,ACT_UPGRADE_PANEL);
        press(1026,52,ACT_CLOSE);
        press(820,611,ACT_FLOWER_STATION);
        CHECK(game.station == s && game.branch_selected == shop->id && game.production_index == -1);
    }
    press(1170,106,ACT_CLOSE);
}

static void freezer_readiness(int last)
{
    City *city = game.city;
    FirstDay *d = &game.day;
    const CityBranch *shop = city_numbered(city,FREEZER,last);
    int first = job_slot(FREEZER,0);
    CHECK(day_slots(d,FREEZER) == 1 && shop->slots == 1);
    d->kitchen.stock[BANANA] = 4*(last-2);
    for (int n = 2; n < last; ++n)
        CHECK(branch_start(city,city_numbered(city,FREEZER,n)->id,0,BANANA_ICE));
    CHECK(branch_start(city,shop->id,0,SEA_SALT));
    for (int pass = 0; pass < 2; ++pass) {
        // On the first visit only the original has room. Then only the last shop does.
        CHECK(day_can_start(d,first,SEA_SALT) == !pass);
        CHECK(branch_can_start(city,shop->id,0,SEA_SALT) == !!pass);
        CHECK(!branch_can_start(city,city_second(city,FREEZER)->id,0,SEA_SALT));
        editor_action(&game,(Action){ACT_PANTRY,0});
        press(258,580,ACT_RECIPES);
        press(353,650,ACT_BOOK_PAGE);
        CHECK(game.book_product != recipes[SEA_SALT].did && ui_recipe_ready(&game,SEA_SALT));
        press(204,214,ACT_BOOK_SELECT);
        CHECK(game.book_product == recipes[SEA_SALT].did && ui_recipe_ready(&game,SEA_SALT));
        // Locate follows the cooking batch, even though its freezer is busy.
        Action locate = button_at(1058,603,pass ? ACT_FIND : ACT_BRANCH_FIND);
        if (pass) CHECK(locate.value == ICE_CREAM);
        else CHECK(city_branch(city,locate.value) == shop);
        if (!pass) {
            city_branches_step(city,SIM_HZ,false);
            CHECK(day_start(d,first,SEA_SALT) && !ui_recipe_ready(&game,SEA_SALT));
            int until_ready = shop->jobs[0].ticks;
            CHECK(city_branches_step(city,until_ready,false));
            day_production_step(d,until_ready,false);
            CHECK(!shop->jobs[0].ticks && d->kitchen.jobs[first].ticks && !ui_recipe_ready(&game,SEA_SALT));
            editor_action(&game,locate);
            CHECK(game.panel == NO_PANEL && game.house_selected == shop->id);
            CHECK(branch_collect(city,shop->id,0));
        } else {
            editor_action(&game,locate);
            CHECK(game.panel == NO_PANEL && game.find_index == day_lot_index(d,ICE_CREAM_LOT));
        }
    }
    CHECK(city_branches_step(city,city_second(city,FREEZER)->jobs[0].ticks,false));
    for (int n = 2; n < last; ++n)
        CHECK(branch_collect(city,city_numbered(city,FREEZER,n)->id,0));
    CHECK(day_production_step(d,SIM_HZ,false) && city_original_collect(city,d,first));
}

static void numbered_links(const CityBranch *shop, int food)
{
    const CityBranch *prior = city_numbered(game.city,shop->station,shop->number-1);
    int index = (int)(shop-city_branch(game.city,0));
    int old = (int)(prior-city_branch(game.city,0));
    int seconds;
    Action next = ui_producer_target(&game,food,&seconds);
    CHECK(seconds == 0 && next.type == ACT_BRANCH_FIND && next.value == index);
    editor_action(&game,(Action){ACT_PANTRY,0});
    press(258,580,ACT_RECIPES);
    editor_action(&game,(Action){ACT_BOOK_SELECT,recipes[food].did});
    if (food == APPLE_JUICE) {
        press(875,330,ACT_BOOK_LINK);
        CHECK(game.book_product == recipes[APPLE].did);
        editor_action(&game,next); // A link from the drink cannot locate the press on the fruit page.
        CHECK(game.panel == RECIPES_PANEL);
        press(500,652,ACT_BOOK_BACK);
    }
    editor_action(&game,(Action){ACT_BRANCH_FIND,old});
    editor_action(&game,(Action){ACT_FIND,chain_kind(shop->station)});
    CHECK(game.panel == RECIPES_PANEL && game.book_product == recipes[food].did);
    press(1058,603,ACT_BRANCH_FIND);
    CHECK(game.panel == NO_PANEL && game.house_selected == shop->id && game.house_highlight);
    editor_action(&game,(Action){ACT_PANTRY,0});
    int items[PANTRY_ITEMS], count = pantry_items(&game.day,items), slot = 0;
    while (slot < count && items[slot] != food) ++slot;
    CHECK(count > PANTRY_CAPACITY && slot < count);
    if (slot >= PRODUCTS_PER_PAGE) {
        press(340,139,ACT_PANTRY_PAGE);
        slot -= PRODUCTS_PER_PAGE;
    }
    game.house_selected = 0;
    press(160+190*(slot%6),212+98*(slot/6),ACT_BRANCH_FIND);
    CHECK(game.panel == NO_PANEL && game.house_selected == shop->id && game.house_highlight);
    if (gift_item(food)) {
        if (!showing_gifts(&game)) press(73,544,ACT_GIFT_TRAY);
        game.house_highlight = 0;
        editor_action(&game,(Action){ACT_BRANCH_FIND,old});
        editor_action(&game,(Action){ACT_FIND,chain_kind(shop->station)});
        CHECK(!game.house_highlight && !game.find_left);
        press(72,food == BOUQUET ? 310 : 483,ACT_BRANCH_FIND);
        CHECK(game.house_highlight && game.house_selected == shop->id);
    } else if (food == KELP_SHAKE) {
        tray_reveal(&game,food);
        Vector2 p = meal_center(&game,food);
        press(p.x,p.y,ACT_MEAL);
        CHECK(game.drag_food < 0 && strstr(game.message,TextFormat("KelpShake %d",shop->number)));
        editor_action(&game,(Action){ACT_GUIDE,0});
        editor_action(&game,(Action){ACT_QUEST_PAGE,KELP_PAGE});
        press(995,475,ACT_BRANCH_FIND);
        CHECK(game.panel == NO_PANEL && game.house_selected == shop->id && game.house_highlight);
    }
}

static void numbered_orders(int last, int food, int first_y)
{
    FirstDay *d = &game.day;
    Station s = recipes[food].station;
    const CityBranch *prior = city_numbered(game.city,s,last-1), *shop = city_numbered(game.city,s,last);
    int first = job_slot(s,0), original = 0;
    while (original < game.town.count && game.town.objects[original].kind != chain_kind(s)) ++original;
    CHECK(original < game.town.count && day_start(d,first,food));
    int jelly = d->jelly;
    restaurant_select(&game,prior->id);
    Action stale = button_at(1060,first_y,ACT_START_JOB);
    Action move = button_at(326,133,ACT_BRANCH_MOVE);
    editor_action(&game,stale);
    CHECK(prior->jobs[0].food == food && shop->jobs[0].food == -1);
    Action buy = {0};
    if (s == FRUIT) buy = button_at(365,624,ACT_MARKET_BUY);
    press(632,132,ACT_UPGRADE_PANEL);
    Action boost = button_at(450,540,ACT_BOOST_5);
    Action upgrade = button_at(800,363,ACT_UPGRADE);
    press(1026,52,ACT_CLOSE);
    press(1170,106,ACT_CLOSE);
    restaurant_select(&game,shop->id);
    editor_action(&game,move);
    CHECK(game.tool == BROWSE && game.panel == PRODUCTION_PANEL);
    CHECK(available_slot(&game) == 0 && game.branch_selected == shop->id);
    if (s == GRILL) {
        button_at(300,133,ACT_BRANCH_MOVE);
        button_at(430,133,ACT_BRANCH_MOVE);
        editor_action(&game,(Action){ACT_COOKOFF,NEPTUNE});
        editor_action(&game,(Action){ACT_ALLOWANCE,PEARL});
        CHECK(game.panel == PRODUCTION_PANEL && game.branch_selected == shop->id);
    }
    if (s == FRUIT) {
        int coins = d->kitchen.coins;
        editor_action(&game,buy);
        CHECK(d->kitchen.coins == coins && !d->market.sold[0]);
        press(365,624,ACT_MARKET_BUY);
        CHECK(d->market.sold[0] == 1);
    }
    Kitchen before = d->kitchen;
    editor_action(&game,stale);
    CHECK(shop->jobs[0].food == -1 && d->kitchen.coins == before.coins);
    press(1060,first_y,ACT_START_JOB);
    CHECK(available_slot(&game) == 1 && shop->jobs[0].food == food);
    int rest = s == GRILL ? KETCHUP : s == OVEN ? TOAST : food;
    game.batch_shift = true;
    press(1060,s == GRILL ? 396 : s == OVEN ? 470 : first_y,ACT_START_ALL);
    game.batch_shift = false;
    for (int i = 1; i < shop->slots; ++i) CHECK(shop->jobs[i].food == rest);
    CHECK(d->kitchen.coins == before.coins-recipes[food].price-(shop->slots-1)*recipes[rest].price);
    for (int i = 0; i < FOOD_COUNT; ++i)
        CHECK(d->kitchen.stock[i] == before.stock[i]-recipes[food].needs[i]-(shop->slots-1)*recipes[rest].needs[i]);
    CHECK(available_slot(&game) == -1);
    press(632,132,ACT_UPGRADE_PANEL);
    editor_action(&game,boost);
    editor_action(&game,upgrade);
    CHECK(game.panel == UPGRADE_PANEL && !shop->boost && d->jelly == jelly && !d->upgrades[s]);
    Action shared = button_at(800,363,ACT_UPGRADE);
    editor_action(&game,shared);
    int ticks = day_recipe_ticks(d,food);
    CHECK(d->upgrades[s] == 1 && d->jelly == jelly-50 && d->kitchen.jobs[first].ticks == ticks);
    CHECK(prior->jobs[0].ticks == ticks && shop->jobs[0].ticks == ticks);
    press(632,132,ACT_UPGRADE_PANEL);
    editor_action(&game,shared); // The next tier has its own price.
    press(794,540,ACT_BOOST_10);
    CHECK(shop->boost == 600*SIM_HZ && !prior->boost && !d->boost[s] && d->jelly == jelly-70);
    press(1170,106,ACT_CLOSE);
    int seconds, eta = production_eta(shop->boost,ticks,false);
    Action target = ui_producer_target(&game,food,&seconds);
    CHECK(seconds == (eta+SIM_HZ-1)/SIM_HZ && target.type == ACT_BRANCH_FIND &&
          city_branch(game.city,target.value) == shop);
    game.fast = true;
    target = ui_producer_target(&game,food,&seconds);
    int fast = production_eta(shop->boost,ticks,true);
    CHECK(seconds == (fast+20*SIM_HZ-1)/(20*SIM_HZ) && target.type == ACT_BRANCH_FIND &&
          city_branch(game.city,target.value) == shop);
    game.fast = false;
    CHECK(city_branches_step(game.city,eta,false));
    day_production_step(d,eta,false);
    CHECK(prior->jobs[0].ticks && d->kitchen.jobs[first].ticks && !shop->jobs[0].ticks);
    numbered_links(shop,food);
    CHECK(city_branches_step(game.city,ticks-eta,false));
    day_production_step(d,ticks-eta,false);
    target = ui_producer_target(&game,food,&seconds);
    CHECK(!seconds && target.type == ACT_FIND && target.value == chain_kind(s));
    story_click(&game,original);
    CHECK(game.panel == PRODUCTION_PANEL && !game.branch_selected);
    if (s == GRILL) {
        button_at(300,133,ACT_COOKOFF);
        button_at(430,133,ACT_ALLOWANCE);
    }
    editor_action(&game,stale);
    if (day_slots(d,s) > 1) CHECK(d->kitchen.jobs[job_slot(s,1)].food == -1);
    press(1170,106,ACT_CLOSE);
    restaurant_select(&game,prior->id);
    game.batch_shift = true;
    Action collect = button_at(230+468/prior->slots,202,ACT_COLLECT_ALL);
    press(1170,106,ACT_CLOSE);
    restaurant_select(&game,shop->id);
    editor_action(&game,collect);
    CHECK(shop->jobs[0].food == food && prior->jobs[0].food == food);
    int stock = d->kitchen.stock[food], other = d->kitchen.stock[rest], xp = d->kitchen.xp;
    press(230+468/shop->slots,202,ACT_COLLECT_ALL);
    game.batch_shift = false;
    for (int i = 0; i < shop->slots; ++i) CHECK(shop->jobs[i].food == -1);
    CHECK(d->kitchen.jobs[first].food == food && prior->jobs[0].food == food);
    CHECK(d->kitchen.stock[food] == stock+recipes[food].yield*(rest == food ? shop->slots : 1));
    if (rest != food) CHECK(d->kitchen.stock[rest] == other+recipes[rest].yield*(shop->slots-1));
    CHECK(d->kitchen.xp == xp+recipes[food].xp+(shop->slots-1)*recipes[rest].xp);
    press(1170,106,ACT_CLOSE);
    CHECK(day_valid(d) && city_branches_valid(game.city,&game.town));
}

static void numbered_full_pantry(int last)
{
    Kitchen *k = &game.day.kitchen;
    const CityBranch *prior = city_numbered(game.city,GRILL,last-1), *shop = city_numbered(game.city,GRILL,last);
    int limit = city_stock_limit(game.city,&game.day,PATTY), xp = k->xp;
    k->stock[PATTY] = limit;
    restaurant_select(&game,shop->id);
    game.batch_shift = true;
    press(1060,325,ACT_START_ALL);
    game.batch_shift = false;
    CHECK(city_branches_step(game.city,day_recipe_ticks(&game.day,PATTY),false));
    press(464,202,ACT_COLLECT);
    CHECK(game.panel == FULL_PANEL && game.full_return == PRODUCTION_PANEL);
    Action discard = button_at(837,604,ACT_DISCARD_BATCH);
    // Both shops and the original have a Patty in the first slot.
    game.branch_selected = prior->id;
    editor_action(&game,discard);
    press(837,604,ACT_BLOCK);
    CHECK(prior->jobs[0].food == PATTY && shop->jobs[0].food == PATTY);
    game.branch_selected = shop->id;
    editor_action(&game,discard);
    CHECK(game.panel == PRODUCTION_PANEL && shop->jobs[0].food < 0 && k->xp == xp);
    press(1170,106,ACT_CLOSE);
    story_click(&game,day_lot_index(&game.day,BAKERY_LOT));
    press(1170,106,ACT_CLOSE);
    int index = (int)(shop-city_branch(game.city,0));
    editor_action(&game,(Action){ACT_BRANCH_PICKUP,index*BRANCH_JOB_COUNT+1});
    CHECK(game.panel == FULL_PANEL && game.full_return == NO_PANEL && game.branch_selected == shop->id);
    editor_action(&game,discard); // Same shop and item, different slot.
    CHECK(shop->jobs[1].food == PATTY);
    --k->stock[PATTY];
    press(750,430,ACT_COLLECT);
    CHECK(game.panel == NO_PANEL && !game.branch_selected && shop->jobs[1].food < 0);
    CHECK(k->stock[PATTY] == limit && k->xp == xp+recipes[PATTY].xp);
    CHECK(k->jobs[job_slot(GRILL,0)].food == PATTY && prior->jobs[0].food == PATTY);
}

static void numbered_counters(int last)
{
    City *city = game.city;
    const int meals[] = {BURGER,KELP_SHAKE,TOAST,APPLE_JUICE,SEA_SALT};
    for (int i = 0; i < 5; ++i) {
        int food = meals[i], index = 5*(last-1)+1+i;
        Station s = recipes[food].station;
        const CityBranch *b = city_numbered(city,s,last);
        const CityBranch *prior = city_numbered(city,s,last-1);
        if (food != KELP_SHAKE) game.day.kitchen.stock[food] = 20;
        restaurant_select(&game,b->id);
        CHECK(selected_counter(&game) == index && counter_location(city,index) == b->id);
        editor_action(&game,(Action){ACT_COUNTER,counter_index(s,last-1)});
        CHECK(game.panel == PRODUCTION_PANEL);
        press(1114,35,ACT_COUNTER);
        CHECK(game.counter.index == index && game.counter.location == b->id);
        stock_portion(index,food,257);
        CHECK(!counter_count(city,counter_index(s,1),food) && !counter_count(city,counter_index(s,last-1),food));
        press(1067,257,ACT_COUNTER_WITHDRAW);
        Action confirm = button_at(732,543,ACT_COUNTER_CONFIRM);
        game.branch_selected = prior->id;
        editor_action(&game,confirm);
        CHECK(!counter_review_current(&game) && counter_count(city,index,food) == 1);
        game.branch_selected = b->id;
        editor_action(&game,confirm);
        CHECK(!counter_count(city,index,food));
        editor_action(&game,(Action){ACT_CLOSE,0});
        CHECK(game.panel == PRODUCTION_PANEL && game.branch_selected == b->id);
        press(1170,106,ACT_CLOSE);
    }
    CHECK(counters_valid(city) && !counter_held(city,-1));
}

static void numbered_production(int last)
{
    numbered_town(last);
    FirstDay *d = &game.day;
    if (last >= 6) {
        // Sixth and seventh gift shops return to their own address from the same full grid.
        for (int i = 0; i < 35; ++i)
            CHECK(city_begin_build(game.city,d,&game.town,(Object){FLOWER_POT,-6+i%6,10+i/6},0));
        CHECK(day_slots(d,POTS) == 36 && city_sync_story(game.city,&game.town));
        reload_expansion(last == 6 ? "BBCT" : "BBCU");
        CHECK(day_slots(d,POTS) == 36 && city_branch_count(game.city) == (size_t)8*(last-1));
    }
    d->kitchen.stock[APPLE] = 16;
    d->kitchen.stock[FOOD_KELP] = 16;
    d->kitchen.stock[SEA_FLOWER] = 28;
    d->kitchen.stock[CUP_CORAL] = 8;
    d->wishes[DAVE].served = 3;
    d->shakes_made = d->shakes_served = 2;
    d->kelp_furry = d->kelp_recovered = 1;
    GiftOrder gifts[2];
    memcpy(gifts,d->gifts,sizeof gifts);
    freezer_readiness(last);
    numbered_slot(FREEZER,last);
    numbered_slot(FLORIST,last);
    numbered_slot(PERFUMERY,last);
    numbered_orders(last,PATTY,325);
    numbered_orders(last,BUN,360);
    numbered_orders(last,APPLE_JUICE,325);
    numbered_orders(last,APPLE,325);
    numbered_orders(last,SEA_SALT,339);
    numbered_orders(last,KELP_SHAKE,360);
    numbered_orders(last,BOUQUET,360);
    numbered_orders(last,CAPSIZE,360);
    numbered_full_pantry(last);
    numbered_counters(last);
    CHECK(!memcmp(gifts,d->gifts,sizeof gifts) && d->shakes_made == 4 && !d->kelp_reward);
    CHECK(d->stash_done == 1 && d->work_done[NEPTUNE] == 1 && city_served(game.city) == chain_goal(GRILL,last).meals);
    CHECK(day_valid(d) && city_branches_valid(game.city,&game.town));
    city_free(game.city);
    game.city = NULL;
}

int main(void)
{
    middle();
    shops();
    finale();
    housing_preview();
    check_house_actions();
    second_grill();
    second_shake();
    second_market_and_bakery();
    finish_quotes();
    second_juice_and_ice(true);
    second_juice_and_ice(false);
    original_gift_cards();
    gift_cards(false);
    gift_cards(true);
    first_pot_at_second_shop();
    second_gift_shops();
    full_city_pots(12);
    full_city_pots(18);
    full_city_pots(24);
    full_city_pots(30);
    full_city_pots(36);
    full_city_pots(42);
    full_city_pots(48);
    city_garden();
    full_city_garden();
    paged_garden();
    third_garden_page(60);
    third_garden_page(72);
    fourth_garden_page(84);
    fourth_garden_page(96);
    full_city_orchard(12);
    full_city_orchard(18);
    full_city_orchard(24);
    full_city_orchard(30);
    full_city_orchard(36);
    full_city_orchard(42);
    full_city_orchard(48);
    counter_controls();
    shop_counters();
    numbered_production(3);
    numbered_production(6);
    numbered_production(7);
    feed_civilian();
    visiting_and_expired();
    shared_meal();
    rent_under_wish();
    return 0;
}
