#include "core/outfits.h"

_Static_assert(OUTFIT_COUNT <= 32, "The masks in FirstDay have 32 bits");

const OutfitDef outfit_defs[OUTFIT_COUNT] = {
    [OUTFIT_ABRASIVE]        = { 4, SPONGEBOB, "Abrasive Side"},
    [OUTFIT_TUXEDO]          = { 9, SQUIDWARD, "Tuxedo"},
    [OUTFIT_SANTA]           = {11, SPONGEBOB, "Santa Suit"},
    [OUTFIT_SQUIDWARD_SANTA] = {13, SQUIDWARD, "Santa Suit"},
    [OUTFIT_TREE]            = {12, PATRICK,   "Christmas Tree"},
    [OUTFIT_SKELETON]        = {25, SPONGEBOB, "Skeleton"},
    [OUTFIT_MUMMY]           = {26, PATRICK,   "Mummy"},
    [OUTFIT_CUPID]           = {14, SPONGEBOB, "Cupid"},
    [OUTFIT_ANCHOR]          = {21, SPONGEBOB, "Anchor Arms"},
    [OUTFIT_MARTIAN]         = {24, PATRICK,   "Martian"},
    [OUTFIT_NAVY]            = {23, KRABS,     "Navy Uniform"}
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
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        uint32_t worn = day->outfits_worn & closet(outfit_defs[i].who);
        if (worn & (worn - 1)) return false; // Two at once
    }
    return true;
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

bool outfit_wear(FirstDay *day, int who, int outfit)
{
    if (outfit != -1 && (!outfit_owned(day, outfit) || outfit_defs[outfit].who != who)) return false;
    day->outfits_worn &= ~closet(who);
    if (outfit != -1) day->outfits_worn |= UINT32_C(1) << outfit;
    return true;
}
