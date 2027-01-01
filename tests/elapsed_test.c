#include "core/elapsed.h"
#include "core/housing.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static void opening(void)
{
    FirstDay d;
    Town town;
    day_init(&d);
    CHECK(day_town(&d,&town));
    CHECK(day_begin_build(&d,&town,(Object){PINEAPPLE,11,22},false));
    int duration = build_ticks(PINEAPPLE_LOT);
    CHECK(!day_elapsed(&d,100) && d.saved_at == 100);
    CHECK(!day_elapsed(&d,0) && !day_elapsed(&d,INT64_MIN) && d.saved_at == 100);
    CHECK(!day_elapsed(&d,107) && d.construction[PINEAPPLE_LOT] == duration-7);
    CHECK(!day_elapsed(&d,107) && !day_elapsed(&d,50));
    CHECK(d.saved_at == 50 && d.construction[PINEAPPLE_LOT] == duration-7);

    FirstDay full = d;
    full.kitchen.coins = INT_MAX;
    CHECK(!day_elapsed(&full,INT64_MAX) && full.construction[PINEAPPLE_LOT] == 1);
    CHECK(full.rent == RENT_TICKS);

    int64_t now = 50 + duration;
    CHECK(day_elapsed(&d,now) == (UINT64_C(1) << PINEAPPLE_LOT));
    CHECK(d.rent == RENT_TICKS-7 && day_valid(&d));
    int coins = d.kitchen.coins;
    CHECK(!day_elapsed(&d,now) && d.rent == RENT_TICKS-7 && d.kitchen.coins == coins);
}

static void builders(FirstDay d)
{
    Town town;
    CHECK(day_town(&d,&town));
    CHECK(city_work_slots(NULL,&d) == 1);
    CHECK(day_begin_build(&d,&town,(Object){JUDY_HOME,13,1},false));
    CHECK(!city_work_slots(NULL,&d));
    int coins = d.kitchen.coins;
    CHECK(!day_begin_build(&d,&town,(Object){HARRY_HOME,13,2},false));
    CHECK(!day_placed(&d,HARRY_LOT) && d.kitchen.coins == coins);
    // A ready star remains on the map but immediately frees its worker.
    d.clearing[0].ticks = 0;
    CHECK(city_work_slots(NULL,&d) == 1);
    CHECK(day_begin_build(&d,&town,(Object){HARRY_HOME,13,2},false));
    d.saved_at = 1;
    d.saved_fast = true;
    d.construction[JUDY_LOT] = 15;
    d.construction[HARRY_LOT] = 13;
    d.builder = JUDY_LOT+1;
    CHECK(day_valid(&d));
    FirstDay walking = d;
    walking.builder = -d.builder;
    // A previous build allowed both construction sites and the clearing
    // job at once. Preserve all three timers, with Patrick opening a slot
    // at production tick 8. The waiting job gets only the last 12 ticks.
    d.clearing[0].ticks = 100;
    CHECK(day_valid(&d) && !city_work_slots(NULL,&d));
    FirstDay live = d;
    CHECK(!day_rent_step(&live,7) && !day_live_build_step(&live,7));
    CHECK(live.clearing[0].ticks == 100);
    day_rent_step(&live,13);
    day_live_build_step(&live,13);
    uint64_t mask = (UINT64_C(1) << JUDY_LOT) | (UINT64_C(1) << HARRY_LOT);
    CHECK(day_elapsed(&d,2) == mask && !d.builder && day_valid(&d));
    CHECK(d.clearing[0].ticks == 88 && live.clearing[0].ticks == 88);
    CHECK(city_work_slots(NULL,&d) == 1);
    CHECK(day_rent_left(&d,JUDY) == 10800*SIM_HZ-12 && day_rent_left(&d,HARRY) == 10800*SIM_HZ-7);
    CHECK(day_rent_left(&live,JUDY) == day_rent_left(&d,JUDY));
    CHECK(day_rent_left(&live,HARRY) == day_rent_left(&d,HARRY));
    CHECK(d.rent == RENT_TICKS-20);
    CHECK(day_elapsed(&walking,2) == mask && day_rent_left(&walking,JUDY) == 10800*SIM_HZ-5);
}

static void production(void)
{
    FirstDay d;
    Town town;
    day_init(&d);
    CHECK(day_town(&d,&town));
    d.kitchen.coins = 50000;
    d.kitchen.xp = 5000;
    CHECK(day_build(&d,&town,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&town,(Object){BAKERY,20,9}));
    CHECK(day_expand(&d,1));
    CHECK(day_start_clearing(&d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_start_clearing(&d,(Cell){26,10},0,CLAM,NULL));
    CHECK(day_build(&d,&town,(Object){MOAI,10,1}));
    CHECK(day_build(&d,&town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&d,&town,(Object){NET_STORE,12,5}));
    CHECK(day_build(&d,&town,(Object){MARKET,15,5}));
    CHECK(day_build(&d,&town,(Object){CHUM_BUCKET,10,5}));
    builders(d);
    CHECK(day_lab_start(&d) && day_work_start(&d,KRABS));
    int grill = job_slot(GRILL,0);
    d.upgrades[FARM] = 1;
    CHECK(day_start(&d,0,ONION) && day_start(&d,grill,PATTY));
    d.boost[FARM] = 3;
    d.market.elapsed = MARKET_TICKS-1;
    d.wish_age[SPONGEBOB] = WISH_TICKS-1;
    d.saved_fast = true;
    d.saved_at = 10;
    CHECK(day_valid(&d));
    FirstDay before = d;
    FirstDay orchard = d;
    CHECK(orchard_plant(&orchard,(Object){ORANGE_TREE,10,8}) && orchard_valid(&orchard));
    FruitTree tree = orchard.trees[0];
    CHECK(!day_elapsed(&orchard,15) && orchard.trees[0].ticks == tree.ticks-100);
    CHECK(!day_elapsed(&orchard,INT64_MAX) && !orchard.trees[0].ticks);
    CHECK(orchard.trees[0].yield == tree.yield && !orchard.kitchen.stock[FOOD_ORANGE]);
    CHECK(d.saved_at == 10 && d.lab_ticks == LAB_TICKS);
    CHECK(!day_elapsed(&d,12) && d.boost[FARM] == 1);
    CHECK(!day_elapsed(&d,15) && !d.boost[FARM]);
    CHECK(d.kitchen.jobs[0].ticks == before.kitchen.jobs[0].ticks-160);
    CHECK(d.kitchen.jobs[grill].ticks == before.kitchen.jobs[grill].ticks-100);
    CHECK(d.lab_ticks == LAB_TICKS-100);
    CHECK(!day_elapsed(&d,INT64_MAX) && d.saved_at == INT64_MAX && day_valid(&d));
    CHECK(!d.kitchen.jobs[0].ticks && d.kitchen.jobs[0].food == ONION);
    CHECK(!d.kitchen.jobs[grill].ticks && d.kitchen.jobs[grill].food == PATTY);
    CHECK(!d.clearing[0].ticks && d.clearing[0].kind == CLAM);
    CHECK(!d.rent && d.visits[SPONGEBOB] == -1);
    CHECK(d.lab_ticks == -1 && !d.robot_parts && d.work[KRABS].phase == WORK_GOING);
    CHECK(d.market.elapsed == MARKET_TICKS-1 && d.wish_age[SPONGEBOB] == WISH_TICKS-1);
    CHECK(d.wishes[DAVE].wait == before.wishes[DAVE].wait && d.random == before.random);
    CHECK(d.kitchen.xp == before.kitchen.xp && d.kitchen.coins == before.kitchen.coins);
    CHECK(day_collect(&d,0) && !day_collect(&d,0));
    CHECK(day_rent(&d) && !day_elapsed(&d,INT64_MAX) && d.rent == RENT_TICKS);
}

int main(void)
{
    opening();
    production();
    return 0;
}
