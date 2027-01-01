#include "core/day.h"
#include "core/branches.h"
#include "core/city.h"
#include "core/city_clear.h"
#include "core/city_stroke.h"
#include "core/counter.h"
#include "core/daily.h"
#include "core/dishes.h"
#include "core/elapsed.h"
#include "core/expansion.h"
#include "core/housing.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/quests.h"
#include "core/preferences.h"
#include "core/prizes.h"
#include "core/scenery.h"

#include <limits.h>
#include <string.h>

const char *const resident_names[RESIDENT_COUNT] = {
    "Mr. Krabs", "SpongeBob", "Dave", "Patrick", "Squidward", "Sandy", "Judy", "Harry",
    "Plankton", "Larry", "Mrs. Puff", "Red T119C", "Green T119A", "Blue T119B",
    "Officer Sage", "Officer Coral", "King Neptune", "Pearl", "The critic", "Man Ray",
    "Frank", "Martha", "Tommy", "Bill", "Squilliam", "Kevin", "Reg",
    "John", "Susie", "Tyler", "Sophie", "Lenny", "Bob"
};
const char *resident_mention(int who)
{
    return who == GENE ? "the critic" : resident_names[who];
}
#define SIX_POTS(value) value, value, value, value, value, value
#define PAID_POTS(value) SIX_POTS(value), SIX_POTS(value), SIX_POTS(value), \
                         SIX_POTS(value), SIX_POTS(value), SIX_POTS(value), \
                         SIX_POTS(value), SIX_POTS(value), SIX_POTS(value), \
                         SIX_POTS(value), SIX_POTS(value)
_Static_assert(CITY_POT_STEP == 6 && CITY_POTS == 66, "Declare each paid pot in the lot tables");
const int lot_kinds[LOT_COUNT] = {
    PINEAPPLE, DAVE_HOME, BAKERY, ROCK_HOME, MOAI, NET_STORE, FIELDS_SIGN, TREEDOME, JUDY_HOME,
    HARRY_HOME, MARKET, JUICE_BAR, WANTED_POSTER, BUBBLE_STAND, SIGN, HAMMOCK,
    WISHING_WELL, GLOVE_BALLOON, DUTCHMAN_STATUE, GOLDEN_SPATULA, SPONGEBUCK, ROCKET,
    JELLY_HIVE, LIFEGUARD_TOWER, BEACH_UMBRELLA, MUSSEL_SIGN, MERMAID_STATUE,
    BARNACLE_STATUE, JUKEBOX, GOO_SIGN, CINEMA, CHUM_BUCKET, GYM, BOATING_SCHOOL, PUFF_HOME,
    MUSEUM, CHUMINATOR, WORKSHOP, POLICE_STATION, KELPSHAKE, TICKI_SIGN, ICE_CREAM,
    FLOWER_SHOP, PERFUME_SHOP, FLOWER_POT, FLOWER_POT, FLOWER_POT, FLOWER_POT, FLOWER_POT, FLOWER_POT,
    [ANCHOR_LOT]=ANCHOR_HOME, [JAIL_LOT]=JAIL,
    [FRANK_LOT]=FRANK_HOME, [MARTHA_LOT]=MARTHA_HOME, [TOMMY_LOT]=TOMMY_HOME,
    [BILL_LOT]=BILL_HOME, [SQUILLIAM_LOT]=TOWER_HOME, [KEVIN_LOT]=JELLY_STAND, [REG_LOT]=SALTY_SPITOON,
    [JOHN_LOT]=JOHN_HOME, [SUSIE_LOT]=SUSIE_HOME, [TYLER_LOT]=TYLER_HOME,
    [SOPHIE_LOT]=SOPHIE_HOME, [LENNY_LOT]=LENNY_HOME, [BOB_LOT]=BOB_HOME,
    [FIRST_CITY_POT]=PAID_POTS(FLOWER_POT)
};
const int lot_prices[LOT_COUNT] = {
    0, DAVE_PRICE, BAKERY_PRICE, PATRICK_PRICE, SQUIDWARD_PRICE, NET_PRICE,
    200, 1500, 250, 600, 350, 1500, 15, 50, 25, 30,
    45, 25, 90, 120, 75, 100, 40, 60, 15, 30, 80, 80, 50, 200, CINEMA_PRICE, CHUM_PRICE, GYM_PRICE,
    SCHOOL_PRICE, PUFF_PRICE, MUSEUM_PRICE, CHUMINATOR_PRICE, WORKSHOP_PRICE, POLICE_PRICE,
    KELPSHAKE_PRICE, 300, 6500, 7000, 10000, [ANCHOR_LOT]=ANCHOR_PRICE, [JAIL_LOT]=JAIL_PRICE,
    [FRANK_LOT]=FRANK_PRICE, [MARTHA_LOT]=MARTHA_PRICE, [TOMMY_LOT]=TOMMY_PRICE,
    [BILL_LOT]=BILL_PRICE, [SQUILLIAM_LOT]=SQUILLIAM_PRICE, [KEVIN_LOT]=KEVIN_PRICE, [REG_LOT]=REG_PRICE,
    [JOHN_LOT]=JOHN_PRICE, [SUSIE_LOT]=SUSIE_PRICE, [TYLER_LOT]=TYLER_PRICE,
    [SOPHIE_LOT]=SOPHIE_PRICE, [LENNY_LOT]=LENNY_PRICE, [BOB_LOT]=BOB_PRICE,
    [FIRST_CITY_POT]=PAID_POTS(CITY_POT_PRICE)
};
#undef PAID_POTS
#undef SIX_POTS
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
    [OFFICER_TALL]=SALAD, [OFFICER_SHORT]=BURGER, [NEPTUNE]=BURGER, [PEARL]=BURGER,
    [GENE]=TOAST, [MAN_RAY]=BURGER, [FRANK]=BURGER, [MARTHA]=BURGER, [TOMMY]=TOAST,
    [BILL]=BURGER, [SQUILLIAM]=TOAST, [KEVIN]=SALAD, [REG]=BURGER,
    [JOHN]=BURGER, [SUSIE]=SALAD, [TYLER]=TOAST, [SOPHIE]=SALAD, [LENNY]=BURGER, [BOB]=TOAST
};
_Static_assert(FIRST_CITY_POT-FRANK_LOT == RESIDENT_COUNT-FRANK, "Homes and residents share one order");
static const int rent_ticks[RESIDENT_COUNT] = {
    0, RENT_TICKS, DAVE_RENT_TICKS, PATRICK_RENT_TICKS, SQUIDWARD_RENT_TICKS,
    21600 * SIM_HZ, 10800 * SIM_HZ, 10800 * SIM_HZ, [LARRY]=GYM_RENT_TICKS, [PUFF]=PUFF_RENT_TICKS,
    [BOT_RED]=WORKSHOP_RENT_TICKS,
    [OFFICER_TALL]=POLICE_RENT_TICKS, [OFFICER_SHORT]=POLICE_RENT_TICKS,
    [NEPTUNE]=NEPTUNE_RENT_TICKS, [PEARL]=PEARL_RENT_TICKS, [GENE]=GENE_RENT_TICKS,
    [MAN_RAY]=MAN_RAY_RENT_TICKS,
    [FRANK]=FRANK_RENT_TICKS, [MARTHA]=MARTHA_RENT_TICKS, [TOMMY]=TOMMY_RENT_TICKS,
    [BILL]=BILL_RENT_TICKS, [SQUILLIAM]=SQUILLIAM_RENT_TICKS,
    [KEVIN]=KEVIN_RENT_TICKS, [REG]=REG_RENT_TICKS,
    [JOHN]=JOHN_RENT_TICKS, [SUSIE]=SUSIE_RENT_TICKS, [TYLER]=TYLER_RENT_TICKS,
    [SOPHIE]=SOPHIE_RENT_TICKS, [LENNY]=LENNY_RENT_TICKS, [BOB]=BOB_RENT_TICKS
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
        .neptune_rent = NEPTUNE_RENT_TICKS, .pearl_rent = PEARL_RENT_TICKS,
        .gene_rent = GENE_RENT_TICKS, .man_ray_rent = MAN_RAY_RENT_TICKS,
        .jelly = 10, .random = 4173
    };
    for (int i = 0; i < LOT_COUNT; ++i) day->lots[i] = (Cell){-1,-1};
    for (int i = 0; i < EXTRA_PLOTS; ++i) day->extra_plots[i] = (Cell){-1,-1};
    for (int i = 0; i < RESIDENT_COUNT; ++i) day->wishes[i].food = first_meals[i];
    for (int i = SANDY; i <= HARRY; ++i) day->new_rent[i-SANDY] = rent_ticks[i];
    for (int i = FRANK; i < RESIDENT_COUNT; ++i) day->household_rent[i-FRANK] = rent_ticks[i];
    kitchen_init(&day->kitchen);
}

static bool signed_layout(const FirstDay *day)
{
    return day->signed_layout && day->outer_parcels > 0;
}

static bool sentinel(Cell origin)
{
    return origin.x == -1 && origin.y == -1;
}

static bool placed_origin(const FirstDay *day, Cell origin, bool seam)
{
    return signed_layout(day) ? !sentinel(origin) || seam : origin.x >= 0;
}

static bool lot_seam(const FirstDay *day, int lot)
{
    return lot < FIRST_CITY_POT ? (day->seam_lots & lot_bit(lot)) != 0 :
                                 plot_mask_has(day->pot_seams,lot-FIRST_CITY_POT);
}

static bool plot_seam(const FirstDay *day, int plot)
{
    return plot_mask_has(day->seam_plots,plot);
}

bool day_placed(const FirstDay *day, int lot)
{
    return lot >= 0 && lot < LOT_COUNT &&
           placed_origin(day, day->lots[lot], lot_seam(day,lot));
}

bool day_built(const FirstDay *day, int lot)
{
    return day_placed(day, lot) && !day->construction[lot];
}

// Only single-copy Story decorations have shelf space. Lights are
// individually colored, repeatable purchases with their own return path.
enum { DECOR_MASK = (1u << (JUKEBOX_LOT+1)) - (1u << POSTER_LOT) };

int decor_lot(int kind)
{
    for (int lot = POSTER_LOT; lot <= JUKEBOX_LOT; ++lot)
        if (lot_kinds[lot] == kind) return lot;
    return -1;
}

bool day_stored(const FirstDay *day, int lot)
{
    return lot >= POSTER_LOT && lot <= JUKEBOX_LOT && (day->stored_decor & (1u << lot));
}

int day_storage_count(const FirstDay *day)
{
    int count = 0;
    for (int lot = POSTER_LOT; lot <= JUKEBOX_LOT; ++lot) count += day_stored(day,lot);
    return count;
}

bool day_can_store(const FirstDay *day, int lot)
{
    return lot >= POSTER_LOT && lot <= JUKEBOX_LOT && day_built(day,lot) &&
           (lot != ROCKET_LOT || day->outing.kind != MARS_TRIP);
}

int build_ticks(int lot)
{
    static const int seconds[LOT_COUNT] = {
        [PINEAPPLE_LOT]=30, [DAVE_LOT]=45, [BAKERY_LOT]=60,
        [PATRICK_LOT]=300, [SQUIDWARD_LOT]=300, [NET_LOT]=120,
        [SANDY_LOT]=600, [JUDY_LOT]=120, [HARRY_LOT]=180,
        [MARKET_LOT]=120, [JUICE_LOT]=300, [CINEMA_LOT]=600, [CHUM_LOT]=300, [GYM_LOT]=600,
        [SCHOOL_LOT]=600, [PUFF_LOT]=600, [MUSEUM_LOT]=600, [CHUMINATOR_LOT]=300,
        [WORKSHOP_LOT]=600, [POLICE_LOT]=300, [KELPSHAKE_LOT]=300, [ICE_CREAM_LOT]=300,
        [FLOWER_LOT]=300, [PERFUME_LOT]=300, [ANCHOR_LOT]=300, [JAIL_LOT]=600,
        [FRANK_LOT]=240, [MARTHA_LOT]=300, [TOMMY_LOT]=300,
        [BILL_LOT]=150, [SQUILLIAM_LOT]=600, [KEVIN_LOT]=600, [REG_LOT]=600,
        [JOHN_LOT]=300, [SUSIE_LOT]=300, [TYLER_LOT]=300, [SOPHIE_LOT]=300, [LENNY_LOT]=300, [BOB_LOT]=300
    };
    return lot >= 0 && lot < LOT_COUNT ? seconds[lot] * SIM_HZ : 0;
}

int day_tenant(int lot)
{
    if (lot >= FRANK_LOT && lot < FIRST_CITY_POT) return FRANK+lot-FRANK_LOT;
    if (lot == JAIL_LOT) return MAN_RAY;
    if (lot == CINEMA_LOT) return GENE;
    if (lot == ANCHOR_LOT) return PEARL;
    if (lot == MUSEUM_LOT) return NEPTUNE;
    if (lot == CHUM_LOT) return PLANKTON;
    if (lot == GYM_LOT) return LARRY;
    if (lot == PUFF_LOT) return PUFF;
    if (lot == WORKSHOP_LOT) return BOT_RED;
    if (lot == POLICE_LOT) return OFFICER_TALL;
    return lot >= 0 && lot < POSTER_LOT ? tenants[lot] : -1;
}

int day_home_lot(int who)
{
    if (who >= FRANK && who < RESIDENT_COUNT) return FRANK_LOT+who-FRANK;
    if (who == MAN_RAY) return JAIL_LOT;
    if (who == GENE) return CINEMA_LOT;
    if (who == PEARL) return ANCHOR_LOT;
    if (who == NEPTUNE) return MUSEUM_LOT;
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

int pot_lot(int ordinal)
{
    if ((unsigned)ordinal >= POT_LIMIT) return -1;
    return ordinal < POT_COUNT ? FIRST_POT+ordinal : FIRST_CITY_POT+ordinal-POT_COUNT;
}

int day_pot_at(const FirstDay *day, Cell cell)
{
    if (!day) return -1;
    for (int i = 0; i < POT_LIMIT; ++i) {
        int lot = pot_lot(i);
        if (!day_placed(day,lot)) break;
        if (day->lots[lot].x == cell.x && day->lots[lot].y == cell.y) return i;
    }
    return -1;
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
    if (station == POTS) {
        if (!day_built(day,FLOWER_LOT)) return 0;
        int n = 0;
        while (n < POT_LIMIT && day_built(day,pot_lot(n))) {
            if (n == POT_COUNT && day_housing_status(day) != HOUSING_READY) break;
            ++n;
        }
        return n;
    }
    if (station == FLORIST || station == PERFUMERY) {
        int i = station-FLORIST;
        return day_built(day,FLOWER_LOT+i) ? 1+day->gifts[i].extra_slots : 0;
    }
    if (station == FARM) {
        int n = 0;
        while (n < EXTRA_PLOTS && placed_origin(day,day->extra_plots[n],plot_seam(day,n))) ++n;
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
    if (station == FREEZER && day_built(day,ICE_CREAM_LOT)) return 1+day->extra_freezers;
    if (station == CHUM_MILL && day_built(day,CHUMINATOR_LOT)) return MILL_COUNT;
    if (station == CHUM_GRILL && day_built(day,CHUM_LOT) && day_built(day,CHUMINATOR_LOT))
        return CHUM_GRILL_COUNT + bonus;
    return 0;
}

bool day_add_freezer(FirstDay *day)
{
    if (!day || !day_built(day,ICE_CREAM_LOT) || day->jelly < FREEZER_SLOT_PRICE ||
        (unsigned)day->extra_freezers >= FREEZER_COUNT-1) return false;
    day->jelly -= FREEZER_SLOT_PRICE;
    ++day->extra_freezers;
    return true;
}

int day_stock_limit(const FirstDay *day, int food)
{
    if (!day || food < 0 || food >= FOOD_COUNT) return 0;
    return day_stock_limit_with_slots(day,food,day_slots(day,recipes[food].station));
}

bool day_batch_fits(const FirstDay *day, int food)
{
    return day && batch_fits_limit(&day->kitchen,food,day_stock_limit(day,food));
}

static bool station_open(const FirstDay *day, Station station)
{
    return day && (unsigned)station < STATION_COUNT && day_built(day,PINEAPPLE_LOT) &&
           day_slots(day,station) > 0;
}

int day_story_plots(const FirstDay *day)
{
    if (!day || (unsigned)day->city_plots > CITY_PLOTS) return 0;
    int story = day_slots(day,FARM) - day->city_plots;
    // Full house requires Patrick and Squidward, so both of their plots must
    // precede the first City purchase. Delivery milestones can come later.
    int minimum = day->city_plots ? START_PLOTS + 2 : START_PLOTS;
    return story >= minimum && story <= day_plot_limit(day) ? story : 0;
}

int day_plot_price(const FirstDay *day)
{
    static const int prices[STORY_EXTRA_PLOTS] = {25,50,75,100,150,200,250,300,400};
    int purchased = day_story_plots(day) - START_PLOTS;
    return (unsigned)purchased < STORY_EXTRA_PLOTS ? prices[purchased] : 0;
}

// A full validation can reuse the count across all jobs of a station.
static bool slot_open(const FirstDay *day, int slot, int counts[STATION_COUNT])
{
    if (!day_built(day,PINEAPPLE_LOT)) return false;
    int ordinal;
    Station station = job_address(slot,&ordinal);
    if (station == STATION_COUNT) return false;
    if (!counts) return ordinal < day_slots(day,station);
    if (!counts[station]) counts[station] = day_slots(day,station);
    return ordinal < counts[station];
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
    if (day->outer_cleared && day->outer_parcels > 0) return true;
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
    // Boardwalk sections only, from bp_0.json and bp_1.json.
    case DECK_BUCKET: case DECK_ROPE: return (ClearOffer){15,15,5,0,1}; // 2300, 2301
    case DECK_BARREL: return (ClearOffer){75,60,5,0,3}; // 2302
    case DECK_CRATE: case DECK_OLD_CRATE: return (ClearOffer){75,60,5,0,1}; // 2303, 2304
    case DECK_DRUM: return (ClearOffer){150,600,25,0,0}; // 2305
    case DECK_LARGE_CRATE: return (ClearOffer){300,300,25,0,3}; // 2306
    case DECK_BARRELS: case DECK_CARGO: return (ClearOffer){300,6000,25,0,3}; // 2307, 2308
    case DECK_STACK: return (ClearOffer){750,43200,100,0,10}; // 2309
    default: return (ClearOffer){0};
    }
}

ClearOffer day_clear_offer(const FirstDay *day, Kind kind)
{
    ClearOffer offer = debris(kind);
    if (offer.cost && !day_has_cleared(day)) return (ClearOffer){5,0,5,1,2}; // 4095
    return offer;
}

static bool valid_outer_count(const FirstDay *day)
{
    // Reserve room for all twelve purchasable sectors on the original map.
    return day->outer_parcels >= 0 && day->outer_parcels <= INT_MAX - 12;
}

static int layout_margin(const FirstDay *day)
{
    if (!signed_layout(day) || !valid_outer_count(day)) return 0;
    // Each connected purchase extends an axis by at most one parcel. Leave
    // space for local offsets even when checking an untrusted save image.
    int64_t reach = (int64_t)day->outer_parcels * DAY_EDGE;
    int limit = INT_MAX - TOWN_SIZE - 64;
    return reach < limit ? (int)reach : limit;
}

bool day_layout_cell(const FirstDay *day, Cell cell)
{
    if (town_inside(cell)) return day_owned(day,cell);
    int margin = layout_margin(day);
    return cell.x >= -margin && cell.x < TOWN_SIZE + margin &&
           cell.y >= -margin && cell.y < TOWN_SIZE + margin;
}

int day_clearing(const FirstDay *day, Cell cell, int part)
{
    bool original = town_inside(cell);
    if (original) {
        if (clear_bit(day, cell, part) < 0) return -1;
    } else if (!day || part || !valid_outer_count(day) || !day->outer_parcels ||
               (day->signed_layout && !day_layout_cell(day,cell))) {
        return -1;
    }
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        const ClearingJob *j = &day->clearing[i];
        if (j->kind && j->part == part && j->cell.x == cell.x && j->cell.y == cell.y) {
            // A timed outer job may follow a first clear on either map.
            return original || day_has_cleared(day) ? i : -1;
        }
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
    if (!valid_outer_count(day)) return 0;
    int count = day->outer_parcels;
    for (int bits = day->sectors & (ALL_SECTORS ^ CENTER); bits; bits &= bits - 1)
        ++count;
    return count;
}

int day_price(const FirstDay *day)
{
    return city_price(day_expansions(day));
}

static bool valid_sectors(const FirstDay *day)
{
    if (!valid_outer_count(day) || ((day->outer_cleared || day->signed_layout) && !day->outer_parcels) ||
        (day->sectors & CENTER) != CENTER ||
        (day->sectors & ~ALL_SECTORS)) return false;
    // An outer route can reach a corner from beyond this mask. The city
    // reader checks the full connected component after loading those parcels.
    if (day->outer_parcels) return true;
    int reached = CENTER;
    for (;;) {
        int more = neighbors(reached) & day->sectors & ~reached;
        if (!more) return reached == day->sectors;
        reached |= more;
    }
}

bool day_expand(FirstDay *day, int sector)
{
    if (!valid_sectors(day) || !day_adjacent(day, sector)) return false;
    int price = day_price(day);
    if (day->kitchen.coins < price) return false;
    FirstDay next = *day;
    next.kitchen.coins -= price;
    // Quest 40039 pays once across both the original and outer parcels.
    if (day_expansions(day) == 0 && !day_credit(&next, (Payout){10,25,0})) return false;
    next.sectors |= 1 << sector;
    *day = next;
    return true;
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
    if (lot >= FIRST_CITY_POT) return plot_mask_has(day->pot_flips,lot-FIRST_CITY_POT);
    LotMask bit = lot_bit(lot);
    return (day->lot_flips & bit ? 1 : 0) | (day->lot_backs & bit ? 2 : 0);
}

static bool original_square(Cell c, int size)
{
    return c.x >= 0 && c.y >= 0 && c.x <= TOWN_SIZE-size && c.y <= TOWN_SIZE-size;
}

// Only these origins could mean either an old compact school or a new
// campus that the player explicitly placed across the eastern/southern edge.
static bool campus_crossing(Cell c)
{
    return original_square(c,footprints[BOATING_SCHOOL].w) && !original_square(c,CAMPUS_SIZE);
}

static void place_lot(FirstDay *day, int lot, Cell origin, int facing)
{
    if (lot == SCHOOL_LOT && (day->lots[lot].x != origin.x || day->lots[lot].y != origin.y))
        day->outer_campus = signed_layout(day) && campus_crossing(origin);
    day->lots[lot] = origin;
    if (lot >= FIRST_CITY_POT) {
        plot_mask_set(&day->pot_seams,lot-FIRST_CITY_POT,sentinel(origin));
        plot_mask_set(&day->pot_flips,lot-FIRST_CITY_POT,facing != 0);
        return;
    }
    LotMask bit = lot_bit(lot);
    day->seam_lots = (day->seam_lots & ~bit) | (sentinel(origin) ? bit : 0);
    day->lot_flips = (day->lot_flips & ~bit) | (facing & 1 ? bit : 0);
    day->lot_backs = (day->lot_backs & ~bit) | (facing & 2 ? bit : 0);
}

static void place_plot(FirstDay *day, int plot, Cell origin)
{
    day->extra_plots[plot] = origin;
    plot_mask_set(&day->seam_plots,plot,sentinel(origin));
}

static bool valid_facing(int kind, int facing)
{
    return facing == 0 || (facing == 1 && catalog_flippable(kind)) ||
           ((facing == 2 || facing == 3) && catalog_rotatable(kind));
}

static PlaceResult check_site(const FirstDay *day, const Town *town, Object object,
                              int moving, int flipped, bool campus, TownCoverage *coverage)
{
    if (object.kind < 0 || object.kind >= MAX_KINDS ||
        !valid_facing(object.kind, flipped)) return PLACE_INVALID;
    Footprint f = campus ? (Footprint){CAMPUS_SIZE,CAMPUS_SIZE} : oriented(footprints[object.kind], flipped);
    int margin = layout_margin(day);
    PlaceResult result = coverage ? town_check_append(town,footprints,object,f,margin,coverage)
                                  : town_check_extended(town,footprints,object,moving,f,margin);
    if (result != PLACE_OK) return result;
    if (moving >= 0 && town->objects[moving].kind != object.kind) return PLACE_INVALID;
    for (int y = object.y; y < object.y + f.h; ++y)
        for (int x = object.x; x < object.x + f.w; ++x) {
            Cell cell = {x,y};
            if (!town_inside(cell)) continue; // City checks the outer cells.
            if (!day_owned(day,cell)) return PLACE_OUTSIDE;
            if (day_find_at(day,cell) >= 0) return PLACE_OCCUPIED;
        }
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
    if (i < 0 || i >= town->count) return false;
    Object school = town->objects[i];
    if (school.kind != BOATING_SCHOOL || !original_square((Cell){school.x,school.y},CAMPUS_SIZE) ||
        check_site(day,town,school,i,town->flipped[i],true,NULL) != PLACE_OK) return false;
    town->expanded_index_plus1 = i+1;
    town->expanded_size = (Footprint){CAMPUS_SIZE,CAMPUS_SIZE};
    return true;
}

bool day_road(FirstDay *day, Town *town, Cell cell, bool paved)
{
    if (!day_built(day, PINEAPPLE_LOT) || !day_owned(day, cell) ||
        paved_at(day, cell) == paved || day_find_at(day,cell) >= 0 ||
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
    _Static_assert(DAY_OPENING+LOT_COUNT+EXTRA_PLOTS+TREE_LIMIT+PRIZE_LIMIT+LIGHT_LIMIT <= MAX_OBJECTS,
                   "Story capacity");
    static const int kinds[DAY_OPENING] = {
        KRUSTY_KRAB, CONE_HOME, SEED_SHOP, GARDEN, GARDEN, GARDEN
    };
    if (!valid_sectors(day)) return false;
    if (!signed_layout(day) && (day->seam_lots || plot_mask_any(day->seam_plots) ||
                                plot_mask_any(day->pot_seams) || day->outer_campus)) return false;
    if (day->outer_campus && !campus_crossing(day->lots[SCHOOL_LOT])) return false;
    if ((day->stored_decor & ~DECOR_MASK) ||
        (day->stored_decor && !day_built(day,PINEAPPLE_LOT))) return false;
    _Static_assert((int)CITY_POTS <= PLOT_MASK_BITS, "Extend the paid pot masks");
    _Static_assert((int)EXTRA_PLOTS <= PLOT_MASK_BITS, "Extend plot origin mask");
    if ((day->lot_flips | day->lot_backs | day->seam_lots) >> FIRST_CITY_POT ||
        !plot_mask_fits(day->pot_flips,CITY_POTS) || !plot_mask_fits(day->pot_seams,CITY_POTS) ||
        !plot_mask_fits(day->seam_plots,EXTRA_PLOTS)) return false;
    if (((unsigned)day->opening_flips | day->opening_backs) >= (1u << DAY_OPENING)) return false;
    // Both runs form one sequence. The City save checks civilian progress
    // once the households have been read.
    for (int i = day_slots(day,POTS); i < POT_LIMIT; ++i) {
        int lot = pot_lot(i);
        Job job = day->kitchen.jobs[job_slot(POTS,i)];
        if (day_placed(day,lot) || day->construction[lot] || job.food != -1 || job.ticks) return false;
    }
    Town next = {0};
    TownCoverage coverage = {0};
    for (int y = 0; y < TOWN_SIZE; ++y) {
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Cell cell = {x, y};
            bool changed = road_changed(day, cell);
            if (changed && (!day_built(day, PINEAPPLE_LOT) || !day_owned(day, cell))) return false;
            next.paths[y][x] = starter_road(cell) != changed;
            if (next.paths[y][x] && day_find_at(day,cell) >= 0) return false;
        }
    }
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        const ClearingJob *job = &day->clearing[i];
        if (!job->kind) continue;
        Cell c = job->cell;
        if (town_inside(c)) {
            if (!day_owned(day, c) || next.paths[c.y][c.x]) return false;
        } else if (day_clearing(day,c,job->part) != i) return false;
    }
    for (int i = 0; i < DAY_OPENING + LOT_COUNT; ++i) {
        bool opening = i < DAY_OPENING;
        Cell c = opening ? day->opening[i] : day->lots[i - DAY_OPENING];
        int flipped = opening ? ((day->opening_flips >> i) & 1) |
                                (day->opening_backs & (1u << i) ? 2 : 0)
                              : day_lot_facing(day, i - DAY_OPENING);
        bool seam = !opening && lot_seam(day,i-DAY_OPENING);
        if (seam && !sentinel(c)) return false;
        if (!opening && day_stored(day,i-DAY_OPENING)) {
            if (seam || !sentinel(c) || !valid_facing(lot_kinds[i-DAY_OPENING],flipped)) return false;
            continue;
        }
        if (!opening && sentinel(c) && !seam) {
            if (flipped) return false;
            continue;
        }
        Object o = {opening ? kinds[i] : lot_kinds[i - DAY_OPENING], c.x, c.y};
        // A school that could not be a legacy placement must reserve the
        // entire course now, before adding any later lots, trees or lights.
        bool campus = o.kind == BOATING_SCHOOL &&
                      (day->outer_campus || !original_square(c,footprints[BOATING_SCHOOL].w));
        if (check_site(day,&next,o,-1,flipped,campus,&coverage) != PLACE_OK) return false;
        if (campus) {
            next.expanded_index_plus1 = next.count+1;
            next.expanded_size = (Footprint){CAMPUS_SIZE,CAMPUS_SIZE};
        }
        next.flipped[next.count] = (unsigned char)flipped;
        next.objects[next.count++] = o;
    }
    int story = day_story_plots(day);
    if (!story || (day->city_plots && day_housing_status(day) != HOUSING_READY)) return false;
    int purchased = story - START_PLOTS + day->city_plots;
    for (int i = 0; i < EXTRA_PLOTS; ++i) {
        Cell c = day->extra_plots[i];
        bool seam = plot_seam(day,i);
        if (seam && !sentinel(c)) return false;
        if (i >= purchased) {
            if (seam || !sentinel(c)) return false;
            continue;
        }
        Object o = {GARDEN, c.x, c.y};
        if (check_site(day,&next,o,-1,0,false,&coverage) != PLACE_OK) return false;
        next.objects[next.count++] = o;
    }
    if (!orchard_valid(day)) return false;
    for (int i = 0; i < TREE_LIMIT && day->trees[i].kind; ++i) {
        FruitTree tree = day->trees[i];
        Object o = {tree.kind,tree.x,tree.y};
        if (check_site(day,&next,o,-1,0,false,&coverage) != PLACE_OK) return false;
        next.objects[next.count++] = o;
    }
    if (!prizes_valid(day)) return false;
    for (int i = 0; i < PRIZE_LIMIT; ++i) {
        Prize p = day->prizes[i];
        if (!p.placed) continue;
        Object o = {p.kind,p.x,p.y};
        if (!day_built(day,PINEAPPLE_LOT) ||
            check_site(day,&next,o,-1,p.facing,false,&coverage) != PLACE_OK) return false;
        next.flipped[next.count] = (unsigned char)p.facing;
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
            check_site(day,&next,o,-1,flipped,false,&coverage) != PLACE_OK) return false;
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
    case NEPTUNE: return day->neptune_rent;
    case PEARL: return day->pearl_rent;
    case GENE: return day->gene_rent;
    case MAN_RAY: return day->man_ray_rent;
    case BOT_RED: return day->workshop_rent;
    case OFFICER_TALL: case OFFICER_SHORT: return day->police_rent[who-OFFICER_TALL];
    default: return who >= FRANK ? day->household_rent[who-FRANK] : 0;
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
    case NEPTUNE: day->neptune_rent = ticks; break;
    case PEARL: day->pearl_rent = ticks; break;
    case GENE: day->gene_rent = ticks; break;
    case MAN_RAY: day->man_ray_rent = ticks; break;
    case BOT_RED: day->workshop_rent = ticks; break;
    case OFFICER_TALL: case OFFICER_SHORT: day->police_rent[who-OFFICER_TALL] = ticks; break;
    default: if (who >= FRANK) day->household_rent[who-FRANK] = ticks;
    }
}

// A lesson queues Toast as the *next* wish, never replacing an existing meal
// or restarting its hunger clock. Product IDs survive changes in menu order.
static const struct { Resident teacher; Food result; } lessons[] = {
    {KRABS, CROUTONS}, {SPONGEBOB, SEA_SIR_SALAD}
};
enum { LESSONS = sizeof lessons / sizeof lessons[0], LESSON_WISH = TOAST };
_Static_assert(LESSONS == sizeof ((FirstDay *)0)->learned / sizeof(int), "Update saved lessons");

bool day_learned(const FirstDay *day, int product)
{
    for (int i = 0; i < LESSONS; ++i)
        if (product > 0 && day->learned[i] == product) return true;
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food)
        if (recipes[food].did == product) return dish_learned(day,food);
    return false;
}

static int lesson_at(const FirstDay *day, int who, int elapsed)
{
    if ((unsigned)who >= RESIDENT_COUNT || !day_built(day,BAKERY_LOT)) return -1;
    for (int i = 0; i < LESSONS; ++i) {
        if (day->learned[i]) continue;
        if ((int)lessons[i].teacher != who) return -1;
        if (lessons[i].result == SEA_SIR_SALAD && !day->croutons_made) return -1;
        return lessons[i].result;
    }
    // Even an ordinary Toast roll must wait to teach a later recipe. Delivery
    // and the discovery board both consult this before crediting the meal.
    if (day->shake_window[who] > elapsed) return -1;
    return dish_lesson(day,who);
}

int day_lesson(const FirstDay *day, int who)
{
    return lesson_at(day,who,0);
}

static void learn(FirstDay *day, int food)
{
    for (int i = 0; i < LESSONS; ++i)
        if ((int)lessons[i].result == food) day->learned[i] = recipes[food].did;
    dish_learn(day,food);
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
    if (late_dish(food)) return dish_learned(day,food);
    if (food == SEA_FLOWER || food == CUP_CORAL || food == BOUQUET)
        return day_built(day,FLOWER_LOT) && flower_learned(day);
    if (food == CAPSIZE) return day_built(day,PERFUME_LOT);
    if (food == TOAST) return day_built(day,BAKERY_LOT);
    if (food == FOOD_KELP) return day_built(day,NET_LOT);
    if (food == KELP_SHAKE) return day_built(day,KELPSHAKE_LOT);
    if (food == SEA_SALT) return day_built(day,ICE_CREAM_LOT);
    if (food == BANANA) return day_built(day,MARKET_LOT) && town_level(day->kitchen.xp).number >= 8;
    if (food == BANANA_ICE || food == SALTY_BANANA)
        return day_built(day,ICE_CREAM_LOT) && day_built(day,MARKET_LOT);
    if (food == SPONGE_CAKE) return day_built(day,BAKERY_LOT) && town_level(day->kitchen.xp).number >= 8;
    if (food == POTATO) return day_built(day,NET_LOT) && town_level(day->kitchen.xp).number >= 9;
    if (food == KELP_FRIES) return day_recipe(day,CROUTONS) && day_recipe(day,POTATO);
    if (food == BANANA_BREAD) return day_recipe(day,CROUTONS) && day_recipe(day,BANANA);
    if (food == CROUTONS || food == SEA_SIR_SALAD) return day_learned(day,recipes[food].did);
    if (food == PAPRIKA) return day_built(day,MARKET_LOT);
    if (food == CHUM_FRIES)
        return day_built(day,CHUMINATOR_LOT) && day_recipe(day,POTATO) && day_recipe(day,PAPRIKA);
    if (food == CHUM_CHUNKS || food == CHUM_PATTY || food == CHUM_BURGER ||
        food == CHUM_SLURRY || food == CHUM_GREASE || food == CHUM_SHAKE)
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

static int unit_resident(int unit_id)
{
    for (int who = 0; who < RESIDENT_COUNT; ++who)
        if (unit_id == resident_unit(who)) return who;
    return -1;
}

bool unit_accepts_food(int unit_id, int food)
{
    if (!wish_food(food)) return false;
    int who = unit_resident(unit_id);
    if (chum_meal(food)) return chum_diner(who);
    // Mr. Krabs never wishes for this on his own, only in his Navy Uniform.
    if (food == SAILORS_SURPRISE) return who == KRABS;
    // It stood in for the Dutchman's Double, and an older town can still hold that wish.
    if (food == JELLY_PATTY && who == MARTHA) return true;
    // Residents added from Neptune onward never had legacy wishes from the shared menu.
    // Neither did anybody for a dish that came later.
    if (who >= NEPTUNE || food == BANANA_ICE || late_dish(food)) return preference_weight(who,food) != 0;
    if (food == KELP_FRIES) return unit_id == resident_unit(SANDY);
    if (food == BANANA_BREAD)
        return unit_id == resident_unit(SPONGEBOB) || unit_id == resident_unit(DAVE) ||
               unit_id == resident_unit(LARRY);
    if (food == SEA_SALT || food == SALTY_BANANA)
        return unit_id == resident_unit(DAVE) || unit_id == resident_unit(SPONGEBOB);
    if (food == KELP_SHAKE)
        return unit_id == resident_unit(DAVE) || unit_id == resident_unit(SPONGEBOB) ||
               unit_id == resident_unit(PATRICK);
    if (unit_id >= resident_unit(BOT_RED) && unit_id <= resident_unit(BOT_BLUE))
        return food == TOAST;
    if (unit_id == SQUIDWARD_UNIT || unit_id == PLANKTON_UNIT)
        return food != BURGER && food != JELLY_PATTY;
    return true;
}

// Resources.csv fullness in seconds, before the 1–3 second wish delay.
static const int fullness[FOOD_COUNT] = {
    [BURGER]=360, [SALAD]=315, [TOAST]=240, [JELLIED_TOAST]=240, [JELLY_PATTY]=240,
    [APPLE_JUICE]=360, [ORANGE_JUICE]=420, [SEA_SIR_SALAD]=1620, [CHUM_BURGER]=240,
    [LEMONADE]=480, [LIMEADE]=864, [ORANGE_NUT]=600, [CITRUS_SLURVEY]=21600,
    [KELP_SHAKE]=240, [SEA_SALT]=600, [SALTY_BANANA]=600,
    [KELP_FRIES]=5400, [BANANA_BREAD]=600, [BANANA_ICE]=1080,
    [TOMATO_BISQUE]=43200, [DUTCHMANS_DOUBLE]=1080, [SEAWEED_SALAD]=600, [CRYING_JOHNNY]=480,
    [BRUSCHETTA]=1620, [VEGGIE_PATTY]=360, [KETCHUP_KABOBS]=3240, [WANNANANA]=600,
    [LEMON_GELATO]=1620, [SAILORS_SURPRISE]=120,
    // Chum keeps a resident full for two production minutes per recipe hour.
    [KRABBY_KLONE]=2880, [CHUM_SHAKE]=120, [CHUM_FRIES]=480
};

int meal_fullness(int food)
{
    return (unsigned)food < FOOD_COUNT ? fullness[food]*SIM_HZ : 0;
}

int day_wish_wait_limit(const FirstDay *day, int foods)
{
    int seconds = 0;
    for (int food = 0; food < foods && food < FOOD_COUNT; ++food) {
        // Nobody could eat this while there were fewer foods. Older files count on that.
        if (food == BANANA_ICE && foods <= FIRST_DISH) continue;
        if (fullness[food] > seconds && day_recipe(day,food)) seconds = fullness[food];
    }
    return (seconds+3)*SIM_HZ;
}

static bool eligible_meal(const FirstDay *day, int who, int food)
{
    // Older slots can contain playable meals outside today's ordinary pool.
    // The preference table only affects the next roll, never an existing cloud.
    return unit_accepts_food(resident_unit(who), food) && day_recipe(day, food);
}

static bool new_lot_allowed(const FirstDay *day, int lot)
{
    if (lot == FLOWER_LOT)
        return day_built(day,PINEAPPLE_LOT) && town_level(day->kitchen.xp).number >= FLOWER_LEVEL;
    if (lot_kinds[lot] == FLOWER_POT) return day_built(day,FLOWER_LOT);
    if (lot == PERFUME_LOT)
        return day_built(day,FIRST_POT) && town_level(day->kitchen.xp).number >= PERFUME_LEVEL &&
               (day_present(day,JUDY) || day_present(day,PUFF));
    if (lot == ICE_CREAM_LOT)
        return day_built(day,PINEAPPLE_LOT) && town_level(day->kitchen.xp).number >= ICE_CREAM_LEVEL;
    if (lot == POLICE_LOT)
        return day_built(day,BAKERY_LOT) && town_level(day->kitchen.xp).number >= 4;
    if (lot == JAIL_LOT)
        return day_built(day,BAKERY_LOT) && town_level(day->kitchen.xp).number >= JAIL_LEVEL;
    if (lot == FRANK_LOT)
        return day_built(day,HARRY_LOT) && town_level(day->kitchen.xp).number >= FRANK_LEVEL;
    if (lot == MARTHA_LOT)
        return day_built(day,FRANK_LOT) && town_level(day->kitchen.xp).number >= MARTHA_LEVEL;
    if (lot == TOMMY_LOT)
        return day_built(day,MARTHA_LOT) && town_level(day->kitchen.xp).number >= TOMMY_LEVEL;
    if (lot == BILL_LOT) return day_built(day,BAKERY_LOT);
    if (lot == SQUILLIAM_LOT) return quest_current(day,PEACE_AT_LAST) < 0;
    if (lot == KEVIN_LOT) return day->fishing_done >= KEVIN_CATCHES;
    if (lot == REG_LOT)
        return day_built(day,BAKERY_LOT) && town_level(day->kitchen.xp).number >= REG_LEVEL;
    if (lot == JOHN_LOT)
        return day_built(day,TOMMY_LOT) && town_level(day->kitchen.xp).number >= JOHN_LEVEL;
    if (lot == SUSIE_LOT)
        return day_built(day,JOHN_LOT) && town_level(day->kitchen.xp).number >= SUSIE_LEVEL;
    if (lot == TYLER_LOT)
        return day_built(day,SUSIE_LOT) && town_level(day->kitchen.xp).number >= TYLER_LEVEL;
    if (lot == SOPHIE_LOT)
        return day_built(day,TYLER_LOT) && town_level(day->kitchen.xp).number >= SOPHIE_LEVEL;
    if (lot == LENNY_LOT)
        return day_built(day,SOPHIE_LOT) && town_level(day->kitchen.xp).number >= LENNY_LEVEL;
    if (lot == BOB_LOT)
        return day_built(day,LENNY_LOT) && town_level(day->kitchen.xp).number >= BOB_LEVEL;
    if (lot == CINEMA_LOT || lot == SCHOOL_LOT || lot == ANCHOR_LOT)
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
        return day_built(day, BAKERY_LOT) && day_expansions(day) && day_has_cleared(day);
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
    if (!kelp_supply_valid(day,NULL,NULL) ||
        (day->kelp_harvests && !day_recipe(day,FOOD_KELP)) ||
        (day->shakes_made && !day_recipe(day,KELP_SHAKE)) ||
        (unsigned)day->kelp_furry > 1 || (unsigned)day->kelp_recovered > 1 ||
        (unsigned)day->kelp_reward > 1 || (day->kelp_reward && !kelp_goal(day)) ||
        day->kelp_furry != (day->kelp_recovered || day->fur_ticks[DAVE])) return false;

    int drinks = 0, pending = 0, minimum = 0;
    int64_t meals = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        int window = day->shake_window[i], fur = day->fur_ticks[i];
        if ((unsigned)window > SHAKE_WINDOW || (unsigned)fur > FUR_TICKS || (window && fur))
            return false;
        if (recipe_drink(day->wishes[i].food) && day->wishes[i].food != CHUM_SHAKE) ++drinks;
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
    if ((unsigned)day->extra_freezers >= FREEZER_COUNT ||
        (day->extra_freezers && !day_built(day,ICE_CREAM_LOT))) return false;
    if (day->karen_line < 0 || day->karen_line > KAREN_LINES ||
        (day->karen_line && !day_built(day,CHUM_LOT))) return false;
    if ((unsigned)day->pearl_line > PEARL_LINES ||
        (day->pearl_line && !day_built(day,ANCHOR_LOT))) return false;
    for (int i = 0; i < NEWCOMERS; ++i) {
        int line = day->newcomer_line[i];
        if (line < LINES_DONE || line > newcomer_lines(BILL+i) ||
            (line && !day_newcomer_ready(day,BILL+i))) return false;
    }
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
    if ((unsigned)day->neptune_joined > 1 || (day->neptune_joined &&
        (!day_built(day,MUSEUM_LOT) || !(day->harvests & COLLECTED_BURGER)))) return false;
    if ((unsigned)day->gene_joined > 1 || (day->gene_joined && !day_built(day,CINEMA_LOT))) return false;
    if (!outfits_valid(day) || !dishes_valid(day) || !passport_valid(day) || !daily_valid(day) || !finds_valid(day) || !kelp_valid(day) || !gifts_valid(day) || !fishing_valid(day) ||
        !work_valid(day) || !lessons_valid(day) ||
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
    int counts[STATION_COUNT] = {0};
    for (int i = 0; i < JOB_COUNT; ++i) {
        int food = day->kitchen.jobs[i].food;
        if (food != -1 && (!slot_open(day,i,counts) || !day_recipe(day, food) ||
            day->kitchen.jobs[i].ticks > day_recipe_ticks(day,food))) return false;
    }
    // The cloud stores the next meal, not the one that set the wait.
    int max_wait = day_wish_wait_limit(day,PAPRIKA);
    int chum_wait = day_wish_wait_limit(day,FOOD_COUNT);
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
        if ((chum_diner(i) || i >= NEPTUNE) && !day_present(day,i)) {
            if (w.food != first_meals[i] || w.wait || w.served) return false;
            continue;
        }
        if (!eligible_meal(day, i, w.food) || w.wait < 0 ||
            w.wait > (chum_diner(i) ? chum_wait : max_wait) || w.served < 0 ||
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
            (deck_debris(j.kind) && town_inside(j.cell)) || !day_expansions(day) || !day_has_cleared(day) ||
            day_clearing(day, j.cell, j.part) != i || day_cleared(day, j.cell, j.part))
            return false;
    }
    Town town;
    return day_town(day, &town);
}

bool day_unlocked(const FirstDay *day, int lot)
{
    if (lot < 0 || lot >= LOT_COUNT || day_placed(day,lot) || day_stored(day,lot)) return false;
    if (lot_kinds[lot] == FLOWER_POT && (lot > LAST_POT || pot_lot(day_slots(day,POTS)) != lot))
        return false;
    return lot_allowed(day,lot);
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
    return check_site(day,town,object,moving,flipped,campus,NULL);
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

bool day_store_decor(FirstDay *day, Town *town, int lot)
{
    if (!day_can_store(day,lot)) return false;
    int index = day_lot_index(day,lot);
    if (index < 0 || index >= town->count || town->objects[index].kind != lot_kinds[lot]) return false;
    FirstDay next = *day;
    next.lots[lot] = (Cell){-1,-1};
    next.seam_lots &= ~lot_bit(lot);
    next.stored_decor |= 1u << lot;
    if (!day_town(&next,town)) return false;
    *day = next;
    return true;
}

bool day_restore_decor(FirstDay *day, Town *town, Object object, int facing)
{
    int lot = decor_lot(object.kind);
    if (!day_stored(day,lot) || day_placed(day,lot) ||
        day_check_facing(day,town,object,-1,facing) != PLACE_OK) return false;
    FirstDay next = *day;
    next.stored_decor &= ~(1u << lot);
    place_lot(&next,lot,(Cell){object.x,object.y},facing);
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
    int prize = prize_slot(day,town,index);
    if (prize >= 0) {
        next.prizes[prize] = (Prize){object.kind,origin.x,origin.y,flipped,1};
    } else if (light_type(object.kind) >= 0) {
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
            place_lot(&next, lot, origin, flipped);
        } else {
            if (object.kind != GARDEN || offset >= day_slots(day, FARM) - START_PLOTS)
                return false;
            place_plot(&next, offset, origin);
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
    [KELPSHAKE_LOT]={0,10,0}, [ICE_CREAM_LOT]={0,10,0},
    [FLOWER_LOT]={0,10,0}, [PERFUME_LOT]={0,10,0}, [ANCHOR_LOT]={0,10,0}, [JAIL_LOT]={0,10,0},
    [FRANK_LOT]={0,10,0}, [MARTHA_LOT]={0,10,0}, [TOMMY_LOT]={0,10,0},
    [BILL_LOT]={0,25,0}, [SQUILLIAM_LOT]={0,10,0}, [KEVIN_LOT]={10,10,0}, [REG_LOT]={0,10,0},
    [JOHN_LOT]={0,10,0}, [SUSIE_LOT]={0,10,0}, [TYLER_LOT]={0,10,0},
    [SOPHIE_LOT]={0,10,0}, [LENNY_LOT]={0,10,0}, [BOB_LOT]={0,10,0}
};

static bool finish_build(FirstDay *day, int lot)
{
    Payout reward = lot_kinds[lot] == FLOWER_POT ? (Payout){0,5,0} : build_bonus[lot];
    if (!day_credit(day,reward)) return false;
    if (lot == NET_LOT) {
        // Separate stream: fishing never changes the next wish or bonus.
        unsigned seed = day->random;
        for (int i = 0; i < NAME_SIZE && day->name[i]; ++i)
            seed = (seed ^ (unsigned char)day->name[i]) * 16777619u;
        day->fishing_seed = 1 + (int)(seed % INT_MAX);
    }
    day->construction[lot] = 0;
    if (lot == FLOWER_LOT) day->gifts[0].recipient = SPONGEBOB+1;
    if (lot == PERFUME_LOT) day->gifts[1].recipient = (day_present(day,JUDY) ? JUDY : PUFF)+1;
    if (lot == WORKSHOP_LOT) day->workshop_welcome = 1;
    if (lot == POLICE_LOT) day->police_welcome = 1;
    if (lot == ANCHOR_LOT) day->pearl_line = 1;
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

LotMask day_build_step(FirstDay *day, int ticks)
{
    if (ticks <= 0) return 0;
    LotMask completed = 0;
    WorkQueue queue = {0};
    // City pots are instant. Only the original lots have construction bits.
    for (int i = 0; i < FIRST_CITY_POT; ++i) {
        int left = day->construction[i];
        if (!left) continue;
        int available = ticks-work_reserve(&queue,work_lot_duration(day,i));
        if (available <= 0) continue;
        int rate = day->builder == i + 1 ? 2 : 1;
        if (available <= (left - 1) / rate) day->construction[i] -= available * rate;
        else if (finish_build(day, i)) completed |= lot_bit(i);
        else day->construction[i] = 1; // Retry if the wallet filled during construction.
    }
    return completed;
}

static bool place_build(City *city, FirstDay *day, Town *town, Object object, int flipped, bool timed)
{
    Cell origin = {object.x, object.y};
    if (!day_layout_cell(day,origin) || !valid_facing(object.kind, flipped)) return false;
    // Validate before reconstructing: a new object must never force an
    // existing campus into the compact compatibility layout.
    if (city && (object.kind == GARDEN || object.kind == FLOWER_POT || orchard_kind(object.kind))) {
        // A stale preview can have the same object count but a different occupied cell.
        Town current;
        if (!day_town(day,&current) || town->count != current.count ||
            day_check_facing(day,town,object,-1,flipped) != PLACE_OK ||
            city_check_story(city,&current,object,-1,flipped) != PLACE_OK) return false;
    } else if ((object.kind == BOATING_SCHOOL && (timed || signed_layout(day))) || day_placed(day,SCHOOL_LOT)) {
        Town current;
        if (!day_town(day,&current) || day_check_facing(day,&current,object,-1,flipped) != PLACE_OK)
            return false;
    }
    FirstDay next;
    if (orchard_kind(object.kind)) {
        if (flipped || !orchard_plant_next(city,day,object,&next)) return false;
    } else {
        next = *day;
        int type = light_type(object.kind);
        if (type >= 0) {
            int n = day_lights(day);
            if (!day_built(day,PINEAPPLE_LOT) || n == LIGHT_LIMIT ||
                day->kitchen.coins < light_prices[type]) return false;
            next.lights[n] = object;
            if (flipped) next.light_flips |= UINT32_C(1) << n;
            next.kitchen.coins -= light_prices[type];
        } else if (object.kind == GARDEN) {
            int plots = day_slots(day, FARM), price = city_plot_price(city,day);
            if (!price || day->kitchen.coins < price) return false;
            // The last Story plot and a City plot can have the same price.
            if (plots - day->city_plots == day_plot_limit(day)) ++next.city_plots;
            place_plot(&next, plots - START_PLOTS, origin);
            next.kitchen.coins -= price;
        } else {
            int lot = 0;
            while (lot < LOT_COUNT && (object.kind != lot_kinds[lot] || day_placed(day,lot))) ++lot;
            if (lot == LOT_COUNT || day->kitchen.coins < lot_prices[lot]) return false;
            bool available = object.kind == FLOWER_POT ? city_pot_available(city,day,lot) :
                                                        day_unlocked(day,lot);
            if (!available) return false;
            place_lot(&next, lot, origin, flipped);
            next.kitchen.coins -= lot_prices[lot];
            if (timed && build_ticks(lot)) {
                if (!city_work_slots(city,day) || !day_can_credit(&next, build_bonus[lot])) return false;
                next.construction[lot] = build_ticks(lot);
            } else if (!finish_build(&next, lot)) return false;
        }
    }
    if (!day_town(&next, town)) return false;
    *day = next;
    return true;
}

bool day_build_facing(FirstDay *day, Town *town, Object object, int flipped)
{
    return place_build(NULL, day, town, object, flipped, false);
}

bool day_begin_build(FirstDay *day, Town *town, Object object, int flipped)
{
    return city_begin_build(NULL,day,town,object,flipped);
}

bool city_begin_build(City *city, FirstDay *day, Town *town, Object object, int flipped)
{
    if (!day || !town || (city && city_story(city) != day)) return false;
    return place_build(city,day,town,object,flipped,true);
}

bool day_present(const FirstDay *day, int who)
{
    if (who == GENE) return day->gene_joined == 1 && day_built(day,CINEMA_LOT);
    if (who == NEPTUNE) return day->neptune_joined == 1 && day_built(day,MUSEUM_LOT);
    return who == KRABS || day_built(day, day_home_lot(who));
}

bool day_welcome_gene(FirstDay *day)
{
    if (!day || day->gene_joined || !day_built(day,CINEMA_LOT) ||
        !day_credit(day,(Payout){0,10,0})) return false;
    day->gene_joined = 1;
    return true;
}

int newcomer_lines(int who)
{
    static const int lines[NEWCOMERS] = {BILL_LINES, SQUILLIAM_LINES};
    return who >= BILL && who < BILL+NEWCOMERS ? lines[who-BILL] : 0;
}

// Mr. Krabs, Dave and Bill talk when the house goes on sale, even if it is
// already standing. Squilliam greets Squidward once he has moved in.
bool day_newcomer_ready(const FirstDay *day, int who)
{
    return day && ((who == BILL && day_built(day,BAKERY_LOT)) ||
                   (who == SQUILLIAM && day_built(day,SQUILLIAM_LOT)));
}

bool day_neptune_ready(const FirstDay *day)
{
    return day && !day->neptune_joined && day_built(day,MUSEUM_LOT) && (day->harvests & COLLECTED_BURGER);
}

bool day_welcome_neptune(FirstDay *day)
{
    if (!day_neptune_ready(day) || !day_credit(day,(Payout){0,10,0})) return false;
    day->neptune_joined = 1;
    return true;
}

bool day_hungry(const FirstDay *day, int who)
{
    return day && (unsigned)who < RESIDENT_COUNT &&
           !(day->outing.inside & resident_bit(who)) && !tiki_busy(day,who) &&
           (!lagoon_busy(day,who) || day->lagoon.phase == LAGOON_STROLL) && has_wish(day,who);
}

bool day_timed_wish(const FirstDay *day, int who)
{
    // Dave's first Krabby Patty is the required tutorial delivery.
    return day_hungry(day,who) && day->wishes[DAVE].served > 0 && !request_pending(day,who);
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
    for (int i = 0; i < 2; ++i) ready |= countdown(&day->gifts[i].cooldown,ticks);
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
    ready |= countdown(&day->stash_cooldown,ticks);
    return ready;
}

bool day_rent_step(FirstDay *day, int ticks)
{
    bool ready = false;
    // This clock also runs for the full absence when the Pineapple opens
    // partway through it. Clearing starts as soon as the player buys land.
    WorkQueue queue = work_after_lots(day);
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        int *left = &day->clearing[i].ticks;
        if (!*left) continue;
        int available = ticks-work_reserve(&queue,*left);
        if (available > 0) ready |= countdown(left,available);
    }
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
    if (!day || active_ticks <= 0) return false;
    int ticks = production_ticks(active_ticks,fast);
    if (!day_built(day, PINEAPPLE_LOT)) return day_rent_step(day,ticks);
    market_step(day,active_ticks);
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
    ready |= day_critic_step(day,active_ticks,fast,false);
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
    return production_eta(day->boost[recipes[food].station],ticks,fast);
}

int production_eta(int boost, int ticks, bool fast)
{
    if (ticks <= 0) return 0;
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

void job_apply_upgrade(Job *job, int tier)
{
    if (!job || tier < 1 || tier > UPGRADE_LIMIT) return;
    // Keep the remaining fraction, rounding up so the final tick stays live.
    int old = 10-(tier-1);
    job->ticks -= job->ticks / old;
}

bool day_upgrade(FirstDay *day, Station station)
{
    int cost = day_upgrade_cost(day,station);
    if (!cost || cost > day->jelly) return false;
    day->jelly -= cost;
    int tier = ++day->upgrades[station];
    int slots = day_slots(day,station);
    for (int i = 0; i < slots; ++i)
        job_apply_upgrade(&day->kitchen.jobs[job_slot(station,i)],tier);
    return true;
}

bool day_can_start(const FirstDay *day, int slot, int food)
{
    return slot_open(day,slot,NULL) && day_recipe(day, food) && day->jelly >= recipe_jelly(food) &&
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
    return day && day_discard_with_slots(day,slot,food,day_slots(day,job_station(slot)));
}

bool day_discard_with_slots(FirstDay *day, int slot, int food, int slots)
{
    if (!day || slots <= 0 || food < 0 || food >= FOOD_COUNT || !slot_open(day,slot,NULL) ||
        !day_recipe(day,food) || !kitchen_valid(&day->kitchen)) return false;
    Job *job = &day->kitchen.jobs[slot];
    if (job->food != food || job->ticks ||
        batch_fits_limit(&day->kitchen,food,day_stock_limit_with_slots(day,food,slots))) return false;
    *job = (Job){-1, 0};
    return true;
}

bool day_collect(FirstDay *day, int slot)
{
    return day && day_collect_with_slots(day,slot,day_slots(day,job_station(slot)));
}

// One committed station pickup, including each successful job of a Shift pickup.
// The journal counts batches; craft_collect observers get the actual portion count.
void day_craft_collected(FirstDay *day, int food, int portions)
{
    if (food == JELLIED_TOAST) day->jelly_toast_made = 1;
    if (food == CHUM_BURGER) day->chum_made = 1;
    if (food == FOOD_KELP) ++day->kelp_harvests;
    if (food == KELP_SHAKE) day->shakes_made += portions;
    if (food == CROUTONS && day->croutons_made < INT_MAX) ++day->croutons_made;
    if (food == SEA_SIR_SALAD && day->salads_made < INT_MAX) ++day->salads_made;
}

bool day_collect_with_slots(FirstDay *day, int slot, int slots)
{
    if (!day || slots <= 0 || !slot_open(day,slot,NULL)) return false;
    int food = day->kitchen.jobs[slot].food;
    if (!day_recipe(day, food)) return false;
    FirstDay next = *day;
    int limit = day_stock_limit_with_slots(day,food,slots);
    if (!kitchen_collect_with_limit(&next.kitchen,slot,limit)) return false;
    // The standalone kitchen already credited the recipe XP. Settle that
    // crossing before evaluating any first-harvest bonuses on the same copy.
    if (!day_credit(&next,level_rewards(day->kitchen.xp,next.kitchen.xp))) return false;
    if (food == FOOD_KELP && next.kelp_harvests == INT_MAX) return false;
    if (food == KELP_SHAKE && next.shakes_made > INT_MAX-recipes[food].yield) return false;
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
    day_craft_collected(day,food,recipes[food].yield);
    return true;
}

int day_rent_left(const FirstDay *day, int who)
{
    // Red alone queues the shared Workshop visit and collects its rent.
    if (who < 0 || who >= RESIDENT_COUNT || !rent_ticks[who]) return -1;
    return day_present(day,who) ? rent_timer(day, who) : -1;
}

bool day_take_rent(FirstDay *day, int who)
{
    if (day_rent_left(day, who) != 0) return false;
    // CharacterBuildings.csv
    static const Payout rents[RESIDENT_COUNT] = {
        [SPONGEBOB]={10,1,0}, [DAVE]={25,2,0}, [PATRICK]={70,6,0}, [SQUIDWARD]={30,2,0},
        [SANDY]={100,18,0}, [JUDY]={40,3,0}, [HARRY]={40,3,0}, [LARRY]={240,30,0},
        [PUFF]={140,28,0}, [BOT_RED]={100,18,0},
        [OFFICER_TALL]={25,2,0}, [OFFICER_SHORT]={25,2,0}, [NEPTUNE]={80,12,0}, [PEARL]={60,8,0},
        [GENE]={60,5,0}, [MAN_RAY]={120,10,0}, [FRANK]={50,4,0}, [MARTHA]={60,5,0}, [TOMMY]={70,6,0},
        [BILL]={30,2,0}, [SQUILLIAM]={80,12,0}, [KEVIN]={60,5,0}, [REG]={70,6,0},
        [JOHN]={40,3,0}, [SUSIE]={25,2,0}, [TYLER]={25,2,0}, [SOPHIE]={40,3,0}, [LENNY]={50,4,0}, [BOB]={120,10,0}
    };
    if (!day_credit(day, rents[who])) return false;
    set_rent(day, who, rent_ticks[who]);
    return true;
}

bool day_rent(FirstDay *day)
{
    return day_take_rent(day, SPONGEBOB);
}

int first_meal(int who)
{
    return (unsigned)who < RESIDENT_COUNT ? first_meals[who] : TOAST;
}

int meal_coins(int food)
{
    static const int coins[FOOD_COUNT] = {
        [BURGER]=47, [SALAD]=13, [TOAST]=19, [JELLIED_TOAST]=50, [JELLY_PATTY]=50,
        [APPLE_JUICE]=83, [ORANGE_JUICE]=70, [SEA_SIR_SALAD]=78, [CHUM_BURGER]=50,
        [LEMONADE]=86, [LIMEADE]=90, [ORANGE_NUT]=147, [CITRUS_SLURVEY]=630,
        [KELP_SHAKE]=55, [SEA_SALT]=38, [BANANA_ICE]=88, [SALTY_BANANA]=94,
        [KELP_FRIES]=132, [BANANA_BREAD]=118,
        [TOMATO_BISQUE]=231, [DUTCHMANS_DOUBLE]=79, [SEAWEED_SALAD]=63, [CRYING_JOHNNY]=61,
        [BRUSCHETTA]=56, [VEGGIE_PATTY]=34, [KETCHUP_KABOBS]=50, [WANNANANA]=87,
        [LEMON_GELATO]=91, [SAILORS_SURPRISE]=120,
        // Twice the ingredients, like the Chum Burger: bun 5, lettuce 1.5, onion 4,
        // tomato 1, chum patty 20 and ketchup 2 make 33.5. The supplied game pays nothing.
        [KRABBY_KLONE]=67,
        // Slurry costs 30. Fries take grease (25), one potato batch (18) and paprika (10).
        [CHUM_SHAKE]=60, [CHUM_FRIES]=106
    };
    return (unsigned)food < FOOD_COUNT ? coins[food] : 0;
}

Payout day_offer(const FirstDay *day, int who)
{
    if (!day_hungry(day, who)) return (Payout){0};
    Payout p = {meal_coins(day->wishes[who].food), 1, 0};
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
    uint32_t piece = town_inside(cell) ? (uint32_t)clear_bit(day,cell,part) : cell_hash(cell.x,cell.y);
    unsigned seed = day->random ^ (piece * 0x9e3779b9u);
    int n = (int)roll(&seed, 100);
    switch (offer.jelly_max) {
    case 1: return n < 50;
    case 2: return 1 + (n < 50);
    case 3: return n < 15 ? 1 : n < 25 ? 2 : n < 26 ? 3 : 0;
    case 10: return n < 50 ? 2 * (1 + n / 10) : 0;
    default: return 0;
    }
}

static int outer_root(const City *city, const FirstDay *day, Cell cell)
{
    if (!city || city_story(city) != day || day->outer_parcels <= 0 ||
        !city_owned(city,cell) || city_paved(city,cell) || city_at(city,cell)) return -1;
    return city_root_kind(city,cell);
}

// Settle the reward on the Story copy before committing the one root edit.
// The first clear in either region pays quest 40040 exactly once.
static bool finish_clearing(FirstDay *next, City *city, Cell cell, int part, ClearOffer offer, Payout *paid)
{
    int bonus = offer.seconds ? 0 : 25;
    *paid = (Payout){bonus,bonus + offer.xp,clear_jelly(next,cell,part,offer)};
    if (!day_credit(next,*paid)) return false;
    if (town_inside(cell)) return day_clear(next,cell,part);
    if (!city_clear(city,cell,part)) return false;
    next->outer_cleared = true;
    return true;
}

bool city_start_clearing(City *city, FirstDay *day, Cell cell, int part, Kind kind, Payout *paid)
{
    if (!day || !day_expansions(day) || day_clearing(day,cell,part) >= 0) return false;
    if (town_inside(cell)) {
        if (city_at(city,cell) || deck_debris(kind)) return false;
        if (clear_bit(day, cell, part) < 0 || paved_at(day, cell) || day_tree_at(day,cell) >= 0 ||
            day_find_at(day,cell) >= 0 || day_cleared(day, cell, part)) return false;
        if (signed_layout(day) || day_placed(day,SCHOOL_LOT) || prizes_placed(day)) {
            Town current;
            if (!day_town(day,&current) || town_at(&current,footprints,cell) >= 0) return false;
        }
    } else if (part || outer_root(city,day,cell) != (int)kind) return false;
    ClearOffer offer = day_clear_offer(day, kind);
    if (!offer.cost || day->kitchen.coins < offer.cost) return false;
    if (offer.seconds && !city_work_slots(city,day)) return false;
    // An original root blocks walking only while a timed job occupies it.
    // Keep this check read-only so a brush can roll back the Story snapshot.
    if (offer.seconds && town_inside(cell) &&
        !city_keeps_house_access(city,NULL,cell,(Footprint){1,1},0)) return false;
    int slot = 0;
    while (slot < CLEAR_JOB_COUNT && day->clearing[slot].kind) ++slot;
    if (slot == CLEAR_JOB_COUNT) return false;

    FirstDay next = *day;
    next.kitchen.coins -= offer.cost;
    Payout p = {0};
    if (!offer.seconds) {
        if (!finish_clearing(&next,city,cell,part,offer,&p)) return false;
    } else {
        next.clearing[slot] = (ClearingJob){cell,part,kind,offer.seconds * SIM_HZ};
    }
    *day = next;
    if (paid) *paid = p;
    return true;
}

bool day_start_clearing(FirstDay *day, Cell cell, int part, Kind kind, Payout *paid)
{
    return city_start_clearing(NULL,day,cell,part,kind,paid);
}

bool city_collect_clearing(City *city, FirstDay *day, int index, Payout *paid)
{
    if (!day || index < 0 || index >= CLEAR_JOB_COUNT) return false;
    ClearingJob j = day->clearing[index];
    ClearOffer offer = debris(j.kind);
    if (!offer.cost || j.ticks || !day_expansions(day) || !day_has_cleared(day) ||
        day_clearing(day,j.cell,j.part) != index) return false;
    if (!town_inside(j.cell) && outer_root(city,day,j.cell) != (int)j.kind) return false;
    FirstDay next = *day;
    Payout p;
    if (!finish_clearing(&next,city,j.cell,j.part,offer,&p)) return false;
    next.clearing[index] = (ClearingJob){0};
    *day = next;
    if (paid) *paid = p;
    return true;
}

bool day_collect_clearing(FirstDay *day, int index, Payout *paid)
{
    return city_collect_clearing(NULL,day,index,paid);
}

bool day_cake_unlocked(const FirstDay *day)
{
    return day && day_expansions(day) && day_has_cleared(day) &&
           day_built(day,BAKERY_LOT) && town_level(day->kitchen.xp).number >= 8;
}

int day_cake_parts(const FirstDay *day, const Town *town, Cell cell)
{
    if (!day || !town || !day_owned(day,cell) || town->paths[cell.y][cell.x] ||
        paved_at(day,cell) || town_at(town,footprints,cell) >= 0 || day_find_at(day,cell) >= 0 ||
        day_clearing(day,cell,0) >= 0 || day_clearing(day,cell,1) >= 0) return 0;

    // Reject bare sand and impossible companions even for a hand-built mask.
    // Crowding, road overhang and available sprites are checked by scenery_piece.
    uint32_t h = root_hash(cell.x,cell.y);
    int band = h%1000;
    if (band < REEF_END || band >= OWNED_END) return 0;
    int parts = day_cleared(day,cell,0) ? 0 : 1;
    if (band < CLUMP_END && ((h >> 16) & 255u)/255.0f < .44f && !day_cleared(day,cell,1))
        parts |= 2;
    return parts;
}

int city_cake_parts(const City *city, const FirstDay *day, const Town *town, Cell cell)
{
    if (town_inside(cell)) return city_at(city,cell) ? 0 : day_cake_parts(day,town,cell);
    return day && town && outer_root(city,day,cell) >= 0 && day_clearing(day,cell,0) < 0;
}

bool city_use_cake(City *city, FirstDay *day, const Town *town, const CakeArea *area)
{
    if (!town || !area || !day_cake_unlocked(day) || day->jelly < CAKE_JELLY_PRICE ||
        !cake_center_in_range(area->center) || !area->parts[CAKE_RADIUS][CAKE_RADIUS]) return false;

    FirstDay next = *day;
    Cell outer[CAKE_SIDE * CAKE_SIDE];
    size_t roots = 0;
    int count = 0;
    for (int y = 0; y < CAKE_SIDE; ++y) {
        for (int x = 0; x < CAKE_SIDE; ++x) {
            int parts = area->parts[y][x];
            if (!parts) continue;
            Cell c = {area->center.x+x-CAKE_RADIUS,area->center.y+y-CAKE_RADIUS};
            if (parts & ~city_cake_parts(city,day,town,c)) return false;
            if (!town_inside(c)) {
                outer[roots++] = c;
                ++count;
                continue;
            }
            for (int part = 0; part < 2; ++part) {
                if (!(parts & (1 << part))) continue;
                if (!day_clear(&next,c,part)) return false;
                ++count;
            }
        }
    }
    if (count != area->count) return false;
    next.jelly -= CAKE_JELLY_PRICE;
    // All targets and the price have been checked. The stroke logs only
    // newly removed outer roots so even a failed allocation is reversible.
    CityStroke edits = {.city=city, .clearing=true};
    for (size_t i = 0; i < roots; ++i) {
        if (!city_stroke_line(&edits,outer[i],outer[i]) || edits.count != i+1) {
            city_stroke_cancel(&edits);
            return false;
        }
    }
    city_stroke_forget(&edits);
    if (roots) next.outer_cleared = true;
    *day = next;
    return true;
}

bool day_use_cake(FirstDay *day, const Town *town, const CakeArea *area)
{
    return city_use_cake(NULL,day,town,area);
}

// Count queued meals too so a burst of hunger can't overbook scarce families.
enum { COMMON, DRINK, JELLY_MEAL, SPECIAL_SALAD, FAMILIES };

static int meal_family(int food)
{
    // The Chum Bucket has its own diners and stock, independent of Dave's tasting.
    if (food == CHUM_SHAKE) return COMMON;
    if (recipe_drink(food)) return DRINK;
    if (recipe_jelly(food)) return JELLY_MEAL;
    return food == SEA_SIR_SALAD ? SPECIAL_SALAD : COMMON;
}

bool meal_stock_only(int food)
{
    // A dish that takes longer than half a wish might not be ready in time.
    if (late_dish(food)) return 2*recipes[food].seconds*SIM_HZ > WISH_TICKS;
    return chum_meal(food) || food == SEA_SALT || food == BANANA_ICE || food == KELP_FRIES ||
           food == BANANA_BREAD || (recipe_drink(food) && food != APPLE_JUICE && food != ORANGE_JUICE);
}

// A lesson retires its stand-in from future draws. Existing wishes, including
// a first meal or an accepted Lunch for Two, still use eligible_meal.
static bool draw_meal(const FirstDay *day, int who, int food)
{
    if (who == KEVIN) {
        if (food == SALAD && dish_learned(day,SEAWEED_SALAD)) return false;
        if (food == JELLY_PATTY && dish_learned(day,VEGGIE_PATTY)) return false;
        if (food == SEA_SALT && dish_learned(day,LEMON_GELATO)) return false;
    }
    if (who == REG && food == JELLY_PATTY && dish_learned(day,DUTCHMANS_DOUBLE)) return false;
    return eligible_meal(day,who,food);
}

// Replace the previous meal after a timeout or a lesson. Otherwise a regular
// Toast roll could trigger the next lesson immediately.
static int next_meal(const City *city, const FirstDay *day, int who, unsigned *seed, bool replace, int elapsed)
{
    int lesson = lesson_at(day,who,elapsed), previous = day->wishes[who].food;
    if (late_dish(lesson) && previous == LESSON_WISH) replace = true;
    if (lesson >= 0 && (!replace || previous != LESSON_WISH)) return LESSON_WISH;
    int demand[FAMILIES] = {0}, repeats[FOOD_COUNT] = {0};
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (i == who || !day_present(day,i)) continue;
        int food = day->wishes[i].food;
        ++demand[meal_family(food)];
        ++repeats[food];
    }
    // Include queued wishes while a fish is full or indoors. Counter stock
    // can cover their orders, but can never supply a Story serving.
    size_t civilian[FOOD_COUNT] = {0};
    for (size_t i = 0; i < city_home_count(city); ++i) {
        const CityHome *home = city_home(city,i);
        if (!home->construction && home->wish.offer) ++civilian[home->wish.food];
    }
    bool bakery = day_built(day,BAKERY_LOT);
    // Let juice requests continue while Dave is full, away or holding a
    // lunch wish indefinitely. His active tasting window still has priority.
    // Once he starts tasting, save the next free drink for his second shake.
    bool tasting = !day->kelp_furry && day->kitchen.stock[KELP_SHAKE] > 0 &&
                   day_recipe(day,KELP_SHAKE);
    bool reserve = tasting && !day_away(day,DAVE) && day->visits[DAVE] <= 0 &&
                   (day_timed_wish(day,DAVE) || day->shake_window[DAVE] > elapsed);
    unsigned basics = preference_weight(who,BURGER) + preference_weight(who,SALAD);
    // Budget both waits at 1x, even if the player changes speed mid-tasting.
    // The second shake only needs to be served before the window closes.
    int window = day->shake_window[who] > elapsed ? day->shake_window[who]-elapsed : 0;
    int left = window - day->wishes[who].wait;
    unsigned weights[FOOD_COUNT];
    unsigned total = 0;
    for (int food = 0; food < FOOD_COUNT; ++food) {
        unsigned w = draw_meal(day,who,food) ? preference_weight(who,food) : 0;
        int family = meal_family(food);
        if (window && food != KELP_SHAKE && meal_fullness(food)+3*SIM_HZ >= left) w = 0;
        if (w && meal_stock_only(food)) {
            int spare = day->kitchen.stock[food]-repeats[food];
            if (spare <= 0 || (civilian[food] && civilian[food] >= (size_t)spare+counter_held(city,food))) w = 0;
        }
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
        if (replace && food == previous) w = 0;
        weights[food] = w;
        total += w;
    }
    if (weights[KELP_SHAKE] && (tasting || window)) return KELP_SHAKE;
    // Keep the normal seeded draw, but prioritize stocked chum over Toast.
    // Plankton's first burger opens the Workshop path even with a full menu.
    if (who == PLANKTON && !day->chum_served && weights[CHUM_BURGER] &&
        (weights[CHUM_SHAKE] || weights[CHUM_FRIES])) return CHUM_BURGER;
    if (weights[CHUM_BURGER] || weights[KRABBY_KLONE] || weights[CHUM_SHAKE] || weights[CHUM_FRIES]) {
        total -= weights[TOAST];
        weights[TOAST] = 0;
    }
    // Some residents (including Tyler and Bob) can have only Toast available when it expires.
    if (!total && !draw_meal(day,who,SALAD)) return TOAST;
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

uint64_t day_wish_step(FirstDay *day, int ticks)
{
    return city_story_wish_step(NULL,day,ticks);
}

uint64_t city_story_wish_step(const City *city, FirstDay *day, int ticks)
{
    if (city && city_story(city) != day) return 0;
    uint64_t changed = 0, active = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (day_timed_wish(day,i) && (!day_away(day,i) || lagoon_busy(day,i)) && day->visits[i] <= 0)
            active |= resident_bit(i);
    // Advance to each deadline in order, even if a single step spans several.
    // Simultaneous offers always draw in the same resident order after reload.
    int elapsed = 0;
    while (ticks > 0 && active) {
        int step = ticks;
        for (int i = 0; i < RESIDENT_COUNT; ++i)
            if ((active & resident_bit(i)) && step > WISH_TICKS-day->wish_age[i])
                step = WISH_TICKS-day->wish_age[i];
        // Read the tasting clock at this deadline. Only day_advance_meal
        // consumes the frame's active ticks, after all wishes have refreshed.
        elapsed += step;
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            if (!(active & resident_bit(i))) continue;
            day->wish_age[i] += step;
            if (day->wish_age[i] < WISH_TICKS) continue;
            day->wishes[i].food = next_meal(city,day,i,&day->random,true,elapsed);
            day->outfit_wishes &= ~(uint32_t)resident_bit(i);
            day->wish_age[i] = 0;
            changed |= resident_bit(i);
        }
        ticks -= step;
    }
    return changed;
}

bool day_deliver(FirstDay *day, int who, int served, Payout *paid)
{
    return city_story_deliver(NULL,day,who,served,paid);
}

bool city_story_deliver(const City *city, FirstDay *day, int who, int served, Payout *paid)
{
    if (city && city_story(city) != day) return false;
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
    // Decide on the lesson first. A level-up can make another one possible.
    int lesson = w->food == LESSON_WISH ? day_lesson(day,who) : -1;
    if (!day_credit(day, p)) return false;
    if (lesson >= 0) learn(day,lesson);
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
    w->food = next_meal(city,day,who,&seed,lesson >= 0,0);
    day->outfit_wishes &= ~(uint32_t)resident_bit(who);
    day->random = seed;
    if (paid) *paid = p;
    return true;
}
