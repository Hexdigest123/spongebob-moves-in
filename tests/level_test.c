#include "core/city_internal.h"
#include "core/level.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void check_levels(void)
{
    TownLevel level = town_level(0);
    CHECK(level.number == 1 && level.start_xp == 0 && level.next_xp == 155);
    CHECK(level.progress == 0 && town_level(INT_MIN).progress == 0);
    for (int i = 2; i <= 35; ++i) {
        int threshold = level.next_xp;
        CHECK(threshold > level.start_xp);
        TownLevel before = town_level(threshold - 1);
        CHECK(before.number == i - 1 && before.progress > .99f && before.progress < 1);
        level = town_level(threshold);
        CHECK(level.number == i && level.start_xp == threshold);
        CHECK(level.progress == (i == 35 ? 1 : 0));
    }
    CHECK(level.start_xp == 754075 && level.next_xp == 0);
    level = town_level(INT_MAX);
    CHECK(level.number == 35 && level.progress == 1 && level.next_xp == 0);
    CHECK(town_level(300).number == 3 && town_level(475).number == 4);
    CHECK(town_level(2925).number == 10 && town_level(40275).number == 20);
    CHECK(town_level(329075).number == 30);
}

static void check_balance(const FirstDay *day, int xp, int coins, int jelly)
{
    CHECK(day->kitchen.xp == xp);
    CHECK(day->kitchen.coins == coins);
    CHECK(day->jelly == jelly);
}

static void check_rewards(void)
{
    // From level 2 through level 5: exclude the starting threshold.
    Payout bonus = level_rewards(155,800);
    CHECK(bonus.coins == 700 && bonus.jelly == 25 && bonus.xp == 0);
    FirstDay day;
    day_init(&day);
    day.kitchen.xp = 155;
    CHECK(day_credit(&day,(Payout){11,645,1}));
    check_balance(&day,800,811,36);

    day.kitchen.xp = 754074;
    CHECK(day_credit(&day,(Payout){.xp=1}));
    check_balance(&day,754075,5811,41);
    CHECK(day_credit(&day,(Payout){5,1,1}));
    check_balance(&day,754076,5816,42);
    CHECK(!day_credit(&day,(Payout){5,INT_MAX,1}));
    check_balance(&day,754076,5816,42);
}

static void check_overflow(FirstDay day)
{
    int stock = day.kitchen.stock[LETTUCE];
    day.kitchen.coins = INT_MAX - 114;
    CHECK(!day_collect(&day,0));
    check_balance(&day,154,INT_MAX - 114,10);
    CHECK(day.kitchen.stock[LETTUCE] == stock);
    day.kitchen.coins = INT_MAX - 115;
    day.jelly = INT_MAX - 9;
    CHECK(!day_collect(&day,0));
    check_balance(&day,154,INT_MAX - 115,INT_MAX - 9);
    CHECK(day.kitchen.stock[LETTUCE] == stock);
    day.jelly = INT_MAX - 10;
    CHECK(day_collect(&day,0));
    check_balance(&day,155,INT_MAX,INT_MAX);
    CHECK(day.kitchen.stock[LETTUCE] == stock + 2);
}

static void write_legacy(const char *path)
{
    // BBD1 Coral Cove fixture from day_save_test, with 299 lifetime XP
    // and a matching checksum. No level reward has been added to its wallet.
    unsigned char data[213] = {
        'B','B','D','1',107, [8]=43,1, [12]=1, [16]=3, [20]=1, [40]=7,
        [48]=71,2, [108]=13, [112]=21, [132]=5, [144]=6, [156]=5,
        [168]=23,35, [172]=10, [180]=77,16, [209]=0xa9,0x47,0xd1,0xfe
    };
    for (int i = 52; i < 108; i += 8) memset(data+i,0xff,4); // Empty jobs
    memset(data+116,0xff,16); // Unplaced lots
    memcpy(data+184,"Coral Cove\0om",13);
    FILE *file = fopen(path,"wb");
    CHECK(file && fwrite(data,1,sizeof data,file) == sizeof data);
    CHECK(fclose(file) == 0);
}

static void check_saved_rewards(void)
{
    const char *first = "level_test.v1.town1", *second = "level_test.v1.town2";
    FirstDay day;
    Town town;
    day_init(&day);
    CHECK(day_town(&day,&town));
    CHECK(day_build(&day,&town,(Object){PINEAPPLE,13,21}));
    CHECK(day_start(&day,0,LETTUCE));
    CHECK(day_step(&day,recipes[LETTUCE].seconds * SIM_HZ));
    CHECK(day_collect(&day,0)); // Consume the first-harvest milestone.
    CHECK(day_start(&day,0,LETTUCE));
    CHECK(day_step(&day,recipes[LETTUCE].seconds * SIM_HZ));
    day.kitchen.xp = 154;
    CHECK(day_save(&day,first));
    day_init(&day);
    CHECK(day_load(&day,first));
    check_balance(&day,154,114,10);
    check_overflow(day);
    CHECK(day_collect(&day,0));
    check_balance(&day,155,229,20);
    CHECK(day_save(&day,first));

    write_legacy(second);
    CHECK(day_load(&day,second));
    check_balance(&day,299,107,10);
    CHECK(day_save(&day,second));
    CHECK(day_load(&day,first));
    CHECK(!day_collect(&day,0));
    check_balance(&day,155,229,20);
    CHECK(day_credit(&day,(Payout){.xp=1}));
    check_balance(&day,156,229,20);
    CHECK(day_load(&day,second));
    check_balance(&day,299,107,10);
    CHECK(day_credit(&day,(Payout){.xp=1}));
    check_balance(&day,300,307,20);
    CHECK(remove(first) == 0 && remove(second) == 0);
}

static void check_town(int first, int second)
{
    FirstDay day;
    day_init(&day);
    // Existing totals are lifetime XP, not points earned within a level.
    day.kitchen.xp = 975;
    TownLevel old = town_level(day.kitchen.xp);
    CHECK(old.number == 5 && old.start_xp == 800 && old.next_xp == 1150);
    CHECK(old.progress == .5f && day_population(&day) == 1);
    CHECK(!day_unlocked(&day,first) && day_plot_limit(&day) == 3);

    day.kitchen.xp = 0;
    day.lots[PINEAPPLE_LOT] = (Cell){10,10};
    CHECK(day_population(&day) == 2);
    day.lots[DAVE_LOT] = (Cell){10,12};
    day.lots[BAKERY_LOT] = (Cell){10,14};
    day.wishes[DAVE].served = 1;
    CHECK(day_population(&day) == 3);
    CHECK(day_expand(&day,1));
    CHECK(day_clear(&day,(Cell){11,4},0));
    CHECK(day_unlocked(&day,first) && day_unlocked(&day,second));
    day.lots[first] = (Cell){10,16};
    CHECK(day_population(&day) == 4 && day_plot_limit(&day) == 4);
    day.lots[second] = (Cell){10,20};
    CHECK(day_population(&day) == 5 && day_plot_limit(&day) == 5);
    day.wishes[KRABS].served = 150;
    CHECK(day_plot_limit(&day) == 5 && day_slots(&day,GRILL) == 4 && day_slots(&day,OVEN) == 4);
    day.growth_orders = 55;
    CHECK(day_plot_limit(&day) == 8 && day_slots(&day,GRILL) == 5 && day_slots(&day,OVEN) == 5);
    day.growth_orders = 150;
    CHECK(day_plot_limit(&day) == 12 && day_slots(&day,GRILL) == 6 && day_slots(&day,OVEN) == 6);
    CHECK(town_level(day.kitchen.xp).number == 1);
}

static void check_level_jobs(void)
{
    const int xp[] = {1150,1500,1875,2325,2925};
    const int population[] = {4,5,5,6,7};
    const int base[] = {6,2,2,2,6};
    const int food[] = {BUN,APPLE,APPLE_JUICE,CHUM_PATTY,PATTY};
    const Kind kinds[] = {BAKERY,MARKET,JUICE_BAR,CHUM_BUCKET,KRUSTY_KRAB};
    const int sites[] = {BAKERY_LOT,MARKET_LOT,JUICE_LOT,CHUMINATOR_LOT,PINEAPPLE_LOT};
    const int homes[] = {DAVE_LOT,PATRICK_LOT,SQUIDWARD_LOT,SANDY_LOT};
    FirstDay day;
    day_init(&day);
    for (int i = 0; i < LEVEL_JOB_COUNT; ++i) day.lots[sites[i]] = (Cell){10,10+i};
    for (int i = 0; i < 4; ++i) day.lots[homes[i]] = (Cell){12,10+i};
    day.lots[NET_LOT] = (Cell){14,10};
    day.lots[CHUM_LOT] = (Cell){14,12};
    day.growth_orders = 150;
    day.kitchen.stock[APPLE] = 4;
    day.kitchen.stock[CHUM_CHUNKS] = 1;
    CHECK(day_population(&day) == 7);
    CHECK(!day_level_job(NULL,0) && !day_level_job(&day,-1) && !day_level_job(&day,LEVEL_JOB_COUNT));
    for (int i = 0; i < LEVEL_JOB_COUNT; ++i) {
        Station station = recipes[food[i]].station;
        CHECK(level_jobs[i].station == station && level_jobs[i].level == 6+i);
        CHECK(level_jobs[i].population == population[i]);
        CHECK(level_jobs[i].kind == kinds[i]);
        day.kitchen.xp = xp[i]-1;
        CHECK(!day_level_job(&day,i) && day_slots(&day,station) == base[i]);
        CHECK(!day_can_start(&day,38+i,food[i]));
        CHECK(day_credit(&day,(Payout){.xp=1}));
        CHECK(day_level_job(&day,i) && day_slots(&day,station) == base[i]+1);
        CHECK(day_can_start(&day,38+i,food[i]));
        day.construction[sites[i]] = 1;
        CHECK(!day_level_job(&day,i) && !day_can_start(&day,38+i,food[i]));
        if (station != GRILL) CHECK(!day_slots(&day,station));
        day.construction[sites[i]] = 0;
    }
    day.construction[CHUM_LOT] = 1;
    CHECK(!day_level_job(&day,3) && !day_slots(&day,CHUM_GRILL));
    day.construction[CHUM_LOT] = 0;

    // At level 10, finishing homes applies every deferred bonus without another payout.
    for (int i = 0; i < 4; ++i) day.construction[homes[i]] = 1;
    day.growth_orders = 0;
    for (int pop = 3; pop <= 7; ++pop) {
        CHECK(day_population(&day) == pop);
        for (int i = 0; i < LEVEL_JOB_COUNT; ++i)
            CHECK(day_level_job(&day,i) == (pop >= population[i]));
        if (pop < 7) day.construction[homes[pop-3]] = 0;
    }
    CHECK(day_slots(&day,OVEN) == 5 && day_slots(&day,GRILL) == 5);
    day.growth_orders = 55;
    CHECK(day_slots(&day,OVEN) == 6 && day_slots(&day,GRILL) == 6);
    day.growth_orders = 150;
    for (int i = 0; i < LEVEL_JOB_COUNT; ++i)
        CHECK(day_slots(&day,level_jobs[i].station) == base[i]+1);
    CHECK(day_slots(&day,CHUM_MILL) == 2 && day_slots(&day,FARM) == 3);
    CHECK(day_stock_limit(&day,CROUTONS) == 56 && day_stock_limit(&day,APPLE) == 50);
    CHECK(day_stock_limit(&day,APPLE_JUICE) == 15 && day_stock_limit(&day,CHUM_BURGER) == 15);
    CHECK(day_stock_limit(&day,BURGER) == 35);

    // The town totals include finished locations. The +1 cards still depend on Story XP.
    CityBranch branches[] = {
        {.station=GRILL,.slots=2,.construction=1},
        {.station=OVEN,.slots=3,.construction=1}
    };
    City city = {.story=&day,.attached=true,.branches=branches,.branch_count=2};
    CHECK(city_slots(&city,&day,GRILL) == 7 && city_slots(&city,&day,OVEN) == 7);
    branches[0].construction = branches[1].construction = 0;
    CHECK(city_slots(&city,&day,GRILL) == 9 && city_slots(&city,&day,OVEN) == 10);
    day.kitchen.xp = xp[4]-1;
    CHECK(!day_level_job(&day,4) && city_slots(&city,&day,GRILL) == 8);
    CHECK(day_level_job(&day,0) && city_slots(&city,&day,OVEN) == 10);
    day.kitchen.xp = xp[0]-1;
    CHECK(!day_level_job(&day,0) && city_slots(&city,&day,OVEN) == 9);
}

int main(void)
{
    check_levels();
    check_level_jobs();
    check_rewards();
    check_saved_rewards();
    check_town(PATRICK_LOT,SQUIDWARD_LOT);
    check_town(SQUIDWARD_LOT,PATRICK_LOT);
    return 0;
}
