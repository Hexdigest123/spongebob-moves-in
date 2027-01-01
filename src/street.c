#include "editor.h"
#include "core/counter.h"
#include "core/festival.h"
#include "render/hunt.h"
#include "render/party.h"

// Count only sales by the counter. Construction and other changes to the
// wallet on this same tick belong to their own notices.
static bool households(Game *g)
{
    int portions = counter_held(g->city,-1);
    const Festival *festival = portions ? festival_active(g->city) : NULL;
    int credited = festival ? festival->count : 0;
    Payout wallet = {g->day.kitchen.coins,g->day.kitchen.xp,g->day.jelly};
    bool ready = city_street_step(g->city,1,g->fast);
    if (portions && ready) {
        int served = portions-counter_held(g->city,-1);
        if (served > 0) {
            g->counter_meals += served;
            if (festival && festival->count > credited) g->counter_festival = true;
            g->counter_rewards.coins += g->day.kitchen.coins-wallet.coins;
            g->counter_rewards.xp += g->day.kitchen.xp-wallet.xp;
            g->counter_rewards.jelly += g->day.jelly-wallet.jelly;
        }
    }
    return ready;
}

static void performances(Game *g)
{
    // Phrases and repetitions follow active seconds even at 20x.
    g->party_ticks = party_active(g) ? g->party_ticks+1 : 0;
    if (g->day.work[SANDY].phase != WORK_SPAR)
        g->spar_ticks = 0;
    else if (!enjoying_meal(g,SANDY) && !enjoying_meal(g,SPONGEBOB))
        ++g->spar_ticks;
    bool parade = g->day.work[SQUIDWARD].phase == WORK_OUTSIDE &&
                  !g->meals[SQUIDWARD].left && !g->clarinet_left;
    g->parade_ticks = parade ? (g->parade_ticks+1) % PARADE_PHRASE : 0;
    if (g->day.work[PLANKTON].phase != WORK_OUTSIDE)
        g->drum_ticks = 0;
    else if (!enjoying_meal(g,PLANKTON))
        g->drum_ticks = (g->drum_ticks+1) % DRUM_PHRASE;
    g->lift_ticks = g->day.work[PATRICK].phase == WORK_OUTSIDE ? g->lift_ticks+1 : 0;
}

// sim_advance has already counted the frame. Expose each tick's clock and
// actual street to the next decision, even on a frame spanning a corner.
StreetFrame story_street_step(Game *g, int ticks)
{
    StreetFrame frame = {0};
    unsigned long long end = g->clock.ticks;
    for (int left = ticks; left > 0; --left) {
        g->clock.ticks = end-(left-1);
        jelly_step(g,1);
        if (g->level_ticks > 0) --g->level_ticks;
        if (g->panel == NO_PANEL && g->tool == BROWSE) {
            if (g->focus_left > 0 && !g->activity_open) g->focus_left -= 1.f/SIM_HZ;
            if (g->find_left > 0) g->find_left -= 1.f/SIM_HZ;
            if (g->house_highlight > 0) g->house_highlight -= 1.f/SIM_HZ;
            if (g->drag_food < 0 && g->discovery_ticks > 0) --g->discovery_ticks;
        }

        FirstDay before = g->day;
        int pause = shore_reaction(g);
        mood_step(g,1);
        animate_steps(g,1);
        // A successful build later in the tick also releases Patrick.
        frame.builder_blocked |= before.builder && !g->day.builder;
        // A visit ends before the draw. Fullness ends afterwards: the new
        // offer starts at age zero and can reserve a drink on the next tick.
        uint64_t refreshed = city_story_wish_step(g->city,&g->day,1);
        if (refreshed) {
            for (int i = 0; i < RESIDENT_COUNT; ++i)
                if (refreshed & resident_bit(i)) g->moods[i].hungry_ticks = 0;
            frame.refreshed |= refreshed;
            g->dirty = true;
        }
        story_finds_step(g,1);
        // Branches and homes see the same starting deadlines as Story.
        frame.street_ready |= households(g);
        if (day_advance_meal(&g->day,1,g->fast,pause)) {
            frame.ready = true;
            fields_end(g,&before);
        }
        if (g->panel == ALLOWANCE_PANEL && before.work[PEARL].phase != WORK_READY &&
            g->day.work[PEARL].phase == WORK_READY) {
            g->allowance_line = ALLOWANCE_LINES-1;
            g->allowance_start = g->clock.ticks;
        }
        companion_step(g,1);
        story_build_step(g,production_ticks(1,g->fast));
        performances(g);
        encounter_step(g,1);
    }
    return frame;
}
