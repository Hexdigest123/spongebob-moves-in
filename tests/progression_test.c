#include "core/daily.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/quests.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d (%s): %s\n",__FILE__,__LINE__,day.name,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { STARTER, MIDDLE, CAP, TODAY = 20261219 };
enum { FIRST_CATCH = 3*QUEST_STEPS+1 }; // Follow the jellyfish, second step
static const char *const paths[] = {
    "progression-test.v1.town1", "progression-test.v1.town2", "progression-test.v1.town3"
};
_Static_assert(SAVE_COUNT == 3, "Exercise every Story slot");

// All three saves load over the same live town. Keep independent expectations
// for the balances, clocks and claims last written to each file.
static FirstDay day, saved[SAVE_COUNT];
static Town town;

static void save(int slot)
{
    CHECK(day_valid(&day) && day_save(&day,paths[slot]));
    saved[slot] = day;
}

static void load(int slot)
{
    const FirstDay *old = &saved[slot];
    CHECK(day_load(&day,paths[slot]) && day_town(&day,&town));
    CHECK(!strcmp(day.name,old->name) && day_population(&day) == day_population(old));
    CHECK(day.saved_at == old->saved_at && day.saved_fast == old->saved_fast);
    CHECK(day.kitchen.coins == old->kitchen.coins && day.kitchen.xp == old->kitchen.xp);
    CHECK(day.jelly == old->jelly && day.stamps == old->stamps);
    CHECK(day.quests == old->quests && day.extra_quests == old->extra_quests);
}

static uint64_t away(int seconds)
{
    int64_t now = day.saved_at + seconds*SIM_HZ;
    uint64_t opened = day_elapsed(&day,now);
    CHECK(day.saved_at == now && !day_elapsed(&day,now));
    return opened;
}

static Object site(int kind)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object object = {kind,x,y};
            if (day_check(&day,&town,object,-1) == PLACE_OK) return object;
        }
    CHECK(0);
    return (Object){0};
}

static void build(int kind)
{
    CHECK(day_build(&day,&town,site(kind)));
}

static int start(int food)
{
    int slot = job_slot(recipes[food].station,0);
    CHECK(day_start(&day,slot,food));
    return slot;
}

static void batch(int food)
{
    int slot = start(food);
    CHECK(day_step(&day,recipes[food].seconds*SIM_HZ) && day_collect(&day,slot));
}

// Skip the XP grind between milestones, keeping the real level rewards.
static void reach(int xp)
{
    CHECK(day_credit(&day,(Payout){.xp=xp-day.kitchen.xp}));
}

static int prepare_lunch(void)
{
    batch(LETTUCE);
    batch(TOMATO);
    batch(PATTY);
    batch(KETCHUP);
    CHECK(!day_unlocked(&day,DAVE_LOT));
    return start(BURGER);
}

static void early_land(void)
{
    day_init(&day);
    CHECK(day_town(&day,&town));
    day.saved_at = INT64_C(1800000000)*SIM_HZ;
    day.saved_fast = true;
    CHECK(day_expand(&day,1) && day_expand(&day,2) && day_valid(&day));
    CHECK(day.kitchen.coins == 50 && day.kitchen.xp == 25 && day_price(&day) == 160);
    CHECK(!day_expand(&day,0) && !day_unlocked(&day,DAVE_LOT) && !day_unlocked(&day,SANDY_LOT));
    CHECK(day_begin_build(&day,&town,site(PINEAPPLE),0));
    CHECK(away(2) == (UINT64_C(1)<<PINEAPPLE_LOT));
    int grill = prepare_lunch();
    CHECK(day_unlocked(&day,DAVE_LOT) && day.kitchen.coins == 130);
    CHECK(!day_begin_build(&day,&town,site(DAVE_HOME),0));
    CHECK(!away(6) && day_collect(&day,grill) && day.kitchen.coins == 140);

    // Spend the entire wallet on a third parcel. Rent alone must still
    // cover Dave's house, even without the daily bonus or a journal claim.
    for (int i = 0; i < 2; ++i) CHECK(!away(15) && day_rent(&day));
    CHECK(day_expand(&day,0) && day.kitchen.coins == 0 && day.kitchen.xp == 128);
    CHECK(!day_begin_build(&day,&town,site(DAVE_HOME),0) && day_valid(&day));
    for (int i = 1; i <= 15; ++i) {
        CHECK(!away(15) && day_rent(&day) && !day_rent(&day));
        CHECK(day.kitchen.coins == 10*i && day.kitchen.xp == 128+i);
    }
    CHECK(day_begin_build(&day,&town,site(DAVE_HOME),0) && !day.kitchen.coins);
    CHECK(away(3) == (UINT64_C(1)<<DAVE_LOT));
    CHECK(day_start_clearing(&day,(Cell){26,9},0,CLAM,NULL));
    CHECK(!day_unlocked(&day,BAKERY_LOT) && !day_unlocked(&day,PATRICK_LOT));
    CHECK(day_deliver(&day,DAVE,0,NULL) && day_unlocked(&day,BAKERY_LOT));
    CHECK(day_begin_build(&day,&town,site(BAKERY),0));
    CHECK(!day_unlocked(&day,PATRICK_LOT) && !day_unlocked(&day,SQUIDWARD_LOT));
    CHECK(away(3) == (UINT64_C(1)<<BAKERY_LOT));
    CHECK(day_unlocked(&day,PATRICK_LOT) && day_unlocked(&day,SQUIDWARD_LOT));
    CHECK(!day_unlocked(&day,NET_LOT) && !day_unlocked(&day,SANDY_LOT) && day_valid(&day));
}

static void new_town(int slot)
{
    day_init(&day);
    snprintf(day.name,sizeof day.name,"Progression %d",slot+1);
    CHECK(day_town(&day,&town));
    day.saved_at = (INT64_C(1800000000)+slot)*SIM_HZ;
    day.saved_fast = slot != STARTER;
    build(PINEAPPLE);
    prepare_lunch();
    CHECK(day_begin_build(&day,&town,site(DAVE_HOME),0));
}

static void wait_for_lunch(void)
{
    int rate = day.saved_fast ? 20 : 1;
    int grill = job_slot(GRILL,0);
    CHECK(!away(2) && day.construction[DAVE_LOT] == (45-2*rate)*SIM_HZ);
    CHECK(day.kitchen.jobs[grill].ticks == (120-2*rate)*SIM_HZ);
    CHECK(away(120/rate-2) == (UINT64_C(1)<<DAVE_LOT));
    CHECK(day.dave_rent == DAVE_RENT_TICKS-75*SIM_HZ);
    CHECK(day_hungry(&day,DAVE) && !day_deliver(&day,DAVE,0,NULL));
    CHECK(!day_unlocked(&day,BAKERY_LOT) && !day_quest_claim(&day,0,NULL));
}

static void open_bakery(void)
{
    CHECK(day_collect(&day,job_slot(GRILL,0)));
    CHECK(!day_unlocked(&day,BAKERY_LOT) && town_level(day.kitchen.xp).number == 1);
    int coins = day.kitchen.coins, jelly = day.jelly;
    Payout lunch;
    CHECK(day_deliver(&day,DAVE,0,&lunch) && town_level(day.kitchen.xp).number == 2);
    CHECK(day.kitchen.coins == coins+lunch.coins+115 && day.jelly == jelly+lunch.jelly+10);
    CHECK(day_quest_claim(&day,0,NULL));
    CHECK(day_begin_build(&day,&town,site(BAKERY),0));
    CHECK(!day_slots(&day,OVEN) && !day_quest_claim(&day,BAKERY_FIRST,NULL));
    int wait = day.wishes[DAVE].wait;
    CHECK(away(day.saved_fast ? 3 : 60) == (UINT64_C(1)<<BAKERY_LOT));
    CHECK(day.wishes[DAVE].wait == wait && bakery_ready(&day,0));
    CHECK(day_plot_limit(&day) == 3 && day_slots(&day,GRILL) == 2 && day_slots(&day,OVEN) == 3);
}

static void neighborhood(void)
{
    CHECK(day_quest_claim(&day,BAKERY_FIRST,NULL));
    CHECK(day_expand(&day,1) && !day_unlocked(&day,PATRICK_LOT));
    CHECK(day_start_clearing(&day,(Cell){14,3},0,CLAM,NULL));
    CHECK(day_credit(&day,(Payout){.coins=50000}));
    build(ROCK_HOME);
    CHECK(day_plot_limit(&day) == 4 && !requests_open(&day) && !day_unlocked(&day,NET_LOT));
    build(MOAI);
    CHECK(day_plot_limit(&day) == 5 && requests_open(&day) && !day_unlocked(&day,MARKET_LOT));
    build(NET_STORE);
    CHECK(!day_unlocked(&day,JUDY_LOT) && !day_unlocked(&day,SANDY_LOT));
    FirstDay extended = day;
    extended.outer_parcels = 1;
    CHECK(day_unlocked(&extended,SANDY_LOT) && day_valid(&extended));
    reach(475);
    build(JUDY_HOME);
    CHECK(day_population(&day) == 6 && !day_unlocked(&day,HARRY_LOT));
    reach(800);
    build(HARRY_HOME);
    build(MARKET);
    build(JUICE_BAR);
    reach(7975);
    build(APPLE_TREE);
    CHECK(day_slots(&day,FRUIT) == 3 && day_slots(&day,JUICER) == 3);
    CHECK(day_quest_claim(&day,FIRST_CATCH-1,NULL));
    batch(APPLE);
    batch(APPLE);
    reach(10374);
    start(APPLE_JUICE);
    CHECK(day_fish_start(&day,PATRICK,false));
}

static void collect_middle(void)
{
    // Both pickups finished while away. Neither goal counts a waiting bubble.
    CHECK(!day_unlocked(&day,FIELDS_LOT) && !day_quest_claim(&day,FIRST_CATCH,NULL));
    CHECK(!day.kitchen.stock[APPLE_JUICE] && passport_state(&day,15) == STAMP_LOCKED);
    int coins = day.kitchen.coins, jelly = day.jelly;
    CHECK(day_collect(&day,job_slot(JUICER,0)) && passport_state(&day,15) == STAMP_READY);
    CHECK(day.kitchen.coins == coins+500 && day.jelly == jelly+5);
    CHECK(day_fish_claim(&day,PATRICK,NULL) && day_unlocked(&day,FIELDS_LOT));
    build(FIELDS_SIGN);
    CHECK(!day_quest_claim(&day,FIRST_CATCH+1,NULL));
    CHECK(day_quest_claim(&day,FIRST_CATCH,NULL));
}

static void prepare_cap(void)
{
    CHECK(day_expand(&day,2));
    build(TREEDOME);
    build(BOATING_SCHOOL);
    build(PUFF_HOME);
    build(MUSEUM);
    build(POLICE_STATION);
    build(GOO_SIGN);
    CHECK(!day_unlocked(&day,GYM_LOT));
    day.larry_met = 1; // First Lagoon visit is recorded by the view.
    build(GYM);

    build(CHUM_BUCKET);
    build(CHUMINATOR);
    CHECK(day_lab_start(&day));
    batch(CHUM_CHUNKS);
    CHECK(day_lab_claim(&day,NULL));
    CHECK(day_work_start(&day,PLANKTON) && day_work_enter(&day,PLANKTON));
    batch(CHUM_PATTY);
    batch(CHUM_BURGER);
    CHECK(day_wish_step(&day,WISH_TICKS) & (1u<<PLANKTON));
    CHECK(day_deliver(&day,PLANKTON,0,NULL) && day.chum_served);
    CHECK(!day_unlocked(&day,WORKSHOP_LOT));

    reach(23374);
    CHECK(!day_unlocked(&day,JAIL_LOT));
    reach(23375);
    build(JAIL);
    build(ANCHOR_HOME);
    build(CINEMA);
    CHECK(day_welcome_gene(&day));
    reach(645075);
    build(ICE_CREAM);
    build(FLOWER_SHOP);
    build(FLOWER_POT);
    build(PERFUME_SHOP);
    reach(754074);
    CHECK(day_population(&day) == 16 && passport_state(&day,35) == STAMP_LOCKED);
}

static void reach_cap(void)
{
    int coins = day.kitchen.coins, jelly = day.jelly;
    CHECK(day_work_claim(&day,PLANKTON,NULL) && day_unlocked(&day,WORKSHOP_LOT));
    CHECK(day.kitchen.coins == coins+65+5000 && day.jelly == jelly+5);
    CHECK(town_level(day.kitchen.xp).number == 35 && !town_level(day.kitchen.xp).next_xp);
    CHECK(passport_state(&day,35) == STAMP_OPEN && !passport_claim(&day,35,NULL));
    CHECK(day_welcome_neptune(&day) && day_population(&day) == 17);
    CHECK(passport_state(&day,35) == STAMP_READY);
    CHECK(day_work_start(&day,GENE) && day_work_enter(&day,GENE));
    CHECK(day_work_start(&day,MAN_RAY) && day_work_enter(&day,MAN_RAY));
    CHECK(day_begin_build(&day,&town,site(WORKSHOP),0));
    CHECK(passport_state(&day,34) == STAMP_OPEN);
}

static void full_house(void)
{
    CHECK(day_population(&day) == 17 && passport_state(&day,35) == STAMP_READY);
    // The cinema, Jail and Anchor House already count, even without the bots.
    FirstDay at_seventeen = day;
    CHECK(passport_claim(&at_seventeen,35,NULL) && at_seventeen.jelly == day.jelly+5);
    CHECK(away(30) == (UINT64_C(1)<<WORKSHOP_LOT));
    CHECK(day_population(&day) == 20 && passport_state(&day,34) == STAMP_READY);
    for (int who = 0; who < RESIDENT_COUNT; ++who) CHECK(day_present(&day,who) == (who <= MAN_RAY));
    CHECK(day_plot_limit(&day) == 5 && day_next_plot_wishes(&day) == 25);
    CHECK(day_slots(&day,GRILL) == 5 && day_slots(&day,OVEN) == 5);
    CHECK(day_slots(&day,HOME_KITCHEN) == 6);
    CHECK(day.work[GENE].ticks == 3000*SIM_HZ && day.work[MAN_RAY].ticks == 3000*SIM_HZ);
    CHECK(day_rent_left(&day,PEARL) == 3000*SIM_HZ && !away(150));
    CHECK(!day_rent_left(&day,PEARL));
    CHECK(day.work[GENE].phase == WORK_READY && day.work[MAN_RAY].phase == WORK_READY);

    // With no Chum Burgers left the green bot orders Toast. Keep all three
    // pickups waiting through the last growth milestone and one more meal.
    CHECK(day.growth_orders == 1);
    for (int i = 0; i < 150; ++i) {
        int toast = start(TOAST);
        CHECK(day_advance(&day,13*SIM_HZ,day.saved_fast) && day_collect(&day,toast));
        CHECK(day_deliver(&day,BOT_GREEN,i,NULL));
    }
    CHECK(day.growth_orders == 150 && day_plot_limit(&day) == 12);
    for (int i = 3; i < 12; ++i) build(GARDEN);
    CHECK(!day_build(&day,&town,site(GARDEN)));
}

static void claim_full_house(void)
{
    CHECK(day_population(&day) == 20 && day_present(&day,PEARL) && day_present(&day,GENE));
    CHECK(day_present(&day,MAN_RAY) && !day_welcome_gene(&day) && !day_welcome_neptune(&day));
    CHECK(day_slots(&day,FARM) == 12 && day_slots(&day,GRILL) == 7 && day_slots(&day,OVEN) == 7);
    CHECK(day_stock_limit(&day,LETTUCE) == 130 && day_stock_limit(&day,BURGER) == 35);
    const int pending[] = {11,14,21,23,26,30,33,34,35};
    for (size_t i = 0; i < sizeof pending/sizeof pending[0]; ++i)
        CHECK(passport_state(&day,pending[i]) == STAMP_READY);
    int coins = day.kitchen.coins, xp = day.kitchen.xp, jelly = day.jelly;
    CHECK(passport_claim(&day,35,NULL) && day.jelly == jelly+5);
    CHECK(day_work_claim(&day,GENE,NULL) && day_work_claim(&day,MAN_RAY,NULL));
    CHECK(day_take_rent(&day,PEARL));
    CHECK(day.kitchen.coins == coins+65+70+60 && day.kitchen.xp == xp+14+18+8);
    CHECK(day.jelly == jelly+5 && passport_state(&day,34) == STAMP_READY);
}

static void check_paid_once(int slot)
{
    CHECK(!day_daily_claim(&day,TODAY,NULL) && !day_quest_claim(&day,BAKERY_FIRST,NULL));
    CHECK(!day_quest_claim(&day,0,NULL) && !day_deliver(&day,DAVE,0,NULL));
    CHECK(!passport_claim(&day,15,NULL) && !passport_claim(&day,35,NULL));
    CHECK(!day_fish_claim(&day,PATRICK,NULL) && !day_collect(&day,job_slot(JUICER,0)));
    if (slot == STARTER) {
        CHECK(day.kitchen.stock[TOAST] == 1 && day_plot_limit(&day) == 3);
        CHECK(!day_collect(&day,job_slot(OVEN,0)));
    } else if (slot == MIDDLE) {
        CHECK(day_population(&day) == 7 && passport_state(&day,14) == STAMP_READY);
        CHECK(!day_quest_claim(&day,FIRST_CATCH+1,NULL));
    } else {
        CHECK(day_population(&day) == 20 && passport_state(&day,35) == STAMP_TAKEN);
        CHECK(!day_work_claim(&day,GENE,NULL) && !day_work_claim(&day,MAN_RAY,NULL));
        CHECK(!day_take_rent(&day,PEARL) && !day_work_claim(&day,PLANKTON,NULL));
    }
    CHECK(day.kitchen.coins == saved[slot].kitchen.coins && day.kitchen.xp == saved[slot].kitchen.xp);
    CHECK(day.jelly == saved[slot].jelly);
}

int main(void)
{
    early_land();
    for (int i = 0; i < SAVE_COUNT; ++i) {
        new_town(i);
        save(i);
    }
    for (int i = 0; i < SAVE_COUNT; ++i) {
        load(i);
        wait_for_lunch();
        save(i);
    }
    for (int i = 0; i < SAVE_COUNT; ++i) {
        load(i);
        open_bakery();
        if (i == STARTER) start(TOAST);
        else neighborhood();
        if (i == MIDDLE) CHECK(passport_claim(&day,11,NULL));
        save(i);
    }
    for (int i = 0; i < SAVE_COUNT; ++i) {
        load(i);
        int market = day.market.elapsed;
        CHECK(!away(6) && day.market.elapsed == market);
        if (i == STARTER) {
            CHECK(day.kitchen.jobs[job_slot(OVEN,0)].ticks == 24*SIM_HZ);
            CHECK(!away(24));
        } else {
            CHECK(day_fish_yield(&day.trips[1]) && !day.kitchen.jobs[job_slot(JUICER,0)].ticks);
        }
        save(i);
    }

    load(CAP);
    collect_middle();
    CHECK(passport_claim(&day,15,NULL));
    prepare_cap();
    save(CAP);

    load(MIDDLE);
    CHECK(!passport_claim(&day,11,NULL));
    collect_middle();
    save(MIDDLE);

    load(CAP);
    reach_cap();
    save(CAP);

    load(STARTER);
    CHECK(!day.stamps && bakery_ready(&day,0) && day_collect(&day,job_slot(OVEN,0)));
    CHECK(day_quest_claim(&day,BAKERY_FIRST,NULL));
    save(STARTER);

    load(CAP);
    full_house();
    save(CAP);

    // Same calendar day, different levels, journal positions and pickups.
    const int daily[] = {75,475,645};
    for (int i = 0; i < SAVE_COUNT; ++i) {
        load(i);
        int coins = day.kitchen.coins;
        CHECK(day_daily_claim(&day,TODAY,NULL) && day.kitchen.coins == coins+daily[i]);
        if (i == MIDDLE) {
            int jelly = day.jelly;
            CHECK(passport_claim(&day,15,NULL) && day.kitchen.stock[APPLE_JUICE] == 1);
            CHECK(day_quest_claim(&day,FIRST_CATCH+1,NULL));
            CHECK(day.jelly == jelly+2 && day.kitchen.coins == coins+daily[i]+100);
        }
        if (i == CAP) claim_full_house();
        save(i);
    }
    for (int i = 0; i < SAVE_COUNT; ++i) {
        load(i);
        check_paid_once(i);
        CHECK(!remove(paths[i]));
    }
    return 0;
}
