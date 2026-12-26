#include "core/expansion.h"
#include "core/city_internal.h"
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

CityGrowers city_earned_growers(CityProgress progress)
{
    // At most UINT64_MAX/100 steps, so all three products fit.
    uint64_t steps = shared_allowance(progress)-1;
    if (steps) return (CityGrowers){steps*CITY_PLOT_STEP,steps*STORY_TREES,steps*CITY_POT_STEP};
    if (reached(progress,chain_goal(SHAKE_BAR,2))) return (CityGrowers){.plots=6};
    if (reached(progress,chain_goal(GRILL,2))) return (CityGrowers){.plots=3};
    return (CityGrowers){0};
}

// Live layout queries can stop counting once all three arrays are covered.
enum { SUPPLIER_STEPS = CITY_PLOTS / CITY_PLOT_STEP };
_Static_assert(TREE_LIMIT == (1+SUPPLIER_STEPS)*STORY_TREES, "One orchard per expansion");
_Static_assert(CITY_POTS == SUPPLIER_STEPS*CITY_POT_STEP, "One pot group per expansion");

static int capped(uint64_t earned, int capacity)
{
    return earned > (uint64_t)capacity ? capacity : (int)earned;
}

static CityProgress supplier_progress(const City *city)
{
    return count_progress(city,shared_goal(1+SUPPLIER_STEPS));
}

int city_plot_allowance(CityProgress progress)
{
    return capped(city_earned_growers(progress).plots,CITY_PLOTS);
}

int city_plot_limit(const City *city, const FirstDay *day)
{
    if (!day) return 0;
    int story = day_plot_limit(day);
    if (!city || city_story(city) != day || day_housing_status(day) != HOUSING_READY) return story;
    return story + city_plot_allowance(supplier_progress(city));
}

int city_tree_allowance(CityProgress progress)
{
    return capped(city_earned_growers(progress).trees,TREE_LIMIT-STORY_TREES);
}

int city_orchard_capacity(const City *city, const FirstDay *day)
{
    if (!day || city_story(city) != day || !day_built(day,MARKET_LOT) ||
        day_housing_status(day) != HOUSING_READY) return STORY_TREES;
    return STORY_TREES + city_tree_allowance(supplier_progress(city));
}

int city_tree_limit(const City *city, const FirstDay *day, int kind)
{
    if (!day) return 0;
    int story = day_tree_limit(day,kind);
    if (story < STORY_TREES_PER_KIND) return story;
    return city_orchard_capacity(city,day)/TREE_TYPES;
}

int city_pot_allowance(CityProgress progress)
{
    return capped(city_earned_growers(progress).pots,CITY_POTS);
}

int city_pot_limit(const City *city, const FirstDay *day)
{
    if (!day || !day_built(day,FLOWER_LOT)) return 0;
    if (city_story(city) != day || day_housing_status(day) != HOUSING_READY) return POT_COUNT;
    return POT_COUNT+city_pot_allowance(supplier_progress(city));
}

bool city_pot_available(const City *city, const FirstDay *day, int lot)
{
    if (!day || (city && (!city->attached || city->story != day))) return false;
    int n = day_slots(day,POTS);
    if (n == POT_LIMIT || lot != pot_lot(n) || day_placed(day,lot)) return false;
    Job job = day->kitchen.jobs[job_slot(POTS,n)];
    if (job.food != -1 || job.ticks) return false;
    return n < POT_COUNT ? day_unlocked(day,lot) : n < city_pot_limit(city,day);
}

int city_plot_price(const City *city, const FirstDay *day)
{
    if (!day || (city && city_story(city) != day)) return 0;
    int owned = day_story_plots(day);
    if (!owned) return 0;
    int slot = job_slot(FARM,owned + day->city_plots);
    if (slot < 0 || day->kitchen.jobs[slot].food != -1 || day->kitchen.jobs[slot].ticks) return 0;
    int story = day_plot_limit(day);
    if (owned < story && !day->city_plots) return day_plot_price(day);
    int earned = city_plot_limit(city,day) - story;
    if (day->city_plots > earned) return 0;
    if (owned < story) return day_plot_price(day);
    return day->city_plots < earned ? CITY_PLOT_PRICE : 0;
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
