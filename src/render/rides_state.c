/* Placeholder until the City rules know the rides (HEX-301): the game has none
 * yet. Drop this file when core/city.h supplies both lookups. */
#include "render/rides.h"

size_t city_ride_count(const City *city)
{
    (void)city;
    return 0;
}

const Ride *city_ride(const City *city, size_t index)
{
    (void)city; (void)index;
    return NULL;
}
