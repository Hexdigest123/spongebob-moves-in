#include "core/city_internal.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr,"%s:%d: CHECK failed: %s\n",__FILE__,__LINE__,#cond); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

// Isolate production from the land, population and construction fixtures.
static FirstDay day;
static City city;
static CityBranch grill;
static const CityId id = CITY_DYNAMIC;

static void setup(void)
{
    day_init(&day);
    day.lots[PINEAPPLE_LOT] = (Cell){13,21};
    grill = (CityBranch){.id=id, .station=GRILL, .number=2, .slots=2};
    for (int i = 0; i < BRANCH_JOB_COUNT; ++i) grill.jobs[i].food = -1;
    city = (City){.story=&day, .attached=true, .branches=&grill, .branch_count=1, .branch_capacity=1};
    CHECK(branch_jobs_valid(&day,&grill));
}

static void shared_pantry(void)
{
    setup();
    Kitchen *k = &day.kitchen;
    int original = job_slot(GRILL,0);
    CHECK(!branch_can_start(&city,id,0,BUN) && !branch_start(&city,id,1,TOMATO));
    CHECK(!branch_start(&city,id+1,0,PATTY) && !branch_start(&city,id,original,PATTY));
    CHECK(!branch_start(&city,id,-1,PATTY) && !branch_start(&city,id,2,PATTY));
    CHECK(!branch_start(&city,id,0,-1) && !branch_start(&city,id,0,FOOD_COUNT));
    k->coins = 5;
    CHECK(branch_can_start(&city,id,0,PATTY) && day_start(&day,original,PATTY));
    CHECK(!branch_start(&city,id,0,PATTY) && !k->coins && grill.jobs[0].food == -1);
    k->coins = 10;
    CHECK(branch_start(&city,id,0,PATTY) && !branch_start(&city,id,0,PATTY));
    CHECK(k->coins == 5 && branch_start(&city,id,1,KETCHUP) && k->stock[TOMATO] == 1);
    CHECK(!day_start(&day,job_slot(GRILL,1),KETCHUP));
    CHECK(!branch_collect(&city,id,0) && !branch_discard(&city,id,1,KETCHUP));
    CHECK(branch_jobs_step(&grill,30*SIM_HZ,false));
    CHECK(k->jobs[original].ticks == 30*SIM_HZ && !branch_start(&city,id,0,PATTY));
    CHECK(branch_collect(&city,id,1) && branch_collect(&city,id,0));
    CHECK(!branch_collect(&city,id,0) && !branch_collect(&city,id,1));
    CHECK(k->coins == 5 && k->xp == 2 && !day.harvests);
    CHECK(branch_start(&city,id,1,BURGER));
    CHECK(!k->stock[PATTY] && !k->stock[KETCHUP] && !k->stock[TOMATO] && k->stock[BUN] == 6);
    CHECK(!day.harvests && day.jelly == 10 && k->coins == 5 && k->xp == 2);
    CHECK(branch_jobs_step(&grill,INT_MAX,true) && branch_collect(&city,id,1));
    CHECK(!day.harvests && k->xp == 14 && k->coins == 5 && k->stock[BURGER] == 1);
    CHECK(!branch_start(&city,id,0,JELLY_PATTY));
    day.lots[NET_LOT] = (Cell){12,11};
    day.jelly_toast_made = day.jelly = 1;
    CHECK(branch_can_start(&city,id,0,JELLY_PATTY));
    day.jelly = 0;
    CHECK(!branch_start(&city,id,0,JELLY_PATTY) && k->stock[BURGER] == 1);
    day.jelly = 1;
    CHECK(branch_start(&city,id,0,JELLY_PATTY) && !k->stock[BURGER] && !day.jelly);
    CHECK(!day.learned[0] && !day.learned[1] && !day.salads_made);
}

static void capacity(void)
{
    setup();
    Kitchen *k = &day.kitchen;
    int slot = job_slot(GRILL,0);
    CHECK(city_slots(NULL,&day,GRILL) == 2 && city_slots(&city,&day,GRILL) == 4);
    CHECK(city_stock_limit(&city,&day,BURGER) == 20 && city_stock_limit(&city,&day,PATTY) == 30);
    CHECK(city_stock_limit(&city,&day,TOMATO) == day_stock_limit(&day,TOMATO));
    CHECK(!city_stock_limit(&city,&day,-1) && !city_batch_fits(&city,&day,FOOD_COUNT));
    CHECK(!city_original_collect(&city,&day,JOB_COUNT) && !city_original_discard(&city,&day,-1,PATTY));
    k->jobs[slot] = (Job){PATTY,0};
    k->stock[PATTY] = day_stock_limit(&day,PATTY);
    CHECK(!day_batch_fits(&day,PATTY) && city_batch_fits(&city,&day,PATTY));
    CHECK(!city_original_discard(&city,&day,slot,PATTY));
    CHECK(city_original_collect(&city,&day,slot) && !city_original_collect(&city,&day,slot));
    CHECK(k->xp == 16 && k->coins == 120 && k->stock[PATTY] == 21); // Story bonus once.
    k->stock[PATTY] = 29;
    grill.jobs[0] = grill.jobs[1] = k->jobs[slot] = (Job){PATTY,0};
    CHECK(branch_collect(&city,id,0) && !branch_collect(&city,id,1));
    CHECK(!city_original_collect(&city,&day,slot) && !city_batch_fits(&city,&day,PATTY));
    CHECK(!branch_discard(&city,id,1,KETCHUP) && !city_original_discard(&city,&day,slot,KETCHUP));
    --k->stock[PATTY]; // Space freed while the discard confirmation was open.
    CHECK(!branch_discard(&city,id,1,PATTY) && !city_original_discard(&city,&day,slot,PATTY));
    ++k->stock[PATTY];
    CHECK(branch_discard(&city,id,1,PATTY) && !branch_discard(&city,id,1,PATTY));
    CHECK(city_original_discard(&city,&day,slot,PATTY) && !city_original_discard(&city,&day,slot,PATTY));
    CHECK(k->xp == 17 && k->stock[PATTY] == 30 && k->coins == 120);

    // The total slot count is independent of the legacy save's JOB_COUNT.
    CityBranch many[40];
    for (int i = 0; i < 40; ++i) {
        many[i] = grill;
        many[i].id = id+i;
    }
    city.branches = many;
    city.branch_count = city.branch_capacity = 40;
    CHECK(city_slots(&city,&day,GRILL) == 82 && city_stock_limit(&city,&day,BURGER) == 410);
    CHECK(stock_limit(CROUTONS,82) == 82*8 && !stock_limit(BURGER,-1));
    for (int food = 0; food < FOOD_COUNT; ++food) {
        int yield = recipes[food].yield, max = INT_MAX - INT_MAX%yield;
        CHECK(stock_limit(food,INT_MAX) == max);
        k->stock[food] = max-yield;
        CHECK(batch_fits(k,food,INT_MAX));
        ++k->stock[food];
        CHECK(!batch_fits(k,food,INT_MAX));
    }
}

static void rewards(void)
{
    setup();
    Kitchen *k = &day.kitchen;
    grill.jobs[1] = (Job){PATTY,0};
    k->xp = INT_MAX;
    CHECK(!branch_collect(&city,id,1) && !branch_discard(&city,id,1,PATTY));
    k->xp = 154;
    k->coins = INT_MAX;
    CHECK(!branch_collect(&city,id,1) && k->xp == 154);
    k->coins = 100;
    day.jelly = INT_MAX;
    CHECK(!branch_collect(&city,id,1) && !k->stock[PATTY] && grill.jobs[1].food == PATTY);
    day.jelly = 10;
    CHECK(branch_collect(&city,id,1) && !branch_collect(&city,id,1));
    CHECK(k->xp == 155 && k->coins == 215 && day.jelly == 20 && k->stock[PATTY] == 1);
}

static void upgrades(void)
{
    setup();
    int slot = job_slot(GRILL,0);
    CHECK(day_start(&day,slot,PATTY) && branch_start(&city,id,0,PATTY));
    CHECK(!kitchen_step(&day.kitchen,99) && !branch_jobs_step(&grill,137,false));
    Job *original = &day.kitchen.jobs[slot];
    grill.jobs[1] = (Job){KETCHUP,1};
    FirstDay stale = day;
    stale.jelly = 300;
    CHECK(!city_upgrade(&city,&stale,GRILL) && !city_original_collect(&city,&stale,slot));
    day.jelly = 49;
    CHECK(!city_upgrade(&city,&day,GRILL) && day.jelly == 49);
    CHECK(original->ticks == 801 && grill.jobs[0].ticks == 763);
    day.jelly = 300;
    for (int tier = 1; tier <= UPGRADE_LIMIT; ++tier) {
        int a = original->ticks, b = grill.jobs[0].ticks, old = 11-tier, balance = day.jelly;
        CHECK(city_upgrade(&city,&day,GRILL) && day.jelly == balance-upgrade_price(tier));
        CHECK(day.upgrades[GRILL] == tier && !day.upgrades[FARM]);
        CHECK(original->ticks == (a*(old-1)+old-1)/old);
        CHECK(grill.jobs[0].ticks == (b*(old-1)+old-1)/old);
        CHECK(grill.jobs[1].ticks == 1 && branch_jobs_valid(&day,&grill));
    }
    CHECK(!day.jelly && !city_upgrade(&city,&day,GRILL));
    CHECK(branch_jobs_step(&grill,1,false) && branch_collect(&city,id,1));
    CHECK(branch_start(&city,id,1,PATTY) && grill.jobs[1].ticks == 21*SIM_HZ);
}

static void multiple_grills(int count)
{
    setup();
    CityBranch extras[BRANCH_LIMIT-1];
    for (int i = 0; i < count-1; ++i) {
        extras[i] = grill;
        extras[i].number = i+2;
        extras[i].id = id+i;
    }
    city.branches = extras;
    city.branch_count = city.branch_capacity = count-1;
    CityBranch *last = &extras[count-2];
    day.kitchen.coins = 2*count*5;
    day.jelly = 60;
    last->opening = true;
    CHECK(!branch_jobs_valid(&day,last) && !city_branch_welcome(&city,last->id));
    CHECK(!city_upgrade(&city,&day,GRILL) && !branch_boost(&city,last->id,5) && day.jelly == 60);
    last->opening = false;
    int limit = 20+10*(count-1);
    CHECK(city_slots(&city,&day,GRILL) == 2*count && city_stock_limit(&city,&day,PATTY) == limit);
    CHECK(!city_suggest_branch(&city,PATTY));
    for (int i = 0; i < 2; ++i) CHECK(day_start(&day,job_slot(GRILL,i),PATTY));
    for (CityBranch *b = extras; b < last; ++b) {
        CHECK(city_suggest_branch(&city,PATTY) == b);
        for (int i = 0; i < 2; ++i) CHECK(branch_start(&city,b->id,i,PATTY));
    }
    CHECK(city_suggest_branch(&city,PATTY) == last && branch_start(&city,last->id,0,PATTY));
    CHECK(city_upgrade(&city,&day,GRILL) && day.jelly == 10);
    CHECK(branch_start(&city,last->id,1,PATTY) && !city_suggest_branch(&city,PATTY));
    CHECK(!day.kitchen.coins);
    CHECK(branch_boost(&city,last->id,5) && !day.jelly && !day.boost[GRILL]);
    int half = 27*SIM_HZ/2;
    CHECK(!day_production_step(&day,half,false) && city_branches_step(&city,half,false));
    for (int i = 0; i < 2; ++i) {
        CHECK(day.kitchen.jobs[job_slot(GRILL,i)].ticks == half && !last->jobs[i].ticks);
        for (CityBranch *b = extras; b < last; ++b) CHECK(!b->boost && b->jobs[i].ticks == half);
    }
    day.kitchen.stock[PATTY] = limit-1;
    CHECK(city_suggest_branch(&city,PATTY) == last && branch_collect(&city,last->id,0));
    CHECK(!branch_collect(&city,last->id,1) && branch_discard(&city,last->id,1,PATTY));
    CHECK(day.kitchen.stock[PATTY] == limit && day.kitchen.xp == 1);
    CHECK(city_branches_step(&city,half,false) && city_suggest_branch(&city,PATTY) == extras);
    CHECK(day_production_step(&day,half,false) && !city_suggest_branch(&city,PATTY));
}

static void ordinals(void)
{
    setup();
    CityBranch shops[] = {grill,grill};
    city.branches = shops;
    city.branch_count = city.branch_capacity = 2;
    shops[1].id = id+3;
    shops[1].number = 3;
    CityBranch next = grill;
    next.id = id+4;
    next.number = 4;
    CHECK(city_branch_jobs_valid(&city,&next));
    const int invalid[] = {INT_MIN,1,BRANCH_LIMIT+1,INT_MAX};
    for (size_t i = 0; i < sizeof invalid/sizeof *invalid; ++i) {
        next.number = invalid[i];
        CHECK(!branch_jobs_valid(&day,&next) && !city_branch_jobs_valid(&city,&next));
    }

    // A valid immediate predecessor isn't enough if the first purchase is missing.
    shops[0].number = 3;
    shops[1].number = 4;
    CHECK(branch_jobs_valid(&day,&shops[1]) && !city_branch_jobs_valid(&city,&shops[1]));
    shops[1].number = 2;
    CHECK(!city_branch_jobs_valid(&city,&shops[1]) && !branch_start(&city,shops[1].id,0,PATTY));
}

static void boosts(void)
{
    setup();
    int slot = job_slot(GRILL,0);
    CHECK(!branch_boost(&city,id,10) && !branch_boost(&city,id,1));
    day.jelly = 40;
    CHECK(branch_boost(&city,id,5) && !branch_boost(&city,id,5) && !day.boost[GRILL]);
    CHECK(!branch_jobs_step(&grill,300*SIM_HZ-4,true) && grill.boost == 4);
    CHECK(day_boost(&day,GRILL,10) && day.jelly == 10);
    CHECK(day_start(&day,slot,PATTY) && branch_start(&city,id,0,PATTY));
    CHECK(!branch_jobs_step(&grill,0,true) && !branch_jobs_step(&grill,-1,false));
    CityBranch split = grill;
    CHECK(!branch_jobs_step(&grill,11,true) && !grill.boost);
    for (int i = 0; i < 11; ++i) CHECK(!branch_jobs_step(&split,1,true));
    CHECK(grill.jobs[0].ticks == 600 && split.jobs[0].ticks == 600 && !split.boost);
    CHECK(day.kitchen.jobs[slot].ticks == 900 && day.boost[GRILL] == BOOST_MAX_TICKS);
    CHECK(!day_production_step(&day,11,true) && day.kitchen.jobs[slot].ticks == 460);
    CHECK(grill.jobs[0].ticks == 600 && branch_boost(&city,id,5));
    CHECK(branch_jobs_step(&grill,INT_MAX,true) && !branch_jobs_step(&grill,INT_MAX,true));
    CHECK(!grill.boost && !grill.jobs[0].ticks && day.boost[GRILL] == BOOST_MAX_TICKS-11);
}

static void validation(void)
{
    setup();
    grill.construction = SECOND_GRILL_BUILD;
    CHECK(branch_jobs_valid(&day,&grill) && city_slots(&city,&day,GRILL) == 2);
    CHECK(!branch_start(&city,id,0,PATTY) && !branch_boost(&city,id,5));
    grill.boost = 1;
    CHECK(!branch_jobs_valid(&day,&grill));
    grill.boost = 0;
    grill.jobs[0] = (Job){PATTY,0};
    CHECK(!branch_jobs_valid(&day,&grill) && !branch_collect(&city,id,0));
    grill.construction = 0;
    day.upgrades[GRILL] = 1;
    int ticks = day_recipe_ticks(&day,PATTY);
    Job invalid[] = {{-1,1},{-2,0},{FOOD_COUNT,0},{TOMATO,0},{LEMON,0},{PATTY,-1},
                     {PATTY,ticks+1},{JELLY_PATTY,0},{KELP_FRIES,1},{SEA_SIR_SALAD,0}};
    for (size_t i = 0; i < sizeof invalid/sizeof *invalid; ++i) {
        grill.jobs[0] = invalid[i];
        CHECK(!branch_jobs_valid(&day,&grill));
        CHECK(!branch_collect(&city,id,0) && !branch_start(&city,id,1,PATTY));
    }
    grill.jobs[0] = (Job){PATTY,ticks};
    CHECK(branch_jobs_valid(&day,&grill));
    grill.jobs[2] = (Job){PATTY,0};
    CHECK(!branch_jobs_valid(&day,&grill));
    grill.jobs[2] = (Job){-1,0};
    grill.slots = BRANCH_JOB_COUNT+1;
    CHECK(!branch_jobs_valid(&day,&grill) && !branch_jobs_step(&grill,1,false));
    grill.slots = 2;
    grill.station = OVEN;
    CHECK(!branch_jobs_valid(&day,&grill));
    grill.station = GRILL;
    grill.boost = BOOST_MAX_TICKS+1;
    CHECK(!branch_jobs_valid(&day,&grill));
    grill.boost = 0;
    day.construction[PINEAPPLE_LOT] = 1;
    CHECK(!branch_jobs_valid(&day,&grill));
    day.construction[PINEAPPLE_LOT] = 0;
    city.attached = false;
    CHECK(!branch_boost(&city,id,5) && !branch_start(&city,id,1,PATTY));
    CHECK(day.jelly == 10 && day.kitchen.coins == 100);
}

static void blenders(void)
{
    setup();
    CityBranch shops[2] = {grill,grill};
    city.branches = shops;
    city.branch_count = city.branch_capacity = 2;
    CityBranch *bar = &shops[1];
    bar->id = id+1;
    bar->station = SHAKE_BAR;
    CHECK(!branch_jobs_valid(&day,bar));
    day.lots[NET_LOT] = (Cell){12,11};
    day.lots[KELPSHAKE_LOT] = (Cell){16,11};
    day.learned[0] = recipes[CROUTONS].did;
    day.jelly = 60;
    Kitchen *k = &day.kitchen;
    k->xp = 3000;
    k->stock[POTATO] = 10;
    for (int i = 0; i < 7; ++i) {
        CHECK(day_start(&day,0,FOOD_KELP));
        CHECK(day_production_step(&day,600*SIM_HZ,false) && city_original_collect(&city,&day,0));
    }
    CHECK(day.kelp_harvests == 7 && k->stock[FOOD_KELP] == 14);
    bar->construction = SECOND_SHAKE_BUILD+1;
    CHECK(!branch_jobs_valid(&day,bar));
    --bar->construction;
    CHECK(branch_jobs_valid(&day,bar) && !branch_boost(&city,bar->id,5));
    CHECK(city_stock_limit(&city,&day,KELP_SHAKE) == 10);
    bar->construction = 0;
    bar->opening = true;
    CHECK(!branch_jobs_valid(&day,bar));
    bar->opening = false;
    CHECK(city_slots(&city,&day,SHAKE_BAR) == 4 && city_stock_limit(&city,&day,KELP_SHAKE) == 20);
    CHECK(!branch_start(&city,bar->id,2,KELP_SHAKE) && !branch_start(&city,bar->id,0,KELP_FRIES));
    CHECK(!branch_start(&city,id,0,KELP_SHAKE));

    // Both grills and all four blenders draw down the same seven harvests.
    int a = job_slot(SHAKE_BAR,0), b = job_slot(SHAKE_BAR,1), fries = job_slot(GRILL,0);
    CHECK(day_start(&day,fries,KELP_FRIES) && branch_start(&city,id,0,KELP_FRIES));
    CHECK(day_start(&day,a,KELP_SHAKE) && day_start(&day,b,KELP_SHAKE));
    CHECK(city_suggest_branch(&city,KELP_SHAKE) == bar);
    CHECK(branch_start(&city,bar->id,0,KELP_SHAKE) && branch_start(&city,bar->id,1,KELP_SHAKE));
    CHECK(!k->stock[FOOD_KELP] && !k->stock[POTATO] && !city_suggest_branch(&city,KELP_SHAKE));
    CHECK(city_branch_jobs_valid(&city,bar) && city_branch_jobs_valid(&city,shops));
    ++k->stock[FOOD_KELP];
    CHECK(branch_jobs_valid(&day,bar) && branch_jobs_valid(&day,shops));
    CHECK(!city_branch_jobs_valid(&city,bar) && !city_branch_jobs_valid(&city,shops));
    CHECK(!city_upgrade(&city,&day,SHAKE_BAR) && day.jelly == 60);
    --k->stock[FOOD_KELP];

    CHECK(!day_production_step(&day,20*SIM_HZ,false) && !city_branches_step(&city,20*SIM_HZ,false));
    CHECK(city_upgrade(&city,&day,SHAKE_BAR) && day.upgrades[SHAKE_BAR] == 1 && day.jelly == 10);
    CHECK(!day.upgrades[GRILL] && branch_boost(&city,bar->id,5) && !day.jelly);
    CHECK(!day.boost[SHAKE_BAR] && !shops[0].boost && bar->boost == 300*SIM_HZ);
    for (int i = 0; i < 2; ++i) {
        CHECK(k->jobs[job_slot(SHAKE_BAR,i)].ticks == 144*SIM_HZ);
        CHECK(bar->jobs[i].ticks == 144*SIM_HZ);
    }
    CHECK(!day_production_step(&day,72*SIM_HZ,false) && city_branches_step(&city,72*SIM_HZ,false));
    CHECK(bar->boost == 228*SIM_HZ && city_suggest_branch(&city,KELP_SHAKE) == bar);
    CHECK(k->jobs[a].ticks == 72*SIM_HZ && k->jobs[b].ticks == 72*SIM_HZ);
    CHECK(shops[0].jobs[0].ticks == (3600-92)*SIM_HZ && k->jobs[fries].ticks == shops[0].jobs[0].ticks);
    int xp = k->xp;
    day.shakes_made = INT_MAX;
    CHECK(!branch_collect(&city,bar->id,0) && !k->stock[KELP_SHAKE] && k->xp == xp);
    day.shakes_made = 0;
    k->xp = INT_MAX;
    CHECK(!branch_collect(&city,bar->id,0) && !day.shakes_made && bar->jobs[0].food == KELP_SHAKE);
    k->xp = xp;
    CHECK(branch_collect(&city,bar->id,0) && branch_collect(&city,bar->id,1));
    CHECK(!branch_collect(&city,bar->id,1) && day.shakes_made == 2 && !day.shakes_served);
    CHECK(!day.kelp_reward && !day.kelp_furry && !day.quests && !day.harvests);
    CHECK(day_production_step(&day,72*SIM_HZ,false) && !city_branches_step(&city,72*SIM_HZ,false));
    CHECK(city_original_collect(&city,&day,a) && city_original_collect(&city,&day,b));
    CHECK(day.shakes_made == 4 && k->stock[KELP_SHAKE] == 4 && k->xp == xp+48);
    CHECK(!city_suggest_branch(&city,KELP_SHAKE) && city_branch_jobs_valid(&city,bar));
    CHECK(day_production_step(&day,3600*SIM_HZ,false) && city_branches_step(&city,3600*SIM_HZ,false));
    CHECK(branch_collect(&city,id,0) && city_original_collect(&city,&day,fries));
    CHECK(k->stock[KELP_FRIES] == 2 && !bar->boost && city_branch_jobs_valid(&city,bar));

    // Just one more drink: an original order invalidates the branch's preview.
    CHECK(day_start(&day,0,FOOD_KELP) && day_production_step(&day,600*SIM_HZ,false));
    CHECK(city_original_collect(&city,&day,0) && branch_can_start(&city,bar->id,0,KELP_SHAKE));
    CHECK(day_start(&day,a,KELP_SHAKE) && !branch_start(&city,bar->id,0,KELP_SHAKE));
    CHECK(!k->stock[FOOD_KELP] && bar->jobs[0].food == -1 && k->jobs[a].ticks == 162*SIM_HZ);

    // Both locations get the expanded pantry. Only the drink actually
    // collected can advance the blend count; a discarded one earns no XP.
    day.kelp_harvests = 24;
    k->stock[KELP_SHAKE] = day.shakes_made = 19;
    k->stock[FOOD_KELP] = 2;
    CHECK(branch_start(&city,bar->id,0,KELP_SHAKE));
    CHECK(day_production_step(&day,162*SIM_HZ,false) && city_branches_step(&city,162*SIM_HZ,false));
    CHECK(!day_batch_fits(&day,KELP_SHAKE) && city_batch_fits(&city,&day,KELP_SHAKE));
    CHECK(!branch_discard(&city,bar->id,0,KELP_SHAKE) && city_original_collect(&city,&day,a));
    xp = k->xp;
    CHECK(!branch_collect(&city,bar->id,0) && branch_discard(&city,bar->id,0,KELP_SHAKE));
    CHECK(k->stock[KELP_SHAKE] == 20 && day.shakes_made == 20 && k->xp == xp);
}

int main(void)
{
    shared_pantry();
    capacity();
    rewards();
    upgrades();
    for (int n = 3; n <= BRANCH_LIMIT; ++n) multiple_grills(n);
    ordinals();
    boosts();
    validation();
    blenders();
    return 0;
}
