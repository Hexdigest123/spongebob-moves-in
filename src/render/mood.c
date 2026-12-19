#include "game.h"

static const int patience[RESIDENT_COUNT] = {
    [KRABS] = 35, [SPONGEBOB] = 60, [DAVE] = 45, [PATRICK] = 52, [SQUIDWARD] = 25,
    [SANDY] = 40, [JUDY] = 48, [HARRY] = 30, [PLANKTON] = 27, [LARRY] = 42,
    [PUFF] = 32, [BOT_RED] = 36, [BOT_GREEN] = 31, [BOT_BLUE] = 44,
    [OFFICER_TALL] = 40, [OFFICER_SHORT] = 33, [NEPTUNE] = 38, [PEARL] = 34, [GENE] = 29,
    [MAN_RAY] = 26
};

static uint32_t roll(Mood *m)
{
    uint32_t x = m->random;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return m->random = x;
}

static void choose(Mood *m, bool impatient)
{
    // Favor resting faces and smiles. Always move on after one hold.
    static const int weights[FACE_COUNT] = {5, 4, 2, 2};
    int count = impatient ? FACE_COUNT : FACE_ANNOYED;
    int total = 0;
    for (int i = 0; i < count; ++i)
        if (i != (int)m->face) total += weights[i];
    int pick = (int)(roll(m) % total);
    for (int i = 0; i < count; ++i) {
        if (i == (int)m->face) continue;
        if (pick < weights[i]) {
            m->face = (Face)i;
            break;
        }
        pick -= weights[i];
    }
}

void mood_step(Game *g, int ticks)
{
    if (g->mode != STORY || ticks <= 0) return;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        Mood *m = &g->moods[i];
        if (!day_present(&g->day,i)) {
            *m = (Mood){0};
            continue;
        }
        if (!resident_available(g,i) && !(g->day.lagoon.phase == LAGOON_STROLL && lagoon_busy(&g->day,i)))
            continue;
        if (!m->random) {
            m->random = (g->walk_seed ^ (i+1)*0x85ebca6bu) | 1u;
            m->face = (Face)(roll(m) % FACE_ANNOYED);
            m->left = SIM_HZ + (int)(roll(m) % (2*SIM_HZ));
        }

        // walk_step owns the countdown and runs after us, including the last bite.
        int eating = g->meals[i].left;
        bool hungry = day_hungry(&g->day,i);
        if (eating || (!hungry && m->hungry_ticks)) {
            m->hungry_ticks = 0;
            m->face = FACE_HAPPY;
            m->left = 3*SIM_HZ;
        }
        int limit = patience[i]*SIM_HZ;
        for (int t = eating; t < ticks; ++t) {
            // One unmistakable reaction at the limit, then occasional reprises.
            if (hungry && m->hungry_ticks < limit && ++m->hungry_ticks == limit)
                m->face = FACE_ANNOYED;
            else if (--m->left <= 0)
                choose(m,m->hungry_ticks == limit);
            else continue;
            m->left = SIM_HZ*3/2 + (int)(roll(m) % (SIM_HZ*3/2));
        }
    }
}
