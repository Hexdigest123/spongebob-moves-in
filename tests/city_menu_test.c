/* HEX-592, HEX-589: run real controls with a changing list of wishes. */
#include "city_menu.h"
#include "core/city_internal.h"
#include "core/level.h"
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

static Action hit(float x, float y)
{
    game.pointer = (Vector2){x,y};
    return menus(&game,&art,false);
}

static void press(float x, float y, ActionType type)
{
    Action a = hit(x,y);
    CHECK(a.type == type);
    editor_action(&game,a);
}

static void assigned(City *city)
{
    CityBranch grill = {.id=CITY_DYNAMIC,.station=GRILL,.number=2,.slots=2,.opening=true,
                        .jobs={{-1,0},{-1,0}}};
    city->branches = &grill;
    city->branch_count = 1;
    editor_action(&game,(Action){ACT_BUILD,0});
    press(424,72,ACT_CITY);
    press(900,130,ACT_CITY_TAB);
    CHECK(hit(1058,262).type == ACT_CITY_SHOP);
    CHECK(hit(1058,353).type == ACT_BRANCH_FIND);
    press(640,130,ACT_CITY_TAB);
    CHECK(hit(1039,190).value == DEMAND_READY);
    editor_action(&game,(Action){ACT_CITY_FILTER,DEMAND_ASSIGNED});
    CHECK(game.overview.filter == DEMAND_ALL);
    grill.opening = false;
    press(1039,190,ACT_CITY_FILTER);
    CHECK(game.overview.filter == DEMAND_ASSIGNED);
    CityPage v;
    city_menu_page(&game,&v);
    CHECK(!v.count);

    for (int i = 0; i < 5; ++i) {
        CityHome *h = city->homes+i;
        h->wish.wait = 0;
        city->counters[i/COUNTER_SIZE][i%COUNTER_SIZE] = (CounterPortion){BURGER,h->fish,h->wish.offer};
    }
    city_menu_page(&game,&v);
    CHECK(v.count == 1 && v.items[0] == BURGER && v.demand.dish[BURGER].assigned == 5);
    CHECK(!v.demand.dish[BURGER].missing && !v.demand.dish[BURGER].wanted);
    press(303,301,ACT_CITY_DISH);
    CHECK(hit(1035,270).type == ACT_CITY_LOCATIONS && hit(1035,270).value == GRILL);
    CounterPortion pickup = city->counters[1][0];
    city->counters[1][0] = (CounterPortion){0};
    CHECK(hit(1035,270).type == ACT_FIND && hit(1035,270).value == KRUSTY_KRAB);
    city->counters[1][0] = pickup;
    for (int i = 0; i < COUNTER_SIZE; ++i) city->counters[0][i] = (CounterPortion){0};
    CHECK(hit(1035,270).type == ACT_BRANCH_FIND && hit(1035,270).value == 0);
    for (int i = 0; i < COUNTER_SIZE; ++i) {
        CityHome *h = city->homes+i;
        city->counters[0][i] = (CounterPortion){BURGER,h->fish,h->wish.offer};
    }
    press(780,625,ACT_CITY_PAGE);
    city_menu_page(&game,&v);
    CHECK(v.page == 1 && v.count == 1 && v.diners[0].counter == COUNTER_GRILL_2 && v.diners[0].address == 5);
    press(839,190,ACT_CITY_FILTER);
    city_menu_page(&game,&v);
    CHECK(game.overview.filter == DEMAND_READY && !v.page && !v.count);
    press(1039,190,ACT_CITY_FILTER);
    Action first = hit(1044,357);
    CHECK(first.type == ACT_CITY_DINER && first.value == 1);
    counter_release(city,city->homes[0].fish);
    editor_action(&game,first);
    CHECK(game.panel == CITY_PANEL && !game.house_follow);
    city_menu_page(&game,&v);
    CHECK(v.count == 4 && v.pages == 1 && v.diners[0].address == 2);
    press(1044,357,ACT_CITY_DINER);
    CHECK(game.panel == NO_PANEL && game.house_follow == city->homes[1].id);
    city->branches = NULL;
    city->branch_count = 0;
}

static void destinations(City *city)
{
    // KelpShake 2 opened first. A branch's position in this array is independent of its counter ID.
    CityBranch branches[] = {
        {.id=CITY_DYNAMIC,.station=SHAKE_BAR,.number=2,.at={10,10},.slots=2,.construction=1,
         .jobs={{-1,0},{-1,0}}},
        {.id=CITY_DYNAMIC+1,.station=GRILL,.number=2,.at={23,9},.slots=2,.jobs={{-1,0},{-1,0}}},
        {.id=CITY_DYNAMIC+2,.station=OVEN,.number=2,.at={18,11},.slots=3,.jobs={{-1,0},{-1,0},{-1,0}}},
        {.id=CITY_DYNAMIC+3,.station=FREEZER,.number=2,.at={14,11},.slots=FREEZER_COUNT},
        {.id=CITY_DYNAMIC+4,.station=JUICER,.number=2,.at={21,15},.slots=2,.jobs={{-1,0},{-1,0}}}
    };
    for (int i = 0; i < FREEZER_COUNT; ++i) branches[3].jobs[i] = (Job){SEA_SALT,i};
    city->branches = branches;
    city->branch_count = 1;
    memset(city->counters,0,sizeof city->counters);
    CHECK(!counter_open(city));
    branches[0].construction = 0;
    CHECK(counter_open(city) && !counter_location(city,COUNTER_GRILL_2));
    CHECK(!counter_location(city,COUNTER_SHAKE) && !counter_location(city,COUNTER_SHAKE_2));
    CHECK(!strcmp(counter_title(city,COUNTER_ICE),"Ice Cream Shop"));
    CHECK(!strcmp(counter_title(city,COUNTER_JUICE),"Juice Bar"));

    static const struct { int counter, food, kind; } cases[] = {
        {COUNTER_GRILL,BURGER,KRUSTY_KRAB}, {COUNTER_BAKERY,TOAST,BAKERY},
        {COUNTER_JUICE,APPLE_JUICE,JUICE_BAR}, {COUNTER_ICE,SEA_SALT,ICE_CREAM},
        {COUNTER_SHAKE,KELP_SHAKE,KELPSHAKE}, {COUNTER_SHAKE_2,KELP_SHAKE,KELPSHAKE},
        {COUNTER_GRILL_2,BURGER,KRUSTY_KRAB}, {COUNTER_BAKERY_2,TOAST,BAKERY},
        {COUNTER_ICE_2,SEA_SALT,ICE_CREAM}, {COUNTER_JUICE_2,APPLE_JUICE,JUICE_BAR}
    };
    CityHome *h = city->homes;
    h->wish.excluded = SALAD;
    h->wish.fallback = TOAST;
    for (size_t i = 0; i < sizeof cases/sizeof *cases; ++i) {
        int counter = cases[i].counter, food = cases[i].food;
        if (counter == COUNTER_SHAKE) game.day.kelp_furry = 1;
        if (counter == COUNTER_GRILL_2) city->branch_count = 2;
        if (counter == COUNTER_BAKERY_2) city->branch_count = 3;
        if (counter == COUNTER_ICE_2) city->branch_count = 4;
        if (counter == COUNTER_JUICE_2) city->branch_count = 5;
        CityId id = counter_location(city,counter);
        CHECK(id && counter_accepts(&game.day,counter,food));
        h->wish.food = food;
        city->counters[counter-1][0] = (CounterPortion){food,h->fish,h->wish.offer};
        editor_action(&game,(Action){ACT_BUILD,0});
        press(424,72,ACT_CITY);
        press(640,130,ACT_CITY_TAB);
        press(1039,190,ACT_CITY_FILTER);
        CHECK(game.overview.filter == DEMAND_ASSIGNED);
        press(303,301,ACT_CITY_DISH);
        CHECK(game.overview.dish == food);
        if (counter == COUNTER_SHAKE) {
            CityHome *other = h+1;
            other->wish.food = KELP_SHAKE;
            CounterPortion *extra = city->counters[COUNTER_SHAKE_2-1];
            *extra = (CounterPortion){food,other->fish,other->wish.offer};
            CHECK(hit(1035,270).type == ACT_CITY_LOCATIONS && hit(1035,270).value == SHAKE_BAR);
            *extra = (CounterPortion){.food=food}; // Stock without a diner isn't a pickup.
        }
        if (counter == COUNTER_BAKERY_2 || counter == COUNTER_ICE_2 || counter == COUNTER_JUICE_2) {
            Station station = counter_station(counter);
            int original = counter_index(station,1);
            CHECK(hit(1035,270).type == ACT_BRANCH_FIND && hit(1035,270).value == (int)city->branch_count-1);
            CHECK(!strcmp(counter_title(city,original),counter_name(original)));
            CityHome *other = h+1;
            other->wish.food = food;
            city->counters[original-1][0] = (CounterPortion){food,other->fish,other->wish.offer};
            press(1035,270,ACT_CITY_LOCATIONS);
            size_t page = station == FREEZER ? 2 : 1;
            CHECK(game.overview.tab == CITY_SHOPS && game.overview.page == page);
            editor_action(&game,(Action){ACT_BRANCH_FIND,1}); // A stale click on the previous page.
            CHECK(game.panel == CITY_PANEL && game.overview.page == page);
            int y = station == JUICER ? 446 : 258;
            CHECK(hit(1058,y).type == ACT_CITY_SHOP && hit(1058,y).value == (int)station);
            press(1058,y+94,ACT_BRANCH_FIND);
            CHECK(game.house_highlight && game.house_selected == id);
        } else if (counter_number(counter) == 1) {
            press(1035,270,ACT_FIND);
            CHECK(game.find_left && game.town.objects[game.find_index].kind == cases[i].kind);
            Object o = game.town.objects[game.find_index];
            CHECK(city_at(city,(Cell){o.x,o.y}) == id);
        } else {
            press(1035,270,ACT_BRANCH_FIND);
            CHECK(game.house_highlight && game.house_selected == id);
            const CityBranch *b = city_location(city,id);
            CHECK(b && chain_kind(b->station) == cases[i].kind);
        }
        CHECK(game.panel == NO_PANEL && !game.dirty);
        memset(city->counters,0,sizeof city->counters);
    }
    game.day.kelp_furry = 0;
    city->branches = NULL;
    city->branch_count = 0;
}

static void gift_shortcuts(City *city)
{
    const FirstDay before = game.day;
    const Action flower = {ACT_GIFT_EXPANSION,FLORIST};
    editor_action(&game,(Action){ACT_BUILD,0});
    editor_action(&game,flower);
    CHECK(game.panel == BUILD_PANEL && game.build_page != GIFT_PAGE);
    press(903,74,ACT_BUILD_PAGE);
    CHECK(game.build_page == GIFT_PAGE);
    editor_action(&game,(Action){ACT_GIFT_EXPANSION,GRILL});
    CHECK(game.panel == BUILD_PANEL);
    for (int i = 0; i < 2; ++i) {
        Station station = i ? PERFUMERY : FLORIST;
        game.overview.tab = CITY_DEMAND;
        game.overview.dish = BURGER;
        game.overview.page = 17;
        game.overview.filter = DEMAND_CIVILIANS;
        editor_action(&game,(Action){ACT_GIFT_EXPANSION,station});
        CityPage v;
        city_menu_page(&game,&v);
        CHECK(game.panel == CITY_PANEL && game.overview.tab == CITY_GROWTH);
        CHECK(game.overview.page == v.page && v.page == 1 && v.count == 4);
        CHECK(game.overview.filter == DEMAND_ALL && game.overview.dish == -1);
        CHECK(v.items[2+i] == (int)station && !game.branch_preview);
        press(254,625,ACT_CLOSE);
        CHECK(game.panel == BUILD_PANEL && game.build_page == GIFT_PAGE);
    }
    // A site may already exist when a previously captured shortcut arrives.
    CityBranch site = {.station=FLORIST,.id=CITY_DYNAMIC,.number=2,.construction=1,.slots=1};
    city->branches = &site;
    city->branch_count = 1;
    editor_action(&game,flower);
    CHECK(game.panel == BUILD_PANEL && !game.branch_preview);
    city->branches = NULL;
    city->branch_count = 0;
    CHECK(!memcmp(&game.day,&before,sizeof before) && !game.dirty);
    editor_action(&game,(Action){ACT_CLOSE,0});
}

static void garden_goals(City *city)
{
    FirstDay *d = &game.day, before = *d;
    size_t homes = city->home_count;
    CivilianWish wish = city->homes[0].wish;
    d->growth_orders = 150;
    editor_action(&game,(Action){ACT_BUILD,0});
    press(424,72,ACT_CITY);
    static const struct { int plots, homes, meals; const char *goal; } gates[] = {
        {12, 4, 20, "+3 plots: 5 homes, 20 meals"},
        {15, 5, 20, "+3 plots: 10 homes, 50 meals"},
        {18,14,100, "+6 plots: 15 homes, 100 meals"},
        {18,15, 99, "+6 plots: 15 homes, 100 meals"}
    };
    for (size_t i = 0; i < sizeof gates/sizeof *gates; ++i) {
        city->home_count = gates[i].homes;
        city->homes[0].wish.served = gates[i].meals;
        for (int j = 0; j < gates[i].plots-START_PLOTS; ++j) d->extra_plots[j] = (Cell){j,4};
        d->city_plots = gates[i].plots-PLOT_COUNT;
        CHECK(!strcmp(garden_goal(&game),gates[i].goal));
        CHECK(hit(260,80).type == ACT_BLOCK && hit(365,80).type == ACT_BLOCK && hit(914,80).type == ACT_BLOCK);
    }

    city->homes[0].wish.served = 100;
    CHECK(city_plot_price(city,d) == CITY_PLOT_PRICE && CITY_PLOT_PRICE == 400);
    CHECK(!strcmp(garden_goal(&game),"Plot 19: 400 coins"));
    // Each shortcut depends on its own original shop, with no branches required.
    d->construction[FLOWER_LOT] = 1;
    CHECK(hit(421,80).type == ACT_BLOCK && hit(914,80).type == ACT_BUILD);
    d->construction[FLOWER_LOT] = 0;
    d->construction[MARKET_LOT] = 1;
    CHECK(hit(914,80).type == ACT_BLOCK && hit(260,80).type == ACT_BUILD);
    CHECK(hit(365,80).value == GIFT_PAGE && hit(260,80).value == 0);
    press(365,80,ACT_BUILD);
    CHECK(game.panel == BUILD_PANEL && game.build_page == GIFT_PAGE && !game.dirty);
    d->kitchen.coins = 399;
    CHECK(hit(640,369).type == ACT_BLOCK);
    d->kitchen.coins = 400;
    CHECK(hit(640,369).type == ACT_LOT && hit(640,369).value == FIRST_CITY_POT);
    press(424,72,ACT_CITY);
    press(254,625,ACT_CLOSE);
    CHECK(game.panel == BUILD_PANEL && game.build_page == GIFT_PAGE);
    press(424,72,ACT_CITY);
    d->construction[MARKET_LOT] = 0;
    CHECK(!city_branch_count(city));
    press(914,80,ACT_BUILD);
    CHECK(game.panel == BUILD_PANEL && game.build_page == 7 && !game.dirty);
    press(424,72,ACT_CITY);
    press(254,625,ACT_CLOSE);
    CHECK(game.panel == BUILD_PANEL && game.build_page == 7);
    press(424,72,ACT_CITY);
    press(260,80,ACT_BUILD);
    d->kitchen.coins = 399;
    CHECK(hit(1015,589).type == ACT_BLOCK);
    d->kitchen.coins = 400;
    CHECK(hit(1015,589).type == ACT_LOT && hit(1015,589).value == PLOT_OFFER);

    // The same 18 sites can consist of six Story plots and twelve City plots.
    // No further shop milestone awards plots. Story prices still apply.
    d->growth_orders = 25;
    d->city_plots = 12;
    CHECK(!strcmp(garden_goal(&game),"Plot 19: 25/40 wishes") && hit(1015,589).type == ACT_BLOCK);
    d->growth_orders = 40;
    CHECK(!strcmp(garden_goal(&game),"Plot 19: 100 coins"));
    d->kitchen.coins = 99;
    CHECK(hit(1015,589).type == ACT_BLOCK);
    d->kitchen.coins = 100;
    CHECK(hit(1015,589).type == ACT_LOT);

    d->growth_orders = 150;
    for (int j = 18-START_PLOTS; j < EXTRA_PLOTS; ++j) d->extra_plots[j] = (Cell){j,4};
    CHECK(!strcmp(garden_goal(&game),"All 24 plots placed!") && hit(1015,589).type == ACT_BLOCK);
    press(424,72,ACT_CITY);
    CHECK(hit(260,80).type == ACT_BLOCK && !game.dirty);
    press(254,625,ACT_CLOSE);
    editor_action(&game,(Action){ACT_CLOSE,0});
    *d = before;
    city->home_count = homes;
    city->homes[0].wish = wish;
}

static void missing_shops(void)
{
    // Both the Expansion and Locations shortcuts lead to the Build tab
    // that sells the original shop, even after the second address unlocks.
    game.town.count = DAY_OPENING;
    game.day.lots[JUICE_LOT] = game.day.lots[ICE_CREAM_LOT] = (Cell){-1,-1};
    game.day.kitchen.coins = 10000;
    editor_action(&game,(Action){ACT_BUILD,0});
    press(424,72,ACT_CITY);
    press(1058,556,ACT_CITY_SHOP);
    CHECK(game.panel == BUILD_PANEL && game.build_page == 1);
    CHECK(hit(540,600).type == ACT_LOT && hit(540,600).value == JUICE_LOT);
    press(424,72,ACT_CITY);
    press(900,130,ACT_CITY_TAB);
    press(780,625,ACT_CITY_PAGE);
    press(1058,258,ACT_CITY_SHOP);
    CHECK(game.panel == BUILD_PANEL && game.build_page == 1);
    CHECK(hit(1050,600).type == ACT_LOT && hit(1050,600).value == ICE_CREAM_LOT);

    game.city->homes[0].wish.served = 100;
    game.day.lots[FLOWER_LOT] = game.day.lots[PERFUME_LOT] = (Cell){-1,-1};
    for (int i = 0; i < POT_LIMIT; ++i) game.day.lots[pot_lot(i)] = (Cell){-1,-1};
    press(424,72,ACT_CITY);
    press(780,625,ACT_CITY_PAGE);
    editor_action(&game,(Action){ACT_BRANCH_BUILD,FLORIST});
    CHECK(!game.branch_preview && hit(1058,484).value == FLORIST);
    press(1058,484,ACT_CITY_SHOP);
    CHECK(game.panel == BUILD_PANEL && game.build_page == GIFT_PAGE);
    CHECK(hit(300,365).type == ACT_LOT && hit(300,365).value == FLOWER_LOT);
    CHECK(hit(645,365).type == ACT_BLOCK && hit(980,365).type == ACT_BLOCK);
    game.day.lots[FLOWER_LOT] = (Cell){14,21};
    game.day.lots[FIRST_POT] = (Cell){17,21};
    press(424,72,ACT_CITY);
    press(900,130,ACT_CITY_TAB);
    press(780,625,ACT_CITY_PAGE);
    CHECK(hit(1058,540).value == PERFUMERY);
    press(1058,540,ACT_CITY_SHOP);
    CHECK(game.panel == BUILD_PANEL && game.build_page == GIFT_PAGE);
    CHECK(hit(980,365).type == ACT_LOT && hit(980,365).value == PERFUME_LOT);
}

int main(void)
{
    viewport_fit(640,360);
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    day_init(d);
    // Index real shop addresses before adding the synthetic roster.
    City *city = city_import(d,0);
    CHECK(city && city_attach(city,d));
    game.city = city;
    d->lots[BAKERY_LOT] = (Cell){10,21};
    d->lots[JUICE_LOT] = (Cell){14,21};
    d->lots[ICE_CREAM_LOT] = (Cell){20,21};
    d->lots[KELPSHAKE_LOT] = (Cell){23,21};
    CHECK(day_town(d,&game.town) && city_sync_story(city,&game.town));
    game.panel = LEVEL_PANEL;
    editor_action(&game,(Action){ACT_CITY,0});
    CHECK(game.panel == LEVEL_PANEL);
    // Keep a full roster in memory. Long IDs must not be truncated in the UI.
    city->home_capacity = city->home_count = 105;
    CityHome *homes = city->homes = calloc(city->home_count,sizeof *homes);
    CHECK(homes);
    for (int lot = 0; lot < FIRST_CITY_POT; ++lot)
        if (!day_placed(d,lot)) d->lots[lot] = (Cell){lot,0};
    d->kitchen.xp = passport_xp(35);
    CHECK(passport_claim(d,35,NULL));
    for (size_t i = 0; i < city->home_count; ++i) {
        CityId id = UINT64_C(0x100000000)+2*i;
        homes[i] = (CityHome){.id=id,.fish=id+1,.phase=HOUSE_STROLL,.favorite=BURGER};
    }
    city_wishes_init(city);
    FirstDay before = *d;
    press(1014,604,ACT_CITY);
    CHECK(game.panel == CITY_PANEL && game.overview.tab == CITY_GROWTH);
    press(783,623,ACT_CITY_PAGE);
    CHECK(game.overview.page == 1);
    press(1014,623,ACT_HOUSES);
    CHECK(game.panel == HOUSES_PANEL);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == CITY_PANEL && game.overview.page == 1);
    press(640,130,ACT_CITY_TAB);
    press(765,190,ACT_CITY_FILTER);
    CHECK(game.overview.filter == DEMAND_CIVILIANS && game.overview.page == 0);
    press(303,301,ACT_CITY_DISH);
    CHECK(game.overview.dish == BURGER);
    Action first = hit(1044,357);
    CHECK(first.type == ACT_CITY_DINER && first.value == 1);
    homes[0].wish.wait = 1;
    CHECK(hit(1044,357).value == 2);
    editor_action(&game,first);
    CHECK(game.panel == CITY_PANEL && !game.house_follow);
    press(780,625,ACT_CITY_PAGE);
    CHECK(game.overview.page == 1);
    press(1045,357,ACT_CITY_DINER);
    CHECK(game.panel == NO_PANEL && game.house_follow == homes[5].id);
    CHECK(!memcmp(&before,d,sizeof before));
    editor_action(&game,(Action){ACT_CLOSE,0});
    editor_action(&game,(Action){ACT_BUILD,0});
    press(424,72,ACT_CITY);
    press(640,130,ACT_CITY_TAB);
    press(765,190,ACT_CITY_FILTER);
    press(303,301,ACT_CITY_DISH);
    for (int i = 0; i < 30; ++i) editor_action(&game,(Action){ACT_CITY_PAGE,1});
    CHECK(game.overview.page == 25);
    for (size_t i = 2; i < city->home_count; ++i) homes[i].wish.wait = 1;
    CityPage v;
    city_menu_page(&game,&v);
    CHECK(!v.page && v.count == 1 && v.diners[0].fish == homes[1].fish);
    press(871,357,ACT_CITY_HOME);
    CHECK(game.panel == NO_PANEL && game.house_selected == homes[1].id && game.house_highlight);
    editor_action(&game,(Action){ACT_BUILD,0});
    press(424,72,ACT_CITY);
    press(900,130,ACT_CITY_TAB);
    press(1058,262,ACT_CITY_SHOP);
    CHECK(game.panel == NO_PANEL && game.find_left && game.town.objects[game.find_index].kind == KRUSTY_KRAB);
    assigned(city);
    CHECK(!memcmp(&before,d,sizeof before) && !game.dirty);
    destinations(city);
    CHECK(!memcmp(&before,d,sizeof before) && !game.dirty);
    gift_shortcuts(city);
    garden_goals(city);
    missing_shops();
    city_free(city);
    return 0;
}
