#ifndef TOWN_HOUSING_H
#define TOWN_HOUSING_H

#include "core/city.h"

// Each address reserves its occupant at purchase. A building under
// construction contributes neither population nor rent until it opens.
enum {
    HOUSE_PRICE = 500, HOUSE_BUILD = 60*SIM_HZ, HOUSE_RENT = 30*60*SIM_HZ,
    HOUSE_COINS = 25, HOUSE_STEP = 18, HOUSE_DOOR = 15, HOUSE_VISIT = 5*SIM_HZ
};
typedef enum { HOUSE_SITE, HOUSE_STROLL, HOUSE_RETURN, HOUSE_ENTER, HOUSE_INSIDE, HOUSE_EXIT } HousePhase;
typedef struct {
    CityId id, fish;
    Cell at;
    int facing, construction, rent;
    uint32_t appearance, random;
    int name, favorite;
    HousePhase phase;
    Cell cell, next;
    int elapsed, rest;
    bool left;
} CityHome;

size_t city_home_count(const City *city);
size_t city_occupied_homes(const City *city);
const CityHome *city_home(const City *city, size_t index);
const CityHome *city_address(const City *city, CityId home_or_fish);
const char *city_first_name(int name);
PlaceResult city_house_check(const City *city, const Town *town, Cell at, int facing, CityId moving);
CityId city_house_buy(City *city, const Town *town, Cell at, int facing);
bool city_house_move(City *city, const Town *town, CityId id, Cell at, int facing);
bool city_house_collect(City *city, CityId id, Payout *paid);
void city_houses_replan(City *city);
// Live: active time controls walking, production time controls sites and rent.
// Away: finish construction and accrue at most one payment, without walking.
bool city_houses_step(City *city, int active_ticks, bool fast);
void city_houses_away(City *city, int64_t active_ticks, bool fast);

#endif
