#include "core/city_internal.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/scenery.h"

// Chum, Banana Ice Cream and Sailor's Surprise stay exclusive to Story. Dave gets
// the first shake tasting. Only the three staples are COMMON.
enum { NONE, COMMON, DRINK, JELLY_MEAL, LARGE_SALAD, SPECIAL, FAMILIES };
static const unsigned char family[FOOD_COUNT] = {
    [BURGER]=COMMON, [SALAD]=COMMON, [TOAST]=COMMON,
    [APPLE_JUICE]=DRINK, [ORANGE_JUICE]=DRINK, [LEMONADE]=DRINK, [LIMEADE]=DRINK,
    [ORANGE_NUT]=DRINK, [CITRUS_SLURVEY]=DRINK, [SALTY_BANANA]=DRINK, [KELP_SHAKE]=DRINK,
    [JELLIED_TOAST]=JELLY_MEAL, [JELLY_PATTY]=JELLY_MEAL,
    [SEA_SIR_SALAD]=LARGE_SALAD,
    [SEA_SALT]=SPECIAL, [BANANA_BREAD]=SPECIAL, [KELP_FRIES]=SPECIAL,
    [TOMATO_BISQUE]=SPECIAL, [DUTCHMANS_DOUBLE]=SPECIAL, [SEAWEED_SALAD]=SPECIAL,
    [CRYING_JOHNNY]=SPECIAL, [BRUSCHETTA]=SPECIAL, [VEGGIE_PATTY]=SPECIAL,
    [KETCHUP_KABOBS]=SPECIAL, [WANNANANA]=DRINK, [LEMON_GELATO]=SPECIAL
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

static CivilianWish first_wish(const City *city, const CityHome *h)
{
    // Never draw from walking or Story when upgrading a BBC4 household.
    uint64_t key = city->seed ^ (h->fish * UINT64_C(0xd1b54a32d192ed03));
    uint32_t seed = cell_hash((int)key,(int)(key >> 32));
    if (!seed) seed = 1;
    int other[] = {h->favorite == BURGER ? SALAD : BURGER, h->favorite == TOAST ? SALAD : TOAST};
    unsigned pick = roll(&seed,2);
    return (CivilianWish){
        .offer=1, .random=seed, .previous=-1,
        .food=day_recipe(city->story,h->favorite) ? h->favorite : other[pick],
        .fallback=other[pick], .excluded=other[1-pick]
    };
}

void city_wishes_init(City *city)
{
    if (!city) return;
    for (size_t i = 0; i < city->home_count; ++i) {
        CityHome *h = city->homes+i;
        if (h->construction || h->wish.offer) continue;
        h->wish = first_wish(city,h);
    }
}

bool civilian_food(const FirstDay *day, int food)
{
    return group(food) != NONE && (food != KELP_SHAKE || day->kelp_furry == 1) && day_recipe(day,food);
}

// Include every dish the roster can request over time. Stock and family
// limits only affect individual rolls. Preview unopened profiles read-only.
uint64_t civilian_menu(const City *city, size_t excluded[FOOD_COUNT])
{
    _Static_assert(FOOD_COUNT <= 64, "Extend the festival menu before adding more foods");
    size_t homes = 0, skip[FOOD_COUNT] = {0};
    for (size_t i = 0; i < city->home_count; ++i) {
        const CityHome *h = city->homes+i;
        if (h->construction) continue;
        int food = h->wish.offer ? h->wish.excluded : first_wish(city,h).excluded;
        if (group(food) != COMMON) return 0;
        ++skip[food];
        ++homes;
    }
    uint64_t menu = 0;
    for (int food = 0; food < FOOD_COUNT; ++food) {
        if (excluded) excluded[food] = skip[food];
        if (skip[food] < homes && civilian_food(city->story,food)) menu |= UINT64_C(1) << food;
    }
    return menu;
}

bool city_wish_valid(const FirstDay *day, const CityHome *home)
{
    if (!day || !home) return false;
    const CivilianWish *w = &home->wish;
    // BBC4 households and construction sites have no profile yet.
    if (!w->offer)
        return !w->random && !w->food && !w->fallback && !w->excluded && !w->previous &&
               !w->age && !w->wait && !w->served && !w->eating &&
               !w->shakes && !w->shake_window && !w->fur_ticks;
    if (home->construction || home->phase == HOUSE_SITE || !w->random ||
        group(home->favorite) != COMMON || group(w->fallback) != COMMON || group(w->excluded) != COMMON ||
        home->favorite == w->fallback || home->favorite == w->excluded || w->fallback == w->excluded ||
        !civilian_food(day,w->food) || w->food == w->excluded || (unsigned)w->age >= WISH_TICKS || w->wait < 0 ||
        w->served < 0 || (unsigned)w->eating > CIVILIAN_MEAL_TICKS ||
        (w->age && w->wait) || (w->eating && !w->wait)) return false;
    if (w->shakes < 0 || w->shakes > w->served || (w->shakes && !civilian_food(day,KELP_SHAKE)) ||
        (unsigned)w->shake_window > SHAKE_WINDOW || (unsigned)w->fur_ticks > FUR_TICKS ||
        (w->shake_window && (!w->shakes || w->fur_ticks)) || (w->fur_ticks && w->shakes < 2))
        return false;
    // A sale or a named delivery can use the last serving after a roll.
    // The previous meal sets fullness, independently of the queued dish.
    if (!w->served) return w->previous == -1 && !w->wait;
    if ((w->previous == KELP_SHAKE && !w->shakes) ||
        (w->previous != KELP_SHAKE && w->shakes == w->served)) return false;
    return civilian_food(day,w->previous) && w->previous != w->excluded &&
           w->wait <= meal_fullness(w->previous)+3*SIM_HZ;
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
    for (int food = 0; food < FOOD_COUNT; ++food) {
        if (!civilian_food(day,food)) continue;
        if (family[food] == COMMON) d->supply[food] = 1;
        else {
            int held = counter_held(city,food), spare = spare_servings(day,food);
            d->supply[food] = spare > INT_MAX-held ? INT_MAX : spare+held;
        }
    }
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

static int next_food(CityHome *h, const Demand *d, bool expired, bool tasting)
{
    CivilianWish *w = &h->wish;
    int old = w->food;
    unsigned weights[FOOD_COUNT] = {0}, total = 0;
    for (int food = 0; food < FOOD_COUNT; ++food) {
        if (d->supply[food] <= 0 || food == w->excluded || (expired && food == old)) continue;
        int kind = family[food];
        if (kind == COMMON) {
            weights[food] = food == h->favorite ? 16 : 10;
            if (food == old) weights[food] /= 2;
        } else {
            if (d->used[kind] >= d->limit || d->orders[food] >= (size_t)d->supply[food]) continue;
            // A second taste can repeat the drink family, but never renew an expired shake.
            if (food == KELP_SHAKE && tasting) return food;
            if (kind == family[old] || kind == group(w->previous)) continue;
            weights[food] = 1;
        }
        total += weights[food];
    }
    // Both common choices are available by Full house. If the menu ever
    // narrows to a single choice, renew its serial even for the same dish.
    if (!total) weights[old] = total = 1;
    unsigned pick = roll(&w->random,total);
    for (int food = 0; food < FOOD_COUNT; ++food) {
        if (pick < weights[food]) return food;
        pick -= weights[food];
    }
    return old;
}

static void refresh(CityHome *h, Demand *d, bool expired, bool tasting)
{
    CivilianWish *w = &h->wish;
    if (family[w->food] > COMMON) {
        --d->used[family[w->food]];
        --d->orders[w->food];
    }
    w->food = next_food(h,d,expired,tasting);
    if (family[w->food] > COMMON) {
        ++d->used[family[w->food]];
        ++d->orders[w->food];
    }
    w->age = 0;
    w->offer = w->offer == UINT64_MAX ? 1 : w->offer+1;
}

static bool countdown(int *left, int ticks)
{
    if (!*left) return false;
    *left = *left > ticks ? *left-ticks : 0;
    return !*left;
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
        // These clocks keep running through fullness and visits, at walking speed.
        int window = w->shake_window;
        changed |= countdown(&w->shake_window,active_ticks);
        changed |= countdown(&w->fur_ticks,active_ticks);
        countdown(&w->eating,active_ticks);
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
            // Test the window at this expiry, even if the step spans several offers.
            counter_release(city,h->fish);
            refresh(h,&demand,true,window > active_ticks-ticks);
            changed = true;
        }
        w->age += ticks;
    }
    return changed;
}

static bool deliver(City *city, CityId fish, uint64_t offer, int food,
                    CounterPortion *portion, Payout *paid)
{
    const CityHome *home = city_address(city,fish);
    if (!home || home->fish != fish || !city->attached || !civilian_hungry(home) ||
        home->wish.offer != offer || home->wish.food != food || home->wish.served == INT_MAX)
        return false;
    FirstDay *day = city->story;
    if (day_housing_status(day) != HOUSING_READY || !city_wish_valid(day,home)) return false;
    if (!portion && (day->kitchen.stock[food] <= 0 || civilian_reserved(day,food))) return false;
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
    if (city->festival.started) festival_delivered(&city->festival,(FestivalMeal){fish,offer,food});
    if (portion) *portion = (CounterPortion){0};
    else --day->kitchen.stock[food];
    counter_release(city,fish);
    CityHome *h = &city->homes[home-city->homes];
    CivilianWish *w = &h->wish;
    ++w->served;
    if (food == KELP_SHAKE) {
        --demand.supply[food]; // The snapshot includes the portion just consumed.
        ++w->shakes;
        if (!w->fur_ticks) {
            if (w->shake_window) {
                w->shake_window = 0;
                w->fur_ticks = FUR_TICKS;
            } else w->shake_window = SHAKE_WINDOW;
        }
    }
    w->previous = food;
    w->eating = CIVILIAN_MEAL_TICKS;
    w->wait = meal_fullness(food)+(1+(int)roll(&seed,3))*SIM_HZ;
    w->random = seed;
    refresh(h,&demand,false,w->shake_window > 0);
    if (paid) *paid = p;
    return true;
}

bool city_deliver(City *city, CityId fish, uint64_t offer, int food, Payout *paid)
{
    return deliver(city,fish,offer,food,NULL,paid);
}

bool counter_serve(City *city, CounterPortion *portion, Payout *paid)
{
    if (!portion || !counter_open(city)) return false;
    for (int i = 0; i < COUNTER_SHOPS; ++i)
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            if (portion != &city->counters[i][j]) continue;
            if (!portion->fish || !counter_location(city,i+1) ||
                !counter_accepts(city->story,i+1,portion->food)) return false;
            return deliver(city,portion->fish,portion->offer,portion->food,portion,paid);
        }
    return false;
}
