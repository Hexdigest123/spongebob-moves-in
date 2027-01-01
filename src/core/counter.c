#include "core/city_internal.h"
#include "core/level.h"

#include <limits.h>
#include <stdio.h>

// The first two locations were added in stages. BBCB and BBCC store
// fixed prefixes of this order. Only originals need a Story lot.
static const struct {
    Station station;
    int number, lot;
} legacy[COUNTER_GRILL_3] = {
    [COUNTER_GRILL]   = {GRILL,1,-1},
    [COUNTER_GRILL_2] = {GRILL,2,-1},
    [COUNTER_SHAKE]   = {SHAKE_BAR,1,KELPSHAKE_LOT},
    [COUNTER_SHAKE_2] = {SHAKE_BAR,2,-1},
    [COUNTER_JUICE]   = {JUICER,1,JUICE_LOT},
    [COUNTER_ICE]     = {FREEZER,1,ICE_CREAM_LOT},
    [COUNTER_BAKERY]  = {OVEN,1,BAKERY_LOT},
    [COUNTER_BAKERY_2]= {OVEN,2,-1},
    [COUNTER_JUICE_2] = {JUICER,2,-1},
    [COUNTER_ICE_2]   = {FREEZER,2,-1}
};

// From BBCJ onward each location number repeats the third counter block.
static const Station block[] = {
    [COUNTER_GRILL_3-COUNTER_GRILL_3] = GRILL,
    [COUNTER_SHAKE_3-COUNTER_GRILL_3] = SHAKE_BAR,
    [COUNTER_BAKERY_3-COUNTER_GRILL_3] = OVEN,
    [COUNTER_JUICE_3-COUNTER_GRILL_3] = JUICER,
    [COUNTER_ICE_3-COUNTER_GRILL_3] = FREEZER
};
enum { STRIDE = sizeof block/sizeof *block };
_Static_assert(COUNTER_GRILL_3 == 2*STRIDE+1 && COUNTER_SHOPS == STRIDE*BRANCH_LIMIT,
               "Five counters per location number");
_Static_assert(COUNTER_GRILL_3+2*STRIDE == 21 && COUNTER_ICE_3+2*STRIDE == 25 &&
               COUNTER_GRILL_3+3*STRIDE == 26 && COUNTER_ICE_3+3*STRIDE == 30 &&
               COUNTER_GRILL_3+4*STRIDE == 31 && COUNTER_ICE_3+4*STRIDE == 35 &&
               COUNTER_GRILL_3+5*STRIDE == 36 && COUNTER_ICE_3+5*STRIDE == 40 &&
               COUNTER_GRILL_3+6*STRIDE == 41 && COUNTER_ICE_3+6*STRIDE == 45 &&
               COUNTER_GRILL_3+7*STRIDE == 46 && COUNTER_ICE_3+7*STRIDE == 50 &&
               COUNTER_GRILL_3+8*STRIDE == 51 && COUNTER_ICE_3+8*STRIDE == 55 &&
               COUNTER_GRILL_3+9*STRIDE == 56 && COUNTER_ICE_3+9*STRIDE == 60,
               "Preserve the five-counter blocks through BBCe");

int counter_index(Station station, int number)
{
    if (number < 1 || number > BRANCH_LIMIT) return 0;
    if (number <= 2) {
        for (int i = 1; i < COUNTER_GRILL_3; ++i)
            if (legacy[i].station == station && legacy[i].number == number) return i;
    } else {
        for (int i = 0; i < STRIDE; ++i)
            if (block[i] == station) return COUNTER_GRILL_3+(number-3)*STRIDE+i;
    }
    return 0;
}

Station counter_station(int index)
{
    if (index < 1 || index > COUNTER_SHOPS) return STATION_COUNT;
    if (index < COUNTER_GRILL_3) return legacy[index].station;
    return block[(index-COUNTER_GRILL_3)%STRIDE];
}

int counter_number(int index)
{
    if (index < 1 || index > COUNTER_SHOPS) return 0;
    if (index < COUNTER_GRILL_3) return legacy[index].number;
    return 3+(index-COUNTER_GRILL_3)/STRIDE;
}

const char *counter_name(int index)
{
    int number = counter_number(index);
    if (!number) return "";
    // Keep names stable when several addresses are displayed together.
    static _Thread_local char names[COUNTER_SHOPS][32];
    char *name = names[index-1];
    if (!*name) snprintf(name,sizeof names[0],"%s %d",chain_name(counter_station(index)),number);
    return name;
}

const char *counter_title(const City *city, int index)
{
    if (counter_number(index) != 1) return counter_name(index);
    Station station = counter_station(index);
    for (size_t i = 0; i < city_branch_count(city); ++i)
        if (city->branches[i].station == station) return counter_name(index);
    return chain_name(station);
}

static bool serving(const City *city, const CityBranch *b)
{
    return b && !b->construction && !b->opening && chain_open(city->story,b->station);
}

bool counter_open(const City *city)
{
    // A later location can finish while the second is still a site or awaiting its banner.
    for (size_t i = 0; i < city_branch_count(city); ++i) {
        const CityBranch *b = city->branches+i;
        if ((b->station == GRILL || b->station == SHAKE_BAR) && serving(city,b))
            return day_housing_status(city->story) == HOUSING_READY;
    }
    return false;
}

bool counter_food(const FirstDay *day, int food)
{
    return day && (unsigned)food < FOOD_COUNT && counter_index(recipes[food].station,1) &&
           wish_food(food) && day_recipe(day,food) && (food != KELP_SHAKE || day->kelp_furry == 1);
}

bool counter_accepts(const FirstDay *day, int index, int food)
{
    return counter_food(day,food) && counter_station(index) == recipes[food].station;
}

CityId counter_location(const City *city, int index)
{
    int number = counter_number(index);
    Station station = counter_station(index);
    if (!number || !counter_open(city) || (station == SHAKE_BAR && city->story->kelp_furry != 1))
        return 0;
    if (number > 1) {
        const CityBranch *b = city_numbered(city,station,number);
        return serving(city,b) ? b->id : 0;
    }
    if (!chain_open(city->story,station)) return 0;
    Cell at = station == GRILL ? city->story->opening[0] : city->story->lots[legacy[index].lot];
    return city_at(city,at);
}

bool counter_claims(const CounterPortion *p, const CityHome *h)
{
    return h && p->fish == h->fish && p->food == h->wish.food && p->offer == h->wish.offer &&
           civilian_hungry(h) && h->wish.served < INT_MAX;
}

int counter_assigned(const City *city, CityId fish)
{
    const CityHome *h = fish ? city_address(city,fish) : NULL;
    if (!h || h->fish != fish || !civilian_hungry(h)) return 0;
    // Only the chain that sells the wish can hold a claim for it.
    Station station = recipes[h->wish.food].station;
    for (int n = 1, index; (index = counter_index(station,n)) != 0; ++n)
        for (int j = 0; j < COUNTER_SIZE; ++j)
            if (counter_claims(&city->counters[index-1][j],h)) return index;
    return 0;
}

static int portions(const City *city, int index, int food, bool claimed)
{
    if (!city || index < 1 || index > COUNTER_SHOPS) return 0;
    int total = 0;
    for (int j = 0; j < COUNTER_SIZE; ++j) {
        CounterPortion p = city->counters[index-1][j];
        if (p.food && (food == -1 || food == p.food) && (!claimed || p.fish)) ++total;
    }
    return total;
}

int counter_count(const City *city, int index, int food)
{
    return portions(city,index,food,false);
}

int counter_claimed(const City *city, int index, int food)
{
    return portions(city,index,food,true);
}

int counter_held(const City *city, int food)
{
    int held = 0;
    if (!city || (food != -1 && (unsigned)food >= FOOD_COUNT)) return 0;
    if (food == -1) {
        for (int index = 1; index <= COUNTER_SHOPS; ++index) held += counter_count(city,index,-1);
        return held;
    }
    for (int n = 1, index; (index = counter_index(recipes[food].station,n)) != 0; ++n)
        held += counter_count(city,index,food);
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
    if (!city || !city->story || (unsigned)city->counter_retry > SIM_HZ) return false;
    int held[FOOD_COUNT] = {0};
    const FirstDay *day = city->story;
    for (int i = 0; i < COUNTER_SHOPS; ++i) {
        const CounterPortion *shelf = city->counters[i];
        if (counter_count(city,i+1,-1) && !counter_location(city,i+1)) return false;
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            CounterPortion p = shelf[j];
            if (!p.food) {
                if (p.fish || p.offer) return false;
                continue;
            }
            if (!counter_accepts(day,i+1,p.food)) return false;
            ++held[p.food];
            if (!p.fish) {
                if (p.offer) return false;
                continue;
            }
            // One portion per diner: the first claim in ID order has to be this one.
            if (counter_assigned(city,p.fish) != i+1) return false;
            for (int k = 0; k < j; ++k)
                if (shelf[k].fish == p.fish) return false;
        }
    }
    for (int food = 0; food < FOOD_COUNT; ++food)
        if (held[food] && (day->kitchen.stock[food] < 0 ||
                           day->kitchen.stock[food] > city_stock_limit(city,day,food)-held[food])) return false;
    return true;
}

bool counter_change(City *city, int index, int food, int delta)
{
    if (!city || !city->attached || !delta || delta < -COUNTER_SIZE || delta > COUNTER_SIZE ||
        !counter_location(city,index) || !counter_accepts(city->story,index,food) || !counters_valid(city))
        return false;
    FirstDay *day = city->story;
    int *pantry = &day->kitchen.stock[food];
    CounterPortion *shelf = city->counters[index-1];
    if (delta > 0) {
        if (delta > COUNTER_SIZE-counter_count(city,index,-1) || delta > counter_available(city,food) ||
            *pantry > city_stock_limit(city,day,food)-counter_held(city,food)) return false;
        int left = delta;
        for (int i = 0; i < COUNTER_SIZE && left; ++i)
            if (!shelf[i].food) {
                shelf[i].food = food;
                --left;
            }
    } else {
        if (-delta > counter_count(city,index,food) || *pantry > INT_MAX+delta) return false;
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
    city->counter_resume = false;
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
            city->counter_resume = false;
        }
}
