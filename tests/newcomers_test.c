/* HEX-290 and HEX-292: Bill follows his nose to the open Bakery, and Squilliam
 * comes to gloat once Squidward's quest is over. Each brings a conversation. */
#include "dialogue.h"
#include "editor.h"
#include "ui/widgets.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/preferences.h"
#include "core/quests.h"
#include "core/streets.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#define REJECT(day, field, value) do { \
    FirstDay bad = (day); bad.field = (value); CHECK(!day_valid(&bad)); \
} while (0)

// Reach card_hint, which has no other way out than the pixels of a card.
#include "ui/neighborhood.c"

enum { NEW_HOMES = 2, HEADER = 44, LIMIT = DAY_SAVE_BYTES+65536,
       // BBEE ends at 6787 without its checksum. Each home adds 14 fields, each conversation one.
       FIRST_HOME = 6787, HOME_BYTES = 56, LINES = 6899, CORNERS = 6907, BBEF_SIZE = 6915,
       BBEE_HOME = 6615, BBEE_HOMES = 3, BBEE_CORNERS = 6783, BBEE_SIZE = FIRST_HOME+4,
       AT_X = 0, AT_Y = 4, FACING = 8, BUILD_LEFT = 12, RENT_LEFT = 16, FOOD = 20, WAIT = 24, SERVED = 28,
       AGE = 32, VISIT = 36, WORK_PHASE = 40, WORK_LEFT = 44, WORK_DONE = 48, WORK_REST = 52,
       BUILDER = 3683, CLASS_MEMBERS = 3899, LAGOON_VISITOR = 5799, SECOND_REQUEST = 6047 };

// Buildings.csv, Units.csv and Tasks.csv. The tower costs ten times its price in jelly.
static const struct {
    int who, lot, kind, price, seconds, xp, rent_hours, first, phase;
    Payout rent;
    const char *name, *job, *locked;
} homes[NEW_HOMES] = {
    {BILL,BILL_LOT,BILL_HOME,150,150,25,1,BURGER,WORK_INSIDE,{30,2,0},
     "Bill","Krabby Patty lunch","Open the Bakery"},
    {SQUILLIAM,SQUILLIAM_LOT,TOWER_HOME,2500,600,10,3,TOAST,WORK_OUTSIDE,{80,12,0},
     "Squilliam","Groom unibrow","Finish Squidward's quest"}
};
static const char path[] = "newcomers-test.town1";

static int rent_time(int i) { return homes[i].rent_hours*3600*SIM_HZ; }
static int rent_left(const FirstDay *d, int i) { return d->household_rent[homes[i].who-FRANK]; }

static int level_start(int level)
{
    int xp = 0;
    while (town_level(xp).number < level) ++xp;
    return xp;
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static uint32_t get32(const uint8_t *p)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= (uint32_t)p[i] << (8*i);
    return v;
}

static uint64_t get64(const uint8_t *p)
{
    return get32(p) | (uint64_t)get32(p+4) << 32;
}

static void sign(uint8_t *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size-4; ++i) hash = (hash ^ data[i])*16777619u;
    put32(data+size-4,hash);
}

/* ---- arrival, rent, work and wishes -------------------------------------- */

static void absent(FirstDay d, int i)
{
    int who = homes[i].who;
    CHECK(day_valid(&d) && !day_present(&d,who) && !day_hungry(&d,who) && !day_timed_wish(&d,who));
    CHECK(rent_left(&d,i) == rent_time(i) && day_rent_left(&d,who) == -1);
    CHECK(d.wishes[who].food == homes[i].first && !day_take_rent(&d,who));
    CHECK(!day_work_unlocked(&d,who) && !day_work_start(&d,who) && !school_guest(&d,who));
    CHECK(!day_lagoon_visit(&d,who));
    REJECT(d,household_rent[who-FRANK],rent_time(i)-1);
    REJECT(d,visits[who],-1);
    REJECT(d,wishes[who].food,homes[i].first == BURGER ? TOAST : JELLIED_TOAST);
    REJECT(d,wishes[who].served,1);
    REJECT(d,wishes[who].wait,1);
    REJECT(d,wish_age[who],1);
    REJECT(d,work[who].phase,WORK_GOING);
    REJECT(d,work_done[who],1);
    REJECT(d,cooldown[who],1);
}

static bool same(const FirstDay *a, const FirstDay *b)
{
    return !memcmp(a->lots,b->lots,sizeof a->lots) && a->lot_flips == b->lot_flips &&
           a->lot_backs == b->lot_backs && a->seam_lots == b->seam_lots &&
           plot_mask_equal(a->pot_seams,b->pot_seams) && plot_mask_equal(a->pot_flips,b->pot_flips) &&
           !memcmp(a->construction,b->construction,sizeof a->construction) && a->builder == b->builder &&
           branch_sites_equal(a->branch_sites,b->branch_sites) && a->quests == b->quests &&
           !memcmp(a->newcomer_line,b->newcomer_line,sizeof a->newcomer_line) &&
           !memcmp(a->household_rent,b->household_rent,sizeof a->household_rent) &&
           !memcmp(a->wishes,b->wishes,sizeof a->wishes) && !memcmp(a->wish_age,b->wish_age,sizeof a->wish_age) &&
           !memcmp(a->visits,b->visits,sizeof a->visits) && !memcmp(a->work,b->work,sizeof a->work) &&
           !memcmp(a->work_done,b->work_done,sizeof a->work_done) &&
           !memcmp(a->cooldown,b->cooldown,sizeof a->cooldown) &&
           !memcmp(&a->kitchen,&b->kitchen,sizeof a->kitchen) && day_population(a) == day_population(b);
}

// Every stage must come back from a plain Story slot as it was. Only one of
// the two homes or a conversation to remember starts the newest format.
static void reload(FirstDay *d)
{
    uint8_t before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    size_t size = day_encode(d,before);
    bool newest = day_placed(d,BILL_LOT) || day_placed(d,SQUILLIAM_LOT) || d->newcomer_line[0] || d->newcomer_line[1];
    if (d->talks) CHECK(size > 8 && !memcmp(before,"BBF1",4) && (!memcmp(before+8,"BBEF",4)) == newest);
    else CHECK(size && (memcmp(before,"BBEF",4) == 0) == newest && (size == BBEF_SIZE) == newest);
    FirstDay back;
    CHECK(day_save(d,path) && day_load(&back,path) && !remove(path));
    CHECK(day_encode(&back,after) == size && !memcmp(before,after,size));
    CHECK(same(&back,d));
    *d = back;
}

// The opening minutes up to Dave's lunch. The Bakery comes next.
static FirstDay opening_town(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    d.sectors = 0xffff;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.coins = 20000;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    return d;
}

// Land and the first neighbors, all of it without a thought of Bill.
static FirstDay neighbors_town(void)
{
    FirstDay d = opening_town();
    Town t;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){BAKERY,20,9}) && day_clear(&d,(Cell){26,9},0));
    CHECK(day_build(&d,&t,(Object){MOAI,10,1}) && day_build(&d,&t,(Object){ROCK_HOME,15,1}));
    CHECK(!day_placed(&d,BILL_LOT) && !d.newcomer_line[0] && day_population(&d) == 5);
    return d;
}

static FirstDay judys_town(void)
{
    FirstDay d = neighbors_town();
    Town t;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){NET_STORE,12,5}));
    d.kitchen.xp = level_start(5);
    CHECK(day_build(&d,&t,(Object){JUDY_HOME,24,13}) && day_population(&d) == 6);
    return d;
}

// Everybody and everything that came before Frank's house.
static FirstDay grown_town(void)
{
    FirstDay d = judys_town();
    Town t;
    d.kitchen.xp = passport_xp(PASSPORT_LAST);
    d.kitchen.coins = 200000;
    CHECK(day_town(&d,&t));
    const Object sites[] = {
        {HARRY_HOME,26,13}, {JAIL,9,9}, {GOO_SIGN,16,4}, {CINEMA,23,17}, {TREEDOME,18,0},
        {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9}, {PUFF_HOME,0,16},
        {MUSEUM,0,20}, {CHUM_BUCKET,0,29}, {FLOWER_SHOP,31,0}
    };
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(&d,&t,sites[i]));
    d.larry_met = 1;
    d.kelp_harvests = 4;
    d.kitchen.stock[FOOD_KELP] = 8;
    d.kitchen.stock[POTATO] = 10;
    d.kitchen.stock[TOAST] = 1;
    d.wishes[KRABS].food = TOAST;
    CHECK(day_deliver(&d,KRABS,0,NULL) && day_build(&d,&t,(Object){GYM,0,25}));
    CHECK(day_build(&d,&t,(Object){KELPSHAKE,5,0}) && day_welcome_gene(&d) && day_welcome_neptune(&d));
    CHECK(passport_claim(&d,PASSPORT_LAST,NULL) && day_valid(&d) && day_population(&d) == 17);
    return d;
}

// Frank, Martha and Tommy were the last to move in.
static FirstDay households_town(void)
{
    static const int kinds[] = {FRANK_HOME,MARTHA_HOME,TOMMY_HOME};
    FirstDay d = grown_town();
    Town t;
    CHECK(day_town(&d,&t));
    for (int i = 0; i < 3; ++i) CHECK(day_build(&d,&t,(Object){kinds[i],20+4*i,29}));
    CHECK(day_population(&d) == 20);
    return d;
}

// A home, a hammock and two meals for Squidward. Reaching a step is not
// enough: the tower goes on sale once the last reward has been collected.
static void find_peace(FirstDay *d)
{
    Town t;
    CHECK(day_town(d,&t) && day_built(d,SQUIDWARD_LOT));
    if (!day_placed(d,HAMMOCK_LOT)) CHECK(day_build(d,&t,(Object){HAMMOCK,8,2}));
    while (d->wishes[SQUIDWARD].served < 2) {
        Wish *w = &d->wishes[SQUIDWARD];
        w->wait = 0;
        ++d->kitchen.stock[w->food];
        CHECK(day_deliver(d,SQUIDWARD,w->served,NULL));
    }
    for (int step = 0; step < QUEST_STEPS; ++step) {
        CHECK(!day_unlocked(d,SQUILLIAM_LOT) && !day_newcomer_ready(d,SQUILLIAM));
        CHECK(day_quest_claim(d,QUEST_STEPS*PEACE_AT_LAST+step,NULL));
    }
    CHECK(quest_current(d,PEACE_AT_LAST) < 0 && day_unlocked(d,SQUILLIAM_LOT));
}

// Both live here, and both have had their say.
static FirstDay settled(FirstDay d)
{
    Town t;
    d.kitchen.coins = 200000;
    find_peace(&d);
    CHECK(day_town(&d,&t));
    for (int i = 0; i < NEW_HOMES; ++i) {
        CHECK(day_build(&d,&t,(Object){homes[i].kind,8+4*i,33}));
        d.newcomer_line[i] = LINES_DONE;
    }
    CHECK(day_valid(&d) && day_present(&d,BILL) && day_present(&d,SQUILLIAM));
    return d;
}

static void locked(FirstDay d, int i)
{
    Town t;
    d.kitchen.xp = passport_xp(PASSPORT_LAST); // No level makes up for what is missing.
    d.kitchen.coins = 100000;
    CHECK(day_town(&d,&t) && !day_unlocked(&d,homes[i].lot));
    CHECK(!day_begin_build(&d,&t,(Object){homes[i].kind,8+4*i,33},0));
    absent(d,i);
}

// Moving the house or starting the game again must not pay for the opening
// a second time or put the rent forward.
static void once(FirstDay d, int i)
{
    Town t;
    int lot = homes[i].lot, xp = d.kitchen.xp, coins = d.kitchen.coins, left = rent_left(&d,i);
    CHECK(day_town(&d,&t));
    for (int n = 0; n < 3; ++n) {
        CHECK(day_move_facing(&d,&t,day_lot_index(&d,lot),(Cell){20+2*n,30},n));
        reload(&d);
        CHECK(day_town(&d,&t) && !day_build_step(&d,INT_MAX) && !day_skip_build(&d,lot) && !day_unlocked(&d,lot));
        CHECK(!day_begin_build(&d,&t,(Object){homes[i].kind,30,30},0) && day_present(&d,homes[i].who));
        CHECK(d.kitchen.xp == xp && d.kitchen.coins == coins && rent_left(&d,i) == left);
    }
}

static void build(FirstDay *d, int i)
{
    Town t;
    CHECK(day_town(d,&t));
    int who = homes[i].who, lot = homes[i].lot, xp = d->kitchen.xp, people = day_population(d);
    Object site = {homes[i].kind,8+4*i,33};
    CHECK(day_unlocked(d,lot));
    d->kitchen.coins = homes[i].price-1;
    CHECK(!day_begin_build(d,&t,site,0));
    ++d->kitchen.coins;
    reload(d);
    CHECK(day_begin_build(d,&t,site,3*i) && !d->kitchen.coins && !day_unlocked(d,lot));
    CHECK(d->construction[lot] == homes[i].seconds*SIM_HZ && day_skip_cost(d,lot) == homes[i].seconds/30);
    CHECK(day_population(d) == people && day_lot_facing(d,lot) == 3*i);
    CHECK(!day_begin_build(d,&t,(Object){homes[i].kind,20,30},0));
    absent(*d,i);
    REJECT(*d,construction[lot],homes[i].seconds*SIM_HZ+1);
    REJECT(*d,newcomer_line[1],1); // Squilliam doesn't talk before he has moved in.
    reload(d);
    FirstDay skip = *d;
    skip.jelly = homes[i].seconds/30;
    CHECK(day_skip_build(&skip,lot) && !skip.jelly && day_present(&skip,who));
    CHECK(!day_skip_build(&skip,lot) && day_valid(&skip) && skip.kitchen.xp == xp+homes[i].xp);

    CHECK(!day_build_step(d,homes[i].seconds*SIM_HZ-1));
    absent(*d,i);
    reload(d);
    // The last tick can also pass while the game is closed.
    uint64_t opened = UINT64_C(1) << lot;
    FirstDay away = *d;
    away.saved_at = 1;
    away.saved_fast = true;
    CHECK(day_elapsed(&away,2) == opened && rent_left(&away,i) == rent_time(i)-19 && day_valid(&away));
    CHECK(day_build_step(d,1) == opened && !day_build_step(d,1) && !day_build_step(d,INT_MAX));
    CHECK(day_present(d,who) && day_population(d) == people+1 && day_valid(d) && !d->visits[who]);
    CHECK(d->kitchen.xp == xp+homes[i].xp && !d->kitchen.coins && away.kitchen.xp == xp+homes[i].xp);
    CHECK(day_rent_left(d,who) == rent_time(i) && day_timed_wish(d,who));
    reload(d);
    once(*d,i);
    // The town can already make the first dish.
    CHECK(d->wishes[who].food == homes[i].first && day_recipe(d,homes[i].first));
    ++d->kitchen.stock[homes[i].first];
    CHECK(day_hungry(d,who) && day_deliver(d,who,0,NULL) && !day_deliver(d,who,0,NULL));
    CHECK(d->wishes[who].served == 1 && d->kitchen.coins > 0 && day_valid(d));
    reload(d);
}

static void arrivals(void)
{
    // Saved files count residents and lots by these numbers.
    CHECK(TOMMY == 22 && BILL == 23 && SQUILLIAM == 24 && TOMMY_LOT == 54 && BILL_LOT == 55 && SQUILLIAM_LOT == 56);
    CHECK(!is_household(BILL) && !is_household(SQUILLIAM) && FULL_TOWN == 17);
    CHECK(passport_goal(PASSPORT_LAST)->subject == 17);
    for (int i = 0; i < NEW_HOMES; ++i) {
        int who = homes[i].who, lot = homes[i].lot;
        CHECK(day_tenant(lot) == who && day_home_lot(who) == lot && lot_kinds[lot] == homes[i].kind);
        CHECK(!strcmp(resident_names[who],homes[i].name) && lot_prices[lot] == homes[i].price);
        CHECK(build_ticks(lot) == homes[i].seconds*SIM_HZ);
    }

    // The opening minutes know nothing about either of them.
    FirstDay d = opening_town();
    Town t;
    for (int i = 0; i < NEW_HOMES; ++i) {
        locked(d,i);
        CHECK(!day_newcomer_ready(&d,homes[i].who));
        REJECT(d,newcomer_line[i],1);
        REJECT(d,newcomer_line[i],LINES_DONE);
    }
    CHECK(day_town(&d,&t) && day_unlocked(&d,BAKERY_LOT) && day_begin_build(&d,&t,(Object){BAKERY,20,9},0));
    CHECK(!day_build_step(&d,build_ticks(BAKERY_LOT)-1) && !day_newcomer_ready(&d,BILL));
    locked(d,0);
    CHECK(day_build_step(&d,1) && day_unlocked(&d,BILL_LOT) && day_newcomer_ready(&d,BILL));
    locked(d,1);

    // Bill needs nothing but the Bakery, and nothing needs Bill.
    FirstDay alone = d;
    build(&alone,0);
    CHECK(day_population(&alone) == 4);
    REJECT(alone,construction[BAKERY_LOT],1);
    d = neighbors_town();
    CHECK(day_unlocked(&d,NET_LOT) && day_unlocked(&d,BILL_LOT));
    reload(&d);
    d = judys_town(); // Older towns get him too.
    CHECK(day_unlocked(&d,BILL_LOT));
    build(&d,0);

    // Squilliam even finds a town that has no Net Store for his Jellied Toast.
    d = neighbors_town();
    locked(d,1);
    find_peace(&d);
    build(&d,1);
    CHECK(day_population(&d) == 6 && !day_placed(&d,BILL_LOT) && day_unlocked(&d,BILL_LOT));
    for (int step = 0; step < QUEST_STEPS; ++step)
        REJECT(d,quests,d.quests & ~(1 << (QUEST_STEPS*PEACE_AT_LAST+step)));
    // The hammock can go back into storage afterwards.
    CHECK(day_town(&d,&t) && day_store_decor(&d,&t,HAMMOCK_LOT) && day_present(&d,SQUILLIAM));
    reload(&d);
}

static void rent(FirstDay d)
{
    // Bill pays every hour, Squilliam every third.
    static const int paid[][NEW_HOMES] = {{1,0},{1,0},{1,1},{1,0}};
    for (int i = 0; i < NEW_HOMES; ++i) CHECK(rent_left(&d,i) == rent_time(i));
    for (size_t n = 0; n < sizeof paid/sizeof *paid; ++n) {
        day_step(&d,3600*SIM_HZ-1);
        for (int i = 0; i < NEW_HOMES; ++i) CHECK(rent_left(&d,i) > 0 && !day_take_rent(&d,homes[i].who));
        reload(&d);
        CHECK(day_step(&d,1));
        for (int i = 0; i < NEW_HOMES; ++i) {
            int who = homes[i].who, before[RESIDENT_COUNT-FRANK];
            CHECK((day_rent_left(&d,who) == 0) == paid[n][i]);
            if (!paid[n][i]) continue;
            CHECK(d.visits[who] == -1 && !day_work_start(&d,who));
            memcpy(before,d.household_rent,sizeof before);
            int xp = d.kitchen.xp;
            d.kitchen.coins = INT_MAX-homes[i].rent.coins+1;
            CHECK(!day_take_rent(&d,who) && !rent_left(&d,i) && d.kitchen.xp == xp);
            d.kitchen.coins = 0;
            CHECK(day_take_rent(&d,who) && !day_take_rent(&d,who));
            CHECK(d.kitchen.coins == homes[i].rent.coins && d.kitchen.xp == xp+homes[i].rent.xp);
            before[who-FRANK] = rent_time(i);
            CHECK(!memcmp(before,d.household_rent,sizeof before) && day_valid(&d));
            REJECT(d,household_rent[who-FRANK],-1);
            REJECT(d,household_rent[who-FRANK],rent_time(i)+1);
        }
    }
}

static void jobs(FirstDay d)
{
    enum { SHIFT = 300*SIM_HZ };
    for (int i = 0; i < NEW_HOMES; ++i) {
        Payout pay = work_reward(homes[i].who);
        CHECK(!strcmp(work_name(homes[i].who),homes[i].job) && work_duration(homes[i].who) == SHIFT);
        CHECK(pay.coins == 11 && pay.xp == 5 && !pay.jelly && day_work_unlocked(&d,homes[i].who));
    }
    // Bill goes to the restaurant first and is away while he eats.
    CHECK(day_work_start(&d,BILL) && !day_work_start(&d,BILL) && d.work[BILL].phase == WORK_GOING);
    reload(&d);
    day_work_abandon(&d,BILL);
    CHECK(!d.cooldown[BILL] && day_work_start(&d,BILL) && day_work_enter(&d,BILL) && day_away(&d,BILL));
    // Squilliam starts wherever he stands and stays outside.
    CHECK(day_work_start(&d,SQUILLIAM) && !day_work_start(&d,SQUILLIAM) && !day_work_enter(&d,SQUILLIAM));
    day_work_abandon(&d,SQUILLIAM);
    CHECK(!day_away(&d,SQUILLIAM));
    REJECT(d,work[BILL].phase,WORK_OUTSIDE);
    REJECT(d,work[SQUILLIAM].phase,WORK_INSIDE);
    REJECT(d,work[SQUILLIAM].phase,WORK_GOING);
    REJECT(d,visits[BILL],1);
    for (int i = 0; i < NEW_HOMES; ++i) {
        int who = homes[i].who;
        CHECK(d.work[who].phase == homes[i].phase && d.work[who].ticks == SHIFT && !school_busy(&d,who));
        REJECT(d,work[who].ticks,SHIFT+1);
        FirstDay own = d;
        Payout paid;
        int xp = own.kitchen.xp;
        day_advance(&own,SHIFT-1,false);
        CHECK(own.work[who].ticks == 1 && !day_work_claim(&own,who,NULL));
        reload(&own);
        CHECK(day_advance(&own,1,false) && own.work[who].phase == WORK_READY && !day_away(&own,who));
        reload(&own);
        own.kitchen.coins = INT_MAX-10;
        CHECK(!day_work_claim(&own,who,NULL) && !own.work_done[who]);
        own.kitchen.coins = 0;
        CHECK(day_work_claim(&own,who,&paid) && !day_work_claim(&own,who,NULL) && own.work_done[who] == 1);
        CHECK(paid.coins == 11 && paid.xp == 5 && !paid.jelly && own.kitchen.coins == 11 && own.kitchen.xp == xp+5);
        CHECK(own.cooldown[who] == ACTIVITY_COOLDOWN_TICKS && !own.cooldown[COOLDOWN_SPAR] && !day_work_start(&own,who));
        reload(&own);
        day_advance(&own,ACTIVITY_COOLDOWN_TICKS,false);
        CHECK(day_work_start(&own,who) && day_valid(&own));
    }
}

// Wishtables.csv 9 and 7, limited to dishes that the desktop town can make.
static const struct { int who, food; unsigned weight; } wishes[] = {
    {BILL,BURGER,400000}, {BILL,SALAD,400000}, {BILL,TOAST,6},
    {SQUILLIAM,JELLY_PATTY,400000}, {SQUILLIAM,JELLIED_TOAST,400000},
    {SQUILLIAM,SEA_SIR_SALAD,719999}, {SQUILLIAM,TOAST,10}
};
enum { WISHES = sizeof wishes/sizeof *wishes };

// Wait out one wish after the other. Nobody may get stuck on the same
// impossible dish, even with nothing but Toast left to ask for.
static void patience(FirstDay d, int who, int expected)
{
    int seen = 0;
    d.wishes[who].wait = 0;
    for (int n = 0; n < 60; ++n) {
        int food = d.wishes[who].food;
        CHECK(day_recipe(&d,food) && preference_weight(who,food));
        d.wish_age[who] = WISH_TICKS-1;
        CHECK((day_wish_step(&d,1) & (1u << who)) && !d.wish_age[who] && day_valid(&d));
        int next = d.wishes[who].food;
        CHECK(next != food || next == TOAST); // Only Toast can follow itself.
        seen |= next == TOAST ? 1 : 2;
    }
    CHECK(seen == expected);
}

static void wish_cycle(void)
{
    enum { TOAST_ONLY = 1, BOTH = 3 };
    for (int i = 0; i < NEW_HOMES; ++i)
        for (int food = 0; food < FOOD_COUNT; ++food) {
            unsigned weight = 0;
            for (int n = 0; n < WISHES; ++n)
                if (wishes[n].who == homes[i].who && wishes[n].food == food) weight = wishes[n].weight;
            CHECK(preference_weight(homes[i].who,food) == weight);
            CHECK(unit_accepts_food(resident_unit(homes[i].who),food) == (weight != 0));
        }
    // The first towns they move into have none of the later kitchens.
    FirstDay d = settled(neighbors_town());
    CHECK(day_recipe(&d,BURGER) && day_recipe(&d,SALAD) && day_recipe(&d,TOAST) && !day_recipe(&d,JELLIED_TOAST));
    patience(d,BILL,BOTH);
    patience(d,SQUILLIAM,TOAST_ONLY);
    d = settled(judys_town());
    patience(d,SQUILLIAM,BOTH);

    // Every dish on the two tables, bought and paid for.
    Town t;
    d.jelly_toast_made = 1;
    d.kitchen.xp = level_start(30);
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){MARKET,31,0}));
    for (int who = KRABS; who <= SPONGEBOB; ++who) { // Croutons, then Sea Sir Salad.
        d.wishes[who] = (Wish){TOAST,0,d.wishes[who].served};
        ++d.kitchen.stock[TOAST];
        CHECK(day_deliver(&d,who,d.wishes[who].served,NULL));
        d.croutons_made = 1;
    }
    for (int n = 0; n < WISHES; ++n) {
        FirstDay own = d;
        int who = wishes[n].who, food = wishes[n].food;
        own.wishes[who].food = food;
        own.wishes[who].wait = own.wish_age[who] = 0;
        own.kitchen.stock[food] = 1;
        CHECK(day_recipe(&own,food) && day_valid(&own));
        reload(&own);
        int served = own.wishes[who].served, coins = own.kitchen.coins, xp = own.kitchen.xp;
        Payout paid, offer = day_offer(&own,who);
        CHECK(offer.coins == meal_coins(food) && day_deliver(&own,who,served,&paid) && !own.kitchen.stock[food]);
        CHECK(paid.coins == offer.coins && own.kitchen.coins == coins+paid.coins && own.kitchen.xp == xp+paid.xp);
        CHECK(own.wishes[who].served == served+1 && own.wishes[who].wait > 0);
        reload(&own);
    }
}

static void company(FirstDay d)
{
    // Tasks they share with other residents: the beach, requests and class trips. Gifts stay as they were.
    Town t;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){GOO_SIGN,16,4}));
    unsigned outside = 0;
    for (int i = 0; i < NEW_HOMES; ++i) {
        int who = homes[i].who;
        CHECK(school_guest(&d,who) && !gift_accepts(who,BOUQUET) && !gift_accepts(who,CAPSIZE));
        FirstDay beach = d;
        beach.wishes[who].wait = 0;
        CHECK(day_lagoon_visit(&beach,who) && !day_hungry(&beach,who) && !day_work_start(&beach,who));
        reload(&beach);
        CHECK(beach.lagoon.visitor == who && day_step(&beach,LAGOON_TRAVEL) && day_hungry(&beach,who));
        CHECK(day_lagoon_return(&beach) && day_valid(&beach));
        // Requests take two clouds that the pantry can fill right away.
        d.wishes[who].wait = 0;
        d.wishes[who].food = homes[i].first;
        d.kitchen.stock[homes[i].first] = 2;
        outside |= 1u << who;
    }
    TownRequest order = request_preview(&d,outside,NULL);
    CHECK(order.line[0].who == BILL && order.line[1].who == SQUILLIAM && day_request_accept(&d,outside,order));
    reload(&d);
    CHECK(!memcmp(&d.request,&order,sizeof order));
    for (int i = 0; i < NEW_HOMES; ++i) CHECK(day_deliver(&d,homes[i].who,d.wishes[homes[i].who].served,NULL));
    CHECK(request_progress(&d) == 2 && day_request_claim(&d,NULL) && day_valid(&d));

    CHECK(day_build(&d,&t,(Object){BOATING_SCHOOL,0,9}) && day_build(&d,&t,(Object){PUFF_HOME,0,16}));
    CHECK(day_build(&d,&t,(Object){MUSEUM,0,20}));
    const uint64_t class = 1<<SQUIDWARD | 1<<BILL | 1<<SQUILLIAM;
    CHECK(!day_school_start(&d,FIELD_TRIP,class | 1<<JUDY)); // Still three seats.
    Payout three = school_reward(FIELD_TRIP,class), others = school_reward(FIELD_TRIP,1<<DAVE | 1<<JUDY | 1<<HARRY);
    CHECK(three.coins == others.coins && three.xp == others.xp && three.jelly == others.jelly);
    CHECK(day_school_start(&d,FIELD_TRIP,class) && school_busy(&d,BILL) && !day_work_start(&d,SQUILLIAM));
    reload(&d);
    CHECK((d.school.members & class) == class);
}

/* ---- conversations, moving, turning and the Story file ------------------- */

static void lines(void)
{
    static const int speakers[NEW_HOMES][BILL_LINES] = {
        {DAVE,BILL,DAVE,KRABS,BILL}, {SQUILLIAM,SQUIDWARD,SQUILLIAM,SQUIDWARD}
    };
    CHECK(BILL_LINES == 5 && SQUILLIAM_LINES == 4 && !newcomer_lines(TOMMY) && !newcomer_lines(RESIDENT_COUNT));
    for (int i = 0; i < NEW_HOMES; ++i) {
        int count = newcomer_lines(homes[i].who);
        CHECK(count == (i ? SQUILLIAM_LINES : BILL_LINES) && !story_line(TALK_BILL+i,count));
        for (int n = 0; n < count; ++n) {
            const StoryLine *line = story_line(TALK_BILL+i,n);
            CHECK(line && line->who == speakers[i][n] && *line->text);
        }
        // Unopened, open at every line, and over. The town keeps all of them, and nothing else.
        FirstDay d = judys_town();
        if (i) d = settled(d);
        for (int n = LINES_DONE-1; n <= count+1; ++n) {
            FirstDay own = d;
            own.newcomer_line[i] = n;
            CHECK(day_valid(&own) == (n >= LINES_DONE && n <= count));
            if (day_valid(&own)) reload(&own);
        }
        REJECT(d,newcomer_line[i],INT_MAX);
        REJECT(d,newcomer_line[i],INT_MIN);
    }
    // The question alone doesn't move anyone in or make a house any cheaper.
    FirstDay d = judys_town();
    d.newcomer_line[0] = LINES_DONE;
    absent(d,0);
    absent(d,1);
    CHECK(day_unlocked(&d,BILL_LOT) && day_population(&d) == 6);
    build(&d,0);
    CHECK(d.newcomer_line[0] == LINES_DONE);
}

static void turns(FirstDay d)
{
    Town t;
    CHECK(day_town(&d,&t));
    for (int i = 0; i < NEW_HOMES; ++i) {
        int lot = homes[i].lot, left = rent_left(&d,i);
        Footprint size = footprints[homes[i].kind];
        CHECK(catalog_rotatable(homes[i].kind) && size.w == 2 && size.h == 2);
        for (int facing = 0; facing < 4; ++facing) {
            int index = day_lot_index(&d,lot), coins = d.kitchen.coins;
            Cell to = {20+facing,30+i};
            CHECK(day_move_facing(&d,&t,index,to,facing) && !day_move_facing(&d,&t,index,to,4));
            reload(&d);
            CHECK(day_town(&d,&t) && t.flipped[index] == facing && day_lot_facing(&d,lot) == facing);
            CHECK(t.objects[index].kind == homes[i].kind && t.objects[index].x == to.x && t.objects[index].y == to.y);
            CHECK(town_at(&t,footprints,(Cell){to.x+1,to.y+1}) == index);
            CHECK(d.kitchen.coins == coins && rent_left(&d,i) == left && day_present(&d,homes[i].who));
        }
        CHECK(day_move_facing(&d,&t,day_lot_index(&d,lot),(Cell){8+4*i,33},0));
    }
}

static void refuse(const uint8_t *data, size_t size, size_t at, uint32_t value)
{
    uint8_t bad[DAY_SAVE_BYTES];
    memcpy(bad,data,size);
    put32(bad+at,value);
    sign(bad,size);
    FirstDay d = {.name="keep"};
    CHECK(get32(data+at) != value && !day_decode(&d,bad,size) && !strcmp(d.name,"keep"));
}

static void empty_homes(uint8_t *first)
{
    for (int i = 0; i < NEW_HOMES; ++i) {
        uint8_t *p = first+i*HOME_BYTES;
        memset(p,0,HOME_BYTES);
        memset(p,0xff,8);
        put32(p+RENT_LEFT,(uint32_t)rent_time(i));
        put32(p+FOOD,(uint32_t)homes[i].first);
    }
}

static void format(FirstDay d)
{
    CHECK(FIRST_HOME+NEW_HOMES*HOME_BYTES == LINES && LINES+4*NEW_HOMES == CORNERS && CORNERS+8 == BBEF_SIZE);
    Town t;
    CHECK(day_town(&d,&t) && day_move_facing(&d,&t,day_lot_index(&d,SQUILLIAM_LOT),(Cell){20,31},3));
    for (int i = 0; i < NEW_HOMES; ++i) {
        int who = homes[i].who;
        d.wishes[who].served = 1;
        d.wishes[who].wait = 41+i;
        d.household_rent[who-FRANK] = 12345+i;
        d.work_done[who] = 6+i;
        CHECK(day_work_start(&d,who) && (i || day_work_enter(&d,who)));
    }
    d.newcomer_line[1] = 3;
    uint8_t data[DAY_SAVE_BYTES], changed[DAY_SAVE_BYTES];
    const size_t size = day_encode(&d,data);
    CHECK(size == BBEF_SIZE && !memcmp(data,"BBEF",4) && !get32(data+CORNERS) && !get32(data+BBEE_CORNERS));
    for (int i = 0; i < NEW_HOMES; ++i) {
        const uint8_t *p = data+FIRST_HOME+i*HOME_BYTES;
        int who = homes[i].who, lot = homes[i].lot;
        const int fields[] = {d.lots[lot].x,d.lots[lot].y,day_lot_facing(&d,lot),d.construction[lot],
            d.household_rent[who-FRANK],d.wishes[who].food,d.wishes[who].wait,d.wishes[who].served,d.wish_age[who],
            d.visits[who],d.work[who].phase,d.work[who].ticks,d.work_done[who],d.cooldown[who]};
        CHECK(sizeof fields == HOME_BYTES);
        for (int n = 0; n < HOME_BYTES/4; ++n) CHECK((int32_t)get32(p+4*n) == fields[n]);
        CHECK((int32_t)get32(data+LINES+4*i) == d.newcomer_line[i]);
    }
    CHECK(get32(data+LINES) == UINT32_MAX && get32(data+LINES+4) == 3);
    // Frank, Martha and Tommy can move in later: their part of the file is empty until then.
    for (int i = 0; i < BBEE_HOMES; ++i) CHECK(get64(data+BBEE_HOME+i*HOME_BYTES) == UINT64_MAX);

    // One wrong field at a time, with a correct checksum.
    for (int i = 0; i < NEW_HOMES; ++i) {
        size_t home = FIRST_HOME+i*HOME_BYTES;
        const struct { size_t at; uint32_t value; } faults[] = {
            {AT_X,36}, {AT_X,UINT32_MAX}, {AT_Y,(uint32_t)-2}, {AT_Y,INT32_MAX}, {FACING,4}, {FACING,UINT32_MAX},
            {BUILD_LEFT,UINT32_MAX}, {BUILD_LEFT,(uint32_t)build_ticks(homes[i].lot)+1},
            {BUILD_LEFT,1}, // The door has already opened: a wish was served.
            {RENT_LEFT,UINT32_MAX}, {RENT_LEFT,(uint32_t)rent_time(i)+1},
            {FOOD,LIMEADE}, {FOOD,FOOD_COUNT}, {FOOD,UINT32_MAX}, {WAIT,UINT32_MAX}, {WAIT,INT32_MAX},
            {SERVED,0}, {SERVED,UINT32_MAX}, {AGE,WISH_TICKS}, {AGE,UINT32_MAX},
            {VISIT,VISIT_TICKS+1}, {VISIT,(uint32_t)-TRIP_LIMIT-1},
            {WORK_PHASE,i ? WORK_INSIDE : WORK_OUTSIDE}, {WORK_PHASE,99},
            {WORK_LEFT,300*SIM_HZ+1}, {WORK_LEFT,UINT32_MAX}, {WORK_DONE,UINT32_MAX},
            {WORK_REST,ACTIVITY_COOLDOWN_TICKS+1}, {WORK_REST,UINT32_MAX}
        };
        for (size_t n = 0; n < sizeof faults/sizeof *faults; ++n) refuse(data,size,home+faults[n].at,faults[n].value);
        // The conversation has only so many lines.
        refuse(data,size,LINES+4*i,(uint32_t)newcomer_lines(homes[i].who)+1);
        refuse(data,size,LINES+4*i,(uint32_t)LINES_DONE-1);
        refuse(data,size,LINES+4*i,INT32_MAX);
        refuse(data,size,LINES+4*i,(uint32_t)INT32_MIN);
        // Only a City with signed land can claim that a house is really at (-1,-1).
        refuse(data,size,CORNERS,1u << i);
        memcpy(changed,data,size);
        memset(changed+home,0xff,8);
        put32(changed+home+FACING,0);
        put32(changed+CORNERS,1u << i);
        sign(changed,size);
        CHECK(!day_decode(&(FirstDay){0},changed,size));
    }
    memcpy(changed,data,size); // Two houses can't share a tile.
    memcpy(changed+FIRST_HOME+HOME_BYTES,data+FIRST_HOME,8);
    sign(changed,size);
    CHECK(!day_decode(&(FirstDay){0},changed,size));
    for (int bit = NEW_HOMES; bit < 32; ++bit) refuse(data,size,CORNERS,1u << bit);
    for (int bit = 0; bit < 32; ++bit) refuse(data,size,BBEE_CORNERS,1u << bit); // None of those homes is here.
    CHECK(!day_decode(&(FirstDay){0},data,size-1) && !day_decode(&(FirstDay){0},data,size-4));
    static const char wrong[] = "DEG";
    for (int i = 0; i < 3; ++i) { // Another name with this size.
        memcpy(changed,data,size);
        changed[3] = (uint8_t)wrong[i];
        sign(changed,size);
        CHECK(!day_decode(&(FirstDay){0},changed,size));
    }
    CHECK(day_decode(&(FirstDay){0},data,size));

    // An extension with nothing to say must stay in the older format.
    FirstDay old = households_town(), back;
    uint8_t before[DAY_SAVE_BYTES] = {0};
    CHECK(day_encode(&old,before) == BBEE_SIZE && !memcmp(before,"BBEE",4) && day_decode(&(FirstDay){0},before,BBEE_SIZE));
    memset(changed,0,size);
    memcpy(changed,before,FIRST_HOME);
    changed[3] = 'F';
    empty_homes(changed+FIRST_HOME);
    sign(changed,size);
    CHECK(!day_decode(&(FirstDay){0},changed,size));
    // One remembered conversation is reason enough, even with nobody moving in.
    for (int line = LINES_DONE; line <= BILL_LINES; ++line) {
        if (!line) continue;
        put32(changed+LINES,(uint32_t)line);
        sign(changed,size);
        CHECK(day_decode(&back,changed,size) && back.newcomer_line[0] == line && !back.newcomer_line[1]);
        FirstDay now = old;
        now.newcomer_line[0] = line;
        CHECK(day_encode(&now,data) == size && !memcmp(data,changed,size) && same(&back,&now));
    }
    refuse(changed,size,LINES+4,1); // Squilliam has no tower to talk at.
    refuse(changed,size,LINES+4,UINT32_MAX);

    // Older files know neither the two residents nor their lots.
    for (int i = 0; i < NEW_HOMES; ++i) {
        refuse(before,BBEE_SIZE,CLASS_MEMBERS,1u << homes[i].who);
        refuse(before,BBEE_SIZE,LAGOON_VISITOR,(uint32_t)homes[i].who);
        refuse(before,BBEE_SIZE,SECOND_REQUEST,(uint32_t)homes[i].who);
        refuse(before,BBEE_SIZE,BUILDER,(uint32_t)homes[i].lot+1);
        refuse(before,BBEE_SIZE,BUILDER,(uint32_t)-(homes[i].lot+1));
    }
    for (int builder = SQUILLIAM_LOT+2; builder <= LOT_COUNT+1; ++builder)
        refuse(before,BBEE_SIZE,BUILDER,(uint32_t)builder); // Nor any lot that came later.
}

/* ---- City files ---------------------------------------------------------- */

static FirstDay day;
static Town town;
static City *city;
static uint8_t saved[LIMIT];
static size_t size, story; // The whole file and the Story image inside it.

static size_t read_file(uint8_t *data)
{
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t n = fread(data,1,LIMIT,f);
    CHECK(n && feof(f) && !ferror(f) && !fclose(f));
    return n;
}

static void write_file(const uint8_t *data, size_t n)
{
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,n,f) == n && !fclose(f));
}

static void land(int x, int y)
{
    CityQuote quote;
    CHECK(city_quote(city,(Cell){x,y},&quote) && city_purchase(city,quote));
}

// Take a Story town into the City and buy the land around (-1,-1).
static void settle(FirstDay start)
{
    day = start;
    day.kitchen.coins = 10000000;
    CHECK(day_save_slot(&day,path,true) && city_slot_load(&city,path,15));
    CHECK(city_attach(city,&day) && day_town(&day,&town));
    land(-1,0);
    land(-1,-1);
    land(0,-1);
    for (int y = -1; y < 1; ++y)
        for (int x = -1; x < 1; ++x) {
            if (!city_obstacle(city,(Cell){x,y})) continue;
            CHECK(city_clear(city,(Cell){x,y},0));
            day.outer_cleared = true;
        }
}

static void leave(void)
{
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
}

static void resume(const char *magic, const char *inside)
{
    uint8_t image[DAY_SAVE_BYTES], again[LIMIT];
    FirstDay before = day, summary;
    story = day_encode(&day,image);
    CHECK(story && city_slot_save(city,path));
    size = read_file(saved);
    CHECK(!memcmp(saved,magic,4) && !memcmp(image,inside,4));
    CHECK(get32(saved+4) == story && !memcmp(saved+HEADER,image,story));
    if (magic[3] > '2') CHECK(get64(saved+HEADER+story) == day_seam_word(&day));
    CHECK(city_slot_summary(&summary,path) && day_population(&summary) == day_population(&day));
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
    CHECK(city_validate_layout(city,&town) && same(&before,&day));
    CHECK(city_slot_save(city,path) && read_file(again) == size && !memcmp(again,saved,size));
}

static void reject(uint8_t *bad)
{
    sign(bad+HEADER,story);
    sign(bad,size);
    write_file(bad,size);
    City *before = city;
    FirstDay summary = {.name="keep"};
    CHECK(!city_slot_summary(&summary,path) && !strcmp(summary.name,"keep"));
    CHECK(!city_slot_load(&city,path,0) && city == before && city_story(city) == &day);
    CHECK(!city_slot_save(city,path));
    write_file(saved,size);
}

static void reject_word(size_t at, uint32_t value)
{
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    CHECK(get32(bad+at) != value);
    put32(bad+at,value);
    reject(bad);
}

static void turn(int lot, Cell at, int facing)
{
    CHECK(day_move_facing(&day,&town,day_lot_index(&day,lot),at,facing) && city_sync_story(city,&town));
    CHECK(city_at(city,at) == (CityId)(256+lot) && day_lot_facing(&day,lot) == facing);
}

// Build, finish and turn each house exactly at (-1,-1), which otherwise
// means that a building is not in town.
static void corner(void)
{
    const Cell at = {-1,-1};
    const size_t corners = HEADER+CORNERS;
    FirstDay start = judys_town();
    find_peace(&start);
    settle(start);
    resume("BBC2","BBD7"); // Nothing new yet.
    // The conversation alone changes the Story image and nothing behind it.
    for (int line = 1; line <= BILL_LINES; ++line) {
        day.newcomer_line[0] = line;
        resume("BBC2","BBEF");
        reject_word(HEADER+LINES,BILL_LINES+1);
        reject_word(HEADER+LINES+4,1);
    }
    day.newcomer_line[0] = LINES_DONE;
    resume("BBC2","BBEF");
    for (int i = 0; i < NEW_HOMES; ++i) {
        int lot = homes[i].lot;
        CHECK(city_begin_build(city,&day,&town,(Object){homes[i].kind,-1,-1},3) && city_sync_story(city,&town));
        CHECK(day.seam_lots == UINT64_C(1) << lot && day_placed(&day,lot) && !day_seam_word(&day));
        CHECK(day_send_builder(&day,lot));
        resume("BBC3","BBEF");
        CHECK(day.builder == -(lot+1) && get32(saved+corners) == 1u << i);
        day.builder = lot+1;
        resume("BBC3","BBEF");
        CHECK(day.builder == lot+1 && day.construction[lot] == build_ticks(lot) && !day_present(&day,homes[i].who));
        CHECK(day_build_step(&day,build_ticks(lot)) == UINT64_C(1) << lot && !day.builder);
        for (int facing = 0; facing < 4; ++facing) {
            turn(lot,at,facing);
            resume("BBC3","BBEF");
            CHECK(day.seam_lots == UINT64_C(1) << lot && day_present(&day,homes[i].who));
            CHECK(get32(saved+corners) == 1u << i && !get64(saved+HEADER+story) && !get32(saved+HEADER+BBEE_CORNERS));
        }
        // No other save path may keep or accept that claim.
        CHECK(!day_save(&day,path) && !day_load(&(FirstDay){0},path));
        CHECK(!day_decode(&(FirstDay){0},saved+HEADER,story));
        reject_word(corners,0);
        for (int bit = 0; bit < 32; ++bit) {
            if (bit != i) reject_word(corners,1u << i | 1u << bit);
            reject_word(HEADER+BBEE_CORNERS,1u << bit); // Frank, Martha and Tommy don't live here.
        }
        for (int bit = 0; bit < 64; ++bit) // Neither older lots nor pots 7-12 stand there.
            reject_word(HEADER+story+(size_t)bit/32*4,1u << bit%32);
        reject_word(28,0); // The signed parcels are gone.
        if (i) {
            uint8_t bad[LIMIT];
            memcpy(bad,saved,size);
            memset(bad+HEADER+FIRST_HOME,0xff,8); // Bill's house on top.
            put32(bad+corners,3);
            reject(bad);
        }
        turn(lot,(Cell){6+4*i,33},i);
        resume("BBC3","BBEF");
        CHECK(!day.seam_lots && !get32(saved+corners));
    }
    leave();
}

static void add_homes(size_t count)
{
    for (int y = 2*TOWN_SIZE-2; y >= TOWN_SIZE && city_home_count(city) < count; --y)
        for (int x = TOWN_SIZE-2; x >= 0 && city_home_count(city) < count; --x)
            if (city_house_buy(city,&town,(Cell){x,y},1)) city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    CHECK(city_occupied_homes(city) == count);
}

static void serve(int meals)
{
    CivilianWish *wish = &city->homes[0].wish;
    wish->served = meals;
    wish->offer = (uint64_t)meals+1;
    wish->previous = wish->fallback;
}

static void add_pots(int count)
{
    while (day_slots(&day,POTS) < count) {
        int n = day_slots(&day,POTS);
        Object pot = {FLOWER_POT,20+n%12,32+n/12};
        CHECK(city_begin_build(city,&day,&town,pot,n%2) && city_sync_story(city,&town));
    }
}

/* The bytes that the game wrote before these two houses existed. Every file
 * ends with a checksum over all of it, so comparing that is enough. The
 * household test pins older formats in the same way. */
static const struct { char magic[5]; size_t size; uint32_t sum; } originals[] = {
    {"BBD5",993,0x1d3ed2fd},
    {"BBEE",6791,0x72dd5720},
    {"BBEE",6791,0x3ad9e131},
    {"BBC2",7110,0x8e7e240c},
    {"BBC3",7126,0x0cb5ea84},
    {"BBCI",24917,0x6ef84947},
    {"BBCN",25161,0xe8a4c6df}
};
static size_t compared;

static void original(const uint8_t *data, size_t n)
{
    CHECK(compared < sizeof originals/sizeof *originals);
    CHECK(!memcmp(data,originals[compared].magic,4) && n == originals[compared].size);
    CHECK(get32(data+n-4) == originals[compared].sum);
    ++compared;
}

static void original_story(const FirstDay *d)
{
    uint8_t data[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    size_t n = day_encode(d,data);
    FirstDay back;
    CHECK(n && day_decode(&back,data,n) && day_encode(&back,again) == n && !memcmp(data,again,n));
    original(data,n);
}

static void original_city(void)
{
    CHECK(city_slot_save(city,path));
    size = read_file(saved);
    original(saved,size);
}

// Use the fields whose memory lies next to the new residents and lots.
static void old_towns(void)
{
    FirstDay d = neighbors_town();
    Town t;
    original_story(&d);
    d = households_town();
    original_story(&d);
    CHECK(day_town(&d,&t) && day_move_facing(&d,&t,day_lot_index(&d,TOMMY_LOT),(Cell){28,29},3));
    CHECK(day_move_facing(&d,&t,day_lot_index(&d,MARTHA_LOT),(Cell){24,29},2));
    CHECK(day_work_start(&d,TOMMY) && day_work_enter(&d,TOMMY) && day_work_start(&d,MARTHA));
    CHECK(day_school_start(&d,FIELD_TRIP,1<<JUDY | 1<<FRANK));
    d.work_done[TOMMY] = 9;
    d.work_done[SANDY] = 1;
    d.household_rent[TOMMY-FRANK] = 77;
    d.fishing_done = 3;
    for (int i = COOLDOWN_SPAR; i < COOLDOWN_FIELDS_SPONGEBOB; ++i) d.cooldown[i] = 100+i-COOLDOWN_SPAR;
    d.wish_age[TOMMY] = 12;
    d.visits[PEARL] = -3;
    original_story(&d);

    settle(d);
    original_city();
    turn(TOMMY_LOT,(Cell){-1,-1},2);
    original_city();
    turn(TOMMY_LOT,(Cell){28,29},1);
    for (int y = 4; y < 8; ++y)
        for (int x = 0; x < 4; ++x) land(x,y);
    add_homes(115);
    serve(1100); // Enough for all of the pots.
    add_pots(12);
    turn(pot_lot(6),(Cell){-1,-1},1); // The first pot after the new lots.
    original_city();
    turn(pot_lot(6),(Cell){26,32},0);
    add_pots(24);
    CHECK(day_start(&day,job_slot(POTS,6),SEA_FLOWER) && day_start(&day,job_slot(POTS,23),CUP_CORAL));
    original_city();
}

static void build_home(int i)
{
    for (int y = 2; y < TOWN_SIZE; ++y) // Leave the corner at (-1,-1) free.
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object site = {homes[i].kind,x,y};
            if (city_check_story(city,&town,site,-1,i) != PLACE_OK) continue;
            CHECK(city_begin_build(city,&day,&town,site,i) && city_sync_story(city,&town));
            return;
        }
    CHECK(!"No room for another home");
}

static void old_files(void)
{
    old_towns();
    CHECK(compared == sizeof originals/sizeof *originals);

    // The two houses change the Story image of that town and nothing behind it.
    uint8_t before[LIMIT];
    const size_t old = HEADER+BBEE_SIZE, tail = size-old-4;
    char magic[5] = {0};
    memcpy(magic,saved,4);
    memcpy(before,saved,size);
    resume(magic,"BBEE");
    find_peace(&day);
    for (int i = 0; i < NEW_HOMES; ++i) {
        build_home(i);
        resume(magic,"BBEF");
        CHECK(size == HEADER+BBEF_SIZE+tail+4 && !memcmp(saved+HEADER+story,before+old,tail));
        CHECK(day_build_step(&day,build_ticks(homes[i].lot)) == UINT64_C(1) << homes[i].lot);
        day.newcomer_line[i] = LINES_DONE;
        resume(magic,"BBEF");
        CHECK(!memcmp(saved+HEADER+story,before+old,tail) && day_lot_facing(&day,homes[i].lot) == i);
    }
    // All of the paid pots kept their place, their facing and their number.
    for (int i = 0; i < 24; ++i) {
        int lot = pot_lot(i);
        CHECK(day_lot_facing(&day,lot) == (i == 6 ? 0 : i%2) && city_at(city,day.lots[lot]) == (CityId)(256+lot));
    }
    // A pot, one of the older homes and one of the new ones each keep their own mark at (-1,-1).
    const Cell at = {-1,-1};
    turn(pot_lot(6),at,1);
    resume(magic,"BBEF");
    CHECK(day_seam_word(&day) == UINT64_C(1) << SEAM_LOTS && !get32(saved+HEADER+CORNERS) && !get32(saved+HEADER+BBEE_CORNERS));
    for (int i = 0; i < NEW_HOMES; ++i) reject_word(HEADER+CORNERS,1u << i);
    turn(pot_lot(6),(Cell){26,32},0);
    turn(TOMMY_LOT,at,2);
    resume(magic,"BBEF");
    CHECK(!day_seam_word(&day) && !get32(saved+HEADER+CORNERS) && get32(saved+HEADER+BBEE_CORNERS) == 4);
    for (int i = 0; i < NEW_HOMES; ++i) reject_word(HEADER+CORNERS,1u << i);
    turn(TOMMY_LOT,(Cell){28,29},1);
    turn(SQUILLIAM_LOT,at,3);
    resume(magic,"BBEF");
    CHECK(!day_seam_word(&day) && get32(saved+HEADER+CORNERS) == 2 && !get32(saved+HEADER+BBEE_CORNERS));
    leave();
}

// Builder targets and branch sites are numbered from the lot count, which
// has moved. Stop a house and a second grill halfway and load both.
static void sites(void)
{
    FirstDay start = households_town();
    find_peace(&start);
    settle(start);
    land(3,4);
    add_homes(5);
    serve(20);
    build_home(1);
    CityId grill = 0;
    for (int y = 0; y < TOWN_SIZE && !grill; ++y)
        for (int x = 0; x < TOWN_SIZE && !grill; ++x)
            if (city_branch_check(city,&town,GRILL,(Cell){x,y},0,0) == PLACE_OK)
                grill = city_branch_buy(city,&town,GRILL,2,(Cell){x,y},0);
    CHECK(grill && !city_work_slots(city,&day)); // Both workers are busy.
    CHECK(day_build_step(&day,100) == 0 && !city_branches_step(city,100,false));
    CHECK(city_send_builder(city,grill));
    resume("BBC7","BBEF");
    CHECK(day.builder == -branch_target(GRILL,2) && city_location(city,grill)->construction == SECOND_GRILL_BUILD-100);
    CHECK(day.construction[SQUILLIAM_LOT] == build_ticks(SQUILLIAM_LOT)-100 && branch_sites_any(day.branch_sites));
    day.builder = 0;
    CHECK(day_send_builder(&day,SQUILLIAM_LOT));
    resume("BBC7","BBEF");
    CHECK(day.builder == -(SQUILLIAM_LOT+1) && !day_present(&day,SQUILLIAM));
    CHECK(day_build_step(&day,build_ticks(SQUILLIAM_LOT)) == UINT64_C(1) << SQUILLIAM_LOT);
    CHECK(city_branches_step(city,SECOND_GRILL_BUILD,false) && !branch_sites_any(day.branch_sites));
    resume("BBC7","BBEF");
    CHECK(day_present(&day,SQUILLIAM) && !day.builder && city_work_slots(city,&day) == 2);
    leave();
}

/* ---- the Sandbox --------------------------------------------------------- */

// The tower was a Sandbox building long before it was Squilliam's home. The
// first number of a line is the building as every saved layout knows it.
static void sandbox(void)
{
    char layout[2048], again[2048] = {0}, row[TOWN_SIZE+2];
    int n = snprintf(layout,sizeof layout,"BBTOWN 4\nobjects 3\n7 10 12 0 3\n7 20 12 0 0\n1 14 12 0 0\n");
    memset(row,'.',TOWN_SIZE);
    row[TOWN_SIZE] = '\n';
    row[TOWN_SIZE+1] = 0;
    for (int y = 0; y < TOWN_SIZE; ++y) n += snprintf(layout+n,sizeof layout-(size_t)n,"%s",row);
    n += snprintf(layout+n,sizeof layout-(size_t)n,"end\n");
    write_file((const uint8_t *)layout,(size_t)n);
    Town t;
    CHECK(town_load(&t,footprints,path) && t.count == 3);
    for (int i = 0; i < 2; ++i) CHECK(t.objects[i].kind == TOWER_HOME && t.objects[i].x == 10+10*i && t.objects[i].y == 12);
    CHECK(t.flipped[0] == 3 && !t.flipped[1] && town_save(&t,path));
    FILE *f = fopen(path,"rb");
    CHECK(f && fread(again,1,sizeof again,f) == (size_t)n && !fclose(f) && !memcmp(layout,again,(size_t)n));
    CHECK(!remove(path));

    // It can still be placed there as often as you like. Bill's house can't, like those of the other fish.
    CHECK(catalog_placeable(TOWER_HOME) && !catalog_placeable(BILL_HOME) && !catalog_placeable(TOMMY_HOME));
    int offers = 0;
    for (int tab = 0; tab < TAB_COUNT; ++tab)
        for (int slot = 0; slot < TAB_SIZE; ++slot) {
            CHECK(catalog_item(tab,slot) != BILL_HOME);
            offers += catalog_item(tab,slot) == TOWER_HOME;
        }
    CHECK(offers == 1 && town_place_facing(&t,footprints,(Object){TOWER_HOME,24,24},-1,2) && t.count == 4);
}

/* ---- screens ------------------------------------------------------------- */

static Game game;
static Art art;

static Action button_at(int x, int y, ActionType type)
{
    game.pointer = (Vector2){x,y};
    Action hit = menus(&game,&art,false);
    if (hit.type != type)
        fprintf(stderr,"At (%d, %d), panel %d: expected action %d, got %d (%d)\n",
                x,y,game.panel,type,hit.type,hit.value);
    CHECK(hit.type == type);
    return hit;
}

static void press(int x, int y, ActionType type)
{
    editor_action(&game,button_at(x,y,type));
}

static void act(ActionType type, int value)
{
    editor_action(&game,(Action){type,value});
}

static void play(FirstDay d)
{
    CHECK(day_valid(&d));
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 3033;
    game.day = d;
    game.talk_past = talk_past(&game.day);
    CHECK(day_town(&game.day,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
}

// What the game loop asks after every frame.
static void frame(void)
{
    story_milestone(&game,story_stage(&game.day));
}

static void next_scene(void)
{
    frame();
    CHECK(game.panel == NO_PANEL && game.talk_pause == TALK_PAUSE);
    story_talk_step(&game,TALK_PAUSE);
    frame();
}

// Leave the game and start it again.
static void restart(void)
{
    FirstDay d = game.day;
    reload(&d);
    play(d);
    CHECK(game.panel == NO_PANEL);
    frame();
}

static bool talking(int i, int line)
{
    return game.panel == TALK_PANEL && game.talk_scene == TALK_BILL+i && game.talk_index == line-1 &&
           game.day.newcomer_line[i] == line;
}

// Read a conversation to its end and close the game at every line.
static void listen(int i)
{
    int count = newcomer_lines(homes[i].who);
    for (int line = 1; line <= count; ++line) {
        CHECK(talking(i,line));
        FirstDay before = game.day;
        restart();
        CHECK(talking(i,line) && same(&before,&game.day));
        press(1090,554,ACT_TALK_NEXT);
        CHECK(game.dirty);
    }
    CHECK(game.panel == NO_PANEL && game.day.newcomer_line[i] == LINES_DONE);
}

// Nobody has anything to add, neither now nor after another start.
static void quiet(void)
{
    for (int i = 0; i < 3; ++i) {
        frame();
        CHECK(game.panel == NO_PANEL && !game.pending_talk);
        restart();
        CHECK(game.panel == NO_PANEL);
    }
}

// The nine homes lie in three rows, roughly as they become available.
static Action card_at(int n, bool button, ActionType type)
{
    return button_at(139+341*(n%3)+(button ? 207 : 55),188+146*(n/3)+(button ? 113 : 60),type);
}

static void open_homes(void)
{
    act(ACT_BUILD,0);
    press(575,148,ACT_BUILD_PAGE);
    press(400,650,ACT_BUILD_PAGE);
    CHECK(game.panel == BUILD_PANEL && game.build_page == HOMES_PAGE);
}

static void move_in(int i)
{
    static const int cards[NEW_HOMES] = {0,8};
    FirstDay *d = &game.day;
    int who = homes[i].who, lot = homes[i].lot, kind = homes[i].kind, xp = d->kitchen.xp;
    CHECK(!strcmp(card_hint(&game,lot,false),homes[i].locked));
    CHECK(!strcmp(card_hint(&game,lot,true),TextFormat("Welcome %s   +%d XP",homes[i].name,homes[i].xp)));
    d->kitchen.coins = homes[i].price-1;
    open_homes();
    card_at(cards[i],true,ACT_BLOCK);
    ++d->kitchen.coins;
    CHECK(card_at(cards[i],false,ACT_LOT).value == lot);
    editor_action(&game,card_at(cards[i],true,ACT_LOT));
    CHECK(game.panel == NO_PANEL && game.tool == PLACE && game.preview.kind == kind);
    CHECK(placement_needs_work(&game) && construction_site(&game,kind) < 0);
    game.preview = (Object){kind,8+4*i,33};
    game.pinned = true;
    act(ACT_CONFIRM,0);
    CHECK(!d->kitchen.coins && d->construction[lot] == homes[i].seconds*SIM_HZ);
    CHECK(construction_site(&game,kind) == lot && !day_present(d,who));

    int index = day_lot_index(d,lot);
    story_click(&game,index);
    CHECK(game.panel == CONSTRUCTION_PANEL && game.construction_lot == lot);
    game.cue = CUE_NONE;
    story_build_step(&game,build_ticks(lot));
    CHECK(day_present(d,who) && resident_available(&game,who));
    CHECK(!strcmp(game.message,TextFormat("%s moved in!",homes[i].name)));
    CHECK(!game.arrivals && game.cue == CUE_READY && game.speech == SPEECH_NONE); // No film, no voice.
    CHECK(d->kitchen.xp == xp+homes[i].xp && resident_box(&game,who).height > 80);
    if (i) listen(i); // He starts gloating at once.
    quiet();

    // Rent waits at the front door.
    story_click(&game,index);
    CHECK(!d->kitchen.coins && !strncmp(game.message,catalog[kind].name,strlen(catalog[kind].name)));
    CHECK(strstr(game.message,"rent ready in"));
    d->household_rent[who-FRANK] = 1;
    CHECK(day_rent_step(d,1));
    FirstDay paid = *d;
    CHECK(day_take_rent(&paid,who));
    story_click(&game,index);
    CHECK(d->kitchen.coins == paid.kitchen.coins && d->kitchen.xp == paid.kitchen.xp && day_valid(d));
    CHECK(d->kitchen.coins >= homes[i].rent.coins && !strncmp(game.message,"Rent collected!",15));

    open_homes();
    CHECK(card_at(cards[i],false,ACT_MOVE).value == index); // One of each: now it only moves.
    act(ACT_CLOSE,0);
    // Moving the house doesn't bring the conversation back.
    CHECK(day_move_facing(d,&game.town,index,(Cell){20+4*i,31},2) && story_layout_changed(&game,kind));
    quiet();
}

static void arrive(void)
{
    // Closed cards until the Bakery opens. Then Bill comes by, once the lessons are over.
    FirstDay start = opening_town();
    Town t;
    CHECK(day_town(&start,&t) && day_begin_build(&start,&t,(Object){BAKERY,20,9},0));
    play(start);
    frame();
    CHECK(game.panel == NO_PANEL);
    open_homes();
    card_at(0,true,ACT_BLOCK);
    card_at(8,true,ACT_BLOCK);
    act(ACT_CLOSE,0);
    story_build_step(&game,build_ticks(BAKERY_LOT));
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_BAKERY && !game.day.newcomer_line[0]);
    while (game.talk_scene != TALK_BILL) {
        CHECK(game.panel == TALK_PANEL);
        act(ACT_TALK_SKIP,0);
        next_scene();
    }
    Vector2 view = game.camera.center;
    CHECK(talking(0,1) && game.camera.center.x == view.x && game.camera.center.y == view.y);
    listen(0);
    quiet();
    CHECK(!day_placed(&game.day,BILL_LOT)); // Only now you decide about his house.
    move_in(0);

    start = neighbors_town();
    find_peace(&start);
    start.newcomer_line[0] = LINES_DONE;
    play(start);
    move_in(1);
}

// Skipping counts as an answer. An open panel, a tool in hand or a meal in
// the air come first, and so does Pearl.
static void manners(void)
{
    static const ActionType ways[] = {ACT_TALK_SKIP,ACT_CLOSE};
    FirstDay both = settled(judys_town());
    for (int i = 0; i < NEW_HOMES; ++i)
        for (int way = 0; way < 2; ++way)
            for (int line = 1; line <= newcomer_lines(homes[i].who); ++line) {
                FirstDay start = both; // Bill talks even if his house is already standing.
                start.newcomer_line[i] = way ? line : 0;
                play(start);
                frame();
                for (int n = way ? line : 1; n < line; ++n) press(1090,554,ACT_TALK_NEXT);
                CHECK(talking(i,line));
                act(ways[way],0);
                CHECK(game.panel == NO_PANEL && game.dirty && game.day.newcomer_line[i] == LINES_DONE);
                quiet();
            }

    both.newcomer_line[0] = both.newcomer_line[1] = 0;
    play(both);
    act(ACT_BUILD,0);
    frame();
    CHECK(game.panel == BUILD_PANEL && !game.day.newcomer_line[0]);
    act(ACT_CLOSE,0);
    game.tool = PLACE;
    frame();
    CHECK(game.panel == NO_PANEL);
    game.tool = BROWSE;
    game.drag_food = BURGER;
    frame();
    CHECK(game.panel == NO_PANEL && !game.day.newcomer_line[0]);
    game.drag_food = -1;
    Vector2 view = game.camera.center;
    frame();
    CHECK(talking(0,1) && game.camera.center.x == view.x && game.camera.center.y == view.y);
    act(ACT_TALK_SKIP,0);
    next_scene();
    // Squilliam speaks at his tower.
    CHECK(talking(1,1) && (game.camera.center.x != view.x || game.camera.center.y != view.y));

    // Pearl has already packed her things, so she goes first.
    both = settled(grown_town());
    both.newcomer_line[0] = both.newcomer_line[1] = 0;
    both.pearl_line = 1;
    both.police_welcome = 0; // The officers have already introduced themselves.
    play(both);
    frame();
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_PEARL && !game.day.newcomer_line[0]);
    act(ACT_TALK_SKIP,0);
    next_scene();
    listen(0);
    next_scene();
    listen(1);
    quiet();
}

// The lists that grew: the homes, the names in the Level panel and the pupils.
static void lists(void)
{
    static const int cards[] = {BILL_LOT,SANDY_LOT,JUDY_LOT, HARRY_LOT,ANCHOR_LOT,FRANK_LOT,
                                MARTHA_LOT,TOMMY_LOT,SQUILLIAM_LOT};
    play(settled(households_town()));
    FirstDay *d = &game.day;
    CHECK(day_population(d) == 22);
    open_homes();
    for (int n = 0; n < 9; ++n) CHECK(card_at(n,false,ACT_MOVE).value == day_lot_index(d,cards[n]));
    game.panel = LEVEL_PANEL;
    for (int who = 0; who < KEVIN; ++who) { // Kevin and Reg have a page of their own.
        int x = 208+150*(who%5), y = 269+28*(who/5);
        Action hit = button_at(x,y,is_bot(who) ? ACT_BLOCK : ACT_FOLLOW);
        if (!is_bot(who)) CHECK(hit.value == who);
    }
    press(208+150*(SQUILLIAM%5),269+28*(SQUILLIAM/5),ACT_FOLLOW);
    CHECK(game.panel == NO_PANEL && game.following == SQUILLIAM+1);

    static const int pupils[] = {DAVE,PATRICK,JUDY,HARRY,SANDY, SPONGEBOB,SQUIDWARD,LARRY,FRANK,MARTHA,
                                 TOMMY,BILL,SQUILLIAM};
    story_deselect(&game);
    act(ACT_SCHOOL_PANEL,FIELD_TRIP);
    CHECK(game.panel == SCHOOL_PANEL);
    for (int i = 0; i < 13; ++i)
        CHECK(button_at(661+98*(i%5),243+58*(i/5),ACT_CLASS_GUEST).value == pupils[i]);
    static const int seats[] = {6,11,12};
    for (int i = 0; i < 3; ++i) press(661+98*(seats[i]%5),243+58*(seats[i]/5),ACT_CLASS_GUEST);
    button_at(661,243,ACT_BLOCK); // Three seats.
    act(ACT_CLASS_START,FIELD_TRIP);
    CHECK(d->school.kind == FIELD_TRIP && (d->school.members >> BILL) & 1 && (d->school.members >> SQUILLIAM) & 1);

    // "Full house" sends you to Bill first. Squilliam has to be earned: with
    // his tower and the Police Station missing, it asks for the officers.
    play(settled(households_town()));
    d = &game.day;
    d->stamps = 0;
    d->lots[PUFF_LOT] = d->lots[GYM_LOT] = d->lots[JAIL_LOT] = (Cell){-1,-1};
    d->lots[SQUILLIAM_LOT] = d->lots[POLICE_LOT] = (Cell){-1,-1};
    CHECK(day_population(d) == FULL_TOWN-1);
    for (int bill = 1; bill >= 0; --bill) {
        if (!bill) d->lots[BILL_LOT] = (Cell){-1,-1};
        game.panel = PASSPORT_PANEL;
        game.passport_level = PASSPORT_LAST;
        press(1010,566,ACT_BUILD);
        CHECK(game.panel == BUILD_PANEL && (game.build_page == HOMES_PAGE) == !bill);
    }
}

/* ---- on the street ------------------------------------------------------- */

static void start_job(int who, const char *message)
{
    act(ACT_RESIDENT,who);
    CHECK(game.activity_open && game.focus_who == who);
    act(ACT_WORK_PANEL,who);
    CHECK(game.panel == WORK_PANEL && game.worker == who);
    press(640,536,ACT_WORK_START);
    CHECK(game.panel == NO_PANEL && !strcmp(game.message,message));
}

// Bill eats behind the door of the Krusty Krab and comes out there again,
// whichever way the restaurant is turned. Mr. Krabs may count his money meanwhile.
static void lunch(int facing, bool alone)
{
    FirstDay *d = &game.day;
    int done = d->work_done[BILL];
    Walker *w = &game.walkers[BILL];
    CHECK(game.town.objects[0].kind == KRUSTY_KRAB);
    bool moved = false;
    for (int y = 14; y < 28 && !moved; ++y)
        for (int x = 14; x < 20 && !moved; ++x)
            moved = day_move_facing(d,&game.town,0,(Cell){x,y},facing);
    CHECK(moved);
    walk_layout_changed(&game,KRUSTY_KRAB);
    Object krab = game.town.objects[0];
    Vector2 door = building_door(krab,facing);
    start_job(BILL,"Bill is heading to the Krusty Krab for lunch.");
    CHECK(d->work[BILL].phase == WORK_GOING && (alone || day_work_start(d,KRABS)));
    for (int t = 0; t < TRIP_LIMIT && !(w->at_work && (alone || game.walkers[KRABS].at_work)); ++t) walk_step(&game,1);
    CHECK(w->at_work && day_away(d,BILL) && !resident_available(&game,BILL) && game.speech == SPEECH_NONE);
    CHECK(w->position.x == door.x && w->position.y == door.y && w->venue == -1);
    CHECK(day_production_step(d,300*SIM_HZ,false) && d->work[BILL].phase == WORK_READY);
    d->kitchen.coins = 0;
    act(ACT_WORK_CLAIM,BILL);
    CHECK(d->work_done[BILL] == done+1 && d->kitchen.coins >= 11);
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && (!alone || street_at_door_facing(w->cell,krab,facing)));
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,BILL) && town_at(&game.town,footprints,w->cell) < 0 && day_valid(d));
    if (!alone) CHECK(day_work_claim(d,KRABS,NULL));
    walk_step(&game,4*DOOR_TICKS); // Clear the step for the next round.
    d->cooldown[BILL] = d->cooldown[KRABS] = 0;
}

// Both still go home for their rent, through whichever side their door is on.
static void go_home(int i, int facing)
{
    FirstDay *d = &game.day;
    int who = homes[i].who, index = day_lot_index(d,homes[i].lot);
    Walker *w = &game.walkers[who];
    CHECK(day_move_facing(d,&game.town,index,(Cell){20+4*i,29},facing));
    walk_layout_changed(&game,homes[i].kind);
    Vector2 door = building_door(game.town.objects[index],facing);
    d->household_rent[who-FRANK] = 1;
    CHECK(day_rent_step(d,1) && d->visits[who] == -1);
    for (int t = 0; t < TRIP_LIMIT && d->visits[who] <= 0; ++t) walk_step(&game,1);
    CHECK(d->visits[who] > 0 && w->position.x == door.x && w->position.y == door.y);
    for (int t = 0; t < VISIT_TICKS && d->visits[who]; ++t) {
        day_step(d,1);
        walk_step(&game,1);
    }
    walk_step(&game,2*DOOR_TICKS);
    CHECK(resident_available(&game,who) && town_at(&game.town,footprints,w->cell) < 0);
    CHECK(day_take_rent(d,who) && day_valid(d));
}

// Squilliam never goes indoors for his job. After eight seconds of walking he
// finishes his step and spends two more in front of the mirror.
static void stroll(void)
{
    FirstDay *d = &game.day;
    Walker *w = &game.walkers[SQUILLIAM];
    start_job(SQUILLIAM,"Squilliam is taking a stroll to groom his unibrow.");
    CHECK(d->work[SQUILLIAM].phase == WORK_OUTSIDE && resident_available(&game,SQUILLIAM));
    int looks = 0, moving = 0, still = 0;
    for (int t = 0; t < 300*SIM_HZ-1; ++t) {
        int rest = w->rest;
        Vector2 at = w->position;
        walk_step(&game,1);
        CHECK(!w->at_work && w->phase == STROLL && !day_away(d,SQUILLIAM));
        bool moved = w->position.x != at.x || w->position.y != at.y;
        moving += moved;
        if (rest) {
            CHECK(!moved && w->position.x == w->cell.x && w->position.y == w->cell.y);
            ++still;
        }
        looks += !rest && w->rest == GROOM_TICKS-1;
        CHECK(!day_production_step(d,1,false));
        if (t == 100*SIM_HZ) { // A new start in the middle of it.
            restart();
            d = &game.day;
        }
    }
    CHECK(looks >= 20 && looks <= 30 && still >= (looks-1)*GROOM_TICKS && moving > 200*SIM_HZ);
    CHECK(day_production_step(d,1,false) && d->work[SQUILLIAM].phase == WORK_READY);
    act(ACT_WORK_CLAIM,SQUILLIAM);
    CHECK(d->work_done[SQUILLIAM] == 1 && day_valid(d));
}

static void street(void)
{
    play(settled(judys_town()));
    // He is quicker on his feet than Squidward, naturally.
    for (int t = 0; t < 60*SIM_HZ && !(game.walkers[SQUIDWARD].elapsed && game.walkers[SQUILLIAM].elapsed); ++t)
        walk_step(&game,1);
    CHECK(game.walkers[SQUILLIAM].elapsed && game.walkers[SQUILLIAM].duration < game.walkers[SQUIDWARD].duration);
    for (int round = 0; round < 8; ++round) lunch(round%4,round < 4);
    for (int i = 0; i < NEW_HOMES; ++i)
        for (int facing = 0; facing < 4; ++facing) go_home(i,facing);
    stroll();
    // Lunch from the tray, then straight back to the stroll.
    FirstDay *d = &game.day;
    for (int i = 0; i < NEW_HOMES; ++i) {
        int who = homes[i].who, other = homes[i].first == TOAST ? BURGER : TOAST;
        d->wishes[who] = (Wish){homes[i].first,0,d->wishes[who].served};
        d->kitchen.stock[BURGER] = d->kitchen.stock[TOAST] = 2;
        CHECK(day_hungry(d,who) && resident_available(&game,who));
        game.drag_food = other;
        story_drop(&game,who);
        CHECK(!game.meals[who].left && !d->wishes[who].served);
        game.drag_food = homes[i].first;
        story_drop(&game,who);
        CHECK(game.meals[who].left && d->wishes[who].served == 1 && d->kitchen.stock[homes[i].first] == 1);
        walk_step(&game,MEAL_TICKS);
        CHECK(!game.meals[who].left && !game.celebration_left[who] && game.speech == SPEECH_NONE && day_valid(d));
    }
}

// Bill greets and stumbles like the other fish. Squilliam is greeted, but
// wouldn't dream of starting it.
static void encounters(void)
{
    play(settled(households_town()));
    game.camera = (TownCamera){project(13,19),ZOOM_HOME};
    for (int who = 0; who < RESIDENT_COUNT; ++who) game.walkers[who].offsite = who < BILL;
    game.walkers[BILL].position = (Vector2){12,19}; // In plain view between the houses.
    game.walkers[SQUILLIAM].position = (Vector2){14,19};
    unsigned hello = 0, stumble = 0, greeted = 0;
    const unsigned both = 1u<<BILL | 1u<<SQUILLIAM;
    for (int t = 0; t < 3600*SIM_HZ; ++t) {
        bool idle = !game.encounters.left;
        encounter_step(&game,1);
        const Encounters *e = &game.encounters;
        if (!idle || !e->left) continue;
        CHECK(((1u<<e->lead | e->audience) & ~both) == 0);
        if (e->kind == STREET_HELLO) hello |= 1u<<e->lead;
        if (e->kind == STREET_HELLO) greeted |= e->audience;
        if (e->kind == STREET_STUMBLE) stumble |= 1u<<e->lead;
    }
    CHECK(hello == 1u<<BILL && stumble == 1u<<BILL && greeted >> SQUILLIAM == 1 && day_valid(&game.day));
    CHECK(good_deed_neighbor(BILL) && good_deed_neighbor(SQUILLIAM));
}

int main(void)
{
    remove(path);
    arrivals();
    FirstDay d = settled(judys_town());
    rent(d);
    jobs(d);
    wish_cycle();
    company(d);
    lines();
    turns(d);
    format(d);
    corner();
    old_files();
    sites();
    sandbox();
    arrive();
    manners();
    lists();
    street();
    encounters();
    return 0;
}
