#include "game.h"

static const int patience[RESIDENT_COUNT] = {
    [KRABS] = 35, [SPONGEBOB] = 60, [DAVE] = 45, [PATRICK] = 52, [SQUIDWARD] = 25,
    [SANDY] = 40, [JUDY] = 48, [HARRY] = 30, [PLANKTON] = 27, [LARRY] = 42,
    [PUFF] = 32, [BOT_RED] = 36, [BOT_GREEN] = 31, [BOT_BLUE] = 44,
    [OFFICER_TALL] = 40, [OFFICER_SHORT] = 33, [NEPTUNE] = 38, [PEARL] = 34, [GENE] = 29,
    [MAN_RAY] = 26, [FRANK] = 30, [MARTHA] = 48, [TOMMY] = 45, [BILL] = 36, [SQUILLIAM] = 28,
    [KEVIN] = 26, [REG] = 30,
    [JOHN] = 30, [SUSIE] = 48, [TYLER] = 45, [SOPHIE] = 48, [LENNY] = 36, [BOB] = 45
};

static uint32_t roll(Mood *m)
{
    uint32_t x = m->random;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return m->random = x;
}

static void choose(Mood *m, bool impatient, bool squidward, bool nervous)
{
    // Always move on after one hold. Squidward mostly alternates between
    // his resting frown and a skeptical glance, even with a full stomach.
    static const int usual[FACE_COUNT] = {5, 4, 2, 2};
    static const int reserved[FACE_COUNT] = {9, 1, 5, 2};
    static const int worried[FACE_COUNT] = {0, 0, 3, 2};
    const int *weights = nervous ? worried : squidward ? reserved : usual;
    int count = impatient || nervous ? FACE_COUNT : FACE_ANNOYED;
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
        bool squidward = i == SQUIDWARD;
        if (!resident_available(g,i) && !(g->day.lagoon.phase == LAGOON_STROLL && lagoon_busy(&g->day,i))) {
            // Don't freeze a fleeting smile through the doorway and back out.
            if (squidward && m->face == FACE_HAPPY) m->face = FACE_NORMAL;
            continue;
        }
        if (!m->random) {
            m->random = (g->walk_seed ^ (i+1)*0x85ebca6bu) | 1u;
            m->face = squidward ? FACE_NORMAL : (Face)(roll(m) % FACE_ANNOYED);
            m->left = SIM_HZ + (int)(roll(m) % (2*SIM_HZ));
        }

        // walk_step owns the countdown and runs after us, including the last bite.
        int eating = g->meals[i].left;
        bool hungry = day_hungry(&g->day,i);
        if (eating || (!hungry && m->hungry_ticks)) {
            m->hungry_ticks = 0;
            // His illustrated meal ends with a pleased nod. Match it on
            // the rig for the last half-second, then the clarinet takes over.
            m->face = squidward && eating-ticks > SIM_HZ/2 ? FACE_NORMAL : FACE_HAPPY;
            m->left = squidward ? SIM_HZ/3 : 3*SIM_HZ;
        }
        // With the critic at his restaurant, Mr. Krabs keeps peering over and
        // squinting. Even a good meal only makes him smile for a moment.
        bool nervous = i == KRABS && g->day.critic.phase > CRITIC_GOING && critic_busy(&g->day,GENE);
        int calm = m->face == FACE_HAPPY ? SIM_HZ/2 : 1;
        if (nervous && m->face < FACE_CURIOUS && m->left > calm) m->left = calm;
        int limit = patience[i]*SIM_HZ;
        for (int t = eating; t < ticks; ++t) {
            // One unmistakable reaction at the limit, then occasional reprises.
            if (hungry && m->hungry_ticks < limit && ++m->hungry_ticks == limit)
                m->face = FACE_ANNOYED;
            else if (--m->left <= 0)
                choose(m,m->hungry_ticks == limit,squidward,nervous);
            else continue;
            m->left = nervous ? SIM_HZ*2/3 + (int)(roll(m) % (SIM_HZ*2/3)) :
                      squidward && m->face == FACE_HAPPY ?
                      SIM_HZ/2 + (int)(roll(m) % (SIM_HZ/3)) :
                      SIM_HZ*3/2 + (int)(roll(m) % (SIM_HZ*3/2));
        }
    }
}
