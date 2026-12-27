/* A stand-in for Patchy's town: a few kinds from the catalog along three streets,
 * so that the visit can be played and tested until the real table is in. */
#include "core/patchy_town.h"

#include "catalog.h"
#include "core/rides.h"

static const char *const ground[] = {
    "====....#...........",
    "====....#...........",
    "====....#...........",
    "====....#...........",
    "====....#...........",
    "====################",
    "====....#......#....",
    "====....#......#....",
    "====....#......#....",
    "====....#......#....",
    "====....#......#....",
    "====################",
    "====....#...........",
    "====....#...........",
    "====....#...........",
    "====....#...........",
};

static const PatchyThing things[] = {
    {CIVILIAN_HOME,0, 5,2,2,2, false, "Civilian House"},
    {APPLE_TREE,0, 18,1,1,1, false, "Apple Tree"},
    {PINEAPPLE,0, 11,2,2,2, false, "Pineapple"},
    {MOAI,0, 16,2,2,2, false, "Easter Island Head"},
    {PATCHY_RIDE,FERRIS_WHEEL, 1,6,2,3, false, "Ferris Wheel"},
    {STREET_LIGHT,0, 7,4,1,1, false, "Streetlight"},
    {FLOWER_SHOP,0, 5,7,2,3, false, "Flower Shop"},
    {BENCH,0, 12,6,1,1, true, "Bench"},
    {BAKERY,0, 10,7,3,3, false, "Bakery"},
    {WISHING_WELL,0, 15,8,1,1, false, "Wishing Well"},
    {LIGHTHOUSE,0, 17,7,2,2, false, "Lighthouse"},
    {ICE_CREAM,0, 5,13,2,2, true, "Ice Cream Shop"},
    {MAILBOX,0, 9,12,1,1, false, "Mailbox"},
    {BUBBLE_STAND,0, 12,13,1,2, false, "Bubble Stand"},
    {ORANGE_TREE,0, 17,13,1,1, false, "Orange Tree"},
};

static const PatchyWalker walkers[] = {
    {KRABS, {18,11}},
    {SPONGEBOB, {9,5}},
    {PATRICK, {6,11}},
    {SQUIDWARD, {8,14}},
};

static const Cell chests[] = {
    {4,15}, {7,15}, {10,15}, {13,9}, {14,15}, {19,0}, {19,4}, {19,10}, {19,15},
};

#define COUNT(a) ((int)(sizeof (a)/sizeof *(a)))
const PatchyTown patchy_town = {
    .width = 20, .height = COUNT(ground), .ground = ground,
    .things = things, .thing_count = COUNT(things),
    .walkers = walkers, .walker_count = COUNT(walkers),
    .chests = chests, .chest_count = COUNT(chests),
    .title = "Patchy's town"
};
