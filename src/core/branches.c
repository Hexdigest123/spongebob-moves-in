#include "core/city_internal.h"
#include "core/level.h"

#include <stdlib.h>

static const struct { int price, duration, slots, builder; } second[STATION_COUNT] = {
    [GRILL]     = {SECOND_GRILL_PRICE,   SECOND_GRILL_BUILD,   2, GRILL_BUILDER},
    [SHAKE_BAR] = {SECOND_SHAKE_PRICE,   SECOND_SHAKE_BUILD,   2, SHAKE_BUILDER},
    [OVEN]      = {SECOND_OVEN_PRICE,    SECOND_OVEN_BUILD,    3, OVEN_BUILDER},
    [FRUIT]     = {SECOND_FRUIT_PRICE,   SECOND_FRUIT_BUILD,   2, FRUIT_BUILDER},
    [JUICER]    = {SECOND_JUICE_PRICE,   SECOND_JUICE_BUILD,   2, JUICE_BUILDER},
    [FREEZER]   = {SECOND_ICE_PRICE,     SECOND_ICE_BUILD,     1, ICE_BUILDER},
    [FLORIST]   = {SECOND_FLOWER_PRICE,  SECOND_FLOWER_BUILD,  1, FLOWER_BUILDER},
    [PERFUMERY] = {SECOND_PERFUME_PRICE, SECOND_PERFUME_BUILD, 1, PERFUME_BUILDER}
};
_Static_assert(STATION_COUNT <= 32, "One branch site bit per station");
_Static_assert((int)FREEZER_COUNT <= BRANCH_JOB_COUNT, "All purchased freezers need a job slot");
_Static_assert((int)GIFT_SLOTS <= BRANCH_JOB_COUNT, "All purchased gift slots must fit in the branch");

int branch_price(Station station)
{
    return (unsigned)station < STATION_COUNT ? second[station].price : 0;
}

int branch_duration(Station station)
{
    return (unsigned)station < STATION_COUNT ? second[station].duration : 0;
}

int branch_slots(Station station)
{
    return (unsigned)station < STATION_COUNT ? second[station].slots : 0;
}

bool branch_slots_valid(const CityBranch *b)
{
    if (!b || b->slots <= 0 || b->slots > BRANCH_JOB_COUNT) return false;
    if (!b->construction) {
        if (b->station == FREEZER) return b->slots <= FREEZER_COUNT;
        if (b->station == FLORIST || b->station == PERFUMERY) return b->slots <= GIFT_SLOTS;
    }
    return b->slots == branch_slots(b->station);
}

int branch_builder(Station station)
{
    return (unsigned)station < STATION_COUNT ? second[station].builder : 0;
}

Station branch_builder_station(int builder)
{
    if (builder >= -LOT_COUNT && builder <= LOT_COUNT) return STATION_COUNT;
    for (int s = 0; s < STATION_COUNT; ++s)
        if (builder == second[s].builder || builder == -second[s].builder) return s;
    return STATION_COUNT;
}

bool branch_building(const FirstDay *day, Station station)
{
    return day && branch_price(station) && (day->branch_sites & (UINT32_C(1) << station));
}

static void set_site(FirstDay *day, Station station, bool building)
{
    if (building) day->branch_sites |= UINT32_C(1) << station;
    else day->branch_sites &= ~(UINT32_C(1) << station);
}

size_t city_branch_count(const City *city) { return city ? city->branch_count : 0; }

const CityBranch *city_branch(const City *city, size_t index)
{
    return index < city_branch_count(city) ? city->branches+index : NULL;
}

static CityBranch *location(const City *city, CityId id)
{
    if (!city || id < CITY_DYNAMIC) return NULL;
    size_t lo = 0, hi = city->branch_count;
    while (lo < hi) {
        size_t mid = lo+(hi-lo)/2;
        CityBranch *branch = city->branches+mid;
        if (branch->id == id) return branch;
        if (branch->id < id) lo = mid+1;
        else hi = mid;
    }
    return NULL;
}

const CityBranch *city_location(const City *city, CityId id) { return location(city,id); }

const CityBranch *city_second(const City *city, Station station)
{
    for (size_t i = 0; i < city_branch_count(city); ++i) {
        const CityBranch *b = city->branches+i;
        if (b->station == station && b->number == 2) return b;
    }
    return NULL;
}

int city_locations(const City *city, Station station, bool include_sites)
{
    int kind = chain_kind(station);
    if (!city || kind < 0) return 0;
    int count = chain_open(city->story,station);
    if (include_sites && !count) {
        // The original grill is on the map even before the Pineapple opens.
        if (station == GRILL) count = 1;
        else for (int lot = 0; lot < LOT_COUNT; ++lot)
            if (lot_kinds[lot] == kind && day_placed(city->story,lot)) {
                count = 1;
                break;
            }
    }
    for (size_t i = 0; i < city->branch_count; ++i) {
        const CityBranch *b = city->branches+i;
        if (b->station == station && (include_sites || !b->construction)) ++count;
    }
    return count;
}

static int convenience(Job job, int food)
{
    if (job.food == food && !job.ticks) return 2;
    return job.food < 0;
}

const CityBranch *city_suggest_branch(const City *city, int food)
{
    if (!city_branch_count(city) || (unsigned)food >= FOOD_COUNT || orchard_only(food)) return NULL;
    Station s = recipes[food].station;
    if (!branch_price(s)) return NULL;
    const FirstDay *d = city->story;
    const CityBranch *choice = NULL;
    int best = 0, slots = day_slots(d,s);
    for (int i = 0; i < slots; ++i) {
        int score = convenience(d->kitchen.jobs[job_slot(s,i)],food);
        if (score > best) best = score;
    }
    for (size_t i = 0; i < city->branch_count; ++i) {
        const CityBranch *b = city_branch(city,i);
        if (b->station != s || b->construction || b->opening || !branch_slots_valid(b)) continue;
        for (int j = 0; j < b->slots; ++j) {
            int score = convenience(b->jobs[j],food);
            if (score > best) {
                choice = b;
                best = score;
            }
        }
    }
    return choice;
}

static bool eligible(const City *city, Station station)
{
    return branch_price(station) && chain_open(city->story,station) &&
           day_housing_status(city->story) == HOUSING_READY &&
           city_allowance(city_progress(city),station) >= 2;
}

static PlaceResult site(const City *city, const Town *town, Station station, Cell at,
                        int facing, CityId moving, bool indexed)
{
    int kind = chain_kind(station);
    if (kind < 0 || (unsigned)facing > 3 || (facing && !catalog_flippable(kind)) ||
        (facing > 1 && !catalog_rotatable(kind))) return PLACE_INVALID;
    Footprint size = oriented(footprints[kind],facing);
    PlaceResult result = city_dynamic_site(city,town,at,size,moving,indexed);
    if (result != PLACE_OK) return result;
    return city_keeps_house_access(city,town,at,size,moving) ? PLACE_OK : PLACE_OCCUPIED;
}

PlaceResult city_branch_check(const City *city, const Town *town, Station station,
                              Cell at, int facing, CityId moving)
{
    if (!city || !city->attached || !town || !city_cursor_valid(city)) return PLACE_INVALID;
    if (moving) {
        const CityBranch *b = city_location(city,moving);
        if (!b || b->station != station || b->number != 2 || !branch_price(station)) return PLACE_INVALID;
    } else {
        if (!eligible(city,station)) return PLACE_INVALID;
        if (city->next_id == UINT64_MAX || city_locations(city,station,true) != 1) return PLACE_FULL;
    }
    return site(city,town,station,at,facing,moving,false);
}

static void occupy(City *city, const CityBranch *b, CityId id)
{
    int kind = chain_kind(b->station);
    city_occupy(city,(Object){kind,b->at.x,b->at.y},oriented(footprints[kind],b->facing),id);
}

static bool append(City *city, CityBranch b)
{
    if (city->branch_count == city->branch_capacity) {
        if (city->branch_capacity > SIZE_MAX / sizeof(CityBranch) / 2) return false;
        size_t cap = city->branch_capacity ? 2*city->branch_capacity : 1;
        CityBranch *branches = realloc(city->branches,cap*sizeof *branches);
        if (!branches) return false;
        city->branches = branches;
        city->branch_capacity = cap;
    }
    city->branches[city->branch_count++] = b;
    set_site(city->story,b.station,b.construction > 0);
    // Restore all homes first. A shop may fill a gap between pairs.
    if (b.id >= city->next_id) city->next_id = b.id+1;
    city->expanded_save = true;
    occupy(city,&b,b.id);
    return true;
}

CityId city_branch_buy(City *city, const Town *town, Station station, int number, Cell at, int facing)
{
    int price = branch_price(station);
    if (number != 2 || city_branch_check(city,town,station,at,facing,0) != PLACE_OK ||
        city->story->kitchen.coins < price || !city_work_slots(city,city->story)) return 0;
    CityBranch b = {.id=city->next_id, .station=station, .number=number, .at=at, .facing=facing,
                    .construction=branch_duration(station), .slots=branch_slots(station)};
    for (int i = 0; i < BRANCH_JOB_COUNT; ++i) b.jobs[i].food = -1;
    if (!city_branch_jobs_valid(city,&b) || !append(city,b)) return 0;
    city->story->kitchen.coins -= price;
    city_houses_replan(city);
    return b.id;
}

bool city_branch_move(City *city, const Town *town, CityId id, Cell at, int facing)
{
    CityBranch *b = location(city,id);
    if (!b || city_branch_check(city,town,b->station,at,facing,id) != PLACE_OK) return false;
    if (b->at.x == at.x && b->at.y == at.y && b->facing == facing) return true;
    occupy(city,b,0);
    int owner = branch_builder(b->station);
    if (city->story->builder == owner) city->story->builder = -owner;
    b->at = at;
    b->facing = facing;
    occupy(city,b,id);
    city_houses_replan(city);
    return true;
}

bool city_branch_welcome(City *city, CityId id)
{
    CityBranch *b = location(city,id);
    if (!b || !city->attached || b->station != GRILL || b->construction || !b->opening) return false;
    b->opening = false;
    return true;
}

int branch_skip_cost(const CityBranch *b)
{
    return b && b->construction > 0 ? 1+(b->construction-1)/(30*SIM_HZ) : 0;
}

static void open_branch(FirstDay *day, CityBranch *b)
{
    int owner = branch_builder(b->station);
    if (day->builder == owner || day->builder == -owner) day->builder = 0;
    set_site(day,b->station,false);
    b->construction = 0;
    b->opening = b->station == GRILL;
}

bool city_branch_finish(City *city, CityId id, int price)
{
    CityBranch *b = location(city,id);
    if (!b || !city->attached || price <= 0 || price != branch_skip_cost(b) ||
        city->story->jelly < price) return false;
    city->story->jelly -= price;
    open_branch(city->story,b);
    return true;
}

static bool valid(const City *city, const Town *town, const CityBranch *b, CityId last, bool indexed)
{
    return b->id >= CITY_DYNAMIC && b->id > last && b->id != UINT64_MAX &&
           !city_address(city,b->id) && b->number == 2 && eligible(city,b->station) &&
           city_branch_jobs_valid(city,b) &&
           site(city,town,b->station,b->at,b->facing,indexed ? b->id : 0,indexed) == PLACE_OK;
}

bool city_branch_restore(City *city, const Town *town, CityBranch branch)
{
    if (!city || city->attached || !city_cursor_valid(city) || city_second(city,branch.station)) return false;
    CityId last = city->branch_count ? city->branches[city->branch_count-1].id :
                  city->used ? city->records[city->used-1].id : 0;
    return valid(city,town,&branch,last,false) && append(city,branch);
}

bool city_branches_valid(const City *city, const Town *town)
{
    if (!town || !city_cursor_valid(city) || !city->story) return false;
    if (city->branch_count && !city->expanded_save) return false;
    uint32_t seen = 0, building = 0;
    CityId last = city->used ? city->records[city->used-1].id : 0;
    for (size_t i = 0; i < city->branch_count; ++i) {
        const CityBranch *b = city->branches+i;
        if (!valid(city,town,b,last,true)) return false;
        uint32_t bit = UINT32_C(1) << b->station;
        if (seen & bit) return false;
        seen |= bit;
        if (b->construction) building |= bit;
        last = b->id;
    }
    return city->story->branch_sites == building;
}

bool city_branches_step(City *city, int active_ticks, bool fast)
{
    if (!city_branch_count(city) || active_ticks <= 0) return false;
    bool changed = false;
    int ticks = production_ticks(active_ticks,fast);
    WorkQueue queue = {0};
    bool reserved = false;
    for (size_t i = 0; i < city->branch_count; ++i) {
        CityBranch *b = city->branches+i;
        if (!b->construction) {
            changed |= branch_jobs_step(b,active_ticks,fast);
            continue;
        }
        // Reserve earlier jobs using their unmodified starting deadlines.
        if (!reserved) {
            queue = work_after_clearing(city->story);
            for (size_t j = 0; j < city->home_count; ++j)
                if (city->homes[j].construction) work_reserve(&queue,city->homes[j].construction);
            reserved = true;
        }
        int speed = city->story->builder == branch_builder(b->station) ? 2 : 1;
        int available = ticks-work_reserve(&queue,(b->construction+speed-1)/speed);
        if (available <= 0) continue;
        if (available < (b->construction+speed-1)/speed) b->construction -= available*speed;
        else {
            open_branch(city->story,b);
            changed = true;
        }
    }
    return changed;
}
