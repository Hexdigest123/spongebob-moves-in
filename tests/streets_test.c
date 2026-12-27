#include "core/streets.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void check_route(const FirstDay *day, const Town *town, Cell start, Object house,
                        int expected, Cell finish)
{
    Cell hops[TOWN_SIZE * TOWN_SIZE];
    int count = street_route(day, town, start, house, hops);
    CHECK(count == expected);
    Cell c = start;
    for (int i = 0; i < count; ++i) {
        Cell n = hops[i];
        CHECK(day_owned(day, n));
        CHECK(town_at(town, footprints, n) == -1);
        CHECK(abs(n.x - c.x) + abs(n.y - c.y) == 1);
        CHECK(!town->paths[c.y][c.x] || town->paths[n.y][n.x]);
        c = n;
    }
    CHECK(c.x == finish.x && c.y == finish.y);
}

static void check_loop(const FirstDay *day)
{
    Town town = {0};
    for (int x = 11; x <= 19; ++x) town.paths[12][x] = town.paths[18][x] = true;
    for (int y = 12; y <= 18; ++y) town.paths[y][11] = town.paths[y][19] = true;
    Cell start = {11,13};
    Object house = {PINEAPPLE,20,15};
    CHECK(town_place(&town, footprints, house, -1));
    // Two doors on the loop; the northern branch is shorter.
    check_route(day, &town, start, house, 12, (Cell){19,15});
    check_route(day, &town, (Cell){19,16}, house, 0, (Cell){19,16});
    house.x++;
    CHECK(town_place(&town, footprints, house, 0));
    check_route(day, &town, start, house, 12, (Cell){19,15});
    // A real end takes priority over a much closer point on the loop.
    town.paths[15][10] = true;
    check_route(day, &town, start, house, 3, (Cell){10,15});
}

static void check_ends(const FirstDay *day)
{
    Town town = {0};
    Object house = {DAVE_HOME,15,16};
    CHECK(town_place(&town, footprints, house, -1));
    for (int x = 11; x <= 20; ++x) town.paths[12][x] = true;
    town.paths[15][15] = true; // disconnected door
    check_route(day, &town, (Cell){17,12}, house, 3, (Cell){20,12});
    check_route(day, &town, (Cell){13,12}, house, 2, (Cell){11,12});
    town.paths[12][20] = false;
    check_route(day, &town, (Cell){13,12}, house, 6, (Cell){19,12});
    // A blocked street tile breaks connectivity, even if still marked paved.
    town.objects[town.count++] = (Object){GARDEN,16,12};
    check_route(day, &town, (Cell){13,12}, house, 2, (Cell){15,12});
    town.paths[13][16] = true;
    check_route(day, &town, (Cell){16,13}, house, 0, (Cell){16,13});
}

static void check_approach(const FirstDay *day)
{
    Town town = {0};
    Object house = {DAVE_HOME,21,14};
    Cell start = {11,14};
    CHECK(town_place(&town, footprints, house, -1));
    CHECK(town_place(&town, footprints, (Object){GARDEN,12,14}, -1));
    CHECK(town_place(&town, footprints, (Object){GARDEN,21,13}, -1));
    CHECK(town_place(&town, footprints, (Object){GARDEN,21,15}, -1));
    check_route(day, &town, start, house, 11, (Cell){20,14});
    town.paths[14][8] = true; // unowned
    check_route(day, &town, start, house, 11, (Cell){20,14});
    town.paths[24][11] = true; // a road farther than a nearby door still wins
    check_route(day, &town, (Cell){18,14}, house, 17, (Cell){11,24});
    town.paths[24][11] = false;
    for (int x = 14; x <= 20; ++x) town.paths[14][x] = true;
    check_route(day, &town, start, house, 11, (Cell){20,14});
    // A nearer isolated street must stop the approach.
    town.paths[12][11] = true;
    check_route(day, &town, start, house, 2, (Cell){11,12});
    check_route(day, &town, (Cell){22,15}, house, 0, (Cell){22,15});
    CHECK(town_place(&town, footprints, (Object){GARDEN,11,13}, -1));
    CHECK(town_place(&town, footprints, (Object){GARDEN,11,15}, -1));
    CHECK(town_place(&town, footprints, (Object){GARDEN,10,14}, -1));
    check_route(day, &town, start, house, 0, start);
}

static void check_rear(const FirstDay *day, int facing)
{
    Town town = {0};
    Object house = {DAVE_HOME,15,16};
    CHECK(town_place_facing(&town, footprints, house, -1, facing));
    Cell start = facing == 2 ? (Cell){15,15} : (Cell){14,16};
    Cell door = facing == 2 ? (Cell){14,16} : (Cell){15,15};
    CHECK(!street_at_entrance(start, house, facing));
    CHECK(street_at_entrance(door, house, facing));
    // Walk around the corner even though the start already touches the house.
    check_route(day, &town, start, house, 2, door);
    town.paths[start.y][start.x] = town.paths[15][14] = town.paths[door.y][door.x] = true;
    check_route(day, &town, start, house, 2, door);
    // A blocked threshold still allows transfer from the other side.
    town.paths[door.y][door.x] = false;
    CHECK(town_place(&town, footprints, (Object){GARDEN,door.x,door.y}, -1));
    check_route(day, &town, start, house, 0, start);
}

// The porch of the Haunted House is on its left wall. Turned round, it opens
// toward the edge where other backs have no door.
static void check_left_door(const FirstDay *day)
{
    const Object house = {HAUNTED_HOUSE,15,16};
    for (int facing = 0; facing < 4; ++facing) {
        Town town = {0};
        CHECK(town_place_facing(&town, footprints, house, -1, facing));
        const Cell left = {14,16}, above = {15,15};
        CHECK(street_at_entrance(left, house, facing) == (facing != 2));
        CHECK(street_at_entrance(above, house, facing) == (facing != 3));
        if (facing == 2) check_route(day, &town, left, house, 2, above);
        if (facing == 3) check_route(day, &town, above, house, 2, left);
    }
}

static void check_flipped(const FirstDay *day)
{
    Town town = {0};
    Object house = {DAVE_HOME,15,16};
    Cell start = {19,17};
    for (int x = 16; x <= 20; ++x) town.paths[17][x] = true;
    // Unplaced targets use the original 2x1 footprint.
    check_route(day, &town, start, house, 3, (Cell){16,17});
    CHECK(town_place_facing(&town, footprints, house, -1, true));
    CHECK(street_at_door_facing((Cell){15,18}, house, true));
    CHECK(!street_at_door_facing((Cell){17,16}, house, true));
    CHECK(!street_at_door_facing((Cell){15,17}, house, true));
    check_route(day, &town, (Cell){15,18}, house, 0, (Cell){15,18});
    // A street crossing the old right edge now reaches the new 1x2 side.
    for (int x = 16; x <= 20; ++x) town.paths[16][x] = true;
    check_route(day, &town, (Cell){20,16}, house, 4, (Cell){16,16});
    CHECK(street_at_door_facing((Cell){34,17}, (Object){DAVE_HOME,35,16}, true));
    CHECK(!street_at_door_facing((Cell){34,17}, (Object){DAVE_HOME,35,16}, false));
}

int main(void)
{
    FirstDay day;
    day_init(&day);
    Town town = {0};
    Cell hops[TOWN_SIZE * TOWN_SIZE], start = {11,11};
    Object house = {PINEAPPLE,12,12};
    CHECK(street_at_door((Cell){13,14}, house));
    CHECK(!street_at_door((Cell){13,13}, house));
    CHECK(!street_at_door(start, house));
    CHECK(street_route(&day, &town, start, house, NULL) == -1);
    CHECK(street_route(&day, &town, (Cell){8,10}, house, hops) == -1);
    CHECK(street_route(&day, &town, (Cell){12,12}, house, hops) == -1);
    CHECK(street_route(&day, &town, start, (Object){-1,12,12}, hops) == -1);
    CHECK(street_route(&day, &town, start, (Object){PINEAPPLE,35,35}, hops) == -1);
    check_loop(&day);
    check_ends(&day);
    check_approach(&day);
    check_flipped(&day);
    check_rear(&day,2);
    check_rear(&day,3);
    check_left_door(&day);
    return 0;
}
