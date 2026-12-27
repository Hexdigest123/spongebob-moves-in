#ifndef TOWN_BOARDWALK_H
#define TOWN_BOARDWALK_H

#include "core/city.h"

/* HEX-283: a strip of six sections, each one 9x9 parcel, in a single parcel
 * column at rows -1..4. Shore on the west, open water on the east. Every City
 * has it from the start, bought or not. It takes the first column from 4 on
 * where the town owns none of these 16 parcels:
 *
 *     row -2   water  water
 *     row -1   deck   water     deck: the six sections, sold only as planks
 *     ...      deck   water     water: water and shore, never for sale
 *     row  4   deck   water
 *     row  5   water  water
 *
 * Only sand that an older version sold there can move the strip further
 * east, at the next load. The first section fixes the column for good. */
enum { BOARDWALK_SECTIONS = 6, BOARDWALK_TOP = -1, BOARDWALK_COLUMN = 4 };

typedef struct {
    int column;     // Parcel column of all six sections.
    unsigned owned; // Bit 0 is section 1 at row -1, bit 5 section 6 at row 4.
    int count;      // Owned sections, 0 to 6.
} Boardwalk;
Boardwalk city_boardwalk(const City *city); // All zero without a City.
int boardwalk_section(const City *city, Cell parcel); // 1 to 6 from the north, or 0.
int boardwalk_left(const City *city, int section); // Debris left on an owned section, otherwise -1.

// What lies at a cell, for drawing, placement and routes alike. Ask
// city_root_kind for the debris on it, on locked sections as well.
typedef enum {
    GROUND_SAND,   // Everywhere off the strip, owned or not.
    GROUND_PLANKS, // An owned section. Walks like a road; takes no asphalt, plots or fruit trees.
    GROUND_LOCKED, // The planks of a section that is still for sale.
    GROUND_WATER   // Any of the ten water and shore parcels.
} CityGround;
CityGround city_ground(const City *city, Cell world);

// Asphalt or planks. Residents prefer either to sand.
static inline bool city_street(const City *city, Cell world)
{
    return city_paved(city,world) || city_ground(city,world) == GROUND_PLANKS;
}

// Whether city_quote has a price for a parcel, and if not, why.
typedef enum {
    LAND_FOR_SALE,
    LAND_OWNED,
    LAND_APART, // Shares no edge with land or a section of this town.
    LAND_EARLY, // A section, before the town has bought any sand.
    LAND_WATER  // Water and shore, never for sale.
} LandStatus;
LandStatus city_land_status(const City *city, Cell parcel);

#endif
