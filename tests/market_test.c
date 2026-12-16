#include "core/selling.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static void rejected(FirstDay *d, int index)
{
    FirstDay before;
    memcpy(&before,d,sizeof before);
    CHECK(!day_market_buy(d,index));
    CHECK(!memcmp(&before,d,sizeof before));
}

static void unlock(FirstDay *d, Town *town)
{
    day_init(d);
    CHECK(day_valid(d) && day_town(d,town));
    CHECK(day_build(d,town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 50000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,town,(Object){BAKERY,20,9}));
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,town,(Object){MOAI,10,1}));
    CHECK(day_build(d,town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(d,town,(Object){NET_STORE,12,5}));
    CHECK(day_begin_build(d,town,(Object){MARKET,15,5},false));
    day_advance(d,MARKET_TICKS,true);
    CHECK(day_market_offer(d,0).food == -1 && day_valid(d));
    rejected(d,0);
    d->market.elapsed = 1;
    CHECK(!day_valid(d));
    d->market.elapsed = 0;
    CHECK(day_build_step(d,build_ticks(MARKET_LOT)));
    CHECK(day_valid(d) && day_recipe(d,APPLE) && day_recipe(d,FOOD_ORANGE));
}

static void purchases(FirstDay d)
{
    rejected(&d,-1);
    rejected(&d,MARKET_OFFERS);
    MarketOffer a = day_market_offer(&d,0);
    CHECK(a.food == LETTUCE && a.left > 1);
    d.kitchen.stock[LETTUCE] = 0;
    int grill = job_slot(GRILL,0);
    CHECK(!day_can_start(&d,grill,SALAD));
    int coins = d.kitchen.coins, xp = d.kitchen.xp, jelly = d.jelly;
    unsigned random = d.random;
    CHECK(day_market_buy(&d,0));
    CHECK(d.kitchen.coins == coins-a.price && d.kitchen.stock[LETTUCE] == 1);
    CHECK(d.kitchen.xp == xp && d.jelly == jelly && d.random == random);
    CHECK(day_start(&d,grill,SALAD) && !d.kitchen.stock[LETTUCE]);
    for (int i = 1; i < a.left; ++i) CHECK(day_market_buy(&d,0));
    CHECK(!day_market_offer(&d,0).left && day_valid(&d));
    rejected(&d,0);
    market_step(&d,6*MARKET_TICKS);
    CHECK(day_market_offer(&d,0).left == a.left);

    d.kitchen.coins = a.price-1;
    rejected(&d,0);
    d.kitchen.coins = a.price;
    int limit = day_stock_limit(&d,LETTUCE);
    d.kitchen.stock[LETTUCE] = limit-1;
    CHECK(!day_batch_fits(&d,LETTUCE) && day_market_buy(&d,0));
    CHECK(!d.kitchen.coins && d.kitchen.stock[LETTUCE] == limit);
    d.kitchen.coins = INT_MAX;
    rejected(&d,0);
    d.kitchen.stock[LETTUCE] = limit+1;
    rejected(&d,0);
    d.kitchen.stock[LETTUCE] = INT_MAX;
    rejected(&d,0);
    d.kitchen.stock[LETTUCE] = -1;
    rejected(&d,0);
}

static void rotation(FirstDay d)
{
    FirstDay other = d;
    CHECK(day_market_buy(&d,1));
    day_advance(&d,MARKET_TICKS-1,true);
    CHECK(d.market.round == 0 && d.market.elapsed == MARKET_TICKS-1 && d.market.sold[1] == 1);
    CHECK(!other.market.elapsed && !other.market.sold[1]);
    day_advance(&d,1,false);
    CHECK(d.market.round == 1 && !d.market.elapsed && !d.market.sold[1]);
    CHECK(day_market_offer(&d,1).food != day_market_offer(&other,1).food);
    market_step(&other,MARKET_TICKS-1);
    market_step(&other,INT_MAX);
    int64_t total = (int64_t)INT_MAX + MARKET_TICKS-1;
    CHECK(other.market.round == total/MARKET_TICKS%6 && other.market.elapsed == total%MARKET_TICKS);
    d.market.sold[2] = INT_MAX;
    CHECK(!day_valid(&d));
    rejected(&d,2);
    d.market = (MarketStock){.elapsed=MARKET_TICKS};
    CHECK(!market_valid(&d));
    d.market = (MarketStock){.round=INT_MAX};
    CHECK(!market_valid(&d));
    rejected(&d,0);
}

static void chum(FirstDay d)
{
    market_step(&d,MARKET_TICKS);
    MarketOffer fallback = day_market_offer(&d,2);
    CHECK(fallback.food == PATTY && day_market_buy(&d,2));
    d.lots[CHUM_LOT] = (Cell){20,5};
    d.lots[CHUMINATOR_LOT] = (Cell){18,1};
    CHECK(day_market_offer(&d,2).food == fallback.food);
    CHECK(day_market_offer(&d,2).left == fallback.left-1);
    const int prices[] = {20,25,15};
    int chunks = 0;
    for (int r = 0; r < 6; ++r) {
        market_step(&d,MARKET_TICKS);
        for (int i = 0; i < MARKET_OFFERS; ++i) {
            MarketOffer a = day_market_offer(&d,i);
            CHECK(a.left > 0 && a.price > sale_price(&d,a.food));
            for (int j = 0; j < i; ++j) CHECK(a.food != day_market_offer(&d,j).food);
            bool usable = false;
            for (int j = 0; j < FOOD_COUNT; ++j)
                if (day_recipe(&d,j) && recipes[j].needs[a.food]) usable = true;
            CHECK(usable);
            if (a.food != CHUM_CHUNKS) continue;
            CHECK(chunks < 3 && a.left == 1 && a.price == prices[chunks]);
            d.construction[CHUMINATOR_LOT] = 1;
            CHECK(!market_valid(&d));
            rejected(&d,i);
            d.construction[CHUMINATOR_LOT] = 0;
            CHECK(day_market_buy(&d,i));
            rejected(&d,i);
            ++chunks;
        }
    }
    CHECK(chunks == 3 && d.kitchen.stock[CHUM_CHUNKS] == 3);
    CHECK(day_start(&d,job_slot(CHUM_GRILL,0),CHUM_PATTY));
}

int main(void)
{
    FirstDay d;
    Town town;
    unlock(&d,&town);
    purchases(d);
    rotation(d);
    chum(d);
    return 0;
}
