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

typedef struct {
    Vector2 position; // Fractional grid coordinates, shared by drawing and picking.
    Cell cell, route[TOWN_SIZE*TOWN_SIZE]; // Outings and trips home can span the whole town.
    int remaining, elapsed, duration, rest, passing;
    unsigned random;
    float breath;
    bool left, uphill;
    WalkPhase phase;
    int doorway;
    bool teleport;
    bool at_work, offsite; // Remember the return even if the reward was claimed between ticks.
    bool lagoon_guest; // Preserve the sign exit even if travel finishes between walking ticks.
    int sign_wait; // Steps behind the board while waiting for the other contestant.
    bool at_cinema; // Keep Dave's exit at the cinema even after collection.
    bool at_museum; // The whole class leaves through the museum, even after collection.
    bool lifting; // Use the Rock's center through the last step of Patrick's exit.
    Cell spar_mark; // (0,0) is never part of a horizontal pair.
    Cell build_mark;
    int build_site; // Signed builder assignment owning the reserved mark.
    bool build_left;
    int approach; // Active travel ticks; negative during a bubble transfer.
    FishingTrail trail; // Only the leader advances the shared target.
} Walker;

enum { GARY_RANGE = 5, GARY_PACE = 40, GARY_TRANSFER = SIM_HZ };
typedef struct {
    Vector2 position; // Fractional grid coordinates at Gary's foot.
    bool visible, left, moving, searching;
    int reaction; // Active ticks remaining after a click.
    Cell target, route[GARY_RANGE];
    int remaining, rest, search_delay;
    bool returning, leashed;
    Vector2 departure;
    int transfer;
    float shoulder; // Projected offset, eased in and out at a turn.
    unsigned random;
} GaryState;

bool walk_obscured(const Town *town, Vector2 p);

#endif
