#ifndef TOWN_UI_SITES_H
#define TOWN_UI_SITES_H

#include "render/homes.h"
#include "ui/widgets.h"

typedef struct {
    Rectangle signs[TOWN_WORK_LIMIT];
    int count;
    HomeView roofs;
    const Rectangle *pickups;
    int pickup_count;
} SiteLayout;

SiteLayout site_layout(const Ui *ui);
void street_markers(Ui *ui, Rectangle bounds[PICKUP_CAPACITY], PickupHud *hud, SiteLayout *sites);
void street_wishes(Ui *ui, const SiteLayout *sites);
void street_activities(Ui *ui, const SiteLayout *sites);
int street_clouds(const Game *g, const SiteLayout *sites, int who, Rectangle *meal, Rectangle *gift);

#endif
