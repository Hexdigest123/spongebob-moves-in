#ifndef GAMES_TOWN_H
#define GAMES_TOWN_H

#include "core/quests.h"
#include "core/level.h"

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

// A legal home for every contestant, for both the rules and the menu.
static inline void games_full_town(FirstDay *d)
{
    static const Object sites[] = {
        {ROCK_HOME,15,1}, {NET_STORE,12,5}, {JUDY_HOME,24,13}, {HARRY_HOME,26,13}, {JAIL,9,9}, {GOO_SIGN,16,4},
        {CINEMA,23,17}, {TREEDOME,18,0}, {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9},
        {PUFF_HOME,0,16}, {MUSEUM,0,20}, {CHUM_BUCKET,0,29}, {FLOWER_SHOP,31,0}, {CHUMINATOR,4,29}
    };
    Town t;
    CHECK(day_town(d,&t));
    d->kitchen.xp = passport_xp(PASSPORT_LAST);
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(d,&t,sites[i]));
    d->larry_met = 1;
    d->kelp_harvests = 4;
    d->kitchen.stock[FOOD_KELP] = 8;
    d->kitchen.stock[POTATO] = 10;
    d->kitchen.stock[TOAST] = 1;
    d->wishes[KRABS].food = TOAST;
    CHECK(day_deliver(d,KRABS,0,NULL) && day_build(d,&t,(Object){GYM,0,25}));
    d->chum_made = d->chum_served = d->lab_done = d->work_done[PLANKTON] = d->wishes[PLANKTON].served = 1;
    CHECK(day_welcome_gene(d) && day_welcome_neptune(d));
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (day_present(d,who) || !day_unlocked(d,day_home_lot(who))) continue;
        int kind = lot_kinds[day_home_lot(who)];
        for (int y = 0; y < TOWN_SIZE && !day_present(d,who); ++y)
            for (int x = 0; x < TOWN_SIZE; ++x) {
                if (day_check_facing(d,&t,(Object){kind,x,y},-1,0) != PLACE_OK) continue;
                CHECK(day_build(d,&t,(Object){kind,x,y}) && day_present(d,who));
                break;
            }
    }
    CHECK(day_valid(d) && day_population(d) >= 25);
}

#endif
