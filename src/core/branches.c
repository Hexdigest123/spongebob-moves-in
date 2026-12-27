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
enum { LAST_TARGET = GRILL_BUILDER + BRANCH_SITE_COUNT - 1 };
_Static_assert(BRANCH_STRIDE == 8, "Preserve the eight original builder targets");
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

int branch_target(Station station, int number)
{
    int base = branch_builder(station);
    if (!base || number < 2 || number > BRANCH_LIMIT) return 0;
    return base+(number-2)*BRANCH_STRIDE;
}

int branch_builder_number(int builder)
{
    // Reject out-of-range values before taking the magnitude (including INT_MIN).
    if (builder < -LAST_TARGET || builder > LAST_TARGET || abs(builder) < GRILL_BUILDER) return 0;
    return 2+(abs(builder)-GRILL_BUILDER)/BRANCH_STRIDE;
}

Station branch_builder_station(int builder)
{
    int number = branch_builder_number(builder);
    if (!number) return STATION_COUNT;
    int base = abs(builder)-(number-2)*BRANCH_STRIDE;
    for (int s = 0; s < STATION_COUNT; ++s)
        if (second[s].builder == base) return s;
    return STATION_COUNT;
}

bool branch_site_has(BranchSites sites, Station station, int number)
{
    int bit = branch_target(station,number)-GRILL_BUILDER;
    return bit >= 0 && ((sites.words[bit/32] >> (bit%32)) & 1u);
}

void branch_site_set(BranchSites *sites, Station station, int number, bool active)
{
    int bit = branch_target(station,number)-GRILL_BUILDER;
    if (bit < 0) return;
    uint32_t mask = UINT32_C(1) << (bit%32);
    if (active) sites->words[bit/32] |= mask;
    else sites->words[bit/32] &= ~mask;
}

BranchSites branch_site_bit(Station station, int number)
{
    BranchSites sites = {0};
    branch_site_set(&sites,station,number,true);
    return sites;
}

bool branch_building(const FirstDay *day, Station station)
{
    if (!day) return false;
    for (int number = 2; number <= BRANCH_LIMIT; ++number)
        if (branch_site_has(day->branch_sites,station,number)) return true;
    return false;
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

const CityBranch *city_numbered(const City *city, Station station, int number)
{
    if (!branch_target(station,number)) return NULL;
    for (size_t i = 0; i < city_branch_count(city); ++i) {
        const CityBranch *b = city->branches+i;
        if (b->station == station && b->number == number) return b;
    }
    return NULL;
}

const CityBranch *city_second(const City *city, Station station)
{
    return city_numbered(city,station,2);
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

static bool earned(const City *city, CityProgress progress, Station station, int number)
{
    return branch_target(station,number) && chain_open(city->story,station) &&
           day_housing_status(city->story) == HOUSING_READY &&
           city_allowance(progress,station) >= (uint64_t)number;
}

static bool eligible(const City *city, Station station, int number)
{
    return earned(city,city_progress(city),station,number);
}

static bool facing_fits(int kind, int facing)
{
    return kind >= 0 && (unsigned)facing <= 3 && (!facing || catalog_flippable(kind)) &&
           (facing <= 1 || catalog_rotatable(kind));
}

PlaceResult city_branch_check(const City *city, const Town *town, Station station,
                              Cell at, int facing, CityId moving)
{
    if (!city || !city->attached || !town || !city_cursor_valid(city)) return PLACE_INVALID;
    if (moving) {
        const CityBranch *b = city_location(city,moving);
        if (!b || b->station != station || !eligible(city,station,b->number) ||
            !city_branch_jobs_valid(city,b)) return PLACE_INVALID;
    } else {
        // A paid site reserves its number immediately, even while the workers are there.
        int number = city_locations(city,station,true)+1;
        if (city->next_id == UINT64_MAX || number > BRANCH_LIMIT) return PLACE_FULL;
        if (!eligible(city,station,number) || city_numbered(city,station,number)) return PLACE_INVALID;
    }
    int kind = chain_kind(station);
    if (!facing_fits(kind,facing)) return PLACE_INVALID;
    Footprint size = oriented(footprints[kind],facing);
    PlaceResult result = city_dynamic_site(city,town,at,size,moving,false);
    if (result != PLACE_OK) return result;
    return city_keeps_house_access(city,town,at,size,moving) ? PLACE_OK : PLACE_OCCUPIED;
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
    branch_site_set(&city->story->branch_sites,b.station,b.number,b.construction != 0);
    // Restore all homes first. A shop may fill a gap between pairs.
    if (b.id >= city->next_id) city->next_id = b.id+1;
    city->expanded_save = true;
    occupy(city,&b,b.id);
    return true;
}

CityId city_branch_buy(City *city, const Town *town, Station station, int number, Cell at, int facing)
{
    int price = branch_price(station);
    if (!branch_target(station,number) || city_branch_check(city,town,station,at,facing,0) != PLACE_OK ||
        number != city_locations(city,station,true)+1 ||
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
    int owner = branch_target(b->station,b->number);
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
    if (!b || !city->attached || b->station != GRILL || b->number != 2 || b->construction || !b->opening)
        return false;
    b->opening = false;
    return true;
}

int branch_skip_cost(const CityBranch *b)
{
    return b && b->construction > 0 ? 1+(b->construction-1)/(30*SIM_HZ) : 0;
}

static void open_branch(FirstDay *day, CityBranch *b)
{
    int owner = branch_target(b->station,b->number);
    if (day->builder == owner || day->builder == -owner) day->builder = 0;
    branch_site_set(&day->branch_sites,b->station,b->number,false);
    b->construction = 0;
    b->opening = b->station == GRILL && b->number == 2;
}

bool city_branch_finish(City *city, CityId id, int price)
{
    CityBranch *b = location(city,id);
    if (!b || !city->attached || !branch_site_has(city->story->branch_sites,b->station,b->number) ||
        !city_branch_jobs_valid(city,b) || price <= 0 || price != branch_skip_cost(b) ||
        city->story->jelly < price) return false;
    city->story->jelly -= price;
    open_branch(city->story,b);
    return true;
}

static bool valid(const City *city, const CityLayout *layout, CityProgress progress,
                  const CityBranch *b, CityId last, bool indexed)
{
    int kind = chain_kind(b->station);
    if (b->id < CITY_DYNAMIC || b->id <= last || b->id == UINT64_MAX ||
        city_address(city,b->id) || city_pennant_by_id(city,b->id) ||
        !earned(city,progress,b->station,b->number) || !city_branch_state_valid(city,b) ||
        !facing_fits(kind,b->facing)) return false;
    Footprint size = oriented(footprints[kind],b->facing);
    CityId id = indexed ? b->id : 0;
    return city_dynamic_site_in(city,layout,b->at,size,id,indexed) == PLACE_OK &&
           city_keeps_house_access(city,layout->town,b->at,size,id);
}

bool city_branch_restore_in(City *city, const CityLayout *layout, CityProgress progress, CityBranch branch)
{
    if (!city || city->attached || !city_cursor_valid(city)) return false;
    CityId last = city->branch_count ? city->branches[city->branch_count-1].id :
                  city->used ? city->records[city->used-1].id : 0;
    return valid(city,layout,progress,&branch,last,false) && append(city,branch);
}

bool city_branch_restore(City *city, const Town *town, CityBranch branch)
{
    if (!city_kelp_valid(city,&branch)) return false;
    CityLayout layout = city_layout(city,town);
    return city_branch_restore_in(city,&layout,city_progress(city),branch);
}

bool city_branches_valid(const City *city, const Town *town)
{
    if (!town || !city_cursor_valid(city) || !city->story) return false;
    if (city->branch_count && !city->expanded_save) return false;
    BranchSites building = {0};
    if (!city->branch_count) return branch_sites_equal(city->story->branch_sites,building);
    if (!city_kelp_valid(city,NULL)) return false;
    CityLayout layout = city_layout(city,town);
    CityProgress progress = city_progress(city);
    CityId last = city->used ? city->records[city->used-1].id : 0;
    for (size_t i = 0; i < city->branch_count; ++i) {
        const CityBranch *b = city->branches+i;
        if (!valid(city,&layout,progress,b,last,true)) return false;
        if (b->construction) branch_site_set(&building,b->station,b->number,true);
        last = b->id;
    }
    return branch_sites_equal(city->story->branch_sites,building);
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
        int speed = city->story->builder == branch_target(b->station,b->number) ? 2 : 1;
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
