#ifndef TOWN_WALK_H
#define TOWN_WALK_H

#include "core/day.h"
#include <raylib.h>

enum { WALK_RANGE = 8, DOOR_TICKS = SIM_HZ/2 }; // Local outings and traffic detours.
typedef enum { STROLL, RETURN_HOME, ENTER_HOUSE, EXIT_HOUSE, FISHING } WalkPhase;

typedef struct {
    Cell origin, to;
    Vector2 from;
    int ticks;
} FishingTrail;

typedef struct {
    Cell target, step;
    int left, run_ticks;
} CoinDash;

// Only the job and its clock survive a save. Rebuild the street from the live layout.
typedef enum { NO_SNOW_WALK, PELT, VISIT_FORT_OR_SHOP, DUEL, WALK_BACK } SnowLeg;
typedef struct {
    SnowLeg leg;
    Object site;
    int facing, rival;
    Vector2 exit;
    Cell mark;
    bool reserved, inside;
    int retry, transfer, waited, recall;
} SnowWalk;

typedef struct {
    Vector2 position; // Fractional grid coordinates, shared by drawing and picking.
    Cell cell, route[TOWN_SIZE*TOWN_SIZE]; // Stack of upcoming hops, nearest last.
    int remaining, elapsed, duration, rest, passing;
    bool more_hops; // Replan at the end of this leg before entering the building.
    unsigned random;
    float breath;
    bool left, uphill;
    WalkPhase phase;
    int doorway;
    bool teleport;
    bool at_work, offsite; // Remember the return even if the reward was claimed between ticks.
    bool arriving; // One-time welcome after walking out of a new home.
    bool lagoon_guest; // Preserve the sign exit even if travel finishes between walking ticks.
    bool sign_route; // A cached approach to the Lagoon sign, interrupted by edits or a new job.
    int sign_wait; // Steps behind the board while waiting for the other contestant.
    int venue; // Alternate lot + 1 through the exit; -1 is the opening restaurant.
    int outing_wait, outing_delay; // Total blocked time and current traffic delay.
    int groomed; // Walking ticks since Squilliam last stopped with his mirror.
    bool lifting; // Use the Rock's center through the last step of Patrick's exit.
    Cell spar_mark;
    bool spar_reserved; // Both partners can stand on either side of row zero.
    Cell build_mark;
    int build_site; // Signed builder assignment owning the reserved mark.
    bool build_left;
    int approach; // Travel ticks (detours only for a city builder); negative during a bubble transfer.
    FishingTrail trail; // Only the leader advances the shared target.
    SnowWalk snow;
} Walker;

enum { GARY_RANGE = 5, GARY_PACE = 40, GARY_TRANSFER = SIM_HZ };
typedef struct {
    Vector2 position; // Fractional grid coordinates at Gary's foot.
    bool visible, left, moving;
    int reaction; // Active ticks remaining after a click.
    Cell target, route[GARY_RANGE];
    int remaining, rest;
    bool returning, leashed;
    Vector2 departure;
    int transfer;
    float shoulder; // Projected offset, eased in and out at a turn.
    unsigned random;
} GaryState;

bool walk_obscured(const Town *town, Vector2 p);

#endif
