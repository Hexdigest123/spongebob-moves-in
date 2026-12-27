#include "core/selling.h"

#include <limits.h>

int sale_price(const FirstDay *d, int food)
{
    /* Desktop prices: Resources.csv Reward Gold / 5, rounded down and capped
       below the coin cost per unit including ingredients, minimum one coin.
       Two tomatoes cost two coins, so those alone break even. */
    static const int prices[FOOD_COUNT] = {
        [LETTUCE] = 1, [TOMATO] = 1, [ONION] = 3, [PATTY] = 2,
        [KETCHUP] = 1, [BURGER] = 9, [SALAD] = 2, [BUN] = 4,
        [TOAST] = 3, [JELLIED_TOAST] = 9, [JELLY_PATTY] = 10,
        [APPLE] = 4, [FOOD_ORANGE] = 3, [APPLE_JUICE] = 16, [ORANGE_JUICE] = 14,
        [CROUTONS] = 1, [SEA_SIR_SALAD] = 15,
        [CHUM_CHUNKS] = 4, [CHUM_PATTY] = 6, [CHUM_BURGER] = 10,
        // Keep four harvest-only fruits worth less than the finished juice.
        [LEMON] = 4, [FOOD_LIME] = 4, [LEMONADE] = 17, [LIMEADE] = 18,
        [ORANGE_NUT] = 29, [CITRUS_SLURVEY] = 126,
        [FOOD_KELP] = 5, [KELP_SHAKE] = 11, [SEA_SALT] = 7,
        [BANANA] = 5, [BANANA_ICE] = 17, [SALTY_BANANA] = 18,
        [POTATO] = 8, [KELP_FRIES] = 26, [SPONGE_CAKE] = 14, [BANANA_BREAD] = 23,
        [SEA_FLOWER] = 11, [CUP_CORAL] = 15, [BOUQUET] = 36, [CAPSIZE] = 43,
        [TOMATO_BISQUE] = 46, [DUTCHMANS_DOUBLE] = 15, [SEAWEED_SALAD] = 12, [CRYING_JOHNNY] = 12,
        [BRUSCHETTA] = 11, [VEGGIE_PATTY] = 6, [KETCHUP_KABOBS] = 7, [KRABBY_KLONE] = 13,
        [WANNANANA] = 17, [LEMON_GELATO] = 18, [SAILORS_SURPRISE] = 24,
        // Paprika: 15/5. Zero-gold mill ingredients use cost/5 like Chum Chunks.
        // Finished chum uses the desktop wish payout divided by five.
        [PAPRIKA] = 3, [CHUM_SLURRY] = 6, [CHUM_GREASE] = 5, [CHUM_SHAKE] = 12, [CHUM_FRIES] = 21
    };
    if (!d || d->wishes[DAVE].served <= 0 || food < 0 || food >= FOOD_COUNT ||
        !day_recipe(d, food)) return 0;
    return prices[food];
}

int sale_quote(const FirstDay *d, int food, int quantity)
{
    int price = sale_price(d, food);
    if (!price || quantity <= 0 || quantity > d->kitchen.stock[food] ||
        d->kitchen.coins < 0 || quantity > (INT_MAX - d->kitchen.coins) / price) return 0;
    return quantity * price;
}

bool day_sell(FirstDay *d, int food, int quantity)
{
    int total = sale_quote(d, food, quantity);
    if (!total) return false;
    d->kitchen.stock[food] -= quantity;
    d->kitchen.coins += total;
    return true;
}
