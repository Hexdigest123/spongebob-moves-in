#include "core/day.h"
#include "core/level.h"
#include "core/season.h"

#include <limits.h>

_Static_assert(FLOWER_LEVEL >= FLOWER_RECIPE_LEVEL, "Open the shop after learning Flower");

// Leveling.csv awards the Flower recipe before its producer opens. Derive
// ownership from lifetime XP so crossing 13 and reopening old towns agree.
bool flower_learned(const FirstDay *d)
{
    return d && town_level(d->kitchen.xp).number >= FLOWER_RECIPE_LEVEL;
}

// Wishtables.csv: 60014 in 1, 2, 8 and 26; 70001 in 8 and 20.
bool gift_accepts(int who, int food)
{
    return food == BOUQUET ? who == SPONGEBOB || who == DAVE || who == JUDY || who == FRANK :
           food == CAPSIZE && (who == JUDY || who == PUFF);
}

int gift_recipient(const FirstDay *d, int food)
{
    if (!d || !gift_item(food) || !day_recipe(d,food)) return -1;
    int id = d->gifts[food-BOUQUET].recipient;
    return id > 0 && gift_accepts(id-1,food) && day_present(d,id-1) ? id-1 : -1;
}

Payout gift_reward(int food)
{
    if (food == BOUQUET) return (Payout){180,1,0};
    if (food == CAPSIZE) return (Payout){215,1,0};
    return (Payout){0};
}

bool gifts_valid(const FirstDay *d)
{
    for (int i = 0; i < 2; ++i) {
        const GiftOrder *order = &d->gifts[i];
        if (!day_built(d,FLOWER_LOT+i)) {
            if (order->recipient || order->delivered || order->cooldown || order->extra_slots)
                return false;
        } else if (gift_recipient(d,BOUQUET+i) < 0 || order->delivered < 0 ||
                   (unsigned)order->extra_slots >= GIFT_SLOTS ||
                   (unsigned)order->cooldown > ACTIVITY_COOLDOWN_TICKS ||
                   (order->cooldown && !order->delivered)) return false;
    }
    // Nothing can have been harvested or arranged without at least one pot.
    if (!day_built(d,FIRST_POT)) {
        if (d->gifts[0].delivered) return false;
        for (int i = SEA_FLOWER; i <= CAPSIZE; ++i)
            if (d->kitchen.stock[i]) return false;
        for (int i = 0; i < GIFT_SLOTS; ++i)
            if (d->kitchen.jobs[job_slot(FLORIST,i)].food >= 0) return false;
    }
    return true;
}

bool day_add_gift_slot(FirstDay *d, Station station)
{
    if (!d || (station != FLORIST && station != PERFUMERY) || d->jelly < GIFT_SLOT_PRICE) return false;
    int n = day_slots(d,station);
    if (n <= 0 || n >= GIFT_SLOTS) return false;
    d->jelly -= GIFT_SLOT_PRICE;
    ++d->gifts[station-FLORIST].extra_slots;
    return true;
}

bool day_give(FirstDay *d, int who, int food, int delivered, Payout *paid)
{
    if ((unsigned)who >= RESIDENT_COUNT || gift_recipient(d,food) != who ||
        day_away(d,who) || d->visits[who] > 0 || d->kitchen.stock[food] <= 0) return false;
    GiftOrder *order = &d->gifts[food-BOUQUET];
    Payout reward = gift_reward(food);
    if (order->cooldown || order->delivered != delivered || delivered == INT_MAX ||
        !day_credit(d,reward)) return false;
    --d->kitchen.stock[food];
    ++order->delivered;
    order->cooldown = ACTIVITY_COOLDOWN_TICKS;
    // Rotate among present recipients without touching hunger or the wish RNG.
    for (int n = 1; n <= RESIDENT_COUNT; ++n) {
        int next = (who+n)%RESIDENT_COUNT;
        if (!gift_accepts(next,food) || !day_present(d,next)) continue;
        order->recipient = next+1;
        break;
    }
    season_give(d,food);
    if (paid) *paid = reward;
    return true;
}
