#ifndef TOWN_SNOW_H
#define TOWN_SNOW_H

#include "core/day.h"

// HEX-790. Steps are one-based; step zero has never heard the first scene.
enum {
    SNOW_STEPS = 18, SNOW_ROWS = 7, SNOW_LEVEL = 8, SNOW_TRAVEL = 3*SIM_HZ,
    SNOW_FIGHT_TICKS = 60*60*SIM_HZ, FORT_RENT_TICKS = 86400*SIM_HZ,
    SNOW_EUREKA = 3829, SNOW_END = 3839, SNOW_FAREWELL = 3840
};
enum { SNOW_UNTOLD, SNOW_TOLD, SNOW_REMINDER };
typedef struct {
    const char *name;
    int who, target; // Kind, including PINEAPPLE (zero). Always the original address.
    bool indoors;
    int seconds;
    Payout reward;
} SnowTask;
typedef struct {
    int quest;
    const char *name;
    int gift; // A prize kind or the Fort, otherwise zero.
    int tasks[SNOW_ROWS]; // Index in snow_tasks; zero ends a short list. done is a bit per row.
} SnowGoal;
extern const SnowTask snow_tasks[];
extern const Payout snow_step_reward, snow_fight_reward, fort_rent;

bool snow_open(const FirstDay *day); // Also true after the story, for the free fights.
const SnowGoal *snow_goal(const FirstDay *day); // NULL outside winter or after the last step
int snow_dialogue(const FirstDay *day); // Supplied sequence number, zero if none
bool snow_told(FirstDay *day, int sequence); // On Finish or Skip. Ignores stale scenes.
bool snow_valid(const FirstDay *day);
void snow_winter(FirstDay *day, bool opening); // Called by season_date. Closing makes all jobs ready.
bool snow_run(FirstDay *day, int ticks); // Unscaled, including time away

bool snow_task_open(const FirstDay *day, int task); // Offered even if the resident is busy
bool snow_task_start(FirstDay *day, int task);
const SnowTask *snow_task(const FirstDay *day, int who); // Story job through collection
const SnowHand *snow_hand(const FirstDay *day, int who);
int snow_target(const FirstDay *day, const Town *town, int who); // Live Town index, -1 if absent
void snow_moved(FirstDay *day, int kind); // Reapproach a moved target without losing work.
IndoorJob snow_job(const FirstDay *day, int who); // Includes fights. WORK_IDLE if neither.
bool snow_claim(FirstDay *day, int who, Payout *paid); // Job pay alone; step pays separately.

bool snow_fights_open(const FirstDay *day);
bool snow_fighter(const FirstDay *day, int who); // Eligible resident, independent of availability
bool snow_fight_start(FirstDay *day, int first, int second);
int snow_partner(const FirstDay *day, int who); // Other thrower while fighting, otherwise -1

// As with prizes, call city_check_story before placement and city_sync_story after a change.
bool snow_check_place(FirstDay *day); // Also called when a prize goes up
int snow_fort_index(const FirstDay *day, const Town *town);
bool snow_fort_place(FirstDay *day, Town *town, Object object, int facing);
bool snow_fort_store(FirstDay *day, Town *town);
bool snow_fort_collect(FirstDay *day, Payout *paid);

#endif
