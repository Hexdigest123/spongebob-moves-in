#include "core/talk.h"

// Row numbers are saved bits. Append here even if the scene enum changes.
// A lot means the first opportunity to build it, ending at site placement.
static const struct { int scene, lot; } moments[] = {
    {TALK_BAKERY, -1}, {TALK_LAND, -1}, {TALK_TOAST, -1},
    {TALK_CRICKET, CHUMINATOR_LOT}, {TALK_CUSTOMER, -1}, {TALK_CAUGHT, -1},
    {TALK_TUNA, CHUM_LOT}, {TALK_ROCK, PATRICK_LOT}, {TALK_MOAI, SQUIDWARD_LOT},
    {TALK_POLICE, POLICE_LOT}, {TALK_CINEMA, CINEMA_LOT}, {TALK_JAIL, JAIL_LOT},
};
enum { MOMENTS = sizeof moments / sizeof *moments };
_Static_assert(MOMENTS <= 30, "Keep the bun pickup separate from scene bits");

uint32_t talk_bit(int scene)
{
    for (int i = 0; i < MOMENTS; ++i)
        if (moments[i].scene == scene) return 1u << i;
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

uint32_t talk_past(const FirstDay *day)
{
    return day->talks ? 0 : reached(day);
}

bool talks_valid(const FirstDay *day)
{
    uint32_t mask = day->talks;
    if (!mask) return true;
    if (!(mask & talk_bit(TALK_BAKERY)) || (mask & ~(reached(day) | TALK_BUN_PENDING))) return false;
    if ((mask & TALK_BUN_PENDING) && (mask & talk_bit(TALK_TOAST))) return false;
    if ((mask & talk_bit(TALK_CAUGHT)) && !(mask & talk_bit(TALK_CUSTOMER))) return false;
    return true;
}

int talk_next(const FirstDay *day, uint32_t past)
{
    uint32_t mask = day->talks | past;
    if (!(mask & talk_bit(TALK_BAKERY)) || day->karen_line) return -1;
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
