#ifndef TOWN_HALLOWEEN_H
#define TOWN_HALLOWEEN_H

#include "core/haunts.h"
#include "core/season.h"

// HEX-304. Saved positions: append new rows, even for an earlier scene.
enum {
    H_SHOP, H_MUSTARD, H_SEANCE, H_SITE, H_SUPPLIES, H_COOK, H_FIRST, H_CASPER,
    H_SAUCE, H_PATCH, H_TREE1, H_TREE2, H_HOUSE, H_BURGERS, H_SLASHER, H_CLOCK,
    H_ROUND, H_TENT, H_PESKY, H_FIVE, H_SCARECROW, H_BOAT, H_GRAVE1, H_GRAVE2,
    H_SHIP, H_CAULDRON, H_KEBOBS, H_EXPIRY, H_GOALS
};
enum { H_SUMMON, H_CREEP, H_EGYPTIAN, H_TASKS };
enum {
    HP_PATCH, HP_TREE1, HP_TREE2, HP_HOUSE, HP_PUMPKIN, HP_BOAT, HP_GRAVE1, HP_GRAVE2,
    HP_GRAVE3, HP_POLE, HP_SHIP, HP_CAULDRON, HP_ROCK, HP_OUTHOUSE, HP_SPOOKY,
    HP_CLOCK, HP_TENT, HP_SCARECROW, H_REWARDS
};
extern const SeasonTask halloween_tasks[H_TASKS];
extern const SeasonGoal halloween_goals[H_GOALS];
extern const SeasonReward halloween_rewards[H_REWARDS];
extern const int halloween_track[H_REWARDS]; // Saved reward indices in display order

// Event-only orders. No saved Food, Resident or production slot numbers.
typedef enum {
    H_EMPTY, H_CART, H_YELLOW_MUSTARD, H_SHELLAC, H_SPACKLE, H_WOOD,
    H_RYE, H_SPICY_SAUCE, H_KEBOB, H_ORDERS
} HalloweenOrder;
typedef struct { const char *name; int did, seconds, coins, xp, quantity; } HalloweenRecipe;
extern const HalloweenRecipe halloween_menu[H_ORDERS];
int halloween_route(FirstDay *day, int next);
void halloween_restore_scene(FirstDay *day);
void halloween_rules(FirstDay *day, int today, SeasonChange change);
void halloween_deliver(FirstDay *day);
bool halloween_valid(const FirstDay *day);
bool halloween_run(FirstDay *day, int ticks);
bool halloween_recipe(const FirstDay *day); // Learned on placing 9035, retained every year
bool halloween_poltergeist(const FirstDay *day); // Captain selection for the sky encounter
bool halloween_guest(const FirstDay *day, int guest);
bool halloween_can_start(const FirstDay *day, int order);
bool halloween_start(FirstDay *day, int order);
bool halloween_collect(FirstDay *day);
HauntDish halloween_dish(const FirstDay *day, int guest); // Ready to serve, subject to wallet room
bool halloween_serve(FirstDay *day, int guest); // What the current goal requests
bool halloween_claim_episode(FirstDay *day); // Pesky Poltergeists

#endif
