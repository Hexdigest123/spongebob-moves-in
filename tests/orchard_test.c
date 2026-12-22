#include "core/day.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay day;
static Town town;

static void market(void)
{
    day_init(&day);
    CHECK(day_town(&day,&town));
    CHECK(day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    day.harvests = 63;
    day.kitchen.coins = 100000;
    day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}));
    CHECK(day_expand(&day,1));
    CHECK(day_start_clearing(&day,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&day,&town,(Object){MOAI,10,1}));
    CHECK(day_build(&day,&town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&day,&town,(Object){NET_STORE,12,5}));
    day.kitchen.xp = 754075;
    CHECK(!day_tree_limit(&day,ORANGE_TREE));
    CHECK(day_begin_build(&day,&town,(Object){MARKET,15,5},0));
    CHECK(!day_tree_limit(&day,ORANGE_TREE));
    CHECK(!day_build(&day,&town,(Object){ORANGE_TREE,9,0}));
    CHECK(day_build_step(&day,build_ticks(MARKET_LOT)));
    CHECK(!day.tree_seed && !day_trees(&day,-1) && day_valid(&day));
}

static void gates(void)
{
    market();
    const int unlock[] = {7975,1150,17775,30775};
    for (int i = 0; i < TREE_TYPES; ++i) {
        int kind = APPLE_TREE+i;
        day.kitchen.xp = unlock[i]-1;
        CHECK(!day_tree_limit(&day,kind));
        CHECK(!day_begin_build(&day,&town,(Object){kind,9,0},0));
        ++day.kitchen.xp;
        CHECK(day_tree_limit(&day,kind) == 1);
    }
    day.kitchen.xp = 1499;
    Object orange = {ORANGE_TREE,9,0};
    day.kitchen.coins = 599;
    CHECK(!day_build(&day,&town,orange));
    CHECK(day.kitchen.coins == 599 && !day.tree_seed);
    day.kitchen.coins = 2000;
    CHECK(!day_begin_build(&day,&town,orange,1));
    CHECK(day_build(&day,&town,orange));
    CHECK(day.kitchen.xp == 1500 && day.kitchen.coins == 1650); // level 7 reward
    orange.x++;
    CHECK(!day_build(&day,&town,orange));
    day.kitchen.xp = 1875;
    CHECK(day_tree_limit(&day,ORANGE_TREE) == 2 && day_build(&day,&town,orange));
    CHECK(day_valid(&day));
    day.kitchen.xp = 1874;
    CHECK(!day_valid(&day));
}

static void capacity(void)
{
    market();
    CHECK(day_expand(&day,2));
    CHECK(STORY_TREES == 24 && STORY_TREES_PER_KIND == 6);
    for (int i = 0; i < TREE_TYPES; ++i) {
        int kind = APPLE_TREE+i;
        CHECK(day_tree_limit(&day,kind) == STORY_TREES_PER_KIND);
        for (int x = 18; x < 18+STORY_TREES_PER_KIND; ++x)
            CHECK(day_build(&day,&town,(Object){kind,x,i}));
        CHECK(!day_build(&day,&town,(Object){kind,24,i}));
        CHECK(!orchard_plant(&day,(Object){kind,24,i}));
        CHECK(day_trees(&day,kind) == STORY_TREES_PER_KIND && !city_orchard(&day));
    }
    CHECK(day_trees(&day,-1) == STORY_TREES && day_valid(&day));
    FirstDay bad = day;
    bad.trees[0].kind = LIME_TREE;
    CHECK(city_orchard(&bad) && !orchard_valid(&bad));
    CHECK(day_advance(&day,INT_MAX,true));
    CHECK(day_harvest_tree(&day,STORY_TREES-1) && day_valid(&day));
}

static void lifecycle(void)
{
    market();
    unsigned wishes = day.random;
    int fish = day.fishing_seed;
    const int price[] = {1100,600,2500,3600}, seconds[] = {10800,1200,21600,36000};
    const int foods[] = {APPLE,FOOD_ORANGE,LEMON,FOOD_LIME};
    for (int i = 0; i < TREE_TYPES; ++i) {
        int coins = day.kitchen.coins, xp = day.kitchen.xp;
        CHECK(day_begin_build(&day,&town,(Object){APPLE_TREE+i,9+i,0},0));
        CHECK(day.kitchen.coins == coins-price[i] && day.kitchen.xp == xp+1);
        CHECK(day.trees[i].ticks == seconds[i]*SIM_HZ && !day_harvest_tree(&day,i));
    }
    CHECK(!day_harvest_tree(&day,-1) && !day_harvest_tree(&day,TREE_LIMIT));
    day.boost[FRUIT] = BOOST_MAX_TICKS;
    day.upgrades[FRUIT] = UPGRADE_LIMIT;
    day_advance(&day,60*SIM_HZ-1,true);
    CHECK(day.trees[1].ticks == 20 && day.trees[0].ticks == 9600*SIM_HZ+20);
    CHECK(day_step(&day,20) && !day.trees[1].ticks);
    CHECK(day_advance(&day,1800*SIM_HZ,true));
    CHECK(!orchard_step(&day,1));
    for (int i = 0; i < TREE_TYPES; ++i) {
        FruitTree tree = day.trees[i];
        CHECK(!tree.ticks && tree.yield >= 2 && tree.yield <= 6);
        int food = foods[i], limit = day_stock_limit(&day,food), xp = day.kitchen.xp;
        unsigned seed = day.tree_seed;
        day.kitchen.stock[food] = limit-tree.yield+1;
        CHECK(!day_harvest_tree(&day,i));
        CHECK(day.tree_seed == seed && day.kitchen.xp == xp && !day.trees[i].ticks);
        CHECK(day.trees[i].yield == tree.yield && day.kitchen.stock[food] == limit-tree.yield+1);
        --day.kitchen.stock[food];
        CHECK(day_harvest_tree(&day,i) && !day_harvest_tree(&day,i));
        CHECK(day.kitchen.stock[food] == limit && day.kitchen.xp == xp+1);
        CHECK(day.tree_seed != seed && day.trees[i].ticks == seconds[i]*SIM_HZ);
    }
    CHECK(wishes == day.random && fish == day.fishing_seed && day_valid(&day));
    day.kitchen.xp = INT_MAX;
    day.kitchen.stock[APPLE] = 0;
    day.trees[0].ticks = 0;
    CHECK(!day_harvest_tree(&day,0) && !day.kitchen.stock[APPLE] && !day.trees[0].ticks);
}

static void layout(void)
{
    market();
    int base = town.count;
    CHECK(day_build_facing(&day,&town,(Object){STREET_LIGHT,9,0},1));
    CHECK(day_set_light(&day,&town,base,7));
    CHECK(day_start_clearing(&day,(Cell){10,0},0,CLAM,NULL));
    CHECK(!day_build(&day,&town,(Object){APPLE_TREE,9,0}));
    CHECK(!day_build(&day,&town,(Object){APPLE_TREE,10,0}));
    CHECK(!day_build(&day,&town,(Object){APPLE_TREE,10,19}));
    CHECK(!day_build(&day,&town,(Object){APPLE_TREE,0,0}));
    CHECK(!day.tree_seed);
    CHECK(day_build(&day,&town,(Object){APPLE_TREE,11,0}));
    CHECK(day_build(&day,&town,(Object){GARDEN,12,0}));
    CHECK(day_build(&day,&town,(Object){ORANGE_TREE,13,0}));
    CHECK(town.objects[base].kind == GARDEN && town.objects[base+1].kind == APPLE_TREE);
    CHECK(town.light_mode[base+3] == 7 && town.flipped[base+3]);
    CHECK(!day_road(&day,&town,(Cell){11,0},true));
    CHECK(!day_move(&day,&town,base,(Cell){11,0}));
    CHECK(!day_move(&day,&town,base+1,(Cell){12,0}));
    CHECK(!day_move_facing(&day,&town,base+1,(Cell){14,0},1));
    day_step(&day,45);
    FruitTree old = day.trees[0];
    unsigned seed = day.tree_seed;
    CHECK(day_move(&day,&town,base+1,(Cell){14,0}));
    CHECK(day_remove_light(&day,&town,base+3));
    CHECK(day_town(&day,&town) && day_valid(&day));
    CHECK(day_tree_at(&day,(Cell){11,0}) == -1 && day_tree_at(&day,(Cell){14,0}) == 0);
    CHECK(day_tree_at(&day,(Cell){13,0}) == 1 && day_trees(&day,-1) == 2);
    CHECK(day.trees[0].ticks == old.ticks && day.trees[0].yield == old.yield && day.tree_seed == seed);

    FirstDay bad = day;
    bad.tree_seed = 0;
    CHECK(!day_valid(&bad));
    bad = day;
    bad.trees[0].kind = MARKET;
    CHECK(!day_valid(&bad));
    bad = day;
    bad.trees[0].ticks = 10800*SIM_HZ+1;
    CHECK(!day_valid(&bad));
    bad = day;
    bad.trees[0].yield = 7;
    CHECK(!day_valid(&bad));
    bad = day;
    bad.trees[1].x = 14;
    CHECK(!day_valid(&bad));
    bad = day;
    bad.trees[0] = (FruitTree){0};
    CHECK(!day_valid(&bad));
    bad = day;
    bad.trees[TREE_LIMIT-1].ticks = 1;
    CHECK(!day_valid(&bad));
}

int main(void)
{
    gates();
    capacity();
    lifecycle();
    layout();
    return 0;
}
