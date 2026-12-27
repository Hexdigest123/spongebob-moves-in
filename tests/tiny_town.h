/* The tests' own town to visit, instead of the one the game ships (HEX-280).
 * Include it in one file per test: the linker prefers this patchy_town to the
 * library's. TINY_TOWN_WORDLESS leaves out the title and all lines. */
#ifndef TINY_TOWN_H
#define TINY_TOWN_H

#include "catalog.h"
#include "core/patchy_town.h"
#include "core/rides.h"

static const char *const tiny_ground[] = {
    "  ..........~~",
    "  ..........~~",
    "==########..~~",
    "==#..#...#..  ",
    "==#..#...#..  ",
    "==#..#...#..  ",
    "==########..  ",
    "==...#......  ",
    "==...#......  ",
    "==...#......  ",
    "  ..........  ",
    "  ..........  "
};

static const PatchyPicture tiny_pictures[] = {{2,2,64,96, 60,.9f,.4f, .1f}};

enum { TINY_WHEEL, TINY_HOUSE, TINY_SHOP, TINY_BENCH, TINY_STATUE, TINY_MAILBOX, TINY_THINGS };
static const PatchyThing tiny_things[TINY_THINGS] = {
    [TINY_WHEEL] = {PATCHY_RIDE,FERRIS_WHEEL, 0,3,2,3, false, "Tiny Wheel"},
    [TINY_HOUSE] = {PINEAPPLE,0, 3,3,2,2, false, "Tiny House"},
    [TINY_SHOP] = {BAKERY,0, 6,3,3,2, true, "Tiny Shop"},             // 3 by 3 in the catalog
    [TINY_BENCH] = {BENCH,0, 7,6,1,1, true, "Tiny Bench"},            // In the middle of the street
    [TINY_STATUE] = {PATCHY_PICTURE,0, 10,8,2,1, false, "Tiny Statue"},
    [TINY_MAILBOX] = {MAILBOX,0, 11,8,1,1, false, "Tiny Mailbox"}     // On the statue's lot
};

static const PatchyWalker tiny_walkers[] = {{SPONGEBOB,{2,2}}, {SQUIDWARD,{5,9}}, {KRABS,{9,6}}};

static const Cell tiny_chests[] = {
    {2,0}, {6,0}, {11,1}, {10,3}, {11,5}, {3,8}, {4,10}, {7,8}, {8,11}, {11,11}
};

#ifndef TINY_TOWN_WORDLESS
static const PatchyLine tiny_invitation[] = {
    {"Ann",0,"This is the first line."}, {"Ben",1,"This is the second one."}, {"Ann",0,"And this is the last."}
};
static const PatchyLine tiny_arrival[] = {{"Ben",1,"Here we are."}, {"Ann",0,"Look around."}};
static const PatchyLine tiny_homecoming[] = {{"Ann",0,"Home again."}, {"Ben",1,"This is for you."}};
#endif

#define TINY_COUNT(a) ((int)(sizeof (a)/sizeof *(a)))
const PatchyTown patchy_town = {
    .width = 14, .height = TINY_COUNT(tiny_ground), .ground = tiny_ground,
    .pictures = tiny_pictures, .picture_count = TINY_COUNT(tiny_pictures),
    .things = tiny_things, .thing_count = TINY_THINGS,
    .walkers = tiny_walkers, .walker_count = TINY_COUNT(tiny_walkers),
    .chests = tiny_chests, .chest_count = TINY_COUNT(tiny_chests),
#ifndef TINY_TOWN_WORDLESS
    .title = "Tiny Town", .enter = "Off to Tiny Town", .leave = "Home from Tiny Town",
    .invitation = tiny_invitation, .invitation_count = TINY_COUNT(tiny_invitation),
    .arrival = tiny_arrival, .arrival_count = TINY_COUNT(tiny_arrival),
    .homecoming = tiny_homecoming, .homecoming_count = TINY_COUNT(tiny_homecoming)
#endif
};

#endif
