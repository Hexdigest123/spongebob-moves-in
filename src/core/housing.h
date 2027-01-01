#ifndef TOWN_HOUSING_H
#define TOWN_HOUSING_H

#include "core/city.h"
#include "core/elapsed.h"

// Each address reserves its occupant at purchase. A building under
// construction contributes neither population nor rent until it opens.
enum {
    HOUSE_PRICE = 500, HOUSE_BUILD = 60*SIM_HZ, HOUSE_RENT = 30*60*SIM_HZ,
    HOUSE_COINS = 25, HOUSE_STEP = 18, HOUSE_DOOR = 15, HOUSE_VISIT = 5*SIM_HZ
};
typedef enum { HOUSE_SITE, HOUSE_STROLL, HOUSE_RETURN, HOUSE_ENTER, HOUSE_INSIDE, HOUSE_EXIT } HousePhase;
enum { CIVILIAN_MEAL_TICKS = 50, CIVILIAN_LOOKS = 53 };
// Job records outlive their timers: a finished star waiting for pickup
// reserves a clearing record, but frees its shared work slot immediately.
int city_work_slots(const City *city, const FirstDay *day);
// Pass the address of the live construction or clearing timer, not a copy.
bool city_work_queued(const City *city, const FirstDay *day, const int *timer);
bool city_begin_build(City *city, FirstDay *day, Town *town, Object object, int flipped);
typedef struct {
    uint64_t offer; // Serial within a fish's own permanent ID. Zero before the first offer.
    uint32_t random;
    int food, fallback, excluded, previous;
    int age, wait, served, eating;
    int shakes, shake_window, fur_ticks; // Lifetime shakes, then two clocks in active ticks.
} CivilianWish;
// Live routing scratch only. A paused comparison owns no City pointers and
// no servings. Rebuild it on load, just like the routes themselves.
enum { COUNTER_CHOICES = 12 };
typedef struct {
    uint8_t number;
    int8_t dx, dy;
    uint16_t hops;
} CounterPath;
typedef struct {
    uint64_t offer, failed, skipped; // Location masks: all failures, then those before this batch.
    Cell from;
    int food;
    uint8_t pending;
    bool more, started, picked;
    CounterPath paths[COUNTER_CHOICES];
} CounterSearch;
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
    CivilianWish wish;
    uint8_t look; // Permanent visual ID, reserved even while the house is a site.
    CounterSearch search;
} CityHome;

size_t city_home_count(const City *city);
size_t city_occupied_homes(const City *city);
const CityHome *city_home(const City *city, size_t index);
const CityHome *city_address(const City *city, CityId home_or_fish);
const char *city_first_name(int name);
// BBC4 and BBC5 only. Use CityHome.look for live residents.
int city_fish_look(uint32_t appearance);
// Pure preview: allows art loading to fail before a confirmed purchase.
int city_next_fish_look(const City *city);
int city_house_kind(CityId id);
int city_next_house_kind(const City *city);
// Would covering this rectangle leave a step open at every neighboring house?
// Release the moving ID's old cells. Clearing uses the city index alone (town = NULL).
bool city_keeps_house_access(const City *city, const Town *town, Cell at, Footprint size, CityId moving);
PlaceResult city_house_check(const City *city, const Town *town, Cell at, int facing, CityId moving);
CityId city_house_buy(City *city, const Town *town, Cell at, int facing);
bool city_house_move(City *city, const Town *town, CityId id, Cell at, int facing);
bool city_house_collect(City *city, CityId id, Payout *paid);
void city_houses_replan(City *city);
// Live: active time controls walking, production time controls sites and rent.
// Away: finish construction and accrue at most one payment, without walking.
bool city_houses_step(City *city, int active_ticks, bool fast);
void city_houses_away(City *city, int64_t active_ticks, bool fast);

// First entry and newly opened households get an attainable meal. The live
// clock advances fullness at production speed and offer age at walking speed.
void city_wishes_init(City *city);
bool city_wishes_step(City *city, int active_ticks, bool fast);
bool city_street_step(City *city, int active_ticks, bool fast);
bool city_wish_valid(const FirstDay *day, const CityHome *home);
bool civilian_hungry(const CityHome *home);
uint64_t city_served(const City *city);
bool city_deliver(City *city, CityId fish, uint64_t offer, int food, Payout *paid);

// All remaining servings of this scarce dish belong to current or queued Story wishes.
bool civilian_reserved(const FirstDay *day, int food);

#endif
