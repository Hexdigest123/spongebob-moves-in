#include "core/production.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

// Every later step adds twelve plots and then six pots, so 18 numbers.
static int later_slot(Station s, int i)
{
    int size = s == FARM ? 12 : 6, n = i-12*size;
    return (s == FARM ? 270 : 282) + 18*(n/size) + n%size;
}

static void saved_slots(void)
{
    // Saves name each of these, through twelve locations per chain.
    const int slots[][144] = {
        [FARM] = {0, 1, 2, 8, 9, 10, 11, 12, 13, 14, 15, 16,
                  72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83,
                  90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100, 101,
                  102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113,
                  126, 127, 128, 129, 130, 131, 132, 133, 134, 135, 136, 137,
                  144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155,
                  162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173,
                  180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191,
                  198, 199, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209,
                  216, 217, 218, 219, 220, 221, 222, 223, 224, 225, 226, 227,
                  234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245,
                  252, 253, 254, 255, 256, 257, 258, 259, 260, 261, 262, 263},
        [GRILL] = {3, 4, 17, 18, 19, 20, 42},
        [OVEN] = {5, 6, 7, 21, 22, 23, 38},
        [HOME_KITCHEN] = {24, 29, 30, 31, 32, 33},
        [FRUIT] = {25, 26, 39},
        [JUICER] = {27, 28, 40},
        [CHUM_MILL] = {34, 35},
        [CHUM_GRILL] = {36, 37, 41},
        [SHAKE_BAR] = {43, 44},
        [FREEZER] = {45, 46, 47, 48, 49, 50, 51},
        [POTS] = {52, 53, 54, 55, 56, 57, 84, 85, 86, 87, 88, 89,
                  114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125,
                  138, 139, 140, 141, 142, 143, 156, 157, 158, 159, 160, 161,
                  174, 175, 176, 177, 178, 179, 192, 193, 194, 195, 196, 197,
                  210, 211, 212, 213, 214, 215, 228, 229, 230, 231, 232, 233,
                  246, 247, 248, 249, 250, 251, 264, 265, 266, 267, 268, 269},
        [FLORIST] = {58, 59, 60, 61, 62, 63, 64},
        [PERFUMERY] = {65, 66, 67, 68, 69, 70, 71},
    };
    const int saved[] = {144, 7, 7, 6, 3, 3, 2, 3, 2, 7, 72, 7, 7};
    const int plots = 12*CITY_LOCATIONS, pots = 6*CITY_LOCATIONS;
    const int counts[] = {plots, 7, 7, 6, 3, 3, 2, 3, 2, 7, pots, 7, 7};
    const int foods[] = {LETTUCE, PATTY, BUN, JELLIED_TOAST, APPLE, ORANGE_JUICE,
                         CHUM_CHUNKS, CHUM_PATTY, KELP_SHAKE, SEA_SALT, SEA_FLOWER, BOUQUET, CAPSIZE};
    Kitchen k;
    kitchen_init(&k);
    k.stock[TOAST] = HOME_COUNT;
    k.coins = 256 + 7*8 + pots*20 + (plots-12)*3;
    k.stock[SEA_FLOWER] = 49;
    k.stock[CUP_CORAL] = 14;
    k.stock[CHUM_CHUNKS] = 3;
    k.stock[FOOD_ORANGE] = 12;
    k.stock[FOOD_KELP] = 4;
    CHECK(CITY_LOCATIONS >= 24 && CITY_GROWER_STEPS == CITY_LOCATIONS-1);
    CHECK(CITY_PLOTS == plots-12 && CITY_POTS == pots-6 && POT_LIMIT == pots);
    CHECK(STORY_JOBS == 72 && JOB_COUNT == 72+18*(CITY_LOCATIONS-1));
    for (Station s = FARM; s < STATION_COUNT; ++s) {
        CHECK(job_slot(s, -1) == -1 && job_slot(s, counts[s]) == -1);
        CHECK(job_slot(s,INT_MAX) == -1 && job_slot(s,INT_MIN) == -1);
        for (int i = 0; i < counts[s]; ++i) {
            int slot = job_slot(s, i);
            CHECK(slot == (i < saved[s] ? slots[s][i] : later_slot(s,i)) && job_station(slot) == s);
            int ordinal = -1;
            CHECK(job_address(slot,&ordinal) == s && ordinal == i);
            CHECK(kitchen_start(&k, slot, foods[s]));
        }
    }
    CHECK(job_slot(STATION_COUNT, 0) == -1 && job_slot((Station)-1, 0) == -1);
    CHECK(job_station(-1) == STATION_COUNT && job_station(JOB_COUNT) == STATION_COUNT);
    const int invalid[] = {INT_MIN,-1,JOB_COUNT,INT_MAX};
    for (size_t i = 0; i < sizeof invalid/sizeof *invalid; ++i) {
        int ordinal = 0;
        CHECK(job_address(invalid[i],&ordinal) == STATION_COUNT && ordinal == -1);
        CHECK(job_station(invalid[i]) == STATION_COUNT);
    }
    CHECK(kitchen_step(&k, 3600 * SIM_HZ));
    for (int i = 0; i < JOB_COUNT; ++i) {
        CHECK(kitchen_collect_with_slots(&k, i, counts[job_station(i)]));
        CHECK(!kitchen_collect_with_slots(&k, i, counts[job_station(i)]));
        if (i == 143) CHECK(k.stock[LETTUCE] == 121 && k.stock[SEA_FLOWER] == 30);
        if (i == 161) CHECK(k.stock[LETTUCE] == 145 && k.stock[SEA_FLOWER] == 36);
        if (i == 173) CHECK(k.stock[LETTUCE] == 169 && k.stock[SEA_FLOWER] == 36);
        if (i == 179) CHECK(k.stock[LETTUCE] == 169 && k.stock[SEA_FLOWER] == 42);
        if (i == 191) CHECK(k.stock[LETTUCE] == 193 && k.stock[SEA_FLOWER] == 42);
        if (i == 197) CHECK(k.stock[LETTUCE] == 193 && k.stock[SEA_FLOWER] == 48);
        if (i == 209) CHECK(k.stock[LETTUCE] == 217 && k.stock[SEA_FLOWER] == 48);
        if (i == 215) CHECK(k.stock[LETTUCE] == 217 && k.stock[SEA_FLOWER] == 54);
        if (i == 227) CHECK(k.stock[LETTUCE] == 241 && k.stock[SEA_FLOWER] == 54);
        if (i == 233) CHECK(k.stock[LETTUCE] == 241 && k.stock[SEA_FLOWER] == 60);
        if (i == 245) CHECK(k.stock[LETTUCE] == 265 && k.stock[SEA_FLOWER] == 60);
        if (i == 251) CHECK(k.stock[LETTUCE] == 265 && k.stock[SEA_FLOWER] == 66);
        if (i == 263) CHECK(k.stock[LETTUCE] == 289 && k.stock[SEA_FLOWER] == 66);
        if (i == 269) CHECK(k.stock[LETTUCE] == 289 && k.stock[SEA_FLOWER] == 72);
    }
    CHECK(k.stock[LETTUCE] == 1+2*plots && k.stock[PATTY] == 7 && k.stock[BUN] == 14);
    CHECK(k.stock[JELLIED_TOAST] == 6 && !k.stock[TOAST]);
    CHECK(!k.coins && k.stock[APPLE] == 6 && !k.stock[FOOD_ORANGE] && k.stock[ORANGE_JUICE] == 3);
    CHECK(k.stock[CHUM_CHUNKS] == 6 && k.stock[CHUM_PATTY] == 3);
    CHECK(!k.stock[FOOD_KELP] && k.stock[KELP_SHAKE] == 2);
    CHECK(k.stock[SEA_SALT] == 7);
    CHECK(k.stock[SEA_FLOWER] == pots && !k.stock[CUP_CORAL]);
    CHECK(k.stock[BOUQUET] == 7 && k.stock[CAPSIZE] == 7);
}

static void kelp_shake(void)
{
    Kitchen k;
    kitchen_init(&k);
    int plot = job_slot(FARM, 0), bar = job_slot(SHAKE_BAR, 0);
    CHECK(recipes[FOOD_KELP].did == 14 && !recipe_drink(FOOD_KELP));
    CHECK(recipe_drink(KELP_SHAKE) && stock_limit(KELP_SHAKE, SHAKE_COUNT) == 10);
    for (int food = 0; food < FOOD_COUNT; ++food)
        if (food != KELP_SHAKE) CHECK(recipes[food].did != recipes[KELP_SHAKE].did);
    k.coins = 12;
    CHECK(kitchen_start(&k, plot, FOOD_KELP) && !k.coins);
    CHECK(!kitchen_step(&k, 600 * SIM_HZ - 1) && kitchen_step(&k, 1));
    CHECK(!kitchen_start(&k, bar, KELP_SHAKE));
    CHECK(kitchen_collect(&k, plot) && k.stock[FOOD_KELP] == 2 && k.xp == 2);
    CHECK(!kitchen_start(&k, job_slot(JUICER, 0), KELP_SHAKE));
    CHECK(kitchen_start(&k, bar, KELP_SHAKE) && !k.stock[FOOD_KELP]);
    CHECK(!kitchen_step(&k, 180 * SIM_HZ - 1) && kitchen_step(&k, 1));
    CHECK(kitchen_collect(&k, bar) && k.stock[KELP_SHAKE] == 1 && k.xp == 14);
}

static void jelly_recipes(void)
{
    Kitchen k;
    kitchen_init(&k);
    CHECK(!wish_food(-1) && !wish_food(FOOD_COUNT));
    for (int food = 0; food < FOOD_COUNT; ++food) {
        CHECK(wish_food(food) == (food == BURGER || food == SALAD || food == TOAST ||
                                  food == JELLIED_TOAST || food == JELLY_PATTY ||
                                  food == APPLE_JUICE || food == ORANGE_JUICE ||
                                  food == LEMONADE || food == LIMEADE ||
                                  food == ORANGE_NUT || food == CITRUS_SLURVEY ||
                                  food == SEA_SIR_SALAD || food == CHUM_BURGER || food == KELP_SHAKE ||
                                  food == SEA_SALT || food == SALTY_BANANA ||
                                  food == KELP_FRIES || food == BANANA_BREAD));
        CHECK(recipe_jelly(food) == (food == JELLIED_TOAST || food == JELLY_PATTY));
    }
    CHECK(!kitchen_start(&k, 24, JELLIED_TOAST) && !kitchen_start(&k, 3, JELLY_PATTY));
    CHECK(kitchen_start(&k, 5, TOAST) && k.coins == 90);
    CHECK(kitchen_step(&k, 30 * SIM_HZ) && kitchen_collect(&k, 5) && k.xp == 7);
    k.stock[BURGER] = 1;
    CHECK(!kitchen_start(&k, 5, JELLIED_TOAST) && !kitchen_start(&k, 24, JELLY_PATTY));
    CHECK(kitchen_start(&k, 24, JELLIED_TOAST) && kitchen_start(&k, 3, JELLY_PATTY));
    CHECK(!k.stock[TOAST] && !k.stock[BURGER] && k.coins == 90);
    CHECK(!kitchen_step(&k, 30 * SIM_HZ - 1) && kitchen_step(&k, 1));
    CHECK(kitchen_collect(&k, 24) && k.xp == 15 && k.stock[JELLIED_TOAST] == 1);
    CHECK(kitchen_collect(&k, 3) && k.xp == 25 && k.stock[JELLY_PATTY] == 1);
}

static void sea_sir_salad(void)
{
    Kitchen k;
    kitchen_init(&k);
    int oven = job_slot(OVEN, 0), grill = job_slot(GRILL, 0);
    CHECK(recipes[CROUTONS].did == 93 && recipes[SEA_SIR_SALAD].did == 31);
    CHECK(!kitchen_start(&k, oven, CROUTONS));
    k.stock[TOAST] = 2;
    k.stock[LETTUCE] = 12;
    CHECK(kitchen_start(&k, oven, CROUTONS) && k.stock[TOAST] == 1);
    CHECK(!kitchen_step(&k, 80 * SIM_HZ - 1) && kitchen_step(&k, 1));
    CHECK(kitchen_collect(&k, oven) && k.stock[CROUTONS] == 8 && k.xp == 1);
    CHECK(!kitchen_start(&k, grill, SEA_SIR_SALAD) && k.stock[LETTUCE] == 12);
    CHECK(kitchen_start(&k, oven, CROUTONS) && !k.stock[TOAST]);
    CHECK(kitchen_step(&k, 80 * SIM_HZ) && kitchen_collect(&k, oven));
    k.stock[LETTUCE] = 11;
    CHECK(!kitchen_start(&k, grill, SEA_SIR_SALAD) && k.stock[CROUTONS] == 16);
    k.stock[LETTUCE] = 12;
    CHECK(kitchen_start(&k, grill, SEA_SIR_SALAD));
    CHECK(!k.stock[LETTUCE] && k.stock[CROUTONS] == 4 && k.coins == 100);
    CHECK(!kitchen_step(&k, 900 * SIM_HZ - 1) && !kitchen_collect(&k, grill));
    CHECK(kitchen_step(&k, 1) && kitchen_collect(&k, grill));
    CHECK(k.stock[SEA_SIR_SALAD] == 1 && k.xp == 18);
}

static void chum_recipes(void)
{
    Kitchen k;
    kitchen_init(&k);
    int mill = job_slot(CHUM_MILL, 0), grill = job_slot(CHUM_GRILL, 1);
    CHECK(recipes[CHUM_CHUNKS].did == 9500 && recipes[CHUM_PATTY].did == 9501 &&
          recipes[CHUM_BURGER].did == 9505);
    CHECK(stock_limit(CHUM_CHUNKS,2) == 21 && stock_limit(CHUM_PATTY,2) == 20 &&
          stock_limit(CHUM_BURGER,2) == 10);
    CHECK(!kitchen_start(&k, grill, CHUM_PATTY) && !kitchen_start(&k, grill, CHUM_CHUNKS));
    CHECK(kitchen_start(&k, mill, CHUM_CHUNKS) && k.coins == 40);
    CHECK(!kitchen_step(&k, 1800 * SIM_HZ - 1) && kitchen_step(&k, 1));
    CHECK(kitchen_collect(&k, mill) && k.stock[CHUM_CHUNKS] == 3 && k.xp == 1);
    CHECK(!kitchen_start(&k, grill, CHUM_BURGER));
    CHECK(kitchen_start(&k, grill, CHUM_PATTY) && k.stock[CHUM_CHUNKS] == 2);
    CHECK(!kitchen_step(&k, 3600 * SIM_HZ - 1) && kitchen_step(&k, 1));
    CHECK(kitchen_collect(&k, grill) && k.stock[CHUM_PATTY] == 1 && k.xp == 2);
    k.stock[BUN] = 0;
    CHECK(!kitchen_start(&k, grill, CHUM_BURGER) && k.stock[CHUM_PATTY] == 1);
    k.stock[BUN] = 1;
    CHECK(kitchen_start(&k, grill, CHUM_BURGER) && !k.stock[BUN] && !k.stock[CHUM_PATTY]);
    CHECK(!kitchen_step(&k, 7200 * SIM_HZ - 1) && kitchen_step(&k, 1));
    CHECK(kitchen_collect(&k, grill) && k.stock[CHUM_BURGER] == 1 && k.xp == 4 && k.coins == 40);
}

static void parallel_jobs(void)
{
    Kitchen k;
    kitchen_init(&k);
    CHECK(kitchen_valid(&k) && k.coins == 100 && k.xp == 0);
    CHECK(kitchen_start(&k, 0, LETTUCE));
    CHECK(kitchen_start(&k, 1, TOMATO));
    CHECK(kitchen_start(&k, 2, ONION));
    CHECK(kitchen_start(&k, 5, BUN));
    CHECK(kitchen_start(&k, 6, BUN));
    CHECK(!kitchen_start(&k, 0, TOMATO) && k.coins == 77);
    CHECK(!kitchen_step(&k, -1));
    CHECK(!kitchen_step(&k, 20 * SIM_HZ - 1));
    CHECK(k.jobs[0].ticks == 1 && !kitchen_collect(&k, 0));
    CHECK(kitchen_step(&k, 1) && k.jobs[1].ticks == 20 * SIM_HZ);
    CHECK(!kitchen_step(&k, 1) && k.jobs[0].ticks == 0);
    CHECK(!kitchen_start(&k, 0, LETTUCE) && k.stock[LETTUCE] == 1);
    CHECK(kitchen_collect(&k, 0) && !kitchen_collect(&k, 0));
    CHECK(k.stock[LETTUCE] == 3 && k.xp == 1);
    CHECK(kitchen_step(&k, INT_MAX) && !kitchen_step(&k, INT_MAX));
    CHECK(kitchen_collect(&k, 1) && kitchen_collect(&k, 2));
    CHECK(kitchen_collect(&k, 5) && kitchen_collect(&k, 6));
    CHECK(k.stock[TOMATO] == 5 && k.stock[ONION] == 3 && k.stock[BUN] == 9 && k.xp == 5);
}

static void cooking(void)
{
    Kitchen k;
    kitchen_init(&k);
    CHECK(!kitchen_start(&k, 3, BURGER));
    CHECK(kitchen_start(&k, 3, KETCHUP) && k.stock[TOMATO] == 1);
    CHECK(!kitchen_start(&k, 4, KETCHUP));
    k.coins = 4;
    CHECK(!kitchen_start(&k, 4, PATTY) && k.coins == 4);
    k.coins = 5;
    CHECK(kitchen_start(&k, 4, PATTY) && k.coins == 0);
    CHECK(kitchen_step(&k, 4 * SIM_HZ) && kitchen_collect(&k, 3));
    CHECK(!kitchen_start(&k, 3, BURGER));
    CHECK(kitchen_step(&k, 26 * SIM_HZ) && kitchen_collect(&k, 4));
    CHECK(kitchen_can_start(&k, 3, BURGER) && kitchen_start(&k, 3, BURGER));
    CHECK(k.stock[BUN] == 6 && !k.stock[LETTUCE] && !k.stock[ONION] && !k.stock[TOMATO]);
    CHECK(!k.stock[PATTY] && !k.stock[KETCHUP] && !kitchen_start(&k, 4, SALAD));
    CHECK(kitchen_step(&k, 120 * SIM_HZ) && kitchen_collect(&k, 3));
    CHECK(k.stock[BURGER] == 1 && k.xp == 14);
}

static void pantry_limits(void)
{
    const int limits[FOOD_COUNT] = {
        [LETTUCE]=40, [TOMATO]=40, [ONION]=40, [APPLE]=40, [FOOD_ORANGE]=40,
        [PATTY]=20, [KETCHUP]=20, [BUN]=20, [TOAST]=20, [CROUTONS]=24,
        [BURGER]=10, [SALAD]=10, [JELLIED_TOAST]=10, [JELLY_PATTY]=10,
        [APPLE_JUICE]=10, [ORANGE_JUICE]=10, [SEA_SIR_SALAD]=10,
        [LEMON]=40, [FOOD_LIME]=40, [LEMONADE]=10, [LIMEADE]=10,
        [ORANGE_NUT]=10, [CITRUS_SLURVEY]=10,
        [FOOD_KELP]=40, [KELP_SHAKE]=10,
        [SEA_SALT]=10, [BANANA]=40, [BANANA_ICE]=20, [SALTY_BANANA]=10,
        [POTATO]=40, [KELP_FRIES]=10, [SPONGE_CAKE]=20, [BANANA_BREAD]=10,
        [SEA_FLOWER]=40, [CUP_CORAL]=40, [BOUQUET]=10, [CAPSIZE]=10,
        [CHUM_CHUNKS]=21, [CHUM_PATTY]=20, [CHUM_BURGER]=10
    };
    Kitchen k;
    kitchen_init(&k);
    CHECK(!stock_limit(-1,0) && !stock_limit(FOOD_COUNT,0));
    CHECK(!batch_fits(NULL,BUN,0) && !batch_fits(&k,-1,0) && !batch_fits(&k,FOOD_COUNT,0));
    for (int food = 0; food < FOOD_COUNT; ++food) {
        const Recipe *r = &recipes[food];
        int limit = stock_limit(food,0);
        CHECK(limit == limits[food] && limit > 0 && limit % r->yield == 0);
        if (r->station == FARM) {
            CHECK(stock_limit(food,12) == 130 && stock_limit(food,18) == 190);
            CHECK(stock_limit(food,23) == 240 && stock_limit(food,24) == 250);
            CHECK(stock_limit(food,48) == 490 && stock_limit(food,60) == 610);
            CHECK(stock_limit(food,61) == 620 && stock_limit(food,72) == 730);
            CHECK(stock_limit(food,73) == 740 && stock_limit(food,84) == 850);
            CHECK(stock_limit(food,85) == 860 && stock_limit(food,96) == 970);
        }
        if (r->station == POTS) {
            CHECK(stock_limit(food,6) == 90 && stock_limit(food,7) == 100);
            CHECK(stock_limit(food,12) == 150);
            CHECK(stock_limit(food,24) == 270 && stock_limit(food,30) == 330);
            CHECK(stock_limit(food,31) == 340 && stock_limit(food,36) == 390);
            CHECK(stock_limit(food,37) == 400 && stock_limit(food,42) == 450);
            CHECK(stock_limit(food,43) == 460 && stock_limit(food,48) == 510);
        }
        for (int i = 0; i < FOOD_COUNT; ++i) CHECK(limit >= recipes[i].needs[food]);

        kitchen_init(&k);
        int slot = job_slot(r->station, 0);
        if (food == LEMON || food == FOOD_LIME) {
            CHECK(r->station == FRUIT && !r->seconds && r->yield == 2 && r->xp == 1);
            CHECK(!kitchen_can_start(&k,slot,food) && !kitchen_start(&k,slot,food));
            k.jobs[slot] = (Job){food,0};
            CHECK(!kitchen_valid(&k) && !kitchen_collect(&k,slot));
            continue;
        }
        k.stock[food] = limit;
        for (int i = 0; i < FOOD_COUNT; ++i) k.stock[i] += r->needs[i];
        CHECK(kitchen_start(&k, slot, food) && kitchen_step(&k, INT_MAX));
        CHECK(!batch_fits(&k,food,0) && !kitchen_collect(&k, slot));
        k.stock[food] = limit - r->yield + 1;
        CHECK(!batch_fits(&k,food,0) && !kitchen_collect(&k, slot));
        CHECK(k.stock[food] == limit - r->yield + 1 && !k.xp);
        CHECK(k.jobs[slot].food == food && !k.jobs[slot].ticks);
        --k.stock[food];
        CHECK(batch_fits(&k,food,0) && kitchen_collect(&k, slot));
        CHECK(k.stock[food] == limit && k.xp == r->xp && k.jobs[slot].food == -1);
    }

    kitchen_init(&k);
    k.stock[LETTUCE] = INT_MAX;
    CHECK(kitchen_valid(&k) && !batch_fits(&k,LETTUCE,0));
    CHECK(kitchen_start(&k, 0, LETTUCE) && kitchen_step(&k, INT_MAX));
    CHECK(!kitchen_collect(&k, 0) && k.stock[LETTUCE] == INT_MAX);
    CHECK(kitchen_start(&k, 3, SALAD) && k.stock[LETTUCE] == INT_MAX - 1);
}

static void invalid_input(void)
{
    Kitchen k;
    kitchen_init(&k);
    CHECK(!kitchen_start(&k, -1, LETTUCE) && !kitchen_start(&k, JOB_COUNT, BUN));
    CHECK(!kitchen_start(&k, 0, -1) && !kitchen_start(&k, 0, FOOD_COUNT));
    CHECK(!kitchen_start(&k, 3, BUN) && !kitchen_collect(&k, JOB_COUNT));
    k.stock[BUN] = -1;
    CHECK(!kitchen_valid(&k) && !kitchen_start(&k, 0, TOMATO));
    kitchen_init(&k);
    const Job bad[] = {{-1, 1}, {-2, 0}, {FOOD_COUNT, 0}, {BUN, 0},
                       {LETTUCE, -1}, {LETTUCE, 20 * SIM_HZ + 1}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        k.jobs[0] = bad[i];
        CHECK(!kitchen_valid(&k) && !kitchen_step(&k, 1) && !kitchen_collect(&k, 0));
    }
    k.jobs[0] = (Job){LETTUCE, 0};
    k.stock[LETTUCE] = INT_MAX - 1;
    CHECK(!kitchen_collect(&k, 0) && k.xp == 0);
    k.stock[LETTUCE] = 0;
    k.xp = INT_MAX;
    CHECK(!kitchen_collect(&k, 0) && k.stock[LETTUCE] == 0 && k.jobs[0].food == LETTUCE);
}

int main(void)
{
    saved_slots();
    kelp_shake();
    jelly_recipes();
    sea_sir_salad();
    chum_recipes();
    parallel_jobs();
    cooking();
    pantry_limits();
    invalid_input();
    return 0;
}
