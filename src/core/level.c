#include "core/level.h"

#include <limits.h>
#include <stddef.h>

// Leveling.csv: cumulative XP, Reward Gold and Reward Jelly. Missing rewards
// are zero. Special recipe 60002 follows lifetime XP in flower_learned().
static const struct { int xp, coins, jelly; } levels[] = {
    {0,0,0},         {155,115,10},    {300,200,10},    {475,250,10},    {800,250,5},
    {1150,250,5},    {1500,250,5},    {1875,250,5},    {2325,250,5},    {2925,250,5},
    {3725,500,5},    {4775,500,5},    {6150,500,5},    {7975,500,5},    {10375,500,5},
    {13575,1000,5},  {17775,1000,5},  {23375,1000,5},  {30775,1000,5},  {40275,1000,5},
    {52275,2500,5},  {66875,2500,5},  {84175,2500,5},  {104575,2500,5}, {128575,2500,5},
    {156775,5000,5}, {189975,5000,5}, {229075,5000,5}, {275075,5000,5}, {329075,5000,5},
    {392075,5000,5}, {465075,5000,5}, {549075,5000,5}, {645075,5000,5}, {754075,5000,5}
};
enum { LEVEL_COUNT = sizeof levels / sizeof levels[0] };

const LevelJob level_jobs[LEVEL_JOB_COUNT] = {
    {6, 4, OVEN, BAKERY},
    {7, 5, FRUIT, MARKET},
    {8, 5, JUICER, JUICE_BAR},
    {9, 6, CHUM_GRILL, CHUM_BUCKET},
    {10, 7, GRILL, KRUSTY_KRAB}
};

bool day_level_job(const FirstDay *day, int index)
{
    if (!day || index < 0 || index >= LEVEL_JOB_COUNT) return false;
    const LevelJob *job = &level_jobs[index];
    if (day->kitchen.xp < levels[job->level - 1].xp || !day_built(day,PINEAPPLE_LOT) ||
        day_population(day) < job->population) return false;
    switch (job->station) {
    case OVEN: return day_built(day,BAKERY_LOT);
    case FRUIT: return day_built(day,MARKET_LOT);
    case JUICER: return day_built(day,JUICE_LOT);
    case CHUM_GRILL: return day_built(day,CHUM_LOT) && day_built(day,CHUMINATOR_LOT);
    case GRILL: return true;
    default: return false;
    }
}

TownLevel town_level(int xp)
{
    if (xp < 0) xp = 0;
    int level = 1;
    while (level < LEVEL_COUNT && xp >= levels[level].xp) ++level;
    int start = levels[level - 1].xp;
    if (level == LEVEL_COUNT) return (TownLevel){level, start, 0, 1};
    int next = levels[level].xp;
    return (TownLevel){level, start, next, (float)(xp - start) / (next - start)};
}

Payout level_rewards(int old_xp, int new_xp)
{
    Payout bonus = {0};
    if (new_xp <= old_xp) return bonus;
    for (int i = town_level(old_xp).number; i < LEVEL_COUNT && levels[i].xp <= new_xp; ++i) {
        bonus.coins += levels[i].coins;
        bonus.jelly += levels[i].jelly;
    }
    return bonus;
}

static bool payable(const FirstDay *day, Payout *pay)
{
    if (!day || pay->coins < 0 || pay->xp < 0 || pay->jelly < 0) return false;
    const Kitchen *k = &day->kitchen;
    if (k->coins < 0 || day->jelly < 0 || k->xp < 0 || k->xp > INT_MAX-pay->xp) return false;
    Payout bonus = level_rewards(k->xp,k->xp+pay->xp);
    if (k->coins > INT_MAX-pay->coins-bonus.coins ||
        day->jelly > INT_MAX-pay->jelly-bonus.jelly) return false;
    pay->coins += bonus.coins;
    pay->jelly += bonus.jelly;
    return true;
}

bool day_can_credit(const FirstDay *day, Payout pay)
{
    return payable(day,&pay);
}

bool day_credit(FirstDay *day, Payout pay)
{
    if (!payable(day,&pay)) return false;
    day->kitchen.xp += pay.xp;
    day->kitchen.coins += pay.coins;
    day->jelly += pay.jelly;
    return true;
}

int day_population(const FirstDay *day)
{
    int count = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) count += day_present(day, i);
    return count;
}

// Keep the level order stable: each entry owns one saved stamp. The level
// opens the challenge; it never becomes a new gate on an existing activity.
static const Stamp passport[] = {
    {STAMP_RESIDENT,JUDY,"Judy","Welcome Judy to her new home."},
    {STAMP_BUILD,MARKET_LOT,"Barg'N-Mart","Open Barg'N-Mart for fruit orders."},
    {STAMP_RECIPE,JELLY_PATTY,"Jelly Patty","Collect Jellied Toast at the Pineapple to unlock the Jelly Patty."},
    {STAMP_TREE,APPLE_TREE,"Apple Tree","Plant an Apple Tree for a renewable supply of apples."},
    {STAMP_STOCK,APPLE_JUICE,"Apple Juice","Stock one Apple Juice. Mix four apples at the Juice Bar."},
    {STAMP_RESIDENT,HARRY,"Harry","Give Harry a home in Bikini Bottom."},
    {STAMP_TREE,LEMON_TREE,"Lemon Tree","Plant a Lemon Tree to grow lemons for Lemonade."},
    {STAMP_STOCK,LEMONADE,"Lemonade","Stock one Lemonade. Mix four lemons at the Juice Bar."},
    {STAMP_TREE,LIME_TREE,"Lime Tree","Plant a Lime Tree to grow limes for Limeade."},
    {STAMP_RECIPE,CITRUS_SLURVEY,"Citrus Slurvey","Unlock Citrus Slurvey with a Juice Bar and both citrus trees."},
    {STAMP_RESIDENT,PUFF,"Mrs. Puff","Open the Boating School and welcome Mrs. Puff."},
    {STAMP_VISIT,JUDY,"Museum visit","Collect the reward for Judy's solo Museum visit."},
    {STAMP_BUILD,ICE_CREAM_LOT,"Ice Cream Shop","Open the Ice Cream Shop to make Sea Salt Ice Cream."},
    {STAMP_STOCK,SALTY_BANANA,"Salty Banana","Stock one Salty Banana. Blend one scoop of each flavor."},
    {STAMP_STASH,PATRICK,"Secret stash","Collect a scoop from Patrick's Secret ice cream activity."},
    {STAMP_RESIDENT,NEPTUNE,"King Neptune","Collect a Krabby Patty and welcome Neptune at the Museum."},
    {STAMP_BUILD,FLOWER_LOT,"Flower Shop","Open the Flower Shop to use the recipe earned at level 13."},
    {STAMP_BUILD,FIRST_POT,"Flower Pot","Place your first free pot to grow Flowers and Cup Coral."},
    {STAMP_GIFT,BOUQUET,"First bouquet","Arrange five Flowers and drag the bouquet to a pink heart."},
    {STAMP_BUILD,PERFUME_LOT,"Perfume Shop","Open the Perfume Shop with a pot and Judy or Mrs. Puff."},
    {STAMP_GIFT,CAPSIZE,"Capsize For Her","Mix two Flowers and two Cup Coral. Deliver the perfume."},
    {STAMP_CONTEST,NEPTUNE,"Grill contest","Claim a grill contest prize with Neptune and SpongeBob."},
    {STAMP_RESIDENT,LARRY,"Larry","Meet Larry at Goo Lagoon and open his Gym."},
    {STAMP_BUILD,WORKSHOP_LOT,"Toasterbots","Open Plankton's Workshop to welcome all three Toasterbots."},
    {STAMP_POPULATION,FULL_TOWN,"Full house","Welcome 17 residents to Bikini Bottom."}
};
_Static_assert(sizeof passport / sizeof passport[0] == STAMP_COUNT && STAMP_COUNT < 32,
               "One stamp per playable level from 11 through 35");
_Static_assert((int)PASSPORT_LAST <= (int)LEVEL_COUNT, "Passport exceeds playable levels");

const Stamp *passport_goal(int level)
{
    return level < PASSPORT_FIRST || level > PASSPORT_LAST ? NULL : &passport[level-PASSPORT_FIRST];
}

int passport_xp(int level)
{
    return passport_goal(level) ? levels[level-1].xp : 0;
}

static bool reached(const FirstDay *d, const Stamp *goal, bool stamped)
{
    int id = goal->subject;
    switch (goal->kind) {
    case STAMP_RESIDENT: return day_present(d,id);
    case STAMP_BUILD: return day_built(d,id);
    case STAMP_TREE: return day_trees(d,id) > 0;
    case STAMP_RECIPE: return day_recipe(d,id);
    // Stock is checked, never spent. Selling or serving it later is fine.
    case STAMP_STOCK: return day_recipe(d,id) && (stamped || d->kitchen.stock[id] > 0);
    case STAMP_VISIT: return d->museum_done > 0;
    case STAMP_STASH: return d->stash_done > 0;
    case STAMP_GIFT: return d->gifts[id-BOUQUET].delivered > 0;
    case STAMP_CONTEST: return d->work_done[NEPTUNE] > 0;
    case STAMP_POPULATION: return day_population(d) >= id;
    }
    return false;
}

StampState passport_state(const FirstDay *d, int level)
{
    const Stamp *goal = passport_goal(level);
    if (!d || !goal || d->kitchen.xp < levels[level-1].xp) return STAMP_LOCKED;
    if (d->stamps & (1u << (level-PASSPORT_FIRST))) return STAMP_TAKEN;
    return reached(d,goal,false) ? STAMP_READY : STAMP_OPEN;
}

HousingStatus day_housing_status(const FirstDay *day)
{
    StampState state = passport_state(day,PASSPORT_LAST);
    if (state == STAMP_LOCKED) return HOUSING_NEEDS_XP;
    if (state == STAMP_READY) return HOUSING_NEEDS_STAMP;
    if (state == STAMP_TAKEN && day_population(day) >= FULL_TOWN) return HOUSING_READY;
    return HOUSING_NEEDS_RESIDENTS;
}

bool passport_valid(const FirstDay *d)
{
    if (d->stamps >> STAMP_COUNT) return false;
    for (unsigned bits = d->stamps, i = 0; bits; ++i, bits >>= 1)
        if ((bits & 1) && (d->kitchen.xp < levels[PASSPORT_FIRST+i-1].xp ||
                           !reached(d,&passport[i],true))) return false;
    return true;
}

int passport_count(const FirstDay *d, StampState state)
{
    int count = 0;
    for (int level = PASSPORT_FIRST; level <= PASSPORT_LAST; ++level)
        if (passport_state(d,level) == state) ++count;
    return count;
}

int passport_next(const FirstDay *d)
{
    int first = 0;
    for (int level = PASSPORT_FIRST; level <= PASSPORT_LAST; ++level) {
        StampState state = passport_state(d,level);
        if (state == STAMP_READY) return level;
        if (state != STAMP_TAKEN && !first) first = level;
    }
    return first ? first : PASSPORT_LAST;
}

Payout passport_prize(int level)
{
    return (Payout){.jelly = !passport_goal(level) ? 0 : level == PASSPORT_LAST ? 5 : 1};
}

bool passport_claim(FirstDay *d, int level, Payout *paid)
{
    Payout prize = passport_prize(level);
    if (passport_state(d,level) != STAMP_READY || !day_credit(d,prize)) return false;
    d->stamps |= 1u << (level-PASSPORT_FIRST);
    if (paid) *paid = prize;
    return true;
}
