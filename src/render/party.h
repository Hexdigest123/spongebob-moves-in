#ifndef TOWN_PARTY_H
#define TOWN_PARTY_H

#include "game.h"

// Stadium Rave: 48 bars at 125 BPM. A beat is 14.4 simulation ticks;
// rounding that to whole ticks would put the lights out of sync.
#define PARTY_BEAT (60.f/125.f)
#define PARTY_LOOP (192*PARTY_BEAT)
float party_seconds(const Game *g);

static inline bool party_active(const Game *g)
{
    return g->mode == STORY && g->day.work[SPONGEBOB].phase == WORK_INSIDE &&
           !contest_member(&g->day,SPONGEBOB);
}

Rectangle party_box(const Game *g, Rectangle box);
Color party_color(const Game *g, float *pulse);
void draw_party(const Game *g, Rectangle box, bool flipped);

#endif
