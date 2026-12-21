#include "core/city_internal.h"

// Saved IDs 0..5 are the regular cycle. IDs 6..8 replace the last special
// in rounds 1, 3 and 5 with VendingStock.csv DID 9500 at refresh time only.
enum { CYCLE = 6, ROUNDS = CYCLE + CYCLE/2 };
static const MarketOffer specials[CYCLE][MARKET_OFFERS] = {
    {{LETTUCE,4,4}, {TOMATO,4,3}, {BUN,8,2}},
    {{ONION,7,3},   {KETCHUP,5,2}, {PATTY,8,2}},
    {{TOAST,12,2},  {PATTY,7,3},   {LETTUCE,5,5}},
    {{BUN,9,3},     {TOMATO,5,4},  {ONION,6,2}},
    {{KETCHUP,4,3}, {ONION,8,2},   {TOAST,14,1}},
    {{PATTY,9,2},   {BUN,7,2},     {LETTUCE,4,3}},
};

static int phase(int round)
{
    return round < CYCLE ? round : 2*(round-CYCLE)+1;
}

static MarketOffer special(int round, int index)
{
    if (round >= CYCLE && index == MARKET_OFFERS-1)
        return (MarketOffer){CHUM_CHUNKS,15+5*(round-CYCLE),1};
    return specials[phase(round)][index];
}

bool market_valid(const FirstDay *day)
{
    if (!day) return false;
    const MarketStock *m = &day->market;
    if ((unsigned)m->round >= ROUNDS || (unsigned)m->elapsed >= MARKET_TICKS) return false;
    bool open = day_built(day,MARKET_LOT);
    if (!open && (m->round || m->elapsed)) return false;
    for (int i = 0; i < MARKET_OFFERS; ++i) {
        MarketOffer offer = special(m->round,i);
        if (m->sold[i] < 0 || m->sold[i] > offer.left || (!open && m->sold[i])) return false;
        if (open && !day_recipe(day,offer.food)) return false;
    }
    return true;
}

MarketOffer day_market_offer(const FirstDay *day, int index)
{
    if ((unsigned)index >= MARKET_OFFERS || !market_valid(day) || !day_built(day,MARKET_LOT))
        return (MarketOffer){-1,0,0};
    MarketOffer offer = special(day->market.round,index);
    offer.left -= day->market.sold[index];
    return offer;
}

bool day_market_buy(FirstDay *day, int index)
{
    return city_market_buy(NULL,day,index);
}

bool city_market_buy(const City *city, FirstDay *day, int index)
{
    if (!day || (city && (!city->attached || city->story != day))) return false;
    MarketOffer offer = day_market_offer(day,index);
    // Specials occupy one space even when the recipe yields a larger batch.
    if (!offer.left || !kitchen_valid(&day->kitchen) || day->kitchen.coins < offer.price ||
        day->kitchen.stock[offer.food] >= city_stock_limit(city,day,offer.food)-counter_held(city,offer.food))
        return false;
    day->kitchen.coins -= offer.price;
    ++day->kitchen.stock[offer.food];
    ++day->market.sold[index];
    return true;
}

void market_step(FirstDay *day, int active_ticks)
{
    if (active_ticks <= 0 || !day || !day_built(day,MARKET_LOT) || !market_valid(day)) return;
    MarketStock *m = &day->market;
    int64_t total = (int64_t)m->elapsed + active_ticks;
    m->elapsed = (int)(total % MARKET_TICKS);
    if (total < MARKET_TICKS) return;
    int round = (phase(m->round) + (int)(total / MARKET_TICKS)) % CYCLE;
    if (round % 2 && day_recipe(day,CHUM_CHUNKS)) round = CYCLE + round/2;
    *m = (MarketStock){.round=round, .elapsed=m->elapsed};
}
