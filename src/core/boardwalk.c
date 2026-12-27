#include "core/city_internal.h"

// Each digit N is Debris.csv DID 2300+N, one map per section from north to
// south with the shore on the left. tools/boardwalk_layout.py derives them from
// the 118 supplied positions. The middle cell of every edge stays clear and
// those four always connect, like the crossings on generated sand.
static const char layout[BOARDWALK_SECTIONS][DAY_EDGE][DAY_EDGE+1] = {
    {
        ".........",
        ".6..57.1.",
        "34.76..2.",
        ".67....3.",
        ".5.......",
        ".....5...",
        "3........",
        ".4.....40",
        "........."
    }, {
        ".3.......",
        "0837.615.",
        ".64..14..",
        "7........",
        ".........",
        "3....4...",
        ".2.......",
        "5.5......",
        "......90."
    }, {
        "......0..",
        ".3674.23.",
        "89.......",
        "4......0.",
        ".67......",
        "..5....5.",
        ".........",
        "34..1.15.",
        "........."
    }, {
        ".........",
        "7.759..0.",
        ".6....50.",
        "......4..",
        ".11....5.",
        "3........",
        "..34...4.",
        ".238.6...",
        "........."
    }, {
        "......0..",
        ".3674.23.",
        "89.......",
        "4......0.",
        ".67......",
        "..5....5.",
        ".........",
        "34..1.15.",
        "........."
    }, {
        "...3.....",
        ".6.18..2.",
        ".6...394.",
        "0.3...5..",
        ".7....0..",
        ".........",
        "15..7....",
        ".44....5.",
        "........."
    }
};
_Static_assert(DECK_STACK-DECK_BUCKET == 9, "One digit per supplied debris entry");

int boardwalk_debris(int section, int x, int y)
{
    char piece = layout[section-1][y][x];
    return piece == '.' ? -1 : DECK_BUCKET+piece-'0';
}

int boardwalk_section(const City *city, Cell parcel)
{
    if (!city || parcel.x != city->boardwalk || parcel.y < BOARDWALK_TOP ||
        parcel.y >= BOARDWALK_TOP+BOARDWALK_SECTIONS) return 0;
    return 1+parcel.y-BOARDWALK_TOP;
}

int boardwalk_left(const City *city, int section)
{
    if (!city || section < 1 || section > BOARDWALK_SECTIONS || !(city->sections & (1u << (section-1)))) return -1;
    int left = 0;
    for (int i = 0; i < CITY_CELLS; ++i)
        left += city_obstacle(city,(Cell){city->boardwalk*DAY_EDGE+i%DAY_EDGE,
                                          (BOARDWALK_TOP+section-1)*DAY_EDGE+i/DAY_EDGE});
    return left;
}

CityGround boardwalk_ground(const City *city, Cell parcel)
{
    int section = boardwalk_section(city,parcel);
    if (section) return city->sections & (1u << (section-1)) ? GROUND_PLANKS : GROUND_LOCKED;
    bool water = city && (parcel.x == city->boardwalk || parcel.x == city->boardwalk+1) &&
                 parcel.y >= BOARDWALK_TOP-1 && parcel.y <= BOARDWALK_TOP+BOARDWALK_SECTIONS;
    return water ? GROUND_WATER : GROUND_SAND;
}

CityGround city_ground(const City *city, Cell world)
{
    return boardwalk_ground(city,city_parcel(world));
}

Boardwalk city_boardwalk(const City *city)
{
    if (!city) return (Boardwalk){0};
    Boardwalk b = {.column=city->boardwalk,.owned=city->sections};
    for (unsigned bits = b.owned; bits; bits &= bits-1) ++b.count;
    return b;
}
