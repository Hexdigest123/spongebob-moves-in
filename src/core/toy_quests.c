#include "core/toy_quests.h"

#include "core/daily.h"
#include "core/level.h"
#include "core/season.h"

// Dialogs.csv 590–771, in file order. The two inserted pairs do not sort
// numerically. A character row, a quest row and an episode row are distinct.
const ToyGoal toy_goals[TOY_GOALS] = {
    {2064,2065,604,605}, {2066,2067,614,615}, {2068,2069,623,624},
    {2070,2071,634,635}, {2072,2073,637,638}, {2074,2075,640,641},
    {2076,2077,643,644}, {2078,2079,646,647}, {2080,2081,652,653},
    {2080999,2081999,657,658},
    {2082,2083,664,665}, {2084,2085,670,671}, {2086,2087,674,675},
    {2088,2089,682,683}, {2090,2091,685,686}, {2092,2093,688,689},
    {2092111,2093111,690,691},
    {2094,2095,703,704}, {2096,2097,709,710}, {2098,2099,723,724},
    {2100,2101,729,730}, {2102,2103,742,743}
};

const ToyGroup toy_groups[TOY_GROUPS] = {
    {2064,590,602,2064,1}, {2066,606,613,2066,1}, {2068,616,622,2068,1},
    {2070,626,632,2070,1}, {2072,636,636,2072,1}, {2074,639,639,2074,1},
    {2076,642,642,2076,1}, {2078,645,645,2078,1}, {2080,648,651,2080,1},
    {2080999,654,656,2080999,1}, {2081999,659,659,2082,1}, {2082,661,662,2082,2},
    {2084,666,669,2084,1}, {2086,672,673,2086,1}, {2088,676,681,2088,1},
    {2090,684,684,2090,1}, {2092,687,687,2092,1}, {2094,692,702,2094,1},
    {2096,705,708,2096,1}, {2098,711,722,2098,1}, {2100,725,728,2100,1},
    {2102,731,741,2102,1}, {2103,744,757,2102,12}, {2104,759,770,2102,26},
    {2105,771,771,2102,38}
};

const ToyEpisode toy_episodes[TOY_EPISODES] = {
    {603,625,20075,25,25}, {633,660,20081,15,25}, {663,758,20085,15,25}
};

// CharacterBuildings 33–34, RentOnlyBuildings 3–4, Decorations 113–117,
// Trees 1–2. Prices are desktop coins. Plant fees and XP belong to toy_act.
const ToySite toy_sites[TOY_SITES] = {
    {9042,2064,1500,4,5,false, 2,4,8,{60,5,0}},
    {9043,2066,700,24,5,false, 3,1,24,{120,10,0}},
    {TOY_CAFE_SITE,2068,1500,6,5,true, 3,1,12,{105,6,0}},
    {20068,2076,70,0,1,true, 1,2,0,{0}},
    {10010,2080,900,0,1,false, 1,1,0,{0}},
    {10011,2092111,900,0,1,false, 1,1,0,{0}},
    {20069,2094,50,0,1,true, 1,2,0,{0}},
    {20070,2094,150,0,1,true, 1,2,0,{0}},
    {20071,2094,50,0,1,true, 1,2,0,{0}},
    {9047,2098,1200,24,25,true, 2,1,24,{180,10,0}},
    {20072,2102,900,0,1,true, 1,2,0,{0}}
};

const ToyGroup *toy_group(int row)
{
    for (int i = 0; i < TOY_GROUPS; ++i)
        if (row >= toy_groups[i].first && row <= toy_groups[i].last) return &toy_groups[i];
    return NULL;
}

static int first_line(int scene)
{
    for (int i = 0; i < TOY_GROUPS; ++i)
        if (toy_groups[i].scene == scene) return toy_groups[i].first;
    return 0; // 2092111 has a title and no speaker
}

static int index_of(int goal)
{
    for (int i = 0; i < TOY_GOALS; ++i)
        if (toy_goals[i].start == goal) return i;
    return -1;
}

static bool reached(const ToyQuests *q, int goal)
{
    return index_of(q->goal) >= index_of(goal);
}

int toy_site_slot(int did)
{
    for (int i = 0; i < TOY_SITES; ++i)
        if (toy_sites[i].did == did) return i;
    return -1;
}

int toy_site_bit(int did)
{
    int slot = toy_site_slot(did);
    return slot < 0 ? 0 : 1 << slot;
}

static bool stands(const ToyQuests *q, int did)
{
    return q->placed & q->built & toy_site_bit(did);
}

bool toy_orders_finished(const ToyQuests *q, ToyPendingOrders *pending)
{
    ToyPendingOrders orders = {0};
    if (q) {
        orders.delivery = q->kitchen.owed_dish;
        orders.recipient = q->kitchen.owed_unit;
        // Even a zero-price recipe can hold paid inputs or town stock.
        // Only the tree and bush repeat indefinitely.
        for (int i = 0; i < TOY_TREE; ++i) {
            ToyBatch batch = q->kitchen.batch[i];
            if (!batch.did) continue;
            orders.batches |= 1u << i;
            if (!batch.ticks) orders.ready |= 1u << i;
        }
        // The café is the only kitchen site that can go into storage.
        if (!stands(q,TOY_CAFE_SITE)) orders.stored = orders.batches & (1u << TOY_CAFE);
    }
    if (pending) *pending = orders;
    return q && !orders.batches && !orders.delivery;
}

static int request(const ToyQuests *q, int unit);

static bool kitchen_valid_for_goal(const ToyQuests *q)
{
    const ToyKitchen *k = &q->kitchen;
    if (!reached(q,2070)) {
        if (k->serial || k->random) return false;
        for (int i = 0; i < TOY_PRODUCTS; ++i)
            if (k->stock[i]) return false;
        for (int i = 0; i < TOY_STATIONS; ++i)
            if (k->batch[i].did) return false;
    }
    if (k->owed_dish && (q->line || k->owed_dish != request(q,k->owed_unit))) return false;
    if (stands(q,10010) != (k->batch[TOY_TREE].did != 0) ||
        stands(q,10011) != (k->batch[TOY_BUSH].did != 0) ||
        reached(q,2092111) != (k->learned == TOY_ALL) ||
        (!reached(q,2092) && (k->learned || k->misses))) return false;
    if (q->goal == 2084) return !k->wave || (!q->line && k->wave == 1 && k->irritable);
    if (q->goal == 2086)
        return (k->wave == 1 && !k->irritable) || (!q->line && k->wave == 2 && k->irritable);
    return k->wave == (reached(q,2088) ? 2 : 0) && !k->irritable;
}

bool toy_quests_valid(const ToyQuests *q)
{
    if (!q || !toy_valid(&q->kitchen) || q->phase > TOY_RETIRED || q->quiet > TOY_QUIET ||
        q->owned >= (1 << TOY_SITES) || ((q->built | q->placed) & ~q->owned) ||
        q->earned > 7 || ((q->paid | q->given) & ~q->earned) || !kitchen_valid_for_goal(q))
        return false;
    if (q->phase == TOY_NEW)
        return !q->goal && !q->line && !q->reading && !q->opened && !q->owned &&
               !q->earned && !q->count && !q->build_ticks && !q->quiet;
    int step = index_of(q->goal);
    if (step < 0 || !daily_date(q->opened) || q->opened%10000 != season_defs[SEASON_WINTER].opens ||
        q->count > (q->goal == 2082 ? 4 : q->goal == 2088 ? 1 : 0)) return false;
    if (q->line && q->count) return false;
    if (q->reading && (q->quiet || q->phase == TOY_PAUSED ||
        (q->reading != q->line && !(q->phase == TOY_TIMEOUT && q->reading == 771)))) return false;
    const ToyGroup *g = toy_group(q->line);
    if (g && q->line != g->first && q->reading != q->line) return false;
    if (q->phase == TOY_CAPTURED || q->phase == TOY_RETIRED) {
        if (q->goal != 2102 || !toy_orders_finished(q,NULL)) return false;
        if (q->phase == TOY_RETIRED) {
            if (q->line || !(q->built & toy_site_bit(TOY_DOLL))) return false;
        } else if (!stands(q,TOY_DOLL) || !g || (g->scene != 2103 && g->scene != 2104)) return false;
    } else if (q->line && (!g || (g->scene != q->goal &&
               !(q->goal == 2080999 && g->scene == 2081999)))) return false;
    int earned = reached(q,2082) ? 3 : reached(q,2070) ? 1 : 0;
    if (q->phase == TOY_RETIRED || (g && g->scene == 2104)) earned |= 4;
    if (q->earned != earned) return false;
    int building = 0;
    for (int i = 0; i < TOY_SITES; ++i) {
        const ToySite *site = &toy_sites[i];
        int bit = 1 << i, at = index_of(site->goal);
        if (step > at && !(q->built & bit)) return false;
        if (!(q->owned & bit)) continue;
        if (at > step || (step == at && g && g->scene == q->goal) ||
            (!site->stashable && !(q->placed & bit))) return false;
        if (!(q->built & bit)) {
            if (!site->minutes || at != step || !(q->placed & bit)) return false;
            building = site->minutes*60*SIM_HZ;
        }
    }
    return q->build_ticks <= building;
}

static bool opening(const ToyWorld *w, int slot, int kind)
{
    const Object *o = &w->town->objects[slot];
    Cell at = w->day->opening[slot];
    return o->kind == kind && o->x == at.x && o->y == at.y;
}

bool toy_prerequisites(const ToyWorld *w)
{
    if (!w || !w->day || !w->town || w->town->count < DAY_OPENING ||
        (w->city && city_story(w->city) != w->day)) return false;
    const FirstDay *d = w->day;
    return town_level(d->kitchen.xp).number >= 8 && day_present(d,SPONGEBOB) &&
           day_present(d,PATRICK) && day_present(d,KRABS) && day_built(d,BAKERY_LOT) &&
           opening(w,0,KRUSTY_KRAB) && opening(w,2,SEED_SHOP);
}

static bool winter(const ToyWorld *w)
{
    return w && w->day && w->left > 0 && w->day->season.id == SEASON_WINTER &&
           daily_date(w->day->season.opened) &&
           w->day->season.opened%10000 == season_defs[SEASON_WINTER].opens &&
           w->today >= w->day->season.opened && season_days_left(w->day,w->today) > 0;
}

static bool waiting(const ToyWorld *w)
{
    return w->priority || season_untold(w->day);
}

static bool available(const ToyQuests *q, const ToyWorld *w)
{
    return q->phase == TOY_ACTIVE && winter(w) && q->opened == w->day->season.opened &&
           toy_prerequisites(w);
}

static bool interactive(const ToyQuests *q, const ToyWorld *w)
{
    return available(q,w) && !q->line && !q->reading && !w->covered && !waiting(w);
}

static bool property_controls(const ToyQuests *q, const ToyWorld *w)
{
    // A paused line belongs to the next winter. Timeout and reunion scenes
    // still waiting to play keep the street locked until acknowledged.
    if (q->phase == TOY_PAUSED || q->phase == TOY_RETIRED)
        return q->built && !q->reading && !w->covered && !waiting(w);
    return interactive(q,w);
}

void toy_interrupt(ToyQuests *q)
{
    if (!q) return;
    ++q->revision;
    q->chase = TOY_HIDDEN;
    q->target = 0;
}

void toy_sync(ToyQuests *q, const ToyWorld *w)
{
    if (!q || q->phase == TOY_NEW || !w || !w->day) return;
    const FirstDay *d = w->day;
    int gates = toy_prerequisites(w) | (winter(w) << 1) | (w->covered << 2) |
                (waiting(w) << 3) | (day_idle(d,KRABS) << 4) | (day_idle(d,SPONGEBOB) << 5) |
                (day_idle(d,PATRICK) << 6) | (day_built(d,JUICE_LOT) << 7);
    if (q->date != w->today || gates != q->gates) {
        toy_interrupt(q);
        q->date = w->today;
        q->gates = gates;
    }
    // A clock rewind can suspend play but cannot forfeit a still-open year.
    if (q->phase == TOY_ACTIVE && (d->season.id != SEASON_WINTER ||
        d->season.opened != q->opened || d->season.over || d->season.closed ||
        (daily_date(w->today) && w->today >= q->opened && !winter(w)))) {
        q->phase = TOY_TIMEOUT;
        toy_interrupt(q);
    }
}

static void enter(ToyQuests *q, int goal)
{
    q->goal = goal;
    q->line = first_line(goal);
    q->count = 0;
    toy_interrupt(q);
}

static void check_placement(ToyQuests *q, FirstDay *day);

bool toy_begin(ToyQuests *q, const ToyWorld *w)
{
    if (!toy_quests_valid(q) || !winter(w) || !toy_prerequisites(w) || waiting(w) || w->covered ||
        (q->phase != TOY_NEW && q->phase != TOY_PAUSED) || w->day->season.opened <= q->opened ||
        !day_idle(w->day,SPONGEBOB) || !day_idle(w->day,PATRICK) || !day_idle(w->day,KRABS)) return false;
    if (q->phase == TOY_NEW) enter(q,toy_goals[0].start);
    q->phase = TOY_ACTIVE;
    q->opened = w->day->season.opened;
    toy_interrupt(q);
    toy_sync(q,w);
    check_placement(q,w->day); // A free restoration during the pause may meet the open goal.
    return true;
}

ToyPress toy_press(ToyQuests *q, const ToyWorld *w)
{
    toy_sync(q,w);
    if (!q || !w || !w->day || w->covered || (!q->reading && !property_controls(q,w)))
        return (ToyPress){0};
    return (ToyPress){q->revision,q->kitchen.serial,q->readiness};
}

static bool same_revision(ToyQuests *q, const ToyWorld *w, ToyPress press)
{
    toy_sync(q,w);
    return q && w && w->day && !w->covered && press.revision && q->revision == press.revision &&
           q->kitchen.serial == press.serial;
}

static bool matches_control(ToyQuests *q, const ToyWorld *w, ToyPress press)
{
    return same_revision(q,w,press) && press.readiness == q->readiness;
}

bool toy_current(ToyQuests *q, const ToyWorld *w, ToyPress press)
{
    return matches_control(q,w,press) && interactive(q,w);
}

bool toy_property_current(ToyQuests *q, const ToyWorld *w, ToyPress press)
{
    return matches_control(q,w,press) && property_controls(q,w);
}

bool toy_settle(ToyQuests *q, FirstDay *day)
{
    if (!q || !day) return false;
    bool paid = false;
    for (int i = 0; i < TOY_EPISODES; ++i) {
        if (!((q->earned & ~q->paid) & (1 << i))) continue;
        const ToyEpisode *e = &toy_episodes[i];
        if (!day_credit(day,(Payout){.coins=e->coins,.xp=e->xp})) continue;
        q->paid |= 1 << i;
        paid = true;
    }
    return paid;
}

int toy_owed_prize(const ToyQuests *q, int episode)
{
    if (!q || (unsigned)episode >= TOY_EPISODES || !((q->earned & ~q->given) & (1 << episode)))
        return 0;
    return toy_episodes[episode].prize;
}

bool toy_claim(ToyQuests *q, int did, bool (*accept)(void *, int), void *context)
{
    if (!did || !accept) return false;
    for (int i = 0; i < TOY_EPISODES; ++i) {
        if (toy_owed_prize(q,i) != did) continue;
        q->given |= 1 << i; // A callback that refreshes the list must not see a second copy due.
        if (accept(context,did)) return true;
        q->given &= ~(1 << i);
        return false;
    }
    return false;
}

static void earn(ToyQuests *q, FirstDay *day, int episode)
{
    q->earned |= 1 << episode;
    toy_settle(q,day);
}

static void complete(ToyQuests *q, FirstDay *day)
{
    int next = index_of(q->goal)+1;
    if (q->goal == 2068) earn(q,day,0);
    if (q->goal == 2080999) q->line = first_line(2081999); // Fran before row 660
    else if (q->goal == 2102) {
        q->phase = TOY_CAPTURED;
        q->line = first_line(2103);
    } else enter(q,toy_goals[next].start);
}

int toy_speak(ToyQuests *q, const ToyWorld *w)
{
    toy_sync(q,w);
    if (!q || !w || !w->day || w->covered) return 0;
    if (q->reading) return q->reading; // Never replace an open exchange.
    if (q->quiet || waiting(w)) return 0;
    if (q->phase == TOY_TIMEOUT && q->line != 659) q->reading = first_line(2105);
    else if (q->phase == TOY_CAPTURED || q->line == 659 || (available(q,w) &&
             day_idle(w->day,SPONGEBOB) && day_idle(w->day,PATRICK) && day_idle(w->day,KRABS)))
        q->reading = q->line;
    if (q->reading) toy_interrupt(q);
    return q->reading;
}

bool toy_ack(ToyQuests *q, const ToyWorld *w, ToyPress press, int row)
{
    const ToyGroup *g = toy_group(row);
    if (!matches_control(q,w,press) || !g || q->reading != row) return false;
    toy_interrupt(q);
    if (row < g->last) {
        q->reading = q->line = row+1;
        return true;
    }
    q->reading = 0;
    q->quiet = TOY_QUIET;
    if (g->scene == 2105) {
        q->phase = TOY_PAUSED; // Keep the unheard line or open objective.
        return true;
    }
    q->line = 0;
    if (g->scene == 2081999) {
        earn(q,w->day,1);
        enter(q,2082);
    } else if (g->scene == 2103) {
        earn(q,w->day,2);
        q->line = first_line(2104);
    } else if (g->scene == 2104) q->phase = TOY_RETIRED;
    return true;
}

static ToyAccess stations(const ToyQuests *q, const ToyWorld *w)
{
    ToyAccess a = {.left=w->left, .city=w->city, .coins_held=w->coins_held,
                   .toast_held=w->toast_held, .apple_held=w->apple_held};
    a.open[TOY_APARTMENTS] = stands(q,9042) && reached(q,2084);
    a.open[TOY_CAFE] = stands(q,TOY_CAFE_SITE) && reached(q,2070);
    a.open[TOY_BAKERY] = reached(q,2072);
    a.open[TOY_GRILL] = reached(q,2080999);
    a.open[TOY_SEED] = reached(q,2088);
    a.open[TOY_JUICE] = day_built(w->day,JUICE_LOT) && reached(q,2092);
    a.open[TOY_TREE] = stands(q,TOY_CHESTNUTS);
    a.open[TOY_BUSH] = stands(q,TOY_CRANBERRIES);
    a.lesson = reached(q,2090);
    return a;
}

static void step_rent(ToyQuests *q, FirstDay *day, int64_t ticks)
{
    // One rent waits at zero until collection, even after a long absence.
    int standing = q->owned & q->placed & q->built;
    for (int i = 0; i < TOY_SITES; ++i) {
        ToyLot *lot = &day->toy_lots[i];
        if (!(standing & (1 << i)) || !toy_sites[i].rent_hours || lot->did != toy_sites[i].did ||
            !lot->placed || !lot->built || lot->rent <= 0) continue;
        if (ticks >= lot->rent) ++q->readiness;
        lot->rent = ticks >= lot->rent ? 0 : lot->rent-ticks;
    }
}

void toy_quest_step(ToyQuests *q, ToyWorld *w, int64_t ticks, bool free_map)
{
    toy_sync(q,w);
    if (!q || !w || !w->day || ticks <= 0) return;
    if (free_map && !q->reading && !w->covered && !waiting(w))
        q->quiet = ticks >= q->quiet ? 0 : q->quiet-ticks;
    if (available(q,w)) {
        ToyAccess a = stations(q,w);
        // A press on an unfinished batch must not become a pickup. A staged
        // shoulder hit and its callback still refer to the same target.
        if (toy_step(&q->kitchen,&a,ticks)) ++q->readiness;
        int64_t elapsed = w->left-a.left;
        if (q->build_ticks) {
            if (elapsed >= q->build_ticks) toy_interrupt(q);
            q->build_ticks = elapsed >= q->build_ticks ? 0 : q->build_ticks-elapsed;
            for (int i = 0; i < TOY_SITES; ++i) {
                ToyLot *lot = &w->day->toy_lots[i];
                if ((q->placed & (1 << i)) && lot->placed && !lot->built) lot->construction = q->build_ticks;
            }
        }
    }
    step_rent(q,w->day,ticks);
    // The calendar runs even while a station or the whole adventure is unavailable.
    w->left = ticks >= w->left ? 0 : w->left-ticks;
    toy_sync(q,w);
}

static bool visitor(int unit)
{
    return (unit >= TOY_FRAN && unit <= 3048) || unit == 3050;
}

static int request(const ToyQuests *q, int unit)
{
    if (q->goal == 2078) return unit == TOY_KRABS ? TOY_SNICKERDOODLES : 0;
    if (!visitor(unit)) return 0;
    switch (q->goal) {
    case 2074: case 2082: return TOY_SNICKERDOODLES;
    case 2080999: return TOY_ROASTED;
    case 2084: case 2086: return toy_irritable(&q->kitchen,unit) ? TOY_CHEER : 0;
    case 2090: case 2092: return TOY_BRITTLE;
    default: return 0;
    }
}

ToyAccess toy_orders(const ToyQuests *q, const ToyWorld *w, int unit)
{
    if (!q || !interactive(q,w)) return (ToyAccess){0};
    ToyAccess a = stations(q,w);
    // The final approach starts with empty work slots. Keep both previews
    // and commits closed to new batches until capture or a real interruption.
    if (q->goal == 2102 && q->chase != TOY_HIDDEN)
        for (int i = 0; i < TOY_TREE; ++i) a.open[i] = false;
    if (!stands(q,9043)) return a;
    const ToyKitchen *k = &q->kitchen;
    if (q->goal == 2084 || q->goal == 2086) a.cheer_quest = q->goal;
    if (unit == TOY_KRABS && !day_idle(w->day,KRABS)) return a;
    if (k->owed_dish && unit != k->owed_unit) return a;
    a.wish = request(q,unit);
    if (a.wish) a.unit = unit;
    return a;
}

bool toy_offer(const ToyQuests *q, const ToyWorld *w, int did)
{
    ToyAccess a = toy_orders(q,w,0);
    return a.left && toy_can_start(&q->kitchen,w->day,&a,did);
}

static bool collected(ToyQuests *q, int did)
{
    switch (q->goal) {
    case 2070: return did == TOY_CINNAMON;
    case 2072: return did == TOY_SNICKERDOODLES;
    case 2080: return did == TOY_CHESTNUTS;
    case 2088: return did == TOY_PEANUTS && ++q->count == 2;
    case 2092111: return did == TOY_CRANBERRIES;
    default: return false;
    }
}

static bool served(ToyQuests *q)
{
    // Only the exact request from this objective can reach this point.
    switch (q->goal) {
    case 2074: case 2078: case 2080999: case 2090: return true;
    case 2082: return ++q->count == 5;
    case 2084: case 2086: return !q->kitchen.irritable;
    case 2092: return q->kitchen.learned == TOY_ALL;
    default: return false;
    }
}

ToyResult toy_cook(ToyQuests *q, const ToyWorld *w, ToyPress press, ToyAction action)
{
    if (!toy_current(q,w,press) || action.serial != press.serial) return (ToyResult){0};
    ToyAccess a = toy_orders(q,w,action.unit);
    if (action.verb == TOY_SERVE && (!a.unit || a.wish != action.did)) return (ToyResult){0};
    ToyResult result = toy_act(&q->kitchen,w->day,&a,action);
    if (result.status == TOY_REFUSED) return result;
    toy_interrupt(q); // OWED also commits RNG and a pending request, without a new serial.
    if (result.status == TOY_DONE &&
        ((action.verb == TOY_COLLECT && collected(q,action.did)) ||
         (action.verb == TOY_SERVE && served(q)))) complete(q,w->day);
    return result;
}

static bool purchase(ToyQuests *q, const ToyWorld *w, const ToySite *site)
{
    FirstDay *d = w->day;
    if (w->coins_held < 0 || d->kitchen.coins < w->coins_held ||
        d->kitchen.coins-w->coins_held < site->coins) return false;
    d->kitchen.coins -= site->coins;
    if (site->minutes) q->build_ticks = site->minutes*60*SIM_HZ;
    else if (!day_credit(d,(Payout){.xp=site->xp})) {
        d->kitchen.coins += site->coins;
        return false;
    }
    return true;
}

static bool planted(ToyQuests *q, const ToyWorld *w, int did)
{
    ToyAccess a = stations(q,w);
    a.open[toy_recipe(did)->station] = true; // Confirmed legal placement
    ToyAction start = {TOY_START,did,0,q->kitchen.serial};
    return toy_act(&q->kitchen,w->day,&a,start).status == TOY_DONE;
}

static void check_placement(ToyQuests *q, FirstDay *day)
{
    if (q->phase != TOY_ACTIVE || q->line) return;
    // Plants need a harvest, the doll needs a catch, and most goals have
    // no placement requirement at all.
    bool required = false;
    for (int i = 0; i < TOY_SITES; ++i) {
        const ToySite *site = &toy_sites[i];
        if (site->goal != q->goal) continue;
        if (toy_plant(site->did) || site->did == TOY_DOLL || !stands(q,site->did)) return;
        required = true;
    }
    if (required) complete(q,day);
}

bool toy_site(ToyQuests *q, const ToyWorld *w, ToyPress press, ToyPlacement event, int did)
{
    bool edit = event == TOY_MOVE || event == TOY_STORE || event == TOY_RESTORE;
    if (edit ? !toy_property_current(q,w,press) : !toy_current(q,w,press)) return false;
    int slot = toy_site_slot(did);
    if (slot < 0) return false;
    const ToySite *site = &toy_sites[slot];
    int bit = 1 << slot;
    bool plant = toy_plant(did);
    switch (event) {
    case TOY_PURCHASE: case TOY_EXISTING: case TOY_IN_STORAGE:
        if (site->goal != q->goal || (q->owned & bit)) return false;
        if (plant) {
            if (event != TOY_PURCHASE || !planted(q,w,did)) return false;
        } else if (event == TOY_PURCHASE && !purchase(q,w,site)) return false;
        else if (event == TOY_IN_STORAGE && !site->stashable) return false;
        q->owned |= bit;
        if (event != TOY_IN_STORAGE) q->placed |= bit;
        if (event != TOY_PURCHASE || !site->minutes) q->built |= bit;
        break;
    case TOY_FINISH:
        if (site->goal != q->goal || !(q->placed & bit) || (q->built & bit) || q->build_ticks ||
            !day_credit(w->day,(Payout){.xp=site->xp})) return false;
        q->built |= bit;
        break;
    case TOY_STORE:
        if (!site->stashable || !stands(q,did)) return false;
        q->placed &= ~bit;
        break;
    case TOY_RESTORE:
        if (!site->stashable || !(q->built & bit) || (q->placed & bit)) return false;
        q->placed |= bit;
        break;
    case TOY_MOVE:
        if (!stands(q,did)) return false;
        break;
    default: return false;
    }
    toy_interrupt(q);
    if (site->goal == q->goal) check_placement(q,w->day);
    return true;
}

bool toy_clue(const ToyQuests *q, ToyMotion clue)
{
    if (!q) return false;
    return (clue == TOY_PAPER && reached(q,2098)) || (clue == TOY_FRUITCAKE && reached(q,2102));
}

bool toy_motion(ToyQuests *q, const ToyWorld *w, ToyPress press, ToyMotion event,
                int actor, int target)
{
    if (!same_revision(q,w,press) || !interactive(q,w) || actor != TOY_DOUBLE ||
        !day_idle(w->day,SPONGEBOB)) return false;
    ToyMotion outcome;
    switch (q->goal) {
    case 2096:
        if (!visitor(target) || !stands(q,9043)) return false;
        outcome = TOY_PAPER;
        break;
    case 2100:
        if (target != TOY_DOCK || !stands(q,target)) return false;
        outcome = TOY_FRUITCAKE;
        break;
    case 2102:
        if (target != TOY_DOLL || !stands(q,target) || !toy_orders_finished(q,NULL)) return false;
        outcome = TOY_CATCH;
        break;
    default: return false;
    }
    if (q->chase != TOY_HIDDEN && target != q->target) return false;
    if (event == TOY_APPROACH && q->chase == TOY_HIDDEN) {
        q->target = target;
        q->chase = TOY_VISIBLE;
        ++q->revision;
    } else if (event == TOY_SHOULDER && q->chase == TOY_VISIBLE) {
        q->chase = TOY_TAPPED;
        ++q->revision;
    } else if (event == TOY_BLOCKED) toy_interrupt(q);
    else if (event == outcome && q->chase == TOY_TAPPED) {
        toy_interrupt(q);
        complete(q,w->day);
    } else return false;
    return true;
}
