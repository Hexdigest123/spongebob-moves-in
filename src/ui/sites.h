#ifndef TOWN_UI_SITES_H
#define TOWN_UI_SITES_H

#include "render/homes.h"
#include "ui/widgets.h"

typedef struct {
    Rectangle signs[TOWN_WORK_LIMIT];
    int count;
    bool on_countdown;
    const Rectangle *pickups;
    int pickup_count;
    // Visible rent targets, then civilians and their final wish positions.
    Rectangle *neighbors;
    size_t rents, used, capacity;
} SiteLayout;

SiteLayout sign_layout(const Game *g, const Art *art);
SiteLayout site_layout(const Ui *ui); // Also measures neighbors. Release with free_site_layout.
void free_site_layout(SiteLayout sites);
void street_markers(Ui *ui, Rectangle bounds[PICKUP_CAPACITY], PickupHud *hud, SiteLayout *sites);
void street_wishes(Ui *ui, SiteLayout *sites);
void street_activities(Ui *ui, const SiteLayout *sites);
int street_clouds(const Game *g, const SiteLayout *sites, int who, Rectangle *meal, Rectangle *gift);

#endif
