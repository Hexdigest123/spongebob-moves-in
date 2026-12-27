// Written by tools/patchy_town.py from the supplied town. Don't edit it by hand.
#include "core/patchy_town.h"

#include "catalog.h"
#include "core/rides.h"

static const char *const ground[] = {
    "      ......                              ",
    "      ......                              ",
    "      ......                              ",
    "      ......                              ",
    "      ......                              ",
    "      .....#                              ",
    "      ##.###                              ",
    "      ######                              ",
    "      ######                              ",
    "      ######                              ",
    "      ######                              ",
    "      ...#..                              ",
    "======.###....#..####....#...#............",
    "======.###....##.####....##..#............",
    "======...#....##.####.....#..#...##.......",
    "======..##....#.....#...###..######.##....",
    "======..#..##.##...###########....#.##....",
    "======###..##..##....#..........#.###.##..",
    "======##....#...######.#........#...####..",
    "======##...######.#....#...#....#.....#...",
    "======##...#......#....##.##..........#...",
    "======##...#.....##......#..........###...",
    "======##...#.....##......#......#.....#...",
    "======######...#####..........###.....#...",
    "======.....#...###.#.....#....##....###...",
    "======.....#......##.....##...........#...",
    "======.....#.....####....###..........#...",
    "======.....#.....####....#..#.......###...",
    "======.....#......##.....#..#.........#...",
    "======.....#.............#..##........#...",
    "======.....#.............##..#........#...",
    "======.....#######.#.....##..........##...",
    "======.####.#.#..#.#######...###...#.#....",
    "======.##.#.#.#..###.....#.....##..#.#....",
    "======.##.###.#..#.......##..##....###....",
    "======###...#.#..#.###...##..#######......",
    "======......#.#..#...#....#...#....#......",
    "======......#.####...#....#...##...#......",
    "======......#..##...###...#...##...#......",
    "======......######..#######....#...#..##..",
    "======......#...#...####.......##..#..##..",
    "======.....##...#...###........##..#..##..",
    "======.....#....######.........##..#...##.",
    "======..#########....#..###....#...#...##.",
    "======.....#....#....#....######...#...##.",
    "======.....#....#...##....#..#.#####....#.",
    "======.....#....#...#######..#.....######.",
    "======....................................",
};

static const PatchyPicture pictures[] = {
    {1413,2102,416,255, 208.1f,0.785f,0.26f,-0.133f}, // JellySpottersStand
    {1620,1065,227,353, 113.4f,0.881f,0.37f,-0.124f}, // SaltySpitoon
    {2,1065,318,396, 159.1f,0.893f,0.27f,-0.103f}, // ShadyShoals
    {287,1804,174,287, 87.1f,0.893f,0.35f,-0.019f}, // FishHouse3_Yellow
    {95,3392,60,54, 30.2f,0.830f,0.30f,-0.018f}, // Grill_black
    {223,3392,60,53, 30.2f,0.828f,0.30f,-0.018f}, // Grill_blue
    {348,3025,132,143, 65.9f,0.845f,0.34f,-0.093f}, // Dumpster_full
    {1548,3298,49,72, 24.5f,0.873f,0.38f,0.022f}, // FireHydrant
    {918,3177,91,104, 45.4f,0.909f,0.21f,-0.234f}, // Bench_green
    {2,3025,65,148, 32.4f,0.961f,0.18f,-0.056f}, // PineTree_green
    {1504,3298,40,73, 20.2f,0.946f,0.20f,-0.143f}, // Mailbox2
    {1676,3298,40,69, 20.2f,0.943f,0.20f,-0.143f}, // Mailbox3
    {976,3298,57,86, 28.4f,0.915f,0.26f,-0.139f}, // PostalMailbox
    {1904,3298,59,65, 29.5f,0.836f,0.36f,-0.128f}, // NewspaperVendingMachine
    {71,3025,65,148, 32.4f,0.961f,0.18f,-0.067f}, // PineTree_orange
    {1769,3177,40,98, 20.2f,0.923f,0.38f,-0.036f}, // PhoneBooth
    {1515,3177,88,101, 43.9f,0.907f,0.21f,-0.246f}, // Bench_purple
    {279,3025,65,147, 32.4f,0.961f,0.18f,-0.056f}, // PineTree_purple
    {1013,3177,88,102, 43.9f,0.902f,0.23f,-0.242f}, // Bench_red
    {159,3392,60,54, 30.2f,0.837f,0.29f,-0.042f}, // Grill_red
    {762,3177,22,108, 10.8f,0.983f,0.17f,0.000f}, // TikiTorch_single
    {1105,3177,68,102, 34.2f,0.885f,0.34f,-0.042f}, // Trashcan1_full
    {1699,3177,66,99, 33.1f,0.863f,0.41f,-0.049f}, // Trashcan1_empty
    {1177,3177,68,102, 33.8f,0.874f,0.38f,-0.016f}, // Trashcan2
    {1607,3177,88,100, 43.9f,0.910f,0.20f,-0.254f}, // Bench_orange
    {140,3025,65,148, 32.4f,0.961f,0.18f,-0.056f}, // PineTree_yellow
    {788,3177,126,105, 63.0f,0.868f,0.22f,0.211f}, // BeachChair
    {484,3025,131,143, 65.5f,0.848f,0.33f,-0.099f}, // Dumpster_Empty
    {465,1804,175,287, 87.5f,0.890f,0.36f,-0.025f}, // FishHouse3_Orange
    {1450,1065,166,356, 82.8f,0.930f,0.30f,-0.135f}, // FishHouse4_LightBlue
    {2,1804,281,294, 140.4f,0.798f,0.42f,0.021f}, // PirateBootyShip
    {980,1465,305,318, 152.6f,0.806f,0.40f,0.000f}, // RibEyeShack
    {419,2102,235,268, 117.4f,0.823f,0.40f,0.078f}, // FortuneTellerTent
    {720,634,364,405, 181.8f,0.804f,0.44f,-0.062f}, // HauntedHouse
    {1176,1065,270,366, 135.0f,0.823f,0.46f,0.000f}, // HillbillyHouse
    {600,1465,376,325, 187.9f,0.759f,0.42f,-0.008f}, // SlasherMcGeeHouse
    {2,634,316,427, 158.0f,0.863f,0.37f,0.000f}, // AnglerFishHouse
    {693,1065,209,378, 104.4f,0.923f,0.28f,-0.107f}, // HauntedFishHouse
    {322,634,394,421, 196.9f,0.820f,0.38f,-0.002f}, // sbmi_holiday_ToyFactory_Snowy
    {324,1065,365,396, 182.5f,0.852f,0.32f,-0.075f}, // sbmi_holiday_SpiceShackSnowy_4
    {1263,1804,296,279, 148.0f,0.793f,0.39f,-0.052f}, // sbmi_holiday_TreatShop_3
    {1289,1465,308,305, 154.1f,0.791f,0.41f,0.061f}, // LoadingDock&Vechicle_Origin
    {940,2377,119,235, 59.4f,0.891f,0.43f,0.012f}, // BananaTree
    {1058,2851,119,161, 59.4f,0.846f,0.42f,-0.003f}, // CherryTree
    {1322,2377,119,232, 59.4f,0.892f,0.42f,0.000f}, // CoconutTree
    {1445,2377,119,230, 59.4f,0.892f,0.42f,-0.003f}, // PeachTree
    {1037,3298,86,86, 43.2f,0.821f,0.35f,0.029f}, // Anchor
    {2,3392,89,63, 44.3f,0.724f,0.39f,0.110f}, // BoatInBottle
    {1720,3298,90,66, 45.0f,0.728f,0.40f,0.084f}, // Cannon
    {1579,2632,120,184, 59.8f,0.925f,0.23f,-0.105f}, // CrowsNest
    {1803,2632,64,179, 32.0f,0.979f,0.12f,0.382f}, // FlagNPole
    {2,3177,84,117, 41.8f,0.957f,0.12f,0.000f}, // LifePreserver
    {1813,3177,157,93, 78.5f,0.589f,0.46f,0.000f}, // RowBoat
    {585,3177,91,110, 45.4f,0.837f,0.40f,0.103f}, // ShipsWheel
    {1701,2851,35,151, 17.3f,0.971f,0.25f,0.021f}, // SkullPole
    {680,3177,78,109, 39.2f,0.947f,0.15f,-0.032f}, // Telescope
    {1833,2102,161,251, 80.6f,0.952f,0.15f,0.000f}, // Billboard
    {1814,3298,86,66, 43.2f,0.786f,0.33f,-0.125f}, // Rock_Purple_Gray_Green
    {1601,3298,71,71, 35.3f,0.793f,0.42f,-0.061f}, // TelescopeBoneTripod
    {408,3392,45,39, 22.7f,0.806f,0.33f,-0.024f}, // Compass
    {1974,3177,52,93, 25.9f,0.955f,0.16f,-0.160f}, // RubberDuck
    {1217,3298,60,81, 29.9f,0.815f,0.46f,0.000f}, // TreasureBarrel
    {349,3392,55,40, 27.4f,0.808f,0.28f,0.217f}, // TreasureMap
    {90,3177,110,115, 55.1f,0.839f,0.34f,0.150f}, // BlackCat
    {297,3177,204,112, 102.2f,0.542f,0.46f,0.000f}, // BrokenDownAirBoat
    {766,2,239,539, 119.5f,0.916f,0.38f,0.023f}, // ClockTower
    {505,3177,76,111, 37.8f,0.893f,0.31f,-0.176f}, // GraveStone1
    {1376,3298,52,80, 25.9f,0.923f,0.24f,-0.208f}, // GraveStone2
    {59,3298,86,89, 43.2f,0.853f,0.30f,-0.021f}, // GraveStone3
    {2,2632,122,215, 61.2f,0.909f,0.32f,0.044f}, // HauntedOuthouse
    {2,2851,259,170, 129.6f,0.720f,0.37f,0.000f}, // PumpkinPatch
    {149,3298,145,89, 72.7f,0.748f,0.31f,0.000f}, // SardineCoffin1
    {830,3298,142,88, 70.9f,0.762f,0.29f,0.000f}, // SardineCoffin2
    {209,3025,66,148, 33.1f,0.911f,0.40f,0.060f}, // SardineCoffin3
    {1318,3025,104,130, 51.8f,0.942f,0.15f,0.049f}, // ScareCrow
    {1181,2851,95,156, 47.5f,0.932f,0.22f,0.087f}, // ScaryTree1
    {824,2851,120,163, 60.1f,0.920f,0.22f,-0.048f}, // ScaryTree2
    {1054,3025,84,138, 41.8f,0.952f,0.16f,-0.004f}, // ScaryTree3
    {195,2377,250,248, 124.9f,0.819f,0.36f,-0.001f}, // SkullRock
    {298,3298,129,89, 64.4f,0.746f,0.35f,-0.059f}, // SlimedPicnicTable
    {1281,3298,91,81, 45.4f,0.779f,0.39f,-0.099f}, // SubmergedWagonWheel
    {265,2851,268,170, 133.9f,0.666f,0.42f,0.000f}, // SunkenSkellyShip
    {1280,2851,134,156, 67.0f,0.896f,0.24f,0.000f}, // TornPicnicUmbrella
    {1432,3298,68,77, 34.2f,0.829f,0.38f,0.042f}, // WitchesCauldron
    {204,3177,89,113, 44.6f,0.822f,0.45f,0.000f}, // FortuneTellerTable
    {1249,3177,113,102, 56.5f,0.807f,0.35f,0.006f}, // Poinsettia
    {1280,2632,96,194, 48.2f,0.959f,0.16f,0.179f}, // TinselWrappedPole
    {1366,3177,67,102, 33.5f,0.845f,0.46f,-0.005f}, // HolidayCandleInBellJar
    {948,2851,106,163, 52.9f,0.945f,0.17f,0.010f}, // PlasticChristmasTree
    {1713,3025,128,122, 64.1f,0.840f,0.30f,-0.051f}, // MechaSpongeBobTrap
    {537,2851,196,170, 97.9f,0.825f,0.30f,0.000f}, // MagicAnalyzer
    {1418,2851,153,156, 76.3f,0.883f,0.24f,0.000f}, // PatricksSantaTrap
    {1183,2632,93,196, 46.4f,0.957f,0.18f,-0.054f}, // NorthPole
    {128,2632,120,212, 59.8f,0.867f,0.46f,-0.030f}, // KelpChristmasTree
    {619,3025,120,143, 59.8f,0.861f,0.33f,-0.021f}, // SnowSnorkeler
    {1866,2377,124,220, 61.9f,0.966f,0.12f,-0.029f}, // WreathOnTripod
    {1480,2632,95,185, 47.5f,0.903f,0.38f,0.098f}, // ChristmasTreeWithStarfish
    {1818,2851,167,150, 83.5f,0.751f,0.45f,0.002f}, // LargeSnowGlobe
    {1845,3025,119,120, 59.4f,0.843f,0.32f,-0.139f}, // StacksOfGifts1
    {743,3025,168,143, 84.2f,0.730f,0.46f,-0.043f}, // StacksOfGifts2
    {661,2632,209,204, 104.4f,0.756f,0.46f,0.024f}, // StacksOfGifts3
    {1063,2377,255,235, 127.4f,0.813f,0.34f,0.000f}, // SantasSleigh
    {1575,2851,122,155, 60.8f,0.864f,0.35f,-0.036f}, // Snowman
    {915,3025,135,143, 67.3f,0.903f,0.21f,-0.278f}, // LawnReindeer
    {565,2632,92,209, 46.1f,0.896f,0.46f,0.012f}, // Nutcracker1
    {1703,2632,96,181, 47.9f,0.896f,0.39f,-0.011f}, // Nutcracker2
    {737,2851,83,170, 41.4f,0.891f,0.45f,-0.035f}, // NutCracker3
    {449,2377,224,238, 112.0f,0.844f,0.33f,0.000f}, // MassiveWreath
    {1127,3298,86,86, 43.2f,0.798f,0.40f,0.100f}, // Mistletoe
    {431,3298,53,89, 26.6f,0.900f,0.33f,0.007f}, // Ornament1
    {488,3298,53,89, 26.6f,0.900f,0.33f,0.007f}, // Ornament2
    {545,3298,53,89, 26.6f,0.900f,0.33f,0.007f}, // Ornament3
    {602,3298,53,89, 26.6f,0.900f,0.33f,0.007f}, // Ornament4
    {659,3298,53,89, 26.6f,0.900f,0.33f,0.007f}, // Ornament5
    {993,2102,130,259, 64.8f,0.967f,0.13f,0.000f}, // CandyCaneArch
    {1380,2632,96,194, 48.2f,0.959f,0.16f,0.179f}, // GarlandWrappedPole
    {401,2632,160,210, 79.9f,0.914f,0.23f,0.032f}, // WildChristmasTree
    {677,2377,162,238, 81.0f,0.933f,0.20f,0.009f}, // SilverChristmasTree
    {1740,2851,74,151, 37.1f,0.919f,0.33f,-0.024f}, // WintryPlantlife1
    {2,3298,53,90, 26.3f,0.942f,0.20f,-0.205f}, // WintryPlantlife2
    {1077,2632,102,198, 51.1f,0.937f,0.24f,0.004f}, // WintryPlantlife3
    {1142,3025,79,135, 39.6f,0.897f,0.35f,-0.095f}, // WintryPlantlife4
    {1437,3177,74,102, 37.1f,0.974f,0.07f,0.282f}, // WintryPlantlife5
    {287,3392,58,43, 28.8f,0.779f,0.33f,0.156f}, // WintryPlantlife6
    {644,1804,232,284, 115.9f,0.827f,0.42f,0.000f}, // valentines_CarnivalTicketKiosk
    {1426,3025,122,128, 60.8f,0.836f,0.35f,0.036f}, // valentines_LoveApplesStand
    {252,2632,145,211, 72.7f,0.887f,0.33f,0.099f}, // valentines_BalloonCart
    {1563,1804,177,271, 88.6f,0.861f,0.42f,0.018f}, // valentines_TentA
    {1744,1804,176,271, 88.2f,0.860f,0.43f,0.022f}, // valentines_TentB
    {239,2102,176,270, 88.2f,0.860f,0.43f,0.027f}, // valentines_TentC
    {1871,2632,135,176, 67.7f,0.863f,0.36f,-0.048f}, // valentines_KissingBooth
    {874,2632,199,203, 99.7f,0.816f,0.37f,-0.076f}, // valentines_TossAClam
    {1225,3025,89,134, 44.6f,0.874f,0.38f,0.016f}, // valentines_GloveyGlove
    {906,1065,266,370, 133.2f,0.871f,0.36f,0.008f}, // valentines_FunHouse
    {2,2102,233,271, 116.6f,0.823f,0.41f,0.023f}, // valentines_BuddyBounce
    {2,2377,189,251, 94.7f,0.870f,0.35f,-0.032f}, // ChangingTent
    {716,3298,110,89, 55.1f,0.802f,0.32f,0.023f}, // PicnicBasket
    {1552,3025,157,126, 78.5f,0.719f,0.45f,0.000f}, // SingingClams
    {1601,1465,174,303, 87.1f,0.923f,0.27f,-0.091f}, // TreeFort
    {1386,2,354,451, 177.1f,0.831f,0.43f,0.041f}, // FullOfHealth
    {394,1465,202,330, 100.8f,0.891f,0.36f,-0.018f}, // RockClimbingWall
    {1009,2,373,535, 186.5f,0.848f,0.44f,0.019f}, // SandysDojo
    {2,2,760,628, 380.2f,0.750f,0.41f,0.000f}, // Coliseum
    {1127,2102,282,258, 141.1f,0.740f,0.46f,-0.022f}, // TetherBall
    {1088,634,813,400, 406.4f,0.640f,0.35f,0.000f}, // VolleyballCourt
    {880,1804,379,284, 189.7f,0.742f,0.39f,0.000f}, // AnchovySpinClass
    {1568,2377,294,223, 147.2f,0.755f,0.37f,0.000f}, // HalfPipe
    {2,1465,388,335, 194.0f,0.769f,0.40f,0.019f}, // DanceStudio
    {658,2102,331,266, 165.6f,0.744f,0.41f,0.000f}, // LarrysFloatingSwimmingPool
    {843,2377,93,238, 46.4f,0.946f,0.28f,0.000f}, // GuildedTorch
};

static const PatchyThing things[] = {
    {PATCHY_PICTURE,142, 7,1,5,7, false, "Coliseum"},
    {PATCHY_PICTURE,145, 0,12,4,3, false, "Spin Class"},
    {PATCHY_PICTURE,140, 6,8,2,2, false, "Climbing Wall"},
    {PATCHY_PICTURE,139, 0,15,3,3, false, "Full of Health"},
    {PATCHY_PICTURE,25, 7,11,1,1, false, "Yellow Pine Tree"},
    {TOWER_HOME,0, 6,12,2,2, false, "Squilliam's Tower"},
    {PATCHY_PICTURE,25, 8,11,1,1, false, "Yellow Pine Tree"},
    {PATCHY_PICTURE,143, 9,8,3,3, false, "Tetherball"},
    {PATCHY_PICTURE,147, 0,18,3,3, false, "Dance Studio"},
    {PATCHY_PICTURE,25, 7,14,1,1, false, "Yellow Pine Tree"},
    {PATCHY_PICTURE,149, 10,11,1,1, false, "Gilded Torch"},
    {GOO_SIGN,0, 6,15,1,2, false, "Goo Lagoon Sign"},
    {PATCHY_PICTURE,25, 8,14,1,1, false, "Yellow Pine Tree"},
    {FLOWER_SHOP,0, 0,21,2,3, false, "Flower Shop"},
    {BLUE_CORAL,0, 7,16,1,1, false, "Small Coral Tree"},
    {ICE_CREAM,0, 0,24,2,2, false, "Ice Cream Shop"},
    {PATCHY_PICTURE,120, 11,14,1,1, false, "Wintry Plantlife 3"},
    {PATCHY_PICTURE,146, 6,18,2,3, false, "Half-Pipe"},
    {PATCHY_PICTURE,94, 11,15,1,1, false, "Snow Snorkeler"},
    {PATCHY_PICTURE,39, 12,12,3,3, false, "Spice Shack"},
    {PATCHY_PICTURE,97, 10,16,2,2, false, "Large Snow Globe"},
    {PATCHY_PICTURE,118, 15,12,1,1, false, "Wintry Plantlife 1"},
    {PATCHY_PICTURE,107, 13,15,2,1, true, "Massive Wreath"},
    {PATCHY_PICTURE,114, 16,12,1,2, false, "Candy Cane Arch"},
    {PATCHY_PICTURE,135, 6,22,2,2, false, "Changing Tent"},
    {BLOOM_ROCK,0, 9,19,2,2, false, "Lively Rock"},
    {PATCHY_PICTURE,93, 11,18,1,1, false, "Kelp Xmas Tree"},
    {PATCHY_PICTURE,55, 0,30,1,1, false, "Spyglass"},
    {PATCHY_PICTURE,40, 13,16,2,2, false, "Treat Shop"},
    {PATCHY_PICTURE,101, 17,12,3,2, false, "Santa's Sleigh"},
    {PATCHY_PICTURE,8, 7,24,1,1, true, "Green Bench"},
    {PATCHY_PICTURE,104, 13,18,1,1, false, "Spongecracker"},
    {PATCHY_PICTURE,130, 4,27,2,2, false, "Kissing Booth"},
    {PATCHY_PICTURE,7, 10,22,1,1, false, "Fire Hydrant"},
    {PATCHY_PICTURE,18, 9,24,1,1, true, "Red Bench"},
    {PATCHY_PICTURE,100, 12,20,2,2, false, "Cheery Gifts"},
    {PATCHY_PICTURE,96, 15,18,1,1, false, "Xmas Tree"},
    {PATCHY_PICTURE,103, 16,17,1,1, true, "Lawn Reindeer"},
    {PATCHY_PICTURE,87, 19,14,1,1, false, "Holiday Candle"},
    {PATCHY_PICTURE,109, 21,12,1,1, false, "Ornaments 1"},
    {PATCHY_PICTURE,85, 12,22,1,1, false, "Poinsettia"},
    {PATCHY_PICTURE,98, 14,20,1,1, false, "Stacks of Gifts 1"},
    {PATCHY_PICTURE,38, 17,15,3,3, false, "Toy Factory"},
    {PATCHY_PICTURE,89, 20,14,1,1, true, "Hug-Me-Tight Elf Doll"},
    {PATCHY_PICTURE,138, 22,12,1,1, false, "Club SpongeBob"},
    {PATCHY_PICTURE,144, 6,25,5,4, false, "Volleyball Court"},
    {PATCHY_PICTURE,126, 3,32,1,1, false, "Balloon Cart"},
    {PATCHY_PICTURE,116, 12,23,1,1, false, "Wild Xmas Tree"},
    {PATCHY_PICTURE,92, 14,21,1,1, false, "North Pole"},
    {PATCHY_PICTURE,88, 15,20,1,1, false, "Plastic Xmas Tree"},
    {PATCHY_PICTURE,127, 4,31,2,2, false, "Carnival Tent 1"},
    {LIFEGUARD_TOWER,0, 6,29,2,2, false, "Lifeguard Tower"},
    {PATCHY_PICTURE,113, 12,24,1,1, false, "Ornaments 5"},
    {PATCHY_PICTURE,99, 13,22,2,2, false, "Holiday Gifts"},
    {PATCHY_PICTURE,108, 16,20,1,1, false, "Mistletoe"},
    {PATCHY_PICTURE,95, 17,19,1,1, false, "Wreath"},
    {PATCHY_PICTURE,86, 21,15,1,1, false, "Tinsel-wrapped Pole"},
    {PATCHY_PICTURE,121, 13,24,1,1, false, "Wintry Plantlife 4"},
    {PATCHY_PICTURE,41, 15,21,2,2, false, "Toy Factory Dock"},
    {PATCHY_PICTURE,119, 17,20,1,1, false, "Festive Coral"},
    {PATCHY_PICTURE,115, 20,17,1,1, true, "Garland-wrapped Pole"},
    {BILL_HOME,0, 22,14,2,2, true, "Bill's House"},
    {PATCHY_PICTURE,29, 24,12,2,2, false, "Tyler's House"},
    {MUSSEL_SIGN,0, 8,29,2,1, false, "Mussel Beach Sign"},
    {PATCHY_PICTURE,128, 4,33,2,2, false, "Carnival Tent 2"},
    {PATCHY_PICTURE,102, 14,24,1,1, false, "Snowman"},
    {PATCHY_PICTURE,105, 15,23,1,1, true, "Nutstarcracker"},
    {PATCHY_PICTURE,106, 17,21,1,1, false, "Nutcracker 3"},
    {PATCHY_PICTURE,117, 19,19,1,1, false, "Silver Xmas Tree"},
    {PATCHY_PICTURE,123, 14,25,1,1, false, "Wintry Plantlife 6"},
    {PATCHY_PICTURE,111, 20,19,1,1, false, "Ornaments 3"},
    {TOMMY_HOME,0, 24,14,2,2, true, "Tommy's House"},
    {PATCHY_PICTURE,124, 6,32,2,3, false, "Ticket Booth"},
    {PATCHY_PICTURE,133, 1,38,2,2, false, "Fun House"},
    {REEF,0, 13,26,2,2, false, "Large Purple Coral 2"},
    {PATCHY_PICTURE,122, 15,25,1,1, false, "Holiday Coral"},
    {PATCHY_PICTURE,129, 4,36,2,2, false, "Carnival Tent 3"},
    {PATCHY_PICTURE,110, 19,22,1,1, false, "Ornaments 2"},
    {PATCHY_PICTURE,0, 26,12,4,4, false, "Jellyspotters"},
    {PATCHY_PICTURE,132, 6,36,1,1, false, "Glovey Glove"},
    {PATCHY_PICTURE,57, 9,33,1,1, false, "Multicolor Rocks"},
    {PATCHY_PICTURE,75, 24,18,1,1, false, "Scary Tree #1"},
    {PATCHY_PICTURE,131, 4,38,2,2, false, "Toss a Clam"},
    {PATCHY_PICTURE,69, 22,21,1,1, false, "Haunted Outhouse~0.6"},
    {ANCHOR_HOME,0, 12,29,5,2, true, "Mr Krab's House"},
    {PATCHY_PICTURE,31, 23,19,2,3, false, "Rusty's Rib Eye"},
    {PATCHY_RIDE,ROLLERCOASTER, 0,40,5,5, false, "Fiery Fist O' Pain"},
    {PATCHY_PICTURE,21, 22,22,1,1, false, "Full Trashcan"},
    {PATCHY_PICTURE,17, 6,39,1,1, false, "Purple Pine Tree"},
    {PATCHY_PICTURE,28, 12,32,2,2, false, "Susie's House"},
    {GOLDEN_SPATULA,0, 18,26,2,2, false, "The Golden Spatula"},
    {PATCHY_PICTURE,82, 27,18,1,1, false, "Torn Umbrella"},
    {PATCHY_PICTURE,72, 21,24,1,2, false, "Coffin #2"},
    {FAN_CORAL,0, 32,13,1,2, true, "Fan Coral"},
    {GARDEN,0, 6,40,1,1, false, "Garden"},
    {PATCHY_PICTURE,43, 7,39,1,1, false, "Cherry Tree"},
    {GAS_LAMP,0, 24,22,1,1, false, "Spooky Gas Lamp"},
    {PATCHY_PICTURE,78, 26,19,2,2, false, "Skull Rock"},
    {PATCHY_RIDE,FERRIS_WHEEL, 0,45,2,3, false, "Ferris Wheel"},
    {GARDEN,0, 7,40,1,1, false, "Garden"},
    {REEF_ARCH,0, 10,36,1,3, false, "Large Purple Coral 1"},
    {PATCHY_PICTURE,112, 17,30,1,1, false, "Ornaments 4"},
    {PATCHY_PICTURE,73, 22,25,1,1, false, "Upright Coffin"},
    {PATCHY_PICTURE,76, 24,23,1,1, false, "Old Dead Tree"},
    {CIVILIAN_TERRACE,0, 33,13,2,2, true, "Bob's House"},
    {PATCHY_PICTURE,71, 21,26,2,1, true, "Coffin #1"},
    {PATCHY_PICTURE,36, 29,17,3,2, false, "Anglerfish House"},
    {GARDEN,0, 8,40,1,1, false, "Garden"},
    {FRANK_HOME,0, 15,32,2,2, false, "Frank's House"},
    {PATCHY_PICTURE,70, 26,21,2,3, false, "Pumpkin Patch"},
    {PATCHY_PICTURE,125, 4,45,1,1, false, "Love Apples Stand"},
    {ORANGE_TREE,0, 9,40,1,1, false, "Orange Tree"},
    {HARRY_HOME,0, 13,35,2,2, false, "Harry's House"},
    {MARKET,0, 23,24,3,4, false, "Barg'N-Mart"},
    {PATCHY_PICTURE,134, 3,46,2,2, false, "Buddy Bounce"},
    {SEED_SHOP,0, 6,41,3,5, false, "Seed Shop"},
    {GARDEN,0, 9,41,1,1, false, "Garden"},
    {PATCHY_PICTURE,2, 15,34,2,2, false, "Shady Shoals"},
    {PUFF_HOME,0, 18,30,3,3, true, "Mrs. Puff's House"},
    {PATCHY_PICTURE,63, 26,24,1,1, false, "Black Cat"},
    {JACK_LANTERN,0, 28,22,1,1, false, "Jack o' Lantern"},
    {STREET_LIGHT,0, 34,16,1,1, true, "Streetlight"},
    {CONE_HOME,0, 36,13,2,2, true, "Worker Shack"},
    {DAVE_HOME,0, 35,15,1,2, true, "Dave's House"},
    {GARDEN,0, 9,42,1,1, false, "Garden"},
    {CIVILIAN_PIER,0, 13,37,2,2, false, "Sophie's House"},
    {PATCHY_PICTURE,74, 28,23,1,1, false, "Scarecrow"},
    {PATCHY_PICTURE,33, 30,19,3,3, false, "Haunted House"},
    {MARTHA_HOME,0, 15,36,2,1, false, "Martha's House"},
    {PATCHY_PICTURE,45, 10,42,1,1, false, "Peach Tree"},
    {PATCHY_PICTURE,49, 24,28,1,1, true, "Crows Nest"},
    {PATCHY_PICTURE,14, 38,14,1,1, false, "Orange Pine Tree"},
    {PATCHY_PICTURE,42, 7,46,1,1, false, "Banana Tree"},
    {GARDEN,0, 9,44,1,1, false, "Garden"},
    {CIVILIAN_HOME,0, 15,37,2,2, false, "John's House"},
    {ORANGE_CORAL,0, 35,18,1,1, false, "Large Coral Tree"},
    {PATCHY_PICTURE,64, 28,25,1,2, false, "Old Boatmobile"},
    {PATCHY_PICTURE,34, 30,22,3,2, false, "Jenkins' House"},
    {PATCHY_PICTURE,44, 8,46,1,1, false, "Coconut Tree"},
    {GARDEN,0, 9,45,1,1, false, "Garden"},
    {APPLE_TREE,0, 10,44,1,1, false, "Apple Tree"},
    {JUICE_BAR,0, 18,34,3,3, false, "Juice Bar"},
    {POLICE_STATION,0, 23,29,3,3, false, "Police Station"},
    {PATCHY_PICTURE,77, 27,27,1,1, false, "Scary Tree #3"},
    {PATCHY_PICTURE,9, 37,17,1,1, false, "Green Pine Tree"},
    {JUDY_HOME,0, 38,16,1,2, true, "Judy's House"},
    {LEMON_TREE,0, 9,46,1,1, false, "Lemon Tree"},
    {LIME_TREE,0, 10,45,1,1, false, "Lime Tree"},
    {GYM,0, 13,40,3,3, false, "Gym"},
    {PATCHY_PICTURE,65, 29,25,2,2, false, "Clock Tower"},
    {PATCHY_PICTURE,23, 39,16,1,1, false, "Trash Can"},
    {PATCHY_PICTURE,32, 27,28,2,2, false, "Fortune Teller's Tent~0.6"},
    {PATCHY_PICTURE,54, 29,27,1,1, false, "Skull On Pole"},
    {PATCHY_PICTURE,67, 31,25,1,1, false, "Wormy"},
    {PATCHY_PICTURE,19, 32,24,1,1, false, "Red BBQ Grill"},
    {PINEAPPLE,0, 35,20,2,2, false, "Pineapple House"},
    {PATCHY_PICTURE,20, 11,46,1,1, false, "Tiki Torch"},
    {PATCHY_PICTURE,84, 29,28,1,1, false, "Fortune Teller's Table~0.6"},
    {PATCHY_PICTURE,68, 30,27,1,1, true, "RIP"},
    {PATCHY_PICTURE,66, 31,26,1,1, false, "Ambitions"},
    {PATCHY_PICTURE,10, 37,20,1,1, false, "Mailbox"},
    {BAKERY,0, 23,33,3,3, false, "Bakery"},
    {PATCHY_PICTURE,48, 26,32,1,1, false, "Cannon"},
    {PATCHY_PICTURE,79, 28,30,1,1, false, "Slimed Picnic Table~0.6"},
    {LANTERN,0, 31,27,1,1, true, "Lantern"},
    {PATCHY_PICTURE,148, 12,44,4,3, false, "Swimming Pool"},
    {TREEDOME,0, 17,37,6,5, false, "Treedome"},
    {PATCHY_PICTURE,83, 28,31,1,1, false, "Witch's Cauldron"},
    {PINK_CORAL,0, 33,26,1,1, false, "Hole-y Funnel Coral"},
    {MOAI,0, 35,23,2,2, false, "Easter Island Moai"},
    {PATCHY_PICTURE,51, 37,22,1,1, false, "Life Preserver"},
    {PATCHY_PICTURE,4, 30,30,1,1, false, "Black Grill"},
    {PATCHY_PICTURE,80, 32,28,1,1, true, "Wagon Wheel"},
    {BEACH_UMBRELLA,0, 35,25,1,1, false, "Beach Umbrella"},
    {MAILBOX,0, 37,23,1,1, false, "Mailbox"},
    {SIGN,0, 39,21,1,1, false, "Bikini Bottom Sign"},
    {PATCHY_PICTURE,46, 16,45,1,1, false, "Anchor"},
    {PATCHY_PICTURE,141, 23,36,3,3, false, "Karate Dojo"},
    {PATCHY_PICTURE,37, 28,32,2,2, false, "Haunted Fish House~0.6"},
    {PATCHY_PICTURE,50, 31,30,1,1, false, "Pirate Flag"},
    {PATCHY_PICTURE,62, 33,28,1,1, false, "Treasure Map"},
    {PATCHY_PICTURE,26, 36,25,1,1, false, "Beach Chair"},
    {TIKI_TORCH,0, 16,46,1,1, false, "Tiki Torch Pair"},
    {PATCHY_PICTURE,5, 17,45,1,1, false, "Blue Grill"},
    {PATCHY_PICTURE,81, 32,29,3,1, true, "Sunken Ship"},
    {ROCK_HOME,0, 35,26,2,2, false, "Patrick's Rock"},
    {PATCHY_PICTURE,11, 37,25,1,1, false, "Mailbox"},
    {PERFUME_SHOP,0, 28,34,2,2, false, "Perfume Shop"},
    {PATCHY_PICTURE,91, 35,28,2,1, true, "Patrick's Santa Trap"},
    {PATCHY_PICTURE,12, 20,44,1,1, false, "Postal Mailbox"},
    {PATCHY_PICTURE,61, 34,30,1,1, false, "Treasure Barrel"},
    {PATCHY_PICTURE,90, 24,40,2,1, false, "Magic Analyzer"},
    {PATCHY_PICTURE,1, 19,45,2,2, false, "Salty Spitoon"},
    {PATCHY_PICTURE,16, 31,34,1,1, true, "Purple Bench"},
    {PATCHY_PICTURE,35, 32,31,3,3, false, "Slasher's House"},
    {PATCHY_PICTURE,6, 22,44,1,1, false, "Full Dumpster"},
    {CINEMA,0, 28,37,3,2, false, "The Reef"},
    {PATCHY_PICTURE,27, 22,45,1,1, false, "Empty Dumpster"},
    {KRUSTY_KRAB,0, 23,41,3,5, false, "Krusty Krab"},
    {PATCHY_PICTURE,60, 31,36,1,1, false, "Rubber Duck"},
    {PATCHY_PICTURE,53, 32,36,1,1, false, "Ship Wheel"},
    {HAMMOCK,0, 36,32,1,2, false, "Hammock"},
    {MUSEUM,0, 27,39,5,4, false, "Fry Cook Museum"},
    {BENCH,0, 27,43,1,1, true, "Brown Bench"},
    {PATCHY_PICTURE,13, 34,36,1,1, false, "Newspaper Machine"},
    {PATCHY_PICTURE,137, 32,38,1,2, false, "Singing Clams"},
    {PATCHY_PICTURE,136, 28,43,1,1, false, "Picnic Basket"},
    {OLIVE_CORAL,0, 33,38,1,1, false, "Medium Coral Tree"},
    {SPONGEBUCK,0, 38,32,3,2, false, "SpongeBuck"},
    {PATCHY_PICTURE,24, 38,34,1,1, false, "Orange Bench"},
    {PATCHY_PICTURE,58, 39,33,1,1, false, "Pirate Telescope"},
    {PATCHY_PICTURE,22, 30,43,1,1, false, "Trash Can"},
    {PATCHY_PICTURE,30, 36,35,3,3, false, "Treasure Ship"},
    {PATCHY_PICTURE,3, 28,45,2,2, false, "Lenny's House"},
    {PATCHY_PICTURE,47, 36,38,1,1, false, "Ship In Bottle"},
    {KELP_ROCK,0, 30,45,1,1, false, "Kelp Rock"},
    {BLUE_SPIRE,0, 32,43,1,1, false, "Blue Coral"},
    {PATCHY_PICTURE,52, 37,38,2,1, false, "Rowboat"},
    {PATCHY_PICTURE,59, 39,37,1,1, false, "Compass"},
    {PATCHY_PICTURE,56, 34,42,1,2, false, "Billboard"},
    {HOSPITAL,0, 37,39,2,3, false, "Hospital"},
    {JAIL,0, 36,42,4,4, false, "Jail"},
    {PATCHY_PICTURE,15, 40,42,1,1, true, "Payphone"},
    {CORAL,0, 40,47,1,1, false, "Funnel Coral"},
};

static const PatchyWalker walkers[] = {
    {KRABS, {26,43}},
    {SPONGEBOB, {37,21}},
    {DAVE, {36,15}},
    {BILL, {34,17}},
    {JUDY, {37,16}},
    {OFFICER_TALL, {30,34}},
    {PATRICK, {37,27}},
    {SQUIDWARD, {37,24}},
    {PEARL, {10,32}},
    {SANDY, {19,42}},
    {SQUILLIAM, {8,32}},
    {NEPTUNE, {31,43}},
    {GENE, {30,36}},
    {FRANK, {12,34}},
    {MARTHA, {15,39}},
    {PUFF, {12,35}},
    {TOMMY, {35,17}},
    {LARRY, {12,41}},
    {MAN_RAY, {35,43}},
    {HARRY, {12,36}},
};

static const Cell chests[] = {
    {6,47},
    {15,47},
    {24,47},
    {32,44},
    {36,47},
    {37,26},
    {39,38},
    {40,21},
    {41,12},
    {41,30},
    {41,42},
    {41,47},
};

static const PatchyLine invitation[] = {
    {"Patchy the Pirate",PATCHY_EXCITED,"Ahoy! Patchy the Pirate here, president of the SpongeBob SquarePants Fan Club! I'm calling ye direct from Club Headquarters--"},
    {"Potty the Parrot",POTTY_EXCITED,"In his mom's basement, SQUAWK!"},
    {"Patchy the Pirate",PATCHY_EXCITED,"Yer name may be Potty the Parrot, but I say you're a mangy multicolored chicken!"},
    {"Potty the Parrot",POTTY_EXCITED,"A bird of my tongue's better than a beast of yours! SQUAWK! Shakespeare wins! Beaten by the Bard! Beaten by the Bard!"},
    {"Patchy the Pirate",PATCHY_EXCITED,"Uh...anyhoo, I want to show you something..."},
    {"Patchy the Pirate",PATCHY_EXCITED,"Come visit MY version of Bikini Bottom and see what yer Bikini Bottom can look like if ye keep playing and don't stop believin'!"},
};

static const PatchyLine arrival[] = {
    {"Patchy the Pirate",PATCHY_EXCITED,"AAAAAH! What are you doing here?!"},
    {"Potty the Parrot",POTTY_EXCITED,"SQUAWK! You bragged so much about your Bikini Bottom, they invited everyone to come see it!"},
    {"Patchy the Pirate",PATCHY_EXCITED,"Tis true, Potty! Ye should expect no less from the president of the SpongeBob SquarePants Fan Club!"},
    {"Potty the Parrot",POTTY_EXCITED,"They can do better! SQUAWK!"},
    {"Patchy the Pirate",PATCHY_EXCITED,"I think yer right, Potty. If they have the right stuff and keep at it, they can do much better than old Patchy the Pirate!"},
    {"Potty the Parrot",POTTY_BORED,"ANYONE could do better!"},
    {"Patchy the Pirate",PATCHY_EXCITED,"When yer done, click the Home button. Remember, come back and look for more buried treasure later!"},
};

static const PatchyLine homecoming[] = {
    {"Patchy the Pirate",PATCHY_EXCITED,"You can come back and visit old Patchy every day... ...and dig up more treasure!"},
};

#define COUNT(a) ((int)(sizeof (a)/sizeof *(a)))
const PatchyTown patchy_town = {
    .width = 42, .height = 48, .ground = ground,
    .pictures = pictures, .picture_count = COUNT(pictures),
    .things = things, .thing_count = COUNT(things),
    .walkers = walkers, .walker_count = COUNT(walkers),
    .chests = chests, .chest_count = COUNT(chests),
    .title = "Patchy's Bikini Bottom!",
    .loading = "LOADING",
    .enter = "PATCHY'S BIKINI BOTTOM",
    .leave = "YOUR BIKINI BOTTOM",
    .invitation = invitation, .invitation_count = COUNT(invitation),
    .arrival = arrival, .arrival_count = COUNT(arrival),
    .homecoming = homecoming, .homecoming_count = COUNT(homecoming),
};
