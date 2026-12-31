#include "core/prizes.h"

/* Every kind that an event or a duel can hand out, one row each:
 *     [THEIR_KIND] = supplied_item_DID,
 * It needs its footprint, name and picture in catalog.c, and catalog_flippable()
 * or catalog_rotatable() decides whether players can turn it. The Story must not
 * sell it, because lots, lights and trees are told apart by their kind.
 *
 * The value is the permanent PRIZ code. Use one unique code per kind, even
 * when several events give the same prize. Never change a published row.
 * Sandbox layout IDs in catalog.h are saved separately and remain append-only.
 *
 * Keep this file down to the table. The tests of the list link their own. */
const int prize_kinds[MAX_KINDS] = {
    // Original winter codes predate Bill's layout ID 118. Leave PRIZ 132 unused.
    [WINTER_PLANT_2] = 118, [WINTER_PLANT_5] = 119, [CANDY_ARCH] = 120, [GIFT_STACK_2] = 121,
    [SNOW_SNORKELER] = 122, [GARLAND_POLE] = 123, [LAWN_REINDEER] = 124, [SANTA_TRAP] = 125,
    [NUTCRACKER_2] = 126, [NUTCRACKER_1] = 127, [HOLIDAY_TREE] = 128, [GIFT_STACK_3] = 129,
    [SNOW_GLOBE] = 130, [NUTCRACKER_PLANKTON] = 131,
    // Snow Wars gifts, in story order
    [PINK_CORAL_TREE] = 20112, [SILVER_TREE] = 20101,
};
