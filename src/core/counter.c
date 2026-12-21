#include "core/city_internal.h"
#include "core/level.h"

#include <limits.h>

bool counter_open(const City *city)
{
    const CityBranch *b = city_second(city,GRILL);
    return b && !b->construction && !b->opening && chain_open(city->story,GRILL) &&
           day_housing_status(city->story) == HOUSING_READY;
}

bool counter_food(const FirstDay *day, int food)
{
    return day && (unsigned)food < FOOD_COUNT && recipes[food].station == GRILL &&
           wish_food(food) && day_recipe(day,food);
}

CityId counter_location(const City *city, int number)
{
    if (!counter_open(city)) return 0;
    if (number == 1) return city_at(city,city->story->opening[0]);
    return number == 2 ? city_second(city,GRILL)->id : 0;
}

static bool matching(const City *city, CounterPortion p)
{
    const CityHome *h = city_address(city,p.fish);
    return h && h->fish == p.fish && civilian_hungry(h) &&
           h->wish.food == p.food && h->wish.offer == p.offer && h->wish.served < INT_MAX;
}

int counter_assigned(const City *city, CityId fish)
{
    if (!city || !fish) return 0;
    for (int i = 0; i < COUNTER_SHOPS; ++i)
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            CounterPortion p = city->counters[i][j];
            if (p.fish == fish && matching(city,p)) return i+1;
        }
    return 0;
}

static int portions(const City *city, int number, int food, bool claimed)
{
    if (!city || number < 1 || number > COUNTER_SHOPS) return 0;
    int total = 0;
    for (int j = 0; j < COUNTER_SIZE; ++j) {
        CounterPortion p = city->counters[number-1][j];
        if (p.food && (food == -1 || food == p.food) && (!claimed || p.fish)) ++total;
    }
    return total;
}

int counter_count(const City *city, int number, int food)
{
    return portions(city,number,food,false);
}

int counter_claimed(const City *city, int number, int food)
{
    return portions(city,number,food,true);
}

int counter_held(const City *city, int food)
{
    int held = 0;
    for (int n = 1; n <= COUNTER_SHOPS; ++n) held += counter_count(city,n,food);
    return held;
}

int counter_available(const City *city, int food)
{
    if (!counter_open(city) || !counter_food(city->story,food)) return 0;
    const FirstDay *day = city->story;
    int spare = day->kitchen.stock[food];
    // Include queued wishes as well as visible ones, even for common dishes.
    for (int i = 0; i < RESIDENT_COUNT && spare > 0; ++i)
        if (day_present(day,i) && day->wishes[i].food == food) --spare;
    return spare;
}

bool counters_valid(const City *city)
{
    if (!city || !city->story) return false;
    CityId diners[COUNTER_SHOPS*COUNTER_SIZE];
    int used = 0;
    const FirstDay *day = city->story;
    for (int i = 0; i < COUNTER_SHOPS; ++i) {
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            CounterPortion p = city->counters[i][j];
            if (!p.food) {
                if (p.fish || p.offer) return false;
                continue;
            }
            if (!counter_location(city,i+1) || !counter_food(day,p.food) ||
                day->kitchen.stock[p.food] < 0 ||
                day->kitchen.stock[p.food] > city_stock_limit(city,day,p.food)-counter_held(city,p.food))
                return false;
            if (!p.fish) {
                if (p.offer) return false;
                continue;
            }
            if (!matching(city,p)) return false;
            for (int k = 0; k < used; ++k)
                if (diners[k] == p.fish) return false;
            diners[used++] = p.fish;
        }
    }
    return true;
}

bool counter_change(City *city, int number, int food, int delta)
{
    if (!city || !city->attached || !delta || delta < -COUNTER_SIZE || delta > COUNTER_SIZE ||
        !counter_location(city,number) || !counter_food(city->story,food) || !counters_valid(city))
        return false;
    FirstDay *day = city->story;
    int *pantry = &day->kitchen.stock[food];
    CounterPortion *shelf = city->counters[number-1];
    if (delta > 0) {
        if (delta > COUNTER_SIZE-counter_count(city,number,-1) || delta > counter_available(city,food) ||
            *pantry > city_stock_limit(city,day,food)-counter_held(city,food)) return false;
        int left = delta;
        for (int i = 0; i < COUNTER_SIZE && left; ++i)
            if (!shelf[i].food) {
                shelf[i].food = food;
                --left;
            }
    } else {
        if (-delta > counter_count(city,number,food) || *pantry > INT_MAX+delta) return false;
        // Take unclaimed food before canceling a customer's trip.
        int left = -delta;
        for (int claimed = 0; claimed < 2; ++claimed)
            for (int i = COUNTER_SIZE-1; i >= 0 && left; --i)
                if (shelf[i].food == food && !!shelf[i].fish == claimed) {
                    shelf[i] = (CounterPortion){0};
                    --left;
                }
    }
    *pantry -= delta;
    city->counter_retry = 0;
    return true;
}

void counter_release(City *city, CityId fish)
{
    if (!city || !fish) return;
    for (int i = 0; i < COUNTER_SHOPS; ++i)
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            CounterPortion *p = &city->counters[i][j];
            if (p->fish != fish) continue;
            p->fish = p->offer = 0;
            city->counter_retry = 0;
        }
}
