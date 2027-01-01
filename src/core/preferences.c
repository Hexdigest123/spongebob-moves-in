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
        [CITRUS_SLURVEY]=719999, [TOMATO_BISQUE]=719999
    }},
    [SPONGEBOB] = {1, { // Table 1
        [BURGER]=400000, [SALAD]=400000, [KELP_SHAKE]=400000, [TOAST]=3,
        [SEA_SALT]=1028571, [SALTY_BANANA]=1028571, [BANANA_BREAD]=1028571,
        [KETCHUP_KABOBS]=1028571, [WANNANANA]=1028571
    }},
    [DAVE] = {23, { // Table 2
        [BURGER]=7*57143, [SALAD]=18*57143, [KELP_SHAKE]=7*57143, [TOAST]=3,
        [SEA_SALT]=18*57143, [SALTY_BANANA]=18*57143, [BANANA_BREAD]=18*57143,
        [KETCHUP_KABOBS]=7*57143, [WANNANANA]=18*57143
    }},
    [SQUIDWARD] = {3016, { // Table 6, excluding Jelly Patty and Crying Johnny per diet
        [SALAD]=654545, [JELLIED_TOAST]=400000, [LIMEADE]=654545, [TOMATO_BISQUE]=654545, [TOAST]=5
    }},
    [SANDY] = {3006, { // Table 14
        [BURGER]=769230, [SALAD]=769230, [JELLY_PATTY]=769230,
        [JELLIED_TOAST]=769230, [LEMONADE]=769230, [KELP_FRIES]=769230, [LEMON_GELATO]=769230,
        [TOAST]=10
    }},
    [JUDY] = {3020, { // Table 8
        [SALAD]=719999, [APPLE_JUICE]=719999, [TOMATO_BISQUE]=719999,
        [VEGGIE_PATTY]=400000, [KETCHUP_KABOBS]=400000, [TOAST]=10
    }},
    /* Desktop substitutes retain equal odds per dish. Orange Nut replaces
     * Patrick's table 10 smoothie (30006) in the desktop menu.
     * Harry's table 22 includes Limeade, Citrus Slurvey and Crying Johnny directly. */
    [PATRICK] = {2, {
        [BURGER]=999999, [JELLY_PATTY]=999999, [JELLIED_TOAST]=999999,
        [ORANGE_JUICE]=999999, [ORANGE_NUT]=999999, [KELP_SHAKE]=999999, [TOAST]=10
    }},
    [HARRY] = {3019, {
        [SALAD]=999999, [SEA_SIR_SALAD]=999999, [APPLE_JUICE]=999999,
        [ORANGE_JUICE]=999999, [LIMEADE]=999999, [CITRUS_SLURVEY]=999999,
        [CRYING_JOHNNY]=999999, [TOAST]=10
    }},
    [PLANKTON] = {3052, { // Table 56
        [CHUM_BURGER]=1249999, [KRABBY_KLONE]=1249999, [CHUM_SHAKE]=1249999, [CHUM_FRIES]=1249999, [TOAST]=8
    }},
    [LARRY] = {3013, { // Table 19
        [SALAD]=999999, [SEA_SIR_SALAD]=999999, [JELLY_PATTY]=999999,
        [JELLIED_TOAST]=999999, [BANANA_BREAD]=999999, [VEGGIE_PATTY]=999999,
        [SEAWEED_SALAD]=999999, [TOAST]=10
    }},
    [PUFF] = {3014, { // Table 20
        [BURGER]=769230, [SALAD]=769230, [JELLY_PATTY]=769230, [JELLIED_TOAST]=769230,
        [SEAWEED_SALAD]=769230, [VEGGIE_PATTY]=769230, [TOAST]=10
    }},
    [BOT_RED] = {.unit=3053},
    [BOT_GREEN] = {.unit=3054},
    [BOT_BLUE] = {.unit=3055},
    [OFFICER_TALL] = {3003, { // Table 3, shared by both officers
        [BURGER]=400000, [CRYING_JOHNNY]=400000, [APPLE_JUICE]=899999, [DUTCHMANS_DOUBLE]=899999,
        [TOAST]=8
    }},
    [OFFICER_SHORT] = {.unit=3003},
    [NEPTUNE] = {3001, { // Table 12
        [BURGER]=999999, [TOAST]=10, [JELLY_PATTY]=999999, [JELLIED_TOAST]=999999,
        [APPLE_JUICE]=999999, [SALTY_BANANA]=999999
    }},
    [PEARL] = {3004, { // Table 13
        [BURGER]=833333, [SALAD]=833333, [JELLY_PATTY]=833333, [JELLIED_TOAST]=833333,
        [KELP_FRIES]=833333, [LEMONADE]=833333, [DUTCHMANS_DOUBLE]=833333, [TOAST]=4
    }},
    [GENE] = {3011, { // Table 5
        [SEA_SIR_SALAD]=400000, [LEMONADE]=799999, [ORANGE_NUT]=799999,
        [BANANA_BREAD]=799999, [BRUSCHETTA]=400000, [TOAST]=9
    }},
    [MAN_RAY] = {3010, { // Table 17
        [BURGER]=1111111, [LEMONADE]=1111111, [DUTCHMANS_DOUBLE]=1111111, [TOMATO_BISQUE]=1111111,
        [TOAST]=1
    }},
    [FRANK] = {3033, { // Table 26
        [BURGER]=999999, [LIMEADE]=999999, [SALTY_BANANA]=999999, [SEAWEED_SALAD]=999999, [TOAST]=10
    }},
    /* The Krabby Patty and the Dutchman's Double of Martha's table 25 are on
     * the desktop menu. At their odds, Orange Nut stands in for the smoothie
     * (30003), Salty Banana for the shake (50006) and Banana Banana Bread
     * for both bakes (80006 and 80009). */
    [MARTHA] = {3032, {
        [BURGER]=1111111, [DUTCHMANS_DOUBLE]=1111111, [ORANGE_NUT]=1111111,
        [SALTY_BANANA]=1111111, [BANANA_BREAD]=1111111, [TOAST]=1
    }},
    [TOMMY] = {3030, { // Table 23
        [JELLY_PATTY]=833333, [JELLIED_TOAST]=833333, [SEA_SIR_SALAD]=833333, [SEAWEED_SALAD]=833333,
        [BRUSCHETTA]=833333, [TOMATO_BISQUE]=833333, [TOAST]=4
    }},
    [BILL] = {3034, { // Table 9
        [BURGER]=400000, [SALAD]=400000, [BANANA_ICE]=1199999, [TOAST]=6
    }},
    [SQUILLIAM] = {3017, { // Table 7
        [BURGER]=719999, [JELLY_PATTY]=400000, [JELLIED_TOAST]=400000, [SEA_SIR_SALAD]=719999,
        [BRUSCHETTA]=719999, [TOMATO_BISQUE]=719999, [TOAST]=10
    }},
    /* Table 18. Until their lessons, Salad stands in for Seaweed Salad,
     * Jelly Patty for Veggie Patty and Sea Salt for Lemon Gelato.
     * Jellied Toast covers the "Kelp, Lettuce & Tomato" (23),
     * Orange Juice for the Peach Nectar (20004), Orange Nut for the smoothie
     * (30000), Salty Banana
     * for the shake (50006) and Banana Banana Bread for the Sea Lime Pie
     * (80013). His two gifts (60015, 70002) have no counterpart. */
    [KEVIN] = {3012, {
        [SALAD]=999999, [JELLY_PATTY]=999999, [JELLIED_TOAST]=999999, [ORANGE_JUICE]=999999,
        [ORANGE_NUT]=999999, [SEA_SALT]=999999, [SALTY_BANANA]=999999, [BANANA_BREAD]=999999,
        [SEAWEED_SALAD]=999999, [VEGGIE_PATTY]=999999, [LEMON_GELATO]=999999, [TOAST]=10
    }},
    /* Table 21. Krabby Patty still covers the Kelp Dog (21) after the
     * Crying Johnny lesson. Jelly Patty stands in for Dutchman's Double
     * until its lesson. Salty Banana covers both
     * shakes (50000, 50007) and Banana Banana Bread for both bakes (80004,
     * 80009). His two perfumes (70008, 70011) have no counterpart. */
    [REG] = {3015, {
        [BURGER]=999999, [KELP_FRIES]=999999, [JELLY_PATTY]=999999,
        [SALTY_BANANA]=999999, [BANANA_BREAD]=999999, [CRYING_JOHNNY]=999999,
        [DUTCHMANS_DOUBLE]=999999, [TOAST]=10
    }},
    [JOHN] = {30321, { // Table 29
        [BURGER]=999999, [APPLE_JUICE]=999999, [CITRUS_SLURVEY]=999999, [KETCHUP_KABOBS]=999999, [TOAST]=10
    }},
    [SUSIE] = {3031, { // Table 24
        [SALAD]=714285, [JELLY_PATTY]=714285, [JELLIED_TOAST]=714285,
        [LEMONADE]=714285, [BANANA_BREAD]=714285, [VEGGIE_PATTY]=714285, [BRUSCHETTA]=714285, [TOAST]=10
    }},
    // Jelly Patty stands in for the Pipsqueak Patty (99).
    [TYLER] = {231, { // Table 11
        [APPLE_JUICE]=999999, [CITRUS_SLURVEY]=999999, [JELLY_PATTY]=999999, [TOAST]=10
    }},
    // Orange Nut stands in for the smoothie (30009), Salty Banana for the shake
    // (50007) and Banana Banana Bread for the cobbler (80008).
    [SOPHIE] = {30201, { // Table 27
        [SALAD]=999999, [ORANGE_NUT]=999999, [SALTY_BANANA]=999999, [BANANA_BREAD]=999999,
        [BANANA_ICE]=999999, [TOAST]=10
    }},
    [LENNY] = {30341, { // Table 30
        [BURGER]=1111111, [KELP_FRIES]=1111111, [ORANGE_NUT]=1111111, [SEAWEED_SALAD]=1111111, [TOAST]=1
    }},
    [BOB] = {30301, { // Table 28, the same as Tommy's 23
        [JELLY_PATTY]=833333, [JELLIED_TOAST]=833333, [SEA_SIR_SALAD]=833333, [SEAWEED_SALAD]=833333,
        [BRUSCHETTA]=833333, [TOMATO_BISQUE]=833333, [TOAST]=4
    }}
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
