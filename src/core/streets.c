#include "core/streets.h"

#include <limits.h>

typedef struct { int x, y, right, bottom, facing; } Bounds; // facing is that of the door.

static bool bounds(Object house, int facing, Bounds *out)
{
    if (house.kind < 0 || house.kind >= MAX_KINDS || !town_inside((Cell){house.x, house.y}))
        return false;
    Footprint f = oriented(footprints[house.kind], facing);
    if (f.w <= 0 || f.h <= 0 || f.w > TOWN_SIZE - house.x || f.h > TOWN_SIZE - house.y)
        return false;
    *out = (Bounds){house.x, house.y, house.x + f.w - 1, house.y + f.h - 1,
                    door_facing(house.kind, facing)};
    return true;
}

// Squared distance to the closest cell of the footprint.
static int distance2(Cell c, Bounds house)
{
    int dx = c.x < house.x ? house.x - c.x : c.x > house.right ? c.x - house.right : 0;
    int dy = c.y < house.y ? house.y - c.y : c.y > house.bottom ? c.y - house.bottom : 0;
    return dx * dx + dy * dy;
}

bool street_at_door(Cell c, Object house)
{
    return street_at_door_facing(c, house, 0);
}

bool street_at_door_facing(Cell c, Object house, int facing)
{
    Bounds target;
    return town_inside(c) && bounds(house, facing, &target) && distance2(c, target) == 1;
}

static bool entrance_side(Cell c, Bounds house)
{
    if (house.facing == 2) return c.x < house.x;
    if (house.facing == 3) return c.y < house.y;
    return true;
}

bool street_at_entrance(Cell c, Object house, int facing)
{
    Bounds target;
    return town_inside(c) && bounds(house, facing, &target) &&
           distance2(c, target) == 1 && entrance_side(c, target);
}

static bool walkable(const FirstDay *day, const Town *town, Cell c, Bounds house)
{
    return day_owned(day, c) && distance2(c, house) != 0 && town_at(town, footprints, c) < 0;
}

enum { CELLS = TOWN_SIZE * TOWN_SIZE };

static Cell cell(int index)
{
    return (Cell){index % TOWN_SIZE, index / TOWN_SIZE};
}

// Dial's Dijkstra: with unit costs only distances d and d+1 can be pending.
// Each first relaxation is final, so each cell needs just one bucket link.
static int search(const FirstDay *day, const Town *town, Cell start, Bounds house,
                  bool roads_only, Cell *out)
{
    static const Cell steps[] = {{-1,0}, {0,1}, {1,0}, {0,-1}};
    int dist[CELLS], prev[CELLS], next[CELLS];
    for (int i = 0; i < CELLS; ++i) dist[i] = INT_MAX;
    int first = start.y * TOWN_SIZE + start.x;
    int bucket[2] = {first, -1};
    dist[first] = 0;
    next[first] = -1;
    Bounds edge = house;
    if (house.facing == 2) edge.right = edge.x;
    if (house.facing == 3) edge.bottom = edge.y;
    int goal = -1, best = INT_MAX, fallback = -1;
    bool found_end = false;
    for (int d = 0; bucket[d % 2] >= 0; ++d) {
        for (int i = bucket[d % 2]; i >= 0; i = next[i]) {
            Cell c = cell(i);
            int gap = distance2(c, house);
            bool entrance = gap == 1 && entrance_side(c, house);
            if (roads_only ? entrance : town->paths[c.y][c.x]) {
                goal = i;
                goto trace;
            }
            // Remember the shortest sand route to a door, but let any
            // reachable street take priority, even if it is farther away.
            if (!roads_only && entrance && goal < 0) goal = i;
            if (gap == 1 && fallback < 0) fallback = i;
            int degree = 0;
            for (int k = 0; k < 4; ++k) {
                Cell n = {c.x + steps[k].x, c.y + steps[k].y};
                if (!town_inside(n) || (roads_only && !town->paths[n.y][n.x])) continue;
                if (!walkable(day, town, n, house)) continue;
                ++degree;
                int j = n.y * TOWN_SIZE + n.x;
                if (d + 1 >= dist[j]) continue;
                dist[j] = d + 1;
                prev[j] = i;
                int b = (d + 1) % 2;
                next[j] = bucket[b];
                bucket[b] = j;
            }
            // Endpoints outrank interior cells. Equal gaps keep the first
            // settled point, which already has the shortest walking distance.
            bool end = degree <= 1;
            if (house.facing & 2) gap = distance2(c, edge);
            if (roads_only && ((end && !found_end) || (end == found_end && gap < best))) {
                found_end = end;
                best = gap;
                goal = i;
            }
        }
        bucket[d % 2] = -1;
    }
    // At the town edge or behind a blocked entrance, transfer from the
    // nearest accessible neighbor rather than trapping the visitor.
    if (fallback >= 0 && (roads_only || goal < 0)) goal = fallback;

trace:
    if (goal < 0) return 0;
    for (int i = goal; i != first; i = prev[i]) out[dist[i] - 1] = cell(i);
    return dist[goal];
}

int street_route(const FirstDay *day, const Town *town, Cell start, Object house, Cell *out)
{
    if (!day || !town || !out || town->count < 0 || town->count > MAX_OBJECTS) return -1;
    int i = town_at(town, footprints, (Cell){house.x, house.y});
    int facing = i >= 0 && town->objects[i].kind == house.kind &&
                 town->objects[i].x == house.x && town->objects[i].y == house.y ?
                 town->flipped[i] : 0;
    Bounds target;
    if (!bounds(house, facing, &target) || !walkable(day, town, start, target)) return -1;
    if (distance2(start, target) == 1 && entrance_side(start, target)) return 0;
    int approach = 0;
    if (!town->paths[start.y][start.x]) {
        approach = search(day, town, start, target, false, out);
        if (!approach) return 0;
        start = out[approach - 1];
        if (!town->paths[start.y][start.x]) return approach;
    }
    return approach + search(day, town, start, target, true, out + approach);
}
