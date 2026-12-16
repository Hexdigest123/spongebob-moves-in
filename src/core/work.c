#include "core/day.h"
#include "core/level.h"

#include <limits.h>

const Payout lab_reward = {20,8,0};
const Payout leash_reward = {25,5,0};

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
    [OFFICER_SHORT] = {"Work Hard...ly", POLICE_JOB_TICKS, {11,5,0}, WORK_INSIDE, true}
};

static bool worker(int who)
{
    return who >= 0 && who < RESIDENT_COUNT && assignments[who].name;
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
    if (tiki_busy(day,who) || lagoon_busy(day,who) ||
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
    int lot, ticks, partner;
    Payout reward;
} classes[CLASS_COUNT] = {
    [DRIVING]    = {"Driving lesson",    SCHOOL_LOT, DRIVING_TICKS,   1<<SPONGEBOB, {40,10,0}},
    [COMPLAINT]  = {"Compare notes",     PUFF_LOT,   COMPLAINT_TICKS, 1<<SQUIDWARD, {65,14,0}},
    [FIELD_TRIP] = {"Museum field trip", MUSEUM_LOT, FIELD_TRIP_TICKS, 0,           {40,10,0}}
};

enum { GUEST_MASK = (1<<DAVE) | (1<<PATRICK) | (1<<JUDY) | (1<<HARRY) |
                    (1<<SANDY) | (1<<SPONGEBOB) | (1<<SQUIDWARD) | (1<<LARRY) };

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

static int guest_count(int members)
{
    int count = 0;
    for (int mask = members & GUEST_MASK; mask; mask &= mask-1) ++count;
    return count;
}

Payout school_reward(int kind, int members)
{
    if (!school_duration(kind)) return (Payout){0};
    Payout reward = classes[kind].reward;
    if (kind == FIELD_TRIP) reward.xp += 5*guest_count(members);
    return reward;
}

bool school_busy(const FirstDay *day, int who)
{
    return day && worker(who) && day->school.ticks > 0 && (day->school.members & (1<<who));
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
    return day && worker(who) && day->lagoon.visitor == who &&
           day->lagoon.phase >= LAGOON_ARRIVING && day->lagoon.phase <= LAGOON_RETURN;
}

static bool other_work(const FirstDay *day, int who)
{
    if (tiki_busy(day,who) || (who == SPONGEBOB && day->leash.ticks > 0)) return true;
    if (who == PLANKTON && day->lab_ticks > 0) return true;
    if (beach_busy(day,who)) return true;
    if (who == PATRICK && day->builder) return true;
    if ((who == SANDY || who == SPONGEBOB) && day_sparring(day)) return true;
    int phase = day->work[who].phase;
    return phase == WORK_GOING || phase == WORK_INSIDE || phase == WORK_OUTSIDE;
}

bool day_working(const FirstDay *day, int who)
{
    return day && worker(who) &&
           (lagoon_busy(day,who) || school_busy(day,who) || other_work(day,who));
}

bool day_away(const FirstDay *day, int who)
{
    if (!day) return false;
    if (tiki_busy(day,who) || lagoon_busy(day,who)) return true;
    if (who == PLANKTON && day->lab_ticks > 0) return true;
    if (beach_busy(day,who) && day->beach.travel != BEACH_APPROACH) return true;
    if (school_busy(day,who)) return true;
    if (worker(who) && day->work[who].phase == WORK_INSIDE) return true;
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

static int class_members(int kind, int guests)
{
    if (!school_duration(kind)) return 0;
    if (kind == FIELD_TRIP) {
        if (!guests || (guests & ~GUEST_MASK) || guest_count(guests) > 3) return 0;
    } else if (guests) return 0;
    return (1<<PUFF) | classes[kind].partner | guests;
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
    int guests = job->kind == FIELD_TRIP ? job->members & ~(1<<PUFF) : 0;
    if (!duration || !job->members || job->members != class_members(job->kind,guests) ||
        job->ticks < 0 || job->ticks > duration || job->travel < 0 ||
        job->travel > CLASS_TRAVEL || (job->travel && job->ticks != duration)) return false;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (!(job->members & (1<<who))) continue;
        if (!day_present(day,who)) return false;
        if (job->ticks && (day->work[who].phase != WORK_IDLE || other_work(day,who))) return false;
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
        day->work[t->visitor].phase != WORK_IDLE ||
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
        day->work[who].phase != WORK_IDLE || school_busy(day,who) || other_work(day,who))
        return false;
    return t->ticks > 0 && t->ticks <= (t->phase == LAGOON_STROLL ? LAGOON_TICKS : LAGOON_TRAVEL);
}

bool day_leash_unlocked(const FirstDay *day, int kind)
{
    return day && day_present(day,SPONGEBOB) &&
           (kind == LEASH_GARY || (kind == LEASH_JELLY && day_built(day,NET_LOT)));
}

static bool leash_valid(const FirstDay *day)
{
    const LeashJob *job = &day->leash;
    if ((unsigned)job->kind >= LEASH_COUNT || (unsigned)job->ticks > LEASH_TICKS) return false;
    if (job->ticks && (job->kind == LEASH_NONE || day->work[SPONGEBOB].phase != WORK_IDLE ||
                       tiki_busy(day,SPONGEBOB) || day_sparring(day))) return false;
    for (int kind = LEASH_GARY; kind < LEASH_COUNT; ++kind) {
        int done = job->done[kind-1], cooldown = job->cooldown[kind-1];
        if (done < 0 || (unsigned)cooldown > ACTIVITY_COOLDOWN_TICKS ||
            (cooldown && (!done || job->kind == kind))) return false;
        if ((done || job->kind == kind) && !day_leash_unlocked(day,kind)) return false;
    }
    return true;
}

bool work_valid(const FirstDay *day)
{
    if (!day || !beach_valid(day) || !school_valid(day) || !tiki_valid(day) ||
        !leash_valid(day) || !lagoon_valid(day))
        return false;
    if (day->lab_ticks < -1 || day->lab_ticks > LAB_TICKS ||
        day->robot_parts < 0 || day->robot_parts > PARTS_LIMIT || day->robot_parts > day->lab_done ||
        day->lab_cooldown < 0 || day->lab_cooldown > ACTIVITY_COOLDOWN_TICKS ||
        (day->lab_cooldown && (!day->lab_done || day->lab_ticks))) return false;
    if ((day->lab_ticks || day->lab_done) && !day_built(day,CHUM_LOT)) return false;
    if (day->lab_ticks && day->robot_parts == PARTS_LIMIT) return false;
    if (day->lab_ticks > 0 && day->work[PLANKTON].phase != WORK_IDLE) return false;
    if (day->builder) {
        if (day->builder < -LOT_COUNT || day->builder > LOT_COUNT ||
            !day_present(day,PATRICK) || day->work[PATRICK].phase != WORK_IDLE) return false;
        int lot = (day->builder > 0 ? day->builder : -day->builder)-1;
        if (!day_skip_cost(day,lot)) return false;
    }
    if (day->movie < 0 || day->movie > 1 || day->movie_done < 0 ||
        day->movie_cooldown < 0 || day->movie_cooldown > ACTIVITY_COOLDOWN_TICKS ||
        (day->movie_cooldown && !day->movie_done)) return false;
    if ((day->movie || day->movie_done) &&
        (!day_built(day,CINEMA_LOT) || !day_present(day,DAVE))) return false;
    if (day->movie && (day->movie_cooldown || day->work[DAVE].phase == WORK_IDLE)) return false;
    if (day_sparring(day) && day->work[SPONGEBOB].phase != WORK_IDLE) return false;
    int spar = day->cooldown[COOLDOWN_SPAR];
    if (spar < 0 || spar > ACTIVITY_COOLDOWN_TICKS ||
        (spar && (!day->work_done[SANDY] || !day_work_unlocked(day,SPONGEBOB)))) return false;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        IndoorJob job = day->work[who];
        if (beach_busy(day,who) && job.phase != WORK_IDLE) return false;
        if (day->work_done[who] < 0 || job.ticks < 0) return false;
        if ((job.phase != WORK_IDLE || day->work_done[who]) && !day_work_unlocked(day,who)) return false;
        int solo = day->cooldown[who];
        if (solo < 0 || solo > ACTIVITY_COOLDOWN_TICKS || (solo && !day->work_done[who])) return false;
        bool movie = who == DAVE && day->movie;
        if (!movie && job.phase != WORK_IDLE && (job.phase >= WORK_SPAR_GOING ? spar : solo)) return false;
        // Rent can come due during work. The visit waits until the job ends.
        if (day_working(day,who) && (day->visits[who] > 0 || day_trip(day,who) >= 0)) return false;
        switch (job.phase) {
        case WORK_IDLE:
        case WORK_READY:
            if (job.ticks) return false;
            break;
        case WORK_GOING:
            if ((!movie && !assignments[who].commute) || job.ticks >= TRIP_LIMIT) return false;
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
            if (job.phase != (movie ? WORK_INSIDE : assignments[who].phase) ||
                !job.ticks || job.ticks > (movie ? MOVIE_TICKS : work_duration(who)))
                return false;
            break;
        default: return false;
        }
    }
    return true;
}

static bool idle(const FirstDay *day, int who)
{
    return day->work[who].phase == WORK_IDLE &&
           !day_working(day,who) && !day->visits[who] && day_trip(day,who) < 0;
}

static bool available(const FirstDay *day, int who)
{
    return day_work_unlocked(day,who) && idle(day,who);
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
    if (!worker(who) || !work_valid(day) || !day_destination_open(day,LAGOON) ||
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
    return day && worker(who) && (GUEST_MASK & (1<<who)) && day_present(day,who) && idle(day,who);
}

bool day_school_start(FirstDay *day, int kind, int guests)
{
    int members = class_members(kind,guests);
    if (!members || !work_valid(day) || day->school.kind != CLASS_NONE ||
        day->school.cooldown[kind-1] || !class_open(day,kind) || !idle(day,PUFF)) return false;
    for (int who = 0; who < RESIDENT_COUNT; ++who)
        if (who != PUFF && (members & (1<<who)) && !school_guest(day,who)) return false;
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
    day->builder = -(lot+1);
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
    if (!available(day,who) || day_work_cooldown(day,who,false) || !work_valid(day)) return false;
    day->work[who] = assignments[who].commute ? (IndoorJob){WORK_GOING,0} :
                     (IndoorJob){assignments[who].phase,work_duration(who)};
    return true;
}

bool day_movie_start(FirstDay *day)
{
    if (!available(day,DAVE) || !day_built(day,CINEMA_LOT) ||
        day->movie_cooldown || !work_valid(day)) return false;
    day->movie = 1;
    day->work[DAVE] = (IndoorJob){WORK_GOING,0};
    return true;
}

bool day_work_enter(FirstDay *day, int who)
{
    if (!worker(who) || !work_valid(day) || day->work[who].phase != WORK_GOING) return false;
    day->work[who] = who == DAVE && day->movie ? (IndoorJob){WORK_INSIDE,MOVIE_TICKS} :
                     (IndoorJob){assignments[who].phase,work_duration(who)};
    return true;
}

bool work_step(FirstDay *day, int ticks)
{
    if (ticks <= 0 || !work_valid(day)) return false;
    bool ready = activity_countdown(&day->lab_cooldown,ticks,false);
    ready |= activity_countdown(&day->leash.ticks,ticks,false);
    for (int i = 0; i < LEASH_COUNT-1; ++i)
        ready |= activity_countdown(&day->leash.cooldown[i],ticks,false);
    if (day->lab_ticks > 0 && activity_countdown(&day->lab_ticks,ticks,false)) {
        day->lab_ticks = -1;
        ready = true;
    }
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        IndoorJob *job = &day->work[who];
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
    if (!worker(who) || !work_valid(day)) return false;
    int phase = day->work[who].phase;
    if (phase != WORK_READY && phase != WORK_SPAR_READY) return false;
    bool movie = who == DAVE && day->movie;
    Payout reward = movie ? movie_reward() : phase == WORK_SPAR_READY ? spar_reward() : work_reward(who);
    if (!day_credit(day,reward)) return false;
    if (movie) {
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
