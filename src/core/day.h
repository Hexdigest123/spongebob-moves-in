#ifndef FIRST_DAY_H
#define FIRST_DAY_H

#include "catalog.h"
#include "core/production.h"
#include <stdint.h>

typedef enum { KRABS, SPONGEBOB, DAVE, PATRICK, SQUIDWARD, SANDY, JUDY, HARRY, PLANKTON, LARRY,
               PUFF, BOT_RED, BOT_GREEN, BOT_BLUE, OFFICER_TALL, OFFICER_SHORT, RESIDENT_COUNT } Resident;
static inline bool is_bot(int who) { return who >= BOT_RED && who <= BOT_BLUE; }
static inline bool is_officer(int who) { return who == OFFICER_TALL || who == OFFICER_SHORT; }
typedef enum {
    PINEAPPLE_LOT, DAVE_LOT, BAKERY_LOT, PATRICK_LOT, SQUIDWARD_LOT, NET_LOT,
    FIELDS_LOT, SANDY_LOT, JUDY_LOT, HARRY_LOT, MARKET_LOT, JUICE_LOT,
    POSTER_LOT, STAND_LOT, SIGN_LOT, HAMMOCK_LOT, WISHING_LOT, GLOVE_LOT,
    DUTCHMAN_LOT, SPATULA_LOT, SPONGEBUCK_LOT, ROCKET_LOT, HIVE_LOT, TOWER_LOT,
    UMBRELLA_LOT, MUSSEL_LOT, MERMAID_LOT, BARNACLE_LOT, JUKEBOX_LOT, LAGOON_LOT,
    CINEMA_LOT, CHUM_LOT, GYM_LOT, SCHOOL_LOT, PUFF_LOT, MUSEUM_LOT, CHUMINATOR_LOT,
    WORKSHOP_LOT, POLICE_LOT, KELPSHAKE_LOT, TICKI_LOT, LOT_COUNT
} Lot;
enum { PLOT_OFFER = LOT_COUNT, EXTRA_PLOTS = PLOT_COUNT - START_PLOTS };
enum { LIGHT_OFFER = LOT_COUNT + 1, LIGHT_COUNT = 7, LIGHT_LIMIT = 24 };
enum { TREE_OFFER = LIGHT_OFFER + LIGHT_COUNT, TREE_TYPES = 4, TREE_LIMIT = 24 };
typedef struct { int kind, x, y, ticks, yield; } FruitTree;
typedef struct { int food, level, price, seconds; } TreeDef;
extern const TreeDef tree_defs[TREE_TYPES]; // Indexed by Kind minus APPLE_TREE.
enum { DAYLIGHT_TICKS = 600 * SIM_HZ, SKY_TICKS = 900 * SIM_HZ };
static inline int sky_phase(int minute, int second, long nanosecond)
{
    int seconds = (minute % 15) * 60 + second;
    return (seconds * SIM_HZ + (int)(nanosecond * (long long)SIM_HZ / 1000000000)) % SKY_TICKS;
}
extern const int light_kinds[LIGHT_COUNT], light_prices[LIGHT_COUNT];
enum { NAME_SIZE = 25, SAVE_COUNT = 3, DAY_OPENING = 6 };
enum { KELPSHAKE_PRICE = 1000, SHAKE_WINDOW = 1200*SIM_HZ, FUR_TICKS = 90*SIM_HZ };
enum { FIRST_BURGER = 16 }; // persisted first cooking milestone in harvests
enum { MOMENT_BONUS_SHIFT = 8 }; // BBD8 stores bonus jelly eight bits above pending
enum { KAREN_LINES = 6 };
enum { WISH_TICKS = 300 * SIM_HZ, MAX_BUILD_TICKS = 600 * SIM_HZ };
enum { UPGRADE_LIMIT = 3 };
enum { BOOST_MAX_TICKS = 10*60*SIM_HZ };
enum { MARKET_OFFERS = 3, MARKET_TICKS = 5*60*SIM_HZ };
typedef struct { int round, elapsed, sold[MARKET_OFFERS]; } MarketStock;
typedef struct { int food, price, left; } MarketOffer;
enum { DAY_CLEAR_BYTES = TOWN_SIZE * TOWN_SIZE / 4 };
enum { ROAD_BYTES = TOWN_SIZE * TOWN_SIZE / 8 };
enum { CLEAR_JOB_COUNT = 16 };
typedef struct { Cell cell; int part; Kind kind; int ticks; } ClearingJob;
typedef struct { int cost, seconds, xp, jelly_min, jelly_max; } ClearOffer;
typedef struct {
    int food, wait, served; // wait = remaining simulation ticks until hungry again
} Wish;

enum { NET_PRICE = 250, TRIP_COUNT = 2, FISH_TICKS = 120 * SIM_HZ, RARE_CATCH_PERCENT = 15 };
enum { FIELD_SWIMMERS = 10 };
enum { FIELDS_TICKS = 180 * SIM_HZ, COUNT_TICKS = 300 * SIM_HZ, DANCE_TICKS = 120 * SIM_HZ };
enum { MOVIE_TICKS = 7200 * SIM_HZ, CINEMA_PRICE = 1600, CHUM_PRICE = 500 };
enum { DRUM_TICKS = 14400 * SIM_HZ };
enum { CHUMINATOR_PRICE=500, LAB_TICKS=1800*SIM_HZ, PARTS_LIMIT=20 };
enum { WORKSHOP_PRICE=500, WORKSHOP_RENT_TICKS=21600*SIM_HZ, BOT_JOB_TICKS=14400*SIM_HZ };
enum { POLICE_PRICE=600, POLICE_RENT_TICKS=21600*SIM_HZ, POLICE_JOB_TICKS=300*SIM_HZ };
enum { GYM_PRICE = 2900, GYM_RENT_TICKS = 86400 * SIM_HZ, GYM_TICKS = 14400 * SIM_HZ };
enum { BEACH_NONE, LIFEGUARD, CONTEST };
enum { BEACH_APPROACH = -1, BEACH_TRAVEL = 3*SIM_HZ,
       GUARD_TICKS = 7200*SIM_HZ, CONTEST_TICKS = 3600*SIM_HZ };
typedef struct {
    int kind, travel, ticks;
    int done[2], cooldown[2]; // indexed by kind-1
} BeachJob;
enum { SCHOOL_PRICE=1500, PUFF_PRICE=1550, MUSEUM_PRICE=4300, PUFF_RENT_TICKS=43200*SIM_HZ };
enum { CAMPUS_SIZE = 6 };
enum { CLASS_NONE, DRIVING, COMPLAINT, FIELD_TRIP, CLASS_COUNT };
enum { CLASS_TRAVEL=3*SIM_HZ, DRIVING_TICKS=3600*SIM_HZ, COMPLAINT_TICKS=14400*SIM_HZ,
       FIELD_TRIP_TICKS=3600*SIM_HZ };
typedef struct {
    int kind, members, travel, ticks;
    int done[CLASS_COUNT-1], cooldown[CLASS_COUNT-1];
} SchoolJob;
enum { LEASH_NONE, LEASH_GARY, LEASH_JELLY, LEASH_COUNT };
enum { LEASH_TICKS = 300*SIM_HZ };
typedef struct {
    int kind, ticks; // A named companion with zero ticks has a reward to collect.
    int done[LEASH_COUNT-1], cooldown[LEASH_COUNT-1];
} LeashJob;
enum { WORK_IDLE, WORK_GOING, WORK_INSIDE, WORK_READY, WORK_OUTSIDE,
       WORK_SPAR_GOING, WORK_SPAR, WORK_SPAR_READY };
// Solo assignments use their resident ID. A team shares one timer whichever
// partner starts or collects it. The two fishing destinations are independent.
enum { ACTIVITY_COOLDOWN_TICKS = 120 * SIM_HZ, COOLDOWN_SPAR = RESIDENT_COUNT,
       COOLDOWN_FISH_SPONGEBOB, COOLDOWN_FISH_PATRICK, COOLDOWN_FISH_PAIR,
       COOLDOWN_FIELDS_SPONGEBOB, COOLDOWN_FIELDS_PATRICK, COOLDOWN_FIELDS_PAIR,
       COOLDOWN_COUNT };
typedef struct { int phase, ticks; } IndoorJob;
typedef enum { JELLY_PINK, JELLY_BLUE, JELLY_LILAC, JELLY_GOLD, JELLY_COUNT } JellyColor;
typedef struct {
    int members; // resident bit mask, 0 if idle
    int ticks;   // 0 with members present: ready to collect
    int color, caught; // target palette and successful rare catch (0 or 1)
    int fields;  // 0 in town, 1 at Jellyfish Fields
} FishingTrip;

// Destinations have their own tile coordinates and stable, sparse object slots.
enum { MEADOW, LAGOON, TICKI, DESTINATION_COUNT };
enum { TIKI_HOME, TIKI_ARRIVING, TIKI_EXPLORE, TIKI_SING, TIKI_READY, TIKI_RETURN };
enum { TIKI_COUNT = 14, TIKI_TRAVEL = 3*SIM_HZ, TIKI_TICKS = 180*SIM_HZ };
typedef struct {
    int phase, ticks, cooldown, met, done;
    int visitor; // SPONGEBOB or SQUIDWARD until the return ends; zero at home.
} TikiTrip;
enum { LAGOON_HOME, LAGOON_ARRIVING, LAGOON_STROLL, LAGOON_RETURN };
enum { LAGOON_TRAVEL = 3*SIM_HZ, LAGOON_TICKS = 90*SIM_HZ };
typedef struct {
    int phase, ticks, visitor;
    int departure; // Stroll ticks remaining when an early return began.
} LagoonTrip;
enum { DEST_SIZE = 14, MEADOW_SIZE = 26, DEST_LIMIT = 32 };
enum { SITE_NONE, SITE_TRAP, SITE_HIVE, SITE_FLOWERS, SITE_ARCH, SITE_CORAL, SITE_KELP,
       SITE_CASTLE, SITE_STADIUM, SITE_TOWER, SITE_UMBRELLA, SITE_HAMMOCK, SITE_MUSSEL,
       SITE_BUBBLES, SITE_TORCH, SITE_PALMS, SITE_BLOOM, SITE_MUSIC, SITE_SHELL, SITE_COUNT };
typedef struct {
    int kind, x, y;
    int ticks; // 0 idle, positive while active, -1 awaiting collection
    int cooldown;
} Site;

// Most recent local calendar claim (YYYYMMDD); zeroed until the first one.
typedef struct { int date, step, level; } DailyBonus;

typedef struct {
    char name[NAME_SIZE];
    Kitchen kitchen;
    MarketStock market;
    Cell opening[DAY_OPENING]; // object indices 3..5 correspond to farm jobs 0..2
    int sectors; // owned bits, row-major 4x4
    unsigned char paving[ROAD_BYTES]; // XOR with starter roads, row-major, low bit first
    Cell lots[LOT_COUNT];  // (-1, -1) until placed
    int construction[LOT_COUNT]; // production ticks until open; the lot is already occupied
    int upgrades[STATION_COUNT]; // permanent efficiency tier per production building
    int boost[STATION_COUNT]; // double production, remaining active (not production) ticks
    int builder; // Patrick: 0 free, -(lot+1) walking, +(lot+1) hammering
    int opening_flips;
    uint64_t lot_flips; // bit per Lot, independent of live Town order
    uint32_t opening_backs; // high facing bits in the same order as flips
    uint64_t lot_backs;
    Cell extra_plots[EXTRA_PLOTS]; // purchased in order; (-1, -1) until placed
    Object lights[LIGHT_LIMIT]; // compact list following the plots in the live town
    int light_modes[LIGHT_LIMIT];
    uint32_t light_flips; // bit per compact light slot
    FruitTree trees[TREE_LIMIT]; // Placed in purchase order before lights. Zero kind marks unused.
    unsigned tree_seed;
    int64_t saved_at; // UTC ticks at SIM_HZ, zero for an unstamped legacy town.
    bool saved_fast;
    Wish wishes[RESIDENT_COUNT];
    int wish_age[RESIDENT_COUNT]; // active ticks on the current unserved offer
    int rent, jelly, harvests;
    unsigned random;
    int dave_rent, patrick_rent, squidward_rent;
    int new_rent[3]; // Sandy, Judy, Harry
    int larry_met, larry_rent, larry_reward;
    BeachJob beach;
    int puff_rent, puff_reward;
    SchoolJob school;
    int lab_ticks, lab_done, lab_cooldown, robot_parts; // -1 ready, 0 idle, positive ticks
    int chum_made, chum_served;
    int workshop_rent, workshop_welcome; // One pending introduction until the dashboard opens.
    int police_rent[2], police_welcome, police_reward;
    int growth_orders; // wishes served with both new neighbors, capped at the last plot unlock
    int kelp_harvests, shakes_made, shakes_served;
    int kelp_furry, kelp_recovered, kelp_reward;
    int shake_window[RESIDENT_COUNT], fur_ticks[RESIDENT_COUNT];
    int fishing_seed; // independent positive 31-bit state once the store opens
    FishingTrip trips[TRIP_COUNT]; // led by SpongeBob (0) or Patrick (1)
    int field_target[TRIP_COUNT]; // active swimmer + 1, zero for untargeted or finished trips
    int field_finish[TRIP_COUNT]; // unscaled finale ticks + 1 after slowing; 0 unlocked, 1 holding
    int fishing_done;
    IndoorJob work[RESIDENT_COUNT];
    int work_done[RESIDENT_COUNT], quests;
    int movie, movie_done, movie_cooldown; // Dave's cinema trip shares his work slot
    int karen_line; // 1-based Chum Bucket conversation progress, 0 when closed
    int extra_quests; // claim bits beyond the original nine chains
    int learned[2];   // product DIDs in discovery order, zero when undiscovered
    int croutons_made, salads_made; // completed batches, independent of remaining stock
    int cooldown[COOLDOWN_COUNT]; // production ticks remaining after a successful claim
    Site sites[DESTINATION_COUNT][DEST_LIMIT];
    uint32_t site_flips[DESTINATION_COUNT]; // indexed by stable site slot
    uint32_t site_backs[DESTINATION_COUNT];
    TikiTrip tiki;
    LagoonTrip lagoon;
    LeashJob leash;
    int moments; // pending street performances, then the corresponding bonus jelly bits
    int jelly_toast_made;
    // Negative: blocked trip ticks starting at -1. Positive: ticks left
    // inside. Zero: no visit pending, even if rent is still uncollected.
    int visits[RESIDENT_COUNT];
    unsigned char cleared[DAY_CLEAR_BYTES]; // four row-major roots per byte, low pair first
    ClearingJob clearing[CLEAR_JOB_COUNT]; // kind 0: empty; otherwise ticks 0: ready
    DailyBonus daily;
} FirstDay;

MarketOffer day_market_offer(const FirstDay *day, int index); // food -1 if unavailable
bool day_market_buy(FirstDay *day, int index);
bool market_valid(const FirstDay *day);
void market_step(FirstDay *day, int active_ticks);

typedef struct { int coins, xp, jelly; } Payout;
extern const Payout tiki_reward;
extern const Payout leash_reward;
bool day_leash_unlocked(const FirstDay *day, int kind);
bool day_leash_start(FirstDay *day, int kind);
bool day_leash_claim(FirstDay *day, int kind, Payout *paid);
bool ticki_reserved(Cell cell);
typedef enum {
    TICKI_BANK_NONE, TICKI_BANK_LEFT, TICKI_BANK_RIGHT, TICKI_BANK_NORTH, TICKI_BANK_SOUTH
} TickiBank;
TickiBank ticki_bank(Cell cell); // NONE for reserved or off-grid tiles.
bool tiki_busy(const FirstDay *day, int who);
bool lagoon_busy(const FirstDay *day, int who);
bool day_lagoon_visit(FirstDay *day, int who);
bool day_lagoon_return(FirstDay *day);
int tiki_duration(int visitor);
bool day_tiki_visit_for(FirstDay *day, int who);
bool day_tiki_visit(FirstDay *day);
bool day_tiki_start(FirstDay *day);
bool day_tiki_return(FirstDay *day);
bool day_tiki_claim(FirstDay *day, Payout *paid);
bool day_tiki_meet(FirstDay *day, int index);
extern const Payout kelp_gift;
bool day_kelp_ready(const FirstDay *day);
bool day_kelp_claim(FirstDay *day, Payout *paid);
typedef struct {
    const char *name;
    int map, price, w, h, limit, seconds;
    Payout reward;
} SiteDef;
extern const SiteDef site_defs[SITE_COUNT];
int destination_size(int map);
bool day_destination_open(const FirstDay *day, int map);
bool sites_valid(const FirstDay *day);
bool sites_step(FirstDay *day, int ticks);
int site_count(const FirstDay *day, int map, int kind);
int day_site_at(const FirstDay *day, int map, Cell cell);
bool site_rotatable(int kind);
int site_flipped(const FirstDay *day, int map, int index);
Footprint site_size(int kind, int flipped);
PlaceResult day_site_check_facing(const FirstDay *day, int map, int kind, Cell cell, int moving, int flipped);
bool day_site_place_facing(FirstDay *day, int map, int kind, Cell cell, int moving, int flipped);
PlaceResult day_site_check(const FirstDay *day, int map, int kind, Cell cell, int moving);
bool day_site_place(FirstDay *day, int map, int kind, Cell cell, int moving);
bool day_site_remove(FirstDay *day, int map, int index);
bool day_site_start(FirstDay *day, int map, int index);
bool day_site_claim(FirstDay *day, int map, int index, Payout *paid);

JellyColor jelly_palette(unsigned per_thousand);
JellyColor field_jelly_color(int swimmer);
JellyColor day_fish_color(const FirstDay *day); // peek the next untargeted color
int day_trip(const FirstDay *day, int who); // -1 when unassigned
int day_fish_cooldown(const FirstDay *day, int who, bool together, bool fields);
bool day_fish_start(FirstDay *day, int who, bool together);
bool day_fields_start(FirstDay *day, int who, bool together);
bool day_fields_target(FirstDay *day, int who, bool together, int swimmer); // zero-based
int day_fish_yield(const FishingTrip *trip);
bool day_fish_claim(FirstDay *day, int who, Payout *paid);
bool fishing_valid(const FirstDay *day);
bool fishing_step(FirstDay *day, int ticks);
bool day_work_unlocked(const FirstDay *day, int who);
int day_work_cooldown(const FirstDay *day, int who, bool spar);
int work_duration(int who); // simulation ticks
Payout work_reward(int who);
const char *work_name(int who);
bool day_working(const FirstDay *day, int who);
bool beach_busy(const FirstDay *day, int who);
bool day_beach_start(FirstDay *day, int kind);
bool day_beach_step(FirstDay *day, int active_ticks, bool fast);
bool day_beach_claim(FirstDay *day, int kind, Payout *paid);
Payout beach_reward(int kind);
extern const Payout larry_gift;
bool day_larry_trained(const FirstDay *day);
bool day_larry_ready(const FirstDay *day);
bool day_larry_claim(FirstDay *day, Payout *paid);
int school_lot(int kind);
int school_duration(int kind);
const char *school_name(int kind);
Payout school_reward(int kind, int members);
bool school_busy(const FirstDay *day, int who);
bool school_guest(const FirstDay *day, int who);
bool day_school_start(FirstDay *day, int kind, int guests);
bool day_school_step(FirstDay *day, int active_ticks, bool fast);
bool day_school_claim(FirstDay *day, int kind, Payout *paid);
extern const Payout puff_gift;
bool day_puff_ready(const FirstDay *day);
bool day_puff_claim(FirstDay *day, Payout *paid);
extern const Payout police_gift;
bool day_police_ready(const FirstDay *day);
bool day_police_claim(FirstDay *day, Payout *paid);
bool day_lab_start(FirstDay *day);
bool day_lab_claim(FirstDay *day, Payout *paid);
bool day_lab_sell(FirstDay *day);
extern const Payout lab_reward;
bool day_away(const FirstDay *day, int who);
bool day_work_start(FirstDay *day, int who);
bool day_movie_start(FirstDay *day);
Payout movie_reward(void);
bool day_work_enter(FirstDay *day, int who);
// Sandy owns the shared timer and pickup. SpongeBob is busy only until completion.
bool day_spar_start(FirstDay *day);
bool day_spar_begin(FirstDay *day);
bool day_sparring(const FirstDay *day);
Payout spar_reward(void);
bool day_work_claim(FirstDay *day, int who, Payout *paid);
bool work_valid(const FirstDay *day);
bool work_step(FirstDay *day, int ticks);
bool day_moments_valid(const FirstDay *day);
bool day_moment_ready(FirstDay *day, int who, unsigned roll);
bool day_moment_claim(FirstDay *day, int who, Payout *paid);
enum { RENT_TICKS = 300 * SIM_HZ, DAVE_RENT_TICKS = 1800 * SIM_HZ,
       PATRICK_RENT_TICKS = 43200 * SIM_HZ, SQUIDWARD_RENT_TICKS = 3600 * SIM_HZ,
       VISIT_TICKS = 5 * SIM_HZ, TRIP_LIMIT = 30 * SIM_HZ };
enum { BAKERY_PRICE = 50, DAVE_PRICE = 150, PATRICK_PRICE = 800, SQUIDWARD_PRICE = 1200, DAY_EDGE = 9 };
extern const char *const resident_names[RESIDENT_COUNT];
extern const int lot_kinds[LOT_COUNT];
extern const int lot_prices[LOT_COUNT];
int day_home_lot(int who); // -1 without a Story home
int day_tenant(int lot);   // -1 for non-residential lots
int day_lot_index(const FirstDay *day, int lot); // live Town index or -1
int day_lot_facing(const FirstDay *day, int lot);
int day_lights(const FirstDay *day);
int day_trees(const FirstDay *day, int kind); // -1 counts all trees
int day_tree_limit(const FirstDay *day, int kind);
int day_tree_at(const FirstDay *day, Cell cell); // stable tree slot, -1 if absent
bool day_harvest_tree(FirstDay *day, int slot);
bool orchard_valid(const FirstDay *day);
bool orchard_step(FirstDay *day, int ticks);
bool orchard_plant(FirstDay *day, Object tree);
int light_type(int kind);
bool day_remove_light(FirstDay *day, Town *town, int index);
bool day_set_light(FirstDay *day, Town *town, int index, int mode);
int day_slots(const FirstDay *day, Station station); // usable slots, including placed plots only
int day_stock_limit(const FirstDay *day, int food);
bool day_batch_fits(const FirstDay *day, int food);
int day_plot_limit(const FirstDay *day);
int day_plot_price(const FirstDay *day); // next plot, 0 at the absolute maximum
int day_fulfilled(const FirstDay *day);
int day_next_plot_wishes(const FirstDay *day); // total needed, 0 if gated by residents or at max

void day_init(FirstDay *day);
bool day_town(const FirstDay *day, Town *town);
bool day_reserve_campus(const FirstDay *day, Town *town); // true if a compact school expanded
bool day_road(FirstDay *day, Town *town, Cell cell, bool paved);
bool day_roads_restore(FirstDay *day, Town *town, const unsigned char paving[ROAD_BYTES]);
bool day_valid(const FirstDay *day);
bool day_built(const FirstDay *day, int lot);
bool day_placed(const FirstDay *day, int lot);
int build_ticks(int lot);
bool day_begin_build(FirstDay *day, Town *town, Object object, int flipped);
uint64_t day_build_step(FirstDay *day, int ticks); // bit per newly completed lot
int day_skip_cost(const FirstDay *day, int lot);
bool day_skip_build(FirstDay *day, int lot);
bool day_send_builder(FirstDay *day, int lot);
int day_upgrade_cost(const FirstDay *day, Station station);
int upgrade_price(int tier); // one-based
bool day_upgrade(FirstDay *day, Station station);
int boost_price(int minutes);
bool day_boost(FirstDay *day, Station station, int minutes);
int day_production_eta(const FirstDay *day, int food, int ticks, bool fast);
int day_recipe_ticks(const FirstDay *day, int food);
bool day_unlocked(const FirstDay *day, int lot);
bool day_owned(const FirstDay *day, Cell cell);
// Part 0 is the main piece, 1 its companion. Caller verifies a visible hit.
bool day_cleared(const FirstDay *day, Cell cell, int part);
bool day_clear(FirstDay *day, Cell cell, int part);
bool day_has_cleared(const FirstDay *day);
ClearOffer day_clear_offer(const FirstDay *day, Kind kind);
int day_clearing(const FirstDay *day, Cell cell, int part); // job index or -1
bool day_start_clearing(FirstDay *day, Cell cell, int part, Kind kind, Payout *paid);
bool day_collect_clearing(FirstDay *day, int index, Payout *paid);
bool day_adjacent(const FirstDay *day, int sector);
int day_expansions(const FirstDay *day);
int day_price(const FirstDay *day);
bool day_expand(FirstDay *day, int sector);
PlaceResult day_check(const FirstDay *day, const Town *town, Object object, int moving);
PlaceResult day_check_facing(const FirstDay *day, const Town *town, Object object, int moving, int flipped);
bool day_move(FirstDay *day, Town *town, int index, Cell origin);
bool day_move_facing(FirstDay *day, Town *town, int index, Cell origin, int flipped);
bool day_build(FirstDay *day, Town *town, Object object);
bool day_build_facing(FirstDay *day, Town *town, Object object, int flipped);
bool day_step(FirstDay *day, int ticks);
bool day_advance(FirstDay *day, int active_ticks, bool fast);
bool day_advance_meal(FirstDay *day, int active_ticks, bool fast, int shore_pause);
bool day_recipe(const FirstDay *day, int food);
bool day_learned(const FirstDay *day, int product);
bool day_can_start(const FirstDay *day, int slot, int food);
bool day_start(FirstDay *day, int slot, int food);
bool day_collect(FirstDay *day, int slot);
bool day_discard(FirstDay *day, int slot, int food);
int day_rent_left(const FirstDay *day, int who); // simulation ticks, -1 without a home
bool day_take_rent(FirstDay *day, int who);
bool day_rent(FirstDay *day);
bool day_present(const FirstDay *day, int who);
bool unit_accepts_food(int unit_id, int food); // catalog/units.tsv ID, not Resident
bool day_hungry(const FirstDay *day, int who);
bool day_timed_wish(const FirstDay *day, int who);
unsigned day_wish_step(FirstDay *day, int ticks); // bit per refreshed resident
Payout day_offer(const FirstDay *day, int who);
bool day_deliver(FirstDay *day, int who, int served, Payout *paid);
bool day_save(const FirstDay *day, const char *path);
bool day_load(FirstDay *day, const char *path);

#endif
