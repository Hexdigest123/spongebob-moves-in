#ifndef TOWN_RIDES_H
#define TOWN_RIDES_H

#include "core/city.h"

/* HEX-301: the Glove World rides, one of each kind per town. They stand on
 * finished boardwalk sections and take one resident at a time. */
typedef enum { FERRIS_WHEEL, ROLLERCOASTER, RIDE_KINDS } RideKind;

typedef enum {
    RIDE_OPEN,   // Nobody here. The visitor below means nothing.
    RIDE_COMING, // On the way. Ends on arrival at the doorstep, never on a timer.
    RIDE_ABOARD, // ticks count down from RIDE_TICKS.
    RIDE_PAYS    // Back on the street. The pay waits to be collected.
} RidePhase;

enum { RIDE_TICKS = 300*SIM_HZ };

typedef struct {
    CityId id;
    RideKind kind;
    Cell at;    // North corner of the lot.
    int facing; // 1 is the mirror image, see ride_facings(). There are no rear views.
    RidePhase phase;
    int visitor; // Resident
    int ticks;   // Left aboard, otherwise zero.
} Ride;

size_t city_ride_count(const City *city); // 0 without a City.
const Ride *city_ride(const City *city, size_t index);

#endif
