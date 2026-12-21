#include "core/city_internal.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/scenery.h"

// Keep the menu explicit. Chum Burgers and Kelp Shakes belong to Story,
// including the second serving Dave needs during his tasting window.
enum { NONE, COMMON, DRINK, JELLY_MEAL, LARGE_SALAD, SPECIAL, FAMILIES };
static const unsigned char family[FOOD_COUNT] = {
    [BURGER]=COMMON, [SALAD]=COMMON, [TOAST]=COMMON,
    [APPLE_JUICE]=DRINK, [ORANGE_JUICE]=DRINK, [LEMONADE]=DRINK, [LIMEADE]=DRINK,
    [ORANGE_NUT]=DRINK, [CITRUS_SLURVEY]=DRINK, [SALTY_BANANA]=DRINK,
    [JELLIED_TOAST]=JELLY_MEAL, [JELLY_PATTY]=JELLY_MEAL,
    [SEA_SIR_SALAD]=LARGE_SALAD,
    [SEA_SALT]=SPECIAL, [BANANA_BREAD]=SPECIAL, [KELP_FRIES]=SPECIAL
};

static int group(int food)
{
    return (unsigned)food < FOOD_COUNT ? family[food] : NONE;
}

static unsigned roll(uint32_t *seed, unsigned range)
{
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return *seed % range;
}

void city_wishes_init(City *city)
{
    if (!city) return;
    for (size_t i = 0; i < city->home_count; ++i) {
        CityHome *h = city->homes+i;
        if (h->construction || h->wish.offer) continue;
        // Never draw from walking or Story when upgrading a BBC4 household.
        uint64_t key = city->seed ^ (h->fish * UINT64_C(0xd1b54a32d192ed03));
        uint32_t seed = cell_hash((int)key,(int)(key >> 32));
        if (!seed) seed = 1;
        int other[] = {h->favorite == BURGER ? SALAD : BURGER, h->favorite == TOAST ? SALAD : TOAST};
        unsigned pick = roll(&seed,2);
        h->wish = (CivilianWish){
            .offer=1, .random=seed, .previous=-1,
            .food=day_recipe(city->story,h->favorite) ? h->favorite : other[pick],
            .fallback=other[pick], .excluded=other[1-pick]
        };
    }
}

static bool accepts(const FirstDay *day, const CivilianWish *w, int food)
{
    return group(food) != NONE && food != w->excluded && day_recipe(day,food);
}

bool city_wish_valid(const FirstDay *day, const CityHome *home)
{
    if (!day || !home) return false;
    const CivilianWish *w = &home->wish;
    // BBC4 households and construction sites have no profile yet.
    if (!w->offer)
        return !w->random && !w->food && !w->fallback && !w->excluded && !w->previous &&
               !w->age && !w->wait && !w->served && !w->eating;
    if (home->construction || home->phase == HOUSE_SITE || !w->random ||
        group(home->favorite) != COMMON || group(w->fallback) != COMMON || group(w->excluded) != COMMON ||
        home->favorite == w->fallback || home->favorite == w->excluded || w->fallback == w->excluded ||
        !accepts(day,w,w->food) || (unsigned)w->age >= WISH_TICKS || w->wait < 0 ||
        w->served < 0 || (unsigned)w->eating > CIVILIAN_MEAL_TICKS ||
        (w->age && w->wait) || (w->eating && !w->wait)) return false;
    // A sale or a named delivery can use the last serving after a roll.
    // The previous meal sets fullness, independently of the queued dish.
    if (!w->served) return w->previous == -1 && !w->wait;
    return accepts(day,w,w->previous) && w->wait <= meal_fullness(w->previous)+3*SIM_HZ;
}

bool civilian_hungry(const CityHome *home)
{
    if (!home || home->construction || (home->phase != HOUSE_STROLL && home->phase != HOUSE_RETURN))
        return false;
    const CivilianWish *w = &home->wish;
    return w->offer && !w->wait && !w->eating && (unsigned)w->age < WISH_TICKS &&
           group(w->food) != NONE && w->food != w->excluded;
}

uint64_t city_served(const City *city)
{
    uint64_t total = 0;
    size_t count = city_home_count(city);
    for (size_t i = 0; i < count; ++i) total += city->homes[i].wish.served;
    return total;
}

static int spare_servings(const FirstDay *day, int food)
{
    int left = day->kitchen.stock[food];
    for (int i = 0; i < RESIDENT_COUNT && left > 0; ++i)
        if (day->wishes[i].food == food && day_present(day,i)) --left;
    return left;
}

bool civilian_reserved(const FirstDay *day, int food)
{
    return day && group(food) > COMMON && day->kitchen.stock[food] > 0 && !spare_servings(day,food);
}

// One snapshot per batch of rolls. Story orders reduce the supply of that
// particular dish; they never occupy a civilian slot in the family.
typedef struct {
    size_t limit, used[FAMILIES], orders[FOOD_COUNT];
    int supply[FOOD_COUNT];
} Demand;

static void summarize(const City *city, Demand *d)
{
    const FirstDay *day = city->story;
    *d = (Demand){0};
    for (int food = 0; food < FOOD_COUNT; ++food)
        if (family[food] && day_recipe(day,food))
            d->supply[food] = family[food] == COMMON ? 1 : spare_servings(day,food);
    size_t occupied = 0;
    for (size_t i = 0; i < city->home_count; ++i) {
        const CityHome *h = city->homes+i;
        if (h->construction) continue;
        ++occupied;
        int food = h->wish.food;
        if (h->wish.offer && group(food) > COMMON) {
            ++d->used[family[food]];
            ++d->orders[food];
        }
    }
    d->limit = (occupied+4)/5;
}

static void refresh(CityHome *h, Demand *d, bool expired)
{
    CivilianWish *w = &h->wish;
    int old = w->food;
    if (family[old] > COMMON) {
        --d->used[family[old]];
        --d->orders[old];
    }
    unsigned weights[FOOD_COUNT] = {0}, total = 0;
    for (int food = 0; food < FOOD_COUNT; ++food) {
        if (d->supply[food] <= 0 || food == w->excluded || (expired && food == old)) continue;
        int kind = family[food];
        if (kind == COMMON) {
            weights[food] = food == h->favorite ? 16 : 10;
            if (food == old) weights[food] /= 2;
        } else {
            if (kind == family[old] || kind == group(w->previous) || d->used[kind] >= d->limit ||
                d->orders[food] >= (size_t)d->supply[food]) continue;
            weights[food] = 1;
        }
        total += weights[food];
    }
    // Both common choices are available by Full house. If the menu ever
    // narrows to a single choice, renew its serial even for the same dish.
    if (!total) weights[old] = total = 1;
    unsigned pick = roll(&w->random,total);
    for (int food = 0; food < FOOD_COUNT; ++food) {
        if (pick < weights[food]) {
            w->food = food;
            break;
        }
        pick -= weights[food];
    }
    if (family[w->food] > COMMON) {
        ++d->used[family[w->food]];
        ++d->orders[w->food];
    }
    w->age = 0;
    w->offer = w->offer == UINT64_MAX ? 1 : w->offer+1;
}

bool city_wishes_step(City *city, int active_ticks, bool fast)
{
    if (!city || active_ticks <= 0) return false;
    bool changed = false, rolling = false;
    Demand demand;
    int work = production_ticks(active_ticks,fast), rate = production_ticks(1,fast);
    for (size_t i = 0; i < city->home_count; ++i) {
        CityHome *h = city->homes+i;
        if (h->construction) continue;
        CivilianWish *w = &h->wish;
        if (!w->offer) {
            city_wishes_init(city);
            changed = true;
        }
        w->eating = w->eating > active_ticks ? w->eating-active_ticks : 0;
        int ticks = active_ticks;
        if (w->wait > work) {
            w->wait -= work;
            continue;
        }
        if (w->wait) {
            ticks -= (w->wait+rate-1)/rate;
            w->wait = 0;
            changed = true;
        }
        if (!civilian_hungry(h)) continue;
        while (ticks >= WISH_TICKS-w->age) {
            ticks -= WISH_TICKS-w->age;
            if (!rolling) {
                summarize(city,&demand);
                rolling = true;
            }
            refresh(h,&demand,true);
            changed = true;
        }
        w->age += ticks;
    }
    return changed;
}

bool city_deliver(City *city, CityId fish, uint64_t offer, int food, Payout *paid)
{
    const CityHome *home = city_address(city,fish);
    if (!home || home->fish != fish || !city->attached || !civilian_hungry(home) ||
        home->wish.offer != offer || home->wish.food != food || home->wish.served == INT_MAX)
        return false;
    FirstDay *day = city->story;
    if (day_housing_status(day) != HOUSING_READY || !city_wish_valid(day,home) ||
        day->kitchen.stock[food] <= 0) return false;
    Demand demand;
    summarize(city,&demand);
    if (demand.supply[food] <= 0) return false;

    // Same BonusPaytables.csv draw as day_deliver, committed with the fish's
    // seed only if the entire award fits in the wallet.
    uint32_t seed = home->wish.random;
    Payout p = {meal_coins(food),1,0};
    if (roll(&seed,100) < 97) {
        unsigned value = roll(&seed,100);
        p.xp += value < 23 ? 15 : value < 55 ? 10 : 5;
    } else p.jelly = roll(&seed,100) < 66 ? 1 : 2;
    if (!day_credit(day,p)) return false;
    --day->kitchen.stock[food];
    CityHome *h = &city->homes[home-city->homes];
    CivilianWish *w = &h->wish;
    ++w->served;
    w->previous = food;
    w->eating = CIVILIAN_MEAL_TICKS;
    w->wait = meal_fullness(food)+(1+(int)roll(&seed,3))*SIM_HZ;
    w->random = seed;
    refresh(h,&demand,false);
    if (paid) *paid = p;
    return true;
}
