#include "core/dishes.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/preferences.h"
#include "core/quests.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static void absent(FirstDay d)
{
    CHECK(day_valid(&d) && !day_present(&d,PEARL) && !day_hungry(&d,PEARL));
    CHECK(!day_work_unlocked(&d,PEARL) && !day_allowance_start(&d));
    CHECK(!d.pearl_line && d.pearl_rent == PEARL_RENT_TICKS && day_rent_left(&d,PEARL) == -1);
    CHECK(d.wishes[PEARL].food == BURGER && !day_take_rent(&d,PEARL));
    d.pearl_line = 1;
    CHECK(!day_valid(&d));
    d.pearl_line = 0;
    --d.pearl_rent;
    CHECK(!day_valid(&d));
    ++d.pearl_rent;
    d.visits[PEARL] = -1;
    CHECK(!day_valid(&d));
    d.visits[PEARL] = 0;
    d.wishes[PEARL].food = SALAD;
    CHECK(!day_valid(&d));
}

static FirstDay construct(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    absent(d);
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.coins = 2000;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    d.kitchen.xp = 800;
    CHECK(!day_unlocked(&d,ANCHOR_LOT));
    CHECK(day_begin_build(&d,&t,(Object){BAKERY,20,9},0) && !day_unlocked(&d,ANCHOR_LOT));
    CHECK(day_build_step(&d,build_ticks(BAKERY_LOT)));
    Object house = {ANCHOR_HOME,9,9};
    CHECK(lot_kinds[ANCHOR_LOT] == ANCHOR_HOME && lot_prices[ANCHOR_LOT] == 720);
    CHECK(footprints[ANCHOR_HOME].w == 2 && footprints[ANCHOR_HOME].h == 5);
    d.kitchen.xp = 799;
    CHECK(!day_unlocked(&d,ANCHOR_LOT) && !day_begin_build(&d,&t,house,0));
    d.kitchen.xp = 800;
    d.kitchen.coins = 719;
    CHECK(day_unlocked(&d,ANCHOR_LOT) && !day_begin_build(&d,&t,house,0));
    ++d.kitchen.coins;
    CHECK(day_begin_build(&d,&t,house,0) && !d.kitchen.coins && !day_unlocked(&d,ANCHOR_LOT));
    int index = day_lot_index(&d,ANCHOR_LOT);
    CHECK(index >= 0 && town_at(&t,footprints,(Cell){10,13}) == index);
    CHECK(day_move_facing(&d,&t,index,(Cell){9,9},3) && town_at(&t,footprints,(Cell){13,10}) == index);
    CHECK(d.construction[ANCHOR_LOT] == 300*SIM_HZ && day_skip_cost(&d,ANCHOR_LOT) == 10);
    absent(d);
    FirstDay skip = d;
    CHECK(day_skip_build(&skip,ANCHOR_LOT) && skip.pearl_line == 1 && day_valid(&skip));
    CHECK(!day_skip_build(&skip,ANCHOR_LOT) && skip.kitchen.xp == 810);
    CHECK(!day_build_step(&d,300*SIM_HZ-1) && d.kitchen.xp == 800 && day_population(&d) == 3);
    FirstDay offline = d;
    offline.saved_at = 100;
    offline.saved_fast = true;
    uint64_t opened = UINT64_C(1) << ANCHOR_LOT;
    CHECK(day_elapsed(&offline,101) == opened && offline.pearl_line == 1);
    CHECK(offline.pearl_rent == PEARL_RENT_TICKS-19 && offline.kitchen.xp == 810 && day_valid(&offline));
    offline.pearl_line = 3;
    CHECK(!day_elapsed(&offline,INT64_MAX) && offline.pearl_line == 3 && !offline.pearl_rent);
    CHECK(offline.visits[PEARL] == -1 && offline.wishes[PEARL].food == BURGER && day_valid(&offline));
    day_init(&offline);
    absent(offline);

    CHECK(day_build_step(&d,1) == opened && d.pearl_line == 1 && day_valid(&d));
    CHECK(d.kitchen.xp == 810 && day_population(&d) == 4 && day_plot_limit(&d) == START_PLOTS);
    CHECK(day_tenant(ANCHOR_LOT) == PEARL && day_home_lot(PEARL) == ANCHOR_LOT);
    CHECK(!strcmp(resident_names[PEARL],"Pearl") && day_hungry(&d,PEARL));
    CHECK(day_present(&d,KRABS) && day_home_lot(KRABS) == -1 && day_rent_left(&d,KRABS) == -1);
    CHECK(d.pearl_rent == 3600*SIM_HZ && d.wishes[PEARL].food == BURGER);
    d.pearl_line = PEARL_LINES;
    CHECK(day_valid(&d) && !day_work_unlocked(&d,PEARL) && !day_allowance_start(&d));
    ++d.pearl_line;
    CHECK(!day_valid(&d));
    d.pearl_line = -1;
    CHECK(!day_valid(&d));
    d.pearl_line = 0;
    CHECK(day_move_facing(&d,&t,index,(Cell){10,9},2));
    CHECK(!day_build_step(&d,1) && !d.pearl_line && d.kitchen.xp == 810 && day_valid(&d));
    return d;
}

static void rent(FirstDay d)
{
    CHECK(day_work_start(&d,KRABS) && day_work_enter(&d,KRABS));
    day_step(&d,PEARL_RENT_TICKS-1);
    CHECK(day_rent_left(&d,PEARL) == 1 && !day_take_rent(&d,PEARL));
    CHECK(day_step(&d,1) && d.visits[PEARL] == -1 && !d.visits[KRABS]);
    CHECK(!day_take_rent(&d,KRABS) && day_take_rent(&d,PEARL) && !day_take_rent(&d,PEARL));
    CHECK(d.kitchen.coins == 60 && d.kitchen.xp == 818 && d.pearl_rent == PEARL_RENT_TICKS);
    CHECK(d.visits[PEARL] == -1 && d.work[KRABS].phase == WORK_READY && day_valid(&d));
    d.visits[PEARL] = VISIT_TICKS;
    day_wish_step(&d,1);
    CHECK(!d.wish_age[PEARL] && day_valid(&d));
    d.visits[PEARL] = 0;
    d.wish_age[PEARL] = WISH_TICKS-1;
    CHECK(day_wish_step(&d,1) == (1u<<PEARL));
    CHECK((d.wishes[PEARL].food == SALAD || d.wishes[PEARL].food == TOAST) && day_valid(&d));
    d.wishes[PEARL].food = LEMONADE;
    CHECK(!day_valid(&d)); // Juice Bar and Lemon Tree still locked.
}

static void assignments(FirstDay d)
{
    CHECK(day_work_unlocked(&d,PEARL) && !day_work_start(&d,PEARL) && !school_guest(&d,PEARL));
    CHECK(work_duration(PEARL) == ALLOWANCE_TICKS && !day_work_claim(&d,PEARL,NULL));
    d.work[PEARL].phase = WORK_GOING;
    CHECK(!day_valid(&d)); // Missing Mr. Krabs.
    d.work[PEARL] = (IndoorJob){0};
    d.work_done[PEARL] = -1;
    CHECK(!day_valid(&d));
    d.work_done[PEARL] = 0;
    d.cooldown[PEARL] = 1;
    CHECK(!day_valid(&d));
    d.cooldown[PEARL] = 0;
    CHECK(day_spar_start(&d) && day_spar_begin(&d) && work_step(&d,work_duration(SANDY)));
    CHECK(day_work_claim(&d,SANDY,NULL) && d.cooldown[COOLDOWN_SPAR] == ACTIVITY_COOLDOWN_TICKS);
    CHECK(!d.cooldown[PEARL] && !day_work_cooldown(&d,PEARL,false) && day_valid(&d));
    CHECK(day_lagoon_visit(&d,PEARL) && day_away(&d,PEARL) && !day_hungry(&d,PEARL));
    d.pearl_rent = 1;
    CHECK(day_step(&d,LAGOON_TRAVEL) && day_hungry(&d,PEARL) && d.visits[PEARL] == -1);
    CHECK(day_valid(&d) && day_lagoon_return(&d) && day_step(&d,LAGOON_TRAVEL));
    CHECK(!day_away(&d,PEARL) && d.visits[PEARL] == -1 && day_valid(&d));
}

static void wishes(FirstDay d)
{
    static const unsigned weights[FOOD_COUNT] = {
        [BURGER]=833333, [SALAD]=833333, [TOAST]=4, [JELLIED_TOAST]=833333,
        [JELLY_PATTY]=833333, [LEMONADE]=833333, [KELP_FRIES]=833333,
        [DUTCHMANS_DOUBLE]=833333
    };
    CHECK(resident_unit(PEARL) == 3004);
    CHECK(!day_deliver(&d,PEARL,0,NULL));
    d.wishes[KRABS].served = d.wishes[SPONGEBOB].served = d.croutons_made = 1;
    d.learned[0] = recipes[CROUTONS].did;
    d.learned[1] = recipes[SEA_SIR_SALAD].did;
    d.kitchen.stock[BURGER] = d.kitchen.stock[SALAD] = 1;
    unsigned pair = (1u<<SPONGEBOB) | (1u<<PEARL);
    TownRequest order = request_preview(&d,pair,NULL);
    CHECK(day_request_accept(&d,pair,order) && request_pending(&d,PEARL));
    d.kelp_harvests = 3; // Three for fries and two for Dutchman's Double.
    d.jelly_toast_made = 1;
    CHECK(dish_learn(&d,DUTCHMANS_DOUBLE));
    CHECK(day_valid(&d) && !d.growth_orders && day_offer(&d,PEARL).coins == 47);
    bool seen[FOOD_COUNT] = {0};
    for (int stock = 0; stock <= 1; ++stock) {
        d.kitchen.stock[LEMONADE] = d.kitchen.stock[KELP_FRIES] = d.kitchen.stock[DUTCHMANS_DOUBLE] = stock;
        CHECK(day_valid(&d));
        for (unsigned seed = 1; seed <= 512; ++seed) {
            FirstDay roll = d;
            roll.random = seed;
            CHECK(day_deliver(&roll,PEARL,0,NULL) && !roll.kitchen.stock[BURGER]);
            CHECK(roll.growth_orders == 1 && request_progress(&roll) == 1);
            int food = roll.wishes[PEARL].food;
            CHECK((unsigned)food < FOOD_COUNT && weights[food]);
            bool stocked = food == LEMONADE || food == KELP_FRIES || food == DUTCHMANS_DOUBLE;
            CHECK(stock || !stocked);
            if (!seen[food]) CHECK(day_valid(&roll));
            seen[food] = true;
            if (stocked) {
                roll = d;
                roll.random = seed;
                roll.wishes[SANDY] = (Wish){food,1,1}; // Already promised while full.
                CHECK(day_deliver(&roll,PEARL,0,NULL) && roll.wishes[PEARL].food != food);
            }
        }
    }
    for (int food = 0; food < FOOD_COUNT; ++food) {
        CHECK(preference_weight(PEARL,food) == weights[food]);
        CHECK(unit_accepts_food(3004,food) == (weights[food] != 0));
        CHECK(seen[food] == (weights[food] != 0));
    }
}

int main(void)
{
    FirstDay d = construct();
    rent(d);
    Town t;
    d.kitchen.xp = 1150;
    CHECK(day_slots(&d,OVEN) == 4 && passport_goal(PASSPORT_LAST)->subject == 17);
    d.kitchen.coins = 20000;
    d.kitchen.xp = 17775;
    CHECK(day_town(&d,&t) && day_expand(&d,1) && day_expand(&d,2));
    CHECK(day_start_clearing(&d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&d,&t,(Object){MOAI,10,1}) && day_build(&d,&t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&d,&t,(Object){NET_STORE,12,5}) && day_slots(&d,HOME_KITCHEN) == 2);
    CHECK(day_build(&d,&t,(Object){TREEDOME,18,0}) && day_build(&d,&t,(Object){GOO_SIGN,16,4}));
    CHECK(day_build(&d,&t,(Object){MARKET,15,5}) && day_build(&d,&t,(Object){JUICE_BAR,9,5}));
    CHECK(day_build(&d,&t,(Object){LEMON_TREE,13,4}) && day_valid(&d));
    assignments(d);
    wishes(d);
    return 0;
}
