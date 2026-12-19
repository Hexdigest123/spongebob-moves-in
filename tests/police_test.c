#include "core/elapsed.h"
#include "core/level.h"
#include "core/preferences.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static void construct(FirstDay *d)
{
    Town town;
    day_init(d);
    CHECK(day_valid(d) && day_town(d,&town));
    CHECK(day_build(d,&town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 1000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,&town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    d->kitchen.xp = 475;
    CHECK(!day_unlocked(d,POLICE_LOT));
    CHECK(day_begin_build(d,&town,(Object){BAKERY,20,9},0));
    CHECK(!day_unlocked(d,POLICE_LOT));
    CHECK(day_build_step(d,MAX_BUILD_TICKS));
    d->kitchen.xp = 474;
    CHECK(!day_unlocked(d,POLICE_LOT));
    d->kitchen.xp = 475;
    CHECK(day_unlocked(d,POLICE_LOT));
    Object station = {POLICE_STATION,9,9};
    CHECK(footprints[POLICE_STATION].w == 3 && footprints[POLICE_STATION].h == 3);
    d->kitchen.coins = 599;
    CHECK(!day_begin_build(d,&town,station,0));
    d->kitchen.coins = 600;
    CHECK(day_begin_build(d,&town,station,0) && !d->kitchen.coins);
    CHECK(!day_unlocked(d,POLICE_LOT) && day_valid(d));
    CHECK(d->construction[POLICE_LOT] == 300*SIM_HZ);
    CHECK(!day_build_step(d,300*SIM_HZ-1) && day_population(d) == 3);
    CHECK(!d->police_welcome && d->kitchen.xp == 475);
    for (int i = OFFICER_TALL; i <= OFFICER_SHORT; ++i) {
        CHECK(!day_present(d,i) && !day_work_start(d,i) && day_rent_left(d,i) == -1);
        FirstDay bad = *d;
        --bad.police_rent[i-OFFICER_TALL];
        CHECK(!day_valid(&bad));
    }
    FirstDay offline = *d;
    offline.saved_at = 1;
    CHECK(day_elapsed(&offline,9) == (UINT64_C(1)<<POLICE_LOT));
    CHECK(offline.police_welcome && day_valid(&offline));
    CHECK(offline.police_rent[0] == POLICE_RENT_TICKS-7 && offline.police_rent[1] == POLICE_RENT_TICKS-7);
    d->police_welcome = 1;
    CHECK(!day_valid(d));
    d->police_welcome = 0;
    CHECK(day_build_step(d,1) == (UINT64_C(1)<<POLICE_LOT));
    CHECK(d->police_welcome == 1 && day_population(d) == 5 && d->kitchen.xp == 485);
    CHECK(day_tenant(POLICE_LOT) == OFFICER_TALL && day_valid(d));
    d->police_welcome = 0;
    CHECK(!day_build_step(d,1) && !d->police_welcome);
    CHECK(!strcmp(resident_names[OFFICER_TALL],"Officer Sage"));
    CHECK(!strcmp(resident_names[OFFICER_SHORT],"Officer Coral"));
    CHECK(d->wishes[OFFICER_TALL].food == SALAD && d->wishes[OFFICER_SHORT].food == BURGER);
    for (int i = OFFICER_TALL; i <= OFFICER_SHORT; ++i) {
        CHECK(day_home_lot(i) == POLICE_LOT && day_hungry(d,i));
        CHECK(resident_unit(i) == 3003 && preference_weight(i,APPLE_JUICE) == 899999);
        CHECK(preference_weight(i,BURGER) == 400000 && preference_weight(i,TOAST) == 8);
    }
}

static void rent(FirstDay d)
{
    day_step(&d,21600*SIM_HZ-1);
    CHECK(d.police_rent[0] == 1 && d.police_rent[1] == 1);
    CHECK(day_step(&d,1) && d.visits[OFFICER_TALL] == -1 && d.visits[OFFICER_SHORT] == -1);
    CHECK(!day_work_start(&d,OFFICER_SHORT) && day_valid(&d));
    CHECK(day_take_rent(&d,OFFICER_SHORT) && !day_take_rent(&d,OFFICER_SHORT));
    CHECK(d.kitchen.coins == 25 && d.kitchen.xp == 487);
    d.visits[OFFICER_SHORT] = 0;
    CHECK(day_work_start(&d,OFFICER_SHORT) && !day_work_start(&d,OFFICER_TALL));
    day_step(&d,17);
    CHECK(day_take_rent(&d,OFFICER_TALL) && d.kitchen.coins == 50 && d.kitchen.xp == 489);
    CHECK(d.police_rent[0] == POLICE_RENT_TICKS && d.police_rent[1] == POLICE_RENT_TICKS-17);
    CHECK(d.visits[OFFICER_TALL] == -1 && !d.visits[OFFICER_SHORT] && day_valid(&d));
}

static void jobs(FirstDay d, int first, int other)
{
    d.kitchen.stock[SALAD] = d.kitchen.stock[BURGER] = 1;
    CHECK(day_deliver(&d,first,0,NULL));
    CHECK(!strcmp(work_name(first),"Work Hard...ly"));
    CHECK(day_work_start(&d,first) && day_work_enter(&d,first));
    CHECK(day_work_start(&d,other) && day_work_enter(&d,other));
    CHECK(day_away(&d,first) && day_away(&d,other) && day_valid(&d));
    d.saved_at = 1;
    day_elapsed(&d,300*SIM_HZ);
    CHECK(d.work[first].ticks == 1 && d.work[other].ticks == 1);
    CHECK(day_step(&d,1) && !day_away(&d,first) && !day_police_ready(&d));
    FirstDay both = d;
    CHECK(day_deliver(&both,other,0,NULL) && !day_police_claim(&both,NULL));
    both.police_reward = 1;
    CHECK(!day_valid(&both));
    Payout paid;
    CHECK(day_work_claim(&d,first,&paid) && paid.coins == 11 && paid.xp == 5 && !paid.jelly);
    CHECK(!day_police_ready(&d) && !day_work_start(&d,first));
    CHECK(day_deliver(&d,other,0,NULL) && day_police_ready(&d));
    int coins = d.kitchen.coins, xp = d.kitchen.xp, jelly = d.jelly;
    d.kitchen.coins = INT_MAX;
    CHECK(!day_police_claim(&d,NULL) && day_police_ready(&d));
    d.kitchen.coins = coins;
    CHECK(day_police_claim(&d,&paid) && paid.coins == 100 && paid.xp == 25 && paid.jelly == 1);
    CHECK(d.kitchen.coins == coins+100 && d.kitchen.xp == xp+25 && d.jelly == jelly+1);
    day_step(&d,ACTIVITY_COOLDOWN_TICKS-1);
    CHECK(day_work_claim(&d,other,NULL) && !day_police_claim(&d,NULL));
    CHECK(d.cooldown[first] == 1 && d.cooldown[other] == ACTIVITY_COOLDOWN_TICKS);
    CHECK(day_step(&d,1) && day_work_start(&d,first) && !day_work_start(&d,other));
    CHECK(day_valid(&d));
}

static void capacity(FirstDay d)
{
    // Exercise the slot calculation with every home occupied.
    for (int who = SPONGEBOB; who < RESIDENT_COUNT; ++who)
        d.lots[day_home_lot(who)] = (Cell){0,0};
    d.lots[NET_LOT] = (Cell){1,1};
    d.kitchen.xp = 3000;
    CHECK(day_population(&d) == RESIDENT_COUNT-2); // Gene and Neptune still need invitations.
    CHECK(day_slots(&d,HOME_KITCHEN) == HOME_COUNT && day_level_job(&d,4));
}

int main(void)
{
    FirstDay d;
    construct(&d);
    rent(d);
    jobs(d,OFFICER_TALL,OFFICER_SHORT);
    jobs(d,OFFICER_SHORT,OFFICER_TALL);
    capacity(d);
    return 0;
}
