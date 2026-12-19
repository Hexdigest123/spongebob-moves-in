#include "core/elapsed.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay town(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    CHECK(!day_allowance_start(NULL) && !day_allowance_claim(NULL,NULL));
    CHECK(!allowance_member(NULL,PEARL) && !day_allowance_start(&d));
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.coins = 20000;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&t,(Object){BAKERY,20,9}));
    d.kitchen.xp = 800;
    CHECK(day_build(&d,&t,(Object){ANCHOR_HOME,9,9}) && d.pearl_line);
    CHECK(!day_allowance_start(&d) && !day_work_start(&d,PEARL));
    d.pearl_line = 0;
    CHECK(day_valid(&d) && !day_work_start(&d,PEARL) && !day_allowance_claim(&d,NULL));
    CHECK(!strcmp(work_name(PEARL),"Weekly allowance"));
    CHECK(work_duration(PEARL) == 3600*SIM_HZ && work_duration(PEARL) == ALLOWANCE_TICKS);
    Payout reward = work_reward(PEARL);
    CHECK(reward.coins == 140 && reward.xp == 30 && !reward.jelly);
    return d;
}

static void commute(FirstDay d, int first, int second)
{
    d.visits[PEARL] = -1;
    CHECK(!day_allowance_start(&d));
    d.visits[PEARL] = VISIT_TICKS;
    CHECK(!day_allowance_start(&d));
    d.visits[PEARL] = 0;
    CHECK(day_allowance_start(&d) && !day_allowance_start(&d));
    CHECK(allowance_member(&d,PEARL) && allowance_member(&d,KRABS));
    CHECK(!allowance_member(&d,SPONGEBOB) && !allowance_member(&d,INT_MIN));
    CHECK(day_working(&d,PEARL) && day_working(&d,KRABS) && !day_work_start(&d,KRABS));
    CHECK(d.work[first].phase == WORK_GOING && d.work[second].phase == WORK_GOING);
    CHECK(day_work_enter(&d,first) && !day_work_enter(&d,first));
    CHECK(day_away(&d,first) && !day_away(&d,second));
    d.work[second].ticks = TRIP_LIMIT-1;
    CHECK(!work_step(&d,INT_MAX) && d.work[first].ticks == ALLOWANCE_TICKS);
    CHECK(d.work[second].ticks == TRIP_LIMIT-1 && !day_allowance_claim(&d,NULL));
    FirstDay blocked = d;
    ++blocked.work[second].ticks;
    day_work_abandon(&blocked,second);
    CHECK(!blocked.work[first].phase && !blocked.work[second].phase && day_valid(&blocked));
    CHECK(!blocked.cooldown[PEARL] && !blocked.cooldown[KRABS] && day_allowance_start(&blocked));

    CHECK(day_work_enter(&d,second) && day_away(&d,second) && day_valid(&d));
    FirstDay invalid = d;
    invalid.work[KRABS].ticks = invalid.work[PEARL].ticks = ALLOWANCE_TICKS+1;
    CHECK(!work_valid(&invalid) && !work_step(&invalid,1));
    invalid = d;
    invalid.work_done[PEARL] = invalid.cooldown[PEARL] = 1;
    CHECK(!work_valid(&invalid));
    day_wish_step(&d,37);
    CHECK(!d.wish_age[first] && !d.wish_age[second]);
    CHECK(!work_step(&d,ALLOWANCE_TICKS-1) && d.work[first].ticks == 1 && d.work[second].ticks == 1);
    CHECK(!day_allowance_claim(&d,NULL) && work_step(&d,1) && !work_step(&d,1));
    CHECK(d.work[PEARL].phase == WORK_READY && d.work[KRABS].phase == WORK_IDLE);
    CHECK(allowance_member(&d,PEARL) && !allowance_member(&d,KRABS));
    CHECK(!day_working(&d,PEARL) && !day_working(&d,KRABS) && day_valid(&d));
    CHECK(!day_work_claim(&d,PEARL,NULL) && !day_work_claim(&d,KRABS,NULL));
    CHECK(!day_allowance_start(&d) && !d.cooldown[PEARL] && !d.work_done[PEARL]);

    // Count money can start while the shared pickup is still waiting.
    CHECK(day_work_start(&d,KRABS) && day_work_enter(&d,KRABS));
    int coins = d.kitchen.coins, xp = d.kitchen.xp, jelly = d.jelly;
    Payout paid;
    CHECK(day_allowance_claim(&d,&paid) && !day_allowance_claim(&d,NULL));
    CHECK(paid.coins == 140 && paid.xp == 30 && !paid.jelly);
    CHECK(d.kitchen.coins == coins+140 && d.kitchen.xp == xp+30 && d.jelly == jelly);
    CHECK(!allowance_member(&d,PEARL) && d.work_done[PEARL] == 1 && !d.work_done[KRABS]);
    CHECK(day_work_cooldown(&d,PEARL,false) == 120*SIM_HZ && !d.cooldown[KRABS]);
    CHECK(d.work[KRABS].ticks == COUNT_TICKS && day_valid(&d));
    CHECK(day_production_step(&d,COUNT_TICKS,false) && day_work_claim(&d,KRABS,&paid));
    CHECK(paid.coins == 11 && paid.xp == 5 && !paid.jelly && d.work_done[KRABS] == 1);
}

static void cooldowns(FirstDay d)
{
    CHECK(day_work_start(&d,KRABS) && !day_allowance_start(&d));
    CHECK(day_work_enter(&d,KRABS) && !day_allowance_start(&d));
    CHECK(work_step(&d,COUNT_TICKS) && !day_allowance_start(&d));
    CHECK(day_work_claim(&d,KRABS,NULL) && !day_work_start(&d,KRABS));
    CHECK(day_allowance_start(&d) && day_work_enter(&d,KRABS) && day_work_enter(&d,PEARL));
    CHECK(d.cooldown[KRABS] == ACTIVITY_COOLDOWN_TICKS && day_valid(&d));
    CHECK(day_production_step(&d,ALLOWANCE_TICKS/20-1,true) && !d.cooldown[KRABS]);
    CHECK(d.work[KRABS].ticks == 20 && d.work[PEARL].ticks == 20);
    CHECK(day_production_step(&d,1,true) && day_allowance_claim(&d,NULL));
    CHECK(!day_production_step(&d,ACTIVITY_COOLDOWN_TICKS/20-1,true));
    CHECK(!day_allowance_start(&d) && d.cooldown[PEARL] == 20 && d.work_done[KRABS] == 1);
    CHECK(day_production_step(&d,1,true) && day_allowance_start(&d) && day_valid(&d));
}

static void concurrent(FirstDay d)
{
    Town t;
    CHECK(day_town(&d,&t) && day_expand(&d,1) && day_expand(&d,2));
    CHECK(day_build(&d,&t,(Object){BOATING_SCHOOL,9,0}));
    CHECK(day_build(&d,&t,(Object){PUFF_HOME,16,0}));
    CHECK(day_build(&d,&t,(Object){MUSEUM,20,0}) && day_welcome_neptune(&d));
    int slots = day_slots(&d,GRILL);
    for (int i = 0; i < slots; ++i) CHECK(day_start(&d,job_slot(GRILL,i),PATTY));
    CHECK(day_contest_start(&d) && day_allowance_start(&d) && day_work_start(&d,DAVE));
    CHECK(day_work_enter(&d,NEPTUNE) && day_work_enter(&d,SPONGEBOB));
    CHECK(day_work_enter(&d,KRABS) && day_valid(&d));
    CHECK(day_step(&d,180*SIM_HZ) && day_work_claim(&d,DAVE,NULL));
    for (int i = 0; i < slots; ++i) CHECK(day_collect(&d,job_slot(GRILL,i)));
    CHECK(d.work[KRABS].ticks == ALLOWANCE_TICKS && day_work_enter(&d,PEARL));
    CHECK(day_step(&d,GRILL_CONTEST_TICKS-180*SIM_HZ) && day_contest_claim(&d,NULL));
    CHECK(d.work[PEARL].ticks == 180*SIM_HZ && d.visits[PEARL] == -1 && day_valid(&d));
    CHECK(day_step(&d,180*SIM_HZ) && day_take_rent(&d,PEARL));
    d.kitchen.stock[BURGER] = day_stock_limit(&d,BURGER);
    CHECK(!contest_room(&d) && day_allowance_claim(&d,NULL) && day_valid(&d));
    CHECK(d.kitchen.stock[BURGER] == day_stock_limit(&d,BURGER));
}

static void wallet(FirstDay d)
{
    CHECK(day_allowance_start(&d) && day_work_enter(&d,PEARL) && day_work_enter(&d,KRABS));
    CHECK(work_step(&d,INT_MAX));
    Payout paid = {2,3,4};
    d.kitchen.coins = INT_MAX-139;
    CHECK(!day_allowance_claim(&d,&paid) && d.work[PEARL].phase == WORK_READY);
    --d.kitchen.coins;
    d.kitchen.xp = INT_MAX-29;
    CHECK(!day_allowance_claim(&d,&paid) && !d.work_done[PEARL] && !d.cooldown[PEARL]);
    CHECK(paid.coins == 2 && paid.xp == 3 && paid.jelly == 4);
    --d.kitchen.xp;
    d.work_done[PEARL] = INT_MAX;
    CHECK(day_allowance_claim(&d,NULL) && d.work_done[PEARL] == INT_MAX);
    CHECK(d.kitchen.coins == INT_MAX && d.kitchen.xp == INT_MAX && day_valid(&d));
}

int main(void)
{
    FirstDay d = town();
    commute(d,KRABS,PEARL);
    commute(d,PEARL,KRABS);
    cooldowns(d);
    concurrent(d);
    wallet(d);
    return 0;
}
