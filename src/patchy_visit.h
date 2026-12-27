#ifndef TOWN_PATCHY_VISIT_H
#define TOWN_PATCHY_VISIT_H

#include "game.h"
#include "core/patchy_town.h"

bool patchy_ready(const Game *g);             // The button is on the street.
void patchy_action(Game *g, Action action);
void patchy_camera(Game *g, Vector2 delta, int zoom, Vector2 anchor);
void patchy_step(Game *g, int ticks);         // At home it also invites, and thanks for the first visit.
void patchy_missing(Game *g);                 // The pictures didn't load. Back home at once.
const PatchyLine *patchy_line(const Game *g, int ahead); // NULL when nobody talks
float patchy_crossing(const Game *g);         // 0 to 1, or -1 in one of the towns
bool patchy_chest(const Game *g, int chest, Cell *cell); // Still lying there, closed or just opened.

#endif
