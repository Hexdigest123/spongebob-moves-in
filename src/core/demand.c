#include "core/demand.h"
#include "core/housing.h"
#include "core/branches.h"
#include "core/counter.h"
#include "core/level.h"

#include <limits.h>

static size_t shortfall(size_t need, size_t have)
{
    return need > have ? need-have : 0;
}

void demand_totals(DishDemand *dish)
{
    dish->spare = dish->stock > dish->reserved ? dish->stock-dish->reserved : 0;
    dish->wanted = shortfall(dish->story+dish->civilians,dish->assigned);
    // A civilian needs one beyond all Story orders, including any off this list.
    // Listed Story diners already count in wanted. Counter diners have their own serving.
    size_t extra = dish->civilians > dish->assigned ? shortfall(dish->reserved,dish->story) : 0;
    dish->missing = shortfall(dish->wanted+extra,(size_t)dish->stock);
    dish->make = shortfall(dish->missing,(size_t)dish->ready+(size_t)dish->cooking);
}

ShopDemand shop_demand(const CityDemand *summary, int food)
{
    ShopDemand total = {0};
    if (!summary || (unsigned)food >= FOOD_COUNT) return total;
    for (int i = 0; i < FOOD_COUNT; ++i) {
        if (recipes[i].station != recipes[food].station) continue;
        // Lemon and lime come from their own trees, never the market queue.
        if (i != food && (orchard_only(i) || orchard_only(food))) continue;
        total.waiting += summary->dish[i].wanted;
        total.assigned += summary->dish[i].assigned;
    }
    return total;
}

// Preview the two BonusPaytables rolls in day_deliver and city_deliver. The
// bonus can overflow a nearly full wallet even when the base reward fits.
static unsigned bonus_roll(uint32_t *seed)
{
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return *seed % 100;
}

static bool reward_fits(const FirstDay *day, Payout pay, uint32_t seed)
{
    unsigned type = bonus_roll(&seed);
    unsigned value = bonus_roll(&seed);
    if (type < 97) pay.xp += value < 23 ? 15 : value < 55 ? 10 : 5;
    else pay.jelly += value < 66 ? 1 : 2;
    return day_can_credit(day,pay);
}

// Use the same traversal for the summary, count-only queries and individual pages.
typedef struct {
    CityDemand *summary;
    Diner *rows;
    size_t skip, capacity, total;
} Diners;

static void add_diner(Diners *list, Diner diner)
{
    if (list->summary) {
        DishDemand *dish = &list->summary->dish[diner.food];
        if (diner.resident < 0) ++dish->civilians;
        else ++dish->story;
        if (diner.counter) ++dish->assigned;
    }
    if (list->rows && list->total >= list->skip && list->total-list->skip < list->capacity)
        list->rows[list->total-list->skip] = diner;
    ++list->total;
}

static void scan(const City *city, const FirstDay *day, DemandFilter filter, int food, Diners *list)
{
    // Lunch for Two pins a timer but doesn't assign a serving to a counter.
    if (!day || (unsigned)filter >= DEMAND_FILTERS) return;
    if (filter != DEMAND_CIVILIANS && filter != DEMAND_ASSIGNED) {
        for (int who = 0; who < RESIDENT_COUNT; ++who) {
            Wish w = day->wishes[who];
            if (food != -1 && food != w.food) continue;
            // Strolling guests can still receive a meal at Goo Lagoon.
            if (!day_hungry(day,who) || day->visits[who] > 0 ||
                (day_away(day,who) && !lagoon_busy(day,who)) ||
                (unsigned)day->wish_age[who] >= WISH_TICKS || w.served == INT_MAX ||
                (w.food == KELP_SHAKE && day->shakes_served == INT_MAX)) continue;
            if (filter == DEMAND_READY &&
                (day->kitchen.stock[w.food] <= 0 || !reward_fits(day,day_offer(day,who),day->random))) continue;
            int ticks = day_timed_wish(day,who) ? WISH_TICKS-day->wish_age[who] : -1;
            add_diner(list,(Diner){.resident=who,.food=w.food,.ticks=ticks});
        }
    }

    if (filter == DEMAND_STORY) return;
    size_t count = city_home_count(city);
    for (size_t i = 0; i < count; ++i) {
        const CityHome *home = city_home(city,i);
        const CivilianWish *w = &home->wish;
        if (food != -1 && food != w->food) continue;
        if (!civilian_hungry(home) || w->served == INT_MAX || !day_recipe(day,w->food)) continue;
        if (filter == DEMAND_READY && (day->kitchen.stock[w->food] <= 0 ||
            civilian_reserved(day,w->food) ||
            !reward_fits(day,(Payout){meal_coins(w->food),1,0},w->random))) continue;
        int counter = counter_assigned(city,home->fish);
        if (filter == DEMAND_ASSIGNED && !counter) continue;
        add_diner(list,(Diner){.resident=-1,.fish=home->fish,.address=i+1,.food=w->food,
                              .ticks=WISH_TICKS-w->age,.offer=w->offer,.counter=counter});
    }
}

size_t city_diners(const City *city, const FirstDay *day, DemandFilter filter, int food,
                   size_t skip, Diner *rows, size_t capacity)
{
    Diners list = {.rows=rows,.skip=skip,.capacity=capacity};
    scan(city,day,filter,food,&list);
    return list.total;
}

static void ingredients(const Kitchen *k, const Recipe *recipe, DishDemand *dish)
{
    if (!dish->make) return;
    size_t batches = 1+(dish->make-1)/(size_t)recipe->yield;
    for (int i = 0; i < FOOD_COUNT; ++i) {
        if (!recipe->needs[i]) continue;
        size_t missing = shortfall(batches*(size_t)recipe->needs[i],(size_t)k->stock[i]);
        if (missing > dish->shortage) {
            dish->ingredient = i;
            dish->shortage = missing;
        }
    }
}

void city_demand(const City *city, const FirstDay *day, DemandFilter filter, CityDemand *out)
{
    if (!out) return;
    *out = (CityDemand){0};
    for (int i = 0; i < FOOD_COUNT; ++i) out->dish[i].ingredient = -1;
    if (!day) return;
    scan(city,day,filter,-1,&(Diners){.summary=out});

    int slots[STATION_COUNT], active[STATION_COUNT] = {0};
    for (int s = 0; s < STATION_COUNT; ++s) {
        slots[s] = day_slots(day,s);
        for (int j = 0; j < slots[s]; ++j) {
            int slot = job_slot(s,j);
            if (slot < 0) break;
            Job job = day->kitchen.jobs[slot];
            if ((unsigned)job.food >= FOOD_COUNT) continue;
            ++active[s];
            DishDemand *dish = &out->dish[job.food];
            if (job.ticks) dish->cooking += recipes[job.food].yield;
            else dish->ready += recipes[job.food].yield;
        }
    }
    for (size_t i = 0; i < city_branch_count(city); ++i) {
        const CityBranch *b = city_branch(city,i);
        if (b->construction || !branch_slots_valid(b)) continue;
        slots[b->station] += b->slots;
        for (int j = 0; j < b->slots; ++j) {
            Job job = b->jobs[j];
            if ((unsigned)job.food >= FOOD_COUNT) continue;
            ++active[b->station];
            DishDemand *dish = &out->dish[job.food];
            if (job.ticks) dish->cooking += recipes[job.food].yield;
            else dish->ready += recipes[job.food].yield;
        }
    }
    for (int i = 0; i < FOOD_COUNT; ++i) {
        DishDemand *dish = &out->dish[i];
        dish->stock = day->kitchen.stock[i];
        if (civilian_scarce(i)) dish->reserved = day_story_servings(day,i);
        dish->held = counter_held(city,i);
        dish->slots = slots[recipes[i].station];
        dish->active = active[recipes[i].station];
        demand_totals(dish);
        ingredients(&day->kitchen,&recipes[i],dish);
    }
}
