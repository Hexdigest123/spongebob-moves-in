/* HEX-93: how King Jellyfish gets about, whom he picks and when he strikes. For the
 * review only. The ghost ship (HEX-94) may stop the same residents, so that rule can
 * be shared. He never leaves, though, and he goes for small fish too. */
#ifndef KING_JELLY_FLIGHT_H
#define KING_JELLY_FLIGHT_H

#include "game.h"

enum {
    WINDUP_TICKS = 38, // They stop and wonder. His spots light up one by one.
    BOLT_TICKS = 12,
    // From the moment the bolt lands: bones, soot, and shaking it off.
    BONES_TICKS = 26, SOOT_TICKS = 56, SHAKE_TICKS = 22,
    ZAPPED_TICKS = BONES_TICKS+SOOT_TICKS+SHAKE_TICKS
};

typedef enum { KING_ROAM, KING_HUNT, KING_WINDUP, KING_STRIKE } KingState;

// Everything happens in ticks and grid cells, from a random stream of its own. The
// camera and the frame rate play no part. Heights are street pixels at 100%.
typedef struct {
    Vector2 at, speed;  // The ground below him, and cells per second.
    Vector2 goal;
    float height;       // Of his lip.
    float phase;        // Of his pulse, in radians.
    float turn, lean;   // Degrees. He turns and leans to where he swims.
    KingState state;
    int ticks;          // In this state.
    int calm;           // Until he looks for somebody again.
    int side;           // Which side of them he hovers on: 1 is their right.
    int who, home;      // Whom he's after, or who's still recovering. Both -1 for nobody.
    int struck;         // Ticks since the bolt landed, or -1.
    unsigned random;
} KingFlight;

void king_start(KingFlight *k, Vector2 at, Vector2 goal, unsigned seed);
// Go for this resident, or the fish of this home, instead of choosing somebody.
void king_send(KingFlight *k, const Game *g, int who, int home);
// One tick, after the walkers have moved.
void king_step(KingFlight *k, const Game *g);
// Keep this walker, or the fish of this home, in place. Their route stays as it is.
bool king_holds(const KingFlight *k, int who, int home);
// Where the one he's after stands. False once there's nobody.
bool king_target(const KingFlight *k, const Game *g, Vector2 *at);
float king_squeeze(float phase); // 0 with an open bell, 1 with a closed one.

#endif
