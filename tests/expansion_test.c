/* HEX-586: business allowances follow the households in each Story slot. */
#include "core/expansion.h"
#include "core/day_codec.h"
#include "core/level.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static const struct { Station station; int kind, lot; } chains[] = {
    {GRILL,KRUSTY_KRAB,PINEAPPLE_LOT}, {SHAKE_BAR,KELPSHAKE,KELPSHAKE_LOT},
    {OVEN,BAKERY,BAKERY_LOT}, {JUICER,JUICE_BAR,JUICE_LOT}, {FRUIT,MARKET,MARKET_LOT},
    {FREEZER,ICE_CREAM,ICE_CREAM_LOT}, {FLORIST,FLOWER_SHOP,FLOWER_LOT},
    {PERFUMERY,PERFUME_SHOP,PERFUME_LOT}
};
static const CityMilestone goals[] = {
    {{5,20},GRILL,2}, {{10,50},SHAKE_BAR,2}, {{15,100},STATION_COUNT,2},
    {{25,200},STATION_COUNT,3}, {{35,300},STATION_COUNT,4}, {{45,400},STATION_COUNT,5},
    {{55,500},STATION_COUNT,6}, {{65,600},STATION_COUNT,7}
};
static const CityProgress maximum = {UINT64_MAX,UINT64_MAX};
static FirstDay day;
static Town town;
static City *city;

static void check_totals(CityProgress progress, uint64_t homes, uint64_t meals)
{
    CHECK(progress.homes == homes && progress.meals == meals);
}

static void original_shops(void)
{
    for (size_t i = 0; i < sizeof chains/sizeof *chains; ++i) {
        Station s = chains[i].station;
        int lot = chains[i].lot;
        CHECK(chain_kind(s) == chains[i].kind && !strcmp(chain_name(s),catalog[chains[i].kind].name));
        check_totals(chain_goal(s,0),0,0);
        check_totals(chain_goal(s,1),0,0);
        day_init(&day);
        CHECK(!chain_open(NULL,s) && !chain_open(&day,s));
        day.lots[PINEAPPLE_LOT] = (Cell){11,22};
        day.lots[lot] = (Cell){20,9};
        day.construction[lot] = 1;
        CHECK(!chain_open(&day,s));
        day.construction[lot] = 0;
        CHECK(chain_open(&day,s));
    }
    const Station excluded[] = {(Station)-1,FARM,HOME_KITCHEN,CHUM_MILL,CHUM_GRILL,POTS,STATION_COUNT};
    for (size_t i = 0; i < sizeof excluded/sizeof *excluded; ++i) {
        Station s = excluded[i];
        CHECK(chain_kind(s) == -1 && !*chain_name(s) && !chain_open(&day,s));
        CHECK(!city_allowance(maximum,s));
        check_totals(chain_goal(s,2),0,0);
    }
}

static void stage(CityProgress progress, size_t next)
{
    for (int ahead = 0; ahead <= 1; ++ahead) {
        CityMilestone m = city_milestone(progress,ahead), expected = goals[next+ahead];
        CHECK(m.station == expected.station && m.locations == expected.locations);
        check_totals(m.goal,expected.goal.homes,expected.goal.meals);
    }
    for (size_t i = 0; i < sizeof chains/sizeof *chains; ++i) {
        Station s = chains[i].station;
        uint64_t allowed = 1;
        for (size_t j = 0; j < next; ++j) {
            CityMilestone m = goals[j];
            if ((m.station == STATION_COUNT || m.station == s) && m.locations > allowed) {
                check_totals(chain_goal(s,m.locations),m.goal.homes,m.goal.meals);
                allowed = m.locations;
            }
        }
        CHECK(city_allowance(progress,s) == allowed);
    }
}

static void boundaries(void)
{
    check_totals(city_progress(NULL),0,0);
    stage((CityProgress){0},0);
    for (size_t i = 0; i+2 < sizeof goals/sizeof *goals; ++i) {
        CityProgress goal = goals[i].goal;
        stage((CityProgress){goal.homes-1,UINT64_MAX},i);
        stage((CityProgress){UINT64_MAX,goal.meals-1},i);
        stage(goal,i+1);
    }
    uint64_t last = 1+UINT64_MAX/100;
    CHECK(city_allowance(maximum,GRILL) == last);
    check_totals(chain_goal(OVEN,last),5+10*(last-1),100*(last-1));
    check_totals(chain_goal(FRUIT,UINT64_MAX),UINT64_MAX,UINT64_MAX);
    CityMilestone m = city_milestone(maximum,INT_MAX);
    CHECK(m.station == STATION_COUNT && m.locations == last+1+INT_MAX);
    check_totals(m.goal,5+10*(last+INT_MAX),UINT64_MAX);
}

static void full_town(void)
{
    day_init(&day);
    day.sectors = 0xffff;
    day.kitchen.xp = passport_xp(PASSPORT_LAST);
    day.kitchen.coins = 200000;
    CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    day.harvests = 63;
    day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,20,21}) && day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}) && day_clear(&day,(Cell){26,9},0));
    const Object sites[] = {
        {JAIL,9,9}, {MOAI,10,1}, {ROCK_HOME,15,1}, {NET_STORE,12,5}, {GOO_SIGN,16,4},
        {CINEMA,23,17}, {JUDY_HOME,0,0}, {HARRY_HOME,2,0}, {TREEDOME,18,0},
        {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9},
        {PUFF_HOME,0,16}, {MUSEUM,0,20}, {CHUM_BUCKET,0,29}
    };
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(&day,&town,sites[i]));
    day.larry_met = 1;
    CHECK(day_build(&day,&town,(Object){GYM,0,25}));
    CHECK(day_welcome_gene(&day) && day_welcome_neptune(&day) && passport_claim(&day,PASSPORT_LAST,NULL));
}

static void load(const char *path, uint64_t homes, uint64_t meals, size_t next)
{
    CHECK(city_slot_load(&city,path,123) && city_attach(city,&day) && day_town(&day,&town));
    CHECK(day_fulfilled(&day) == 1); // Dave's lunch stays separate.
    CityProgress progress = city_progress(city);
    check_totals(progress,homes,meals);
    stage(progress,next);
}

static void save(const char *path, const char *version)
{
    CHECK(city_slot_save(city,path));
    char magic[4];
    FILE *f = fopen(path,"rb");
    CHECK(f && fread(magic,1,4,f) == 4 && !fclose(f) && !memcmp(magic,version,4));
}

static void grow(int homes)
{
    for (int i = (int)city_home_count(city); i < homes; ++i) {
        if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
        Cell at = {3+3*(i%11),33-3*(i/11)};
        CHECK(city_house_buy(city,&town,at,0));
        CHECK(city_progress(city).homes < city_home_count(city));
    }
    city_houses_away(city,HOUSE_BUILD,false);
    city_houses_step(city,HOUSE_DOOR,false);
    CHECK(city_progress(city).homes == (uint64_t)homes);
}

static void serve_until(uint64_t meals)
{
    city_wishes_init(city);
    for (uint64_t i = city_progress(city).meals; i < meals; ++i) {
        const CityHome *h = city_home(city,i%city_home_count(city));
        if (h->wish.wait) city_wishes_step(city,h->wish.wait,false);
        int food = h->wish.food;
        uint64_t offer = h->wish.offer;
        day.kitchen.stock[food] = 1;
        CHECK(city_deliver(city,h->fish,offer,food,NULL));
        CHECK(!city_deliver(city,h->fish,offer,food,NULL));
        CHECK(!day.kitchen.stock[food] && city_progress(city).meals == i+1);
    }
}

static void switch_towns(void)
{
    const char *a = "expansion-test.town1", *b = "expansion-test.town2";
    full_town();
    CHECK(day_save_slot(&day,a,true) && day_save_slot(&day,b,true));
    load(a,0,0,0);
    grow(1);
    save(a,"BBC4");
    load(a,1,0,0);
    serve_until(20);
    save(a,"BBC5");

    load(b,0,0,0);
    grow(5);
    serve_until(19);
    save(b,"BBC6");
    load(a,1,20,0);
    grow(4);
    CHECK(city_house_buy(city,&town,(Cell){15,33},0));
    save(a,"BBC6");
    load(b,5,19,0);
    for (size_t i = 0; i < 5; ++i) {
        CityProgress goal = goals[i].goal;
        grow((int)goal.homes);
        serve_until(goal.meals);
        stage(city_progress(city),i+1);
        save(b,"BBC6");
        load(b,goal.homes,goal.meals,i+1);
    }
    CHECK(!chain_open(&day,SHAKE_BAR) && city_allowance(city_progress(city),SHAKE_BAR) == 4);
    load(a,4,20,0);
    city_houses_away(city,HOUSE_BUILD,false);
    save(a,"BBC6");
    load(a,5,20,1);
    load(b,35,300,5);
    city_free(city);
    CHECK(!remove(a) && !remove(b));
}

int main(void)
{
    original_shops();
    boundaries();
    switch_towns();
    return 0;
}
