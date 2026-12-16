/* Resident assignments: timed production, queued visits and headless controls. */
#include "ui/widgets.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static Action hit(float x, float y)
{
    game.pointer = (Vector2){x,y};
    Ui ui = {.game = &game, .art = &art, .live = true};
    if (game.panel == WORK_PANEL) work_panel(&ui);
    else activity_hud(&ui);
    return ui.act;
}

static void check_focus(void)
{
    FirstDay *d = &game.day;
    day_init(d);
    game.mode = STORY;
    game.drag_food = game.selected = -1;
    game.focus_left = 4;
    game.focus_who = KRABS;
    CHECK(work_valid(d) && !day_work_start(d,KRABS));
    CHECK(hit(695,574).type == ACT_NONE);
    d->lots[PINEAPPLE_LOT] = (Cell){11,22};
    CHECK(hit(695,574).type == ACT_NONE);
    game.focus_who = SPONGEBOB;
    CHECK(!day_work_start(d,SPONGEBOB) && hit(695,574).type == ACT_NONE);
    d->lots[NET_LOT] = (Cell){10,5};
    CHECK(hit(695,574).type == ACT_NONE);
    CHECK(hit(695,649).type == ACT_NONE);
    game.drag_food = BURGER;
    CHECK(hit(695,574).type == ACT_NONE);
    game.drag_food = -1;
    game.focus_left = 0;
    CHECK(hit(695,574).type == ACT_NONE);
    game.panel = WORK_PANEL;
    game.worker = SPONGEBOB;
    game.walkers[SPONGEBOB].phase = EXIT_HOUSE;
    CHECK(hit(640,538).type == ACT_BLOCK);
    game.walkers[SPONGEBOB].phase = STROLL;
    game.meals[SPONGEBOB].left = 1;
    CHECK(hit(640,538).type == ACT_BLOCK);
    game.meals[SPONGEBOB].left = 0;
    Action start = hit(640,538);
    CHECK(start.type == ACT_WORK_START && start.value == SPONGEBOB);
    game.panel = NO_PANEL;
}

static void check_conflicts(void)
{
    FirstDay *d = &game.day;
    CHECK(!day_work_start(d,-1) && !day_work_start(d,PATRICK));
    CHECK(!day_work_enter(d,KRABS) && !day_work_claim(d,KRABS,NULL));
    d->visits[SPONGEBOB] = -1;
    CHECK(!day_work_start(d,SPONGEBOB));
    d->visits[SPONGEBOB] = 0;
    d->trips[1] = (FishingTrip){.members = (1<<SPONGEBOB)|(1<<PATRICK), .ticks = 1};
    CHECK(!day_away(d,SPONGEBOB) && !day_work_start(d,SPONGEBOB));
    d->trips[1].fields = 1;
    CHECK(day_away(d,SPONGEBOB) && day_away(d,PATRICK) && !day_away(d,KRABS));
    CHECK(!day_work_start(d,SPONGEBOB));
    d->trips[1].ticks = 0;
    CHECK(!day_away(d,SPONGEBOB) && !day_away(d,PATRICK));
    d->trips[1] = (FishingTrip){0};
}

static void check_jobs(void)
{
    FirstDay *d = &game.day;
    CHECK(day_work_start(d,KRABS) && day_work_start(d,SPONGEBOB));
    CHECK(!day_work_start(d,KRABS) && day_working(d,KRABS) && !day_away(d,KRABS));
    d->work[KRABS].ticks = TRIP_LIMIT;
    CHECK(!work_valid(d));
    --d->work[KRABS].ticks;
    CHECK(work_valid(d) && !work_step(d,INT_MAX) && d->work[KRABS].ticks == TRIP_LIMIT-1);
    CHECK(day_work_enter(d,KRABS) && !day_work_enter(d,KRABS));
    CHECK(day_away(d,KRABS) && d->work[KRABS].ticks == 300*SIM_HZ);
    d->visits[SPONGEBOB] = -1;
    CHECK(day_work_enter(d,SPONGEBOB) && day_away(d,SPONGEBOB));
    CHECK(day_working(d,SPONGEBOB) && d->work[SPONGEBOB].ticks == 120*SIM_HZ);
    d->visits[SPONGEBOB] = VISIT_TICKS;
    CHECK(!work_valid(d));
    d->visits[SPONGEBOB] = -1;
    CHECK(!work_step(d,DANCE_TICKS-1) && !day_work_claim(d,SPONGEBOB,NULL));
    CHECK(work_step(d,1) && d->work[KRABS].ticks == COUNT_TICKS-DANCE_TICKS);
    CHECK(!day_working(d,SPONGEBOB) && !day_away(d,SPONGEBOB) && d->visits[SPONGEBOB] == -1);
    d->visits[SPONGEBOB] = VISIT_TICKS;
    CHECK(work_valid(d) && !day_work_start(d,SPONGEBOB));
    game.panel = WORK_PANEL;
    game.worker = SPONGEBOB;
    int coins = d->kitchen.coins, xp = d->kitchen.xp;
    d->jelly = INT_MAX;
    CHECK(hit(640,538).type == ACT_BLOCK && !day_work_claim(d,SPONGEBOB,NULL));
    CHECK(d->kitchen.xp == xp && !d->work_done[SPONGEBOB]);
    --d->jelly;
    Action claim = hit(640,538);
    CHECK(claim.type == ACT_WORK_CLAIM && claim.value == SPONGEBOB);
    game.panel = NO_PANEL;
    Payout paid;
    CHECK(day_work_claim(d,claim.value,&paid) && !day_work_claim(d,claim.value,NULL));
    CHECK(!paid.coins && paid.xp == 15 && paid.jelly == 1 && d->work_done[SPONGEBOB] == 1);
    CHECK(d->jelly == INT_MAX);
    CHECK(d->kitchen.coins == coins && d->kitchen.xp == xp+15);
    CHECK(work_step(d,INT_MAX) && !work_step(d,1) && !day_away(d,KRABS));
    d->kitchen.coins = INT_MAX-10;
    CHECK(!day_work_claim(d,KRABS,NULL) && d->kitchen.xp == xp+15 && !d->work_done[KRABS]);
    d->kitchen.coins = coins;
    d->work_done[KRABS] = INT_MAX;
    CHECK(day_work_claim(d,KRABS,&paid) && paid.coins == 11 && paid.xp == 5 && !paid.jelly);
    CHECK(!day_work_claim(d,KRABS,NULL) && d->jelly == INT_MAX);
    CHECK(d->kitchen.coins == coins+11 && d->kitchen.xp == xp+20 && d->work_done[KRABS] == INT_MAX);
    CHECK(work_valid(d) && hit(695,574).type == ACT_NONE);
}

static void check_outdoors(void)
{
    FirstDay d;
    day_init(&d);
    CHECK(!day_work_unlocked(NULL,DAVE) && !day_work_start(&d,RESIDENT_COUNT));
    CHECK(!day_work_enter(&d,-1) && !day_work_claim(&d,INT_MAX,NULL));
    CHECK(!work_duration(-1) && !work_reward(RESIDENT_COUNT).xp);
    d.lots[PINEAPPLE_LOT] = (Cell){11,22};
    for (int i = DAVE; i <= HARRY; ++i) {
        CHECK(!day_work_unlocked(&d,i) && !day_work_start(&d,i));
        d.lots[day_home_lot(i)] = (Cell){i,0};
        CHECK(day_work_unlocked(&d,i) && day_work_start(&d,i));
        CHECK(day_working(&d,i) && !day_away(&d,i) && !day_work_start(&d,i));
        if (i == PATRICK) {
            CHECK(d.work[i].phase == WORK_GOING && !d.work[i].ticks);
        } else {
            CHECK(d.work[i].phase == WORK_OUTSIDE && !day_work_enter(&d,i));
            CHECK(d.work[i].ticks == (i == DAVE ? 180 : 300)*SIM_HZ);
        }
    }
    d.lots[NET_LOT] = (Cell){10,5};
    d.fishing_seed = 1;
    CHECK(fishing_valid(&d) && !day_fish_start(&d,PATRICK,false));
    CHECK(!day_fish_start(&d,SPONGEBOB,true));
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_deliver(&d,DAVE,0,NULL) && d.work[DAVE].ticks == 180*SIM_HZ);
    d.patrick_rent = 1;
    CHECK(day_step(&d,1) && d.visits[PATRICK] == -1 && !d.work[PATRICK].ticks);
    CHECK(day_work_enter(&d,PATRICK) && d.work[PATRICK].phase == WORK_OUTSIDE);
    CHECK(d.work[PATRICK].ticks == 120*SIM_HZ && !day_away(&d,PATRICK));
    d.visits[PATRICK] = 0;
    CHECK(!day_fish_start(&d,PATRICK,false) && !day_fish_start(&d,SPONGEBOB,true));
    d.work[HARRY] = (IndoorJob){WORK_GOING,0};
    CHECK(!work_valid(&d) && !day_work_enter(&d,HARRY));
    d.work[HARRY] = (IndoorJob){WORK_OUTSIDE,300*SIM_HZ-1};
    CHECK(!work_step(&d,120*SIM_HZ-1) && work_step(&d,1));
    CHECK(!day_working(&d,PATRICK) && day_working(&d,DAVE));
    CHECK(work_step(&d,INT_MAX));
    int coins = d.kitchen.coins;
    d.kitchen.xp = INT_MAX-4;
    CHECK(!day_work_claim(&d,HARRY,NULL) && d.kitchen.coins == coins);
    d.kitchen.xp = 0;
    for (int i = DAVE; i <= HARRY; ++i) {
        Payout paid;
        CHECK(day_work_claim(&d,i,&paid) && !day_work_claim(&d,i,NULL));
        CHECK(paid.xp == 5 && paid.coins == (i <= PATRICK ? 0 : 11) && !paid.jelly);
        CHECK(d.work_done[i] == 1 && !day_working(&d,i));
        CHECK(!day_work_start(&d,i) && day_work_cooldown(&d,i,false) == ACTIVITY_COOLDOWN_TICKS);
    }
    CHECK(d.kitchen.coins == coins+44 && d.kitchen.xp == 30);
    CHECK(day_fish_start(&d,PATRICK,false) && !day_work_start(&d,PATRICK));
}

static void check_spar(void)
{
    FirstDay d;
    day_init(&d);
    CHECK(!day_spar_start(NULL) && !day_spar_begin(NULL) && !day_sparring(NULL));
    d.lots[PINEAPPLE_LOT] = (Cell){11,22};
    d.lots[PATRICK_LOT] = (Cell){1,0};
    d.lots[SQUIDWARD_LOT] = (Cell){2,0};
    d.lots[NET_LOT] = (Cell){10,5};
    d.fishing_seed = 1;
    CHECK(!day_spar_start(&d));
    d.lots[SANDY_LOT] = (Cell){18,0};
    CHECK(day_fish_start(&d,PATRICK,true) && !day_spar_start(&d));
    CHECK(fishing_step(&d,INT_MAX) && !day_spar_start(&d));
    CHECK(day_fish_claim(&d,SPONGEBOB,NULL));
    const int pair[] = {SANDY,SPONGEBOB};
    for (int i = 0; i < 2; ++i) {
        int who = pair[i];
        d.visits[who] = VISIT_TICKS;
        CHECK(!day_spar_start(&d));
        d.visits[who] = 0;
        CHECK(day_work_start(&d,who) && !day_spar_start(&d));
        if (who == SPONGEBOB) CHECK(day_work_enter(&d,who));
        CHECK(work_step(&d,INT_MAX) && !day_spar_start(&d));
        CHECK(day_work_claim(&d,who,NULL));
    }
    CHECK(!day_spar_begin(&d) && day_spar_start(&d) && !day_spar_start(&d));
    CHECK(day_sparring(&d) && day_working(&d,SANDY) && day_working(&d,SPONGEBOB));
    CHECK(!day_work_start(&d,SPONGEBOB) && !day_fish_start(&d,PATRICK,true));
    CHECK(!work_step(&d,INT_MAX) && d.work[SANDY].phase == WORK_SPAR_GOING && !d.work[SANDY].ticks);
    CHECK(d.work[SPONGEBOB].phase == WORK_IDLE && !day_work_enter(&d,SANDY));
    d.rent = d.new_rent[0] = 1;
    CHECK(day_step(&d,1) && d.visits[SANDY] == -1 && d.visits[SPONGEBOB] == -1);
    CHECK(day_spar_begin(&d) && !day_spar_begin(&d) && day_sparring(&d));
    CHECK(d.work[SANDY].phase == WORK_SPAR && d.work[SANDY].ticks == 300*SIM_HZ);
    CHECK(d.work[SPONGEBOB].phase == WORK_IDLE && day_working(&d,SPONGEBOB));
    day_step(&d,300*SIM_HZ-1);
    CHECK(d.work[SANDY].ticks == 1 && !day_work_claim(&d,SANDY,NULL));
    CHECK(work_step(&d,1) && !day_sparring(&d) && d.work[SANDY].phase == WORK_SPAR_READY);
    CHECK(!day_working(&d,SANDY) && !day_working(&d,SPONGEBOB));
    d.visits[SANDY] = d.visits[SPONGEBOB] = 0;
    CHECK(!day_spar_start(&d) && !day_work_claim(&d,SPONGEBOB,NULL));
    CHECK(day_work_start(&d,SPONGEBOB));
    d.kitchen.coins = INT_MAX-21;
    CHECK(!day_work_claim(&d,SANDY,NULL));
    d.kitchen.coins = INT_MAX-22;
    d.kitchen.xp = INT_MAX-11;
    CHECK(!day_work_claim(&d,SANDY,NULL) && d.kitchen.coins == INT_MAX-22);
    --d.kitchen.xp;
    Payout paid;
    CHECK(day_work_claim(&d,SANDY,&paid) && !day_work_claim(&d,SANDY,NULL));
    CHECK(paid.coins == 22 && paid.xp == 12 && !paid.jelly);
    CHECK(d.kitchen.coins == INT_MAX && d.kitchen.xp == INT_MAX);
    CHECK(d.work_done[SANDY] == 2 && d.work_done[SPONGEBOB] == 1 && day_working(&d,SPONGEBOB));
    CHECK(day_work_cooldown(&d,SANDY,true) == ACTIVITY_COOLDOWN_TICKS);
    CHECK(day_work_cooldown(&d,SPONGEBOB,true) == ACTIVITY_COOLDOWN_TICKS);
    CHECK(day_work_start(&d,SANDY) && work_valid(&d));
}

int main(void)
{
    check_focus();
    check_conflicts();
    check_jobs();
    check_outdoors();
    check_spar();
    return EXIT_SUCCESS;
}
