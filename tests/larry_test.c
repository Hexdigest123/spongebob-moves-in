#include "editor.h"
#include "core/preferences.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;

static void reset(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
}

static void resume(void)
{
    const char *path = "larry-test.town";
    CHECK(day_valid(&game.day) && day_save(&game.day,path));
    reset();
    CHECK(day_load(&game.day,path) && !remove(path));
    CHECK(day_town(&game.day,&game.town));
}

static void check_gain(const FirstDay *before, int coins, int xp, int jelly)
{
    CHECK(game.day.kitchen.coins == before->kitchen.coins+coins);
    CHECK(game.day.kitchen.xp == before->kitchen.xp+xp);
    CHECK(game.day.jelly == before->jelly+jelly);
}

static void visit(void)
{
    destination_open(&game,LAGOON);
    CHECK(game.panel == DESTINATION_PANEL && game.destination.map == LAGOON);
    CHECK(game.destination.mode == DEST_BROWSE);
}

static void introduction(void)
{
    reset();
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t));
    CHECK(day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 50000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,t,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}));
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,t,(Object){MOAI,10,1}));
    CHECK(day_build(d,t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(d,t,(Object){NET_STORE,12,5}));
    CHECK(day_expand(d,2));
    CHECK(day_build(d,t,(Object){TREEDOME,18,0}));
    d->kitchen.xp = 3725; // Keep level bonuses out of payout checks.
    destination_open(&game,LAGOON);
    CHECK(!d->larry_met && !game.arrivals);
    CHECK(day_build(d,t,(Object){GOO_SIGN,15,5}));
    resume(); // An existing sign alone must not count as a meeting.
    CHECK(!d->larry_met && !day_unlocked(d,GYM_LOT));
    visit();
    CHECK(d->larry_met == 1 && !game.arrivals && game.dirty);
    editor_action(&game,(Action){ACT_DEST_RETURN,0});
    visit();
    CHECK(!game.arrivals);
    resume();
    visit();
    CHECK(!game.arrivals && day_unlocked(d,GYM_LOT));
    editor_action(&game,(Action){ACT_DEST_RETURN,0});
}

static void gym(void)
{
    FirstDay *d = &game.day;
    Object gym = {GYM,24,0};
    CHECK(lot_kinds[GYM_LOT] == GYM && lot_prices[GYM_LOT] == 2900);
    d->kitchen.coins = 2899;
    CHECK(!day_begin_build(d,&game.town,gym,true) && d->kitchen.coins == 2899);
    d->kitchen.coins = 5000;
    FirstDay before = *d;
    CHECK(day_begin_build(d,&game.town,gym,true));
    CHECK(d->construction[GYM_LOT] == 600*SIM_HZ);
    CHECK(!day_build_step(d,600*SIM_HZ-1));
    CHECK(!day_present(d,LARRY) && !day_work_start(d,LARRY));
    check_gain(&before,-2900,0,0);
    resume();
    CHECK(d->lot_flips == (UINT64_C(1)<<32));
    int i = day_lot_index(d,GYM_LOT);
    CHECK(i >= 0 && i < game.town.count && game.town.flipped[i]);
    CHECK(day_build_step(d,1) == (UINT64_C(1)<<32));
    CHECK(!day_build_step(d,1));
    check_gain(&before,-2900,10,0);
    CHECK(day_present(d,LARRY) && resident_unit(LARRY) == 3013);
    CHECK(day_hungry(d,LARRY) && d->wishes[LARRY].food == SALAD);
    CHECK(day_rent_left(d,LARRY) == GYM_RENT_TICKS && day_valid(d));
}

static void rent(void)
{
    FirstDay *d = &game.day;
    FirstDay before = *d;
    day_step(d,GYM_RENT_TICKS-1);
    CHECK(!day_take_rent(d,LARRY) && day_rent_left(d,LARRY) == 1);
    CHECK(day_step(d,1) && day_take_rent(d,LARRY));
    CHECK(!day_take_rent(d,LARRY) && day_rent_left(d,LARRY) == GYM_RENT_TICKS);
    check_gain(&before,240,30,0);
}

static void feed(void)
{
    FirstDay *d = &game.day;
    d->kitchen.stock[SALAD] = 1;
    CHECK(day_deliver(d,LARRY,0,NULL));
    CHECK(!d->kitchen.stock[SALAD] && d->wishes[LARRY].served == 1);
}

static void milestone(void)
{
    FirstDay before = game.day;
    Payout paid;
    CHECK(day_larry_claim(&game.day,&paid));
    CHECK(paid.coins == 100 && paid.xp == 25 && paid.jelly == 1);
    resume();
    CHECK(!day_larry_claim(&game.day,NULL));
    check_gain(&before,100,25,1);
}

static void workout(void)
{
    FirstDay *d = &game.day;
    feed();
    CHECK(!day_larry_claim(d,NULL));
    CHECK(day_work_start(d,LARRY) && !day_beach_start(d,LIFEGUARD));
    day_step(d,SIM_HZ);
    CHECK(d->work[LARRY].phase == WORK_GOING && !day_away(d,LARRY));
    CHECK(day_work_enter(d,LARRY) && d->work[LARRY].phase == WORK_INSIDE);
    CHECK(day_away(d,LARRY) && d->work[LARRY].ticks == GYM_TICKS);
    CHECK(!day_beach_start(d,CONTEST));
    day_step(d,GYM_TICKS-1);
    CHECK(!day_work_claim(d,LARRY,NULL) && !day_larry_claim(d,NULL));
    CHECK(day_step(d,1) && !day_away(d,LARRY));
    FirstDay before = *d;
    Payout paid;
    CHECK(day_work_claim(d,LARRY,&paid) && !day_work_claim(d,LARRY,NULL));
    CHECK(paid.coins == 65 && paid.xp == 14 && !paid.jelly);
    check_gain(&before,65,14,0);
    CHECK(!day_work_start(d,LARRY));
    FirstDay copy = *d;
    CHECK(day_beach_start(&copy,LIFEGUARD));
    milestone();
}

static void beach_panel(void)
{
    editor_action(&game,(Action){ACT_BEACH_PANEL,0});
    CHECK(game.panel == DESTINATION_PANEL && game.destination.mode == DEST_BEACH);
}

static void beach(int kind, int seconds, int coins, int xp, int jelly)
{
    FirstDay *d = &game.day;
    FirstDay before = *d;
    int other = kind == CONTEST ? LIFEGUARD : CONTEST;
    visit();
    beach_panel();
    editor_action(&game,(Action){ACT_BEACH_START,kind});
    CHECK(game.destination.mode == DEST_BROWSE && d->beach.kind == kind);
    CHECK(game.message_time > 0 && d->beach.travel == BEACH_APPROACH);
    CHECK(!day_beach_start(d,kind) && !day_beach_start(d,other));
    CHECK(day_working(d,LARRY) && !day_away(d,LARRY) && !day_work_start(d,LARRY));
    CHECK(day_working(d,SANDY) == (kind == CONTEST) && !day_away(d,SANDY));
    if (kind == CONTEST) CHECK(!day_work_start(d,SANDY) && !day_spar_start(d));
    beach_panel();
    editor_action(&game,(Action){ACT_BEACH_START,other});
    CHECK(game.destination.mode == DEST_BEACH && d->beach.kind == kind);
    editor_action(&game,(Action){ACT_DEST_RETURN,0});
    day_advance(d,BEACH_TRAVEL+1,true);
    resume();
    CHECK(d->beach.travel == BEACH_APPROACH && d->beach.ticks == seconds*SIM_HZ);
    CHECK(!day_beach_claim(d,kind,NULL));
    story_neighbors(&game);
    game.fast = kind == CONTEST;
    int crew[] = {LARRY,SANDY};
    int count = kind == CONTEST ? 2 : 1;
    int elapsed = 0;
    while (d->beach.travel == BEACH_APPROACH && elapsed < 60*SIM_HZ) {
        Vector2 from[] = {game.walkers[LARRY].position,game.walkers[SANDY].position};
        day_advance(d,1,game.fast);
        animate_steps(&game,1);
        ++elapsed;
        for (int i = 0; i < count; ++i) {
            Walker *w = &game.walkers[crew[i]];
            float dx = w->position.x-from[i].x, dy = w->position.y-from[i].y;
            CHECK(!w->teleport && dx*dx+dy*dy <= .003f);
            CHECK(day_away(d,crew[i]) == (d->beach.travel > 0));
        }
    }
    CHECK(elapsed > SIM_HZ && d->beach.travel == BEACH_TRAVEL && d->beach.ticks == seconds*SIM_HZ);
    Cell sign = d->lots[LAGOON_LOT];
    for (int i = 0; i < count; ++i) {
        Walker *w = &game.walkers[crew[i]];
        CHECK(!w->elapsed && !w->remaining && w->offsite);
        CHECK(abs(sign.x-w->cell.x)+abs(sign.y-w->cell.y) == 1);
    }
    CHECK(day_away(d,LARRY) && day_away(d,SANDY) == (kind == CONTEST));
    day_advance(d,3*SIM_HZ-1,true);
    resume();
    CHECK(d->beach.travel == 1);
    // Cross the travel boundary: only the second active tick runs at 20x.
    day_advance(d,2,true);
    CHECK(!d->beach.travel && d->beach.ticks == seconds*SIM_HZ-20);
    CHECK(day_working(d,LARRY) && day_away(d,LARRY) && !day_work_start(d,LARRY));
    CHECK(day_working(d,SANDY) == (kind == CONTEST));
    CHECK(day_away(d,SANDY) == (kind == CONTEST));
    if (kind == CONTEST) CHECK(!day_work_start(d,SANDY) && !day_spar_start(d));
    if (kind == CONTEST) {
        FirstDay trip = *d;
        d->larry_rent = SIM_HZ;
        day_advance(d,SIM_HZ,false);
        CHECK(d->visits[LARRY] == -1 && day_take_rent(d,LARRY));
        resume();
        CHECK(d->visits[LARRY] == -1 && beach_busy(d,LARRY) && beach_busy(d,SANDY));
        *d = trip;
    }
    day_advance(d,seconds*SIM_HZ-21,false);
    CHECK(d->beach.ticks == 1 && !day_beach_claim(d,kind,NULL));
    CHECK(day_advance(d,1,false));
    resume();
    CHECK(!day_away(d,LARRY) && !day_away(d,SANDY));
    CHECK(d->beach.kind == kind && !d->beach.ticks);
    visit();
    beach_panel();
    editor_action(&game,(Action){ACT_BEACH_CLAIM,other});
    check_gain(&before,0,0,0);
    editor_action(&game,(Action){ACT_BEACH_CLAIM,kind});
    CHECK(d->beach.kind == BEACH_NONE && d->beach.done[kind-1] == 1);
    resume();
    CHECK(!day_beach_claim(d,kind,NULL));
    check_gain(&before,coins,xp,jelly);
    CHECK(d->beach.cooldown[kind-1] == 120*SIM_HZ && !d->beach.cooldown[other-1]);
    FirstDay copy = *d;
    day_advance(&copy,6*SIM_HZ,true);
    CHECK(!copy.beach.cooldown[kind-1] && day_beach_start(&copy,kind));
    copy = *d;
    CHECK(day_beach_start(&copy,other));
    copy = *d;
    CHECK(day_work_start(&copy,LARRY));
    day_advance(d,120*SIM_HZ-1,false);
    CHECK(!day_beach_start(d,kind));
    day_advance(d,1,false);
    copy = *d;
    CHECK(day_beach_start(&copy,kind));
}

int main(void)
{
    introduction();
    gym();
    FirstDay moved_in = game.day;
    rent();
    game.day = moved_in;
    workout();
    game.day = moved_in;
    CHECK(day_work_start(&game.day,SANDY));
    CHECK(!day_beach_start(&game.day,CONTEST));
    CHECK(day_beach_start(&game.day,LIFEGUARD));
    game.day = moved_in;
    beach(LIFEGUARD,2700,50,11,0);
    CHECK(!day_larry_claim(&game.day,NULL));
    feed();
    milestone();
    game.day = moved_in;
    beach(CONTEST,2700,125,29,1);
    feed();
    milestone();
    return 0;
}
