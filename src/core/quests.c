#include "core/quests.h"
#include "core/level.h"
#include "core/preferences.h"

#include <limits.h>
#include <stddef.h>

const Payout quest_rewards[QUEST_STEPS] = {{25,10,0}, {50,15,0}, {100,25,1}};
const Payout bakery_rewards[BAKERY_STEPS] = {
    {25,10,0}, {25,15,0}, {50,20,0}, {50,25,0}, {100,30,1}
};

// Saved IDs follow this order. Earlier accomplishments count even when the
// player discovers a chain late. Only the rewards must be taken in order.
const QuestChain quest_chains[QUEST_CHAINS] = {
    {DAVE, "Lunch regular", {
        {QUEST_WISH,DAVE,1,"Serve Dave his first lunch"},
        {QUEST_BUILD,SIGN_LOT,1,"Put up a Town Sign for the lunch crowd"},
        {QUEST_WISH,DAVE,3,"Serve Dave three wishes"}
    }},
    {KRABS, "Every penny counts", {
        {QUEST_BUILD,POSTER_LOT,1,"Hang a Wanted Poster"},
        {QUEST_WORK,KRABS,1,"Collect Mr. Krabs' money count"},
        {QUEST_WORK,KRABS,3,"Collect three money counts"}
    }},
    {SQUIDWARD, "Peace at last", {
        {QUEST_BUILD,SQUIDWARD_LOT,1,"Give Squidward a home"},
        {QUEST_BUILD,HAMMOCK_LOT,1,"Set up a Palm Hammock"},
        {QUEST_WISH,SQUIDWARD,2,"Serve Squidward two wishes"}
    }},
    {PATRICK, "Follow the jellyfish", {
        {QUEST_BUILD,NET_LOT,1,"Open the Net Store"},
        {QUEST_TRIP,0,1,"Collect your first catch"},
        {QUEST_BUILD,FIELDS_LOT,1,"Mark the way to Jellyfish Fields"}
    }},
    {SPONGEBOB, "Pineapple party", {
        {QUEST_BUILD,STAND_LOT,1,"Set up the Bubble Stand"},
        {QUEST_TOAST,0,1,"Collect Jellied Toast at the Pineapple"},
        {QUEST_WORK,SPONGEBOB,1,"Collect SpongeBob's Jellyfish Dance"}
    }},
    {SANDY, "Field research", {
        {QUEST_LAND,0,2,"Buy two parcels for Sandy's lab"},
        {QUEST_BUILD,SANDY_LOT,1,"Build Sandy's Treedome"},
        {QUEST_TRIP,0,5,"Collect five catches for Sandy's study"}
    }},
    {JUDY, "A new address", {
        {QUEST_LEVEL,0,4,"Reach town level 4"},
        {QUEST_BUILD,JUDY_LOT,1,"Welcome Judy to her new home"},
        {QUEST_WISH,JUDY,2,"Serve Judy two wishes"}
    }},
    {HARRY, "Room for one more", {
        {QUEST_POPULATION,0,6,"Welcome six residents"},
        {QUEST_BUILD,HARRY_LOT,1,"Find a spot for Harry's house"},
        {QUEST_WISH,HARRY,2,"Serve Harry two wishes"}
    }},
    {SANDY, "Freshly squeezed", {
        {QUEST_BUILD,MARKET_LOT,1,"Open Barg'N-Mart for fresh fruit"},
        {QUEST_BUILD,JUICE_LOT,1,"Build the Juice Bar"},
        {QUEST_WISH,SANDY,3,"Serve Sandy three wishes"}
    }}
};

static int first_unclaimed(int claims, int count)
{
    for (int i = 0; i < count; ++i)
        if (!(claims & (1 << i))) return i;
    return -1;
}

int quest_current(const FirstDay *day, int chain)
{
    if (!day || chain < 0 || chain >= QUEST_CHAINS) return -1;
    int first = chain * QUEST_STEPS;
    int step = first_unclaimed(day->quests >> first,QUEST_STEPS);
    return step < 0 ? -1 : first+step;
}

// Additional counters are internal: the original journal uses QuestGoal for navigation.
enum { LEARNED = QUEST_POPULATION+1, CROUTONS_MADE, SALADS_MADE };
typedef struct { int goal, subject, target; } Condition;
typedef struct { Condition all[2]; } CompoundStep;

static const CompoundStep bakery_steps[BAKERY_STEPS] = {
    {.all = {{QUEST_WISH,DAVE,1}, {QUEST_BUILD,BAKERY_LOT,1}}},
    {.all = {{LEARNED,93,1}}},
    {.all = {{CROUTONS_MADE,0,1}}},
    {.all = {{LEARNED,31,1}}},
    {.all = {{SALADS_MADE,0,1}}}
};

static int progress(const FirstDay *day, int goal, int subject)
{
    switch (goal) {
    case QUEST_BUILD: return day_built(day,subject) || day_stored(day,subject);
    case QUEST_WISH: return day_present(day,subject) ? day->wishes[subject].served : 0;
    case QUEST_WORK: return day->work_done[subject];
    case QUEST_TRIP: return day->fishing_done;
    case QUEST_TOAST: return day->jelly_toast_made;
    case QUEST_LAND: return day_expansions(day);
    case QUEST_LEVEL: return town_level(day->kitchen.xp).number;
    case QUEST_POPULATION: return day_population(day);
    case LEARNED: return day_learned(day,subject);
    case CROUTONS_MADE: return day->croutons_made;
    case SALADS_MADE: return day->salads_made;
    }
    return 0;
}

static bool all_reached(const FirstDay *day, const CompoundStep *step)
{
    for (size_t i = 0; i < sizeof step->all / sizeof step->all[0]; ++i) {
        Condition c = step->all[i];
        if (c.target && progress(day,c.goal,c.subject) < c.target) return false;
    }
    return true;
}

int bakery_current(const FirstDay *day)
{
    return day ? first_unclaimed(day->extra_quests,BAKERY_STEPS) : -1;
}

bool bakery_goal_met(const FirstDay *day, int step)
{
    return day && step >= 0 && step < BAKERY_STEPS && all_reached(day,&bakery_steps[step]);
}

bool bakery_ready(const FirstDay *day, int step)
{
    return step == bakery_current(day) && bakery_goal_met(day,step);
}

int quest_progress(const FirstDay *day, int id)
{
    if (!day || id < 0 || id >= QUEST_COUNT) return 0;
    const QuestStep *q = &quest_chains[id / QUEST_STEPS].steps[id % QUEST_STEPS];
    return progress(day,q->goal,q->subject);
}

static bool reached(const FirstDay *day, int id)
{
    return quest_progress(day,id) >= quest_chains[id / QUEST_STEPS].steps[id % QUEST_STEPS].target;
}

// The starter journal reaches Town Life when both neighbors have moved in.
bool requests_open(const FirstDay *d)
{
    return d && day_built(d,BAKERY_LOT) && day_present(d,PATRICK) && day_present(d,SQUIDWARD);
}

// AutoQuest's regular guest list includes unit 3003 (both officers)
// but not Plankton or his workshop crew.
static bool guest(int who)
{
    return (unsigned)who < RESIDENT_COUNT && who != PLANKTON && !is_bot(who);
}

bool request_pending(const FirstDay *d, int who)
{
    if (!d || (unsigned)who >= RESIDENT_COUNT) return false;
    for (int i = 0; i < 2; ++i) {
        RequestLine line = d->request.line[i];
        if (line.who == who && line.target > d->wishes[who].served) return true;
    }
    return false;
}

int request_progress(const FirstDay *d)
{
    if (!d || !d->request.line[0].target) return -1;
    return 2 - request_pending(d,d->request.line[0].who) - request_pending(d,d->request.line[1].who);
}

static bool request_valid(const FirstDay *d)
{
    const RequestLine *lines = d->request.line;
    if (!lines[0].target)
        return !lines[0].who && !lines[0].food && !lines[1].who && !lines[1].food && !lines[1].target;
    if (!requests_open(d) || lines[0].who >= lines[1].who) return false;
    for (int i = 0; i < 2; ++i) {
        RequestLine line = lines[i];
        if (!guest(line.who) || line.target <= 0 ||
            !day_present(d,line.who) || !unit_accepts_food(resident_unit(line.who),line.food) ||
            !day_recipe(d,line.food)) return false;
        // A served neighbor can already have a different wish or be away.
        Wish w = d->wishes[line.who];
        if (w.served < line.target &&
            (w.served != line.target-1 || w.food != line.food || w.wait || d->usual_wish[line.who])) return false;
    }
    return true;
}

static bool can_request(const FirstDay *d, uint64_t outside, int who)
{
    // An outfit's special wish ends when he changes, so lunch can't be planned around it.
    if (!guest(who) || !(outside & resident_bit(who)) || d->usual_wish[who] ||
        !day_hungry(d,who) || day_away(d,who) || d->visits[who] > 0) return false;
    Wish w = d->wishes[who];
    return w.served < INT_MAX && d->kitchen.stock[w.food] > 0;
}

bool request_available(const FirstDay *d, uint64_t outside, TownRequest offer)
{
    if (!requests_open(d) || d->request.line[0].target || offer.line[0].who >= offer.line[1].who)
        return false;
    for (int i = 0; i < 2; ++i) {
        RequestLine line = offer.line[i];
        if (!can_request(d,outside,line.who)) return false;
        Wish w = d->wishes[line.who];
        if (line.food != w.food || line.target != w.served+1) return false;
    }
    return offer.line[0].food != offer.line[1].food || d->kitchen.stock[offer.line[0].food] >= 2;
}

// Two servings like AutoQuest's Fast Food. Use actual clouds instead of
// rolling replacement meals or drawing from the town's wish random stream.
TownRequest request_preview(const FirstDay *d, uint64_t outside, const TownRequest *after)
{
    TownRequest first = {0};
    if (!requests_open(d) || d->request.line[0].target) return first;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!can_request(d,outside,i)) continue;
        Wish a = d->wishes[i];
        for (int j = i+1; j < RESIDENT_COUNT; ++j) {
            if (!can_request(d,outside,j)) continue;
            Wish b = d->wishes[j];
            if (a.food == b.food && d->kitchen.stock[a.food] < 2) continue;
            TownRequest pair = {.line={{i,a.food,a.served+1},{j,b.food,b.served+1}}};
            if (!after || i > after->line[0].who ||
                (i == after->line[0].who && j > after->line[1].who)) return pair;
            if (!first.line[0].target) first = pair;
        }
    }
    return first;
}

Payout request_reward(TownRequest order)
{
    // The usual wish payouts happen on drop. Claim the extra 10% once.
    int total = meal_coins(order.line[0].food) + meal_coins(order.line[1].food);
    return (Payout){(total+9)/10,10,0};
}

bool day_request_accept(FirstDay *d, uint64_t outside, TownRequest offer)
{
    if (!request_available(d,outside,offer)) return false;
    d->request = offer;
    return true;
}

bool day_request_cancel(FirstDay *d)
{
    int n = request_progress(d);
    if (n < 0 || n == 2) return false;
    d->request = (TownRequest){0};
    return true;
}

bool day_request_claim(FirstDay *d, Payout *paid)
{
    if (request_progress(d) != 2 || !request_valid(d)) return false;
    Payout reward = request_reward(d->request);
    if (!day_credit(d,reward)) return false;
    d->request = (TownRequest){0};
    if (paid) *paid = reward;
    return true;
}

bool quests_valid(const FirstDay *day)
{
    if (!day || day->quests < 0 || day->quests >= (1 << QUEST_COUNT) || !request_valid(day)) return false;
    if (day->extra_quests < 0 || day->extra_quests >= (1 << BAKERY_STEPS)) return false;
    int xp = 0;
    for (int id = 0; id < QUEST_COUNT; ++id) {
        if (!(day->quests & (1 << id))) continue;
        if (id % QUEST_STEPS && !(day->quests & (1 << (id-1)))) return false;
        if (!reached(day,id)) return false;
        xp += quest_rewards[id % QUEST_STEPS].xp;
    }
    for (int step = 0; step < BAKERY_STEPS; ++step) {
        if (!(day->extra_quests & (1 << step))) continue;
        if (step && !(day->extra_quests & (1 << (step-1)))) return false;
        if (!all_reached(day,&bakery_steps[step])) return false;
        xp += bakery_rewards[step].xp;
    }
    return day->kitchen.xp >= xp;
}

bool day_quest_claim(FirstDay *day, int id, Payout *paid)
{
    if (id < 0 || id >= BAKERY_FIRST+BAKERY_STEPS || !quests_valid(day)) return false;
    int *claims, bit;
    Payout reward;
    if (id >= BAKERY_FIRST) {
        bit = id-BAKERY_FIRST;
        if (!bakery_ready(day,bit)) return false;
        claims = &day->extra_quests;
        reward = bakery_rewards[bit];
    } else {
        if (quest_current(day,id / QUEST_STEPS) != id || !reached(day,id)) return false;
        bit = id;
        claims = &day->quests;
        reward = quest_rewards[id % QUEST_STEPS];
    }
    if (!day_credit(day,reward)) return false;
    *claims |= 1 << bit;
    if (paid) *paid = reward;
    return true;
}
