#ifndef TOWN_TOY_SITES_H
#define TOWN_TOY_SITES_H

#include "core/toy_quests.h"

// HEX-791 isolated street. No live catalog rows. Each index is the same
// toy_sites[] row, ownership bit, ToyLot and offset from the City base.
enum { TOY_CITY_FIRST = 1088 };
extern const int toy_site_kinds[TOY_SITES];
bool toy_lots_valid(const FirstDay *day); // Receipts; day_town checks the actual footprints.
int toy_sites_placed(const FirstDay *day);
int toy_site_index(const FirstDay *day, const Town *town, int did); // -1 if absent/stored
int toy_site_did(const FirstDay *day, const Town *town, int index); // 0 if another object

// Use the attached City for signed land. Check a retained pair after rebuilding
// the Town and syncing the City. Keep the two snapshots together in memory.
bool toy_street_valid(const ToyQuests *q, const ToyWorld *w);

typedef struct {
    ToyPlacement event;
    int did;
    Cell at;    // PURCHASE, RESTORE or MOVE only. Other events use the receipt.
    int facing;
} ToySiteEdit;

// Preview ownership and space only. Confirm the same edit with the original
// press. The controller checks the goal, timer, reservations and payment there.
PlaceResult toy_site_check(const ToyQuests *q, const ToyWorld *w, ToySiteEdit edit);
bool toy_site_confirm(ToyQuests *q, const ToyWorld *w, ToyPress press, ToySiteEdit edit);
// Pass each unscaled interval once to toy_quest_step, including outside winter.
// Placed, completed buildings earn rent all year; storage freezes the clock.
bool toy_take_rent(ToyQuests *q, const ToyWorld *w, ToyPress press, int did);

#endif
