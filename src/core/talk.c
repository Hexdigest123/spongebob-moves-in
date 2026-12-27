#include "core/talk.h"

#include <stddef.h>

// Row numbers are saved bits. Append here even if the scene enum changes.
// A lot means the first opportunity to build it, ending at site placement.
typedef struct { int scene, lot, pages; } Moment;
static const Moment moments[] = {
    {TALK_BAKERY, -1, 9}, {TALK_LAND, -1, 2}, {TALK_TOAST, -1, 2},
    {TALK_CRICKET, CHUMINATOR_LOT, 9}, {TALK_CUSTOMER, -1, 10}, {TALK_CAUGHT, -1, 9},
    {TALK_TUNA, CHUM_LOT, 14}, {TALK_ROCK, PATRICK_LOT, 1}, {TALK_MOAI, SQUIDWARD_LOT, 2},
    {TALK_POLICE, POLICE_LOT, 1}, {TALK_CINEMA, CINEMA_LOT, 2}, {TALK_JAIL, JAIL_LOT, 1},
    {TALK_JELLYSPOTTERS, KEVIN_LOT, 1}, {TALK_SPITOON, REG_LOT, 1},
};
enum { MOMENTS = sizeof moments / sizeof *moments };
_Static_assert(MOMENTS <= 29, "Keep pending flags separate from scene bits");

uint32_t talk_bit(int scene)
{
    for (int i = 0; i < MOMENTS; ++i)
        if (moments[i].scene == scene) return 1u << i;
    return 0;
}

static const Moment *reading(const FirstDay *day)
{
    if (!day->talk_moment) return NULL;
    for (int i = 0; i < MOMENTS; ++i)
        if (day->talk_moment == (1u << i)) return &moments[i];
    return NULL;
}

int talk_resume(const FirstDay *day)
{
    const Moment *moment = reading(day);
    return moment ? moment->scene : -1;
}

void talk_placed(FirstDay *day, int lot)
{
    // A higher-priority welcome can leave a saved offer waiting through
    // a map pause. Placing that site ends the offer, keeping its seen bit.
    const Moment *moment = reading(day);
    if (moment && lot >= 0 && moment->lot == lot) {
        day->talk_moment = 0;
        day->talk_page = 0;
    }
}

int talk_pages(const FirstDay *day, int scene)
{
    if (scene == TALK_BAKERY && day_expansions(day)) return 3;
    for (int i = 0; i < MOMENTS; ++i)
        if (moments[i].scene == scene) return moments[i].pages;
    return 0;
}

// What could already have happened? Older towns have no record of bun
// pickups, and a returning customer makes no sense without the first visit.
static uint32_t reached(const FirstDay *day)
{
    if (!day_built(day,BAKERY_LOT)) return 0;
    uint32_t mask = talk_bit(TALK_BAKERY) | talk_bit(TALK_TOAST);
    if (day_expansions(day)) mask |= talk_bit(TALK_LAND);
    if (day->work_done[PLANKTON]) mask |= talk_bit(TALK_CUSTOMER) | talk_bit(TALK_CAUGHT);
    for (int i = 0; i < MOMENTS; ++i) {
        int lot = moments[i].lot;
        if (lot >= 0 && (day_placed(day,lot) || day_unlocked(day,lot))) mask |= 1u << i;
    }
    return mask;
}

static uint32_t home_offers(void)
{
    return talk_bit(TALK_JELLYSPOTTERS) | talk_bit(TALK_SPITOON);
}

uint32_t talk_past(const FirstDay *day)
{
    if (!day->talks) return reached(day);
    // The first TALK saves predate both homes. Retire only offers that
    // were already available, leaving earlier queued scenes alone.
    if (day->talks & (home_offers() | TALK_HOME_PENDING)) return 0;
    return reached(day) & home_offers();
}

bool talks_valid(const FirstDay *day)
{
    uint32_t mask = day->talks;
    if (day->talk_moment) {
        const Moment *moment = reading(day);
        if (!moment || !(mask & day->talk_moment) ||
            day->talk_page < 1 || day->talk_page > talk_pages(day,moment->scene))
            return false;
        if (moment->scene == TALK_CAUGHT && day->work_done[PLANKTON] < 2) return false;
        if (moment->scene == TALK_LAND && day_has_cleared(day)) return false;
        if (moment->lot >= 0 && !day_unlocked(day,moment->lot)) return false;
    } else if (day->talk_page) return false;
    if (!mask) return true;
    uint32_t available = reached(day);
    if (!(mask & talk_bit(TALK_BAKERY)) || (mask & ~(available | TALK_BUN_PENDING | TALK_HOME_PENDING))) return false;
    if ((mask & TALK_HOME_PENDING) && (!(available & home_offers()) || (mask & home_offers()))) return false;
    if ((mask & TALK_BUN_PENDING) && (mask & talk_bit(TALK_TOAST))) return false;
    if ((mask & talk_bit(TALK_CAUGHT)) && !(mask & talk_bit(TALK_CUSTOMER))) return false;
    return true;
}

static int waiting(const FirstDay *day, uint32_t mask)
{
    if (!(mask & talk_bit(TALK_BAKERY))) return -1;
    for (int i = 0; i < MOMENTS; ++i) {
        if (mask & (1u << i)) continue;
        int scene = moments[i].scene, lot = moments[i].lot;
        if (lot >= 0 && day_unlocked(day,lot)) return scene;
        if (scene == TALK_LAND && day_expansions(day) && !day_has_cleared(day)) return scene;
        if (scene == TALK_TOAST && (mask & TALK_BUN_PENDING)) return scene;
        if (scene == TALK_CUSTOMER && day->work_done[PLANKTON] >= 1) return scene;
        if (scene == TALK_CAUGHT && day->work_done[PLANKTON] >= 2) return scene;
    }
    return -1;
}

int talk_next(const FirstDay *day, uint32_t past)
{
    if (day->karen_line || day->talk_moment) return -1;
    return waiting(day,day->talks | past);
}

bool talk_track(FirstDay *day, uint32_t past)
{
    // Keep an old town unchanged until a fresh offer is actually due.
    // Saving only the baseline lets placement retire an unshown offer.
    uint32_t before = day->talks;
    if (!before) {
        if (waiting(day,past) < 0) return false;
        day->talks = past;
    }
    // The first four-byte saves predate the two home offers. Distinguish
    // an unlock earned here from a threshold reached in that older version.
    uint32_t previous = past & home_offers();
    if (!(day->talks & (home_offers() | TALK_HOME_PENDING)) &&
        ((!(past & talk_bit(TALK_JELLYSPOTTERS)) && day_unlocked(day,KEVIN_LOT)) ||
         (!(past & talk_bit(TALK_SPITOON)) && day_unlocked(day,REG_LOT)))) {
        day->talks |= previous ? previous : TALK_HOME_PENDING;
    }
    return day->talks != before;
}
