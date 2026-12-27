#ifndef TOWN_RENDER_RIDES_H
#define TOWN_RENDER_RIDES_H

#include "game.h"
#include "core/rides.h"

// Rides run on the town's clock, so all rides of a kind show the same moment.
bool rides_init(Cast *cast);
void rides_free(Cast *cast);
void reset_ride_pose(void); // Ride IDs and clock ticks are local to one town.
void pose_rides(const Game *g, const Art *art); // Called by pose_actors.

Footprint ride_lot(RideKind kind, int facing);
int ride_facings(RideKind kind); // 1 for a ride with writing on it, otherwise 2.
Vector2 ride_ground(const Game *g, const Ride *ride); // The middle of the lot.
Rectangle ride_box(const Game *g, const Ride *ride); // All parts over the whole loop.
bool ride_hit(const Game *g, const Art *art, const Ride *ride, Vector2 point);
float ride_frame(const Game *g, const Cast *cast, RideKind kind);
float ride_contact(RideKind kind); // Size of the soft shadow, like Definition.shadow.
// A mask pass keeps its own shader.
void draw_ride(const Art *art, const Ride *ride, Rectangle box, bool mask, Color tint);
// The current pose laid on the ground. dir points away from the light.
void draw_ride_shadow(const Art *art, const Ride *ride, Vector2 foot, Vector2 dir, float height, float length, Color tint);
// The box to draw a ride with, so that it fills an area of a menu.
Rectangle ride_fit(RideKind kind, int facing, Rectangle area);

enum { RIDE_SEATS = 6 };
int ride_seats(RideKind kind);
// Where a rider sits at a frame of the clip: pixels at 100% zoom from the middle
// of the lot, y down, facing 0. z is the depth between the ride's own parts.
Vector3 ride_seat(const Cast *cast, RideKind kind, int seat, float frame);
// In actors.c: draws a resident without legs. The seat is in pixels of a sheet of
// the cast's scale. Whatever the sheet holds nearer than its z stays in front.
// Returns the bounds of outfit parts relative to the seat at normal zoom.
Rectangle seat_rider(const Game *g, const Art *art, int who, RenderTexture2D sheet, Vector3 seat, float shown);

#endif
