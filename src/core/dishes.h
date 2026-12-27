#ifndef TOWN_DISHES_H
#define TOWN_DISHES_H

#include "core/day.h"

// Dishes the Story image has no room for. Learning one sets its bit in
// FirstDay.dishes. Everything that belongs to it is saved in the part DISH.
enum { FIRST_DISH = CAPSIZE + 1, DISH_COUNT = SAILORS_SURPRISE - FIRST_DISH + 1 };
static inline bool late_dish(int food) { return food >= FIRST_DISH && food <= SAILORS_SURPRISE; }

bool dishes_valid(const FirstDay *day);
bool dish_learned(const FirstDay *day, int food);
// Teaches a recipe for good. False when it's known already or can't be made
// here yet. Sailor's Surprise can be taught at any time, and only through this.
bool dish_learn(FirstDay *day, int food);
bool dish_secret(const FirstDay *day, int food); // not learned, and no neighbor has it to share
int dish_teacher(int food);                    // who shares it for a slice of Toast, -1 for nobody
int dish_lesson(const FirstDay *day, int who); // what this neighbor shares next, -1 for nothing yet

// The same town as an older image can hold it: new dishes are taken out of
// the pantry and the kitchens, and a wish for one becomes the neighbor's first meal.
FirstDay dishes_hidden(const FirstDay *day);

#endif
