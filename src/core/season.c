#include "core/season.h"
#include "core/daily.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "core/rides.h"

#include <string.h>

_Static_assert((int)SEASON_COUNT <= (int)SEASON_KINDS, "Extend the masks of owed rewards");

/* ---- the event ------------------------------------------------------------ */

const SeasonDef *season_def(const FirstDay *day)
{
    int id = day ? day->season.id : NO_SEASON;
    return id > NO_SEASON && id < SEASON_COUNT && season_defs[id].name ? &season_defs[id] : NULL;
}

bool season_running(const FirstDay *day)
{
    return season_def(day) && !day->season.over;
}

static uint32_t reached(const SeasonDef *def, int count)
{
    uint32_t mask = 0;
    for (int i = 0; i < def->reward_count; ++i)
        if (count >= def->rewards[i].count) mask |= UINT32_C(1) << i;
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
    return (opened/10000+(def->closes < def->opens))*10000+def->closes;
}

int season_days_left(const FirstDay *day, int today)
{
    if (!season_running(day) || !daily_date(today)) return 0;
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
    int other = season_defs[id].turns;
    return season_defs[id].name && season_defs[other].name ? other : 0;
}

static void take_turn(FirstDay *day)
{
    int id = day->season.id, other = partner(id);
    uint32_t *held = &day->season_kept.held;
    if (other) *held = (*held & ~(UINT32_C(1) << other)) | (UINT32_C(1) << id);
}

// A ride stands once per town. Another one is worth its price.
static int spare_ride(const FirstDay *day, const SeasonReward *reward)
{
    if (!reward->ride) return 0;
    return ((day->season_kept.rides | day->rides_built) >> (reward->ride-1)) & 1 ? reward->coins : 0;
}

static bool hand_out(FirstDay *day, const SeasonReward *reward)
{
    if (!reward->ride) return prize_win(day,reward->kind);
    if (!day_credit(day,(Payout){spare_ride(day,reward),0,0})) return false;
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
        uint32_t due = reached(def,s->count) & ~(uint32_t)s->claimed;
        s->owed[s->id] |= due;
        s->claimed |= (int)due;
    }
    for (int id = NO_SEASON+1; id < SEASON_COUNT; ++id)
        for (int i = 0; s->owed[id] >> i; ++i)
            if (((s->owed[id] >> i) & 1u) && hand_out(day,&season_defs[id].rewards[i]))
                s->owed[id] &= ~(UINT32_C(1) << i);
}

static void finish(FirstDay *day)
{
    Season *s = &day->season;
    const SeasonDef *def = season_def(day);
    // What the building holds counts. A town that was closed has had the time to load it.
    day_credit(day,load_pay(def,s->loaded));
    if (!def->rent) earn(s,s->loaded);
    // Everyone comes home with what they have. The pickups wait as long as they need to.
    for (int i = 0; i < SEASON_HANDS; ++i)
        if (s->jobs[i].task) s->jobs[i].job = (IndoorJob){WORK_READY,0};
    s->over = 1;
    s->told = 0;
    s->placed = s->x = s->y = s->facing = s->loaded = s->loading = 0;
    day->season_kept.rest = 0;
    hand_over(day);
}

static void complete_task(FirstDay *day, int slot, const SeasonTask *task);

static void begin(FirstDay *day, int id, int opened)
{
    Season *s = &day->season, next = {.id=id,.opened=opened};
    // The last pickup can still finish a goal and earn its outfit.
    for (int i = 0; i < SEASON_HANDS; ++i) {
        if (!s->jobs[i].task) continue;
        const SeasonTask *task = &season_def(day)->tasks[s->jobs[i].task-1];
        day_credit(day,task->reward);
        complete_task(day,i,task);
    }
    hand_over(day);
    memcpy(next.owed,s->owed,sizeof next.owed);
    *s = next;
    if (!season_def(day)->prop) take_turn(day); // Otherwise it counts once its building stands.
    skip(day);
}

SeasonChange season_date(FirstDay *day, int today)
{
    if (!day || !daily_date(today)) return SEASON_SAME;
    hand_over(day);
    if (season_running(day)) {
        // An earlier date only means that the clock was set back.
        if (today <= last_date(season_def(day),day->season.opened)) return SEASON_SAME;
        finish(day);
        return SEASON_ENDED;
    }
    for (int id = NO_SEASON+1; id < SEASON_COUNT; ++id) {
        const SeasonDef *def = &season_defs[id];
        // If it came last, it's the turn of the other one.
        if (!def->name || ((day->season_kept.held >> id) & 1)) continue;
        int opened = window(def,today);
        if (opened <= day->season.opened || !day_present(day,def->resident)) continue;
        begin(day,id,opened);
        return SEASON_STARTED;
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

static int missing_worker(const FirstDay *day, const SeasonGoal *goal)
{
    for (int i = 0; goal && i < GOAL_JOBS && goal->tasks[i]; ++i) {
        int who = season_def(day)->tasks[goal->tasks[i]-1].who;
        if (!day_present(day,who)) return who;
    }
    return -1;
}

int season_missing(const FirstDay *day)
{
    return missing_worker(day,season_goal(day));
}

static bool scene_ready(const FirstDay *day, const SeasonGoal *goal)
{
    return fits(day,goal) && missing_worker(day,goal) < 0;
}

bool season_untold(const FirstDay *day)
{
    // A scene doesn't start before everyone its goal needs lives here.
    return season_def(day) && !day->season.told && !season_waiting(day) && season_missing(day) < 0;
}

// A full wallet holds the goal back until its reward fits.
static bool settle_goal(FirstDay *day)
{
    Season *s = &day->season;
    const SeasonDef *def = season_def(day);
    if (!def || (!s->told && !s->over) || s->goal >= def->goal_count || stopped(day)) return false;
    const SeasonGoal *goal = &def->goals[s->goal];
    if (goal_progress(goal,day) < goal_total(goal) || !day_credit(day,goal->reward)) return false;
    if (goal->outfit) outfit_earn(day,goal->outfit-1);
    ++s->goal;
    s->done = 0;
    if (!s->over) s->told = 0;
    skip(day);
    return true;
}

void season_told(FirstDay *day)
{
    if (!season_untold(day)) return;
    day->season.told = 1;
    const SeasonGoal *goal = season_goal(day);
    if (goal && goal->type == GOAL_PRIZE) season_claim(day,goal->prize-1); // It's in storage now, if it was reached.
    if (!day->season.over) settle_goal(day);
}

static void advance_goal(FirstDay *day, SeasonGoalType type, int amount)
{
    const SeasonGoal *goal = season_goal(day);
    if (!goal || !day->season.told || goal->type != type || amount <= 0) return;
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

// The bit of a story task within the current goal, or zero.
static int goal_bit(const FirstDay *day, int task)
{
    const SeasonDef *def = season_def(day);
    if (!def || day->season.goal >= def->goal_count) return 0;
    const SeasonGoal *goal = &def->goals[day->season.goal];
    for (int i = 0; goal->type == GOAL_TASKS && i < GOAL_JOBS; ++i)
        if (goal->tasks[i] == task+1) return 1 << i;
    return 0;
}

bool season_task_open(const FirstDay *day, int task)
{
    if (!season_running(day) || task < 0 || task >= season_def(day)->task_count) return false;
    const SeasonTask *t = &season_def(day)->tasks[task];
    const Season *s = &day->season;
    if (!day_present(day,t->who) || !stands(day,t->place)) return false;
    // The scene that opens a goal also opens the jobs that come with it.
    if (t->opens) return s->goal > t->opens || (s->goal == t->opens && s->told);
    int bit = goal_bit(day,task);
    return s->told && bit && !(s->done & bit) && scene_ready(day,&season_def(day)->goals[s->goal]);
}

int season_free_places(const FirstDay *day)
{
    if (!season_running(day) || !day->season.placed) return 0;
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

static void complete_task(FirstDay *day, int slot, const SeasonTask *task)
{
    Season *s = &day->season;
    if (!task->opens) s->done |= goal_bit(day,s->jobs[slot].task-1);
    s->jobs[slot] = (SeasonJob){0};
    earn(s,task->count);
    settle_goal(day);
}

bool season_task_claim(FirstDay *day, int who, SeasonPay *paid)
{
    int slot = slot_of(day,who);
    if (slot < 0 || day->season.jobs[slot].job.phase != WORK_READY) return false;
    const SeasonTask *task = task_of(day,slot);
    if (!day_credit(day,task->reward)) return false;
    complete_task(day,slot,task);
    hand_over(day);
    if (paid) *paid = (SeasonPay){task->reward,task->count};
    return true;
}

bool season_run(FirstDay *day, int ticks)
{
    if (!season_running(day) || ticks <= 0) return false;
    Season *s = &day->season;
    const SeasonDef *def = season_def(day);
    int *rest = &day->season_kept.rest;
    *rest = ticks < *rest ? *rest-ticks : 0;
    bool ready = false;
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
    if (!season_running(day) || count <= 0) return;
    earn(&day->season,count);
    settle_goal(day);
}

int season_gift(const FirstDay *day, int food)
{
    if (!season_running(day) || day->season_kept.rest || food != season_def(day)->gift) return 0;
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
    return goal && goal->type == GOAL_PLACE && day->season.told && !day->season.placed;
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
    if (!season_running(day) || !day->season.placed || !day->season.loaded) return false;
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
           day->season.count >= season_def(day)->rewards[reward].count && !season_claimed(day,reward);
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
    return spare_ride(day,&season_def(day)->rewards[reward]);
}

/* ---- checks --------------------------------------------------------------- */

// February has no skippable goals. Count only collected jobs, in story order:
// pickups after a threshold add to that minimum. Gifts and shifts can add more.
static bool mandatory_progress(const FirstDay *day, const SeasonDef *def)
{
    const Season *s = &day->season;
    int minimum = 0;
    for (int i = 0; i <= s->goal && i < def->goal_count; ++i) {
        const SeasonGoal *goal = &def->goals[i];
        bool past = i < s->goal;
        // After removal, told is the farewell, even if the story was waiting.
        if ((past || s->done || (!s->over && s->told)) && !scene_ready(day,goal)) return false;
        if (goal->type == GOAL_TASKS) {
            for (int j = 0; j < GOAL_JOBS && goal->tasks[j]; ++j)
                if (past || (s->done & (1 << j)))
                    minimum += def->tasks[goal->tasks[j]-1].count;
        } else if (goal->type == GOAL_TOTAL) {
            if (past && goal->amount > minimum) minimum = goal->amount;
            // An unpaid reward can hold progress here. A free gate advances immediately.
            if (!past && s->told && !s->over && s->count >= goal->amount &&
                !goal->reward.coins && !goal->reward.xp && !goal->reward.jelly) return false;
        }
    }
    return s->count >= (minimum < SEASON_TOP ? minimum : SEASON_TOP);
}

static bool jobs_valid(const FirstDay *day, const SeasonDef *def)
{
    const Season *s = &day->season;
    int shifts = 0;
    for (int i = 0; i < SEASON_HANDS; ++i) {
        SeasonJob hand = s->jobs[i];
        if (!hand.task) {
            if (hand.job.phase || hand.job.ticks) return false;
            continue;
        }
        const SeasonTask *task = task_of(day,i);
        if (!task || slot_of(day,task->who) != i || !day_present(day,task->who) || !stands(day,task->place) ||
            day->work[task->who].phase != WORK_IDLE ||
            (task->who == GENE && day->critic.phase) ||
            (task->who == PLANKTON && day->lab_ticks > 0)) return false;
        if (hand.job.phase == WORK_READY ? hand.job.ticks != 0 :
            hand.job.phase != (task->indoors ? WORK_INSIDE : WORK_OUTSIDE) || s->over ||
            hand.job.ticks <= 0 || hand.job.ticks > task->seconds*SIM_HZ) return false;
        int bit = goal_bit(day,hand.task-1);
        if (task->opens ? s->goal < task->opens : !bit || (s->done & bit)) return false;
        if (s->over && !task->opens && !scene_ready(day,&def->goals[s->goal])) return false;
        if (!s->over && !season_task_open(day,hand.task-1)) return false;
        if (task->opens && task->place == AT_EVENT) ++shifts;
    }
    return !def->places || shifts <= def->places;
}

static bool kept_valid(const FirstDay *day)
{
    const SeasonKept *kept = &day->season_kept;
    int rest = season_running(day) ? season_def(day)->gift_seconds*SIM_HZ : 0;
    if (kept->rides >> RIDE_KINDS || kept->rest < 0 || kept->rest > rest) return false;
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
    const SeasonDef *def = season_def(day);
    if (!def || !daily_date(s->opened) || s->opened%10000 != def->opens || !day_present(day,def->resident) ||
        (unsigned)s->over > 1 || (unsigned)s->told > 1 || (unsigned)s->placed > 1 ||
        s->count < 0 || s->count > SEASON_TOP || (unsigned)s->goal > (unsigned)def->goal_count) return false;
    uint32_t due = reached(def,s->count), claimed = (uint32_t)s->claimed;
    if (s->claimed < 0 || (claimed & ~due) || (s->over && claimed != due)) return false;
    for (int id = 0; id < SEASON_KINDS; ++id) {
        int rewards = id > NO_SEASON && id < SEASON_COUNT && season_defs[id].name ? season_defs[id].reward_count : 0;
        if (s->owed[id] >> rewards) return false;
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
    // Finishing removes the building but leaves both the goal and its turn recorded.
    int other = partner(s->id);
    if (other) {
        bool taken = !def->prop || s->goal > site;
        if (((day->season_kept.held >> s->id) & 1u) != taken) return false;
        // With identical entry rules, the earlier table would have won the
        // scan in season_date unless it was still holding the previous turn.
        const SeasonDef *first = &season_defs[other];
        if (!taken && other < s->id && first->opens == def->opens && first->closes == def->closes &&
            first->resident == def->resident && !((day->season_kept.held >> other) & 1u)) return false;
    }
    if (!s->placed ? s->x || s->y || s->loaded || s->loading :
        s->loaded < 0 || s->loaded > def->load_limit || s->loading < 0 || s->loading > load_ticks(def) ||
        (s->loaded == def->load_limit) != !s->loading) return false;
    return (!def->mandatory_story || mandatory_progress(day,def)) && jobs_valid(day,def);
}
