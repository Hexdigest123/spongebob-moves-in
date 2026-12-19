#include "core/city_internal.h"
#include "core/level.h"
#include "core/scenery.h"
#include "core/terrain.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

// These ranges are independent of the order in which the legacy view packs
// its objects. An empty lot, an extra home or a stored decoration can't
// renumber the buildings, orders, trees and lights that follow it.
enum {
    OPENING_ID = 1, LOT_ID = 256, PLOT_ID = 512, TREE_ID = 768,
    LIGHT_ID = 1024, JOB_ID = 1280
};
_Static_assert(DAY_OPENING < 256 && LOT_COUNT < 256 && EXTRA_PLOTS < 256 &&
               TREE_LIMIT < 256 && LIGHT_LIMIT < 256 && JOB_COUNT < 256,
               "Review reserved Story IDs before extending a category");
_Static_assert(DAY_EDGE == 9 && TOWN_SIZE == 4*DAY_EDGE, "Story parcel migration");

static int parcel_axis(int v)
{
    return v/DAY_EDGE - (v%DAY_EDGE < 0);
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

static bool append_parcel(City *city, Cell at)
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
    city->parcels[city->count] = (CityParcel){.at=at};
    city->lookup[pos] = ++city->count;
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
    return adjacent(city,p) && append_parcel(city,p);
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

bool city_quote(const City *city, Cell parcel, CityQuote *out)
{
    if (!out || !adjacent(city,parcel)) return false;
    size_t count = city_purchases(city);
    int cost = city_price(count);
    int balance = city->story->kitchen.coins-cost;
    if (balance >= 0 && !count) {
        FirstDay next = *city->story;
        next.kitchen.coins = balance;
        if (!day_credit(&next,(Payout){10,25,0})) return false;
        balance = next.kitchen.coins;
    }
    *out = (CityQuote){parcel,count,cost,city_price(count+1),balance,!count};
    return true;
}

bool city_purchase(City *city, CityQuote quote)
{
    CityQuote now;
    if (!city_quote(city,quote.parcel,&now) || now.balance < 0 ||
        now.purchased != quote.purchased || now.cost != quote.cost ||
        now.balance != quote.balance || now.first_bonus != quote.first_bonus) return false;
    FirstDay next = *city->story;
    bool original = city->attached && (unsigned)now.parcel.x < 4 && (unsigned)now.parcel.y < 4;
    if (original) {
        int index = now.parcel.x + now.parcel.y*4;
        next.sectors |= 1 << index;
    } else if (city->attached) {
        if (next.outer_parcels >= INT_MAX-12) return false;
        ++next.outer_parcels;
    }
    next.kitchen.coins -= now.cost;
    if (now.first_bonus && !day_credit(&next,(Payout){10,25,0})) return false;
    // Nothing after the allocation can fail. The quote is now stale even
    // at the price ceiling, where consecutive parcels have the same cost.
    if (!append_parcel(city,now.parcel)) return false;
    *city->story = next;
    if (city->attached) city->expanded_save = true;
    return true;
}

size_t city_purchases(const City *city) { return city ? city->count-4 : 0; }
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
    const CityParcel *p = parcel_at(city,city_parcel(c));
    return p && (unsigned)part < 2 && (p->edits[local_cell(c)] & (CITY_CLEAR_0 << part));
}

int city_root_kind(const City *city, Cell c)
{
    // Original scenery is decorative for placement and walking. New roots
    // have the same location in a preview, an owned parcel and a reload.
    TerrainSample sample;
    if (!city || !terrain_sample(city->seed,city->generation,c,&sample) || city_cleared(city,c,0))
        return -1;
    return terrain_plant(sample);
}

bool city_obstacle(const City *city, Cell c) { return city_root_kind(city,c) >= 0; }

bool city_pave(City *city, Cell c, bool paved)
{
    CityParcel *p = parcel_at(city,city_parcel(c));
    if (!p || day_owned(city->story,c) || city_at(city,c) ||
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
    if (!p || (unsigned)part >= 2 || day_owned(city->story,c) || city_cleared(city,c,part)) return false;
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

bool city_get(const City *city, CityId id, CityRecord *out)
{
    const CityRecord *r = lookup_id(city,id);
    if (!r || !out) return false;
    *out = *r;
    return true;
}

static bool append_record(City *city, CityRecord record)
{
    if (city->used == city->reserved) {
        if (city->reserved > SIZE_MAX / sizeof(CityRecord) / 2) return false;
        size_t cap = city->reserved ? 2*city->reserved : 32;
        CityRecord *items = realloc(city->records,cap*sizeof *items);
        if (!items) return false;
        city->records = items;
        city->reserved = cap;
    }
    city->records[city->used++] = record;
    return true;
}

static void occupy(City *city, Object o, Footprint size, CityId id)
{
    for (int y = 0; y < size.h; ++y)
        for (int x = 0; x < size.w; ++x) {
            Cell c = {o.x+x,o.y+y};
            CityParcel *p = parcel_at(city,city_parcel(c));
            p->occupant[local_cell(c)] = id;
        }
}

static bool story_building(City *city, const Town *town, int index, CityId id, int construction)
{
    CityBuilding b = {.object=town->objects[index],.facing=town->flipped[index],
                      .placement=CITY_PLACED,.construction=construction};
    if (!append_record(city,(CityRecord){.type=CITY_BUILDING,.id=id,.building=b})) return false;
    occupy(city,b.object,town_footprint(town,footprints,index),id);
    return true;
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
    if (station == POTS) return LOT_ID+FIRST_POT+slot;
    return kitchens[station];
}

static bool import_story(City *city, const Town *town)
{
    const FirstDay *day = city->story;
    for (int s = 0; s < 16; ++s) {
        if (!(day->sectors & (1 << s))) continue;
        Cell at = {s%4,s/4};
        if (!append_parcel(city,at)) return false;
        CityParcel *p = &city->parcels[city->count-1];
        for (int i = 0; i < CITY_CELLS; ++i) {
            Cell c = {at.x*DAY_EDGE+i%DAY_EDGE,at.y*DAY_EDGE+i/DAY_EDGE};
            if (town->paths[c.y][c.x]) p->edits[i] |= CITY_ROAD;
            if (day_cleared(day,c,0)) p->edits[i] |= CITY_CLEAR_0;
            if (day_cleared(day,c,1)) p->edits[i] |= CITY_CLEAR_1;
        }
    }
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
    for (int i = 0; i < trees; ++i)
        if (!story_building(city,town,index++,TREE_ID+i,0)) return false;
    for (int i = 0; index < town->count; ++i,++index)
        if (!story_building(city,town,index,LIGHT_ID+i,0)) return false;

    for (int i = 0; i < JOB_COUNT; ++i) {
        Job job = day->kitchen.jobs[i];
        if (job.food == -1) continue;
        Station station = job_station(i);
        int ordinal = 0;
        while (ordinal < JOB_COUNT && job_slot(station,ordinal) != i) ++ordinal;
        if (ordinal == JOB_COUNT) return false;
        CityId kitchen = story_kitchen(station,ordinal);
        CityOrder order = {kitchen,station == FARM || station == POTS ? 0 : ordinal,job};
        if (!lookup_id(city,kitchen) ||
            !append_record(city,(CityRecord){.type=CITY_ORDER,.id=JOB_ID+i,.order=order})) return false;
    }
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
    free(city->paving);
    free(city);
}

bool city_attach(City *city, FirstDay *day)
{
    if (!city || !day || city->attached || day == city->story ||
        city_purchases(city) != (size_t)day_expansions(city->story)) return false;
    *day = *city->story;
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
    if (station == STATION_COUNT && o.kind != CONE_HOME && o.kind != BENCH) return false;
    if ((unsigned)b.facing > 3 || (b.facing && !catalog_flippable(o.kind)) ||
        (b.facing > 1 && !catalog_rotatable(o.kind))) return false;
    if (b.placement == CITY_STORED)
        return o.kind == BENCH && !o.x && !o.y && !b.construction && !b.boost;
    if (b.placement != CITY_PLACED || (unsigned)b.construction > MAX_BUILD_TICKS ||
        (unsigned)b.boost > BOOST_MAX_TICKS || (b.boost && (b.construction || station == STATION_COUNT)) ||
        (o.kind == BENCH && b.construction)) return false;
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
        if (kind != CONE_HOME || (unsigned)n.food >= FOOD_COUNT || !wish_food(n.food) ||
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
    if (!city || record.id < city->next_id || record.id == UINT64_MAX) return false;
    if (record.type == CITY_BUILDING) {
        if (!city_can_place(city,record.building,0)) return false;
    } else if (!valid_owner(city,&record)) return false;
    if (!append_record(city,record)) return false;
    city->next_id = record.id+1;
    if (record.type == CITY_BUILDING && record.building.placement == CITY_PLACED) {
        Object o = record.building.object;
        occupy(city,o,oriented(footprints[o.kind],record.building.facing),record.id);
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
        occupy(city,r->building.object,oriented(size,r->building.facing),0);
    occupy(city,b.object,oriented(size,b.facing),id);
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
            occupy(city,b.object,oriented(footprints[b.object.kind],b.facing),0);
    }
    size_t tail = city->used-(size_t)(r-city->records)-1;
    memmove(r,r+1,tail*sizeof *r);
    --city->used;
    return true;
}
