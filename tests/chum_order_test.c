/* HEX-788: make the ingredients, collect fresh batches and serve the Bucket's diners. */
#include "dish_town.h"
#include "core/demand.h"
#include "core/dishes.h"
#include "core/elapsed.h"
#include "core/preferences.h"
#include "core/selling.h"
#include "editor.h"
#include "ui/widgets.h"

#include <limits.h>
#include <string.h>

static Game game;
static Art art;

static void reload(FirstDay *d)
{
    uint8_t bytes[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    FirstDay loaded;
    size_t n = day_encode(d,bytes);
    CHECK(n && day_decode(&loaded,bytes,n));
    CHECK(day_encode(&loaded,again) == n && !memcmp(bytes,again,n));
    CHECK(!memcmp(&d->kitchen,&loaded.kitchen,sizeof d->kitchen));
    CHECK(!memcmp(d->wishes,loaded.wishes,sizeof d->wishes));
    CHECK(!memcmp(&d->market,&loaded.market,sizeof d->market));
    *d = loaded;
}

static void unlocks(void)
{
    FirstDay d;
    Town town;
    day_init(&d);
    d.sectors = 0xffff;
    d.kitchen.coins = 50000;
    CHECK(day_town(&d,&town) && day_build(&d,&town,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&town,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&town,(Object){BAKERY,20,9}) && day_clear(&d,(Cell){26,9},0));
    put(&d,MOAI);
    put(&d,ROCK_HOME);
    put(&d,NET_STORE);
    put(&d,CHUM_BUCKET);
    for (int i = PAPRIKA; i <= CHUM_FRIES; ++i) {
        CHECK(!day_recipe(&d,i) && !dish_learn(&d,i) && !sale_price(&d,i));
        d.kitchen.stock[i] = 1;
        CHECK(!day_valid(&d));
        d.kitchen.stock[i] = 0;
    }
    put(&d,CHUMINATOR);
    CHECK(day_recipe(&d,CHUM_SLURRY) && day_recipe(&d,CHUM_GREASE) && day_recipe(&d,CHUM_SHAKE));
    CHECK(!day_recipe(&d,CHUM_FRIES) && !day_recipe(&d,PAPRIKA));
    d.kitchen.xp = 2325;
    CHECK(day_recipe(&d,POTATO) && !day_recipe(&d,CHUM_FRIES));
    d.kitchen.xp = 2000;
    put(&d,MARKET);
    CHECK(day_recipe(&d,PAPRIKA) && !day_recipe(&d,POTATO) && !day_recipe(&d,CHUM_FRIES));
    d.kitchen.xp = 2325;
    CHECK(day_recipe(&d,CHUM_FRIES) && day_slots(&d,CHUM_GRILL) == 3);
    CHECK(!day_recipe(&d,CROUTONS) && !day_recipe(&d,KELP_FRIES) && !day_recipe(&d,KELP_SHAKE));
    CHECK(!day_recipe(&d,APPLE_JUICE));
    // A pickup crossing a level must also fit the level reward. Until it
    // does, the finished job stays on the mill and grants no portion or XP.
    FirstDay blocked = d;
    CHECK(day_start(&blocked,34,CHUM_GREASE));
    blocked.kitchen.xp = 2924;
    blocked.kitchen.coins = INT_MAX;
    CHECK(day_production_step(&blocked,14400*SIM_HZ,false));
    FirstDay ready = blocked;
    CHECK(!day_collect(&blocked,34) && !memcmp(&blocked,&ready,sizeof ready));
    reload(&blocked);
    blocked.kitchen.coins -= 250;
    CHECK(day_collect(&blocked,34) && !day_collect(&blocked,34));
    CHECK(blocked.kitchen.coins == INT_MAX && blocked.kitchen.xp == 2928 && blocked.kitchen.stock[CHUM_GREASE] == 1);
    // Neither new dish completes Plankton's Burger objective or needs a Toast lesson.
    d.kitchen.stock[CHUM_SHAKE] = d.kitchen.stock[CHUM_FRIES] = 1;
    d.wishes[PLANKTON] = (Wish){CHUM_FRIES,0,0};
    CHECK(day_deliver(&d,PLANKTON,0,NULL) && !d.chum_made && !d.chum_served);
    CHECK(d.wishes[PLANKTON].wait > day_wish_wait_limit(&d,PAPRIKA));
    CHECK(d.wishes[PLANKTON].food == CHUM_SHAKE);
    reload(&d);
    d.wishes[PLANKTON].food = TOAST;
    CHECK(day_sell(&d,CHUM_SHAKE,1));
    reload(&d); // Only the Fries wait still needs CHUM.
    d.wishes[PLANKTON].wait = 0;
    d.kitchen.stock[CHUM_SHAKE] = d.kitchen.stock[CHUM_FRIES] = 1;
    d.chum_made = d.kitchen.stock[CHUM_BURGER] = 1;
    CHECK(day_wish_step(&d,WISH_TICKS) & (1u<<PLANKTON));
    CHECK(d.wishes[PLANKTON].food == CHUM_BURGER && day_deliver(&d,PLANKTON,1,NULL));
    CHECK(d.chum_served && day_valid(&d));
}

static void recipes_and_limits(void)
{
    const struct { int food, did, seconds, xp, cost, sell, serve; Station station; } rows[] = {
        {PAPRIKA,9007,30,1,10,3,0,FRUIT},
        {CHUM_SLURRY,9502,7200,2,30,6,0,CHUM_MILL},
        {CHUM_GREASE,9503,14400,4,25,5,0,CHUM_MILL},
        {CHUM_SHAKE,9504,3600,1,0,12,60,CHUM_GRILL},
        {CHUM_FRIES,9506,14400,4,0,21,106,CHUM_GRILL}
    };
    for (int i = 0; i < 5; ++i) {
        FirstDay d = dish_town();
        int food = rows[i].food, slot = job_slot(rows[i].station,0);
        const Recipe *r = &recipes[food];
        CHECK(food == 51+i && r->did == rows[i].did && r->station == rows[i].station);
        CHECK(r->price == rows[i].cost && r->xp == rows[i].xp && r->seconds == rows[i].seconds && r->yield == 1);
        CHECK(sale_price(&d,food) == rows[i].sell && meal_coins(food) == rows[i].serve);
        CHECK(wish_food(food) == !!rows[i].serve && recipe_drink(food) == (food == CHUM_SHAKE));
        CHECK(!dish_learn(&d,food) && !dish_secret(&d,food));
        for (int j = 0; j < FOOD_COUNT; ++j) {
            int amount = food == CHUM_SHAKE ? j == CHUM_SLURRY :
                         food == CHUM_FRIES ? 2*(j == POTATO)+(j == CHUM_GREASE)+(j == PAPRIKA) : 0;
            CHECK(r->needs[j] == amount);
            d.kitchen.stock[j] = amount;
        }
        for (int j = 0; j < FOOD_COUNT; ++j) {
            if (!r->needs[j]) continue;
            --d.kitchen.stock[j];
            FirstDay before = d;
            CHECK(!day_start(&d,slot,food) && !memcmp(&before,&d,sizeof d));
            ++d.kitchen.stock[j];
        }
        if (r->price) {
            d.kitchen.coins = r->price-1;
            CHECK(!day_start(&d,slot,food) && d.kitchen.coins == r->price-1);
        }
        d.kitchen.coins = r->price;
        CHECK(day_start(&d,slot,food) && !d.kitchen.coins && !day_collect(&d,slot));
        for (int j = 0; j < FOOD_COUNT; ++j) CHECK(!d.kitchen.stock[j]);
        int limit = day_stock_limit(&d,food);
        CHECK(limit == (food == PAPRIKA ? 25 : food < CHUM_SHAKE ? 20 : 15));
        d.kitchen.stock[food] = limit+1;
        reload(&d);
        CHECK(day_production_step(&d,r->seconds*SIM_HZ,false));
        int xp = d.kitchen.xp;
        CHECK(!day_collect(&d,slot) && d.kitchen.xp == xp);
        FirstDay discard = d;
        CHECK(day_discard(&discard,slot,food) && discard.kitchen.xp == xp);
        CHECK(day_sell(&d,food,1) && !day_collect(&d,slot) && day_sell(&d,food,1));
        CHECK(d.kitchen.coins == 2*rows[i].sell);
        d.kitchen.xp = INT_MAX;
        FirstDay before = d;
        CHECK(!day_collect(&d,slot) && !memcmp(&before,&d,sizeof d));
        d.kitchen.xp = xp;
        CHECK(day_collect(&d,slot) && !day_collect(&d,slot));
        CHECK(d.kitchen.stock[food] == limit && d.kitchen.xp == xp+r->xp);
        reload(&d);
    }
}

static void click(ActionType type, int value)
{
    for (int y = 8; y < VIEW_H; y += 12)
        for (int x = 10; x < VIEW_W; x += 28) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type != type || hit.value != value) continue;
            editor_action(&game,hit);
            return;
        }
    fprintf(stderr,"Missing action %d:%d in panel %d\n",type,value,game.panel);
    exit(EXIT_FAILURE);
}

static FirstDay *setup(void)
{
    game_init(&game);
    game.mode = STORY;
    game.day = dish_town();
    story_camera(&game.camera);
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    return &game.day;
}

static void open_shop(int lot)
{
    game.panel = NO_PANEL;
    story_click(&game,day_lot_index(&game.day,lot));
    CHECK(game.panel == PRODUCTION_PANEL);
}

static void pickup(int slot)
{
    game.batch_shift = true;
    click(ACT_COLLECT_ALL,slot);
    game.batch_shift = false;
}

static void bulk(int rate)
{
    FirstDay *d = setup();
    Kitchen *k = &d->kitchen;
    d->saved_at = 1800000000LL*SIM_HZ;
    d->saved_fast = rate == 20;
    CHECK(dish_learn(d,KRABBY_KLONE));
    int coins = k->coins, xp = k->xp;
    open_shop(MARKET_LOT);
    click(ACT_START_JOB,PAPRIKA);
    CHECK(game.cue == CUE_PREP);
    CHECK(day_start(d,0,POTATO));
    open_shop(CHUMINATOR_LOT);
    click(ACT_START_JOB,CHUM_SLURRY);
    CHECK(game.cue == CUE_PREP);
    click(ACT_START_JOB,CHUM_GREASE);
    CHECK(game.cue == CUE_PREP);
    CHECK(k->coins == coins-83);
    reload(d);
    day_elapsed(d,d->saved_at+14400*SIM_HZ/rate-1);
    CHECK(k->jobs[35].ticks == rate && !day_collect(d,35) && !k->stock[CHUM_SLURRY]);
    day_elapsed(d,d->saved_at+1);
    reload(d);
    CHECK(k->xp == xp && day_collect(d,0) && day_collect(d,25));
    pickup(34);
    CHECK(game.cue == CUE_COLLECT);
    CHECK(k->xp == xp+11 && k->stock[CHUM_SLURRY] == 1 && k->stock[CHUM_GREASE] == 1);
    k->stock[CHUM_PATTY] = k->stock[BUN] = 1;
    open_shop(CHUM_LOT);
    click(ACT_START_JOB,CHUM_BURGER);
    CHECK(game.cue == CUE_BAKE);
    click(ACT_START_JOB,CHUM_SHAKE);
    CHECK(game.cue == CUE_PREP);
    click(ACT_START_JOB,CHUM_FRIES);
    CHECK(game.cue == CUE_PREP);
    CHECK(!k->stock[PAPRIKA] && !k->stock[POTATO] && !k->stock[CHUM_GREASE] && !k->stock[CHUM_SLURRY]);
    CHECK(k->jobs[36].food == CHUM_BURGER && k->jobs[37].food == CHUM_SHAKE && k->jobs[41].food == CHUM_FRIES);
    CHECK(day_start(d,34,CHUM_SLURRY));
    reload(d);
    day_elapsed(d,d->saved_at+14400*SIM_HZ/rate);
    reload(d);
    CHECK(k->xp == xp+11 && !k->stock[CHUM_FRIES] && !k->stock[CHUM_SHAKE]);
    k->stock[CHUM_SHAKE] = day_stock_limit(d,CHUM_SHAKE);
    pickup(37);
    CHECK(k->xp == xp+17 && k->stock[CHUM_FRIES] == 1 && k->stock[CHUM_BURGER] == 1);
    CHECK(k->jobs[37].food == CHUM_SHAKE && k->jobs[34].food == CHUM_SLURRY);
    CHECK(day_sell(d,CHUM_SHAKE,k->stock[CHUM_SHAKE]));
    click(ACT_COLLECT,37);
    CHECK(game.cue == CUE_COLLECT);
    CHECK(k->xp == xp+18 && k->stock[CHUM_SHAKE] == 1 && !day_collect(d,37));
    reload(d);
    // Ten further pickups, including a shift batch of three. Opening a ready town adds none.
    k->stock[CHUM_SLURRY] = 10;
    for (int n = 0; n < 10; n += 3) {
        game.batch_shift = true;
        click(ACT_START_ALL,CHUM_SHAKE);
        game.batch_shift = false;
        day_elapsed(d,d->saved_at+3600*SIM_HZ/rate);
        reload(d);
        CHECK(k->stock[CHUM_SHAKE] == n+1);
        pickup(36);
    }
    CHECK(!k->stock[CHUM_SLURRY] && k->stock[CHUM_SHAKE] == 11 && k->xp == xp+28);
    CHECK(d->shakes_made == 2 && d->shakes_served == 2 && d->kelp_harvests == 1000);
}

static void diners(void)
{
    for (int food = CHUM_SHAKE; food <= CHUM_FRIES; ++food) {
        for (int who = 0; who < RESIDENT_COUNT; ++who) {
            bool eats = who == PLANKTON || is_bot(who);
            CHECK(unit_accepts_food(resident_unit(who),food) == eats);
            CHECK(preference_weight(who,food) == (eats ? 1249999u : 0));
            if (!eats) continue;
            FirstDay *d = setup();
            CHECK(dish_learn(d,KRABBY_KLONE) && !civilian_food(d,food) && meal_stock_only(food));
            d->wishes[DAVE] = (Wish){KELP_SHAKE,0,4};
            ++d->shakes_made;
            d->kitchen.stock[KELP_SHAKE] = 1;
            d->kitchen.stock[TOAST] = 1;
            d->kitchen.stock[food] = 1;
            int other = who == BOT_RED ? BOT_GREEN : BOT_RED;
            FirstDay held = *d;
            held.wishes[other] = (Wish){food,1,1};
            CHECK(day_deliver(&held,who,held.wishes[who].served,NULL) && held.wishes[who].food != food);
            CHECK(day_deliver(d,who,d->wishes[who].served,NULL) && d->wishes[who].food == food);
            reload(d);
            d->wishes[who].wait = 0;
            CHECK(day_offer(d,who).coins == meal_coins(food));
            FirstDay full = *d;
            full.kitchen.coins = INT_MAX;
            CHECK(!day_deliver(&full,who,full.wishes[who].served,NULL) && full.kitchen.stock[food] == 1);
            tray_reveal(&game,food);
            game.pointer = meal_center(&game,food);
            Action a = menus(&game,&art,false);
            CHECK(a.type == ACT_MEAL && a.value == food);
            editor_action(&game,a);
            story_drop(&game,who);
            CHECK(game.meals[who].food == food && game.meals[who].left == MEAL_TICKS);
            CHECK(game.cue == (food == CHUM_SHAKE ? CUE_DRINK : CUE_FEED));
            CHECK(!d->kitchen.stock[food] && d->wishes[who].food != food && !d->shake_window[who]);
            CHECK(meal_fullness(food) == (food == CHUM_SHAKE ? 120 : 480)*SIM_HZ);
            CHECK(d->wishes[who].wait > meal_fullness(food) && d->shakes_served == 2);
            reload(d);
        }
    }
}

static void wish_bonuses(void)
{
    const int foods[] = {CHUM_BURGER,KRABBY_KLONE,CHUM_SHAKE,CHUM_FRIES};
    FirstDay base = dish_town();
    CHECK(dish_learn(&base,KRABBY_KLONE));
    unsigned seen = 0;
    for (unsigned seed = 1; seed <= 1000 && seen != 31; ++seed) {
        Payout burger = {0};
        for (int i = 0; i < 4; ++i) {
            FirstDay d = base;
            int food = foods[i];
            d.random = seed;
            d.wishes[PLANKTON] = (Wish){food,0,1};
            d.kitchen.stock[food] = 1;
            Payout p;
            CHECK(day_deliver(&d,PLANKTON,1,&p) && p.coins == meal_coins(food));
            if (!i) burger = p;
            CHECK(p.xp == burger.xp && p.jelly == burger.jelly);
            CHECK(!d.kitchen.stock[food] && !day_deliver(&d,PLANKTON,1,NULL));
        }
        if (burger.jelly) {
            CHECK(burger.xp == 1 && (burger.jelly == 1 || burger.jelly == 2));
            seen |= 1u << (2+burger.jelly);
        } else {
            CHECK(burger.xp == 6 || burger.xp == 11 || burger.xp == 16);
            seen |= 1u << ((burger.xp-6)/5);
        }
    }
    CHECK(seen == 31);
}

static void tasting(void)
{
    FirstDay d = dish_town();
    d.kelp_furry = d.kelp_recovered = d.shakes_served = 0;
    d.kitchen.stock[KELP_SHAKE] = 2;
    d.kitchen.stock[CHUM_SHAKE] = 2;
    d.kitchen.stock[TOAST] = 2;
    d.kitchen.stock[SALAD] = 2;
    d.kitchen.stock[KETCHUP_KABOBS] = 1;
    CHECK(dish_learn(&d,KETCHUP_KABOBS) && dish_learn(&d,CRYING_JOHNNY));
    d.random = 4;
    Wish *dave = &d.wishes[DAVE];
    CHECK(day_deliver(&d,DAVE,dave->served,NULL) && dave->food == KELP_SHAKE);
    day_advance(&d,dave->wait,false);
    CHECK(day_deliver(&d,DAVE,dave->served,NULL) && d.shake_window[DAVE] == SHAKE_WINDOW);
    CHECK(dave->food == SALAD);
    CHECK(day_deliver(&d,BOT_RED,0,NULL) && d.wishes[BOT_RED].food == CHUM_SHAKE);
    CHECK(day_deliver(&d,BOT_GREEN,0,NULL) && d.wishes[BOT_GREEN].food == CHUM_SHAKE);
    reload(&d);
    day_advance(&d,dave->wait,false);
    FirstDay expired = d;
    CHECK(day_wish_step(&expired,WISH_TICKS) & (1u<<DAVE));
    CHECK(expired.wishes[DAVE].food == KELP_SHAKE);
    CHECK(day_deliver(&d,DAVE,dave->served,NULL) && dave->food == KELP_SHAKE);
    CHECK(d.wishes[BOT_GREEN].food == CHUM_SHAKE);
    reload(&d);
    day_advance(&d,d.wishes[BOT_GREEN].wait,false);
    int window = d.shake_window[DAVE];
    CHECK(day_deliver(&d,BOT_GREEN,1,NULL) && !d.shake_window[BOT_GREEN]);
    CHECK(d.shakes_served == 1 && d.shake_window[DAVE] == window && window > dave->wait);
    CHECK(d.kitchen.stock[CHUM_SHAKE] == 1 && d.kitchen.stock[KELP_SHAKE] == 1);
    reload(&d);
    day_advance(&d,dave->wait,false);
    CHECK(day_deliver(&d,DAVE,dave->served,NULL) && d.kelp_furry && d.fur_ticks[DAVE] == FUR_TICKS);
    CHECK(!d.kitchen.stock[KELP_SHAKE] && d.wishes[BOT_RED].food == CHUM_SHAKE);
    reload(&d);
}

static void locations(void)
{
    const char *path = "chum-market-test.town1";
    remove(path);
    FirstDay d;
    Town town;
    City *city = dish_city(&d,&town,path);
    CityId id = 0;
    for (int y = DAY_EDGE; !id && y < 2*DAY_EDGE; ++y)
        for (int x = -3*DAY_EDGE; !id && x < -2*DAY_EDGE; ++x)
            id = city_branch_buy(city,&town,FRUIT,2,(Cell){x,y},0);
    CHECK(id && city_branches_step(city,SECOND_FRUIT_BUILD,false));
    CHECK(city_stock_limit(city,&d,PAPRIKA) == 35 && city_stock_limit(city,&d,APPLE) == 70);
    CHECK(branch_start(city,id,0,PAPRIKA) && !branch_start(city,id,1,CHUM_GREASE));
    CHECK(city_slot_save(city,path) && city_slot_load(&city,path,1) && city_attach(city,&d));
    CHECK(city_location(city,id)->at.x < 0 && city_location(city,id)->jobs[0].food == PAPRIKA);
    d.jelly = 100;
    CHECK(day_start(&d,39,PAPRIKA) && city_upgrade(city,&d,FRUIT));
    CHECK(city_location(city,id)->jobs[0].ticks == d.kitchen.jobs[39].ticks);
    d.market = (MarketStock){.round=8,.elapsed=10};
    CHECK(day_market_offer(&d,2).food == CHUM_CHUNKS && city_market_buy(city,&d,2));
    CHECK(!day_market_offer(&d,2).left && !d.kitchen.stock[PAPRIKA]);
    d.wishes[PLANKTON] = (Wish){CHUM_FRIES,0,2};
    d.wishes[BOT_RED] = (Wish){CHUM_SHAKE,0,1};
    CityDemand summary;
    city_demand(city,&d,DEMAND_ALL,&summary);
    CHECK(summary.dish[PAPRIKA].cooking == 2 && summary.dish[PAPRIKA].slots == 5);
    CHECK(summary.dish[CHUM_FRIES].story == 1 && !summary.dish[CHUM_FRIES].civilians);
    CHECK(summary.dish[CHUM_FRIES].ingredient == POTATO && summary.dish[CHUM_FRIES].shortage == 2);
    CHECK(summary.dish[CHUM_SHAKE].ingredient == CHUM_SLURRY);
    CHECK(!(civilian_menu(city,NULL) >> PAPRIKA));
    CHECK(city_slot_save(city,path) && city_slot_load(&city,path,1) && city_attach(city,&d));
    CHECK(!day_market_offer(&d,2).left && d.market.round == 8);
    CHECK(city_branches_step(city,30*SIM_HZ,false));
    CHECK(day_production_step(&d,30*SIM_HZ,false));
    d.kitchen.stock[PAPRIKA] = 34;
    int xp = d.kitchen.xp;
    d.kitchen.xp = INT_MAX;
    CHECK(!branch_collect(city,id,0) && city_location(city,id)->jobs[0].food == PAPRIKA);
    CHECK(d.kitchen.stock[PAPRIKA] == 34);
    d.kitchen.xp = xp;
    CHECK(branch_collect(city,id,0) && !branch_collect(city,id,0) && !city_original_collect(city,&d,39));
    CHECK(day_sell(&d,PAPRIKA,1) && city_original_collect(city,&d,39));
    CHECK(d.kitchen.stock[PAPRIKA] == 35 && city_slot_save(city,path));
    city_free(city);
    CHECK(!remove(path));
}

int main(void)
{
    unlocks();
    recipes_and_limits();
    bulk(1);
    bulk(20);
    diners();
    wish_bonuses();
    tasting();
    locations();
    puts("Chum orders, wishes and shared market slots passed.");
    return 0;
}
