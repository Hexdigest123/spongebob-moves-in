#ifndef TOWN_TOY_QUESTS_H
#define TOWN_TOY_QUESTS_H

#include "core/toy_kitchen.h"

// HEX-791 isolated trial. DIDs identify scenes and products; row numbers
// identify individual Dialogs.csv records. None of these are town kinds.
enum {
    TOY_GOALS = 22, TOY_GROUPS = 25, TOY_EPISODES = 3,
    TOY_QUIET = 150, TOY_DOUBLE = 3049, TOY_DOLL = 20072, TOY_DOCK = 9047,
    TOY_CAFE_SITE = 9044
};
typedef struct { int start, finish, start_row, finish_row; } ToyGoal;
typedef struct { int scene, first, last, text_id, text_number; } ToyGroup;
typedef struct { int start_row, finish_row, prize, coins, xp; } ToyEpisode;
typedef struct {
    int did, goal, coins, minutes, xp;
    bool stashable;
    int side, facings; // Square footprint in cells; 1 fixed, 2 mirrored, 4 rotating.
    int rent_hours;
    Payout rent;
} ToySite;
extern const ToyGoal toy_goals[TOY_GOALS];
extern const ToyGroup toy_groups[TOY_GROUPS];
extern const ToyEpisode toy_episodes[TOY_EPISODES];
extern const ToySite toy_sites[TOY_SITES];
const ToyGroup *toy_group(int row); // !!QUEST_ID{text_id}_TEXT{text_number + row - first}
int toy_site_slot(int did); // Index in toy_sites[], -1 for an unknown site
int toy_site_bit(int did); // Zero for an unknown site
static inline bool toy_plant(int did) { return did == TOY_CHESTNUTS || did == TOY_CRANBERRIES; }

typedef enum {
    TOY_NEW, TOY_ACTIVE, TOY_TIMEOUT, TOY_PAUSED, TOY_CAPTURED, TOY_RETIRED
} ToyPhase;
typedef enum { TOY_HIDDEN, TOY_VISIBLE, TOY_TAPPED } ToyChase;
typedef struct {
    ToyKitchen kitchen;
    int32_t opened, goal; // Winter opening date and current source start DID
    uint16_t line, reading; // Next story row; active page (may be 771 over suspended line)
    uint16_t owned, placed, built, build_ticks; // One construction at a time
    uint8_t phase, quiet, count; // 2082 servings or 2088 peanut batches
    uint8_t earned, paid, given; // Independent episode rights, wallet and prize receipts

    // Transient. On restore discard old presses and restage any uncaught chase.
    uint64_t revision;
    uint32_t readiness; // Passive pickups change ordinary controls, never the shot.
    int date, gates, target;
    ToyChase chase;
} ToyQuests;

typedef struct {
    FirstDay *day;
    Town *town;
    City *city;
    int today; // Caller has already applied the shared calendar
    int64_t left; // Unscaled ticks to winter cutoff; consumed once by toy_quest_step
    int coins_held, toast_held, apple_held;
    bool covered, priority; // Obscured input; earlier greeting, film or other queued story
} ToyWorld;

bool toy_quests_valid(const ToyQuests *q);
bool toy_prerequisites(const ToyWorld *w);
bool toy_begin(ToyQuests *q, const ToyWorld *w); // Explicit admission or later winter
void toy_interrupt(ToyQuests *q); // Every menu/target change, load or loss of focus
void toy_sync(ToyQuests *q, const ToyWorld *w); // Also on every date/eligibility change
void toy_quest_step(ToyQuests *q, ToyWorld *w, int64_t ticks, bool free_map);

// Capture the whole ticket on press. Supply it unchanged on release or
// confirmation, including asynchronous placement and animation callbacks.
typedef struct { uint64_t revision; uint32_t serial, readiness; } ToyPress;
ToyPress toy_press(ToyQuests *q, const ToyWorld *w);
bool toy_current(ToyQuests *q, const ToyWorld *w, ToyPress press); // Active adventure control
bool toy_property_current(ToyQuests *q, const ToyWorld *w, ToyPress press); // Also paused or retired

// Open/resume one exchange on the free map. Acknowledge exactly the row
// presented; the last acknowledgement admits the objective or next group.
int toy_speak(ToyQuests *q, const ToyWorld *w);
bool toy_ack(ToyQuests *q, const ToyWorld *w, ToyPress press, int row);

// A fresh scripted request, or unit = wish = 0. Start plants via TOY_PURCHASE.
ToyAccess toy_orders(const ToyQuests *q, const ToyWorld *w, int visitor);
bool toy_offer(const ToyQuests *q, const ToyWorld *w, int did); // Can start this batch
ToyResult toy_cook(ToyQuests *q, const ToyWorld *w, ToyPress press, ToyAction action);

// "Finish orders": independent of current panel, season and station access.
// One bit per ToyStation. Ready and stored are overlapping subsets of batches.
// Read the DID and remaining ticks from kitchen.batch[station]. Restore a
// stored TOY_CAFE via TOY_RESTORE for TOY_CAFE_SITE before use.
typedef struct {
    unsigned batches, ready, stored;
    int delivery, recipient; // Retry TOY_SERVE with this pair of DIDs, or both zero.
} ToyPendingOrders;
bool toy_orders_finished(const ToyQuests *q, ToyPendingOrders *pending); // Optional detail

// Controller callback. Use toy_site_confirm (toy_sites.h) for a mapped street;
// this lower layer alone cannot verify ownership or publish a footprint.
typedef enum {
    TOY_PURCHASE, TOY_EXISTING, TOY_IN_STORAGE, TOY_RESTORE, TOY_STORE, TOY_MOVE, TOY_FINISH
} ToyPlacement;
bool toy_site(ToyQuests *q, const ToyWorld *w, ToyPress press, ToyPlacement event, int did);

// The approach callback confirms the actual shot/target: an elf at the
// handoff, the completed dock, or the reachable doll. Only a shoulder hit
// on 3049 starts an escape or capture. A failed approach can be staged again.
// The doll requires finished orders. Passive readiness never changes the target.
typedef enum {
    TOY_APPROACH, TOY_SHOULDER, TOY_PAPER, TOY_FRUITCAKE, TOY_CATCH, TOY_BLOCKED
} ToyMotion;
bool toy_motion(ToyQuests *q, const ToyWorld *w, ToyPress press, ToyMotion event,
                int actor, int target);
bool toy_clue(const ToyQuests *q, ToyMotion clue);

// Retry even outside winter. The award adapter must actually accept a new
// copy before returning true. A full store or missing art leaves the DID owed.
bool toy_settle(ToyQuests *q, FirstDay *day);
int toy_owed_prize(const ToyQuests *q, int episode); // Zero-based episode index
bool toy_claim(ToyQuests *q, int did, bool (*accept)(void *, int), void *context);

#endif
