#include "core/snow.h"
#include "core/level.h"
#include "core/prizes.h"
#include "core/season.h"

#include <string.h>

// Tasks.csv 623–635, Recipes.csv 9201 and 9101. Like the winter story, an hour
// takes a real minute. A delivery takes one minute and a dozen takes 12 × 30 s.
// The task numbers here are saved. Append new ones.
enum {
    NO_TASK, SQ_PINE, SQ_CHUM, SB_ROCK, SB_CHUM, PAT_PINE, PAT_MOAI, PL_PINE,
    CHOCOLATES, SNICKERDOODLES, INVENT, SQ_MOVE, PL_MOVE, SB_BRING, PAT_BRING, SB_FORT, TASKS
};
const SnowTask snow_tasks[TASKS] = {
    [SQ_PINE] = {"Have Squidward Snowball SpongeBob's House!", SQUIDWARD,PINEAPPLE,false,120,{50,11,0}},
    [SQ_CHUM] = {"Have Squidward Snowball The Chum Bucket!", SQUIDWARD,CHUM_BUCKET,false,120,{50,11,0}},
    [SB_ROCK] = {"Have SpongeBob Snowball Patrick's House!", SPONGEBOB,ROCK_HOME,false,120,{50,11,0}},
    [SB_CHUM] = {"Have SpongeBob Snowball The Chum Bucket!", SPONGEBOB,CHUM_BUCKET,false,120,{50,11,0}},
    [PAT_PINE] = {"Have Patrick Snowball SpongeBob's House!", PATRICK,PINEAPPLE,false,120,{50,11,0}},
    [PAT_MOAI] = {"Have Patrick Snowball Squidward's House!", PATRICK,MOAI,false,120,{50,11,0}},
    [PL_PINE] = {"Have Plankton Snowball SpongeBob's House!", PLANKTON,PINEAPPLE,false,120,{50,11,0}},
    [CHOCOLATES] = {"Make A Dozen (12) Chocolates", SPONGEBOB,KRUSTY_KRAB,true,360,{0,60,0}},
    [SNICKERDOODLES] = {"Bake A Dozen (12) Snickerdoodles", PATRICK,BAKERY,true,360,{0,84,0}},
    [INVENT] = {"Have Plankton Try To Invent Something Cool", PLANKTON,CHUM_BUCKET,true,1440,{120,30,0}},
    [SQ_MOVE] = {"Have Squidward MOVE IN!", SQUIDWARD,FORT_SQUIDWARD,true,120,{50,11,0}},
    [PL_MOVE] = {"Have Plankton MOVE IN!", PLANKTON,FORT_SQUIDWARD,true,120,{50,11,0}},
    [SB_BRING] = {"Have SpongeBob Bring Treats To Squidward", SPONGEBOB,FORT_SQUIDWARD,true,60,{15,6,0}},
    [PAT_BRING] = {"Have Patrick Bring Treats To Plankton", PATRICK,FORT_SQUIDWARD,true,60,{15,6,0}},
    [SB_FORT] = {"Have SpongeBob Snowball Fort Squidward!", SPONGEBOB,FORT_SQUIDWARD,false,120,{50,11,0}}
};

// 3820 and 3824 contribute dialogue to the recipes. Starting 3828 opens 3830;
// its seventh row tracks the invention beside the six throws. Each pays once.
enum { PINK = 4, SILVER = 8, INVENTION = 13, SECOND_WAR = 14, PLACE_FORT = 15,
       INVENTED = 1 << 6, THROWS = INVENTED-1 };
#define SOLO(id,task) {id,snow_tasks[task].name,0,{task}}
static const SnowGoal goals[SNOW_STEPS+1] = {
    [1] = SOLO(3800,SQ_PINE),
    SOLO(3802,SB_ROCK),
    SOLO(3804,PAT_PINE),
    [PINK] = {3806,"Place the Pink Coral Tree",PINK_CORAL_TREE,{0}},
    SOLO(3808,PAT_MOAI),
    SOLO(3810,SQ_CHUM),
    SOLO(3812,PL_PINE),
    [SILVER] = {3814,"Place the Silver Tree",SILVER_TREE,{0}},
    SOLO(3816,SB_CHUM),
    {3818,"Going On The Offensive!",0,{SQ_PINE,SQ_CHUM,SB_ROCK,SB_CHUM,PAT_PINE,PAT_MOAI,PL_PINE}},
    SOLO(3822,CHOCOLATES),
    SOLO(3826,SNICKERDOODLES),
    [INVENTION] = SOLO(3828,INVENT),
    [SECOND_WAR] = {3830,"Snow Wars Saga Continues!",0,{SQ_PINE,SQ_CHUM,SB_ROCK,SB_CHUM,PAT_PINE,PAT_MOAI,INVENT}},
    [PLACE_FORT] = {3832,"Move Fort Squidward from the Suitcase into Bikini Bottom",FORT_SQUIDWARD,{0}},
    {3834,"Squidward and Plankton",0,{SQ_MOVE,PL_MOVE}},
    {3836,"SpongeBob and Patrick",0,{SB_BRING,PAT_BRING}},
    SOLO(3838,SB_FORT)
};
#undef SOLO

const Payout snow_step_reward = {25,25,0};
const Payout snow_fight_reward = {65,14,0};
const Payout fort_rent = {180,2,0};
static const int crew[SNOW_HANDS] = {SQUIDWARD,SPONGEBOB,PATRICK,PLANKTON};
static const int gifts[] = {PINK,SILVER};

static bool qualified(const FirstDay *day)
{
    if (town_level(day->kitchen.xp).number < SNOW_LEVEL) return false;
    for (int i = 0; i < SNOW_HANDS; ++i)
        if (!day_present(day,crew[i])) return false;
    return true;
}

bool snow_open(const FirstDay *day)
{
    return season_running(day) && !day->season.closed && day->season.id == SEASON_WINTER && qualified(day);
}

const SnowGoal *snow_goal(const FirstDay *day)
{
    if (!snow_open(day) || (unsigned)day->snow.step > SNOW_STEPS) return NULL;
    return &goals[day->snow.step ? day->snow.step : 1];
}

int snow_dialogue(const FirstDay *day)
{
    if (!day) return 0;
    const SnowWars *s = &day->snow;
    if (s->farewell) return SNOW_FAREWELL;
    if (!snow_open(day)) return 0;
    if (s->told == SNOW_TOLD) return s->eureka ? SNOW_EUREKA : 0;
    const SnowGoal *goal = snow_goal(day);
    return goal ? goal->quest : SNOW_END;
}

static void advance(SnowWars *s)
{
    ++s->step;
    s->told = s->done = 0;
}

static int task_mask(int step)
{
    int mask = 0;
    if (step > 0 && step <= SNOW_STEPS)
        for (int i = 0; i < SNOW_ROWS && goals[step].tasks[i]; ++i) mask |= 1 << i;
    return mask;
}

static int task_bit(int step, int task)
{
    if (step > 0 && step <= SNOW_STEPS && task > NO_TASK && task < TASKS)
        for (int i = 0; i < SNOW_ROWS; ++i)
            if (goals[step].tasks[i] == task) return 1 << i;
    return 0;
}

static void finish_jobs(SnowWars *s)
{
    if (!s->eureka && s->done == task_mask(s->step)) advance(s);
}

// A full list cannot be emptied by storing another prize. Record the gift and
// let the story continue; a build with more room can hand it over later.
static void give_trees(FirstDay *day)
{
    SnowWars *s = &day->snow;
    for (int i = 0; i < 2; ++i) {
        int step = gifts[i], kind = goals[step].gift;
        if ((s->owed & (1 << i)) || (s->step == step && s->told && !prize_count(day,kind))) {
            if (prize_win(day,kind)) s->owed &= ~(1 << i);
            else s->owed |= 1 << i;
        }
    }
}

bool snow_told(FirstDay *day, int sequence)
{
    if (!sequence || sequence != snow_dialogue(day)) return false;
    SnowWars *s = &day->snow;
    if (sequence == SNOW_FAREWELL) {
        s->farewell = 0;
    } else if (sequence == SNOW_EUREKA) {
        s->eureka = 0;
        finish_jobs(s);
    } else {
        if (!s->step) s->step = 1;
        s->told = SNOW_TOLD;
        give_trees(day);
        if (s->step == PLACE_FORT && !s->fort) {
            s->fort = FORT_STORED;
            s->rent = FORT_RENT_TICKS;
        }
        snow_check_place(day);
    }
    return true;
}

void snow_winter(FirstDay *day, bool opening)
{
    SnowWars *s = &day->snow;
    if (!s->step) return;
    if (opening) {
        s->farewell = 0;
        s->fight_pause = 0;
        if (s->owed) give_trees(day);
        return;
    }
    if (s->step <= SNOW_STEPS) {
        s->farewell = 1;
        if (s->told) s->told = SNOW_REMINDER;
    }
    for (int i = 0; i < SNOW_HANDS; ++i) s->hands[i].ticks = s->hands[i].travel = 0;
    s->fight_ticks = 0;
}

/* ---- jobs ----------------------------------------------------------------- */

static int hand_index(int who)
{
    for (int i = 0; i < SNOW_HANDS; ++i)
        if (crew[i] == who) return i;
    return -1;
}

const SnowHand *snow_hand(const FirstDay *day, int who)
{
    int i = hand_index(who);
    return day && i >= 0 && day->snow.hands[i].task ? &day->snow.hands[i] : NULL;
}

const SnowTask *snow_task(const FirstDay *day, int who)
{
    const SnowHand *h = snow_hand(day,who);
    return h && h->task > NO_TASK && h->task < TASKS ? &snow_tasks[h->task] : NULL;
}

int snow_target(const FirstDay *day, const Town *town, int who)
{
    const SnowTask *task = snow_task(day,who);
    if (task && town)
        for (int i = 0; i < town->count; ++i)
            if (town->objects[i].kind == task->target) return i;
    return -1;
}

void snow_moved(FirstDay *day, int kind)
{
    for (int i = 0; i < SNOW_HANDS; ++i) {
        SnowHand *h = &day->snow.hands[i];
        if (h->ticks && snow_tasks[h->task].target == kind) h->travel = SNOW_TRAVEL;
    }
}

bool snow_task_open(const FirstDay *day, int task)
{
    if (!snow_open(day) || day->snow.told != SNOW_TOLD) return false;
    const SnowWars *s = &day->snow;
    int bit = task_bit(s->step,task);
    if (!bit || (s->done & bit) || (task == INVENT && s->step != INVENTION)) return false;
    return snow_tasks[task].target != FORT_SQUIDWARD || s->fort == FORT_PLACED;
}

bool snow_task_start(FirstDay *day, int task)
{
    if (!snow_task_open(day,task)) return false;
    const SnowTask *t = &snow_tasks[task];
    if (!day_idle(day,t->who) || !work_valid(day)) return false;
    day->snow.hands[hand_index(t->who)] = (SnowHand){task,t->seconds*SIM_HZ,SNOW_TRAVEL};
    if (task == INVENT) advance(&day->snow);
    return true;
}

// SNOW stores a single signed LE32, even when the town has more residents.
// Only the four story hands, Mr. Krabs and Sandy have fighter bits.
static int fighter_bit(int who)
{
    if ((unsigned)who >= 31 || (who != KRABS && who != SANDY && hand_index(who) < 0)) return 0;
    return (int)(1u << who);
}

static bool fighting(const SnowWars *s, int who)
{
    return (s->fighters & fighter_bit(who)) != 0;
}

IndoorJob snow_job(const FirstDay *day, int who)
{
    if (fighting(&day->snow,who)) {
        int ticks = day->snow.fight_ticks;
        return (IndoorJob){ticks ? WORK_OUTSIDE : WORK_READY,ticks};
    }
    const SnowTask *task = snow_task(day,who);
    if (!task) return (IndoorJob){0};
    const SnowHand *h = snow_hand(day,who);
    if (h->travel) return (IndoorJob){WORK_GOING,h->travel};
    if (!h->ticks) return (IndoorJob){WORK_READY,0};
    return (IndoorJob){task->indoors ? WORK_INSIDE : WORK_OUTSIDE,h->ticks};
}

bool snow_fights_open(const FirstDay *day)
{
    return snow_open(day) && day->snow.step >= PINK;
}

bool snow_fighter(const FirstDay *day, int who)
{
    return day && fighter_bit(who) && day_present(day,who);
}

bool snow_fight_start(FirstDay *day, int first, int second)
{
    if (!snow_fights_open(day) || day->snow.fighters || day->snow.fight_pause || first == second ||
        !snow_fighter(day,first) || !snow_fighter(day,second) || !day_idle(day,first) ||
        !day_idle(day,second) || !work_valid(day)) return false;
    day->snow.fighters = fighter_bit(first) | fighter_bit(second);
    day->snow.fight_ticks = SNOW_FIGHT_TICKS;
    return true;
}

int snow_partner(const FirstDay *day, int who)
{
    if (day && day->snow.fight_ticks && fighting(&day->snow,who))
        for (int i = 0; i < RESIDENT_COUNT; ++i)
            if (i != who && fighting(&day->snow,i)) return i;
    return -1;
}

bool snow_claim(FirstDay *day, int who, Payout *paid)
{
    if (!day || snow_job(day,who).phase != WORK_READY) return false;
    SnowWars *s = &day->snow;
    if (fighting(s,who)) {
        if (!day_credit(day,snow_fight_reward)) return false;
        s->fighters &= ~fighter_bit(who);
        if (!s->fighters) s->fight_pause = ACTIVITY_COOLDOWN_TICKS;
        if (paid) *paid = snow_fight_reward;
        return true;
    }
    SnowHand *h = &s->hands[hand_index(who)];
    int bit = task_bit(s->step,h->task);
    if (!bit || (s->done & bit)) return false;
    int mask = s->step == SECOND_WAR ? (h->task == INVENT ? INVENTED : THROWS) : task_mask(s->step);
    Payout reward = snow_tasks[h->task].reward, total = reward;
    if (((s->done | bit) & mask) == mask) {
        total.coins += snow_step_reward.coins;
        total.xp += snow_step_reward.xp;
    }
    if (!day_credit(day,total)) return false;
    s->done |= bit;
    if (h->task == INVENT) s->eureka = 1;
    *h = (SnowHand){0};
    finish_jobs(s);
    if (paid) *paid = reward;
    return true;
}

static bool run_hand(SnowHand *h, int ticks)
{
    if (!h->ticks && !h->travel) return false;
    if (h->travel > ticks) {
        h->travel -= ticks;
        return false;
    }
    ticks -= h->travel;
    h->travel = 0;
    if (!h->ticks) return true;
    if (h->ticks > ticks) {
        h->ticks -= ticks;
        return false;
    }
    ticks -= h->ticks;
    h->ticks = 0;
    if (ticks < SNOW_TRAVEL) h->travel = SNOW_TRAVEL-ticks;
    return !h->travel;
}

bool snow_run(FirstDay *day, int ticks)
{
    if (!day || !day->snow.step || ticks <= 0) return false;
    SnowWars *s = &day->snow;
    if (s->fight_pause) s->fight_pause = ticks < s->fight_pause ? s->fight_pause-ticks : 0;
    bool ready = false;
    if (s->fight_ticks) {
        s->fight_ticks = ticks < s->fight_ticks ? s->fight_ticks-ticks : 0;
        ready = !s->fight_ticks;
    }
    for (int i = 0; i < SNOW_HANDS; ++i) ready |= run_hand(&s->hands[i],ticks);
    return snow_check_place(day) || ready;
}

/* ---- gifts and Fort Squidward --------------------------------------------- */

bool snow_check_place(FirstDay *day)
{
    SnowWars *s = &day->snow;
    if (s->told != SNOW_TOLD || (unsigned)s->step > SNOW_STEPS || !goals[s->step].gift || !snow_open(day)) return false;
    int kind = goals[s->step].gift;
    if (kind == FORT_SQUIDWARD) {
        if (s->fort != FORT_PLACED) return false;
    } else if (!(s->owed & (s->step == PINK ? 1 : 2)) && prize_count(day,kind) == prizes_stored(day,kind)) {
        return false;
    }
    if (!day_credit(day,snow_step_reward)) return false;
    advance(s);
    return true;
}

int snow_fort_index(const FirstDay *day, const Town *town)
{
    if (!day || day->snow.fort != FORT_PLACED || !town) return -1;
    int i = town->count-day_lights(day)-prizes_placed(day)-1;
    return i >= 0 && town->objects[i].kind == FORT_SQUIDWARD ? i : -1;
}

bool snow_fort_place(FirstDay *day, Town *town, Object object, int facing)
{
    if (!day || !town || day->snow.fort != FORT_STORED || object.kind != FORT_SQUIDWARD ||
        day_check_facing(day,town,object,-1,facing) != PLACE_OK) return false;
    FirstDay next = *day;
    next.snow.fort = FORT_PLACED;
    next.snow.x = object.x;
    next.snow.y = object.y;
    next.snow.facing = facing;
    snow_check_place(&next);
    if (!day_town(&next,town)) return false;
    *day = next;
    return true;
}

bool snow_fort_store(FirstDay *day, Town *town)
{
    if (snow_fort_index(day,town) < 0) return false;
    FirstDay next = *day;
    next.snow.fort = FORT_STORED;
    next.snow.x = next.snow.y = 0;
    // Send unfinished visitors home. A completed job keeps its return and pickup.
    for (int i = 0; i < SNOW_HANDS; ++i) {
        SnowHand *h = &next.snow.hands[i];
        if (h->ticks && snow_tasks[h->task].target == FORT_SQUIDWARD) *h = (SnowHand){0};
    }
    if (!day_town(&next,town)) return false;
    *day = next;
    return true;
}

bool snow_fort_collect(FirstDay *day, Payout *paid)
{
    if (!day || day->snow.fort != FORT_PLACED || day->snow.rent || !day_credit(day,fort_rent)) return false;
    day->snow.rent = FORT_RENT_TICKS;
    if (paid) *paid = fort_rent;
    return true;
}

/* ---- checks --------------------------------------------------------------- */

static bool available(const FirstDay *day, int who)
{
    return day_present(day,who) && day->work[who].phase == WORK_IDLE && !season_task(day,who) &&
           day_outfit_job(day,who) < 0 && !(who == SQUIDWARD && day->tuxedo.phase) &&
           !(who == PATRICK && day->builder) && !(who == PLANKTON && day->lab_ticks > 0) &&
           !(who == SPONGEBOB && (day->leash.ticks || day_sparring(day))) && !beach_busy(day,who) &&
           !outing_busy(day,who) && !school_busy(day,who) && !tiki_busy(day,who) && !lagoon_busy(day,who);
}

static bool jobs_valid(const FirstDay *day)
{
    const SnowWars *s = &day->snow;
    if ((unsigned)s->fight_ticks > SNOW_FIGHT_TICKS || (unsigned)s->fight_pause > ACTIVITY_COOLDOWN_TICKS ||
        ((s->fighters || s->fight_pause) && s->step < PINK) || (s->fighters && s->fight_pause) ||
        (s->fight_ticks && !snow_open(day))) return false;
    int count = 0, mask = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!fighting(s,i)) continue;
        if (!snow_fighter(day,i) || !available(day,i) || snow_hand(day,i)) return false;
        ++count;
        mask |= fighter_bit(i);
    }
    if (count > 2 || (s->fight_ticks && count != 2) || mask != s->fighters) return false;
    for (int i = 0; i < SNOW_HANDS; ++i) {
        SnowHand h = s->hands[i];
        if (!h.task) {
            if (h.ticks || h.travel) return false;
            continue;
        }
        int bit = task_bit(s->step,h.task);
        if (!bit || (s->done & bit) || !available(day,crew[i])) return false;
        const SnowTask *t = &snow_tasks[h.task];
        if (crew[i] != t->who || (unsigned)h.travel > SNOW_TRAVEL || h.ticks < 0 || h.ticks > t->seconds*SIM_HZ ||
            (h.ticks && t->target == FORT_SQUIDWARD && s->fort != FORT_PLACED) ||
            ((h.ticks || h.travel) && (!snow_open(day) || (s->told != SNOW_TOLD && h.task != INVENT))) ||
            (!s->told && h.task != INVENT)) return false;
    }
    return true;
}

bool snow_valid(const FirstDay *day)
{
    static const SnowWars none;
    const SnowWars *s = &day->snow;
    if (!s->step) return !memcmp(s,&none,sizeof none);
    if ((unsigned)s->step > SNOW_STEPS+1 || !qualified(day) || !season_def(day) ||
        (unsigned)s->told > SNOW_REMINDER || (unsigned)s->eureka > 1 || (unsigned)s->farewell > 1 ||
        (unsigned)s->owed > 3 || (s->farewell && snow_open(day)) ||
        (s->step == 1 && !s->told) || (s->step > SNOW_STEPS && s->told == SNOW_REMINDER) ||
        (s->step <= SNOW_STEPS && s->told == SNOW_TOLD && !snow_open(day))) return false;
    int mask = task_mask(s->step);
    if ((s->done & ~mask) || (mask && s->done == mask && !s->eureka) ||
        (!s->told && s->done && !(s->step == SECOND_WAR && s->done == INVENTED))) return false;
    if (s->step == SECOND_WAR) {
        const SnowHand *h = snow_hand(day,PLANKTON);
        if (s->done & INVENTED) {
            if (h || (!s->told && !s->eureka)) return false;
        } else if (!h || h->task != INVENT || s->eureka) return false;
    } else if (s->eureka || (s->step == INVENTION && snow_hand(day,PLANKTON))) return false;
    for (int i = 0; i < 2; ++i) {
        bool given = s->step > gifts[i] || (s->step == gifts[i] && s->told);
        bool owed = (s->owed & (1 << i)) != 0;
        if (owed && (!given || prize_count(day,goals[gifts[i]].gift))) return false;
        if (given && !owed && !prize_count(day,goals[gifts[i]].gift)) return false;
    }
    bool owns = s->step > PLACE_FORT || (s->step == PLACE_FORT && s->told);
    if ((unsigned)s->fort > FORT_PLACED || owns != (s->fort != FORT_NONE) ||
        (s->fort != FORT_PLACED && (s->x || s->y)) || (!owns && (s->rent || s->facing)) ||
        (unsigned)s->rent > FORT_RENT_TICKS || (unsigned)s->facing > 3 ||
        (s->facing && !catalog_flippable(FORT_SQUIDWARD)) ||
        (s->facing > 1 && !catalog_rotatable(FORT_SQUIDWARD))) return false;
    return jobs_valid(day);
}
