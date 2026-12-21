#include "core/expansion.h"

CityProgress city_progress(const City *city)
{
    // Households are permanent. Count both goals in one pass, including
    // earlier saves whose occupied homes have yet to roll a first offer.
    CityProgress progress = {0};
    size_t count = city_home_count(city);
    for (size_t i = 0; i < count; ++i) {
        const CityHome *home = city_home(city,i);
        if (home->construction) continue;
        ++progress.homes;
        uint64_t served = home->wish.served;
        progress.meals = served > UINT64_MAX-progress.meals ? UINT64_MAX : progress.meals+served;
    }
    return progress;
}

int chain_kind(Station s)
{
    switch (s) {
    case GRILL: return KRUSTY_KRAB;
    case SHAKE_BAR: return KELPSHAKE;
    case OVEN: return BAKERY;
    case JUICER: return JUICE_BAR;
    case FRUIT: return MARKET;
    case FREEZER: return ICE_CREAM;
    case FLORIST: return FLOWER_SHOP;
    case PERFUMERY: return PERFUME_SHOP;
    default: return -1;
    }
}

const char *chain_name(Station s)
{
    int kind = chain_kind(s);
    return kind < 0 ? "" : catalog[kind].name;
}

bool chain_open(const FirstDay *day, Station s)
{
    return day && chain_kind(s) >= 0 && day_built(day,PINEAPPLE_LOT) && day_slots(day,s) > 0;
}

// Two chains can open a second location before the shared 15/100 goal.
static const CityMilestone early[] = {
    {{5,20},GRILL,2},
    {{10,50},SHAKE_BAR,2}
};

static bool reached(CityProgress progress, CityProgress goal)
{
    return progress.homes >= goal.homes && progress.meals >= goal.meals;
}

enum { HOME_OFFSET = 5, HOMES_PER_BRANCH = 10, MEALS_PER_BRANCH = 100 };

static CityProgress shared_goal(uint64_t locations)
{
    uint64_t branches = locations-1;
    return (CityProgress){
        branches > (UINT64_MAX-HOME_OFFSET)/HOMES_PER_BRANCH ? UINT64_MAX :
                   HOME_OFFSET+branches*HOMES_PER_BRANCH,
        branches > UINT64_MAX/MEALS_PER_BRANCH ? UINT64_MAX : branches*MEALS_PER_BRANCH
    };
}

static uint64_t shared_allowance(CityProgress progress)
{
    if (progress.homes < HOME_OFFSET) return 1;
    uint64_t homes = (progress.homes-HOME_OFFSET)/HOMES_PER_BRANCH;
    uint64_t meals = progress.meals/MEALS_PER_BRANCH;
    return 1+(homes < meals ? homes : meals);
}

CityProgress chain_goal(Station s, uint64_t locations)
{
    if (chain_kind(s) < 0 || locations < 2) return (CityProgress){0};
    for (size_t i = 0; i < sizeof early/sizeof *early; ++i)
        if (s == early[i].station && locations == early[i].locations) return early[i].goal;
    return shared_goal(locations);
}

uint64_t city_allowance(CityProgress progress, Station s)
{
    if (chain_kind(s) < 0) return 0;
    uint64_t locations = shared_allowance(progress);
    if (locations == 1 && reached(progress,chain_goal(s,2))) return 2;
    return locations;
}

CityMilestone city_milestone(CityProgress progress, int ahead)
{
    if (ahead < 0) ahead = 0;
    for (size_t i = 0; i < sizeof early/sizeof *early; ++i) {
        if (reached(progress,early[i].goal)) continue;
        if (!ahead) return early[i];
        --ahead;
    }
    // The meal counter bounds the allowance to 1 + UINT64_MAX/100.
    uint64_t locations = shared_allowance(progress)+1+ahead;
    return (CityMilestone){shared_goal(locations),STATION_COUNT,locations};
}
