#ifndef TOWN_RENDER_BOARDWALK_H
#define TOWN_RENDER_BOARDWALK_H

#include "game.h"

// Six parcels in one column, rows -1 to 4: shore in the west, water around
// the other three sides. STRIP_BANK more cells hold the water and its bank.
enum { STRIP_SECTIONS = 6, STRIP_DEEP = DAY_EDGE, STRIP_LONG = STRIP_SECTIONS*DAY_EDGE,
       STRIP_TOP = -DAY_EDGE, STRIP_BANK = 3 };

typedef struct {
    int left;       // First cell column.
    unsigned reach; // Columns taken from the sand, starting at left. 0: no strip.
    unsigned owned; // One bit per section, north to south.
} Strip;

Strip boardwalk_state(const Game *game); // Story towns only.
// Draw between the landscape and its scenery. Clutter belongs to the latter.
void draw_boardwalk(Strip strip, TownCamera camera, const SimClock *clock, int sky_ticks, const Art *art);
// Multiplied into a locked section and its clutter, which no lamp has reached yet.
Color boardwalk_dim(int sky_ticks);

// The town's side, in boardwalk_state.c until the City rules supply it.
bool strip_placed(const City *city, int *column, unsigned *owned);
int strip_debris(const City *city, Cell cell); // Catalog kind or -1, on locked sections too.

// Both ask for the column first: it rules out nearly every cell on screen.
static inline bool boardwalk_near(const Strip *strip, Cell c)
{
    return (unsigned)c.x-(unsigned)strip->left < strip->reach &&
           c.y >= STRIP_TOP-(STRIP_BANK-1) && c.y < STRIP_TOP+STRIP_LONG+STRIP_BANK;
}

static inline bool boardwalk_deck(const Strip *strip, Cell c)
{
    return boardwalk_near(strip,c) && (unsigned)c.x-(unsigned)strip->left < STRIP_DEEP &&
           c.y >= STRIP_TOP && c.y < STRIP_TOP+STRIP_LONG;
}

// For a deck cell.
static inline bool boardwalk_owned(const Strip *strip, Cell c)
{
    return strip->owned >> (c.y-STRIP_TOP)/DAY_EDGE & 1;
}

#endif
