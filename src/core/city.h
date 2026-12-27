#ifndef TOWN_CITY_H
#define TOWN_CITY_H

#include "core/day.h"
#include <stddef.h>

// Headless expansion model. The fixed-size Story and Sandbox structs stay
// copyable. City owns the extra storage and is never copied by value.
typedef struct City City;
typedef uint64_t CityId;  // 0 is invalid. IDs belong to one town.

typedef enum { CITY_STORED, CITY_PLACED } CityPlacement;
typedef struct {
    Object object;
    int facing;
    CityPlacement placement;
    int construction, boost;
} CityBuilding;

typedef struct {
    CityId home;
    int food, wait, served;
} CityNeighbor;

typedef struct {
    CityId kitchen;
    int slot; // local to this address
    Job job;  // zero remaining ticks = pickup waiting
} CityOrder;

typedef enum { CITY_BUILDING = 1, CITY_NEIGHBOR, CITY_ORDER } CityType;
typedef struct {
    CityId id;
    CityType type;
    union {
        CityBuilding building;
        CityNeighbor neighbor;
        CityOrder order;
    };
} CityRecord;

// The seed is supplied only for a new city or a legacy import. Neither
// migrating nor previewing land consumes any Story random stream.
City *city_import(const FirstDay *story, uint64_t seed);
// Transfer the loaded Story into its live session. The caller owns *day
// and keeps it alive until city_free. The review tool never attaches.
bool city_attach(City *city, FirstDay *day);
bool city_slot_load(City **out, const char *path, uint64_t legacy_seed);
// Saving a copy can create a new file. Live autosaves use update so
// another window's deletion is never undone.
bool city_slot_save(City *city, const char *path);
bool city_slot_update(City *city, const char *path);
bool city_slot_delete(const char *path, uint64_t revision);
// A busy writer may release the slot without changing it. A conflict means
// the committed version differs from the one this session can replace.
bool city_slot_busy(const City *city);
bool city_slot_lock_error(const City *city);
bool city_slot_conflict(const City *city);
bool city_slot_summary(FirstDay *day, const char *path);
void city_free(City *city);
const FirstDay *city_story(const City *city);
uint64_t city_seed(const City *city);
uint32_t city_generation(const City *city);
size_t city_purchases(const City *city);
// Includes the four starting parcels. Origins are in world cells.
size_t city_parcel_count(const City *city);
bool city_parcel_origin(const City *city, size_t index, Cell *origin);
Cell city_parcel(Cell world);
bool city_owned(const City *city, Cell world);
Cell city_nearest_parcel(const City *city, Cell world);
CityId city_at(const City *city, Cell world);
bool city_paved(const City *city, Cell world); // Asphalt only, see city_ground for planks.
bool city_cleared(const City *city, Cell world, int part);
bool city_obstacle(const City *city, Cell world);
int city_root_kind(const City *city, Cell world); // -1 when no generated root remains.
int city_base_kind(const City *city, Cell world); // The same before any clearing.

// day_town reconstructs the fixed Story slots. Check their footprints against
// the purchased land and edits before publishing a new layout or saving it.
PlaceResult city_check_story(const City *city, const Town *town, Object object, int moving, int facing);
bool city_validate_layout(const City *city, const Town *town);
bool city_sync_story(City *city, const Town *town);
void city_sync_roads(City *city, const Town *town);

typedef struct {
    Cell parcel;
    size_t purchased;
    int cost, next_cost;
    int balance; // Negative means short by that many coins.
    bool first_bonus;
    int section; // Boardwalk section 1 to 6 from the north, or 0 for sand.
} CityQuote;

int city_price(size_t purchased);
// Sand and boardwalk sections alike. city_land_status explains a refusal.
bool city_quote(const City *city, Cell parcel, CityQuote *out);
bool city_purchase(City *city, CityQuote quote);

// Structural operations for the migration example. Original parcels and
// their records remain read-only. No population or branch unlocks here.
bool city_pave(City *city, Cell world, bool paved);
// The editor stores a mark alongside each legacy paving snapshot. Undoing
// a mixed stroke restores only its road bits in the two regions.
size_t city_road_mark(const City *city);
bool city_paint_road(City *city, Cell world, bool paved);
void city_forget_roads(City *city, size_t count);
bool city_undo_roads(City *city, size_t mark);
bool city_clear(City *city, Cell world, int part);
bool city_can_place(const City *city, CityBuilding building, CityId moving);
CityId city_add(City *city, CityRecord record);
bool city_get(const City *city, CityId id, CityRecord *out);
bool city_move(City *city, CityId id, Cell to, int facing);
bool city_remove(City *city, CityId id);

// city_load accepts original Story files and the extended format. Only
// replace *out (initially NULL or an owned City) after full validation.
bool city_load(City **out, const char *path, uint64_t legacy_seed);
bool city_save(City *city, const char *path);

#endif
