#include "core/day.h"
#include "core/daily.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/quests.h"
#include "core/preferences.h"

#include <limits.h>
#include <string.h>

const char *const resident_names[RESIDENT_COUNT] = {
    "Mr. Krabs", "SpongeBob", "Dave", "Patrick", "Squidward", "Sandy", "Judy", "Harry",
    "Plankton", "Larry", "Mrs. Puff", "Red T119C", "Green T119A", "Blue T119B",
    "Officer Sage", "Officer Coral"
};
const int lot_kinds[LOT_COUNT] = {
    PINEAPPLE, DAVE_HOME, BAKERY, ROCK_HOME, MOAI, NET_STORE, FIELDS_SIGN, TREEDOME, JUDY_HOME,
    HARRY_HOME, MARKET, JUICE_BAR, WANTED_POSTER, BUBBLE_STAND, SIGN, HAMMOCK,
    WISHING_WELL, GLOVE_BALLOON, DUTCHMAN_STATUE, GOLDEN_SPATULA, SPONGEBUCK, ROCKET,
    JELLY_HIVE, LIFEGUARD_TOWER, BEACH_UMBRELLA, MUSSEL_SIGN, MERMAID_STATUE,
    BARNACLE_STATUE, JUKEBOX, GOO_SIGN, CINEMA, CHUM_BUCKET, GYM, BOATING_SCHOOL, PUFF_HOME,
    MUSEUM, CHUMINATOR, WORKSHOP, POLICE_STATION, KELPSHAKE, TICKI_SIGN
};
const int lot_prices[LOT_COUNT] = {
    0, DAVE_PRICE, BAKERY_PRICE, PATRICK_PRICE, SQUIDWARD_PRICE, NET_PRICE,
    200, 1500, 250, 600, 350, 1500, 15, 50, 25, 30,
    45, 25, 90, 120, 75, 100, 40, 60, 15, 30, 80, 80, 50, 200, CINEMA_PRICE, CHUM_PRICE, GYM_PRICE,
    SCHOOL_PRICE, PUFF_PRICE, MUSEUM_PRICE, CHUMINATOR_PRICE, WORKSHOP_PRICE, POLICE_PRICE,
    KELPSHAKE_PRICE, 300
};
const int light_kinds[LIGHT_COUNT] = {
    LANTERN, GAS_LAMP, JACK_LANTERN, TIKI_TORCH, STREET_LIGHT, TWIN_LIGHT, SUNSET_LIGHT
};
const int light_prices[LIGHT_COUNT] = {15,25,15,20,10,20,15};
// The original residential lots precede decor. Plankton lives at his business.
static const int tenants[POSTER_LOT] = {
    SPONGEBOB, DAVE, -1, PATRICK, SQUIDWARD, -1, -1, SANDY, JUDY, HARRY, -1, -1
};
static const int first_meals[RESIDENT_COUNT] = {
    BURGER, SALAD, BURGER, BURGER, SALAD, SALAD, BURGER, SALAD, TOAST, SALAD, SALAD,
    [BOT_RED]=TOAST, [BOT_GREEN]=TOAST, [BOT_BLUE]=TOAST,
    [OFFICER_TALL]=SALAD, [OFFICER_SHORT]=BURGER
};
static const int rent_ticks[RESIDENT_COUNT] = {
    0, RENT_TICKS, DAVE_RENT_TICKS, PATRICK_RENT_TICKS, SQUIDWARD_RENT_TICKS,
    21600 * SIM_HZ, 10800 * SIM_HZ, 10800 * SIM_HZ, [LARRY]=GYM_RENT_TICKS, [PUFF]=PUFF_RENT_TICKS,
    [BOT_RED]=WORKSHOP_RENT_TICKS,
    [OFFICER_TALL]=POLICE_RENT_TICKS, [OFFICER_SHORT]=POLICE_RENT_TICKS
};
static const int plot_wishes[PLOT_COUNT + 1] = {
    [6] = 25, 40, 55, 75, 100, 125, 150
};

enum { BOTH_CROPS = 3, COLLECTED_BURGER = 32 };
enum { CENTER = 0x0660, ALL_SECTORS = 0xffff };
_Static_assert(TOWN_SIZE == 4 * DAY_EDGE, "Expected four sectors per side");

void day_init(FirstDay *day)
{
    *day = (FirstDay){
        .name = "Bikini Bottom",
        .opening = {{12,14}, {14,10}, {20,13}, {23,15}, {23,16}, {24,16}},
        .sectors = CENTER,
        .rent = RENT_TICKS, .dave_rent = DAVE_RENT_TICKS,
        .patrick_rent = PATRICK_RENT_TICKS, .squidward_rent = SQUIDWARD_RENT_TICKS,
        .larry_rent = GYM_RENT_TICKS, .puff_rent = PUFF_RENT_TICKS,
        .workshop_rent = WORKSHOP_RENT_TICKS,
        .police_rent = {POLICE_RENT_TICKS, POLICE_RENT_TICKS},
        .jelly = 10, .random = 4173
    };
    for (int i = 0; i < LOT_COUNT; ++i) day->lots[i] = (Cell){-1,-1};
    for (int i = 0; i < EXTRA_PLOTS; ++i) day->extra_plots[i] = (Cell){-1,-1};
    for (int i = 0; i < RESIDENT_COUNT; ++i) day->wishes[i].food = first_meals[i];
    for (int i = SANDY; i <= HARRY; ++i) day->new_rent[i-SANDY] = rent_ticks[i];
    kitchen_init(&day->kitchen);
}

bool day_placed(const FirstDay *day, int lot)
{
    return lot >= 0 && lot < LOT_COUNT && day->lots[lot].x >= 0;
}

bool day_built(const FirstDay *day, int lot)
{
    return day_placed(day, lot) && !day->construction[lot];
}

int build_ticks(int lot)
{
    static const int seconds[LOT_COUNT] = {
        [PINEAPPLE_LOT]=30, [DAVE_LOT]=45, [BAKERY_LOT]=60,
        [PATRICK_LOT]=300, [SQUIDWARD_LOT]=300, [NET_LOT]=120,
        [SANDY_LOT]=600, [JUDY_LOT]=120, [HARRY_LOT]=180,
        [MARKET_LOT]=120, [JUICE_LOT]=300, [CINEMA_LOT]=600, [CHUM_LOT]=300, [GYM_LOT]=600,
        [SCHOOL_LOT]=600, [PUFF_LOT]=600, [MUSEUM_LOT]=600, [CHUMINATOR_LOT]=300,
        [WORKSHOP_LOT]=600, [POLICE_LOT]=300, [KELPSHAKE_LOT]=300
    };
    return lot >= 0 && lot < LOT_COUNT ? seconds[lot] * SIM_HZ : 0;
}

int day_tenant(int lot)
{
    if (lot == CHUM_LOT) return PLANKTON;
    if (lot == GYM_LOT) return LARRY;
    if (lot == PUFF_LOT) return PUFF;
    if (lot == WORKSHOP_LOT) return BOT_RED;
    if (lot == POLICE_LOT) return OFFICER_TALL;
    return lot >= 0 && lot < POSTER_LOT ? tenants[lot] : -1;
}

int day_home_lot(int who)
{
    if (who == PLANKTON) return CHUM_LOT;
    if (who == LARRY) return GYM_LOT;
    if (who == PUFF) return PUFF_LOT;
    if (is_bot(who)) return WORKSHOP_LOT;
    if (is_officer(who)) return POLICE_LOT;
    if (who < 0 || who >= RESIDENT_COUNT) return -1;
    for (int i = 0; i < POSTER_LOT; ++i)
        if (tenants[i] == who) return i;
    return -1;
}

int day_lot_index(const FirstDay *day, int lot)
{
    if (!day_placed(day, lot)) return -1;
    int index = DAY_OPENING;
    for (int i = 0; i < lot; ++i) index += day_placed(day, i);
    return index;
}

int day_fulfilled(const FirstDay *day)
{
    int total = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        int served = day->wishes[i].served;
        if (served > INT_MAX - total) return INT_MAX;
        if (served > 0) total += served;
    }
    return total;
}

static bool growth_started(const FirstDay *day)
{
    return day_present(day, PATRICK) && day_present(day, SQUIDWARD);
}

int day_plot_limit(const FirstDay *day)
{
    // Later neighbors don't bypass the post-arrival delivery milestones.
    int limit = START_PLOTS + day_present(day,PATRICK) + day_present(day,SQUIDWARD);
    if (growth_started(day))
        while (limit < PLOT_COUNT && day->growth_orders >= plot_wishes[limit + 1]) ++limit;
    return limit;
}

int day_next_plot_wishes(const FirstDay *day)
{
    int limit = day_plot_limit(day);
    if (limit == PLOT_COUNT || !growth_started(day)) return 0;
    return plot_wishes[limit + 1];
}

int day_slots(const FirstDay *day, Station station)
{
    if (station == FARM) {
        int n = 0;
        while (n < EXTRA_PLOTS && day->extra_plots[n].x >= 0) ++n;
        return START_PLOTS + n;
    }
    int limit = day_plot_limit(day);
    int upgrades = (limit >= 5) + (limit >= 8) + (limit >= 12);
    int bonus = 0;
    for (int i = 0; i < LEVEL_JOB_COUNT; ++i)
        if (level_jobs[i].station == station && day_level_job(day,i)) ++bonus;
    if (station == GRILL) return 2 + (limit >= 4) + upgrades + bonus;
    if (station == OVEN && day_built(day, BAKERY_LOT)) return 3 + upgrades + bonus;
    if (station == HOME_KITCHEN && day_built(day, NET_LOT)) {
        int neighbors = day_population(day) - 5;
        int slots = 1 + (day->jelly_toast_made == 1) + (neighbors > 0 ? neighbors : 0)
                    + (day->growth_orders >= HOME_WISHES);
        return slots < HOME_COUNT ? slots : HOME_COUNT;
    }
    if (station == FRUIT && day_built(day,MARKET_LOT)) return FRUIT_COUNT + bonus;
    if (station == JUICER && day_built(day,JUICE_LOT)) return JUICER_COUNT + bonus;
    if (station == SHAKE_BAR && day_built(day,KELPSHAKE_LOT)) return SHAKE_COUNT;
    if (station == CHUM_MILL && day_built(day,CHUMINATOR_LOT)) return MILL_COUNT;
    if (station == CHUM_GRILL && day_built(day,CHUM_LOT) && day_built(day,CHUMINATOR_LOT))
        return CHUM_GRILL_COUNT + bonus;
    return 0;
}

int day_stock_limit(const FirstDay *day, int food)
{
    if (!day || food < 0 || food >= FOOD_COUNT) return 0;
    return stock_limit(food,day_slots(day,recipes[food].station));
}

bool day_batch_fits(const FirstDay *day, int food)
{
    if (!day || food < 0 || food >= FOOD_COUNT) return false;
    return batch_fits(&day->kitchen,food,day_slots(day,recipes[food].station));
}

static bool station_open(const FirstDay *day, Station station)
{
    return day && (unsigned)station < STATION_COUNT && day_built(day,PINEAPPLE_LOT) &&
           day_slots(day,station) > 0;
}

int day_plot_price(const FirstDay *day)
{
    static const int prices[EXTRA_PLOTS] = {25,50,75,100,150,200,250,300,400};
    int purchased = day_slots(day, FARM) - START_PLOTS;
    return purchased == EXTRA_PLOTS ? 0 : prices[purchased];
}

static bool slot_open(const FirstDay *day, int slot)
{
    if (!day_built(day, PINEAPPLE_LOT) || slot < 0 || slot >= JOB_COUNT) return false;
    Station station = job_station(slot);
    int count = day_slots(day, station);
    for (int i = 0; i < count; ++i)
        if (job_slot(station, i) == slot) return true;
    return false;
}

bool day_owned(const FirstDay *day, Cell cell)
{
    if (!town_inside(cell)) return false;
    int sector = cell.x / DAY_EDGE + 4 * (cell.y / DAY_EDGE);
    return (day->sectors & (1 << sector)) != 0;
}

static int clear_bit(const FirstDay *day, Cell cell, int part)
{
    if (!day || part < 0 || part > 1 || !day_owned(day, cell)) return -1;
    return 2 * (cell.y * TOWN_SIZE + cell.x) + part;
}

bool day_cleared(const FirstDay *day, Cell cell, int part)
{
    int bit = clear_bit(day, cell, part);
    return bit >= 0 && (day->cleared[bit / 8] & (1u << (bit % 8)));
}

bool day_clear(FirstDay *day, Cell cell, int part)
{
    int bit = clear_bit(day, cell, part);
    if (bit < 0) return false;
    unsigned char mask = (unsigned char)(1u << (bit % 8));
    if (day->cleared[bit / 8] & mask) return false;
    day->cleared[bit / 8] |= mask;
    return true;
}

bool day_has_cleared(const FirstDay *day)
{
    if (!day) return false;
    for (int i = 0; i < DAY_CLEAR_BYTES; ++i)
        if (day->cleared[i]) return true;
    return false;
}

// bp_1.json debris: cost, seconds, XP and possible jelly range.
static ClearOffer debris(Kind kind)
{
    switch (kind) {
    case SPROUT: return (ClearOffer){5,15,5,0,1}; // 4005
    case SEA_GRASS: case FLOWERS: case CUP_FLOWER:
        return (ClearOffer){5,30,5,0,0}; // 4027, 4028
    case SEAWEED: return (ClearOffer){25,60,5,0,1}; // 4002
    case SEA_BULB: return (ClearOffer){25,60,5,0,3}; // 4007
    case BLUE_ROCK: case PURPLE_ROCK: case PINK_CORAL: case REEF: case FAN_CORAL:
    case ORANGE_CORAL: case BLUE_CORAL: case BLUE_SPIRE: case OLIVE_CORAL:
    case KELP_ROCK: case BLOOM_ROCK: case REEF_ARCH:
        return (ClearOffer){25,300,25,0,0}; // 4016
    case SHELL: case CLAM: return (ClearOffer){50,600,25,0,1}; // 4014
    case BLUE_WEED: case AQUA_WEED: return (ClearOffer){50,600,25,0,0}; // 4010, 4033
    case DARK_KELP: return (ClearOffer){100,300,25,0,3}; // 4044
    case LIME_LETTUCE: case TEAL_WEED: case KELP: case AMBER_KELP:
        return (ClearOffer){100,1800,25,0,0}; // 4019, 4021, 4022, 4024
    case BROAD_LEAF: return (ClearOffer){100,6000,25,0,3}; // 4009
    case DRIFTWOOD: return (ClearOffer){200,7200,100,0,10}; // 4029
    case TALL_KELP: case FOREST_KELP: return (ClearOffer){250,43200,100,0,10}; // 4011, 4013
    default: return (ClearOffer){0};
    }
}

ClearOffer day_clear_offer(const FirstDay *day, Kind kind)
{
    ClearOffer offer = debris(kind);
    if (offer.cost && !day_has_cleared(day)) return (ClearOffer){5,0,5,1,2}; // 4095
    return offer;
}

int day_clearing(const FirstDay *day, Cell cell, int part)
{
    if (clear_bit(day, cell, part) < 0) return -1;
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        const ClearingJob *j = &day->clearing[i];
        if (j->kind && j->part == part && j->cell.x == cell.x && j->cell.y == cell.y)
            return i;
    }
    return -1;
}

// Exclude the outer column before horizontal shifts to prevent row wrap.
static int neighbors(int mask)
{
    return ((mask & 0x7777) << 1) | ((mask & 0xeeee) >> 1) |
           ((mask & 0x0fff) << 4) | ((mask & 0xfff0) >> 4);
}

bool day_adjacent(const FirstDay *day, int sector)
{
    return sector >= 0 && sector < 16 &&
           (neighbors(day->sectors) & ~day->sectors & (1 << sector)) != 0;
}

int day_expansions(const FirstDay *day)
{
    int count = 0;
    for (int bits = day->sectors & (ALL_SECTORS ^ CENTER); bits; bits &= bits - 1)
        ++count;
    return count;
}

int day_price(const FirstDay *day)
{
    // Desktop adaptation of Terrain.csv and TerrainSlots multipliers.
    static const int prices[] = {10, 50, 160, 240, 400, 700, 1200};
    int count = day_expansions(day);
    return count == 12 ? 0 : prices[count < 6 ? count : 6];
}

bool day_expand(FirstDay *day, int sector)
{
    if (!day_built(day, BAKERY_LOT) || !day_adjacent(day, sector)) return false;
    int price = day_price(day);
    if (!price || day->kitchen.coins < price) return false;
    FirstDay next = *day;
    next.kitchen.coins -= price;
    // Quest 40039 pays only after the first purchase.
    if (day->sectors == CENTER && !day_credit(&next, (Payout){10,25,0})) return false;
    next.sectors |= 1 << sector;
    *day = next;
    return true;
}

static bool valid_sectors(const FirstDay *day)
{
    if (day->sectors == CENTER) return true;
    if (!day_built(day, BAKERY_LOT)) return false;
    int reached = CENTER;
    for (;;) {
        int more = neighbors(reached) & day->sectors & ~reached;
        if (!more) return reached == day->sectors;
        reached |= more;
    }
}

int light_type(int kind)
{
    for (int i = 0; i < LIGHT_COUNT; ++i)
        if (light_kinds[i] == kind) return i;
    return -1;
}

int day_lights(const FirstDay *day)
{
    int n = 0;
    while (n < LIGHT_LIMIT && day->lights[n].kind) ++n;
    return n;
}

static bool starter_road(Cell cell)
{
    return (cell.y == 19 && cell.x >= 10 && cell.x <= 25) ||
           (cell.x == 18 && cell.y >= 11 && cell.y <= 24);
}

static bool road_changed(const FirstDay *day, Cell cell)
{
    int bit = cell.y * TOWN_SIZE + cell.x;
    return day->paving[bit / 8] & (1u << (bit % 8));
}

static bool paved_at(const FirstDay *day, Cell cell)
{
    return starter_road(cell) != road_changed(day, cell);
}

int day_lot_facing(const FirstDay *day, int lot)
{
    if (lot < 0 || lot >= LOT_COUNT) return 0;
    uint64_t bit = UINT64_C(1) << lot;
    return (day->lot_flips & bit ? 1 : 0) | (day->lot_backs & bit ? 2 : 0);
}

static void set_lot_facing(FirstDay *day, int lot, int facing)
{
    uint64_t bit = UINT64_C(1) << lot;
    day->lot_flips = (day->lot_flips & ~bit) | (facing & 1 ? bit : 0);
    day->lot_backs = (day->lot_backs & ~bit) | (facing & 2 ? bit : 0);
}

static bool valid_facing(int kind, int facing)
{
    return facing == 0 || (facing == 1 && catalog_flippable(kind)) ||
           ((facing == 2 || facing == 3) && catalog_rotatable(kind));
}

static PlaceResult check_site(const FirstDay *day, const Town *town, Object object,
                              int moving, int flipped, bool campus)
{
    if (object.kind < 0 || object.kind >= MAX_KINDS ||
        !valid_facing(object.kind, flipped)) return PLACE_INVALID;
    Footprint f = campus ? (Footprint){CAMPUS_SIZE,CAMPUS_SIZE} : oriented(footprints[object.kind], flipped);
    PlaceResult result = town_check_footprint(town, footprints, object, moving, f);
    if (result != PLACE_OK) return result;
    if (moving >= 0 && town->objects[moving].kind != object.kind) return PLACE_INVALID;
    for (int y = object.y; y < object.y + f.h; ++y)
        for (int x = object.x; x < object.x + f.w; ++x)
            if (!day_owned(day, (Cell){x,y})) return PLACE_OUTSIDE;
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        const ClearingJob *j = &day->clearing[i];
        if (j->kind && j->cell.x >= object.x && j->cell.x < object.x + f.w &&
            j->cell.y >= object.y && j->cell.y < object.y + f.h) return PLACE_OCCUPIED;
    }
    return PLACE_OK;
}

// Reconstruct legacy lots at catalog size first. Only the complete layout
// tells us whether the circuit fits without displacing a neighbor or road.
bool day_reserve_campus(const FirstDay *day, Town *town)
{
    if (town->expanded_index_plus1) return false;
    int i = day_lot_index(day,SCHOOL_LOT);
    if (i < 0 || i >= town->count || town->objects[i].kind != BOATING_SCHOOL ||
        check_site(day,town,town->objects[i],i,town->flipped[i],true) != PLACE_OK) return false;
    town->expanded_index_plus1 = i+1;
    town->expanded_size = (Footprint){CAMPUS_SIZE,CAMPUS_SIZE};
    return true;
}

bool day_road(FirstDay *day, Town *town, Cell cell, bool paved)
{
    if (!day_built(day, PINEAPPLE_LOT) || !day_owned(day, cell) ||
        paved_at(day, cell) == paved ||
        day_clearing(day, cell, 0) >= 0 || day_clearing(day, cell, 1) >= 0 ||
        !town_path(town, footprints, cell, paved)) return false;
    int bit = cell.y * TOWN_SIZE + cell.x;
    day->paving[bit / 8] ^= (unsigned char)(1u << (bit % 8));
    if (!paved) day_reserve_campus(day,town);
    return true;
}

bool day_roads_restore(FirstDay *day, Town *town, const unsigned char paving[ROAD_BYTES])
{
    if (!day_built(day, PINEAPPLE_LOT)) return false;
    FirstDay next = *day;
    memcpy(next.paving, paving, ROAD_BYTES);
    Town rebuilt;
    if (!day_town(&next, &rebuilt) || (town->expanded_index_plus1 && !rebuilt.expanded_index_plus1))
        return false;
    *town = rebuilt;
    *day = next;
    return true;
}

bool day_town(const FirstDay *day, Town *town)
{
    _Static_assert(DAY_OPENING+LOT_COUNT+EXTRA_PLOTS+TREE_LIMIT+LIGHT_LIMIT <= MAX_OBJECTS,
                   "Story capacity");
    static const int kinds[DAY_OPENING] = {
        KRUSTY_KRAB, CONE_HOME, SEED_SHOP, GARDEN, GARDEN, GARDEN
    };
    if (!valid_sectors(day)) return false;
    _Static_assert(LOT_COUNT <= sizeof day->lot_flips * CHAR_BIT, "Extend saved facing mask");
    if ((day->lot_flips | day->lot_backs) & ~(UINT64_MAX >> (64 - LOT_COUNT))) return false;
    if (((unsigned)day->opening_flips | day->opening_backs) >= (1u << DAY_OPENING)) return false;
    Town next = {0};
    for (int y = 0; y < TOWN_SIZE; ++y) {
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Cell cell = {x, y};
            bool changed = road_changed(day, cell);
            if (changed && (!day_built(day, PINEAPPLE_LOT) || !day_owned(day, cell))) return false;
            next.paths[y][x] = starter_road(cell) != changed;
        }
    }
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        Cell c = day->clearing[i].cell;
        if (day->clearing[i].kind && (!day_owned(day, c) || next.paths[c.y][c.x])) return false;
    }
    for (int i = 0; i < DAY_OPENING + LOT_COUNT; ++i) {
        bool opening = i < DAY_OPENING;
        Cell c = opening ? day->opening[i] : day->lots[i - DAY_OPENING];
        int flipped = opening ? ((day->opening_flips >> i) & 1) |
                                (day->opening_backs & (1u << i) ? 2 : 0)
                              : day_lot_facing(day, i - DAY_OPENING);
        if (!opening && c.x == -1 && c.y == -1) {
            if (flipped) return false;
            continue;
        }
        Object o = {opening ? kinds[i] : lot_kinds[i - DAY_OPENING], c.x, c.y};
        if (check_site(day, &next, o, -1, flipped, false) != PLACE_OK) return false;
        next.flipped[next.count] = (unsigned char)flipped;
        next.objects[next.count++] = o;
    }
    int purchased = day_slots(day, FARM) - START_PLOTS;
    if (START_PLOTS + purchased > day_plot_limit(day)) return false;
    for (int i = 0; i < EXTRA_PLOTS; ++i) {
        Cell c = day->extra_plots[i];
        if (i >= purchased) {
            if (c.x != -1 || c.y != -1) return false;
            continue;
        }
        Object o = {GARDEN, c.x, c.y};
        if (day_check(day, &next, o, -1) != PLACE_OK) return false;
        next.objects[next.count++] = o;
    }
    if (!orchard_valid(day)) return false;
    for (int i = 0; i < TREE_LIMIT && day->trees[i].kind; ++i) {
        FruitTree tree = day->trees[i];
        Object o = {tree.kind,tree.x,tree.y};
        if (day_check(day,&next,o,-1) != PLACE_OK) return false;
        next.objects[next.count++] = o;
    }
    int lights = day_lights(day);
    _Static_assert(LIGHT_LIMIT < 32, "Extend light facing mask");
    if (day->light_flips >> lights) return false;
    if (lights && !day_built(day,PINEAPPLE_LOT)) return false;
    for (int i = 0; i < LIGHT_LIMIT; ++i) {
        Object o = day->lights[i];
        int mode = day->light_modes[i];
        if (i >= lights) {
            if (o.kind || o.x || o.y || mode) return false;
            continue;
        }
        bool flipped = day->light_flips & (UINT32_C(1) << i);
        if (light_type(o.kind) < 0 || mode < 0 || mode > 10 ||
            day_check_facing(day,&next,o,-1,flipped) != PLACE_OK) return false;
        next.flipped[next.count] = flipped;
        next.light_mode[next.count] = (unsigned char)mode;
        next.objects[next.count++] = o;
    }
    day_reserve_campus(day,&next);
    *town = next;
    return true;
}

static int rent_timer(const FirstDay *day, int who)
{
    switch (who) {
    case SPONGEBOB: return day->rent;
    case DAVE: return day->dave_rent;
    case PATRICK: return day->patrick_rent;
    case SQUIDWARD: return day->squidward_rent;
    case SANDY: case JUDY: case HARRY: return day->new_rent[who-SANDY];
    case LARRY: return day->larry_rent;
    case PUFF: return day->puff_rent;
    case BOT_RED: return day->workshop_rent;
    case OFFICER_TALL: case OFFICER_SHORT: return day->police_rent[who-OFFICER_TALL];
    default: return 0;
    }
}

static void set_rent(FirstDay *day, int who, int ticks)
{
    switch (who) {
    case SPONGEBOB: day->rent = ticks; break;
    case DAVE: day->dave_rent = ticks; break;
    case PATRICK: day->patrick_rent = ticks; break;
    case SQUIDWARD: day->squidward_rent = ticks; break;
    case SANDY: case JUDY: case HARRY: day->new_rent[who-SANDY] = ticks; break;
    case LARRY: day->larry_rent = ticks; break;
    case PUFF: day->puff_rent = ticks; break;
    case BOT_RED: day->workshop_rent = ticks; break;
    case OFFICER_TALL: case OFFICER_SHORT: day->police_rent[who-OFFICER_TALL] = ticks; break;
    }
}

// A lesson queues a matching *next* wish, never replacing an existing meal
// or restarting its hunger clock. Product IDs survive changes in menu order.
static const struct { Resident teacher; Food wish, result; } lessons[] = {
    {KRABS, TOAST, CROUTONS}, {SPONGEBOB, TOAST, SEA_SIR_SALAD}
};
enum { LESSONS = sizeof lessons / sizeof lessons[0] };
_Static_assert(LESSONS == sizeof ((FirstDay *)0)->learned / sizeof(int), "Update saved lessons");

bool day_learned(const FirstDay *day, int product)
{
    for (int i = 0; i < LESSONS; ++i)
        if (product > 0 && day->learned[i] == product) return true;
    return false;
}

static int lesson_for(const FirstDay *day, int who)
{
    if (!day_built(day,BAKERY_LOT)) return -1;
    for (int i = 0; i < LESSONS; ++i) {
        if (day->learned[i]) continue;
        if ((int)lessons[i].teacher != who) return -1;
        if (lessons[i].result == SEA_SIR_SALAD && !day->croutons_made) return -1;
        return i;
    }
    return -1;
}

static bool lessons_valid(const FirstDay *day)
{
    for (int i = 0; i < LESSONS; ++i) {
        if (!day->learned[i]) continue;
        if (!day_built(day,BAKERY_LOT) || day->learned[i] != recipes[lessons[i].result].did ||
            !day->wishes[lessons[i].teacher].served || (i && !day->learned[i-1])) return false;
    }
    return day->croutons_made >= 0 && day->salads_made >= 0 &&
           (!day->croutons_made || day_learned(day,recipes[CROUTONS].did)) &&
           (!day_learned(day,recipes[SEA_SIR_SALAD].did) || day->croutons_made) &&
           (!day->salads_made || day_learned(day,recipes[SEA_SIR_SALAD].did));
}

bool day_recipe(const FirstDay *day, int food)
{
    if (food >= LETTUCE && food <= BUN) return true;
    if (food == TOAST) return day_built(day,BAKERY_LOT);
    if (food == FOOD_KELP) return day_built(day,NET_LOT);
    if (food == KELP_SHAKE) return day_built(day,KELPSHAKE_LOT);
    if (food == CROUTONS || food == SEA_SIR_SALAD) return day_learned(day,recipes[food].did);
    if (food == CHUM_CHUNKS || food == CHUM_PATTY || food == CHUM_BURGER)
        return day_built(day,CHUMINATOR_LOT);
    if (food == LEMON) return day_trees(day,LEMON_TREE) > 0;
    if (food == FOOD_LIME) return day_trees(day,LIME_TREE) > 0;
    if (recipe_drink(food)) {
        if (!day_built(day,JUICE_LOT)) return false;
        if (food == LEMONADE) return day_recipe(day,LEMON);
        if (food == LIMEADE) return day_recipe(day,FOOD_LIME);
        if (food == CITRUS_SLURVEY) return day_recipe(day,LEMON) && day_recipe(day,FOOD_LIME);
        if (food == ORANGE_NUT)
            return day_trees(day,ORANGE_TREE) > 0 && town_level(day->kitchen.xp).number >= 8;
        return true;
    }
    if (!day_built(day, NET_LOT)) return false;
    if (food == APPLE || food == FOOD_ORANGE) return day_built(day,MARKET_LOT);
    return food == JELLIED_TOAST ||
           (food == JELLY_PATTY && day->jelly_toast_made == 1);
}

enum { SQUIDWARD_UNIT = 3016, PLANKTON_UNIT = 3052 };

bool unit_accepts_food(int unit_id, int food)
{
    if (!wish_food(food)) return false;
    if (food == KELP_SHAKE)
        return unit_id == resident_unit(DAVE) || unit_id == resident_unit(SPONGEBOB) ||
               unit_id == resident_unit(PATRICK);
    if (unit_id >= resident_unit(BOT_RED) && unit_id <= resident_unit(BOT_BLUE))
        return food == TOAST || food == CHUM_BURGER;
    if (food == CHUM_BURGER) return unit_id == PLANKTON_UNIT;
    if (unit_id == SQUIDWARD_UNIT || unit_id == PLANKTON_UNIT)
        return food != BURGER && food != JELLY_PATTY;
    return true;
}

// Resources.csv fullness in seconds, before the 1–3 second wish delay.
static const int fullness[FOOD_COUNT] = {
    [BURGER]=360, [SALAD]=315, [TOAST]=240, [JELLIED_TOAST]=240, [JELLY_PATTY]=240,
    [APPLE_JUICE]=360, [ORANGE_JUICE]=420, [SEA_SIR_SALAD]=1620, [CHUM_BURGER]=240,
    [LEMONADE]=480, [LIMEADE]=864, [ORANGE_NUT]=600, [CITRUS_SLURVEY]=21600,
    [KELP_SHAKE]=240
};

static bool eligible_meal(const FirstDay *day, int who, int food)
{
    // Older slots can contain playable meals outside today's ordinary pool.
    // The preference table only affects the next roll, never an existing cloud.
    return unit_accepts_food(resident_unit(who), food) && day_recipe(day, food);
}

static bool new_lot_allowed(const FirstDay *day, int lot)
{
    if (lot == POLICE_LOT)
        return day_built(day,BAKERY_LOT) && town_level(day->kitchen.xp).number >= 4;
    if (lot == CINEMA_LOT || lot == SCHOOL_LOT)
        return day_built(day,BAKERY_LOT) && town_level(day->kitchen.xp).number >= 5;
    if (lot == PUFF_LOT) return day_built(day,SCHOOL_LOT);
    if (lot == MUSEUM_LOT) return day_built(day,PUFF_LOT);
    if (lot == CHUMINATOR_LOT) return day_built(day,CHUM_LOT);
    if (lot == KELPSHAKE_LOT) return day_built(day,CHUM_LOT) && day->kelp_harvests > 0;
    if (lot == WORKSHOP_LOT)
        return day_built(day,CHUM_LOT) && day_built(day,CHUMINATOR_LOT) &&
               day->chum_served == 1 && day->lab_done > 0 && day->work_done[PLANKTON] > 0;
    if (lot == CHUM_LOT)
        return day_built(day,NET_LOT) && (day->harvests & COLLECTED_BURGER);
    if (lot == LAGOON_LOT) return day_built(day,NET_LOT);
    if (lot == TICKI_LOT) return day_built(day,FIELDS_LOT);
    if (lot == GYM_LOT) return day->larry_met == 1 && day_built(day,LAGOON_LOT);
    if (lot >= POSTER_LOT && lot < LOT_COUNT) return day_built(day,PINEAPPLE_LOT);
    if (!day_built(day,NET_LOT)) return false;
    int population = day_population(day) - day_built(day,lot);
    int level = town_level(day->kitchen.xp).number;
    switch (lot) {
    case FIELDS_LOT: return day->fishing_done > 0;
    case SANDY_LOT: return day_expansions(day) >= 2;
    case JUDY_LOT: return population >= 5 && level >= 4;
    case HARRY_LOT: return population >= 6 && level >= 5;
    case MARKET_LOT: return true;
    case JUICE_LOT: return day_built(day,MARKET_LOT);
    default: return false;
    }
}

static bool lot_allowed(const FirstDay *day, int lot)
{
    if (lot >= FIELDS_LOT) return new_lot_allowed(day,lot);
    if (lot == PINEAPPLE_LOT) return true;
    if (lot == BAKERY_LOT) return day->wishes[DAVE].served > 0;
    if (lot == NET_LOT) return growth_started(day);
    if (lot == PATRICK_LOT || lot == SQUIDWARD_LOT)
        return day_expansions(day) && day_has_cleared(day);
    if (lot != DAVE_LOT || !day_built(day, PINEAPPLE_LOT) ||
        (day->harvests & BOTH_CROPS) != BOTH_CROPS)
        return false;
    // Dave can arrive while the burger cooks. After moving in he may have eaten it.
    if (day_built(day, DAVE_LOT)) return true;
    for (int i = 0; i < JOB_COUNT; ++i)
        if (day->kitchen.jobs[i].food == BURGER) return true;
    return day->kitchen.stock[BURGER] > 0;
}

const Payout larry_gift = {100,25,1};

bool day_larry_trained(const FirstDay *day)
{
    return day->work_done[LARRY] > 0 || day->beach.done[LIFEGUARD-1] > 0 ||
           day->beach.done[CONTEST-1] > 0;
}

static bool larry_goal(const FirstDay *day)
{
    return day_built(day,GYM_LOT) && day->wishes[LARRY].served > 0 && day_larry_trained(day);
}

bool day_larry_ready(const FirstDay *day)
{
    return day && !day->larry_reward && larry_goal(day);
}

bool day_larry_claim(FirstDay *day, Payout *paid)
{
    if (!day_larry_ready(day) || !day_credit(day,larry_gift)) return false;
    day->larry_reward = 1;
    if (paid) *paid = larry_gift;
    return true;
}

const Payout puff_gift = {100,25,1};

static bool puff_goal(const FirstDay *day)
{
    return day_built(day,PUFF_LOT) && day->wishes[PUFF].served > 0 &&
           day->school.done[DRIVING-1] > 0;
}

bool day_puff_ready(const FirstDay *day)
{
    return day && !day->puff_reward && puff_goal(day);
}

bool day_puff_claim(FirstDay *day, Payout *paid)
{
    if (!day_puff_ready(day) || !day_credit(day,puff_gift)) return false;
    day->puff_reward = 1;
    if (paid) *paid = puff_gift;
    return true;
}

const Payout police_gift = {100,25,1};

static bool police_goal(const FirstDay *day)
{
    return day_built(day,POLICE_LOT) && day->wishes[OFFICER_TALL].served > 0 &&
           day->wishes[OFFICER_SHORT].served > 0 &&
           (day->work_done[OFFICER_TALL] > 0 || day->work_done[OFFICER_SHORT] > 0);
}

bool day_police_ready(const FirstDay *day)
{
    return day && !day->police_reward && police_goal(day);
}

bool day_police_claim(FirstDay *day, Payout *paid)
{
    if (!day_police_ready(day) || !day_credit(day,police_gift)) return false;
    day->police_reward = 1;
    if (paid) *paid = police_gift;
    return true;
}

const Payout kelp_gift = {100,25,1};

static bool kelp_goal(const FirstDay *day)
{
    return day_built(day,KELPSHAKE_LOT) && day->shakes_made >= 2 && day->shakes_served >= 2 &&
           day->kelp_furry == 1 && day->kelp_recovered == 1;
}

bool day_kelp_ready(const FirstDay *day)
{
    return day && !day->kelp_reward && kelp_goal(day);
}

bool day_kelp_claim(FirstDay *day, Payout *paid)
{
    if (!day_kelp_ready(day) || !day_credit(day,kelp_gift)) return false;
    day->kelp_reward = 1;
    if (paid) *paid = kelp_gift;
    return true;
}

static bool kelp_valid(const FirstDay *day)
{
    const Kitchen *k = &day->kitchen;
    if (day->kelp_harvests < 0 || day->shakes_made < 0 || day->shakes_served < 0 ||
        (day->kelp_harvests && !day_recipe(day,FOOD_KELP)) ||
        (day->shakes_made && !day_recipe(day,KELP_SHAKE)) ||
        (unsigned)day->kelp_furry > 1 || (unsigned)day->kelp_recovered > 1 ||
        (unsigned)day->kelp_reward > 1 || (day->kelp_reward && !kelp_goal(day)) ||
        day->kelp_furry != (day->kelp_recovered || day->fur_ticks[DAVE])) return false;

    // Sales and discards can reduce stock. Live batches already spent their kelp.
    int64_t batches = day->shakes_made;
    for (int i = 0; i < JOB_COUNT; ++i) batches += k->jobs[i].food == KELP_SHAKE;
    if (k->stock[FOOD_KELP] + batches * recipes[KELP_SHAKE].needs[FOOD_KELP] >
            (int64_t)day->kelp_harvests * recipes[FOOD_KELP].yield ||
        k->stock[KELP_SHAKE] > day->shakes_made - day->shakes_served) return false;

    int drinks = 0, pending = 0, minimum = 0;
    int64_t meals = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        int window = day->shake_window[i], fur = day->fur_ticks[i];
        if ((unsigned)window > SHAKE_WINDOW || (unsigned)fur > FUR_TICKS || (window && fur))
            return false;
        if (recipe_drink(day->wishes[i].food)) ++drinks;
        bool shake = day->wishes[i].food == KELP_SHAKE;
        pending += shake;
        if (!unit_accepts_food(resident_unit(i),KELP_SHAKE) || (i != DAVE && !day->kelp_furry)) {
            if (window || fur || shake) return false;
            continue;
        }
        int needed = (window > 0) + 2 * (fur > 0) + 2 * (i == DAVE && day->kelp_recovered);
        // Dave's tutorial burger cannot count towards his shake history.
        int tutorial = i == DAVE && day->wishes[i].served > 0;
        if (day->wishes[i].served < needed + tutorial) return false;
        minimum += needed;
        meals += day->wishes[i].served - tutorial;
    }
    // Selling the final serving does not cancel an already queued wish.
    return (!pending || (drinks == 1 && day->shakes_made > day->shakes_served)) &&
           day->shakes_served >= minimum && day->shakes_served <= meals;
}

// An existing cloud retains its age and meal while its owner is on the island.
static bool has_wish(const FirstDay *day, int who)
{
    return day_present(day, who) && (who == DAVE || day->wishes[DAVE].served) &&
           day->wishes[who].wait == 0 && eligible_meal(day, who, day->wishes[who].food);
}

bool day_valid(const FirstDay *day)
{
    if (!day || !kitchen_valid(&day->kitchen) || day->jelly < 0 || day->random == 0 ||
        day->harvests < 0 || day->harvests > 63) return false;
    if (!day->name[0] || day->name[NAME_SIZE - 1]) return false;
    for (const char *p = day->name; *p; ++p)
        if (*p < 32 || *p > 126) return false;
    bool delivered = day->wishes[DAVE].served > 0;
    if ((!day_built(day, PINEAPPLE_LOT) && day->harvests) ||
        (!day_built(day, DAVE_LOT) && delivered)) return false;
    for (int i = 0; i < LOT_COUNT; ++i) {
        int ticks = day->construction[i];
        if (ticks < 0 || ticks > build_ticks(i) || (ticks && !day_placed(day,i))) return false;
        if (day_placed(day,i) && !lot_allowed(day,i)) return false;
    }
    if (day->karen_line < 0 || day->karen_line > KAREN_LINES ||
        (day->karen_line && !day_built(day,CHUM_LOT))) return false;
    if ((unsigned)day->workshop_welcome > 1 ||
        (day->workshop_welcome && !day_built(day,WORKSHOP_LOT))) return false;
    if ((unsigned)day->police_welcome > 1 ||
        (day->police_welcome && !day_built(day,POLICE_LOT)) ||
        (unsigned)day->police_reward > 1 ||
        (day->police_reward && !police_goal(day))) return false;
    if (day->larry_met < 0 || day->larry_met > 1 ||
        (day->larry_met && !day_built(day,LAGOON_LOT)) ||
        day->larry_reward < 0 || day->larry_reward > 1 ||
        (day->larry_reward && !larry_goal(day))) return false;
    if (day->puff_reward < 0 || day->puff_reward > 1 ||
        (day->puff_reward && !puff_goal(day))) return false;
    if (!daily_valid(day) || !kelp_valid(day) || !fishing_valid(day) || !work_valid(day) || !lessons_valid(day) ||
        !quests_valid(day) || !day_moments_valid(day) || !sites_valid(day) || !market_valid(day))
        return false;
    if (day->growth_orders < 0 || day->growth_orders > plot_wishes[PLOT_COUNT] ||
        day->growth_orders > day_fulfilled(day) ||
        (day->growth_orders && !growth_started(day))) return false;
    if (day->jelly_toast_made != 0 && day->jelly_toast_made != 1) return false;
    if (day->jelly_toast_made && !day_built(day, NET_LOT)) return false;
    if (day->kitchen.stock[JELLIED_TOAST] && !day->jelly_toast_made) return false;
    if (day->chum_made < 0 || day->chum_made > 1 ||
        day->chum_served < 0 || day->chum_served > 1 ||
        (day->chum_made && !day_built(day,CHUMINATOR_LOT)) ||
        (day->chum_served && (!day->chum_made || day->wishes[PLANKTON].served <= 0)) ||
        (!day->chum_made && (day->kitchen.stock[CHUM_BURGER] ||
                             day->wishes[PLANKTON].food == CHUM_BURGER))) return false;
    for (int food = TOAST; food < FOOD_COUNT; ++food)
        if (day->kitchen.stock[food] && !day_recipe(day, food)) return false;
    for (int i = 0; i < STATION_COUNT; ++i) {
        int tier = day->upgrades[i], boost = day->boost[i];
        if (tier < 0 || tier > UPGRADE_LIMIT || boost < 0 || boost > BOOST_MAX_TICKS ||
            ((tier || boost) && !station_open(day,i))) return false;
    }
    for (int i = 0; i < JOB_COUNT; ++i) {
        int food = day->kitchen.jobs[i].food;
        if (food != -1 && (!slot_open(day, i) || !day_recipe(day, food) ||
            day->kitchen.jobs[i].ticks > day_recipe_ticks(day,food))) return false;
    }
    // The cloud stores the next meal, not the one that set the wait.
    int max_wait = 0;
    for (int food = 0; food < FOOD_COUNT; ++food)
        if (fullness[food] > max_wait && day_recipe(day,food)) max_wait = fullness[food];
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        int rent = rent_timer(day, i);
        if (rent < 0 || rent > rent_ticks[i] ||
            (!day_present(day, i) && rent != rent_ticks[i])) return false;
        int visit = day->visits[i];
        if (visit < -TRIP_LIMIT || visit > VISIT_TICKS || (visit && day_rent_left(day, i) < 0))
            return false;
        Wish w = day->wishes[i];
        int age = day->wish_age[i];
        bool queued = delivered && has_wish(day,i);
        if (age < 0 || age >= WISH_TICKS || (age && !queued)) return false;
        if ((i == PLANKTON || is_bot(i)) && !day_present(day,i)) {
            if (w.food != first_meals[i] || w.wait || w.served) return false;
            continue;
        }
        if (!eligible_meal(day, i, w.food) || w.wait < 0 ||
            w.wait > (max_wait + 3) * SIM_HZ || w.served < 0 ||
            (!w.served && (w.wait || (i != KRABS && i != SPONGEBOB && w.food != first_meals[i] &&
                                      !queued))) ||
            (w.served && (!delivered || !day_present(day, i)))) return false;
    }
    for (int i = 0; i < DAY_CLEAR_BYTES; ++i) {
        for (int bits = day->cleared[i], root = 4 * i; bits; bits >>= 2, ++root)
            if ((bits & 3) && !day_owned(day, (Cell){root % TOWN_SIZE, root / TOWN_SIZE}))
                return false;
    }
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        ClearingJob j = day->clearing[i];
        if (!j.kind) {
            if (j.cell.x || j.cell.y || j.part || j.ticks) return false;
            continue;
        }
        ClearOffer offer = debris(j.kind);
        if (!offer.cost || j.ticks < 0 || j.ticks > offer.seconds * SIM_HZ ||
            !day_expansions(day) || !day_has_cleared(day) ||
            day_clearing(day, j.cell, j.part) != i || day_cleared(day, j.cell, j.part))
            return false;
    }
    Town town;
    return day_town(day, &town);
}

bool day_unlocked(const FirstDay *day, int lot)
{
    return lot >= 0 && lot < LOT_COUNT && !day_placed(day, lot) && lot_allowed(day, lot);
}

PlaceResult day_check(const FirstDay *day, const Town *town, Object object, int moving)
{
    int flipped = moving >= 0 && moving < town->count ? town->flipped[moving] : 0;
    return day_check_facing(day, town, object, moving, flipped);
}

PlaceResult day_check_facing(const FirstDay *day, const Town *town, Object object, int moving, int flipped)
{
    bool campus = object.kind == BOATING_SCHOOL;
    // A compact school keeps its lot through every in-place turn, including a full circle.
    if (campus && moving >= 0 && moving < town->count && !town->expanded_index_plus1 &&
        town->objects[moving].x == object.x && town->objects[moving].y == object.y) campus = false;
    return check_site(day,town,object,moving,flipped,campus);
}

static int light_index(const FirstDay *day, const Town *town, int index)
{
    if (index < 0 || index >= town->count) return -1;
    int slot = index - (town->count-day_lights(day));
    if (slot < 0 || slot >= LIGHT_LIMIT) return -1;
    Object a = day->lights[slot], b = town->objects[index];
    return a.kind == b.kind && a.x == b.x && a.y == b.y ? slot : -1;
}

bool day_set_light(FirstDay *day, Town *town, int index, int mode)
{
    int slot = light_index(day,town,index);
    if (slot < 0 || mode < 0 || mode > 10) return false;
    day->light_modes[slot] = mode;
    town->light_mode[index] = (unsigned char)mode;
    return true;
}

bool day_remove_light(FirstDay *day, Town *town, int index)
{
    int slot = light_index(day,town,index);
    if (slot < 0) return false;
    FirstDay next = *day;
    int price = light_prices[light_type(day->lights[slot].kind)];
    if (!day_credit(&next,(Payout){price,0,0})) return false;
    for (int i = slot; i+1 < LIGHT_LIMIT; ++i) {
        next.lights[i] = day->lights[i+1];
        next.light_modes[i] = day->light_modes[i+1];
    }
    next.lights[LIGHT_LIMIT-1] = (Object){0};
    next.light_modes[LIGHT_LIMIT-1] = 0;
    uint32_t lower = (UINT32_C(1) << slot) - 1;
    next.light_flips = (day->light_flips & lower) | ((day->light_flips >> 1) & ~lower);
    if (!day_town(&next,town)) return false;
    *day = next;
    return true;
}

bool day_move(FirstDay *day, Town *town, int index, Cell origin)
{
    return index >= 0 && index < town->count &&
           day_move_facing(day, town, index, origin, town->flipped[index]);
}

bool day_move_facing(FirstDay *day, Town *town, int index, Cell origin, int flipped)
{
    if (index < 0 || index >= town->count) return false;
    Object object = {town->objects[index].kind, origin.x, origin.y};
    if (day_check_facing(day, town, object, index, flipped) != PLACE_OK) return false;
    FirstDay next = *day;
    if (light_type(object.kind) >= 0) {
        int slot = light_index(day,town,index);
        if (slot < 0) return false;
        next.lights[slot] = object;
        if (flipped) next.light_flips |= UINT32_C(1) << slot;
        else next.light_flips &= ~(UINT32_C(1) << slot);
    } else if (orchard_kind(object.kind)) {
        Object old = town->objects[index];
        int slot = day_tree_at(day,(Cell){old.x,old.y});
        if (slot < 0 || day->trees[slot].kind != object.kind) return false;
        next.trees[slot].x = origin.x;
        next.trees[slot].y = origin.y;
    } else if (index < DAY_OPENING) {
        next.opening[index] = origin;
        if (flipped & 1) next.opening_flips |= 1 << index;
        else next.opening_flips &= ~(1 << index);
        if (flipped & 2) next.opening_backs |= UINT32_C(1) << index;
        else next.opening_backs &= ~(UINT32_C(1) << index);
    } else {
        int offset = index - DAY_OPENING;
        int lot = 0;
        for (; lot < LOT_COUNT; ++lot) {
            if (!day_placed(day, lot)) continue;
            if (!offset) break;
            --offset;
        }
        if (lot < LOT_COUNT) {
            if (lot_kinds[lot] != object.kind) return false;
            if (next.builder == lot + 1 &&
                (origin.x != next.lots[lot].x || origin.y != next.lots[lot].y ||
                 flipped != town->flipped[index]))
                next.builder = -next.builder;
            next.lots[lot] = origin;
            set_lot_facing(&next, lot, flipped);
        } else {
            if (object.kind != GARDEN || offset >= day_slots(day, FARM) - START_PLOTS)
                return false;
            next.extra_plots[offset] = origin;
        }
    }
    if (!day_town(&next, town)) return false;
    *day = next;
    return true;
}

bool day_build(FirstDay *day, Town *town, Object object)
{
    return day_build_facing(day, town, object, false);
}

static const Payout build_bonus[LOT_COUNT] = {
    [PINEAPPLE_LOT]={10,10,0}, [DAVE_LOT]={10,40,0},
    [PATRICK_LOT]={0,10,0}, [SQUIDWARD_LOT]={0,10,0},
    [SANDY_LOT]={0,10,0}, [JUDY_LOT]={0,10,0}, [HARRY_LOT]={0,10,0},
    [CHUM_LOT]={0,10,0}, [GYM_LOT]={0,10,0}, [SCHOOL_LOT]={0,10,0}, [PUFF_LOT]={0,10,0},
    [CHUMINATOR_LOT]={0,10,0}, [WORKSHOP_LOT]={0,10,0}, [POLICE_LOT]={0,10,0},
    [KELPSHAKE_LOT]={0,10,0}
};

static bool finish_build(FirstDay *day, int lot)
{
    if (!day_credit(day, build_bonus[lot])) return false;
    if (lot == NET_LOT) {
        // Separate stream: fishing never changes the next wish or bonus.
        unsigned seed = day->random;
        for (int i = 0; i < NAME_SIZE && day->name[i]; ++i)
            seed = (seed ^ (unsigned char)day->name[i]) * 16777619u;
        day->fishing_seed = 1 + (int)(seed % INT_MAX);
    }
    day->construction[lot] = 0;
    if (lot == WORKSHOP_LOT) day->workshop_welcome = 1;
    if (lot == POLICE_LOT) day->police_welcome = 1;
    if (day->builder == lot + 1 || day->builder == -(lot + 1)) day->builder = 0;
    return true;
}

int day_skip_cost(const FirstDay *day, int lot)
{
    if (!day || !day_placed(day, lot)) return 0;
    int left = day->construction[lot];
    if (left <= 0 || left > build_ticks(lot)) return 0;
    return 1 + (left - 1) / (30 * SIM_HZ);
}

bool day_skip_build(FirstDay *day, int lot)
{
    int cost = day_skip_cost(day, lot);
    if (!cost || day->jelly < cost) return false;
    FirstDay next = *day;
    next.jelly -= cost;
    if (!finish_build(&next, lot)) return false;
    *day = next;
    return true;
}

uint64_t day_build_step(FirstDay *day, int ticks)
{
    if (ticks <= 0) return 0;
    uint64_t completed = 0;
    for (int i = 0; i < LOT_COUNT; ++i) {
        int left = day->construction[i];
        if (!left) continue;
        int rate = day->builder == i + 1 ? 2 : 1;
        if (ticks <= (left - 1) / rate) day->construction[i] -= ticks * rate;
        else if (finish_build(day, i)) completed |= UINT64_C(1) << i;
        else day->construction[i] = 1; // Retry if the wallet filled during construction.
    }
    return completed;
}

static bool place_build(FirstDay *day, Town *town, Object object, int flipped, bool timed)
{
    Cell origin = {object.x, object.y};
    if (!town_inside(origin) || !valid_facing(object.kind, flipped)) return false;
    // Validate before reconstructing: a new object must never force an
    // existing campus into the compact compatibility layout.
    if ((timed && object.kind == BOATING_SCHOOL) || day_placed(day,SCHOOL_LOT)) {
        Town current;
        if (!day_town(day,&current) || day_check_facing(day,&current,object,-1,flipped) != PLACE_OK)
            return false;
    }
    FirstDay next = *day;
    int type = light_type(object.kind);
    if (type >= 0) {
        int n = day_lights(day);
        if (!day_built(day,PINEAPPLE_LOT) || n == LIGHT_LIMIT ||
            day->kitchen.coins < light_prices[type]) return false;
        next.lights[n] = object;
        if (flipped) next.light_flips |= UINT32_C(1) << n;
        next.kitchen.coins -= light_prices[type];
    } else if (orchard_kind(object.kind)) {
        if (flipped || !orchard_plant(&next,object)) return false;
    } else if (object.kind == GARDEN) {
        int plots = day_slots(day, FARM), price = day_plot_price(day);
        if (plots >= day_plot_limit(day) || day->kitchen.coins < price) return false;
        next.extra_plots[plots - START_PLOTS] = origin;
        next.kitchen.coins -= price;
    } else {
        int lot = 0;
        while (lot < LOT_COUNT && object.kind != lot_kinds[lot]) ++lot;
        if (lot == LOT_COUNT || !day_unlocked(day, lot) || day->kitchen.coins < lot_prices[lot])
            return false;
        next.lots[lot] = origin;
        set_lot_facing(&next, lot, flipped);
        next.kitchen.coins -= lot_prices[lot];
        if (timed && build_ticks(lot)) {
            if (!day_can_credit(&next, build_bonus[lot])) return false;
            next.construction[lot] = build_ticks(lot);
        } else if (!finish_build(&next, lot)) return false;
    }
    if (!day_town(&next, town)) return false;
    *day = next;
    return true;
}

bool day_build_facing(FirstDay *day, Town *town, Object object, int flipped)
{
    return place_build(day, town, object, flipped, false);
}

bool day_begin_build(FirstDay *day, Town *town, Object object, int flipped)
{
    return place_build(day, town, object, flipped, true);
}

bool day_present(const FirstDay *day, int who)
{
    return who == KRABS || day_built(day, day_home_lot(who));
}

bool day_hungry(const FirstDay *day, int who)
{
    return day && (unsigned)who < RESIDENT_COUNT && !tiki_busy(day,who) &&
           (!lagoon_busy(day,who) || day->lagoon.phase == LAGOON_STROLL) && has_wish(day,who);
}

bool day_timed_wish(const FirstDay *day, int who)
{
    // Dave's first Krabby Patty is the required tutorial delivery.
    return day_hungry(day,who) && day->wishes[DAVE].served > 0;
}

static bool countdown(int *left, int ticks)
{
    if (*left == 0) return false;
    *left = ticks >= *left ? 0 : *left - ticks;
    return *left == 0;
}

bool day_step(FirstDay *day, int ticks)
{
    return day_advance(day,ticks,false);
}

bool day_production_step(FirstDay *day, int active_ticks, bool fast)
{
    int ticks = production_ticks(active_ticks,fast);
    bool ready = kitchen_step(&day->kitchen, ticks);
    // Apply a second pass only for the part of this step covered by the boost.
    for (int i = 0; i < STATION_COUNT; ++i) {
        int left = day->boost[i];
        if (left <= 0) continue;
        int used = left < active_ticks ? left : active_ticks;
        day->boost[i] -= used;
        int extra = production_ticks(used,fast);
        int slots = day_slots(day,i);
        for (int j = 0; j < slots; ++j)
            ready |= countdown(&day->kitchen.jobs[job_slot(i,j)].ticks,extra);
    }
    ready |= orchard_step(day,ticks);
    ready |= fishing_step(day,ticks);
    // A slowed final sweep finishes at real speed, then holds until the trip ends.
    for (int i = 0; i < TRIP_COUNT; ++i) {
        int left = day->field_finish[i];
        if (left > 1)
            day->field_finish[i] = active_ticks >= left - 1 ? 1 : left - active_ticks;
    }
    ready |= work_step(day,ticks);
    ready |= sites_step(day,ticks);
    ready |= countdown(&day->tiki.cooldown,ticks);
    // The canoe ride takes five minutes at the recording's tempo. Use
    // unscaled elapsed ticks both here and during an offline catch-up.
    int chorus = day->tiki.visitor == SQUIDWARD ? active_ticks : ticks;
    if (day->tiki.phase == TIKI_SING && countdown(&day->tiki.ticks,chorus)) {
        day->tiki.phase = TIKI_READY;
        ready = true;
    }
    for (int i = 0; i < COOLDOWN_COUNT; ++i)
        ready |= countdown(&day->cooldown[i], ticks);
    ready |= countdown(&day->movie_cooldown,ticks);
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i)
        ready |= countdown(&day->clearing[i].ticks, ticks);
    return ready;
}

bool day_rent_step(FirstDay *day, int ticks)
{
    bool ready = false;
    // Only the transition to due queues a walk. Inside time uses the real-time walker clock.
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        int left = day_rent_left(day, i);
        if (left <= 0) continue;
        if (countdown(&left, ticks)) {
            if (!day->visits[i]) day->visits[i] = -1;
            ready = true;
        }
        set_rent(day, i, left);
    }
    return ready;
}

// Only the two sign crossings suspend fullness. Count their exact overlap
// even when a single frame spans a landing or departure.
static int lagoon_step(LagoonTrip *trip, int left, bool *ready)
{
    int hunger = left;
    while (left > 0 && trip->ticks > 0) {
        int used = left < trip->ticks ? left : trip->ticks;
        if (trip->phase != LAGOON_STROLL) hunger -= used;
        left -= used;
        if (!countdown(&trip->ticks,used)) break;
        *ready = true;
        if (trip->phase == LAGOON_ARRIVING) {
            trip->phase = LAGOON_STROLL;
            trip->ticks = LAGOON_TICKS;
        } else if (trip->phase == LAGOON_STROLL) {
            trip->phase = LAGOON_RETURN;
            trip->ticks = LAGOON_TRAVEL;
        } else *trip = (LagoonTrip){0};
    }
    return hunger;
}

bool day_advance(FirstDay *day, int active_ticks, bool fast)
{
    return day_advance_meal(day,active_ticks,fast,0);
}

bool day_advance_meal(FirstDay *day, int active_ticks, bool fast, int shore_pause)
{
    if (!day || active_ticks <= 0 || !day_built(day, PINEAPPLE_LOT)) return false;
    market_step(day,active_ticks);
    int ticks = production_ticks(active_ticks,fast);
    bool ready = day_production_step(day,active_ticks,fast);
    ready |= day_rent_step(day,ticks);
    int guest = day->lagoon.visitor;
    // Eating stops the guest's stride, not hunger or other jobs.
    if (day->lagoon.phase != LAGOON_STROLL || shore_pause < 0) shore_pause = 0;
    if (shore_pause > active_ticks) shore_pause = active_ticks;
    int live = shore_pause + lagoon_step(&day->lagoon,active_ticks-shore_pause,&ready);
    int guest_ticks = production_ticks(live,fast);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        ready |= countdown(&day->wishes[i].wait, i == guest ? guest_ticks : ticks);
        countdown(&day->shake_window[i],active_ticks);
        if (countdown(&day->fur_ticks[i],active_ticks)) {
            if (i == DAVE) day->kelp_recovered = 1;
            ready = true;
        }
    }
    ready |= day_beach_step(day,active_ticks,fast);
    ready |= day_school_step(day,active_ticks,fast);
    TikiTrip *trip = &day->tiki;
    if ((trip->phase == TIKI_ARRIVING || trip->phase == TIKI_RETURN) &&
        countdown(&trip->ticks,active_ticks)) {
        trip->phase = trip->phase == TIKI_ARRIVING ? TIKI_EXPLORE : TIKI_HOME;
        if (trip->phase == TIKI_HOME) trip->visitor = 0;
        ready = true;
    }
    return ready;
}

int day_recipe_ticks(const FirstDay *day, int food)
{
    if (food < 0 || food >= FOOD_COUNT) return 0;
    const Recipe *r = &recipes[food];
    return r->seconds * SIM_HZ * (10-day->upgrades[r->station]) / 10;
}

int day_production_eta(const FirstDay *day, int food, int ticks, bool fast)
{
    if (!day || food < 0 || food >= FOOD_COUNT || ticks <= 0) return 0;
    int boost = day->boost[recipes[food].station];
    if (boost <= 0) return ticks;
    int savings = production_ticks(boost,fast);
    return ticks - (savings < ticks/2 ? savings : ticks/2);
}

int boost_price(int minutes)
{
    return minutes == 5 ? 10 : minutes == 10 ? 20 : 0;
}

bool day_boost(FirstDay *day, Station station, int minutes)
{
    int cost = boost_price(minutes);
    if (!cost || !station_open(day,station) || day->boost[station] || cost > day->jelly)
        return false;
    day->jelly -= cost;
    day->boost[station] = minutes * 60 * SIM_HZ;
    return true;
}

int upgrade_price(int tier)
{
    return tier >= 1 && tier <= UPGRADE_LIMIT ? 50 * tier : 0;
}

int day_upgrade_cost(const FirstDay *day, Station station)
{
    if (!station_open(day,station)) return 0;
    int tier = day->upgrades[station];
    return tier < UPGRADE_LIMIT ? upgrade_price(tier+1) : 0;
}

bool day_upgrade(FirstDay *day, Station station)
{
    int cost = day_upgrade_cost(day,station);
    if (!cost || cost > day->jelly) return false;
    day->jelly -= cost;
    // Retain the completed fraction of each live batch; never finish it early
    // by rounding the last remaining tick down to zero.
    int old = 10-day->upgrades[station]++;
    for (int i = 0; i < day_slots(day,station); ++i) {
        Job *job = &day->kitchen.jobs[job_slot(station,i)];
        job->ticks -= job->ticks / old;
    }
    return true;
}

bool day_can_start(const FirstDay *day, int slot, int food)
{
    return slot_open(day, slot) && day_recipe(day, food) && day->jelly >= recipe_jelly(food) &&
           kitchen_can_start(&day->kitchen, slot, food);
}

bool day_start(FirstDay *day, int slot, int food)
{
    if (!day_can_start(day, slot, food)) return false;
    FirstDay next = *day;
    if (!kitchen_start(&next.kitchen, slot, food)) return false;
    next.kitchen.jobs[slot].ticks = day_recipe_ticks(day,food);
    next.jelly -= recipe_jelly(food);
    if (food == BURGER && !(day->harvests & FIRST_BURGER)) {
        if (!day_credit(&next, (Payout){10,10,2})) return false;
        next.harvests |= FIRST_BURGER;
    }
    *day = next;
    return true;
}

bool day_discard(FirstDay *day, int slot, int food)
{
    if (!day || food < 0 || food >= FOOD_COUNT || !slot_open(day,slot) ||
        !day_recipe(day,food) || !kitchen_valid(&day->kitchen)) return false;
    Job *job = &day->kitchen.jobs[slot];
    if (job->food != food || job->ticks || day_batch_fits(day,food)) return false;
    *job = (Job){-1, 0};
    return true;
}

bool day_collect(FirstDay *day, int slot)
{
    if (!slot_open(day, slot)) return false;
    int food = day->kitchen.jobs[slot].food;
    if (!day_recipe(day, food)) return false;
    FirstDay next = *day;
    if (!kitchen_collect_with_slots(&next.kitchen,slot,day_slots(day,job_station(slot)))) return false;
    // The standalone kitchen already credited the recipe XP. Settle that
    // crossing before evaluating any first-harvest bonuses on the same copy.
    if (!day_credit(&next,level_rewards(day->kitchen.xp,next.kitchen.xp))) return false;
    if (food == JELLIED_TOAST) next.jelly_toast_made = 1;
    if (food == CHUM_BURGER) next.chum_made = 1;
    if (food == FOOD_KELP) {
        if (next.kelp_harvests == INT_MAX) return false;
        ++next.kelp_harvests;
    }
    if (food == KELP_SHAKE) {
        if (next.shakes_made == INT_MAX) return false;
        ++next.shakes_made;
    }
    if (food == CROUTONS && next.croutons_made < INT_MAX) ++next.croutons_made;
    if (food == SEA_SIR_SALAD && next.salads_made < INT_MAX) ++next.salads_made;
    // Combine the first grow/cook and collect milestones at pickup. The
    // player can do these in any order; each milestone pays exactly once.
    static const int flags[FOOD_COUNT] = {
        [LETTUCE]=1, [TOMATO]=2, [PATTY]=4, [KETCHUP]=8, [BURGER]=COLLECTED_BURGER
    };
    if (flags[food] && !(day->harvests & flags[food])) {
        static const Payout bonuses[FOOD_COUNT] = {
            [LETTUCE]={10,5,0}, [TOMATO]={10,5,0}, [PATTY]={20,15,0},
            [KETCHUP]={20,20,0}, [BURGER]={10,10,0}
        };
        if (!day_credit(&next, bonuses[food])) return false;
        next.harvests |= flags[food];
        if ((next.harvests & BOTH_CROPS) == BOTH_CROPS && (day->harvests & BOTH_CROPS) != BOTH_CROPS &&
            !day_credit(&next, (Payout){10,10,0})) return false;
    }
    *day = next;
    return true;
}

int day_rent_left(const FirstDay *day, int who)
{
    // Red alone queues the shared Workshop visit and collects its rent.
    if (who < 0 || who >= RESIDENT_COUNT || !rent_ticks[who]) return -1;
    return day_built(day, day_home_lot(who)) ? rent_timer(day, who) : -1;
}

bool day_take_rent(FirstDay *day, int who)
{
    if (day_rent_left(day, who) != 0) return false;
    // CharacterBuildings.csv
    static const Payout rents[RESIDENT_COUNT] = {
        [SPONGEBOB]={10,1,0}, [DAVE]={25,2,0}, [PATRICK]={70,6,0}, [SQUIDWARD]={30,2,0},
        [SANDY]={100,18,0}, [JUDY]={40,3,0}, [HARRY]={40,3,0}, [LARRY]={240,30,0},
        [PUFF]={140,28,0}, [BOT_RED]={100,18,0},
        [OFFICER_TALL]={25,2,0}, [OFFICER_SHORT]={25,2,0}
    };
    if (!day_credit(day, rents[who])) return false;
    set_rent(day, who, rent_ticks[who]);
    return true;
}

bool day_rent(FirstDay *day)
{
    return day_take_rent(day, SPONGEBOB);
}

Payout day_offer(const FirstDay *day, int who)
{
    if (!day_hungry(day, who)) return (Payout){0};
    int food = day->wishes[who].food;
    static const int coins[FOOD_COUNT] = {
        [BURGER]=47, [SALAD]=13, [TOAST]=19, [JELLIED_TOAST]=50, [JELLY_PATTY]=50,
        [APPLE_JUICE]=83, [ORANGE_JUICE]=70, [SEA_SIR_SALAD]=78, [CHUM_BURGER]=50,
        [LEMONADE]=86, [LIMEADE]=90, [ORANGE_NUT]=147, [CITRUS_SLURVEY]=630,
        [KELP_SHAKE]=55
    };
    Payout p = {coins[food], 1, 0};
    if (who == DAVE && !day->wishes[DAVE].served) {
        // Quest 40032 is a one-time reward on top of the food payout.
        p.coins += 10;
        p.xp += 30;
    }
    return p;
}

static unsigned roll(unsigned *seed, unsigned range)
{
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return *seed % range;
}

static int clear_jelly(const FirstDay *day, Cell cell, int part, ClearOffer offer)
{
    // Mix the piece into a private seed; clearing never advances the wish stream.
    unsigned seed = day->random ^ ((unsigned)clear_bit(day, cell, part) * 0x9e3779b9u);
    int n = (int)roll(&seed, 100);
    switch (offer.jelly_max) {
    case 1: return n < 50;
    case 2: return 1 + (n < 50);
    case 3: return n < 15 ? 1 : n < 25 ? 2 : n < 26 ? 3 : 0;
    case 10: return n < 50 ? 2 * (1 + n / 10) : 0;
    default: return 0;
    }
}

bool day_start_clearing(FirstDay *day, Cell cell, int part, Kind kind, Payout *paid)
{
    if (clear_bit(day, cell, part) < 0 || !day_expansions(day) ||
        paved_at(day, cell) || day_tree_at(day,cell) >= 0 ||
        day_cleared(day, cell, part) || day_clearing(day, cell, part) >= 0) return false;
    if (day_placed(day,SCHOOL_LOT)) {
        Town current;
        if (!day_town(day,&current) || town_at(&current,footprints,cell) >= 0) return false;
    }
    ClearOffer offer = day_clear_offer(day, kind);
    if (!offer.cost || day->kitchen.coins < offer.cost) return false;
    int slot = 0;
    while (slot < CLEAR_JOB_COUNT && day->clearing[slot].kind) ++slot;
    if (slot == CLEAR_JOB_COUNT) return false;

    FirstDay next = *day;
    next.kitchen.coins -= offer.cost;
    Payout p = {0};
    if (!offer.seconds) {
        // Quest 40040 pays on top of the instant tutorial reward.
        p = (Payout){25,25 + offer.xp,clear_jelly(day, cell, part, offer)};
        if (!day_clear(&next, cell, part) || !day_credit(&next, p)) return false;
    } else {
        next.clearing[slot] = (ClearingJob){cell,part,kind,offer.seconds * SIM_HZ};
    }
    *day = next;
    if (paid) *paid = p;
    return true;
}

bool day_collect_clearing(FirstDay *day, int index, Payout *paid)
{
    if (!day || index < 0 || index >= CLEAR_JOB_COUNT) return false;
    ClearingJob j = day->clearing[index];
    ClearOffer offer = debris(j.kind);
    if (!offer.cost || j.ticks || !day_expansions(day) || !day_has_cleared(day)) return false;
    FirstDay next = *day;
    if (!day_clear(&next, j.cell, j.part)) return false;
    Payout p = {0,offer.xp,clear_jelly(day, j.cell, j.part, offer)};
    if (!day_credit(&next, p)) return false;
    next.clearing[index] = (ClearingJob){0};
    *day = next;
    if (paid) *paid = p;
    return true;
}

// Count queued meals too so a burst of hunger can't overbook scarce families.
enum { COMMON, DRINK, JELLY_MEAL, SPECIAL_SALAD, FAMILIES };

static int meal_family(int food)
{
    if (recipe_drink(food)) return DRINK;
    if (recipe_jelly(food)) return JELLY_MEAL;
    return food == SEA_SIR_SALAD ? SPECIAL_SALAD : COMMON;
}

static int next_meal(const FirstDay *day, int who, unsigned *seed, bool expired)
{
    int lesson = lesson_for(day,who);
    int previous = day->wishes[who].food;
    if (lesson >= 0 && (!expired || previous != (int)lessons[lesson].wish)) return lessons[lesson].wish;
    int demand[FAMILIES] = {0}, repeats[FOOD_COUNT] = {0};
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (i == who || !day_present(day,i)) continue;
        int food = day->wishes[i].food;
        ++demand[meal_family(food)];
        ++repeats[food];
    }
    bool bakery = day_built(day,BAKERY_LOT);
    // Let ordinary juice requests continue while the tester is full or away.
    // Once he starts tasting, save the next free drink for his second shake.
    bool tasting = !day->kelp_furry && day->kitchen.stock[KELP_SHAKE] > 0 &&
                   day_recipe(day,KELP_SHAKE);
    bool reserve = tasting && !day_away(day,DAVE) && day->visits[DAVE] <= 0 &&
                   (day_hungry(day,DAVE) || day->shake_window[DAVE]);
    unsigned basics = preference_weight(who,BURGER) + preference_weight(who,SALAD);
    unsigned weights[FOOD_COUNT];
    unsigned total = 0;
    for (int food = 0; food < FOOD_COUNT; ++food) {
        unsigned w = eligible_meal(day,who,food) ? preference_weight(who,food) : 0;
        int family = meal_family(food);
        bool stocked_drink = family == DRINK && food != APPLE_JUICE && food != ORANGE_JUICE;
        if ((food == CHUM_BURGER || stocked_drink) && day->kitchen.stock[food] <= repeats[food])
            w = 0;
        if (who != DAVE && ((reserve && family == DRINK) || (tasting && food == KELP_SHAKE))) w = 0;
        if (family != COMMON) {
            int cap = family == JELLY_MEAL ? 2 : 1;
            if (family == meal_family(previous) || demand[family] >= cap) w = 0;
            else w /= family == JELLY_MEAL ? 9 : family == DRINK ? 16 : 20;
        } else if (bakery && w && basics) {
            // In the small desktop menu, inexpensive Toast needs a real
            // share of the draw. Ease off dishes already in several clouds.
            if (food == TOAST) w = basics/5;
            if (food == previous) w = w*3/4;
            if (repeats[food] >= 3) w = w*3/4;
        }
        if (expired && food == previous) w = 0;
        weights[food] = w;
        total += w;
    }
    if (weights[KELP_SHAKE] && (tasting || day->shake_window[who])) return KELP_SHAKE;
    // Keep the normal seeded draw, but prioritize stocked chum over Toast.
    if (weights[CHUM_BURGER]) {
        total -= weights[TOAST];
        weights[TOAST] = 0;
    }
    // A bot with no unclaimed chum can only renew Toast on expiry.
    if (!total && is_bot(who)) return TOAST;
    // Without chum, Plankton can switch to Salad after missing Toast.
    if (!total) return previous == SALAD ? TOAST : SALAD;
    // Preserve the starter town's seeded burger/salad rolls exactly.
    if (total == weights[BURGER]+weights[SALAD] && weights[BURGER] && weights[SALAD]) {
        weights[BURGER] = 7;
        weights[SALAD] = who == DAVE ? 18 : 7;
        total = weights[BURGER]+weights[SALAD];
    }
    unsigned choice = roll(seed, total);
    for (int food = 0; food < FOOD_COUNT; ++food) {
        if (choice < weights[food]) return food;
        choice -= weights[food];
    }
    return SALAD;
}

unsigned day_wish_step(FirstDay *day, int ticks)
{
    unsigned changed = 0, active = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (day_timed_wish(day,i) && (!day_away(day,i) || lagoon_busy(day,i)) && day->visits[i] <= 0)
            active |= 1u << i;
    // Advance to each deadline in order, even if a single step spans several.
    // Simultaneous offers always draw in the same resident order after reload.
    while (ticks > 0 && active) {
        int step = ticks;
        for (int i = 0; i < RESIDENT_COUNT; ++i)
            if ((active & (1u<<i)) && step > WISH_TICKS-day->wish_age[i])
                step = WISH_TICKS-day->wish_age[i];
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            if (!(active & (1u<<i))) continue;
            day->wish_age[i] += step;
            if (day->wish_age[i] < WISH_TICKS) continue;
            day->wishes[i].food = next_meal(day,i,&day->random,true);
            day->wish_age[i] = 0;
            changed |= 1u << i;
        }
        ticks -= step;
    }
    return changed;
}

bool day_deliver(FirstDay *day, int who, int served, Payout *paid)
{
    if (!day_hungry(day, who)) return false;
    Wish *w = &day->wishes[who];
    if (w->served != served || served == INT_MAX || day->kitchen.stock[w->food] <= 0) return false;
    if (w->food == KELP_SHAKE && day->shakes_served == INT_MAX) return false;
    Payout p = day_offer(day, who);
    unsigned seed = day->random;
    // BonusPaytables.csv: the base wish bonus is XP (97%) or jelly (3%).
    if (roll(&seed, 100) < 97) {
        unsigned value = roll(&seed, 100);
        p.xp += value < 23 ? 15 : value < 55 ? 10 : 5;
    } else {
        p.jelly = roll(&seed, 100) < 66 ? 1 : 2;
    }
    if (!day_credit(day, p)) return false;
    int lesson = lesson_for(day,who);
    if (lesson >= 0 && w->food == (int)lessons[lesson].wish)
        day->learned[lesson] = recipes[lessons[lesson].result].did;
    --day->kitchen.stock[w->food];
    if (who == PLANKTON && w->food == CHUM_BURGER) day->chum_served = 1;
    if (w->food == KELP_SHAKE) {
        ++day->shakes_served;
        if (!day->fur_ticks[who]) {
            if (day->shake_window[who]) {
                day->shake_window[who] = 0;
                day->fur_ticks[who] = FUR_TICKS;
                if (who == DAVE) day->kelp_furry = 1;
            } else day->shake_window[who] = SHAKE_WINDOW;
        }
    }
    ++w->served;
    if (growth_started(day) && day->growth_orders < plot_wishes[PLOT_COUNT])
        ++day->growth_orders;
    w->wait = (fullness[w->food] + 1 + (int)roll(&seed, 3)) * SIM_HZ;
    day->wish_age[who] = 0;
    w->food = next_meal(day, who, &seed,false);
    day->random = seed;
    if (paid) *paid = p;
    return true;
}
