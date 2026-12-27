/* Placeholder until the Halloween event knows its visitors (HEX-304): nobody
 * haunts the town yet. Drop this file when the event supplies the lookups. */
#include "render/haunts.h"

int haunt_count(const Game *g)
{
    (void)g;
    return 0;
}

Haunt haunt_at(const Game *g, int index)
{
    (void)g; (void)index;
    return (Haunt){0};
}

Texture2D haunt_dish(const Game *g, const Art *art, int index)
{
    (void)g; (void)art; (void)index;
    return (Texture2D){0};
}
