/* HEX-297: Frank, Martha and Tommy move in after Harry, one house at a time. */
#include "editor.h"
#include "ui/widgets.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/dishes.h"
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

enum { NEW_HOMES = 3, HEADER = 44, LIMIT = DAY_SAVE_BYTES+65536,
       // BBED ends at 6615 without its checksum. Each home adds 14 fields.
       FIRST_HOME = 6615, HOME_BYTES = 56, CORNERS = 6783, BBEE_SIZE = 6791,
       AT_X = 0, AT_Y = 4, FACING = 8, BUILD_LEFT = 12, RENT_LEFT = 16, FOOD = 20, WAIT = 24, SERVED = 28,
       AGE = 32, VISIT = 36, WORK_PHASE = 40, WORK_LEFT = 44, WORK_DONE = 48, WORK_REST = 52,
       BUILDER = 3683, CLASS_MEMBERS = 3899, LAGOON_VISITOR = 5799, SECOND_REQUEST = 6047 };

// Buildings.csv, Units.csv and Tasks.csv. Prices and build times continue Harry's.
static const struct {
    int who, lot, kind, before, level, price, seconds, rent_hours, first;
    Payout rent;
    const char *name, *job, *locked, *errand;
} homes[NEW_HOMES] = {
    {FRANK,FRANK_LOT,FRANK_HOME,HARRY_LOT,8,800,240,6,BURGER,{50,4,0},
     "Frank","Organize receipts","Level 8 + Harry's house","Frank is heading home to organize receipts."},
    {MARTHA,MARTHA_LOT,MARTHA_HOME,FRANK_LOT,9,1000,300,8,BURGER,{60,5,0},
     "Martha","Watch soap operas","Level 9 + Frank's house","Martha is heading home to watch soap operas."},
    {TOMMY,TOMMY_LOT,TOMMY_HOME,MARTHA_LOT,11,1200,300,12,TOAST,{70,6,0},
     "Tommy","Polish monocle","Level 11 + Martha's house","Tommy is heading home to polish the monocle."}
};
static const char path[] = "households-test.town1";

static int rent_time(int i) { return homes[i].rent_hours*3600*SIM_HZ; }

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
    CHECK(d.household_rent[i] == rent_time(i) && day_rent_left(&d,who) == -1);
    CHECK(d.wishes[who].food == homes[i].first && !day_take_rent(&d,who));
    CHECK(!day_work_unlocked(&d,who) && !day_work_start(&d,who) && !school_guest(&d,who));
    CHECK(!day_lagoon_visit(&d,who));
    REJECT(d,household_rent[i],rent_time(i)-1);
    REJECT(d,visits[who],-1);
    REJECT(d,wishes[who].food,homes[i].first == BURGER ? TOAST : BURGER);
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
           branch_sites_equal(a->branch_sites,b->branch_sites) &&
           !memcmp(a->household_rent,b->household_rent,sizeof a->household_rent) &&
           !memcmp(a->wishes,b->wishes,sizeof a->wishes) && !memcmp(a->wish_age,b->wish_age,sizeof a->wish_age) &&
           !memcmp(a->visits,b->visits,sizeof a->visits) && !memcmp(a->work,b->work,sizeof a->work) &&
           !memcmp(a->work_done,b->work_done,sizeof a->work_done) &&
           !memcmp(a->cooldown,b->cooldown,sizeof a->cooldown) &&
           !memcmp(&a->kitchen,&b->kitchen,sizeof a->kitchen) && day_population(a) == day_population(b);
}

// Every stage must come back from a plain Story slot as it was.
static void reload(FirstDay *d)
{
    uint8_t before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    size_t size = day_encode(d,before);
    bool later = day_placed(d,FRANK_LOT);
    // A learned dish puts a part around the same image.
    const uint8_t *image = before+(d->dishes ? 8 : 0);
    CHECK(size && (memcmp(image,"BBEE",4) == 0) == later && (d->dishes || (size == BBEE_SIZE) == later));
    FirstDay back;
    CHECK(day_save(d,path) && day_load(&back,path) && !remove(path));
    CHECK(day_encode(&back,after) == size && !memcmp(before,after,size));
    CHECK(same(&back,d));
    *d = back;
}

// A starter town with Judy: six residents, nothing under construction.
static FirstDay judys_town(void)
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
    CHECK(day_build(&d,&t,(Object){BAKERY,20,9}) && day_clear(&d,(Cell){26,9},0));
    CHECK(day_build(&d,&t,(Object){MOAI,10,1}) && day_build(&d,&t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&d,&t,(Object){NET_STORE,12,5}));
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

static FirstDay arrivals(void)
{
    CHECK(MAN_RAY == 19 && FRANK == 20 && MARTHA == 21 && TOMMY == 22);
    CHECK(JAIL_LOT == 51 && FRANK_LOT == 52 && MARTHA_LOT == 53 && TOMMY_LOT == 54);
    CHECK(FESTIVAL_PENNANTS == 104 && FRANK_HOME > FESTIVAL_PENNANTS); // Saved kind numbers stay put.
    FirstDay d = judys_town();
    Town t;
    CHECK(day_town(&d,&t));
    d.kitchen.xp = level_start(30);
    for (int i = 0; i < NEW_HOMES; ++i) {
        int who = homes[i].who, lot = homes[i].lot;
        CHECK(day_tenant(lot) == who && day_home_lot(who) == lot && lot_kinds[lot] == homes[i].kind);
        CHECK(!strcmp(resident_names[who],homes[i].name) && lot_prices[lot] == homes[i].price);
        CHECK(build_ticks(lot) == homes[i].seconds*SIM_HZ && is_household(who));
        // No level makes up for a missing neighbor.
        CHECK(!day_unlocked(&d,lot) && !day_begin_build(&d,&t,(Object){homes[i].kind,20,30},0));
        absent(d,i);
    }
    CHECK(!is_household(MAN_RAY) && !is_household(BILL));
    CHECK(day_begin_build(&d,&t,(Object){HARRY_HOME,26,13},0) && !day_unlocked(&d,FRANK_LOT));
    CHECK(day_build_step(&d,build_ticks(HARRY_LOT)) && day_unlocked(&d,FRANK_LOT));

    for (int i = 0; i < NEW_HOMES; ++i) {
        int who = homes[i].who, lot = homes[i].lot, xp = level_start(homes[i].level);
        Object site = {homes[i].kind,3+4*i,33};
        d.kitchen.xp = xp-1;
        d.kitchen.coins = homes[i].price;
        CHECK(day_valid(&d) && !day_unlocked(&d,lot) && !day_begin_build(&d,&t,site,0));
        ++d.kitchen.xp;
        --d.kitchen.coins;
        CHECK(day_unlocked(&d,lot) && !day_begin_build(&d,&t,site,0));
        ++d.kitchen.coins;
        reload(&d);
        CHECK(day_begin_build(&d,&t,site,i%2) && !d.kitchen.coins && !day_unlocked(&d,lot));
        CHECK(d.construction[lot] == homes[i].seconds*SIM_HZ && day_skip_cost(&d,lot) == homes[i].seconds/30);
        CHECK(day_population(&d) == 7+i && day_lot_facing(&d,lot) == i%2);
        CHECK(!day_begin_build(&d,&t,(Object){homes[i].kind,20,30},0));
        absent(d,i);
        REJECT(d,kitchen.xp,xp-1);
        REJECT(d,construction[homes[i].before],1);
        REJECT(d,construction[lot],homes[i].seconds*SIM_HZ+1);
        reload(&d);
        FirstDay skip = d;
        skip.kitchen.xp = level_start(30);
        if (i+1 < NEW_HOMES) CHECK(!day_unlocked(&skip,homes[i+1].lot));
        skip = d;
        skip.jelly = homes[i].seconds/30;
        CHECK(day_skip_build(&skip,lot) && !skip.jelly && day_present(&skip,who));
        CHECK(!day_skip_build(&skip,lot) && day_valid(&skip) && skip.kitchen.xp == xp+10);

        CHECK(!day_build_step(&d,homes[i].seconds*SIM_HZ-1));
        absent(d,i);
        reload(&d);
        // The last tick can also pass while the game is closed.
        uint64_t opened = UINT64_C(1) << lot;
        FirstDay away = d;
        away.saved_at = 1;
        away.saved_fast = true;
        CHECK(day_elapsed(&away,2) == opened && away.household_rent[i] == rent_time(i)-19 && day_valid(&away));
        CHECK(day_build_step(&d,1) == opened && !day_build_step(&d,1) && !day_build_step(&d,INT_MAX));
        CHECK(day_present(&d,who) && day_population(&d) == 8+i && day_valid(&d));
        CHECK(d.kitchen.xp == xp+10 && !d.kitchen.coins && away.kitchen.xp == xp+10);
        CHECK(day_rent_left(&d,who) == rent_time(i) && !d.visits[who] && day_timed_wish(&d,who));
        reload(&d);
        // The town can already make the first dish.
        CHECK(d.wishes[who].food == homes[i].first && day_recipe(&d,homes[i].first));
        ++d.kitchen.stock[homes[i].first];
        CHECK(day_hungry(&d,who) && day_deliver(&d,who,0,NULL) && !day_deliver(&d,who,0,NULL));
        CHECK(d.wishes[who].served == 1 && d.kitchen.coins > 0 && day_valid(&d));
        reload(&d);
    }
    // Full house keeps its 17, and nobody else came along.
    CHECK(day_population(&d) == 10 && FULL_TOWN == 17 && passport_goal(PASSPORT_LAST)->subject == 17);
    return d;
}

static void rent(FirstDay d)
{
    // Frank pays after 6 and 12 hours, Martha after 8, Tommy after 12.
    static const struct { int hours, paid[NEW_HOMES]; } rounds[] = {{6,{1,0,0}},{2,{0,1,0}},{4,{1,0,1}}};
    for (size_t n = 0; n < sizeof rounds/sizeof *rounds; ++n) {
        day_step(&d,rounds[n].hours*3600*SIM_HZ-1);
        for (int i = 0; i < NEW_HOMES; ++i) CHECK(d.household_rent[i] > 0 && !day_take_rent(&d,homes[i].who));
        reload(&d);
        CHECK(day_step(&d,1));
        for (int i = 0; i < NEW_HOMES; ++i) {
            int who = homes[i].who, before[NEW_HOMES];
            CHECK((day_rent_left(&d,who) == 0) == rounds[n].paid[i]);
            if (!rounds[n].paid[i]) continue;
            CHECK(d.visits[who] == -1 && !day_work_start(&d,who));
            memcpy(before,d.household_rent,sizeof before);
            int xp = d.kitchen.xp;
            d.kitchen.coins = INT_MAX-homes[i].rent.coins+1;
            CHECK(!day_take_rent(&d,who) && !d.household_rent[i] && d.kitchen.xp == xp);
            d.kitchen.coins = 0;
            CHECK(day_take_rent(&d,who) && !day_take_rent(&d,who));
            CHECK(d.kitchen.coins == homes[i].rent.coins && d.kitchen.xp == xp+homes[i].rent.xp);
            before[i] = rent_time(i);
            CHECK(!memcmp(before,d.household_rent,sizeof before) && day_valid(&d));
            REJECT(d,household_rent[i],-1);
            REJECT(d,household_rent[i],rent_time(i)+1);
        }
    }
}

static void jobs(FirstDay d)
{
    enum { SHIFT = 300*SIM_HZ };
    Town t;
    CHECK(day_town(&d,&t));
    for (int i = 0; i < NEW_HOMES; ++i) {
        int who = homes[i].who;
        Payout pay = work_reward(who);
        CHECK(!strcmp(work_name(who),homes[i].job) && work_duration(who) == SHIFT && day_work_unlocked(&d,who));
        CHECK(pay.coins == 11 && pay.xp == 5 && !pay.jelly);
        CHECK(day_work_start(&d,who) && !day_work_start(&d,who) && d.work[who].phase == WORK_GOING);
        day_work_abandon(&d,who);
        CHECK(!d.cooldown[who] && day_work_start(&d,who) && day_work_enter(&d,who));
        CHECK(d.work[who].phase == WORK_INSIDE && day_away(&d,who) && !school_busy(&d,who));
        REJECT(d,work[who].phase,WORK_OUTSIDE);
        REJECT(d,work[who].ticks,SHIFT+1);
        REJECT(d,visits[who],1);
        // They work side by side, each a tick apart, and a move doesn't disturb them.
        CHECK(day_move_facing(&d,&t,day_lot_index(&d,homes[i].lot),(Cell){20+4*i,31},3));
        CHECK(d.work[who].ticks == SHIFT);
        reload(&d);
        day_advance(&d,1,false);
    }
    for (int i = 0; i < NEW_HOMES; ++i) {
        int who = homes[i].who;
        int left = d.work[who].ticks;
        CHECK(left == (i ? 1 : SHIFT-NEW_HOMES) && !day_work_claim(&d,who,NULL));
        day_advance(&d,left-1,false);
        CHECK(d.work[who].ticks == 1 && !day_work_claim(&d,who,NULL));
        CHECK(day_advance(&d,1,false) && d.work[who].phase == WORK_READY && !day_away(&d,who));
        reload(&d);
        int xp = d.kitchen.xp;
        Payout paid;
        d.kitchen.coins = INT_MAX-10;
        CHECK(!day_work_claim(&d,who,NULL) && !d.work_done[who]);
        d.kitchen.coins = 0;
        CHECK(day_work_claim(&d,who,&paid) && !day_work_claim(&d,who,NULL) && d.work_done[who] == 1);
        CHECK(paid.coins == 11 && paid.xp == 5 && !paid.jelly && d.kitchen.coins == 11 && d.kitchen.xp == xp+5);
        CHECK(d.cooldown[who] == ACTIVITY_COOLDOWN_TICKS && !d.cooldown[COOLDOWN_SPAR] && !day_work_start(&d,who));
        reload(&d);
    }
    day_advance(&d,ACTIVITY_COOLDOWN_TICKS,false);
    for (int i = 0; i < NEW_HOMES; ++i) CHECK(day_work_start(&d,homes[i].who));
    CHECK(day_valid(&d));
}

// Wishtables.csv 26, 25 and 23. Martha's own three desktop stand-ins keep her odds.
static const struct { int who, food; unsigned weight; } wishes[] = {
    {FRANK,BURGER,999999}, {FRANK,LIMEADE,999999}, {FRANK,SALTY_BANANA,999999},
    {FRANK,SEAWEED_SALAD,999999}, {FRANK,TOAST,10},
    {MARTHA,BURGER,1111111}, {MARTHA,DUTCHMANS_DOUBLE,1111111}, {MARTHA,ORANGE_NUT,1111111},
    {MARTHA,SALTY_BANANA,1111111}, {MARTHA,BANANA_BREAD,1111111}, {MARTHA,TOAST,1},
    {TOMMY,JELLY_PATTY,833333}, {TOMMY,JELLIED_TOAST,833333}, {TOMMY,SEA_SIR_SALAD,833333},
    {TOMMY,SEAWEED_SALAD,833333}, {TOMMY,BRUSCHETTA,833333}, {TOMMY,TOMATO_BISQUE,833333}, {TOMMY,TOAST,4}
};
enum { WISHES = sizeof wishes/sizeof *wishes };

static void wish_table(void)
{
    for (int i = 0; i < NEW_HOMES; ++i)
        for (int food = 0; food < FOOD_COUNT; ++food) {
            unsigned weight = 0;
            for (int n = 0; n < WISHES; ++n)
                if (wishes[n].who == homes[i].who && wishes[n].food == food) weight = wishes[n].weight;
            CHECK(preference_weight(homes[i].who,food) == weight);
            // An older town can still hold Martha's wish for the Double's stand-in.
            bool kept = homes[i].who == MARTHA && food == JELLY_PATTY;
            CHECK(unit_accepts_food(resident_unit(homes[i].who),food) == (weight != 0 || kept));
        }
}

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
        // Only Toast can follow itself.
        CHECK(next != food || next == TOAST);
        seen |= next == TOAST ? 1 : 2;
    }
    CHECK(seen == expected);
}

static FirstDay menu(FirstDay d)
{
    // Open every kitchen on the three tables.
    Town t;
    d.kitchen.coins = 100000;
    d.kitchen.xp = level_start(30);
    d.jelly_toast_made = 1;
    CHECK(day_town(&d,&t));
    const Object sites[] = {{MARKET,31,0},{JUICE_BAR,9,5},{ICE_CREAM,23,5},
                            {ORANGE_TREE,30,10},{LIME_TREE,30,12},{LIME_TREE,30,14}};
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(&d,&t,sites[i]));
    // Toast teaches Krabs Croutons and then SpongeBob Sea Sir Salad.
    for (int who = KRABS; who <= SPONGEBOB; ++who) {
        d.wishes[who] = (Wish){TOAST,0,d.wishes[who].served};
        ++d.kitchen.stock[TOAST];
        CHECK(day_deliver(&d,who,d.wishes[who].served,NULL));
        d.croutons_made = 1;
    }
    CHECK(dish_learn(&d,DUTCHMANS_DOUBLE) && dish_learn(&d,SEAWEED_SALAD));
    d.kelp_harvests += 5; // Allow two portions of each alongside the raw kelp.
    CHECK(dish_learn(&d,BRUSCHETTA) && dish_learn(&d,TOMATO_BISQUE));
    CHECK(day_recipe(&d,SEA_SIR_SALAD) && day_valid(&d));
    return d;
}

static void wish_cycle(FirstDay d)
{
    enum { TOAST_ONLY = 1, BOTH = 3 };
    wish_table();
    // The town they move into has none of the later kitchens. A Krabby Patty
    // or Jellied Toast and plain Toast are left, and every wait must end.
    CHECK(!day_recipe(&d,SALTY_BANANA) && !day_recipe(&d,LIMEADE) && !day_recipe(&d,ORANGE_NUT));
    CHECK(!day_recipe(&d,BANANA_BREAD) && !day_recipe(&d,SEA_SIR_SALAD) && !day_recipe(&d,JELLY_PATTY));
    for (int i = 0; i < NEW_HOMES; ++i) patience(d,homes[i].who,BOTH);
    FirstDay full = d;
    full.wishes[KRABS].food = full.wishes[SPONGEBOB].food = JELLIED_TOAST;
    patience(full,TOMMY,TOAST_ONLY); // The town never asks for a third jelly meal.

    d = menu(d);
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
    // Every dish on the table turns up, and nothing else.
    for (int i = 0; i < NEW_HOMES; ++i) {
        FirstDay own = d;
        int who = homes[i].who, counts[FOOD_COUNT] = {0};
        for (int other = 0; other < RESIDENT_COUNT; ++other)
            if (day_present(&own,other) && other != who)
                own.wishes[other].food = preference_weight(other,BURGER) ? BURGER : TOAST;
        for (int n = 0; n < 3000; ++n) {
            Wish *w = &own.wishes[who];
            w->wait = 0;
            ++counts[w->food];
            for (int food = 0; food < FOOD_COUNT; ++food)
                if (preference_weight(who,food)) own.kitchen.stock[food] = 2;
            own.kitchen.coins = 0;
            CHECK(day_deliver(&own,who,w->served,NULL));
        }
        CHECK(day_valid(&own));
        // A bakery gives Toast a real share only beside a Krabby Patty or
        // Salad. For Tommy it stays at the table's four in two million.
        for (int food = 0; food < FOOD_COUNT; ++food)
            CHECK((counts[food] > 0) == (preference_weight(who,food) != 0) || (who == TOMMY && food == TOAST));
    }
}

static void company(FirstDay d)
{
    // Tasks they share with other residents: gifts, the beach, class trips and requests.
    CHECK(gift_accepts(FRANK,BOUQUET) && !gift_accepts(FRANK,CAPSIZE));
    for (int i = 1; i < NEW_HOMES; ++i)
        CHECK(!gift_accepts(homes[i].who,BOUQUET) && !gift_accepts(homes[i].who,CAPSIZE));
    Town t;
    d.kitchen.coins = 100000;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){GOO_SIGN,16,4}));
    unsigned outside = 0;
    for (int i = 0; i < NEW_HOMES; ++i) {
        int who = homes[i].who;
        CHECK(school_guest(&d,who));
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
    CHECK(order.line[0].who == FRANK && order.line[1].who == MARTHA && day_request_accept(&d,outside,order));
    reload(&d);
    CHECK(!memcmp(&d.request,&order,sizeof order));
    CHECK(day_deliver(&d,FRANK,d.wishes[FRANK].served,NULL) && day_deliver(&d,MARTHA,d.wishes[MARTHA].served,NULL));
    CHECK(request_progress(&d) == 2 && day_request_claim(&d,NULL) && day_valid(&d));

    CHECK(day_build(&d,&t,(Object){BOATING_SCHOOL,0,9}) && day_build(&d,&t,(Object){PUFF_HOME,0,16}));
    CHECK(day_build(&d,&t,(Object){MUSEUM,0,20}));
    const uint64_t class = 1<<FRANK | 1<<MARTHA | 1<<TOMMY;
    CHECK(!day_school_start(&d,FIELD_TRIP,class | 1<<JUDY)); // Still three seats.
    Payout three = school_reward(FIELD_TRIP,class), others = school_reward(FIELD_TRIP,1<<DAVE | 1<<JUDY | 1<<HARRY);
    CHECK(three.coins == others.coins && three.xp == others.xp && three.jelly == others.jelly);
    CHECK(day_school_start(&d,FIELD_TRIP,class) && school_busy(&d,TOMMY) && !day_work_start(&d,TOMMY));
    reload(&d);
    CHECK((d.school.members & class) == class);
}

/* ---- moving, turning and the Story file ---------------------------------- */

static void turns(FirstDay d)
{
    Town t;
    CHECK(day_town(&d,&t));
    for (int i = 0; i < NEW_HOMES; ++i) {
        int lot = homes[i].lot, left = d.household_rent[i];
        Footprint size = footprints[homes[i].kind];
        CHECK(catalog_rotatable(homes[i].kind) && size.w == 2 && size.h == (lot == MARTHA_LOT ? 1 : 2));
        for (int facing = 0; facing < 4; ++facing) {
            int index = day_lot_index(&d,lot), coins = d.kitchen.coins;
            Cell to = {20+facing%2,30+i};
            CHECK(day_move_facing(&d,&t,index,to,facing) && !day_move_facing(&d,&t,index,to,4));
            Footprint turned = town_footprint(&t,footprints,index);
            CHECK(turned.w == (facing%2 ? size.h : size.w) && turned.h == (facing%2 ? size.w : size.h));
            reload(&d);
            CHECK(day_town(&d,&t) && t.flipped[index] == facing && day_lot_facing(&d,lot) == facing);
            CHECK(t.objects[index].kind == homes[i].kind && t.objects[index].x == to.x && t.objects[index].y == to.y);
            CHECK(town_at(&t,footprints,(Cell){to.x+turned.w-1,to.y+turned.h-1}) == index);
            CHECK(d.kitchen.coins == coins && d.household_rent[i] == left && day_present(&d,homes[i].who));
        }
        CHECK(day_move_facing(&d,&t,day_lot_index(&d,lot),(Cell){3+4*i,33},0));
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

static void format(FirstDay d)
{
    CHECK(CORNERS+8 == BBEE_SIZE && FIRST_HOME+NEW_HOMES*HOME_BYTES == CORNERS);
    Town t;
    CHECK(day_town(&d,&t) && day_move_facing(&d,&t,day_lot_index(&d,MARTHA_LOT),(Cell){20,31},2));
    d.wishes[TOMMY].wait = 41;
    d.household_rent[1] = 12345;
    CHECK(day_work_start(&d,FRANK) && day_work_enter(&d,FRANK));
    d.cooldown[TOMMY] = 77;
    d.work_done[TOMMY] = 6;
    uint8_t data[DAY_SAVE_BYTES], changed[DAY_SAVE_BYTES];
    const size_t size = day_encode(&d,data);
    CHECK(size == BBEE_SIZE && !memcmp(data,"BBEE",4) && !get32(data+CORNERS));
    for (int i = 0; i < NEW_HOMES; ++i) {
        const uint8_t *p = data+FIRST_HOME+i*HOME_BYTES;
        int who = homes[i].who, lot = homes[i].lot;
        const int fields[] = {d.lots[lot].x,d.lots[lot].y,day_lot_facing(&d,lot),d.construction[lot],
            d.household_rent[i],d.wishes[who].food,d.wishes[who].wait,d.wishes[who].served,d.wish_age[who],
            d.visits[who],d.work[who].phase,d.work[who].ticks,d.work_done[who],d.cooldown[who]};
        CHECK(sizeof fields == HOME_BYTES);
        for (int n = 0; n < HOME_BYTES/4; ++n) CHECK((int32_t)get32(p+4*n) == fields[n]);
    }
    const uint8_t *martha = data+FIRST_HOME+HOME_BYTES;
    CHECK(martha[FACING] == 2 && !get32(data+4055)); // Rear views stay out of the older mask.

    // One wrong field at a time, with a correct checksum.
    for (int i = 0; i < NEW_HOMES; ++i) {
        size_t home = FIRST_HOME+i*HOME_BYTES;
        const struct { size_t at; uint32_t value; } faults[] = {
            {AT_X,36}, {AT_X,UINT32_MAX}, {AT_Y,(uint32_t)-2}, {AT_Y,INT32_MAX}, {FACING,4}, {FACING,UINT32_MAX},
            {BUILD_LEFT,UINT32_MAX}, {BUILD_LEFT,(uint32_t)build_ticks(homes[i].lot)+1},
            {BUILD_LEFT,1}, // The door has already opened: a wish was served.
            {RENT_LEFT,UINT32_MAX}, {RENT_LEFT,(uint32_t)rent_time(i)+1},
            {FOOD,SALAD}, {FOOD,FOOD_COUNT}, {FOOD,UINT32_MAX}, {WAIT,UINT32_MAX}, {WAIT,INT32_MAX},
            {SERVED,0}, {SERVED,UINT32_MAX}, {AGE,WISH_TICKS}, {AGE,UINT32_MAX},
            {VISIT,VISIT_TICKS+1}, {VISIT,(uint32_t)-TRIP_LIMIT-1}, {WORK_PHASE,WORK_OUTSIDE}, {WORK_PHASE,99},
            {WORK_LEFT,300*SIM_HZ+1}, {WORK_LEFT,UINT32_MAX}, {WORK_DONE,UINT32_MAX},
            {WORK_REST,ACTIVITY_COOLDOWN_TICKS+1}, {WORK_REST,UINT32_MAX}
        };
        for (size_t n = 0; n < sizeof faults/sizeof *faults; ++n) refuse(data,size,home+faults[n].at,faults[n].value);
        // Frank can't share a tile with his neighbors.
        if (i) {
            memcpy(changed,data,size);
            memcpy(changed+home,data+FIRST_HOME,8);
            sign(changed,size);
            CHECK(!day_decode(&(FirstDay){0},changed,size));
        }
        // Only a City with signed land can claim that a house is really at (-1,-1).
        refuse(data,size,CORNERS,1u << i);
        memcpy(changed,data,size);
        memset(changed+home,0xff,8);
        put32(changed+home+FACING,0);
        put32(changed+CORNERS,1u << i);
        sign(changed,size);
        CHECK(!day_decode(&(FirstDay){0},changed,size));
    }
    for (int bit = NEW_HOMES; bit < 32; ++bit) refuse(data,size,CORNERS,1u << bit);
    for (int bit = 20; bit < 32; ++bit) refuse(data,size,4055,1u << bit); // Lots 52-63 have no rear bit here.
    refuse(data,size,size-8,1);
    CHECK(!day_decode(&(FirstDay){0},data,size-1) && !day_decode(&(FirstDay){0},data,size-4));
    memcpy(changed,data,size);
    changed[3] = 'D';
    sign(changed,size);
    CHECK(!day_decode(&(FirstDay){0},changed,size)); // The old name with the new size.
    CHECK(day_decode(&(FirstDay){0},data,size));

    // An empty extension must stay in the older format.
    FirstDay old = judys_town();
    old.kitchen.xp = level_start(JAIL_LEVEL);
    CHECK(day_town(&old,&t) && day_build(&old,&t,(Object){JAIL,9,9}));
    enum { BBED_SIZE = FIRST_HOME+4 };
    uint8_t jail[DAY_SAVE_BYTES] = {0};
    CHECK(day_encode(&old,jail) == BBED_SIZE && !memcmp(jail,"BBED",4) && day_decode(&(FirstDay){0},jail,BBED_SIZE));
    memcpy(changed,jail,FIRST_HOME);
    changed[3] = 'E';
    for (int i = 0; i < NEW_HOMES; ++i) {
        uint8_t *p = changed+FIRST_HOME+i*HOME_BYTES;
        memset(p,0,HOME_BYTES);
        memset(p,0xff,8);
        put32(p+RENT_LEFT,(uint32_t)rent_time(i));
        put32(p+FOOD,(uint32_t)homes[i].first);
    }
    put32(changed+CORNERS,0);
    sign(changed,size);
    CHECK(!day_decode(&(FirstDay){0},changed,size));

    // Older files know neither the three residents nor their lots.
    for (int i = 0; i < NEW_HOMES; ++i) {
        refuse(jail,BBED_SIZE,CLASS_MEMBERS,1u << homes[i].who);
        refuse(jail,BBED_SIZE,LAGOON_VISITOR,(uint32_t)homes[i].who);
        refuse(jail,BBED_SIZE,SECOND_REQUEST,(uint32_t)homes[i].who);
        refuse(jail,BBED_SIZE,BUILDER,(uint32_t)homes[i].lot+1);
        refuse(jail,BBED_SIZE,BUILDER,(uint32_t)-(homes[i].lot+1));
    }
    // Nor any lot that came later.
    for (int builder = TOMMY_LOT+2; builder <= LOT_COUNT+1; ++builder)
        refuse(jail,BBED_SIZE,BUILDER,(uint32_t)builder);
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
    FirstDay start = judys_town();
    Town t;
    start.kitchen.xp = level_start(5);
    CHECK(day_town(&start,&t) && day_build(&start,&t,(Object){HARRY_HOME,26,13}));
    settle(start);
    resume("BBC2","BBD7"); // Nothing stands on signed land yet.
    for (int i = 0; i < NEW_HOMES; ++i) {
        int lot = homes[i].lot;
        const size_t corners = HEADER+CORNERS;
        day.kitchen.xp = level_start(homes[i].level);
        CHECK(city_begin_build(city,&day,&town,(Object){homes[i].kind,-1,-1},3) && city_sync_story(city,&town));
        CHECK(day.seam_lots == UINT64_C(1) << lot && day_placed(&day,lot) && !day_seam_word(&day));
        CHECK(day_send_builder(&day,lot));
        resume("BBC3","BBEE");
        CHECK(day.builder == -(lot+1) && get32(saved+corners) == 1u << i);
        day.builder = lot+1;
        resume("BBC3","BBEE");
        CHECK(day.builder == lot+1 && day.construction[lot] == build_ticks(lot) && !day_present(&day,homes[i].who));
        CHECK(day_build_step(&day,build_ticks(lot)) == UINT64_C(1) << lot && !day.builder);
        for (int facing = 0; facing < 4; ++facing) {
            turn(lot,at,facing);
            resume("BBC3","BBEE");
            CHECK(day.seam_lots == UINT64_C(1) << lot && day_present(&day,homes[i].who));
            CHECK(get32(saved+corners) == 1u << i && !get64(saved+HEADER+story));
        }
        // No other save path may keep or accept that claim.
        CHECK(!day_save(&day,path) && !day_load(&(FirstDay){0},path));
        CHECK(!day_decode(&(FirstDay){0},saved+HEADER,story));
        reject_word(corners,0);
        for (int bit = 0; bit < 32; ++bit)
            if (bit != i) reject_word(corners,1u << i | 1u << bit);
        for (int bit = 0; bit < 64; ++bit) // Neither older lots nor pots 7-12 stand there.
            reject_word(HEADER+story+(size_t)bit/32*4,1u << bit%32);
        reject_word(28,0); // The signed parcels are gone.
        if (i) {
            uint8_t bad[LIMIT];
            memcpy(bad,saved,size);
            memset(bad+HEADER+FIRST_HOME,0xff,8); // Frank's house on top.
            put32(bad+corners,1u | 1u << i);
            reject(bad);
        }
        turn(lot,(Cell){6+4*i,33},i);
        resume("BBC3","BBEE");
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
        Object pot = {FLOWER_POT,20+n%12,28+n/12};
        CHECK(city_begin_build(city,&day,&town,pot,n%2) && city_sync_story(city,&town));
    }
}

// Room for all 72 pots, still without the three homes.
static void gardens(void)
{
    settle(grown_town());
    for (int y = 4; y < 8; ++y)
        for (int x = 0; x < 4; ++x) land(x,y);
    add_homes(115);
    serve(1100);
}

/* The bytes that the game wrote before these three houses existed. Every
 * file ends with a checksum over all of it, so comparing that is enough. */
static const struct { char magic[5]; size_t size; uint32_t sum; } originals[] = {
    {"BBD3",281,0xacfc1677},
    {"BBD7",1673,0xab130b2b},
    {"BBED",6619,0x76010922},
    {"BBED",6619,0x44210db5},
    {"BBC2",6938,0x3f2c4132},
    {"BBC3",6954,0x1f5cc6c0},
    {"BBCI",24745,0x978a8cbc},
    {"BBCN",24989,0xf993ddf8},
    {"BBCf",26001,0xfa587478}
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

static void old_towns(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    original_story(&d);
    d = judys_town();
    original_story(&d);
    d = grown_town();
    original_story(&d);
    // Use the fields whose memory lies next to the new residents and lots.
    CHECK(day_town(&d,&t) && day_move_facing(&d,&t,day_lot_index(&d,JAIL_LOT),(Cell){9,9},3));
    CHECK(day_move_facing(&d,&t,day_lot_index(&d,HARRY_LOT),(Cell){26,13},2));
    CHECK(day_work_start(&d,MAN_RAY) && day_work_enter(&d,MAN_RAY) && day_work_start(&d,HARRY));
    CHECK(day_school_start(&d,FIELD_TRIP,1<<JUDY | 1<<SQUIDWARD));
    d.work_done[SANDY] = 1;
    d.fishing_done = 3;
    for (int i = COOLDOWN_SPAR; i < COOLDOWN_FIELDS_SPONGEBOB; ++i) d.cooldown[i] = 100+i-COOLDOWN_SPAR;
    d.wish_age[MAN_RAY] = 12;
    original_story(&d);

    settle(d);
    original_city();
    turn(HARRY_LOT,(Cell){-1,-1},2);
    original_city();
    leave();
}

static void old_gardens(void)
{
    const Cell at = {-1,-1};
    gardens();
    add_pots(12);
    turn(pot_lot(11),at,1);
    original_city();
    turn(pot_lot(11),(Cell){31,28},1);
    add_pots(24);
    turn(pot_lot(17),at,1);
    original_city();
    turn(pot_lot(17),(Cell){25,29},1);
    add_pots(POT_LIMIT);
    CHECK(day_start(&day,job_slot(POTS,5),SEA_FLOWER) && day_start(&day,job_slot(POTS,6),CUP_CORAL));
    CHECK(day_start(&day,job_slot(POTS,12),SEA_FLOWER) && day_start(&day,job_slot(POTS,71),CUP_CORAL));
    original_city();
}

static void pot_corner(int ordinal, int facing)
{
    const Cell at = {-1,-1};
    int lot = pot_lot(ordinal), flip = day_lot_facing(&day,lot);
    Cell from = day.lots[lot];
    PlotMask only = {0};
    plot_mask_set(&only,ordinal-POT_COUNT,true);
    turn(lot,at,facing);
    resume("BBCf","BBEE");
    CHECK(day_pot_at(&day,at) == ordinal && day_lot_facing(&day,lot) == facing);
    // Pots 7-12 keep bits 52-57 of the lot mask. Later ones need no bit.
    CHECK(day_seam_word(&day) == (ordinal < 12 ? UINT64_C(1) << (SEAM_LOTS+ordinal-POT_COUNT) : 0));
    CHECK(!day.seam_lots && plot_mask_equal(day.pot_seams,only) && !get32(saved+HEADER+CORNERS));
    for (int bit = 0; bit < 64; ++bit)
        reject_word(HEADER+story+(size_t)bit/32*4,get32(saved+HEADER+story+(size_t)bit/32*4) ^ 1u << bit%32);
    for (int i = 0; i < NEW_HOMES; ++i) reject_word(HEADER+CORNERS,1u << i);
    turn(lot,from,flip);
}

static void build_home(int i)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object site = {homes[i].kind,x,y};
            if (city_check_story(city,&town,site,-1,i) != PLACE_OK) continue;
            CHECK(city_begin_build(city,&day,&town,site,i) && city_sync_story(city,&town));
            return;
        }
    CHECK(!"No room for another home");
}

static void pots(void)
{
    old_gardens();
    resume("BBCf","BBED");

    // The three houses change the Story image and nothing behind it.
    uint8_t before[LIMIT];
    const size_t old = HEADER+story, tail = size-old-4;
    memcpy(before,saved,size);
    for (int i = 0; i < NEW_HOMES; ++i) {
        build_home(i);
        resume("BBCf","BBEE");
        CHECK(size == HEADER+BBEE_SIZE+tail+4 && !memcmp(saved+HEADER+story,before+old,tail));
        CHECK(day_build_step(&day,build_ticks(homes[i].lot)) == UINT64_C(1) << homes[i].lot);
        resume("BBCf","BBEE");
        CHECK(!memcmp(saved+HEADER+story,before+old,tail) && day_lot_facing(&day,homes[i].lot) == i);
    }
    for (int i = 0; i < POT_LIMIT; ++i)
        CHECK(day_lot_facing(&day,pot_lot(i)) == i%2 && city_at(city,day.lots[pot_lot(i)]) == (CityId)(256+pot_lot(i)));
    for (int i = POT_COUNT; i < 12; ++i)
        for (int facing = 0; facing < 2; ++facing) pot_corner(i,facing);
    const int late[] = {12,17,69,70,71};
    for (size_t i = 0; i < sizeof late/sizeof *late; ++i) pot_corner(late[i],1);
    turn(FRANK_LOT,(Cell){-1,-1},3); // Beside flipped pots 8, 10 and 12.
    resume("BBCf","BBEE");
    CHECK(day.seam_lots == UINT64_C(1) << FRANK_LOT && !day_seam_word(&day) && !plot_mask_any(day.pot_seams));
    leave();
}

// Builder targets and branch sites are numbered from the lot count, which
// has moved. Stop a house and a second grill halfway and load both.
static void sites(void)
{
    settle(grown_town());
    land(3,4);
    add_homes(5);
    serve(20);
    build_home(0);
    CHECK(day_build_step(&day,build_ticks(FRANK_LOT)));
    build_home(1);
    CityId grill = 0;
    for (int y = 0; y < TOWN_SIZE && !grill; ++y)
        for (int x = 0; x < TOWN_SIZE && !grill; ++x)
            if (city_branch_check(city,&town,GRILL,(Cell){x,y},0,0) == PLACE_OK)
                grill = city_branch_buy(city,&town,GRILL,2,(Cell){x,y},0);
    CHECK(grill && !city_work_slots(city,&day)); // Both workers are busy.
    CHECK(day_build_step(&day,100) == 0 && !city_branches_step(city,100,false));
    CHECK(city_send_builder(city,grill));
    resume("BBC7","BBEE");
    CHECK(day.builder == -branch_target(GRILL,2) && city_location(city,grill)->construction == SECOND_GRILL_BUILD-100);
    CHECK(day.construction[MARTHA_LOT] == build_ticks(MARTHA_LOT)-100 && branch_sites_any(day.branch_sites));
    day.builder = 0;
    CHECK(day_send_builder(&day,MARTHA_LOT));
    resume("BBC7","BBEE");
    CHECK(day.builder == -(MARTHA_LOT+1) && !day_present(&day,MARTHA));
    CHECK(day_build_step(&day,build_ticks(MARTHA_LOT)) == UINT64_C(1) << MARTHA_LOT);
    CHECK(city_branches_step(city,SECOND_GRILL_BUILD,false) && !branch_sites_any(day.branch_sites));
    resume("BBC7","BBEE");
    CHECK(day_present(&day,MARTHA) && !day.builder && city_work_slots(city,&day) == 2);
    leave();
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

static void play(FirstDay d)
{
    CHECK(day_valid(&d));
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 3033;
    game.day = d;
    game.day.newcomer_line[0] = LINES_DONE; // Bill came by when the Bakery opened.
    CHECK(day_town(&game.day,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
}

// Homes first, then places and shops, as they lie on the two pages.
enum { FRANKS_CARD = 5 };
static const int cards[2][9] = {
    {BILL_LOT,SANDY_LOT,JUDY_LOT, HARRY_LOT,ANCHOR_LOT,FRANK_LOT, MARTHA_LOT,TOMMY_LOT,SQUILLIAM_LOT},
    {FIELDS_LOT,LAGOON_LOT,TICKI_LOT,CINEMA_LOT, MARKET_LOT,JUICE_LOT,CHUM_LOT,ICE_CREAM_LOT, -1}
};

// Move the pointer to a card, on its picture or on its button.
static Action card_at(int side, int n, bool button, ActionType type)
{
    if (side) return button_at(139+254*(n%4)+120,(n/4 ? 408 : 188)+(button ? 172 : 60),type);
    return button_at(139+341*(n%3)+(button ? 207 : 55),188+146*(n/3)+(button ? 113 : 60),type);
}

static void open_homes(void)
{
    editor_action(&game,(Action){ACT_BUILD,0});
    press(575,148,ACT_BUILD_PAGE);
    CHECK(game.panel == BUILD_PANEL && game.build_page == 1);
    button_at(896,650,ACT_BLOCK); // Already here.
    press(400,650,ACT_BUILD_PAGE);
    CHECK(game.build_page == HOMES_PAGE);
    button_at(400,650,ACT_BLOCK);
}

static void move_in(int i)
{
    FirstDay *d = &game.day;
    int who = homes[i].who, lot = homes[i].lot, kind = homes[i].kind, xp = level_start(homes[i].level);
    d->kitchen.xp = xp-1;
    d->kitchen.coins = homes[i].price;
    open_homes();
    CHECK(!strcmp(card_hint(&game,lot,false),homes[i].locked));
    CHECK(!strcmp(card_hint(&game,lot,true),TextFormat("Welcome %s   +10 XP",homes[i].name)));
    for (int button = 0; button < 2; ++button) card_at(0,FRANKS_CARD+i,button,ACT_BLOCK);
    ++d->kitchen.xp;
    --d->kitchen.coins;
    card_at(0,FRANKS_CARD+i,true,ACT_BLOCK);
    ++d->kitchen.coins;
    for (int later = i+1; later < NEW_HOMES; ++later) card_at(0,FRANKS_CARD+later,false,ACT_BLOCK);
    CHECK(card_at(0,FRANKS_CARD+i,false,ACT_LOT).value == lot);
    editor_action(&game,card_at(0,FRANKS_CARD+i,true,ACT_LOT));
    CHECK(game.panel == NO_PANEL && game.tool == PLACE && game.preview.kind == kind);
    CHECK(placement_needs_work(&game) && construction_site(&game,kind) < 0);
    game.preview = (Object){kind,3+4*i,33};
    game.pinned = true;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(!d->kitchen.coins && d->construction[lot] == homes[i].seconds*SIM_HZ);
    CHECK(construction_site(&game,kind) == lot && !day_present(d,who));

    int index = day_lot_index(d,lot);
    story_click(&game,index);
    CHECK(game.panel == CONSTRUCTION_PANEL && game.construction_lot == lot);
    game.cue = CUE_NONE;
    story_build_step(&game,build_ticks(lot));
    CHECK(game.panel == NO_PANEL && day_present(d,who) && resident_available(&game,who));
    CHECK(!strcmp(game.message,TextFormat("%s moved in!",homes[i].name)));
    CHECK(!game.arrivals && game.cue == CUE_READY && game.speech == SPEECH_NONE); // No film, no voice.
    CHECK(d->kitchen.xp == xp+10 && resident_box(&game,who).height > 70);

    // Rent waits at the front door.
    story_click(&game,index);
    CHECK(!d->kitchen.coins && !strncmp(game.message,catalog[kind].name,strlen(catalog[kind].name)));
    CHECK(strstr(game.message,"rent ready in"));
    d->household_rent[i] = 1;
    CHECK(day_rent_step(d,1));
    FirstDay paid = *d;
    CHECK(day_take_rent(&paid,who));
    story_click(&game,index);
    CHECK(d->kitchen.coins == paid.kitchen.coins && d->kitchen.xp == paid.kitchen.xp && day_valid(d));
    CHECK(d->kitchen.coins >= homes[i].rent.coins && !strncmp(game.message,"Rent collected!",15));

    open_homes();
    CHECK(card_at(0,FRANKS_CARD+i,false,ACT_MOVE).value == index); // One of each: now it only moves.
    editor_action(&game,(Action){ACT_CLOSE,0});
}

static FirstDay full_town(void)
{
    FirstDay d = grown_town();
    Town t;
    CHECK(day_town(&d,&t));
    for (int i = 0; i < NEW_HOMES; ++i) CHECK(day_build(&d,&t,(Object){homes[i].kind,20+4*i,29}));
    CHECK(day_population(&d) == 20);
    return d;
}

static void build_pages(void)
{
    FirstDay start = judys_town();
    Town t;
    CHECK(day_town(&start,&t) && day_build(&start,&t,(Object){HARRY_HOME,26,13}));
    play(start);
    for (int i = 0; i < NEW_HOMES; ++i) move_in(i);
    CHECK(day_population(&game.day) == 10);

    // Splitting the page must not lose a card. Every lot is on one of them.
    play(full_town());
    game.day.kitchen.coins = 1000000;
    int seen = 0;
    for (int side = 0; side < 2; ++side) {
        open_homes();
        if (side) press(896,650,ACT_BUILD_PAGE);
        for (int n = 0; n < 9; ++n) {
            int lot = cards[side][n];
            if (lot < 0) continue;
            bool placed = day_placed(&game.day,lot), open = placed || day_unlocked(&game.day,lot);
            Action hit = card_at(side,n,false,placed ? ACT_MOVE : open ? ACT_LOT : ACT_BLOCK);
            if (open) CHECK(hit.value == (placed ? day_lot_index(&game.day,lot) : lot));
            seen += placed;
        }
    }
    CHECK(seen == 10); // Seven homes, the Lagoon, the Cinema and the Chum Bucket.
}

// Every way to a missing home ends on the page with its card.
static void links(void)
{
    play(full_town());
    FirstDay *d = &game.day;
    const Cell away = {-1,-1};
    CHECK(day_build(d,&game.town,(Object){BILL_HOME,32,29}));
    d->stamps = 0;
    d->neptune_joined = 0;
    d->lots[GYM_LOT] = d->lots[PUFF_LOT] = d->lots[JAIL_LOT] = away;
    CHECK(day_population(d) == FULL_TOWN);
    const struct { int lot, page; } missing[] = {
        {BILL_LOT,HOMES_PAGE}, {JUDY_LOT,HOMES_PAGE}, {HARRY_LOT,HOMES_PAGE}, {FRANK_LOT,HOMES_PAGE},
        {MARTHA_LOT,HOMES_PAGE}, {TOMMY_LOT,HOMES_PAGE}, {SANDY_LOT,HOMES_PAGE}, {ANCHOR_LOT,HOMES_PAGE},
        {CHUM_LOT,1}
    };
    for (size_t i = 0; i < sizeof missing/sizeof *missing; ++i) {
        int lot = missing[i].lot;
        Cell at = d->lots[lot];
        d->lots[lot] = away;
        game.panel = PASSPORT_PANEL;
        game.passport_level = PASSPORT_LAST;
        CHECK(button_at(1010,566,ACT_BUILD).value == missing[i].page);
        press(1010,566,ACT_BUILD);
        CHECK(game.panel == BUILD_PANEL && game.build_page == missing[i].page);
        d->lots[lot] = at;
    }
    // Sandy's third wish waits for her Treedome, the museum trip for Judy.
    enum { JUICE_QUESTS = 8 };
    d->quests = 3 << JUICE_QUESTS*QUEST_STEPS;
    d->lots[SANDY_LOT] = d->lots[JUDY_LOT] = away;
    game.panel = TASK_PANEL;
    game.quest_page = 1+JUICE_QUESTS/3;
    press(999,475,ACT_BUILD);
    CHECK(game.panel == BUILD_PANEL && game.build_page == HOMES_PAGE);
    game.panel = MUSEUM_PANEL;
    press(910,322,ACT_BUILD);
    CHECK(game.panel == BUILD_PANEL && game.build_page == HOMES_PAGE);
}

// The lists that grew: the names in the Level panel and the pupils.
static void lists(void)
{
    play(full_town());
    FirstDay *d = &game.day;
    game.panel = LEVEL_PANEL;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        int x = 208+150*(who%5), y = 269+28*(who/5);
        bool here = day_present(d,who);
        Action hit = button_at(x,y,here ? ACT_FOLLOW : ACT_BLOCK);
        if (here) CHECK(hit.value == who);
    }
    press(208+150*(TOMMY%5),269+28*(TOMMY/5),ACT_FOLLOW);
    CHECK(game.panel == NO_PANEL && game.following == TOMMY+1);

    static const int pupils[] = {DAVE,PATRICK,JUDY,HARRY,SANDY,SPONGEBOB,SQUIDWARD,LARRY,FRANK,MARTHA,TOMMY};
    story_deselect(&game);
    editor_action(&game,(Action){ACT_SCHOOL_PANEL,FIELD_TRIP});
    CHECK(game.panel == SCHOOL_PANEL);
    for (int i = 0; i < 11; ++i)
        CHECK(button_at(661+98*(i%5),243+58*(i/5),ACT_CLASS_GUEST).value == pupils[i]);
    for (int i = 8; i < 11; ++i) press(661+98*(i%5),243+58*(i/5),ACT_CLASS_GUEST);
    button_at(661,243,ACT_BLOCK); // Three seats.
    editor_action(&game,(Action){ACT_CLASS_START,FIELD_TRIP});
    CHECK(d->school.kind == FIELD_TRIP);
    for (int i = 0; i < NEW_HOMES; ++i) CHECK((d->school.members >> homes[i].who) & 1);
}

// Walk home, work behind the door and come out again, whichever way the
// house is turned.
static void shift(int i, int facing)
{
    FirstDay *d = &game.day;
    int who = homes[i].who, index = day_lot_index(d,homes[i].lot), done = d->work_done[who];
    Walker *w = &game.walkers[who];
    CHECK(day_move_facing(d,&game.town,index,(Cell){20+4*i,29},facing));
    walk_layout_changed(&game,homes[i].kind);
    Object house = game.town.objects[index];
    Vector2 door = building_door(house,facing);
    editor_action(&game,(Action){ACT_RESIDENT,who});
    CHECK(game.activity_open && game.focus_who == who);
    editor_action(&game,(Action){ACT_WORK_PANEL,who});
    CHECK(game.panel == WORK_PANEL && game.worker == who);
    press(640,536,ACT_WORK_START);
    CHECK(game.panel == NO_PANEL && d->work[who].phase == WORK_GOING && !strcmp(game.message,homes[i].errand));
    for (int t = 0; t < TRIP_LIMIT && !w->at_work; ++t) walk_step(&game,1);
    CHECK(w->at_work && day_away(d,who) && !resident_available(&game,who) && game.speech == SPEECH_NONE);
    CHECK(w->position.x == door.x && w->position.y == door.y);
    CHECK(day_production_step(d,300*SIM_HZ,false) && d->work[who].phase == WORK_READY);
    d->kitchen.coins = 0;
    editor_action(&game,(Action){ACT_WORK_CLAIM,who});
    CHECK(d->work_done[who] == done+1 && d->kitchen.coins >= 11);
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && street_at_door_facing(w->cell,house,facing));
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,who) && town_at(&game.town,footprints,w->cell) < 0 && day_valid(d));
    d->cooldown[who] = 0;
}

static void street(void)
{
    play(full_town());
    FirstDay *d = &game.day;
    for (int i = 0; i < NEW_HOMES; ++i)
        for (int facing = 0; facing < 4; ++facing) shift(i,facing);
    // Lunch from the tray, then straight back to the stroll like Judy.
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

// They greet and stumble like Judy, and each can hand Man Ray his coin.
static void encounters(void)
{
    play(full_town());
    game.camera = (TownCamera){project(13,19),ZOOM_HOME};
    for (int who = 0; who < RESIDENT_COUNT; ++who) game.walkers[who].offsite = who < FRANK;
    static const int spots[NEW_HOMES] = {11,13,16}; // In plain view between the houses.
    for (int i = 0; i < NEW_HOMES; ++i) game.walkers[homes[i].who].position = (Vector2){spots[i],19};
    unsigned hello = 0, stumble = 0;
    const unsigned all = 1u<<FRANK | 1u<<MARTHA | 1u<<TOMMY;
    for (int t = 0; t < 3600*SIM_HZ; ++t) {
        bool idle = !game.encounters.left;
        encounter_step(&game,1);
        const Encounters *e = &game.encounters;
        if (!idle || !e->left) continue;
        CHECK(((1u<<e->lead | e->audience) & ~all) == 0);
        if (e->kind == STREET_HELLO) hello |= 1u<<e->lead;
        if (e->kind == STREET_STUMBLE) stumble |= 1u<<e->lead;
    }
    CHECK(hello == all && stumble == all && day_valid(&game.day));
    for (int i = 0; i < NEW_HOMES; ++i) CHECK(good_deed_neighbor(homes[i].who));
}

int main(void)
{
    remove(path);
    FirstDay d = arrivals();
    rent(d);
    jobs(d);
    wish_cycle(d);
    company(d);
    turns(d);
    format(d);
    corner();
    old_towns();
    pots();
    CHECK(compared == sizeof originals/sizeof *originals);
    sites();
    build_pages();
    links();
    lists();
    street();
    encounters();
    return 0;
}
