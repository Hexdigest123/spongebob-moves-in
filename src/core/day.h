#ifndef FIRST_DAY_H
#define FIRST_DAY_H

#include "catalog.h"
#include "core/plot_mask.h"
#include "core/production.h"
#include <stdint.h>

typedef enum { KRABS, SPONGEBOB, DAVE, PATRICK, SQUIDWARD, SANDY, JUDY, HARRY, PLANKTON, LARRY,
               PUFF, BOT_RED, BOT_GREEN, BOT_BLUE, OFFICER_TALL, OFFICER_SHORT, NEPTUNE, PEARL,
               GENE, MAN_RAY, FRANK, MARTHA, TOMMY, BILL, SQUILLIAM, RESIDENT_COUNT } Resident;
static inline bool is_bot(int who) { return who >= BOT_RED && who <= BOT_BLUE; }
static inline bool is_officer(int who) { return who == OFFICER_TALL || who == OFFICER_SHORT; }
static inline bool is_household(int who) { return who >= FRANK && who <= TOMMY; }
typedef enum {
    PINEAPPLE_LOT, DAVE_LOT, BAKERY_LOT, PATRICK_LOT, SQUIDWARD_LOT, NET_LOT,
    FIELDS_LOT, SANDY_LOT, JUDY_LOT, HARRY_LOT, MARKET_LOT, JUICE_LOT,
    POSTER_LOT, STAND_LOT, SIGN_LOT, HAMMOCK_LOT, WISHING_LOT, GLOVE_LOT,
    DUTCHMAN_LOT, SPATULA_LOT, SPONGEBUCK_LOT, ROCKET_LOT, HIVE_LOT, TOWER_LOT,
    UMBRELLA_LOT, MUSSEL_LOT, MERMAID_LOT, BARNACLE_LOT, JUKEBOX_LOT, LAGOON_LOT,
    CINEMA_LOT, CHUM_LOT, GYM_LOT, SCHOOL_LOT, PUFF_LOT, MUSEUM_LOT, CHUMINATOR_LOT,
    WORKSHOP_LOT, POLICE_LOT, KELPSHAKE_LOT, TICKI_LOT, ICE_CREAM_LOT,
    FLOWER_LOT, PERFUME_LOT, FIRST_POT, LAST_POT = FIRST_POT + POT_COUNT - 1, ANCHOR_LOT,
    // From Frank's house on, homes follow the order of their residents.
    JAIL_LOT, FRANK_LOT, MARTHA_LOT, TOMMY_LOT, BILL_LOT, SQUILLIAM_LOT, FIRST_CITY_POT,
    LAST_CITY_POT = FIRST_CITY_POT + CITY_POTS - 1, LOT_COUNT
} Lot;
enum { PLOT_OFFER = LOT_COUNT, STORY_EXTRA_PLOTS = PLOT_COUNT - START_PLOTS,
       EXTRA_PLOTS = STORY_EXTRA_PLOTS + CITY_PLOTS };
// Signed like lot+1. These targets are for location 2; branch_target maps later locations.
enum { GRILL_BUILDER = LOT_COUNT+1, SHAKE_BUILDER, OVEN_BUILDER, FRUIT_BUILDER,
       JUICE_BUILDER, ICE_BUILDER, FLOWER_BUILDER, PERFUME_BUILDER };
// Branch masks are transient. Bit zero always names Grill 2, even if LOT_COUNT grows.
enum { BRANCH_LIMIT = 12, // Includes the original Story shop.
       BRANCH_STRIDE = PERFUME_BUILDER-GRILL_BUILDER+1,
       BRANCH_SITE_COUNT = (BRANCH_LIMIT-1)*BRANCH_STRIDE,
       BRANCH_SITE_WORDS = (BRANCH_SITE_COUNT+31)/32 };
typedef struct { uint32_t words[BRANCH_SITE_WORDS]; } BranchSites;
static inline bool branch_sites_equal(BranchSites a, BranchSites b)
{
    for (int i = 0; i < BRANCH_SITE_WORDS; ++i)
        if (a.words[i] != b.words[i]) return false;
    return true;
}
static inline bool branch_sites_any(BranchSites sites)
{
    return !branch_sites_equal(sites,(BranchSites){0});
}
enum { LIGHT_OFFER = LOT_COUNT + 1, LIGHT_COUNT = 7, LIGHT_LIMIT = 24 };
enum { TREE_OFFER = LIGHT_OFFER + LIGHT_COUNT, TREE_TYPES = 4,
       STORY_TREES_PER_KIND = 6, STORY_TREES = STORY_TREES_PER_KIND * TREE_TYPES,
       TREE_LIMIT = (1 + CITY_GROWER_STEPS) * STORY_TREES, TREES_PER_KIND = TREE_LIMIT / TREE_TYPES };
typedef struct { int kind, x, y, ticks, yield; } FruitTree;
// A decoration won in an event. In storage it has no position but keeps its facing.
// Menus name a prize by PRIZE_OFFER plus its slot, next to the lots.
enum { PRIZE_LIMIT = 256, PRIZE_OFFER = TREE_OFFER + TREE_TYPES };
typedef struct { int kind, x, y, facing, placed; } Prize;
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
enum { ICE_CREAM_LEVEL = 23, FREEZER_SLOT_PRICE = 25, STASH_TICKS = 30*60*SIM_HZ };
enum { FLOWER_RECIPE_LEVEL = 13, FLOWER_LEVEL = 27, PERFUME_LEVEL = 30, GIFT_SLOT_PRICE = 25 };
typedef struct {
    int recipient; // Resident + 1, zero until the shop opens.
    int delivered, cooldown, extra_slots;
} GiftOrder;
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
enum { CAKE_RADIUS = 2, CAKE_SIDE = 5, CAKE_JELLY_PRICE = 25 };
typedef struct {
    Cell center;
    unsigned char parts[CAKE_SIDE][CAKE_SIDE]; // [dy + radius][dx + radius]: main 1, companion 2
    int count; // Pieces, including companions.
} CakeArea;
typedef struct {
    int food, wait, served; // wait = remaining simulation ticks until hungry again
} Wish;

// Each line pins its current wish until that resident's next successful delivery.
typedef struct { int who, food, target; } RequestLine;
typedef struct { RequestLine line[2]; } TownRequest; // Both targets zero when idle.

enum { NET_PRICE = 250, TRIP_COUNT = 2, FISH_TICKS = 120 * SIM_HZ, RARE_CATCH_PERCENT = 15 };
enum { FIELD_SWIMMERS = 10 };
enum { FIELDS_TICKS = 180 * SIM_HZ, COUNT_TICKS = 300 * SIM_HZ, DANCE_TICKS = 120 * SIM_HZ };
// Long assignments use shorter production times on desktop. Their original
// time scales are kept at the save boundary so older towns retain progress.
enum { MOVIE_TICKS = 45*60*SIM_HZ, MARS_TICKS = 30*60*SIM_HZ, CINEMA_PRICE = 1600, CHUM_PRICE = 500 };
enum { GENE_RENT_TICKS = 28800*SIM_HZ, GENE_JOB_TICKS = 60*60*SIM_HZ };
enum { TUXEDO_TICKS = 60*60*SIM_HZ };
enum { JAIL_LEVEL = 18, JAIL_PRICE = 12000, MAN_RAY_RENT_TICKS = 86400*SIM_HZ,
       MAN_RAY_JOB_TICKS = 60*60*SIM_HZ };
// Each household waits for the one before it, starting with Harry's.
enum { FRANK_LEVEL = 8, FRANK_PRICE = 800, FRANK_RENT_TICKS = 21600*SIM_HZ,
       MARTHA_LEVEL = 9, MARTHA_PRICE = 1000, MARTHA_RENT_TICKS = 28800*SIM_HZ,
       TOMMY_LEVEL = 11, TOMMY_PRICE = 1200, TOMMY_RENT_TICKS = 43200*SIM_HZ };
// Bill only needs the Bakery. Squilliam waits for the end of Squidward's quest.
enum { BILL_PRICE = 150, BILL_RENT_TICKS = 3600*SIM_HZ,
       SQUILLIAM_PRICE = 2500, SQUILLIAM_RENT_TICKS = 10800*SIM_HZ };
// Residents from Bill on bring a conversation that plays once per town.
enum { NEWCOMERS = RESIDENT_COUNT-BILL, BILL_LINES = 5, SQUILLIAM_LINES = 4, LINES_DONE = -1 };
enum { DRUM_TICKS = 60*60*SIM_HZ };
enum { CHUMINATOR_PRICE=500, LAB_TICKS=15*60*SIM_HZ, PARTS_LIMIT=20 };
enum { WORKSHOP_PRICE=500, WORKSHOP_RENT_TICKS=21600*SIM_HZ, BOT_JOB_TICKS=60*60*SIM_HZ };
enum { POLICE_PRICE=600, POLICE_RENT_TICKS=21600*SIM_HZ, POLICE_JOB_TICKS=300*SIM_HZ };
enum { GYM_PRICE = 2900, GYM_RENT_TICKS = 86400 * SIM_HZ, GYM_TICKS = 60*60*SIM_HZ };
enum { ANCHOR_PRICE = 720, PEARL_RENT_TICKS = 3600 * SIM_HZ, PEARL_LINES = 4 };
enum { ALLOWANCE_TICKS = 60*60*SIM_HZ };
enum { BEACH_NONE, LIFEGUARD, CONTEST };
enum { BEACH_APPROACH = -1, BEACH_TRAVEL = 3*SIM_HZ,
       GUARD_TICKS = 45*60*SIM_HZ, CONTEST_TICKS = 45*60*SIM_HZ };
typedef struct {
    int kind, travel, ticks;
    int done[2], cooldown[2]; // indexed by kind-1
} BeachJob;
enum { SCHOOL_PRICE=1500, PUFF_PRICE=1550, MUSEUM_PRICE=4300, PUFF_RENT_TICKS=43200*SIM_HZ };
enum { CAMPUS_SIZE = 6 };
enum { NEPTUNE_RENT_TICKS = 10800*SIM_HZ, MUSEUM_TICKS = 90*60*SIM_HZ,
       GRILL_CONTEST_TICKS = 60*60*SIM_HZ, CONTEST_PATTIES = 3 };
enum { CLASS_NONE, DRIVING, COMPLAINT, FIELD_TRIP, CLASS_COUNT };
enum { CLASS_TRAVEL=3*SIM_HZ, DRIVING_TICKS=15*60*SIM_HZ, COMPLAINT_TICKS=30*60*SIM_HZ,
       FIELD_TRIP_TICKS=15*60*SIM_HZ };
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
enum { OUTING_NONE, MOVIE_NIGHT, MARS_TRIP, OUTING_COUNT };
enum { OUTING_PAIR = (1<<SPONGEBOB) | (1<<PATRICK) };
typedef struct {
    int kind, inside, ticks; // Both must be inside before the shared clock starts.
    int done[OUTING_COUNT-1], cooldown[OUTING_COUNT-1];
} Outing;
enum { WORK_IDLE, WORK_GOING, WORK_INSIDE, WORK_READY, WORK_OUTSIDE,
       WORK_SPAR_GOING, WORK_SPAR, WORK_SPAR_READY };
// The critic's visit to the original Krusty Krab. He stops at a spot in front of
// it, looks and takes notes, then walks to the door. Back outside he has his verdict.
enum { CRITIC_HOME, CRITIC_GOING, CRITIC_LOOKING, CRITIC_ENTERING, CRITIC_INSIDE,
       CRITIC_LEAVING, CRITIC_READY };
enum { CRITIC_TICKS = 30*60*SIM_HZ, CRITIC_LOOK_TICKS = 10*SIM_HZ, CRITIC_LEAVE_TICKS = 3*SIM_HZ };
typedef struct {
    int phase;
    int ticks; // Time left. On foot: how long he has been held up.
    int done, cooldown;
} CriticVisit;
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

enum { FIND_CHEST, FIND_WOOD, FIND_COUNT };
typedef struct {
    int ticks; // Active time to next arrival. Zero while on the sand.
    int tile;  // One-based row-major cell, zero while waiting.
    int amount, xp; // Fixed on arrival: jelly + XP for a chest, or pieces of driftwood.
} GroundFind;
typedef struct {
    int seed, driftwood;
    GroundFind item[FIND_COUNT];
} TownFinds;

// The event of the season, see season.h. All zero until a town has its first one.
enum {
    SEASON_HANDS = 4, SEASON_KINDS = 8, SEASON_REWARDS = 31,
    SEASON_TASKS = 96, SEASON_GOALS = 32,
    // Saved keys 0..95 never move. Task 32 and later follow the goal block.
    SEASON_LOAD = 31, SEASON_TASK_PAY = 32, SEASON_GOAL_PAY = 64,
    SEASON_MORE_TASK_PAY = 96, SEASON_DUES = 160
};
typedef struct {
    int task;     // Number in the event's list + 1, zero for a free place.
    IndoorJob job; // Indoors, in the street or ready to collect. It never waits for a walk.
} SeasonJob;
typedef struct {
    int id, opened, over;     // Which event, the date its window opened, 1 after its last day.
    int count, claimed;       // Its currency, and a bit per reward handed over.
    int goal, told, done;     // Current goal, 1 once its scene was shown, then its progress.
    SeasonJob jobs[SEASON_HANDS];
    int placed, x, y, facing; // Its building. Only nonzero facings need the SFAC part.
    int loaded, loading;      // Pieces ready for a launch, ticks to the next one.
    uint32_t owed[SEASON_KINDS][SEASON_DUES]; // Unpaid copies by event and saved key.
    int closed;               // Production stopped; removal waits for the current interaction.
    int64_t credited_until;   // Latest seasonal checkpoint if later than saved_at.
} Season;
// What some events need besides, or for longer than their own month.
typedef struct {
    uint32_t held;  // Bit per event that takes turns: whichever of the two came last.
    uint32_t rides; // Bit per RideKind: won, and free to build as soon as there's a boardwalk.
    int rest;       // Real ticks until a gift pays currency again
} SeasonKept;

// The Bikini Bottom Games, see games.h. All zero in a town without them.
enum { CAN_MILK, CAN_BREAD, CAN_FLAKES, CAN_COUNT };
typedef struct {
    int total, today, before; // Gilded Doorknobs: in all, in today's competition, in the one before it
    int place;                // In the competition before, from 1. Zero for anyone who wasn't in it.
    int last;                 // Number of the last can they had, counted through the whole town
    int full;                 // Real ticks until they want another one
    int rounds;               // Competitions they got through
    int prior_total, prior_last; // Tie breakers at the previous finish, before anyone ate again
} Eater;
// The four qualifiers and the first one out, at most. Keep an open report
// intact if the next competition ends while the player is still reading it.
enum { GAMES_PLACES = 5 };
typedef struct { int resident, score, total; } GamesResult; // Resident + 1, zero for an unused row
typedef struct { int round; GamesResult rows[GAMES_PLACES]; } GamesReport;
typedef struct {
    int cans[CAN_COUNT];      // On the shelves
    int filling, next;        // Real ticks to the next can, and which one it is
    int round, first;         // Today's competition from 1, and the first one that anybody here could be in
    int shown;                // The last round whose news the player has seen
    int eaten;                // Cans in all
    int torch;                // Squilliam's gift earned, including when Storage is full
    Eater eaters[RESIDENT_COUNT];
    int intro, announced;     // 2301 still due; 2304 or 2306 already heard on June 23
    GamesReport reading;
} Games;

typedef struct {
    char name[NAME_SIZE];
    Kitchen kitchen;
    MarketStock market;
    Cell opening[DAY_OPENING]; // object indices 3..5 correspond to farm jobs 0..2
    int sectors; // owned bits, row-major 4x4
    int outer_parcels; // Derived from the city extension; never indexed into the fixed grid.
    bool outer_cleared; // Checked against the signed root edits at load.
    bool signed_layout; // Only the city extension can authorize outer Story placements.
    bool outer_campus; // Explicit 6x6 placement when only the old 3x3 fits the original map.
    // A set bit means the corresponding placed origin really is (-1,-1).
    uint64_t seam_lots; // Lots before FIRST_CITY_POT only.
    PlotMask seam_plots;
    // Paid pots have two facings. Both masks start at FIRST_CITY_POT and
    // are reconstructed from the City records.
    PlotMask pot_seams, pot_flips;
    unsigned char paving[ROAD_BYTES]; // XOR with starter roads, row-major, low bit first
    Cell lots[LOT_COUNT];  // (-1, -1) until placed or while stored
    int construction[LOT_COUNT]; // production ticks until open; the lot is already occupied
    int upgrades[STATION_COUNT]; // permanent efficiency tier per production building
    int boost[STATION_COUNT]; // double production, remaining active (not production) ticks
    int builder; // Patrick: 0 free, -(lot+1) walking, +(lot+1) hammering
    BranchSites branch_sites; // Rebuilt from City construction records on load.
    int opening_flips;
    uint64_t lot_flips; // bit per Lot before FIRST_CITY_POT, independent of live Town order
    uint32_t stored_decor; // Owned, off-map lots retain their facing bits.
    uint32_t opening_backs; // high facing bits in the same order as flips
    uint64_t lot_backs;
    Cell extra_plots[EXTRA_PLOTS]; // purchased in order; (-1, -1) until placed
    int city_plots; // Paid City purchases anywhere in that sequence.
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
    int extra_freezers;
    int stash, stash_done, stash_cooldown; // Patrick's search shares his work slot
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
    Outing outing;
    TownFinds finds;
    TownRequest request;
    GiftOrder gifts[2]; // Friendly Flower Bouquet and Capsize For Her.
    int neptune_joined, neptune_rent;
    int pearl_rent, pearl_line; // 1-based welcome line, zero once read or skipped.
    int gene_joined, gene_rent;
    int man_ray_rent;
    int household_rent[RESIDENT_COUNT-FRANK]; // Frank onward, in resident order
    int newcomer_line[NEWCOMERS]; // Bill onward: 0 unopened, then the 1-based line, LINES_DONE at the end
    int museum_visit, museum_done, museum_cooldown;
    uint32_t stamps; // Town Passport: bit 0 is level 11. Independent of level-up pay.
    uint32_t outfits, outfits_worn; // Bit per Outfit, see outfits.h.
    IndoorJob tuxedo; // Squidward's search at home. The fixed image refuses him indoors, so it isn't in work[].
    CriticVisit critic; // Never at the same time as Gene's work slot.
    Prize prizes[PRIZE_LIMIT]; // In the order they were won, see prizes.h. Zero kind marks unused.
    Season season;
    SeasonKept season_kept;
    uint32_t rides_built; // Bit per RideKind on the boardwalk. The City mirrors them here, so it isn't saved.
    Games games;
} FirstDay;

Cell find_cell(const GroundFind *item);
int day_find_at(const FirstDay *day, Cell cell); // -1 for no pickup
bool finds_valid(const FirstDay *day);
bool finds_room(const FirstDay *day, const Town *town);
unsigned day_finds_step(FirstDay *day, const Town *town, int active_ticks); // bit per arrival
struct City;
bool city_finds_room(const struct City *city, const FirstDay *day, const Town *town);
unsigned city_finds_step(const struct City *city, FirstDay *day, const Town *town, int active_ticks);
bool day_find_claim(FirstDay *day, int kind, GroundFind *paid);

MarketOffer day_market_offer(const FirstDay *day, int index); // food -1 if unavailable
bool day_market_buy(FirstDay *day, int index);
bool city_market_buy(const struct City *city, FirstDay *day, int index);
bool market_valid(const FirstDay *day);
void market_step(FirstDay *day, int active_ticks);

typedef struct { int coins, xp, jelly; } Payout;
bool day_welcome_gene(FirstDay *day);
int newcomer_lines(int who); // zero for anyone without a conversation of their own
bool day_newcomer_ready(const FirstDay *day, int who); // that conversation may open
bool day_neptune_ready(const FirstDay *day);
bool day_welcome_neptune(FirstDay *day);
Payout museum_reward(void);
bool day_museum_start(FirstDay *day);
bool day_contest_start(FirstDay *day);
bool contest_member(const FirstDay *day, int who);
bool contest_room(const FirstDay *day);
bool day_contest_claim(FirstDay *day, Payout *paid);
bool city_contest_room(const struct City *city, const FirstDay *day);
bool city_contest_claim(const struct City *city, FirstDay *day, Payout *paid);
bool day_allowance_start(FirstDay *day);
bool allowance_member(const FirstDay *day, int who);
bool day_allowance_claim(FirstDay *day, Payout *paid);
bool flower_learned(const FirstDay *day);
bool gifts_valid(const FirstDay *day);
bool gift_accepts(int who, int food);
int gift_recipient(const FirstDay *day, int food); // -1 when unavailable
Payout gift_reward(int food);
bool day_give(FirstDay *day, int who, int food, int delivered, Payout *paid);
bool day_add_gift_slot(FirstDay *day, Station station);
typedef struct {
    const char *name;
    int lot, ticks;
    Payout reward;
} OutingDef;
extern const OutingDef outing_defs[OUTING_COUNT];
bool outing_busy(const FirstDay *day, int who);
bool day_outing_start(FirstDay *day, int kind);
bool day_outing_enter(FirstDay *day, int who);
bool day_outing_claim(FirstDay *day, int kind, Payout *paid);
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
bool day_stash_start(FirstDay *day);
Payout stash_reward(void);
bool day_idle(const FirstDay *day, int who); // Lives here and has nothing on, not even a pickup.
// A resident's job as everyone else sees it. Event jobs, the critic's inspection and the
// search for the tuxedo have their own records, but count like any other job.
IndoorJob day_job(const FirstDay *day, int who);
extern const Payout critic_reward;
bool critic_busy(const FirstDay *day, int who); // From his first step until he's back outside.
bool critic_walking(const FirstDay *day, int who);
bool day_critic_start(FirstDay *day);
bool day_critic_arrive(FirstDay *day); // At the spot in front of the restaurant.
void day_critic_restart(FirstDay *day); // Still looking, but the restaurant has moved.
void day_critic_skip_look(FirstDay *day); // Without a spot to look from, on to the door.
bool day_critic_step(FirstDay *day, int active_ticks, bool fast, bool away);
bool day_critic_claim(FirstDay *day, Payout *paid);
bool day_tuxedo_offered(const FirstDay *day); // Until he has it and the search is paid.
bool day_tuxedo_start(FirstDay *day);
bool day_tuxedo_claim(FirstDay *day, Payout *paid);
Payout tuxedo_reward(void);
bool day_tuxedo_running(const FirstDay *day); // On his way or searching.
bool day_work_enter(FirstDay *day, int who);
bool day_work_blocked(FirstDay *day, int who); // Counts a tick without a way through. True at the limit.
void day_work_abandon(FirstDay *day, int who);
// Sandy owns the shared timer and pickup. SpongeBob is busy only until completion.
bool day_spar_start(FirstDay *day);
bool day_spar_begin(FirstDay *day);
bool day_sparring(const FirstDay *day);
Payout spar_reward(void);
bool day_work_claim(FirstDay *day, int who, Payout *paid);
bool city_work_claim(const struct City *city, FirstDay *day, int who, Payout *paid);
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
const char *resident_mention(int who); // Within a sentence: "Feed the critic".
extern const int lot_kinds[LOT_COUNT];
extern const int lot_prices[LOT_COUNT];
int day_home_lot(int who); // -1 without a Story home
int day_tenant(int lot);   // -1 for non-residential lots
int day_lot_index(const FirstDay *day, int lot); // live Town index or -1
int day_lot_facing(const FirstDay *day, int lot);
int pot_lot(int ordinal); // zero-based pot ordinal to permanent lot ID, -1 if invalid
int day_pot_at(const FirstDay *day, Cell cell); // zero-based pot ordinal, -1 if absent
int day_lights(const FirstDay *day);
int day_trees(const FirstDay *day, int kind); // -1 counts all trees
int day_tree_limit(const FirstDay *day, int kind); // Story milestones only
bool city_orchard(const FirstDay *day); // At least one kind exceeds the Story cap.
int day_tree_at(const FirstDay *day, Cell cell); // stable tree slot, -1 if absent
bool day_harvest_tree(FirstDay *day, int slot);
bool orchard_valid(const FirstDay *day);
bool orchard_step(FirstDay *day, int ticks);
bool orchard_plant(FirstDay *day, Object tree);
int light_type(int kind);
bool day_remove_light(FirstDay *day, Town *town, int index);
int decor_lot(int kind);
bool day_stored(const FirstDay *day, int lot);
int day_storage_count(const FirstDay *day);
bool day_can_store(const FirstDay *day, int lot);
bool day_store_decor(FirstDay *day, Town *town, int lot);
bool day_restore_decor(FirstDay *day, Town *town, Object object, int facing);
bool day_set_light(FirstDay *day, Town *town, int index, int mode);
int day_slots(const FirstDay *day, Station station); // usable slots, including placed plots only
bool day_add_freezer(FirstDay *day);
int day_stock_limit(const FirstDay *day, int food);
int day_stock_limit_with_slots(const FirstDay *day, int food, int slots); // include open branches
bool day_batch_fits(const FirstDay *day, int food);
int day_plot_limit(const FirstDay *day); // Story milestones only, including kitchen bonuses
int day_story_plots(const FirstDay *day); // placed Story plots, zero for impossible purchase counts
int day_plot_price(const FirstDay *day); // next Story price even if locked, 0 after plot 12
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
// Standalone Story model without a City. Attached games use city_begin_build.
bool day_begin_build(FirstDay *day, Town *town, Object object, int flipped);
uint64_t day_build_step(FirstDay *day, int ticks); // bit per newly completed lot
int day_skip_cost(const FirstDay *day, int lot);
bool day_skip_build(FirstDay *day, int lot);
bool day_send_builder(FirstDay *day, int lot);
bool city_send_builder(struct City *city, uint64_t address);
int day_upgrade_cost(const FirstDay *day, Station station);
int upgrade_price(int tier); // one-based
void job_apply_upgrade(Job *job, int tier); // tier just purchased
bool day_upgrade(FirstDay *day, Station station);
int boost_price(int minutes);
bool day_boost(FirstDay *day, Station station, int minutes);
int day_production_eta(const FirstDay *day, int food, int ticks, bool fast);
int production_eta(int boost, int ticks, bool fast);
int day_recipe_ticks(const FirstDay *day, int food);
bool day_unlocked(const FirstDay *day, int lot);
bool day_owned(const FirstDay *day, Cell cell);
// Original ownership or a plausible outer coordinate. City checks actual outer terrain.
bool day_layout_cell(const FirstDay *day, Cell cell);
// Part 0 is the main piece, 1 its companion. Caller verifies a visible hit.
bool day_cleared(const FirstDay *day, Cell cell, int part);
bool day_clear(FirstDay *day, Cell cell, int part);
bool day_has_cleared(const FirstDay *day);
ClearOffer day_clear_offer(const FirstDay *day, Kind kind);
int day_clearing(const FirstDay *day, Cell cell, int part); // job index or -1
// Standalone Story model. Attached games use city_start_clearing on all parcels.
bool day_start_clearing(FirstDay *day, Cell cell, int part, Kind kind, Payout *paid);
bool day_collect_clearing(FirstDay *day, int index, Payout *paid);
bool day_cake_unlocked(const FirstDay *day);
// Possible parts only. The caller must also verify current scenery visibility.
int day_cake_parts(const FirstDay *day, const Town *town, Cell cell);
bool day_use_cake(FirstDay *day, const Town *town, const CakeArea *area);
bool day_adjacent(const FirstDay *day, int sector);
int day_expansions(const FirstDay *day);
int day_price(const FirstDay *day);
bool day_expand(FirstDay *day, int sector);
int day_facings(const FirstDay *day, int kind); // 1, 2 or 4. NULL uses the Sandbox catalog.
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
// The job stays in its original slot. Capacity includes other open locations.
bool day_collect_with_slots(FirstDay *day, int slot, int slots);
bool day_discard_with_slots(FirstDay *day, int slot, int food, int slots);
int day_rent_left(const FirstDay *day, int who); // simulation ticks, -1 without a home
bool day_take_rent(FirstDay *day, int who);
bool day_rent(FirstDay *day);
bool day_present(const FirstDay *day, int who);
bool unit_accepts_food(int unit_id, int food); // catalog/units.tsv ID, not Resident
bool day_hungry(const FirstDay *day, int who);
bool day_timed_wish(const FirstDay *day, int who);
int day_wish_wait_limit(const FirstDay *day, int foods); // maximum ticks for a saved menu
unsigned day_wish_step(FirstDay *day, int ticks); // bit per refreshed resident
Payout day_offer(const FirstDay *day, int who);
int meal_coins(int food);
int meal_fullness(int food); // Production ticks before the 1–3 second wish delay.
bool day_deliver(FirstDay *day, int who, int served, Payout *paid);
bool day_save(const FirstDay *day, const char *path);
bool day_load(FirstDay *day, const char *path);

#endif
