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
    CHECK(hit(1035,270).type == ACT_CITY_TAB && hit(1035,270).value == CITY_SHOPS);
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
    CHECK(v.page == 1 && v.count == 1 && v.diners[0].counter == 2 && v.diners[0].address == 5);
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

int main(void)
{
    viewport_fit(640,360);
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    game.panel = LEVEL_PANEL;
    editor_action(&game,(Action){ACT_CITY,0});
    CHECK(game.panel == LEVEL_PANEL);
    // Keep a full roster in memory. Long IDs must not be truncated in the UI.
    CityHome homes[105];
    City city = {.attached=true,.story=d,.homes=homes,.home_count=105};
    game.city = &city;
    for (int lot = 0; lot < LOT_COUNT; ++lot) d->lots[lot] = (Cell){lot,0};
    d->kitchen.xp = passport_xp(35);
    CHECK(passport_claim(d,35,NULL));
    for (size_t i = 0; i < city.home_count; ++i) {
        CityId id = UINT64_C(0x100000000)+2*i;
        homes[i] = (CityHome){.id=id,.fish=id+1,.phase=HOUSE_STROLL,.favorite=BURGER};
    }
    city_wishes_init(&city);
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
    for (size_t i = 2; i < city.home_count; ++i) homes[i].wish.wait = 1;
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
    assigned(&city);
    CHECK(!memcmp(&before,d,sizeof before) && !game.dirty);
    return 0;
}
