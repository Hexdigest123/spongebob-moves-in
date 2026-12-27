#include "core/outfits.h"
#include "core/level.h"

_Static_assert(OUTFIT_COUNT <= 32, "The masks in FirstDay have 32 bits");

// Names from the localization, !!COSTUME_*.
const OutfitDef outfit_defs[OUTFIT_COUNT] = {
    [OUTFIT_ABRASIVE]        = { 4, SPONGEBOB, "SpongeBob's Abrasive Side"},
    [OUTFIT_TUXEDO]          = { 9, SQUIDWARD, "Five-Star Squidward"},
    [OUTFIT_SANTA]           = {11, SPONGEBOB, "Santa"},
    [OUTFIT_SQUIDWARD_SANTA] = {13, SQUIDWARD, "Squidward's Santa Suit"},
    [OUTFIT_TREE]            = {12, PATRICK,   "Patrick's Holiday Tree Suit"},
    [OUTFIT_SKELETON]        = {25, SPONGEBOB, "Invertebrate Skeleton"},
    [OUTFIT_MUMMY]           = {26, PATRICK,   "Mummy Star"},
    [OUTFIT_CUPID]           = {14, SPONGEBOB, "Cupid"},
    [OUTFIT_ANCHOR]          = {21, SPONGEBOB, "Anchor Arms"},
    [OUTFIT_MARTIAN]         = {24, PATRICK,   "Martian Monster"},
    [OUTFIT_NAVY]            = {23, KRABS,     "Mr. Krabs' Navy Uniform"}
};

static bool known(int outfit) { return outfit >= 0 && outfit < OUTFIT_COUNT; }

static uint32_t closet(int who)
{
    uint32_t mask = 0;
    for (int i = 0; i < OUTFIT_COUNT; ++i)
        if (outfit_defs[i].who == who) mask |= UINT32_C(1) << i;
    return mask;
}

bool outfits_valid(const FirstDay *day)
{
    if ((day->outfits & ~((UINT32_C(1) << OUTFIT_COUNT) - 1)) || (day->outfits_worn & ~day->outfits)) return false;
    uint32_t pending = day->outfit_wishes;
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        int who = outfit_defs[i].who;
        uint32_t worn = day->outfits_worn & closet(who);
        if (worn & (worn - 1)) return false; // Two at once
        if (pending && worn && day_present(day,who)) pending &= ~(uint32_t)resident_bit(who);
    }
    return !pending;
}

bool outfit_owned(const FirstDay *day, int outfit)
{
    return known(outfit) && ((day->outfits >> outfit) & 1u);
}

int outfit_worn(const FirstDay *day, int who)
{
    uint32_t worn = day->outfits_worn & closet(who);
    for (int i = 0; i < OUTFIT_COUNT; ++i)
        if ((worn >> i) & 1u) return i;
    return -1;
}

bool outfit_earn(FirstDay *day, int outfit)
{
    if (!known(outfit) || outfit_owned(day, outfit)) return false;
    day->outfits |= UINT32_C(1) << outfit;
    return true;
}

int outfits_shown(const FirstDay *day, int who, int list[OUTFIT_COUNT])
{
    int count = 0;
    if ((unsigned)who >= RESIDENT_COUNT || !day_present(day,who)) return 0;
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        // The others are "Hidden Until Unlocked" in Costumes.csv.
        bool preview = i == OUTFIT_ABRASIVE || i == OUTFIT_TUXEDO;
        if (outfit_defs[i].who == who && (preview || outfit_owned(day,i))) list[count++] = i;
    }
    return count;
}

bool outfits_step(FirstDay *day)
{
    // COSTUME_SPONGEBOB_ABRASIVE_UNLOCK, without the quest that needs his underpants costume.
    return day_built(day,SQUIDWARD_LOT) && day_present(day,SPONGEBOB) &&
           town_level(day->kitchen.xp).number >= ABRASIVE_LEVEL && outfit_earn(day,OUTFIT_ABRASIVE);
}

bool outfit_wear(FirstDay *day, int who, int outfit)
{
    if (outfit != -1 && (!outfit_owned(day, outfit) || outfit_defs[outfit].who != who)) return false;
    if (outfit_worn(day,who) != outfit) day->outfit_wishes &= ~(uint32_t)resident_bit(who);
    day->outfits_worn &= ~closet(who);
    if (outfit != -1) day->outfits_worn |= UINT32_C(1) << outfit;
    return true;
}
