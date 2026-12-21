#include "core/city_internal.h"
#include "core/level.h"
#include "core/scenery.h"

#include <limits.h>
#include <stdlib.h>

// Indices are saved with the fish. Only the original names cycle.
enum { TOWN_NAMES = 128, FRED_NAME = TOWN_NAMES };
static const char *const names[] = {
    "Alba", "Tobin", "Maris", "Cleo", "Nico", "Tess", "Luca", "Inez",
    "Oren", "Mira", "Ravi", "Etta", "Kian", "Zola", "Remy", "Mabel",
    "Sol", "Tamsin", "Otis", "Linnea", "Koa", "Esme", "Rory", "Blythe",
    "Ivo", "Pia", "Ari", "Nell", "Idris", "Faye", "Enzo", "Thea",
    "Orla", "Basil", "Mina", "Reed", "Anya", "Callum", "Maeve", "Theo",
    "Rhea", "Jules", "Suki", "Arlo", "Vera", "Henri", "Lila", "Otto",
    "Cora", "Micah", "Asha", "Milo", "Opal", "Kit", "Tilda", "Ilan",
    "Fern", "Hugo", "Noor", "Ren", "Juno", "Emil", "Greta", "Dev",
    "Jasper", "Elise", "Zeno", "Willa", "Ronan", "June", "Dara", "Mika",
    "Iris", "Omar", "Flora", "Nolan", "Lumi", "Jonas", "Pippa", "Eli",
    "Soren", "Ada", "Ellis", "Rosa", "Dax", "Nina", "Felix", "Ayla",
    "Nils", "Bea", "Amos", "Rina", "Tariq", "Indy", "Vito", "Lena",
    "Ansel", "Nola", "Leif", "Sia", "Kai", "Yara", "Pax", "Lola",
    "Wren", "Adele", "Rio", "Livia", "Maxim", "Naomi", "Lyle", "Della",
    "Sonny", "Frida", "Alden", "Alma", "Ira", "Naya", "Bruno", "Leona",
    "Odin", "Zia", "Ellery", "Celia", "Timo", "Mae", "Ezra", "Lyra",
    [FRED_NAME] = "Fred"
};
enum { NAME_COUNT = sizeof names / sizeof *names };
_Static_assert(!(TOWN_NAMES & (TOWN_NAMES-1)), "Odd name strides require a power of two");

const char *city_first_name(int name)
{
    return (unsigned)name < NAME_COUNT ? names[name] : "";
}

// BBC4 and BBC5 appearance seeds always use the low two bits for these
// four looks, even when later releases add more residents.
enum { LOOK_MASK = 3 };
_Static_assert(CIVILIAN_LOOKS == LOOK_MASK+1, "Preserve the saved four-look mapping");

int city_fish_look(uint32_t appearance)
{
    return appearance & LOOK_MASK;
}

size_t city_home_count(const City *city) { return city ? city->home_count : 0; }

int city_house_kind(CityId id)
{
    // Deal a complete set of silhouettes before repeating. Turn the order
    // and offset the start in later groups so neighboring rows vary as well.
    uint64_t n = id >= CITY_DYNAMIC ? (id-CITY_DYNAMIC)/2 : 0;
    uint64_t group = n/CIVILIAN_STYLES;
    unsigned slot = n%CIVILIAN_STYLES;
    if (group & 1) slot = CIVILIAN_STYLES-1-slot;
    return CIVILIAN_HOME+(int)((slot+group*2)%CIVILIAN_STYLES);
}

int city_next_house_kind(const City *city)
{
    return city_house_kind(city ? city->next_id : CITY_DYNAMIC);
}

size_t city_occupied_homes(const City *city)
{
    size_t count = 0;
    for (size_t i = 0; i < city_home_count(city); ++i)
        count += !city->homes[i].construction;
    return count;
}

const CityHome *city_home(const City *city, size_t index)
{
    return index < city_home_count(city) ? city->homes+index : NULL;
}

// The two IDs in a household are consecutive. Earlier engineering records
// may have been deleted, leaving gaps in the shared ID space.
static CityHome *address(const City *city, CityId id)
{
    if (!city || id < CITY_DYNAMIC) return NULL;
    size_t lo = 0, hi = city->home_count;
    while (lo < hi) {
        size_t mid = lo+(hi-lo)/2;
        CityHome *home = city->homes+mid;
        if (id == home->id || id == home->fish) return home;
        if (id < home->id) hi = mid;
        else lo = mid+1;
    }
    return NULL;
}

const CityHome *city_address(const City *city, CityId id) { return address(city,id); }

static bool same(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }

static bool covers(Cell at, Footprint size, Cell c)
{
    return c.x >= at.x && (int64_t)c.x-at.x < size.w && c.y >= at.y && (int64_t)c.y-at.y < size.h;
}

static bool reserved(const FirstDay *day, Cell c)
{
    if (day_find_at(day,c) >= 0) return true;
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i)
        if (day->clearing[i].kind && same(day->clearing[i].cell,c)) return true;
    return false;
}

// A move may overlap its old address. When validating a save, all four
// cells must already belong to this address in the parcel index.
static PlaceResult site(const City *city, const Town *town, Cell at, CityId id, bool indexed)
{
    if (!town || (unsigned)town->count > MAX_OBJECTS) return PLACE_INVALID;
    if (at.x <= INT_MIN || at.y <= INT_MIN || at.x > INT_MAX-2 || at.y > INT_MAX-2)
        return PLACE_OUTSIDE;
    for (int y = at.y; y <= at.y+1; ++y)
        for (int x = at.x; x <= at.x+1; ++x) {
            Cell c = {x,y};
            if (!city_owned(city,c)) return PLACE_OUTSIDE;
            CityId occupant = city_at(city,c);
            if ((indexed || occupant) && occupant != id) return PLACE_OCCUPIED;
            if (city_paved(city,c) || (town_inside(c) && town->paths[y][x])) return PLACE_PATH;
            if (city_obstacle(city,c) || reserved(city->story,c)) return PLACE_OCCUPIED;
        }
    // Check the supplied Story layout too. An old compact school can grow
    // to the full driving course as soon as a road or decoration is removed.
    for (int i = 0; i < town->count; ++i) {
        Object o = town->objects[i];
        Footprint f = o.kind == BOATING_SCHOOL ? (Footprint){CAMPUS_SIZE,CAMPUS_SIZE} :
                      town_footprint(town,footprints,i);
        if (at.x+1 >= o.x && at.y+1 >= o.y && (int64_t)at.x-o.x < f.w &&
            (int64_t)at.y-o.y < f.h) return PLACE_OCCUPIED;
    }
    return PLACE_OK;
}

static Cell outside(Cell at, Footprint size, int side, int n)
{
    if (side & 1) return (Cell){at.x+n,at.y+(side == 1 ? size.h : -1)};
    return (Cell){at.x+(side == 0 ? size.w : -1),at.y+n};
}

static Cell doorstep(Cell at, int facing, int n)
{
    return outside(at,footprints[CIVILIAN_HOME],facing,n);
}

static bool open_step(const City *city, const Town *town, Cell c, CityId moving)
{
    // A compact school may expand as soon as a road, job or find disappears.
    // Only moving the school itself releases its potential driving course.
    Cell school = city->story->lots[SCHOOL_LOT];
    if (day_placed(city->story,SCHOOL_LOT) && covers(school,(Footprint){CAMPUS_SIZE,CAMPUS_SIZE},c) &&
        (!moving || city_at(city,school) != moving)) return false;
    if (moving && city_at(city,c) == moving) return true;
    // Walkers can cross a ground find, unlike a building footprint.
    return city_step_cost(city,c) && (!town || town_at(town,footprints,c) < 0);
}

bool city_keeps_house_access(const City *city, const Town *town, Cell at, Footprint size, CityId moving)
{
    if (!city_home_count(city)) return true;
    if (size.w <= 0 || size.h <= 0 || at.x == INT_MIN || at.y == INT_MIN ||
        at.x > INT_MAX-size.w || at.y > INT_MAX-size.h) return false;
    // Only houses touching this perimeter and facing it can lose a step.
    for (int side = 0; side < 4; ++side) {
        int length = side & 1 ? size.w : size.h;
        for (int n = 0; n < length; ++n) {
            CityId id = city_at(city,outside(at,size,side,n));
            const CityHome *home = city_address(city,id);
            if (!home || id == moving || home->facing != (side+2)%4) continue;
            Cell a = doorstep(home->at,home->facing,0), b = doorstep(home->at,home->facing,1);
            if ((covers(at,size,a) || !open_step(city,town,a,moving)) &&
                (covers(at,size,b) || !open_step(city,town,b,moving))) return false;
        }
    }
    return true;
}

PlaceResult city_house_check(const City *city, const Town *town, Cell at, int facing, CityId moving)
{
    if (!city || !city->attached || day_housing_status(city->story) != HOUSING_READY ||
        (unsigned)facing > 3) return PLACE_INVALID;
    if (moving) {
        const CityHome *home = city_address(city,moving);
        if (!home || home->id != moving) return PLACE_INVALID;
    } else if (city->next_id < CITY_DYNAMIC || city->next_id > UINT64_MAX-2) return PLACE_FULL;
    PlaceResult result = site(city,town,at,moving,false);
    if (result != PLACE_OK) return result;
    if (!open_step(city,town,doorstep(at,facing,0),moving) &&
        !open_step(city,town,doorstep(at,facing,1),moving)) return PLACE_OCCUPIED;
    return city_keeps_house_access(city,town,at,footprints[CIVILIAN_HOME],moving) ? PLACE_OK : PLACE_OCCUPIED;
}

static bool append(City *city, CityHome home)
{
    if (city->home_count == city->home_capacity) {
        if (city->home_capacity > SIZE_MAX / sizeof(CityHome) / 2) return false;
        size_t cap = city->home_capacity ? 2*city->home_capacity : 16;
        CityHome *homes = realloc(city->homes,cap*sizeof *homes);
        if (!homes) return false;
        city->homes = homes;
        city->home_capacity = cap;
    }
    city->homes[city->home_count++] = home;
    city->next_id = home.fish+1;
    city->expanded_save = true;
    city_house_occupy(city,home.at,home.id);
    return true;
}

static int next_look(const City *city, uint32_t order)
{
    size_t n = city->home_count;
    if (!n) return 0;
    // Choose among the looks missing from this group, using purchase order
    // even if older records left gaps in the IDs. At a boundary, avoid both
    // the last neighbor and starting the next group the same way.
    bool used[CIVILIAN_LOOKS] = {false};
    size_t start = n - n%CIVILIAN_LOOKS;
    if (start == n) {
        used[city_fish_look(city->homes[n-1].appearance)] = true;
        used[city_fish_look(city->homes[n-CIVILIAN_LOOKS].appearance)] = true;
    }
    for (size_t i = start; i < n; ++i) used[city_fish_look(city->homes[i].appearance)] = true;
    int choices[CIVILIAN_LOOKS], count = 0;
    for (int i = 0; i < CIVILIAN_LOOKS; ++i)
        if (!used[i]) choices[count++] = i;
    return choices[cell_hash((int)order,(int)n) % count];
}

static int next_name(const City *city, uint32_t order, int look)
{
    // A legacy fish with look zero keeps its town name and its place in
    // the permutation. Only a newly purchased first Fred skips that cycle.
    size_t first = 0, used = city->home_count;
    while (first < used && city_fish_look(city->homes[first].appearance) != 0) ++first;
    if (first == used) {
        if (!look) return FRED_NAME;
    } else if (city->homes[first].name == FRED_NAME) --used;
    return (int)((order+used*((order >> 16) | 1u)) % TOWN_NAMES);
}

CityId city_house_buy(City *city, const Town *town, Cell at, int facing)
{
    if (city_house_check(city,town,at,facing,0) != PLACE_OK ||
        city->story->kitchen.coins < HOUSE_PRICE) return 0;

    // Keep the original favorite and walking seeds independent of the look.
    static const int favorites[] = {BURGER,SALAD,TOAST};
    CityId id = city->next_id;
    uint32_t order = cell_hash((int)city->seed,(int)(city->seed >> 32));
    uint64_t key = city->seed + id * UINT64_C(0x9e3779b97f4a7c15);
    uint32_t identity = cell_hash((int)key,(int)(key >> 32));
    uint32_t random = cell_hash((int)(key >> 32),(int)key ^ 0x68bc21eb);
    int look = next_look(city,order);
    uint32_t appearance = (identity & ~LOOK_MASK) | look;
    CityHome home = {
        .id=id, .fish=id+1, .at=at, .facing=facing, .construction=HOUSE_BUILD, .rent=HOUSE_RENT,
        .appearance=appearance ? appearance : LOOK_MASK+1, .random=random ? random : 1,
        .name=next_name(city,order,look), .favorite=favorites[identity % 3],
        .phase=HOUSE_SITE, .cell=at, .next=at
    };
    if (!append(city,home)) return 0;
    city->story->kitchen.coins -= HOUSE_PRICE;
    city_houses_replan(city);
    return id;
}

bool city_house_move(City *city, const Town *town, CityId id, Cell at, int facing)
{
    if (!id || city_house_check(city,town,at,facing,id) != PLACE_OK) return false;
    CityHome *home = address(city,id);
    city_house_occupy(city,home->at,0);
    home->at = at;
    home->facing = facing;
    if (home->phase == HOUSE_SITE || home->phase == HOUSE_INSIDE) home->cell = home->next = at;
    city_house_occupy(city,at,id);
    city_houses_replan(city);
    return true;
}

bool city_house_collect(City *city, CityId id, Payout *paid)
{
    CityHome *home = address(city,id);
    Payout rent = {.coins=HOUSE_COINS};
    if (!home || home->id != id || !city->attached || day_housing_status(city->story) != HOUSING_READY ||
        home->construction || home->rent || !day_credit(city->story,rent)) return false;
    home->rent = HOUSE_RENT;
    if (paid) *paid = rent;
    return true;
}

static bool valid(const City *city, const CityHome *h, CityId minimum)
{
    if (h->id < minimum || h->id < CITY_DYNAMIC || h->id > UINT64_MAX-2 || h->fish != h->id+1 ||
        (unsigned)h->facing > 3 || (unsigned)h->construction > HOUSE_BUILD ||
        (unsigned)h->rent > HOUSE_RENT || !h->appearance || !h->random ||
        (unsigned)h->name >= NAME_COUNT ||
        (h->favorite != BURGER && h->favorite != SALAD && h->favorite != TOAST)) return false;
    if (h->construction)
        return h->phase == HOUSE_SITE && h->rent == HOUSE_RENT && !h->elapsed && !h->rest &&
               same(h->cell,h->at) && same(h->next,h->at);
    if (h->phase == HOUSE_INSIDE)
        return (unsigned)h->elapsed < HOUSE_VISIT && !h->rest &&
               same(h->cell,h->at) && same(h->next,h->at);
    // At restore time the parcel index does not yet include this home.
    Footprint size = footprints[CIVILIAN_HOME];
    if (covers(h->at,size,h->cell) || covers(h->at,size,h->next) || !city_step_cost(city,h->cell) ||
        !city_step_cost(city,h->next) || (unsigned)h->rest > 5*SIM_HZ) return false;
    switch (h->phase) {
    case HOUSE_STROLL:
    case HOUSE_RETURN:
        if (same(h->cell,h->next)) return !h->elapsed;
        return (unsigned)h->elapsed < HOUSE_STEP && !h->rest &&
               llabs((int64_t)h->cell.x-h->next.x)+llabs((int64_t)h->cell.y-h->next.y) == 1;
    case HOUSE_ENTER:
    case HOUSE_EXIT:
        return (unsigned)h->elapsed < HOUSE_DOOR && !h->rest && same(h->cell,h->next) &&
               (same(h->cell,doorstep(h->at,h->facing,0)) || same(h->cell,doorstep(h->at,h->facing,1)));
    default:
        return false;
    }
}

bool city_house_restore(City *city, const Town *town, CityHome home)
{
    return city && !city->attached && day_housing_status(city->story) == HOUSING_READY &&
           site(city,town,home.at,0,false) == PLACE_OK && valid(city,&home,city->next_id) &&
           append(city,home);
}

bool city_houses_valid(const City *city, const Town *town)
{
    if (!city || !town || city->home_count > city->home_capacity || city->used > city->reserved)
        return false;
    if (!city->home_count) return true;
    if (!city->homes || !city->expanded_save || day_housing_status(city->story) != HOUSING_READY)
        return false;
    CityId last = city->used ? city->records[city->used-1].id : 0;
    if (last == UINT64_MAX) return false;
    CityId next = last < CITY_DYNAMIC ? CITY_DYNAMIC : last+1;
    for (size_t i = 0; i < city->home_count; ++i) {
        const CityHome *h = city->homes+i;
        if (site(city,town,h->at,h->id,true) != PLACE_OK || !valid(city,h,next)) return false;
        next = h->fish+1;
    }
    return city->next_id == next;
}
