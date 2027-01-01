#include "core/production.h"

#include <limits.h>
#include <stddef.h>
#include <stdint.h>

/* Recipes.csv Product ID matches Resources.csv DID. Ingredient 3 is money. */
const Recipe recipes[FOOD_COUNT] = {
    [LETTUCE] = {"Lettuce",       8, FARM,   20, 2, 3,  1, {0}},
    [TOMATO]  = {"Tomato",       10, FARM,   40, 2, 2,  1, {0}},
    [ONION]   = {"Onion",        12, FARM,  120, 2, 8,  1, {0}},
    [PATTY]   = {"Patty",        90, GRILL,  30, 1, 5,  1, {0}},
    [KETCHUP] = {"Ketchup",      94, GRILL,   4, 1, 0,  1, {[TOMATO] = 2}},
    [BURGER]  = {"Krabby Patty",  1, GRILL, 120, 1, 0, 12,
                 {[BUN] = 1, [LETTUCE] = 1, [ONION] = 1, [TOMATO] = 1,
                  [PATTY] = 1, [KETCHUP] = 1}},
    [SALAD]   = {"Salad",        46, GRILL,  45, 1, 0,  7, {[LETTUCE] = 1, [TOMATO] = 1}},
    [BUN]     = {"Bun",           6, OVEN,  180, 1, 5,  1, {0}},
    [TOAST]   = {"Toast",        92, OVEN,   30, 1,10,  7, {0}},
    [JELLIED_TOAST] = {"Jellied Toast", 96, HOME_KITCHEN, 30, 1, 0, 8, {[TOAST] = 1}},
    [JELLY_PATTY] = {"Jelly Patty", 32, GRILL, 30, 1, 0, 10, {[BURGER] = 1}},
    // Market orders supplement apple and orange harvests.
    [APPLE] = {"Apple", 10001, FRUIT, 10, 2, 10, 1, {0}},
    [FOOD_ORANGE] = {"Orange", 10006, FRUIT, 10, 2, 8, 1, {0}},
    [APPLE_JUICE] = {"Apple Juice", 20000, JUICER, 120, 1, 0, 14, {[APPLE] = 4}},
    [ORANGE_JUICE] = {"Orange Juice", 20003, JUICER, 60, 1, 0, 12, {[FOOD_ORANGE] = 4}},
    [CROUTONS] = {"Croutons", 93, OVEN, 80, 8, 0, 1, {[TOAST] = 1}},
    [SEA_SIR_SALAD] = {"Sea Sir Salad", 31, GRILL, 900, 1, 0, 16,
                       {[LETTUCE] = 12, [CROUTONS] = 12}},
    [CHUM_CHUNKS] = {"Chum Chunks", 9500, CHUM_MILL, 1800, 3, 60, 1, {0}},
    [CHUM_PATTY] = {"Chum Patty", 9501, CHUM_GRILL, 3600, 1, 0, 1, {[CHUM_CHUNKS] = 1}},
    [CHUM_BURGER] = {"Chum Burger", 9505, CHUM_GRILL, 7200, 1, 0, 2,
                     {[CHUM_PATTY] = 1, [BUN] = 1}},
    [LEMON] = {"Lemon", 10004, FRUIT, 0, 2, 0, 1, {0}},
    [FOOD_LIME] = {"Lime", 10005, FRUIT, 0, 2, 0, 1, {0}},
    [LEMONADE] = {"Lemonade", 20001, JUICER, 240, 1, 0, 14, {[LEMON] = 4}},
    [LIMEADE] = {"Limeade", 20002, JUICER, 480, 1, 0, 14, {[FOOD_LIME] = 4}},
    [ORANGE_NUT] = {"Orange Nut", 30008, JUICER, 300, 1, 0, 14,
                    {[FOOD_ORANGE] = 4, [ORANGE_JUICE] = 1}},
    [CITRUS_SLURVEY] = {"Citrus Slurvey", 30004, JUICER, 21600, 1, 0, 26,
                        {[ORANGE_JUICE] = 1, [LEMONADE] = 4, [LIMEADE] = 4}},
    [FOOD_KELP] = {"Kelp", 14, FARM, 600, 2, 12, 2, {0}}, // Recipe 1004
    // Desktop-only product DID.
    [KELP_SHAKE] = {"Kelp Shake", 900001, SHAKE_BAR, 180, 1, 0, 12, {[FOOD_KELP] = 2}},
    [SEA_SALT] = {"Sea Salt Ice Cream", 40006, FREEZER, 300, 1, 8, 1, {0}},
    [BANANA] = {"Banana", 10000, FRUIT, 10, 2, 12, 1, {0}},
    [BANANA_ICE] = {"Banana Ice Cream", 40000, FREEZER, 600, 1, 0, 17, {[BANANA] = 4}},
    [SALTY_BANANA] = {"Salty Banana", 50004, FREEZER, 300, 1, 0, 13,
                      {[SEA_SALT] = 1, [BANANA_ICE] = 1}},
    [POTATO] = {"Potato", 13, FARM, 1200, 2, 18, 4, {0}},
    [KELP_FRIES] = {"Kelp Fries", 18, GRILL, 3600, 1, 0, 20, {[POTATO] = 5, [FOOD_KELP] = 3}},
    [SPONGE_CAKE] = {"Sponge Cake Square Bake", 80015, OVEN, 900, 1, 25, 1, {0}},
    [BANANA_BREAD] = {"Banana Banana Bread", 80000, OVEN, 300, 1, 0, 13,
                      {[SPONGE_CAKE] = 1, [BANANA] = 4}},
    [SEA_FLOWER] = {"Flower", 60002, POTS, 300, 1, 20, 1, {0}},
    [CUP_CORAL] = {"Cup Coral", 60001, POTS, 900, 1, 30, 3, {0}},
    [BOUQUET] = {"Friendly Flower Bouquet", 60014, FLORIST, 1800, 1, 0, 20, {[SEA_FLOWER] = 5}},
    [CAPSIZE] = {"Capsize For Her", 70001, PERFUMERY, 900, 1, 0, 22,
                 {[SEA_FLOWER] = 2, [CUP_CORAL] = 2}},
    [TOMATO_BISQUE] = {"Tomato Bisque", 28, GRILL, 86400, 1, 0, 43, {[TOMATO] = 30, [ONION] = 8}},
    [DUTCHMANS_DOUBLE] = {"Dutchman's Double", 16, GRILL, 600, 1, 0, 16,
                          {[LETTUCE] = 2, [TOMATO] = 2, [FOOD_KELP] = 2, [KETCHUP] = 2,
                           [PATTY] = 2, [BUN] = 1}},
    [SEAWEED_SALAD] = {"Seaweed Salad", 22, GRILL, 300, 1, 0, 12,
                       {[LETTUCE] = 3, [TOMATO] = 1, [ONION] = 1, [FOOD_KELP] = 3}},
    [CRYING_JOHNNY] = {"Crying Johnny", 15, GRILL, 240, 1, 0, 12,
                       {[BUN] = 1, [LETTUCE] = 1, [TOMATO] = 1, [ONION] = 3,
                        [PATTY] = 1, [KETCHUP] = 1}},
    [BRUSCHETTA] = {"Barnacle Bruschetta", 27, GRILL, 900, 1, 0, 16, {[TOMATO] = 6, [TOAST] = 1}},
    [VEGGIE_PATTY] = {"Veggie Patty", 40, GRILL, 90, 1, 0, 10,
                      {[LETTUCE] = 2, [TOMATO] = 2, [BUN] = 1, [KETCHUP] = 1}},
    [KETCHUP_KABOBS] = {"Cubed Ketchup Kabobs", 95, GRILL, 1800, 1, 0, 18, {[KETCHUP] = 4}},
    [KRABBY_KLONE] = {"Krabby Klone", 9511, CHUM_GRILL, 86400, 1, 0, 24,
                      {[BUN] = 1, [LETTUCE] = 1, [ONION] = 1, [TOMATO] = 1,
                       [CHUM_PATTY] = 1, [KETCHUP] = 1}},
    [WANNANANA] = {"Wannanana", 30011, JUICER, 300, 1, 0, 14, {[BANANA] = 4}},
    [LEMON_GELATO] = {"Lemon Gelato", 40005, FREEZER, 900, 1, 0, 17, {[LEMON] = 4}},
    [SAILORS_SURPRISE] = {"Sailor's Surprise", 25, GRILL, 60, 1, 0, 18, {[BURGER] = 2, [FOOD_KELP] = 4}},
    [PAPRIKA] = {"Paprika", 9007, FRUIT, 30, 1, 10, 1, {0}},
    [CHUM_SLURRY] = {"Chum Slurry", 9502, CHUM_MILL, 7200, 1, 30, 2, {0}},
    [CHUM_GREASE] = {"Chum Grease", 9503, CHUM_MILL, 14400, 1, 25, 4, {0}},
    [CHUM_SHAKE] = {"Chum Shake", 9504, CHUM_GRILL, 3600, 1, 0, 1, {[CHUM_SLURRY] = 1}},
    [CHUM_FRIES] = {"Chum Fries", 9506, CHUM_GRILL, 14400, 1, 0, 4,
                    {[CHUM_GREASE] = 1, [POTATO] = 2, [PAPRIKA] = 1}},
};

int recipe_jelly(int food)
{
    return food == JELLIED_TOAST || food == JELLY_PATTY;
}

bool recipe_drink(int food)
{
    if (food < 0 || food >= FOOD_COUNT) return false;
    return recipes[food].station == JUICER || recipes[food].station == SHAKE_BAR ||
           food == SALTY_BANANA || food == CHUM_SHAKE;
}

bool wish_food(int food)
{
    return food == BURGER || food == SALAD || food == TOAST || food == SEA_SIR_SALAD ||
           food == JELLIED_TOAST || food == JELLY_PATTY || chum_meal(food) ||
           food == SEA_SALT || food == BANANA_ICE || food == KELP_FRIES || food == BANANA_BREAD ||
           recipe_drink(food) || (food >= TOMATO_BISQUE && food <= SAILORS_SURPRISE);
}

int stock_limit(int food, int slots)
{
    if (food < 0 || food >= FOOD_COUNT || slots < 0) return 0;
    const Recipe *r = &recipes[food];
    static const int starter[STATION_COUNT] = {
        [FARM]=START_PLOTS, [GRILL]=2, [OVEN]=3, [HOME_KITCHEN]=1, [FRUIT]=2, [JUICER]=2,
        [CHUM_MILL]=MILL_COUNT, [CHUM_GRILL]=CHUM_GRILL_COUNT, [SHAKE_BAR]=SHAKE_COUNT, [FREEZER]=1,
        [POTS]=1, [FLORIST]=1, [PERFUMERY]=1
    };
    bool raw = r->station == FARM || (r->station == FRUIT && food != PAPRIKA) || r->station == POTS;
    // Toast and Banana Ice Cream are also ingredients.
    bool finished = (wish_food(food) && food != TOAST && food != BANANA_ICE) || gift_item(food);
    // The total across locations can exceed the original kitchen's job array.
    int64_t limit = raw ? 40 : finished ? 10 : 20;
    int64_t extra = slots-starter[r->station];
    if (extra > 0) limit += extra*(raw ? 10 : 5);

    // Fit a full run of every slot (including eight-unit Crouton batches)
    // and the largest ingredient requirement, rounded up to whole batches.
    int64_t run = (int64_t)slots*r->yield;
    if (run > limit) limit = run;
    for (int i = 0; i < FOOD_COUNT; ++i)
        if (recipes[i].needs[food] > limit) limit = recipes[i].needs[food];
    int64_t batches = (limit + r->yield - 1) / r->yield;
    if (batches > INT_MAX / r->yield) batches = INT_MAX / r->yield;
    return (int)batches * r->yield;
}

bool batch_fits(const Kitchen *k, int food, int slots)
{
    return batch_fits_limit(k,food,stock_limit(food,slots));
}

bool batch_fits_limit(const Kitchen *k, int food, int limit)
{
    if (!k || (unsigned)food >= FOOD_COUNT || limit < 0) return false;
    // Older towns can already hold more than the limit, up to INT_MAX.
    return k->stock[food] >= 0 && k->stock[food] <= limit - recipes[food].yield;
}

void kitchen_init(Kitchen *k)
{
    *k = (Kitchen){
        .coins = 100,
        .stock = {[BUN] = 7, [LETTUCE] = 1, [TOMATO] = 3, [ONION] = 1},
    };
    for (int i = 0; i < JOB_COUNT; i++) k->jobs[i].food = -1;
}

/* Saved runs in append order. Each station's ordinals continue in its next run. */
#define STORY_RUNS(X) \
    X(FARM, START_PLOTS) X(GRILL, 2) X(OVEN, 3) \
    X(FARM, PLOT_COUNT - START_PLOTS) X(GRILL, GRILL_COUNT - 2) X(OVEN, OVEN_COUNT - 3) \
    X(HOME_KITCHEN, 1) X(FRUIT, FRUIT_COUNT) X(JUICER, JUICER_COUNT) \
    X(HOME_KITCHEN, HOME_COUNT - 1) \
    X(CHUM_MILL, MILL_COUNT) X(CHUM_GRILL, CHUM_GRILL_COUNT) \
    /* Level 6–10 jobs, in level_jobs order. */ \
    X(OVEN, 1) X(FRUIT, 1) X(JUICER, 1) X(CHUM_GRILL, 1) X(GRILL, 1) \
    X(SHAKE_BAR, SHAKE_COUNT) X(FREEZER, FREEZER_COUNT) \
    X(POTS, POT_COUNT) X(FLORIST, GIFT_SLOTS) X(PERFUMERY, GIFT_SLOTS)
#define ALL_SLOTS(s, n) + (n)
#define CHUM_SLOTS(s, n) + ((s) == FRUIT || (s) == CHUM_MILL || (s) == CHUM_GRILL ? (n) : 0)
_Static_assert(0 STORY_RUNS(ALL_SLOTS) == STORY_JOBS, "Count every saved Story slot");
_Static_assert(0 STORY_RUNS(CHUM_SLOTS) == CHUM_JOB_LIMIT, "Revisit the CHUM job bound");
#define JOB_RUN(s, n) {s, n},
static const struct { Station station; int count; } runs[] = {
    STORY_RUNS(JOB_RUN)
    // Keep each run fixed: later plots follow the previous paid pot jobs.
    {FARM, CITY_PLOT_STEP}, {POTS, CITY_POT_STEP},         // 72–83, 84–89
    {FARM, 2 * CITY_PLOT_STEP}, {POTS, 2 * CITY_POT_STEP}, // 90–113, 114–125
};
#undef JOB_RUN
#undef CHUM_SLOTS
#undef ALL_SLOTS
#undef STORY_RUNS

// From plot 49 onward each expansion appends twelve plots then six pots.
// The earlier double run above must keep its original order.
enum { RUN_SIZE = CITY_PLOT_STEP+CITY_POT_STEP, REPEATED = STORY_JOBS+3*RUN_SIZE,
       EARLY_PLOTS = PLOT_COUNT+3*CITY_PLOT_STEP, EARLY_POTS = POT_COUNT+3*CITY_POT_STEP };
_Static_assert(REPEATED == 126 && EARLY_PLOTS == 48 && EARLY_POTS == 24 &&
               CITY_GROWER_STEPS >= 3, "Preserve the first 126 job IDs");

int job_slot(Station station, int ordinal)
{
    if (ordinal < 0) return -1;
    if (station == FARM && ordinal >= EARLY_PLOTS) {
        if (ordinal >= PLOT_COUNT+CITY_PLOTS) return -1;
        int n = ordinal-EARLY_PLOTS;
        return REPEATED+n/CITY_PLOT_STEP*RUN_SIZE+n%CITY_PLOT_STEP;
    }
    if (station == POTS && ordinal >= EARLY_POTS) {
        if (ordinal >= POT_LIMIT) return -1;
        int n = ordinal-EARLY_POTS;
        return REPEATED+n/CITY_POT_STEP*RUN_SIZE+CITY_PLOT_STEP+n%CITY_POT_STEP;
    }
    int first = 0;
    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; ++i) {
        if (runs[i].station == station) {
            if (ordinal < runs[i].count) return first + ordinal;
            ordinal -= runs[i].count;
        }
        first += runs[i].count;
    }
    return -1;
}

Station job_address(int slot, int *ordinal)
{
    if (ordinal) *ordinal = -1;
    if ((unsigned)slot >= JOB_COUNT) return STATION_COUNT;
    if (slot >= REPEATED) {
        int step = (slot-REPEATED)/RUN_SIZE, offset = (slot-REPEATED)%RUN_SIZE;
        if (offset < CITY_PLOT_STEP) {
            if (ordinal) *ordinal = EARLY_PLOTS+step*CITY_PLOT_STEP+offset;
            return FARM;
        }
        if (ordinal) *ordinal = EARLY_POTS+step*CITY_POT_STEP+offset-CITY_PLOT_STEP;
        return POTS;
    }
    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; ++i) {
        if (slot < runs[i].count) {
            Station station = runs[i].station;
            if (ordinal) {
                for (size_t j = 0; j < i; ++j)
                    if (runs[j].station == station) slot += runs[j].count;
                *ordinal = slot;
            }
            return station;
        }
        slot -= runs[i].count;
    }
    return STATION_COUNT;
}

Station job_station(int slot)
{
    return job_address(slot,NULL);
}

bool kitchen_valid(const Kitchen *k)
{
    if (!k || k->coins < 0 || k->xp < 0) return false;
    for (int i = 0; i < FOOD_COUNT; i++) {
        if (k->stock[i] < 0) return false;
    }
    for (int i = 0; i < JOB_COUNT; i++) {
        Job job = k->jobs[i];
        if (job.food == -1) {
            if (job.ticks != 0) return false;
            continue;
        }
        if (job.food < 0 || job.food >= FOOD_COUNT || orchard_only(job.food)) return false;
        const Recipe *r = &recipes[job.food];
        if (r->station != job_station(i) || job.ticks < 0 ||
            job.ticks > r->seconds * SIM_HZ) return false;
    }
    return true;
}

bool kitchen_can_start_at(const Kitchen *k, Station station, const Job *job, int food)
{
    if (!job || job->food != -1 || job->ticks || (unsigned)food >= FOOD_COUNT ||
        orchard_only(food) || !kitchen_valid(k)) return false;
    const Recipe *r = &recipes[food];
    if (station != r->station || k->coins < r->price) return false;
    for (int i = 0; i < FOOD_COUNT; i++) {
        if (k->stock[i] < r->needs[i]) return false;
    }
    return true;
}

bool kitchen_start_at(Kitchen *k, Station station, Job *job, int food)
{
    if (!kitchen_can_start_at(k,station,job,food)) return false;
    const Recipe *r = &recipes[food];
    k->coins -= r->price;
    for (int i = 0; i < FOOD_COUNT; i++) k->stock[i] -= r->needs[i];
    *job = (Job){food, r->seconds * SIM_HZ};
    return true;
}

bool kitchen_can_start(const Kitchen *k, int slot, int food)
{
    return k && (unsigned)slot < JOB_COUNT &&
           kitchen_can_start_at(k,job_station(slot),&k->jobs[slot],food);
}

bool kitchen_start(Kitchen *k, int slot, int food)
{
    return k && (unsigned)slot < JOB_COUNT &&
           kitchen_start_at(k,job_station(slot),&k->jobs[slot],food);
}

bool kitchen_collect(Kitchen *k, int slot)
{
    return kitchen_collect_with_slots(k,slot,0);
}

bool kitchen_collect_with_slots(Kitchen *k, int slot, int slots)
{
    if (!k || (unsigned)slot >= JOB_COUNT) return false;
    return kitchen_collect_with_limit(k,slot,stock_limit(k->jobs[slot].food,slots));
}

bool kitchen_collect_with_limit(Kitchen *k, int slot, int limit)
{
    if (slot < 0 || slot >= JOB_COUNT || !kitchen_valid(k)) return false;
    Job job = k->jobs[slot];
    if (job.food == -1 || job.ticks != 0) return false;
    const Recipe *r = &recipes[job.food];
    if (!batch_fits_limit(k,job.food,limit) || k->xp > INT_MAX - r->xp) return false;
    k->stock[job.food] += r->yield;
    k->xp += r->xp;
    k->jobs[slot] = (Job){-1, 0};
    return true;
}

bool kitchen_step(Kitchen *k, int ticks)
{
    if (ticks <= 0 || !kitchen_valid(k)) return false;
    bool ready = false;
    for (int i = 0; i < JOB_COUNT; i++) {
        Job *job = &k->jobs[i];
        if (job->ticks == 0) continue;
        if (ticks >= job->ticks) {
            job->ticks = 0;
            ready = true;
        } else {
            job->ticks -= ticks;
        }
    }
    return ready;
}
