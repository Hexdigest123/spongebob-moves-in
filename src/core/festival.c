#include "core/city_internal.h"
#include "core/level.h"

static const uint64_t common = (UINT64_C(1)<<BURGER) | (UINT64_C(1)<<SALAD) | (UINT64_C(1)<<TOAST);

static uint64_t dish(int food)
{
    return (unsigned)food < FOOD_COUNT ? UINT64_C(1) << food : 0;
}

static int dish_goal(uint64_t menu)
{
    // Every fish accepts two staples. Never require a scarce roll, even
    // when several other recipes are unlocked or already on a counter.
    uint64_t staples = menu & common;
    if (staples == common) return FESTIVAL_DISHES;
    return (staples & (staples-1)) ? 2 : 0;
}

static int suggestion(const City *city, uint64_t menu)
{
    const FirstDay *day = city->story;
    size_t turn = city->pennant_count;
    uint64_t stocked = 0;
    for (int food = 0; food < FOOD_COUNT; ++food) {
        if (!(menu & dish(food))) continue;
        if ((day->kitchen.stock[food] > 0 && !civilian_reserved(day,food)) || counter_held(city,food))
            stocked |= dish(food);
    }
    // Start with a staple, then cycle through available specials and staples.
    int options[FOOD_COUNT], n = 0;
    if (turn && (stocked & ~common)) {
        --turn;
        for (int food = 0; food < FOOD_COUNT; ++food)
            if (stocked & ~common & dish(food)) options[n++] = food;
    }
    uint64_t staples = stocked & common;
    if (!n && !staples) staples = menu & common;
    for (int food = 0; food < FOOD_COUNT; ++food)
        if (staples & dish(food)) options[n++] = food;
    return options[turn%n];
}

static bool earned(const City *city, uint64_t meals)
{
    return meals >= FESTIVAL_SERVED && city->pennant_count <= (meals-FESTIVAL_SERVED)/FESTIVAL_MEALS;
}

const Festival *festival_active(const City *city)
{
    return city && city->festival.started ? &city->festival : NULL;
}

bool festival_preview(const City *city, Festival *preview)
{
    if (!city || !preview || !city->attached || festival_active(city) ||
        day_housing_status(city->story) != HOUSING_READY) return false;
    CityProgress progress = city_progress(city);
    if (progress.homes < FESTIVAL_HOMES || !earned(city,progress.meals)) return false;
    uint64_t menu = civilian_menu(city,NULL);
    int goal = dish_goal(menu);
    if (!goal) return false;
    *preview = (Festival){.started=progress.meals, .eligible=menu, .dish_goal=goal,
                          .featured=suggestion(city,menu)};
    return true;
}

static bool empty_tail(const Festival *round)
{
    if ((unsigned)round->count > FESTIVAL_LOG) return false;
    for (int i = round->count; i < FESTIVAL_LOG; ++i) {
        FestivalMeal meal = round->log[i];
        if (meal.fish || meal.offer || meal.food) return false;
    }
    return true;
}

bool festival_accept(City *city, const Festival *preview)
{
    Festival now;
    // Counter arrivals between press and release precede this round.
    if (!preview || !festival_preview(city,&now) || !earned(city,preview->started) ||
        preview->started > now.started || preview->eligible != now.eligible ||
        preview->dish_goal != now.dish_goal || preview->featured != now.featured ||
        preview->count || !empty_tail(preview)) return false;
    city->festival = now;
    return true;
}

// Expiries can skip serials, and UINT64_MAX wraps to one. Use the same
// forward half of the serial space as the household save check.
static bool earlier(uint64_t a, uint64_t b)
{
    return a && b && a != b && b-a <= UINT64_MAX/2;
}

// The same rule decides which deliveries to keep and which logs can load.
static bool count_meal(const Festival *round, int index, FestivalMeal meal, FestivalProgress *p)
{
    uint64_t bit = dish(meal.food);
    if (!meal.fish || !meal.offer || !(round->eligible & bit)) return false;
    bool diner = true;
    for (int i = 0; i < index; ++i) {
        if (round->log[i].fish != meal.fish) continue;
        if (!earlier(round->log[i].offer,meal.offer)) return false;
        diner = false;
    }
    bool add_diner = diner && p->diners < FESTIVAL_DINERS;
    bool add_dish = !(p->foods & bit) && p->dishes < round->dish_goal;
    if (index >= FESTIVAL_MEALS && !add_diner && !add_dish) return false;
    p->meals += index < FESTIVAL_MEALS;
    p->diners += add_diner;
    p->dishes += add_dish;
    p->foods |= bit;
    p->complete = p->meals == FESTIVAL_MEALS && p->diners == FESTIVAL_DINERS &&
                  p->dishes == round->dish_goal;
    return true;
}

FestivalProgress festival_progress(const Festival *round)
{
    FestivalProgress progress = {0};
    if (!round || (unsigned)round->count > FESTIVAL_LOG) return progress;
    for (int i = 0; i < round->count; ++i)
        if (!count_meal(round,i,round->log[i],&progress)) return (FestivalProgress){0};
    return progress;
}

void festival_delivered(Festival *round, FestivalMeal meal)
{
    if ((unsigned)round->count >= FESTIVAL_LOG) return;
    FestivalProgress progress = festival_progress(round);
    if (count_meal(round,round->count,meal,&progress)) round->log[round->count++] = meal;
}

bool festival_cancel(City *city)
{
    const Festival *round = festival_active(city);
    if (!round || !city->attached || festival_progress(round).complete) return false;
    city->festival = (Festival){0};
    return true;
}

CityId festival_claim(City *city)
{
    const Festival *round = festival_active(city);
    if (!round || !city->attached || !festival_progress(round).complete || !festival_valid(city)) return 0;
    CityId prize = city_pennant_award(city);
    if (prize) city->festival = (Festival){0};
    return prize;
}

static bool evidence(const City *city, uint64_t unlogged)
{
    const Festival *round = &city->festival;
    uint64_t rounds = city->pennant_count, required = rounds*FESTIVAL_DINERS;
    int found = 0;
    for (size_t i = 0; i < city->home_count && (required || found < round->count); ++i) {
        const CityHome *home = city->homes+i;
        const CivilianWish *w = &home->wish;
        if (home->construction || !w->served) continue;
        if (w->served < 0) return false;
        int served = 0, shakes = 0;
        FestivalMeal last = {0};
        for (int j = 0; found < round->count && j < round->count; ++j) {
            FestivalMeal meal = round->log[j];
            if (meal.fish != home->fish) continue;
            if (w->excluded == meal.food || !earlier(meal.offer,w->offer)) return false;
            last = meal;
            ++served;
            shakes += meal.food == KELP_SHAKE;
        }
        found += served;
        if (served && !city_wish_valid(city->story,home)) return false;
        // A different last meal requires an actual, later delivery that
        // did not help a goal. Expiry alone cannot change previous.
        if (served && w->previous != last.food) {
            if (!unlogged || w->offer == (last.offer == UINT64_MAX ? 1 : last.offer+1)) return false;
            --unlogged;
            ++served;
            shakes += w->previous == KELP_SHAKE;
        }
        if (w->shakes < shakes || w->shakes > w->served || served-shakes > w->served-w->shakes) return false;
        // A diner can contribute to the distinct-fish goal at most once
        // per claimed round, using meals outside the current log.
        uint64_t prior = w->served-served;
        if (prior > rounds) prior = rounds;
        required = prior < required ? required-prior : 0;
    }
    return !required && found == round->count;
}

bool festival_valid(const City *city)
{
    if (!city || !city->story) return false;
    const Festival *round = &city->festival;
    if (!empty_tail(round)) return false;
    if (!round->started) {
        if (round->eligible || round->featured || round->dish_goal || round->count) return false;
        if (!city->pennant_count) return true;
    }
    CityProgress progress = city_progress(city);
    if (day_housing_status(city->story) != HOUSING_READY || progress.homes < FESTIVAL_HOMES ||
        !earned(city,progress.meals)) return false;
    if (!round->started) return evidence(city,0);
    if (!earned(city,round->started) || round->started > progress.meals ||
        (uint64_t)round->count > progress.meals-round->started) return false;

    size_t excluded[FOOD_COUNT];
    uint64_t menu = civilian_menu(city,excluded);
    if ((round->eligible & ~menu) || !(round->eligible & dish(round->featured)) ||
        (!city->pennant_count && !(common & dish(round->featured))) ||
        !round->dish_goal || round->dish_goal != dish_goal(round->eligible)) return false;
    // New recipes and households can widen the menu after acceptance.
    // A two-dish round still needs a plausible original group of fifteen.
    for (int food = 0; food < FOOD_COUNT; ++food)
        if ((common & menu & ~round->eligible & dish(food)) && excluded[food] < FESTIVAL_HOMES)
            return false;
    uint64_t unlogged = progress.meals-round->started-round->count;
    if (unlogged && round->count < FESTIVAL_MEALS && menu == round->eligible) return false;
    if (round->count && !festival_progress(round).meals) return false;
    return evidence(city,unlogged);
}
