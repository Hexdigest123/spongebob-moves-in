#include "core/city_internal.h"
#include "core/level.h"

#include <limits.h>

// Standalone Story callers have no City. Never use another town's capacity
// or charge a detached preview for a live action.
static bool live(const City *city, const FirstDay *day)
{
    return day && (!city || (city->attached && city->story == day));
}

int city_slots(const City *city, const FirstDay *day, Station station)
{
    if (!day || (unsigned)station >= STATION_COUNT || (city && city->story != day)) return 0;
    int total = day_slots(day,station);
    for (size_t i = 0; i < city_branch_count(city); ++i) {
        const CityBranch *b = &city->branches[i];
        if (b->station != station || b->construction || !branch_slots_valid(b)) continue;
        if (b->slots > INT_MAX-total) return INT_MAX;
        total += b->slots;
    }
    return total;
}

int day_stock_limit_with_slots(const FirstDay *day, int food, int slots)
{
    if (!day || (unsigned)food >= FOOD_COUNT || slots < 0) return 0;
    int limit = stock_limit(food,slots);
    if (recipes[food].station != FRUIT) return limit;

    // Leave room for one maximum harvest of this fruit across all planted trees.
    for (int i = 0; i < TREE_TYPES; ++i) {
        if (tree_defs[i].food != food) continue;
        int harvest = 6 * day_trees(day,APPLE_TREE+i);
        if (harvest > limit) limit = harvest;
        break;
    }
    return limit;
}

int city_stock_limit(const City *city, const FirstDay *day, int food)
{
    if (!day || (city && city->story != day) || (unsigned)food >= FOOD_COUNT) return 0;
    return day_stock_limit_with_slots(day,food,city_slots(city,day,recipes[food].station));
}

bool city_batch_fits(const City *city, const FirstDay *day, int food)
{
    if (!day || (city && city->story != day) || (unsigned)food >= FOOD_COUNT) return false;
    int room = city_stock_limit(city,day,food)-counter_held(city,food);
    return batch_fits_limit(&day->kitchen,food,room);
}

bool city_original_collect(City *city, FirstDay *day, int slot)
{
    return live(city,day) && (unsigned)slot < JOB_COUNT &&
           city_batch_fits(city,day,day->kitchen.jobs[slot].food) &&
           day_collect_with_slots(day,slot,city_slots(city,day,job_station(slot)));
}

bool city_original_discard(City *city, FirstDay *day, int slot, int food)
{
    if (!live(city,day) || (unsigned)food >= FOOD_COUNT) return false;
    int slots = city_slots(city,day,job_station(slot)), held = counter_held(city,food);
    if (!held) return day_discard_with_slots(day,slot,food,slots);
    // Use the ordinary discard checks against total occupied storage.
    FirstDay preview = *day;
    if (preview.kitchen.stock[food] > INT_MAX-held) return false;
    preview.kitchen.stock[food] += held;
    if (!day_discard_with_slots(&preview,slot,food,slots)) return false;
    day->kitchen.jobs[slot] = preview.kitchen.jobs[slot];
    return true;
}

static int kelp_reserved(const Job *jobs, int count)
{
    int total = 0;
    for (int i = 0; i < count; ++i) {
        int food = jobs[i].food;
        if (food == KELP_FRIES || food == KELP_SHAKE) total += recipes[food].needs[FOOD_KELP];
    }
    return total;
}

static bool branch_recipe(const FirstDay *day, int food)
{
    // The Flower Shop teaches bouquets before the first pot can supply them.
    return day_recipe(day,food) && (!gift_item(food) || day_built(day,FIRST_POT));
}

static bool state_valid(const FirstDay *day, const CityBranch *b)
{
    if (!day || !b) return false;
    int duration = branch_duration(b->station);
    if (!branch_target(b->station,b->number) || !branch_slots_valid(b) || !chain_open(day,b->station) ||
        (unsigned)day->upgrades[b->station] > UPGRADE_LIMIT ||
        b->construction < 0 || b->construction > duration ||
        (unsigned)b->boost > BOOST_MAX_TICKS ||
        (b->opening && (b->station != GRILL || b->number != 2 || b->construction)) ||
        ((b->construction || b->opening) && b->boost)) return false;
    // Every saved position, including unused capacity, has a canonical idle state.
    for (int i = 0; i < BRANCH_JOB_COUNT; ++i) {
        Job job = b->jobs[i];
        if (job.food == -1) {
            if (job.ticks) return false;
            continue;
        }
        if (b->construction || b->opening || i >= b->slots || (unsigned)job.food >= FOOD_COUNT ||
            orchard_only(job.food) || recipes[job.food].station != b->station ||
            !branch_recipe(day,job.food) || job.ticks < 0 ||
            job.ticks > day_recipe_ticks(day,job.food)) return false;
    }
    return true;
}

// Match Story's kelp accounting, including ready batches. During restore
// the candidate has yet to join the city's list; live jobs count once.
static bool kelp_valid(const FirstDay *day, const City *city, const CityBranch *b)
{
    const Kitchen *k = &day->kitchen;
    if (day->kelp_harvests < 0 || day->shakes_made < 0 || day->shakes_served < 0 ||
        (int64_t)k->stock[KELP_SHAKE]+counter_held(city,KELP_SHAKE)+day->shakes_served > day->shakes_made)
        return false;
    int64_t used = k->stock[FOOD_KELP] +
                   (int64_t)day->shakes_made * recipes[KELP_SHAKE].needs[FOOD_KELP] +
                   ((int64_t)k->stock[KELP_FRIES]+counter_held(city,KELP_FRIES)) *
                       recipes[KELP_FRIES].needs[FOOD_KELP] +
                   kelp_reserved(k->jobs,JOB_COUNT) + (b ? kelp_reserved(b->jobs,BRANCH_JOB_COUNT) : 0);
    for (size_t i = 0; i < city_branch_count(city); ++i) {
        const CityBranch *other = &city->branches[i];
        if (!b || other->id != b->id) used += kelp_reserved(other->jobs,BRANCH_JOB_COUNT);
    }
    return used <= (int64_t)day->kelp_harvests * recipes[FOOD_KELP].yield;
}

bool branch_jobs_valid(const FirstDay *day, const CityBranch *b)
{
    return state_valid(day,b) && kelp_valid(day,NULL,b);
}

bool city_kelp_valid(const City *city, const CityBranch *extra)
{
    return city && city->story && kelp_valid(city->story,city,extra);
}

bool city_branch_state_valid(const City *city, const CityBranch *b)
{
    if (!city || !b) return false;
    // Purchases and restores append in ID order. A move or job preview keeps
    // its place. Count earlier purchases in this chain, including unfinished sites.
    int next = 2;
    for (size_t i = 0; i < city->branch_count; ++i) {
        const CityBranch *other = city->branches+i;
        if (other->id == b->id) {
            if (other->station != b->station || other->number != b->number) return false;
            break;
        }
        if (other->station != b->station) continue;
        if (other->id > b->id || other->number != next || next >= BRANCH_LIMIT) return false;
        ++next;
    }
    return b->number == next && state_valid(city->story,b);
}

bool city_branch_jobs_valid(const City *city, const CityBranch *b)
{
    return city_branch_state_valid(city,b) && city_kelp_valid(city,b);
}

bool city_upgrade(City *city, FirstDay *day, Station station)
{
    if (!live(city,day)) return false;
    size_t count = city_branch_count(city);
    for (size_t i = 0; i < count; ++i) {
        const CityBranch *b = &city->branches[i];
        if (b->station == station && !city_branch_jobs_valid(city,b)) return false;
    }
    // This charges the wallet once and adjusts the original jobs.
    if (!day_upgrade(day,station)) return false;
    for (size_t i = 0; i < count; ++i) {
        CityBranch *b = &city->branches[i];
        if (b->station != station || b->construction) continue;
        for (int j = 0; j < b->slots; ++j)
            job_apply_upgrade(&b->jobs[j],day->upgrades[station]);
    }
    return true;
}

static CityBranch *open_branch(const City *city, CityId id)
{
    if (!city || !city->attached || !id) return NULL;
    const CityBranch *b = city_location(city,id);
    if (!b || b->construction || b->opening || !city_branch_jobs_valid(city,b)) return NULL;
    return &city->branches[b-city->branches];
}

static bool add_slot(City *city, CityId id, Station station, int expected_slots, int limit, int price)
{
    CityBranch *b = open_branch(city,id);
    if (!b || b->station != station || b->slots != expected_slots ||
        b->slots >= limit || city->story->jelly < price) return false;
    city->story->jelly -= price;
    ++b->slots;
    return true;
}

bool branch_add_freezer(City *city, CityId id, int expected_slots)
{
    return add_slot(city,id,FREEZER,expected_slots,FREEZER_COUNT,FREEZER_SLOT_PRICE);
}

bool branch_add_gift_slot(City *city, CityId id, Station station, int expected_slots)
{
    if (station != FLORIST && station != PERFUMERY) return false;
    return add_slot(city,id,station,expected_slots,GIFT_SLOTS,GIFT_SLOT_PRICE);
}

static CityBranch *order_at(const City *city, CityId id, int slot, int food)
{
    CityBranch *b = open_branch(city,id);
    if (!b || slot < 0 || slot >= b->slots || (unsigned)food >= FOOD_COUNT ||
        !branch_recipe(city->story,food) || city->story->jelly < recipe_jelly(food)) return NULL;
    return b;
}

bool branch_can_start(const City *city, CityId id, int slot, int food)
{
    const CityBranch *b = order_at(city,id,slot,food);
    return b && kitchen_can_start_at(&city->story->kitchen,b->station,&b->jobs[slot],food);
}

bool branch_start(City *city, CityId id, int slot, int food)
{
    CityBranch *b = order_at(city,id,slot,food);
    if (!b || !kitchen_start_at(&city->story->kitchen,b->station,&b->jobs[slot],food)) return false;
    city->story->jelly -= recipe_jelly(food);
    b->jobs[slot].ticks = day_recipe_ticks(city->story,food);
    return true;
}

static Job *ready_job(City *city, CityId id, int slot)
{
    CityBranch *b = open_branch(city,id);
    if (!b || slot < 0 || slot >= b->slots || !kitchen_valid(&city->story->kitchen)) return NULL;
    Job *job = &b->jobs[slot];
    return job->food != -1 && !job->ticks ? job : NULL;
}

bool branch_collect(City *city, CityId id, int slot)
{
    Job *job = ready_job(city,id,slot);
    if (!job || !city_batch_fits(city,city->story,job->food)) return false;
    // Count collected batches for the shared harvest history and Bakery
    // journal. First-cook rewards and recipe discovery have separate triggers.
    FirstDay *day = city->story;
    if (job->food == KELP_SHAKE && day->shakes_made == INT_MAX) return false;
    const Recipe *r = &recipes[job->food];
    if (!day_credit(day,(Payout){.xp=r->xp})) return false;
    if (job->food == KELP_SHAKE) ++day->shakes_made;
    if (job->food == CROUTONS && day->croutons_made < INT_MAX) ++day->croutons_made;
    if (job->food == SEA_SIR_SALAD && day->salads_made < INT_MAX) ++day->salads_made;
    day->kitchen.stock[job->food] += r->yield;
    *job = (Job){-1,0};
    return true;
}

bool branch_discard(City *city, CityId id, int slot, int food)
{
    Job *job = ready_job(city,id,slot);
    if (!job || job->food != food || city_batch_fits(city,city->story,food)) return false;
    *job = (Job){-1,0};
    return true;
}

bool branch_boost(City *city, CityId id, int minutes)
{
    CityBranch *b = open_branch(city,id);
    int price = boost_price(minutes);
    if (!b || b->boost || !price || city->story->jelly < price) return false;
    city->story->jelly -= price;
    b->boost = minutes*60*SIM_HZ;
    return true;
}

bool branch_jobs_step(CityBranch *b, int active_ticks, bool fast)
{
    if (!b || b->construction || active_ticks <= 0 || !branch_slots_valid(b) ||
        (unsigned)b->boost > BOOST_MAX_TICKS) return false;
    int used = b->boost < active_ticks ? b->boost : active_ticks;
    b->boost -= used;
    // Large offline intervals can saturate production_ticks before the bonus.
    int64_t work = (int64_t)production_ticks(active_ticks,fast) + production_ticks(used,fast);
    bool ready = false;
    for (int i = 0; i < b->slots; ++i) {
        Job *job = &b->jobs[i];
        if (job->ticks <= 0) continue;
        if (work < job->ticks) job->ticks -= (int)work;
        else {
            job->ticks = 0;
            ready = true;
        }
    }
    return ready;
}
