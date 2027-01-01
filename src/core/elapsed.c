#include "core/elapsed.h"
#include "core/season.h"

int work_reserve(WorkQueue *queue, int duration)
{
    int next = 0;
    for (int i = 1; i < TOWN_WORK_LIMIT; ++i)
        if (queue->free_at[i] < queue->free_at[next]) next = i;
    int start = queue->free_at[next];
    queue->free_at[next] = duration > INT_MAX-start ? INT_MAX : start+duration;
    return start;
}

int work_lot_duration(const FirstDay *day, int lot)
{
    int left = day->construction[lot];
    return day->builder == lot+1 ? left/2 + left%2 : left;
}

WorkQueue work_after_lots(const FirstDay *day)
{
    WorkQueue queue = {0};
    for (int i = 0; i < LOT_COUNT; ++i)
        if (day->construction[i]) work_reserve(&queue,work_lot_duration(day,i));
    return queue;
}

WorkQueue work_after_clearing(const FirstDay *day)
{
    WorkQueue queue = work_after_lots(day);
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i)
        if (day->clearing[i].ticks) work_reserve(&queue,day->clearing[i].ticks);
    return queue;
}

// Construction can start rent, but never another build. Use the original
// deadlines so a full wallet leaving a site at one tick cannot cause a loop.
static uint64_t advance_lots(FirstDay *day, int ticks)
{
    int due[LOT_COUNT];
    WorkQueue queue = {0};
    for (int i = 0; i < LOT_COUNT; ++i) {
        int duration = work_lot_duration(day,i);
        due[i] = duration ? work_reserve(&queue,duration)+duration : 0;
    }

    uint64_t opened = 0;
    for (int elapsed = 0; elapsed < ticks;) {
        int next = ticks;
        for (int i = 0; i < LOT_COUNT; ++i)
            if (due[i] > elapsed && due[i] < next) next = due[i];
        day_rent_step(day,next-elapsed);
        opened |= day_build_step(day,next-elapsed);
        elapsed = next;
    }
    return opened;
}

void day_checkpoint(FirstDay *day, int64_t now)
{
    if (season_running(day) && !day->season.closed) {
        int64_t *latest = &day->season.credited_until;
        if (day->saved_at > *latest) *latest = day->saved_at;
        if (now >= *latest) *latest = 0; // saved_at itself holds the high point again.
    }
    day->saved_at = now;
}

uint64_t day_elapsed(FirstDay *day, int64_t now)
{
    return day ? day_elapsed_from(day,day->saved_at,now) : 0;
}

uint64_t day_elapsed_from(FirstDay *day, int64_t then, int64_t now)
{
    if (!day || now <= 0) return 0;
    int64_t credited = day->season.credited_until > then ? day->season.credited_until : then;
    day_checkpoint(day,now);
    if (then <= 0 || now <= then) return 0;

    // All running timers fit in int and stop at pickup. Clamp before scaling.
    int64_t delta = now - then;
    int elapsed = delta > INT_MAX ? INT_MAX : (int)delta;
    bool fast = day->saved_fast;
    int work = production_ticks(elapsed,fast);
    uint64_t opened = 0;
    if (day_built(day,PINEAPPLE_LOT)) {
        day_production_step(day,elapsed,fast);
        // A home finished at or after local midnight cannot put its resident
        // into yesterday's field. Split only construction and rent; keep one
        // real-time advance for the event, even on a multi-day absence.
        const SeasonDef *def = season_def(day);
        if (def && def->roster_date && !day->season.over && !day->season.closed) {
            int date = def->roster_date(day);
            int64_t at = season_midnight(date);
            if (at != INT64_MAX && at <= now) {
                int64_t before = at-then-1;
                if (before > 0) {
                    int ticks = before >= elapsed ? work : production_ticks((int)before,fast);
                    opened = advance_lots(day,ticks);
                    work -= ticks;
                }
                season_date(day,date);
            }
        }
        season_away(day,credited,now);
        // Fixed travel delays count offline, but the walk to the sign waits.
        day_beach_step(day,elapsed,fast);
        day_school_step(day,elapsed,fast);
        day_critic_step(day,elapsed,fast,true);
    }
    return opened | advance_lots(day,work);
}
