#include "core/day.h"
#include "core/elapsed.h"
#include "core/level.h"

#include <limits.h>
#include <stdint.h>

enum { PAIR = (1 << SPONGEBOB) | (1 << PATRICK), GUIDE = 1 << KEVIN };
const int fish_leaders[FISHING_SLOTS] = {SPONGEBOB, PATRICK, KEVIN};

JellyColor jelly_palette(unsigned per_thousand)
{
    if (per_thousand < 950) return JELLY_PINK;
    if (per_thousand < 980) return JELLY_BLUE;
    if (per_thousand < 995) return JELLY_LILAC;
    return JELLY_GOLD;
}

JellyColor field_jelly_color(int swimmer)
{
    switch (swimmer) {
    case 2: return JELLY_BLUE;
    case 3: return JELLY_GOLD;
    case 7: return JELLY_LILAC;
    default: return JELLY_PINK;
    }
}

// Cycle through all positive 31-bit states. Mix each draw with MurmurHash3's
// finalizer so adjacent saves and consecutive rolls give unrelated results.
static unsigned roll(int *seed, unsigned range)
{
    *seed = *seed == INT_MAX ? 1 : *seed + 1;
    uint32_t x = (uint32_t)*seed;
    x ^= x >> 16;
    x *= 0x85ebca6bu;
    x ^= x >> 13;
    x *= 0xc2b2ae35u;
    x ^= x >> 16;
    return (unsigned)(((uint64_t)x * range) >> 32);
}

JellyColor day_fish_color(const FirstDay *day)
{
    if (!day || day->fishing_seed <= 0) return JELLY_PINK;
    int seed = day->fishing_seed;
    return jelly_palette(roll(&seed, 1000));
}

int day_trip(const FirstDay *day, int who)
{
    if (!day || (who != SPONGEBOB && who != PATRICK && who != KEVIN)) return -1;
    for (int i = 0; i < FISHING_SLOTS; ++i)
        if (day->trips[i].members & (1 << who)) return i;
    return -1;
}

static int cooldown_slot(int who, bool together, bool fields)
{
    if (together) return fields ? COOLDOWN_FIELDS_PAIR : COOLDOWN_FISH_PAIR;
    if (who == PATRICK) return fields ? COOLDOWN_FIELDS_PATRICK : COOLDOWN_FISH_PATRICK;
    return fields ? COOLDOWN_FIELDS_SPONGEBOB : COOLDOWN_FISH_SPONGEBOB;
}

int day_fish_cooldown(const FirstDay *day, int who, bool together, bool fields)
{
    if (!day || (who != SPONGEBOB && who != PATRICK && !(who == KEVIN && together && !fields))) return 0;
    return day->cooldown[cooldown_slot(who,together,fields)];
}

bool fishing_valid(const FirstDay *day)
{
    if (!day) return false;
    bool open = day_built(day, NET_LOT);
    bool fields = day_built(day, FIELDS_LOT);
    if (day->fishing_done < 0 || (!open && day->fishing_done) ||
        (fields && !day->fishing_done)) return false;
    if (open) {
        if (day->fishing_seed <= 0 || !day_present(day, SPONGEBOB) ||
            !day_present(day, PATRICK) || !day_present(day, SQUIDWARD)) return false;
    } else if (day->fishing_seed) return false;

    int cooling = 0;
    for (int i = COOLDOWN_FISH_SPONGEBOB; i <= COOLDOWN_FIELDS_PAIR; ++i) {
        int ticks = day->cooldown[i];
        if (!ticks) continue;
        if (ticks < 0 || ticks > ACTIVITY_COOLDOWN_TICKS ||
            (i >= COOLDOWN_FIELDS_SPONGEBOB && !fields)) return false;
        ++cooling;
    }
    if (cooling > day->fishing_done) return false;

    int busy = 0, active = 0, targets = 0;
    for (int i = 0; i < FISHING_SLOTS; ++i) {
        FishingTrip t = day->trips[i];
        int target = i < TRIP_COUNT ? day->field_target[i] : 0;
        int finish = day->field_finish[i];
        int sweep = i == KEVIN_TRIP ? SIM_HZ : 3 * SIM_HZ;
        if (finish && ((!target && i != KEVIN_TRIP) || finish < 1 || finish > sweep + 1 ||
                       t.ticks <= 0 || t.ticks > production_ticks(sweep,true))) return false;
        if (target) {
            if (target < 1 || target > FIELD_SWIMMERS || !t.fields || t.ticks <= 0 ||
                t.color != (int)field_jelly_color(target - 1) || (targets & (1 << target)))
                return false;
            targets |= 1 << target;
        }
        if (!t.members) {
            if (t.ticks || t.color || t.caught || t.fields) return false;
            continue;
        }
        if (i == KEVIN_TRIP) {
            if (t.fields || !day_present(day,KEVIN) || day->fishing_done < KEVIN_CATCHES ||
                !(t.members & PAIR) || (t.members & ~PAIR) != GUIDE) return false;
        } else if (t.members != (1 << fish_leaders[i]) && t.members != PAIR) return false;
        if (!open || (t.members & busy) ||
            (t.fields && (t.fields != 1 || !fields)) ||
            day_fish_cooldown(day,fish_leaders[i],i == KEVIN_TRIP || t.members == PAIR,t.fields) ||
            t.ticks < 0 || t.ticks > (t.fields ? FIELDS_TICKS : FISH_TICKS) ||
            t.color < 0 || t.color >= JELLY_COUNT ||
            (t.caught && (t.caught != 1 || t.color == JELLY_PINK))) return false;
        busy |= t.members;
        if (t.ticks) active |= t.members;
    }
    // At the end of a trip, rent visits resume even before the catch is claimed.
    for (int i = 0; i < FISHING_SLOTS; ++i) {
        int who = fish_leaders[i];
        if ((active & (1 << who)) && day->visits[who] > 0) return false;
        if ((busy & (1 << who)) && day_working(day, who)) return false;
    }
    return true;
}

static bool start(FirstDay *day, int who, int members, bool fields, int target)
{
    if (!day || (who != SPONGEBOB && who != PATRICK && who != KEVIN) ||
        (fields && !day_built(day, FIELDS_LOT)) ||
        day_fish_cooldown(day,who,members != (1 << who),fields) ||
        !day_built(day, NET_LOT) || !fishing_valid(day)) return false;
    int slot = who == KEVIN ? KEVIN_TRIP : who == SPONGEBOB ? 0 : 1;
    for (int i = 0; i < FISHING_SLOTS; ++i) {
        int resident = fish_leaders[i];
        if (target && i < TRIP_COUNT && day->field_target[i] == target) return false;
        if ((members & (1 << resident)) &&
            (!day_present(day,resident) || day->visits[resident] ||
             day_working(day, resident) || day_trip(day, resident) >= 0))
            return false;
    }

    JellyColor color = jelly_palette(roll(&day->fishing_seed, 1000));
    // Keep the catch roll and subsequent trips on the original random stream.
    if (target) color = field_jelly_color(target - 1);
    bool caught = roll(&day->fishing_seed, 100) < RARE_CATCH_PERCENT && color != JELLY_PINK;
    day->trips[slot] = (FishingTrip){members, fields ? FIELDS_TICKS : FISH_TICKS, color, caught, fields};
    if (slot < TRIP_COUNT) day->field_target[slot] = target;
    return true;
}

static bool regular(FirstDay *day, int who, bool together, bool fields, int target)
{
    if (who != SPONGEBOB && who != PATRICK) return false;
    return start(day,who,together ? PAIR : 1 << who,fields,target);
}

bool day_fish_start(FirstDay *day, int who, bool together)
{
    return regular(day, who, together, false, 0);
}

bool day_expedition_start(FirstDay *day, int guests)
{
    if (!day || !guests || (guests & ~PAIR) || day->fishing_done < KEVIN_CATCHES) return false;
    return start(day,KEVIN,GUIDE | guests,false,0);
}

bool day_fields_start(FirstDay *day, int who, bool together)
{
    return regular(day, who, together, true, 0);
}

bool day_fields_target(FirstDay *day, int who, bool together, int swimmer)
{
    if (swimmer < 0 || swimmer >= FIELD_SWIMMERS) return false;
    return regular(day, who, together, true, swimmer + 1);
}

bool fishing_step(FirstDay *day, int ticks)
{
    if (!day || ticks <= 0) return false;
    bool ready = false;
    for (int i = 0; i < FISHING_SLOTS; ++i) {
        FishingTrip *t = &day->trips[i];
        if (t->ticks <= 0) continue;
        t->ticks = ticks >= t->ticks ? 0 : t->ticks - ticks;
        if (!t->ticks) {
            if (i < TRIP_COUNT) day->field_target[i] = 0;
            day->field_finish[i] = 0;
            ready = true;
        }
    }
    return ready;
}

Payout fish_base(int members, bool fields)
{
    bool kevin = (members & GUIDE) != 0;
    int people = kevin + !!(members & (1 << SPONGEBOB)) + !!(members & (1 << PATRICK));
    int jars = people * (fields ? 3 : 1) + (people > 1) + (kevin ? KEVIN_BONUS : 0);
    return (Payout){0,2*people,jars};
}

int day_fish_yield(const FishingTrip *trip)
{
    if (!trip || !trip->members || trip->ticks) return 0;
    return fish_base(trip->members,trip->fields).jelly + (trip->caught ? 2 : 0);
}

bool day_fish_claim(FirstDay *day, int who, Payout *paid)
{
    int slot = day_trip(day, who);
    if (slot < 0 || !fishing_valid(day)) return false;
    FishingTrip trip = day->trips[slot];
    Payout reward = fish_base(trip.members,trip.fields);
    reward.jelly = day_fish_yield(&trip);
    if (!reward.jelly || !day_credit(day,reward)) return false;
    if (day->fishing_done < INT_MAX) ++day->fishing_done;
    day->cooldown[cooldown_slot(who,trip.members != (1 << who),trip.fields)] = ACTIVITY_COOLDOWN_TICKS;
    day->trips[slot] = (FishingTrip){0};
    if (paid) *paid = reward;
    return true;
}
