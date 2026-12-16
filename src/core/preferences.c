#include "core/preferences.h"
#include "core/day.h"

/* Units.csv default Wishtable DID only. Match all 22 slots to Resources.csv
 * (including Toast in slot 22). Odds are in ten-millionths, except Dave's
 * rounded 0.04 : 0.1028571 is restored to exactly 7 : 18.
 * The desktop Kelp Shake uses each drinker's burger weight. */
static const struct {
    int unit;
    unsigned weights[FOOD_COUNT];
} preferences[RESIDENT_COUNT] = {
    [KRABS] = {3005, { // Table 4
        [BURGER]=400000, [SALAD]=400000, [TOAST]=10,
        [SEA_SIR_SALAD]=719999, [JELLY_PATTY]=719999, [JELLIED_TOAST]=719999,
        [CITRUS_SLURVEY]=719999
    }},
    [SPONGEBOB] = {1, { // Table 1
        [BURGER]=400000, [SALAD]=400000, [KELP_SHAKE]=400000, [TOAST]=3
    }},
    [DAVE] = {23, { // Table 2
        [BURGER]=7*57143, [SALAD]=18*57143, [KELP_SHAKE]=7*57143, [TOAST]=3
    }},
    [SQUIDWARD] = {3016, { // Table 6, excluding Jelly Patty per diet
        [SALAD]=654545, [JELLIED_TOAST]=400000, [LIMEADE]=654545, [TOAST]=5
    }},
    [SANDY] = {3006, { // Table 14
        [BURGER]=769230, [SALAD]=769230, [JELLY_PATTY]=769230,
        [JELLIED_TOAST]=769230, [LEMONADE]=769230, [TOAST]=10
    }},
    [JUDY] = {3020, { // Table 8
        [SALAD]=719999, [APPLE_JUICE]=719999, [TOAST]=10
    }},
    /* Desktop substitutes retain equal odds per dish. Orange Nut replaces
     * Patrick's table 10 smoothie (30006) in the desktop menu.
     * Harry's table 22 includes Limeade and Citrus Slurvey directly. */
    [PATRICK] = {2, {
        [BURGER]=999999, [JELLY_PATTY]=999999, [JELLIED_TOAST]=999999,
        [ORANGE_JUICE]=999999, [ORANGE_NUT]=999999, [KELP_SHAKE]=999999, [TOAST]=10
    }},
    [HARRY] = {3019, {
        [SALAD]=999999, [SEA_SIR_SALAD]=999999, [APPLE_JUICE]=999999,
        [ORANGE_JUICE]=999999, [LIMEADE]=999999, [CITRUS_SLURVEY]=999999, [TOAST]=10
    }},
    [PLANKTON] = {3052, { // Table 56
        [CHUM_BURGER]=1249999, [TOAST]=8
    }},
    [LARRY] = {3013, { // Table 19
        [SALAD]=999999, [SEA_SIR_SALAD]=999999, [JELLY_PATTY]=999999,
        [JELLIED_TOAST]=999999, [TOAST]=10
    }},
    [PUFF] = {3014, { // Table 20
        [BURGER]=769230, [SALAD]=769230, [JELLY_PATTY]=769230,
        [JELLIED_TOAST]=769230, [TOAST]=10
    }},
    [BOT_RED] = {.unit=3053},
    [BOT_GREEN] = {.unit=3054},
    [BOT_BLUE] = {.unit=3055},
    [OFFICER_TALL] = {3003, { // Table 3, shared by both officers
        [BURGER]=400000, [APPLE_JUICE]=899999, [TOAST]=8
    }},
    [OFFICER_SHORT] = {.unit=3003}
};

int resident_unit(int who)
{
    return who >= 0 && who < RESIDENT_COUNT ? preferences[who].unit : -1;
}

unsigned preference_weight(int who, int food)
{
    if (who < 0 || who >= RESIDENT_COUNT || food < 0 || food >= FOOD_COUNT) return 0;
    if (who == OFFICER_SHORT) who = OFFICER_TALL;
    // All three Toasterbots share Plankton's table 56.
    return preferences[is_bot(who) ? PLANKTON : who].weights[food];
}
