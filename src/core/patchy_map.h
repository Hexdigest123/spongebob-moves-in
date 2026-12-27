#ifndef TOWN_PATCHY_MAP_H
#define TOWN_PATCHY_MAP_H

#include "core/patchy_town.h"

// Questions about a town from patchy_town.h. The same arguments always give the
// same answer: nothing here depends on a camera, a save or an earlier call.
int patchy_thing_at(const PatchyTown *town, Cell cell);  // The foremost one on this cell, or -1.
bool patchy_street(const PatchyTown *town, Cell cell);   // A street with nothing on top.
Cell patchy_chest_cell(const PatchyTown *town, int today, int chest); // Never one cell for two.

// A resident follows the route to its end, back to the start, and so on. Finding
// the route takes thousands of steps, so keep it. It never changes.
enum { PATCHY_ROUTE = 48 };
typedef struct { float x, y; bool left, uphill; } PatchySpot;
void patchy_route(const PatchyTown *town, int walker, Cell route[PATCHY_ROUTE]);
PatchySpot patchy_on_route(const Cell route[PATCHY_ROUTE], int cell_ticks, unsigned long long ticks);

#endif
