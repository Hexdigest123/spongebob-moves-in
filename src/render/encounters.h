#ifndef TOWN_ENCOUNTERS_H
#define TOWN_ENCOUNTERS_H

#include "audio.h"
#include "core/town.h"
#include <raylib.h>

// Residents and their encounter details drawn after the town lighting pass.
Color resident_foreground_tint(int sky_ticks);

typedef enum {
    ENCOUNTER_NONE, NET_COMPLAINT, PARTY_COMPLAINT, STREET_NAP, GIANT_BUBBLE,
    STREET_HELLO, STREET_STUMBLE, STREET_JIG, COIN_DASH, RESTAURANT_CHASE,
    GARY_SEARCH, ENCOUNTER_COUNT
} EncounterKind;

enum { HELLO_TICKS = 96, STUMBLE_TICKS = 114, STUMBLE_IMPACT = 15, JIG_TICKS = 104 };
enum { BUBBLE_TICKS = 4*SIM_HZ, COMPLAINT_TICKS_LIVE = 4*SIM_HZ, NET_CONTACT = 52, NET_RELEASE = 88 };
#define BUBBLE_BURST 3.35f

// Unlike the single-actor moments, the rivals travel under their own power.
enum { RUN_LENGTH = 8, HEAD_START = 2 };
typedef enum { RIVAL_IDLE, RIVAL_APPROACH, RIVAL_CAUGHT, RIVAL_RUN } RivalPhase;
typedef struct {
    RivalPhase phase;
    int ticks, retry;
    Cell lane[RUN_LENGTH+1];
    int length, krabs, plankton;
} Rivalry;

static inline void rivalry_end(Rivalry *r, int seconds)
{
    *r = (Rivalry){.retry=seconds*SIM_HZ};
}

// Transient, in active animation ticks. Zero-initialize with the town.
typedef struct {
    EncounterKind kind;
    AudioCue cue; // Current animation beat, independent of player actions.
    bool cue_offscreen;
    int left, cooldown, sign, quiet, disturbances;
    int at_home, heard_party;
    int rider; // One-based passenger; zero keeps the solo bubble.
    float lift_scale; // Framing chosen at launch, unaffected by camera movement.
    bool snag;
    int retreat; // -1 replan, 0 idle, 1 walking, >1 behind the door.
    int retreat_wait; // Cumulative active ticks lost to traffic.
    int delay[ENCOUNTER_COUNT];
    EncounterKind previous, pending_complaint;
    bool pending_home;
    int lead, variant;
    unsigned audience, last_pair;
    unsigned random;
    Rivalry rivals;
} Encounters;

#endif
