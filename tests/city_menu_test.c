/* HEX-586, HEX-592, HEX-589, HEX-593, HEX-594: run real controls with a changing list of wishes and shops. */
#include "city_menu.h"
#include "core/city_internal.h"
#include "core/level.h"
#include "core/outfits.h"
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
static Viewport view;

// Exercise press/release and Shift capture without opening a window or device.
static bool mouse_down, shift_down;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mouse_down)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && mouse_down)
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && !mouse_down)
#define IsKeyPressed(k) false
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) ((k) == KEY_LEFT_SHIFT && shift_down)
#define GetMouseWheelMove() 0
#include "platform/input.c"

static Action hit(float x, float y)
{
    // At 640 x 360 only whole physical pixels can be clicked.
    Vector2 pixel = {(int)(x*view.scale),(int)(y*view.scale)};
    game.pointer = viewport_pointer(view,pixel);
    return menus(&game,&art,false);
}

static void press(float x, float y, ActionType type)
{
    Action a = hit(x,y);
    if (a.type != type)
        fprintf(stderr,"At %.0f,%.0f: got %d:%d, wanted %d\n",x,y,a.type,a.value,type);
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
    press(771,130,ACT_CITY_TAB);
    CHECK(hit(1058,262).type == ACT_CITY_SHOP);
    CHECK(hit(1058,353).type == ACT_BRANCH_FIND);
    press(509,130,ACT_CITY_TAB);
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

static void live_suppliers(City *city, CityBranch *second, CityBranch *third)
{
    size_t homes = city->home_count;
    city->home_count = 1;
    CivilianWish *wish = &city->homes[0].wish, saved = *wish;
    third->jobs[0] = (Job){TOAST,12*SIM_HZ};
    CHECK(game.day.kitchen.jobs[job_slot(OVEN,0)].food == -1);
    for (int i = 0; i < 2; ++i) {
        wish->food = i ? JELLIED_TOAST : TOAST;
        editor_action(&game,(Action){ACT_BUILD,0});
        press(424,72,ACT_CITY);
        press(509,130,ACT_CITY_TAB);
        editor_action(&game,(Action){ACT_CITY_FILTER,DEMAND_CIVILIANS});
        press(303,301,ACT_CITY_DISH);
        CHECK(game.overview.dish == wish->food);
        CityPage v;
        city_menu_page(&game,&v);
        const DishDemand *d = &v.demand.dish[wish->food];
        if (wish->food == TOAST) {
            CHECK(d->missing == 1 && d->cooking == 1 && !d->make && !d->ready);
            Action cooking = hit(1035,270);
            CHECK(cooking.type == ACT_BRANCH_FIND && city_branch(city,cooking.value) == third);
            second->jobs[0] = (Job){TOAST,9*SIM_HZ};
            CHECK(hit(1035,270).value == (int)(second-city->branches));
            third->boost = 12*SIM_HZ;
            CHECK(hit(1035,270).value == cooking.value);
            second->jobs[0].ticks = 0;
            CHECK(hit(1035,270).value == (int)(second-city->branches));
            second->jobs[0] = (Job){-1,0};
            press(1035,270,ACT_BRANCH_FIND);
        } else {
            CHECK(d->shortage == 1 && d->ingredient == TOAST);
            CHECK(hit(1035,250).type == ACT_FIND && hit(1035,250).value == PINEAPPLE);
            press(1035,290,ACT_BRANCH_FIND);
        }
        CHECK(game.panel == NO_PANEL && game.house_highlight && game.house_selected == third->id);
    }
    *wish = saved;
    city->home_count = homes;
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
        {.id=CITY_DYNAMIC+4,.station=JUICER,.number=2,.at={21,15},.slots=2,.jobs={{-1,0},{-1,0}}},
        {.id=CITY_DYNAMIC+5,.station=OVEN,.number=3,.at={15,9},.slots=3,.jobs={{-1,0},{-1,0},{-1,0}}},
        {.id=CITY_DYNAMIC+6,.station=OVEN,.number=4,.at={26,9},.slots=3,.jobs={{-1,0},{-1,0},{-1,0}}},
        {.id=CITY_DYNAMIC+7,.station=OVEN,.number=5,.at={26,13},.slots=3,.jobs={{-1,0},{-1,0},{-1,0}}},
        {.id=CITY_DYNAMIC+8,.station=OVEN,.number=6,.at={26,17},.slots=3,.jobs={{-1,0},{-1,0},{-1,0}}},
        {.id=CITY_DYNAMIC+9,.station=OVEN,.number=7,.at={26,21},.slots=3,.jobs={{-1,0},{-1,0},{-1,0}}},
        {.id=CITY_DYNAMIC+10,.station=OVEN,.number=8,.at={26,25},.slots=3,.jobs={{-1,0},{-1,0},{-1,0}}},
        {.id=CITY_DYNAMIC+11,.station=OVEN,.number=9,.at={26,29},.slots=3,.jobs={{-1,0},{-1,0},{-1,0}}}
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

    const struct { int counter, food, kind; } cases[] = {
        {COUNTER_GRILL,BURGER,KRUSTY_KRAB}, {COUNTER_BAKERY,TOAST,BAKERY},
        {COUNTER_JUICE,APPLE_JUICE,JUICE_BAR}, {COUNTER_ICE,SEA_SALT,ICE_CREAM},
        {COUNTER_SHAKE,KELP_SHAKE,KELPSHAKE}, {COUNTER_SHAKE_2,KELP_SHAKE,KELPSHAKE},
        {COUNTER_GRILL_2,BURGER,KRUSTY_KRAB}, {COUNTER_BAKERY_2,TOAST,BAKERY},
        {COUNTER_ICE_2,SEA_SALT,ICE_CREAM}, {COUNTER_JUICE_2,APPLE_JUICE,JUICE_BAR},
        {COUNTER_BAKERY_3,TOAST,BAKERY}, {COUNTER_BAKERY_4,TOAST,BAKERY},
        {counter_index(OVEN,5),TOAST,BAKERY}, {counter_index(OVEN,6),TOAST,BAKERY},
        {counter_index(OVEN,7),TOAST,BAKERY}, {counter_index(OVEN,8),TOAST,BAKERY},
        {counter_index(OVEN,9),TOAST,BAKERY}
    };
    CityHome *h = city->homes;
    h->wish.excluded = SALAD;
    h->wish.fallback = TOAST;
    Action juice = {0};
    for (size_t i = 0; i < sizeof cases/sizeof *cases; ++i) {
        int counter = cases[i].counter, food = cases[i].food;
        if (counter == COUNTER_SHAKE) game.day.kelp_furry = 1;
        if (counter == COUNTER_GRILL_2) city->branch_count = 2;
        if (counter == COUNTER_BAKERY_2) city->branch_count = 3;
        if (counter == COUNTER_ICE_2) city->branch_count = 4;
        if (counter == COUNTER_JUICE_2) city->branch_count = 5;
        int number = counter_number(counter);
        if (food == TOAST && number >= 3) ++city->branch_count;
        CityId id = counter_location(city,counter);
        CHECK(id && counter_accepts(&game.day,counter,food));
        h->wish.food = food;
        city->counters[counter-1][0] = (CounterPortion){food,h->fish,h->wish.offer};
        editor_action(&game,(Action){ACT_BUILD,0});
        press(424,72,ACT_CITY);
        press(509,130,ACT_CITY_TAB);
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
        if (food == TOAST && number >= 3) {
            int index = (int)city->branch_count-1;
            CHECK(hit(1035,270).type == ACT_BRANCH_FIND && hit(1035,270).value == index);
            // Pickups at two extra shops must show Locations despite no orders at Bakery 1.
            CityHome *other = h+1;
            other->wish.food = food;
            city->counters[counter_index(OVEN,number-1)-1][0] = (CounterPortion){food,other->fish,other->wish.offer};
            press(1035,270,ACT_CITY_LOCATIONS);
            CHECK(game.overview.tab == CITY_SHOPS && game.overview.page == 1);
            if (number > CITY_ROWS) press(1000,186,ACT_CITY_PAGE);
            // Bakery 7 pushes both Juice Bars to the next page together.
            if (number == 6) {
                CHECK(hit(1058,446).type == ACT_CITY_SHOP && hit(1058,446).value == JUICER);
                juice = hit(1058,540);
                CHECK(juice.type == ACT_BRANCH_FIND && city_branch(city,juice.value) == &branches[4]);
            } else if (number >= 7) {
                // Bakery 8 fills the old Juice Bar 2 row. Its old click must still be rejected.
                if (number == 7) CHECK(hit(1058,540).type == ACT_BLOCK);
                editor_action(&game,juice);
                CHECK(game.panel == CITY_PANEL && game.overview.page == 2);
            }
            if (number == 9) {
                // Both Juice Bars fit alongside Bakery 9 on its third page.
                press(1000,186,ACT_CITY_PAGE);
                CHECK(game.overview.page == 3 && hit(1000,186).type == ACT_BLOCK);
                CHECK(hit(1058,352).type == ACT_CITY_SHOP && hit(1058,352).value == JUICER);
                CHECK(hit(1058,446).type == ACT_BRANCH_FIND && hit(1058,446).value == juice.value);
                CHECK(hit(1058,540).type == ACT_BLOCK);
            }
            int y = 258+94*((number-1)%CITY_ROWS);
            CHECK(hit(1058,y).value == index);
            press(1058,y,ACT_BRANCH_FIND);
            CHECK(game.house_highlight && game.house_selected == id);
        } else if (counter == COUNTER_BAKERY_2 || counter == COUNTER_ICE_2 || counter == COUNTER_JUICE_2) {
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
    live_suppliers(city,&branches[2],&branches[5]);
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
    // The full column and the shorter column need independent hit boxes,
    // whichever gift chain was bought first.
    CHECK(BRANCH_LIMIT == 12);
    CityBranch shops[BRANCH_LIMIT];
    city->branches = shops;
    int served = city->homes[0].wish.served;
    for (int i = 0; i < 2; ++i) {
        Station s = i ? PERFUMERY : FLORIST, other = i ? FLORIST : PERFUMERY;
        int x = 511*i, opposite = 511-x;
        for (int j = 0; j < 3; ++j)
            shops[j] = (CityBranch){.station=s,.number=2+j,.id=CITY_DYNAMIC+j,.slots=1};
        shops[3] = (CityBranch){.station=other,.number=2,.id=CITY_DYNAMIC+3,.slots=1};
        city->branch_count = 2;
        city->homes[0].wish.served = 300;
        Action fourth = hit(x+525,573);
        CHECK(fourth.type == ACT_GIFT_EXPANSION && fourth.value == branch_offer_key(s,4));
        city->homes[0].wish.served = 299;
        editor_action(&game,fourth);
        CHECK(game.panel == BUILD_PANEL && hit(x+475,558).type == ACT_BRANCH_FIND);
        city->homes[0].wish.served = 300;
        city->branch_count = 3;
        editor_action(&game,fourth);
        CHECK(game.panel == BUILD_PANEL && hit(x+475,573).value == 2);
        Action second = hit(opposite+385,566);
        CHECK(second.type == ACT_GIFT_EXPANSION && second.value == (int)other);
        city->branch_count = 4;
        Action third = hit(opposite+525,558);
        CHECK(third.type == ACT_GIFT_EXPANSION && third.value == branch_offer_key(other,3));
        CHECK(hit(opposite+475,465).value == 3 && hit(x+570,509).value == 1);
        CHECK(hit(x+475,413).type == ACT_BLOCK && hit(x+475,620).type == ACT_BLOCK);
        city->homes[0].wish.served = 400;
        Action fifth = hit(x+525,581);
        CHECK(fifth.type == ACT_GIFT_EXPANSION && fifth.value == branch_offer_key(s,5));
        CHECK(hit(opposite+475,465).value == 3 && hit(x+475,531).value == 2);
        city->homes[0].wish.served = 399;
        editor_action(&game,fifth);
        CHECK(game.panel == BUILD_PANEL && !game.branch_preview);
        city->homes[0].wish.served = 400;
        shops[4] = (CityBranch){.station=s,.number=5,.id=CITY_DYNAMIC+4,.slots=1,.construction=1};
        city->branch_count = 5;
        editor_action(&game,fifth);
        CHECK(game.panel == BUILD_PANEL && hit(x+475,581).value == 4);
        CHECK(hit(x+570,581).type == ACT_GIFT_MOVE && hit(x+570,581).value == 4);
        CHECK(hit(x+475,607).type == ACT_BLOCK && hit(x+475,407).type == ACT_BLOCK);
        city->homes[0].wish.served = 500;
        Action sixth = hit(x+525,586);
        CHECK(sixth.type == ACT_GIFT_EXPANSION && sixth.value == branch_offer_key(s,6));
        CHECK(hit(opposite+475,465).value == 3 && hit(x+475,546).value == 4);
        city->homes[0].wish.served = 499;
        editor_action(&game,sixth);
        CHECK(game.panel == BUILD_PANEL && !game.branch_preview);
        city->homes[0].wish.served = 599;
        shops[5] = (CityBranch){.station=s,.number=6,.id=CITY_DYNAMIC+5,.slots=1,.construction=1};
        city->branch_count = 6;
        editor_action(&game,sixth);
        editor_action(&game,(Action){ACT_GIFT_EXPANSION,branch_offer_key(s,7)});
        CHECK(game.panel == BUILD_PANEL && hit(x+475,586).type == ACT_BRANCH_FIND && hit(x+475,586).value == 5);
        CHECK(hit(x+570,586).type == ACT_GIFT_MOVE && hit(x+570,586).value == 5);
        CHECK(hit(x+475,606).type == ACT_BLOCK && hit(x+475,408).type == ACT_BLOCK);
        // A seventh offer fits below the sixth site while the opposite column stays short.
        shops[4].construction = 0;
        city->homes[0].wish.served = 600;
        Action seventh = hit(x+525,590);
        CHECK(seventh.type == ACT_GIFT_EXPANSION && seventh.value == branch_offer_key(s,7));
        CHECK(hit(opposite+475,465).value == 3 && hit(x+475,556).value == 5);
        CHECK(hit(x+475,556).type == ACT_BRANCH_FIND && hit(x+570,556).type == ACT_GIFT_MOVE);
        city->homes[0].wish.served = 599;
        editor_action(&game,seventh);
        CHECK(game.panel == BUILD_PANEL && !game.branch_preview);
        city->homes[0].wish.served = 699;
        shops[6] = (CityBranch){.station=s,.number=7,.id=CITY_DYNAMIC+6,.slots=1,.construction=1};
        city->branch_count = 7;
        editor_action(&game,seventh);
        editor_action(&game,(Action){ACT_GIFT_EXPANSION,branch_offer_key(s,8)});
        CHECK(game.panel == BUILD_PANEL && hit(x+475,590).type == ACT_BRANCH_FIND && hit(x+475,590).value == 6);
        CHECK(hit(x+570,590).type == ACT_GIFT_MOVE && hit(x+570,590).value == 6);
        CHECK(hit(x+475,606).type == ACT_BLOCK && hit(x+475,408).type == ACT_BLOCK);

        // The eighth offer starts paging only this column. Old clicks on
        // shop 7 can't select a hidden address, and Back keeps both columns.
        Action find = hit(x+475,590), move = hit(x+570,590);
        city->homes[0].wish.served = 700;
        editor_action(&game,find);
        editor_action(&game,move);
        CHECK(game.panel == BUILD_PANEL && !game.branch_preview && hit(x+242,580).type == ACT_BLOCK);
        Action next = hit(x+525,580);
        CHECK(next.type == ACT_GIFT_PAGE);
        editor_action(&game,next);
        editor_action(&game,next);
        CHECK(hit(x+475,432).value == 4 && hit(opposite+475,465).value == 3);
        press(x+525,580,ACT_GIFT_PAGE);
        editor_action(&game,next); // Next from page one cannot go back from page three.
        Action eighth = hit(x+525,432);
        CHECK(eighth.type == ACT_GIFT_EXPANSION && eighth.value == branch_offer_key(s,8));
        CHECK(hit(x+475,482).type == ACT_BLOCK && hit(x+525,580).type == ACT_BLOCK);
        // Even with the ninth goal met, the eighth purchase cannot be skipped.
        city->homes[0].wish.served = 800;
        editor_action(&game,(Action){ACT_GIFT_EXPANSION,branch_offer_key(s,9)});
        CHECK(game.panel == BUILD_PANEL && hit(x+525,432).value == eighth.value);
        CHECK(hit(x+525,482).type == ACT_BLOCK);
        editor_action(&game,eighth);
        CHECK(game.panel == CITY_PANEL && game.overview.page == 1);
        press(254,625,ACT_CLOSE);
        CHECK(hit(x+525,432).value == eighth.value && hit(opposite+475,465).value == 3);
        press(x+242,580,ACT_GIFT_PAGE);
        editor_action(&game,eighth);
        CHECK(game.panel == BUILD_PANEL && hit(x+475,432).value == 4);

        // A paid eighth site reserves its number even while unfinished.
        shops[5].construction = shops[6].construction = 0;
        shops[7] = (CityBranch){.station=s,.number=8,.id=UINT64_C(0x200000008),.slots=1,.construction=1};
        city->branch_count = 8;
        press(x+525,580,ACT_GIFT_PAGE);
        editor_action(&game,eighth);
        CHECK(game.panel == BUILD_PANEL && hit(x+475,432).value == 7);
        Action ninth = hit(x+525,482);
        CHECK(ninth.type == ACT_GIFT_EXPANSION && ninth.value == branch_offer_key(s,9));
        CHECK(hit(x+475,456).type == ACT_BLOCK && hit(x+570,456).type == ACT_BLOCK);
        CHECK(hit(opposite+475,465).value == 3 && hit(x+525,532).type == ACT_BLOCK);
        shops[8] = (CityBranch){.station=s,.number=9,.id=UINT64_C(0x200000009),.slots=1,.construction=1};
        city->branch_count = 9;
        editor_action(&game,ninth);
        CHECK(game.panel == BUILD_PANEL && hit(x+475,482).value == 8);
        shops[7].construction = 0;
        city->homes[0].wish.served = 900;
        Action tenth = hit(x+525,532);
        CHECK(tenth.type == ACT_GIFT_EXPANSION && tenth.value == branch_offer_key(s,10));
        CHECK(hit(opposite+475,465).value == 3 && hit(x+525,580).type == ACT_BLOCK);
        city->homes[0].wish.served = 899;
        editor_action(&game,tenth);
        CHECK(game.panel == BUILD_PANEL && hit(x+525,532).type == ACT_BLOCK);
        city->homes[0].wish.served = 900;
        shops[9] = (CityBranch){.station=s,.number=10,.id=UINT64_C(0x20000000a),.slots=1,.construction=1};
        city->branch_count = 10;
        editor_action(&game,tenth);
        CHECK(game.panel == BUILD_PANEL && hit(x+475,532).value == 9);
        shops[8].construction = 0;
        city->homes[0].wish.served = 1000;
        press(x+525,580,ACT_GIFT_PAGE);
        Action eleventh = hit(x+525,432);
        CHECK(eleventh.type == ACT_GIFT_EXPANSION && eleventh.value == branch_offer_key(s,11));
        CHECK(hit(opposite+475,465).value == 3 && hit(x+525,482).type == ACT_BLOCK);
        city->homes[0].wish.served = 999;
        editor_action(&game,eleventh);
        CHECK(game.panel == BUILD_PANEL && hit(x+475,532).value == 9);
        city->homes[0].wish.served = 1000;
        shops[10] = (CityBranch){.station=s,.number=11,.id=UINT64_C(0x20000000b),.slots=1,.construction=1};
        city->branch_count = 11;
        editor_action(&game,eleventh);
        CHECK(game.panel == BUILD_PANEL && hit(x+475,432).value == 10);
        shops[9].construction = 0;
        city->homes[0].wish.served = 1100;
        Action twelfth = hit(x+525,482);
        CHECK(twelfth.type == ACT_GIFT_EXPANSION && twelfth.value == branch_offer_key(s,12));
        CHECK(hit(opposite+475,465).value == 3 && hit(x+525,532).type == ACT_BLOCK);
        city->homes[0].wish.served = 1099;
        editor_action(&game,twelfth);
        CHECK(game.panel == BUILD_PANEL && hit(x+525,482).type == ACT_BLOCK);
        city->homes[0].wish.served = 1100;
        shops[11] = (CityBranch){.station=s,.number=12,.id=UINT64_C(0x20000000c),.slots=1,.construction=1};
        city->branch_count = 12;
        editor_action(&game,twelfth);
        CHECK(game.panel == BUILD_PANEL && hit(x+475,482).value == 11);
        press(x+242,580,ACT_GIFT_PAGE);
        press(x+242,580,ACT_GIFT_PAGE);
        press(x+242,580,ACT_GIFT_PAGE);
        for (int n = 2; n <= BRANCH_LIMIT; ++n) {
            int row = (n-2)%3, y = 432+50*row;
            if (!row && n > 2) press(x+525,580,ACT_GIFT_PAGE);
            find = hit(x+475,y-20);
            move = hit(x+570,y+20);
            CHECK(find.type == ACT_BRANCH_FIND && move.type == ACT_GIFT_MOVE && find.value == move.value);
            CHECK(city_branch(city,find.value) == city_numbered(city,s,n));
        }
        CHECK(hit(x+525,580).type == ACT_BLOCK && hit(x+475,618).type == ACT_BLOCK);
        editor_action(&game,i ? move : find);
        CHECK((i ? game.branch_moving : game.house_selected) == shops[BRANCH_LIMIT-1].id);
        if (i) {
            editor_action(&game,(Action){ACT_CLOSE,0});
            CHECK(game.panel == RESTAURANT_PANEL && game.branch_selected == shops[BRANCH_LIMIT-1].id);
            editor_action(&game,(Action){ACT_CLOSE,0});
        }
        editor_action(&game,(Action){ACT_BUILD,0});
        press(910,75,ACT_BUILD_PAGE);
    }
    city->homes[0].wish.served = served;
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
    CHECK(game.panel == BUILD_PANEL && game.build_page == ORCHARD_PAGE && !game.dirty);
    press(424,72,ACT_CITY);
    press(254,625,ACT_CLOSE);
    CHECK(game.panel == BUILD_PANEL && game.build_page == ORCHARD_PAGE);
    press(424,72,ACT_CITY);
    press(260,80,ACT_BUILD);
    d->kitchen.coins = 399;
    CHECK(hit(1015,589).type == ACT_BLOCK);
    d->kitchen.coins = 400;
    CHECK(hit(1015,589).type == ACT_LOT && hit(1015,589).value == PLOT_OFFER);

    // The same 18 sites can consist of six Story plots and twelve City plots.
    // The next Story plot still has its original price.
    d->growth_orders = 25;
    d->city_plots = 12;
    CHECK(!strcmp(garden_goal(&game),"Plot 19: 25/40 wishes") && hit(1015,589).type == ACT_BLOCK);
    d->growth_orders = 40;
    CHECK(!strcmp(garden_goal(&game),"Plot 19: 100 coins"));
    d->kitchen.coins = 99;
    CHECK(hit(1015,589).type == ACT_BLOCK);
    d->kitchen.coins = 100;
    CHECK(hit(1015,589).type == ACT_LOT);

    // Even with every earned City plot bought, Story plot seven still needs 40 wishes.
    CHECK(CITY_GROWER_STEPS == 11);
    for (int step = 4; step <= CITY_GROWER_STEPS; ++step) {
        city->home_count = 5+10*step;
        city->homes[0].wish.served = 100*step;
        d->growth_orders = 25;
        d->city_plots = 12*step;
        for (int j = 18-START_PLOTS; j < 6+d->city_plots-START_PLOTS; ++j)
            d->extra_plots[j] = (Cell){j%20,5+j/20};
        char goal[40];
        snprintf(goal,sizeof goal,"Plot %d: 25/40 wishes",7+12*step);
        CHECK(!strcmp(garden_goal(&game),goal));
        CHECK(hit(1015,589).type == ACT_BLOCK);
        press(424,72,ACT_CITY);
        CHECK(hit(260,80).type == ACT_BLOCK && !game.dirty);
        d->growth_orders = 40;
        snprintf(goal,sizeof goal,"Plot %d: 100 coins",7+12*step);
        CHECK(!strcmp(garden_goal(&game),goal));
        press(260,80,ACT_BUILD);
        CHECK(hit(1015,589).type == ACT_LOT && hit(1015,589).value == PLOT_OFFER);
    }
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
    press(771,130,ACT_CITY_TAB);
    press(780,625,ACT_CITY_PAGE);
    press(1058,258,ACT_CITY_SHOP);
    CHECK(game.panel == BUILD_PANEL && game.build_page == 1);
    CHECK(hit(1050,600).type == ACT_LOT && hit(1050,600).value == ICE_CREAM_LOT);

    game.city->homes[0].wish.served = 100;
    game.day.lots[MARKET_LOT] = (Cell){-1,-1};
    press(424,72,ACT_CITY);
    press(780,625,ACT_CITY_PAGE);
    CHECK(hit(914,80).type == ACT_BLOCK && hit(1058,412).value == FRUIT);
    press(1058,412,ACT_CITY_SHOP);
    CHECK(game.panel == BUILD_PANEL && game.build_page == 1);
    CHECK(hit(259,600).type == ACT_LOT && hit(259,600).value == MARKET_LOT);
    press(830,148,ACT_BUILD_PAGE);
    CHECK(game.build_page == ORCHARD_PAGE && hit(259,593).type == ACT_BLOCK);
    press(424,72,ACT_CITY);
    press(771,130,ACT_CITY_TAB);
    press(780,625,ACT_CITY_PAGE);
    CHECK(hit(1058,352).value == FRUIT);
    press(1058,352,ACT_CITY_SHOP);
    CHECK(game.panel == BUILD_PANEL && game.build_page == 1 && hit(259,600).value == MARKET_LOT);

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
    press(771,130,ACT_CITY_TAB);
    press(780,625,ACT_CITY_PAGE);
    CHECK(hit(1058,540).value == PERFUMERY);
    press(1058,540,ACT_CITY_SHOP);
    CHECK(game.panel == BUILD_PANEL && game.build_page == GIFT_PAGE);
    CHECK(hit(980,365).type == ACT_LOT && hit(980,365).value == PERFUME_LOT);
}

static const Station chains[] = {GRILL,SHAKE_BAR,OVEN,JUICER,FREEZER,FRUIT,FLORIST,PERFUMERY};

static void open_land(Cell parcel)
{
    City *city = game.city;
    CityQuote quote;
    CHECK(city_quote(city,parcel,&quote) && city_purchase(city,quote));
    for (int i = 0; i < CITY_CELLS; ++i) {
        Cell at = {parcel.x*DAY_EDGE+i%DAY_EDGE,parcel.y*DAY_EDGE+i/DAY_EDGE};
        if (!city_obstacle(city,at)) continue;
        CHECK(city_clear(city,at,0));
        game.day.outer_cleared = true;
    }
}

static void grow_to(size_t homes, int meals)
{
    City *city = game.city;
    // Keep x=27..35 clear for growers. Buy another parcel for each ten homes.
    for (int column = 0; !city_branch_count(city) && homes > 85u+10u*column; ++column)
        if (!city_owned(city,(Cell){column*DAY_EDGE,TOWN_SIZE})) open_land((Cell){column,4});
    int end = TOWN_SIZE, side = city_branch_count(city) ? TOWN_SIZE : TOWN_SIZE-DAY_EDGE;
    while (city_owned(city,(Cell){0,end})) end += DAY_EDGE;
    for (int y = 1; y < end && city_home_count(city) < homes; y += 3)
        for (int x = 1; x < side && city_home_count(city) < homes; x += 2) {
            Cell at = {x,y};
            if (city_house_check(city,&game.town,at,1,0) != PLACE_OK) continue;
            CHECK(city_house_buy(city,&game.town,at,1));
            city_houses_away(city,HOUSE_BUILD,false);
        }
    city_wishes_init(city);
    CivilianWish *wish = &city->homes[0].wish;
    // Leave the previous threshold deliveries credited to their actual diners.
    uint64_t other = city_served(city)-wish->served;
    CHECK((uint64_t)meals >= other);
    int remaining = meals-(int)other;
    wish->served = remaining;
    wish->offer = remaining+1;
    wish->previous = wish->food;
    CHECK(city_occupied_homes(city) == homes && city_served(city) == (uint64_t)meals);
}

static void expansion_town(void)
{
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    day_init(d);
    d->sectors = 0xffff;
    City *city = game.city = city_import(d,0);
    CHECK(city && city_attach(city,d) && day_town(d,&game.town));
    // Pack the original shops and homes into the south, leaving the north
    // for occupied civilian homes and their shop sites. The sites are fitted
    // tile by tile, without the homes that came after the Jail.
    for (int lot = 0; lot < LOT_COUNT; ++lot) {
        if ((!build_ticks(lot) && lot != FIRST_POT) || (lot >= FRANK_LOT && lot < FIRST_CITY_POT)) continue;
        for (int y = 16; y < TOWN_SIZE && !day_placed(d,lot); ++y)
            for (int x = 0; x < TOWN_SIZE; ++x) {
                Object o = {lot_kinds[lot],x,y};
                if (day_check(d,&game.town,o,-1) != PLACE_OK) continue;
                CHECK(town_place(&game.town,footprints,o,-1));
                d->lots[lot] = (Cell){x,y};
                break;
            }
        CHECK(day_placed(d,lot));
    }
    d->kitchen.xp = passport_xp(35);
    d->kitchen.coins = 200000;
    d->jelly = 500;
    d->gifts[0].recipient = SPONGEBOB+1;
    d->gifts[1].recipient = JUDY+1;
    CHECK(passport_claim(d,35,NULL) && day_town(d,&game.town) && city_sync_story(city,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
}

static void garden_expansion(int homes, int meals, int limit, int trees, int pots, const char *goal)
{
    City *city = game.city;
    FirstDay *d = &game.day;
    editor_action(&game,(Action){ACT_LEVEL,0});
    press(1014,604,ACT_CITY);
    if (limit%24 == 0) press(780,625,ACT_CITY_PAGE);
    CHECK(!strcmp(garden_goal(&game),goal) && hit(260,80).type == ACT_BLOCK);
    grow_to(homes,meals);
    city->homes[homes-1].construction = 1;
    CHECK(city_plot_limit(city,d) == limit-12);
    CHECK(!strcmp(garden_goal(&game),goal) && hit(260,80).type == ACT_BLOCK);
    city->homes[homes-1].construction = 0;
    --city->homes[0].wish.served;
    CHECK(city_plot_limit(city,d) == limit-12);
    CHECK(!strcmp(garden_goal(&game),goal) && hit(260,80).type == ACT_BLOCK);
    ++city->homes[0].wish.served;
    CHECK(city_plot_limit(city,d) == limit && !city_branch_count(city));
    CHECK(city_pot_limit(city,d) == pots && city_tree_limit(city,d,APPLE_TREE) == trees/TREE_TYPES);
    CHECK(city_orchard_capacity(city,d) == trees);
    d->construction[MARKET_LOT] = 1;
    CHECK(city_orchard_capacity(city,d) == 24 && hit(914,80).type == ACT_BLOCK);
    CHECK(hit(260,80).type == ACT_BUILD && hit(365,80).value == GIFT_PAGE);
    d->construction[MARKET_LOT] = 0;
    CHECK(hit(365,80).value == GIFT_PAGE && hit(914,80).value == ORCHARD_PAGE);
    press(260,80,ACT_BUILD);
    CHECK(game.panel == BUILD_PANEL && !game.build_page);
}

static void find_in_move_list(int i)
{
    Object o = game.town.objects[i];
    editor_action(&game,(Action){ACT_BUILD,0});
    press(320,148,ACT_LIST);
    for (int page = 0; page < i/9; ++page) press(1045,600,ACT_MOVE_PAGE);
    int x = 299+341*(i%3), y = 252+119*((i%9)/3);
    CHECK(hit(x-100,y).type == ACT_MOVE && hit(x-100,y).value == i);
    Action locate = hit(x+48,y+22);
    CHECK(locate.type == ACT_FIND_ADDRESS && (CityId)locate.value == city_at(game.city,(Cell){o.x,o.y}));
    editor_action(&game,locate);
    CHECK(game.panel == NO_PANEL && game.find_left && game.find_index == i);
}

static void open_grid(Station station)
{
    CHECK(game.panel == NO_PANEL);
    if (station == FARM) story_click(&game,2); // Seed Shop
    else {
        story_click(&game,day_lot_index(&game.day,FLOWER_LOT));
        press(974,474,ACT_FLOWER_STATION);
    }
    CHECK(game.panel == PRODUCTION_PANEL && game.station == station && game.slot == -1);
}

// Check every card at both window sizes, including incomplete last rows,
// the original three-row pot layout, and the change to two pages at pot 37.
static void grid_controls(Station station)
{
    FirstDay *d = &game.day;
    Kitchen before = d->kitchen;
    d->kitchen.coins = 400;
    bool pots = station == POTS;
    int total = day_slots(d,station);
    int pages = pots && total <= 36 ? 1 : (total+23)/24;
    static const int crops[] = {LETTUCE,TOMATO,ONION,FOOD_KELP,POTATO};
    open_grid(station);
    CHECK(!game.garden_page);
    editor_action(&game,(Action){ACT_GARDEN_PAGE,pages});
    CHECK(!game.garden_page && !garden_status(&game,pages).empty);
    for (int p = 0; p < pages; ++p) {
        int first = 24*p, count = p+1 == pages ? total-first : 24;
        if (p) press(116+1060*(p+.5f)/pages,182,ACT_GARDEN_PAGE);
        CHECK(game.garden_page == p && garden_status(&game,p).empty == count);
        CHECK(available_slot(&game) == job_slot(station,first));
        int cols = count > 7 ? (count+1)/2 : count;
        if (count > 24) cols = count <= 30 ? 10 : count <= 33 ? 11 : 12;
        int width = pages > 1 && cols < 4 ? 300*cols : 936;
        for (int scale = 1; scale <= 2; ++scale) {
            view = viewport_fit(640*scale,360*scale);
            CHECK(hit(626,132).type == ACT_UPGRADE_PANEL && hit(1010,120).type == ACT_SPEED);
            CHECK(hit(1170,106).type == ACT_CLOSE);
            for (int q = 0; q < pages; ++q) {
                Action tab = hit(116+1060*(q+.5f)/pages,182);
                if (q == p) CHECK(tab.type == ACT_BLOCK);
                else CHECK(tab.type == ACT_GARDEN_PAGE && tab.value == q);
            }
            for (int shift = 0; shift <= 1; ++shift) {
                game.batch_shift = shift;
                if (pots) {
                    Action add = hit(1040,614);
                    if (total == city_pot_limit(game.city,d)) CHECK(add.type == ACT_BLOCK);
                    else CHECK(add.type == ACT_LOT && add.value == pot_lot(total));
                    CHECK(hit(820,614).type == ACT_FLOWER_STATION && hit(1040,578).type == ACT_BLOCK);
                }
                for (int i = 0; i < (pots ? 2 : 5); ++i) {
                    int y = pots ? (pages > 1 ? 444+98*i : total > 24 ? 456+90*i : 388+130*i) :
                                   (pages > 1 ? 412+60*i : 364+68*i);
                    Action plant = hit(1064,y);
                    CHECK(plant.type == (shift ? ACT_START_ALL : ACT_START_JOB));
                    CHECK(plant.value == (pots ? SEA_FLOWER+i : crops[i]));
                }
                for (int i = 0; i < total; ++i)
                    d->kitchen.jobs[job_slot(station,i)] = (Job){pots ? SEA_FLOWER : LETTUCE,0};
                CHECK(available_slot(&game) == -1 && garden_status(&game,p).ready == count);
                for (int i = 0; i < count; ++i) {
                    int x = 698-width/2+width*(2*(i%cols)+1)/(2*cols);
                    int y = pages == 1 ? 192 : count <= 7 ? 278 : 244;
                    Action card = hit(x,y+68*(i/cols));
                    CHECK(card.type == (shift ? ACT_COLLECT_ALL : ACT_COLLECT));
                    CHECK(card.value == job_slot(station,first+i));
                }
                if (pages > 1 && count > 7 && count%2) CHECK(hit(1120,312).type == ACT_BLOCK);
                for (int i = 0; i < total; ++i) d->kitchen.jobs[job_slot(station,i)] = (Job){-1,0};
            }
            game.batch_shift = false;
        }
        view = viewport_fit(640,360);
    }
    if (pots) {
        press(820,614,ACT_FLOWER_STATION);
        CHECK(game.station == FLORIST && !game.garden_page);
    }
    press(1170,106,ACT_CLOSE);
    d->kitchen = before;
}

static void grid_down(int x, int y, ActionType type)
{
    game.pointer = viewport_pointer(view,(Vector2){x/2,y/2});
    mouse_down = true;
    shift_down = type == ACT_START_ALL || type == ACT_COLLECT_ALL;
    editor_update(&game,&art,0);
    CHECK(game.pressed && game.pressed_action.type == type);
}

static void grid_release(void)
{
    mouse_down = shift_down = false;
    editor_update(&game,&art,0);
    CHECK(!game.pressed);
    game.batch_shift = false;
}

// Use the last page of each grid. Normal clicks stay local; a reviewed
// batch or Shift pickup spans the shared station in purchase order.
static void last_page(Station station, int index)
{
    FirstDay *d = &game.day, empty = *d;
    Kitchen *k = &d->kitchen;
    bool pots = station == POTS;
    int total = day_slots(d,station), page = (total-1)/24, first = page*24;
    CHECK(pots ? total == 48 || total == 54 || total == 60 || total == 66 || total == 72 :
                 total == 96 || total == 108 || total == 120 || total == 132 || total == 144);
    int next = job_slot(station,first), last = job_slot(station,total-1);
    int food = pots ? SEA_FLOWER : FOOD_KELP, price = recipes[food].price;
    int y = pots ? 444 : 592, x = total-first == 24 ? 1127 : total-first == 18 ? 1114 : 1088;
    int card_y = total-first <= 7 ? 278 : 312;
    int coins = k->coins;
    open_grid(station);
    Action tab = hit(1040,182);
    CHECK(tab.type == ACT_GARDEN_PAGE && tab.value == page);
    editor_action(&game,tab);
    CHECK(available_slot(&game) == next);

    // A held button cannot plant on the fallback page after a resize.
    grid_down(1064,y,ACT_START_JOB);
    for (int i = pots && page == 1 ? 36 : first; i < total; ++i) {
        if (pots) d->lots[pot_lot(i)] = (Cell){-1,-1};
        else d->extra_plots[i-START_PLOTS] = (Cell){-1,-1};
    }
    if (!pots) d->city_plots -= total-first;
    grid_release();
    CHECK(game.garden_page == page-1 && k->coins == coins);
    editor_action(&game,tab);
    CHECK(game.garden_page != page);
    *d = empty;
    editor_action(&game,tab);
    grid_down(1064,y,ACT_START_JOB);
    CHECK(day_start(d,next,food));
    grid_release();
    CHECK(available_slot(&game) == next+1 && k->coins == coins-price);
    press(1064,y,ACT_START_JOB);
    CHECK(k->jobs[next+1].food == food && k->jobs[job_slot(station,0)].food < 0);
    *d = empty;

    grid_down(1064,y,ACT_START_ALL);
    grid_release();
    CHECK(game.panel == PLANT_PANEL && planting_current(&game) && game.planting.maximum == total);
    for (int i = 0; i < PLOT_MASK_BITS; ++i)
        CHECK(plot_mask_has(game.planting.empty,i) == (i < total));
    if (total == 132) CHECK(game.planting.empty.words[2] == 15);
    if (total == 144) CHECK(game.planting.empty.words[2] == 0xffff);
    if (total == 66) CHECK(game.planting.empty.words[1] == 3);
    if (total == 72) CHECK(game.planting.empty.words[1] == 0xff);
    Action confirm = hit(800,484);
    CHECK(confirm.type == ACT_PLANT_CONFIRM);
    k->jobs[last] = (Job){food,1};
    CHECK(!planting_current(&game) && hit(800,484).type == ACT_BLOCK);
    editor_action(&game,confirm);
    CHECK(game.panel == PRODUCTION_PANEL && game.garden_page == page && k->coins == coins);
    *d = empty;
    grid_down(1064,y,ACT_START_ALL);
    grid_release();
    press(466,264,ACT_PLANT_DELTA);
    press(800,484,ACT_PLANT_CONFIRM);
    CHECK(k->coins == coins-(total-1)*price && available_slot(&game) == last);
    for (int i = 0; i < total-1; ++i) CHECK(k->jobs[job_slot(station,i)].food == food);
    press(1170,106,ACT_CLOSE);
    open_grid(station);
    CHECK(game.garden_page == page && available_slot(&game) == last);
    char caption[32];
    snprintf(caption,sizeof caption,"Plant on %d",total);
    CHECK(!strcmp(ui_planting_caption(&game,total,1),pots ? "Plant" : caption));
    press(1064,y,ACT_START_JOB);
    CHECK(k->coins == coins-total*price && k->jobs[last].food == food);
    k->jobs[last].ticks = 1;
    press(1170,106,ACT_CLOSE);
    open_grid(station);
    CHECK(game.garden_page == page && garden_status(&game,page).next_ticks == 1);
    CHECK(garden_status(&game,0).next_ticks > 1 && day_production_step(d,1,false));
    CHECK(garden_status(&game,page).ready == 1 && !garden_status(&game,0).ready);
    k->stock[food] = city_stock_limit(game.city,d,food);
    k->jobs[job_slot(station,0)] = (Job){-1,0};
    press(1170,106,ACT_CLOSE);
    open_grid(station);
    CHECK(game.garden_page == page && garden_status(&game,page).full == 1);
    CHECK(available_slot(&game) == -1 && hit(1064,y).type == ACT_BLOCK);
    grid_down(1064,y,ACT_START_ALL);
    grid_release();
    CHECK(game.panel == PLANT_PANEL && game.planting.maximum == 1);
    press(410,484,ACT_CLOSE);
    press(x,card_y,ACT_COLLECT);
    CHECK(game.panel == FULL_PANEL && game.full_slot == last);
    press(405,602,ACT_CLOSE);
    press(626,132,ACT_UPGRADE_PANEL);
    press(1026,52,ACT_CLOSE);
    CHECK(game.panel == PRODUCTION_PANEL && game.garden_page == page);
    k->stock[food] = 0;
    CHECK(day_start(d,job_slot(station,0),food));
    Action stale = hit(x,card_y);
    CHECK(stale.type == ACT_COLLECT && stale.value == last);
    press(230,182,ACT_GARDEN_PAGE);
    CHECK(day_production_step(d,recipes[food].seconds*SIM_HZ,false));
    editor_action(&game,stale);
    editor_action(&game,(Action){ACT_COLLECT_ALL,last});
    CHECK(!game.garden_page && !k->stock[food] && garden_status(&game,page).ready == total-first);
    press(1040,182,ACT_GARDEN_PAGE);
    grid_down(x,card_y,ACT_COLLECT_ALL);
    grid_release();
    CHECK(k->stock[food] == total*recipes[food].yield && available_slot(&game) == next);
    press(1170,106,ACT_CLOSE);

    story_click(&game,index);
    editor_action(&game,tab);
    CHECK(game.slot == last && !game.garden_page && available_slot(&game) == last);
    int single_y = pots ? 388 : 486;
    press(1064,single_y,ACT_START_JOB);
    CHECK(available_slot(&game) == -1 && hit(1064,single_y).type == ACT_BLOCK);
    k->jobs[last].ticks = 0;
    press(730,202,ACT_COLLECT);
    CHECK(available_slot(&game) == last);
    k->coins = 2*recipes[pots ? SEA_FLOWER : ONION].price;
    grid_down(1064,single_y,ACT_START_ALL);
    grid_release();
    CHECK(game.planting.maximum == 2 && game.planting.slot == last);
    press(800,484,ACT_PLANT_CONFIRM);
    CHECK(!k->coins && k->jobs[last].food >= 0 && k->jobs[job_slot(station,0)].food == k->jobs[last].food);
    press(1170,106,ACT_CLOSE);
    *d = empty;
}

static void garden_progression(void)
{
    expansion_town();
    FirstDay *d = &game.day;
    d->growth_orders = d->wishes[SPONGEBOB].served = 150;
    d->wishes[DAVE].served = 1;
    CHECK(day_clear(d,(Cell){0,0},0));
    grow_to(15,100);
    CHECK(city_plot_limit(game.city,d) == 24);
    for (int number = 4; number <= 144; ++number) {
        bool journal = number >= 36 && number%12 == 0;
        if (number == 25) garden_expansion(25,200,36,72,18,"+12 plots: 25 homes, 200 meals");
        else if (number == 37) garden_expansion(35,300,48,96,24,"+12 plots: 35 homes, 300 meals");
        else if (number == 49) garden_expansion(45,400,60,120,30,"+12 plots: 45 homes, 400 meals");
        else if (number == 61) garden_expansion(55,500,72,144,36,"+12 plots: 55 homes, 500 meals");
        else if (number == 73) garden_expansion(65,600,84,168,42,"+12 plots: 65 homes, 600 meals");
        else if (number == 85) garden_expansion(75,700,96,192,48,"+12 plots: 75 homes, 700 meals");
        else if (number == 97) garden_expansion(85,800,108,216,54,"+12 plots: 85 homes, 800 meals");
        else if (number == 109) garden_expansion(95,900,120,240,60,"+12 plots: 95 homes, 900 meals");
        else if (number == 121) garden_expansion(105,1000,132,264,66,"+12 plots: 105 homes, 1000 meals");
        else if (number == 133) garden_expansion(115,1100,144,288,72,"+12 plots: 115 homes, 1100 meals");
        else editor_action(&game,(Action){journal ? ACT_GUIDE : ACT_BUILD,0});
        int cost = number <= 12 ? day_plot_price(d) : 400;
        char offer[40];
        snprintf(offer,sizeof offer,"Plot %d: %d coins",number,cost);
        CHECK(!strcmp(garden_goal(&game),offer));
        int coins = d->kitchen.coins;
        int x = journal ? 995 : 1015, y = journal ? 475 : 589;
        d->kitchen.coins = cost-1;
        CHECK(hit(x,y).type == ACT_BLOCK);
        d->kitchen.coins = coins;
        press(x,y,ACT_LOT);
        CHECK(game.preview.kind == GARDEN && game.plot_number == number && game.plot_cost == cost);
        game.pinned = true;
        game.preview = (Object){GARDEN,27+(number-4)%9,(number-4)/9};
        if (number >= 61 && number%12 == 1) {
            Action confirm = hit(714,630);
            CHECK(confirm.type == ACT_CONFIRM);
            --game.city->homes[0].wish.served;
            CHECK(hit(714,630).type == ACT_BLOCK);
            editor_action(&game,confirm);
            CHECK(game.tool == PLACE && day_slots(d,FARM) == number-1 && d->kitchen.coins == coins);
            ++game.city->homes[0].wish.served;
        }
        press(714,630,ACT_CONFIRM);
        CHECK(day_slots(d,FARM) == number && d->kitchen.coins == coins-cost);
        if (number == 24 || number == 25 || number == 48 || number == 49 || number >= 72)
            grid_controls(FARM);
        if (number == 96 || number == 108 || number == 120 || number == 132)
            last_page(FARM,town_at(&game.town,footprints,d->extra_plots[number-1-START_PLOTS]));
    }
    CHECK(d->city_plots == 132 && !strcmp(garden_goal(&game),"All 144 plots placed!"));
    grow_to(125,1200);
    CHECK(city_plot_limit(game.city,d) == 144 && !strcmp(garden_goal(&game),"All 144 plots placed!"));
    editor_action(&game,(Action){ACT_GUIDE,0});
    CHECK(hit(995,475).type == ACT_BLOCK);
    editor_action(&game,(Action){ACT_BUILD,0});
    CHECK(hit(1015,589).type == ACT_BLOCK);
    editor_action(&game,(Action){ACT_LOT,PLOT_OFFER});
    CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE && day_slots(d,FARM) == 144);
    press(424,72,ACT_CITY);
    CHECK(hit(260,80).type == ACT_BLOCK);
    press(254,625,ACT_CLOSE);

    // Build > Move keeps the original address and plot number across every
    // page, including the job IDs that follow the paid flower pots.
    int number = 0;
    for (int i = 0; i < game.town.count; ++i) {
        Object o = game.town.objects[i];
        if (o.kind != GARDEN) continue;
        ++number;
        CHECK(garden_number(&game,i) == number);
        find_in_move_list(i);
        story_click(&game,i);
        CHECK(game.panel == PRODUCTION_PANEL && game.station == FARM && game.slot == job_slot(FARM,number-1));
        if (number >= 133) CHECK(game.slot == 252+number-133 && !game.garden_page);
        else if (number >= 121) CHECK(game.slot == 234+number-121 && !game.garden_page);
        else if (number >= 109) CHECK(game.slot == 216+number-109 && !game.garden_page);
        else if (number >= 97) CHECK(game.slot == 198+number-97 && !game.garden_page);
        else if (number >= 85) CHECK(game.slot == 180+number-85 && !game.garden_page);
        else if (number >= 73) CHECK(game.slot == 162+number-73 && !game.garden_page);
        editor_action(&game,(Action){ACT_CLOSE,0});
    }
    CHECK(number == 144 && !city_branch_count(game.city));
    Cell last = d->extra_plots[number-1-START_PLOTS];
    last_page(FARM,town_at(&game.town,footprints,last));
    CHECK(day_start(d,263,POTATO));
    int seconds;
    Action target = ui_producer_target(&game,POTATO,&seconds);
    CHECK(target.type == ACT_FIND && target.value == SEED_SHOP && seconds == recipes[POTATO].seconds);
    editor_action(&game,target);
    CHECK(game.find_left && game.town.objects[game.find_index].kind == SEED_SHOP);
    city_free(game.city);
    game.city = NULL;
}

static void orchard_lookup(int type)
{
    FirstDay *d = &game.day;
    int food = tree_defs[type].food, kind = APPLE_TREE+type;
    int slot = day_trees(d,-1)-1;
    FruitTree *last = d->trees+slot;
    CHECK(last->kind == kind && day_tree_at(d,(Cell){last->x,last->y}) == slot);
    int index = town_at(&game.town,footprints,(Cell){last->x,last->y});
    CHECK(index >= 0);
    // The last tree of this kind is the only ripe harvest that fits.
    FruitTree *first = d->trees;
    while (first->kind != kind) ++first;
    first->ticks = last->ticks = 0;
    first->yield = 6;
    last->yield = 2;
    d->kitchen.stock[food] = city_stock_limit(game.city,d,food)-2;
    press(259+254*type,531,ACT_FIND);
    CHECK(game.panel == NO_PANEL && game.find_left && game.find_index == index);
    editor_action(&game,(Action){ACT_PANTRY,0});
    press(260,579,ACT_RECIPES);
    editor_action(&game,(Action){ACT_BOOK_SELECT,recipes[food].did});
    press(1058,603,ACT_FIND);
    CHECK(game.find_left && game.find_index == (orchard_only(food) ? index : day_lot_index(d,MARKET_LOT)));
    find_in_move_list(index);
    story_click(&game,index);
    CHECK(last->ticks && !first->ticks && d->kitchen.stock[food] == city_stock_limit(game.city,d,food));
    editor_action(&game,(Action){ACT_BUILD,0});
    press(830,148,ACT_BUILD_PAGE);
}

static void orchard_progression(void)
{
    expansion_town();
    City *city = game.city;
    FirstDay *d = &game.day;
    // Cover 72 of each tree, 125 homes and their land.
    d->kitchen.coins = 850000;
    editor_action(&game,(Action){ACT_LEVEL,0});
    press(495,604,ACT_BUILD);
    press(830,148,ACT_BUILD_PAGE);
    unsigned stamps = d->stamps;
    d->stamps = 0;
    d->kitchen.xp = passport_xp(13);
    CHECK(hit(259,593).type == ACT_BLOCK && hit(513,593).type == ACT_LOT);
    d->kitchen.xp = passport_xp(14);
    CHECK(hit(259,593).type == ACT_LOT && hit(767,593).type == ACT_BLOCK && hit(1021,593).type == ACT_BLOCK);
    d->kitchen.xp = passport_xp(35);
    d->stamps = stamps;

    static const struct { int homes, meals, trees, per_kind; } stages[] = {
        {0,0,24,6}, {15,100,48,12}, {25,200,72,18}, {35,300,96,24}, {45,400,120,30}, {55,500,144,36},
        {65,600,168,42}, {75,700,192,48}, {85,800,216,54}, {95,900,240,60}, {105,1000,264,66},
        {115,1100,288,72}
    };
    for (size_t s = 0; s < sizeof stages/sizeof *stages; ++s) {
        if (s) {
            int homes = stages[s].homes;
            grow_to(homes,stages[s].meals);
            Action more = hit(259,593);
            CHECK(more.type == ACT_LOT && more.value == TREE_OFFER);
            city->homes[homes-1].construction = 1;
            CHECK(city_orchard_capacity(city,d) == stages[s-1].trees && hit(259,593).type == ACT_BLOCK);
            city->homes[homes-1].construction = 0;
            --city->homes[0].wish.served;
            CHECK(city_orchard_capacity(city,d) == stages[s-1].trees && hit(259,593).type == ACT_BLOCK);
            editor_action(&game,more);
            CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
            ++city->homes[0].wish.served;
            press(424,72,ACT_CITY);
            if (s == 2) press(780,625,ACT_CITY_PAGE);
            press(914,80,ACT_BUILD);
            CHECK(game.panel == BUILD_PANEL && game.build_page == ORCHARD_PAGE);
            if (homes == 115) open_land((Cell){3,4}); // The strip only fits 268 trees.
        }
        CHECK(city_orchard_capacity(city,d) == stages[s].trees);
        for (int i = 0; i < TREE_TYPES; ++i) {
            int kind = APPLE_TREE+i, x = 259+254*i, price = tree_defs[i].price;
            CHECK(city_tree_limit(city,d,kind) == stages[s].per_kind);
            int balance = d->kitchen.coins;
            d->kitchen.coins = price-1;
            CHECK(hit(x,593).type == ACT_BLOCK);
            d->kitchen.coins = balance;
            for (int n = day_trees(d,kind); n < stages[s].per_kind; ++n) {
                int slot = day_trees(d,-1), coins = d->kitchen.coins;
                press(x,593,ACT_LOT);
                CHECK(game.tool == PLACE && game.preview.kind == kind && d->kitchen.coins == coins);
                game.pinned = true;
                game.preview = (Object){kind,27+slot%9,slot/9};
                // The last rows of the east strip also contain Story shops.
                while (game.preview.y < TOWN_SIZE && preview_result(&game) != PLACE_OK) ++game.preview.y;
                if (game.preview.y == TOWN_SIZE) {
                    for (int j = 0; j < DAY_EDGE*(TOWN_SIZE+DAY_EDGE); ++j) {
                        game.preview = (Object){kind,27+j%DAY_EDGE,j/DAY_EDGE};
                        if (preview_result(&game) == PLACE_OK) break;
                    }
                }
                CHECK(preview_result(&game) == PLACE_OK);
                if (s && slot == stages[s-1].trees) {
                    --city->homes[0].wish.served;
                    editor_action(&game,(Action){ACT_CONFIRM,0});
                    CHECK(game.tool == PLACE && day_trees(d,-1) == slot && d->kitchen.coins == coins);
                    ++city->homes[0].wish.served;
                }
                press(714,630,ACT_CONFIRM);
                CHECK(day_trees(d,kind) == n+1 && d->kitchen.coins == coins-price);
                editor_action(&game,(Action){ACT_BUILD,0});
                press(830,148,ACT_BUILD_PAGE);
            }
            CHECK(hit(x,593).type == ACT_BLOCK && hit(x,531).value == kind);
            if (s >= 2) orchard_lookup(i);
        }
        CHECK(day_trees(d,-1) == stages[s].trees && !city_branch_count(city));
    }
    grow_to(125,1200);
    CHECK(city_orchard_capacity(city,d) == 288 && city_pot_limit(city,d) == 72);
    CHECK(hit(1021,593).type == ACT_BLOCK && hit(1021,531).type == ACT_FIND);
    // The orchard is full. Neither a new click nor an old offer can add a tree.
    int coins = d->kitchen.coins;
    for (int i = 0; i < TREE_TYPES; ++i) {
        CHECK(coins >= tree_defs[i].price && day_trees(d,APPLE_TREE+i) == 72);
        CHECK(hit(259+254*i,593).type == ACT_BLOCK && hit(259+254*i,531).type == ACT_FIND);
        editor_action(&game,(Action){ACT_LOT,TREE_OFFER+i});
        CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
    }
    CHECK(day_trees(d,-1) == TREE_LIMIT && d->kitchen.coins == coins);
    city_free(city);
    game.city = NULL;
}

static void pot_expansion(int homes, int meals, int limit)
{
    City *city = game.city;
    FirstDay *d = &game.day;
    int placed = day_slots(d,POTS);
    CHECK(placed == limit-6 && hit(640,369).type == ACT_BLOCK);
    grow_to(homes,meals);
    Action offer = hit(640,369);
    CHECK(offer.type == ACT_LOT && offer.value == pot_lot(placed));
    city->homes[homes-1].construction = 1;
    CHECK(city_pot_limit(city,d) == placed && hit(640,369).type == ACT_BLOCK);
    city->homes[homes-1].construction = 0;
    --city->homes[0].wish.served;
    CHECK(city_pot_limit(city,d) == placed && hit(640,369).type == ACT_BLOCK);
    editor_action(&game,offer);
    CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
    ++city->homes[0].wish.served;

    // Both pages of Expansion lead to the same shared pots. Additional
    // gift shops aren't required, and can't replace the original shop.
    press(424,72,ACT_CITY);
    if (limit == 18) press(780,625,ACT_CITY_PAGE);
    d->construction[FLOWER_LOT] = 1;
    CHECK(!city_pot_limit(city,d) && hit(421,80).type == ACT_BLOCK);
    d->construction[FLOWER_LOT] = 0;
    CHECK(city_pot_limit(city,d) == limit && !city_branch_count(city));
    CHECK(hit(365,80).value == GIFT_PAGE && hit(914,80).value == ORCHARD_PAGE);
    press(365,80,ACT_BUILD);
    CHECK(game.panel == BUILD_PANEL && game.build_page == GIFT_PAGE);
    CHECK(hit(640,369).value == offer.value);
}

static void pot_progression(void)
{
    expansion_town();
    City *city = game.city;
    FirstDay *d = &game.day;
    // Start before Full house, with the original Flower Shop alone.
    unsigned stamps = d->stamps;
    Cell perfume = d->lots[PERFUME_LOT];
    d->stamps = 0;
    d->lots[FIRST_POT] = d->lots[PERFUME_LOT] = (Cell){-1,-1};
    d->gifts[1] = (GiftOrder){0};
    CHECK(day_town(d,&game.town) && city_sync_story(city,&game.town));
    int balance = d->kitchen.coins;
    d->kitchen.coins = 0;
    editor_action(&game,(Action){ACT_BUILD,0});
    press(910,75,ACT_BUILD_PAGE);
    d->construction[FLOWER_LOT] = 1;
    CHECK(!city_pot_limit(city,d) && hit(640,369).type == ACT_BLOCK);
    d->construction[FLOWER_LOT] = 0;
    CHECK(city_pot_limit(city,d) == 6 && hit(385,566).type == ACT_BLOCK);
    Action previous = {0};
    for (int n = 0; n < 72; ++n) {
        if (n == 6) {
            CHECK(hit(640,369).type == ACT_BLOCK && !d->kitchen.coins);
            d->kitchen.coins = balance;
            d->stamps = stamps;
            grow_to(10,50);
            CHECK(hit(385,566).type == ACT_GIFT_EXPANSION);
            pot_expansion(15,100,12);
        } else if (n == 12) pot_expansion(25,200,18);
        else if (n == 18) pot_expansion(35,300,24);
        else if (n == 24) pot_expansion(45,400,30);
        else if (n == 30) pot_expansion(55,500,36);
        else if (n == 36) pot_expansion(65,600,42);
        else if (n == 42) pot_expansion(75,700,48);
        else if (n == 48) pot_expansion(85,800,54);
        else if (n == 54) pot_expansion(95,900,60);
        else if (n == 60) pot_expansion(105,1000,66);
        else if (n == 66) pot_expansion(115,1100,72);
        int lot = pot_lot(n), price = n < 6 ? 0 : 400;
        if (n >= 30) CHECK(lot == FIRST_CITY_POT+n-POT_COUNT);
        int coins = d->kitchen.coins, xp = d->kitchen.xp;
        CHECK(day_slots(d,POTS) == n && lot_prices[lot] == price);
        CHECK(hit(640,369).type == ACT_LOT && hit(640,369).value == lot);
        bool new_tier = price && n%6 == 0;
        if (new_tier) {
            d->kitchen.coins = 399;
            CHECK(hit(640,369).type == ACT_BLOCK);
            editor_action(&game,(Action){ACT_LOT,lot});
            CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
            d->kitchen.coins = 400;
        }
        if (n >= 36 && (n%6 == 0 || n%6 == 5)) {
            editor_action(&game,(Action){ACT_CLOSE,0});
            open_grid(POTS);
            if (n > 36) press(920,182,ACT_GARDEN_PAGE);
            press(1040,614,ACT_LOT);
        } else press(640,369,ACT_LOT);
        CHECK(game.tool == PLACE && game.preview.kind == FLOWER_POT && game.pot_offer == lot);
        game.pinned = true;
        game.preview = (Object){FLOWER_POT,27+n%6,n/6};
        Action confirm = hit(800,630);
        CHECK(confirm.type == ACT_CONFIRM && confirm.value == lot);
        if (new_tier) {
            editor_action(&game,previous);
            CHECK(game.tool == PLACE && day_slots(d,POTS) == n && d->kitchen.coins == 400);
            --city->homes[0].wish.served;
            CHECK(hit(800,630).type == ACT_BLOCK);
            editor_action(&game,confirm);
            ++city->homes[0].wish.served;
            CHECK(game.tool == PLACE && day_slots(d,POTS) == n && d->kitchen.coins == 400);
            d->kitchen.coins = 399;
            CHECK(hit(800,630).type == ACT_BLOCK);
            editor_action(&game,(Action){ACT_CONFIRM,0});
            CHECK(game.tool == PLACE && day_slots(d,POTS) == n && d->kitchen.coins == 399);
            d->kitchen.coins = coins;
        }
        editor_action(&game,confirm);
        CHECK(game.tool == BROWSE && day_slots(d,POTS) == n+1);
        CHECK(d->kitchen.coins == coins-price && d->kitchen.xp == xp+5);
        grid_controls(POTS);
        if (n == 47 || n == 53 || n == 59 || n == 65) last_page(POTS,day_lot_index(d,lot));
        previous = confirm;
        if (n >= 12) {
            int index = day_lot_index(d,lot);
            CHECK(pot_number(&game,index) == n+1 && day_pot_at(d,d->lots[lot]) == n);
            find_in_move_list(index);
            story_click(&game,index);
            CHECK(game.panel == PRODUCTION_PANEL && game.station == POTS && game.slot == job_slot(POTS,n));
            if (n >= 66) CHECK(lot == FIRST_CITY_POT+n-POT_COUNT && game.slot == 264+n-66 && !game.garden_page);
            else if (n >= 60) CHECK(lot == FIRST_CITY_POT+n-POT_COUNT && game.slot == 246+n-60 && !game.garden_page);
            else if (n >= 54) CHECK(lot == FIRST_CITY_POT+n-POT_COUNT && game.slot == 228+n-54 && !game.garden_page);
            else if (n >= 48) CHECK(lot == FIRST_CITY_POT+n-POT_COUNT && game.slot == 210+n-48 && !game.garden_page);
            else if (n >= 42) CHECK(lot == FIRST_CITY_POT+n-POT_COUNT && game.slot == 192+n-42 && !game.garden_page);
            else if (n >= 36) CHECK(lot == FIRST_CITY_POT+n-POT_COUNT && game.slot == 174+n-36 && !game.garden_page);
            editor_action(&game,(Action){ACT_CLOSE,0});
        }
        editor_action(&game,(Action){ACT_BUILD,0});
        press(910,75,ACT_BUILD_PAGE);
        editor_action(&game,(Action){ACT_LOT,lot});
        CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
    }
    CHECK(hit(640,369).type == ACT_BLOCK && day_placed(d,LAST_CITY_POT));
    grow_to(125,1200);
    press(385,566,ACT_GIFT_EXPANSION);
    CHECK(game.overview.page == 1 && hit(365,80).value == GIFT_PAGE);
    press(365,80,ACT_BUILD);
    CHECK(city_pot_limit(city,d) == 72 && hit(640,369).type == ACT_BLOCK && !city_branch_count(city));
    editor_action(&game,(Action){ACT_CLOSE,0});
    int last = day_lot_index(d,LAST_CITY_POT);
    last_page(POTS,last);
    CHECK(day_start(d,269,CUP_CORAL));
    CHECK(day_production_step(d,recipes[CUP_CORAL].seconds*SIM_HZ,false));
    CHECK(story_pot_target(&game,CUP_CORAL) == 71);
    editor_action(&game,(Action){ACT_PANTRY,0});
    editor_action(&game,(Action){ACT_FIND_POT,CUP_CORAL});
    CHECK(game.panel == NO_PANEL && game.find_left && game.find_index == last);

    // Both shops share the ripe pot, but only the originating shop can take us back.
    d->lots[PERFUME_LOT] = perfume;
    d->gifts[1].recipient = JUDY+1;
    CHECK(day_town(d,&game.town) && city_sync_story(city,&game.town));
    int shop = day_lot_index(d,PERFUME_LOT);
    story_click(&game,shop);
    press(974,474,ACT_FLOWER_STATION);
    CHECK(game.station == POTS && game.garden_page == 2 && hit(1127,312).value == 269);
    editor_action(&game,(Action){ACT_FLOWER_STATION,FLORIST});
    CHECK(game.station == POTS && game.garden_page == 2);
    press(820,614,ACT_FLOWER_STATION);
    CHECK(game.station == PERFUMERY && game.production_index == shop && !game.garden_page);
    city_free(city);
    game.city = NULL;
}

static Action place_button(void)
{
    CHECK(game.branch_preview && game.tool == PLACE);
    game.pinned = true;
    // Keep the northeast strip free for the numbered grills.
    for (int y = game.branch_station == GRILL ? 0 : 10; y < TOWN_SIZE+3*DAY_EDGE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            if (game.branch_moving && city_at(game.city,(Cell){x,y}) == game.branch_moving) continue;
            game.preview.x = x;
            game.preview.y = y;
            if (preview_result(&game) != PLACE_OK) continue;
            Action a = hit(catalog_rotatable(game.preview.kind) ? 958 : 800,634);
            CHECK(a.type == ACT_CONFIRM);
            return a;
        }
    CHECK(false);
    return (Action){0};
}

// Reopening Gifts starts both columns on page one. The next offer takes
// a row, so page before trying to buy shops 8–12 as well as after placing them.
static int open_gift_row(int x, int last, int number)
{
    editor_action(&game,(Action){ACT_BUILD,0});
    press(910,75,ACT_BUILD_PAGE);
    if (last == 2) return 566;
    if (last == 3) return 465+(number-2)*93;
    if (last == 4) return 445+(number-2)*64;
    if (last == 5) return 432+(number-2)*50;
    if (last == 6) return 426+(number-2)*40;
    if (last == 7) return 424+(number-2)*33;
    for (int page = 0; page < (number-2)/GIFT_ROWS; ++page) press(x+525,580,ACT_GIFT_PAGE);
    return 432+(number-2)%GIFT_ROWS*50;
}

static void gift_offers(int number)
{
    City *city = game.city;
    // Meal 700 changes Move to Next; later thresholds change Locations to Build.
    // Releasing a held button must do neither action.
    city_houses_step(city,HOUSE_VISIT+HOUSE_DOOR,false);
    const CityHome *diner = city_home(city,number-8);
    uint64_t meals = 100u*(number-1);
    CHECK(city_served(city) == meals-1 && civilian_hungry(diner));
    ++game.day.kitchen.stock[diner->wish.food];
    if (number == 8) {
        int y = open_gift_row(0,7,7);
        grid_down(550,y,ACT_GIFT_MOVE);
    } else {
        editor_action(&game,(Action){ACT_BUILD,0});
        press(910,75,ACT_BUILD_PAGE);
        press(424,72,ACT_CITY);
        grid_down(1058,340,ACT_CITY_LOCATIONS);
    }
    CHECK(city_deliver(city,diner->fish,diner->wish.offer,diner->wish.food,NULL));
    CHECK(city_served(city) == meals && city_occupied_homes(city) == 5u+10u*(number-1));
    Action changed = menus(&game,&art,false);
    if (number == 8) CHECK(changed.type == ACT_GIFT_PAGE);
    else CHECK(changed.type == ACT_BRANCH_BUILD && changed.value == branch_offer_key(GRILL,number));
    grid_release();
    if (number >= 9) {
        CHECK(game.panel == CITY_PANEL && game.overview.tab == CITY_GROWTH && !game.branch_preview);
        press(254,625,ACT_CLOSE);
    }
    int coins = game.day.kitchen.coins;
    CHECK(game.panel == BUILD_PANEL && game.build_page == GIFT_PAGE && !game.branch_preview);
    for (int i = 0; i < 2; ++i) {
        Station s = i ? PERFUMERY : FLORIST;
        GiftPage p = gift_page(&game,s,city_progress(city));
        CHECK(p.pages == (number >= 11 ? 4 : 3) && !p.index && p.first == 2 && p.last == 4 && p.offer == number);
        CHECK(!city_numbered(city,s,number) && hit(511*i+242,580).type == ACT_BLOCK);
    }

    // Leave the other column on shops 5-7 while following each offer to Expansion.
    CityHome *newest = city->homes+city_home_count(city)-1;
    press(525,580,ACT_GIFT_PAGE);
    press(1036,580,ACT_GIFT_PAGE);
    for (int i = 0; i < 2; ++i) {
        Station s = i ? PERFUMERY : FLORIST, other = i ? FLORIST : PERFUMERY;
        int x = 511*i, opposite = 511-x, y = 432+50*((number-2)%GIFT_ROWS);
        int pages = (number-2)/GIFT_ROWS-1;
        for (int j = 0; j < pages; ++j) press(x+525,580,ACT_GIFT_PAGE);
        Action route = hit(x+525,y);
        CHECK(route.type == ACT_GIFT_EXPANSION && route.value == branch_offer_key(s,number));
        CHECK(hit(x+475,y+50).type == ACT_BLOCK && hit(x+525,580).type == ACT_BLOCK);
        newest->construction = 1;
        editor_action(&game,route);
        CHECK(game.panel == BUILD_PANEL && hit(x+475,number == 8 ? 590 : 432).type == ACT_BRANCH_FIND);
        if (number == 11) CHECK(hit(x+475,532).type == ACT_BRANCH_FIND);
        else if (number >= 9) CHECK(hit(x+525,y).type == ACT_BLOCK);
        newest->construction = 0;
        editor_action(&game,route);
        CHECK(game.panel == CITY_PANEL && game.overview.tab == CITY_GROWTH && game.overview.page == 1);
        Action buy = hit(1058,484+72*i);
        CHECK(buy.type == ACT_BRANCH_BUILD && buy.value == route.value);
        editor_action(&game,buy);
        CHECK(game.branch_preview && game.branch_station == s && game.branch_number == number);
        editor_action(&game,(Action){ACT_CLOSE,0});
        CHECK(game.panel == CITY_PANEL && game.overview.page == 1);
        press(254,625,ACT_CLOSE);
        CHECK(game.panel == BUILD_PANEL && game.build_page == GIFT_PAGE);
        CHECK(hit(x+525,y).type == route.type && hit(x+525,y).value == route.value);
        Action fifth = hit(opposite+475,432);
        CHECK(fifth.type == ACT_BRANCH_FIND && city_branch(city,fifth.value) == city_numbered(city,other,5));
        for (int j = 0; j < pages; ++j) press(x+242,580,ACT_GIFT_PAGE);
        editor_action(&game,route);
        CHECK(game.panel == BUILD_PANEL && !game.branch_preview);
    }
    // All eight offers must be available together before the first purchase.
    press(424,72,ACT_CITY);
    for (int i = 0; i < 8; ++i) {
        if (i == 4) press(780,625,ACT_CITY_PAGE);
        Action buy = hit(1058,340+72*(i%4));
        CHECK(buy.type == ACT_BRANCH_BUILD && buy.value == branch_offer_key(chains[i],number));
    }
    press(254,625,ACT_CLOSE);
    CHECK(city_branch_count(city) == (size_t)(number-2)*8 && game.day.kitchen.coins == coins);
    editor_action(&game,(Action){ACT_CLOSE,0});
}

typedef struct { Action confirm, finish, move, send, open; } ShopClicks;

static void build_shops(int last, ShopClicks prior[8])
{
    City *city = game.city;
    FirstDay *d = &game.day;
    static const int prices[] = {5000,2500,2000,3000,6500,2500,7000,10000};
    // Reverse the display order. Purchase order is independent of the
    // Locations page, branch number and counter ID.
    for (int i = 7; i >= 0; --i) {
        Station s = chains[i];
        int y = 340+72*(i%4), price = prices[i];
        CHECK(branch_price(s) == price);
        bool gift = s == FLORIST || s == PERFUMERY;
        for (int n = city_locations(city,s,true)+1; n <= last; ++n) {
            if (gift) {
                int x = (i-6)*511;
                int row = open_gift_row(x,n,n);
                Action route = hit(x+(n == 2 ? 385 : 525),row);
                CHECK(route.type == ACT_GIFT_EXPANSION && route.value == branch_offer_key(s,n));
                editor_action(&game,route);
                press(254,625,ACT_CLOSE);
                CHECK(game.panel == BUILD_PANEL && game.build_page == GIFT_PAGE);
                editor_action(&game,route);
            } else {
                editor_action(&game,(Action){ACT_BUILD,0});
                press(424,72,ACT_CITY);
                if (i >= 4) press(780,625,ACT_CITY_PAGE);
            }
            CHECK(game.panel == CITY_PANEL && game.overview.page == (size_t)i/4);
            int coins = d->kitchen.coins;
            Action buy = hit(1058,y);
            CHECK(buy.type == ACT_BRANCH_BUILD && buy.value == branch_offer_key(s,n));
            CHECK(city_menu_offer(&game,s,(CityProgress){115,1100}) == n);
            editor_action(&game,(Action){ACT_BRANCH_BUILD,branch_offer_key(s,n+1)});
            CHECK(!game.branch_preview && game.panel == CITY_PANEL);
            if (n >= 3) {
                editor_action(&game,(Action){ACT_BRANCH_BUILD,branch_offer_key(s,n-1)});
                CHECK(!game.branch_preview && game.panel == CITY_PANEL);
                if (n == 3) CHECK(city_second(city,s)->construction);
                CityHome *newest = city->homes+city_home_count(city)-1;
                newest->construction = 1;
                Action locations = hit(1058,y);
                CHECK(locations.type == ACT_CITY_LOCATIONS && locations.value == (int)s);
                editor_action(&game,buy);
                CHECK(!game.branch_preview && game.panel == CITY_PANEL);
                newest->construction = 0;
                --city->homes[0].wish.served;
                CHECK(hit(1058,y).type == ACT_CITY_LOCATIONS);
                editor_action(&game,buy);
                CHECK(!game.branch_preview && game.panel == CITY_PANEL);
                ++city->homes[0].wish.served;
                editor_action(&game,locations);
                CHECK(game.overview.tab == CITY_GROWTH);
                d->clearing[0].ticks = d->clearing[1].ticks = 1;
                CHECK(hit(1058,y).type == ACT_BLOCK);
                editor_action(&game,buy);
                CHECK(!game.branch_preview && game.panel == CITY_PANEL);
                d->clearing[0].ticks = d->clearing[1].ticks = 0;
            }
            d->kitchen.coins = price-1;
            CHECK(hit(1058,y).type == ACT_BLOCK);
            editor_action(&game,buy);
            CHECK(!game.branch_preview && game.panel == CITY_PANEL);
            d->kitchen.coins = price;
            CHECK(hit(1058,y).type == ACT_BRANCH_BUILD && hit(1058,y).value == buy.value);
            editor_action(&game,buy);
            CHECK(game.branch_preview && game.branch_station == s && game.branch_number == n);
            CHECK(d->kitchen.coins == price);
            d->kitchen.coins = coins;
            if (s == GRILL && n == 3) {
                const CityBranch *second = city_second(city,s);
                CHECK(game.pinned && game.preview_flipped == second->facing && preview_result(&game) == PLACE_OK);
                CHECK(game.preview.x == second->at.x+footprints[KRUSTY_KRAB].w+1 && game.preview.y == second->at.y);
            }
            Action confirm = place_button();
            CHECK(confirm.value == -2*branch_target(s,n));
            if (n >= 3) {
                CHECK(prior[i].confirm.value != confirm.value);
                editor_action(&game,prior[i].confirm);
                CHECK(game.branch_preview && d->kitchen.coins == coins);
                --city->homes[0].wish.served;
                editor_action(&game,confirm);
                CHECK(game.branch_preview && d->kitchen.coins == coins && !city_numbered(city,s,n));
                ++city->homes[0].wish.served;
                d->kitchen.coins = price-1;
                editor_action(&game,confirm);
                CHECK(game.branch_preview && d->kitchen.coins == price-1 && !city_numbered(city,s,n));
                d->kitchen.coins = coins;
            }
            editor_action(&game,confirm);
            const CityBranch *b = city_numbered(city,s,n);
            CHECK(!game.branch_preview && b && b->number == n && b->station == s && d->kitchen.coins == coins-price);
            CHECK(b->slots == branch_slots(s) && b->construction == branch_duration(s));
            CHECK(branch_site_has(d->branch_sites,s,n));
            CHECK(!counter_location(city,counter_index(s,n)));
            CHECK(strstr(game.message,TextFormat("%s %d started!",chain_name(s),n)));
            restaurant_select(&game,b->id);
            CHECK(game.panel == RESTAURANT_PANEL);
            Action finish = hit(880,521);
            Action move = hit(460,520), send = hit(650,520);
            CHECK(finish.type == ACT_BRANCH_FINISH && move.type == ACT_BRANCH_MOVE && send.type == ACT_BRANCH_BUILDER);
            ShopClicks stale = prior[i];
            prior[i] = (ShopClicks){.confirm=confirm,.finish=finish,.move=move,.send=send};
            if (n == 2) {
                editor_action(&game,(Action){ACT_CLOSE,0});
                continue;
            }
            CHECK(city_work_slots(city,d) == (n == 3 ? 0 : 1));
            int jelly = d->jelly, cost = branch_skip_cost(b);
            editor_action(&game,stale.finish);
            editor_action(&game,stale.move);
            editor_action(&game,stale.send);
            editor_action(&game,(Action){ACT_BRANCH_WELCOME,branch_target(s,n)});
            CHECK(game.panel == RESTAURANT_PANEL && !d->builder && d->jelly == jelly && b->construction);
            editor_action(&game,move);
            CHECK(game.branch_preview && game.branch_moving == b->id && game.branch_number == n);
            editor_action(&game,(Action){ACT_CLOSE,0});
            CHECK(game.panel == RESTAURANT_PANEL && game.branch_selected == b->id);
            editor_action(&game,send);
            CHECK(d->builder == -branch_target(s,n));
            int index = (int)(b-city_branch(city,0));
            game.house_highlight = 0;
            editor_action(&game,(Action){ACT_BRANCH_FIND,index-1});
            CHECK(!game.house_highlight);
            editor_action(&game,(Action){ACT_RESIDENT,PATRICK});
            CHECK(game.activity_open);
            Rectangle popup = game.activity_box;
            Action find = hit(popup.x+100,popup.y+110);
            CHECK(find.type == ACT_BRANCH_FIND && find.value == index);
            editor_action(&game,find);
            CHECK(game.house_highlight && game.house_selected == b->id);
            restaurant_select(&game,b->id);
            editor_action(&game,send); // The same button now recalls Patrick.
            CHECK(game.panel == RESTAURANT_PANEL && d->builder == -branch_target(s,n));
            Action recall = hit(650,520);
            CHECK(recall.type == ACT_BRANCH_BUILDER && recall.value != send.value);
            editor_action(&game,recall);
            CHECK(!d->builder && game.panel == NO_PANEL);
            restaurant_select(&game,b->id);
            editor_action(&game,recall);
            CHECK(!d->builder && game.panel == RESTAURANT_PANEL);
            press(650,520,ACT_BRANCH_BUILDER);
            CHECK(d->builder == -branch_target(s,n));
            restaurant_select(&game,b->id);
            editor_action(&game,finish);
            CHECK(d->jelly == jelly-cost && !b->construction && !b->opening && !d->builder);
            CHECK(branch_sites_equal(game.pending_branch_open,branch_site_bit(s,n)));
            game.message_time = 0;
            restaurant_open_notice(&game);
            CHECK(!branch_sites_any(game.pending_branch_open) &&
                  strstr(game.message,TextFormat("%s %d is open",chain_name(s),n)));
            if (n > 3) {
                editor_action(&game,stale.open);
                CHECK(game.panel == RESTAURANT_PANEL);
            }
            prior[i].open = hit(873,521);
            CHECK(prior[i].open.type == ACT_BRANCH_WELCOME && prior[i].open.value == branch_target(s,n));
            CHECK(!branch_site_has(d->branch_sites,s,n) && !city_branch_welcome(city,b->id));
            editor_action(&game,prior[i].open);
            CHECK(game.panel == PRODUCTION_PANEL && game.branch_selected == b->id && game.station == s);
            editor_action(&game,finish);
            editor_action(&game,prior[i].open);
            CHECK(game.panel == PRODUCTION_PANEL && d->jelly == jelly-cost && !branch_sites_any(game.pending_branch_open));
            editor_action(&game,(Action){ACT_CLOSE,0});
            if (n == 3) {
                CHECK(city_second(city,s)->construction && city_branches_step(city,branch_duration(s),false));
                if (s == GRILL) CHECK(city_branch_welcome(city,city_second(city,s)->id));
            }
        }
    }
    CHECK(city_branch_count(city) == (size_t)(last-1)*8 && city_branches_valid(city,&game.town));
}

static void numbered_controls(int last)
{
    City *city = game.city;
    game.day.kelp_furry = 1;
    for (int i = 0; i < 8; ++i) {
        Station s = chains[i];
        const CityBranch *b = city_numbered(city,s,last);
        CHECK(b && city_locations(city,s,false) == last);
        editor_action(&game,(Action){ACT_BUILD,0});
        press(424,72,ACT_CITY);
        if (i >= 4) press(780,625,ACT_CITY_PAGE);
        CHECK(!city_menu_offer(&game,s,city_progress(city)));
        CHECK(city_menu_offer(&game,s,(CityProgress){35,300}) == (last == 3 ? 4 : 0));
        CHECK(city_menu_offer(&game,s,(CityProgress){45,400}) == (last < 5 ? last+1 : 0));
        CHECK(city_menu_offer(&game,s,(CityProgress){55,500}) == (last < 6 ? last+1 : 0));
        CHECK(city_menu_offer(&game,s,(CityProgress){65,600}) == (last < 7 ? last+1 : 0));
        CHECK(city_menu_offer(&game,s,(CityProgress){75,700}) == (last < 8 ? last+1 : 0));
        CHECK(city_menu_offer(&game,s,(CityProgress){85,800}) == (last < 9 ? last+1 : 0));
        CHECK(city_menu_offer(&game,s,(CityProgress){95,900}) == (last < 10 ? last+1 : 0));
        CHECK(city_menu_offer(&game,s,(CityProgress){105,1000}) == (last < 11 ? last+1 : 0));
        CHECK(city_menu_offer(&game,s,(CityProgress){115,1100}) == (last < 12 ? last+1 : 0));
        CHECK(city_menu_offer(&game,s,(CityProgress){125,1200}) == (last < 12 ? last+1 : 0));
        editor_action(&game,(Action){ACT_BRANCH_BUILD,branch_offer_key(s,last+1)});
        editor_action(&game,(Action){ACT_BRANCH_BUILD,branch_offer_key(s,last)});
        CHECK(!game.branch_preview);
        press(1058,340+72*(i%4),ACT_CITY_LOCATIONS);
        CityPage v;
        city_menu_page(&game,&v);
        size_t pages = (last+CITY_ROWS-1)/CITY_ROWS;
        CHECK(v.pages == 8*pages && v.page == i*pages && v.items[0] == (int)s);
        CHECK(v.count == (last > CITY_ROWS ? CITY_ROWS : last));
        CHECK(hit(1058,258).type == ACT_CITY_SHOP && hit(1058,258).value == (int)s);
        for (int n = 2; n <= last; ++n) {
            int row = (n-1)%CITY_ROWS;
            if (!row) {
                Action old = hit(1058,540);
                CHECK(old.type == ACT_BRANCH_FIND);
                press(1000,186,ACT_CITY_PAGE);
                city_menu_page(&game,&v);
                int remaining = last-n+1;
                CHECK(v.page == i*pages+(n-1)/CITY_ROWS && v.count == (remaining > CITY_ROWS ? CITY_ROWS : remaining));
                CHECK(hit(1000,186).type == (remaining > CITY_ROWS ? ACT_CITY_PAGE : ACT_BLOCK));
                editor_action(&game,old);
                CHECK(game.panel == CITY_PANEL && game.overview.page == v.page);
                for (int j = v.count; j < CITY_ROWS; ++j) CHECK(hit(1058,258+94*j).type == ACT_BLOCK);
                CHECK(hit(1058,625).type == ACT_HOUSES);
            }
            Action locate = hit(1058,258+94*row);
            CHECK(locate.type == ACT_BRANCH_FIND && v.items[row] == STATION_COUNT+locate.value);
            CHECK(city_branch(city,locate.value) == city_numbered(city,s,n));
        }
        int bottom = 258+94*((last-1)%CITY_ROWS);
        Action locate = hit(1058,bottom);
        press(i == 7 ? 500 : 780,625,ACT_CITY_PAGE);
        editor_action(&game,locate);
        CHECK(game.panel == CITY_PANEL && game.overview.page != v.page);
        press(i == 7 ? 780 : 500,625,ACT_CITY_PAGE);
        press(1058,bottom,ACT_BRANCH_FIND);
        CHECK(game.house_highlight && game.house_selected == b->id);
        restaurant_select(&game,b->id);
        CHECK(game.panel == PRODUCTION_PANEL && game.branch_selected == b->id);
        Action relocate = hit(340,132);
        CHECK(relocate.type == ACT_BRANCH_MOVE && relocate.value == branch_target(s,last));
        game.branch_selected = city_numbered(city,s,last-1)->id;
        editor_action(&game,relocate);
        CHECK(!game.branch_preview && game.panel == PRODUCTION_PANEL);
        game.branch_selected = b->id;
        editor_action(&game,relocate);
        CHECK(game.branch_preview && game.branch_number == last && game.branch_moving == b->id);
        editor_action(&game,(Action){ACT_CLOSE,0});
        CHECK(game.panel == PRODUCTION_PANEL && game.branch_selected == b->id && game.station == s);
        int counter = counter_index(s,last);
        CHECK(counter == (i < 5 ? 5*(last-1)+1+i : 0));
        CHECK(selected_counter(&game) == counter);
        CHECK((hit(1114,35).type == ACT_COUNTER) == (counter != 0));
        if (counter) {
            CHECK(!strcmp(counter_title(city,counter),TextFormat("%s %d",chain_name(s),last)));
            editor_action(&game,(Action){ACT_COUNTER,counter_index(s,last-1)});
            CHECK(game.panel == PRODUCTION_PANEL);
            press(1114,35,ACT_COUNTER);
            CHECK(game.panel == COUNTER_PANEL && game.counter.location == b->id);
            if (s == GRILL) {
                game.day.kitchen.stock[BURGER] = 10;
                editor_action(&game,(Action){ACT_COUNTER_STOCK,BURGER});
                CHECK(game.panel == COUNTER_EDIT_PANEL && counter_review_current(&game));
                Action stock = hit(730,540);
                CHECK(stock.type == ACT_COUNTER_CONFIRM);
                game.branch_selected = city_numbered(city,s,last-1)->id;
                editor_action(&game,stock);
                CHECK(!counter_review_current(&game) && game.day.kitchen.stock[BURGER] == 10);
                game.branch_selected = b->id;
                editor_action(&game,stock);
                CHECK(game.day.kitchen.stock[BURGER] == 9 && counter_count(city,counter,BURGER) == 1 &&
                      !counter_count(city,COUNTER_GRILL_2,BURGER) && !counter_count(city,COUNTER_GRILL,BURGER));
            }
            editor_action(&game,(Action){ACT_CLOSE,0});
        } else if (s == FLORIST || s == PERFUMERY) {
            press(960,472,ACT_FLOWER_STATION);
            CHECK(game.station == POTS && !game.branch_selected && game.house_selected == b->id);
            Action back = hit(820,614);
            CHECK(back.type == ACT_FLOWER_STATION);
            game.house_selected = city_numbered(city,s,last-1)->id;
            editor_action(&game,back);
            CHECK(game.station == POTS && !game.branch_selected);
            game.house_selected = b->id;
            press(820,614,ACT_FLOWER_STATION);
            CHECK(game.station == s && game.branch_selected == b->id);
        }
        editor_action(&game,(Action){ACT_CLOSE,0});
        if (s != FLORIST && s != PERFUMERY) continue;
        int original = day_lot_index(&game.day,s == FLORIST ? FLOWER_LOT : PERFUME_LOT);
        editor_action(&game,(Action){ACT_BUILD,0});
        press(910,75,ACT_BUILD_PAGE);
        // The tall gift columns still leave room for the original shops,
        // the next free pot and the two lines below the numbered shops.
        CHECK(hit(640,369).type == ACT_LOT && hit(640,369).value == pot_lot(1));
        CHECK(hit(s == FLORIST ? 475 : 986,618).type == ACT_BLOCK);
        CHECK(hit(s == FLORIST ? 475 : 986,644).type == ACT_BLOCK);
        press(s == FLORIST ? 231 : 913,369,ACT_FIND);
        CHECK(game.panel == NO_PANEL && game.find_left && game.find_index == original);
        editor_action(&game,(Action){ACT_BUILD,0});
        press(910,75,ACT_BUILD_PAGE);
        press(s == FLORIST ? 381 : 1063,369,ACT_MOVE);
        CHECK(game.tool == PLACE && game.moving == original && !game.branch_preview);
        editor_action(&game,(Action){ACT_CLOSE,0});
        for (int n = 2; n <= last; ++n) {
            int x = (i-6)*511, y = open_gift_row(x,last,n);
            const CityBranch *shop = city_numbered(city,s,n);
            if (n >= 8) {
                // The old Expansion link now points at an owned address. After
                // paging back neither button can act on its hidden shop.
                editor_action(&game,(Action){ACT_GIFT_EXPANSION,branch_offer_key(s,n)});
                CHECK(game.panel == BUILD_PANEL);
                Action find = hit(x+475,y), move = hit(x+570,y);
                CHECK(find.type == ACT_BRANCH_FIND && move.type == ACT_GIFT_MOVE && find.value == move.value);
                CHECK(city_branch(city,find.value) == shop);
                CHECK(hit(x+475,532).type == (last >= 10 && n <= 10 ? ACT_BRANCH_FIND : ACT_BLOCK));
                press(x+242,580,ACT_GIFT_PAGE);
                editor_action(&game,find);
                editor_action(&game,move);
                CHECK(game.panel == BUILD_PANEL && !game.branch_preview);
                press(x+525,580,ACT_GIFT_PAGE);
            }
            press(x+475,y,ACT_BRANCH_FIND);
            CHECK(game.panel == NO_PANEL && game.house_highlight && game.house_selected == shop->id);
            y = open_gift_row(x,last,n);
            press(x+570,y,ACT_GIFT_MOVE);
            CHECK(game.branch_number == n && game.branch_moving == shop->id);
            int coins = game.day.kitchen.coins;
            Action move = place_button();
            CHECK(move.value == -2*branch_target(s,n)-1);
            Cell at = {game.preview.x,game.preview.y};
            game.branch_number = n == 2 ? 3 : n-1;
            editor_action(&game,(Action){ACT_CONFIRM,0});
            CHECK(game.branch_preview && city_at(city,at) != shop->id);
            game.branch_number = n;
            editor_action(&game,move);
            CHECK(!game.branch_preview && city_at(city,at) == shop->id && game.day.kitchen.coins == coins);
        }
    }
}

static void shop_blocks(int row)
{
    for (int column = 0; column < 4; ++column) open_land((Cell){column,row});
}

static void shop_progression(void)
{
    expansion_town();
    game.day.kitchen.coins = 900000;
    game.day.jelly = 600;
    City *city = game.city;
    ShopClicks prior[8] = {0};
    grow_to(25,200);
    build_shops(3,prior);
    numbered_controls(3);
    grow_to(35,300);
    build_shops(4,prior);
    numbered_controls(4);
    CHECK(city_branch_count(city) == 24 && city_branches_valid(city,&game.town));
    grow_to(45,400);
    build_shops(5,prior);
    numbered_controls(5);
    CHECK(city_branch_count(city) == 32 && city_branches_valid(city,&game.town));
    grow_to(55,500);
    build_shops(6,prior);
    CityMilestone next = city_milestone(city_progress(city),0);
    CHECK(next.locations == 7 && next.goal.homes == 65 && next.goal.meals == 600);
    numbered_controls(6);
    CHECK(city_branch_count(city) == 40 && city_branches_valid(city,&game.town));
    grow_to(65,600);
    shop_blocks(4);
    build_shops(7,prior);
    next = city_milestone(city_progress(city),0);
    CHECK(next.locations == 8 && next.goal.homes == 75 && next.goal.meals == 700);
    CHECK(PLOT_COUNT+city_plot_allowance(next.goal) == 96);
    CHECK(STORY_TREES+city_tree_allowance(next.goal) == 192 && POT_COUNT+city_pot_allowance(next.goal) == 48);
    grow_to(75,699); // Exercise seven shops without an eighth offer.
    numbered_controls(7);
    CHECK(city_branch_count(city) == 48 && city_branches_valid(city,&game.town));
    gift_offers(8);
    build_shops(8,prior);
    next = city_milestone(city_progress(city),0);
    CHECK(next.station == STATION_COUNT && next.locations == 9);
    CHECK(next.goal.homes == 85 && next.goal.meals == 800);
    CHECK(PLOT_COUNT+city_plot_allowance(next.goal) == 108);
    CHECK(STORY_TREES+city_tree_allowance(next.goal) == 216 && POT_COUNT+city_pot_allowance(next.goal) == 54);
    grow_to(85,799);
    numbered_controls(8);
    CHECK(city_branch_count(city) == 56 && city_branches_valid(city,&game.town));
    gift_offers(9);
    int coins = game.day.kitchen.coins;
    build_shops(9,prior);
    CHECK(game.day.kitchen.coins == coins-38500);
    CityMilestone preview = city_milestone(city_progress(city),0);
    CHECK(preview.station == STATION_COUNT && preview.locations == 10);
    CHECK(preview.goal.homes == 95 && preview.goal.meals == 900);
    CHECK(PLOT_COUNT+city_plot_allowance(preview.goal) == 120);
    CHECK(STORY_TREES+city_tree_allowance(preview.goal) == 240 && POT_COUNT+city_pot_allowance(preview.goal) == 60);
    shop_blocks(5);
    grow_to(95,899);
    numbered_controls(9);
    CHECK(city_branch_count(city) == 64 && city_branches_valid(city,&game.town));
    gift_offers(10);
    coins = game.day.kitchen.coins;
    build_shops(10,prior);
    CHECK(game.day.kitchen.coins == coins-38500);
    preview = city_milestone(city_progress(city),0);
    CHECK(preview.station == STATION_COUNT && preview.locations == 11);
    CHECK(preview.goal.homes == 105 && preview.goal.meals == 1000);
    CHECK(PLOT_COUNT+city_plot_allowance(preview.goal) == 132);
    CHECK(STORY_TREES+city_tree_allowance(preview.goal) == 264 && POT_COUNT+city_pot_allowance(preview.goal) == 66);
    numbered_controls(10);
    CHECK(city_branch_count(city) == 72 && city_branches_valid(city,&game.town));
    shop_blocks(6);
    grow_to(105,999);
    gift_offers(11);
    coins = game.day.kitchen.coins;
    build_shops(11,prior);
    CHECK(game.day.kitchen.coins == coins-38500);
    preview = city_milestone(city_progress(city),0);
    CHECK(preview.station == STATION_COUNT && preview.locations == 12);
    CHECK(preview.goal.homes == 115 && preview.goal.meals == 1100);
    CHECK(PLOT_COUNT+city_plot_allowance(preview.goal) == 144);
    CHECK(STORY_TREES+city_tree_allowance(preview.goal) == 288 && POT_COUNT+city_pot_allowance(preview.goal) == 72);
    numbered_controls(11);
    CHECK(city_branch_count(city) == 80 && city_branches_valid(city,&game.town));
    shop_blocks(7);
    grow_to(115,1099);
    gift_offers(12);
    coins = game.day.kitchen.coins;
    build_shops(12,prior);
    CHECK(game.day.kitchen.coins == coins-38500);
    preview = city_milestone(city_progress(city),0);
    CHECK(preview.station == STATION_COUNT && preview.locations == 13);
    CHECK(preview.goal.homes == 125 && preview.goal.meals == 1200);
    // The next goal adds no more plots, trees or pots.
    CHECK(PLOT_COUNT+city_plot_allowance(preview.goal) == 144);
    CHECK(STORY_TREES+city_tree_allowance(preview.goal) == 288 && POT_COUNT+city_pot_allowance(preview.goal) == 72);
    numbered_controls(12);
    CHECK(city_branch_count(city) == 88 && city_branches_valid(city,&game.town));
    city_free(city);
    game.city = NULL;
}

// Search in design units; hit() rounds through whole pixels at 640 x 360.
static Action project_hit(ActionType type, int value)
{
    for (int y = 12; y < VIEW_H; y += 24)
        for (int x = 12; x < VIEW_W; x += 24) {
            Action a = hit(x,y);
            if (a.type == type && (value < 0 || a.value == value)) return a;
        }
    return (Action){0};
}

static Action project_press(ActionType type, int value)
{
    Action a = project_hit(type,value);
    if (!a.type) fprintf(stderr,"Missing action %d:%d on panel %d\n",type,value,game.panel);
    CHECK(a.type == type);
    editor_action(&game,a);
    return a;
}

static void pennant_controls(City *city)
{
    const CityPennant *p = city_pennant(city,0);
    CHECK(p && !p->placed && pennant_key(&game,p->id) == 1 && decoration_count(&game) == 1);
    CityId id = p->id;
    Cell first = {27,1}, next = {31,1}; // Clear northeast strip in expansion_town.
    int coins = game.day.kitchen.coins;
    project_press(ACT_PENNANT_RESTORE,1);
    CHECK(game.tool == PLACE && game.preview.kind == FESTIVAL_PENNANTS && id > UINT32_MAX);
    CHECK(game.pennant_moving == id && !game.pinned && !game.preview_flipped);
    project_press(ACT_FLIP,0);
    game.preview.x = first.x;
    game.preview.y = first.y;
    game.pinned = true;
    project_press(ACT_CONFIRM,-1);
    CHECK(p->placed && p->facing == 1 && city_at(city,first) == id && !decoration_count(&game));
    pennant_select(&game,id);
    CHECK(game.panel == PENNANT_PANEL && game.pennant_selected == id);
    project_press(ACT_PENNANT_MOVE,1);
    CHECK(game.pinned && game.preview_flipped == 1);
    game.dirty = false;
    game.preview.x = next.x;
    project_press(ACT_FLIP,0);
    CHECK(!game.preview_flipped);
    project_press(ACT_CLOSE,0);
    CHECK(!game.dirty && !game.pennant_moving && p->facing == 1 && city_at(city,first) == id && !city_at(city,next));
    if (game.panel == NO_PANEL) pennant_select(&game,id);
    project_press(ACT_PENNANT_MOVE,1);
    game.preview.x = next.x;
    project_press(ACT_CONFIRM,-1);
    CHECK(game.dirty && !city_at(city,first) && city_at(city,next) == id && p->facing == 1);
    pennant_select(&game,id);
    project_press(ACT_PENNANT_STORE,1);
    CHECK(!p->placed && !city_at(city,next) && p->facing == 1 && decoration_count(&game) == 1);
    project_press(ACT_BUILD,0);
    project_press(ACT_BUILD_PAGE,2); // Decor
    project_press(ACT_BUILD_PAGE,STORAGE_PAGE);
    project_press(ACT_PENNANT_RESTORE,1);
    CHECK(game.preview_flipped == 1 && game.pennant_moving == id);
    project_press(ACT_CLOSE,0);
    CHECK(!p->placed && !game.pennant_moving && game.day.kitchen.coins == coins);
}

static void project_progression(void)
{
    expansion_town();
    City *city = game.city;
    city->next_id = UINT64_C(0x100000000); // A prize key must fit even when its ID cannot.
    game.day.wishes[DAVE].served = 1; // Story diners share the same dishes.
    grow_to(14,100);
    project_press(ACT_BUILD,0);
    project_press(ACT_CITY,0);
    project_press(ACT_CITY_TAB,CITY_PROJECTS);
    CHECK(game.overview.tab == CITY_PROJECTS && !project_hit(ACT_FESTIVAL_ACCEPT,-1).type);
    grow_to(15,99);
    CHECK(!project_hit(ACT_FESTIVAL_ACCEPT,-1).type);
    // Let grow_to initialize a valid wish profile for each of the three favorites.
    static const int dishes[] = {BURGER,SALAD,TOAST};
    for (int i = 0; i < 15; ++i) {
        city->homes[i].favorite = dishes[i%3];
        city->homes[i].wish = (CivilianWish){0};
    }
    grow_to(15,100);
    city_houses_step(city,HOUSE_DOOR,false);
    Action accept = project_press(ACT_FESTIVAL_ACCEPT,-1);
    CHECK(game.dirty && festival_active(city) && festival_active(city)->started == 100);
    project_press(ACT_FESTIVAL_STOP,-1);
    CHECK(game.overview.project == PROJECT_CANCEL && festival_active(city));
    project_press(ACT_CLOSE,0);
    CHECK(game.overview.project == PROJECT_MENU && festival_active(city));
    project_press(ACT_FESTIVAL_STOP,-1);
    project_press(ACT_FESTIVAL_CANCEL,-1);
    CHECK(!festival_active(city) && !city_pennant_count(city));
    project_press(ACT_CITY_TAB,CITY_DEMAND);
    editor_action(&game,accept);
    CHECK(!festival_active(city) && game.overview.tab == CITY_DEMAND);
    project_press(ACT_CITY_TAB,CITY_PROJECTS);
    project_press(ACT_FESTIVAL_ACCEPT,-1);
    Action dish = project_press(ACT_CITY_DISH,-1);
    CityPage v;
    city_menu_page(&game,&v);
    CHECK(game.overview.tab == CITY_PROJECTS && game.overview.dish == dish.value && (unsigned)dish.value < FOOD_COUNT);
    CHECK(v.count == 4 && v.pages == 2);
    CHECK(!v.demand.dish[dish.value].story && v.demand.dish[dish.value].civilians == 5);
    for (int i = 0; i < v.count; ++i) CHECK(v.diners[i].fish && v.diners[i].food == dish.value);
    project_press(ACT_CLOSE,0);
    CHECK(game.panel == CITY_PANEL && game.overview.tab == CITY_PROJECTS && game.overview.dish == -1);

    for (int i = 0; i < 12; ++i) {
        if (i == 11) {
            CHECK(!project_hit(ACT_FESTIVAL_CLAIM,-1).type);
            project_press(ACT_FESTIVAL_LOG,-1);
            for (size_t page = 0; page < 3; ++page) {
                if (page) project_press(ACT_CITY_PAGE,1);
                city_menu_page(&game,&v);
                CHECK(game.overview.project == PROJECT_LOG && v.festival.count == 11);
                CHECK(v.page == page && v.pages == 3 && v.count == (page == 2 ? 3 : 4));
            }
            project_press(ACT_CLOSE,0);
            CHECK(game.overview.project == PROJECT_MENU && !game.overview.page);
        }
        CityHome *h = city->homes+i;
        ++game.day.kitchen.stock[h->wish.food];
        CHECK(city_deliver(city,h->fish,h->wish.offer,h->wish.food,NULL));
    }
    city_menu_page(&game,&v);
    CHECK(v.festival.count == 12 && festival_progress(&v.festival).complete && city_served(city) == 112);
    Action claim = project_press(ACT_FESTIVAL_CLAIM,-1);
    CHECK(game.panel == BUILD_PANEL && game.build_page == STORAGE_PAGE && !festival_active(city));
    editor_action(&game,claim);
    CHECK(city_pennant_count(city) == 1);
    pennant_controls(city);
    city_free(city);
    game.city = NULL;
}

static void draw_page(void)
{
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.zoom=view.scale});
    menus(&game,&art,true);
    EndMode2D();
    EndDrawing();
}

// The header reads the column values only on the drawing pass.
static int draw_wishes(void)
{
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(640,360,"Live wishes");
    if (!IsWindowReady()) return 77;
    CHECK(IsWindowState(FLAG_WINDOW_HIDDEN) && art_load(&art));
    FirstDay *d = &game.day;
    d->learned[0] = recipes[CROUTONS].did;
    d->learned[1] = recipes[SEA_SIR_SALAD].did;
    d->wishes[SPONGEBOB].food = game.city->homes[1].wish.food = BANANA_BREAD;
    CHECK(outfit_earn(d,OUTFIT_ABRASIVE) && outfit_wear(d,SPONGEBOB,OUTFIT_ABRASIVE));
    CHECK(day_special_wish(d,SPONGEBOB));
    press(509,130,ACT_CITY_TAB);
    CHECK(game.overview.tab == CITY_DEMAND && game.overview.dish == -1);
    press(765,190,ACT_CITY_FILTER);
    for (int stock = 1; stock <= 2; ++stock) {
        d->kitchen.stock[BANANA_BREAD] = stock;
        CityPage v;
        city_menu_page(&game,&v);
        CHECK(v.count == 2 && v.items[1] == BANANA_BREAD);
        CHECK(v.demand.dish[BANANA_BREAD].spare == stock-1);
        draw_page();
        press(303,384,ACT_CITY_DISH);
        city_menu_page(&game,&v);
        CHECK(v.count == 1 && v.diners[0].address == 2 && v.demand.dish[BANANA_BREAD].make == (stock == 1));
        draw_page();
        press(232,625,ACT_CLOSE);
    }
    art_unload(&art);
    CloseWindow();
    return 0;
}

int main(int argc, char **argv)
{
    view = viewport_fit(640,360);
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
    city->home_capacity = city->home_count = 115;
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
    if (argc == 2 && !strcmp(argv[1],"--draw")) {
        int result = draw_wishes();
        city_free(city);
        return result;
    }
    press(783,623,ACT_CITY_PAGE);
    CHECK(game.overview.page == 1);
    press(1014,623,ACT_HOUSES);
    CHECK(game.panel == HOUSES_PANEL);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == CITY_PANEL && game.overview.page == 1);
    press(509,130,ACT_CITY_TAB);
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
    press(509,130,ACT_CITY_TAB);
    press(765,190,ACT_CITY_FILTER);
    press(303,301,ACT_CITY_DISH);
    for (int i = 0; i < 30; ++i) editor_action(&game,(Action){ACT_CITY_PAGE,1});
    CHECK(game.overview.page == 28);
    for (size_t i = 2; i < city->home_count; ++i) homes[i].wish.wait = 1;
    CityPage v;
    city_menu_page(&game,&v);
    CHECK(!v.page && v.count == 1 && v.diners[0].fish == homes[1].fish);
    press(871,357,ACT_CITY_HOME);
    CHECK(game.panel == NO_PANEL && game.house_selected == homes[1].id && game.house_highlight);
    editor_action(&game,(Action){ACT_BUILD,0});
    press(424,72,ACT_CITY);
    press(771,130,ACT_CITY_TAB);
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
    garden_progression();
    orchard_progression();
    pot_progression();
    shop_progression();
    project_progression();
    return 0;
}
