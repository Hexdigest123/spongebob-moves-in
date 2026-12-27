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
static void select_goal(FirstDay *day, int next)
{
    const SeasonDef *def = season_def(day);
    while (next < def->goal_count && !def->goals[next].waits && !fits(day,&def->goals[next])) ++next;
    day->season.goal = def->route ? def->route(day,next) : next;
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
    for (int id = NO_SEASON+1; id < SEASON_COUNT; ++id) {
        if (season_defs[id].deliver) season_defs[id].deliver(day);
        for (int i = 0; s->owed[id] >> i; ++i)
            if (((s->owed[id] >> i) & 1u) && hand_out(day,&season_defs[id].rewards[i]))
                s->owed[id] &= ~(UINT32_C(1) << i);
    }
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
    s->placed = s->x = s->y = s->loaded = s->loading = 0;
    day->season_kept.rest = 0;
    hand_over(day);
}

static void begin(FirstDay *day, int id, int opened)
{
    Season *s = &day->season, next = {.id=id,.opened=opened};
    // Pay what still waits from the last event.
    for (int i = 0; i < SEASON_HANDS; ++i) {
        if (!s->jobs[i].task) continue;
        const SeasonTask *task = &season_def(day)->tasks[s->jobs[i].task-1];
        day_credit(day,task->reward);
        earn(s,task->count);
    }
    hand_over(day);
    memcpy(next.owed,s->owed,sizeof next.owed);
    *s = next;
    if (!season_def(day)->prop) take_turn(day); // Otherwise it counts once its building stands.
    select_goal(day,0);
}

// A full wallet holds the goal back until its reward fits.
static bool complete_goal(FirstDay *day, const SeasonGoal *goal)
{
    Season *s = &day->season;
    if (!day_credit(day,goal->reward)) return false;
    if (goal->outfit) outfit_earn(day,goal->outfit-1);
    select_goal(day,s->goal+1);
    s->done = 0;
    if (!s->over) s->told = 0;
    return true;
}

// The goal number remembers which dates have passed, even across a reload or a
// clock change. Only the dated goals pay; the scenes they overtake are missed.
static void date_goals(FirstDay *day, int today)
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
            select_goal(day,target);
            s->done = s->told = 0;
        }
        if (site >= 0) break;
        if (s->goal == i && (stopped(day) || !complete_goal(day,goal))) break;
        i = s->goal-1;
    }
}

static SeasonChange visit(FirstDay *day, int today, SeasonChange change)
{
    const SeasonDef *def = season_def(day);
    season_placement_outfit(day); // Older saves can have a confirmed placement at 1/1.
    date_goals(day,today);
    if (def->rules) def->rules(day,today,change);
    if (change == SEASON_ENDED) finish(day);
    return change;
}

SeasonChange season_date(FirstDay *day, int today)
{
    if (!day || !daily_date(today)) return SEASON_SAME;
    hand_over(day);
    if (season_running(day)) {
        int end = last_date(season_def(day),day->season.opened);
        return visit(day,today,today > end ? SEASON_ENDED : SEASON_SAME);
    }
    for (int id = NO_SEASON+1; id < SEASON_COUNT; ++id) {
        const SeasonDef *def = &season_defs[id];
        // If it came last, it's the turn of the other one.
        if (!def->name || ((day->season_kept.held >> id) & 1)) continue;
        int opened = window(def,today);
        if (opened <= day->season.opened || !day_present(day,def->resident)) continue;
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
    return season_def(day) && !day->season.told && !season_waiting(day) && season_missing(day) < 0;
}

static bool settle_goal(FirstDay *day)
{
    Season *s = &day->season;
    const SeasonDef *def = season_def(day);
    if (!def || (!s->told && !s->over) || s->goal >= def->goal_count || stopped(day)) return false;
    const SeasonGoal *goal = &def->goals[s->goal];
    return goal_progress(goal,day) >= goal_total(goal) && complete_goal(day,goal);
}

void season_placement_outfit(FirstDay *day)
{
    const SeasonGoal *goal = season_goal(day);
    if (goal && goal->type == GOAL_PRIZE && goal->outfit) settle_goal(day);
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
void season_action(FirstDay *day) { advance_goal(day,GOAL_EVENT,1); }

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
    if (!season_running(day) || task < 0 || task >= season_def(day)->task_count) return false;
    const SeasonTask *t = &season_def(day)->tasks[task];
    const Season *s = &day->season;
    if (!day_present(day,t->who) || !stands(day,t->place) || (t->until && s->goal >= t->until)) return false;
    // The scene that opens a goal also opens the jobs that come with it.
    if (t->opens) return s->goal > t->opens || (s->goal == t->opens && s->told);
    int bit = goal_bit(day,task);
    return s->told && bit && !(s->done & bit);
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

bool season_task_claim(FirstDay *day, int who, SeasonPay *paid)
{
    int slot = slot_of(day,who);
    if (slot < 0 || day->season.jobs[slot].job.phase != WORK_READY) return false;
    const SeasonTask *task = task_of(day,slot);
    int bit = task->opens ? 0 : goal_bit(day,day->season.jobs[slot].task-1);
    if (!day_credit(day,task->reward)) return false;
    Season *s = &day->season;
    s->jobs[slot] = (SeasonJob){0};
    earn(s,task->count);
    if (s->told || s->over) s->done |= bit;
    settle_goal(day);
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
    if (!season_can_place(day) || object.kind != season_def(day)->prop ||
        day_check_facing(day,town,object,-1,0) != PLACE_OK) return false;
    FirstDay next = *day;
    Season *s = &next.season;
    s->placed = 1;
    s->x = object.x;
    s->y = object.y;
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
    for (int i = 0; i < SEASON_HANDS; ++i) {
        SeasonJob hand = s->jobs[i];
        if (!hand.task) {
            if (hand.job.phase || hand.job.ticks) return false;
            continue;
        }
        const SeasonTask *task = task_of(day,i);
        if (!task || slot_of(day,task->who) != i || !day_present(day,task->who) || !stands(day,task->place) ||
            day->work[task->who].phase != WORK_IDLE) return false;
        if (hand.job.phase == WORK_READY ? hand.job.ticks != 0 :
            hand.job.phase != (task->indoors ? WORK_INSIDE : WORK_OUTSIDE) || s->over ||
            hand.job.ticks <= 0 || hand.job.ticks > task->seconds*SIM_HZ) return false;
        if (task->opens) {
            if (s->goal < task->opens) return false;
        } else {
            int bit = goal_bit(day,hand.task-1);
            if (bit ? (s->done & bit) : !overtaken(def,s->goal,hand.task-1)) return false;
        }
    }
    return def != NULL;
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
                    goal->type == GOAL_TREATS || goal->type == GOAL_WOOD || goal->type == GOAL_EVENT ?
                    goal_total(goal)+1 : 0;
        if (s->done >= limit) return false;
    }
    // The building stands from its goal to the end, wherever that finds the story.
    int site = 0;
    while (site < def->goal_count && def->goals[site].type != GOAL_PLACE) ++site;
    if (s->placed != (!s->over && s->goal > site)) return false;
    if (!s->placed ? s->x || s->y || s->loaded || s->loading :
        s->loaded < 0 || s->loaded > def->load_limit || s->loading < 0 || s->loading > load_ticks(def) ||
        (s->loaded == def->load_limit) != !s->loading) return false;
    return jobs_valid(day,def);
}
