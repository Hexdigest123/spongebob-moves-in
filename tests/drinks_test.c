#include "core/selling.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static void plant(FirstDay *d, Town *town, Kind kind)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object tree = {kind,x,y};
            if (day_check(d,town,tree,-1) != PLACE_OK) continue;
            CHECK(day_build(d,town,tree));
            return;
        }
    CHECK(0);
}

static void craft(FirstDay *d, int food, int did, int seconds, int xp)
{
    int slot = job_slot(JUICER,0);
    int coins = d->kitchen.coins, before = d->kitchen.xp;
    CHECK(recipe_drink(food) && recipes[food].did == did);
    CHECK(day_start(d,slot,food));
    CHECK(d->kitchen.jobs[slot].ticks == seconds*SIM_HZ);
    day_step(d,seconds*SIM_HZ);
    CHECK(day_collect(d,slot));
    CHECK(d->kitchen.coins == coins && d->kitchen.xp == before+xp);
    CHECK(d->kitchen.stock[food] == 1 && day_valid(d));
}

static void wish(FirstDay town, int who, int food, int gold, int seconds)
{
    CHECK(sale_price(&town,food) == gold/5);
    town.wishes[who] = (Wish){TOAST,0,1};
    town.wish_age[who] = WISH_TICKS-1;
    int draws = 0;
    for (unsigned seed = 1; seed <= 512; ++seed) {
        FirstDay d = town;
        d.random = seed;
        d.kitchen.stock[food] = 0;
        CHECK(day_wish_step(&d,1) == (1u << who));
        CHECK(d.wishes[who].food != food);

        d = town;
        d.random = seed;
        d.wishes[JUDY] = (Wish){APPLE_JUICE,1,1};
        CHECK(day_wish_step(&d,1) == (1u << who));
        CHECK(!recipe_drink(d.wishes[who].food));

        d = town;
        d.random = seed;
        CHECK(day_wish_step(&d,1) == (1u << who));
        if (d.wishes[who].food != food) continue;
        ++draws;
        CHECK(day_offer(&d,who).coins == gold && day_offer(&d,who).xp == 1);
        CHECK(day_deliver(&d,who,1,NULL) && !d.kitchen.stock[food]);
        CHECK(!recipe_drink(d.wishes[who].food));
        int ticks = d.wishes[who].wait;
        CHECK(ticks >= (seconds+1)*SIM_HZ && ticks <= (seconds+3)*SIM_HZ);
        CHECK(day_valid(&d));
        if (food == CITRUS_SLURVEY) {
            d.wishes[who].wait = (seconds+3)*SIM_HZ+1;
            CHECK(!day_valid(&d));
        }
    }
    CHECK(draws > 0);
}

int main(void)
{
    FirstDay d;
    Town town;
    day_init(&d);
    CHECK(day_town(&d,&town));
    CHECK(day_build(&d,&town,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.coins = 50000;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&town,(Object){BAKERY,20,9}));
    CHECK(day_expand(&d,1));
    CHECK(day_start_clearing(&d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&d,&town,(Object){MOAI,10,1}));
    CHECK(day_build(&d,&town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&d,&town,(Object){NET_STORE,12,5}));
    d.kitchen.xp = 1500;
    CHECK(day_expand(&d,2));
    CHECK(day_build(&d,&town,(Object){JUDY_HOME,24,0}));
    CHECK(day_build(&d,&town,(Object){HARRY_HOME,24,2}));
    CHECK(day_build(&d,&town,(Object){TREEDOME,18,0}));
    CHECK(day_build(&d,&town,(Object){MARKET,15,5}));
    CHECK(day_recipe(&d,APPLE) && day_recipe(&d,FOOD_ORANGE));
    CHECK(!day_recipe(&d,LEMON) && !day_recipe(&d,FOOD_LIME));
    CHECK(day_build(&d,&town,(Object){JUICE_BAR,9,5}));
    d.kitchen.xp = 31000;
    CHECK(!day_recipe(&d,ORANGE_NUT));
    d.kitchen.xp = 1500;
    plant(&d,&town,ORANGE_TREE);
    CHECK(!day_recipe(&d,ORANGE_NUT));
    CHECK(day_recipe(&d,APPLE_JUICE) && day_recipe(&d,ORANGE_JUICE));
    d.kitchen.xp = 1874;
    CHECK(!day_recipe(&d,ORANGE_NUT));
    d.kitchen.xp = 1875;
    CHECK(day_recipe(&d,ORANGE_NUT));
    d.kitchen.xp = 31000;
    CHECK(!day_recipe(&d,LEMONADE) && !day_recipe(&d,LIMEADE));
    plant(&d,&town,LEMON_TREE);
    CHECK(day_recipe(&d,LEMON) && day_recipe(&d,LEMONADE));
    CHECK(!day_recipe(&d,CITRUS_SLURVEY));
    plant(&d,&town,LIME_TREE);
    CHECK(day_recipe(&d,FOOD_LIME) && day_recipe(&d,LIMEADE) && day_recipe(&d,CITRUS_SLURVEY));
    d.construction[JUICE_LOT] = 1;
    CHECK(day_recipe(&d,LEMON) && day_recipe(&d,FOOD_LIME));
    CHECK(!day_recipe(&d,LEMONADE) && !day_recipe(&d,LIMEADE));
    CHECK(!day_recipe(&d,ORANGE_NUT) && !day_recipe(&d,CITRUS_SLURVEY));
    d.construction[JUICE_LOT] = 0;
    CHECK(recipes[LEMON].did == 10004 && recipes[FOOD_LIME].did == 10005);
    CHECK(!day_start(&d,job_slot(FRUIT,0),LEMON) && !day_start(&d,job_slot(FRUIT,0),FOOD_LIME));
    CHECK(sale_price(&d,LEMON) == 4 && sale_price(&d,FOOD_LIME) == 4);

    int *stock = d.kitchen.stock;
    stock[LEMON] = stock[FOOD_LIME] = stock[FOOD_ORANGE] = 4;
    craft(&d,LEMONADE,20001,240,14);
    CHECK(!stock[LEMON]);
    wish(d,SANDY,LEMONADE,86,480);
    craft(&d,LIMEADE,20002,480,14);
    CHECK(!stock[FOOD_LIME]);
    wish(d,SQUIDWARD,LIMEADE,90,864);
    CHECK(!day_start(&d,job_slot(JUICER,0),ORANGE_NUT));
    stock[ORANGE_JUICE] = 1;
    craft(&d,ORANGE_NUT,30008,300,14);
    CHECK(!stock[FOOD_ORANGE] && !stock[ORANGE_JUICE]);
    wish(d,PATRICK,ORANGE_NUT,147,600);
    stock[ORANGE_JUICE] = 1;
    stock[LEMONADE] = 4;
    stock[LIMEADE] = 3;
    CHECK(!day_start(&d,job_slot(JUICER,0),CITRUS_SLURVEY));
    ++stock[LIMEADE];
    craft(&d,CITRUS_SLURVEY,30004,21600,26);
    CHECK(!stock[ORANGE_JUICE] && !stock[LEMONADE] && !stock[LIMEADE]);
    wish(d,HARRY,CITRUS_SLURVEY,630,21600);
    return 0;
}
