#include "core/day.h"
#include "core/housing.h"
#include "core/city_internal.h"
#include "core/level.h"
#include "core/outfits.h"

#include <limits.h>
#include <stddef.h>

const Payout lab_reward = {20,8,0};
const Payout leash_reward = {25,5,0};
const Payout critic_reward = {40,10,0}; // Tasks.csv 48, a quick meal at the Krusty Krab

// Tasks 213/203 and 607/608: both shares, plus the beach contest teamwork bonus.
const OutingDef outing_defs[OUTING_COUNT] = {
    [MOVIE_NIGHT] = {"Movie night", CINEMA_LOT, MOVIE_TICKS, {50+50+20,11+11+5,1}},
    [MARS_TRIP] = {"Pretend trip to Mars", ROCKET_LOT, MARS_TICKS, {40+40+20,10+10+5,1}}
};

static const struct {
    const char *name;
    int ticks;
    Payout reward;
    int phase;
    bool commute;
} assignments[RESIDENT_COUNT] = {
    [KRABS]     = {"Count money",       COUNT_TICKS, {11,5,0}, WORK_INSIDE,  true},
    [SPONGEBOB] = {"Jellyfish Dance",   DANCE_TICKS, {0,15,1}, WORK_INSIDE,  true},
    [DAVE]      = {"Sightseeing",       180*SIM_HZ,  {0,5,0},  WORK_OUTSIDE, false},
    [PATRICK]   = {"Lift my rock",      120*SIM_HZ,  {0,5,0},  WORK_OUTSIDE, true},
    [SQUIDWARD] = {"Clarinet parade",   300*SIM_HZ,  {11,5,0}, WORK_OUTSIDE, false},
    [SANDY]     = {"Karate practice",   300*SIM_HZ,  {11,5,0}, WORK_OUTSIDE, false},
    [JUDY]      = {"Sniff fresh buns",  300*SIM_HZ,  {11,5,0}, WORK_OUTSIDE, false},
    [HARRY]     = {"Practice scowling", 300*SIM_HZ,  {11,5,0}, WORK_OUTSIDE, false},
    [PLANKTON]  = {"Drum up business", DRUM_TICKS,  {65,14,0}, WORK_OUTSIDE, true},
    [LARRY]     = {"Pump iron",         GYM_TICKS,   {65,14,0}, WORK_INSIDE,  true},
    [PUFF]      = {"Chat with lamp",    300*SIM_HZ,  {11,5,0}, WORK_INSIDE,  true},
    [BOT_RED]   = {"Breakdance",        BOT_JOB_TICKS, {65,14,0}, WORK_OUTSIDE, false},
    [BOT_GREEN] = {"Short-Circuit",     BOT_JOB_TICKS, {65,14,0}, WORK_OUTSIDE, false},
    [BOT_BLUE]  = {"Malfunction",       BOT_JOB_TICKS, {65,14,0}, WORK_OUTSIDE, false},
    [OFFICER_TALL]  = {"Work Hard...ly", POLICE_JOB_TICKS, {11,5,0}, WORK_INSIDE, true},
    [OFFICER_SHORT] = {"Work Hard...ly", POLICE_JOB_TICKS, {11,5,0}, WORK_INSIDE, true},
    // Tasks.csv 154, adapted for two chefs. Two shares plus a team patty.
    [NEPTUNE] = {"Grill contest", GRILL_CONTEST_TICKS, {0,14+14+5,0}, WORK_INSIDE, true},
    // Tasks.csv 54 and 22: both shares plus the teamwork bonus.
    [PEARL] = {"Weekly allowance", ALLOWANCE_TICKS, {65+65+10,14+14+2,0}, WORK_INSIDE, true},
    [GENE] = {"Brainstorm puns", GENE_JOB_TICKS, {65,14,0}, WORK_INSIDE, true}, // Tasks.csv 50
    [MAN_RAY] = {"Visit cronies", MAN_RAY_JOB_TICKS, {70,18,0}, WORK_INSIDE, true}, // Tasks.csv 120
    // Tasks.csv 56, 62 and 74, each inside the resident's own home.
    [FRANK]  = {"Organize receipts", 300*SIM_HZ, {11,5,0}, WORK_INSIDE, true},
    [MARTHA] = {"Watch soap operas", 300*SIM_HZ, {11,5,0}, WORK_INSIDE, true},
    [TOMMY]  = {"Polish monocle",    300*SIM_HZ, {11,5,0}, WORK_INSIDE, true},
    [BILL] = {"Krabby Patty lunch", 300*SIM_HZ, {11,5,0}, WORK_INSIDE, true}, // Tasks.csv 27, at the Krusty Krab
    [SQUILLIAM] = {"Groom unibrow", 300*SIM_HZ, {11,5,0}, WORK_OUTSIDE, false}, // Tasks.csv 126
    [KEVIN] = {"Sell ointment", 60*SIM_HZ, {6,3,0}, WORK_OUTSIDE, true}, // Tasks.csv 150, in his yard
    [REG] = {"Keep out the weenies", REG_JOB_TICKS, {85,26,0}, WORK_OUTSIDE, true}, // Tasks.csv 133, at his door
    // Tasks.csv 80, 114, 123, 135, 142 and 157. Lenny is at the Krusty Krab, the others are at home.
    [JOHN]   = {"Rifle through sofa",  300*SIM_HZ, {11,5,0}, WORK_INSIDE, true},
    [SUSIE]  = {"Write stern letter",  SUSIE_JOB_TICKS, {65,14,0}, WORK_INSIDE, true},
    [TYLER]  = {"Tie Goody Two-Shoes", 300*SIM_HZ, {11,5,0}, WORK_INSIDE, true},
    [SOPHIE] = {"Let out a belch",     300*SIM_HZ, {11,5,0}, WORK_INSIDE, true},
    [LENNY]  = {"Meep for patties",    300*SIM_HZ, {11,5,0}, WORK_INSIDE, true},
    [BOB]    = {"Clean fin-gernails",  300*SIM_HZ, {11,5,0}, WORK_INSIDE, true}
};

static bool worker(int who)
{
    return who >= 0 && who < RESIDENT_COUNT && assignments[who].name;
}

Payout museum_reward(void)
{
    return (Payout){85,26,0}; // Tasks.csv 33: Bask in the Glory of Greasy Goodness
}

// The lead owns the timer, pickup and cooldown. The partner's work slot
// is reserved only during the walk and the time inside the Krusty Krab.
typedef struct { int lead, partner; } WorkPair;
enum { GRILL_PAIR, ALLOWANCE_PAIR, WORK_PAIR_COUNT };
static const WorkPair pairs[WORK_PAIR_COUNT] = {
    [GRILL_PAIR] = {NEPTUNE,SPONGEBOB},
    [ALLOWANCE_PAIR] = {PEARL,KRABS}
};

static const WorkPair *active_pair(const FirstDay *d, int who)
{
    if (!d) return NULL;
    for (int i = 0; i < WORK_PAIR_COUNT; ++i) {
        const WorkPair *pair = &pairs[i];
        int phase = d->work[pair->lead].phase;
        if (who == pair->lead && phase != WORK_IDLE) return pair;
        if (who == pair->partner && (phase == WORK_GOING || phase == WORK_INSIDE)) return pair;
    }
    return NULL;
}

bool contest_member(const FirstDay *d, int who)
{
    return active_pair(d,who) == &pairs[GRILL_PAIR];
}

bool allowance_member(const FirstDay *d, int who)
{
    return active_pair(d,who) == &pairs[ALLOWANCE_PAIR];
}

bool contest_room(const FirstDay *d)
{
    return city_contest_room(NULL,d);
}

bool city_contest_room(const City *city, const FirstDay *d)
{
    return d && d->kitchen.stock[BURGER] <=
                city_stock_limit(city,d,BURGER)-counter_held(city,BURGER)-CONTEST_PATTIES;
}

static bool pair_valid(const FirstDay *d, WorkPair pair)
{
    IndoorJob lead = d->work[pair.lead], partner = d->work[pair.partner];
    if (lead.phase == WORK_IDLE || lead.phase == WORK_READY) return true;
    if ((lead.phase != WORK_GOING && lead.phase != WORK_INSIDE) ||
        (partner.phase != WORK_GOING && partner.phase != WORK_INSIDE)) return false;
    if (lead.phase == WORK_INSIDE && partner.phase == WORK_INSIDE) return lead.ticks == partner.ticks;
    int duration = work_duration(pair.lead);
    return (lead.phase != WORK_INSIDE || lead.ticks == duration) &&
           (partner.phase != WORK_INSIDE || partner.ticks == duration);
}

// One pickup per participant. Repeating a performance doesn't reroll
// an unclaimed jar or build up a stack of passive rewards.
static bool moment_actor(int who)
{
    return who == SPONGEBOB || who == PATRICK;
}

bool day_moments_valid(const FirstDay *day)
{
    if (!day || day->moments < 0) return false;
    int allowed = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (moment_actor(i) && day_present(day,i)) allowed |= 1<<i;
    int pending = day->moments & allowed;
    return !(day->moments & ~(allowed | (pending<<MOMENT_BONUS_SHIFT)));
}

bool day_moment_ready(FirstDay *day, int who, unsigned roll)
{
    if (tiki_busy(day,who) || lagoon_busy(day,who) || outing_busy(day,who) ||
        (day && who == SPONGEBOB && day->leash.ticks > 0))
        return false;
    if (!day || !moment_actor(who) || !day_present(day,who) || (day->moments & (1<<who)))
        return false;
    day->moments |= 1<<who;
    if (roll%10 == 0) day->moments |= 1<<(who+MOMENT_BONUS_SHIFT);
    return true;
}

bool day_moment_claim(FirstDay *day, int who, Payout *paid)
{
    if (tiki_busy(day,who) || lagoon_busy(day,who)) return false;
    if (!moment_actor(who) || !day_moments_valid(day) || !(day->moments & (1<<who))) return false;
    int jar = 1<<(who+MOMENT_BONUS_SHIFT);
    Payout reward = {0,1,(day->moments & jar) != 0};
    if (!day_credit(day,reward)) return false;
    day->moments &= ~((1<<who) | jar);
    if (paid) *paid = reward;
    return true;
}

bool day_work_unlocked(const FirstDay *day, int who)
{
    if (!day || !worker(who)) return false;
    if (who == KRABS) return day_built(day,PINEAPPLE_LOT);
    if (who == PEARL) return day_present(day,PEARL) && !day->pearl_line;
    if (who == LARRY) return day->larry_met == 1 && day_built(day,GYM_LOT);
    return day_present(day,who) && (who != SPONGEBOB || day_built(day,NET_LOT));
}

int day_work_cooldown(const FirstDay *day, int who, bool spar)
{
    if (!day || !worker(who) || (spar && who != SANDY && who != SPONGEBOB)) return 0;
    return day->cooldown[spar ? COOLDOWN_SPAR : who];
}

int work_duration(int who)
{
    return worker(who) ? assignments[who].ticks : 0;
}

Payout work_reward(int who)
{
    return worker(who) ? assignments[who].reward : (Payout){0};
}

const char *work_name(int who)
{
    return worker(who) ? assignments[who].name : "";
}

Payout spar_reward(void)
{
    return (Payout){22,12,0};
}

Payout movie_reward(void)
{
    return (Payout){50,11,0};
}

Payout stash_reward(void)
{
    return (Payout){40,10,0}; // Task 874, plus one scoop on collection.
}

Payout tuxedo_reward(void)
{
    return (Payout){65,14,0}; // Tasks.csv 222, plus the tuxedo itself.
}

bool day_sparring(const FirstDay *day)
{
    return day && (day->work[SANDY].phase == WORK_SPAR_GOING || day->work[SANDY].phase == WORK_SPAR);
}

static int beach_duration(int kind)
{
    return kind == LIFEGUARD ? GUARD_TICKS : kind == CONTEST ? CONTEST_TICKS : 0;
}

Payout beach_reward(int kind)
{
    if (kind == LIFEGUARD) return (Payout){50,11,0};
    // Larry, Sandy and the teamwork bonus share one pickup.
    if (kind == CONTEST) return (Payout){65+40+20,14+10+5,1};
    return (Payout){0};
}

bool beach_busy(const FirstDay *day, int who)
{
    return day && day->beach.ticks > 0 &&
           (who == LARRY || (who == SANDY && day->beach.kind == CONTEST));
}

static const struct {
    const char *name;
    int lot, ticks;
    uint64_t partner;
    Payout reward;
} classes[CLASS_COUNT] = {
    [DRIVING]    = {"Driving lesson",    SCHOOL_LOT, DRIVING_TICKS,   1<<SPONGEBOB, {40,10,0}},
    [COMPLAINT]  = {"Compare notes",     PUFF_LOT,   COMPLAINT_TICKS, 1<<SQUIDWARD, {65,14,0}},
    [FIELD_TRIP] = {"Museum field trip", MUSEUM_LOT, FIELD_TRIP_TICKS, 0,           {40,10,0}}
};

// Who can come along on a field trip.
static const bool pupils[RESIDENT_COUNT] = {
    [DAVE]=true, [PATRICK]=true, [JUDY]=true, [HARRY]=true, [SANDY]=true, [SPONGEBOB]=true,
    [SQUIDWARD]=true, [LARRY]=true, [FRANK]=true, [MARTHA]=true, [TOMMY]=true,
    [BILL]=true, [SQUILLIAM]=true, [KEVIN]=true, [REG]=true,
    [JOHN]=true, [SUSIE]=true, [TYLER]=true, [SOPHIE]=true, [LENNY]=true, [BOB]=true
};

int school_duration(int kind)
{
    return kind > CLASS_NONE && kind < CLASS_COUNT ? classes[kind].ticks : 0;
}

int school_lot(int kind)
{
    return school_duration(kind) ? classes[kind].lot : -1;
}

const char *school_name(int kind)
{
    return school_duration(kind) ? classes[kind].name : "";
}

static int guest_count(uint64_t members)
{
    int count = 0;
    for (int who = 0; who < RESIDENT_COUNT; ++who)
        count += pupils[who] && (members & resident_bit(who));
    return count;
}

Payout school_reward(int kind, uint64_t members)
{
    if (!school_duration(kind)) return (Payout){0};
    Payout reward = classes[kind].reward;
    if (kind == FIELD_TRIP) reward.xp += 5*guest_count(members);
    return reward;
}

bool school_busy(const FirstDay *day, int who)
{
    return day && worker(who) && day->school.ticks > 0 && (day->school.members & resident_bit(who));
}

static bool tiki_guest(int who)
{
    return who == SPONGEBOB || who == SQUIDWARD;
}

bool tiki_busy(const FirstDay *day, int who)
{
    return day && tiki_guest(who) && day->tiki.visitor == who &&
           day->tiki.phase >= TIKI_ARRIVING && day->tiki.phase <= TIKI_RETURN;
}

bool lagoon_busy(const FirstDay *day, int who)
{
    return day && (unsigned)who < RESIDENT_COUNT && day->lagoon.visitor == who &&
           day->lagoon.phase >= LAGOON_ARRIVING && day->lagoon.phase <= LAGOON_RETURN;
}

bool critic_busy(const FirstDay *day, int who)
{
    return day && who == GENE && day->critic.phase > CRITIC_HOME && day->critic.phase < CRITIC_READY;
}

bool critic_walking(const FirstDay *day, int who)
{
    return day && who == GENE &&
           (day->critic.phase == CRITIC_GOING || day->critic.phase == CRITIC_ENTERING);
}

bool day_tuxedo_running(const FirstDay *day)
{
    return day && (day->tuxedo.phase == WORK_GOING || day->tuxedo.phase == WORK_INSIDE);
}

static int job_worker(int job)
{
    return outfit_defs[outfit_job_defs[job].outfit].who;
}

int day_outfit_job(const FirstDay *day, int who)
{
    for (int i = 0; day && i < OUTFIT_JOB_COUNT; ++i)
        if (day->outfit_jobs[i].phase != WORK_IDLE && job_worker(i) == who) return i;
    return -1;
}

// The record behind a resident's job. The critic's inspection has phases of its own.
static IndoorJob *errand(FirstDay *day, int who)
{
    int job = day_outfit_job(day,who);
    if (job >= 0) return &day->outfit_jobs[job];
    return who == SQUIDWARD && day->tuxedo.phase != WORK_IDLE ? &day->tuxedo : &day->work[who];
}

IndoorJob day_job(const FirstDay *day, int who)
{
    static const int phases[] = {
        [CRITIC_GOING] = WORK_GOING, [CRITIC_LOOKING] = WORK_OUTSIDE, [CRITIC_ENTERING] = WORK_GOING,
        [CRITIC_INSIDE] = WORK_INSIDE, [CRITIC_LEAVING] = WORK_OUTSIDE, [CRITIC_READY] = WORK_READY
    };
    if (who == GENE && day->critic.phase > CRITIC_HOME && day->critic.phase <= CRITIC_READY)
        return (IndoorJob){phases[day->critic.phase],day->critic.ticks};
    return *errand((FirstDay *)day,who);
}

static bool other_work(const FirstDay *day, int who)
{
    if (tiki_busy(day,who) || (who == SPONGEBOB && day->leash.ticks > 0)) return true;
    if (critic_busy(day,who)) return true;
    if (who == PLANKTON && day->lab_ticks > 0) return true;
    if (beach_busy(day,who)) return true;
    if (who == PATRICK && day->builder) return true;
    if ((who == SANDY || who == SPONGEBOB) && day_sparring(day)) return true;
    int phase = day_job(day,who).phase;
    return phase == WORK_GOING || phase == WORK_INSIDE || phase == WORK_OUTSIDE;
}

bool outing_busy(const FirstDay *day, int who)
{
    return day && day->outing.ticks > 0 && (who == SPONGEBOB || who == PATRICK);
}

bool day_working(const FirstDay *day, int who)
{
    return day && (unsigned)who < RESIDENT_COUNT &&
           (outing_busy(day,who) || lagoon_busy(day,who) || school_busy(day,who) || other_work(day,who));
}

bool day_away(const FirstDay *day, int who)
{
    if (!day) return false;
    if (outing_busy(day,who) && (day->outing.inside & (1<<who))) return true;
    if (tiki_busy(day,who) || lagoon_busy(day,who)) return true;
    if (who == PLANKTON && day->lab_ticks > 0) return true;
    if (beach_busy(day,who) && day->beach.travel != BEACH_APPROACH) return true;
    if (school_busy(day,who)) return true;
    if (worker(who) && day_job(day,who).phase == WORK_INSIDE) return true;
    int trip = day_trip(day,who);
    return trip >= 0 && day->trips[trip].fields && day->trips[trip].ticks > 0;
}

static bool beach_valid(const FirstDay *day)
{
    const BeachJob *job = &day->beach;
    int duration = beach_duration(job->kind);
    if ((!duration && job->kind != BEACH_NONE) ||
        job->ticks < 0 || job->ticks > duration ||
        job->travel < BEACH_APPROACH || job->travel > BEACH_TRAVEL ||
        (job->travel && (!duration || job->ticks != duration))) return false;
    for (int kind = LIFEGUARD; kind <= CONTEST; ++kind) {
        int done = job->done[kind-1], cooldown = job->cooldown[kind-1];
        if (done < 0 || cooldown < 0 || cooldown > ACTIVITY_COOLDOWN_TICKS ||
            (cooldown && (!done || job->kind == kind))) return false;
        if ((done || job->kind == kind) && (!day_work_unlocked(day,LARRY) ||
            (kind == CONTEST && !day_work_unlocked(day,SANDY)))) return false;
    }
    return true;
}

static bool class_open(const FirstDay *day, int kind)
{
    if (!school_duration(kind) || !day_present(day,PUFF) || !day_built(day,school_lot(kind)))
        return false;
    if (kind == FIELD_TRIP) return true;
    return day_present(day,kind == DRIVING ? SPONGEBOB : SQUIDWARD);
}

static uint64_t class_members(int kind, uint64_t guests)
{
    if (!school_duration(kind)) return 0;
    if (kind == FIELD_TRIP) {
        uint64_t others = guests;
        for (int who = 0; who < RESIDENT_COUNT; ++who)
            if (pupils[who]) others &= ~resident_bit(who);
        if (!guests || others || guest_count(guests) > 3) return 0;
    } else if (guests) return 0;
    return resident_bit(PUFF) | classes[kind].partner | guests;
}

static bool school_valid(const FirstDay *day)
{
    const SchoolJob *job = &day->school;
    for (int kind = DRIVING; kind < CLASS_COUNT; ++kind) {
        int done = job->done[kind-1], cooldown = job->cooldown[kind-1];
        if (done < 0 || cooldown < 0 || cooldown > ACTIVITY_COOLDOWN_TICKS ||
            (cooldown && (!done || job->kind == kind))) return false;
        if ((done || job->kind == kind) && !class_open(day,kind)) return false;
    }
    if (job->kind == CLASS_NONE) return !job->members && !job->ticks && !job->travel;
    int duration = school_duration(job->kind);
    uint64_t guests = job->kind == FIELD_TRIP ? job->members & ~resident_bit(PUFF) : 0;
    if (!duration || !job->members || job->members != class_members(job->kind,guests) ||
        job->ticks < 0 || job->ticks > duration || job->travel < 0 ||
        job->travel > CLASS_TRAVEL || (job->travel && job->ticks != duration)) return false;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (!(job->members & resident_bit(who))) continue;
        if (!day_present(day,who)) return false;
        if (job->ticks && (day_job(day,who).phase != WORK_IDLE || other_work(day,who))) return false;
    }
    return true;
}

int tiki_duration(int visitor)
{
    return visitor == SQUIDWARD ? 5*60*SIM_HZ : TIKI_TICKS;
}

static bool tiki_valid(const FirstDay *day)
{
    const TikiTrip *t = &day->tiki;
    if ((unsigned)t->met >= (1u << TIKI_COUNT) || t->done < 0 ||
        (unsigned)t->cooldown > ACTIVITY_COOLDOWN_TICKS ||
        (t->cooldown && (!t->done || (t->phase != TIKI_HOME && t->phase != TIKI_RETURN))))
        return false;
    if ((t->phase != TIKI_HOME || t->met || t->done) && !day_destination_open(day,TICKI))
        return false;
    if (t->phase == TIKI_HOME) return !t->visitor && !t->ticks;
    if (!tiki_guest(t->visitor) || !day_present(day,t->visitor) ||
        day_job(day,t->visitor).phase != WORK_IDLE ||
        (t->visitor == SPONGEBOB && day_sparring(day))) return false;
    switch (t->phase) {
    case TIKI_EXPLORE:
    case TIKI_READY: return t->ticks == 0;
    case TIKI_ARRIVING:
    case TIKI_RETURN: return t->ticks > 0 && t->ticks <= TIKI_TRAVEL;
    case TIKI_SING: return t->ticks > 0 && t->ticks <= tiki_duration(t->visitor);
    default: return false;
    }
}

static bool lagoon_valid(const FirstDay *day)
{
    const LagoonTrip *t = &day->lagoon;
    if ((unsigned)t->departure > LAGOON_TICKS || (t->departure && t->phase != LAGOON_RETURN))
        return false;
    if (t->phase == LAGOON_HOME) return !t->visitor && !t->ticks;
    int who = t->visitor;
    if (!lagoon_busy(day,who) || !day_destination_open(day,LAGOON) || !day_present(day,who) ||
        day_job(day,who).phase != WORK_IDLE || school_busy(day,who) || other_work(day,who))
        return false;
    return t->ticks > 0 && t->ticks <= (t->phase == LAGOON_STROLL ? LAGOON_TICKS : LAGOON_TRAVEL);
}

bool day_leash_unlocked(const FirstDay *day, int kind)
{
    return day && day_present(day,SPONGEBOB) &&
           (kind == LEASH_GARY || (kind == LEASH_JELLY && day_built(day,NET_LOT)));
}

static bool outing_valid(const FirstDay *day)
{
    const Outing *job = &day->outing;
    if ((unsigned)job->kind >= OUTING_COUNT || (job->inside & ~OUTING_PAIR)) return false;
    int duration = outing_defs[job->kind].ticks;
    if (job->ticks < 0 || job->ticks > duration || (!job->ticks && job->inside) ||
        (job->ticks && job->inside != OUTING_PAIR && job->ticks != duration)) return false;
    for (int kind = MOVIE_NIGHT; kind < OUTING_COUNT; ++kind) {
        int done = job->done[kind-1], cooldown = job->cooldown[kind-1];
        if (done < 0 || (unsigned)cooldown > ACTIVITY_COOLDOWN_TICKS ||
            (cooldown && (!done || job->kind == kind))) return false;
        int lot = outing_defs[kind].lot;
        if (job->kind == kind && !day_built(day,lot)) return false;
        if (done && !day_built(day,lot) && !day_stored(day,lot)) return false;
        if ((done || job->kind == kind) &&
            (!day_present(day,SPONGEBOB) || !day_present(day,PATRICK))) return false;
    }
    if (job->ticks) {
        for (int who = 0; who < RESIDENT_COUNT; ++who)
            if (outing_busy(day,who) && (day_job(day,who).phase != WORK_IDLE ||
                lagoon_busy(day,who) || school_busy(day,who) || other_work(day,who))) return false;
    }
    return true;
}

static bool leash_valid(const FirstDay *day)
{
    const LeashJob *job = &day->leash;
    if ((unsigned)job->kind >= LEASH_COUNT || (unsigned)job->ticks > LEASH_TICKS) return false;
    if (job->ticks && (job->kind == LEASH_NONE || day_job(day,SPONGEBOB).phase != WORK_IDLE ||
                       tiki_busy(day,SPONGEBOB) || day_sparring(day))) return false;
    for (int kind = LEASH_GARY; kind < LEASH_COUNT; ++kind) {
        int done = job->done[kind-1], cooldown = job->cooldown[kind-1];
        if (done < 0 || (unsigned)cooldown > ACTIVITY_COOLDOWN_TICKS ||
            (cooldown && (!done || job->kind == kind))) return false;
        if ((done || job->kind == kind) && !day_leash_unlocked(day,kind)) return false;
    }
    return true;
}

static bool critic_valid(const FirstDay *day)
{
    const CriticVisit *v = &day->critic;
    if ((unsigned)v->phase > CRITIC_READY || v->ticks < 0 || v->done < 0 ||
        (unsigned)v->cooldown > ACTIVITY_COOLDOWN_TICKS ||
        (v->cooldown && (!v->done || v->phase))) return false;
    if ((v->phase || v->done) && !day_work_unlocked(day,GENE)) return false;
    if (v->phase && day->work[GENE].phase != WORK_IDLE) return false;
    switch (v->phase) {
    case CRITIC_GOING:
    case CRITIC_ENTERING: return v->ticks < TRIP_LIMIT;
    case CRITIC_LOOKING: return v->ticks > 0 && v->ticks <= CRITIC_LOOK_TICKS;
    case CRITIC_INSIDE: return v->ticks > 0 && v->ticks <= CRITIC_TICKS;
    case CRITIC_LEAVING: return v->ticks > 0 && v->ticks <= CRITIC_LEAVE_TICKS;
    default: return !v->ticks;
    }
}

static bool tuxedo_valid(const FirstDay *day)
{
    IndoorJob job = day->tuxedo;
    if (job.phase == WORK_IDLE) return !job.ticks;
    if (!day_present(day,SQUIDWARD) || day->work[SQUIDWARD].phase != WORK_IDLE) return false;
    return job.phase == WORK_READY ? !job.ticks :
           job.phase == WORK_GOING ? (unsigned)job.ticks < TRIP_LIMIT :
           job.phase == WORK_INSIDE && job.ticks > 0 && job.ticks <= TUXEDO_TICKS;
}

static bool place_open(const FirstDay *day, int place)
{
    return place < 0 || day_built(day,place);
}

// One job per resident, next to nothing else. Changing clothes doesn't end it.
static bool outfit_jobs_valid(const FirstDay *day)
{
    bool busy[RESIDENT_COUNT] = {false};
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) {
        IndoorJob job = day->outfit_jobs[i];
        if (job.phase == WORK_IDLE && !job.ticks) continue;
        const OutfitJobDef *def = &outfit_job_defs[i];
        int who = job_worker(i);
        if (job.ticks < 0 || !outfit_owned(day,def->outfit) ||
            !day_present(day,who) || !place_open(day,def->place)) return false;
        if (job.phase == WORK_IDLE) {
            if (job.ticks > ACTIVITY_COOLDOWN_TICKS) return false;
            continue;
        }
        if (busy[who] || day->work[who].phase != WORK_IDLE ||
            (who == SQUIDWARD && day->tuxedo.phase != WORK_IDLE)) return false;
        busy[who] = true;
        bool wander = def->place == JOB_WANDER;
        if (job.phase == WORK_READY ? job.ticks != 0 :
            job.phase == WORK_GOING ? wander || job.ticks >= TRIP_LIMIT :
            job.phase != (wander ? WORK_OUTSIDE : WORK_INSIDE) || !job.ticks || job.ticks > def->ticks) return false;
    }
    return true;
}

static bool builder_site(const FirstDay *day, int builder)
{
    if (builder < -LOT_COUNT || builder > LOT_COUNT)
        return branch_site_has(day->branch_sites,branch_builder_station(builder),branch_builder_number(builder));
    return day_skip_cost(day,(builder > 0 ? builder : -builder)-1) > 0;
}

bool work_valid(const FirstDay *day)
{
    // Validate the separate jobs before school, the lagoon or Tiki uses day_job.
    if (!day || !critic_valid(day) || !tuxedo_valid(day) || !outfit_jobs_valid(day) ||
        !beach_valid(day) || !school_valid(day) || !tiki_valid(day) ||
        !leash_valid(day) || !lagoon_valid(day) || !outing_valid(day)) return false;
    if (day->lab_ticks < -1 || day->lab_ticks > LAB_TICKS ||
        day->robot_parts < 0 || day->robot_parts > PARTS_LIMIT || day->robot_parts > day->lab_done ||
        day->lab_cooldown < 0 || day->lab_cooldown > ACTIVITY_COOLDOWN_TICKS ||
        (day->lab_cooldown && (!day->lab_done || day->lab_ticks))) return false;
    if ((day->lab_ticks || day->lab_done) && !day_built(day,CHUM_LOT)) return false;
    if (day->lab_ticks && day->robot_parts == PARTS_LIMIT) return false;
    if (day->lab_ticks > 0 && day->work[PLANKTON].phase != WORK_IDLE) return false;
    if (day->builder) {
        if (!day_present(day,PATRICK) || day_job(day,PATRICK).phase != WORK_IDLE ||
            !builder_site(day,day->builder)) return false;
    }
    if (day->movie < 0 || day->movie > 1 || day->movie_done < 0 ||
        day->movie_cooldown < 0 || day->movie_cooldown > ACTIVITY_COOLDOWN_TICKS ||
        (day->movie_cooldown && !day->movie_done)) return false;
    if ((day->movie || day->movie_done) &&
        (!day_built(day,CINEMA_LOT) || !day_present(day,DAVE))) return false;
    if (day->movie && (day->movie_cooldown || day->work[DAVE].phase == WORK_IDLE)) return false;
    if ((unsigned)day->museum_visit > 1 || day->museum_done < 0 ||
        (unsigned)day->museum_cooldown > ACTIVITY_COOLDOWN_TICKS ||
        (day->museum_cooldown && (!day->museum_done || day->museum_visit)) ||
        (day->museum_visit && day->work[JUDY].phase == WORK_IDLE) ||
        ((day->museum_visit || day->museum_done) &&
         (!day_built(day,MUSEUM_LOT) || !day_present(day,JUDY)))) return false;
    for (int i = 0; i < WORK_PAIR_COUNT; ++i)
        if (!pair_valid(day,pairs[i])) return false;
    if ((unsigned)day->stash > 1 || day->stash_done < 0 ||
        (unsigned)day->stash_cooldown > ACTIVITY_COOLDOWN_TICKS ||
        (day->stash_cooldown && (!day->stash_done || day->stash)) ||
        (day->stash && day->work[PATRICK].phase == WORK_IDLE)) return false;
    if ((day->stash || day->stash_done) &&
        (!day_built(day,ICE_CREAM_LOT) || !day_present(day,PATRICK))) return false;
    if (day_sparring(day) && day_job(day,SPONGEBOB).phase != WORK_IDLE) return false;
    int spar = day->cooldown[COOLDOWN_SPAR];
    if (spar < 0 || spar > ACTIVITY_COOLDOWN_TICKS ||
        (spar && (!day->work_done[SANDY] || !day_work_unlocked(day,SPONGEBOB)))) return false;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        IndoorJob job = day->work[who];
        if (beach_busy(day,who) && job.phase != WORK_IDLE) return false;
        if (day->work_done[who] < 0 || job.ticks < 0) return false;
        const WorkPair *pair = active_pair(day,who);
        bool partner = pair && who == pair->partner;
        bool visiting = who == JUDY && day->museum_visit;
        if (((job.phase != WORK_IDLE && !partner) || day->work_done[who]) &&
            !day_work_unlocked(day,who)) return false;
        int solo = day->cooldown[who];
        if (solo < 0 || solo > ACTIVITY_COOLDOWN_TICKS || (solo && !day->work_done[who])) return false;
        bool movie = who == DAVE && day->movie;
        bool stash = who == PATRICK && day->stash;
        if (!movie && !stash && !visiting && !partner &&
            job.phase != WORK_IDLE && (job.phase >= WORK_SPAR_GOING ? spar : solo))
            return false;
        // Rent can come due during work. The visit waits until the job ends.
        if (day_working(day,who) && (day->visits[who] > 0 || day_trip(day,who) >= 0)) return false;
        switch (job.phase) {
        case WORK_IDLE:
        case WORK_READY:
            if (job.ticks) return false;
            break;
        case WORK_GOING:
            if ((!movie && !visiting && !assignments[who].commute) || job.ticks >= TRIP_LIMIT) return false;
            break;
        case WORK_SPAR_GOING:
            if (who != SANDY || !day_work_unlocked(day,SPONGEBOB) || job.ticks >= TRIP_LIMIT)
                return false;
            break;
        case WORK_SPAR:
        case WORK_SPAR_READY:
            if (who != SANDY || !day_work_unlocked(day,SPONGEBOB) ||
                (job.phase == WORK_SPAR) != (job.ticks > 0) || job.ticks > work_duration(SANDY))
                return false;
            break;
        case WORK_INSIDE:
        case WORK_OUTSIDE:
            if (job.phase != (movie || stash || visiting ? WORK_INSIDE : assignments[who].phase) ||
                !job.ticks || job.ticks > (movie ? MOVIE_TICKS : stash ? STASH_TICKS :
                    visiting ? MUSEUM_TICKS : work_duration(pair ? pair->lead : who)))
                return false;
            break;
        default: return false;
        }
    }
    return true;
}

static bool idle(const FirstDay *day, int who)
{
    return day_job(day,who).phase == WORK_IDLE &&
           !day_working(day,who) && !day->visits[who] && day_trip(day,who) < 0;
}

static bool available(const FirstDay *day, int who)
{
    return day_work_unlocked(day,who) && idle(day,who);
}

bool day_outing_start(FirstDay *day, int kind)
{
    if (!day || kind <= OUTING_NONE || kind >= OUTING_COUNT || day->outing.kind ||
        day->outing.cooldown[kind-1] || !day_built(day,outing_defs[kind].lot) ||
        !day_present(day,SPONGEBOB) || !day_present(day,PATRICK) ||
        !idle(day,SPONGEBOB) || !idle(day,PATRICK) || !work_valid(day)) return false;
    day->outing.kind = kind;
    day->outing.ticks = outing_defs[kind].ticks;
    return true;
}

bool day_outing_enter(FirstDay *day, int who)
{
    if (!outing_busy(day,who) || (day->outing.inside & (1<<who)) || !work_valid(day)) return false;
    day->outing.inside |= 1<<who;
    return true;
}

bool day_outing_claim(FirstDay *day, int kind, Payout *paid)
{
    if (kind <= OUTING_NONE || kind >= OUTING_COUNT || !work_valid(day) ||
        day->outing.kind != kind || day->outing.ticks || !day_credit(day,outing_defs[kind].reward))
        return false;
    Outing *job = &day->outing;
    job->kind = OUTING_NONE;
    if (job->done[kind-1] < INT_MAX) ++job->done[kind-1];
    job->cooldown[kind-1] = ACTIVITY_COOLDOWN_TICKS;
    if (paid) *paid = outing_defs[kind].reward;
    return true;
}

bool day_leash_start(FirstDay *day, int kind)
{
    if (!day_leash_unlocked(day,kind) || day->leash.kind != LEASH_NONE ||
        day->leash.cooldown[kind-1] || !idle(day,SPONGEBOB) || !work_valid(day)) return false;
    day->leash.kind = kind;
    day->leash.ticks = LEASH_TICKS;
    return true;
}

bool day_leash_claim(FirstDay *day, int kind, Payout *paid)
{
    if (!day_leash_unlocked(day,kind) || day->leash.kind != kind || day->leash.ticks ||
        !work_valid(day) || !day_credit(day,leash_reward)) return false;
    LeashJob *job = &day->leash;
    job->kind = LEASH_NONE;
    if (job->done[kind-1] < INT_MAX) ++job->done[kind-1];
    job->cooldown[kind-1] = ACTIVITY_COOLDOWN_TICKS;
    if (paid) *paid = leash_reward;
    return true;
}

bool day_lagoon_visit(FirstDay *day, int who)
{
    // A spontaneous stroll is open to residents without a solo assignment.
    if ((unsigned)who >= RESIDENT_COUNT || !work_valid(day) || !day_destination_open(day,LAGOON) ||
        day->lagoon.phase != LAGOON_HOME || !day_present(day,who) || !idle(day,who)) return false;
    day->lagoon = (LagoonTrip){LAGOON_ARRIVING,LAGOON_TRAVEL,who,0};
    return true;
}

bool day_lagoon_return(FirstDay *day)
{
    if (!work_valid(day) || day->lagoon.phase != LAGOON_STROLL) return false;
    day->lagoon.departure = day->lagoon.ticks;
    day->lagoon.phase = LAGOON_RETURN;
    day->lagoon.ticks = LAGOON_TRAVEL;
    return true;
}

const Payout tiki_reward = {40,10,1};

bool day_tiki_visit(FirstDay *day)
{
    return day_tiki_visit_for(day,SPONGEBOB);
}

bool day_tiki_visit_for(FirstDay *day, int who)
{
    if (!tiki_guest(who) || !work_valid(day) || !day_destination_open(day,TICKI) ||
        day->tiki.phase != TIKI_HOME || day->tiki.cooldown || !available(day,who)) return false;
    day->tiki.visitor = who;
    day->tiki.phase = TIKI_ARRIVING;
    day->tiki.ticks = TIKI_TRAVEL;
    return true;
}

bool day_tiki_meet(FirstDay *day, int index)
{
    if ((unsigned)index >= TIKI_COUNT || !work_valid(day)) return false;
    TikiTrip *t = &day->tiki;
    if (t->phase < TIKI_EXPLORE || t->phase > TIKI_READY || (t->met & (1<<index))) return false;
    t->met |= 1<<index;
    return true;
}

bool day_tiki_start(FirstDay *day)
{
    if (!work_valid(day) || day->tiki.phase != TIKI_EXPLORE) return false;
    day->tiki.phase = TIKI_SING;
    day->tiki.ticks = tiki_duration(day->tiki.visitor);
    return true;
}

static void tiki_depart(TikiTrip *t)
{
    t->phase = TIKI_RETURN;
    t->ticks = TIKI_TRAVEL;
}

bool day_tiki_return(FirstDay *day)
{
    if (!work_valid(day) || day->tiki.phase != TIKI_EXPLORE) return false;
    tiki_depart(&day->tiki);
    return true;
}

bool day_tiki_claim(FirstDay *day, Payout *paid)
{
    if (!work_valid(day) || day->tiki.phase != TIKI_READY || !day_credit(day,tiki_reward))
        return false;
    tiki_depart(&day->tiki);
    day->tiki.cooldown = ACTIVITY_COOLDOWN_TICKS;
    if (day->tiki.done < INT_MAX) ++day->tiki.done;
    if (paid) *paid = tiki_reward;
    return true;
}

bool day_lab_start(FirstDay *day)
{
    if (!available(day,PLANKTON) || day->lab_ticks || day->lab_cooldown ||
        day->robot_parts >= PARTS_LIMIT || !work_valid(day)) return false;
    day->lab_ticks = LAB_TICKS;
    return true;
}

bool day_lab_claim(FirstDay *day, Payout *paid)
{
    if (!work_valid(day) || day->lab_ticks != -1 || !day_credit(day,lab_reward)) return false;
    day->lab_ticks = 0;
    if (day->lab_done < INT_MAX) ++day->lab_done;
    ++day->robot_parts;
    day->lab_cooldown = ACTIVITY_COOLDOWN_TICKS;
    if (paid) *paid = lab_reward;
    return true;
}

bool day_lab_sell(FirstDay *day)
{
    if (!work_valid(day) || !day->robot_parts || !day_credit(day,(Payout){10,0,0})) return false;
    --day->robot_parts;
    return true;
}

bool school_guest(const FirstDay *day, int who)
{
    // Attending class doesn't require unlocking the guest's solo activity.
    return day && worker(who) && pupils[who] && day_present(day,who) && idle(day,who);
}

bool day_school_start(FirstDay *day, int kind, uint64_t guests)
{
    uint64_t members = class_members(kind,guests);
    if (!members || !work_valid(day) || day->school.kind != CLASS_NONE ||
        day->school.cooldown[kind-1] || !class_open(day,kind) || !idle(day,PUFF)) return false;
    for (int who = 0; who < RESIDENT_COUNT; ++who)
        if (who != PUFF && (members & resident_bit(who)) && !school_guest(day,who)) return false;
    day->school.kind = kind;
    day->school.members = members;
    day->school.travel = CLASS_TRAVEL;
    day->school.ticks = school_duration(kind);
    return true;
}

bool day_beach_start(FirstDay *day, int kind)
{
    int duration = beach_duration(kind);
    if (!duration || !available(day,LARRY) || day->beach.kind != BEACH_NONE ||
        day->beach.cooldown[kind-1] || (kind == CONTEST && !available(day,SANDY)) ||
        !work_valid(day)) return false;
    day->beach.kind = kind;
    day->beach.travel = BEACH_APPROACH;
    day->beach.ticks = duration;
    return true;
}

static bool activity_countdown(int *left, int active_ticks, bool fast)
{
    if (!*left) return false;
    int64_t elapsed = (int64_t)active_ticks * (fast ? 20 : 1);
    *left = elapsed >= *left ? 0 : *left - (int)elapsed;
    return !*left;
}

static bool outing_step(int *travel, int *ticks, int *cooldown, int count, int active_ticks, bool fast)
{
    bool ready = false;
    for (int i = 0; i < count; ++i)
        ready |= activity_countdown(&cooldown[i],active_ticks,fast);
    // The street walk ends on arrival at the sign, never on a timer.
    if (*travel == BEACH_APPROACH) return ready;
    // Only the part of this step after arrival counts toward the activity.
    int used = active_ticks < *travel ? active_ticks : *travel;
    *travel -= used;
    ready |= activity_countdown(ticks,active_ticks-used,fast);
    return ready;
}

bool day_beach_step(FirstDay *day, int active_ticks, bool fast)
{
    if (active_ticks <= 0 || !work_valid(day)) return false;
    BeachJob *job = &day->beach;
    return outing_step(&job->travel,&job->ticks,job->cooldown,2,active_ticks,fast);
}

bool day_school_step(FirstDay *day, int active_ticks, bool fast)
{
    if (active_ticks <= 0 || !work_valid(day)) return false;
    SchoolJob *job = &day->school;
    return outing_step(&job->travel,&job->ticks,job->cooldown,CLASS_COUNT-1,active_ticks,fast);
}

bool day_school_claim(FirstDay *day, int kind, Payout *paid)
{
    if (!school_duration(kind) || !work_valid(day) ||
        day->school.kind != kind || day->school.ticks) return false;
    SchoolJob *job = &day->school;
    Payout reward = school_reward(kind,job->members);
    if (!day_credit(day,reward)) return false;
    job->kind = CLASS_NONE;
    job->members = 0;
    if (job->done[kind-1] < INT_MAX) ++job->done[kind-1];
    job->cooldown[kind-1] = ACTIVITY_COOLDOWN_TICKS;
    if (paid) *paid = reward;
    return true;
}

bool day_beach_claim(FirstDay *day, int kind, Payout *paid)
{
    if (!beach_duration(kind) || !work_valid(day) ||
        day->beach.kind != kind || day->beach.ticks) return false;
    Payout reward = beach_reward(kind);
    if (!day_credit(day,reward)) return false;
    BeachJob *job = &day->beach;
    job->kind = BEACH_NONE;
    if (job->done[kind-1] < INT_MAX) ++job->done[kind-1];
    job->cooldown[kind-1] = ACTIVITY_COOLDOWN_TICKS;
    if (paid) *paid = reward;
    return true;
}

bool day_send_builder(FirstDay *day, int lot)
{
    if (!day_skip_cost(day,lot) || !available(day,PATRICK) || !work_valid(day)) return false;
    if (city_work_queued(NULL,day,&day->construction[lot])) return false;
    day->builder = -(lot+1);
    return true;
}

bool city_send_builder(City *city, CityId address)
{
    const CityBranch *b = city_location(city,address);
    if (!b || b->construction <= 0 || !city->attached) return false;
    int owner = branch_target(b->station,b->number);
    if (!owner || !builder_site(city->story,owner) || !available(city->story,PATRICK) ||
        !work_valid(city->story) || city_work_queued(city,city->story,&b->construction)) return false;
    city->story->builder = -owner;
    return true;
}

bool day_spar_start(FirstDay *day)
{
    if (!available(day,SANDY) || !available(day,SPONGEBOB) ||
        day_work_cooldown(day,SANDY,true) || !work_valid(day)) return false;
    day->work[SANDY] = (IndoorJob){WORK_SPAR_GOING,0};
    return true;
}

bool day_spar_begin(FirstDay *day)
{
    if (!work_valid(day) || day->work[SANDY].phase != WORK_SPAR_GOING) return false;
    day->work[SANDY] = (IndoorJob){WORK_SPAR,work_duration(SANDY)};
    return true;
}

bool day_work_start(FirstDay *day, int who)
{
    for (int i = 0; i < WORK_PAIR_COUNT; ++i)
        if (who == pairs[i].lead) return false;
    if (!available(day,who) || day_work_cooldown(day,who,false) || !work_valid(day)) return false;
    day->work[who] = assignments[who].commute ? (IndoorJob){WORK_GOING,0} :
                     (IndoorJob){assignments[who].phase,work_duration(who)};
    return true;
}

bool day_museum_start(FirstDay *d)
{
    if (!d || !day_built(d,MUSEUM_LOT) || !available(d,JUDY) ||
        d->museum_cooldown || !work_valid(d)) return false;
    d->museum_visit = 1;
    d->work[JUDY] = (IndoorJob){WORK_GOING,0};
    return true;
}

static bool pair_start(FirstDay *d, WorkPair pair)
{
    if (!available(d,pair.lead) || !idle(d,pair.partner) ||
        d->cooldown[pair.lead] || !work_valid(d)) return false;
    d->work[pair.partner] = d->work[pair.lead] = (IndoorJob){WORK_GOING,0};
    return true;
}

bool day_contest_start(FirstDay *d)
{
    return pair_start(d,pairs[GRILL_PAIR]);
}

bool day_allowance_start(FirstDay *d)
{
    return pair_start(d,pairs[ALLOWANCE_PAIR]);
}

static bool pair_claim(FirstDay *d, int lead, Payout *paid)
{
    Payout reward = work_reward(lead);
    if (!d || d->work[lead].phase != WORK_READY || !work_valid(d) ||
        !day_credit(d,reward)) return false;
    if (d->work_done[lead] < INT_MAX) ++d->work_done[lead];
    d->cooldown[lead] = ACTIVITY_COOLDOWN_TICKS;
    d->work[lead] = (IndoorJob){0};
    if (paid) *paid = reward;
    return true;
}

bool day_contest_claim(FirstDay *d, Payout *paid)
{
    return city_contest_claim(NULL,d,paid);
}

bool city_contest_claim(const City *city, FirstDay *d, Payout *paid)
{
    if (!city_contest_room(city,d) || !pair_claim(d,NEPTUNE,paid)) return false;
    d->kitchen.stock[BURGER] += CONTEST_PATTIES;
    return true;
}

bool day_allowance_claim(FirstDay *d, Payout *paid)
{
    return pair_claim(d,PEARL,paid);
}

bool day_movie_start(FirstDay *day)
{
    if (!available(day,DAVE) || !day_built(day,CINEMA_LOT) ||
        day->movie_cooldown || !work_valid(day)) return false;
    day->movie = 1;
    day->work[DAVE] = (IndoorJob){WORK_GOING,0};
    return true;
}

bool day_stash_start(FirstDay *day)
{
    if (!available(day,PATRICK) || !day_built(day,ICE_CREAM_LOT) ||
        day->stash_cooldown || !work_valid(day)) return false;
    day->stash = 1;
    day->work[PATRICK] = (IndoorJob){WORK_GOING,0};
    return true;
}

bool day_critic_start(FirstDay *day)
{
    if (!available(day,GENE) || day->critic.cooldown || !work_valid(day)) return false;
    day->critic.phase = CRITIC_GOING;
    return true;
}

bool day_critic_arrive(FirstDay *day)
{
    if (!work_valid(day) || day->critic.phase != CRITIC_GOING) return false;
    day->critic.phase = CRITIC_LOOKING;
    day->critic.ticks = CRITIC_LOOK_TICKS;
    return true;
}

void day_critic_restart(FirstDay *day)
{
    if (day->critic.phase != CRITIC_LOOKING) return;
    day->critic.phase = CRITIC_GOING;
    day->critic.ticks = 0;
}

void day_critic_skip_look(FirstDay *day)
{
    if (day->critic.phase != CRITIC_LOOKING) return;
    day->critic.phase = CRITIC_ENTERING;
    day->critic.ticks = 0;
}

static void critic_enter(CriticVisit *v)
{
    v->phase = CRITIC_INSIDE;
    v->ticks = CRITIC_TICKS;
}

// Only the time inside follows production speed, so he can always be watched
// outside. The walk to the restaurant waits for the player like any other. Once
// he's there, time away also covers the few steps to the door.
bool day_critic_step(FirstDay *day, int active_ticks, bool fast, bool away)
{
    if (active_ticks <= 0 || !work_valid(day)) return false;
    CriticVisit *v = &day->critic;
    bool ready = activity_countdown(&v->cooldown,active_ticks,fast);
    if (away && v->phase == CRITIC_ENTERING) critic_enter(v);
    while (active_ticks > 0 && critic_busy(day,GENE) && !critic_walking(day,GENE)) {
        int speed = v->phase == CRITIC_INSIDE ? production_ticks(1,fast) : 1;
        int need = (v->ticks+speed-1)/speed;
        if (active_ticks < need) {
            v->ticks -= active_ticks*speed;
            break;
        }
        active_ticks -= need;
        v->ticks = 0;
        ready = true;
        if (v->phase == CRITIC_INSIDE) v->ticks = CRITIC_LEAVE_TICKS;
        ++v->phase;
        if (away && v->phase == CRITIC_ENTERING) critic_enter(v);
    }
    return ready;
}

bool day_critic_claim(FirstDay *day, Payout *paid)
{
    if (!work_valid(day) || day->critic.phase != CRITIC_READY || !day_credit(day,critic_reward))
        return false;
    CriticVisit *v = &day->critic;
    v->phase = CRITIC_HOME;
    v->cooldown = ACTIVITY_COOLDOWN_TICKS;
    if (v->done < INT_MAX) ++v->done;
    if (paid) *paid = critic_reward;
    return true;
}

// A search that's under way ends and pays, even if he gets a tuxedo elsewhere meanwhile.
bool day_tuxedo_offered(const FirstDay *day)
{
    return day && day_present(day,SQUIDWARD) &&
           (day->tuxedo.phase != WORK_IDLE || !outfit_owned(day,OUTFIT_TUXEDO));
}

bool day_tuxedo_start(FirstDay *day)
{
    if (!day_tuxedo_offered(day) || !available(day,SQUIDWARD) || !work_valid(day)) return false;
    day->tuxedo = (IndoorJob){WORK_GOING,0};
    return true;
}

bool day_tuxedo_claim(FirstDay *day, Payout *paid)
{
    Payout reward = tuxedo_reward();
    if (!day || day->tuxedo.phase != WORK_READY || !work_valid(day) || !day_credit(day,reward)) return false;
    day->tuxedo = (IndoorJob){0};
    outfit_earn(day,OUTFIT_TUXEDO);
    if (paid) *paid = reward;
    return true;
}

int day_outfit_jobs(const FirstDay *day, int who, int list[OUTFIT_JOB_COUNT])
{
    int count = 0;
    if (!day || (unsigned)who >= RESIDENT_COUNT) return 0;
    int worn = outfit_worn(day,who);
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i)
        if (job_worker(i) == who && (outfit_job_defs[i].outfit == worn || day->outfit_jobs[i].phase != WORK_IDLE))
            list[count++] = i;
    return count;
}

bool day_outfit_job_open(const FirstDay *day, int job)
{
    if (!day || (unsigned)job >= OUTFIT_JOB_COUNT) return false;
    const OutfitJobDef *def = &outfit_job_defs[job];
    return outfit_worn(day,job_worker(job)) == def->outfit && day_present(day,job_worker(job)) &&
           place_open(day,def->place);
}

bool day_outfit_job_start(FirstDay *day, int job)
{
    if (!day_outfit_job_open(day,job) || day->outfit_jobs[job].ticks || !idle(day,job_worker(job)) ||
        !work_valid(day)) return false;
    const OutfitJobDef *def = &outfit_job_defs[job];
    day->outfit_jobs[job] = def->place == JOB_WANDER ? (IndoorJob){WORK_OUTSIDE,def->ticks} : (IndoorJob){WORK_GOING,0};
    return true;
}

bool day_outfit_job_claim(FirstDay *day, int job, Payout *paid)
{
    if (!day || (unsigned)job >= OUTFIT_JOB_COUNT || day->outfit_jobs[job].phase != WORK_READY ||
        !work_valid(day) || !day_credit(day,outfit_job_defs[job].reward)) return false;
    day->outfit_jobs[job] = (IndoorJob){WORK_IDLE,ACTIVITY_COOLDOWN_TICKS};
    if (paid) *paid = outfit_job_defs[job].reward;
    return true;
}

bool day_work_enter(FirstDay *day, int who)
{
    if (!worker(who) || !work_valid(day)) return false;
    // Without room for a spot in front he goes in straight away.
    if (critic_walking(day,who)) {
        critic_enter(&day->critic);
        return true;
    }
    if (errand(day,who)->phase != WORK_GOING) return false;
    int job = day_outfit_job(day,who);
    if (job >= 0) {
        day->outfit_jobs[job] = (IndoorJob){WORK_INSIDE,outfit_job_defs[job].ticks};
        return true;
    }
    if (errand(day,who) == &day->tuxedo) {
        day->tuxedo = (IndoorJob){WORK_INSIDE,TUXEDO_TICKS};
        return true;
    }
    const WorkPair *pair = active_pair(day,who);
    day->work[who] = pair ? (IndoorJob){WORK_INSIDE,work_duration(pair->lead)} :
                     who == JUDY && day->museum_visit ? (IndoorJob){WORK_INSIDE,MUSEUM_TICKS} :
                     who == DAVE && day->movie ? (IndoorJob){WORK_INSIDE,MOVIE_TICKS} :
                     who == PATRICK && day->stash ? (IndoorJob){WORK_INSIDE,STASH_TICKS} :
                     (IndoorJob){assignments[who].phase,work_duration(who)};
    return true;
}

// A blocked commute releases the assignment without granting a reward
// or starting a cooldown, even if the other resident is already inside.
void day_work_abandon(FirstDay *day, int who)
{
    if (critic_walking(day,who)) {
        day->critic.phase = day->critic.ticks = 0;
        return;
    }
    if (!day || !worker(who) || errand(day,who)->phase != WORK_GOING) return;
    const WorkPair *pair = active_pair(day,who);
    if (pair) day->work[pair->lead] = day->work[pair->partner] = (IndoorJob){0};
    else *errand(day,who) = (IndoorJob){0};
    if (who == JUDY) day->museum_visit = 0;
    if (who == DAVE) day->movie = 0;
    if (who == PATRICK) day->stash = 0;
}

bool day_work_blocked(FirstDay *day, int who)
{
    int *wait = critic_walking(day,who) ? &day->critic.ticks : &errand(day,who)->ticks;
    return ++*wait >= TRIP_LIMIT;
}

bool work_step(FirstDay *day, int ticks)
{
    if (ticks <= 0 || !work_valid(day)) return false;
    bool ready = activity_countdown(&day->lab_cooldown,ticks,false);
    ready |= activity_countdown(&day->museum_cooldown,ticks,false);
    // Both residents must be inside before the shared clock starts.
    // Keep their records synchronized during live and offline play.
    for (int i = 0; i < WORK_PAIR_COUNT; ++i) {
        IndoorJob *lead = &day->work[pairs[i].lead], *partner = &day->work[pairs[i].partner];
        if (lead->phase != WORK_INSIDE || partner->phase != WORK_INSIDE) continue;
        if (activity_countdown(&lead->ticks,ticks,false)) {
            lead->phase = WORK_READY;
            ready = true;
        }
        *partner = lead->phase == WORK_READY ? (IndoorJob){0} : *lead;
    }
    if (day->outing.inside == OUTING_PAIR && activity_countdown(&day->outing.ticks,ticks,false)) {
        day->outing.inside = 0;
        ready = true;
    }
    for (int i = 0; i < OUTING_COUNT-1; ++i)
        ready |= activity_countdown(&day->outing.cooldown[i],ticks,false);
    ready |= activity_countdown(&day->leash.ticks,ticks,false);
    for (int i = 0; i < LEASH_COUNT-1; ++i)
        ready |= activity_countdown(&day->leash.cooldown[i],ticks,false);
    if (day->tuxedo.phase == WORK_INSIDE && activity_countdown(&day->tuxedo.ticks,ticks,false)) {
        day->tuxedo.phase = WORK_READY;
        ready = true;
    }
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) {
        IndoorJob *job = &day->outfit_jobs[i];
        if (job->phase == WORK_GOING || !activity_countdown(&job->ticks,ticks,false)) continue;
        if (job->phase != WORK_IDLE) job->phase = WORK_READY;
        ready = true;
    }
    if (day->lab_ticks > 0 && activity_countdown(&day->lab_ticks,ticks,false)) {
        day->lab_ticks = -1;
        ready = true;
    }
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        IndoorJob *job = &day->work[who];
        if (active_pair(day,who)) continue;
        bool spar = job->phase == WORK_SPAR;
        if (!spar && job->phase != WORK_INSIDE && job->phase != WORK_OUTSIDE) continue;
        if (ticks < job->ticks) job->ticks -= ticks;
        else {
            *job = (IndoorJob){spar ? WORK_SPAR_READY : WORK_READY,0};
            ready = true;
        }
    }
    return ready;
}

bool day_work_claim(FirstDay *day, int who, Payout *paid)
{
    return city_work_claim(NULL,day,who,paid);
}

bool city_work_claim(const City *city, FirstDay *day, int who, Payout *paid)
{
    if (city && (!city->attached || city->story != day)) return false;
    if (!worker(who) || !work_valid(day) || active_pair(day,who)) return false;
    int phase = day->work[who].phase;
    if (phase != WORK_READY && phase != WORK_SPAR_READY) return false;
    bool movie = who == DAVE && day->movie;
    bool stash = who == PATRICK && day->stash;
    if (stash && !city_batch_fits(city,day,SEA_SALT)) return false;
    bool visiting = who == JUDY && day->museum_visit;
    Payout reward = movie ? movie_reward() : stash ? stash_reward() : visiting ? museum_reward() :
                    phase == WORK_SPAR_READY ? spar_reward() : work_reward(who);
    if (!day_credit(day,reward)) return false;
    if (visiting) {
        day->museum_visit = 0;
        if (day->museum_done < INT_MAX) ++day->museum_done;
        day->museum_cooldown = ACTIVITY_COOLDOWN_TICKS;
    } else if (stash) {
        ++day->kitchen.stock[SEA_SALT];
        day->stash = 0;
        if (day->stash_done < INT_MAX) ++day->stash_done;
        day->stash_cooldown = ACTIVITY_COOLDOWN_TICKS;
    } else if (movie) {
        day->movie = 0;
        if (day->movie_done < INT_MAX) ++day->movie_done;
        day->movie_cooldown = ACTIVITY_COOLDOWN_TICKS;
    } else {
        if (day->work_done[who] < INT_MAX) ++day->work_done[who];
        day->cooldown[phase == WORK_SPAR_READY ? COOLDOWN_SPAR : who] = ACTIVITY_COOLDOWN_TICKS;
    }
    day->work[who] = (IndoorJob){0};
    if (paid) *paid = reward;
    return true;
}
