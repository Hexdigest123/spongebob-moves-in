#ifndef TOWN_GAMES_STREET_H
#define TOWN_GAMES_STREET_H

#include "game.h"

// Visual trial. Only the street test invites guests, after a sale or a round.
bool games_street_meal(Game *g, int who, int can);
int games_street_gather(Game *g);
void games_street_clear(Game *g);

// Internal walking and posing hooks.
enum { GAMES_SETTLE = 7, GAMES_CALL = 32, GAMES_SENDOFF = 156 };
bool walk_guest_ready(const Game *g, int who);
bool walk_guest_clear(const Game *g, int who, Cell from, Cell to);
void walk_guest_hop(Game *g, int who, Cell next);
void games_street_tick(Game *g, bool held);
bool games_street_step(Game *g, int who);
bool games_biting(const Game *g, int who);
float games_bite_frame(const Game *g, int who);
float games_cheer_frame(const Game *g, int who); // Negative outside a cheer.
bool games_judging(const Game *g);
bool games_at_gate(const Game *g, int who);
void games_rig_can(const Game *g, const Art *art, int who, Vector2 feet, float height, float scale);

#endif
