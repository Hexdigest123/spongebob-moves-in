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
    CHECK(day_valid(&d) && !d.gene_joined && !day_present(&d,GENE));
    CHECK(d.gene_rent == GENE_RENT_TICKS && day_rent_left(&d,GENE) == -1);
    CHECK(!day_take_rent(&d,GENE) && !day_hungry(&d,GENE) && !day_deliver(&d,GENE,0,NULL));
    CHECK(!day_work_unlocked(&d,GENE) && !day_work_start(&d,GENE));
    CHECK(d.wishes[GENE].food == TOAST && !d.wishes[GENE].served && !d.visits[GENE]);
    if (!day_built(&d,CINEMA_LOT)) {
        CHECK(!day_welcome_gene(&d));
        REJECT(d,gene_joined,1);
    }
    REJECT(d,gene_joined,2);
    REJECT(d,gene_joined,-1);
    REJECT(d,gene_rent,GENE_RENT_TICKS-1);
    REJECT(d,visits[GENE],-1);
    REJECT(d,wishes[GENE].food,SALAD);
    REJECT(d,wishes[GENE].wait,1);
    REJECT(d,wishes[GENE].served,1);
    REJECT(d,wish_age[GENE],1);
    REJECT(d,work[GENE].phase,WORK_GOING);
    REJECT(d,work_done[GENE],1);
    REJECT(d,cooldown[GENE],1);
}

static FirstDay cinema(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    CHECK(GENE == 18 && !day_welcome_gene(NULL));
    CHECK(!strcmp(resident_names[GENE],"Gene Scallops"));
    CHECK(day_tenant(CINEMA_LOT) == GENE && day_home_lot(GENE) == CINEMA_LOT);
    absent(d);
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.harvests = 3;
    d.kitchen.coins = 20000;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&t,(Object){BAKERY,20,9}));
    d.kitchen.xp = 1140;
    CHECK(day_begin_build(&d,&t,(Object){CINEMA,23,17},0));
    CHECK(!day_build_step(&d,build_ticks(CINEMA_LOT)-1));
    absent(d);
    uint64_t opened = UINT64_C(1)<<CINEMA_LOT;
    FirstDay away = d;
    away.saved_at = 1;
    CHECK(day_elapsed(&away,2+2*GENE_RENT_TICKS) == opened);
    absent(away);
    CHECK(day_welcome_gene(&away) && day_rent_left(&away,GENE) == 28800*SIM_HZ);
    CHECK(day_build_step(&d,1) == opened && d.kitchen.xp == 1140 && day_population(&d) == 3);
    absent(d);
    return d;
}

static FirstDay welcome(FirstDay d)
{
    FirstDay full = d;
    full.kitchen.coins = INT_MAX; // The level-up bonus must fit.
    CHECK(!day_welcome_gene(&full) && !full.gene_joined && full.kitchen.xp == 1140);
    full.kitchen.xp = INT_MAX-9;
    CHECK(!day_welcome_gene(&full) && !full.gene_joined && full.kitchen.xp == INT_MAX-9);

    int coins = d.kitchen.coins, jelly = d.jelly;
    CHECK(day_slots(&d,OVEN) == 3 && day_welcome_gene(&d));
    CHECK(day_present(&d,GENE) && day_population(&d) == 4 && day_slots(&d,OVEN) == 4);
    CHECK(day_plot_limit(&d) == START_PLOTS && passport_goal(PASSPORT_LAST)->subject == 17);
    CHECK(!day_welcome_gene(&d) && d.kitchen.xp == 1150 && d.kitchen.coins == coins+250);
    CHECK(d.jelly == jelly+5 && day_rent_left(&d,GENE) == GENE_RENT_TICKS && day_valid(&d));
    REJECT(d,gene_rent,-1);
    REJECT(d,gene_rent,GENE_RENT_TICKS+1);
    REJECT(d,shake_window[GENE],1);
    REJECT(d,fur_ticks[GENE],1);
    REJECT(d,wishes[GENE].food,BURGER);
    REJECT(d,wishes[GENE].food,SEA_SIR_SALAD); // Lesson still locked.
    return d;
}

static void toast(FirstDay d)
{
    CHECK(day_timed_wish(&d,GENE) && d.wishes[GENE].food == TOAST);
    CHECK(day_offer(&d,GENE).coins == 19 && day_offer(&d,GENE).xp == 1);
    d.wish_age[GENE] = WISH_TICKS-1;
    CHECK(day_wish_step(&d,1) == (1u<<GENE) && !d.wish_age[GENE]);
    CHECK(d.wishes[GENE].food == TOAST && !day_deliver(&d,GENE,0,NULL) && day_valid(&d));
    int slot = job_slot(OVEN,0);
    CHECK(day_start(&d,slot,TOAST) && day_step(&d,30*SIM_HZ) && day_collect(&d,slot));
    CHECK(day_deliver(&d,GENE,0,NULL) && !day_deliver(&d,GENE,0,NULL));
    CHECK(!d.kitchen.stock[TOAST] && d.wishes[GENE].served == 1 && !d.growth_orders);
    int wait = d.wishes[GENE].wait;
    CHECK(wait >= 241*SIM_HZ && wait <= 243*SIM_HZ && !day_hungry(&d,GENE));
    CHECK(day_step(&d,wait) && day_hungry(&d,GENE) && day_valid(&d));
}

static void rent(FirstDay d)
{
    day_step(&d,GENE_RENT_TICKS-1);
    CHECK(day_rent_left(&d,GENE) == 1 && !d.visits[GENE] && !day_take_rent(&d,GENE));
    CHECK(day_step(&d,1) && d.visits[GENE] == -1 && !day_work_start(&d,GENE));
    int coins = d.kitchen.coins, xp = d.kitchen.xp;
    d.kitchen.coins = INT_MAX-59;
    CHECK(!day_take_rent(&d,GENE) && !d.gene_rent && d.kitchen.xp == xp);
    d.kitchen.coins = coins;
    CHECK(day_take_rent(&d,GENE) && !day_take_rent(&d,GENE) && d.visits[GENE] == -1);
    CHECK(d.kitchen.coins == coins+60 && d.kitchen.xp == xp+5 && d.gene_rent == GENE_RENT_TICKS);
    d.visits[GENE] = VISIT_TICKS;
    CHECK(!day_work_start(&d,GENE) && !day_wish_step(&d,1) && !d.wish_age[GENE] && day_valid(&d));
}

static void lunch(FirstDay d)
{
    Town t;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){MOAI,10,1}));
    CHECK(day_welcome_gene(&d) && requests_open(&d) && !school_guest(&d,GENE));
    unsigned pair = (1u<<SQUIDWARD) | (1u<<GENE);
    d.kitchen.stock[SALAD] = d.kitchen.stock[TOAST] = 1;
    TownRequest order = request_preview(&d,pair,NULL);
    CHECK(order.line[1].who == GENE && order.line[1].food == TOAST);
    CHECK(day_work_start(&d,GENE) && day_work_enter(&d,GENE));
    CHECK(!day_request_accept(&d,pair,order));
    CHECK(work_step(&d,GENE_JOB_TICKS) && day_work_claim(&d,GENE,NULL));
    CHECK(day_request_accept(&d,pair,order) && request_pending(&d,GENE));
    d.wish_age[GENE] = WISH_TICKS-1;
    CHECK(!day_wish_step(&d,1) && d.wish_age[GENE] == WISH_TICKS-1);
    CHECK(day_deliver(&d,GENE,0,NULL) && request_progress(&d) == 1);
    CHECK(!d.wish_age[GENE] && d.growth_orders == 1 && day_valid(&d));
}

static void shared_screen(FirstDay d)
{
    Town t;
    CHECK(day_town(&d,&t));
    CHECK(day_movie_start(&d) && day_work_enter(&d,DAVE));
    CHECK(day_outing_start(&d,MOVIE_NIGHT) && day_outing_enter(&d,SPONGEBOB));
    CHECK(day_outing_enter(&d,PATRICK) && day_welcome_gene(&d));
    CHECK(!strcmp(work_name(GENE),"Brainstorm puns") && work_duration(GENE) == 3600*SIM_HZ);
    CHECK(day_work_start(&d,GENE) && !day_work_start(&d,GENE));
    CHECK(d.work[GENE].phase == WORK_GOING && !day_away(&d,GENE));
    REJECT(d,work[GENE].ticks,TRIP_LIMIT);
    day_work_abandon(&d,GENE);
    CHECK(!d.cooldown[GENE] && !d.work_done[GENE] && day_work_start(&d,GENE));
    CHECK(day_work_enter(&d,GENE) && !day_work_enter(&d,GENE) && day_away(&d,GENE));
    CHECK(day_move_facing(&d,&t,day_lot_index(&d,CINEMA_LOT),(Cell){10,16},1));
    CHECK(d.work[GENE].phase == WORK_INSIDE && d.work[GENE].ticks == GENE_JOB_TICKS);
    REJECT(d,work[GENE].ticks,GENE_JOB_TICKS+1);
    REJECT(d,work[GENE].phase,WORK_OUTSIDE);
    REJECT(d,visits[GENE],1);
    CHECK(!day_wish_step(&d,10) && !d.wish_age[GENE]);

    // Rent can come due and be collected with all four residents inside.
    d.gene_rent = 20;
    CHECK(day_advance(&d,1,true) && d.visits[GENE] == -1 && day_take_rent(&d,GENE));
    CHECK(d.work[GENE].ticks == GENE_JOB_TICKS-20 && d.movie && d.outing.inside == OUTING_PAIR);
    CHECK(d.work[DAVE].ticks == MOVIE_TICKS-20 && d.outing.ticks == MOVIE_TICKS-20 && day_valid(&d));
    d.saved_at = 1;
    d.saved_fast = true;
    day_elapsed(&d,MOVIE_TICKS/20);
    CHECK(day_work_claim(&d,DAVE,NULL) && day_outing_claim(&d,MOVIE_NIGHT,NULL));
    CHECK(d.work[GENE].ticks == GENE_JOB_TICKS-MOVIE_TICKS && !day_work_claim(&d,GENE,NULL));
    day_elapsed(&d,GENE_JOB_TICKS/20-1);
    CHECK(d.work[GENE].ticks == 20 && !day_work_claim(&d,GENE,NULL));
    CHECK(day_advance(&d,1,true) && d.work[GENE].phase == WORK_READY && !day_away(&d,GENE));
    CHECK(d.visits[GENE] == -1 && !day_work_start(&d,GENE) && day_valid(&d));
    d.visits[GENE] = 0;
    int coins = d.kitchen.coins, xp = d.kitchen.xp;
    d.kitchen.coins = INT_MAX-64;
    CHECK(!day_work_claim(&d,GENE,NULL) && !d.work_done[GENE] && !d.cooldown[GENE]);
    d.kitchen.coins = coins;
    Payout paid;
    CHECK(day_work_claim(&d,GENE,&paid) && !day_work_claim(&d,GENE,NULL));
    CHECK(paid.coins == 65 && paid.xp == 14 && !paid.jelly);
    CHECK(d.kitchen.coins == coins+65 && d.kitchen.xp == xp+14 && d.work_done[GENE] == 1);
    CHECK(d.movie_done == 1 && d.outing.done[MOVIE_NIGHT-1] == 1 && !d.cooldown[DAVE]);
    CHECK(!d.movie_cooldown && !d.outing.cooldown[MOVIE_NIGHT-1] && !d.cooldown[COOLDOWN_SPAR]);
    CHECK(day_work_cooldown(&d,GENE,false) == ACTIVITY_COOLDOWN_TICKS && !day_work_start(&d,GENE));
    day_step(&d,ACTIVITY_COOLDOWN_TICKS-1);
    CHECK(d.cooldown[GENE] == 1 && !day_work_start(&d,GENE));
    CHECK(day_step(&d,1) && day_work_start(&d,GENE) && day_valid(&d));
}

int main(void)
{
    FirstDay open = cinema(), joined = welcome(open);
    toast(joined);
    rent(joined);
    Town t;
    CHECK(day_town(&open,&t) && day_expand(&open,1));
    CHECK(day_start_clearing(&open,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&open,&t,(Object){ROCK_HOME,15,1}));
    lunch(open);
    shared_screen(open);
    return 0;
}
