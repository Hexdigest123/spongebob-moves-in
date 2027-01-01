#ifndef TOWN_UI_TOY_MENU_H
#define TOWN_UI_TOY_MENU_H

#include "core/toy_quests.h"
#include "game.h"

// HEX-791 trial only. Keep the menu alongside the controller, outside Game.
typedef enum {
    TM_NONE, TM_CLOSE, TM_ORDER, TM_BOOK, TM_RECIPE, TM_FINISH, TM_GUEST,
    TM_START, TM_CANCEL, TM_COLLECT, TM_SERVE, TM_RETRY,
    TM_RESTORE, TM_PLANT, TM_FIND,
    TM_PREPARE, TM_START_SUGAR, TM_TAKE_SUGAR, TM_BRITTLE, TM_BRITTLE_NEXT, TM_DELIVER
} ToyControl;
typedef struct { ToyControl control; int did, unit; } ToyButton;
typedef struct {
    bool open;
    ToyControl page;
    int recipe, guest;
    char receipt[144];
    int refund; // Refused cancellation; check readiness again before giving advice.
    ToyButton held;
    Vector2 anchor; // Widget position in panel coordinates, independent of pointer movement
    ToyPress ticket;
    uint64_t revision;
    int coins, reserved, xp, jelly; // Wallet and holds at the start of the press
} ToyMenu;

typedef struct { bool press, release, escape; } ToyMenuInput;
typedef struct {
    ToyButton button;
    ToyResult cooking; // Last action attempted, including a refusal or pending delivery
    int completed, spent; // Successful actions and gross coin cost of starts on this press
} ToyReply;

// Use viewport_pointer for g->pointer and pass left-button edges and Escape.
// The open panel owns all input. The host steps the unscaled quest clock.
// RESTORE / PLANT request placement; the host checks a legal spot and takes
// a fresh ToyPress on confirmation for toy_site. FIND names a town food DID.
ToyButton toy_menu_panel(const ToyMenu *m, const ToyQuests *q, const ToyWorld *w,
                         const Game *g, const Art *art, bool draw);
ToyReply toy_menu_update(ToyMenu *m, ToyQuests *q, const ToyWorld *w,
                         Game *g, const Art *art, ToyMenuInput input);
// Also call on resize, focus loss, an external reservation or target change.
void toy_menu_interrupt(ToyMenu *m, ToyQuests *q, Game *g);

#endif
