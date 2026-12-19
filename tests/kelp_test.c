#include "core/elapsed.h"
#include "core/preferences.h"
#include "core/quests.h"
#include "core/selling.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static void batch(FirstDay *d, int food)
{
    int slot = job_slot(recipes[food].station,0);
    CHECK(day_start(d,slot,food));
    day_step(d,day_recipe_ticks(d,food));
    CHECK(day_collect(d,slot) && day_valid(d));
}

static FirstDay open_shop(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    CHECK(day_town(&d,&t));
    CHECK(day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    batch(&d,LETTUCE);
    batch(&d,TOMATO);
    batch(&d,PATTY);
    batch(&d,KETCHUP);
    batch(&d,BURGER);
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(&d,DAVE,0,NULL));
    d.kitchen.coins = 50000;
    CHECK(day_build(&d,&t,(Object){BAKERY,20,9}));
    CHECK(day_expand(&d,1));
    CHECK(day_start_clearing(&d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&d,&t,(Object){MOAI,10,1}));
    CHECK(day_build(&d,&t,(Object){ROCK_HOME,15,1}));
    CHECK(!day_start(&d,0,FOOD_KELP));
    CHECK(day_build(&d,&t,(Object){NET_STORE,10,5}));
    CHECK(day_start(&d,0,FOOD_KELP));
    CHECK(day_start(&d,1,FOOD_KELP));
    CHECK(!day_collect(&d,0) && !d.kelp_harvests);
    day_step(&d,600*SIM_HZ);
    CHECK(!day_unlocked(&d,KELPSHAKE_LOT));
    FirstDay bad = d;
    bad.kelp_harvests = INT_MAX;
    CHECK(!day_collect(&bad,0) && !bad.kitchen.stock[FOOD_KELP]);
    CHECK(day_collect(&d,0) && d.kelp_harvests == 1 && !day_unlocked(&d,KELPSHAKE_LOT));
    CHECK(day_build(&d,&t,(Object){CHUM_BUCKET,13,5}));
    CHECK(day_unlocked(&d,KELPSHAKE_LOT));
    bad = d;
    bad.kelp_harvests = 0;
    CHECK(!day_unlocked(&bad,KELPSHAKE_LOT) && !day_valid(&bad));
    int xp = d.kitchen.xp, coins = d.kitchen.coins;
    CHECK(day_begin_build(&d,&t,(Object){KELPSHAKE,15,5},0));
    CHECK(d.kitchen.coins == coins-1000 && d.construction[KELPSHAKE_LOT] == 300*SIM_HZ);
    CHECK(!day_build_step(&d,300*SIM_HZ-1) && day_valid(&d));
    int a = job_slot(SHAKE_BAR,0), b = job_slot(SHAKE_BAR,1);
    CHECK(!day_slots(&d,SHAKE_BAR) && !day_start(&d,a,KELP_SHAKE));
    bad = d;
    bad.kitchen.jobs[a] = (Job){KELP_SHAKE,1};
    CHECK(!day_valid(&bad));
    CHECK(day_build_step(&d,1) == (UINT64_C(1)<<KELPSHAKE_LOT));
    CHECK(d.kitchen.xp == xp+10 && day_slots(&d,SHAKE_BAR) == 2);
    CHECK(day_start(&d,a,KELP_SHAKE) && !day_start(&d,b,KELP_SHAKE));
    CHECK(day_collect(&d,1) && d.kelp_harvests == 2);
    day_step(&d,20*SIM_HZ);
    CHECK(day_start(&d,b,KELP_SHAKE) && day_valid(&d));
    bad = d;
    ++bad.kitchen.stock[FOOD_KELP];
    CHECK(!day_valid(&bad));
    d.jelly = 100;
    CHECK(day_upgrade(&d,SHAKE_BAR) && day_boost(&d,SHAKE_BAR,5));
    day_step(&d,72*SIM_HZ);
    CHECK(!d.kitchen.jobs[a].ticks && d.kitchen.jobs[b].ticks == 18*SIM_HZ);
    CHECK(!day_collect(&d,b) && !d.shakes_made);
    bad = d;
    bad.shakes_made = INT_MAX;
    CHECK(!day_collect(&bad,a) && !bad.kitchen.stock[KELP_SHAKE]);
    int meal = d.wishes[DAVE].food;
    CHECK(day_collect(&d,a) && d.shakes_made == 1);
    day_step(&d,9*SIM_HZ);
    CHECK(day_collect(&d,b) && d.shakes_made == 2 && d.kitchen.stock[KELP_SHAKE] == 2);
    CHECK(d.wishes[DAVE].food == meal && !recipe_drink(meal) && day_valid(&d));
    return d;
}

static void expire(FirstDay *d, int who)
{
    CHECK(day_hungry(d,who));
    d->wish_age[who] = WISH_TICKS-1;
    CHECK(day_wish_step(d,1) & (1u<<who));
}

static void gates(FirstDay d)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        CHECK(unit_accepts_food(resident_unit(i),KELP_SHAKE) ==
              (i == DAVE || i == SPONGEBOB || i == PATRICK));
    FirstDay empty = d;
    CHECK(day_sell(&empty,KELP_SHAKE,2));
    expire(&empty,DAVE);
    CHECK(empty.wishes[DAVE].food != KELP_SHAKE && day_valid(&empty));
    // Stock must not suppress ordinary juice orders during Dave's movie.
    FirstDay movie = d;
    Town town;
    CHECK(day_town(&movie,&town));
    movie.kitchen.xp = 2000;
    CHECK(day_expand(&movie,2));
    CHECK(day_build(&movie,&town,(Object){MARKET,18,1}));
    CHECK(day_build(&movie,&town,(Object){JUICE_BAR,23,1}));
    CHECK(day_build(&movie,&town,(Object){CINEMA,18,6}));
    // A held lunch for Dave can't reserve the Juice Bar indefinitely.
    FirstDay lunch = movie;
    unsigned pair = (1u<<DAVE) | (1u<<SQUIDWARD);
    lunch.kitchen.stock[SALAD] = lunch.kitchen.stock[BURGER] = 2;
    CHECK(day_request_accept(&lunch,pair,request_preview(&lunch,pair,NULL)));
    for (int i = 0; i < 500 && lunch.wishes[PATRICK].food != ORANGE_JUICE; ++i)
        expire(&lunch,PATRICK);
    CHECK(lunch.wishes[PATRICK].food == ORANGE_JUICE && request_pending(&lunch,DAVE));
    CHECK(day_valid(&lunch));
    CHECK(day_movie_start(&movie) && day_work_enter(&movie,DAVE));
    for (int i = 0; i < 500 && movie.wishes[PATRICK].food != ORANGE_JUICE; ++i) {
        expire(&movie,PATRICK);
        CHECK(movie.wishes[PATRICK].food != KELP_SHAKE);
    }
    CHECK(movie.wishes[PATRICK].food == ORANGE_JUICE && day_valid(&movie));
    FirstDay busy = d;
    busy.wishes[PATRICK].food = ORANGE_JUICE;
    expire(&busy,DAVE);
    CHECK(!recipe_drink(busy.wishes[DAVE].food));
    expire(&d,PATRICK);
    CHECK(!recipe_drink(d.wishes[PATRICK].food));
    expire(&d,DAVE);
    CHECK(d.wishes[DAVE].food == KELP_SHAKE && day_valid(&d));
    CHECK(!day_deliver(&d,DAVE,0,NULL));
    FirstDay bad = d;
    bad.shakes_served = INT_MAX;
    CHECK(!day_deliver(&bad,DAVE,1,NULL) && !day_valid(&bad));
    bad = d;
    bad.kitchen.coins = INT_MAX;
    CHECK(!day_deliver(&bad,DAVE,1,NULL) && !bad.shakes_served && !bad.shake_window[DAVE]);
    CHECK(day_sell(&d,KELP_SHAKE,2) && day_valid(&d));
    CHECK(!day_deliver(&d,DAVE,1,NULL));
    expire(&d,DAVE);
    CHECK(!recipe_drink(d.wishes[DAVE].food) && !d.shakes_served && !d.shake_window[DAVE]);
}

static void serve(FirstDay *d, bool fast)
{
    Wish *w = &d->wishes[DAVE];
    day_advance(d,fast ? (w->wait+19)/20 : w->wait,fast);
    if (w->food != KELP_SHAKE) ++d->kitchen.stock[w->food];
    CHECK(day_deliver(d,DAVE,w->served,NULL) && day_valid(d));
}

static void offline(FirstDay *d)
{
    int fur = d->fur_ticks[DAVE], window = d->shake_window[DAVE];
    day_production_step(d,SHAKE_WINDOW,true);
    d->saved_at = 1;
    day_elapsed(d,2*SHAKE_WINDOW);
    CHECK(d->fur_ticks[DAVE] == fur && d->shake_window[DAVE] == window && day_valid(d));
}

static void neighbors(FirstDay d)
{
    d.kelp_harvests += 4;
    d.shakes_made += 4;
    d.kitchen.stock[KELP_SHAKE] = 4;
    day_advance(&d,20*SIM_HZ,true);
    int left = d.fur_ticks[DAVE];
    d.wishes[DAVE].food = KELP_SHAKE;
    CHECK(day_deliver(&d,DAVE,d.wishes[DAVE].served,NULL));
    CHECK(d.fur_ticks[DAVE] == left && !d.shake_window[DAVE] && day_valid(&d));

    for (int i = SPONGEBOB; i <= PATRICK; ++i) {
        if (i == DAVE) continue;
        FirstDay roll = d;
        for (unsigned seed = 1; seed <= 512; ++seed) {
            roll = d;
            roll.random = seed;
            expire(&roll,i);
            if (roll.wishes[i].food == KELP_SHAKE) break;
        }
        CHECK(roll.wishes[i].food == KELP_SHAKE);
        CHECK(day_deliver(&roll,i,0,NULL) && day_valid(&roll));
        CHECK(roll.shake_window[i] == SHAKE_WINDOW && !roll.fur_ticks[i]);
        d = roll;
    }
    day_advance(&d,15*SIM_HZ,true);
    FirstDay lesson = d;
    lesson.learned[0] = recipes[CROUTONS].did;
    lesson.wishes[KRABS].served = lesson.croutons_made = 1;
    lesson.wishes[SPONGEBOB].food = SALAD;
    expire(&lesson,SPONGEBOB);
    CHECK(lesson.wishes[SPONGEBOB].food == TOAST);
    expire(&d,PATRICK);
    CHECK(d.wishes[PATRICK].food == KELP_SHAKE);
    expire(&d,SPONGEBOB);
    CHECK(!recipe_drink(d.wishes[SPONGEBOB].food));
    CHECK(day_deliver(&d,PATRICK,1,NULL) && day_valid(&d));
    CHECK(d.fur_ticks[PATRICK] == FUR_TICKS && !d.fur_ticks[SPONGEBOB]);
    CHECK(d.shake_window[SPONGEBOB] && !d.shake_window[PATRICK]);
    CHECK(!d.kelp_recovered && d.shakes_served == 6);
}

static void story(FirstDay d, bool fast)
{
    serve(&d,fast);
    CHECK(d.wishes[DAVE].food == KELP_SHAKE);
    day_advance(&d,d.wishes[DAVE].wait,fast);
    CHECK(day_offer(&d,DAVE).coins == 55 && day_offer(&d,DAVE).xp == 1);
    Payout p;
    CHECK(day_deliver(&d,DAVE,d.wishes[DAVE].served,&p));
    CHECK(p.coins == 55 && (p.xp > 1 || p.jelly > 0));
    CHECK(d.wishes[DAVE].wait >= 241*SIM_HZ && d.wishes[DAVE].wait <= 243*SIM_HZ);
    CHECK(!recipe_drink(d.wishes[DAVE].food) && d.shake_window[DAVE] == SHAKE_WINDOW);
    CHECK(!d.fur_ticks[DAVE] && d.shakes_served == 1);
    offline(&d);
    FirstDay late = d;
    day_advance(&late,SHAKE_WINDOW-1,fast);
    CHECK(late.shake_window[DAVE] == 1);
    day_advance(&late,1,fast);
    serve(&late,fast);
    serve(&late,fast);
    CHECK(!late.kelp_furry && late.shake_window[DAVE] == SHAKE_WINDOW);
    serve(&d,fast);
    CHECK(d.wishes[DAVE].food == KELP_SHAKE);
    serve(&d,fast);
    CHECK(d.shakes_served == 2 && !d.shake_window[DAVE] && d.fur_ticks[DAVE] == FUR_TICKS);
    CHECK(d.kelp_furry && !d.kelp_recovered && !day_kelp_claim(&d,NULL));
    offline(&d);
    if (fast) neighbors(d);
    FirstDay bad = d;
    bad.shake_window[DAVE] = 1;
    CHECK(!day_valid(&bad));
    bad = d;
    bad.fur_ticks[KRABS] = 1;
    CHECK(!day_valid(&bad));
    bad = d;
    ++bad.fur_ticks[DAVE];
    CHECK(!day_valid(&bad));
    bad = d;
    bad.kelp_reward = 1;
    CHECK(!day_valid(&bad));
    day_advance(&d,FUR_TICKS-1,fast);
    CHECK(d.fur_ticks[DAVE] == 1 && !day_kelp_ready(&d));
    day_advance(&d,1,fast);
    CHECK(!d.fur_ticks[DAVE] && d.kelp_recovered && day_kelp_ready(&d));
    bad = d;
    bad.jelly = INT_MAX;
    CHECK(!day_kelp_claim(&bad,NULL) && !bad.kelp_reward);
    CHECK(day_kelp_claim(&d,&p) && p.coins == 100 && p.xp == 25 && p.jelly == 1);
    CHECK(!day_kelp_claim(&d,NULL) && day_valid(&d));
}

int main(void)
{
    FirstDay d = open_shop();
    gates(d);
    story(d,false);
    story(d,true);
    return 0;
}
