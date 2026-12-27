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

// Somebody is on the way or aboard.
static inline bool ride_taken(const Ride *ride)
{
    return ride->phase == RIDE_COMING || ride->phase == RIDE_ABOARD;
}

size_t city_ride_count(const City *city); // 0 without a City.
const Ride *city_ride(const City *city, size_t index);
const Ride *city_ride_by_id(const City *city, CityId id);
const Ride *city_ride_kind(const City *city, RideKind kind); // NULL until the town has one.
const Ride *city_rider(const City *city, int who); // The ride somebody is on the way to or aboard.

enum { WHEEL_PRICE = 3600, COASTER_PRICE = 4000 };
extern const Payout ride_pay;
const char *ride_name(RideKind kind);
int ride_price(RideKind kind);
int ride_turns(RideKind kind); // How many facings there are to choose from.
Footprint ride_size(RideKind kind, int facing);
Cell ride_step(RideKind kind, Cell at, int facing); // The doorstep, just outside the lot.
bool ride_carries(RideKind kind, int who);

// The lot and the doorstep need finished sections: owned, without any debris.
PlaceResult city_ride_check(const City *city, const Town *town, RideKind kind, Cell at, int facing, CityId moving);
bool city_ride_gate(const City *city, Cell cell, CityId moving); // The doorstep of any other ride.
CityId city_ride_buy(City *city, const Town *town, RideKind kind, Cell at, int facing);
// Free, but never while somebody is on the way or aboard.
bool city_ride_move(City *city, const Town *town, CityId id, Cell at, int facing);

bool city_ride_start(City *city, CityId id, int who);
bool city_ride_enter(City *city, CityId id);
void city_ride_abandon(City *city, CityId id); // No way through: the visitor is free, without pay.
bool city_ride_claim(City *city, CityId id, Payout *paid);
// Live and away alike. True once somebody gets off. Walking takes no part in it.
bool city_rides_step(City *city, int64_t active_ticks, bool fast);

#endif
