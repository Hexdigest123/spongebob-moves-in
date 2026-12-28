/* HEX-791: exercise the isolated kitchen through its story handoff. */
#include "core/toy_kitchen.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/quests.h"
#include "core/selling.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay day;
static Town town;
static ToyKitchen kitchen;
static ToyAccess access;
static const int elves[] = {3045,3046,3047,3048,3050};
static const int book[] = {9104,9105,9119,9120,9121,9122,9123,9124,9125,9126,9127};

static void setup(void)
{
    day_init(&day);
    CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    day.harvests = 63;
    day.kitchen.coins = 18000;
    day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,20,21}) && day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}) && day_expand(&day,1));
    CHECK(day_start_clearing(&day,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&day,&town,(Object){MOAI,10,1}));
    CHECK(day_build(&day,&town,(Object){ROCK_HOME,15,1}));
    day.kitchen.xp = 1875;
    day.kitchen.coins = 3000;
    CHECK(day_valid(&day) && !day_built(&day,JUICE_LOT) && !day_recipe(&day,APPLE));
    kitchen = (ToyKitchen){0};
    access = (ToyAccess){.left=INT64_MAX};
    for (int i = 0; i < TOY_STATIONS; ++i) access.open[i] = true;
    CHECK(toy_valid(&kitchen));
}

// Keep the kitchen snapshot separate while the ordinary town uses its real codec.
static void reenter(void)
{
    static uint8_t bytes[DAY_SAVE_BYTES];
    ToyKitchen kept = kitchen;
    size_t n = day_encode(&day,bytes);
    CHECK(n && toy_valid(&kept));
    memset(&day,0,sizeof day);
    kitchen = (ToyKitchen){0};
    CHECK(day_decode(&day,bytes,n) && day_town(&day,&town));
    kitchen = kept;
}

static ToyResult act(ToyVerb verb, int did, int unit)
{
    return toy_act(&kitchen,&day,&access,(ToyAction){verb,did,unit,kitchen.serial});
}

static void refused(ToyVerb verb, int did)
{
    FirstDay before;
    ToyKitchen kept;
    memcpy(&before,&day,sizeof day);
    memcpy(&kept,&kitchen,sizeof kitchen);
    ToyResult r = act(verb,did,0);
    CHECK(r.status == TOY_REFUSED && !r.count && !r.learned);
    CHECK(!r.paid.coins && !r.paid.xp && !r.paid.jelly);
    CHECK(!memcmp(&before,&day,sizeof day) && !memcmp(&kept,&kitchen,sizeof kitchen));
}

static ToyResult done(ToyVerb verb, int did, int unit)
{
    ToyAction action = {verb,did,unit,kitchen.serial};
    ToyResult result = toy_act(&kitchen,&day,&access,action);
    if (result.status != TOY_DONE) fprintf(stderr,"verb %d, DID %d, unit %d\n",verb,did,unit);
    CHECK(result.status == TOY_DONE && kitchen.serial == action.serial+1 && toy_valid(&kitchen));
    CHECK(toy_act(&kitchen,&day,&access,action).status == TOY_REFUSED);
    return result;
}

static void start(int did)
{
    CHECK(toy_can_start(&kitchen,&day,&access,did));
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    const ToyRecipe *r = toy_recipe(did);
    ToyResult result = done(TOY_START,did,0);
    CHECK(result.paid.xp == (r->station >= TOY_TREE));
    CHECK(day.kitchen.coins == coins-r->price+level_rewards(xp,day.kitchen.xp).coins);
    CHECK(!toy_can_start(&kitchen,&day,&access,did));
    CHECK(kitchen.batch[r->station].ticks == toy_ticks(did));
    CHECK(act(TOY_COLLECT,did,0).status == TOY_REFUSED);
}

static int collect(int did)
{
    int before = toy_stock(&kitchen,did), xp = day.kitchen.xp;
    ToyResult result = done(TOY_COLLECT,did,0);
    CHECK(result.paid.xp == toy_recipe(did)->xp && day.kitchen.xp == xp+result.paid.xp);
    CHECK(toy_stock(&kitchen,did) == before+result.count);
    CHECK(act(TOY_COLLECT,did,0).status == TOY_REFUSED);
    return result.count;
}

static void make(int did)
{
    start(did);
    toy_step(&kitchen,&access,toy_ticks(did)-1);
    CHECK(act(TOY_COLLECT,did,0).status == TOY_REFUSED);
    CHECK(toy_step(&kitchen,&access,1));
    CHECK(collect(did) == 1);
}

static ToyResult serve(int did, int unit)
{
    access.unit = unit;
    access.wish = did;
    int before = toy_stock(&kitchen,did);
    ToyResult result = done(TOY_SERVE,did,unit);
    CHECK(before == toy_stock(&kitchen,did)+1 && result.count == 1);
    CHECK(result.paid.coins == toy_recipe(did)->coins);
    return result;
}

static void snickerdoodles(void)
{
    int coins = day.kitchen.coins;
    make(9108);
    make(9107);
    make(9106);
    make(9101);
    CHECK(day.kitchen.coins == coins-14);
}

static void brittle(void)
{
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    int saved = toy_stock(&kitchen,9115);
    CHECK(saved <= 1);
    if (!saved) make(9115);
    make(9115);
    make(9008);
    make(9107);
    make(9103);
    CHECK(day.kitchen.xp == xp+19-saved);
    CHECK(day.kitchen.coins == coins-28+8*saved+level_rewards(xp,day.kitchen.xp).coins);
}

static void cheer(void)
{
    for (int i = 0; i < 6; ++i) make(9100);
    access.cheer_quest = 2084;
    CHECK(act(TOY_HANDOFF,0,3049).status == TOY_REFUSED); // Impostor
    CHECK(act(TOY_HANDOFF,0,3044).status == TOY_REFUSED);
    done(TOY_HANDOFF,0,3046);
    CHECK(toy_irritable(&kitchen,3046) && !toy_irritable(&kitchen,3047));
    access.unit = 3046;
    access.wish = 9101; // Force Wish Match. No ordinary payout, only table 104.
    ToyAction first = {TOY_SERVE,9100,3046,kitchen.serial};
    ToyResult result = done(TOY_SERVE,9100,3046);
    CHECK(!result.paid.coins && !result.learned);
    CHECK(result.paid.xp == 45 || result.paid.xp == 30 || result.paid.xp == 15 ||
          (!result.paid.xp && (result.paid.jelly == 3 || result.paid.jelly == 6)));
    CHECK(!toy_irritable(&kitchen,3046) && act(TOY_SERVE,9100,3046).status == TOY_REFUSED);
    CHECK(act(TOY_HANDOFF,0,3046).status == TOY_REFUSED);
    reenter();
    access.cheer_quest = 2086;
    done(TOY_HANDOFF,0,0);
    CHECK(toy_irritable(&kitchen,3046));
    CHECK(toy_act(&kitchen,&day,&access,first).status == TOY_REFUSED);
    for (int i = 0; i < 5; ++i) {
        CHECK(toy_irritable(&kitchen,elves[i]));
        CHECK(!serve(9100,elves[i]).paid.coins);
        CHECK(!toy_irritable(&kitchen,elves[i]));
        CHECK(act(TOY_SERVE,9100,elves[i]).status == TOY_REFUSED);
        if (i == 2) reenter();
    }
    CHECK(!kitchen.irritable && !toy_stock(&kitchen,9100));
    CHECK(act(TOY_HANDOFF,0,0).status == TOY_REFUSED);
}

static void open_juice(void)
{
    CHECK(day_build(&day,&town,(Object){NET_STORE,12,5}));
    CHECK(day_build(&day,&town,(Object){MARKET,15,5}));
    CHECK(day_build(&day,&town,(Object){JUICE_BAR,9,5}));
    CHECK(day_valid(&day) && day_recipe(&day,APPLE));
}

static void lesson(int krabs_xp)
{
    access.open[TOY_TREE] = access.open[TOY_BUSH] = access.open[TOY_SEED] = false;
    access.open[TOY_JUICE] = false;
    CHECK(!toy_can_start(&kitchen,&day,&access,9115));
    // 2070, 2072 and 2074: cinnamon, bake and collect, serve.
    snickerdoodles();
    CHECK(!serve(9101,3046).learned);
    // 2078: Krabs' holiday order leaves his ordinary meal and bonus stream alone.
    snickerdoodles();
    ToyResult krabs = serve(9101,TOY_KRABS);
    CHECK(krabs.paid.coins == 25 && krabs.paid.xp == krabs_xp && !krabs.paid.jelly);
    // 2080 and 2080999/2081999: one purchase, then free regrowth.
    access.open[TOY_TREE] = true;
    start(10010);
    CHECK(act(TOY_CANCEL,10010,0).status == TOY_REFUSED);
    CHECK(toy_step(&kitchen,&access,1800*SIM_HZ));
    CHECK(collect(10010) == 6 && kitchen.batch[TOY_TREE].ticks == 1800*SIM_HZ);
    make(9102);
    CHECK(toy_stock(&kitchen,10010) == 3 && !serve(9102,TOY_FRAN).learned);
    // 2082, 2084 and 2086
    for (int i = 0; i < 5; ++i) {
        snickerdoodles();
        CHECK(!serve(9101,elves[i]).learned);
    }
    cheer();
    CHECK(!kitchen.misses && !kitchen.learned);
    // 2088: two separate Seed Shop purchases and the café lesson.
    access.open[TOY_SEED] = true;
    make(9115);
    make(9107);
    make(9008);
    CHECK(!toy_can_start(&kitchen,&day,&access,9103));
    make(9115);
    CHECK(!toy_can_start(&kitchen,&day,&access,9103));
    CHECK(town_level(day.kitchen.xp).number == 8);
    access.lesson = true;
}

static void play(void)
{
    setup();
    day.random = 0x9e3779b9u ^ 113; // First Brittle still at level 8; first bush yields three
    FirstDay before = day;
    lesson(11);
    make(9103);
    CHECK(town_level(day.kitchen.xp).number == 8);
    CHECK(!toy_stock(&kitchen,9008) && !toy_stock(&kitchen,9115) && !toy_stock(&kitchen,9107));
    // 2090 and 2092: keep serving even after leaving and returning to the panel.
    int servings = 0, learned = 0;
    while (kitchen.learned != TOY_ALL) {
        CHECK(servings < 33);
        if (servings) brittle();
        if (kitchen.misses == 2) reenter();
        ToyResult result = serve(9103,elves[servings%5]);
        if (result.learned) {
            CHECK(toy_learned(&kitchen,result.learned) && !kitchen.misses);
            ++learned;
        }
        ++servings;
    }
    CHECK(learned == 11 && servings == 25);
    for (int i = 0; i < 11; ++i) CHECK(toy_learned(&kitchen,book[i]));
    CHECK(!day_built(&day,JUICE_LOT) && !day_recipe(&day,APPLE));
    CHECK(!memcmp(&before.wishes,&day.wishes,sizeof day.wishes) && before.random == day.random);
    CHECK(!memcmp(before.kitchen.stock,day.kitchen.stock,sizeof day.kitchen.stock));
    CHECK(!memcmp(before.kitchen.jobs,day.kitchen.jobs,sizeof day.kitchen.jobs));
    CHECK(!memcmp(&before.season,&day.season,sizeof day.season) && !day.learned[0] && !day.learned[1]);
    reenter();

    // 2092111/2093111: no earlier harvest. The first three cover sauce alone.
    CHECK(!toy_can_start(&kitchen,&day,&access,10011));
    access.open[TOY_BUSH] = true;
    start(10011);
    CHECK(toy_step(&kitchen,&access,1800*SIM_HZ));
    CHECK(collect(10011) == 3);
    make(9107);
    CHECK(!toy_can_start(&kitchen,&day,&access,9122));
    // Optional cooking keeps the supplied level and station gates after 2092.
    CHECK(day_credit(&day,(Payout){.xp=4775-day.kitchen.xp}));
    access.open[TOY_JUICE] = true;
    CHECK(!toy_can_start(&kitchen,&day,&access,9122));
    open_juice();
    make(9122);
    CHECK(!toy_stock(&kitchen,10011));
    make(9107);
    make(9108);
    make(9110);
    make(9115);
    CHECK(toy_step(&kitchen,&access,1800*SIM_HZ));
    CHECK(collect(10011) >= 3);
    CHECK(!toy_can_start(&kitchen,&day,&access,9127));
    CHECK(day_credit(&day,(Payout){.xp=6150-day.kitchen.xp}));
    make(9127);
    CHECK(!serve(9122,TOY_FRAN).learned && !serve(9127,3050).learned);
    CHECK(!kitchen.misses && kitchen.learned == TOY_ALL && day_valid(&day));
}

// Seed 165: Bread Pudding is the only known recipe. Reproduce the review's
// full Vanilla stack using actual jobs, then finish the book after re-entry.
static void pudding(bool fast)
{
    setup();
    day.random = 0x9e3779b9u ^ 165;
    day.kitchen.coins = 18000;
    lesson(6);
    start(9103);
    start(9115);
    CHECK(toy_step(&kitchen,&access,toy_ticks(9103)) && collect(9103) == 1);
    CHECK(serve(9103,3047).learned == 9104 && kitchen.serial == 100);
    CHECK(collect(9115) == 1);
    int slot = job_slot(OVEN,0);
    for (int i = 0; i < 352; ++i) {
        CHECK(day_start(&day,slot,TOAST));
        int ticks = day.kitchen.jobs[slot].ticks/(fast ? 20 : 1);
        day_production_step(&day,ticks,fast);
        toy_step(&kitchen,&access,ticks);
        CHECK(day_collect(&day,slot));
        if (i < 349) CHECK(day_sell(&day,TOAST,1));
    }
    for (int i = 0; i < 255; ++i) make(9117);
    make(9107);
    make(9106);
    make(9108);
    CHECK(day.kitchen.stock[TOAST] == 3 && day.kitchen.xp == 5059 && kitchen.learned == 1);
    start(9104);
    start(9117);
    CHECK(!toy_step(&kitchen,&access,1));
    refused(TOY_CANCEL,9104);
    CHECK(kitchen.serial == 619 && kitchen.batch[TOY_CAFE].ticks == 899);
    CHECK(toy_stock(&kitchen,9117) == 254 && !toy_stock(&kitchen,9107) && !day.kitchen.stock[TOAST]);
    access.left = 0;
    reenter();
    refused(TOY_CANCEL,9104);
    CHECK(!toy_step(&kitchen,&access,INT64_MAX));
    access.left = INT64_MAX;
    CHECK(toy_step(&kitchen,&access,899));
    refused(TOY_CANCEL,9104);
    CHECK(collect(9117) == 1 && toy_stock(&kitchen,9117) == 255);
    refused(TOY_CANCEL,9104);
    make(9107);
    CHECK(toy_step(&kitchen,&access,kitchen.batch[TOY_BAKERY].ticks) && collect(9104) == 1);
    make(9101);
    reenter();
    toy_step(&kitchen,&access,86400*SIM_HZ);
    CHECK(!serve(9101,3045).learned && !kitchen.misses);
    for (int i = 2; i <= 29; ++i) {
        brittle();
        serve(9103,3047);
        CHECK((kitchen.learned == TOY_ALL) == (i == 29));
    }
    CHECK(day_valid(&day) && !day_recipe(&day,APPLE) && !kitchen.batch[TOY_CAFE].did);
}

// Focused fixtures below vary a single field without replaying earlier quests.
static void stock(int did, int amount)
{
    const ToyRecipe *r = toy_recipe(did);
    CHECK(r && (unsigned)amount <= UINT8_MAX);
    kitchen.stock[r-toy_recipes] = amount;
}

static void supply(const ToyRecipe *r)
{
    for (int j = 0; j < 6 && r->needs[j].did; ++j) {
        ToyInput need = r->needs[j];
        if (need.did == 92) day.kitchen.stock[TOAST] = need.amount;
        else if (need.did == 10001) day.kitchen.stock[APPLE] = need.amount;
        else stock(need.did,need.amount);
    }
}

enum RefundTime { BEFORE_START, RUNNING, READY, AFTER_PICKUP };

// At 253/254/255, restoring all inputs plus the new unit leaves one spare
// space, fills the stack exactly, or would overflow it by one.
static void refund_case(const ToyRecipe *meal, const ToyRecipe *input, int initial, enum RefundTime when)
{
    kitchen = (ToyKitchen){.learned=TOY_ALL};
    supply(meal);
    stock(input->did,initial);
    ToyKitchen before = kitchen;
    Kitchen pantry = day.kitchen;
    int item = input->did, dish = meal->did;
    bool supplier_first = when == AFTER_PICKUP && initial < 255;
    if (supplier_first) start(item);
    start(dish);
    if (when == BEFORE_START) {
        done(TOY_CANCEL,dish,0);
        if (initial == 255) {
            CHECK(!toy_can_start(&kitchen,&day,&access,item));
            refused(TOY_START,item);
        } else make(item);
    } else {
        if (!supplier_first) start(item);
        if (when >= READY) {
            access.open[meal->station] = false; // Even if the meal cooks faster
            CHECK(toy_step(&kitchen,&access,toy_ticks(item)));
            access.open[meal->station] = true;
        }
        if (when == AFTER_PICKUP) CHECK(collect(item) == 1);
        access.open[input->station] = false; // The reservation survives closure.
        if (initial == 255) refused(TOY_CANCEL,dish);
        else done(TOY_CANCEL,dish,0);
        access.open[input->station] = true;
        if (initial == 255 && when == RUNNING) {
            done(TOY_CANCEL,item,0);
            done(TOY_CANCEL,dish,0);
            CHECK(day.kitchen.coins == pantry.coins);
        } else {
            if (when == RUNNING) CHECK(toy_step(&kitchen,&access,toy_ticks(item)));
            if (when != AFTER_PICKUP) CHECK(collect(item) == 1);
            if (initial == 255) {
                refused(TOY_CANCEL,dish);
                CHECK(toy_step(&kitchen,&access,toy_ticks(dish)) && collect(dish) == 1);
                return;
            }
        }
    }
    if (initial < 255) ++before.stock[input-toy_recipes];
    CHECK(!memcmp(before.stock,kitchen.stock,sizeof kitchen.stock));
    CHECK(!memcmp(pantry.stock,day.kitchen.stock,sizeof pantry.stock));
}

static void fruit_refund(const ToyRecipe *meal, const ToyRecipe *plant)
{
    kitchen = (ToyKitchen){.learned=TOY_ALL};
    int fruit = plant->did;
    start(fruit);
    supply(meal);
    stock(fruit,255);
    for (int ready = 0; ready <= 1; ++ready) {
        if (ready) CHECK(toy_step(&kitchen,&access,toy_ticks(fruit)));
        start(meal->did);
        done(TOY_CANCEL,meal->did,0);
        CHECK(toy_stock(&kitchen,fruit) == 255);
    }
    refused(TOY_COLLECT,fruit);
    int yield = kitchen.fruit[plant->station-TOY_TREE];
    stock(fruit,255-yield);
    CHECK(collect(fruit) == yield && toy_stock(&kitchen,fruit) == 255);
    CHECK(toy_step(&kitchen,&access,toy_ticks(fruit)));
    refused(TOY_COLLECT,fruit);

    // Harvest first instead. Only the collected fruit counts against a
    // refund, even though a new crop is already growing on this plant.
    for (int total = 254; total <= 256; ++total) {
        yield = kitchen.fruit[plant->station-TOY_TREE];
        stock(fruit,total-yield);
        start(meal->did);
        CHECK(collect(fruit) == yield);
        if (total > 255) {
            refused(TOY_CANCEL,meal->did);
            CHECK(toy_step(&kitchen,&access,toy_ticks(meal->did)) && collect(meal->did) == 1);
        } else {
            done(TOY_CANCEL,meal->did,0);
            CHECK(toy_stock(&kitchen,fruit) == total);
        }
        CHECK(toy_step(&kitchen,&access,kitchen.batch[plant->station].ticks));
    }
}

static void cross_station(void)
{
    setup();
    day.kitchen.xp = 7975;
    day.kitchen.coins = 50000;
    open_juice();
    access.lesson = true;
    int ingredients = 0, fruit = 0;
    for (int i = 0; i < TOY_PRODUCTS; ++i) {
        const ToyRecipe *meal = &toy_recipes[i];
        for (int j = 0; j < 6 && meal->needs[j].did; ++j) {
            const ToyRecipe *input = toy_recipe(meal->needs[j].did);
            if (!input || input->station == meal->station) continue;
            if (input->station >= TOY_TREE) {
                fruit_refund(meal,input);
                ++fruit;
                continue;
            }
            for (int n = 253; n <= 255; ++n)
                for (int when = BEFORE_START; when <= AFTER_PICKUP; ++when)
                    refund_case(meal,input,n,when);
            ++ingredients;
        }
    }
    CHECK(ingredients == 31 && fruit == 4 && day_valid(&day));
}

// Two dishes share Sugar. Only the first refund fits alongside the paid
// Sugar batch. Another paid batch at that same station reserves its own DID.
static void stacked(void)
{
    setup();
    day.kitchen.xp = 7975;
    day.kitchen.coins = 18000;
    open_juice();
    access.lesson = true;
    kitchen.learned = TOY_ALL >> 1;
    kitchen.misses = 2;
    supply(toy_recipe(9121));
    supply(toy_recipe(9123));
    stock(9107,255);
    stock(9108,2);
    stock(9117,255);
    stock(9106,254);
    stock(9103,2);
    access.unit = TOY_FRAN;
    access.wish = 9103;
    day.kitchen.coins = INT_MAX-82;
    CHECK(act(TOY_SERVE,9103,TOY_FRAN).status == TOY_OWED && kitchen.owed_recipe == 9127);
    ToyKitchen owed = kitchen;
    start(9121);
    start(9123);
    start(9107);
    start(9106);
    done(TOY_CANCEL,9123,0);
    CHECK(toy_stock(&kitchen,9107) == 254);
    refused(TOY_CANCEL,9121);
    done(TOY_CANCEL,9107,0);
    start(9114);
    done(TOY_CANCEL,9121,0);
    CHECK(!memcmp(owed.stock,kitchen.stock,sizeof kitchen.stock));
    CHECK(kitchen.owed_bonus == owed.owed_bonus && kitchen.random == owed.random);
    CHECK(serve(9103,TOY_FRAN).learned == 9127 && kitchen.random == owed.random);
    CHECK(toy_step(&kitchen,&access,toy_ticks(9106)));
    CHECK(collect(9106) == 1 && collect(9114) == 1 && toy_stock(&kitchen,9106) == 255);
}

static void clocks(void)
{
    CHECK(toy_ticks(9101) == 30*SIM_HZ && toy_ticks(9102) == 60*SIM_HZ);
    CHECK(toy_ticks(9103) == 120*SIM_HZ && toy_ticks(9127) == 1440*SIM_HZ);
    CHECK(!toy_ticks(92) && !toy_ticks(10001) && !toy_ticks(40006));
    for (int fast = 0; fast <= 1; ++fast) {
        setup();
        int slot = job_slot(OVEN,0);
        CHECK(day_start(&day,slot,TOAST));
        start(9106);
        start(9108);
        access.open[TOY_CAFE] = false;
        access.left = 4*SIM_HZ;
        CHECK(!toy_step(&kitchen,&access,-1));
        CHECK(!toy_step(&kitchen,&access,0));
        day_advance(&day,2*SIM_HZ,fast);
        CHECK(!toy_step(&kitchen,&access,2*SIM_HZ));
        CHECK(day.kitchen.jobs[slot].ticks == (fast ? 0 : 28*SIM_HZ));
        CHECK(kitchen.batch[TOY_BAKERY].ticks == 28*SIM_HZ);
        CHECK(kitchen.batch[TOY_CAFE].ticks == 30*SIM_HZ);
        CHECK(!toy_step(&kitchen,&access,INT64_MAX));
        CHECK(!access.left && kitchen.batch[TOY_BAKERY].ticks == 26*SIM_HZ);
        reenter();
        ToyKitchen paused = kitchen;
        CHECK(!toy_step(&kitchen,&access,INT64_MAX));
        CHECK(act(TOY_CANCEL,9106,0).status == TOY_REFUSED);
        CHECK(act(TOY_START,9100,0).status == TOY_REFUSED);
        CHECK(!memcmp(&kitchen,&paused,sizeof paused));
        access.open[TOY_CAFE] = true;
        access.left = 26*SIM_HZ;
        CHECK(toy_step(&kitchen,&access,INT64_MAX) && !access.left);
        CHECK(act(TOY_COLLECT,9106,0).status == TOY_REFUSED);
        access.left = INT64_MAX;
        CHECK(act(TOY_CANCEL,9106,0).status == TOY_REFUSED);
        CHECK(collect(9106) == 1 && kitchen.batch[TOY_CAFE].ticks == 4*SIM_HZ);
        CHECK(toy_step(&kitchen,&access,4*SIM_HZ) && collect(9108) == 1);
        CHECK(day_valid(&day));
    }
}

static void harvests(void)
{
    // First random percentiles 0,49,50,74,75,89,90,99.
    static const unsigned seeds[] = {148,36,22,18,4,10,33,72};
    setup();
    for (int i = 0; i < 8; ++i) {
        for (int did = 10010; did <= 10011; ++did) {
            day.kitchen.coins = 900;
            kitchen = (ToyKitchen){.random=seeds[i]};
            start(did);
            CHECK(!day.kitchen.coins && toy_step(&kitchen,&access,1800*SIM_HZ));
            int amount = did == 10010 ? 6+i/2 : 3+(i >= 4);
            stock(did,UINT8_MAX-amount+1);
            ToyKitchen kept = kitchen;
            CHECK(act(TOY_COLLECT,did,0).status == TOY_REFUSED);
            CHECK(!memcmp(&kept,&kitchen,sizeof kept));
            stock(did,0);
            CHECK(collect(did) == amount);
        }
    }
    // A single four-fruit harvest covers both recipes.
    day.kitchen.xp = 6150;
    day.kitchen.coins = 15000;
    open_juice();
    access.lesson = true;
    kitchen.learned = TOY_ALL;
    make(9107);
    make(9122);
    make(9108);
    make(9110);
    make(9115);
    make(9107);
    make(9127);
    CHECK(!toy_stock(&kitchen,10011));
}

static void cancellations(void)
{
    setup();
    day.kitchen.xp = 1874;
    CHECK(!toy_can_start(&kitchen,&day,&access,9108));
    day.kitchen.xp = 1875;
    access.coins_held = 2999;
    CHECK(act(TOY_START,9108,0).status == TOY_REFUSED);
    access.coins_held = 2998;
    start(9108);
    day.kitchen.coins = INT_MAX-1;
    CHECK(act(TOY_CANCEL,9108,0).status == TOY_REFUSED && !toy_stock(&kitchen,9108));
    day.kitchen.coins = 2998;
    done(TOY_CANCEL,9108,0);
    CHECK(day.kitchen.coins == 3000 && act(TOY_CANCEL,9108,0).status == TOY_REFUSED);
    access.coins_held = 0;
    access.lesson = true;
    stock(9107,1);
    stock(9115,2);
    day.kitchen.stock[SEA_SALT] = 9;
    CHECK(!toy_can_start(&kitchen,&day,&access,9103)); // No Salt of the Sea
    make(9008);
    stock(9115,1);
    CHECK(!toy_can_start(&kitchen,&day,&access,9103));
    stock(9115,2);
    start(9103);
    CHECK(day.kitchen.stock[SEA_SALT] == 9);
    day.kitchen.stock[SEA_SALT] = 0;
    stock(9115,UINT8_MAX-1);
    CHECK(act(TOY_CANCEL,9103,0).status == TOY_REFUSED);
    CHECK(!toy_stock(&kitchen,9008) && !toy_stock(&kitchen,9107));
    stock(9115,0);
    done(TOY_CANCEL,9103,0);
    CHECK(toy_stock(&kitchen,9008) == 1 && toy_stock(&kitchen,9107) == 1 && toy_stock(&kitchen,9115) == 2);

    // Three slices beyond a current Lunch for Two and one queued wish.
    day.kitchen.xp = 7975;
    kitchen.learned = TOY_ALL;
    stock(9117,1);
    stock(10010,1);
    day.wishes[KRABS].food = day.wishes[SPONGEBOB].food = TOAST;
    day.wishes[PATRICK] = (Wish){TOAST,10,1};
    day.kitchen.stock[TOAST] = 5;
    unsigned pair = (1u << KRABS) | (1u << SPONGEBOB);
    TownRequest lunch = request_preview(&day,pair,NULL);
    CHECK(day_request_accept(&day,pair,lunch) && day_valid(&day));
    CHECK(!toy_can_start(&kitchen,&day,&access,9104));
    day.kitchen.stock[TOAST] = 6;
    access.toast_held = 1;
    CHECK(!toy_can_start(&kitchen,&day,&access,9104));
    access.toast_held = 0;
    start(9104);
    CHECK(day.kitchen.stock[TOAST] == 3 && request_progress(&day) == 0);
    day.kitchen.stock[TOAST] = day_stock_limit(&day,TOAST);
    CHECK(act(TOY_CANCEL,9104,0).status == TOY_REFUSED && !toy_stock(&kitchen,10010));
    day.kitchen.stock[TOAST] -= 3;
    done(TOY_CANCEL,9104,0);
    CHECK(day.kitchen.stock[TOAST] == day_stock_limit(&day,TOAST));
    CHECK(toy_stock(&kitchen,10010) == 1);
    make(9104);
    CHECK(day.kitchen.stock[TOAST] == day_stock_limit(&day,TOAST)-3 && !toy_stock(&kitchen,10010));
    CHECK(day_request_cancel(&day) && day_valid(&day));

    // A real Juice Bar and Apple entitlement are independently required.
    day.kitchen.coins = 18000;
    open_juice();
    make(9108);
    make(9110);
    make(9111);
    make(9114);
    CHECK(!toy_can_start(&kitchen,&day,&access,9120));
    day.kitchen.stock[APPLE] = 1;
    day.construction[MARKET_LOT] = 1;
    CHECK(!toy_can_start(&kitchen,&day,&access,9120));
    day.construction[MARKET_LOT] = 0;
    access.apple_held = 1;
    CHECK(!toy_can_start(&kitchen,&day,&access,9120));
    access.apple_held = 0;
    start(9120);
    CHECK(!day.kitchen.stock[APPLE]);
    day.kitchen.stock[APPLE] = day_stock_limit(&day,APPLE);
    CHECK(act(TOY_CANCEL,9120,0).status == TOY_REFUSED);
    day.kitchen.stock[APPLE] = 0;
    day.construction[MARKET_LOT] = 1;
    CHECK(act(TOY_CANCEL,9120,0).status == TOY_REFUSED);
    day.construction[MARKET_LOT] = 0;
    done(TOY_CANCEL,9120,0);
    CHECK(day.kitchen.stock[APPLE] == 1);
    make(9120);
    CHECK(!day.kitchen.stock[APPLE] && day_valid(&day));
}

static void counters(void)
{
    setup();
    day.kitchen.xp = 7975;
    day.kitchen.stock[TOAST] = 3;
    CityHome home = {.id=CITY_DYNAMIC,.fish=CITY_DYNAMIC+1,.phase=HOUSE_STROLL,
                     .wish={.offer=7,.food=TOAST,.wait=5}};
    City city = {.attached=true,.homes=&home,.home_count=1};
    access.city = &city;
    CHECK(!toy_can_start(&kitchen,&day,&access,9108)); // Another town
    city.story = &day;
    kitchen.learned = 1;
    stock(9107,1);
    stock(9117,1);
    stock(10010,1);
    CHECK(!toy_can_start(&kitchen,&day,&access,9104)); // Queued
    home.wish.wait = 0;
    CHECK(!toy_can_start(&kitchen,&day,&access,9104)); // Current
    CounterPortion *held = &city.counters[COUNTER_BAKERY-1][0];
    *held = (CounterPortion){TOAST,home.fish,home.wish.offer};
    CHECK(counter_assigned(&city,home.fish) == COUNTER_BAKERY);
    start(9104); // The counter already has this diner's portion
    day.kitchen.stock[TOAST] = city_stock_limit(&city,&day,TOAST)-3;
    CHECK(act(TOY_CANCEL,9104,0).status == TOY_REFUSED);
    --day.kitchen.stock[TOAST];
    done(TOY_CANCEL,9104,0);
    CHECK(day.kitchen.stock[TOAST]+counter_held(&city,TOAST) == city_stock_limit(&city,&day,TOAST));
    CHECK(held->food == TOAST && held->offer == 7 && held->fish == home.fish);
    access.city = NULL;
}

static void blocked(void)
{
    setup();
    day.kitchen.xp = 2324;
    day.jelly = INT_MAX;
    CHECK(!toy_can_start(&kitchen,&day,&access,10010)); // Placement XP crosses level 9
    start(9107);
    CHECK(toy_step(&kitchen,&access,30*SIM_HZ));
    CHECK(act(TOY_COLLECT,9107,0).status == TOY_REFUSED && !toy_stock(&kitchen,9107));
    day.jelly -= 5;
    day.kitchen.coins = INT_MAX-249;
    CHECK(act(TOY_COLLECT,9107,0).status == TOY_REFUSED && day.kitchen.xp == 2324);
    --day.kitchen.coins;
    CHECK(collect(9107) == 1 && day.kitchen.coins == INT_MAX && day.jelly == INT_MAX);

    // Last unknown recipe, third qualifying order, a six-jelly bonus and a
    // simultaneous level reward. Neither the base pay nor a partial award fits.
    setup();
    day.kitchen.xp = 2324;
    day.jelly = INT_MAX-10;
    kitchen.random = 152;
    kitchen.learned = TOY_ALL >> 1;
    kitchen.misses = 2;
    stock(9103,2);
    stock(9101,1);
    access.unit = TOY_FRAN;
    access.wish = 9103;
    CHECK(act(TOY_SERVE,9103,3046).status == TOY_REFUSED);
    CHECK(act(TOY_SERVE,9101,3045).status == TOY_REFUSED && kitchen.random == 152);
    FirstDay before = day;
    CHECK(act(TOY_SERVE,9103,3045).status == TOY_OWED);
    CHECK(!memcmp(&before,&day,sizeof day));
    CHECK(kitchen.owed_recipe == 9127 && kitchen.owed_bonus == 5 && kitchen.misses == 2);
    CHECK(!toy_learned(&kitchen,9127) && toy_stock(&kitchen,9103) == 2);
    ToyKitchen owed = kitchen;
    CHECK(act(TOY_SERVE,9103,3045).status == TOY_OWED);
    access.wish = 9101;
    CHECK(act(TOY_SERVE,9101,3045).status == TOY_REFUSED);
    access.wish = 9103;
    access.unit = 3046;
    CHECK(act(TOY_SERVE,9103,3046).status == TOY_REFUSED);
    access.unit = TOY_FRAN;
    access.left = 0;
    CHECK(act(TOY_SERVE,9103,3045).status == TOY_REFUSED);
    CHECK(!memcmp(&owed,&kitchen,sizeof owed));
    reenter();
    access.left = INT64_MAX;
    --day.jelly;
    day.kitchen.coins = INT_MAX-332; // Needs 83 + 250
    CHECK(act(TOY_SERVE,9103,3045).status == TOY_OWED);
    CHECK(!memcmp(&owed,&kitchen,sizeof owed));
    --day.kitchen.coins;
    ToyResult result = done(TOY_SERVE,9103,3045);
    CHECK(result.learned == 9127 && result.paid.jelly == 6 && result.paid.xp == 1);
    CHECK(day.kitchen.coins == INT_MAX && day.jelly == INT_MAX && day.kitchen.xp == 2325);
    CHECK(kitchen.random == owed.random && !kitchen.owed_dish && toy_stock(&kitchen,9103) == 1);
    CHECK(!kitchen.misses && kitchen.learned == TOY_ALL);

    // An ordinary miss is owed too. Intervening harvest draws cannot change it.
    setup();
    kitchen.random = 72; // 99%
    stock(9103,1);
    access.wish = 9103;
    access.unit = TOY_FRAN;
    day.kitchen.coins = INT_MAX;
    CHECK(act(TOY_SERVE,9103,3045).status == TOY_OWED);
    CHECK(!kitchen.owed_recipe && !kitchen.misses);
    int bonus = kitchen.owed_bonus;
    start(10010);
    CHECK(toy_step(&kitchen,&access,1800*SIM_HZ) && collect(10010) >= 6);
    uint32_t random = kitchen.random;
    result = done(TOY_SERVE,9103,3045);
    CHECK(!result.learned && kitchen.misses == 1 && kitchen.random == random);
    CHECK(bonus == 1 ? result.paid.xp == 46 : bonus == 2 ? result.paid.xp == 31 :
          bonus == 3 ? result.paid.xp == 16 : result.paid.jelly == (bonus == 4 ? 3 : 6));

    // An unpaid Cheer does not consume an item or clear the visitor's mood.
    access.cheer_quest = 2084;
    done(TOY_HANDOFF,0,TOY_FRAN);
    stock(9100,1);
    kitchen.random = 9816;
    day.kitchen.xp = INT_MAX;
    CHECK(act(TOY_SERVE,9100,TOY_FRAN).status == TOY_OWED);
    CHECK(toy_irritable(&kitchen,TOY_FRAN) && kitchen.owed_bonus == 1 && toy_stock(&kitchen,9100));
    day.kitchen.xp -= 45;
    CHECK(done(TOY_SERVE,9100,TOY_FRAN).paid.xp == 45);
    CHECK(!toy_irritable(&kitchen,TOY_FRAN) && kitchen.misses == 1 && day.kitchen.xp == INT_MAX);
}

static void bonus_table(void)
{
    // Percentiles on either side of every table 104 boundary, group then value.
    static const struct { unsigned seed; int xp, jelly; } cases[] = {
        {6405,45,0}, {9816,45,0}, {1473,30,0}, {26132,30,0}, {10682,15,0}, // 0/0, 96/22,23,54,55
        {14837,0,3}, {10054,0,6}, {13811,0,6} // 97/65, 97/66, 99/99
    };
    setup();
    for (unsigned i = 0; i < sizeof cases/sizeof *cases; ++i) {
        kitchen = (ToyKitchen){.random=cases[i].seed};
        stock(9101,1);
        ToyResult result = serve(9101,3046);
        CHECK(result.paid.xp == cases[i].xp+1 && result.paid.jelly == cases[i].jelly);
        CHECK(!kitchen.misses && !kitchen.learned);
        kitchen = (ToyKitchen){.random=cases[i].seed};
        stock(9101,1);
        result = serve(9101,TOY_KRABS);
        CHECK(result.paid.xp == cases[i].xp/3+1 && result.paid.jelly == cases[i].jelly/3);
    }
}

// Find a seed for each first draw. Check all 100 buckets, including holes
// in the book, and each uniformly selected position after two misses.
static unsigned seed_for(unsigned value, unsigned range)
{
    for (uint32_t seed = 1; seed < 10000; ++seed) {
        uint32_t x = seed;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        if (x <= UINT32_MAX-UINT32_MAX%range && (x-1)%range == value) return seed;
    }
    CHECK(false);
    return 0;
}

static void chances(void)
{
    setup();
    for (int known = 0; known <= 11; ++known) {
        int mask = 0, missing[11], n = 0;
        for (int i = 0; i < known; ++i) mask |= 1 << (i*3%11);
        for (int i = 0; i < 11; ++i) if (!(mask & (1 << i))) missing[n++] = book[i];
        for (int i = 0; i < 100+n; ++i) {
            bool third = i >= 100;
            kitchen = (ToyKitchen){.learned=mask,.misses=third ? 2 : 0,
                                   .random=third ? seed_for(i-100,n) : seed_for(i,100)};
            int dish = known ? book[0] : 9103;
            stock(dish,1);
            int index = third ? i-100 : i/3;
            ToyResult result = serve(dish,TOY_FRAN);
            CHECK(result.learned == (index < n ? missing[index] : 0));
            CHECK(kitchen.misses == (!result.learned && n));
        }
    }

    // A real stream with two misses before *each* discovery. No seeding between orders.
    setup();
    kitchen.random = 78;
    access.lesson = true;
    for (int i = 1; i <= 33; ++i) {
        brittle();
        if (!(i%3)) reenter();
        ToyResult result = serve(9103,3050);
        CHECK((result.learned != 0) == (i%3 == 0) && kitchen.misses == i%3);
        CHECK((kitchen.learned == TOY_ALL) == (i == 33));
    }
}

static void all_recipes(void)
{
    setup();
    CHECK(sizeof(ToyKitchen) == 88 && sizeof(ToyBatch) == 4);
    CHECK(!strcmp(toy_recipe(9008)->name,"Salt of the Sea"));
    CHECK(toy_recipe(9103)->level == 13 && toy_recipe(9103)->source == 9046);
    CHECK(!toy_recipe(9201) && !toy_recipe(SEA_SALT)); // Chocolates and ordinary food
    CHECK(!toy_recipe(91009) && !toy_recipe(-1));
    day.kitchen.coins = 50000;
    day.kitchen.xp = 7975;
    open_juice();
    access.lesson = true;
    for (int i = 0; i < TOY_PRODUCTS; ++i) {
        const ToyRecipe *r = &toy_recipes[i];
        CHECK(toy_recipe(r->did) == r && toy_ticks(r->did) > 0 && toy_ticks(r->did) <= UINT16_MAX);
        if (r->station >= TOY_TREE) continue;
        kitchen = (ToyKitchen){0};
        supply(r);
        bool discovery = r->did == 9104 || r->did == 9105 || r->did >= 9119;
        CHECK(toy_can_start(&kitchen,&day,&access,r->did) == !discovery);
        if (discovery) kitchen.learned = TOY_ALL;
        access.open[r->station] = false;
        CHECK(act(TOY_START,r->did,0).status == TOY_REFUSED);
        access.open[r->station] = true;
        make(r->did);
        if (discovery) {
            for (int j = 0; j < 11; ++j)
                if (r->did == book[j]) kitchen.learned = 1u << j;
            kitchen.misses = 2;
            ToyResult result = serve(r->did,3048);
            CHECK(result.learned && result.learned != r->did);
        }
    }
    CHECK(day_valid(&day));
}

static void invalid(void)
{
    setup();
    // Unsupported snapshots from before output reservations. Never advance
    // or repair one in place, even if the supplier is still running.
    for (int ticks = 0; ticks <= 1; ++ticks) {
        kitchen.batch[TOY_CAFE] = (ToyBatch){9117,ticks};
        stock(9117,255);
        CHECK(!toy_valid(&kitchen) && !toy_can_start(&kitchen,&day,&access,9106));
        refused(TOY_COLLECT,9117);
        refused(TOY_CANCEL,9117);
        CHECK(!toy_step(&kitchen,&access,1) && access.left == INT64_MAX);
        CHECK(kitchen.batch[TOY_CAFE].ticks == ticks);
        stock(9117,254);
        CHECK(toy_valid(&kitchen));
    }
    kitchen = (ToyKitchen){0};
    CHECK(!toy_valid(NULL));
    CHECK(!toy_valid(&(ToyKitchen){.learned=TOY_ALL+1}));
    CHECK(!toy_valid(&(ToyKitchen){.learned=TOY_ALL,.misses=1}));
    CHECK(!toy_valid(&(ToyKitchen){.misses=3}));
    CHECK(!toy_valid(&(ToyKitchen){.batch[TOY_CAFE]={9108,901}}));
    CHECK(!toy_valid(&(ToyKitchen){.batch[TOY_GRILL]={9101,1}}));
    CHECK(!toy_valid(&(ToyKitchen){.batch[TOY_BUSH]={10011,9},.fruit={0,5}}));
    CHECK(!toy_valid(&(ToyKitchen){.wave=1,.irritable=3}));
    CHECK(!toy_valid(&(ToyKitchen){.owed_dish=9103,.owed_unit=3045,.owed_bonus=1}));
    stock(9103,1);
    access.unit = 3049;
    access.wish = 9103;
    CHECK(act(TOY_SERVE,9103,3049).status == TOY_REFUSED);
    access.unit = 3005;
    CHECK(act(TOY_SERVE,9103,3005).status == TOY_REFUSED);
    kitchen.owed_dish = 9103;
    kitchen.owed_unit = 3045;
    kitchen.owed_bonus = 6;
    CHECK(!toy_valid(&kitchen));
    kitchen.owed_bonus = 3;
    kitchen.misses = 2;
    CHECK(!toy_valid(&kitchen));
    kitchen.owed_recipe = 9103;
    CHECK(!toy_valid(&kitchen));
    kitchen.owed_recipe = 9104;
    CHECK(toy_valid(&kitchen));
    kitchen.learned = 1;
    CHECK(!toy_valid(&kitchen));
}

int main(void)
{
    play();
    pudding(false);
    pudding(true);
    clocks();
    harvests();
    cancellations();
    cross_station();
    stacked();
    counters();
    blocked();
    bonus_table();
    chances();
    all_recipes();
    invalid();
    return 0;
}
