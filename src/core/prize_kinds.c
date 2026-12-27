#include "core/prizes.h"

/* Every kind that an event or a duel can hand out, one row each:
 *     [THEIR_KIND] = true,
 * It needs its footprint, name and picture in catalog.c, and catalog_flippable()
 * or catalog_rotatable() decides whether players can turn it. The Story must not
 * sell it, because lots, lights and trees are told apart by their kind.
 *
 * Saves hold the number of the kind. Once a build with a row is out, never remove
 * the row, move the kind in catalog.h or stop players from turning it: towns with
 * that prize couldn't be opened any more.
 *
 * Keep this file down to the table. The tests of the list link their own. */
const bool prize_kinds[MAX_KINDS] = {
    [RECORD_PLAYER] = true // The first clarinet duel.
};
