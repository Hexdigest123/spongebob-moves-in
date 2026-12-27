#ifndef TOWN_RENDER_RIDES_H
#define TOWN_RENDER_RIDES_H

#include "game.h"

// Rides run on the town's clock, so all rides of a kind show the same moment.
typedef struct {
    CityId id;
    RideKind kind;
    Cell at;    // North corner of the lot.
    int facing; // 1 is the mirror image, see ride_facings(). There are no rear views.
} Ride;

bool rides_init(Cast *cast);
void rides_free(Cast *cast);
void pose_rides(const Game *g, const Art *art); // Called by pose_actors.

Footprint ride_lot(RideKind kind, int facing);
int ride_facings(RideKind kind); // 1 for a ride with writing on it, otherwise 2.
Vector2 ride_ground(const Game *g, const Ride *ride); // The middle of the lot.
Rectangle ride_box(const Game *g, const Ride *ride); // All parts over the whole loop.
float ride_frame(const Game *g, const Cast *cast, RideKind kind);
float ride_contact(RideKind kind); // Size of the soft shadow, like Definition.shadow.
// A mask pass keeps its own shader.
void draw_ride(const Art *art, const Ride *ride, Rectangle box, bool mask);
// The current pose laid on the ground. dir points away from the light.
void draw_ride_shadow(const Art *art, const Ride *ride, Vector2 foot, Vector2 dir, float height, float length, Color tint);

enum { RIDE_SEATS = 6 };
int ride_seats(RideKind kind);
// Where a rider sits at a frame of the clip: pixels at 100% zoom from the middle
// of the lot, y down, facing 0. z is the depth between the ride's own parts.
Vector3 ride_seat(const Cast *cast, RideKind kind, int seat, float frame);

// The town's side, in rides_state.c until the City rules supply it.
size_t city_ride_count(const City *city); // 0 without a City.
const Ride *city_ride(const City *city, size_t index);

#endif
