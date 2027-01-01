#include "core/dishes.h"
#include "core/quests.h"

_Static_assert(DISH_COUNT <= 32, "The mask in FirstDay has 32 bits");

// Supplied: the recipes these neighbors gave as a wish bonus, Plankton's own
// menu, and quests 42106 and 42108 for Squidward's two. Each keeps this order.
static const struct { Resident teacher; Food dish; } lessons[] = {
    {SPONGEBOB, KETCHUP_KABOBS}, {DAVE, CRYING_JOHNNY}, {KRABS, DUTCHMANS_DOUBLE},
    {SQUIDWARD, TOMATO_BISQUE}, {SQUIDWARD, BRUSCHETTA}, {LARRY, SEAWEED_SALAD},
    {PATRICK, VEGGIE_PATTY}, {PATRICK, WANNANANA}, {PATRICK, LEMON_GELATO},
    {PLANKTON, KRABBY_KLONE}
};
enum { LESSONS = sizeof lessons / sizeof lessons[0] };

static uint32_t bit(int food) { return UINT32_C(1) << (food - FIRST_DISH); }

// Only permanent prerequisites belong here: this also validates saved progress.
static bool possible(const FirstDay *day, int food)
{
    if (food == SAILORS_SURPRISE) return true;
    if (!day_recipe(day,CROUTONS) || !day_recipe(day,SEA_SIR_SALAD)) return false;
    if (!day_slots(day, recipes[food].station)) return false;
    for (int i = 0; i < FOOD_COUNT; ++i)
        if (recipes[food].needs[i] && !day_recipe(day, i)) return false;
    return true;
}

bool dish_learned(const FirstDay *day, int food)
{
    return late_dish(food) && (day->dishes & bit(food));
}

bool dishes_valid(const FirstDay *day)
{
    if ((uint64_t)day->dishes >> DISH_COUNT) return false;
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food)
        if (dish_learned(day, food) && !possible(day, food)) return false;
    return true;
}

bool dish_learn(FirstDay *day, int food)
{
    if (!late_dish(food) || dish_learned(day, food) || !possible(day, food)) return false;
    day->dishes |= bit(food);
    return true;
}

int dish_teacher(int food)
{
    for (int i = 0; i < LESSONS; ++i)
        if ((int)lessons[i].dish == food) return lessons[i].teacher;
    return -1;
}

bool dish_secret(const FirstDay *day, int food)
{
    return late_dish(food) && !dish_learned(day, food) && dish_teacher(food) < 0;
}

int dish_lesson(const FirstDay *day, int who)
{
    for (int i = 0; i < LESSONS; ++i) {
        int food = lessons[i].dish;
        if ((int)lessons[i].teacher == who && !dish_learned(day, food) && possible(day, food)) return food;
    }
    return -1;
}

FirstDay dishes_hidden(const FirstDay *day)
{
    FirstDay image = *day;
    image.dishes = 0;
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food) image.kitchen.stock[food] = 0;
    for (int i = 0; i < STORY_JOBS; ++i)
        if (late_dish(image.kitchen.jobs[i].food)) image.kitchen.jobs[i] = (Job){-1, 0};
    // A new dish can keep somebody full for longer than any the image knows.
    int limit = day_wish_wait_limit(&image, PAPRIKA);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        Wish *wish = &image.wishes[i];
        if (late_dish(wish->food)) wish->food = first_meal(i);
        if (wish->wait > limit) wish->wait = limit;
    }
    // A line that's still open names the same dish as its wish.
    for (int i = 0; i < 2; ++i) {
        RequestLine *line = &image.request.line[i];
        if (late_dish(line->food)) line->food = first_meal(line->who);
    }
    return image;
}
