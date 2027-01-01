#ifndef TOWN_UI_SEASON_H
#define TOWN_UI_SEASON_H

#include "ui/widgets.h"

// Presentation only. The calendar decides which row is live. Omit track for
// saved order; otherwise give one saved reward key per position, including
// any story-only awards above SEASON_TOP (never shown on the track).
typedef struct {
    UiImage button, unit, header;
    const char *label;
    const int *track;
    // Untold goal or farewell. Up to STORY_PAGES lines with persistent
    // text, then NULL. Returning NULL at index 0 skips the conversation.
    const StoryLine *(*scene)(const FirstDay *day, int index);
    void (*street)(Game *g, int ticks); // Zero on load. Visuals only.
    const char *menu_label;
    void (*menu)(Ui *ui); // ACT_SEASON_OPTION with a stable value. X / Esc is shared.
    void (*option)(Game *g, int value);
    void (*sides)(const Ui *ui, Rectangle left, Rectangle right); // Around a lone menu card.
    bool (*menu_ready)(const FirstDay *day);
    void (*enter)(Game *g); // On opening, and on a change of date while open.
    int (*page)(const Game *g, int direction); // Option value for arrows/wheel, zero at the end.
    // Optional wardrobe award. Same threshold and saved claim bit as the
    // other awards. Its owner supplies the transaction, including duplicates.
    int outfit_key, outfit; // Reward key + 1 (zero disables), Outfit
    bool (*claim_outfit)(FirstDay *day, int key);
} SeasonLook;
extern const SeasonLook season_looks[SEASON_COUNT];

static inline bool season_menu_ready(const FirstDay *d)
{
    const SeasonLook *look = &season_looks[d->season.id];
    return look->menu && look->menu_label && !d->season.closed &&
           (!look->menu_ready || look->menu_ready(d));
}

typedef struct {
    const char *name;
    int kind, ride, outfit, coins; // ride and outfit are one-based
} SeasonAward;
SeasonAward season_award(const FirstDay *day, int key);
int season_helper_page(const Game *g, int direction); // Anchor task + 1, zero if absent.
bool season_refresh_panel(Game *g);

#endif
