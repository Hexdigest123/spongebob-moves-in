#include "render/haunts.h"
#include "core/halloween.h"

int haunt_count(const Game *g)
{
    // A date change can close the restaurant between two walking ticks.
    return g->haunts.count && g->mode == STORY && g->haunts.opened == g->day.season.opened &&
           halloween_guest(&g->day,H_JENKINS_GUEST) ? g->haunts.count : 0;
}

Haunt haunt_at(const Game *g, int index)
{
    if ((unsigned)index >= (unsigned)haunt_count(g)) return (Haunt){0};
    return g->haunts.guests[g->haunts.visible[index]].pose;
}

Texture2D haunt_dish(const Game *g, const Art *art, int index)
{
    const Haunt h = haunt_at(g,index);
    if (!h.meal) return (Texture2D){0};
    switch (g->haunts.guests[h.kind].dish) {
    case RYE_DISH: return art->ui[UI_RUSTY_ON_RYE];
    case PATTY_DISH: return art->food[BURGER];
    case KEBOB_DISH: break; // HEX-304: KetchupCubeSkewer.png awaits separate asset review.
    case NO_DISH: break;
    }
    return (Texture2D){0};
}
