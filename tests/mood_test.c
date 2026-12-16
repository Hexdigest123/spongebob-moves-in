#include "game.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game, other;

static void setup(Game *g)
{
    *g = (Game){.mode=STORY, .walk_seed=739, .drag_food=-1};
    day_init(&g->day);
    for (int lot = 0; lot < LOT_COUNT; ++lot) g->day.lots[lot] = (Cell){12,12};
    g->day.wishes[DAVE].served = 1;
    g->day.larry_met = 1;
}

static void check_variety(void)
{
    setup(&game);
    unsigned random = game.day.random;
    game.walkers[KRABS].random = 123;
    int first[RESIDENT_COUNT] = {0}, seen[RESIDENT_COUNT] = {0};
    int annoyed[RESIDENT_COUNT] = {0};
    bool staggered = false;
    for (int t = 1; t <= 180*SIM_HZ; ++t) {
        mood_step(&game,1);
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            Mood m = game.moods[i];
            CHECK(m.face >= FACE_NORMAL && m.face < FACE_COUNT);
            if (t == 1 && m.left != game.moods[KRABS].left) staggered = true;
            if (m.face == FACE_ANNOYED) {
                if (!first[i]) first[i] = t;
                ++annoyed[i];
            } else if (t < 25*SIM_HZ) seen[i] |= 1 << m.face;
        }
    }
    CHECK(staggered);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        CHECK(seen[i] == ((1 << FACE_NORMAL) | (1 << FACE_HAPPY) | (1 << FACE_CURIOUS)));
        CHECK(first[i] >= 25*SIM_HZ && first[i] <= 60*SIM_HZ);
        CHECK(annoyed[i] > 3*SIM_HZ && annoyed[i] < 60*SIM_HZ);
    }
    CHECK(first[SQUIDWARD] < first[KRABS]);
    CHECK(first[KRABS] < first[DAVE] && first[KRABS] < first[PATRICK]);
    CHECK(first[KRABS] < first[SPONGEBOB]);
    CHECK(first[HARRY] == 30*SIM_HZ);
    CHECK(first[PLANKTON] == 27*SIM_HZ);
    CHECK(first[LARRY] == 42*SIM_HZ);
    CHECK(first[PUFF] == 32*SIM_HZ);
    CHECK(first[SANDY] == 40*SIM_HZ);
    CHECK(first[JUDY] == 48*SIM_HZ);
    CHECK(game.day.random == random && game.walk_seed == 739);
    CHECK(game.walkers[KRABS].random == 123 && !game.dirty);
}

static void check_clocks(void)
{
    setup(&game);
    setup(&other);
    game.fast = true;
    game.day.lots[PATRICK_LOT] = (Cell){-1,-1};
    game.day.visits[DAVE] = VISIT_TICKS;
    game.walkers[SPONGEBOB].phase = ENTER_HOUSE;
    game.day.wishes[KRABS].wait = SIM_HZ;
    mood_step(&game,0);
    CHECK(!game.moods[SQUIDWARD].random);
    mood_step(&game,70*SIM_HZ);
    for (int t = 0; t < 70*SIM_HZ; ++t) mood_step(&other,1);
    Mood a = game.moods[SQUIDWARD], b = other.moods[SQUIDWARD];
    CHECK(a.face == b.face && a.left == b.left && a.random == b.random);
    CHECK(!game.moods[PATRICK].random && !game.moods[DAVE].hungry_ticks);
    CHECK(!game.moods[SPONGEBOB].hungry_ticks && !game.moods[KRABS].hungry_ticks);
    game.day.visits[DAVE] = 0;
    mood_step(&game,SIM_HZ);
    game.walkers[DAVE].phase = EXIT_HOUSE;
    mood_step(&game,SIM_HZ);
    CHECK(game.moods[DAVE].hungry_ticks == SIM_HZ);
}

static void check_meal(int who, int patience)
{
    setup(&game);
    mood_step(&game,patience*SIM_HZ);
    Mood *m = &game.moods[who];
    CHECK(m->face == FACE_ANNOYED);
    Wish *wish = &game.day.wishes[who];
    game.day.kitchen.stock[wish->food] = 1;
    CHECK(day_deliver(&game.day,who,wish->served,NULL));
    game.meals[who].left = MEAL_TICKS;
    game.pressed = true;
    mood_step(&game,MEAL_TICKS);
    walk_step(&game,MEAL_TICKS);
    CHECK(!game.meals[who].left && !m->hungry_ticks && m->face == FACE_HAPPY);
    mood_step(&game,2*SIM_HZ);
    CHECK(m->face == FACE_HAPPY && !m->hungry_ticks);
    wish->wait = 0;
    mood_step(&game,24*SIM_HZ);
    CHECK(m->face != FACE_ANNOYED && m->hungry_ticks == 24*SIM_HZ);
}

int main(void)
{
    check_variety();
    check_clocks();
    check_meal(SQUIDWARD,25);
    check_meal(SANDY,40);
    check_meal(JUDY,48);
    check_meal(HARRY,30);
    check_meal(PLANKTON,27);
    check_meal(LARRY,42);
    check_meal(PUFF,32);
    return 0;
}
