#include "core/season.h"
#include "core/daily.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "core/rides.h"

#include <limits.h>
#include <string.h>
#include <time.h>

_Static_assert((int)SEASON_COUNT <= (int)SEASON_KINDS, "Extend the table of owed rewards");
_Static_assert(SEASON_REWARDS <= 31 && UINT16_MAX >= 9999-1970+1, "Claim bits and years of copies");

/* ---- the event ------------------------------------------------------------ */

// A job saves its task number, but not the scene that assigned it. Work can
// survive a date jump, including a jump stopped early by an unplaced site.
// The same number may recur only between jumps (as in winter's two cheers).
static bool goals_valid(const SeasonDef *def)
{
    unsigned char section[SEASON_TASKS+1] = {0};
    int current = 1;
    for (int i = def->goal_count-1; i >= 0; --i) {
        const SeasonGoal *goal = &def->goals[i];
        if ((goal->type == GOAL_DATE && goal->date) || (goal->type == GOAL_PLACE && current > 1))
            ++current;
        if (goal->type == GOAL_LAUNCH) {
            // A launch consumes the load. There is no saved progress for a
            // second payment that might then be blocked by the wallet.
            Payout pay = goal->reward;
            if (pay.coins || pay.xp || pay.jelly) return false;
        }
        if (goal->type != GOAL_TASKS) continue;
        for (int j = 0; j < GOAL_JOBS && goal->tasks[j]; ++j) {
            int task = goal->tasks[j];
            if (task < 1 || task > def->task_count) return false;
            if (section[task] && section[task] != current) return false;
            section[task] = current;
        }
    }
    return true;
}

// Every event must fit its own row of saved keys, including one full building
// per annual closing. An absent table never borrows the active event's row.
static const SeasonDef *definition(int id)
{
    if (id <= NO_SEASON || id >= SEASON_COUNT) return NULL;
    const SeasonDef *def = &season_defs[id];
    if (!def->name || (unsigned)def->reward_count > SEASON_REWARDS ||
        (unsigned)def->task_count > SEASON_TASKS ||
        (unsigned)def->goal_count > SEASON_GOALS ||
        (unsigned)def->load_limit > UINT32_MAX/(9999-1970+1) ||
        (def->task_count && !def->tasks) || (def->goal_count && !def->goals) ||
        (def->reward_count && !def->rewards) || !goals_valid(def)) return NULL;
    for (int i = 0; i < def->reward_count; ++i)
        if ((unsigned)def->rewards[i].ride > RIDE_KINDS) return NULL;
    return def;
}

const SeasonDef *season_def(const FirstDay *day)
{
    // The compiled tables are constant. Check them at selection and load,
    // without walking the goals again for each resident on every tick.
    static _Thread_local const SeasonDef *active;
    int id = day ? day->season.id : NO_SEASON;
    if (id <= NO_SEASON || id >= SEASON_COUNT) return NULL;
    if (active != &season_defs[id]) active = definition(id);
    return active;
}

bool season_running(const FirstDay *day)
{
    return season_def(day) && !day->season.over;
}

static bool producing(const FirstDay *day)
{
    return season_running(day) && !day->season.closed;
}

static bool earned(const FirstDay *day, const SeasonReward *reward)
{
    return reward->earned ? reward->earned(day) : day->season.count >= reward->count;
}

static uint32_t reached(const FirstDay *day)
{
    const SeasonDef *def = season_def(day);
    uint32_t mask = 0;
    for (int i = 0; i < def->reward_count; ++i)
        if (earned(day,&def->rewards[i])) mask |= UINT32_C(1) << i;
    return mask;
}

static void earn(Season *s, int count)
{
    s->count = count < SEASON_TOP-s->count ? s->count+count : SEASON_TOP;
}

static int load_ticks(const SeasonDef *def) { return def->load_seconds*SIM_HZ; }

static Payout load_pay(const SeasonDef *def, int pieces)
{
    Payout one = def->load_reward;
    return (Payout){one.coins*pieces,one.xp*pieces,one.jelly*pieces};
}

enum { FIRST_TASKS = SEASON_GOAL_PAY - SEASON_TASK_PAY };
_Static_assert(SEASON_GOAL_PAY + SEASON_GOALS == SEASON_MORE_TASK_PAY &&
               SEASON_MORE_TASK_PAY + SEASON_TASKS - FIRST_TASKS == SEASON_DUES,
               "Keep the original tasks, goals and additional tasks disjoint");

// Only the debt key is split. Jobs and goals still store one-based task numbers.
static int task_key(int index)
{
    return index < FIRST_TASKS ? SEASON_TASK_PAY + index : SEASON_MORE_TASK_PAY + index - FIRST_TASKS;
}

static bool goal_key(int key)
{
    return key >= SEASON_GOAL_PAY && key < SEASON_GOAL_PAY + SEASON_GOALS;
}

// Keep the source of a failed automatic payment, never an arbitrary sum
// from a save. Retry through day_credit so level bonuses are paid once too.
static Payout payment(const SeasonDef *def, int key)
{
    if (key == SEASON_LOAD) return def->load_reward;
    if (goal_key(key)) {
        int goal = key - SEASON_GOAL_PAY;
        if (goal < def->goal_count) return def->goals[goal].reward;
    } else if (key >= SEASON_TASK_PAY && key < SEASON_DUES) {
        int task = key < SEASON_GOAL_PAY ? key - SEASON_TASK_PAY : FIRST_TASKS + key - SEASON_MORE_TASK_PAY;
        if (task < def->task_count) return def->tasks[task].reward;
    }
    return (Payout){0};
}

static void automatic_pay(FirstDay *day, int key, int copies)
{
    Season *s = &day->season;
    Payout pay = payment(season_def(day),key);
    while (copies && day_credit(day,pay)) --copies;
    s->owed[s->id][key] += copies;
}

static void retry_pay(FirstDay *day)
{
    for (int id = 1; id < SEASON_COUNT; ++id) {
        const SeasonDef *source = definition(id);
        if (!source) continue;
        for (int key = SEASON_LOAD; key < SEASON_DUES; ++key) {
            uint32_t *left = &day->season.owed[id][key];
            while (*left && day_credit(day,payment(source,key))) --*left;
        }
    }
}

static bool settle_goal(FirstDay *day);
static bool claim_task(FirstDay *day, int slot, bool automatic, SeasonPay *paid);

// Somewhere to work. The event's building goes with the event, but its last jobs still count.
static bool stands(const FirstDay *day, int place)
{
    return place == AT_EVENT ? day->season.placed || day->season.over : !place || day_built(day,place-1);
}

static bool fits(const FirstDay *day, const SeasonGoal *goal)
{
    if (!stands(day,goal->building)) return false;
    for (int who = 0; who < RESIDENT_COUNT; ++who)
        if ((goal->cast & CAST(who)) && !day_present(day,who)) return false;
    for (int i = 0; i < GOAL_JOBS && goal->tasks[i]; ++i)
        if (!stands(day,season_def(day)->tasks[goal->tasks[i]-1].place)) return false;
    return true;
}

static bool stopped(const FirstDay *day)
{
    const SeasonDef *def = season_def(day);
    if (!def || day->season.goal >= def->goal_count) return false;
    const SeasonGoal *goal = &def->goals[day->season.goal];
    return goal->waits && !fits(day,goal);
}

bool season_waiting(const FirstDay *day) { return season_running(day) && stopped(day); }

// The story leaves out what can't be played in this town.
static void skip(FirstDay *day)
{
    int *goal = &day->season.goal;
    const SeasonDef *def = season_def(day);
    while (*goal < def->goal_count && !def->goals[*goal].waits && !fits(day,&def->goals[*goal])) ++*goal;
}

/* ---- the calendar --------------------------------------------------------- */

// The day the window around this date opened, or zero outside of it.
static int window(const SeasonDef *def, int today)
{
    int year = today/10000, day = today%10000;
    if (def->closes >= def->opens)
        return day >= def->opens && day <= def->closes ? year*10000+def->opens : 0;
    return day >= def->opens ? year*10000+def->opens :
           day <= def->closes ? (year-1)*10000+def->opens : 0;
}

static int last_date(const SeasonDef *def, int opened)
{
    int last = (opened/10000+(def->closes < def->opens))*10000+def->closes;
    return def->closes == 229 && !daily_date(last) ? last-1 : last;
}

static void close_jobs(Season *s)
{
    // Jobs already underway count in full, even if they had time left.
    for (int i = 0; i < SEASON_HANDS; ++i)
        if (s->jobs[i].task) s->jobs[i].job = (IndoorJob){WORK_READY,0};
    s->closed = 1;
    s->credited_until = 0;
}

int64_t season_midnight(int date)
{
    if (!daily_date(date)) return INT64_MAX;
    // Convert the next calendar date itself. Adding 24 hours to the last
    // morning would give a different answer on a daylight-saving transition.
    struct tm midnight = {.tm_year=date/10000-1900,.tm_mon=date/100%100-1,.tm_mday=date%100,.tm_isdst=-1};
    time_t end = mktime(&midnight);
    return end > 0 && end <= INT64_MAX/SIM_HZ ? (int64_t)end*SIM_HZ : INT64_MAX;
}

void season_away(FirstDay *day, int64_t from, int64_t to)
{
    if (!producing(day) || from <= 0 || from >= to) return;
    int64_t cutoff = season_midnight(daily_next_date(last_date(season_def(day),day->season.opened)));
    int64_t delta = (to < cutoff ? to : cutoff)-from;
    if (delta > 0) season_run(day,delta > INT_MAX ? INT_MAX : (int)delta);
    if (to >= cutoff) close_jobs(&day->season);
}

bool season_close(FirstDay *day, int today, int64_t now)
{
    if (!producing(day) || !daily_date(today) || today <= last_date(season_def(day),day->season.opened))
        return false;
    // Account for the last fraction of a live frame up to the same cutoff.
    season_away(day,day->season.credited_until ? day->season.credited_until : day->saved_at,now);
    close_jobs(&day->season);
    return true;
}

int season_days_left(const FirstDay *day, int today)
{
    if (!producing(day) || !daily_date(today)) return 0;
    const SeasonDef *def = season_def(day);
    int end = last_date(def,day->season.opened), days = 0;
    // A clock that was set back shows the full window at most.
    if (today < day->season.opened) today = day->season.opened;
    for (int date = today; date && date <= end; date = daily_next_date(date)) ++days;
    return days;
}

// The event it takes turns with, or zero
static int partner(int id)
{
    const SeasonDef *def = definition(id);
    return def && definition(def->turns) ? def->turns : 0;
}

static void take_turn(FirstDay *day)
{
    int id = day->season.id, other = partner(id);
    uint32_t *held = &day->season_kept.held;
    if (other) *held = (*held & ~(UINT32_C(1) << other)) | (UINT32_C(1) << id);
}

static int duplicate_coins(const FirstDay *day, const SeasonReward *reward)
{
    if (reward->outfit) return outfit_owned(day,reward->outfit-1) ? reward->coins : 0;
    if (!reward->ride) return 0;
    return ((day->season_kept.rides | day->rides_built) >> (reward->ride-1)) & 1 ? reward->coins : 0;
}

static bool hand_out(FirstDay *day, const SeasonReward *reward)
{
    if (reward->outfit) {
        if (!outfit_owned(day,reward->outfit-1)) return outfit_earn(day,reward->outfit-1);
        return day_credit(day,(Payout){reward->coins,0,0});
    }
    if (!reward->ride) return prize_win(day,reward->kind);
    if (!day_credit(day,(Payout){duplicate_coins(day,reward),0,0})) return false;
    day->season_kept.rides |= (UINT32_C(1) << (reward->ride-1)) & ~day->rides_built;
    return true;
}

// After the end every reward that was reached goes to storage by itself. What finds
// no room there stays owed, also through the events that follow.
static void hand_over(FirstDay *day)
{
    Season *s = &day->season;
    const SeasonDef *def = season_def(day);
    if (def && s->over) {
        uint32_t due = reached(day) & ~(uint32_t)s->claimed;
        // At most one copy per annual window. The calendar bounds the sum.
        for (int i = 0; i < def->reward_count; ++i)
            if (due & (UINT32_C(1) << i)) ++s->owed[s->id][i];
        s->claimed |= (int)due;
    }
    for (int id = NO_SEASON+1; id < SEASON_COUNT; ++id) {
        const SeasonDef *source = definition(id);
        if (!source) continue;
        for (int i = 0; i < source->reward_count; ++i)
            while (s->owed[id][i]) {
                if (!hand_out(day,&source->rewards[i])) break;
                --s->owed[id][i];
            }
    }
}

// A prize on display or a currency total can be complete with done == 0.
// Check the goal before adding any automatic building earnings.
static bool awaiting_payment(const FirstDay *day)
{
    const SeasonGoal *goal = season_goal(day);
    if (!goal || !day->season.told) return false;
    // A gate with no payout cannot have been blocked by the wallet.
    Payout pay = goal->reward;
    if (!day->season.done && !goal->outfit && !pay.coins && !pay.xp && !pay.jelly) return false;
    int total;
    int progress = season_progress(day,&total);
    return total > 0 && progress >= total;
}

static void finish(FirstDay *day)
{
    Season *s = &day->season;
    bool pending = awaiting_payment(day);
    // Give the currency once, even if the wallet must wait.
    automatic_pay(day,SEASON_LOAD,s->loaded);
    if (!season_def(day)->rent) earn(s,s->loaded);
    close_jobs(s);
    s->over = 1;
    s->closed = 0;
    if (pending) settle_goal(day);
    s->told = 0;
    s->placed = s->x = s->y = s->facing = s->loaded = s->loading = 0;
    day->season_kept.rest = 0;
    hand_over(day);
}

static void begin(FirstDay *day, int id, int opened)
{
    Season *s = &day->season, next = {.id=id,.opened=opened};
    // Pay what still waits from the last event.
    for (int i = 0; i < SEASON_HANDS; ++i)
        if (s->jobs[i].task) claim_task(day,i,true,NULL);
    hand_over(day);
    const SeasonDef *previous = season_def(day);
    if (previous && previous->leave) previous->leave(day);
    memcpy(next.owed,s->owed,sizeof next.owed);
    *s = next;
    if (!season_def(day)->prop) take_turn(day); // Otherwise it counts once its building stands.
    skip(day);
}

// A full wallet holds a live goal back. At closing keep the debt instead.
static bool complete_goal(FirstDay *day, const SeasonGoal *goal, bool automatic)
{
    Season *s = &day->season;
    if (automatic) automatic_pay(day,SEASON_GOAL_PAY+s->goal,1);
    else if (!day_credit(day,goal->reward)) return false;
    if (goal->outfit) outfit_earn(day,goal->outfit-1);
    ++s->goal;
    s->done = 0;
    if (!s->over) s->told = 0;
    skip(day);
    return true;
}

// The goal number remembers which dates have passed. A completed goal may
// still need its payment; unfinished scenes a date overtakes are missed.
static void date_goals(FirstDay *day, int today, bool ending)
{
    Season *s = &day->season;
    const SeasonDef *def = season_def(day);
    int site = -1;
    for (int i = s->goal; i < def->goal_count; ++i) {
        const SeasonGoal *goal = &def->goals[i];
        if (goal->type == GOAL_PLACE && !s->placed) site = i;
        if (goal->type != GOAL_DATE || !goal->date) continue;
        int year = s->opened/10000 + (goal->date < def->opens);
        if (today < year*10000+goal->date) break;
        // Ask for the building even on a late start. Leave its scene alone if already shown.
        int target = site >= 0 ? site : i;
        if (s->goal < target) {
            if (awaiting_payment(day)) {
                if (!complete_goal(day,&def->goals[s->goal],ending)) break;
                i = s->goal-1;
                site = -1;
                continue;
            }
            s->goal = target;
            s->done = s->told = 0;
            skip(day);
        }
        if (site >= 0) break;
        if (s->goal == i && (stopped(day) || !complete_goal(day,goal,ending))) break;
        i = s->goal-1;
    }
}

void season_resume_date(FirstDay *day, int today)
{
    if (season_days_left(day,today) && day->season.placed) date_goals(day,today,false);
}

// Only during the final rules call. The event may credit its last award,
// but production, gifts and new assignments must stay closed.
enum { FINAL_RULES = 2 };

static SeasonChange visit(FirstDay *day, int today, SeasonChange change)
{
    const SeasonDef *def = season_def(day);
    bool ending = change == SEASON_ENDED;
    // A closed save proves midnight passed, even after a clock rollback.
    int cutoff = ending ? daily_next_date(last_date(def,day->season.opened)) : 0;
    date_goals(day,today < cutoff ? cutoff : today,ending);
    if (def->rules) {
        if (ending) day->season.closed = FINAL_RULES;
        def->rules(day,today,change);
    }
    if (ending) finish(day);
    return change;
}

SeasonChange season_date(FirstDay *day, int today)
{
    if (!day || !daily_date(today)) return SEASON_SAME;
    retry_pay(day);
    hand_over(day);
    if (season_running(day)) {
        int end = last_date(season_def(day),day->season.opened);
        return visit(day,today,day->season.closed || today > end ? SEASON_ENDED : SEASON_SAME);
    }
    // Older endings can carry the last treat or piece of wood if the wallet
    // was full. Settle saved progress before begin() replaces the table.
    const Season *s = &day->season;
    const SeasonDef *last = season_def(day);
    if (s->over && s->done && last && s->goal < last->goal_count) {
        SeasonGoalType type = last->goals[s->goal].type;
        if (type == GOAL_TREATS || type == GOAL_WOOD) settle_goal(day);
    }
    for (int id = NO_SEASON+1; id < SEASON_COUNT; ++id) {
        const SeasonDef *def = definition(id);
        if (!def || ((day->season_kept.held >> id) & 1)) continue;
        int opened = window(def,today);
        if (!daily_date(opened) || opened <= day->season.opened || !day_present(day,def->resident)) continue;
        begin(day,id,opened);
        return visit(day,today,SEASON_STARTED);
    }
    return SEASON_SAME;
}

/* ---- goals ---------------------------------------------------------------- */

const SeasonGoal *season_goal(const FirstDay *day)
{
    if (!season_running(day) || season_waiting(day) || day->season.goal >= season_def(day)->goal_count) return NULL;
    return &season_def(day)->goals[day->season.goal];
}

static int goal_total(const SeasonGoal *goal)
{
    if (goal->type != GOAL_TASKS) return goal->amount ? goal->amount : 1;
    int total = 0;
    while (total < GOAL_JOBS && goal->tasks[total]) ++total;
    return total;
}

// Once it stands, or if a full storage can't take it.
static bool on_show(const FirstDay *day, int reward)
{
    int kind = season_def(day)->rewards[reward].kind, stored = prizes_stored(day,kind);
    return prize_count(day,kind) > stored || (!stored && prize_count(day,-1) == PRIZE_LIMIT);
}

static int goal_progress(const SeasonGoal *goal, const FirstDay *day)
{
    const Season *s = &day->season;
    if (goal->type == GOAL_PRIZE) return on_show(day,goal->prize-1);
    if (goal->type == GOAL_TOTAL) return s->count < goal->amount ? s->count : goal->amount;
    if (goal->type != GOAL_TASKS) return s->done;
    int done = 0;
    for (int i = 0; i < GOAL_JOBS; ++i) done += (s->done >> i) & 1;
    return done;
}

int season_progress(const FirstDay *day, int *total)
{
    const SeasonGoal *goal = season_goal(day);
    if (total) *total = goal ? goal_total(goal) : 0;
    return goal ? goal_progress(goal,day) : 0;
}

int season_missing(const FirstDay *day)
{
    const SeasonGoal *goal = season_goal(day);
    for (int i = 0; goal && i < GOAL_JOBS && goal->tasks[i]; ++i) {
        int who = season_def(day)->tasks[goal->tasks[i]-1].who;
        if (!day_present(day,who)) return who;
    }
    return -1;
}

bool season_untold(const FirstDay *day)
{
    // A scene doesn't start before everyone its goal needs lives here.
    return season_def(day) && !day->season.closed && !day->season.told &&
           !season_waiting(day) && season_missing(day) < 0;
}

static bool settle_goal(FirstDay *day)
{
    Season *s = &day->season;
    const SeasonDef *def = season_def(day);
    if (!def || (!s->told && !s->over) || s->goal >= def->goal_count || stopped(day)) return false;
    const SeasonGoal *goal = &def->goals[s->goal];
    return goal_progress(goal,day) >= goal_total(goal) && complete_goal(day,goal,s->over);
}

void season_told(FirstDay *day)
{
    if (!season_untold(day)) return;
    day->season.told = 1;
    if (season_def(day)->told) season_def(day)->told(day);
    const SeasonGoal *goal = season_goal(day);
    if (goal && goal->type == GOAL_PRIZE) season_claim(day,goal->prize-1); // It's in storage now, if it was reached.
    if (!day->season.over) settle_goal(day);
}

static void advance_goal(FirstDay *day, SeasonGoalType type, int amount)
{
    const SeasonGoal *goal = season_goal(day);
    if (!goal || day->season.closed || !day->season.told || goal->type != type || amount <= 0) return;
    int total = goal_total(goal), left = total-day->season.done;
    day->season.done = amount < left ? day->season.done+amount : total;
    settle_goal(day);
}

void season_treat(FirstDay *day, int food)
{
    if (!season_running(day) || (unsigned)food >= FOOD_COUNT || !season_def(day)->treats[food]) return;
    advance_goal(day,GOAL_TREATS,recipes[food].yield);
}

void season_wood(FirstDay *day, int pieces) { advance_goal(day,GOAL_WOOD,pieces); }

/* ---- jobs ----------------------------------------------------------------- */

static const SeasonTask *task_of(const FirstDay *day, int slot)
{
    int task = day->season.jobs[slot].task;
    const SeasonDef *def = season_def(day);
    return def && task > 0 && task <= def->task_count ? &def->tasks[task-1] : NULL;
}

static int slot_of(const FirstDay *day, int who)
{
    for (int i = 0; day && i < SEASON_HANDS; ++i) {
        const SeasonTask *task = task_of(day,i);
        if (task && task->who == who) return i;
    }
    return -1;
}

const SeasonTask *season_task(const FirstDay *day, int who)
{
    int slot = slot_of(day,who);
    return slot >= 0 ? task_of(day,slot) : NULL;
}

IndoorJob *season_errand(FirstDay *day, int who)
{
    int slot = slot_of(day,who);
    return slot >= 0 ? &day->season.jobs[slot].job : NULL;
}

static int task_bit(const SeasonGoal *goal, int task)
{
    for (int i = 0; goal->type == GOAL_TASKS && i < GOAL_JOBS; ++i)
        if (goal->tasks[i] == task+1) return 1 << i;
    return 0;
}

// The bit of a story task within the current goal, or zero.
static int goal_bit(const FirstDay *day, int task)
{
    const SeasonDef *def = season_def(day);
    if (!def || day->season.goal >= def->goal_count) return 0;
    return task_bit(&def->goals[day->season.goal],task);
}

bool season_task_open(const FirstDay *day, int task)
{
    if (!producing(day) || task < 0 || task >= season_def(day)->task_count) return false;
    const SeasonTask *t = &season_def(day)->tasks[task];
    const Season *s = &day->season;
    if (!day_present(day,t->who) || !stands(day,t->place)) return false;
    // The scene that opens a goal also opens the jobs that come with it.
    if (t->opens) return s->goal > t->opens || (s->goal == t->opens && s->told);
    int bit = goal_bit(day,task);
    return s->told && bit && !(s->done & bit);
}

int season_free_places(const FirstDay *day)
{
    if (!producing(day) || !day->season.placed) return 0;
    int left = season_def(day)->places ? season_def(day)->places : SEASON_HANDS;
    for (int i = 0; i < SEASON_HANDS; ++i) {
        const SeasonTask *task = task_of(day,i);
        left -= task && task->opens && task->place == AT_EVENT;
    }
    return left > 0 ? left : 0;
}

bool season_task_start(FirstDay *day, int task)
{
    if (!season_task_open(day,task)) return false;
    const SeasonTask *t = &season_def(day)->tasks[task];
    if (t->opens && t->place == AT_EVENT && !season_free_places(day)) return false;
    if (!day_idle(day,t->who) || !work_valid(day)) return false;
    for (int i = 0; i < SEASON_HANDS; ++i) {
        SeasonJob *hand = &day->season.jobs[i];
        if (hand->task) continue;
        *hand = (SeasonJob){task+1,{t->indoors ? WORK_INSIDE : WORK_OUTSIDE,t->seconds*SIM_HZ}};
        return true;
    }
    return false;
}

static bool claim_task(FirstDay *day, int slot, bool automatic, SeasonPay *paid)
{
    if (slot < 0 || day->season.jobs[slot].job.phase != WORK_READY) return false;
    const SeasonTask *task = task_of(day,slot);
    Season *s = &day->season;
    int number = s->jobs[slot].task-1;
    int bit = task->opens ? 0 : goal_bit(day,number);
    if (automatic) automatic_pay(day,task_key(number),1);
    else if (!day_credit(day,task->reward)) return false;
    s->jobs[slot] = (SeasonJob){0};
    earn(s,task->count);
    if (s->told || s->over) s->done |= bit;
    settle_goal(day);
    hand_over(day);
    if (paid) *paid = (SeasonPay){task->reward,task->count};
    return true;
}

bool season_task_claim(FirstDay *day, int who, SeasonPay *paid)
{
    return claim_task(day,slot_of(day,who),false,paid);
}

bool season_run(FirstDay *day, int ticks)
{
    if (!producing(day) || ticks <= 0) return false;
    Season *s = &day->season;
    const SeasonDef *def = season_def(day);
    int *rest = &day->season_kept.rest;
    *rest = ticks < *rest ? *rest-ticks : 0;
    bool ready = def->run && def->run(day,ticks);
    for (int i = 0; i < SEASON_HANDS; ++i) {
        IndoorJob *job = &s->jobs[i].job;
        if (!job->ticks) continue;
        job->ticks = ticks < job->ticks ? job->ticks-ticks : 0;
        if (job->ticks) continue;
        job->phase = WORK_READY;
        ready = true;
    }
    for (int left = ticks; s->placed && s->loaded < def->load_limit;) {
        if (left < s->loading) {
            s->loading -= left;
            break;
        }
        left -= s->loading;
        // Only a full load is news. The rest shows on the building.
        ready |= ++s->loaded == def->load_limit;
        s->loading = s->loaded < def->load_limit ? load_ticks(def) : 0;
    }
    ready |= settle_goal(day);
    return ready;
}

void season_earn(FirstDay *day, int count)
{
    if (count <= 0 || !season_running(day) || (day->season.closed && day->season.closed != FINAL_RULES)) return;
    earn(&day->season,count);
    settle_goal(day);
}

int season_gift(const FirstDay *day, int food)
{
    if (!producing(day) || day->season_kept.rest || food != season_def(day)->gift) return 0;
    return season_def(day)->gift_count;
}

void season_give(FirstDay *day, int food)
{
    int count = season_gift(day,food);
    if (count) day->season_kept.rest = season_def(day)->gift_seconds*SIM_HZ;
    season_earn(day,count);
}

/* ---- the building --------------------------------------------------------- */

bool season_can_place(const FirstDay *day)
{
    const SeasonGoal *goal = season_goal(day);
    const SeasonDef *def = season_def(day);
    return goal && !day->season.closed && goal->type == GOAL_PLACE && day->season.told && !day->season.placed &&
           (!def->can_place || def->can_place(day));
}

bool season_place(FirstDay *day, Town *town, Object object)
{
    return season_place_facing(day,town,object,0);
}

bool season_place_facing(FirstDay *day, Town *town, Object object, int facing)
{
    if (!season_can_place(day) || object.kind != season_def(day)->prop ||
        day_check_facing(day,town,object,-1,facing) != PLACE_OK) return false;
    FirstDay next = *day;
    Season *s = &next.season;
    s->placed = 1;
    s->x = object.x;
    s->y = object.y;
    s->facing = facing;
    const SeasonDef *def = season_def(day);
    s->loaded = def->load_limit && !def->rent; // It comes with the first one in.
    s->loading = s->loaded < def->load_limit ? load_ticks(def) : 0;
    take_turn(&next);
    advance_goal(&next,GOAL_PLACE,1);
    if (def->placed) def->placed(&next);
    if (!day_town(&next,town)) return false;
    *day = next;
    return true;
}

int season_index(const FirstDay *day, const Town *town)
{
    if (!season_def(day) || !day->season.placed) return -1;
    for (int i = town->count-1; i >= 0; --i) {
        Object o = town->objects[i];
        if (o.kind == season_def(day)->prop && o.x == day->season.x && o.y == day->season.y) return i;
    }
    return -1;
}

bool season_launch(FirstDay *day, SeasonPay *paid)
{
    if (!producing(day) || !day->season.placed || !day->season.loaded) return false;
    Season *s = &day->season;
    const SeasonDef *def = season_def(day);
    const SeasonGoal *goal = season_goal(day);
    if (goal && goal->type == GOAL_LAUNCH && !s->told) return false; // The first one has its scene.
    int n = s->loaded, count = def->rent ? 0 : n;
    Payout pay = load_pay(def,n);
    if (!day_credit(day,pay)) return false;
    // The piece in the making keeps its progress.
    if (n == def->load_limit) s->loading = load_ticks(def);
    s->loaded = 0;
    earn(s,count);
    advance_goal(day,GOAL_LAUNCH,1);
    settle_goal(day);
    if (paid) *paid = (SeasonPay){pay,count};
    return true;
}

/* ---- the track ------------------------------------------------------------ */

bool season_claimed(const FirstDay *day, int reward)
{
    return season_def(day) && reward >= 0 && reward < season_def(day)->reward_count &&
           ((day->season.claimed >> reward) & 1);
}

bool season_can_claim(const FirstDay *day, int reward)
{
    return season_running(day) && reward >= 0 && reward < season_def(day)->reward_count &&
           earned(day,&season_def(day)->rewards[reward]) && !season_claimed(day,reward);
}

bool season_claim(FirstDay *day, int reward)
{
    if (!season_can_claim(day,reward) || !hand_out(day,&season_def(day)->rewards[reward])) return false;
    day->season.claimed |= 1 << reward;
    return true;
}

int season_coins(const FirstDay *day, int reward)
{
    if (!season_def(day) || reward < 0 || reward >= season_def(day)->reward_count || season_claimed(day,reward)) return 0;
    return duplicate_coins(day,&season_def(day)->rewards[reward]);
}

/* ---- checks --------------------------------------------------------------- */

// A date can overtake a story job. Its clock and pickup survive, just like a
// repeatable job's. It must belong to a goal before a date the story has reached
// (or before GOAL_PLACE if the date stopped there). The building may have
// gone up since, with the next calendar check still to come.
static bool overtaken(const SeasonDef *def, int current, int task)
{
    bool found = false, site = false;
    for (int i = 0; i < def->goal_count; ++i) {
        const SeasonGoal *goal = &def->goals[i];
        if (found && goal->type == GOAL_DATE && goal->date) return true;
        if (found && goal->type == GOAL_PLACE) site = true;
        if (i == current && !site) break;
        if (i < current && task_bit(goal,task)) found = true;
    }
    return false;
}

static bool jobs_valid(const FirstDay *day, const SeasonDef *def)
{
    const Season *s = &day->season;
    int places = 0;
    for (int i = 0; i < SEASON_HANDS; ++i) {
        SeasonJob hand = s->jobs[i];
        if (!hand.task) {
            if (hand.job.phase || hand.job.ticks) return false;
            continue;
        }
        const SeasonTask *task = task_of(day,i);
        if (!task || slot_of(day,task->who) != i || !day_present(day,task->who) || !stands(day,task->place) ||
            day->work[task->who].phase != WORK_IDLE ||
            (task->who == SQUIDWARD && day->tuxedo.phase != WORK_IDLE)) return false;
        if (task->opens && task->place == AT_EVENT) ++places;
        if (hand.job.phase == WORK_READY ? hand.job.ticks != 0 :
            hand.job.phase != (task->indoors ? WORK_INSIDE : WORK_OUTSIDE) || s->over || s->closed ||
            hand.job.ticks <= 0 || hand.job.ticks > task->seconds*SIM_HZ) return false;
        bool untold = !s->over && !s->told;
        if (task->opens) {
            if (s->goal < task->opens || (s->goal == task->opens && untold)) return false;
        } else {
            int bit = goal_bit(day,hand.task-1);
            if (bit ? untold || (s->done & bit) : !overtaken(def,s->goal,hand.task-1)) return false;
        }
    }
    return !def->places || places <= def->places;
}

// Derive the minimum from completed gates and mandatory pickups in order.
// Only the sources available before the first launch constrain the maximum:
// after it the player can keep launching while the story waits for a resident.
static bool currency_valid(const Season *s, const SeasonDef *def, int site)
{
    int minimum = 0;
    for (int i = 0; i <= s->goal && i < def->goal_count; ++i) {
        const SeasonGoal *goal = &def->goals[i];
        if (goal->type == GOAL_TASKS) {
            for (int j = 0; j < GOAL_JOBS && goal->tasks[j]; ++j)
                if (i < s->goal || (s->done & (1 << j)))
                    minimum += def->tasks[goal->tasks[j]-1].count;
        } else if (i < s->goal) {
            if (goal->type == GOAL_TOTAL && goal->amount > minimum) minimum = goal->amount;
            if (goal->type == GOAL_LAUNCH) ++minimum;
        } else if (goal->type == GOAL_TOTAL && s->told && !s->over && s->count >= goal->amount &&
                   !goal->reward.coins && !goal->reward.xp && !goal->reward.jelly) {
            return false; // This gate advances immediately; no payment can block it.
        }
    }
    if (s->count < (minimum < SEASON_TOP ? minimum : SEASON_TOP)) return false;
    if (s->goal > site) {
        if (s->goal != site+1 || s->goal == def->goal_count || def->goals[s->goal].type != GOAL_LAUNCH)
            return true;
        // The free first piece never leaves until launch, or automatic collection at expiry.
        if (s->over) {
            if (s->count <= minimum) return false;
            minimum += def->load_limit;
        } else if (!s->loaded) return false;
    }
    for (int i = 0; i < def->task_count; ++i) {
        const SeasonTask *task = &def->tasks[i];
        if (task->count && task->opens && (s->goal > task->opens ||
            (s->goal == task->opens && (s->told || s->over)))) return true;
    }
    return s->count <= minimum;
}

// Unbuilt rides outlive their event. Only enabled tracks can supply them.
static uint32_t offered_rides(void)
{
    uint32_t rides = 0;
    for (int id = NO_SEASON+1; id < SEASON_COUNT; ++id) {
        const SeasonDef *def = definition(id);
        if (!def) continue;
        for (int i = 0; i < def->reward_count; ++i) {
            int ride = def->rewards[i].ride;
            if (ride) rides |= UINT32_C(1) << (ride-1);
        }
    }
    return rides;
}

static bool kept_valid(const FirstDay *day)
{
    const SeasonKept *kept = &day->season_kept;
    int rest = season_running(day) ? season_def(day)->gift_seconds*SIM_HZ : 0;
    if (kept->rides && (kept->rides & ~offered_rides())) return false;
    if (kept->rest < 0 || kept->rest > rest) return false;
    for (int id = 0; id < 32; ++id) {
        if (!((kept->held >> id) & 1)) continue;
        int other = id < SEASON_COUNT ? partner(id) : 0;
        if (!other || ((kept->held >> other) & 1)) return false;
    }
    return true;
}

bool season_valid(const FirstDay *day)
{
    static const Season none;
    static const SeasonKept nothing;
    const Season *s = &day->season;
    if (s->id == NO_SEASON)
        return !memcmp(s,&none,sizeof none) && !memcmp(&day->season_kept,&nothing,sizeof nothing);
    if (!kept_valid(day)) return false;
    if ((unsigned)s->closed > 1 || (s->closed && s->over)) return false;
    if (s->credited_until && (s->over || s->closed || day->saved_at <= 0 || s->credited_until <= day->saved_at)) return false;
    const SeasonDef *def = definition(s->id);
    if (!def || !daily_date(s->opened) || s->opened%10000 != def->opens || !day_present(day,def->resident) ||
        (unsigned)s->over > 1 || (unsigned)s->told > 1 || (unsigned)s->placed > 1 ||
        s->count < 0 || s->count > SEASON_TOP || (unsigned)s->goal > (unsigned)def->goal_count) return false;
    uint32_t due = reached(day), claimed = (uint32_t)s->claimed;
    if (s->claimed < 0 || (claimed & ~due) || (s->over && claimed != due)) return false;
    static const uint32_t empty[SEASON_DUES];
    for (int id = 0; id < SEASON_KINDS; ++id) {
        if (!memcmp(s->owed[id],empty,sizeof empty)) continue;
        const SeasonDef *source = definition(id);
        if (!source) return false;
        // Earlier windows may already have closed this year. Two events
        // with the same opening date can never both have run this year.
        int years = s->opened/10000 - 1970;
        if (source->opens < def->opens) ++years;
        for (int i = 0; i < SEASON_DUES; ++i) {
            if (!s->owed[id][i]) continue;
            bool ended = id == s->id && s->over;
            int64_t limit = years;
            if (i < SEASON_REWARDS) {
                if (i >= source->reward_count) return false;
                limit += ended && season_claimed(day,i);
            } else {
                Payout pay = payment(source,i);
                if (!pay.coins && !pay.xp && !pay.jelly) return false;
                // Jobs auto-collect only when a later window starts.
                if (i == SEASON_LOAD) limit = (int64_t)(years+ended)*source->load_limit;
                if (goal_key(i)) limit += ended && i-SEASON_GOAL_PAY < s->goal;
            }
            if (s->owed[id][i] > limit) return false;
        }
    }
    if (s->done) {
        if (s->done < 0 || s->goal == def->goal_count || (!s->told && !s->over)) return false;
        const SeasonGoal *goal = &def->goals[s->goal];
        int limit = goal->type == GOAL_TASKS ? 1 << goal_total(goal) :
                    goal->type == GOAL_TREATS || goal->type == GOAL_WOOD ? goal_total(goal)+1 : 0;
        if (s->done >= limit) return false;
    }
    // The building stands from its goal to the end, wherever that finds the story.
    int site = 0;
    while (site < def->goal_count && def->goals[site].type != GOAL_PLACE) ++site;
    if (s->placed != (!s->over && s->goal > site)) return false;
    if (s->facing && (!s->placed || s->facing < 0 || s->facing >= day_facings(day,def->prop))) return false;
    // Expiry removes the site, but passing its goal still records the turn.
    if (partner(s->id)) {
        bool held = (day->season_kept.held >> s->id) & 1u;
        if (held != (!def->prop || s->goal > site)) return false;
    }
    if (!s->placed ? s->x || s->y || s->loaded || s->loading :
        s->loaded < 0 || s->loaded > def->load_limit || s->loading < 0 || s->loading > load_ticks(def) ||
        (s->loaded == def->load_limit) != !s->loading) return false;
    return (!def->launch_currency || currency_valid(s,def,site)) && jobs_valid(day,def);
}
