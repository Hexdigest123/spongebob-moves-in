#ifndef TOWN_TOY_KITCHEN_H
#define TOWN_TOY_KITCHEN_H

#include "core/city.h"

// HEX-791. The story passes source DIDs here, never Food, Kind or Resident indices.
enum {
    TOY_SALT = 9008, TOY_CHEER = 9100, TOY_SNICKERDOODLES = 9101,
    TOY_ROASTED = 9102, TOY_BRITTLE = 9103, TOY_CINNAMON = 9108, TOY_PEANUTS = 9115,
    TOY_CHESTNUTS = 10010, TOY_CRANBERRIES = 10011,
    TOY_KRABS = 3005, TOY_STAN = 3044, TOY_FRAN = 3045,
    TOY_PRODUCTS = 31, TOY_DISCOVERIES = 11, TOY_ALL = (1 << TOY_DISCOVERIES)-1
};
typedef enum {
    TOY_APARTMENTS, TOY_CAFE, TOY_SEED, TOY_BAKERY, TOY_GRILL, TOY_JUICE,
    TOY_TREE, TOY_BUSH, TOY_STATIONS
} ToyStation;

typedef struct { int did, amount; } ToyInput;
typedef struct {
    int did;
    const char *name;
    ToyStation station;
    int source, level, seconds; // Original building DID, minimum and time before adaptation
    int price, xp, coins;       // Batch cost (planting for fruit), pickup XP, base wish coins
    ToyInput needs[6];          // Toast 92 and Apple 10001 are the only town inputs
} ToyRecipe;
extern const ToyRecipe toy_recipes[TOY_PRODUCTS];
const ToyRecipe *toy_recipe(int did);
int toy_ticks(int did); // Real ticks. All batches yield one except the two harvests.

typedef struct { uint16_t did, ticks; } ToyBatch; // Zero DID is idle. Zero ticks with DID is ready.
typedef struct {
    uint32_t random, serial;
    ToyBatch batch[TOY_STATIONS];
    uint16_t learned; // Table 103 order: 9104, 9105, 9119–9127
    uint16_t owed_dish, owed_unit, owed_recipe;
    uint8_t owed_bonus; // Outcome 1–5 from the recipient's table (104 or 1)
    uint8_t stock[TOY_PRODUCTS], fruit[2]; // Recipe order; next tree and bush yields
    uint8_t misses, wave, irritable; // Wave 1 = 2084, 2 = 2086. Bits: 3045, 46, 47, 48, 50.
} ToyKitchen; // Zero-initialize once. Keep across winters, including unpaid deliveries.

int toy_stock(const ToyKitchen *k, int did);
bool toy_learned(const ToyKitchen *k, int did);
bool toy_irritable(const ToyKitchen *k, int unit);
// Check retained snapshots before resuming. Each non-plant batch needs
// room for one more in its stack, even when ready or temporarily closed.
bool toy_valid(const ToyKitchen *k);

// Refresh from the story before input. No calendar or story activation here.
typedef struct {
    int64_t left; // Remaining real winter ticks, zero outside this adventure
    bool open[TOY_STATIONS]; // Available AND authorized, including legal placement for a new plant
    bool lesson; // After 2088's peanuts, keep the café's Treat Shop menu available through repeats
    const City *city; // Live City if attached; permits checking diners, counters and refund room
    int coins_held, toast_held, apple_held; // Additional promises beyond town wishes and counters
    int unit, wish; // Current holiday recipient and requested DID. Zero unit disables service.
    int cheer_quest; // 2084 or 2086 only while that handoff is authorized
} ToyAccess;

// Pass each elapsed interval once, unscaled at both speeds. Decrements left,
// clipping work at expiry. Returns true if any batch became ready.
bool toy_step(ToyKitchen *k, ToyAccess *access, int64_t elapsed);
bool toy_can_start(const ToyKitchen *k, const FirstDay *day, const ToyAccess *access, int did);

typedef enum { TOY_START, TOY_CANCEL, TOY_COLLECT, TOY_HANDOFF, TOY_SERVE } ToyVerb;
typedef struct {
    ToyVerb verb;
    int did, unit; // Unit only on service or the first 2084 handoff; 2086 affects all five.
    uint32_t serial; // Capture k->serial at press, including on a second identical order
} ToyAction;
typedef struct {
    enum { TOY_REFUSED, TOY_OWED, TOY_DONE } status;
    int count, learned; // Collected/served quantity and any newly discovered DID
    Payout paid; // Excludes automatic level rewards
} ToyResult;

// The only transaction boundary. Submit on confirmation; use only DONE actions
// as story evidence. START for fruit buys the plant once. CANCEL refunds an
// unfinished kitchen batch in full or leaves it running. HANDOFF sets the mood
// once per quest. On OWED retain the same holiday order and retry SERVE with
// the current serial; the portion, mood and progress wait for the full payout.
ToyResult toy_act(ToyKitchen *k, FirstDay *day, const ToyAccess *access, ToyAction action);

#endif
