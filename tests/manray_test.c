#include "core/elapsed.h"
#include "core/level.h"
#include "core/quests.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#define REJECT(day, field, value) do { \
    FirstDay bad = (day); bad.field = (value); CHECK(!day_valid(&bad)); \
} while (0)

static void absent(FirstDay d)
{
    CHECK(day_valid(&d) && !day_present(&d,MAN_RAY) && !day_hungry(&d,MAN_RAY));
    CHECK(d.man_ray_rent == MAN_RAY_RENT_TICKS && day_rent_left(&d,MAN_RAY) == -1);
    CHECK(d.wishes[MAN_RAY].food == BURGER && !day_take_rent(&d,MAN_RAY));
    CHECK(!day_work_unlocked(&d,MAN_RAY) && !day_work_start(&d,MAN_RAY));
    REJECT(d,man_ray_rent,MAN_RAY_RENT_TICKS-1);
    REJECT(d,visits[MAN_RAY],-1);
    REJECT(d,wishes[MAN_RAY].food,TOAST);
    REJECT(d,wishes[MAN_RAY].served,1);
    REJECT(d,wishes[MAN_RAY].wait,1);
    REJECT(d,wish_age[MAN_RAY],1);
    REJECT(d,work[MAN_RAY].phase,WORK_GOING);
    REJECT(d,work_done[MAN_RAY],1);
    REJECT(d,cooldown[MAN_RAY],1);
}

static FirstDay jail(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    absent(d);
    CHECK(GENE == 18 && MAN_RAY == 19 && RESIDENT_COUNT == 20);
    CHECK(ANCHOR_LOT == 50 && JAIL_LOT == 51 && lot_kinds[JAIL_LOT] == JAIL);
    CHECK(day_tenant(JAIL_LOT) == MAN_RAY && day_home_lot(MAN_RAY) == JAIL_LOT);
    CHECK(!strcmp(resident_names[MAN_RAY],"Man Ray") && footprints[JAIL].w == 4 && footprints[JAIL].h == 4);
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.coins = 20000;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    CHECK(JAIL_LEVEL == 18 && JAIL_PRICE == 12000 && lot_prices[JAIL_LOT] == JAIL_PRICE);
    d.kitchen.xp = passport_xp(JAIL_LEVEL);
    CHECK(!day_unlocked(&d,JAIL_LOT) && day_begin_build(&d,&t,(Object){BAKERY,20,9},0));
    CHECK(!day_unlocked(&d,JAIL_LOT) && day_build_step(&d,build_ticks(BAKERY_LOT)));
    Object site = {JAIL,9,9};
    --d.kitchen.xp;
    CHECK(!day_unlocked(&d,JAIL_LOT) && !day_begin_build(&d,&t,site,0));
    ++d.kitchen.xp;
    d.kitchen.coins = JAIL_PRICE-1;
    CHECK(day_unlocked(&d,JAIL_LOT) && !day_begin_build(&d,&t,site,0));
    ++d.kitchen.coins;
    CHECK(day_begin_build(&d,&t,site,0) && !d.kitchen.coins && !day_unlocked(&d,JAIL_LOT));
    CHECK(d.construction[JAIL_LOT] == 600*SIM_HZ && day_skip_cost(&d,JAIL_LOT) == 20);
    CHECK(day_population(&d) == 3 && day_slots(&d,OVEN) == 3);
    REJECT(d,kitchen.xp,passport_xp(JAIL_LEVEL)-1);
    FirstDay skip = d;
    skip.jelly = 20;
    CHECK(day_skip_build(&skip,JAIL_LOT) && !skip.jelly && day_present(&skip,MAN_RAY));
    CHECK(!day_skip_build(&skip,JAIL_LOT) && day_valid(&skip));
    CHECK(!day_build_step(&d,600*SIM_HZ-1));
    absent(d);
    uint64_t opened = UINT64_C(1)<<JAIL_LOT;
    FirstDay away = d;
    away.saved_at = 1;
    away.saved_fast = true;
    CHECK(day_elapsed(&away,2) == opened && away.man_ray_rent == MAN_RAY_RENT_TICKS-19);
    CHECK(!day_elapsed(&away,INT64_MAX) && away.visits[MAN_RAY] == -1 && day_valid(&away));
    CHECK(day_build_step(&d,1) == opened && !day_build_step(&d,1) && day_present(&d,MAN_RAY));
    CHECK(d.kitchen.xp == passport_xp(JAIL_LEVEL)+10 && d.kitchen.xp == away.kitchen.xp);
    CHECK(day_population(&d) == 4 && day_slots(&d,OVEN) == 4 && day_plot_limit(&d) == START_PLOTS);
    CHECK(day_timed_wish(&d,MAN_RAY) && d.wishes[MAN_RAY].food == BURGER && day_valid(&d));
    REJECT(d,man_ray_rent,-1);
    REJECT(d,man_ray_rent,MAN_RAY_RENT_TICKS+1);
    REJECT(d,wishes[MAN_RAY].food,SALAD);
    REJECT(d,wishes[MAN_RAY].food,LEMONADE);
    REJECT(d,shake_window[MAN_RAY],1);
    return d;
}

static void rent(FirstDay d)
{
    CHECK(day_rent_left(&d,MAN_RAY) == 86400*SIM_HZ);
    day_step(&d,MAN_RAY_RENT_TICKS-1);
    CHECK(d.man_ray_rent == 1 && !d.visits[MAN_RAY] && !day_take_rent(&d,MAN_RAY));
    CHECK(day_step(&d,1) && d.visits[MAN_RAY] == -1 && !day_work_start(&d,MAN_RAY));
    int xp = d.kitchen.xp;
    d.kitchen.coins = INT_MAX-119;
    CHECK(!day_take_rent(&d,MAN_RAY) && !d.man_ray_rent && d.kitchen.xp == xp);
    d.kitchen.coins = 0;
    CHECK(day_take_rent(&d,MAN_RAY) && !day_take_rent(&d,MAN_RAY));
    CHECK(d.kitchen.coins == 120 && d.kitchen.xp == xp+10 && d.man_ray_rent == MAN_RAY_RENT_TICKS);
    d.visits[MAN_RAY] = VISIT_TICKS;
    day_wish_step(&d,1);
    CHECK(!d.wish_age[MAN_RAY] && !day_work_start(&d,MAN_RAY) && day_valid(&d));
}

static void cronies(FirstDay d)
{
    Town t;
    CHECK(day_town(&d,&t) && !strcmp(work_name(MAN_RAY),"Visit cronies"));
    CHECK(work_duration(MAN_RAY) == 3600*SIM_HZ && day_work_unlocked(&d,MAN_RAY));
    CHECK(day_work_start(&d,GENE) && day_work_enter(&d,GENE));
    CHECK(day_work_start(&d,MAN_RAY) && !day_work_start(&d,MAN_RAY));
    CHECK(d.work[MAN_RAY].phase == WORK_GOING && !day_lagoon_visit(&d,MAN_RAY));
    REJECT(d,work[MAN_RAY].ticks,TRIP_LIMIT);
    d.saved_at = 1;
    d.saved_fast = true;
    day_elapsed(&d,2);
    CHECK(d.work[MAN_RAY].phase == WORK_GOING && !d.work[MAN_RAY].ticks);
    day_work_abandon(&d,MAN_RAY);
    CHECK(!d.cooldown[MAN_RAY] && day_work_start(&d,MAN_RAY) && day_work_enter(&d,MAN_RAY));
    CHECK(day_move_facing(&d,&t,day_lot_index(&d,JAIL_LOT),(Cell){10,9},3));
    CHECK(d.work[MAN_RAY].phase == WORK_INSIDE && d.work[MAN_RAY].ticks == MAN_RAY_JOB_TICKS);
    CHECK(day_away(&d,MAN_RAY) && !day_wish_step(&d,1) && !d.wish_age[MAN_RAY]);
    REJECT(d,work[MAN_RAY].phase,WORK_OUTSIDE);
    REJECT(d,work[MAN_RAY].ticks,MAN_RAY_JOB_TICKS+1);
    REJECT(d,visits[MAN_RAY],1);
    day_elapsed(&d,d.saved_at+MAN_RAY_JOB_TICKS/20-1);
    CHECK(d.work[MAN_RAY].ticks == 20 && !day_work_claim(&d,MAN_RAY,NULL));
    CHECK(day_work_claim(&d,GENE,NULL) && d.work_done[GENE] == 1 && !d.cooldown[MAN_RAY]);
    CHECK(day_advance(&d,1,true) && d.work[MAN_RAY].phase == WORK_READY && !day_away(&d,MAN_RAY));
    int coins = d.kitchen.coins, xp = d.kitchen.xp;
    d.kitchen.coins = INT_MAX-69;
    CHECK(!day_work_claim(&d,MAN_RAY,NULL) && !d.work_done[MAN_RAY] && !d.cooldown[MAN_RAY]);
    d.kitchen.coins = coins;
    Payout paid;
    CHECK(day_work_claim(&d,MAN_RAY,&paid) && !day_work_claim(&d,MAN_RAY,NULL));
    CHECK(paid.coins == 70 && paid.xp == 18 && !paid.jelly && d.work_done[MAN_RAY] == 1);
    CHECK(d.kitchen.coins == coins+70 && d.kitchen.xp == xp+18 && !d.cooldown[COOLDOWN_SPAR]);
    CHECK(day_work_cooldown(&d,MAN_RAY,false) == ACTIVITY_COOLDOWN_TICKS);
    CHECK(!d.wishes[MAN_RAY].served && day_deliver(&d,MAN_RAY,0,NULL));
    CHECK(d.wishes[MAN_RAY].served == 1 && d.work_done[MAN_RAY] == 1 && day_valid(&d));
    day_elapsed(&d,d.saved_at+ACTIVITY_COOLDOWN_TICKS/20-1);
    CHECK(day_work_start(&d,GENE) && !day_work_start(&d,MAN_RAY) && d.cooldown[MAN_RAY] == 20);
    CHECK(day_advance(&d,1,true) && day_work_start(&d,MAN_RAY) && day_valid(&d));
}

static void lagoon(FirstDay d)
{
    unsigned pair = (1u<<GENE) | (1u<<MAN_RAY);
    CHECK(!school_guest(&d,MAN_RAY) && !day_fish_start(&d,MAN_RAY,false));
    TownRequest order = request_preview(&d,pair,NULL);
    CHECK(order.line[1].who == MAN_RAY && order.line[1].food == BURGER);
    CHECK(day_lagoon_visit(&d,MAN_RAY) && !day_hungry(&d,MAN_RAY));
    CHECK(!day_request_accept(&d,pair,order) && !day_work_start(&d,MAN_RAY));
    d.man_ray_rent = 1;
    CHECK(day_step(&d,LAGOON_TRAVEL) && day_hungry(&d,MAN_RAY) && d.visits[MAN_RAY] == -1);
    CHECK(day_offer(&d,MAN_RAY).coins == 47 && day_deliver(&d,MAN_RAY,0,NULL));
    CHECK(!d.kitchen.stock[BURGER] && d.growth_orders == 1 && day_lagoon_return(&d));
    int wait = d.wishes[MAN_RAY].wait;
    CHECK(wait >= 361*SIM_HZ && wait <= 363*SIM_HZ && day_step(&d,LAGOON_TRAVEL));
    CHECK(d.wishes[MAN_RAY].wait == wait && d.visits[MAN_RAY] == -1 && day_valid(&d));
}

static void full_house(FirstDay d)
{
    Town t;
    d.kitchen.xp = passport_xp(PASSPORT_LAST);
    d.larry_met = 1;
    CHECK(day_town(&d,&t));
    const Object sites[] = {
        {JUDY_HOME,0,0}, {HARRY_HOME,2,0}, {TREEDOME,18,0}, {POLICE_STATION,25,0},
        {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9}, {PUFF_HOME,0,16}, {MUSEUM,0,20},
        {GYM,0,25}, {CHUM_BUCKET,0,29}
    };
    for (size_t i = 0; i < sizeof sites/sizeof sites[0]; ++i) CHECK(day_build(&d,&t,sites[i]));
    CHECK(day_population(&d) == 16 && !passport_claim(&d,PASSPORT_LAST,NULL));
    CHECK(day_welcome_neptune(&d) && day_population(&d) == 17);
    CHECK(passport_goal(PASSPORT_LAST)->subject == 17 && passport_claim(&d,PASSPORT_LAST,NULL));
    CHECK(day_valid(&d) && day_plot_limit(&d) == 5 && !d.growth_orders);
}

int main(void)
{
    FirstDay d = jail();
    rent(d);
    Town t;
    d.kitchen.coins = 100000;
    d.sectors = 0xffff;
    CHECK(day_town(&d,&t) && !day_build(&d,&t,(Object){JAIL,0,0}));
    CHECK(day_start_clearing(&d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&d,&t,(Object){MOAI,10,1}) && day_build(&d,&t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&d,&t,(Object){NET_STORE,12,5}) && day_build(&d,&t,(Object){GOO_SIGN,16,4}));
    CHECK(day_build(&d,&t,(Object){CINEMA,23,17}) && !day_present(&d,GENE));
    CHECK(day_welcome_gene(&d) && !day_welcome_gene(&d) && d.gene_rent == GENE_RENT_TICKS);
    d.kitchen.stock[BURGER] = d.kitchen.stock[TOAST] = 1;
    CHECK(day_valid(&d) && day_population(&d) == 7);
    cronies(d);
    lagoon(d);
    full_house(d);
    return 0;
}
