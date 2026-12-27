/* Placeholder until the City rules know the boardwalk (HEX-283): the game has
 * no strip yet. Drop this file when core/city.h supplies both lookups. */
#include "render/boardwalk.h"

bool strip_placed(const City *city, int *column, unsigned *owned)
{
    (void)city; (void)column; (void)owned;
    return false;
}

int strip_debris(const City *city, Cell cell)
{
    (void)city; (void)cell;
    return -1;
}
