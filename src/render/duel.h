#ifndef TOWN_DUEL_H
#define TOWN_DUEL_H

#include "render/rig_data.h"

#include <stdbool.h>

/* The clarinet duel (HEX-324). Every pose, note and pause follows from a single
 * tick count: the show looks the same at any frame rate, off screen as well, and
 * can be picked up at any tick. The rules only say who plays and since when. */
enum { DUEL_ROUNDS = 4, DUEL_ATTACKS = 8 };
typedef enum { DUEL_HOST, DUEL_RIVAL, DUEL_PLAYERS } DuelSide; // Squidward, Squilliam

typedef enum {
    DUEL_READY,      // Both raise their clarinets.
    DUEL_FIRST,      // Squidward's phrase, stiff and a little off.
    DUEL_ANSWER,     // Squilliam's, with ease.
    DUEL_BOW,        // Squilliam bows, Squidward fumes.
    DUEL_TOGETHER,   // Both at once. Squidward gets carried away.
    DUEL_HUSH,       // They break off, and he draws a breath.
    DUEL_NOTE,       // His one clean note.
    DUEL_SPEECHLESS, // Squilliam's clarinet sinks.
    DUEL_THANKS,     // For once it's Squidward who bows.
    DUEL_PART,       // Clarinets away.
    DUEL_OVER
} DuelBeat;

// Ticks. A phrase is the solo parade's recording, so its length sets the pitch.
typedef struct {
    int ready, phrase[DUEL_ROUNDS], rest, bow[DUEL_ROUNDS];
    int together, hush, note, speechless, thanks, part;
} DuelPlan;
extern const DuelPlan duel_show;

typedef struct {
    DuelBeat beat;
    int round;
    float at, length;
} DuelMoment;

// Zero while nobody plays. The players stand still on their marks, face to face.
typedef struct {
    const DuelPlan *plan;
    int tick, rival; // Whoever plays Squilliam's part.
    // A meal or a gift holds up the show, but not the notes that have left the bell.
    int halt, rest, gone; // The tick it last stopped at, for how long, and the stop before that.
} Duel;
enum { DUEL_FADE = 45 }; // Ticks until the last of them is gone. No meal is over sooner.
void duel_hold(Duel *duel); // One tick of waiting
// How long ago a note left the bell, and how much of it is left, down to zero.
float duel_note_age(const Duel *duel, float born, float frame, float waited);
float duel_note_left(const Duel *duel, float born, float waited);

// One push of breath. In the finale both play the last phrase over and over,
// Squilliam half a phrase behind.
typedef struct {
    DuelSide side;
    DuelBeat beat;
    int round, index; // The index runs on through the finale.
    float born;
} DuelAttack;
#define DUEL_BREATH .17f // Of the clean note's beat, until the clarinet is up.
enum { DUEL_REPEATS = 4, DUEL_BREATHS = 2*DUEL_ATTACKS*(DUEL_ROUNDS+DUEL_REPEATS)+1 };

int duel_length(const DuelPlan *plan);
DuelMoment duel_moment(const DuelPlan *plan, float frame);
// Start of the attack within a phrase of this length.
float duel_attack(int i, float length);
int duel_attacks(const DuelPlan *plan, DuelAttack out[DUEL_BREATHS]); // The whole show.
// What one of them is playing: the parade's recording since a tick, at a pitch, or the clean note.
typedef struct { int start; float pitch; bool clean; } DuelSound;
bool duel_sound(const DuelPlan *plan, DuelSide side, float frame, DuelSound *out);
int duel_clean_ticks(const DuelPlan *plan); // How long he holds the clean note.
// The show grows out of the pose rest and goes back to it. NULL is his plain stance.
void duel_pose(const DuelPlan *plan, DuelSide side, float frame, const RigData *rig, const RigMatrix *rest,
               RigMatrix *pose);
// The middle of the clarinet's bell in the posed rig, in model units.
bool duel_bell(const RigData *rig, const RigMatrix *pose, float *x, float *y);
bool duel_rig(const RigData *rig, DuelSide side); // Holds everything the poses need.

#endif
