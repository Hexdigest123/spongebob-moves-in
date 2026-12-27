#ifndef TOWN_RENDER_BOARDWALK_H
#define TOWN_RENDER_BOARDWALK_H

#include "game.h"
#include "core/boardwalk.h"

// The six sections in cells: shore in the west, water around the other three
// sides. STRIP_BANK more cells hold the water and its bank.
enum { STRIP_DEEP = DAY_EDGE, STRIP_LONG = BOARDWALK_SECTIONS*DAY_EDGE,
       STRIP_TOP = BOARDWALK_TOP*DAY_EDGE, STRIP_BANK = 3 };

typedef struct {
    int left;       // First cell column.
    unsigned reach; // Columns taken from the sand, starting at left. 0: no strip.
    unsigned owned; // One bit per section, north to south.
} Strip;

Strip boardwalk_state(const Game *game); // Story towns only.
// Draw between the landscape and its scenery. draw_town adds the debris.
void draw_boardwalk(const Game *game, Strip strip, const Art *art);
// Multiplied into a locked section and its debris, which no lamp has reached yet.
Color boardwalk_dim(int sky_ticks);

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
