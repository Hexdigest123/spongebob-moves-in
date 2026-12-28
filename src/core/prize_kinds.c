#include "core/prizes.h"

/* Every kind that an event or a duel can hand out, one row each:
 *     [THEIR_KIND] = true,
 * It needs its footprint, name and picture in catalog.c, and catalog_flippable()
 * or catalog_rotatable() decides whether players can turn it. The Story must not
 * sell it, because lots, lights and trees are told apart by their kind.
 *
 * Register the PRIZ code in day_parts.c too. Once a build with a row is out, never remove
 * the row, move the kind in catalog.h or stop players from turning it: towns with
 * that prize couldn't be opened any more.
 *
 * Keep this file down to the table. The tests of the list link their own. */
const bool prize_kinds[MAX_KINDS] = {
    // Winter event, in the order of its track
    [WINTER_PLANT_2] = true, [WINTER_PLANT_5] = true, [CANDY_ARCH] = true, [GIFT_STACK_2] = true,
    [SNOW_SNORKELER] = true, [GARLAND_POLE] = true, [LAWN_REINDEER] = true, [SANTA_TRAP] = true,
    [NUTCRACKER_2] = true, [NUTCRACKER_1] = true, [HOLIDAY_TREE] = true, [GIFT_STACK_3] = true,
    [SNOW_GLOBE] = true, [NUTCRACKER_PLANKTON] = true,
    // Bikini Bottom Games, in the order of the track, then the parting gift
    [TETHERBALL] = true, [VOLLEYBALL_COURT] = true, [SPIN_CLASS] = true, [HALF_PIPE] = true,
    [DANCE_STUDIO] = true, [SWIMMING_POOL] = true, [CLIMBING_WALL] = true, [KARATE_DOJO] = true,
    [COLISEUM] = true, [GILDED_TORCH] = true
};
