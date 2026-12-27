#include "core/outfits.h"
#include "core/level.h"

#include <stddef.h>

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

// English Toffee and Sauerkraut need shops that aren't here. The dishes that stand in for them come
// from the same kind of kitchen. Price and recipe XP are the supplied dish's, the lines are from
// !!QUEST_ID2424_TEXT1 and !!QUEST_ID2420_TEXT1. Other residents also order the desktop dishes.
// An outfit without a row has no wish of its own.
static const OutfitWish wishes[OUTFIT_COUNT] = {
    [OUTFIT_ABRASIVE] = {SEA_SIR_SALAD, {220,48,0}, // Sauerkraut
        "Sea Sir Salad is my Special Wish only when I'm wearing my Abrasive Side."},
    [OUTFIT_TUXEDO] = {BANANA_BREAD, {125,20,0}, // English Toffee
        "Banana Banana Bread is my Special Wish only when I'm wearing my Tux."}
};

// Tasks.csv, sorted by number. Hours are shortened to what other jobs with the same pay take here.
const OutfitJobDef outfit_job_defs[OUTFIT_JOB_COUNT] = {
    { 12, OUTFIT_ABRASIVE, "Frown Around Town", JOB_WANDER, 5*60*SIM_HZ, {11,5,0}},
    { 13, OUTFIT_ABRASIVE, "Make Prisoners Cry with Abrasive Remarks", JAIL_LOT, 90*60*SIM_HZ, {85,26,0}},
    { 14, OUTFIT_ABRASIVE, "Practice Telling People Off in Mirror", PINEAPPLE_LOT, 120*60*SIM_HZ, {120,30,0}},
    {224, OUTFIT_TUXEDO, "Have a Fancy Dinner for One (and Only)", SQUIDWARD_LOT, 45*60*SIM_HZ, {50,11,0}},
    {225, OUTFIT_TUXEDO, "Be the Squid with Swagger", JOB_WANDER, 60*60*SIM_HZ, {65,14,0}},
    {226, OUTFIT_TUXEDO, "Storm the Krusty Krab", JOB_KRUSTY_KRAB, 60*60*SIM_HZ, {70,18,0}},
    {227, OUTFIT_TUXEDO, "Mourn Hopes and Dreams", SQUIDWARD_LOT, 75*60*SIM_HZ, {80,22,0}}
};

static bool known(int outfit) { return outfit >= 0 && outfit < OUTFIT_COUNT; }

const OutfitWish *outfit_wish(int outfit)
{
    return known(outfit) && wishes[outfit].line ? &wishes[outfit] : NULL;
}

static uint32_t closet(int who)
{
    uint32_t mask = 0;
    for (int i = 0; i < OUTFIT_COUNT; ++i)
        if (outfit_defs[i].who == who) mask |= UINT32_C(1) << i;
    return mask;
}

uint32_t outfit_owner_mask(void)
{
    uint32_t mask = 0;
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        unsigned who = outfit_defs[i].who;
        // An owner outside the saved word needs a new representation first.
        if (who >= RESIDENT_COUNT || who >= 32) return 0;
        mask |= UINT32_C(1) << who;
    }
    return mask;
}

bool outfits_valid(const FirstDay *day)
{
    if (!outfit_owner_mask() || (day->outfits & ~(UINT32_MAX >> (32-OUTFIT_COUNT))) ||
        (day->outfits_worn & ~day->outfits)) return false;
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
    if (outfit == outfit_worn(day, who)) return true;
    day->outfits_worn &= ~closet(who);
    if (outfit != -1) day->outfits_worn |= UINT32_C(1) << outfit;
    day_usual_wish(day, who); // The special one went with the old clothes.
    return true;
}
