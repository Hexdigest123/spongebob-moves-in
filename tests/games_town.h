#ifndef GAMES_TOWN_H
#define GAMES_TOWN_H

#include "core/quests.h"

// The smallest eligible town, just before Squilliam moves in.
static void before_tower(FirstDay *d)
{
    Town town;
    day_init(d);
    d->sectors = 0xffff;
    CHECK(day_town(d,&town) && day_build(d,&town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 1000000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,&town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&town,(Object){BAKERY,20,9}));
    CHECK(day_clear(d,(Cell){26,9},0));
    CHECK(day_town(d,&town) && day_build(d,&town,(Object){MOAI,10,1}));
    CHECK(day_build(d,&town,(Object){HAMMOCK,8,2}));
    while (d->wishes[SQUIDWARD].served < 2) {
        Wish *w = &d->wishes[SQUIDWARD];
        w->wait = 0;
        ++d->kitchen.stock[w->food];
        CHECK(day_deliver(d,SQUIDWARD,w->served,NULL));
    }
    for (int step = 0; step < QUEST_STEPS; ++step) CHECK(day_quest_claim(d,QUEST_STEPS*PEACE_AT_LAST+step,NULL));
    CHECK(day_valid(d) && !day_present(d,SQUILLIAM));
}

#endif
