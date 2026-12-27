#ifndef CATALOG_H
#define CATALOG_H

#include "core/town.h"

// These numbers are layout save IDs. Append new entries instead of reordering.
typedef enum {
    PINEAPPLE, MOAI, ROCK_HOME, TREEDOME, ANCHOR_HOME, PUFF_HOME, CONE_HOME, TOWER_HOME,
    KRUSTY_KRAB, SEED_SHOP, BAKERY, CHUM_BUCKET, FLOWER_SHOP, JUICE_BAR, ICE_CREAM, MARKET,
    BOATING_SCHOOL, LIGHTHOUSE, HOSPITAL, POLICE_STATION, GYM, CINEMA, JAIL, MUSEUM,
    GARDEN, BENCH, STREET_LIGHT, MAILBOX, SIGN, HAMMOCK, CORAL, BUBBLE_STAND,
    KELP, BLUE_ROCK, PINK_CORAL, REEF, SEA_GRASS, SEAWEED, FAN_CORAL, TALL_KELP,
    TEAL_WEED, PURPLE_ROCK, ORANGE_CORAL, SHELL, FLOWERS, DARK_KELP, BLUE_CORAL, SPROUT,
    DAVE_HOME,
    BLUE_WEED, AQUA_WEED, AMBER_KELP, FOREST_KELP, LIME_LETTUCE, SEA_BULB, BROAD_LEAF,
    CUP_FLOWER, BLUE_SPIRE, OLIVE_CORAL, KELP_ROCK, BLOOM_ROCK, REEF_ARCH, CLAM, DRIFTWOOD,
    NET_STORE, FIELDS_SIGN, WANTED_POSTER, JUDY_HOME, HARRY_HOME,
    LANTERN, GAS_LAMP, JACK_LANTERN, TIKI_TORCH, TWIN_LIGHT, SUNSET_LIGHT,
    WISHING_WELL, GLOVE_BALLOON, DUTCHMAN_STATUE, GOLDEN_SPATULA, SPONGEBUCK,
    ROCKET, JELLY_HIVE, LIFEGUARD_TOWER, BEACH_UMBRELLA, MUSSEL_SIGN,
    MERMAID_STATUE, BARNACLE_STATUE, JUKEBOX, GOO_SIGN, CHUMINATOR, WORKSHOP,
    APPLE_TREE, ORANGE_TREE, LEMON_TREE, LIME_TREE, KELPSHAKE,
    TICKI_SIGN = 96, FLOWER_POT, PERFUME_SHOP, CIVILIAN_HOME,
    CIVILIAN_TOWER, CIVILIAN_BEND, CIVILIAN_TERRACE, CIVILIAN_PIER, FESTIVAL_PENNANTS,
    FRANK_HOME, MARTHA_HOME, TOMMY_HOME,
    DECK_BUCKET, DECK_ROPE, DECK_BARREL, DECK_CRATE, DECK_OLD_CRATE,
    DECK_DRUM, DECK_LARGE_CRATE, DECK_BARRELS, DECK_CARGO, DECK_STACK,
    BILL_HOME,
    WINTER_PLANT_2, WINTER_PLANT_5, CANDY_ARCH, GIFT_STACK_2, SNOW_SNORKELER, GARLAND_POLE,
    LAWN_REINDEER, SANTA_TRAP, NUTCRACKER_2, NUTCRACKER_1, HOLIDAY_TREE, GIFT_STACK_3,
    SNOW_GLOBE, NUTCRACKER_PLANKTON, BOTTLE_SHOOTER,
    RIB_EYE, HAUNTED_HOUSE, SPOOKY_HOUSE, HAUNTED_FISH_HOUSE, HAUNTED_OUTHOUSE,
    GRAVESTONE_1, GRAVESTONE_2, GRAVESTONE_3, PUMPKIN_PATCH, BLACK_PUMPKIN,
    SKULL_POLE, SKULL_ROCK, WITCH_CAULDRON,
    SCARY_TREE_1, SCARY_TREE_2, OLD_BOATMOBILE, SUNKEN_SHIP,
    JENKINS_HOME, ANGLER_HOME, SLASHER_HOME, FORTUNE_TENT, FORTUNE_TABLE, CLOCK_TOWER, SCARECROW, KIND_COUNT
} Kind;
// Append new civilian elevations together; all share a 2x2 foundation.
enum { CIVILIAN_LAST = CIVILIAN_PIER, CIVILIAN_STYLES = CIVILIAN_LAST-CIVILIAN_HOME+1 };
static inline bool civilian_house_kind(int kind) { return kind >= CIVILIAN_HOME && kind <= CIVILIAN_LAST; }
static inline bool orchard_kind(int kind) { return kind >= APPLE_TREE && kind <= LIME_TREE; }
// Debris.csv DIDs 2300-2309 in order. They only lie on new boardwalk sections.
static inline bool deck_debris(int kind) { return kind >= DECK_BUCKET && kind <= DECK_STACK; }
// Append Halloween pieces together. The buildings come first and have a rear view.
static inline bool halloween_kind(int kind) { return kind >= RIB_EYE && kind <= WITCH_CAULDRON; }
static inline bool haunted_building(int kind) { return kind >= RIB_EYE && kind <= HAUNTED_OUTHOUSE; }
// The homes of the Halloween cast, then what they and the Fortune Teller ask for.
static inline bool halloween_cast_kind(int kind) { return kind >= JENKINS_HOME && kind <= SCARECROW; }
// Most fronts have the door on the right wall. For the few with one on the left,
// this is the facing of a right-hand door that opens on the same edge of the lot.
static inline int door_facing(int kind, int facing)
{
    return facing ^ (kind == JENKINS_HOME || kind == SLASHER_HOME || kind == HAUNTED_HOUSE);
}

enum { DECOR_TAB = 3, NIGHT_TAB, LANDMARKS_TAB, BEACH_TAB, SEASONS_TAB, TAB_COUNT };
enum { ORIGINAL_TAB_SIZE = 8, TAB_SIZE = 9, BUILDABLE_COUNT = 32 };
int catalog_item(int tab, int slot);
// The Seasons tab: one list per season, as long as it needs to be. The menu
// splits it into sheets. Everything on a list can be placed in the Sandbox.
typedef struct { const char *name; const int *kinds; int count; } SeasonPage;
extern const SeasonPage season_pages[];
extern const int season_count;
// Sheets are numbered through all seasons.
static inline int season_sheets(int season)
{
    return (season_pages[season].count+ORIGINAL_TAB_SIZE-1)/ORIGINAL_TAB_SIZE;
}
int season_first(int season); // First sheet; season_count gives the number of sheets.
bool catalog_placeable(int kind);
bool catalog_flippable(int kind);
bool catalog_rotatable(int kind);
typedef struct {
    const char *name;
    const char *path;
    float width;        // Rendered pixels at 100% in the 1280x720 design space.
    float anchor;       // Height fraction over the footprint center.
    float shadow;       // Radius as fraction of rendered width; zero for flat props.
    float foot;         // Where it stands, right of the picture's middle, as fraction of the width.
} Definition;

extern const Definition catalog[KIND_COUNT];
// The same as a fraction from the left edge of the picture, in either facing.
static inline float foot_across(int kind, int facing)
{
    return .5f+((facing & 1) ? -catalog[kind].foot : catalog[kind].foot);
}
extern const Footprint footprints[MAX_KINDS];
extern const char *const tab_names[TAB_COUNT];

void starter_town(Town *town);

#endif
