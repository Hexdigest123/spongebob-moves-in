#include "core/drops.h"
#include "core/branches.h"
#include "core/counter.h"
#include "core/level.h"
#include "core/selling.h"

#include <limits.h>
#include <stdlib.h>

// Each column is a share of the entire roll, even when a group is empty.
static const int shares[DROP_GROUPS] = {
    [DROP_MONEY]=50, [DROP_RAW]=32, [DROP_INGREDIENT]=10, [DROP_SIMPLE]=7, [DROP_SPECIAL]=1
};

const char *drop_name(int item)
{
    return item == DROP_COINS ? "10 coins" : item == DROP_WOOD ? "Driftwood" :
           item == DROP_PART ? "Robot part" : recipes[item].name;
}

DropGroup drop_group(int item)
{
    if (item == DROP_COINS) return DROP_MONEY;
    if (item == DROP_WOOD) return DROP_RAW;
    if (item == DROP_PART || gift_item(item)) return DROP_SPECIAL;
    const Recipe *r = &recipes[item];
    if (r->station == FARM || r->station == FRUIT || r->station == POTS) return DROP_RAW;
    // Plain juices and cake base are ingredients despite their sale price.
    // A meal like Toast or a Krabby Patty remains a dish even in another recipe.
    if (!wish_food(item)) {
        for (int i = 0; i < FOOD_COUNT; ++i)
            if (recipes[i].needs[item]) return DROP_INGREDIENT;
    }
    if (r->station == JUICER) {
        int fruit = 0;
        for (int i = 0; i < FOOD_COUNT; ++i) {
            if (!r->needs[i]) continue;
            if (recipes[i].station != FRUIT) { fruit = 0; break; }
            ++fruit;
        }
        if (fruit == 1) return DROP_INGREDIENT;
    }
    return sale_unit_price(item) < sale_unit_price(BURGER) ? DROP_SIMPLE : DROP_SPECIAL;
}

static bool available(const FirstDay *d, int item)
{
    if (item == DROP_COINS) return true;
    // The first four pieces are a single tutorial pickup.
    if (item == DROP_WOOD) return d->finds.driftwood >= 4;
    if (item == DROP_PART) return day_built(d,CHUM_LOT);
    if ((unsigned)item >= FOOD_COUNT || !day_built(d,PINEAPPLE_LOT) || !day_recipe(d,item)) return false;
    if (gift_item(item) && !day_built(d,FIRST_POT)) return false;
    return orchard_only(item) || day_slots(d,recipes[item].station) > 0;
}

// Only new offers require these milestones. A waiting pickup from an
// earlier release is still the player's, even before the first collection.
static bool earned(const FirstDay *d, int item)
{
    if (item == DROP_PART) return d->lab_done > 0;
    if (item == JELLIED_TOAST) return d->jelly_toast_made;
    if (item == CHUM_BURGER) return d->chum_made;
    if (item == KELP_SHAKE) return d->shakes_made >= 2;
    if (item == FOOD_KELP || (item >= 0 && recipes[item].needs[FOOD_KELP]))
        return d->kelp_harvests > 0;
    return true;
}

DropTable drop_table(const FirstDay *d)
{
    DropTable table = {0};
    for (int i = DROP_PART; i < FOOD_COUNT; ++i) {
        if (!available(d,i) || !earned(d,i)) continue;
        DropGroup group = drop_group(i);
        table.items[group][table.count[group]++] = i;
    }
    return table;
}

int drop_roll(const DropTable *table, uint32_t roll)
{
    // Partition a single uniform 32-bit draw, then subdivide its interval.
    uint64_t point = (uint64_t)roll*100;
    for (int group = 0; group < DROP_GROUPS; ++group) {
        uint64_t width = (uint64_t)shares[group]<<32;
        if (point < width) {
            int n = table->count[group];
            return n ? table->items[group][point*n/width] : DROP_COINS;
        }
        point -= width;
    }
    return DROP_COINS;
}

int drop_count(const FirstDay *d)
{
    int n = 0;
    for (int i = 0; i < DROP_LIMIT; ++i) n += d->drops[i].id != 0;
    return n;
}

int drop_slot(const FirstDay *d, int id)
{
    for (int i = 0; i < DROP_LIMIT; ++i)
        if (d->drops[i].id == id) return i;
    return -1;
}

static bool free_cell(const FirstDay *d, const Town *town, const City *city, Cell at, int except)
{
    if (city ? !city_owned(city,at) || city_at(city,at) || city_obstacle(city,at)
             : !day_world_cell(d,at) || town_at(town,footprints,at) >= 0) return false;
    if (day_find_at(d,at) >= 0 || day_clearing(d,at,0) >= 0 || day_clearing(d,at,1) >= 0 ||
        (town_inside(at) && day_cake_parts(d,town,at)))
        return false;
    for (int i = 0; i < DROP_LIMIT; ++i) {
        StreetDrop a = d->drops[i];
        if (i != except && a.id && !a.stored && a.at.x == at.x && a.at.y == at.y) return false;
    }
    return true;
}

// Streets and planks are legal. Search actual parcels, never the bounding
// rectangle of a long, thin City. Ties use row and column, independent of load order.
static bool nearest(const FirstDay *d, const Town *town, const City *city, int slot, Cell *at)
{
    if ((city || town_inside(*at)) && free_cell(d,town,city,*at,slot)) return true;
    Cell result = *at;
    int64_t best = INT64_MAX;
    size_t parcels = city ? city_parcel_count(city) : 16;
    for (size_t i = 0; i < parcels; ++i) {
        Cell p = {(int)(i%4)*DAY_EDGE,(int)(i/4)*DAY_EDGE};
        if (city && !city_parcel_origin(city,i,&p)) continue;
        int64_t dx = (int64_t)at->x-p.x, dy = (int64_t)at->y-p.y;
        int64_t edge = DAY_EDGE-1;
        if ((dx < 0 ? -dx : dx > edge ? dx-edge : 0) +
            (dy < 0 ? -dy : dy > edge ? dy-edge : 0) > best) continue;
        for (int y = 0; y < DAY_EDGE; ++y)
            for (int x = 0; x < DAY_EDGE; ++x) {
                Cell c = {p.x+x,p.y+y};
                int64_t dist = llabs((int64_t)c.x-at->x)+llabs((int64_t)c.y-at->y);
                if (dist > best || (dist == best && (c.y > result.y || (c.y == result.y && c.x >= result.x))))
                    continue;
                if (!free_cell(d,town,city,c,slot)) continue;
                best = dist;
                result = c;
            }
    }
    *at = result;
    return best != INT64_MAX;
}

bool drops_valid(const FirstDay *d, const Town *town, const City *city)
{
    StreetSupply s = d->supply;
    if (s.kelp < 0 || s.fries < 0 || s.shakes < 0 || (unsigned)s.parts > PARTS_LIMIT ||
        (unsigned)s.toast > DROP_LIMIT || (unsigned)s.chum > DROP_LIMIT ||
        (s.kelp && !day_recipe(d,FOOD_KELP)) || (s.fries && !day_recipe(d,KELP_FRIES)) ||
        (s.shakes && !day_recipe(d,KELP_SHAKE)) || (s.parts && !day_built(d,CHUM_LOT)) ||
        (s.toast && (!day_recipe(d,JELLIED_TOAST) || d->jelly_toast_made)) ||
        (s.chum && (!day_recipe(d,CHUM_BURGER) || d->chum_made))) return false;
    for (int i = 0; i < DROP_LIMIT; ++i) {
        StreetDrop a = d->drops[i];
        if (!a.id) {
            if (a.item || a.at.x || a.at.y || a.stored) return false;
            continue;
        }
        // A recipe can come from another optional part. Check its unlock
        // with the complete town, not the stripped legacy image.
        if (a.id < 0 || drop_slot(d,a.id) != i || a.item < DROP_PART || a.item >= FOOD_COUNT ||
            !day_world_cell(d,a.at) || (city && !city_owned(city,a.at)) ||
            (town && (!available(d,a.item) || (!a.stored && !free_cell(d,town,city,a.at,i)))))
            return false;
    }
    return true;
}

bool drops_resettle(FirstDay *d, const Town *town, const City *city)
{
    bool changed = false;
    for (int i = 0; i < DROP_LIMIT; ++i) {
        StreetDrop *a = &d->drops[i];
        if (!a->id) continue;
        Cell at = a->at;
        bool stored = !nearest(d,town,city,i,&at);
        changed |= stored != a->stored || at.x != a->at.x || at.y != a->at.y;
        a->at = at;
        a->stored = stored;
    }
    return changed;
}

// Preview one unit, both when it lands and when it's collected. Never call
// a production collection hook: only the source of the stock changes.
static bool add_item(FirstDay *next, const FirstDay *d, const City *city, int item)
{
    *next = *d;
    if (item == DROP_WOOD) {
        if (d->finds.driftwood == INT_MAX) return false;
        ++next->finds.driftwood;
        return true;
    }
    if (item == DROP_PART) {
        if (d->robot_parts >= PARTS_LIMIT-(d->lab_ticks != 0)) return false;
        ++next->robot_parts;
        ++next->supply.parts;
        return true;
    }
    int held = counter_held(city,item);
    if (d->kitchen.stock[item] >= city_stock_limit(city,d,item)-held) return false;
    ++next->kitchen.stock[item];
    StreetSupply *s = &next->supply;
    int *extra = item == FOOD_KELP ? &s->kelp : item == KELP_FRIES ? &s->fries :
                 item == KELP_SHAKE ? &s->shakes : NULL;
    if (extra && *extra == INT_MAX) return false;
    if (extra) ++*extra;
    if (item == JELLIED_TOAST && !d->jelly_toast_made) ++s->toast;
    if (item == CHUM_BURGER && !d->chum_made) ++s->chum;
    return true;
}

bool drop_offer(FirstDay *d, const Town *town, const City *city, Cell at, int id, uint32_t roll)
{
    if (!d || !town || (city && city_story(city) != d) || id <= 0 || drop_slot(d,id) >= 0) return false;
    int slot = drop_slot(d,0);
    if (slot < 0 || !nearest(d,town,city,slot,&at)) return false;
    DropTable table = drop_table(d);
    int item = drop_roll(&table,roll);
    FirstDay preview;
    if (item != DROP_COINS && !add_item(&preview,d,city,item)) item = DROP_COINS;
    d->drops[slot] = (StreetDrop){id,item,at,false};
    return true;
}

bool drop_claim(FirstDay *d, const City *city, int id, int *paid)
{
    if (!d || id <= 0 || (city && city_story(city) != d)) return false;
    int slot = drop_slot(d,id);
    if (slot < 0 || !day_valid(d)) return false;
    int item = d->drops[slot].item;
    if (!available(d,item)) return false;
    FirstDay next;
    if (item == DROP_COINS || !add_item(&next,d,city,item)) {
        item = DROP_COINS;
        next = *d;
        if (!day_credit(&next,(Payout){DROP_VALUE,0,0})) return false;
    }
    next.drops[slot] = (StreetDrop){0};
    if (!day_valid(&next)) return false;
    *d = next;
    if (paid) *paid = item;
    return true;
}
