#include "core/city.h"
#include "core/level.h"
#include "core/scenery.h"
#include "core/season.h"

#include <limits.h>
#include <stdlib.h>

static int draw(TownFinds *finds, int count)
{
    // Independent Park-Miller stream: no changes to wishes, fishing or yields.
    finds->seed = (int)((int64_t)finds->seed * 48271 % 2147483647);
    return (int)((int64_t)finds->seed * count / 2147483647);
}

// TreasureSpawn.csv: the home town has one slot per family. The tutorial
// occupies the wood slot until its four pieces have actually been collected.
static int interval(TownFinds *finds, int kind)
{
    if (kind == FIND_CHEST) return (57600+draw(finds,72001))*SIM_HZ;
    if (!finds->driftwood) return (10+draw(finds,11))*SIM_HZ;
    return (300+draw(finds,6901))*SIM_HZ;
}

// The fixed Story image counts pieces collected, starting at four. Keeping
// the debit separately preserves its validation and the one-time tutorial.
int day_driftwood(const FirstDay *day)
{
    return day->finds.driftwood-day->halloween.spent;
}

Cell find_cell(const GroundFind *item)
{
    if (item->tile <= 0 || item->tile > TOWN_SIZE*TOWN_SIZE) return (Cell){-1,-1};
    int n = item->tile-1;
    return (Cell){n%TOWN_SIZE,n/TOWN_SIZE};
}

int day_find_at(const FirstDay *day, Cell cell)
{
    if (!town_inside(cell)) return -1;
    int tile = 1+cell.y*TOWN_SIZE+cell.x;
    for (int i = 0; i < FIND_COUNT; ++i)
        if (day->finds.item[i].tile == tile) return i;
    return -1;
}

static bool sand(const FirstDay *day, Cell c)
{
    if (!day_owned(day,c) || day_clearing(day,c,0) >= 0 || day_clearing(day,c,1) >= 0) return false;
    // Avoid even a potential plant or buried piece. Clearing remains independent.
    int band = root_hash(c.x,c.y)%1000;
    return band < REEF_END || band >= OWNED_END;
}

bool finds_valid(const FirstDay *day)
{
    const TownFinds *f = &day->finds;
    if (f->seed < 0 || f->seed == INT_MAX || (f->seed && !day->wishes[DAVE].served) ||
        f->driftwood < 0 || (f->driftwood && (f->driftwood < 4 || !f->seed))) return false;
    for (int i = 0; i < FIND_COUNT; ++i) {
        GroundFind item = f->item[i];
        if (!item.tile) {
            int max = i == FIND_CHEST ? 129600 : f->driftwood ? 7200 : 20;
            if (item.amount || item.xp || item.ticks < 0 || item.ticks > max*SIM_HZ ||
                !!item.ticks != !!f->seed) return false;
            continue;
        }
        Cell c = find_cell(&item);
        if (!f->seed || item.ticks || !sand(day,c) || day_find_at(day,c) != i) return false;
        if (i == FIND_CHEST) {
            if (item.xp < 5 || item.xp > 25 || item.xp%5 ||
                item.amount < 0 || (item.amount > 3 && item.amount != 10)) return false;
        } else if (item.xp || item.amount < 1 || item.amount > 5 ||
                   (!f->driftwood && item.amount != 4)) return false;
    }
    return true;
}

enum { TIGHT, OPEN_SAND, NEAR_BUILDING, BESIDE_BUILDING };

// Compare the projected silhouettes at 1x, not just neighboring grid cells:
// a tile touching the rear wall can be completely behind the roof.
static int location_rank(const FirstDay *day, const Town *town, Cell c, int kind)
{
    Cell other = find_cell(&day->finds.item[kind == FIND_WOOD ? FIND_CHEST : FIND_WOOD]);
    if (other.x >= 0 && abs(other.x-c.x)+abs(other.y-c.y) < 3) return TIGHT;
    int rank = OPEN_SAND;
    for (int i = 0; i < town->count; ++i) {
        Object o = town->objects[i];
        Footprint f = town_footprint(town,footprints,i);
        int64_t dx = 2*((int64_t)c.x-o.x)-f.w+1, dy = 2*((int64_t)c.y-o.y)-f.h+1;
        int64_t depth = (dx+dy)*8;
        // The school sits off-center inside its driving course.
        float half = o.kind == BOATING_SCHOOL ? 32*f.w : catalog[o.kind].width/2;
        float gap = llabs(dx-dy)*16-half;
        if (gap < 22 && depth > -220 && depth < 80) return TIGHT;
        if (kind != FIND_CHEST || !catalog_rotatable(o.kind) || f.w+f.h < 3 ||
            depth < 0 || depth > 48 || gap > 72) continue;
        if (depth <= 32 && gap <= 50) rank = BESIDE_BUILDING;
        else if (rank == OPEN_SAND) rank = NEAR_BUILDING;
    }
    return rank;
}

static bool free_sand(const City *city, const FirstDay *day, const Town *town, Cell c)
{
    // Finds use original grid tiles, including the inside half of a house
    // that straddles the boundary. Civilian addresses aren't in Town.
    return !town->paths[c.y][c.x] && sand(day,c) && day_find_at(day,c) < 0 &&
           town_at(town,footprints,c) < 0 && !city_at(city,c);
}

bool finds_room(const FirstDay *day, const Town *town)
{
    return city_finds_room(NULL,day,town);
}

bool city_finds_room(const City *city, const FirstDay *day, const Town *town)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (free_sand(city,day,town,(Cell){x,y})) return true;
    return false;
}

static void arrive(const City *city, FirstDay *day, const Town *town, int kind)
{
    TownFinds *f = &day->finds;
    GroundFind *item = &f->item[kind];
    int chosen = 0, count = 0, best = TIGHT;
    for (int y = 0; y < TOWN_SIZE; ++y) {
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Cell c = {x,y};
            if (!free_sand(city,day,town,c)) continue;
            int rank = location_rank(day,town,c,kind);
            if (rank < best) continue;
            if (rank > best) {
                best = rank;
                count = 0;
            }
            if (!draw(f,++count)) chosen = 1+y*TOWN_SIZE+x;
        }
    }
    if (!chosen) {
        item->ticks = 5*SIM_HZ; // Full town: retry without rolling a reward.
        return;
    }
    item->tile = chosen;
    if (kind == FIND_CHEST) {
        // Treasure.csv 20000: the five jelly weights sum to 101, not 100.
        int jar = draw(f,101), xp = draw(f,100);
        item->amount = jar < 50 ? 0 : jar < 75 ? 1 : jar < 90 ? 2 : jar < 100 ? 3 : 10;
        item->xp = xp < 25 ? 5 : xp < 50 ? 10 : xp < 75 ? 15 : xp < 90 ? 20 : 25;
    } else if (!f->driftwood) item->amount = 4;
    else {
        int wood = draw(f,100);
        item->amount = wood < 10 ? 1 : wood < 35 ? 2 : wood < 65 ? 3 : wood < 90 ? 4 : 5;
    }
}

unsigned city_finds_step(const City *city, FirstDay *day, const Town *town, int active_ticks)
{
    if (!day || !town || active_ticks <= 0 || !day->wishes[DAVE].served) return 0;
    TownFinds *f = &day->finds;
    if (!f->seed) {
        f->seed = 1+(int)((day->random ^ 0x7aa5489du)%(INT_MAX-1));
        // Introduce both pickups during the first play session. Use the
        // full 16–36 hour chest interval after the first collection.
        f->item[FIND_CHEST].ticks = 30*SIM_HZ;
        f->item[FIND_WOOD].ticks = interval(f,FIND_WOOD);
    }
    unsigned arrived = 0;
    // Process a long frame in deadline order. A waiting pickup never expires.
    int first = f->item[FIND_WOOD].ticks < f->item[FIND_CHEST].ticks ? FIND_WOOD : FIND_CHEST;
    for (int j = 0; j < FIND_COUNT; ++j) {
        int i = (first+j)%FIND_COUNT;
        GroundFind *item = &f->item[i];
        if (item->tile) continue;
        if (active_ticks < item->ticks) item->ticks -= active_ticks;
        else {
            item->ticks = 0;
            arrive(city,day,town,i);
            if (item->tile) arrived |= 1u<<i;
        }
    }
    return arrived;
}

unsigned day_finds_step(FirstDay *day, const Town *town, int active_ticks)
{
    return city_finds_step(NULL,day,town,active_ticks);
}

bool day_find_claim(FirstDay *day, int kind, GroundFind *paid)
{
    if (!day || (unsigned)kind >= FIND_COUNT || !day->finds.item[kind].tile || !day_valid(day))
        return false;
    TownFinds *f = &day->finds;
    GroundFind item = f->item[kind];
    if (kind == FIND_CHEST) {
        if (!day_credit(day,(Payout){0,item.xp,item.amount})) return false;
    } else {
        if (f->driftwood > INT_MAX-item.amount) return false;
        f->driftwood += item.amount;
        season_wood(day,item.amount);
    }
    f->item[kind] = (GroundFind){.ticks=interval(f,kind)};
    if (paid) *paid = item;
    return true;
}
