#ifndef TOWN_PRIZES_H
#define TOWN_PRIZES_H

#include "core/day.h"

/* Decorations won in events and duels. The player keeps them for good: they
 * arrive in storage, stand in town for free and can't be sold. Every copy keeps
 * its slot, so a slot number names the same prize forever. */

// Indexed by Kind. A zero PRIZ code means the kind can't be won.
extern const int prize_kinds[MAX_KINDS];
bool prize_kind(int kind);
int prize_code(int kind);      // Zero for an absent or ambiguous mapping.
int prize_from_code(int code); // Likewise. Zero is an empty prize slot.

// False when the list is full, and for a kind without a row in prize_kinds. That one is a
// mistake in the code, so the test of each event has to win every prize it hands out.
bool prize_win(FirstDay *day, int kind);
int prize_count(const FirstDay *day, int kind); // owned, placed or stored; -1 counts all
bool prizes_valid(const FirstDay *day);         // The list alone. day_town checks each site.

int prizes_placed(const FirstDay *day);
int prizes_stored(const FirstDay *day, int kind); // Copies left to place; -1 counts all.
// Storage shows one card per kind, in the order the kinds were first won.
// Each entry is the slot of the copy that is placed next.
int prize_cards(const FirstDay *day, int slots[PRIZE_LIMIT]);

int prize_slot(const FirstDay *day, const Town *town, int index); // -1 if another object stands there
int prize_index(const FirstDay *day, const Town *town, int slot); // live Town index, -1 in storage
// These two only do the Story half. Outside the menus, call city_check_story() before
// placing and city_sync_story() after either of them.
bool prize_place(FirstDay *day, Town *town, int slot, Object object, int facing);
bool prize_store(FirstDay *day, Town *town, int slot);

#endif
