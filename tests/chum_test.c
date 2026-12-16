#include "editor.h"
#include "core/preferences.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void reset(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
}

static void reload(void)
{
    const char *path = "chum-test.town";
    FirstDay *d = &game.day;
    CHECK(day_valid(d) && day_save(d,path));
    FILE *file = fopen(path,"rb");
    char magic[4];
    CHECK(file && fread(magic,1,4,file) == 4 && !fclose(file));
    CHECK(!memcmp(magic,"BBDN",4));
    reset();
    CHECK(day_load(d,path) && !remove(path));
    CHECK(day_valid(d) && day_town(d,&game.town));
    story_neighbors(&game);
}

static void act(ActionType type, int value)
{
    editor_action(&game,(Action){type,value});
}

// Use the input hit pass so that hidden or disabled controls cannot pass.
static void click(ActionType type, int value)
{
    for (int y = 10; y < VIEW_H; y += 20)
        for (int x = 10; x < VIEW_W; x += 20) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type == type && hit.value == value) {
                editor_action(&game,hit);
                return;
            }
        }
    fprintf(stderr,"Missing menu action %d:%d in panel %d\n",type,value,game.panel);
    exit(EXIT_FAILURE);
}

static void open_station(int lot, Station station)
{
    CHECK(game.panel == NO_PANEL);
    int index = day_lot_index(&game.day,lot);
    CHECK(index >= 0);
    story_click(&game,index);
    CHECK(game.panel == PRODUCTION_PANEL && game.production_index == index && game.station == station);
}

static void lab(void)
{
    open_station(CHUM_LOT,CHUM_GRILL);
    click(ACT_LAB_PANEL,0);
    CHECK(game.panel == LAB_PANEL);
}

static void make(int food)
{
    FirstDay *d = &game.day;
    int slot = job_slot(recipes[food].station,0);
    CHECK(day_start(d,slot,food));
    CHECK(day_step(d,d->kitchen.jobs[slot].ticks));
    CHECK(day_collect(d,slot));
}

static void bucket(void)
{
    reset();
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t));
    CHECK(day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->kitchen.coins = 10000;
    make(LETTUCE);
    make(TOMATO);
    make(PATTY);
    make(KETCHUP);
    make(BURGER);
    CHECK(day_build(d,t,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}));
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(d,t,(Object){MOAI,10,1}));
    CHECK(day_build(d,t,(Object){NET_STORE,10,5}));
    CHECK(!day_unlocked(d,CHUMINATOR_LOT) && !day_lab_start(d));
    CHECK(day_begin_build(d,t,(Object){CHUM_BUCKET,13,5},false));
    CHECK(!day_unlocked(d,CHUMINATOR_LOT) && !day_lab_start(d));
    CHECK(day_build_step(d,build_ticks(CHUM_LOT)));
    CHECK(day_present(d,PLANKTON) && day_unlocked(d,CHUMINATOR_LOT));
    CHECK(!day_recipe(d,CHUM_CHUNKS) && !day_recipe(d,CHUM_PATTY) && !day_recipe(d,CHUM_BURGER));
    CHECK(!day_start(d,34,CHUM_CHUNKS));
    d->kitchen.xp = 3725; // Keep level rewards separate from the lab and food payouts.
    story_neighbors(&game);
    CHECK(day_valid(d));
}

static void blocked_claims(const FirstDay *ready)
{
    FirstDay full = *ready;
    full.kitchen.coins = INT_MAX-19;
    CHECK(!day_lab_claim(&full,NULL));
    CHECK(full.lab_ticks == -1 && !full.robot_parts && !full.lab_done && !full.lab_cooldown);
    CHECK(full.kitchen.coins == INT_MAX-19 && full.kitchen.xp == ready->kitchen.xp);
    full = *ready;
    full.kitchen.xp = INT_MAX-7;
    CHECK(!day_lab_claim(&full,NULL) && full.lab_ticks == -1 && !full.robot_parts);
    CHECK(full.kitchen.xp == INT_MAX-7 && full.kitchen.coins == ready->kitchen.coins);
    full = *ready;
    full.robot_parts = full.lab_done = PARTS_LIMIT-1;
    CHECK(day_lab_claim(&full,NULL) && full.robot_parts == PARTS_LIMIT);
    day_step(&full,120*SIM_HZ);
    CHECK(!full.lab_cooldown && !day_lab_start(&full));
    CHECK(day_lab_sell(&full) && day_lab_start(&full));
}

static void research(void)
{
    FirstDay *d = &game.day;
    FirstDay drummer = *d;
    CHECK(day_work_start(&drummer,PLANKTON) && !day_lab_start(&drummer));
    CHECK(day_work_enter(&drummer,PLANKTON) && !day_lab_start(&drummer));
    lab();
    act(ACT_CLOSE,0);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == CHUM_GRILL);
    click(ACT_LAB_PANEL,0);
    click(ACT_LAB_START,0);
    CHECK(d->lab_ticks == LAB_TICKS && !day_lab_start(d) && !day_work_start(d,PLANKTON));
    CHECK(day_working(d,PLANKTON) && day_away(d,PLANKTON));
    CHECK(!day_lab_sell(d) && !day_lab_claim(d,NULL));
    day_advance(d,LAB_TICKS/20-1,true);
    reload();
    CHECK(d->lab_ticks == 20 && !day_work_start(d,PLANKTON));
    day_step(d,19);
    CHECK(!day_lab_claim(d,NULL) && day_step(d,1));
    reload();
    CHECK(d->lab_ticks == -1 && !day_lab_start(d) && !d->lab_done && !d->robot_parts);
    CHECK(!day_working(d,PLANKTON) && !day_away(d,PLANKTON));
    blocked_claims(d);
    int coins = d->kitchen.coins, xp = d->kitchen.xp;
    lab();
    click(ACT_LAB_CLAIM,0);
    act(ACT_LAB_CLAIM,0);
    CHECK(!day_lab_claim(d,NULL) && !d->lab_ticks && d->lab_done == 1 && d->robot_parts == 1);
    CHECK(d->kitchen.coins == coins+20 && d->kitchen.xp == xp+8);
    reload();
    CHECK(d->robot_parts == 1 && d->lab_done == 1 && d->lab_cooldown == 120*SIM_HZ);
    FirstDay full = *d;
    full.kitchen.coins = INT_MAX-9;
    CHECK(!day_lab_sell(&full) && full.kitchen.coins == INT_MAX-9 && full.robot_parts == 1);
    lab();
    click(ACT_LAB_SELL,0);
    act(ACT_LAB_SELL,0);
    CHECK(!day_lab_sell(d) && !d->robot_parts && d->kitchen.coins == coins+30);
    CHECK(d->kitchen.xp == xp+8);
    day_step(d,120*SIM_HZ-1);
    CHECK(!day_lab_start(d) && d->lab_cooldown == 1);
    day_step(d,1);
    CHECK(day_lab_start(d));
    reload();
}

static void mill(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    CHECK(lot_kinds[CHUMINATOR_LOT] == CHUMINATOR && lot_prices[CHUMINATOR_LOT] == 500);
    CHECK(day_expand(d,2));
    Object mill = {CHUMINATOR,18,1};
    int coins = k->coins;
    k->coins = 499;
    CHECK(!day_begin_build(d,&game.town,mill,false) && k->coins == 499);
    k->coins = coins;
    CHECK(day_begin_build(d,&game.town,mill,false) && k->coins == coins-500);
    CHECK(!day_build_step(d,300*SIM_HZ-1) && !day_recipe(d,CHUM_CHUNKS));
    reload();
    CHECK(d->construction[CHUMINATOR_LOT] == 1 && !day_recipe(d,CHUM_BURGER));
    CHECK(day_build_step(d,1) == (UINT64_C(1)<<CHUMINATOR_LOT));
    // This town already has six residents and passed level 9 before opening the mill.
    CHECK(day_slots(d,CHUM_MILL) == 2 && day_slots(d,CHUM_GRILL) == 3);
    CHECK(job_slot(CHUM_MILL,0) == 34 && job_slot(CHUM_MILL,1) == 35);
    CHECK(job_slot(CHUM_GRILL,0) == 36 && job_slot(CHUM_GRILL,1) == 37);
    CHECK(day_recipe(d,CHUM_CHUNKS) && day_recipe(d,CHUM_PATTY) && day_recipe(d,CHUM_BURGER));
    CHECK(!day_start(d,36,CHUM_PATTY) && !day_start(d,36,CHUM_BURGER));
    CHECK(!day_start(d,36,CHUM_CHUNKS) && !day_start(d,34,CHUM_PATTY));
    open_station(CHUMINATOR_LOT,CHUM_MILL);
    coins = k->coins;
    click(ACT_START_JOB,CHUM_CHUNKS);
    click(ACT_START_JOB,CHUM_CHUNKS);
    CHECK(available_slot(&game) == -1 && k->coins == coins-120);
    CHECK(k->jobs[34].ticks == 1800*SIM_HZ && k->jobs[35].ticks == 1800*SIM_HZ);
    day_step(d,1800*SIM_HZ-1);
    CHECK(!day_collect(d,34) && day_step(d,1));
    CHECK(d->lab_ticks == -1 && d->lab_done == 1 && !d->robot_parts);
    click(ACT_COLLECT,34);
    CHECK(k->stock[CHUM_CHUNKS] == 3 && !day_collect(d,34));
    click(ACT_COLLECT,35);
    CHECK(k->stock[CHUM_CHUNKS] == 6 && !d->chum_made);
    act(ACT_CLOSE,0);
}

static void grill(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    open_station(CHUM_LOT,CHUM_GRILL);
    click(ACT_START_JOB,CHUM_PATTY);
    click(ACT_START_JOB,CHUM_PATTY);
    CHECK(k->stock[CHUM_CHUNKS] == 4 && available_slot(&game) == job_slot(CHUM_GRILL,2));
    CHECK(k->jobs[36].ticks == 3600*SIM_HZ && k->jobs[37].ticks == 3600*SIM_HZ);
    CHECK(day_start(d,34,CHUM_CHUNKS) && day_start(d,job_slot(GRILL,0),PATTY));
    click(ACT_UPGRADE_PANEL,CHUM_GRILL);
    click(ACT_BOOST_5,CHUM_GRILL);
    day_advance(d,SIM_HZ,true);
    reload();
    CHECK(d->boost[CHUM_GRILL] == 299*SIM_HZ && !d->boost[CHUM_MILL] && !d->boost[GRILL]);
    CHECK(k->jobs[34].ticks == 1780*SIM_HZ && k->jobs[job_slot(GRILL,0)].ticks == 10*SIM_HZ);
    CHECK(k->jobs[36].ticks == 3560*SIM_HZ && k->jobs[37].ticks == 3560*SIM_HZ);
    day_step(d,3560*SIM_HZ-299*SIM_HZ-1);
    CHECK(!day_collect(d,36) && day_step(d,1));
    CHECK(day_collect(d,36) && day_collect(d,37));
    CHECK(k->stock[CHUM_PATTY] == 2 && !d->chum_made);
    int buns = k->stock[BUN];
    k->stock[BUN] = 0;
    CHECK(!day_start(d,36,CHUM_BURGER) && k->stock[CHUM_PATTY] == 2);
    k->stock[BUN] = buns;
    open_station(CHUM_LOT,CHUM_GRILL);
    click(ACT_START_JOB,CHUM_BURGER);
    CHECK(k->stock[BUN] == buns-1 && k->stock[CHUM_PATTY] == 1);
    CHECK(k->jobs[36].ticks == 7200*SIM_HZ);
    day_step(d,7200*SIM_HZ);
    CHECK(!d->chum_made && !k->stock[CHUM_BURGER]);
    FirstDay waiting = *d;
    day_wish_step(&waiting,WISH_TICKS);
    CHECK(waiting.wishes[PLANKTON].food != CHUM_BURGER);
    click(ACT_COLLECT,36);
    reload();
    CHECK(d->chum_made == 1 && !d->chum_served && k->stock[CHUM_BURGER] == 1);
}

static void delivery(void)
{
    FirstDay *d = &game.day;
    CHECK(!wish_food(CHUM_CHUNKS) && !wish_food(CHUM_PATTY) && wish_food(CHUM_BURGER));
    for (int who = 0; who < RESIDENT_COUNT; ++who)
        CHECK(unit_accepts_food(resident_unit(who),CHUM_BURGER) == (who == PLANKTON || is_bot(who)));
    CHECK(!unit_accepts_food(resident_unit(PLANKTON),BURGER));
    CHECK(!unit_accepts_food(resident_unit(PLANKTON),JELLY_PATTY));
    Wish *w = &d->wishes[PLANKTON];
    CHECK(w->food == TOAST && !w->served);
    FirstDay expired = *d;
    CHECK(day_wish_step(&expired,WISH_TICKS) & (1u<<PLANKTON));
    CHECK(expired.wishes[PLANKTON].food == CHUM_BURGER);
    make(TOAST);
    CHECK(day_deliver(d,PLANKTON,0,NULL) && !d->chum_served);
    CHECK(w->food == CHUM_BURGER && w->wait > 0);
    day_step(d,w->wait);
    reload();
    CHECK(day_offer(d,PLANKTON).coins == 50);
    int coins = d->kitchen.coins;
    Payout paid;
    CHECK(day_deliver(d,PLANKTON,1,&paid) && paid.coins == 50);
    CHECK(!day_deliver(d,PLANKTON,1,NULL) && d->kitchen.coins == coins+50);
    reload();
    CHECK(d->chum_served == 1 && d->chum_made == 1 && !d->kitchen.stock[CHUM_BURGER]);
    CHECK(w->food != CHUM_BURGER);
}

int main(void)
{
    bucket();
    research();
    mill();
    grill();
    delivery();
    return 0;
}
