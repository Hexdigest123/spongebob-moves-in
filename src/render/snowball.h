#ifndef TOWN_RENDER_SNOWBALL_H
#define TOWN_RENDER_SNOWBALL_H

#include "core/day.h"

#include <raylib.h>
#include <stdbool.h>
#include <stdint.h>

/* Snowball fights (HEX-790): six residents pelt a house or each other. All zero is a
 * quiet town. The rules set the first two fields of a thrower, animate_steps() then
 * moves it all by a tick, and drawing only reads. Nothing here is saved: set the
 * fields from your own state on every tick, and a loaded town goes on by itself. */
typedef enum { NO_AIM, AT_HOUSE, AT_RIVAL } SnowAim;

// Pineapple, Patrick's Rock, Easter Island Head, Chum Bucket, Fort Squidward.
enum { SNOW_HOUSES = 5, SNOW_SPLATS = 16 };
// How long a hit on a resident takes: they stagger, stand there in snow and shake it off.
enum { STRUCK_TICKS = 84 };

typedef struct {
    int ticks;        // Since it left the hand, 1 for the first; 0 is none.
    int flight;       // The tick it lands in
    SnowAim aim;
    int target;
    bool miss;        // Ends on the ground.
    Vector2 from, to; // Cells: the feet of the thrower and the ground below its end
    uint32_t seed;    // Everything else about it
} Snowball;

typedef struct {
    // They throw from where they stand, again and again, for as long as there's an aim.
    SnowAim aim;
    int target;       // Kind of the house, or the resident they fight. Set both sides of a fight.

    // Kept by snow_step().
    SnowAim throwing; // What the current throw is for. It's finished when the rules call it off.
    int goal;
    int frame;        // Of their clip, from 1; 0 between two throws.
    int pause;        // Ticks until the next one.
    int cheer;        // Ticks since they began to enjoy a hit, 0 for not at all.
    int struck;       // Ticks since a ball hit them, 0 is dry.
    unsigned throws;
    Snowball ball;
} Thrower;

typedef struct {
    struct { uint32_t seed; int ticks; bool left; } splats[SNOW_SPLATS]; // Newest first; 0 ticks is none.
    float depth, due; // On the roof and at the door, up to 1, and what is still coming down
    int calm;         // Ticks since the last hit
} SnowyHouse;

typedef struct {
    Thrower throwers[RESIDENT_COUNT]; // Only the six with a clip of their own ever throw.
    SnowyHouse houses[SNOW_HOUSES];   // Snow belongs to the house, whoever threw it.
} Snowballs;

bool snow_thrower(int who);
int snow_release(int who); // Zero-based last held frame.
int snow_house(int kind); // Index in houses, or -1 for a kind nobody throws at.

// Each of these is true for a single tick, for sounds and for counting.
static inline bool snow_thrown(const Thrower *t) { return t->ball.ticks == 1; }
static inline bool snow_landed(const Thrower *t) { return t->ball.ticks && t->ball.ticks == t->ball.flight; }

/* For picking the places. 0 is the best one, and INFINITY means it can't be from there:
 * too close, too far, or behind the house. In square pixels like spot_cost() in walk.c. */
float snow_fight_cost(Cell a, Cell b);

/* In game.h, because they need the whole game:
 *   void snow_step(Game *g)                                  by animate_steps(), once a tick
 *   bool snow_busy(const Game *g, int who)                   in a throw, or with snow on them
 *   float snow_spot_cost(const Game *g, int kind, Cell c)    where to stand in front of a house */

#endif
