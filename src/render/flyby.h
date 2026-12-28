#ifndef TOWN_FLYBY_H
#define TOWN_FLYBY_H

#include "game.h"

/* A visit is a fixed number of animation ticks. Places are grid cells, heights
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

typedef enum { DUTCHMAN, POLTERGEIST } Skipper;
Skipper ship_captain(const Game *g);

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

// Shared by events that borrow an idle walker. No changes to the route.
bool street_stroller(const Game *g, int who);
void flyby_remember(Game *g, int slot, const FirstDay *day);
void flyby_resume(Game *g);
void flyby_tick(Game *g);
void flyby_cancel(Flyby *f);
bool flyby_start(Flyby *f, const Game *g, unsigned seed);
void flyby_send(Flyby *f, const Game *g, int who, bool left);
// One tick, after the walkers have moved.
void flyby_step(Flyby *f, Game *g);
// Keep this walker in place. Their route stays as it is.
bool flyby_holds(const Flyby *f, int who);

// Between two ticks, alpha is the clock's remainder.
Flight flyby_ship(const Flyby *f, float alpha);
Captain flyby_captain(const Flyby *f, float alpha);
bool flyby_fright(const Flyby *f, int who, float alpha, Fright *out);
// False before it falls. The path is 1 once it lies still.
bool flyby_reward(const Flyby *f, float alpha, Flight *out);
void draw_ship(const Game *g, const Art *art);
void draw_captain(const Game *g, const Art *art, Captain captain);
Rectangle drop_box(const Game *g, int slot);
void draw_drops(const Game *g, const Art *art);
Texture2D drop_icon(const Art *art, int item);
// Frighten a model that's standing. The caller adds the hop, so tall residents
// don't leave their cell of the cast sheet.
void flyby_pose(const RigData *r, RigMatrix *pose, const Fright *fright);

#endif
