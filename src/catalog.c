#include "catalog.h"

#include <assert.h>
#include <stddef.h>

_Static_assert(KIND_COUNT <= MAX_KINDS, "Increase the model's kind capacity");
_Static_assert((int)KELP == BUILDABLE_COUNT, "Check the last catalog page");

const char *const tab_names[TAB_COUNT] = {
    "Homes", "Shops", "Town", "Decor", "After dark", "Landmarks", "Beach & fun", "Seasons"
};

static const int winter[] = {
    HOLIDAY_TREE, NUTCRACKER_1, NUTCRACKER_2, NUTCRACKER_PLANKTON,
    CANDY_ARCH, GARLAND_POLE, LAWN_REINDEER, SNOW_GLOBE,
    GIFT_STACK_2, GIFT_STACK_3, SNOW_SNORKELER, SANTA_TRAP, WINTER_PLANT_2, WINTER_PLANT_5
};
static const int halloween[] = {
    RIB_EYE, HAUNTED_HOUSE, SPOOKY_HOUSE, HAUNTED_FISH_HOUSE,
    HAUNTED_OUTHOUSE, SKULL_ROCK, PUMPKIN_PATCH, WITCH_CAULDRON,
    GRAVESTONE_1, GRAVESTONE_2, GRAVESTONE_3, BLACK_PUMPKIN,
    SKULL_POLE, SCARY_TREE_1, SCARY_TREE_2, OLD_BOATMOBILE, SUNKEN_SHIP,
    JENKINS_HOME, ANGLER_HOME, SLASHER_HOME, FORTUNE_TENT, FORTUNE_TABLE, CLOCK_TOWER, SCARECROW
};
#define PAGE(name, list) {name,list,sizeof list/sizeof *list}
const SeasonPage season_pages[] = {
    PAGE("Winter",winter), PAGE("Halloween",halloween)
};
const int season_count = sizeof season_pages/sizeof *season_pages;

int season_first(int season)
{
    int sheet = 0;
    for (int i = 0; i < season; ++i) sheet += season_sheets(i);
    return sheet;
}

static bool seasonal(int kind)
{
    for (int i = 0; i < season_count; ++i)
        for (int j = 0; j < season_pages[i].count; ++j)
            if (season_pages[i].kinds[j] == kind) return true;
    return false;
}

int catalog_item(int tab, int slot)
{
    static const int extra[][ORIGINAL_TAB_SIZE] = {
        {WANTED_POSTER,LANTERN,GAS_LAMP,JACK_LANTERN,TIKI_TORCH,FIELDS_SIGN,TWIN_LIGHT,SUNSET_LIGHT},
        {WISHING_WELL,GLOVE_BALLOON,DUTCHMAN_STATUE,GOLDEN_SPATULA,SPONGEBUCK,ROCKET,JELLY_HIVE,-1},
        {LIFEGUARD_TOWER,BEACH_UMBRELLA,MUSSEL_SIGN,MERMAID_STATUE,BARNACLE_STATUE,JUKEBOX,-1,-1}
    };
    if (slot < 0 || slot >= TAB_SIZE || tab < 0 || tab >= SEASONS_TAB) return -1;
    if (slot == ORIGINAL_TAB_SIZE) return tab == 0 ? CIVILIAN_HOME : -1;
    return tab >= NIGHT_TAB ? extra[tab-NIGHT_TAB][slot] : tab*ORIGINAL_TAB_SIZE+slot;
}

bool catalog_flippable(int kind)
{
    return catalog_rotatable(kind) || (catalog_placeable(kind) && kind != GARDEN) ||
           kind == GOO_SIGN || kind == TICKI_SIGN || kind == FLOWER_POT || kind == PERFUME_SHOP ||
           kind == FESTIVAL_PENNANTS || halloween_kind(kind) || halloween_cast_kind(kind);
}

bool catalog_rotatable(int kind)
{
    return (kind >= PINEAPPLE && kind <= MUSEUM) || kind == DAVE_HOME ||
           kind == NET_STORE || kind == JUDY_HOME || kind == HARRY_HOME || civilian_house_kind(kind) ||
           kind == FRANK_HOME || kind == MARTHA_HOME || kind == TOMMY_HOME || kind == BILL_HOME ||
           kind == CHUMINATOR || kind == BUBBLE_STAND || kind == WISHING_WELL ||
           kind == LIFEGUARD_TOWER || kind == WORKSHOP || kind == KELPSHAKE || haunted_building(kind) ||
           (halloween_cast_kind(kind) && kind != FORTUNE_TABLE && kind != SCARECROW);
}

bool catalog_placeable(int kind)
{
    return (kind >= 0 && kind < BUILDABLE_COUNT) || kind == FIELDS_SIGN || kind == WANTED_POSTER ||
           civilian_house_kind(kind) ||
           (kind >= LANTERN && kind <= JUKEBOX) || seasonal(kind);
}

// Footprints are measured in 20-unit blueprint cells. Sprite widths and
// contact points are separate: a cropped roof can extend beyond its lot.
const Footprint footprints[MAX_KINDS] = {
    [PINEAPPLE] = {2,2}, [MOAI] = {2,2}, [ROCK_HOME] = {2,2}, [TREEDOME] = {6,5},
    [ANCHOR_HOME] = {2,5}, [PUFF_HOME] = {3,3}, [CONE_HOME] = {2,2}, [TOWER_HOME] = {2,2},
    [KRUSTY_KRAB] = {3,5}, [SEED_SHOP] = {3,5}, [BAKERY] = {3,3}, [CHUM_BUCKET] = {2,2},
    [FLOWER_SHOP] = {2,3}, [JUICE_BAR] = {3,3}, [ICE_CREAM] = {2,2}, [MARKET] = {3,4},
    [BOATING_SCHOOL] = {3,3}, [LIGHTHOUSE] = {2,2}, [HOSPITAL] = {2,3}, [POLICE_STATION] = {3,3},
    [GYM] = {3,3}, [CINEMA] = {3,2}, [JAIL] = {4,4}, [MUSEUM] = {5,4},
    [GARDEN] = {1,1}, [BENCH] = {1,1}, [STREET_LIGHT] = {1,1}, [MAILBOX] = {1,1},
    [SIGN] = {1,1}, [HAMMOCK] = {1,2}, [CORAL] = {1,1}, [BUBBLE_STAND] = {1,2},
    [KELP] = {1,1}, [BLUE_ROCK] = {1,1}, [PINK_CORAL] = {1,1}, [REEF] = {1,1},
    [SEA_GRASS] = {1,1}, [SEAWEED] = {1,1}, [FAN_CORAL] = {1,1}, [TALL_KELP] = {1,1},
    [TEAL_WEED] = {1,1}, [PURPLE_ROCK] = {1,1}, [ORANGE_CORAL] = {1,1}, [SHELL] = {1,1},
    [FLOWERS] = {1,1}, [DARK_KELP] = {1,1}, [BLUE_CORAL] = {1,1}, [SPROUT] = {1,1},
    [DAVE_HOME] = {2,1},
    [BLUE_WEED] = {1,1}, [AQUA_WEED] = {1,1}, [AMBER_KELP] = {1,1}, [FOREST_KELP] = {1,1},
    [LIME_LETTUCE] = {1,1}, [SEA_BULB] = {1,1}, [BROAD_LEAF] = {1,1}, [CUP_FLOWER] = {1,1},
    [BLUE_SPIRE] = {1,1}, [OLIVE_CORAL] = {1,1}, [KELP_ROCK] = {1,1}, [BLOOM_ROCK] = {1,1},
    [REEF_ARCH] = {1,1}, [CLAM] = {1,1}, [DRIFTWOOD] = {1,1},
    [NET_STORE] = {2,2},
    [FIELDS_SIGN] = {1,1}, [WANTED_POSTER] = {1,1}, [JUDY_HOME] = {2,1}, [HARRY_HOME] = {2,2},
    [LANTERN] = {1,1}, [GAS_LAMP] = {1,1}, [JACK_LANTERN] = {1,1}, [TIKI_TORCH] = {1,1},
    [TWIN_LIGHT] = {1,1}, [SUNSET_LIGHT] = {1,1},
    [WISHING_WELL] = {1,1}, [GLOVE_BALLOON] = {1,1}, [DUTCHMAN_STATUE] = {1,1},
    [GOLDEN_SPATULA] = {2,2}, [SPONGEBUCK] = {1,1}, [ROCKET] = {2,2},
    [JELLY_HIVE] = {1,1}, [LIFEGUARD_TOWER] = {1,1}, [BEACH_UMBRELLA] = {1,1},
    [MUSSEL_SIGN] = {1,1}, [MERMAID_STATUE] = {1,1}, [BARNACLE_STATUE] = {1,1},
    [JUKEBOX] = {1,1}, [GOO_SIGN] = {1,1}, [CHUMINATOR] = {2,3},
    [WORKSHOP] = {2,2},
    [KELPSHAKE] = {3,3},
    [TICKI_SIGN] = {1,1},
    [FLOWER_POT] = {1,1}, [PERFUME_SHOP] = {2,2},
    [CIVILIAN_HOME] = {2,2}, [CIVILIAN_TOWER] = {2,2}, [CIVILIAN_BEND] = {2,2},
    [CIVILIAN_TERRACE] = {2,2}, [CIVILIAN_PIER] = {2,2},
    [FESTIVAL_PENNANTS] = {1,1},
    [FRANK_HOME] = {2,2}, [MARTHA_HOME] = {2,1}, [TOMMY_HOME] = {2,2}, [BILL_HOME] = {2,2},
    [DECK_BUCKET] = {1,1}, [DECK_ROPE] = {1,1}, [DECK_BARREL] = {1,1}, [DECK_CRATE] = {1,1},
    [DECK_OLD_CRATE] = {1,1}, [DECK_DRUM] = {1,1}, [DECK_LARGE_CRATE] = {1,1},
    [DECK_BARRELS] = {1,1}, [DECK_CARGO] = {1,1}, [DECK_STACK] = {1,1},
    [WINTER_PLANT_2] = {1,1}, [WINTER_PLANT_5] = {1,1}, [CANDY_ARCH] = {1,2}, [GIFT_STACK_2] = {2,2},
    [SNOW_SNORKELER] = {1,1}, [GARLAND_POLE] = {1,1}, [LAWN_REINDEER] = {1,1}, [SANTA_TRAP] = {1,2},
    [NUTCRACKER_2] = {1,1}, [NUTCRACKER_1] = {1,1}, [HOLIDAY_TREE] = {1,1}, [GIFT_STACK_3] = {2,2},
    [SNOW_GLOBE] = {2,2}, [NUTCRACKER_PLANKTON] = {1,1}, [BOTTLE_SHOOTER] = {1,1},
    [RIB_EYE] = {2,3}, [HAUNTED_HOUSE] = {3,3}, [SPOOKY_HOUSE] = {2,2},
    [HAUNTED_FISH_HOUSE] = {2,2}, [HAUNTED_OUTHOUSE] = {1,1},
    [GRAVESTONE_1] = {1,1}, [GRAVESTONE_2] = {1,1}, [GRAVESTONE_3] = {1,1},
    [PUMPKIN_PATCH] = {2,3}, [BLACK_PUMPKIN] = {1,1}, [SKULL_POLE] = {1,1},
    [SKULL_ROCK] = {2,2}, [WITCH_CAULDRON] = {1,1},
    [SCARY_TREE_1] = {1,1}, [SCARY_TREE_2] = {1,1}, [OLD_BOATMOBILE] = {1,2}, [SUNKEN_SHIP] = {1,3},
    [JENKINS_HOME] = {3,2}, [ANGLER_HOME] = {3,2}, [SLASHER_HOME] = {3,3}, [FORTUNE_TENT] = {2,2},
    [FORTUNE_TABLE] = {1,1}, [CLOCK_TOWER] = {2,2}, [SCARECROW] = {1,1},
    [APPLE_TREE] = {1,1}, [ORANGE_TREE] = {1,1}, [LEMON_TREE] = {1,1}, [LIME_TREE] = {1,1},
};

const Definition catalog[KIND_COUNT] = {
    [PINEAPPLE] = {"Pineapple", "characters/spongebob/frames/building/PineappleHouse.png", 106, .86f, .46f},
    [MOAI] = {"Easter Island Head", "characters/squidward/frames/building/EasterIslandHouse.png", 119, .84f, .42f},
    [ROCK_HOME] = {"Patrick's Rock", "characters/patrick/frames/building/PatricksRock.png", 114, .74f, .42f},
    [TREEDOME] = {"Treedome", "characters/sandy/frames/building/Treedome.png", 256, .73f, .42f},
    [ANCHOR_HOME] = {"Anchor House", "characters/pearl/frames/building/MrKrabsHouse.png", 175, .78f, .34f},
    [PUFF_HOME] = {"Mrs. Puff's House", "characters/mrs-puff/frames/building/MrsPuffsHouse.png", 170, .68f, .33f},
    [CONE_HOME] = {"Cone House", "shared/frames/building/ConeHouse.png", 119, .76f, .39f},
    [TOWER_HOME] = {"Squilliam's Tower", "characters/squilliam/frames/building/SquilliamsHouse.png", 77, .94f, .41f},
    [KRUSTY_KRAB] = {"Krusty Krab", "characters/mr-krabs/frames/building/KrustyKrab.png", 244, .72f, .35f},
    [SEED_SHOP] = {"Seed Shop", "shared/frames/building/SeedShop.png", 238, .68f, .34f},
    [BAKERY] = {"Bakery", "shared/frames/building/Bakery.png", 158, .79f, .38f},
    [CHUM_BUCKET] = {"Chum Bucket", "characters/plankton/frames/building/ChumBucket.png", 104, .87f, .46f},
    [FLOWER_SHOP] = {"Flower Shop", "shared/frames/building/FlowerShop.png", 146, .76f, .36f},
    [FLOWER_POT] = {"Flower Pot", "desktop/flower-pot.png", 39, .79f, .41f},
    [FESTIVAL_PENNANTS] = {"Festival Pennants", "desktop/festival-pennants.png", 44, .8f, 0},
    [PERFUME_SHOP] = {"Perfume Shop", "shared/frames/building/PerfumeShop.png", 107, .85f, .43f},
    [JUICE_BAR] = {"Juice Bar", "shared/frames/building/JuiceBar.png", 153, .78f, .39f},
    [ICE_CREAM] = {"Ice Cream Shop", "shared/frames/building/IceCreamStore.png", 116, .77f, .39f},
    [MARKET] = {"Barg'N-Mart", "shared/frames/building/BargNMart.png", 174, .81f, .35f},
    [BOATING_SCHOOL] = {"Boating School", "shared/frames/building/BoatingSchool.png", 167, .77f, .38f},
    [LIGHTHOUSE] = {"Lighthouse", "shared/frames/building/BoatingSchool_Lighthouse.png", 77, .91f, .39f},
    [HOSPITAL] = {"Hospital", "characters/mermaid-man/frames/building/Hospital.png", 154, .74f, .37f},
    [POLICE_STATION] = {"Police Station", "characters/police-fish/frames/building/PoliceStation.png", 172, .74f, .38f},
    [GYM] = {"Gym", "characters/larry/frames/building/Gym.png", 184, .65f, .37f},
    [CINEMA] = {"Reef Cinema", "characters/gene/frames/building/ReefCinema.png", 152, .77f, .36f},
    [JAIL] = {"Jail", "characters/man-ray/frames/building/Jail.png", 224, .73f, .39f},
    [MUSEUM] = {"Fry Cook Museum", "characters/king-neptune/frames/building/FryCookMuseum.png", 213, .78f, .35f},
    [GARDEN] = {"Garden Plot", "shared/frames/debrisdeco/GardenPlot_Blank.png", 64, .50f, 0},
    [BENCH] = {"Bench", "shared/frames/debrisdeco/Bench_brown.png", 44, .75f, .39f},
    [STREET_LIGHT] = {"Streetlight", "shared/frames/debrisdeco/StreetLight.png", 41, .96f, .13f},
    [MAILBOX] = {"Mailbox", "shared/frames/debrisdeco/Mailbox1.png", 23, .95f, .19f},
    [SIGN] = {"Town Sign", "shared/frames/debrisdeco/BikiniBottomSign.png", 66, .96f, .17f},
    [HAMMOCK] = {"Palm Hammock", "shared/frames/debrisdeco/PalmTreeHammock.png", 104, .84f, 0},
    [CORAL] = {"Tube Coral", "shared/frames/debrisdeco/FunnelCoralSpotted.png", 49, .88f, .24f},
    [BUBBLE_STAND] = {"Bubble Stand", "shared/frames/building/BubbleStand.png", 85, .74f, .39f},

    [KELP] = {"Kelp", "shared/frames/debrisdeco/kelp.png", 39, .92f, 0},
    [BLUE_ROCK] = {"Blue Rock", "shared/frames/debrisdeco/BlueRock_Small.png", 42, .69f, 0},
    [PINK_CORAL] = {"Pink Coral", "shared/frames/debrisdeco/FunnelCoralHoley.png", 51, .92f, 0},
    [REEF] = {"Reef", "shared/frames/debrisdeco/LargeCoralFormationV2.png", 151, .82f, 0},
    [SEA_GRASS] = {"Seagrass", "shared/frames/debrisdeco/SeaGrass.png", 20, .79f, 0},
    [SEAWEED] = {"Seaweed", "shared/frames/debrisdeco/SeaWeed_Small.png", 30, .87f, 0},
    [FAN_CORAL] = {"Fan Coral", "shared/frames/debrisdeco/FanCoral.png", 82, .91f, 0},
    [TALL_KELP] = {"Tall Kelp", "shared/frames/debrisdeco/seaplanttall1.png", 53, .96f, 0},
    [TEAL_WEED] = {"Sea Lettuce", "shared/frames/debrisdeco/BumpyPlant3_Medium.png", 46, .84f, 0},
    [PURPLE_ROCK] = {"Purple Rock", "shared/frames/debrisdeco/PurpleRock_Small.png", 49, .75f, 0},
    [ORANGE_CORAL] = {"Coral Tree", "shared/frames/debrisdeco/CoralTreeLarge.png", 80, .93f, 0},
    [SHELL] = {"Shell", "shared/frames/debrisdeco/SeaShell_Small.png", 24, .65f, 0},
    [FLOWERS] = {"Flowers", "shared/frames/debrisdeco/Flowers_white.png", 28, .90f, 0},
    [DARK_KELP] = {"Sea Vine", "shared/frames/debrisdeco/SeaWeedDarker_Medium.png", 36, .90f, 0},
    [BLUE_CORAL] = {"Blue Coral", "shared/frames/debrisdeco/CoralTreeSmall.png", 52, .94f, 0},
    [SPROUT] = {"Sprouts", "shared/frames/debrisdeco/Plant3_Medium.png", 23, .90f, 0},
    [DAVE_HOME] = {"Dave's House", "desktop/daves-house.png", 86, .86f, .32f},
    [BLUE_WEED] = {"Blue Seaweed", "shared/frames/debrisdeco/SeaWeed_Medium_Blue.png", 33, .91f, 0},
    [AQUA_WEED] = {"Aqua Seaweed", "shared/frames/debrisdeco/Seaweed_Medium_Teel.png", 30, .91f, 0},
    [AMBER_KELP] = {"Amber Kelp", "shared/frames/debrisdeco/Kelp4_Medium.png", 27, .93f, 0},
    [FOREST_KELP] = {"Forest Kelp", "shared/frames/debrisdeco/seaplanttall2.png", 44, .96f, 0},
    [LIME_LETTUCE] = {"Lime Lettuce", "shared/frames/debrisdeco/BumpyPlant1_Medium.png", 41, .87f, 0},
    [SEA_BULB] = {"Sea Bulb", "shared/frames/debrisdeco/Plant1_Medium.png", 29, .83f, 0},
    [BROAD_LEAF] = {"Broad Leaf", "shared/frames/debrisdeco/Plant5_Medium.png", 35, .91f, 0},
    [CUP_FLOWER] = {"Cup Flower", "shared/frames/debrisdeco/WhiteFlower_Small.png", 24, .83f, 0},
    [BLUE_SPIRE] = {"Blue Spire", "shared/frames/debrisdeco/WeirdCactusFormation.png", 32, .94f, 0},
    [OLIVE_CORAL] = {"Olive Coral", "shared/frames/debrisdeco/CoralTreeMedium.png", 40, .94f, 0},
    [KELP_ROCK] = {"Kelp Rock", "shared/frames/debrisdeco/KelpOnRock.png", 49, .85f, 0},
    [BLOOM_ROCK] = {"Bloom Rock", "shared/frames/debrisdeco/LifeOnRock.png", 83, .81f, 0},
    [REEF_ARCH] = {"Reef Arch", "shared/frames/debrisdeco/LargeCoralFormationV1.png", 112, .79f, 0},
    [CLAM] = {"Giant Clam", "shared/frames/debrisdeco/GiantClam.png", 40, .79f, 0},
    [DRIFTWOOD] = {"Buried driftwood", "shared/frames/debrisdeco/DriftwoodBuried.png", 49, .79f, 0},
    [DECK_BUCKET] = {"Wooden Bucket", "shared/frames/debrisdeco/valentines_debris01.png", 25, .85f, 0},
    [DECK_ROPE] = {"Coiled Rope", "shared/frames/debrisdeco/valentines_debris02.png", 36, .66f, 0},
    [DECK_BARREL] = {"Barrel", "shared/frames/debrisdeco/valentines_debris03.png", 29, .86f, 0},
    [DECK_CRATE] = {"Crate", "shared/frames/debrisdeco/valentines_debris04.png", 42, .76f, 0},
    [DECK_OLD_CRATE] = {"Weathered Crate", "shared/frames/debrisdeco/valentines_debris05.png", 42, .76f, 0},
    [DECK_DRUM] = {"Rusty Drum", "shared/frames/debrisdeco/valentines_debris06.png", 52, .68f, 0},
    [DECK_LARGE_CRATE] = {"Large Crate", "shared/frames/debrisdeco/valentines_debris07.png", 66, .73f, 0},
    [DECK_BARRELS] = {"Pair of Barrels", "shared/frames/debrisdeco/valentines_debris08.png", 48, .80f, 0},
    [DECK_CARGO] = {"Cargo Pile", "shared/frames/debrisdeco/valentines_debris09.png", 65, .79f, 0},
    [DECK_STACK] = {"Stack of Crates", "shared/frames/debrisdeco/valentines_debris10.png", 61, .84f, 0},
    // Winter: four picture pixels to one, except Plankton, who has his own click box.
    [WINTER_PLANT_2] = {"Festive Coral", "shared/frames/debrisdeco/WintryPlantlife2.png", 18, .905f, 0},
    [WINTER_PLANT_5] = {"Holiday Coral", "shared/frames/debrisdeco/WintryPlantlife5.png", 26, .792f, 0},
    [CANDY_ARCH] = {"Candy Cane Arch", "shared/frames/debrisdeco/CandyCaneArch.png", 45, .861f, 0},
    [GIFT_STACK_2] = {"Holiday Gifts", "shared/frames/debrisdeco/StacksOfGifts2.png", 59, .697f, .42f},
    [SNOW_SNORKELER] = {"Snow Snorkeler", "shared/frames/debrisdeco/SnowSnorkeler.png", 42, .749f, .40f, -.084f},
    [GARLAND_POLE] = {"Garland-wrapped Pole", "shared/frames/debrisdeco/GarlandWrappedPole.png", 34, .963f, .20f, .170f},
    [LAWN_REINDEER] = {"Lawn Reindeer", "shared/frames/debrisdeco/LawnReindeer.png", 47, .91f, .26f, -.287f},
    [SANTA_TRAP] = {"Patrick's Santa Trap", "characters/patrick/frames/debrisdeco/PatricksSantaTrap.png",
                    53, .699f, .40f, -.066f},
    [NUTCRACKER_2] = {"Nutstarcracker", "shared/frames/debrisdeco/Nutcracker2.png", 33, .881f, .36f},
    [NUTCRACKER_1] = {"Spongecracker", "shared/frames/debrisdeco/Nutcracker1.png", 32, .897f, .36f},
    [HOLIDAY_TREE] = {"Xmas Tree", "shared/frames/debrisdeco/ChristmasTreeWithStarfish.png", 33, .884f, .42f},
    [GIFT_STACK_3] = {"Cheery Gifts", "shared/frames/debrisdeco/StacksOfGifts3.png", 72, .788f, .36f},
    [SNOW_GLOBE] = {"Large Snow Globe", "shared/frames/debrisdeco/LargeSnowGlobe.png", 58, .712f, .44f},
    [NUTCRACKER_PLANKTON] = {"Nutty Plankton", "shared/frames/debrisdeco/NutcrackerPlankton.png", 15, .84f, .40f},
    [BOTTLE_SHOOTER] = {"Bottle Shooter", "desktop/bottle-shooter.png", 64, .782f, .38f, .133f},
    [NET_STORE] = {"Jellyfish Net Store", "desktop/net-store.png", 132, .82f, .43f},
    [FIELDS_SIGN] = {"Jellyfish Fields", "desktop/fields-sign.png", 66, .96f, .17f},
    [TICKI_SIGN] = {"Ticki Tacka Town", "desktop/ticki-sign.png", 84, .94f, .19f},
    [WANTED_POSTER] = {"Wanted Poster", "desktop/wanted-poster.png", 70, .96f, .27f},
    [JUDY_HOME] = {"Judy's House", "shared/frames/building_accents/FishHouse1_Rust.png", 86, .86f, .32f},
    [HARRY_HOME] = {"Harry's House", "shared/frames/building_accents/FishHouse4_Green.png", 84, .91f, .32f},
    [LANTERN] = {"Hanging Lantern", "shared/frames/debrisdeco/Lantern.png", 47, .96f, .20f},
    [GAS_LAMP] = {"Spooky Gas Lamp", "shared/frames/debrisdeco/SpookyGasLamp.png", 36, .96f, .22f},
    [JACK_LANTERN] = {"Jack-o'-Lantern", "shared/frames/debrisdeco/JackOLantern.png", 53, .78f, .42f},
    [TIKI_TORCH] = {"Tiki Torches", "shared/frames/debrisdeco/TikiTorch_dual.png", 39, .94f, .22f},
    [TWIN_LIGHT] = {"Twin Shells", "desktop/twin-light.png", 70, .96f, .15f},
    [SUNSET_LIGHT] = {"Sunset Lamp", "desktop/sunset-light.png", 41, .96f, .15f},
    [WISHING_WELL] = {"Wishing Well", "shared/frames/building/WishingWell.png", 64, .81f, .37f},
    [GLOVE_BALLOON] = {"Glove World Balloon", "shared/obb/object-icons/GloveWorldBalloon_Portrait.png", 49, .99f, .15f},
    [DUTCHMAN_STATUE] = {"Flying Dutchman Statue", "shared/frames/obj_portraits/FlyingDutchmanStatue.png", 76, .89f, .23f},
    [GOLDEN_SPATULA] = {"Golden Spatula", "shared/frames/building/GoldenSpatula.png", 104, .79f, .40f},
    [SPONGEBUCK] = {"SpongeBuck Statue", "shared/frames/debrisdeco/SpongeBuckStatue.png", 64, .88f, .30f},
    [ROCKET] = {"Rocket", "shared/frames/obj_portraits/Rocket.png", 94, .82f, .37f},
    [JELLY_HIVE] = {"Jellyfish Hive", "shared/frames/debrisdeco/JellyHivePremium.png", 62, .94f, .32f},
    [LIFEGUARD_TOWER] = {"Lifeguard Tower", "shared/frames/debrisdeco/LifeGuardTower.png", 69, .89f, .38f},
    [BEACH_UMBRELLA] = {"Beach Umbrella", "shared/frames/debrisdeco/BeachUmbrella.png", 67, .88f, .24f},
    [MUSSEL_SIGN] = {"Mussel Beach Sign", "shared/frames/debrisdeco/MusselBeachSign.png", 65, .88f, .30f},
    [MERMAID_STATUE] = {"Mermaid Man Statue", "shared/frames/debrisdeco/MM_KrabbyPattyStatue.png", 57, .83f, .43f},
    [BARNACLE_STATUE] = {"Barnacle Boy Statue", "shared/frames/debrisdeco/BB_KrabbyPattyStatue.png", 54, .87f, .43f},
    [JUKEBOX] = {"Jukebox", "shared/frames/debrisdeco/Jukebox.png", 44, .91f, .36f},
    [GOO_SIGN] = {"Goo Lagoon", "shared/frames/debrisdeco/GooLagoonSign.png", 67, .90f, .25f},
    [CHUMINATOR] = {"Chuminator", "shared/obb/decorations/Chuminator.png", 148, .74f, .38f},
    [WORKSHOP] = {"Plankton's Workshop", "shared/frames/debrisdeco/PlanktonsWorkshop.png", 132, .84f, .41f},
    [APPLE_TREE] = {"Apple Tree", "shared/frames/debrisdeco/AppleTree.png", 76, .87f, .41f},
    [ORANGE_TREE] = {"Orange Tree", "shared/frames/debrisdeco/OrangeTree.png", 76, .83f, .41f},
    [LEMON_TREE] = {"Lemon Tree", "shared/frames/debrisdeco/LemonTree.png", 76, .83f, .41f},
    [LIME_TREE] = {"Lime Tree", "shared/frames/debrisdeco/LimeTree.png", 76, .83f, .41f},
    [KELPSHAKE] = {"KelpShake", "desktop/kelpshake.png", 138, .84f, .44f},
    [CIVILIAN_HOME] = {"Civilian House", "shared/frames/building_accents/FishHouse3_LightBlue.png", 105, .84f, .40f},
    [CIVILIAN_TOWER] = {"Green Tower", "shared/frames/building_accents/FishHouse1_Green.png", 88, .82f, .33f},
    [CIVILIAN_BEND] = {"Orange Bend", "shared/frames/building_accents/FishHouse4_Orange.png", 87, .90f, .33f},
    [CIVILIAN_TERRACE] = {"Purple Terrace", "shared/frames/building_accents/FishHouse5_Purple.png", 119, .85f, .42f},
    [CIVILIAN_PIER] = {"Red Pier House", "shared/frames/building_accents/FishHouse2_Red.png", 114, .79f, .42f},
    [FRANK_HOME] = {"Frank's House", "shared/frames/building_accents/FishHouse2_Purple.png", 114, .79f, .42f},
    [MARTHA_HOME] = {"Martha's House", "shared/frames/building_accents/FishHouse1_Mustard.png", 86, .86f, .32f},
    [TOMMY_HOME] = {"Tommy's House", "shared/frames/building_accents/FishHouse5_Yellow.png", 119, .85f, .42f},
    [BILL_HOME] = {"Bill's House", "shared/frames/building_accents/FishHouse2_Green.png", 114, .79f, .42f},
    [RIB_EYE] = {"Rusty's Rib Eye", "shared/frames/building/RibEyeShack.png", 158, .787f, .38f},
    [HAUNTED_HOUSE] = {"Haunted House", "shared/frames/building/HauntedHouse.png", 182, .775f, .37f},
    [SPOOKY_HOUSE] = {"Spooky Fish House", "shared/frames/obj_portraits/HauntedHouse3.png", 120, .80f, .42f},
    [HAUNTED_FISH_HOUSE] = {"Haunted Fish House", "shared/frames/building/HauntedFishHouse.png", 105, .92f, .22f},
    [HAUNTED_OUTHOUSE] = {"Haunted Outhouse", "shared/frames/debrisdeco/HauntedOuthouse.png", 62, .89f, .37f},
    [GRAVESTONE_1] = {"Ambitions Gravestone", "shared/frames/debrisdeco/GraveStone1.png", 42, .80f, .38f},
    [GRAVESTONE_2] = {"Wormy's Gravestone", "shared/frames/debrisdeco/GraveStone2.png", 29, .81f, .40f},
    [GRAVESTONE_3] = {"R.I.P. Gravestone", "shared/frames/debrisdeco/GraveStone3.png", 48, .77f, .42f},
    [PUMPKIN_PATCH] = {"Pumpkin Patch", "shared/frames/debrisdeco/PumpkinPatch.png", 144, .625f, 0},
    [BLACK_PUMPKIN] = {"Black Pumpkin", "shared/frames/debrisdeco/BlackPumpkin.png", 32, .925f, .20f},
    [SKULL_POLE] = {"Skull On Pole", "shared/frames/debrisdeco/SkullPole.png", 19, .97f, .30f},
    [SKULL_ROCK] = {"Skull Rock", "shared/frames/debrisdeco/SkullRock.png", 125, .76f, .42f},
    [WITCH_CAULDRON] = {"Witch's Cauldron", "shared/frames/debrisdeco/WitchesCauldron.png", 38, .85f, .42f},
    [SCARY_TREE_1] = {"Scary Tree #1", "shared/frames/debrisdeco/ScaryTree1.png", 67, .91f, .36f},
    [SCARY_TREE_2] = {"Old Dead Tree", "shared/frames/debrisdeco/ScaryTree2.png", 84, .94f, .32f},
    [OLD_BOATMOBILE] = {"Old Boatmobile", "shared/frames/debrisdeco/BrokenDownAirBoat.png", 92, .63f, .42f},
    [SUNKEN_SHIP] = {"Sunken Ship", "shared/frames/debrisdeco/SunkenSkellyShip.png", 124, .70f, .42f},
    [JENKINS_HOME] = {"Jenkins' House", "characters/hillbilly-fish/frames/building/HillbillyHouse.png", 148, .85f, .36f},
    [ANGLER_HOME] = {"Anglerfish House", "characters/angler-fish/frames/building/AnglerFishHouse.png", 152, .83f, .36f},
    [SLASHER_HOME] = {"Slasher's House", "characters/slasher-mcgee/frames/building/SlasherMcGeeHouse.png", 184, .74f, .37f},
    [FORTUNE_TENT] = {"Fortune Teller's Tent", "shared/frames/building/FortuneTellerTent.png", 114, .80f, .42f},
    [FORTUNE_TABLE] = {"Fortune Teller's Table", "shared/frames/debrisdeco/FortuneTellerTable.png", 46, .78f, .43f},
    [CLOCK_TOWER] = {"Clock Tower", "shared/frames/debrisdeco/ClockTower.png", 100, .89f, .42f},
    [SCARECROW] = {"Scarecrow", "shared/frames/debrisdeco/ScareCrow.png", 62, .95f, .17f},
};

void starter_town(Town *town)
{
    static const Object lots[] = {
        // Conch Street, facing the central junction.
        {ROCK_HOME, 9,18}, {MOAI, 13,18}, {PINEAPPLE, 17,18},
        {MAILBOX, 11,18}, {MAILBOX, 15,18}, {MAILBOX, 19,18},
        {STREET_LIGHT, 8,20}, {STREET_LIGHT, 15,22}, {BENCH, 12,20},
        // The shopping district and its cross street.
        {KRUSTY_KRAB, 22,11}, {CHUM_BUCKET, 15,11}, {BAKERY, 9,12},
        {BENCH, 25,20}, {STREET_LIGHT, 21,17}, {SIGN, 22,20},
        {CONE_HOME, 26,18}, {BUBBLE_STAND, 23,18}, {CORAL, 28,17},
        // A garden with room to extend the rows.
        {SEED_SHOP, 13,24}, {GARDEN, 16,25}, {GARDEN, 16,26},
        {GARDEN, 17,25}, {GARDEN, 17,26}, {GARDEN, 18,25}, {GARDEN, 18,26},
        {TREEDOME, 5,22}, {BENCH, 16,23}, {HAMMOCK, 17,31},
        // Landmarks beyond the initial camera.
        {BOATING_SCHOOL, 21,6}, {LIGHTHOUSE, 17,7}, {PUFF_HOME, 2,6},
        {FLOWER_SHOP, 24,25}, {ICE_CREAM, 30,14}, {GYM, 32,29},
        {ANCHOR_HOME, 28,3}, {HOSPITAL, 5,4}, {CINEMA, 22,31},
        {STREET_LIGHT, 19,24}, {STREET_LIGHT, 28,22}, {CORAL, 21,25},
    };
    *town = (Town){0};
    for (size_t i = 0; i < sizeof lots / sizeof *lots; i++) {
        bool placed = town_place(town, footprints, lots[i], -1);
        assert(placed);
        (void)placed;
    }

    // Connected, axis-aligned street segments. Shared endpoints are intentional.
    static const struct { int x, y, end_x, end_y; } streets[] = {
        { 4,21,31,21}, {20, 5,20,32}, { 7,10,29,10}, { 7, 7, 7,21},
        {20,16,29,16}, {29,10,29,26}, {12,29,24,29}, {11,21,11,26},
        {11,20,11,21}, {14,20,14,21}, {18,20,18,21},
    };
    for (size_t i = 0; i < sizeof streets / sizeof *streets; i++)
        for (int y = streets[i].y; y <= streets[i].end_y; y++)
            for (int x = streets[i].x; x <= streets[i].end_x; x++) {
                assert(town_at(town, footprints, (Cell){x,y}) < 0);
                town_path(town, footprints, (Cell){x,y}, true);
            }
}
