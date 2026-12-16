#include "core/selling.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(EXIT_FAILURE); \
} } while (0)

static void reject(FirstDay *d, int food, int quantity)
{
    FirstDay before;
    memcpy(&before, d, sizeof before);
    CHECK(!sale_quote(d, food, quantity));
    CHECK(!day_sell(d, food, quantity));
    CHECK(!memcmp(&before, d, sizeof before));
}

int main(void)
{
    FirstDay d;
    Town town;
    day_init(&d);
    CHECK(!sale_price(NULL, BUN) && !sale_quote(NULL, BUN, 1) && !day_sell(NULL, BUN, 1));
    CHECK(day_town(&d, &town));
    CHECK(day_build(&d, &town, (Object){PINEAPPLE,13,21}));
    d.harvests = 3; // Both starter crops harvested.
    d.kitchen.coins = 200;
    d.kitchen.stock[BURGER] = 4;
    CHECK(day_build(&d, &town, (Object){DAVE_HOME,20,21}));
    for (int food = 0; food < FOOD_COUNT; ++food) {
        CHECK(!sale_price(&d, food));
        reject(&d, food, 1);
    }
    CHECK(day_deliver(&d, DAVE, 0, NULL) && day_valid(&d));
    for (int food = TOAST; food < FOOD_COUNT; ++food) {
        d.kitchen.stock[food] = 1;
        CHECK(!sale_price(&d, food));
        reject(&d, food, 1);
        d.kitchen.stock[food] = 0;
    }
    reject(&d, -1, 1);
    reject(&d, FOOD_COUNT, 1);
    reject(&d, INT_MAX, 1);
    reject(&d, BURGER, INT_MIN);
    reject(&d, BURGER, -1);
    reject(&d, BURGER, 0);
    reject(&d, BURGER, 4);

    FirstDay kelp = d;
    kelp.lots[NET_LOT] = (Cell){10,10};
    kelp.kitchen.stock[FOOD_KELP] = 2;
    CHECK(sale_quote(&kelp, FOOD_KELP, 2) == 10 && !sale_price(&kelp, KELP_SHAKE));
    kelp.lots[KELPSHAKE_LOT] = (Cell){14,10};
    kelp.kitchen.stock[KELP_SHAKE] = 1;
    CHECK(day_sell(&kelp, KELP_SHAKE, 1) && kelp.kitchen.coins == d.kitchen.coins + 11);

    CHECK(day_build(&d, &town, (Object){BAKERY,20,9}));
    CHECK(sale_price(&d, TOAST) == 3 && !sale_price(&d, CROUTONS));
    CHECK(day_start(&d, job_slot(OVEN, 0), TOAST));
    reject(&d, TOAST, 1); // In production, not collected.
    FirstDay expected;
    memcpy(&expected, &d, sizeof d);
    CHECK(sale_price(&d, BURGER) == 9 && sale_quote(&d, BURGER, 2) == 18);
    CHECK(!memcmp(&expected, &d, sizeof d));
    expected.kitchen.coins += 18;
    expected.kitchen.stock[BURGER] -= 2;
    CHECK(day_sell(&d, BURGER, 2) && !memcmp(&expected, &d, sizeof d));
    reject(&d, BURGER, 2);

    const char *path = "selling-test.town";
    CHECK(day_save(&d, path));
    day_init(&d);
    CHECK(day_load(&d, path) && !remove(path));
    CHECK(d.kitchen.coins == expected.kitchen.coins && d.kitchen.stock[BURGER] == 1);
    CHECK(sale_quote(&d, BURGER, 1) == 9);
    reject(&d, BURGER, 2);

    d.kitchen.coins = -1;
    reject(&d, BURGER, 1);
    d.kitchen.coins = 0;
    d.kitchen.stock[BURGER] = INT_MAX;
    reject(&d, BURGER, INT_MAX);
    d.kitchen.coins = INT_MAX - 9;
    reject(&d, BURGER, 2);
    CHECK(day_sell(&d, BURGER, 1) && d.kitchen.coins == INT_MAX);
    reject(&d, BURGER, 1);
    return 0;
}
