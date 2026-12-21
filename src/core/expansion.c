#include "core/expansion.h"
#include "core/level.h"

static bool reached(CityProgress progress, CityProgress goal)
{
    return progress.homes >= goal.homes && progress.meals >= goal.meals;
}

static CityProgress count_progress(const City *city, CityProgress stop)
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
        if (stop.homes && reached(progress,stop)) break;
    }
    return progress;
}

CityProgress city_progress(const City *city)
{
    return count_progress(city,(CityProgress){0});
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

int city_plot_limit(const City *city, const FirstDay *day)
{
    if (!day) return 0;
    int story = day_plot_limit(day);
    if (!city || city_story(city) != day || day_housing_status(day) != HOUSING_READY) return story;
    // The goals apply even without the shops. Stop counting at the last garden unlock.
    CityProgress progress = count_progress(city,chain_goal(SHAKE_BAR,2));
    if (city_allowance(progress,SHAKE_BAR) >= 2) return story + CITY_PLOTS;
    if (city_allowance(progress,GRILL) >= 2) return story + CITY_PLOTS/2;
    return story;
}

int city_plot_price(const City *city, const FirstDay *day)
{
    if (!day || (city && city_story(city) != day) || (unsigned)day->city_plots > CITY_PLOTS) return 0;
    int story = day_plot_limit(day), owned = day_slots(day,FARM) - day->city_plots;
    if (owned < START_PLOTS || owned > story) return 0;
    if (owned < story && !day->city_plots) return day_plot_price(day);
    int earned = city_plot_limit(city,day) - story;
    if (day->city_plots > earned) return 0;
    if (owned < story) return day_plot_price(day);
    return day->city_plots < earned ? 400 : 0;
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
