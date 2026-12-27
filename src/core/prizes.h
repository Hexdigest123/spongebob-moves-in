#ifndef TOWN_PRIZES_H
#define TOWN_PRIZES_H

#include "core/day.h"

/* Stand-in until the branch `prizes` is joined: it keeps the list of what was won,
 * in the same field and the same save part, but can't place anything. Take their
 * prizes.{h,c}, and give the fourteen winter kinds their rows in prize_kinds.c. */

bool prize_win(FirstDay *day, int kind);        // false only when the list is full
int prize_count(const FirstDay *day, int kind); // owned, placed or stored; -1 counts all
bool prizes_valid(const FirstDay *day);

#endif
