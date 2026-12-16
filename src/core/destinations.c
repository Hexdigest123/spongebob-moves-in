#include "core/day.h"
#include "core/level.h"

#include <limits.h>
#include <stddef.h>

const SiteDef site_defs[SITE_COUNT] = {
    [SITE_TRAP]     = {"Jellyfish Trap",    MEADOW,  50,1,1,3,180,{0,0,1}},
    [SITE_HIVE]     = {"Jelly Hive",        MEADOW,  30,1,1,DEST_LIMIT,0,{0}},
    [SITE_FLOWERS]  = {"Meadow Flowers",    MEADOW,   5,1,1,DEST_LIMIT,0,{0}},
    [SITE_ARCH]     = {"Reef Arch",         MEADOW,  40,2,1,DEST_LIMIT,0,{0}},
    [SITE_CORAL]    = {"Coral",             MEADOW,  15,1,1,DEST_LIMIT,0,{0}},
    [SITE_KELP]     = {"Kelp",              MEADOW,  10,1,1,DEST_LIMIT,0,{0}},
    [SITE_CASTLE]   = {"Sand Castle",       LAGOON, 100,3,3,1,120,{0,5,0}},
    [SITE_STADIUM]  = {"Sand Stadium",      LAGOON, 200,4,4,1,180,{15,5,0}},
    [SITE_TOWER]    = {"Lifeguard Tower",   LAGOON,  40,1,1,DEST_LIMIT,0,{0}},
    [SITE_UMBRELLA] = {"Beach Umbrella",    LAGOON,  10,1,1,DEST_LIMIT,0,{0}},
    [SITE_HAMMOCK]  = {"Palm Hammock",      LAGOON,  30,1,2,DEST_LIMIT,0,{0}},
    [SITE_MUSSEL]   = {"Mussel Beach Sign", LAGOON,  20,1,1,DEST_LIMIT,0,{0}},
    [SITE_BUBBLES]  = {"Bubble Stand",      TICKI,   85,1,2,DEST_LIMIT,0,{0}},
    [SITE_TORCH]    = {"Tiki Torches",      TICKI,   20,1,1,DEST_LIMIT,0,{0}},
    [SITE_PALMS]    = {"Palm Hammock",      TICKI,   30,1,2,DEST_LIMIT,0,{0}},
    [SITE_BLOOM]    = {"Flowers",           TICKI,    5,1,1,DEST_LIMIT,0,{0}},
    [SITE_MUSIC]    = {"Jukebox",           TICKI,   50,1,1,DEST_LIMIT,0,{0}},
    [SITE_SHELL]    = {"Shell",             TICKI,    5,1,1,DEST_LIMIT,0,{0}}
};

int destination_size(int map)
{
    return map == MEADOW ? MEADOW_SIZE : DEST_SIZE;
}

bool day_destination_open(const FirstDay *day, int map)
{
    return (map == MEADOW && day_built(day,FIELDS_LOT)) ||
           (map == LAGOON && day_built(day,LAGOON_LOT)) ||
           (map == TICKI && day_built(day,TICKI_LOT));
}

bool ticki_reserved(Cell cell)
{
    int64_t sum = (int64_t)cell.x + cell.y, diff = (int64_t)cell.x - cell.y;
    return diff >= -7 && diff <= 7 && sum >= 6 && sum <= 18;
}

TickiBank ticki_bank(Cell cell)
{
    if ((unsigned)cell.x >= DEST_SIZE || (unsigned)cell.y >= DEST_SIZE || ticki_reserved(cell))
        return TICKI_BANK_NONE;
    if (cell.y-cell.x >= 8) return TICKI_BANK_LEFT;
    if (cell.x-cell.y >= 8) return TICKI_BANK_RIGHT;
    return cell.x+cell.y <= 5 ? TICKI_BANK_NORTH : TICKI_BANK_SOUTH;
}

static bool belongs(int map, int kind)
{
    return kind > SITE_NONE && kind < SITE_COUNT && site_defs[kind].map == map;
}

int site_count(const FirstDay *day, int map, int kind)
{
    if (!belongs(map,kind)) return 0;
    int count = 0;
    for (int i = 0; i < DEST_LIMIT; ++i)
        if (day->sites[map][i].kind == kind) ++count;
    return count;
}

bool site_rotatable(int kind)
{
    return kind == SITE_TRAP || kind == SITE_CASTLE || kind == SITE_STADIUM ||
           kind == SITE_TOWER || kind == SITE_BUBBLES;
}

int site_flipped(const FirstDay *day, int map, int index)
{
    if ((unsigned)map >= DESTINATION_COUNT || (unsigned)index >= DEST_LIMIT) return 0;
    uint32_t bit = UINT32_C(1) << index;
    return (day->site_flips[map] & bit ? 1 : 0) | (day->site_backs[map] & bit ? 2 : 0);
}

static void set_facing(FirstDay *day, int map, int index, int facing)
{
    uint32_t bit = UINT32_C(1) << index;
    day->site_flips[map] = (day->site_flips[map] & ~bit) | (facing & 1 ? bit : 0);
    day->site_backs[map] = (day->site_backs[map] & ~bit) | (facing & 2 ? bit : 0);
}

static bool valid_facing(int kind, int facing)
{
    return facing >= 0 && facing < (site_rotatable(kind) ? 4 : 2);
}

Footprint site_size(int kind, int facing)
{
    if (kind <= SITE_NONE || kind >= SITE_COUNT || !valid_facing(kind,facing)) return (Footprint){0};
    const SiteDef *def = &site_defs[kind];
    return oriented((Footprint){def->w,def->h},facing);
}

static bool fits(int map, Footprint size, int x, int y)
{
    int side = destination_size(map);
    return size.w > 0 && size.h > 0 && x >= 0 && y >= 0 &&
           x <= side-size.w && y <= side-size.h;
}

int day_site_at(const FirstDay *day, int map, Cell cell)
{
    if (!day_destination_open(day,map)) return -1;
    for (int i = 0; i < DEST_LIMIT; ++i) {
        const Site *s = &day->sites[map][i];
        if (!belongs(map,s->kind)) continue;
        Footprint size = site_size(s->kind,site_flipped(day,map,i));
        if (fits(map,size,s->x,s->y) && cell.x >= s->x && cell.x < s->x+size.w &&
            cell.y >= s->y && cell.y < s->y+size.h) return i;
    }
    return -1;
}

static int free_slot(const Site *sites)
{
    for (int i = 0; i < DEST_LIMIT; ++i)
        if (!sites[i].kind) return i;
    return -1;
}

PlaceResult day_site_check(const FirstDay *day, int map, int kind, Cell cell, int moving)
{
    return day_site_check_facing(day,map,kind,cell,moving,site_flipped(day,map,moving));
}

PlaceResult day_site_check_facing(const FirstDay *day, int map, int kind, Cell cell, int moving,
                                  int facing)
{
    if (!day_destination_open(day,map) || !belongs(map,kind) || !valid_facing(kind,facing) ||
        moving < -1 || moving >= DEST_LIMIT) return PLACE_INVALID;
    const Site *sites = day->sites[map];
    const SiteDef *def = &site_defs[kind];
    if (moving == -1) {
        if (free_slot(sites) < 0 || site_count(day,map,kind) >= def->limit) return PLACE_FULL;
        if (day->kitchen.coins < def->price) return PLACE_INVALID;
    } else if (sites[moving].kind != kind) return PLACE_INVALID;
    Footprint size = site_size(kind,facing);
    if (!fits(map,size,cell.x,cell.y)) return PLACE_OUTSIDE;
    if (map == TICKI) {
        TickiBank bank = ticki_bank(cell);
        for (int y = cell.y; y < cell.y+size.h; ++y)
            for (int x = cell.x; x < cell.x+size.w; ++x) {
                TickiBank tile = ticki_bank((Cell){x,y});
                if (tile == TICKI_BANK_NONE) return PLACE_OCCUPIED;
                if (tile != bank) return PLACE_OUTSIDE;
            }
    }
    for (int i = 0; i < DEST_LIMIT; ++i) {
        const Site *s = &sites[i];
        if (i == moving || !s->kind) continue;
        if (!belongs(map,s->kind)) return PLACE_INVALID;
        Footprint other = site_size(s->kind,site_flipped(day,map,i));
        if (!fits(map,other,s->x,s->y)) return PLACE_INVALID;
        if (cell.x < s->x+other.w && cell.x+size.w > s->x &&
            cell.y < s->y+other.h && cell.y+size.h > s->y) return PLACE_OCCUPIED;
    }
    return PLACE_OK;
}

bool day_site_place(FirstDay *day, int map, int kind, Cell cell, int moving)
{
    return day_site_place_facing(day,map,kind,cell,moving,site_flipped(day,map,moving));
}

bool day_site_place_facing(FirstDay *day, int map, int kind, Cell cell, int moving, int facing)
{
    if (day_site_check_facing(day,map,kind,cell,moving,facing) != PLACE_OK) return false;
    Site *sites = day->sites[map];
    if (moving == -1) {
        const SiteDef *def = &site_defs[kind];
        moving = free_slot(sites);
        sites[moving] = (Site){.kind=kind, .ticks=kind == SITE_TRAP ? def->seconds*SIM_HZ : 0};
        day->kitchen.coins -= def->price;
    }
    sites[moving].x = cell.x;
    sites[moving].y = cell.y;
    set_facing(day,map,moving,facing);
    return true;
}

static bool timer_valid(const Site *s)
{
    int duration = site_defs[s->kind].seconds * SIM_HZ;
    if (!duration) return !s->ticks && !s->cooldown;
    if (!s->ticks)
        return s->kind != SITE_TRAP && s->cooldown >= 0 && s->cooldown <= ACTIVITY_COOLDOWN_TICKS;
    return !s->cooldown && s->ticks >= -1 && s->ticks <= duration;
}

bool sites_valid(const FirstDay *day)
{
    _Static_assert(DEST_LIMIT == 32, "One bit per destination slot in each facing mask");
    _Static_assert(MEADOW_SIZE >= DEST_SIZE, "Occupancy grid must fit every destination");
    for (int map = 0; map < DESTINATION_COUNT; ++map) {
        int counts[SITE_COUNT] = {0};
        bool used[MEADOW_SIZE][MEADOW_SIZE] = {0};
        for (int i = 0; i < DEST_LIMIT; ++i) {
            const Site *s = &day->sites[map][i];
            int facing = site_flipped(day,map,i);
            if (!s->kind) {
                if (s->x || s->y || s->ticks || s->cooldown || facing) return false;
                continue;
            }
            if (!day_destination_open(day,map) || !belongs(map,s->kind) || !timer_valid(s))
                return false;
            Footprint size = site_size(s->kind,facing);
            if (!fits(map,size,s->x,s->y) || ++counts[s->kind] > site_defs[s->kind].limit) return false;
            for (int y = s->y; y < s->y+size.h; ++y)
                for (int x = s->x; x < s->x+size.w; ++x) {
                    // Legacy sites can span banks. Both cells stay occupied until moved or removed.
                    if (used[y][x] || (map == TICKI && ticki_reserved((Cell){x,y}))) return false;
                    used[y][x] = true;
                }
        }
    }
    return true;
}

static Site *site_by_index(FirstDay *day, int map, int index)
{
    if (!day_destination_open(day,map) || index < 0 || index >= DEST_LIMIT) return NULL;
    Site *s = &day->sites[map][index];
    return belongs(map,s->kind) && timer_valid(s) ? s : NULL;
}

bool day_site_remove(FirstDay *day, int map, int index)
{
    Site *s = site_by_index(day,map,index);
    if (!s || s->cooldown || (s->ticks && s->kind != SITE_TRAP) || s->ticks == -1) return false;
    int price = site_defs[s->kind].price;
    if (day->kitchen.coins < 0 || day->kitchen.coins > INT_MAX-price) return false;
    day->kitchen.coins += price;
    *s = (Site){0};
    set_facing(day,map,index,0);
    return true;
}

bool day_site_start(FirstDay *day, int map, int index)
{
    Site *s = site_by_index(day,map,index);
    if (!s || s->ticks || s->cooldown || !site_defs[s->kind].seconds) return false;
    s->ticks = site_defs[s->kind].seconds * SIM_HZ;
    return true;
}

bool day_site_claim(FirstDay *day, int map, int index, Payout *paid)
{
    Site *s = site_by_index(day,map,index);
    if (!s || s->ticks != -1) return false;
    const SiteDef *def = &site_defs[s->kind];
    Payout p = def->reward;
    if (!day_credit(day,p)) return false;
    s->ticks = s->kind == SITE_TRAP ? def->seconds*SIM_HZ : 0;
    if (s->kind != SITE_TRAP) s->cooldown = ACTIVITY_COOLDOWN_TICKS;
    if (paid) *paid = p;
    return true;
}

bool sites_step(FirstDay *day, int ticks)
{
    if (ticks <= 0) return false;
    bool changed = false;
    for (int map = 0; map < DESTINATION_COUNT; ++map) {
        if (!day_destination_open(day,map)) continue;
        for (int i = 0; i < DEST_LIMIT; ++i) {
            Site *s = &day->sites[map][i];
            if (s->ticks > 0) {
                s->ticks = ticks >= s->ticks ? -1 : s->ticks-ticks;
                if (s->ticks == -1) changed = true;
            } else if (s->cooldown > 0) {
                s->cooldown = ticks >= s->cooldown ? 0 : s->cooldown-ticks;
                if (!s->cooldown) changed = true;
            }
        }
    }
    return changed;
}
