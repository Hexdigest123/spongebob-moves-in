#include "core/day.h"
#include "core/level.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static void unlock(FirstDay *d, Town *town)
{
    day_init(d);
    CHECK(day_valid(d) && day_town(d,town));
    CHECK(day_build(d,town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 10000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,town,(Object){BAKERY,20,9}));
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(d,town,(Object){MOAI,10,1}));
    CHECK(day_build(d,town,(Object){NET_STORE,10,5}));
    CHECK(day_build(d,town,(Object){CHUM_BUCKET,13,5}));
    CHECK(day_expand(d,2));
    CHECK(day_build(d,town,(Object){CHUMINATOR,18,1}));
    CHECK(!day_unlocked(d,WORKSHOP_LOT));
    CHECK(day_lab_start(d) && day_step(d,LAB_TICKS));
    CHECK(day_lab_claim(d,NULL) && day_lab_sell(d) && !d->robot_parts);
    CHECK(day_work_start(d,PLANKTON) && day_work_enter(d,PLANKTON));
    CHECK(day_step(d,DRUM_TICKS));
    d->chum_made = 1;
    d->kitchen.stock[CHUM_BURGER] = 1;
    CHECK(day_wish_step(d,WISH_TICKS) & (1u<<PLANKTON));
    CHECK(day_deliver(d,PLANKTON,0,NULL) && d->chum_served);
    CHECK(!day_unlocked(d,WORKSHOP_LOT)); // Drum reward still waiting.
    CHECK(day_work_claim(d,PLANKTON,NULL) && day_unlocked(d,WORKSHOP_LOT));
    FirstDay missing = *d;
    missing.lab_done = 0;
    CHECK(!day_unlocked(&missing,WORKSHOP_LOT));
    missing = *d;
    missing.chum_served = 0;
    CHECK(!day_unlocked(&missing,WORKSHOP_LOT));
    CHECK(day_valid(d));
}

static void construct(FirstDay *d, Town *town)
{
    Object site = {WORKSHOP,22,1};
    CHECK(footprints[WORKSHOP].w == 2 && footprints[WORKSHOP].h == 2);
    CHECK(build_ticks(WORKSHOP_LOT) == 600*SIM_HZ);
    int population = day_population(d);
    d->kitchen.coins = 499;
    CHECK(!day_begin_build(d,town,site,0) && d->kitchen.coins == 499);
    d->kitchen.coins = 500;
    d->kitchen.xp = 3720;
    CHECK(day_begin_build(d,town,site,0) && !d->kitchen.coins);
    CHECK(!day_unlocked(d,WORKSHOP_LOT) && day_valid(d));
    CHECK(!day_build_step(d,600*SIM_HZ-1) && day_population(d) == population);
    CHECK(d->kitchen.xp == 3720 && day_rent_left(d,BOT_RED) == -1);
    for (int i = BOT_RED; i <= BOT_BLUE; ++i)
        CHECK(!day_present(d,i) && !day_work_start(d,i) && !day_hungry(d,i));
    FirstDay invalid = *d;
    invalid.workshop_rent--;
    CHECK(!day_valid(&invalid));
    CHECK(day_build_step(d,1) == (UINT64_C(1)<<WORKSHOP_LOT));
    CHECK(d->kitchen.xp == 3730 && d->kitchen.coins == 500); // Level 11.
    CHECK(day_population(d) == population+3 && day_tenant(WORKSHOP_LOT) == BOT_RED);
    CHECK(day_valid(d) && !day_build_step(d,1));
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
        CHECK(day_present(d,i) && day_home_lot(i) == WORKSHOP_LOT);
        CHECK(day_hungry(d,i) && d->wishes[i].food == TOAST);
        CHECK(!school_guest(d,i) && !day_fish_start(d,i,false));
    }
    invalid = *d;
    invalid.chum_served = 0;
    CHECK(!day_valid(&invalid));
}

static void meals(FirstDay d)
{
    day_wish_step(&d,WISH_TICKS);
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) CHECK(d.wishes[i].food == TOAST);
    d.kitchen.stock[TOAST] = 2;
    d.kitchen.stock[CHUM_BURGER] = 1;
    CHECK(day_deliver(&d,BOT_GREEN,0,NULL));
    CHECK(d.wishes[BOT_GREEN].food == CHUM_BURGER && d.wishes[BOT_GREEN].wait > 0);
    CHECK(day_deliver(&d,BOT_RED,0,NULL) && d.wishes[BOT_RED].food == TOAST);
    day_wish_step(&d,WISH_TICKS);
    CHECK(d.wishes[BOT_BLUE].food == TOAST && d.wishes[PLANKTON].food != CHUM_BURGER);
    CHECK(day_advance(&d,250*SIM_HZ/20,true) && day_valid(&d));
    CHECK(day_offer(&d,BOT_GREEN).coins == 50);
    CHECK(day_deliver(&d,BOT_GREEN,1,NULL) && !d.kitchen.stock[CHUM_BURGER]);
    CHECK(d.wishes[BOT_GREEN].food == TOAST && !d.wishes[BOT_BLUE].served && day_valid(&d));
    d.wishes[BOT_BLUE].food = SALAD;
    CHECK(!day_valid(&d) && !day_hungry(&d,BOT_BLUE));
}

static void work(FirstDay d)
{
    const char *names[] = {"Breakdance","Short-Circuit","Malfunction"};
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
        CHECK(!strcmp(work_name(i),names[i-BOT_RED]));
        CHECK(day_work_start(&d,i) && d.work[i].phase == WORK_OUTSIDE);
        CHECK(d.work[i].ticks == 14400*SIM_HZ && !day_away(&d,i));
    }
    CHECK(day_valid(&d));
    day_advance(&d,720*SIM_HZ-1,true);
    CHECK(d.work[BOT_RED].ticks == 20 && !day_work_claim(&d,BOT_RED,NULL));
    CHECK(day_advance(&d,1,true));
    int coins = d.kitchen.coins, xp = d.kitchen.xp;
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
        CHECK(d.work[i].phase == WORK_READY && !day_work_cooldown(&d,i,false));
        CHECK(day_work_claim(&d,i,NULL) && !day_work_claim(&d,i,NULL));
        CHECK(d.work_done[i] == 1 && day_work_cooldown(&d,i,false) == 120*SIM_HZ);
        CHECK(!day_work_start(&d,i));
        day_advance(&d,SIM_HZ,true);
    }
    CHECK(d.kitchen.coins == coins+195 && d.kitchen.xp == xp+42);
    CHECK(day_advance(&d,3*SIM_HZ,true));
    CHECK(day_work_start(&d,BOT_RED) && !day_work_start(&d,BOT_GREEN));
    CHECK(day_advance(&d,2*SIM_HZ,true));
    CHECK(day_work_start(&d,BOT_GREEN) && day_work_start(&d,BOT_BLUE) && day_valid(&d));
    d.work[BOT_BLUE].phase = WORK_INSIDE;
    CHECK(!day_valid(&d));
}

static void rent(FirstDay d)
{
    CHECK(day_rent_left(&d,BOT_RED) == 21600*SIM_HZ);
    day_advance(&d,1080*SIM_HZ-1,true);
    CHECK(!day_take_rent(&d,BOT_RED) && !d.visits[BOT_RED]);
    CHECK(day_work_start(&d,BOT_RED) && day_advance(&d,1,true));
    CHECK(d.visits[BOT_RED] == -1 && day_valid(&d));
    for (int i = BOT_GREEN; i <= BOT_BLUE; ++i) {
        CHECK(!d.visits[i] && day_rent_left(&d,i) == -1 && !day_take_rent(&d,i));
        FirstDay invalid = d;
        invalid.visits[i] = -1;
        CHECK(!day_valid(&invalid));
    }
    int coins = d.kitchen.coins, xp = d.kitchen.xp;
    CHECK(day_take_rent(&d,BOT_RED) && !day_take_rent(&d,BOT_RED));
    CHECK(d.kitchen.coins == coins+100 && d.kitchen.xp == xp+18);
    CHECK(d.workshop_rent == WORKSHOP_RENT_TICKS && day_valid(&d));
}

int main(void)
{
    FirstDay day;
    Town town;
    unlock(&day,&town);
    construct(&day,&town);
    meals(day);
    work(day);
    rent(day);
    return 0;
}
