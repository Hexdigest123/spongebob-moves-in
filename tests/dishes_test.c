/* HEX-786, HEX-160: go from the Toast lessons to the actual kitchen, book,
 * counter and tray buttons. The save combinations live in dish_save_test.c. */
#include "dish_town.h"
#include "core/dishes.h"
#include "core/outfits.h"
#include "core/preferences.h"
#include "core/selling.h"
#include "editor.h"
#include "ui/widgets.h"

static Game game;
static Art art;

static void setup(FirstDay d)
{
    game_init(&game);
    game.mode = STORY;
    game.day = d;
    story_camera(&game.camera);
    CHECK(day_valid(&d) && day_town(&d,&game.town));
    story_neighbors(&game);
}

static void give(FirstDay *d, int who)
{
    Wish *w = &d->wishes[who];
    w->wait = 0;
    if (!d->kitchen.stock[w->food]) d->kitchen.stock[w->food] = 1;
    CHECK(day_deliver(d,who,w->served,NULL) && day_valid(d));
}

static void drag(int who, int food)
{
    FirstDay *d = &game.day;
    CHECK(day_hungry(d,who) && d->wishes[who].food == food);
    d->kitchen.stock[food] = 1;
    tray_reveal(&game,food);
    game.pointer = meal_center(&game,food);
    Action button = menus(&game,&art,false);
    CHECK(button.type == ACT_MEAL && button.value == food);
    editor_action(&game,button);
    CHECK(game.drag_food == food);
    story_drop(&game,who);
    CHECK(!d->kitchen.stock[food] && game.meals[who].food == food && game.meals[who].left == MEAL_TICKS);
    CHECK(game.cue == (recipe_drink(food) ? CUE_DRINK : CUE_FEED) && day_valid(d));
}

static void lessons(void)
{
    FirstDay d = dish_town();
    d.learned[0] = d.learned[1] = d.croutons_made = 0;
    CHECK(day_lesson(&d,KRABS) == CROUTONS && day_lesson(&d,PATRICK) < 0);
    d.learned[0] = recipes[CROUTONS].did;
    CHECK(day_lesson(&d,SPONGEBOB) < 0);
    d.croutons_made = 1;
    CHECK(day_lesson(&d,SPONGEBOB) == SEA_SIR_SALAD && day_lesson(&d,KRABS) < 0);
    d.learned[1] = recipes[SEA_SIR_SALAD].did;
    CHECK(!d.dishes && day_valid(&d));
    const struct { int who, food; } order[] = {
        {SQUIDWARD,TOMATO_BISQUE}, {PATRICK,VEGGIE_PATTY}, {PATRICK,WANNANANA},
        {KRABS,DUTCHMANS_DOUBLE}, {DAVE,CRYING_JOHNNY}, {SPONGEBOB,KETCHUP_KABOBS},
        {SQUIDWARD,BRUSCHETTA}, {LARRY,SEAWEED_SALAD}, {PATRICK,LEMON_GELATO}, {PLANKTON,KRABBY_KLONE}
    };
    for (size_t i = 0; i < sizeof order/sizeof *order; ++i) {
        int who = order[i].who, food = order[i].food;
        Wish *w = &d.wishes[who];
        CHECK(dish_teacher(food) == who && day_lesson(&d,who) == food && !day_recipe(&d,food));
        if (w->food != TOAST) give(&d,who);
        CHECK(w->food == TOAST);
        w->wait = 0;
        d.wish_age[who] = WISH_TICKS-1;
        CHECK(day_wish_step(&d,1) == resident_bit(who) && w->food != TOAST && !day_recipe(&d,food));
        give(&d,who);
        CHECK(w->food == TOAST);
        // Leave with the next lesson waiting, including Patrick's second and third.
        uint8_t data[DAY_SAVE_BYTES];
        size_t bytes = day_encode(&d,data);
        int wait = w->wait;
        CHECK(bytes && day_decode(&d,data,bytes));
        CHECK(w->wait == wait && w->food == TOAST && day_lesson(&d,who) == food);
        w->wait = 0;
        for (unsigned seed = 1; seed <= 64; ++seed) {
            FirstDay trial = d;
            trial.random = seed;
            give(&trial,who);
            CHECK(trial.wishes[who].food != TOAST && day_recipe(&trial,food));
        }
        setup(d);
        drag(who,TOAST);
        CHECK(game.discovery == food && game.discovery_ticks == 5*SIM_HZ);
        bytes = day_encode(&game.day,data);
        CHECK(bytes && day_decode(&d,data,bytes) && w->food != TOAST);
        CHECK(day_learned(&d,recipes[food].did) && day_recipe(&d,food));
    }
    for (int who = 0; who < RESIDENT_COUNT; ++who) CHECK(day_lesson(&d,who) < 0);
    CHECK(dish_secret(&d,SAILORS_SURPRISE) && dish_teacher(SAILORS_SURPRISE) < 0);
}

// Two neighbors can teach within five seconds. Keep both announcements and
// return the interrupted outfit to the board before announcing the next one.
static void announcements(void)
{
    setup(dish_town());
    FirstDay *d = &game.day;
    story_outfits(&game);
    CHECK(game.new_outfit == OUTFIT_ABRASIVE+1 && game.discovery_ticks);
    CHECK(outfit_earn(d,OUTFIT_TREE));
    d->wishes[PATRICK].food = d->wishes[PLANKTON].food = TOAST;
    drag(PATRICK,TOAST);
    CHECK(!game.new_outfit && game.discovery == VEGGIE_PATTY);
    game.discovery_ticks = 1;
    drag(PLANKTON,TOAST);
    CHECK(day_recipe(d,KRABBY_KLONE) && day_recipe(d,VEGGIE_PATTY));
    story_outfits(&game);
    CHECK(!game.new_outfit && game.discovery == VEGGIE_PATTY && game.discovery_ticks == 1);
    game.discovery_ticks = 0;
    story_outfits(&game);
    CHECK(!game.new_outfit && game.discovery == KRABBY_KLONE && game.discovery_ticks == 5*SIM_HZ);
    for (int i = 0; i < 2; ++i) {
        game.discovery_ticks = 0;
        story_outfits(&game);
        CHECK(game.new_outfit == (i ? OUTFIT_TREE : OUTFIT_ABRASIVE)+1 && game.discovery_ticks == 5*SIM_HZ);
    }
    game.discovery_ticks = 0;
    story_outfits(&game);
    CHECK(!game.discovery_ticks && game.outfits_seen == d->outfits);
}

// Patrick's next dish becomes possible with bananas. A level gained from
// serving ordinary Toast must not teach the recipe retroactively.
static void level_up(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    d.sectors = 0xffff;
    d.kitchen.coins = 50000;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&t,(Object){BAKERY,20,9}) && day_clear(&d,(Cell){26,9},0));
    const int sites[] = {MOAI,ROCK_HOME,NET_STORE,MARKET,JUICE_BAR};
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) put(&d,sites[i]);
    d.learned[0] = recipes[CROUTONS].did;
    d.learned[1] = recipes[SEA_SIR_SALAD].did;
    d.croutons_made = d.wishes[KRABS].served = d.wishes[SPONGEBOB].served = 1;
    d.kitchen.xp = 1874;
    CHECK(dish_learn(&d,VEGGIE_PATTY) && !dish_learn(&d,WANNANANA));
    d.wishes[PATRICK] = (Wish){TOAST,0,1};
    setup(d);
    CHECK(day_lesson(&game.day,PATRICK) < 0);
    drag(PATRICK,TOAST);
    d = game.day;
    CHECK(town_level(d.kitchen.xp).number == 8 && !game.discovery_ticks && !day_recipe(&d,WANNANANA));
    CHECK(day_lesson(&d,PATRICK) == WANNANANA && d.wishes[PATRICK].food != TOAST);
    give(&d,PATRICK);
    CHECK(d.wishes[PATRICK].food == TOAST);
    give(&d,PATRICK);
    CHECK(day_recipe(&d,WANNANANA));

    put(&d,CHUM_BUCKET);
    CHECK(day_present(&d,PLANKTON) && day_lesson(&d,PLANKTON) < 0 && !dish_learn(&d,KRABBY_KLONE));
    put(&d,CHUMINATOR);
    CHECK(day_lesson(&d,PLANKTON) == KRABBY_KLONE && day_valid(&d));
}

// Reopen after each course. Only the production clock speeds up.
static void next_course(FirstDay *d, int who, bool fast)
{
    uint8_t bytes[DAY_SAVE_BYTES];
    Wish w = d->wishes[who];
    int window = d->shake_window[who];
    size_t n = day_encode(d,bytes);
    CHECK(n && day_decode(d,bytes,n));
    CHECK(w.wait && d->wishes[who].food == w.food && d->wishes[who].wait == w.wait &&
          d->shake_window[who] == window);
    int ticks = fast ? (w.wait+19)/20 : w.wait;
    day_advance(d,ticks-1,fast);
    CHECK(!day_hungry(d,who));
    day_advance(d,1,fast);
    CHECK(day_hungry(d,who) && day_valid(d));
    if (window) CHECK(window > ticks && d->shake_window[who] == window-ticks);
}

static void best_frenemies(bool fast)
{
    FirstDay d = dish_town();
    d.kelp_furry = d.kelp_recovered = d.shakes_served = 0;
    d.kitchen.stock[KELP_SHAKE] = 2;
    d.kitchen.stock[SALAD] = d.kitchen.stock[KETCHUP_KABOBS] = 1;
    CHECK(dish_learn(&d,KETCHUP_KABOBS) && dish_learn(&d,CRYING_JOHNNY));
    d.random = 4;
    Wish *w = &d.wishes[DAVE];
    CHECK(day_valid(&d) && w->food == SALAD && day_deliver(&d,DAVE,w->served,NULL));
    next_course(&d,DAVE,fast);
    CHECK(w->food == KELP_SHAKE && day_deliver(&d,DAVE,w->served,NULL));
    CHECK(d.shake_window[DAVE] == SHAKE_WINDOW && !recipe_drink(w->food));
    CHECK(w->wait+meal_fullness(w->food)+3*SIM_HZ < SHAKE_WINDOW);
    CHECK(w->food != KETCHUP_KABOBS && meal_fullness(KETCHUP_KABOBS) == 3240*SIM_HZ);
    next_course(&d,DAVE,fast);
    ++d.kitchen.stock[w->food];
    CHECK(day_deliver(&d,DAVE,w->served,NULL));
    next_course(&d,DAVE,fast);
    CHECK(w->food == KELP_SHAKE && day_deliver(&d,DAVE,w->served,NULL));
    CHECK(d.fur_ticks[DAVE] == FUR_TICKS && !d.shake_window[DAVE] && d.shakes_served == 2);
    next_course(&d,DAVE,fast);
    day_advance(&d,FUR_TICKS,fast);
    CHECK(day_kelp_claim(&d,NULL) && !day_kelp_claim(&d,NULL) && day_valid(&d));
}

static void tasting(void)
{
    FirstDay d = dish_town();
    d.shakes_made += 2;
    d.kitchen.stock[KELP_SHAKE] = 2;
    d.wishes[PATRICK].food = KELP_SHAKE;
    d.random = 6;
    CHECK(day_valid(&d) && day_deliver(&d,PATRICK,d.wishes[PATRICK].served,NULL));
    next_course(&d,PATRICK,false);
    CHECK(d.shake_window[PATRICK] && d.wishes[PATRICK].food == TOAST && day_lesson(&d,PATRICK) < 0);
    setup(d);
    drag(PATRICK,TOAST);
    CHECK(!game.discovery_ticks && !game.pending_count && !day_recipe(&game.day,VEGGIE_PATTY));
    d = game.day;
    next_course(&d,PATRICK,false);
    CHECK(d.wishes[PATRICK].food == KELP_SHAKE && day_deliver(&d,PATRICK,d.wishes[PATRICK].served,NULL));
    CHECK(d.fur_ticks[PATRICK] && d.wishes[PATRICK].food == TOAST);
    next_course(&d,PATRICK,false);
    setup(d);
    drag(PATRICK,TOAST);
    CHECK(day_recipe(&game.day,VEGGIE_PATTY) && game.discovery == VEGGIE_PATTY && game.discovery_ticks == 5*SIM_HZ);
}

static void learn_menu(FirstDay *d)
{
    for (int food = FIRST_DISH; food <= LEMON_GELATO; ++food) CHECK(dish_learn(d,food));
}

// Both seeds pick Bisque if there's a serving to promise. Run both roll
// orders on expiry, and again with queued wishes after actual deliveries.
static void bisque(bool story_first, bool queued, int bowls, bool counter)
{
    const char *path = "bisque-test.town1";
    remove(path);
    setup(dish_town());
    FirstDay *d = &game.day;
    game.city = dish_city(d,&game.town,path);
    learn_menu(d);
    d->kitchen.stock[TOMATO_BISQUE] = bowls;
    if (counter) CHECK(counter_change(game.city,COUNTER_GRILL_2,TOMATO_BISQUE,1));
    CityHome *fred = game.city->homes;
    CHECK(fred->fish == 4097 && civilian_hungry(fred) && day_hungry(d,KRABS));
    for (int i = 0; i < 2; ++i) {
        if (story_first == (i == 0)) {
            d->random = queued ? 4 : 3;
            if (queued) drag(KRABS,BURGER);
            else {
                d->wish_age[KRABS] = WISH_TICKS-1;
                CHECK(city_story_wish_step(game.city,d,1) == resident_bit(KRABS));
            }
        } else {
            fred->wish.random = queued ? 12 : 98;
            if (queued) {
                ++d->kitchen.stock[fred->wish.food];
                CHECK(city_deliver(game.city,fred->fish,fred->wish.offer,fred->wish.food,NULL));
            } else {
                fred->wish.age = WISH_TICKS-1;
                CHECK(city_wishes_step(game.city,1,false));
            }
        }
        CHECK(city_slot_save(game.city,path) && city_slot_load(&game.city,path,160) && city_attach(game.city,d));
        fred = game.city->homes;
        if (!i) CHECK((story_first ? d->wishes[KRABS].food : fred->wish.food) == TOMATO_BISQUE);
    }
    CHECK((fred->wish.food == TOMATO_BISQUE) == (!story_first || bowls == 2));
    CHECK((d->wishes[KRABS].food == TOMATO_BISQUE) == (story_first || bowls == 2));
    CHECK(!!fred->wish.wait == queued && !!d->wishes[KRABS].wait == queued);
    CHECK(counter_held(game.city,TOMATO_BISQUE) == counter);
    if (!queued && bowls == 2) {
        uint64_t offer = fred->wish.offer;
        if (counter) {
            CHECK(counter_step(game.city) && counter_assigned(game.city,fred->fish) == COUNTER_GRILL_2);
            CHECK(counter_serve(game.city,&game.city->counters[COUNTER_GRILL_2-1][0],NULL));
        } else {
            CHECK(city_deliver(game.city,fred->fish,offer,TOMATO_BISQUE,NULL));
        }
        CHECK(!city_deliver(game.city,fred->fish,offer,TOMATO_BISQUE,NULL));
        CHECK(d->kitchen.stock[TOMATO_BISQUE] == 1 && !counter_held(game.city,TOMATO_BISQUE));
        CHECK(city_story_deliver(game.city,d,KRABS,d->wishes[KRABS].served,NULL));
        CHECK(!d->kitchen.stock[TOMATO_BISQUE]);
    }
    if (queued && bowls == 2 && !counter) {
        // A subsequent sale cannot replace either already-promised meal.
        CHECK(day_sell(d,TOMATO_BISQUE,1) && city_slot_save(game.city,path));
        CHECK(city_slot_load(&game.city,path,160) && city_attach(game.city,d));
        CHECK(game.city->homes->wish.food == TOMATO_BISQUE && d->wishes[KRABS].food == TOMATO_BISQUE);
        CHECK(civilian_reserved(d,TOMATO_BISQUE));
    }
    city_free(game.city);
    game.city = NULL;
    CHECK(!remove(path));
}

// Try both sides of each lesson independently. A held substitute is still
// deliverable after learning the recipe. Reg's Burger also covers Kelp Dog.
static void substitutes(FirstDay d)
{
    const int choices[][3] = {
        {KEVIN,SALAD,SEAWEED_SALAD}, {KEVIN,JELLY_PATTY,VEGGIE_PATTY}, {KEVIN,SEA_SALT,LEMON_GELATO},
        {REG,JELLY_PATTY,DUTCHMANS_DOUBLE}, {REG,BURGER,CRYING_JOHNNY}
    };
    for (size_t i = 0; i < sizeof choices/sizeof *choices; ++i) {
        int who = choices[i][0], prior = choices[i][1], food = choices[i][2];
        FirstDay town = d;
        town.kitchen.stock[prior] = 1;
        town.wishes[who].food = prior;
        for (int learned = 0; learned <= 1; ++learned) {
            if (learned) {
                CHECK(dish_learn(&town,food));
                town.kitchen.stock[food] = 1;
            }
            CHECK(day_recipe(&town,food) == learned);
            uint8_t bytes[DAY_SAVE_BYTES];
            size_t n = day_encode(&town,bytes);
            FirstDay back;
            CHECK(n && day_decode(&back,bytes,n) && back.wishes[who].food == prior);
            give(&back,who);
            bool old_seen = false, new_seen = false;
            for (unsigned seed = 1; seed <= 512; ++seed) {
                FirstDay trial = town;
                trial.random = seed;
                trial.wishes[who].food = TOAST;
                trial.wish_age[who] = WISH_TICKS-1;
                CHECK(day_wish_step(&trial,1) == resident_bit(who));
                old_seen |= trial.wishes[who].food == prior;
                new_seen |= trial.wishes[who].food == food;
            }
            CHECK(new_seen == learned && old_seen == (!learned || prior == BURGER));
        }
    }
}

static void wishes(void)
{
    FirstDay d = dish_town();
    add_dish_homes(&d);
    substitutes(d);
    learn_menu(&d);
    CHECK(dish_learn(&d,SAILORS_SURPRISE));
    CHECK(preference_weight(SQUILLIAM,BURGER) == 719999 && unit_accepts_food(resident_unit(SQUILLIAM),BURGER));
    CHECK(!preference_weight(MARTHA,JELLY_PATTY) && unit_accepts_food(resident_unit(MARTHA),JELLY_PATTY));
    const int patties[] = {BURGER,JELLY_PATTY,DUTCHMANS_DOUBLE,CRYING_JOHNNY,VEGGIE_PATTY,SAILORS_SURPRISE};
    for (size_t i = 0; i < sizeof patties/sizeof *patties; ++i)
        CHECK(!unit_accepts_food(resident_unit(SQUIDWARD),patties[i]));
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        int unit = resident_unit(who);
        bool chum = who == PLANKTON || is_bot(who);
        CHECK(unit_accepts_food(unit,BANANA_ICE) == (who == BILL || who == SOPHIE));
        CHECK(unit_accepts_food(unit,KRABBY_KLONE) == chum);
        CHECK(!chum || !unit_accepts_food(unit,VEGGIE_PATTY));
        CHECK(!preference_weight(who,SAILORS_SURPRISE));
        CHECK(unit_accepts_food(unit,SAILORS_SURPRISE) == (who == KRABS));
    }
    CHECK(meal_coins(KRABBY_KLONE) == 67 && meal_fullness(KRABBY_KLONE) == 2880*SIM_HZ);
    CHECK(meal_coins(BANANA_ICE) == 88 && stock_limit(BANANA_ICE,1) == 20);
    CHECK(recipes[TOMATO_BISQUE].seconds == 86400 && recipes[KRABBY_KLONE].seconds == 86400);
    CHECK(recipe_drink(WANNANANA) && !recipe_drink(LEMON_GELATO));
    // Let each eligible diner roll with an empty pantry, then with one serving.
    // A queued wish for that serving must block every subsequent roll.
    for (int food = BANANA_ICE; food <= LEMON_GELATO; ++food) {
        if (food != BANANA_ICE && !late_dish(food)) continue;
        CHECK(meal_stock_only(food) == (food != VEGGIE_PATTY));
        int first = -1;
        for (int who = 0; who < RESIDENT_COUNT; ++who) {
            if (!preference_weight(who,food)) continue;
            for (int stock = 0; stock <= 2; ++stock) {
                if (stock == 2 && first < 0) continue;
                bool seen = false;
                for (unsigned seed = 1; seed <= 512; ++seed) {
                    FirstDay trial = d;
                    trial.random = seed;
                    trial.kitchen.stock[food] = stock > 0;
                    if (stock == 2) trial.wishes[first] = (Wish){food,1,1};
                    trial.wishes[who].food = TOAST;
                    ++trial.kitchen.stock[TOAST];
                    CHECK(day_deliver(&trial,who,trial.wishes[who].served,NULL));
                    CHECK(trial.wishes[who].food != SAILORS_SURPRISE);
                    if (trial.wishes[who].food == food) seen = true;
                }
                bool blocked = stock == 2 && (meal_stock_only(food) || recipe_drink(food));
                CHECK(seen == (!blocked && (stock || !meal_stock_only(food))));
            }
            if (first < 0) first = who;
        }
        CHECK(first >= 0);
        d.wishes[first].food = food;
        setup(d);
        drag(first,food);
        d.wishes[first].food = first_meal(first);
    }
}

static void click(ActionType type, int value)
{
    for (int y = 8; y < VIEW_H; y += 14)
        for (int x = 10; x < VIEW_W; x += 32) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type != type || hit.value != value) continue;
            editor_action(&game,hit);
            return;
        }
    fprintf(stderr,"Missing button %d:%d in panel %d\n",type,value,game.panel);
    exit(EXIT_FAILURE);
}

static void visit(int kind)
{
    CHECK(game.panel == NO_PANEL);
    for (int i = 0; i < game.town.count; ++i)
        if (game.town.objects[i].kind == kind) {
            story_click(&game,i);
            CHECK(game.panel == PRODUCTION_PANEL);
            return;
        }
    CHECK(false);
}

static void locate_grill(void)
{
    const char *path = "locate-grill.town1";
    remove(path);
    setup(dish_town());
    FirstDay *d = &game.day;
    game.city = dish_city(d,&game.town,path);
    learn_menu(d);
    CityId second = city_second(game.city,GRILL)->id;
    d->wishes[DAVE].food = KETCHUP_KABOBS;
    d->kitchen.stock[KETCHUP_KABOBS] = d->kitchen.stock[BURGER] = 1;
    uint64_t pair = resident_bit(KRABS)|resident_bit(DAVE);
    CHECK(day_request_accept(d,pair,request_preview(d,pair,NULL)) && day_sell(d,KETCHUP_KABOBS,1));
    d->kitchen.stock[KETCHUP] = 12;
    CHECK(day_valid(d));
    // Neither link may act from a different page.
    Action kabobs = {ACT_FIND_RECIPE,KETCHUP_KABOBS};
    editor_action(&game,(Action){ACT_PANTRY,0});
    editor_action(&game,kabobs);
    CHECK(game.panel == PANTRY_PANEL && !game.recipe_page);
    click(ACT_CLOSE,0);
    editor_action(&game,(Action){ACT_GUIDE,0});
    click(ACT_QUEST_PAGE,1);
    editor_action(&game,kabobs);
    CHECK(game.panel == TASK_PANEL && !game.recipe_page);
    click(ACT_QUEST_PAGE,REQUEST_PAGE);
    click(ACT_FIND_RECIPE,KETCHUP_KABOBS);
    CHECK(game.find_left && game.town.objects[game.find_index].kind == KRUSTY_KRAB);
    story_click(&game,game.find_index);
    CHECK(game.panel == PRODUCTION_PANEL && game.recipe_page == 1);
    click(ACT_START_JOB,KETCHUP_KABOBS);
    click(ACT_DISH_PAGE,0);
    click(ACT_CLOSE,0);

    // With equal finishes, Pantry favors the original. Once the second
    // batch gets ahead, both links must follow it even with free slots.
    CHECK(branch_start(game.city,second,0,KETCHUP_KABOBS));
    editor_action(&game,(Action){ACT_PANTRY,0});
    click(ACT_PANTRY_PAGE,1);
    click(ACT_FIND_RECIPE,KETCHUP_KABOBS);
    CHECK(game.find_left && game.recipe_page == 1 && !game.house_highlight);
    story_click(&game,game.find_index);
    click(ACT_DISH_PAGE,0);
    click(ACT_CLOSE,0);
    editor_action(&game,(Action){ACT_GUIDE,0});
    CHECK(branch_boost(game.city,second,5));
    click(ACT_FIND_RECIPE,KETCHUP_KABOBS);
    CHECK(game.house_highlight && game.house_selected == second);
    restaurant_select(&game,game.house_selected);
    CHECK(game.panel == PRODUCTION_PANEL && game.recipe_page == 1);
    click(ACT_DISH_PAGE,0);
    click(ACT_CLOSE,0);
    CHECK(city_branches_step(game.city,day_recipe_ticks(d,KETCHUP_KABOBS),false));
    editor_action(&game,(Action){ACT_PANTRY,0});
    click(ACT_PANTRY_PAGE,1);
    click(ACT_FIND_RECIPE,KETCHUP_KABOBS);
    CHECK(game.house_highlight && game.house_selected == second);
    restaurant_select(&game,game.house_selected);
    CHECK(game.panel == PRODUCTION_PANEL && game.recipe_page == 1);
    click(ACT_START_JOB,branch_target(GRILL,2)*JOB_COUNT+KETCHUP_KABOBS);
    CHECK(city_second(game.city,GRILL)->jobs[1].food == KETCHUP_KABOBS);
    click(ACT_CLOSE,0);
    editor_action(&game,(Action){ACT_GUIDE,0});
    CHECK(branch_collect(game.city,second,0));
    editor_action(&game,kabobs);
    CHECK(game.panel == TASK_PANEL && day_valid(d));
    city_free(game.city);
    game.city = NULL;
    CHECK(!remove(path));
}

static void pages(void)
{
    setup(dish_town());
    const char *path = "dish-menu-test.town1";
    remove(path);
    FirstDay *d = &game.day;
    game.city = dish_city(d,&game.town,path);
    learn_menu(d);
    int items[PANTRY_ITEMS];
    CHECK(book_items(d,items) == FOOD_COUNT-1 && items[LEMON_GELATO] == LEMON_GELATO &&
          items[SAILORS_SURPRISE] == PAPRIKA);
    CHECK(!sale_price(d,SAILORS_SURPRISE) && meal_center(&game,SAILORS_SURPRISE).x < 0);
    editor_action(&game,(Action){ACT_PANTRY,0});
    click(ACT_RECIPES,0);
    click(ACT_BOOK_PAGE,1);
    click(ACT_BOOK_SELECT,recipes[KETCHUP_KABOBS].did);
    CHECK(game.recipe_page == 1);
    click(ACT_BOOK_PAGE,2);
    click(ACT_BOOK_SELECT,recipes[LEMON_GELATO].did);
    editor_action(&game,(Action){ACT_BOOK_SELECT,recipes[SAILORS_SURPRISE].did});
    CHECK(game.book_product == recipes[LEMON_GELATO].did);
    click(ACT_CLOSE,0);
    click(ACT_CLOSE,0);

    // The last of the fourteen grill rows starts a real job.
    CHECK(kitchen_recipes(d,GRILL,items) == 14 && items[13] == KETCHUP_KABOBS);
    d->kitchen.stock[KETCHUP] = 4;
    visit(KRUSTY_KRAB);
    CHECK(game.recipe_page == 1);
    click(ACT_DISH_PAGE,0);
    CHECK(game.recipe_page == 0);
    click(ACT_DISH_PAGE,1);
    editor_action(&game,(Action){ACT_DISH_PAGE,2});
    CHECK(game.recipe_page == 1);
    click(ACT_START_JOB,KETCHUP_KABOBS);
    CHECK(d->kitchen.jobs[job_slot(GRILL,0)].food == KETCHUP_KABOBS);
    CHECK(day_production_step(d,1800*SIM_HZ,false));
    click(ACT_COLLECT,job_slot(GRILL,0));
    CHECK(d->kitchen.stock[KETCHUP_KABOBS] == 1);
    click(ACT_COUNTER,COUNTER_GRILL);
    CHECK(game.panel == COUNTER_PANEL && !game.counter_page);
    click(ACT_DISH_PAGE,1);
    CHECK(game.counter_page == 1);
    click(ACT_COUNTER_STOCK,KETCHUP_KABOBS);
    click(ACT_COUNTER_CONFIRM,game.counter.serial);
    CHECK(counter_held(game.city,KETCHUP_KABOBS) == 1 && game.counter_page == 1);
    click(ACT_COUNTER_WITHDRAW,KETCHUP_KABOBS);
    click(ACT_COUNTER_CONFIRM,game.counter.serial);
    CHECK(d->kitchen.stock[KETCHUP_KABOBS] == 1 && !counter_held(game.city,KETCHUP_KABOBS));
    click(ACT_CLOSE,0);
    click(ACT_CLOSE,0);
    visit(JUICE_BAR);
    CHECK(kitchen_recipes(d,JUICER,items) == 7 && items[6] == WANNANANA);
    click(ACT_COUNTER,COUNTER_JUICE);
    click(ACT_DISH_PAGE,1);
    CHECK(game.counter_page == 1 && counter_dishes(d,COUNTER_JUICE,items) == 7);
    click(ACT_CLOSE,0);
    click(ACT_CLOSE,0);

    // The last pantry page also works in Sell mode, before revealing the navy recipe.
    d->kitchen.stock[LEMON_GELATO] = 2;
    int coins = d->kitchen.coins;
    editor_action(&game,(Action){ACT_PANTRY,0});
    click(ACT_PANTRY_PAGE,1);
    click(ACT_PANTRY_PAGE,2);
    click(ACT_SELL_MODE,0);
    click(ACT_SALE_OPEN,LEMON_GELATO);
    click(ACT_SALE_CONFIRM,0);
    CHECK(d->kitchen.coins == coins+18 && d->kitchen.stock[LEMON_GELATO] == 1);
    CHECK(game.pantry_page == 2 && game.panel == PANTRY_PANEL);
    click(ACT_CLOSE,0);

    // Only the explicit navy lesson can reveal the last recipe. No civilian
    // counter, ordinary wish or festival can request it, even with stock.
    CHECK(outfit_earn(d,OUTFIT_NAVY) && outfit_wear(d,KRABS,OUTFIT_NAVY));
    CHECK(dish_secret(d,SAILORS_SURPRISE) && dish_learn(d,SAILORS_SURPRISE));
    CHECK(!dish_secret(d,SAILORS_SURPRISE) && book_items(d,items) == FOOD_COUNT);
    CHECK(kitchen_recipes(d,GRILL,items) == 15 && items[14] == SAILORS_SURPRISE);
    CHECK(!counter_accepts(d,COUNTER_GRILL,SAILORS_SURPRISE) && !civilian_food(d,SAILORS_SURPRISE));
    d->kitchen.stock[SAILORS_SURPRISE] = 1;
    CHECK(!(civilian_menu(game.city,NULL) >> SAILORS_SURPRISE & 1));
    visit(KRUSTY_KRAB);
    click(ACT_DISH_PAGE,2);
    CHECK(game.recipe_page == 2);
    click(ACT_CLOSE,0);
    editor_action(&game,(Action){ACT_PANTRY,0});
    click(ACT_RECIPES,0);
    click(ACT_BOOK_PAGE,1);
    click(ACT_BOOK_PAGE,2);
    click(ACT_BOOK_SELECT,recipes[SAILORS_SURPRISE].did);
    click(ACT_BOOK_LINK,recipes[BURGER].did);
    CHECK(!game.book_page && !game.recipe_page);
    click(ACT_BOOK_BACK,0);
    CHECK(game.book_page == 2 && game.recipe_page == 2);
    city_free(game.city);
    game.city = NULL;
    CHECK(!remove(path));
}

int main(void)
{
    lessons();
    announcements();
    level_up();
    best_frenemies(false);
    best_frenemies(true);
    tasting();
    for (int first = 0; first < 2; ++first)
        for (int queued = 0; queued < 2; ++queued) {
            bisque(first,queued,1,false);
            bisque(first,queued,2,false);
            bisque(first,queued,2,true);
        }
    wishes();
    locate_grill();
    pages();
    return 0;
}
