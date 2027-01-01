#ifndef TOWN_CITY_INTERNAL_H
#define TOWN_CITY_INTERNAL_H

#include "core/city.h"
#include "core/boardwalk.h"
#include "core/housing.h"
#include "core/branches.h"
#include "core/counter.h"
#include "core/save_file.h"
#include "core/pennants.h"
#include "core/festival.h"

enum {
    CITY_CELLS = DAY_EDGE*DAY_EDGE,
    CITY_ROAD = 1, CITY_CLEAR_0 = 2, CITY_CLEAR_1 = 4,
    CITY_DYNAMIC = 4096
};
// Fixed addresses for everything the Story image keeps. They don't depend on
// the order in which the legacy view packs its objects: an empty lot, an extra
// home or a stored decoration can't renumber what follows it. Counters save the
// first two ranges, so those never move. The rest is live only.
enum {
    OPENING_ID = 1, LOT_ID = 256, PLOT_ID = LOT_ID+LOT_COUNT, TREE_ID = PLOT_ID+EXTRA_PLOTS,
    LIGHT_ID = TREE_ID+TREE_LIMIT, JOB_ID = LIGHT_ID+LIGHT_LIMIT,
    PRIZE_ID = 3840 // Reserve the last 256 addresses before dynamic records.
};

typedef struct {
    Cell at;
    uint8_t planks; // CITY_ROAD on a boardwalk section, else zero.
    uint8_t edits[CITY_CELLS];
    uint8_t roots[CITY_CELLS]; // Generated kind + 1; independent of the mutable clear bits.
    CityId occupant[CITY_CELLS]; // Rebuilt from placements, never serialized.
} CityParcel;

struct City {
    FirstDay *story;
    bool attached; // A running Story borrows Game.day. Standalone cities own this allocation.
    bool expanded_save; // A live extended slot must never be downgraded.
    bool signed_save; // BBC3 once the saved layout crosses the original boundary.
    uint32_t slot_hash; // Checksum of the last successfully read or written slot.
    bool has_slot_hash; // Live City file.
    bool has_story_hash; // Plain Story file, including before the first City write.
    bool slot_conflict; // Last replacement refused because the slot changed.
    SaveLockResult slot_lock; // Distinguish another writer from a lock file error.
    uint64_t seed;
    uint32_t generation;
    CityId next_id;
    CityParcel *parcels;
    size_t count, capacity;
    size_t *lookup; // open-addressed parcel index + 1, two slots per capacity
    int boardwalk; // Parcel column of the strip. Saved once a section is owned.
    unsigned sections; // Owned sections, as in Boardwalk.
    CityRecord *records; // ID order, compacted after removals
    size_t used, reserved;
    Cell *paving; // Coordinates toggled by live road strokes, never serialized.
    size_t painted, paving_capacity;
    CityHome *homes; // In permanent ID order. Independent of the compact Story slots.
    size_t home_count, home_capacity;
    CityBranch *branches;
    size_t branch_count, branch_capacity;
    CounterPortion counters[COUNTER_SHOPS][COUNTER_SIZE];
    int counter_retry; // Live ticks to next match. BBCR saves it for unclaimed portions.
    bool counter_resume; // Unfinished route comparisons on this layout.
    CityPennant *pennants;
    size_t pennant_count, pennant_capacity;
    Festival festival;
};

bool festival_valid(const City *city);
uint64_t civilian_menu(const City *city, size_t excluded[FOOD_COUNT]);
void festival_delivered(Festival *round, FestivalMeal meal);

// Only an earned festival prize can append a stored length.
CityId city_pennant_award(City *city);
bool city_pennant_restore(City *city, const Town *town, CityPennant pennant);
bool city_pennants_valid(const City *city, const Town *town);

// Replay already paid purchases without debiting the wallet a second time.
// Older versions sold sand anywhere. Until the town owns a section, sand on
// the strip moves it east; from then on the strip refuses sand.
bool city_extend(City *city, Cell parcel);
bool city_extend_section(City *city, Cell parcel);
CityGround boardwalk_ground(const City *city, Cell parcel); // city_ground by parcel.
int boardwalk_debris(int section, int x, int y); // Section from 1. Kind at a cell of its parcel, or -1.
bool city_connected(const City *city);
// Live traversal cost: blocked 0, paved or planks 1, sand 3.
int city_step_cost(const City *city, Cell cell);
// Zero-initialize for one route search. A purchase can move the parcels.
enum { CITY_STEP_SIDE = 16 };
typedef struct { const CityParcel *parcels[CITY_STEP_SIDE][CITY_STEP_SIDE]; } CitySteps;
int city_route_step(const City *city, Cell cell, CitySteps *steps);
bool city_cursor_valid(const City *city);
PlaceResult city_dynamic_site(const City *city, const Town *town, Cell at, Footprint size,
                              CityId id, bool indexed);
void city_occupy(City *city, Object o, Footprint size, CityId id);
void city_house_occupy(City *city, Cell at, CityId id);
// Story objects the parcel index doesn't fully cover, such as a compact school
// with its future course. All others already refuse a house or shop there.
// Only valid while this particular Story layout is unchanged.
typedef struct {
    const Town *town;
    int count;
    uint16_t open[MAX_OBJECTS];
} CityLayout;
CityLayout city_layout(const City *city, const Town *town);
PlaceResult city_dynamic_site_in(const City *city, const CityLayout *layout, Cell at, Footprint size,
                                 CityId id, bool indexed);
bool city_house_restore_in(City *city, const CityLayout *layout, CityHome home);
bool city_house_restore(City *city, const Town *town, CityHome home);
bool city_houses_valid(const City *city, const Town *town);
// Leaves the shared kelp to city_branches_valid, which has to follow the last one.
bool city_branch_restore_in(City *city, const CityLayout *layout, CityProgress progress, CityBranch branch);
bool city_branch_state_valid(const City *city, const CityBranch *branch); // All but the shared kelp.
bool city_kelp_valid(const City *city, const CityBranch *extra); // Counts a shop outside the list too.
bool counter_claims(const CounterPortion *portion, const CityHome *home); // Kept for this wish?
void counter_release(City *city, CityId fish);
bool counter_serve(City *city, CounterPortion *portion, Payout *paid);
bool counter_step(City *city);
void counter_replan(City *city);
// Import records in increasing ID order, preserving gaps after removals.
bool city_restore(City *city, CityRecord record);

#endif
