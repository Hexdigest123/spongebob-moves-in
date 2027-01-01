#ifndef TOWN_HAUNTS_H
#define TOWN_HAUNTS_H

#include <stdbool.h>

/* HEX-304: Rusty Rickets and the five ghosts who live at his Rib Eye, units
 * 3040, 3035, 3036, 3037, 3038 and 3039. There is one of each. */
typedef enum {
    HAUNT_RUSTY, HAUNT_CASPER, HAUNT_CYCLOPS, HAUNT_GARGOYLE, HAUNT_GODZILLA, HAUNT_GOOBER, HAUNT_KINDS,
    // The last row of the event sheet holds three living visitors. No Resident IDs.
    H_JENKINS_GUEST = HAUNT_KINDS, H_ANGLER_GUEST, H_SLASHER_GUEST, H_GUESTS
} HauntKind;

typedef enum { HAUNT_NO_MEAL, HAUNT_EATS, HAUNT_DRINKS } HauntMeal;
// A transient serving, independent of both the pantry and the kitchen's order.
typedef enum { NO_DISH, RYE_DISH, PATTY_DISH, KEBOB_DISH } HauntDish;

typedef struct {
    HauntKind kind;
    float x, y;     // Cells, like the position of a walker.
    bool left;      // Mirrored, like a walker.
    float moving;   // 0 hovers on the spot, 1 drifts along.
    float anger;    // 0 to 1, for the angry pair of clips.
    float opacity;  // 1, or less while the figure appears or vanishes.
    HauntMeal meal; // Plays once, from ticks = 0 to haunt_meal_ticks().
    int ticks;
} Haunt;

static inline int haunt_meal_ticks(HauntKind kind, HauntMeal meal)
{
    static const int length[HAUNT_KINDS][2] = {{70,95},{110,110},{60,65},{70,70},{65,70},{60,60}};
    if (!meal) return 0;
    return kind >= HAUNT_KINDS ? 50 : length[kind][meal-HAUNT_EATS];
}

// The mouth closes on the dish at this tick. Until then it lies in the right hand.
static inline int haunt_bite_tick(HauntKind kind)
{
    static const int bites[HAUNT_KINDS] = {33,55,31,26,31,28};
    return kind >= HAUNT_KINDS ? 17 : bites[kind];
}

#endif
