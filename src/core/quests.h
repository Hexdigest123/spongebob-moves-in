#ifndef TOWN_QUESTS_H
#define TOWN_QUESTS_H

#include "core/day.h"

// Each original chain owns three consecutive save bits, earliest step first.
enum { QUEST_STEPS = 3, QUEST_CHAINS = 9, QUEST_COUNT = QUEST_STEPS * QUEST_CHAINS };
enum { PEACE_AT_LAST = 2 }; // Squidward's chain. Its last reward puts Squilliam's Tower on sale.
enum { BAKERY_STEPS = 5, BAKERY_FIRST = QUEST_COUNT };
typedef enum {
    QUEST_BUILD, QUEST_WISH, QUEST_WORK, QUEST_TRIP, QUEST_TOAST,
    QUEST_LAND, QUEST_LEVEL, QUEST_POPULATION
} QuestGoal;
typedef struct {
    QuestGoal goal;
    int subject, target;
    const char *request;
} QuestStep;
typedef struct {
    Resident speaker;
    const char *title;
    QuestStep steps[QUEST_STEPS];
} QuestChain;

extern const QuestChain quest_chains[QUEST_CHAINS];
extern const Payout quest_rewards[QUEST_STEPS];
extern const Payout bakery_rewards[BAKERY_STEPS];
int bakery_current(const FirstDay *day); // zero-based step, -1 if complete or invalid
bool bakery_ready(const FirstDay *day, int step); // current step with all goals met
bool bakery_goal_met(const FirstDay *day, int step); // includes later steps
int quest_current(const FirstDay *day, int chain); // step ID, -1 if complete or invalid
int quest_progress(const FirstDay *day, int id);
bool day_quest_claim(FirstDay *day, int id, Payout *paid);
bool quests_valid(const FirstDay *day);

bool requests_open(const FirstDay *day);
bool request_pending(const FirstDay *day, int who);
int request_progress(const FirstDay *day); // -1 when idle, otherwise 0..2
TownRequest request_preview(const FirstDay *day, unsigned outside, const TownRequest *after);
bool request_available(const FirstDay *day, unsigned outside, TownRequest offer);
Payout request_reward(TownRequest order);
bool day_request_accept(FirstDay *day, unsigned outside, TownRequest offer);
bool day_request_cancel(FirstDay *day);
bool day_request_claim(FirstDay *day, Payout *paid);

#endif
