#ifndef STREETS_H
#define STREETS_H

#include "core/day.h"

// True on any cardinal neighbor of the footprint, regardless of paving.
bool street_at_door(Cell c, Object house);
bool street_at_door_facing(Cell c, Object house, int facing);
// Rear entrances prefer the hidden edge; any other neighbor permits a transfer.
bool street_at_entrance(Cell c, Object house, int facing);

// Write up to TOWN_SIZE * TOWN_SIZE hops, excluding start, in walking order.
// Approach the nearest street, then stay on it to a door or teleport point.
// Without a reachable street, walk on sand only to a reachable door.
// Use the placed house's orientation, or the default for an unplaced target.
// Returns -1 for invalid inputs, 0 if no hops are needed or possible, else the hop count.
int street_route(const FirstDay *day, const Town *town, Cell start, Object house, Cell *out);

#endif
