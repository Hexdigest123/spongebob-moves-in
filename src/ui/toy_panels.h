#ifndef TOWN_UI_TOY_PANELS_H
#define TOWN_UI_TOY_PANELS_H

#include "ui/toy_dialogue.h"
#include "ui/toy_menu.h"

// HEX-791 trial only. Only MAP and OTHER forward input to the host. A panel
// owns its entire frame, even when it just closed or has no active button.
typedef enum {
    TOY_DISCARD, TOY_MAP_INPUT, TOY_OTHER_INPUT, TOY_MENU_INPUT, TOY_READER_INPUT
} ToyOwner;
typedef struct { ToyOwner owner; ToyReply reply; } ToyDispatch;
typedef struct {
    ToyMenu menu;
    ToyReader reader;
    ToyOwner down;
    int width, height;
    bool suspended;
} ToyPanels;
typedef struct {
    Viewport view;
    Vector2 pixel;
    bool focused;
    ToyReadInput edges; // Pressed keys only, no repeats
} ToyFrame;

// Step once with the starting calendar, then apply date/eligibility changes
// and dispatch once. Away intervals never satisfy the quiet wait.
void toy_panels_step(const ToyPanels *p, ToyQuests *q, ToyWorld *w, int64_t ticks, bool away);
ToyDispatch toy_panels_update(ToyPanels *p, ToyQuests *q, const ToyWorld *w,
                              Game *g, const Art *art, ToyFrame frame);
void toy_panels_draw(const ToyPanels *p, const ToyQuests *q, const ToyWorld *w,
                     const Game *g, const Art *art);
// Report external reservation and target changes. Close also drops menu
// navigation on window close/load; the controller keeps unread pages and work.
void toy_panels_interrupt(ToyPanels *p, ToyQuests *q, Game *g);
void toy_panels_close(ToyPanels *p, ToyQuests *q, Game *g);

#endif
