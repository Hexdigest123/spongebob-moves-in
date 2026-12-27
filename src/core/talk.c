#include "core/talk.h"

// Row numbers are saved bits. Append here even if the scene enum changes.
// A lot means the first opportunity to build it, ending at site placement.
static const struct { int scene, lot, pages; } moments[] = {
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

int talk_resume(const FirstDay *day)
{
    for (int i = 0; i < MOMENTS; ++i)
        if (day->talk_moment == (1u << i)) return moments[i].scene;
    return -1;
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

// Until the first home offer opens, distinguish a new unlock held behind
// a menu or pause from a pre-existing milestone in an older TALK save.
bool talk_track_homes(FirstDay *day, uint32_t past)
{
    if (!day->talks || (day->talks & (home_offers() | TALK_HOME_PENDING))) return false;
    if (((past & talk_bit(TALK_JELLYSPOTTERS)) || !day_unlocked(day,KEVIN_LOT)) &&
        ((past & talk_bit(TALK_SPITOON)) || !day_unlocked(day,REG_LOT))) return false;
    // Either an older offer or the flag identifies a town tracking these homes.
    day->talks |= past ? past : TALK_HOME_PENDING;
    return true;
}

bool talks_valid(const FirstDay *day)
{
    uint32_t mask = day->talks;
    if (day->talk_moment) {
        int scene = talk_resume(day);
        if (!(mask & day->talk_moment) || day->talk_page < 1 || day->talk_page > talk_pages(day,scene))
            return false;
        if (scene == TALK_CAUGHT && day->work_done[PLANKTON] < 2) return false;
        if (scene == TALK_LAND && day_has_cleared(day)) return false;
        for (int i = 0; i < MOMENTS; ++i)
            if (moments[i].scene == scene && moments[i].lot >= 0 && !day_unlocked(day,moments[i].lot))
                return false;
    } else if (day->talk_page) return false;
    if (!mask) return true;
    uint32_t available = reached(day);
    if (!(mask & talk_bit(TALK_BAKERY)) || (mask & ~(available | TALK_BUN_PENDING | TALK_HOME_PENDING))) return false;
    if ((mask & TALK_HOME_PENDING) && (!(available & home_offers()) || (mask & home_offers()))) return false;
    if ((mask & TALK_BUN_PENDING) && (mask & talk_bit(TALK_TOAST))) return false;
    if ((mask & talk_bit(TALK_CAUGHT)) && !(mask & talk_bit(TALK_CUSTOMER))) return false;
    return true;
}

int talk_next(const FirstDay *day, uint32_t past)
{
    uint32_t mask = day->talks | past;
    if (!(mask & talk_bit(TALK_BAKERY)) || day->karen_line || day->talk_moment) return -1;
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
