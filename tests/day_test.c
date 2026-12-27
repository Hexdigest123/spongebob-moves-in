#include "core/day.h"
#include "core/elapsed.h"
#include "core/level.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void finish(FirstDay *d, int index, int food)
{
    CHECK(day_start(d, index, food));
    CHECK(!day_collect(d, index));
    CHECK(day_step(d, recipes[food].seconds * SIM_HZ));
    CHECK(day_collect(d, index));
    CHECK(!day_collect(d, index));
    CHECK(day_valid(d));
}

static void check_pots(FirstDay d, Town t)
{
    CHECK(FIRST_POT == 44 && LAST_POT == 49 && ANCHOR_LOT == 50 && JAIL_LOT == 51);
    CHECK(FRANK_LOT == 52 && MARTHA_LOT == 53 && TOMMY_LOT == 54 && BILL_LOT == 55 && SQUILLIAM_LOT == 56 &&
          KEVIN_LOT == 57 && REG_LOT == 58 && JOHN_LOT == 59 && BOB_LOT == 64);
    CHECK(FIRST_CITY_POT == 65 && LAST_CITY_POT == 130 && LOT_COUNT == 131);
    CHECK(POT_COUNT == 6 && POT_LIMIT == 72 && pot_lot(-1) == -1 && pot_lot(72) == -1);
    CHECK(pot_lot(35) == FIRST_CITY_POT+29 && pot_lot(36) == FIRST_CITY_POT+30 && pot_lot(41) == FIRST_CITY_POT+35);
    CHECK(pot_lot(42) == FIRST_CITY_POT+36 && pot_lot(47) == FIRST_CITY_POT+41);
    CHECK(pot_lot(48) == FIRST_CITY_POT+42 && pot_lot(53) == FIRST_CITY_POT+47);
    CHECK(pot_lot(54) == FIRST_CITY_POT+48 && pot_lot(59) == FIRST_CITY_POT+53);
    CHECK(pot_lot(60) == FIRST_CITY_POT+54 && pot_lot(65) == FIRST_CITY_POT+59);
    CHECK(pot_lot(66) == FIRST_CITY_POT+60 && pot_lot(71) == LAST_CITY_POT);
    CHECK(day_pot_at(&d,(Cell){-1,-1}) == -1 && day_pot_at(NULL,(Cell){0,0}) == -1);
    d.kitchen.xp = passport_xp(FLOWER_LEVEL);
    d.kitchen.coins = 7000;
    CHECK(day_begin_build(&d,&t,(Object){FLOWER_SHOP,15,16},0));
    CHECK(!day_unlocked(&d,FIRST_POT) && !day_build(&d,&t,(Object){FLOWER_POT,19,18}));
    CHECK(day_build_step(&d,build_ticks(FLOWER_LOT)) && !d.kitchen.coins);
    int xp = d.kitchen.xp;
    for (int i = 0; i < POT_LIMIT; ++i) {
        int lot = pot_lot(i);
        CHECK(lot == (i < 6 ? 44+i : FIRST_CITY_POT+i-6) && lot_kinds[lot] == FLOWER_POT);
        CHECK(lot_prices[lot] == (i < 6 ? 0 : 400) && !build_ticks(lot));
        CHECK(day_unlocked(&d,lot) == (i < 6) && !day_start(&d,job_slot(POTS,i),SEA_FLOWER));
        if (i >= POT_COUNT) continue;
        CHECK(day_build(&d,&t,(Object){FLOWER_POT,19+i,18}));
        CHECK(day_pot_at(&d,(Cell){19+i,18}) == i && day_slots(&d,POTS) == i+1);
        CHECK(!d.kitchen.coins && d.kitchen.xp == xp+5*(i+1) && day_valid(&d));
    }
    d.kitchen.coins = 400;
    Object seventh = {FLOWER_POT,25,18};
    CHECK(!day_build(&d,&t,seventh) && !day_begin_build(&d,&t,seventh,0));
    CHECK(d.kitchen.coins == 400 && d.kitchen.xp == xp+30 && day_slots(&d,POTS) == 6);
    FirstDay bad = d;
    bad.lots[FIRST_POT+2] = (Cell){-1,-1};
    CHECK(!day_town(&bad,&t) && !day_valid(&bad));
    bad = d;
    bad.construction[FLOWER_LOT] = 1;
    CHECK(!day_slots(&bad,POTS) && !day_town(&bad,&t) && !day_valid(&bad));
    bad = d;
    bad.lots[FIRST_CITY_POT] = (Cell){25,18};
    CHECK(!day_town(&bad,&t) && !day_valid(&bad));
    bad = d;
    bad.kitchen.jobs[84] = (Job){SEA_FLOWER,0};
    CHECK(!day_town(&bad,&t) && !day_valid(&bad));
    bad = d;
    // No paid pot can have a facing or an origin before its purchase.
    for (int i = 0; i < CITY_POTS; ++i) {
        bad = d;
        plot_mask_set(&bad.pot_seams,i,true);
        CHECK(!day_town(&bad,&t) && !day_valid(&bad));
        bad = d;
        plot_mask_set(&bad.pot_flips,i,true);
        CHECK(!day_town(&bad,&t) && !day_valid(&bad));
    }
    bad = d;
    bad.kitchen.jobs[143] = (Job){CUP_CORAL,0};
    CHECK(!day_town(&bad,&t) && !day_valid(&bad));
    for (int i = 30; i < POT_LIMIT; ++i) {
        bad = d;
        bad.lots[pot_lot(i)] = (Cell){seventh.x,seventh.y};
        CHECK(!day_town(&bad,&t) && !day_valid(&bad));
        bad = d;
        int slot = job_slot(POTS,i);
        CHECK(slot >= 0 && slot < JOB_COUNT);
        bad.kitchen.jobs[slot] = (Job){CUP_CORAL,0};
        CHECK(!day_town(&bad,&t) && !day_valid(&bad) && !day_collect(&bad,slot));
    }
    bad = d;
    bad.lot_flips = lot_bit(FIRST_CITY_POT);
    CHECK(!day_town(&bad,&t) && !day_valid(&bad));
}

static void check_construction(FirstDay d, Town t)
{
    CHECK(!build_ticks(-1) && !build_ticks(PLOT_OFFER) && !build_ticks(LIGHT_OFFER));
    CHECK(!build_ticks(FIELDS_LOT) && !build_ticks(LAGOON_LOT));
    for (int i = POSTER_LOT; i <= JUKEBOX_LOT; ++i) CHECK(!build_ticks(i));
    CHECK(!day_skip_cost(&d, INT_MAX) && !day_skip_build(&d, -1));
    CHECK(!day_skip_cost(&d, PINEAPPLE_LOT) && !day_skip_build(&d, PINEAPPLE_LOT));
    int coins = d.kitchen.coins, xp = d.kitchen.xp;
    CHECK(!day_begin_build(&d, &t, (Object){PINEAPPLE,13,21}, 4));
    CHECK(day_begin_build(&d, &t, (Object){PINEAPPLE,13,21}, 3));
    CHECK(day_placed(&d, PINEAPPLE_LOT) && !day_built(&d, PINEAPPLE_LOT));
    CHECK(t.flipped[DAY_OPENING] == 3 && day_lot_index(&d, PINEAPPLE_LOT) == DAY_OPENING);
    CHECK(!day_move_facing(&d, &t, DAY_OPENING, d.lots[PINEAPPLE_LOT], -1));
    CHECK(day_lot_facing(&d, PINEAPPLE_LOT) == 3 && !day_lot_facing(&d, LOT_COUNT));
    CHECK(!day_unlocked(&d, PINEAPPLE_LOT) && !day_unlocked(&d, POSTER_LOT));
    CHECK(!day_build(&d, &t, (Object){PINEAPPLE,20,21}));
    CHECK(!day_present(&d, SPONGEBOB) && !day_start(&d, 0, LETTUCE));
    CHECK(!day_step(&d, INT_MAX) && !day_build_step(&d, 0) && !day_build_step(&d, -1));
    CHECK(d.construction[PINEAPPLE_LOT] == 30 * SIM_HZ && day_valid(&d));
    FirstDay bad = d;
    ++bad.construction[PINEAPPLE_LOT];
    CHECK(!day_valid(&bad) && !day_skip_cost(&bad, PINEAPPLE_LOT));
    bad.construction[PINEAPPLE_LOT] = -1;
    CHECK(!day_valid(&bad));
    bad = d;
    bad.construction[DAVE_LOT] = 1;
    CHECK(!day_valid(&bad));
    bad.lots[DAVE_LOT] = (Cell){20,21};
    CHECK(!day_valid(&bad));
    bad = d;
    bad.lot_flips |= 1u << DAVE_LOT;
    CHECK(!day_valid(&bad));
    CHECK(!day_build_step(&d, 30 * SIM_HZ - 1) && day_skip_cost(&d, PINEAPPLE_LOT) == 1);
    CHECK(d.kitchen.coins == coins && d.kitchen.xp == xp);
    CHECK(day_build_step(&d, 20) == (1u << PINEAPPLE_LOT) && !day_build_step(&d, 20));
    CHECK(day_present(&d, SPONGEBOB) && d.rent == RENT_TICKS && day_valid(&d));
    CHECK(d.kitchen.coins == coins + 10 && d.kitchen.xp == xp + 10);
    CHECK(!day_begin_build(&d, &t, (Object){WANTED_POSTER,9,9}, 2));
    CHECK(!day_build_facing(&d, &t, (Object){STREET_LIGHT,9,9}, 3));
    CHECK(day_begin_build(&d, &t, (Object){WANTED_POSTER,9,9}, false));
    CHECK(day_built(&d, POSTER_LOT) && day_valid(&d));
    d.construction[POSTER_LOT] = 1;
    CHECK(!day_valid(&d));
}

static void check_timed_dave(FirstDay d, Town t)
{
    int coins = d.kitchen.coins, xp = d.kitchen.xp;
    CHECK(day_begin_build(&d, &t, (Object){DAVE_HOME,20,21}, false));
    CHECK(d.kitchen.coins == coins - DAVE_PRICE && d.kitchen.xp == xp);
    CHECK(!day_present(&d, DAVE) && d.construction[DAVE_LOT] == 45 * SIM_HZ);
    CHECK(!day_move(&d, &t, 3, (Cell){21,21}) && day_valid(&d));
    CHECK(day_skip_cost(&d, DAVE_LOT) == 2);
    CHECK(!day_build_step(&d, 15 * SIM_HZ - 1) && day_skip_cost(&d, DAVE_LOT) == 2);
    CHECK(!day_build_step(&d, 1) && day_skip_cost(&d, DAVE_LOT) == 1);
    CHECK(day_move_facing(&d, &t, day_lot_index(&d, DAVE_LOT), (Cell){22,21}, 3));
    CHECK(day_move(&d, &t, day_lot_index(&d, DAVE_LOT), (Cell){20,21}));
    CHECK(day_lot_facing(&d, DAVE_LOT) == 3);
    CHECK(d.construction[DAVE_LOT] == 30 * SIM_HZ && day_valid(&d));
    CHECK(day_build_step(&d, 30 * SIM_HZ) == (1u << DAVE_LOT));
    CHECK(day_present(&d, DAVE) && d.kitchen.xp == xp + 40 && day_valid(&d));
}

static void check_timed_neighbors(FirstDay d, Town t)
{
    CHECK(day_begin_build(&d, &t, (Object){BAKERY,20,9}, false));
    CHECK(d.construction[BAKERY_LOT] == 60 * SIM_HZ && day_valid(&d));
    CHECK(!day_slots(&d, OVEN) && !day_recipe(&d, TOAST) && day_expand(&d, 1));
    CHECK(day_start_clearing(&d, (Cell){9,0}, 0, FLOWERS, NULL));
    CHECK(day_valid(&d) && !day_unlocked(&d, PATRICK_LOT) && !day_unlocked(&d, SQUIDWARD_LOT));
    CHECK(day_build_step(&d, INT_MAX) == (1u << BAKERY_LOT));
    CHECK(day_slots(&d, OVEN) && day_unlocked(&d, PATRICK_LOT) && day_unlocked(&d, SQUIDWARD_LOT));
    d.kitchen.coins = 10000;
    d.kitchen.xp = 795;
    CHECK(day_begin_build(&d, &t, (Object){MOAI,14,2}, false));
    CHECK(day_begin_build(&d, &t, (Object){ROCK_HOME,9,1}, false));
    CHECK(!day_begin_build(&d, &t, (Object){ROCK_HOME,11,1}, true));
    CHECK(!day_unlocked(&d, NET_LOT) && day_plot_limit(&d) == START_PLOTS);
    CHECK(d.kitchen.coins == 10000 - PATRICK_PRICE - SQUIDWARD_PRICE && day_valid(&d));
    CHECK(day_skip_cost(&d, PATRICK_LOT) == 10);
    d.jelly = 9;
    CHECK(!day_skip_build(&d, PATRICK_LOT) && d.jelly == 9);
    d.jelly = 10;
    FirstDay both = d;
    unsigned pair = (1u << PATRICK_LOT) | (1u << SQUIDWARD_LOT);
    CHECK(day_build_step(&both, INT_MAX) == pair && !day_build_step(&both, INT_MAX));
    CHECK(both.kitchen.xp == 815 && both.jelly == 15 && day_valid(&both));
    FirstDay bad = d;
    bad.kitchen.xp = INT_MAX;
    CHECK(!day_skip_build(&bad, PATRICK_LOT) && bad.jelly == 10 && !day_present(&bad, PATRICK));
    bad = d;
    bad.lots[NET_LOT] = (Cell){12,6};
    bad.construction[NET_LOT] = 1;
    CHECK(!day_valid(&bad));
    int left = d.construction[SQUIDWARD_LOT];
    CHECK(day_skip_build(&d, PATRICK_LOT) && day_present(&d, PATRICK));
    CHECK(!day_skip_cost(&d, PATRICK_LOT) && !day_skip_build(&d, PATRICK_LOT));
    CHECK(d.construction[SQUIDWARD_LOT] == left && d.kitchen.xp == 805 && d.jelly == 5);
    CHECK(day_begin_build(&d, &t, (Object){GARDEN,9,6}, false));
    CHECK(day_begin_build(&d, &t, (Object){LANTERN,9,7}, false));
    CHECK(day_begin_build(&d, &t, (Object){CINEMA,10,3}, false));
    CHECK(day_skip_cost(&d, CINEMA_LOT) == 20 && day_lot_index(&d, CINEMA_LOT) == 11);
    CHECK(day_move(&d, &t, 12, (Cell){10,6}) && d.extra_plots[0].x == 10);
    CHECK(day_move(&d, &t, 13, (Cell){10,7}) && d.lights[0].x == 10);
    CHECK(day_build_step(&d, left) == (1u << SQUIDWARD_LOT) && day_valid(&d));
    CHECK(day_begin_build(&d, &t, (Object){NET_STORE,12,6}, true));
    CHECK(!d.fishing_seed && !day_slots(&d, HOME_KITCHEN) && day_valid(&d));
    CHECK(day_lot_index(&d, CINEMA_LOT) == 12 && day_skip_build(&d, NET_LOT));
    CHECK(d.fishing_seed > 0 && day_slots(&d, HOME_KITCHEN) && day_valid(&d));
    CHECK(day_begin_build(&d, &t, (Object){CHUM_BUCKET,13,4}, true));
    CHECK(!day_present(&d, PLANKTON) && day_valid(&d));
    CHECK(day_build_step(&d, INT_MAX) == ((1u << CINEMA_LOT) | (1u << CHUM_LOT)));
    CHECK(day_present(&d, PLANKTON) && day_valid(&d));
}

static void check_rent(FirstDay d)
{
    CHECK(day_rent_left(&d, KRABS) == -1 && !day_take_rent(&d, KRABS));
    CHECK(day_rent_left(&d, INT_MAX) == -1 && !day_take_rent(&d, INT_MIN));
    CHECK(day_rent_left(&d, DAVE) == 1800 * SIM_HZ);
    int first = day_rent_left(&d, SPONGEBOB);
    CHECK(first > 1 && first < 300 * SIM_HZ);
    day_step(&d, first - 1);
    CHECK(d.rent == 1 && !d.visits[SPONGEBOB] && !day_rent(&d));
    CHECK(day_step(&d, 1) && d.rent == 0 && d.visits[SPONGEBOB] == -1);
    CHECK(d.dave_rent == DAVE_RENT_TICKS - first && !d.visits[DAVE]);
    CHECK(!day_step(&d, 1) && d.visits[SPONGEBOB] == -1);
    int coins = d.kitchen.coins, xp = d.kitchen.xp;
    CHECK(day_rent(&d) && !day_take_rent(&d, SPONGEBOB));
    CHECK(d.kitchen.coins == coins + 10 && d.kitchen.xp == xp + 1);
    CHECK(d.rent == RENT_TICKS && d.visits[SPONGEBOB] == -1);
    d.visits[SPONGEBOB] = VISIT_TICKS;
    CHECK(!day_step(&d, VISIT_TICKS * 20) && d.visits[SPONGEBOB] == 5 * SIM_HZ);
    d.visits[SPONGEBOB] = 0;
    CHECK(day_step(&d, d.dave_rent - 1) && d.visits[SPONGEBOB] == -1);
    CHECK(d.dave_rent == 1 && !day_take_rent(&d, DAVE));
    d.visits[SPONGEBOB] = 0;
    CHECK(day_step(&d, 1) && d.visits[DAVE] == -1 && !d.visits[SPONGEBOB]);
    d.visits[DAVE] = 37;
    CHECK(!day_step(&d, INT_MAX) && d.visits[DAVE] == 37 && !d.visits[SPONGEBOB]);
    d.kitchen.xp = INT_MAX - 1;
    CHECK(!day_take_rent(&d, DAVE) && d.dave_rent == 0 && d.kitchen.coins == coins + 10);
    d.kitchen.xp = xp + 1;
    CHECK(day_take_rent(&d, DAVE) && !day_take_rent(&d, DAVE));
    CHECK(d.kitchen.coins == coins + 35 && d.kitchen.xp == xp + 3);
    CHECK(d.dave_rent == DAVE_RENT_TICKS && d.visits[DAVE] == 37 && !d.rent);
    CHECK(day_valid(&d) && day_hungry(&d, DAVE) && day_present(&d, DAVE));
    d.visits[DAVE] = -TRIP_LIMIT-1;
    CHECK(!day_valid(&d));
    d.visits[DAVE] = VISIT_TICKS + 1;
    CHECK(!day_valid(&d));
}

static void check_early_land(FirstDay d, Town t)
{
    Cell root = {26,9};
    CHECK(!d.outer_parcels && !day_expansions(&d) && day_price(&d) == 10);
    CHECK(!day_start_clearing(&d, root, 0, CLAM, NULL));
    CHECK(!day_expand(&d, 0) && day_adjacent(&d, 1) && day_expand(&d, 1));
    CHECK(!day_expand(&d, 1) && day_expansions(&d) == 1 && day_price(&d) == 50);
    CHECK(d.kitchen.coins == 100 && d.kitchen.xp == 25 && day_valid(&d));
    CHECK(!day_placed(&d, PINEAPPLE_LOT) && !day_start(&d, 0, LETTUCE));
    CHECK(!day_road(&d, &t, (Cell){9,0}, true));

    Payout paid;
    CHECK(day_start_clearing(&d, root, 0, CLAM, &paid));
    CHECK(paid.coins == 25 && paid.xp == 30 && paid.jelly >= 1 && paid.jelly <= 2);
    CHECK(d.kitchen.coins == 120 && d.kitchen.xp == 55 && !day_cake_unlocked(&d));
    CHECK(!day_unlocked(&d, DAVE_LOT) && !day_unlocked(&d, BAKERY_LOT));
    CHECK(!day_unlocked(&d, PATRICK_LOT) && !day_unlocked(&d, SQUIDWARD_LOT));
    FirstDay bad = d;
    bad.lots[PATRICK_LOT] = (Cell){9,0};
    CHECK(!day_valid(&bad));

    // Both clocks can finish a job while the Pineapple is still absent.
    CHECK(day_start_clearing(&d, root, 1, SPROUT, NULL) && day_valid(&d));
    d.saved_at = 1;
    d.saved_fast = true;
    CHECK(!day_elapsed(&d, 1 + SIM_HZ/2) && d.clearing[0].ticks == 5 * SIM_HZ);
    CHECK(!day_step(&d, 5 * SIM_HZ - 1) && d.clearing[0].ticks == 1);
    CHECK(day_advance(&d, 1, true) && !day_cleared(&d, root, 1));
    CHECK(day_collect_clearing(&d, 0, &paid) && !day_collect_clearing(&d, 0, NULL));
    CHECK(!paid.coins && paid.xp == 5 && d.kitchen.coins == 115 && d.kitchen.xp == 60);
    CHECK(d.rent == RENT_TICKS && !d.market.elapsed && day_valid(&d));

    // An absence spanning the opening advances clearing for all 40 seconds
    // and rent for only the last ten.
    CHECK(day_start_clearing(&d, (Cell){13,3}, 0, SEAWEED, NULL));
    CHECK(!day_begin_build(&d, &t, (Object){PINEAPPLE,13,3}, 0));
    d.kitchen.coins = 0;
    CHECK(day_begin_build(&d, &t, (Object){PINEAPPLE,9,0}, 0));
    // The seaweed and the Pineapple share the two timers.
    FirstDay busy = d;
    busy.kitchen.coins = 5;
    CHECK(!day_start_clearing(&busy, (Cell){11,3}, 0, FLOWERS, NULL) && busy.kitchen.coins == 5);
    CHECK(day_elapsed(&d, d.saved_at + 2 * SIM_HZ) == (1u << PINEAPPLE_LOT));
    CHECK(d.kitchen.coins == 10 && d.rent == RENT_TICKS - 10 * SIM_HZ);
    CHECK(d.clearing[0].ticks == 20 * SIM_HZ);
    CHECK(day_start_clearing(&d, (Cell){11,3}, 0, FLOWERS, NULL) && d.kitchen.coins == 5);
    CHECK(!day_step(&d, 20 * SIM_HZ - 1) && d.clearing[0].ticks == 1);
    CHECK(day_step(&d, 1) && day_collect_clearing(&d, 0, NULL) && day_valid(&d));
}

static void check_outer_parcels(FirstDay d, Town t)
{
    d.outer_parcels = 1;
    CHECK(day_expansions(&d) == 1 && day_price(&d) == 50);
    CHECK(!day_owned(&d, (Cell){-1,12}) && !day_owned(&d, (Cell){36,12}));
    CHECK(day_expand(&d, 1) && d.kitchen.coins == 50 && !d.kitchen.xp);
    CHECK(day_expansions(&d) == 2 && day_price(&d) == 160 && day_valid(&d));

    // Sector 1 can reach corner 3 through (1,-1), (2,-1) and (3,-1).
    d.sectors = 0x0662 | (1 << 3);
    d.outer_parcels = 0;
    CHECK(!day_valid(&d) && !day_town(&d, &t));
    d.outer_parcels = 3;
    CHECK(day_valid(&d) && day_town(&d, &t) && day_expansions(&d) == 5);
    d.sectors = 0x0662 | (1 << 16);
    CHECK(!day_valid(&d));
    d.sectors = 0x0622;
    CHECK(!day_valid(&d));

    d.sectors = 0xffff;
    d.outer_parcels = INT_MAX - 12;
    CHECK(day_valid(&d) && day_expansions(&d) == INT_MAX && day_price(&d) == 50000);
    ++d.outer_parcels;
    CHECK(!day_valid(&d) && !day_expansions(&d));
    d.outer_parcels = -1;
    CHECK(!day_valid(&d) && !day_expansions(&d));
    d.sectors = 0x0660;
    CHECK(!day_expand(&d, 1) && d.kitchen.coins == 50 && !d.kitchen.xp);
}

static void check_land(FirstDay d, Town t)
{
    CHECK(!day_owned(&d, (Cell){INT_MIN,INT_MAX}));
    CHECK(!day_owned(&d, (Cell){-1,12}) && !day_owned(&d, (Cell){36,12}));
    CHECK(day_owned(&d, (Cell){9,9}) && day_owned(&d, (Cell){26,26}));
    CHECK(!day_adjacent(&d, INT_MIN) && !day_adjacent(&d, INT_MAX));
    CHECK(!day_adjacent(&d, 5) && !day_adjacent(&d, 0));
    CHECK(!day_expand(&d, 0) && !day_expand(&d, -1) && !day_expand(&d, 16));
    d.kitchen.coins = 9;
    CHECK(!day_expand(&d, 1) && d.kitchen.coins == 9);
    d.kitchen.coins = INT_MAX;
    d.kitchen.xp = INT_MAX - 24;
    CHECK(!day_expand(&d, 1) && d.kitchen.coins == INT_MAX && day_expansions(&d) == 0);
    d.kitchen.xp--;
    CHECK(day_expand(&d, 1) && d.kitchen.coins == INT_MAX && d.kitchen.xp == INT_MAX);
    CHECK(day_owned(&d, (Cell){17,8}) && !day_owned(&d, (Cell){18,8}));
    Object across = {PINEAPPLE,17,7};
    CHECK(day_check(&d, &t, across, 6) == PLACE_OUTSIDE);
    CHECK(!day_move(&d, &t, 6, (Cell){17,7}));
    CHECK(day_expand(&d, 2) && day_move(&d, &t, 6, (Cell){17,7}));
    CHECK(d.kitchen.coins == INT_MAX - 50 && day_valid(&d));

    const int sectors[] = {0, 3, 4, 7, 8, 11, 12, 13, 14, 15};
    const int prices[] = {160, 240, 400, 700, 1200, 2200, 3200, 4200, 5200, 6200};
    for (int i = 0; i < 10; ++i) {
        int coins = d.kitchen.coins;
        CHECK(day_expansions(&d) == i + 2 && day_price(&d) == prices[i]);
        CHECK(day_expand(&d, sectors[i]) && !day_expand(&d, sectors[i]));
        CHECK(d.kitchen.coins == coins - prices[i] && day_valid(&d));
    }
    CHECK(day_expansions(&d) == 12 && day_price(&d) == 7200);
    CHECK(!day_expand(&d, 15) && day_owned(&d, (Cell){35,35}));
}

static void check_roads(FirstDay d, Town t)
{
    unsigned char original[ROAD_BYTES] = {0};
    Cell crossing = {18,19}, sand = {9,9};
    int coins = d.kitchen.coins;
    CHECK(!day_road(&d, &t, (Cell){-1,9}, true));
    CHECK(!day_road(&d, &t, (Cell){8,9}, true));
    CHECK(!day_road(&d, &t, d.opening[3], true));
    CHECK(!day_road(&d, &t, crossing, true));
    CHECK(day_road(&d, &t, crossing, false) && !t.paths[19][18]);
    CHECK(!day_road(&d, &t, crossing, false));
    CHECK(day_road(&d, &t, sand, true) && t.paths[9][9]);
    CHECK(!day_move(&d, &t, 3, sand));
    CHECK(day_valid(&d) && d.kitchen.coins == coins);
    CHECK(day_roads_restore(&d, &t, original) && !t.paths[9][9] && t.paths[19][18]);

    // The second cell of a flipped Dave home occupies the old road.
    Cell road = {16,19};
    int index = day_lot_index(&d, DAVE_LOT);
    CHECK(day_road(&d, &t, road, false));
    CHECK(day_move_facing(&d, &t, index, (Cell){16,18}, true));
    CHECK(!day_road(&d, &t, road, true));
    CHECK(day_road(&d, &t, sand, true));
    FirstDay before = d;
    CHECK(!day_roads_restore(&d, &t, original));
    CHECK(!memcmp(before.paving, d.paving, ROAD_BYTES) && t.paths[9][9] && !t.paths[19][16]);
    CHECK(t.flipped[index] && town_at(&t, footprints, road) == index && day_valid(&d));
    CHECK(day_move(&d, &t, index, (Cell){20,21}));
    CHECK(day_roads_restore(&d, &t, original) && t.paths[19][16] && t.flipped[index]);
    CHECK(d.lots[DAVE_LOT].x == 20 && d.lots[DAVE_LOT].y == 21);
}

static void check_clearing(FirstDay d, Town t)
{
    Cell root = {11,3};
    unsigned seed = d.random;
    int xp = d.kitchen.xp, jelly = d.jelly;
    Payout paid;
    CHECK(!day_start_clearing(&d, (Cell){9,9}, 0, FLOWERS, NULL));
    CHECK(day_expand(&d, 1));
    xp += 25;
    CHECK(!day_start_clearing(&d, (Cell){18,19}, 0, FLOWERS, NULL));
    CHECK(day_road(&d, &t, root, true));
    CHECK(!day_start_clearing(&d, root, 1, DRIFTWOOD, NULL));
    FirstDay paved = d;
    CHECK(day_road(&d, &t, root, false));
    ClearOffer first = day_clear_offer(&d, DRIFTWOOD);
    CHECK(first.cost == 5 && !first.seconds && first.xp == 5 &&
          first.jelly_min == 1 && first.jelly_max == 2);
    CHECK(!day_start_clearing(&d, root, 1, DAVE_HOME, NULL));
    CHECK(!day_start_clearing(&d, root, 2, SPROUT, NULL));
    CHECK(!day_start_clearing(&d, (Cell){8,3}, 0, SPROUT, NULL));
    d.kitchen.coins = 4;
    CHECK(!day_start_clearing(&d, root, 1, DRIFTWOOD, NULL));
    d.kitchen.coins = 5;
    d.jelly = INT_MAX;
    CHECK(!day_start_clearing(&d, root, 1, DRIFTWOOD, NULL));
    CHECK(!day_has_cleared(&d) && d.kitchen.coins == 5 && d.kitchen.xp == xp);
    d.jelly = jelly;
    CHECK(day_start_clearing(&d, root, 1, DRIFTWOOD, &paid));
    CHECK(paid.coins == 25 && paid.xp == 30 && (paid.jelly == 1 || paid.jelly == 2));
    CHECK(d.kitchen.coins == 25 && d.kitchen.xp == xp + 30 && d.jelly == jelly + paid.jelly);
    CHECK(day_cleared(&d, root, 1) && day_clearing(&d, root, 1) == -1);
    CHECK(!day_start_clearing(&d, root, 1, SPROUT, NULL));
    CHECK(day_clear_offer(&d, DRIFTWOOD).seconds == 7200);
    CHECK(!day_start_clearing(&d, root, 0, DRIFTWOOD, NULL));
    CHECK(day_start_clearing(&d, root, 0, SPROUT, &paid));
    CHECK(!paid.coins && !paid.xp && !paid.jelly && d.kitchen.coins == 20);
    CHECK(!day_start_clearing(&d, root, 0, FLOWERS, NULL) && d.kitchen.coins == 20);
    int i = day_clearing(&d, root, 0);
    CHECK(i >= 0 && d.clearing[i].ticks == 15 * SIM_HZ && day_valid(&d));
    CHECK(!day_road(&d, &t, root, true));
    CHECK(!day_roads_restore(&d, &t, paved.paving));
    CHECK(!day_collect_clearing(&d, i, NULL));
    CHECK(!day_move(&d, &t, 3, root));

    FirstDay bad = d;
    bad.clearing[(i+1) % CLEAR_JOB_COUNT] = d.clearing[i];
    CHECK(!day_valid(&bad));
    bad = d;
    memset(bad.cleared, 0, sizeof bad.cleared);
    CHECK(!day_valid(&bad));
    bad = d;
    bad.clearing[i].part = 1;
    CHECK(!day_valid(&bad));
    bad.clearing[i].part = -1;
    CHECK(!day_valid(&bad));
    bad = d;
    bad.clearing[i].cell.x = 8;
    CHECK(!day_valid(&bad));
    bad = d;
    bad.clearing[i].kind = KIND_COUNT;
    CHECK(!day_valid(&bad));
    bad = d;
    ++bad.clearing[i].ticks;
    CHECK(!day_valid(&bad));
    bad.clearing[i].ticks = -1;
    CHECK(!day_valid(&bad));

    CHECK(!day_step(&d, 15 * SIM_HZ - 1) && d.clearing[i].ticks == 1);
    CHECK(day_step(&d, 20) && !day_step(&d, 20));
    CHECK(!day_cleared(&d, root, 0) && day_valid(&d) && !day_move(&d, &t, 3, root));
    bad = d;
    bad.kitchen.xp = INT_MAX;
    CHECK(!day_collect_clearing(&bad, i, NULL) && !day_cleared(&bad, root, 0));
    CHECK(day_clearing(&bad, root, 0) == i);
    CHECK(!day_road(&d, &t, root, true));
    CHECK(day_collect_clearing(&d, i, &paid) && !day_collect_clearing(&d, i, NULL));
    CHECK(day_road(&d, &t, root, true));
    CHECK(day_road(&d, &t, root, false));
    CHECK(!paid.coins && paid.xp == 5 && paid.jelly >= 0 && paid.jelly <= 1);
    CHECK(d.kitchen.xp == xp + 35 && d.kitchen.coins == 20 && d.random == seed);
    CHECK(day_cleared(&d, root, 0) && day_move(&d, &t, 3, root));

    d.kitchen.coins = 500;
    for (int n = 0; n < CLEAR_JOB_COUNT; ++n) {
        Cell rock = {9+n/2,6};
        if (n && n % 2 == 0) {
            FirstDay before = d;
            CHECK(!day_start_clearing(&d, rock, 0, BLUE_ROCK, NULL));
            CHECK(!memcmp(&before, &d, sizeof d));
            // Leave the stars unclaimed and start the next pair in fresh records.
            CHECK(day_step(&d, 300 * SIM_HZ));
        }
        CHECK(day_start_clearing(&d, rock, n%2, BLUE_ROCK, NULL));
    }
    CHECK(day_valid(&d) && d.kitchen.coins == 100);
    CHECK(!day_start_clearing(&d, (Cell){9,7}, 0, KELP, NULL) && d.kitchen.coins == 100);
    CHECK(day_step(&d, INT_MAX) && day_valid(&d));
    CHECK(!day_start_clearing(&d, (Cell){9,7}, 0, KELP, NULL) && d.kitchen.coins == 100);
    CHECK(day_collect_clearing(&d, 0, &paid) && paid.xp == 25 && !paid.jelly);
    CHECK(day_start_clearing(&d, (Cell){9,7}, 0, KELP, NULL));
    CHECK(!d.kitchen.coins && d.clearing[0].ticks == 1800 * SIM_HZ && day_valid(&d));
}

static void check_moves(FirstDay d, Town t)
{
    CHECK(day_start(&d, 0, TOMATO) && day_start(&d, 1, ONION) && day_start(&d, 2, LETTUCE));
    FirstDay before = d;
    Town old = t;
    CHECK(!day_move(&d, &t, -1, (Cell){9,9}) && !day_move(&d, &t, t.count, (Cell){9,9}));
    CHECK(day_check(&d, &t, (Object){KRUSTY_KRAB,12,15}, 0) == PLACE_PATH);
    CHECK(!day_move(&d, &t, 0, (Cell){12,15}));
    CHECK(!day_move(&d, &t, 4, (Cell){23,15}));
    CHECK(!day_move(&d, &t, 8, (Cell){INT_MAX,INT_MAX}));
    CHECK(!memcmp(&before, &d, sizeof d) && !memcmp(&old, &t, sizeof t));
    const Cell origins[] = {{11,14}, {9,9}, {19,13}, {22,15}, {23,15}, {23,16},
                            {14,21}, {21,21}, {21,9}};
    for (int i = 0; i < 9; ++i) {
        CHECK(day_move(&d, &t, i, origins[i]) && day_valid(&d));
        CHECK(t.objects[i].kind == old.objects[i].kind);
        CHECK(town_at(&t, footprints, origins[i]) == i);
    }
    CHECK(!memcmp(&d.kitchen, &before.kitchen, sizeof d.kitchen));
    CHECK(d.rent == before.rent && d.jelly == before.jelly && d.random == before.random);
}

static void check_capacity(FirstDay d, Town t)
{
    CHECK(MAX_OBJECTS >= 577 && PLOT_COUNT == 12 && EXTRA_PLOTS == 141);
    CHECK(TREE_LIMIT == 288 && TREES_PER_KIND == 72);
    const int targets[] = {25,40,55,75,100,125,150};
    const int prices[] = {75,100,150,200,250,300,400};
    CHECK(day_slots(&d, FARM) == 4 && day_plot_price(&d) == 50);
    CHECK(day_build(&d, &t, (Object){GARDEN,10,7}));
    CHECK(day_start(&d, job_slot(FARM,4), LETTUCE));
    for (int i = 0; i < 7; ++i) {
        int plots = i + 5;
        d.growth_orders = targets[i] - 1;
        d.wishes[KRABS].served = d.growth_orders - 2; // Both arrivals have eaten once
        CHECK(day_fulfilled(&d) == 151 + d.growth_orders);
        CHECK(day_next_plot_wishes(&d) == targets[i] && day_plot_limit(&d) == plots);
        CHECK(day_slots(&d, GRILL) == (plots < 8 ? 4 : 5));
        CHECK(day_slots(&d, OVEN) == day_slots(&d, GRILL));
        Object garden = {GARDEN,11+i,7};
        CHECK(!day_build(&d, &t, garden));
        int farm = job_slot(FARM, plots);
        CHECK(!day_can_start(&d, farm, ONION) && !day_start(&d, farm, ONION));
        FirstDay bad = d;
        bad.kitchen.jobs[farm] = (Job){ONION,0};
        CHECK(!day_valid(&bad) && !day_collect(&bad, farm));
        d.kitchen.stock[d.wishes[KRABS].food] = 1;
        d.wishes[KRABS].wait = 0;
        CHECK(day_deliver(&d, KRABS, d.wishes[KRABS].served, NULL));
        CHECK(d.growth_orders == targets[i]);
        CHECK(day_plot_limit(&d) == plots + 1 && day_slots(&d, FARM) == plots);
        CHECK(day_plot_price(&d) == prices[i] && !day_start(&d, farm, ONION));
        int coins = d.kitchen.coins;
        CHECK(day_build(&d, &t, garden) && d.kitchen.coins == coins - prices[i]);
        CHECK(day_start(&d, farm, ONION) && day_valid(&d));
    }
    CHECK(day_slots(&d, FARM) == 12 && !day_plot_price(&d) && !day_next_plot_wishes(&d));
    CHECK(!day_build(&d, &t, (Object){GARDEN,9,8}));
    for (int i = PLOT_COUNT; i < PLOT_COUNT + CITY_PLOTS; ++i) {
        int slot = job_slot(FARM,i);
        CHECK(slot >= 0 && slot < JOB_COUNT);
        CHECK(!day_can_start(&d,slot,ONION) && !day_start(&d,slot,ONION));
        FirstDay bad = d;
        bad.kitchen.jobs[slot] = (Job){ONION,0};
        CHECK(!day_valid(&bad) && !day_collect(&bad,slot));
    }
    CHECK(day_start(&d, job_slot(GRILL,5), PATTY) && day_start(&d, job_slot(OVEN,5), BUN));
    CHECK(day_move(&d, &t, t.count-1, (Cell){9,8}) && d.extra_plots[8].y == 8);
    CHECK(day_step(&d, INT_MAX));
    for (int i = 3; i < PLOT_COUNT; ++i) CHECK(day_collect(&d, job_slot(FARM,i)));
    d.kitchen.stock[d.wishes[DAVE].food] = 1;
    CHECK(day_deliver(&d, DAVE, 151, NULL) && d.growth_orders == 150);
    CHECK(day_fulfilled(&d) == 302 && day_valid(&d));
    FirstDay bad = d;
    bad.growth_orders = 151;
    CHECK(!day_valid(&bad));
    d.wishes[DAVE].served = INT_MAX;
    CHECK(day_fulfilled(&d) == INT_MAX && day_plot_limit(&d) == 12 && day_valid(&d));
    d.extra_plots[1] = (Cell){-1,-1};
    CHECK(!day_valid(&d) && !day_town(&d, &t));
}

static void check_wishes(FirstDay d, int who, int expected)
{
    int seen = 0;
    Wish *w = &d.wishes[who];
    for (int i = 0; i < 128; ++i) {
        w->wait = 0;
        int meal = w->food;
        d.kitchen.stock[meal] = 1;
        Payout offer = day_offer(&d, who), paid;
        int growth = d.growth_orders;
        CHECK(day_deliver(&d, who, w->served, &paid) && !d.kitchen.stock[meal]);
        CHECK(d.growth_orders == growth + 1);
        if (meal == JELLIED_TOAST || meal == JELLY_PATTY) {
            CHECK(offer.coins == 50 && offer.xp == 1 && paid.coins == 50);
            CHECK(paid.xp > 1 || paid.jelly > 0);
            CHECK(w->wait >= 241 * SIM_HZ && w->wait <= 243 * SIM_HZ);
        }
        CHECK(day_valid(&d));
        seen |= 1 << w->food;
    }
    CHECK(seen == (expected | (1 << TOAST))); // Bakery offers ordinary Toast, too.
}

static void check_home_jobs(FirstDay d)
{
    Kitchen *k = &d.kitchen;
    k->stock[TOAST] = 2;
    d.jelly = 1;
    CHECK(day_slots(&d, HOME_KITCHEN) == 2);
    CHECK(!day_start(&d, 30, JELLIED_TOAST));
    CHECK(day_start(&d, 29, JELLIED_TOAST));
    CHECK(!day_start(&d, 24, JELLIED_TOAST) && k->stock[TOAST] == 1 && !d.jelly);
    day_step(&d, 10 * SIM_HZ);
    d.jelly = 2;
    CHECK(day_start(&d, 24, JELLIED_TOAST));
    CHECK(!k->stock[TOAST] && d.jelly == 1);
    CHECK(day_step(&d, 20 * SIM_HZ));
    CHECK(day_collect(&d, 29) && !day_collect(&d, 24));
    CHECK(k->jobs[24].ticks == 10 * SIM_HZ && day_slots(&d, HOME_KITCHEN) == 2);
    CHECK(!day_start(&d, 29, JELLIED_TOAST) && d.jelly == 1);
    CHECK(day_step(&d, 10 * SIM_HZ) && day_collect(&d, 24));
    CHECK(k->stock[JELLIED_TOAST] == 3 && day_valid(&d));
}

static void check_jelly(FirstDay d, Town t)
{
    const int units[] = {3016, 3052};
    for (int i = 0; i < 2; ++i) {
        CHECK(!unit_accepts_food(units[i], BURGER) && !unit_accepts_food(units[i], JELLY_PATTY));
        CHECK(unit_accepts_food(units[i], SALAD) && unit_accepts_food(units[i], JELLIED_TOAST));
    }
    int salad = 1 << SALAD, burger = 1 << BURGER, toast = 1 << JELLIED_TOAST;
    check_wishes(d, SQUIDWARD, salad);
    check_wishes(d, PATRICK, burger);
    CHECK(!day_slots(&d, HOME_KITCHEN) && day_can_start(&d, 5, TOAST));
    FirstDay bad = d;
    bad.jelly_toast_made = 1;
    CHECK(!day_valid(&bad));
    bad = d;
    bad.kitchen.stock[TOAST] = 1;
    CHECK(day_valid(&bad) && !day_start(&bad, 24, JELLIED_TOAST));
    bad = d;
    bad.kitchen.jobs[5] = (Job){TOAST,0};
    CHECK(day_valid(&bad) && day_collect(&bad, 5));
    bad = d;
    bad.wishes[PATRICK].food = JELLIED_TOAST;
    CHECK(!day_valid(&bad));

    CHECK(day_build(&d, &t, (Object){NET_STORE,12,6}) && day_valid(&d));
    CHECK(day_slots(&d, HOME_KITCHEN) == 1 && day_recipe(&d, JELLIED_TOAST));
    check_wishes(d, SQUIDWARD, salad | toast);
    check_wishes(d, PATRICK, burger | toast);
    bad = d;
    bad.kitchen.stock[JELLIED_TOAST] = 1;
    CHECK(!day_valid(&bad));
    bad = d;
    bad.kitchen.stock[JELLY_PATTY] = 1;
    CHECK(!day_valid(&bad));
    bad = d;
    bad.kitchen.jobs[3] = (Job){JELLY_PATTY,0};
    CHECK(!day_valid(&bad));
    bad = d;
    bad.jelly_toast_made = 2;
    CHECK(!day_valid(&bad));

    finish(&d, 5, TOAST);
    d.jelly = 0;
    CHECK(!day_can_start(&d, 24, JELLIED_TOAST) && !day_start(&d, 24, JELLIED_TOAST));
    CHECK(d.kitchen.stock[TOAST] == 1);
    d.jelly = 2;
    d.kitchen.stock[BURGER] = 1;
    CHECK(!day_can_start(&d, 29, JELLIED_TOAST) && !day_start(&d, 29, JELLIED_TOAST));
    bad = d;
    bad.kitchen.jobs[29] = (Job){JELLIED_TOAST,0};
    CHECK(!day_valid(&bad) && !day_collect(&bad, 29));
    // The delivery milestone works independently of the first collection.
    FirstDay growth = d;
    growth.growth_orders = 54;
    CHECK(day_slots(&growth, HOME_KITCHEN) == 1);
    growth.growth_orders = 55;
    CHECK(day_slots(&growth, HOME_KITCHEN) == 2 && day_valid(&growth));
    finish(&growth, 29, JELLIED_TOAST);
    CHECK(day_slots(&growth, HOME_KITCHEN) == 3);
    CHECK(day_start(&d, 24, JELLIED_TOAST) && day_valid(&d));
    CHECK(!day_start(&d, 24, JELLIED_TOAST) && d.jelly == 1 && !d.kitchen.stock[TOAST]);
    CHECK(day_step(&d, 30 * SIM_HZ) && !day_recipe(&d, JELLY_PATTY));
    CHECK(day_slots(&d, HOME_KITCHEN) == 1);
    CHECK(!day_start(&d, 3, JELLY_PATTY) && d.jelly == 1 && d.kitchen.stock[BURGER] == 1);
    bad = d;
    bad.kitchen.xp = INT_MAX;
    CHECK(!day_collect(&bad, 24) && !bad.jelly_toast_made);
    int start_xp = d.kitchen.xp;
    CHECK(day_collect(&d, 24) && d.jelly_toast_made && day_recipe(&d, JELLY_PATTY));
    check_home_jobs(d);
    finish(&d, 3, JELLY_PATTY);
    CHECK(d.jelly == level_rewards(start_xp,d.kitchen.xp).jelly && !d.kitchen.stock[BURGER]);
    check_wishes(d,KRABS,salad | toast | burger | (1 << JELLY_PATTY) | (1 << TOAST));
    check_wishes(d,SPONGEBOB,salad | burger);
    check_wishes(d,DAVE,salad | burger);
    check_wishes(d,PATRICK,toast | burger | (1 << JELLY_PATTY));
    check_wishes(d,SQUIDWARD,salad | toast);
    const int forbidden[] = {BURGER, JELLY_PATTY, CROUTONS};
    for (int i = 0; i < 3; ++i) {
        bad = d;
        bad.wishes[SQUIDWARD] = (Wish){forbidden[i],0,1};
        bad.kitchen.stock[forbidden[i]] = 1;
        CHECK(!day_valid(&bad) && !day_hungry(&bad, SQUIDWARD));
        CHECK(!day_deliver(&bad, SQUIDWARD, 1, NULL));
        CHECK(bad.random == d.random && bad.kitchen.stock[forbidden[i]] == 1);
    }
}

static void check_arrivals(FirstDay d, Town t, int first)
{
    int second = first == PATRICK ? SQUIDWARD : PATRICK;
    int lot = day_home_lot(first), other = day_home_lot(second);
    CHECK(day_tenant(lot) == first && day_tenant(other) == second);
    CHECK(day_tenant(BAKERY_LOT) == -1 && day_home_lot(KRABS) == -1);
    CHECK(day_lot_index(&d, lot) == -1 && !day_unlocked(&d, lot));
    CHECK(day_expand(&d, 1) && !day_unlocked(&d, lot));
    CHECK(day_start_clearing(&d, (Cell){9,0}, 0, FLOWERS, NULL));
    CHECK(day_unlocked(&d, lot) && day_unlocked(&d, other));
    CHECK(!day_start(&d, job_slot(GRILL,2), PATTY) && !day_start(&d, job_slot(OVEN,3), BUN));
    CHECK(!day_build(&d, &t, (Object){GARDEN,9,7}));
    Object home = {lot_kinds[lot],9,1};
    d.kitchen.coins = lot_prices[lot] - 1;
    CHECK(!day_build(&d, &t, home));
    d.kitchen.coins = 5000;
    int xp = d.kitchen.xp;
    d.kitchen.xp = INT_MAX - 9;
    CHECK(!day_build(&d, &t, home) && d.kitchen.coins == 5000 && t.count == 9);
    d.kitchen.xp = xp;
    CHECK(day_build(&d, &t, home) && !day_build(&d, &t, home));
    CHECK(d.kitchen.coins == 5000 - lot_prices[lot] && d.kitchen.xp == xp + 10);
    CHECK(day_lot_index(&d, lot) == 9 && day_lot_index(&d, other) == -1);
    CHECK(day_hungry(&d, first) && !day_hungry(&d, second) && day_valid(&d));
    CHECK(day_move(&d, &t, 9, (Cell){10,2}) && d.lots[lot].x == 10);
    FirstDay bad = d;
    bad.visits[second] = -1;
    CHECK(!day_valid(&bad));
    bad = d;
    bad.wishes[second].served = 1;
    CHECK(!day_valid(&bad));
    d.wishes[DAVE].served = 150;
    d.wishes[DAVE].wait = 0;
    d.kitchen.stock[d.wishes[DAVE].food] = 1;
    CHECK(day_deliver(&d, DAVE, 150, NULL) && !d.growth_orders);
    CHECK(day_plot_limit(&d) == 4 && !day_next_plot_wishes(&d));
    bad = d;
    bad.growth_orders = 1;
    CHECK(!day_valid(&bad));
    CHECK(day_slots(&d, GRILL) == 3 && day_slots(&d, OVEN) == 3);
    CHECK(day_build(&d, &t, (Object){GARDEN,9,6}));
    CHECK(day_start(&d, job_slot(FARM,3), TOMATO));
    day_step(&d, 7);
    int left = day_rent_left(&d, first), coins = d.kitchen.coins;
    xp = d.kitchen.xp;
    CHECK(day_build(&d, &t, (Object){lot_kinds[other],14,2}));
    CHECK(day_fulfilled(&d) == 151 && !d.growth_orders && day_next_plot_wishes(&d) == 25);
    CHECK(day_plot_limit(&d) == 5 && day_slots(&d, GRILL) == 4 && day_slots(&d, OVEN) == 4);
    bad = d;
    bad.growth_orders = -1;
    CHECK(!day_valid(&bad));
    bad.wishes[DAVE].served = 1;
    bad.growth_orders = 2;
    CHECK(!day_valid(&bad));
    CHECK(d.kitchen.coins == coins - lot_prices[other] && d.kitchen.xp == xp + 10);
    CHECK(day_lot_index(&d, PATRICK_LOT) == 9 && t.objects[9].kind == ROCK_HOME);
    CHECK(day_lot_index(&d, SQUIDWARD_LOT) == 10 && t.objects[10].kind == MOAI);
    CHECK(t.objects[11].kind == GARDEN && day_move(&d, &t, 11, (Cell){9,7}));
    CHECK(d.extra_plots[0].y == 7 && day_rent_left(&d, first) == left);
    CHECK(d.kitchen.jobs[job_slot(FARM,3)].ticks == 40 * SIM_HZ - 7);
    CHECK(d.wishes[PATRICK].food == BURGER && d.wishes[SQUIDWARD].food == SALAD);
    d.kitchen.stock[BURGER] = d.kitchen.stock[SALAD] = 1;
    CHECK(day_deliver(&d, PATRICK, 0, NULL) && day_deliver(&d, SQUIDWARD, 0, NULL));
    CHECK(d.growth_orders == 2 && day_fulfilled(&d) == 153);
    CHECK(!day_hungry(&d, first) && !day_hungry(&d, second) && day_valid(&d));
    check_capacity(d, t);
    check_jelly(d, t);
    CHECK(day_step(&d, d.squidward_rent) && d.visits[SQUIDWARD] == -1 && !d.visits[PATRICK]);
    CHECK(day_hungry(&d, first) && day_hungry(&d, second));
    coins = d.kitchen.coins;
    xp = d.kitchen.xp;
    CHECK(day_take_rent(&d, SQUIDWARD) && !day_take_rent(&d, SQUIDWARD));
    CHECK(d.kitchen.coins == coins + 30 && d.kitchen.xp == xp + 2);
    d.visits[SQUIDWARD] = 31;
    CHECK(day_step(&d, d.patrick_rent) && d.visits[PATRICK] == -1 && d.visits[SQUIDWARD] == 31);
    CHECK(day_take_rent(&d, PATRICK) && d.patrick_rent == PATRICK_RENT_TICKS);
    CHECK(d.kitchen.coins == coins + 100 && d.kitchen.xp == xp + 8 && day_valid(&d));
}

int main(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    for (int food = 0; food < FOOD_COUNT; ++food) CHECK(day_recipe(&d, food) == (food <= BUN));
    CHECK(!day_recipe(&d, -1) && !day_recipe(&d, FOOD_COUNT));
    FirstDay legacy = d;
    legacy.wishes[KRABS].food = SALAD;
    legacy.wishes[SPONGEBOB].food = BURGER;
    CHECK(day_valid(&legacy));
    legacy.wishes[DAVE].food = SALAD;
    CHECK(!day_valid(&legacy));
    CHECK(day_town(&d, &t) && t.count == 6);
    check_construction(d, t);
    CHECK(!day_road(&d, &t, (Cell){18,19}, false));
    CHECK(!day_road(&d, &t, (Cell){9,9}, true));
    CHECK(day_rent_left(&d, SPONGEBOB) == -1 && !day_rent(&d));
    CHECK(day_rent_left(&d, DAVE) == -1 && !day_take_rent(&d, DAVE));
    d.visits[DAVE] = -1;
    CHECK(!day_valid(&d));
    d.visits[DAVE] = 0;
    d.dave_rent--;
    CHECK(!day_valid(&d));
    d.dave_rent++;
    check_early_land(d, t);
    check_outer_parcels(d, t);
    CHECK(day_present(&d, KRABS) && !day_present(&d, DAVE));
    CHECK(!day_start(&d, 0, LETTUCE));
    CHECK(!day_build(&d, &t, (Object){PINEAPPLE,18,18}));
    CHECK(!day_build(&d, &t, (Object){PINEAPPLE,0,0}));
    CHECK(!day_build(&d, &t, (Object){PINEAPPLE,-1,-1}));
    CHECK(day_build(&d, &t, (Object){PINEAPPLE,13,21}));
    CHECK(day_present(&d, SPONGEBOB) && !day_start(&d, 5, BUN));
    check_pots(d,t);
    CHECK(!day_unlocked(&d, DAVE_LOT));
    finish(&d, 0, TOMATO);
    finish(&d, 1, LETTUCE);
    finish(&d, 3, PATTY);
    finish(&d, 4, KETCHUP);
    CHECK(!day_unlocked(&d, DAVE_LOT));
    CHECK(day_start(&d, 3, BURGER));
    CHECK(day_unlocked(&d, DAVE_LOT));
    CHECK(!day_build(&d, &t, (Object){DAVE_HOME,13,21}));
    CHECK(d.kitchen.coins == 180);
    check_timed_dave(d, t);
    CHECK(day_build(&d, &t, (Object){DAVE_HOME,20,21}));
    check_rent(d);
    CHECK(day_hungry(&d,DAVE) && !day_hungry(&d, SPONGEBOB));
    Payout paid;
    CHECK(!day_deliver(&d, DAVE, 0, &paid));
    CHECK(day_step(&d, 120 * SIM_HZ) && day_collect(&d, 3));
    CHECK(day_deliver(&d, DAVE, 0, &paid));
    CHECK(paid.coins == 57 && paid.xp == 46 && d.kitchen.coins == 107 + 115);
    CHECK(d.random == 599575143u && d.wishes[DAVE].food == SALAD &&
          d.wishes[DAVE].wait == 362 * SIM_HZ);
    CHECK(!day_deliver(&d, DAVE, 0, &paid) && day_hungry(&d, SPONGEBOB));
    check_timed_neighbors(d, t);
    CHECK(day_build(&d, &t, (Object){BAKERY,20,9}) && d.kitchen.coins == 57 + 115);
    check_land(d, t);
    check_roads(d, t);
    check_clearing(d, t);
    check_moves(d, t);
    check_arrivals(d, t, PATRICK);
    check_arrivals(d, t, SQUIDWARD);
    finish(&d, 7, BUN);
    finish(&d, 4, SALAD);
    CHECK(day_deliver(&d, SPONGEBOB, 0, &paid) && paid.coins == 13);
    CHECK(day_rent(&d) && !day_rent(&d));
    CHECK(day_step(&d, d.wishes[DAVE].wait));
    CHECK(day_hungry(&d, DAVE));
    int meal = d.wishes[DAVE].food;
    d.kitchen.stock[meal] = 2;
    CHECK(!day_deliver(&d, DAVE, 0, &paid));
    CHECK(day_deliver(&d, DAVE, 1, &paid));
    CHECK(paid.coins == (meal == BURGER ? 47 : 13));
    CHECK(d.kitchen.stock[meal] == 1 && day_valid(&d));
    return 0;
}
