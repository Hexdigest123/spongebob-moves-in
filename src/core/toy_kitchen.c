#include "core/toy_kitchen.h"

#include "core/counter.h"
#include "core/housing.h"
#include "core/level.h"

#include <limits.h>

// Recipes.csv, Resources.csv and EN_Sheet1.xml. For plants use Trees.csv
// and ItemIdentities.csv instead of the zero-time recipe placeholders.
const ToyRecipe toy_recipes[TOY_PRODUCTS] = {
    {9008,"Salt of the Sea",   TOY_CAFE,       9045, 1,   30, 10, 1,  0, {{0}}},
    {9100,"Holiday Cheer",     TOY_APARTMENTS, 9042, 1,   30,  1, 1,  0, {{0}}},
    {9101,"Snickerdoodles",    TOY_BAKERY,     1024, 1,   30,  0, 7, 25, {{9106,1},{9107,1},{9108,1}}},
    {9102,"Roasted Chestnuts", TOY_GRILL,      1018, 8, 3600,  0,20, 89, {{10010,3}}},
    {9103,"Peanut Brittle",    TOY_CAFE,       9046,13, 7200,  0,15, 83, {{9008,1},{9107,1},{9115,2}}},
    {9104,"Bread Pudding",     TOY_BAKERY,     1024,12,86400,  0,46,212, {{92,3},{9107,1},{9117,1},{10010,1}}},
    {9105,"Yule Log Cake",     TOY_BAKERY,     1024,13,43200,  0,42,213, {{9106,1},{9117,1},{9112,1},{9109,1},{9118,1}}},
    {9106,"Dough",             TOY_BAKERY,     1024, 1,   30, 10, 1,  0, {{0}}},
    {9107,"Sugar",             TOY_CAFE,       9045, 1,   30,  2, 1,  0, {{0}}},
    {9108,"Cinnamon",          TOY_CAFE,       9045, 1,   30,  2, 1,  0, {{0}}},
    {9109,"Cocoa Brick",       TOY_CAFE,       9046, 1,   30,  5, 1,  0, {{0}}},
    {9110,"Cloves",            TOY_CAFE,       9045, 1,   30,  2, 1,  0, {{0}}},
    {9111,"Ginger",            TOY_CAFE,       9045, 1,   30,  2, 1,  0, {{0}}},
    {9112,"Icing",             TOY_CAFE,       9046,13,   60, 10, 1,  0, {{0}}},
    {9113,"Marshmallow",       TOY_CAFE,       9046,13,  600, 20, 1,  0, {{0}}},
    {9114,"Nutmeg",            TOY_CAFE,       9045, 1,   30,  2, 1,  0, {{0}}},
    {9115,"Peanuts",           TOY_SEED,       1102, 1,  120,  8, 1,  0, {{0}}},
    {9116,"Peppermint",        TOY_CAFE,       9045, 1,   30,  2, 1,  0, {{0}}},
    {9117,"Vanilla",           TOY_CAFE,       9045, 1,   30,  2, 1,  0, {{0}}},
    {9118,"Whipped Cream",     TOY_CAFE,       9046,13,  900, 25, 1,  0, {{0}}},
    {9119,"Xmas Cookie",       TOY_BAKERY,     1024,13,18000,  0,24,121, {{9106,1},{9107,1},{9117,1},{9109,1},{9112,1}}},
    {9120,"Apple Cider",       TOY_JUICE,      1054,14,32400,  0,30,147, {{10001,1},{9114,1},{9111,1},{9108,1},{9110,1}}},
    {9121,"Gingerbread Man",   TOY_GRILL,      1018, 1,21600,  0,22,126, {{9106,1},{9107,1},{9117,1},{9111,1},{9108,1},{9112,1}}},
    {9122,"Cranberry Sauce",   TOY_JUICE,      1054,12,10800,  0,23,108, {{10011,3},{9107,1}}},
    {9123,"Hot Chocolate",     TOY_JUICE,      1054,13,14400,  0,23,114, {{9109,1},{9107,1},{9108,1},{9113,1}}},
    {9124,"Candy Cane",        TOY_CAFE,       9046,13,36000,  0,25,134, {{9107,1},{9116,1}}},
    {9125,"English Toffee",    TOY_CAFE,       9046,13,28800,  0,20,125, {{9107,1},{9115,1},{9109,1}}},
    {9126,"Fudge",             TOY_CAFE,       9046,13,25200,  0,17,147, {{9008,1},{9107,1},{9117,1},{9115,1},{9109,1},{9113,1}}},
    {9127,"Sugar Plum",        TOY_CAFE,       9046,13,86400,  0,33,174, {{10011,1},{9107,1},{9108,1},{9110,1},{9115,1}}},
    {10010,"Chestnuts",        TOY_TREE,      10010, 8, 1800,900, 1,  0, {{0}}},
    {10011,"Cranberries",      TOY_BUSH,      10011, 8, 1800,900, 1,  0, {{0}}}
};

static const int discoveries[TOY_DISCOVERIES] = {9104,9105,9119,9120,9121,9122,9123,9124,9125,9126,9127};
static const int visitors[] = {TOY_FRAN,3046,3047,3048,3050};
enum { ALL_ELVES = 31 };
// Same bucket boundaries for table 104 (elves) and table 1 row 106 (Krabs).
static const Payout bonuses[][6] = {
    {{0}, {.xp=45}, {.xp=30}, {.xp=15}, {.jelly=3}, {.jelly=6}},
    {{0}, {.xp=15}, {.xp=10}, {.xp=5},  {.jelly=1}, {.jelly=2}}
};

const ToyRecipe *toy_recipe(int did)
{
    for (int i = 0; i < TOY_PRODUCTS; ++i)
        if (toy_recipes[i].did == did) return &toy_recipes[i];
    return NULL;
}

int toy_ticks(int did)
{
    const ToyRecipe *r = toy_recipe(did);
    if (!r) return 0;
    // Winter story hours become real minutes. Keep sub-hour batches and tree rent intact.
    return (r->seconds >= 3600 ? r->seconds/60 : r->seconds)*SIM_HZ;
}

int toy_stock(const ToyKitchen *k, int did)
{
    const ToyRecipe *r = toy_recipe(did);
    return k && r ? k->stock[r-toy_recipes] : 0;
}

static unsigned recipe_bit(int did)
{
    for (int i = 0; i < TOY_DISCOVERIES; ++i)
        if (discoveries[i] == did) return 1u << i;
    return 0;
}

bool toy_learned(const ToyKitchen *k, int did)
{
    return k && (k->learned & recipe_bit(did));
}

static unsigned elf(int unit)
{
    for (unsigned i = 0; i < sizeof visitors/sizeof *visitors; ++i)
        if (visitors[i] == unit) return 1u << i;
    return 0;
}

bool toy_irritable(const ToyKitchen *k, int unit)
{
    return k && (k->irritable & elf(unit));
}

// Units.csv 42–47 have tables 103 and 104. Stan can receive an explicit
// holiday food order, but isn't one of the five visitors to cheer.
static bool accepts(const ToyKitchen *k, int unit, const ToyRecipe *r)
{
    if (!r) return false;
    if (r->did == TOY_CHEER) return toy_irritable(k,unit);
    if (unit == TOY_KRABS) return r->did == TOY_SNICKERDOODLES;
    return (elf(unit) || unit == TOY_STAN) && !toy_irritable(k,unit) && r->coins;
}

static bool qualifies(const ToyKitchen *k, int did)
{
    return k->learned != TOY_ALL && (did == TOY_BRITTLE || toy_learned(k,did));
}

// A batch owns one space until pickup or cancellation, even when ready or
// paused. Fruit can wait on its own plant without tying up a kitchen slot.
static int stack_room(const ToyKitchen *k, const ToyRecipe *r)
{
    bool pending = r->station < TOY_TREE && k->batch[r->station].did == r->did;
    return UINT8_MAX - k->stock[r-toy_recipes] - pending;
}

bool toy_valid(const ToyKitchen *k)
{
    if (!k || k->learned > TOY_ALL || k->misses > 2 || (k->learned == TOY_ALL && k->misses) ||
        k->wave > 2 || k->irritable > ALL_ELVES || (!k->wave && k->irritable) ||
        (k->wave == 1 && (k->irritable & (k->irritable-1)))) return false;
    for (int i = 0; i < TOY_PRODUCTS; ++i)
        if (k->stock[i] && (recipe_bit(toy_recipes[i].did) & ~k->learned)) return false;
    for (int s = 0; s < TOY_STATIONS; ++s) {
        ToyBatch job = k->batch[s];
        if (job.did) {
            const ToyRecipe *r = toy_recipe(job.did);
            if (!r || (int)r->station != s || stack_room(k,r) < 0 || job.ticks > toy_ticks(job.did) ||
                (recipe_bit(job.did) & ~k->learned)) return false;
        } else if (job.ticks) return false;
        if (s >= TOY_TREE) {
            int amount = k->fruit[s-TOY_TREE], low = s == TOY_TREE ? 6 : 3;
            if (job.did ? amount < low || amount > (s == TOY_TREE ? 9 : 4) : amount != 0) return false;
        }
    }
    if (!k->owed_dish) return !k->owed_unit && !k->owed_recipe && !k->owed_bonus;
    if (!toy_stock(k,k->owed_dish) || !accepts(k,k->owed_unit,toy_recipe(k->owed_dish)) ||
        !k->owed_bonus || k->owed_bonus >= sizeof bonuses[0]/sizeof bonuses[0][0]) return false;
    bool draw = qualifies(k,k->owed_dish);
    if (!k->owed_recipe) return !draw || k->misses < 2;
    return draw && recipe_bit(k->owed_recipe) && !toy_learned(k,k->owed_recipe);
}

bool toy_step(ToyKitchen *k, ToyAccess *a, int64_t elapsed)
{
    if (!a || a->left <= 0 || elapsed <= 0 || !toy_valid(k)) return false;
    if (elapsed > a->left) elapsed = a->left;
    a->left -= elapsed;
    bool ready = false;
    for (int i = 0; i < TOY_STATIONS; ++i) {
        ToyBatch *job = &k->batch[i];
        if (!a->open[i] || !job->ticks) continue;
        job->ticks = elapsed >= job->ticks ? 0 : job->ticks-elapsed;
        ready |= !job->ticks;
    }
    return ready;
}

// Local xorshift stream, as for wishes. Reject the short tail of 1..UINT32_MAX
// so every bucket, including the last guaranteed recipe, is equally likely.
static unsigned draw(ToyKitchen *k, const FirstDay *d, unsigned range)
{
    uint32_t x = k->random;
    if (!x) x = d->random ^ 0x9e3779b9u;
    if (!x) x = 1;
    do {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
    } while (x > UINT32_MAX - UINT32_MAX%range);
    k->random = x;
    return (x-1)%range;
}

static void grow(ToyKitchen *k, const FirstDay *d, const ToyRecipe *r)
{
    unsigned n = draw(k,d,100);
    k->fruit[r->station-TOY_TREE] = r->station == TOY_TREE ?
        6 + (n >= 50) + (n >= 75) + (n >= 90) : 3 + (n >= 75);
    k->batch[r->station] = (ToyBatch){r->did,toy_ticks(r->did)};
}

static bool active(const ToyKitchen *k, const FirstDay *d, const ToyAccess *a)
{
    return a && a->left > 0 && d && (!a->city || city_story(a->city) == d) &&
           town_level(d->kitchen.xp).number >= 8 && toy_valid(k);
}

static int normal(int did)
{
    if (did == recipes[TOAST].did) return TOAST;
    if (did == recipes[APPLE].did) return APPLE;
    return -1;
}

static bool spare(const FirstDay *d, const ToyAccess *a, int food, int amount)
{
    int held = food == TOAST ? a->toast_held : a->apple_held;
    int stock = d->kitchen.stock[food];
    if (!day_recipe(d,food) || held < 0 || stock < held) return false;
    int left = stock-held;
    // Like counter_available, protect queued wishes too, including a pinned lunch.
    // A counter portion has already left the pantry.
    for (int i = 0; i < RESIDENT_COUNT && left >= amount; ++i)
        if (d->wishes[i].food == food && day_present(d,i)) --left;
    for (size_t i = 0; i < city_home_count(a->city) && left >= amount; ++i) {
        const CityHome *home = city_home(a->city,i);
        if (home->wish.offer && home->wish.food == food && !counter_assigned(a->city,home->fish)) --left;
    }
    return left >= amount;
}

// Check every ingredient before changing either pantry. A blocked refund
// leaves the job and its timer intact, even if an earlier input had room.
static bool inputs_fit(const ToyKitchen *k, const FirstDay *d, const ToyAccess *a,
                       const ToyRecipe *r, bool refund)
{
    for (int i = 0; i < 6 && r->needs[i].did; ++i) {
        ToyInput item = r->needs[i];
        int food = normal(item.did);
        if (food < 0) {
            const ToyRecipe *input = toy_recipe(item.did);
            if (!input) return false;
            if (refund ? stack_room(k,input) < item.amount :
                         k->stock[input-toy_recipes] < item.amount) return false;
        } else if (refund) {
            int room = city_stock_limit(a->city,d,food)-counter_held(a->city,food);
            int stock = d->kitchen.stock[food];
            if (!day_recipe(d,food) || stock < 0 || stock > room-item.amount) return false;
        } else if (!spare(d,a,food,item.amount)) return false;
    }
    return true;
}

static void change_inputs(ToyKitchen *k, FirstDay *d, const ToyRecipe *r, int sign)
{
    d->kitchen.coins += sign*r->price;
    for (int i = 0; i < 6 && r->needs[i].did; ++i) {
        ToyInput item = r->needs[i];
        int food = normal(item.did);
        if (food >= 0) d->kitchen.stock[food] += sign*item.amount;
        else k->stock[toy_recipe(item.did)-toy_recipes] += sign*item.amount;
    }
}

static bool can_start(const ToyKitchen *k, const FirstDay *d, const ToyAccess *a, const ToyRecipe *r)
{
    if (!r || !a->open[r->station] || k->batch[r->station].did ||
        (r->source == 9046 && !a->lesson) || (recipe_bit(r->did) & ~k->learned) ||
        (r->did != TOY_BRITTLE && town_level(d->kitchen.xp).number < r->level) ||
        (r->station == TOY_BAKERY && !day_built(d,BAKERY_LOT)) ||
        (r->station == TOY_JUICE && !day_built(d,JUICE_LOT)) ||
        a->coins_held < 0 || d->kitchen.coins < a->coins_held ||
        d->kitchen.coins-a->coins_held < r->price || stack_room(k,r) < 1) return false;
    if (r->station >= TOY_TREE) {
        // Check the placement XP and its level reward against the post-purchase balance.
        FirstDay preview = *d;
        preview.kitchen.coins -= r->price;
        return day_can_credit(&preview,(Payout){.xp=1});
    }
    return inputs_fit(k,d,a,r,false);
}

bool toy_can_start(const ToyKitchen *k, const FirstDay *d, const ToyAccess *a, int did)
{
    return active(k,d,a) && can_start(k,d,a,toy_recipe(did));
}

static ToyResult batch_action(ToyKitchen *k, FirstDay *d, const ToyAccess *a, ToyAction action)
{
    const ToyRecipe *r = toy_recipe(action.did);
    if (!r || action.unit || !a->open[r->station]) return (ToyResult){0};
    ToyBatch *job = &k->batch[r->station];
    bool plant = r->station >= TOY_TREE;
    ToyResult result = {.status=TOY_DONE};
    if (action.verb == TOY_START) {
        if (!can_start(k,d,a,r)) return (ToyResult){0};
        change_inputs(k,d,r,-1);
        if (plant) {
            result.paid.xp = 1;
            day_credit(d,result.paid);
            grow(k,d,r);
        } else *job = (ToyBatch){r->did,toy_ticks(r->did)};
    } else if (job->did != action.did) return (ToyResult){0};
    else if (action.verb == TOY_CANCEL) {
        if (plant || !job->ticks || d->kitchen.coins > INT_MAX-r->price ||
            !inputs_fit(k,d,a,r,true)) return (ToyResult){0};
        change_inputs(k,d,r,1);
        *job = (ToyBatch){0};
    } else if (action.verb == TOY_COLLECT && !job->ticks) {
        result.count = plant ? k->fruit[r->station-TOY_TREE] : 1;
        result.paid.xp = r->xp;
        if (toy_stock(k,r->did) > UINT8_MAX-result.count || !day_credit(d,result.paid))
            return (ToyResult){0};
        k->stock[r-toy_recipes] += result.count;
        if (plant) grow(k,d,r);
        else *job = (ToyBatch){0};
    } else return (ToyResult){0};
    return result;
}

static ToyResult handoff(ToyKitchen *k, const ToyAccess *a, ToyAction action)
{
    if (action.did || k->owed_dish || k->irritable) return (ToyResult){0};
    if (a->cheer_quest == 2084 && !k->wave && elf(action.unit))
        k->irritable = elf(action.unit);
    else if (a->cheer_quest == 2086 && k->wave == 1 && !action.unit)
        k->irritable = ALL_ELVES;
    else return (ToyResult){0};
    ++k->wave;
    return (ToyResult){.status=TOY_DONE};
}

// Table 103: one three-percent interval per still-missing dish. A served
// discovery is already learned and therefore never among its own candidates.
static int discover(ToyKitchen *k, const FirstDay *d)
{
    int missing[TOY_DISCOVERIES], count = 0;
    for (int i = 0; i < TOY_DISCOVERIES; ++i)
        if (!(k->learned & (1u << i))) missing[count++] = discoveries[i];
    int index = k->misses == 2 ? draw(k,d,count) : draw(k,d,100)/3;
    return index < count ? missing[index] : 0;
}

static void roll_order(ToyKitchen *k, const FirstDay *d, ToyAction action)
{
    k->owed_unit = action.unit;
    k->owed_dish = action.did;
    if (qualifies(k,action.did)) k->owed_recipe = discover(k,d);
    // Table 104 includes Cheer even though its ordinary wish pay is suppressed.
    unsigned group = draw(k,d,100), value = draw(k,d,100);
    if (group < 97) k->owed_bonus = value < 23 ? 1 : value < 55 ? 2 : 3;
    else k->owed_bonus = value < 66 ? 4 : 5;
}

static ToyResult serve(ToyKitchen *k, FirstDay *d, const ToyAccess *a, ToyAction action)
{
    const ToyRecipe *r = toy_recipe(action.did);
    if (action.unit != a->unit || !accepts(k,action.unit,r) || !toy_stock(k,action.did) ||
        (action.did != TOY_CHEER && action.did != a->wish) ||
        (action.unit == TOY_KRABS && !day_present(d,KRABS)) ||
        (k->owed_dish && (k->owed_dish != action.did || k->owed_unit != action.unit)))
        return (ToyResult){0};
    if (!k->owed_dish) roll_order(k,d,action);
    Payout pay = bonuses[action.unit == TOY_KRABS][k->owed_bonus];
    pay.coins = r->coins;
    if (action.did != TOY_CHEER) ++pay.xp;
    if (!day_credit(d,pay)) return (ToyResult){.status=TOY_OWED};

    --k->stock[r-toy_recipes];
    if (action.did == TOY_CHEER) k->irritable &= ~elf(action.unit);
    int learned = k->owed_recipe;
    if (learned) {
        k->learned |= recipe_bit(learned);
        k->misses = 0;
    } else if (qualifies(k,action.did)) ++k->misses;
    k->owed_dish = k->owed_unit = k->owed_recipe = k->owed_bonus = 0;
    return (ToyResult){TOY_DONE,1,learned,pay};
}

ToyResult toy_act(ToyKitchen *k, FirstDay *d, const ToyAccess *a, ToyAction action)
{
    if (!active(k,d,a) || k->serial != action.serial) return (ToyResult){0};
    ToyResult result;
    if (action.verb == TOY_SERVE) result = serve(k,d,a,action);
    else if (action.verb == TOY_HANDOFF) result = handoff(k,a,action);
    else result = batch_action(k,d,a,action);
    if (result.status == TOY_DONE) ++k->serial;
    return result;
}
