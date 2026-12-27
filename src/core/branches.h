#ifndef TOWN_BRANCHES_H
#define TOWN_BRANCHES_H

#include "core/expansion.h"

enum {
    BRANCH_JOB_COUNT = 7,
    SECOND_GRILL_PRICE = 5000, SECOND_GRILL_BUILD = 120*SIM_HZ,
    SECOND_SHAKE_PRICE = 2500, SECOND_SHAKE_BUILD = 300*SIM_HZ,
    SECOND_OVEN_PRICE = 2000, SECOND_OVEN_BUILD = 60*SIM_HZ,
    SECOND_FRUIT_PRICE = 2500, SECOND_FRUIT_BUILD = 120*SIM_HZ,
    SECOND_JUICE_PRICE = 3000, SECOND_JUICE_BUILD = 300*SIM_HZ,
    SECOND_ICE_PRICE = 6500, SECOND_ICE_BUILD = 300*SIM_HZ,
    SECOND_FLOWER_PRICE = 7000, SECOND_FLOWER_BUILD = 300*SIM_HZ,
    SECOND_PERFUME_PRICE = 10000, SECOND_PERFUME_BUILD = 300*SIM_HZ
};
typedef struct {
    CityId id;
    Station station;
    int number;
    Cell at;
    int facing, construction, boost, slots;
    bool opening;
    Job jobs[BRANCH_JOB_COUNT];
} CityBranch;

// Each extra location has the same price, duration (production ticks) and starting slots.
// Unsupported stations return zero.
int branch_price(Station station);
int branch_duration(Station station);
int branch_slots(Station station); // Starting capacity. Use CityBranch.slots after purchase.
bool branch_slots_valid(const CityBranch *branch);
int branch_builder(Station station); // Target for location 2.
int branch_target(Station station, int number); // Positive, or zero for an invalid address.
// Invalid addresses produce an empty mask, test false and leave the set unchanged.
BranchSites branch_site_bit(Station station, int number);
bool branch_site_has(BranchSites sites, Station station, int number);
void branch_site_set(BranchSites *sites, Station station, int number, bool active);
bool branch_building(const FirstDay *day, Station station); // Any site in the chain.
// Walking and hammering identify the same address. Other assignments return STATION_COUNT and 0.
Station branch_builder_station(int builder);
int branch_builder_number(int builder);
size_t city_branch_count(const City *city);
const CityBranch *city_branch(const City *city, size_t index);
const CityBranch *city_location(const City *city, CityId id);
const CityBranch *city_numbered(const City *city, Station station, int number); // Extras only.
const CityBranch *city_second(const City *city, Station station);
int city_locations(const City *city, Station station, bool include_sites);
// Prefer a waiting pickup, then a free slot. Ties stay at the original.
const CityBranch *city_suggest_branch(const City *city, int food);
PlaceResult city_branch_check(const City *city, const Town *town, Station station, Cell at, int facing, CityId moving);
CityId city_branch_buy(City *city, const Town *town, Station station, int number, Cell at, int facing);
bool city_branch_move(City *city, const Town *town, CityId id, Cell at, int facing);
bool city_branch_welcome(City *city, CityId id);
int branch_skip_cost(const CityBranch *b);
bool city_branch_finish(City *city, CityId id, int price);
bool city_branch_restore(City *city, const Town *town, CityBranch branch);
bool city_branches_valid(const City *city, const Town *town);
bool city_branches_step(City *city, int active_ticks, bool fast);

// Production at a branch uses local ordinals, beginning at zero.
int city_slots(const City *city, const FirstDay *day, Station station);
int city_stock_limit(const City *city, const FirstDay *day, int food);
bool city_harvest_tree(const City *city, FirstDay *day, int slot);
bool city_batch_fits(const City *city, const FirstDay *day, int food);
bool city_original_collect(City *city, FirstDay *day, int slot);
bool city_original_discard(City *city, FirstDay *day, int slot, int food);
bool city_upgrade(City *city, FirstDay *day, Station station);
// Confirm against the local slot count shown when the player opened the offer.
bool branch_add_freezer(City *city, CityId id, int expected_slots);
bool branch_add_gift_slot(City *city, CityId id, Station station, int expected_slots);
bool branch_can_start(const City *city, CityId id, int slot, int food);
bool branch_start(City *city, CityId id, int slot, int food);
bool branch_collect(City *city, CityId id, int slot);
bool branch_discard(City *city, CityId id, int slot, int food);
bool branch_boost(City *city, CityId id, int minutes);
bool branch_jobs_valid(const FirstDay *day, const CityBranch *branch);
// NULL city and candidate check the Story kitchen alone.
bool kelp_supply_valid(const FirstDay *day, const City *city, const CityBranch *candidate);
// Includes ingredients committed at other addresses, also during restore.
bool city_branch_jobs_valid(const City *city, const CityBranch *branch);
bool branch_jobs_step(CityBranch *branch, int active_ticks, bool fast);

#endif
