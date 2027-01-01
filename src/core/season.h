#ifndef TOWN_SEASON_H
#define TOWN_SEASON_H

#include "core/day.h"

/* Events with a window in the calendar (HEX-285). Each has an entry condition, a
 * currency of its own, a chain of goals that tells its story, jobs that earn the
 * currency, an optional building, and a track of rewards. What is special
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

// A field that a table leaves out is zero, and zero turns it off.
typedef struct {
    const char *name;
    int who, seconds;
    bool indoors;   // At place below; otherwise up and down the street.
    Payout reward;
    int count;      // Event currency
    int opens;      // Index of the goal that opens this repeatable job. Zero for a job of the story.
    int place;      // Where an indoor job is: AT_EVENT, or Lot + 1. Zero for their own home.
} SeasonTask;
enum { AT_EVENT = -1 }; // In the event's building

typedef enum {
    GOAL_TASKS,     // Every task on its list, in any order
    GOAL_TREATS,    // Pick up that many treats
    GOAL_WOOD,      // Pick up that much driftwood
    GOAL_PLACE,     // The building stands
    GOAL_LAUNCH,    // Its first launch. Pay through load_reward only.
    GOAL_TOTAL,     // That much currency
    GOAL_PRIZE,     // A decoration from the track stands in town. If it was reached, the goal hands it over.
    GOAL_DATE       // On this date skip unfinished goals through this one, stopping for GOAL_PLACE.
} SeasonGoalType;

enum { GOAL_JOBS = 3 };
#define CAST(who) (UINT64_C(1) << (who))
typedef struct {
    const char *name;
    SeasonGoalType type;
    int amount;
    int tasks[GOAL_JOBS]; // Task + 1. Use distinct indexes across a date jump.
    int outfit;           // Outfit + 1, earned when the goal is done
    Payout reward;
    int prize;            // For GOAL_PRIZE: the decoration's place on the track + 1
    // What the goal needs: everyone in cast, this building, and those its jobs are in. If something is missing
    // when the story gets there, the goal is left out for good. A run of goals with the same needs stays or goes
    // as a whole. Never for GOAL_PLACE. People with a job who aren't in cast are waited for.
    uint64_t cast;        // CAST(SANDY)|CAST(LARRY)
    int building;         // Lot + 1, even for a goal without jobs. Zero needs no extra building.
    bool waits;           // The story stops here instead, and goes on once nothing is missing.
    int date;             // GOAL_DATE: MMDD in calendar order from opens, including across New Year.
} SeasonGoal;

typedef struct {
    int count, kind;
    int ride, coins;      // RideKind + 1 in place of a kind, and what it pays if the town has that ride already
    int outfit;           // Outfit + 1. A second copy pays coins.
    bool (*earned)(const FirstDay *day); // A story award instead of a numeric threshold
} SeasonReward;

typedef enum { SEASON_SAME, SEASON_STARTED, SEASON_ENDED } SeasonChange;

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
    // With load_limit zero it can still host jobs, but makes neither currency nor rent.
    int prop, load_seconds, load_limit;
    Payout load_reward;
    bool treats[FOOD_COUNT];
    bool launch_currency; // Mandatory story, first launch and no outside sources: validate its gates.

    int turns;            // SeasonId with the same window that it takes turns with. The lower number comes first.
    const char *aim;      // What it is all about, for the panel while no goal is open
    int places;           // Limit on repeated jobs at AT_EVENT until collection. Zero uses only SEASON_HANDS.
    bool rent;            // The building pays load_reward but no currency, and is empty at first.
    int gift, gift_count, gift_seconds; // BOUQUET or CAPSIZE, the currency for giving one away, and the pause after it
    bool fixed_site;      // A distinct Story site kind that turns only in Sandbox.
    // Once per valid season_date for this event, after its date goals. STARTED sees the new
    // event, SAME includes repeated dates and clock changes, ENDED runs before removal and
    // automatic claims. ENDED can credit a final award with season_earn; clocks, gifts and
    // new assignments are closed. Don't call season_date here.
    void (*rules)(FirstDay *day, int today, SeasonChange change);
    // Optional event state lives outside SEAS. The same real clock runs live and away.
    bool (*can_place)(const FirstDay *day);
    void (*placed)(FirstDay *day);
    bool (*run)(FirstDay *day, int ticks);
    void (*told)(FirstDay *day);  // After acknowledging a scene, before settling its goal
    void (*leave)(FirstDay *day); // After the last payments, before replacing the table
    int (*roster_date)(const FirstDay *day); // First date when new arrivals no longer qualify, or zero
} SeasonDef;
extern const SeasonDef season_defs[SEASON_COUNT];
enum { SEASON_TOP = 10000 }; // The counter stops here, as supplied.

const SeasonDef *season_def(const FirstDay *day); // The running or the last event, NULL before the first.
bool season_running(const FirstDay *day);
// The building can still be on screen under an open panel after production closes.
// Away intervals use UTC ticks. For a live frame pass its end tick, or zero if paused.
void season_away(FirstDay *day, int64_t from, int64_t to);
int64_t season_midnight(int date); // Local date to UTC ticks, INT64_MAX if unavailable
bool season_close(FirstDay *day, int today, int64_t now);
bool season_valid(const FirstDay *day); // The state alone. day_town checks where the building stands.

// Starts and ends events. The end takes the building away, so rebuild the Town after it.
// Check again after placing a late building. SEASON_SAME can still advance goals and rules.
SeasonChange season_date(FirstDay *day, int today);
// After first placement on an already visited date, resume only the goals that stopped at the site.
void season_resume_date(FirstDay *day, int today);
int season_days_left(const FirstDay *day, int today); // Counts today. Zero when none is running.
bool season_run(FirstDay *day, int ticks);            // Real ticks. True when something got ready.

// Every goal opens with a scene, and so does the farewell. The goal starts once it was shown.
bool season_untold(const FirstDay *day);
void season_told(FirstDay *day);
const SeasonGoal *season_goal(const FirstDay *day);   // NULL outside the event, while waiting or after the last goal
int season_progress(const FirstDay *day, int *total);
int season_missing(const FirstDay *day);              // Resident the goal waits for, or -1
bool season_waiting(const FirstDay *day);             // Stopped by `waits`: no goal to show, only the aim
void season_treat(FirstDay *day, int food);
void season_wood(FirstDay *day, int pieces);

typedef struct { Payout pay; int count; } SeasonPay;
const SeasonTask *season_task(const FirstDay *day, int who); // Started and not yet paid, or NULL
IndoorJob *season_errand(FirstDay *day, int who);            // The same job's clock, or NULL
bool season_task_open(const FirstDay *day, int task);        // Offered now, whoever is busy
bool season_task_start(FirstDay *day, int task);
bool season_task_claim(FirstDay *day, int who, SeasonPay *paid);
int season_free_places(const FirstDay *day);                 // In its building, for repeated jobs. The story takes none.

void season_earn(FirstDay *day, int count);                  // Positive outside earnings while running, capped at SEASON_TOP
int season_gift(const FirstDay *day, int food);              // Currency for giving this away now, or zero
void season_give(FirstDay *day, int food);

bool season_can_place(const FirstDay *day);
// For City land, check the same facing with city_check_story before placement and sync afterwards.
bool season_place(FirstDay *day, Town *town, Object object);
bool season_place_facing(FirstDay *day, Town *town, Object object, int facing);
int season_index(const FirstDay *day, const Town *town);     // The building's live Town index, or -1
bool season_launch(FirstDay *day, SeasonPay *paid);

bool season_claimed(const FirstDay *day, int reward);
bool season_can_claim(const FirstDay *day, int reward);
bool season_claim(FirstDay *day, int reward);                // False if storage is full, too.
int season_coins(const FirstDay *day, int reward);           // For an already owned ride or outfit

#endif
