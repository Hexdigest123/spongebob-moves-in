/* A full town with every kitchen, where each dish after Capsize For Her can be
 * taught. Nobody has learned one yet, so an older build knows all of it. */
#ifndef DISH_TOWN_H
#define DISH_TOWN_H

#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/level.h"
#include "core/quests.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static inline void put(FirstDay *d, int kind)
{
    Town t;
    CHECK(day_town(d,&t));
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (day_build(d,&t,(Object){kind,x,y})) return;
    fprintf(stderr,"No room for the %s\n",catalog[kind].name);
    exit(EXIT_FAILURE);
}

static inline FirstDay dish_town(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    d.sectors = 0xffff;
    d.kitchen.xp = passport_xp(PASSPORT_LAST);
    d.kitchen.coins = 2000000;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&t,(Object){BAKERY,20,9}) && day_clear(&d,(Cell){26,9},0));
    const Object sites[] = {
        {JAIL,9,9}, {MOAI,10,1}, {ROCK_HOME,15,1}, {NET_STORE,12,5}, {GOO_SIGN,16,4},
        {CINEMA,23,17}, {JUDY_HOME,0,0}, {HARRY_HOME,2,0}, {TREEDOME,18,0},
        {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9},
        {PUFF_HOME,0,16}, {MUSEUM,0,20}, {CHUM_BUCKET,0,29}
    };
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(&d,&t,sites[i]));
    d.larry_met = d.kelp_harvests = 1;
    CHECK(day_build(&d,&t,(Object){GYM,0,25}));
    CHECK(day_welcome_gene(&d) && day_welcome_neptune(&d) && passport_claim(&d,PASSPORT_LAST,NULL));
    const int kitchens[] = {MARKET,JUICE_BAR,CHUMINATOR,KELPSHAKE,ICE_CREAM,APPLE_TREE,LEMON_TREE,
                            LIME_TREE,ORANGE_TREE,FLOWER_SHOP,FLOWER_POT,PERFUME_SHOP};
    for (size_t i = 0; i < sizeof kitchens/sizeof *kitchens; ++i) put(&d,kitchens[i]);

    // The first two lessons, a taste of chum and both shakes are long past.
    d.jelly_toast_made = d.croutons_made = d.kelp_furry = d.kelp_recovered = 1;
    d.chum_made = d.chum_served = d.wishes[PLANKTON].served = d.lab_done = d.work_done[PLANKTON] = 1;
    d.learned[0] = recipes[CROUTONS].did;
    d.learned[1] = recipes[SEA_SIR_SALAD].did;
    d.wishes[KRABS].served = d.wishes[SPONGEBOB].served = 1;
    d.wishes[DAVE] = (Wish){SALAD,0,4};
    d.shakes_made = d.shakes_served = 2;
    d.kelp_harvests = 1000;
    const int homes[] = {WORKSHOP,FRANK_HOME,MARTHA_HOME,TOMMY_HOME,BILL_HOME,HAMMOCK};
    for (size_t i = 0; i < sizeof homes/sizeof *homes; ++i) put(&d,homes[i]);
    d.wishes[SQUIDWARD].served = 2;
    for (int step = 0; step < QUEST_STEPS; ++step)
        CHECK(day_quest_claim(&d,QUEST_STEPS*PEACE_AT_LAST+step,NULL));
    put(&d,TOWER_HOME);
    CHECK(day_valid(&d) && day_population(&d) == SQUILLIAM+1);
    return d;
}

// Keep dish_town itself identical to the 25-resident save and tasting fixtures.
static inline void add_dish_homes(FirstDay *d)
{
    d->fishing_seed = 1;
    d->fishing_done = KEVIN_CATCHES;
    for (int who = KEVIN; who < RESIDENT_COUNT; ++who) put(d,lot_kinds[day_home_lot(who)]);
    CHECK(day_valid(d) && day_population(d) == RESIDENT_COUNT);
}

// The same town with eighteen households, a hundred meals and a second Krusty Krab.
// That's enough for a festival. It starts from a Story saved at this path.
static inline City *dish_city(FirstDay *day, Town *town, const char *path)
{
    City *city = NULL;
    *day = dish_town();
    day->saved_at = 1800000000LL*SIM_HZ;
    CHECK(day_save_slot(day,path,true) && city_slot_load(&city,path,160));
    CHECK(city_attach(city,day) && day_town(day,town));
    for (int block = 0; block < 3; ++block) {
        Cell parcel = {-1-block,1};
        CityQuote q;
        CHECK(city_quote(city,parcel,&q) && city_purchase(city,q));
        for (int i = 0; i < CITY_CELLS; ++i) {
            Cell c = {parcel.x*DAY_EDGE+i%DAY_EDGE,parcel.y*DAY_EDGE+i/DAY_EDGE};
            if (!city_obstacle(city,c)) continue;
            CHECK(city_clear(city,c,0));
            day->outer_cleared = true;
        }
        for (int i = 0; i < 9 && block < 2; ++i) { // The third one is for the shop.
            CHECK(city_house_buy(city,town,(Cell){parcel.x*DAY_EDGE+3*(i%3),DAY_EDGE+3*(i/3)},0));
            city_houses_away(city,HOUSE_BUILD,false);
        }
    }
    city_wishes_init(city);
    city_houses_step(city,HOUSE_DOOR,false);
    CityHome *h = city->homes;
    h->wish.served = 100;
    h->wish.offer = 101;
    h->wish.previous = h->favorite;
    CityId grill = city_branch_buy(city,town,GRILL,2,(Cell){-3*DAY_EDGE+1,DAY_EDGE+1},0);
    CHECK(grill && city_branches_step(city,SECOND_GRILL_BUILD,false) && city_branch_welcome(city,grill));
    CHECK(city_occupied_homes(city) == 18 && counter_open(city));
    return city;
}

#endif
