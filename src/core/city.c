#include "core/city_internal.h"
#include "core/level.h"
#include "core/prizes.h"
#include "core/scenery.h"
#include "core/terrain.h"
#include "core/toy_sites.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

// These ranges are independent of the order in which the legacy view packs
// its objects. An empty lot, an extra home or a stored decoration can't
// renumber the buildings, orders, trees and lights that follow it.
// City files name shops by these numbers, so a range never moves once it's in
// use. No file names a prize yet, but its range must not follow PRIZE_LIMIT either.
enum {
    OPENING_ID = 1, LOT_ID = 256, PLOT_ID = 512, TREE_ID = 768,
    LIGHT_ID = 1024, SEASON_ID = LIGHT_ID+LIGHT_LIMIT, FORT_ID = 1049,
    MORE_TREES_ID = 1056, JOB_ID = 1280, PRIZE_ID = 3840,
    FIRST_TREES = LIGHT_ID-TREE_ID,
    STORY_RECORDS = MAX_OBJECTS+JOB_COUNT
};
_Static_assert(OPENING_ID+DAY_OPENING <= LOT_ID && LOT_ID+LOT_COUNT <= PLOT_ID &&
               PLOT_ID+EXTRA_PLOTS <= TREE_ID && SEASON_ID < FORT_ID && FORT_ID < MORE_TREES_ID &&
               MORE_TREES_ID+TREE_LIMIT-FIRST_TREES <= TOY_CITY_FIRST &&
               TOY_CITY_FIRST+TOY_SITES <= JOB_ID && JOB_ID+JOB_COUNT <= PRIZE_ID &&
               PRIZE_ID+PRIZE_LIMIT <= CITY_DYNAMIC,
               "Review reserved Story IDs before extending a category");
_Static_assert(DAY_EDGE == 9 && TOWN_SIZE == 4*DAY_EDGE, "Story parcel migration");

static int parcel_axis(int v)
{
    // Shift by whole parcels so unsigned division rounds down even at INT_MIN.
    const int64_t bias = 1 - INT_MIN/DAY_EDGE;
    uint64_t shifted = (uint64_t)(v + bias*DAY_EDGE);
    return (int)((int64_t)(shifted/DAY_EDGE) - bias);
}

Cell city_parcel(Cell world)
{
    return (Cell){parcel_axis(world.x),parcel_axis(world.y)};
}

static int local_cell(Cell c)
{
    int x = c.x%DAY_EDGE, y = c.y%DAY_EDGE;
    return (y < 0 ? y+DAY_EDGE : y)*DAY_EDGE + (x < 0 ? x+DAY_EDGE : x);
}

static bool fits_axis(int parcel)
{
    int64_t lo = (int64_t)parcel*DAY_EDGE;
    return lo >= INT_MIN && lo + DAY_EDGE-1 <= INT_MAX;
}

// Only owned parcels have storage. Keep purchase order for replay, and index
// coordinates separately so even distant cells cost one directory lookup.
static size_t bucket(const City *city, Cell at)
{
    size_t mask = 2*city->capacity-1;
    size_t i = cell_hash(at.x,at.y) & mask;
    while (city->lookup[i]) {
        Cell p = city->parcels[city->lookup[i]-1].at;
        if (p.x == at.x && p.y == at.y) break;
        i = (i+1) & mask;
    }
    return i;
}

static CityParcel *parcel_at(const City *city, Cell at)
{
    if (!city || !city->count) return NULL;
    size_t index = city->lookup[bucket(city,at)];
    return index ? &city->parcels[index-1] : NULL;
}

// Catalog kind before the player's edits, or -1. Fails only for terrain from
// an unknown generator. The strip's own parcels never carry wild plants.
static bool base_kind(const City *city, CityGround ground, Cell world, int *kind)
{
    *kind = -1;
    if (ground == GROUND_WATER) return true;
    if (ground != GROUND_SAND) {
        int i = local_cell(world);
        *kind = boardwalk_debris(boardwalk_section(city,city_parcel(world)),i%DAY_EDGE,i/DAY_EDGE);
        return true;
    }
    TerrainSample sample;
    if (!terrain_sample(city->seed,city->generation,world,&sample)) return false;
    *kind = terrain_plant(sample);
    return true;
}

static bool free_column(const City *city, int column)
{
    for (int y = BOARDWALK_TOP-1; y <= BOARDWALK_TOP+BOARDWALK_SECTIONS; ++y)
        if (parcel_at(city,(Cell){column,y}) || parcel_at(city,(Cell){column+1,y})) return false;
    return true;
}

static bool append_parcel(City *city, Cell at, bool planks)
{
    if (city->count == city->capacity) {
        if (city->capacity > SIZE_MAX / sizeof(CityParcel) / 2) return false;
        size_t cap = city->capacity ? 2*city->capacity : 16;
        size_t *lookup = calloc(2*cap,sizeof *lookup);
        if (!lookup) return false;
        CityParcel *parcels = realloc(city->parcels,cap*sizeof *parcels);
        if (!parcels) {
            free(lookup);
            return false;
        }
        free(city->lookup);
        city->parcels = parcels;
        city->lookup = lookup;
        city->capacity = cap;
        for (size_t i = 0; i < city->count; ++i)
            lookup[bucket(city,parcels[i].at)] = i+1;
    }
    size_t pos = bucket(city,at);
    CityParcel *p = city->parcels+city->count;
    *p = (CityParcel){.at=at,.planks=planks ? CITY_ROAD : 0};
    // Keep only bought terrain in the traversal index. Search, placement,
    // and movement all consult the same edits when a root is removed.
    _Static_assert(KIND_COUNT <= UINT8_MAX, "Increase parcel root kind storage");
    if ((unsigned)at.x >= 4 || (unsigned)at.y >= 4) {
        for (int i = 0; i < CITY_CELLS; ++i) {
            Cell c = {at.x*DAY_EDGE+i%DAY_EDGE,at.y*DAY_EDGE+i/DAY_EDGE};
            int kind;
            if (!base_kind(city,planks ? GROUND_PLANKS : GROUND_SAND,c,&kind)) return false;
            p->roots[i] = (uint8_t)(kind+1);
        }
    }
    city->lookup[pos] = ++city->count;
    if (planks) city->sections |= 1u << (boardwalk_section(city,at)-1);
    else if (boardwalk_ground(city,at) != GROUND_SAND) {
        // An older version sold this sand. Land is never given back, so the
        // columns already passed stay taken and the search can continue.
        while (!free_column(city,city->boardwalk)) ++city->boardwalk;
    }
    return true;
}

static bool adjacent(const City *city, Cell p)
{
    if (!city || !fits_axis(p.x) || !fits_axis(p.y) || parcel_at(city,p)) return false;
    return parcel_at(city,(Cell){p.x-1,p.y}) || parcel_at(city,(Cell){p.x+1,p.y}) ||
           parcel_at(city,(Cell){p.x,p.y-1}) || parcel_at(city,(Cell){p.x,p.y+1});
}

bool city_extend(City *city, Cell p)
{
    return adjacent(city,p) && (!city->sections || boardwalk_ground(city,p) == GROUND_SAND) &&
           append_parcel(city,p,false);
}

bool city_extend_section(City *city, Cell p)
{
    return adjacent(city,p) && boardwalk_section(city,p) && append_parcel(city,p,true);
}

// An original corner can be purchased from an outer parcel. Its bit is
// restored before the outer records, so verify the whole connected component
// after replaying purchases rather than requiring the old mask alone to join.
bool city_connected(const City *city)
{
    if (!city || !city->count) return false;
    const CityParcel *start = parcel_at(city,(Cell){1,1});
    if (!start) return false;
    bool *seen = calloc(city->count,sizeof *seen);
    size_t *queue = malloc(city->count*sizeof *queue);
    if (!seen || !queue) {
        free(seen);
        free(queue);
        return false;
    }
    queue[0] = (size_t)(start-city->parcels);
    seen[queue[0]] = true;
    size_t count = 1;
    static const Cell steps[] = {{-1,0},{0,1},{1,0},{0,-1}};
    for (size_t i = 0; i < count; ++i) {
        Cell c = city->parcels[queue[i]].at;
        for (int j = 0; j < 4; ++j) {
            const CityParcel *p = parcel_at(city,(Cell){c.x+steps[j].x,c.y+steps[j].y});
            if (!p) continue;
            size_t k = (size_t)(p-city->parcels);
            if (seen[k]) continue;
            seen[k] = true;
            queue[count++] = k;
        }
    }
    free(seen);
    free(queue);
    return count == city->count;
}

int city_price(size_t purchased)
{
    static const int first[] = {10,50,160,240,400,700,1200};
    if (purchased < sizeof first/sizeof *first) return first[purchased];
    if (purchased >= 55) return 50000;
    return 1200 + 1000*((int)purchased-6);
}

LandStatus city_land_status(const City *city, Cell parcel)
{
    if (parcel_at(city,parcel)) return LAND_OWNED;
    if (boardwalk_ground(city,parcel) == GROUND_WATER) return LAND_WATER;
    if (boardwalk_section(city,parcel) && !city_purchases(city)) return LAND_EARLY;
    return adjacent(city,parcel) ? LAND_FOR_SALE : LAND_APART;
}

bool city_quote(const City *city, Cell parcel, CityQuote *out)
{
    if (!out || city_land_status(city,parcel) != LAND_FOR_SALE) return false;
    size_t count = city_purchases(city);
    int cost = city_price(count);
    int balance = city->story->kitchen.coins-cost;
    if (balance >= 0 && !count) {
        FirstDay next = *city->story;
        next.kitchen.coins = balance;
        if (!day_credit(&next,(Payout){10,25,0})) return false;
        balance = next.kitchen.coins;
    }
    *out = (CityQuote){parcel,count,cost,city_price(count+1),balance,!count,boardwalk_section(city,parcel)};
    return true;
}

bool city_purchase(City *city, CityQuote quote)
{
    CityQuote now;
    if (!city_quote(city,quote.parcel,&now) || now.balance < 0 ||
        now.purchased != quote.purchased || now.cost != quote.cost ||
        now.balance != quote.balance || now.first_bonus != quote.first_bonus ||
        now.section != quote.section) return false;
    FirstDay next = *city->story;
    bool original = city->attached && (unsigned)now.parcel.x < 4 && (unsigned)now.parcel.y < 4;
    if (original) {
        int index = now.parcel.x + now.parcel.y*4;
        next.sectors |= 1 << index;
    } else if (city->attached) {
        if (next.outer_parcels >= INT_MAX-12) return false;
        ++next.outer_parcels;
        next.signed_layout = true;
    }
    next.kitchen.coins -= now.cost;
    if (now.first_bonus && !day_credit(&next,(Payout){10,25,0})) return false;
    // Nothing after the allocation can fail. The quote is now stale even
    // at the price ceiling, where consecutive parcels have the same cost.
    if (!append_parcel(city,now.parcel,now.section != 0)) return false;
    *city->story = next;
    if (city->attached) city->expanded_save = true;
    return true;
}

size_t city_purchases(const City *city) { return city ? city->count-4 : 0; }
size_t city_parcel_count(const City *city) { return city ? city->count : 0; }

bool city_parcel_origin(const City *city, size_t index, Cell *origin)
{
    if (!origin || index >= city_parcel_count(city)) return false;
    Cell p = city->parcels[index].at;
    *origin = (Cell){p.x*DAY_EDGE,p.y*DAY_EDGE};
    return true;
}

const FirstDay *city_story(const City *city) { return city ? city->story : NULL; }
uint64_t city_seed(const City *city) { return city ? city->seed : 0; }
uint32_t city_generation(const City *city) { return city ? city->generation : 0; }

bool city_owned(const City *city, Cell c)
{
    return parcel_at(city,city_parcel(c)) != NULL;
}

Cell city_nearest_parcel(const City *city, Cell world)
{
    Cell nearest = city_parcel(world);
    if (!city || parcel_at(city,nearest)) return nearest;
    double best = 1e30;
    for (size_t i = 0; i < city->count; ++i) {
        Cell p = city->parcels[i].at;
        double dx = (double)world.x-(p.x*DAY_EDGE+4);
        double dy = (double)world.y-(p.y*DAY_EDGE+4);
        double d = dx*dx+dy*dy;
        if (d < best) {
            nearest = p;
            best = d;
        }
    }
    return nearest;
}

CityId city_at(const City *city, Cell c)
{
    const CityParcel *p = parcel_at(city,city_parcel(c));
    return p ? p->occupant[local_cell(c)] : 0;
}

bool city_paved(const City *city, Cell c)
{
    const CityParcel *p = parcel_at(city,city_parcel(c));
    return p && (p->edits[local_cell(c)] & CITY_ROAD);
}

bool city_cleared(const City *city, Cell c, int part)
{
    if (city && day_owned(city->story,c)) return day_cleared(city->story,c,part);
    const CityParcel *p = parcel_at(city,city_parcel(c));
    return p && (unsigned)part < 2 && (p->edits[local_cell(c)] & (CITY_CLEAR_0 << part));
}

static int root_kind(const City *city, Cell c, int cleared)
{
    // Original scenery is decorative for placement and walking. New roots
    // have the same location in a preview, an owned parcel and a reload.
    Cell at = city_parcel(c);
    const CityParcel *p = parcel_at(city,at);
    int i = local_cell(c), kind;
    if (p) return p->edits[i] & cleared ? -1 : p->roots[i]-1;
    return city && base_kind(city,boardwalk_ground(city,at),c,&kind) ? kind : -1;
}

int city_root_kind(const City *city, Cell c) { return root_kind(city,c,CITY_CLEAR_0); }
int city_base_kind(const City *city, Cell c) { return root_kind(city,c,0); }

bool city_obstacle(const City *city, Cell c) { return city_root_kind(city,c) >= 0; }

static inline int step_cost(const City *city, const CityParcel *p, Cell c)
{
    if (!p) return 0;
    int x = c.x-p->at.x*DAY_EDGE, y = c.y-p->at.y*DAY_EDGE;
    int i = y*DAY_EDGE+x;
    // Read all three fields together; a cleared root never blocks a step.
    // Planks set the road bit for their whole parcel.
    unsigned edits = p->edits[i] | p->planks;
    bool root = (p->roots[i] != 0) & !(edits & CITY_CLEAR_0);
    if (p->occupant[i] | root) return 0;
    // An outer clearing job always has its root until collection. Original
    // scenery only blocks passage while one of its pieces is being cleared.
    if ((unsigned)p->at.x < 4 && (unsigned)p->at.y < 4 && (city->attached || city->expanded_save)) {
        for (int j = 0; j < CLEAR_JOB_COUNT; ++j) {
            const ClearingJob *job = &city->story->clearing[j];
            if (job->kind && job->cell.x == c.x && job->cell.y == c.y) return 0;
        }
    }
    return edits & CITY_ROAD ? 1 : 3;
}

int city_step_cost(const City *city, Cell c)
{
    return step_cost(city,parcel_at(city,city_parcel(c)),c);
}

int city_route_step(const City *city, Cell c, CitySteps *steps)
{
    // Nearby cells usually share a parcel. Resolve collisions by checking
    // both signed coordinates. Always read live occupancy and clearing jobs.
    Cell at = city_parcel(c);
    const CityParcel **slot = &steps->parcels[(unsigned)at.y%CITY_STEP_SIDE][(unsigned)at.x%CITY_STEP_SIDE];
    const CityParcel *p = *slot;
    if (!p || p->at.x != at.x || p->at.y != at.y) *slot = p = parcel_at(city,at);
    return step_cost(city,p,c);
}

// Garden plots and fruit trees take a single cell and need sand there.
static bool planted_on_planks(const City *city, Object o)
{
    return (o.kind == GARDEN || orchard_kind(o.kind)) &&
           city_ground(city,(Cell){o.x,o.y}) == GROUND_PLANKS;
}

// The Story array is authoritative for Story-vs-Story overlaps. Its previous
// footprint can still be in the parcel index while a move is being checked.
static PlaceResult parcel_space(const City *city, Object o, Footprint f)
{
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x) {
            Cell c = {o.x+x,o.y+y};
            if (!city_owned(city,c)) return PLACE_OUTSIDE;
            if (city_at(city,c) >= CITY_DYNAMIC) return PLACE_OCCUPIED;
            if (town_inside(c)) continue;
            if (city_paved(city,c)) return PLACE_PATH;
            if (city_obstacle(city,c)) return PLACE_OCCUPIED;
        }
    return PLACE_OK;
}

PlaceResult city_check_story(const City *city, const Town *town, Object o, int moving, int facing)
{
    if (!city || !town || o.kind == FESTIVAL_PENNANTS) return PLACE_INVALID;
    // Name the planks as the problem even if something else is in the way too.
    if (planted_on_planks(city,o)) return PLACE_PLANKS;
    PlaceResult result = day_check_facing(city->story,town,o,moving,facing);
    if (result != PLACE_OK) return result;
    Footprint f = oriented(footprints[o.kind],facing);
    if (o.kind == BOATING_SCHOOL &&
        (moving < 0 || town->expanded_index_plus1 || town->objects[moving].x != o.x ||
         town->objects[moving].y != o.y)) f = (Footprint){CAMPUS_SIZE,CAMPUS_SIZE};
    result = parcel_space(city,o,f);
    if (result != PLACE_OK || !city->home_count) return result;
    CityId old = 0;
    if (moving >= 0) {
        Object from = town->objects[moving];
        old = city_at(city,(Cell){from.x,from.y});
    }
    // Even an in-place turn of a compact school retains its future course.
    if (o.kind == BOATING_SCHOOL) f = (Footprint){CAMPUS_SIZE,CAMPUS_SIZE};
    return city_keeps_house_access(city,town,(Cell){o.x,o.y},f,old) ? PLACE_OK : PLACE_OCCUPIED;
}

static bool clear_of_paths(const Town *town, Cell at, Footprint f)
{
    if (at.x <= -f.w || at.y <= -f.h || at.x >= TOWN_SIZE || at.y >= TOWN_SIZE) return true;
    for (int y = at.y; y < at.y+f.h; ++y)
        for (int x = at.x; x < at.x+f.w; ++x)
            if (town_inside((Cell){x,y}) && town->paths[y][x]) return false;
    return true;
}

bool city_validate_layout(const City *city, const Town *town)
{
    if (!city_cursor_valid(city) || !town || town->count < DAY_OPENING || town->count > MAX_OBJECTS) return false;
    if (!toy_lots_valid(city->story)) return false;
    for (int i = 0; i < TOY_SITES; ++i) {
        ToyLot lot = city->story->toy_lots[i];
        if (!lot.placed) continue;
        if (toy_site_index(city->story,town,lot.did) < 0 ||
            (toy_plant(lot.did) && city_ground(city,lot.at) == GROUND_PLANKS)) return false;
    }
    for (size_t i = 0; i < city->home_count; ++i)
        if (!clear_of_paths(town,city->homes[i].at,footprints[CIVILIAN_HOME])) return false;
    for (size_t i = 0; i < city->branch_count; ++i) {
        const CityBranch *b = city->branches+i;
        int kind = chain_kind(b->station);
        if (kind < 0 || !clear_of_paths(town,b->at,oriented(footprints[kind],b->facing))) return false;
    }
    for (size_t i = 0; i < city->pennant_count; ++i) {
        const CityPennant *p = city->pennants+i;
        if (p->placed && (!clear_of_paths(town,p->at,footprints[FESTIVAL_PENNANTS]) ||
                          city_at(city,p->at) != p->id)) return false;
    }
    for (int i = 0; i < town->count; ++i) {
        Footprint f = town_footprint(town,footprints,i);
        Object o = town->objects[i];
        if (o.kind == FESTIVAL_PENNANTS || f.w <= 0 || f.h <= 0 || o.x > INT_MAX-f.w || o.y > INT_MAX-f.h ||
            planted_on_planks(city,o) || parcel_space(city,o,f) != PLACE_OK) return false;
    }
    return true;
}

bool city_pave(City *city, Cell c, bool paved)
{
    CityParcel *p = parcel_at(city,city_parcel(c));
    if (!p || p->planks || day_owned(city->story,c) || city_at(city,c) ||
        city_paved(city,c) == paved || (paved && city_obstacle(city,c))) return false;
    p->edits[local_cell(c)] ^= CITY_ROAD;
    return true;
}

size_t city_road_mark(const City *city) { return city ? city->painted : 0; }

bool city_paint_road(City *city, Cell c, bool paved)
{
    if (!city || town_inside(c)) return false;
    if (city->painted == city->paving_capacity) {
        if (city->paving_capacity > SIZE_MAX / sizeof(Cell) / 2) return false;
        size_t cap = city->paving_capacity ? city->paving_capacity*2 : 32;
        Cell *cells = realloc(city->paving,cap*sizeof *cells);
        if (!cells) return false;
        city->paving = cells;
        city->paving_capacity = cap;
    }
    if (!city_pave(city,c,paved)) return false;
    city->paving[city->painted++] = c;
    return true;
}

void city_forget_roads(City *city, size_t count)
{
    if (!city || !count || count > city->painted) return;
    city->painted -= count;
    memmove(city->paving,city->paving+count,city->painted*sizeof(Cell));
}

bool city_undo_roads(City *city, size_t mark)
{
    if (!city || mark > city->painted) return false;
    for (size_t i = mark; i < city->painted; ++i) {
        Cell c = city->paving[i];
        if (city_at(city,c) || city_obstacle(city,c)) return false;
    }
    while (city->painted > mark) {
        Cell c = city->paving[--city->painted];
        CityParcel *p = parcel_at(city,city_parcel(c));
        p->edits[local_cell(c)] ^= CITY_ROAD;
    }
    return true;
}

bool city_clear(City *city, Cell c, int part)
{
    CityParcel *p = parcel_at(city,city_parcel(c));
    if (!p || (unsigned)part >= 2 || day_owned(city->story,c) || city_at(city,c) ||
        city_cleared(city,c,part)) return false;
    p->edits[local_cell(c)] |= CITY_CLEAR_0 << part;
    return true;
}

static CityRecord *lookup_id(const City *city, CityId id)
{
    size_t low = 0, high = city ? city->used : 0;
    while (low < high) {
        size_t mid = low + (high-low)/2;
        CityRecord *r = city->records+mid;
        if (r->id == id) return r;
        if (r->id < id) low = mid+1;
        else high = mid;
    }
    return NULL;
}

static CityId story_kitchen(Station station, int slot);

static bool story_order(const FirstDay *day, int i, CityRecord *out)
{
    Job job = day->kitchen.jobs[i];
    if (job.food == -1) return false;
    int ordinal;
    Station station = job_address(i,&ordinal);
    if (station == STATION_COUNT) return false;
    CityOrder order = {story_kitchen(station,ordinal),station == FARM || station == POTS ? 0 : ordinal,job};
    *out = (CityRecord){.type=CITY_ORDER,.id=JOB_ID+i,.order=order};
    return true;
}

bool city_get(const City *city, CityId id, CityRecord *out)
{
    if (city && out && id >= CITY_DYNAMIC) {
        const CityBranch *branch = city_location(city,id);
        if (branch) {
            CityBuilding b = {.object={chain_kind(branch->station),branch->at.x,branch->at.y},
                              .facing=branch->facing,.placement=CITY_PLACED,
                              .construction=branch->construction,.boost=branch->boost};
            *out = (CityRecord){.type=CITY_BUILDING,.id=id,.building=b};
            return true;
        }
        const CityHome *home = city_address(city,id);
        if (home && home->id == id) {
            CityBuilding b = {.object={city_house_kind(home->id),home->at.x,home->at.y},.facing=home->facing,
                              .placement=CITY_PLACED,.construction=home->construction};
            *out = (CityRecord){.type=CITY_BUILDING,.id=id,.building=b};
            return true;
        }
        if (home && home->fish == id && !home->construction) {
            CivilianWish w = home->wish;
            *out = (CityRecord){.type=CITY_NEIGHBOR,.id=id,
                                .neighbor={home->id,w.offer ? w.food : home->favorite,w.wait,w.served}};
            return true;
        }
        const CityPennant *p = city_pennant_by_id(city,id);
        if (p) {
            CityBuilding b = {.object={FESTIVAL_PENNANTS,p->at.x,p->at.y},.facing=p->facing,
                              .placement=p->placed ? CITY_PLACED : CITY_STORED};
            *out = (CityRecord){.type=CITY_BUILDING,.id=id,.building=b};
            return true;
        }
    }
    // Timers and pickups change between layout edits. Read those fields
    // directly from the live Story slots, including newly started batches.
    if (city && out && city->attached && id >= JOB_ID && id < JOB_ID+JOB_COUNT)
        return story_order(city->story,(int)(id-JOB_ID),out);
    const CityRecord *r = lookup_id(city,id);
    if (!r || !out) return false;
    *out = *r;
    if (city->attached && id >= LOT_ID && id < LOT_ID+LOT_COUNT)
        out->building.construction = city->story->construction[id-LOT_ID];
    if (city->attached && id >= TOY_CITY_FIRST && id < TOY_CITY_FIRST+TOY_SITES)
        out->building.construction = city->story->toy_lots[id-TOY_CITY_FIRST].construction;
    return true;
}

static bool append_record(City *city, CityRecord record)
{
    // Reserve room for all Story slots before returning control to the
    // player. Reindexing a paid edit then needs no heap allocation.
    if (record.id < CITY_DYNAMIC && city->used == city->reserved) return false;
    if (record.id >= CITY_DYNAMIC && city->reserved-city->used <= STORY_RECORDS) {
        if (city->reserved > SIZE_MAX / sizeof(CityRecord) / 2) return false;
        size_t cap = 2*city->reserved;
        CityRecord *items = realloc(city->records,cap*sizeof *items);
        if (!items) return false;
        city->records = items;
        city->reserved = cap;
    }
    city->records[city->used++] = record;
    return true;
}

void city_occupy(City *city, Object o, Footprint size, CityId id)
{
    for (int y = 0; y < size.h; ++y)
        for (int x = 0; x < size.w; ++x) {
            Cell c = {o.x+x,o.y+y};
            CityParcel *p = parcel_at(city,city_parcel(c));
            p->occupant[local_cell(c)] = id;
        }
}

void city_house_occupy(City *city, Cell at, CityId id)
{
    city_occupy(city,(Object){CIVILIAN_HOME,at.x,at.y},footprints[CIVILIAN_HOME],id);
}

static bool story_building(City *city, const Town *town, int index, CityId id, int construction)
{
    if (index >= town->count) return false;
    CityBuilding b = {.object=town->objects[index],.facing=town->flipped[index],
                      .placement=CITY_PLACED,.construction=construction};
    return append_record(city,(CityRecord){.type=CITY_BUILDING,.id=id,.building=b});
}

static CityId story_kitchen(Station station, int slot)
{
    static const CityId kitchens[STATION_COUNT] = {
        [GRILL]=OPENING_ID, [OVEN]=LOT_ID+BAKERY_LOT, [HOME_KITCHEN]=LOT_ID+PINEAPPLE_LOT,
        [FRUIT]=LOT_ID+MARKET_LOT, [JUICER]=LOT_ID+JUICE_LOT, [CHUM_MILL]=LOT_ID+CHUMINATOR_LOT,
        [CHUM_GRILL]=LOT_ID+CHUM_LOT, [SHAKE_BAR]=LOT_ID+KELPSHAKE_LOT,
        [FREEZER]=LOT_ID+ICE_CREAM_LOT, [FLORIST]=LOT_ID+FLOWER_LOT, [PERFUMERY]=LOT_ID+PERFUME_LOT
    };
    if (station == FARM) return slot < START_PLOTS ? OPENING_ID+3+slot : PLOT_ID+slot-START_PLOTS;
    if (station == POTS) return LOT_ID+pot_lot(slot);
    return kitchens[station];
}

void city_sync_roads(City *city, const Town *town)
{
    if (!city || !town) return;
    const FirstDay *day = city->story;
    for (int s = 0; s < 16; ++s) {
        if (!(day->sectors & (1 << s))) continue;
        Cell at = {s%4,s/4};
        CityParcel *p = parcel_at(city,at);
        if (!p) continue;
        for (int i = 0; i < CITY_CELLS; ++i) {
            Cell c = {at.x*DAY_EDGE+i%DAY_EDGE,at.y*DAY_EDGE+i/DAY_EDGE};
            p->edits[i] = town->paths[c.y][c.x] ? CITY_ROAD : 0;
        }
    }
}

static bool story_records(City *city, const Town *town)
{
    const FirstDay *day = city->story;
    int index = 0;
    for (; index < DAY_OPENING; ++index)
        if (!story_building(city,town,index,OPENING_ID+index,0)) return false;
    for (int lot = 0; lot < LOT_COUNT; ++lot) {
        if (day_placed(day,lot)) {
            if (!story_building(city,town,index++,LOT_ID+lot,day->construction[lot])) return false;
        } else if (day_stored(day,lot)) {
            CityBuilding b = {.object.kind=lot_kinds[lot],.facing=day_lot_facing(day,lot),.placement=CITY_STORED};
            if (!append_record(city,(CityRecord){.type=CITY_BUILDING,.id=LOT_ID+lot,.building=b})) return false;
        }
    }
    int plots = day_slots(day,FARM)-START_PLOTS, trees = day_trees(day,-1);
    for (int i = 0; i < plots; ++i)
        if (!story_building(city,town,index++,PLOT_ID+i,0)) return false;
    // The town packs all trees together. Insert the lamps between the two
    // tree ranges here so records stay sorted for binary search.
    int event = index+trees, toys = event+day->season.placed;
    int prizes = toys+toy_sites_placed(day), lights = prizes+prizes_placed(day);
    if (town->count-lights != day_lights(day)) return false;
    for (int i = 0; i < trees && i < FIRST_TREES; ++i)
        if (!story_building(city,town,index+i,TREE_ID+i,0)) return false;
    for (int i = 0; lights+i < town->count; ++i)
        if (!story_building(city,town,lights+i,LIGHT_ID+i,0)) return false;
    if (day->season.placed && !story_building(city,town,event,SEASON_ID,0)) return false;
    for (int i = FIRST_TREES; i < trees; ++i)
        if (!story_building(city,town,index+i,MORE_TREES_ID+i-FIRST_TREES,0)) return false;
    // Missing and stored sites leave gaps at their own addresses.
    for (int i = 0; i < TOY_SITES; ++i) {
        ToyLot lot = day->toy_lots[i];
        if (lot.placed && !story_building(city,town,toys++,TOY_CITY_FIRST+i,lot.construction)) return false;
    }

    for (int i = 0; i < JOB_COUNT; ++i) {
        if (day->kitchen.jobs[i].food == -1) continue;
        CityRecord order;
        if (!story_order(day,i,&order) || !lookup_id(city,order.order.kitchen) ||
            !append_record(city,order)) return false;
    }
    // Only what stands in town has an address. A win fills storage without a new layout.
    for (int i = 0; i < PRIZE_LIMIT; ++i)
        if (day->prizes[i].placed && !story_building(city,town,prizes++,PRIZE_ID+i,0)) return false;
    return true;
}

static void index_story(City *city, const Town *town)
{
    for (size_t i = 0; i < city->used && city->records[i].id < CITY_DYNAMIC; ++i) {
        CityRecord *r = city->records+i;
        if (r->type != CITY_BUILDING || r->building.placement != CITY_PLACED) continue;
        Object o = r->building.object;
        Footprint size = o.kind == BOATING_SCHOOL && town->expanded_index_plus1 ?
                         town->expanded_size : footprints[o.kind];
        city_occupy(city,o,oriented(size,r->building.facing),r->id);
    }
    city_sync_roads(city,town);
}

bool city_sync_story(City *city, const Town *town)
{
    if (!city_validate_layout(city,town)) return false;
    CityRecord records[STORY_RECORDS];
    City next = {.story=city->story,.records=records,.reserved=STORY_RECORDS};
    if (!story_records(&next,town)) return false;
    size_t n = 0;
    while (n < city->used && city->records[n].id < CITY_DYNAMIC) ++n;
    size_t extra = city->used-n;
    if (city->reserved-extra < next.used) return false;
    // Touch only the old footprints, even in a town with thousands of parcels.
    for (size_t i = 0; i < n; ++i) {
        const CityRecord *r = city->records+i;
        if (r->type != CITY_BUILDING || r->building.placement != CITY_PLACED) continue;
        Object o = r->building.object;
        Footprint f = o.kind == BOATING_SCHOOL ? (Footprint){CAMPUS_SIZE,CAMPUS_SIZE} :
                      oriented(footprints[o.kind],r->building.facing);
        for (int y = 0; y < f.h; ++y)
            for (int x = 0; x < f.w; ++x) {
                Cell c = {o.x+x,o.y+y};
                CityParcel *p = parcel_at(city,city_parcel(c));
                if (p && p->occupant[local_cell(c)] == r->id) p->occupant[local_cell(c)] = 0;
            }
    }
    memmove(city->records+next.used,city->records+n,extra*sizeof *records);
    memcpy(city->records,records,next.used*sizeof *records);
    city->used = next.used+extra;
    index_story(city,town);
    return true;
}

static bool import_story(City *city, const Town *town)
{
    city->records = malloc(STORY_RECORDS*sizeof *city->records);
    if (!city->records) return false;
    city->reserved = STORY_RECORDS;
    for (int s = 0; s < 16; ++s)
        if ((city->story->sectors & (1 << s)) && !append_parcel(city,(Cell){s%4,s/4},false)) return false;
    if (!story_records(city,town)) return false;
    // The signed reader installs the additional parcels before publishing
    // the initial occupancy map. Legacy towns already have all their land.
    if (!city->story->signed_layout) index_story(city,town);
    return true;
}

City *city_import(const FirstDay *story, uint64_t seed)
{
    Town town;
    if (!day_valid(story) || story->saved_at < 0 || (!story->saved_at && story->saved_fast) ||
        !day_town(story,&town)) return NULL;
    City *city = calloc(1,sizeof *city);
    if (!city) return NULL;
    city->story = malloc(sizeof *city->story);
    if (!city->story) {
        free(city);
        return NULL;
    }
    *city->story = *story;
    city->seed = seed;
    city->generation = TERRAIN_VERSION;
    city->next_id = CITY_DYNAMIC;
    city->boardwalk = BOARDWALK_COLUMN;
    if (import_story(city,&town)) return city;
    city_free(city);
    return NULL;
}

void city_free(City *city)
{
    if (!city) return;
    if (!city->attached) free(city->story);
    free(city->parcels);
    free(city->lookup);
    free(city->records);
    free(city->homes);
    free(city->branches);
    free(city->pennants);
    free(city->paving);
    free(city);
}

bool city_attach(City *city, FirstDay *day)
{
    if (!city || !day || city->attached || day == city->story ||
        city_purchases(city) != (size_t)day_expansions(city->story)) return false;
    *day = *city->story;
    day->signed_layout = day->outer_parcels > 0;
    free(city->story);
    city->story = day;
    city->attached = true;
    return true;
}

static Station branch_station(int kind)
{
    switch (kind) {
    case KRUSTY_KRAB: return GRILL;
    case BAKERY: return OVEN;
    case KELPSHAKE: return SHAKE_BAR;
    case MARKET: return FRUIT;
    case JUICE_BAR: return JUICER;
    case ICE_CREAM: return FREEZER;
    case FLOWER_SHOP: return FLORIST;
    case PERFUME_SHOP: return PERFUMERY;
    case GARDEN: return FARM;
    case FLOWER_POT: return POTS;
    default: return STATION_COUNT;
    }
}

bool city_can_place(const City *city, CityBuilding b, CityId moving)
{
    if (!city) return false;
    Object o = b.object;
    if (moving) {
        const CityRecord *r = lookup_id(city,moving);
        if (moving < CITY_DYNAMIC || !r || r->type != CITY_BUILDING ||
            r->building.object.kind != o.kind) return false;
    }
    Station station = branch_station(o.kind);
    // BBC1 accepts civilian houses alongside the old placeholder. Live
    // purchases need a household transaction before they can use this type.
    bool house = civilian_house_kind(o.kind) && !city->attached && !city->expanded_save;
    if (station == STATION_COUNT && o.kind != CONE_HOME && o.kind != BENCH && !house) return false;
    if ((unsigned)b.facing > 3 || (b.facing && !catalog_flippable(o.kind)) ||
        (b.facing > 1 && !catalog_rotatable(o.kind))) return false;
    if (b.placement == CITY_STORED)
        return o.kind == BENCH && !o.x && !o.y && !b.construction && !b.boost;
    if (b.placement != CITY_PLACED || (unsigned)b.construction > MAX_BUILD_TICKS ||
        (unsigned)b.boost > BOOST_MAX_TICKS || (b.boost && (b.construction || station == STATION_COUNT)) ||
        (o.kind == BENCH && b.construction)) return false;
    if (planted_on_planks(city,o)) return false;
    Footprint f = oriented(footprints[o.kind],b.facing);
    if (o.x > INT_MAX-(f.w-1) || o.y > INT_MAX-(f.h-1)) return false;
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x) {
            Cell c = {o.x+x,o.y+y};
            const CityParcel *p = parcel_at(city,city_parcel(c));
            if (!p || day_owned(city->story,c)) return false;
            int i = local_cell(c);
            if ((p->edits[i] & CITY_ROAD) || city_obstacle(city,c)) return false;
            if (p->occupant[i] && p->occupant[i] != moving) return false;
        }
    return true;
}

static CityId owner(const CityRecord *record)
{
    if (record->type == CITY_NEIGHBOR) return record->neighbor.home;
    if (record->type == CITY_ORDER) return record->order.kitchen;
    return 0;
}

static bool valid_owner(const City *city, const CityRecord *record)
{
    CityId address = owner(record);
    const CityRecord *parent = lookup_id(city,address);
    if (address < CITY_DYNAMIC || !parent || parent->type != CITY_BUILDING ||
        parent->building.placement != CITY_PLACED || parent->building.construction) return false;
    int kind = parent->building.object.kind;
    if (record->type == CITY_NEIGHBOR) {
        CityNeighbor n = record->neighbor;
        if ((kind != CONE_HOME && !civilian_house_kind(kind)) || (unsigned)n.food >= FOOD_COUNT || !wish_food(n.food) ||
            !day_recipe(city->story,n.food) || n.served < 0 || n.wait < 0 ||
            n.wait > day_wish_wait_limit(city->story,FOOD_COUNT) || (n.wait && !n.served)) return false;
    } else if (record->type == CITY_ORDER) {
        CityOrder o = record->order;
        Station station = branch_station(kind);
        int food = o.job.food;
        if (station == STATION_COUNT || (unsigned)food >= FOOD_COUNT || orchard_only(food) ||
            recipes[food].station != station || !day_recipe(city->story,food) ||
            // Older branch orders may predate a permanent recipe upgrade.
            o.job.ticks < 0 || o.job.ticks > recipes[food].seconds*SIM_HZ ||
            (unsigned)o.slot >= JOB_COUNT || job_slot(station,o.slot) < 0 ||
            ((station == FARM || station == POTS) && o.slot)) return false;
    } else return false;
    for (size_t i = 0; i < city->used; ++i) {
        const CityRecord *r = city->records+i;
        if (owner(r) != address) continue;
        if (record->type == CITY_NEIGHBOR || record->order.slot == r->order.slot) return false;
    }
    return true;
}

bool city_restore(City *city, CityRecord record)
{
    // Engineering records precede all permanent houses, shops and prizes.
    if (!city || city->home_count || city->branch_count || city->pennant_count ||
        record.id < city->next_id || record.id == UINT64_MAX) return false;
    if (record.type == CITY_BUILDING) {
        if (!city_can_place(city,record.building,0)) return false;
    } else if (!valid_owner(city,&record)) return false;
    if (!append_record(city,record)) return false;
    city->next_id = record.id+1;
    if (record.type == CITY_BUILDING && record.building.placement == CITY_PLACED) {
        Object o = record.building.object;
        city_occupy(city,o,oriented(footprints[o.kind],record.building.facing),record.id);
    }
    return true;
}

CityId city_add(City *city, CityRecord record)
{
    if (!city || record.id) return 0;
    record.id = city->next_id;
    return city_restore(city,record) ? record.id : 0;
}

bool city_move(City *city, CityId id, Cell to, int facing)
{
    CityRecord *r = lookup_id(city,id);
    if (!r || id < CITY_DYNAMIC || r->type != CITY_BUILDING) return false;
    CityBuilding b = r->building;
    b.object.x = to.x;
    b.object.y = to.y;
    b.facing = facing;
    b.placement = CITY_PLACED;
    if (!city_can_place(city,b,id)) return false;
    Footprint size = footprints[b.object.kind];
    if (r->building.placement == CITY_PLACED)
        city_occupy(city,r->building.object,oriented(size,r->building.facing),0);
    city_occupy(city,b.object,oriented(size,b.facing),id);
    r->building = b;
    return true;
}

bool city_remove(City *city, CityId id)
{
    CityRecord *r = lookup_id(city,id);
    if (!r || id < CITY_DYNAMIC) return false;
    if (r->type == CITY_BUILDING) {
        for (size_t i = 0; i < city->used; ++i)
            if (owner(city->records+i) == id) return false;
        CityBuilding b = r->building;
        if (b.placement == CITY_PLACED)
            city_occupy(city,b.object,oriented(footprints[b.object.kind],b.facing),0);
    }
    size_t tail = city->used-(size_t)(r-city->records)-1;
    memmove(r,r+1,tail*sizeof *r);
    --city->used;
    return true;
}
