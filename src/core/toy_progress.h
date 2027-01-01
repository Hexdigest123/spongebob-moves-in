#ifndef TOWN_TOY_PROGRESS_H
#define TOWN_TOY_PROGRESS_H

#include "core/toy_quests.h"
#include <stddef.h>

// HEX-791 trial payload only. No Story tag, map, rent or clock checkpoint.
enum { TOY_PROGRESS_BYTES = 1 + 26 + 85 };

// Zero omits untouched progress. SIZE_MAX leaves the entire buffer alone.
size_t toy_progress_write(const ToyQuests *q, uint8_t *data, size_t room);

// Read a present payload into the live controller or a staged copy carrying
// its revision (zero on cold start). Even on a town switch, carry the revision
// of the outgoing controller. On omission start a zeroed quest with that same
// revision and call toy_interrupt. Rebuild the world and sync before input.
bool toy_progress_read(ToyQuests *q, const uint8_t *data, size_t size);

#endif
