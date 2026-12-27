#ifndef TOWN_FLYBY_H
#define TOWN_FLYBY_H

#include "game.h"

/* Something flies in over the roofs, gives somebody out for a walk a fright and
 * flies on. Only the ghost ship's preview uses this so far (HEX-94). King Jellyfish
 * can share the flight, the choice and the fright (HEX-93). It isn't in the game.
 *
 * A visit is a fixed number of animation ticks. Places are grid cells, heights
 * are street pixels at 100%. Nothing here knows the camera or the frame rate. */
enum {
    FLYBY_LOOK = 5*SIM_HZ,         // The ship slows down and looks for somebody.
    FLYBY_DIVE = FLYBY_LOOK+36,    // The captain leaves it.
    FLYBY_HUSH = FLYBY_DIVE+34,    // He's right behind them, and they stop.
    FLYBY_BOO = FLYBY_HUSH+24,
    FLYBY_LEAVE = FLYBY_BOO+56,
    FLYBY_ABOARD = FLYBY_LEAVE+44,
    FLYBY_RELEASE = FLYBY_BOO+92,  // They walk on.
    FLYBY_TICKS = 18*SIM_HZ
};

typedef struct {
    int ticks;          // Into the visit. 0 while the sky is empty.
    bool left;          // Heading to the lower left (+y) instead of the lower right (+x).
    bool act;           // Somebody was found, so the captain leaves the ship.
    int who;            // Who gets the fright. -1 for nobody, or once they're called away.
    Vector2 meet;       // The ground below the ship at FLYBY_BOO.
    Vector2 spot, step; // Where they are, and how far they walked in the last tick.
} Flyby;

// Anything in the air, above a point on the ground.
typedef struct {
    Vector2 at;
    float height;
    float tilt;  // Degrees, clockwise when heading right.
    float fade;  // 0 is gone, 1 is there.
    float path;  // Cells covered so far, to turn a wheel with.
    bool left;
} Flight;

typedef struct {
    Flight flight;
    float size, stretch;
    float dive, boo, laugh; // 0 to 1, for clips and light.
} Captain;

// What a fright does to a body. The same numbers move a model and a flat picture.
typedef struct {
    float frame;          // Since FLYBY_BOO, negative while they only suspect something.
    float hop, shiver;    // Street pixels at 100%.
    float stretch, tilt;  // Tilt in radians, away from the captain.
    float arms, kick;
    bool turned, scared;  // Facing the captain, and with a scared face.
} Fright;

// Fly past a random resident who's out for a stroll. False if there is nobody.
bool flyby_start(Flyby *f, const Game *g, unsigned seed);
void flyby_send(Flyby *f, const Game *g, int who, bool left);
// One tick, after the walkers have moved.
void flyby_step(Flyby *f, const Game *g);
// Keep this walker in place. Their route stays as it is.
bool flyby_holds(const Flyby *f, int who);

// Between two ticks, alpha is the clock's remainder.
Flight flyby_ship(const Flyby *f, float alpha);
Captain flyby_captain(const Flyby *f, float alpha);
bool flyby_fright(const Flyby *f, int who, float alpha, Fright *out);
// The coin or tomato they drop. False before it falls. The path is 1 once it lies still.
bool flyby_reward(const Flyby *f, float alpha, Flight *out);
// Frighten a model that's standing. The caller adds the hop, so tall residents
// don't leave their cell of the cast sheet.
void flyby_pose(const RigData *r, RigMatrix *pose, const Fright *fright);

#endif
