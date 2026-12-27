#ifndef TOWN_SEASON_H
#define TOWN_SEASON_H

#include "core/day.h"

/* Events with a window in the calendar (HEX-285). Each has an entry condition, a
 * currency of its own, a chain of goals that tells its story, jobs that earn the
 * currency, one building that makes some, and a track of rewards. What is special
 * to an event sits in season_table.c. The date comes in as an argument.
 *
 * An event is known by the date its window opened, and the next one has to open
 * later. So no change to the computer's clock can bring one back or pay it twice.
 *
 * Its jobs and its building run in real time, whatever the town's speed: the
 * calendar doesn't run any faster at 20x either. */

// Saved, including the source of each unpaid reward. Append only. Unnamed rows are absent.
typedef enum {
    NO_SEASON, SEASON_WINTER, SEASON_HALLOWEEN, SEASON_CARNIVAL, SEASON_SWEETHEARTS, SEASON_GAMES, SEASON_COUNT
} SeasonId;

typedef struct {
    const char *name;
    int who, seconds;
    bool indoors;   // In their own home, otherwise up and down the street.
    Payout reward;
    int count;      // Event currency
    int opens;      // Can be repeated from this goal on. Zero for a job of the story.
} SeasonTask;

typedef enum {
    GOAL_TASKS,     // Every task on its list, in any order
    GOAL_TREATS,    // Pick up that many treats
    GOAL_WOOD,      // Pick up that much driftwood
    GOAL_PLACE,     // The building stands
    GOAL_LAUNCH,    // Its first launch
    GOAL_TOTAL      // That much currency
} SeasonGoalType;

enum { GOAL_JOBS = 2 };
typedef struct {
    const char *name;
    SeasonGoalType type;
    int amount;
    int tasks[GOAL_JOBS]; // Task + 1
    int outfit;           // Outfit + 1, earned when the goal is done
    Payout reward;
} SeasonGoal;

typedef struct { int count, kind; } SeasonReward;

typedef struct {
    const char *name, *opening; // What the town hears when it starts
    const char *units[2];       // Its currency: one, and more
    int opens, closes;    // MMDD, both days included. An event may run past New Year.
    int resident;         // Has to live here before it starts.
    const SeasonTask *tasks;
    const SeasonGoal *goals;
    const SeasonReward *rewards; // Rising
    int task_count, goal_count, reward_count;
    // The building: seconds to load one piece, how many it holds and what each one pays.
    int prop, load_seconds, load_limit;
    Payout load_reward;
    bool treats[FOOD_COUNT];
    bool launch_currency; // Mandatory story, first launch and no outside sources: validate its gates.
} SeasonDef;
extern const SeasonDef season_defs[SEASON_COUNT];
enum { SEASON_TOP = 10000 }; // The counter stops here, as supplied.

const SeasonDef *season_def(const FirstDay *day); // The running or the last event, NULL before the first.
bool season_running(const FirstDay *day);
// The building can still be on screen under an open panel after production closes.
// Away intervals use UTC ticks. For a live frame pass its end tick, or zero if paused.
void season_away(FirstDay *day, int64_t from, int64_t to);
bool season_close(FirstDay *day, int today, int64_t now);
bool season_valid(const FirstDay *day); // The state alone. day_town checks where the building stands.

typedef enum { SEASON_SAME, SEASON_STARTED, SEASON_ENDED } SeasonChange;
// Starts and ends events. The end takes the building away, so rebuild the Town after it.
SeasonChange season_date(FirstDay *day, int today);
int season_days_left(const FirstDay *day, int today); // Counts today. Zero when none is running.
bool season_run(FirstDay *day, int ticks);            // Real ticks. True when something got ready.

// Every goal opens with a scene, and so does the farewell. The goal starts once it was shown.
bool season_untold(const FirstDay *day);
void season_told(FirstDay *day);
const SeasonGoal *season_goal(const FirstDay *day);   // NULL without a running event or after the last one
int season_progress(const FirstDay *day, int *total);
int season_missing(const FirstDay *day);              // Resident the goal waits for, or -1
void season_treat(FirstDay *day, int food);
void season_wood(FirstDay *day, int pieces);

typedef struct { Payout pay; int count; } SeasonPay;
const SeasonTask *season_task(const FirstDay *day, int who); // Started and not yet paid, or NULL
IndoorJob *season_errand(FirstDay *day, int who);            // The same job's clock, or NULL
bool season_task_open(const FirstDay *day, int task);        // Offered now, whoever is busy
bool season_task_start(FirstDay *day, int task);
bool season_task_claim(FirstDay *day, int who, SeasonPay *paid);

bool season_can_place(const FirstDay *day);
bool season_place(FirstDay *day, Town *town, Object object);
int season_index(const FirstDay *day, const Town *town);     // The building's live Town index, or -1
bool season_launch(FirstDay *day, SeasonPay *paid);

bool season_claimed(const FirstDay *day, int reward);
bool season_can_claim(const FirstDay *day, int reward);
bool season_claim(FirstDay *day, int reward);                // False if storage is full, too.

#endif
