#include "core/city_internal.h"
#include "core/expansion.h"
#include "core/level.h"

// Trees.csv (level, rent time and product odds), ItemIdentities.csv (gold).
const TreeDef tree_defs[TREE_TYPES] = {
    [APPLE_TREE-APPLE_TREE]  = {APPLE,       14, 1100, 10800},
    [ORANGE_TREE-APPLE_TREE] = {FOOD_ORANGE,  6,  600,  1200},
    [LEMON_TREE-APPLE_TREE]  = {LEMON,       17, 2500, 21600},
    [LIME_TREE-APPLE_TREE]   = {FOOD_LIME,   19, 3600, 36000}
};

int day_trees(const FirstDay *day, int kind)
{
    int count = 0;
    for (int i = 0; i < TREE_LIMIT && day->trees[i].kind; ++i)
        if (kind == -1 || day->trees[i].kind == kind) ++count;
    return count;
}

bool day_grows(const FirstDay *day, int kind)
{
    for (int i = 0; i < TREE_LIMIT && day->trees[i].kind; ++i)
        if (day->trees[i].kind == kind) return true;
    return false;
}

int day_tree_at(const FirstDay *day, Cell cell)
{
    for (int i = 0; i < TREE_LIMIT && day->trees[i].kind; ++i)
        if (day->trees[i].x == cell.x && day->trees[i].y == cell.y) return i;
    return -1;
}

int day_tree_limit(const FirstDay *day, int kind)
{
    if (!orchard_kind(kind) || !day_built(day,MARKET_LOT)) return 0;
    int levels = town_level(day->kitchen.xp).number - tree_defs[kind-APPLE_TREE].level;
    if (levels < 0) return 0;
    int limit = 1 + levels/2;
    return limit < STORY_TREES_PER_KIND ? limit : STORY_TREES_PER_KIND;
}

bool city_orchard(const FirstDay *day)
{
    if (!day) return false;
    int counts[TREE_TYPES] = {0};
    for (int i = 0; i < TREE_LIMIT && day->trees[i].kind; ++i) {
        int kind = day->trees[i].kind;
        if (orchard_kind(kind) && ++counts[kind-APPLE_TREE] > STORY_TREES_PER_KIND) return true;
    }
    return false;
}

bool orchard_valid(const FirstDay *day)
{
    int n = day_trees(day,-1);
    if ((n == 0) != (day->tree_seed == 0) || day->tree_seed > INT32_MAX) return false;
    int counts[TREE_TYPES] = {0};
    TownCoverage trees = {0};
    for (int i = 0; i < TREE_LIMIT; ++i) {
        FruitTree t = day->trees[i];
        if (i >= n) {
            if (t.kind || t.x || t.y || t.ticks || t.yield) return false;
            continue;
        }
        Cell at = {t.x,t.y};
        if (!orchard_kind(t.kind) || t.yield < 2 || t.yield > 6 ||
            t.ticks < 0 || t.ticks > tree_defs[t.kind-APPLE_TREE].seconds * SIM_HZ ||
            !day_layout_cell(day,at) || (town_mark_cell(&trees,at) && day_tree_at(day,at) != i))
            return false;
        ++counts[t.kind-APPLE_TREE];
    }
    // The City save checks civilian progress once its households are available.
    bool expanded = false;
    for (int i = 0; i < TREE_TYPES; ++i) {
        int story = day_tree_limit(day,APPLE_TREE+i);
        if (counts[i] <= story) continue;
        if (story != STORY_TREES_PER_KIND || counts[i] > TREES_PER_KIND) return false;
        expanded = true;
    }
    return !expanded || day_housing_status(day) == HOUSING_READY;
}

static void grow(FirstDay *day, FruitTree *tree)
{
    // Independent 31-bit stream. Reserve zero for towns without an orchard.
    unsigned seed = day->tree_seed;
    if (!seed) seed = day->random ^ 0x9e3779b9u;
    do {
        seed = (seed * 1103515245u + 12345u) & INT32_MAX;
    } while (!seed);
    day->tree_seed = seed;
    int roll = (int)(((uint64_t)seed * 100) >> 31);
    tree->yield = 2 + (roll >= 45) + (roll >= 70) + (roll >= 85) + (roll >= 95);
    tree->ticks = tree_defs[tree->kind-APPLE_TREE].seconds * SIM_HZ;
}

bool orchard_plant(FirstDay *day, Object tree)
{
    return orchard_plant_next(NULL,day,tree,day);
}

bool orchard_plant_next(const City *city, const FirstDay *day, Object tree, FirstDay *next)
{
    if (!day || !next || !orchard_kind(tree.kind)) return false;
    if (city && (!city->attached || city->story != day || next == day)) return false;
    if (!city && city_orchard(day)) return false;
    int slot = day_trees(day,-1);
    if (slot >= city_orchard_capacity(city,day) ||
        day_trees(day,tree.kind) >= city_tree_limit(city,day,tree.kind))
        return false;
    int price = tree_defs[tree.kind-APPLE_TREE].price;
    if (day->kitchen.coins < price) return false;
    *next = *day;
    next->kitchen.coins -= price;
    if (!day_credit(next,(Payout){.xp=1})) {
        next->kitchen.coins += price;
        return false;
    }
    next->trees[slot] = (FruitTree){tree.kind,tree.x,tree.y,0,0};
    grow(next,&next->trees[slot]);
    return true;
}

bool orchard_step(FirstDay *day, int ticks)
{
    if (ticks <= 0) return false;
    bool ready = false;
    for (int i = 0; i < TREE_LIMIT && day->trees[i].kind; ++i) {
        FruitTree *tree = &day->trees[i];
        if (!tree->ticks) continue;
        tree->ticks = ticks >= tree->ticks ? 0 : tree->ticks - ticks;
        ready |= !tree->ticks;
    }
    return ready;
}

bool day_harvest_tree(FirstDay *day, int slot)
{
    return city_harvest_tree(NULL,day,slot);
}

bool city_harvest_tree(const City *city, FirstDay *day, int slot)
{
    if (!day || (city && (!city->attached || city->story != day)) ||
        slot < 0 || slot >= TREE_LIMIT || !orchard_valid(day)) return false;
    FruitTree *tree = &day->trees[slot];
    if (!tree->kind || tree->ticks) return false;
    int food = tree_defs[tree->kind-APPLE_TREE].food;
    if (day->kitchen.stock[food] > city_stock_limit(city,day,food) - tree->yield ||
        !day_credit(day,(Payout){.xp=1})) return false;
    day->kitchen.stock[food] += tree->yield;
    grow(day,tree);
    return true;
}
