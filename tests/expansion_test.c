/* HEX-586, HEX-593: shop, garden, orchard and pot allowances follow each town's households. */
#include "core/city_internal.h"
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
    {{55,500},STATION_COUNT,6}, {{65,600},STATION_COUNT,7}, {{75,700},STATION_COUNT,8},
    {{85,800},STATION_COUNT,9}, {{95,900},STATION_COUNT,10}, {{105,1000},STATION_COUNT,11},
    {{115,1100},STATION_COUNT,12}, {{125,1200},STATION_COUNT,13}, {{135,1300},STATION_COUNT,14},
    {{145,1400},STATION_COUNT,15}
};
static const CityProgress maximum = {UINT64_MAX,UINT64_MAX};
static const CityGrowers growers[] = {
    {0}, {3,0,0}, {6,0,0}, {12,24,6}, {24,48,12}, {36,72,18}, {48,96,24}, {60,120,30},
    {72,144,36}, {84,168,42}, {96,192,48}, {108,216,54}, {120,240,60}, {132,264,66},
    {144,288,72}
};
static const struct {
    int last_plot_job, crops, last_pot_job, flowers;
    const char *version;
} grower_limits[] = {
    [4] = {137,610,143,330,"BBCQ"},
    [5] = {155,730,161,390,"BBCT"},
    [6] = {173,850,179,450,"BBCV"},
    [7] = {191,970,197,510,"BBCX"},
    [8] = {209,1090,215,570,"BBCZ"},
    [9] = {227,1210,233,630,"BBCb"},
    [10] = {245,1330,251,690,"BBCd"},
    [11] = {263,1450,269,750,"BBCf"},
    [12] = {281,1570,287,810,"BBCi"} // For good. The next steps need no other version.
};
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
        int builder = branch_builder(s);
        CHECK(builder > LOT_COUNT && branch_builder_station(builder) == s && branch_builder_station(-builder) == s);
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
    CityGrowers earned = city_earned_growers(progress);
    CHECK(earned.plots == growers[next].plots && earned.trees == growers[next].trees &&
          earned.pots == growers[next].pots);
    CHECK(city_plot_allowance(progress) == (int)earned.plots);
    CHECK(city_tree_allowance(progress) == (int)earned.trees);
    CHECK(city_pot_allowance(progress) == (int)earned.pots);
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

// The pattern as HEX-586 and HEX-593 describe it, with no table behind it.
static void later_step(CityProgress progress, int locations)
{
    int steps = locations-1, room = steps < CITY_GROWER_STEPS ? steps : CITY_GROWER_STEPS;
    CityGrowers earned = city_earned_growers(progress);
    CHECK(earned.plots == 12u*steps && earned.trees == 24u*steps && earned.pots == 6u*steps);
    // Only the room for suppliers ends, at the last address of a chain.
    CHECK(city_plot_allowance(progress) == 12*room && city_pot_allowance(progress) == 6*room);
    CHECK(city_tree_allowance(progress) == 24*room);
    for (size_t i = 0; i < sizeof chains/sizeof *chains; ++i)
        CHECK(city_allowance(progress,chains[i].station) == (uint64_t)locations);
    for (int ahead = 0; ahead <= 1; ++ahead) {
        CityMilestone m = city_milestone(progress,ahead);
        CHECK(m.station == STATION_COUNT && m.locations == (uint64_t)locations+1+ahead);
        check_totals(m.goal,5+10*(steps+1+ahead),100*(steps+1+ahead));
    }
}

static void every_step(void)
{
    CHECK(CITY_LOCATIONS >= 24 && CITY_GROWER_STEPS == CITY_LOCATIONS-1 && (int)BRANCH_LIMIT == CITY_LOCATIONS);
    for (int n = 3; n <= CITY_LOCATIONS+3; ++n) {
        uint64_t homes = 5+10*(n-1), meals = 100*(n-1);
        later_step((CityProgress){homes,meals},n);
        later_step((CityProgress){homes+9,meals+99},n);
        later_step((CityProgress){homes,UINT64_MAX},n);
        later_step((CityProgress){UINT64_MAX,meals},n);
        later_step((CityProgress){homes-1,UINT64_MAX},n-1);
        later_step((CityProgress){UINT64_MAX,meals-1},n-1);
    }
}

static void boundaries(void)
{
    check_totals(city_progress(NULL),0,0);
    stage((CityProgress){0},0);
    for (size_t i = 0; i+2 < sizeof goals/sizeof *goals; ++i) {
        CityProgress goal = goals[i].goal;
        stage((CityProgress){goal.homes-1,goal.meals},i);
        stage((CityProgress){goal.homes,goal.meals-1},i);
        stage((CityProgress){goal.homes-1,UINT64_MAX},i);
        stage((CityProgress){UINT64_MAX,goal.meals-1},i);
        stage(goal,i+1);
        stage((CityProgress){goal.homes+1,goal.meals},i+1);
        stage((CityProgress){goal.homes,goal.meals+1},i+1);
        stage((CityProgress){goal.homes+1,goal.meals+1},i+1);
    }
    uint64_t last = 1+UINT64_MAX/100;
    CHECK(city_allowance(maximum,GRILL) == last);
    CityGrowers earned = city_earned_growers(maximum);
    CHECK(earned.plots == 12*(last-1) && earned.trees == 24*(last-1) && earned.pots == 6*(last-1));
    CHECK(city_plot_allowance(maximum) == 12*(CITY_LOCATIONS-1));
    CHECK(city_tree_allowance(maximum) == 24*(CITY_LOCATIONS-1));
    CHECK(city_pot_allowance(maximum) == 6*(CITY_LOCATIONS-1));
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
    CHECK(city_plot_limit(city,&day) == day_plot_limit(&day)+city_plot_allowance(progress));
}

static uint32_t read_word(FILE *f)
{
    uint8_t b[4];
    CHECK(fread(b,1,4,f) == 4);
    return b[0] | (uint32_t)b[1]<<8 | (uint32_t)b[2]<<16 | (uint32_t)b[3]<<24;
}

static void save(const char *path, const char *version)
{
    CHECK(city_slot_save(city,path));
    char magic[4];
    FILE *f = fopen(path,"rb");
    CHECK(f && fread(magic,1,4,f) == 4 && !memcmp(magic,version,4));
    if (magic[3] >= 'i') {
        // No mask, just the plot at (-1,-1) and the campus flag.
        uint32_t size = read_word(f);
        int corner = 0;
        for (int i = 0; i < EXTRA_PLOTS; ++i)
            if (plot_mask_has(day.seam_plots,i)) corner = -1-i;
        CHECK(size <= DAY_SAVE_BYTES && !fseek(f,44+size,SEEK_SET));
        CHECK(read_word(f) == (uint32_t)corner && !read_word(f));
    } else if (magic[3] >= 'T') {
        uint32_t size = read_word(f);
        CHECK(size <= DAY_SAVE_BYTES && !fseek(f,44+size+20,SEEK_SET));
        CHECK(read_word(f) == (uint32_t)day.seam_plots.words[1]);
        if (magic[3] >= 'Z') CHECK(read_word(f) == day.seam_plots.words[1] >> 32);
        else CHECK(!(day.seam_plots.words[1] >> 32));
        if (magic[3] >= 'd') CHECK(read_word(f) == day.seam_plots.words[2]);
        else CHECK(!day.seam_plots.words[2]);
    }
    CHECK(!fclose(f));
}

static void grower_save(const char *version)
{
    const char path[] = "expansion-growers.town1";
    remove(path);
    save(path,version);
    FirstDay loaded;
    CHECK(city_slot_summary(&loaded,path) && !remove(path));
    CHECK(loaded.city_plots == day.city_plots && day_story_plots(&loaded) == day_story_plots(&day));
    CHECK(plot_mask_equal(loaded.seam_plots,day.seam_plots));
    CHECK(day_slots(&loaded,POTS) == day_slots(&day,POTS) && plot_mask_equal(loaded.pot_flips,day.pot_flips));
    CHECK(plot_mask_equal(loaded.pot_seams,day.pot_seams));
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind)
        CHECK(day_trees(&loaded,kind) == day_trees(&day,kind));
    for (int i = STORY_JOBS; i < JOB_COUNT; ++i) {
        CHECK(loaded.kitchen.jobs[i].food == day.kitchen.jobs[i].food);
        CHECK(loaded.kitchen.jobs[i].ticks == day.kitchen.jobs[i].ticks);
    }
}

static void start_home(void)
{
    // Leave spare rows where roads, shops and growers interrupt the grid.
    // Keep the earlier grid, then use the remaining gaps in a full garden town.
    for (int i = (int)city_home_count(city); i < 12*11+(TOWN_SIZE+DAY_EDGE)*TOWN_SIZE; ++i) {
        int extra = i-12*11;
        Cell at = extra < 0 ? (Cell){3+3*(i%11),33-3*(i/11)} :
                             (Cell){extra%TOWN_SIZE,TOWN_SIZE-1-extra/TOWN_SIZE};
        if (extra >= TOWN_SIZE*TOWN_SIZE) at.y = extra/TOWN_SIZE;
        if (city_house_check(city,&town,at,0,0) != PLACE_OK) continue;
        if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
        CHECK(city_house_buy(city,&town,at,0));
        CHECK(city_progress(city).homes < city_home_count(city));
        return;
    }
    CHECK(false);
}

static void grow(int homes)
{
    while ((int)city_home_count(city) < homes) start_home();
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
        // The first homes can have rent due by the time the last row opens.
        if (!civilian_hungry(h)) city_houses_step(city,2*HOUSE_DOOR+HOUSE_VISIT,false);
        int food = h->wish.food;
        uint64_t offer = h->wish.offer;
        day.kitchen.stock[food] = 1;
        CHECK(city_deliver(city,h->fish,offer,food,NULL));
        CHECK(!city_deliver(city,h->fish,offer,food,NULL));
        CHECK(!day.kitchen.stock[food] && city_progress(city).meals == i+1);
    }
}

static void open_south(int column);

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
    for (size_t i = 0; i < 7; ++i) {
        CityProgress goal = goals[i].goal;
        grow((int)goal.homes);
        serve_until(goal.meals-1);
        CHECK(city_plot_limit(city,&day) == 5+(int)growers[i].plots);
        serve_until(goal.meals);
        stage(city_progress(city),i+1);
        save(b,"BBC6");
        load(b,goal.homes,goal.meals,i+1);
    }
    CHECK(!chain_open(&day,SHAKE_BAR) && city_allowance(city_progress(city),SHAKE_BAR) == 6);
    CHECK(!city_branch_count(city) && !day.city_plots && city_plot_limit(city,&day) == 65);
    load(a,4,20,0);
    city_houses_away(city,HOUSE_BUILD,false);
    save(a,"BBC6");
    load(a,5,20,1);
    load(b,55,500,7);
    grow(75);
    serve_until(699);
    CHECK(city_plot_limit(city,&day) == 77 && !city_branch_count(city));
    serve_until(700);
    stage(city_progress(city),9);
    CHECK(city_plot_limit(city,&day) == 89 && !city_branch_count(city));
    save(b,"BBC6"); // Eligibility alone adds no records.
    load(b,75,700,9);
    grow(85);
    serve_until(799);
    CHECK(city_plot_limit(city,&day) == 89 && !city_branch_count(city));
    serve_until(800);
    CHECK(city_plot_limit(city,&day) == 101 && !city_branch_count(city));
    save(b,"BBC6");
    load(b,85,800,10);
    grow(95);
    serve_until(899);
    stage(city_progress(city),10);
    serve_until(900);
    stage(city_progress(city),11);
    // The market and florist still need their original Story purchases.
    CHECK(city_plot_limit(city,&day) == 113 && city_orchard_capacity(city,&day) == STORY_TREES &&
          !city_pot_limit(city,&day) && !city_branch_count(city));
    save(b,"BBC6");
    load(b,95,900,11);
    grow(105);
    serve_until(999);
    stage(city_progress(city),11);
    serve_until(1000);
    stage(city_progress(city),12);
    CHECK(city_plot_limit(city,&day) == 125 && city_orchard_capacity(city,&day) == STORY_TREES &&
          !city_pot_limit(city,&day) && !city_branch_count(city));
    save(b,"BBC6");
    load(b,105,1000,12);
    grow(115);
    serve_until(1099);
    stage(city_progress(city),12);
    serve_until(1100);
    stage(city_progress(city),13);
    CHECK(city_plot_limit(city,&day) == 137 && city_orchard_capacity(city,&day) == STORY_TREES &&
          !city_pot_limit(city,&day) && !city_branch_count(city));
    save(b,"BBC6");
    load(b,115,1100,13);
    open_south(3); // The original sand fits 118 homes.
    grow(125);
    serve_until(1199);
    stage(city_progress(city),13);
    serve_until(1200);
    stage(city_progress(city),14);
    CHECK(city_plot_limit(city,&day) == 149 && city_orchard_capacity(city,&day) == STORY_TREES &&
          !city_pot_limit(city,&day) && !city_branch_count(city));
    save(b,"BBC6");
    load(b,125,1200,14);
    city_free(city);
    CHECK(!remove(a) && !remove(b));
}

static void buy_plot(int price, int paid_city)
{
    int plots = day_slots(&day,FARM), coins = day.kitchen.coins;
    Object site = {GARDEN,plots,28};
    CHECK(city_plot_price(city,&day) == price && !day_can_start(&day,job_slot(FARM,plots),ONION));
    CHECK(city_check_story(city,&town,site,-1,0) == PLACE_OK);
    CHECK(city_begin_build(city,&day,&town,site,0) && city_sync_story(city,&town));
    CHECK(day.city_plots == paid_city && day.kitchen.coins == coins-price);
    CHECK(day_slots(&day,FARM) == plots+1 && day_stock_limit(&day,ONION) == 40+10*(plots+1-START_PLOTS));
    CHECK(city_at(city,(Cell){site.x,site.y}) == (CityId)(PLOT_ID+plots-START_PLOTS));
}

static void story_plot_minimum(void)
{
    full_town();
    city = city_import(&day,123);
    CHECK(city && city_attach(city,&day));
    grow(15);
    serve_until(100);
    buy_plot(25,0);
    buy_plot(50,0);
    for (int paid = 1; paid <= 12; ++paid) {
        // Counting the fifth Story plot as a City purchase leaves only four.
        ++day.city_plots;
        CHECK(day_slots(&day,FARM) == 4+paid && !day_town(&day,&town) && !day_valid(&day));
        CHECK(!day_plot_price(&day) && !city_plot_price(city,&day));
        --day.city_plots;
        buy_plot(400,paid);
        CHECK(day_slots(&day,FARM) == 5+paid && day_valid(&day));
    }
    // All twelve City purchases can predate the first delivery-based Story unlock.
    CHECK(!city_plot_price(city,&day));
    day.wishes[KRABS].served = day.growth_orders = 150;
    CHECK(day_plot_limit(&day) == 12 && day_valid(&day));
    buy_plot(75,12);
    CHECK(day_valid(&day) && city_plot_price(city,&day) == 100);
    city_free(city);
}

static void gardens(void)
{
    full_town();
    CHECK(day_build(&day,&town,(Object){LANTERN,30,25}));
    city = city_import(&day,123);
    CHECK(city && city_attach(city,&day) && !city_branch_count(city) && !chain_open(&day,SHAKE_BAR));
    grow(14);
    serve_until(100);
    CityId house = city_house_buy(city,&town,(Cell){12,30},0);
    CHECK(house && city_plot_limit(city,&day) == 11);
    city_houses_away(city,HOUSE_BUILD,false);
    CHECK(city_plot_limit(city,&day) == 17 && !day.growth_orders && day_slots(&day,FARM) == 3);
    CHECK(day_stock_limit(&day,ONION) == 40);
    buy_plot(25,0);
    buy_plot(50,0);
    for (int i = 1; i <= 7; ++i) buy_plot(400,i);
    CHECK(day_plot_limit(&day) == 5 && day_slots(&day,GRILL) == 5 && day_slots(&day,OVEN) == 5);
    CHECK(day_start(&day,job_slot(FARM,11),TOMATO));

    // Newly earned Story purchases take priority even after seven City purchases.
    day.wishes[KRABS].served = day.growth_orders = 149;
    const int prices[] = {75,100,150,200,250,300};
    for (size_t i = 0; i < sizeof prices/sizeof *prices; ++i) buy_plot(prices[i],7);
    CHECK(city_plot_limit(city,&day) == 23 && day_slots(&day,FARM) == 18);
    CHECK(day_slots(&day,GRILL) == 6 && day_slots(&day,OVEN) == 6);

    Object next = {GARDEN,18,28};
    int coins = day.kitchen.coins;
    day.kitchen.coins = 399;
    CHECK(!city_begin_build(city,&day,&town,next,0) && day.kitchen.coins == 399);
    day.kitchen.coins = coins;
    CHECK(!city_begin_build(city,&day,&town,(Object){GARDEN,12,30},0));
    Town stale = town;
    stale.paths[next.y][next.x] = true;
    CHECK(!city_begin_build(city,&day,&stale,next,0));
    day.kitchen.jobs[78] = (Job){ONION,0};
    CHECK(!city_plot_price(city,&day) && !city_begin_build(city,&day,&town,next,0));
    CHECK(day.kitchen.jobs[78].food == ONION && !day_valid(&day));
    day.kitchen.jobs[78] = (Job){-1,0};
    CHECK(day.kitchen.coins == coins && day.city_plots == 7 && !city_at(city,(Cell){18,28}));

    for (int i = 8; i <= 11; ++i) buy_plot(400,i);
    day.wishes[KRABS].served = day.growth_orders = 150;
    buy_plot(400,11); // Story plot 12 costs the same as a City plot.
    buy_plot(400,12);
    CHECK(city_plot_limit(city,&day) == 24 && !city_plot_price(city,&day) && !day_plot_price(&day));
    CHECK(!city_begin_build(city,&day,&town,(Object){GARDEN,24,28},0));
    CHECK(day_slots(&day,GRILL) == 7 && day_slots(&day,OVEN) == 7);
    CHECK(city_at(city,(Cell){12,30}) == house && city_at(city,(Cell){30,25}) == LIGHT_ID);
    CHECK(city_slots(city,&day,FARM) == 24 && city_stock_limit(city,&day,ONION) == 250);
    CHECK(day.kitchen.jobs[job_slot(FARM,11)].food == TOMATO);
    for (int i = 23; i >= 0; --i) {
        int slot = job_slot(FARM,i);
        if (i != 11) CHECK(day_start(&day,slot,ONION));
        CHECK(!day_start(&day,slot,LETTUCE));
        CityRecord order;
        CHECK(city_get(city,JOB_ID+slot,&order) && order.type == CITY_ORDER && !order.order.slot);
        CHECK(order.order.kitchen == (CityId)(i < START_PLOTS ? 4+i : PLOT_ID+i-START_PLOTS));
    }
    // Plot 24 keeps its order and identity on a free move with every job occupied.
    int last = town_at(&town,footprints,(Cell){23,28});
    coins = day.kitchen.coins;
    CHECK(!day_move(&day,&town,last,(Cell){22,28}));
    CHECK(day_move(&day,&town,last,(Cell){24,28}) && city_sync_story(city,&town));
    CHECK(!city_at(city,(Cell){23,28}) && city_at(city,(Cell){24,28}) == PLOT_ID+20);
    CHECK(day.kitchen.coins == coins && day.kitchen.jobs[83].ticks == 120*SIM_HZ);
    CHECK(day_valid(&day) && day_step(&day,120*SIM_HZ));
    day.kitchen.stock[ONION] = 249;
    CHECK(!city_original_collect(city,&day,83) && !day_start(&day,83,TOMATO));
    CHECK(!day.kitchen.jobs[83].ticks && day.kitchen.jobs[83].food == ONION);
    --day.kitchen.stock[ONION];
    CHECK(city_original_collect(city,&day,83) && day.kitchen.stock[ONION] == 250 && day_valid(&day));
    city_free(city);
}

static void buy_tree(Object tree)
{
    static const int prices[] = {1100,600,2500,3600};
    int slot = day_trees(&day,-1), coins = day.kitchen.coins, xp = day.kitchen.xp;
    TreeDef def = tree_defs[tree.kind-APPLE_TREE];
    CHECK(def.price == prices[tree.kind-APPLE_TREE]);
    CHECK(city_check_story(city,&town,tree,-1,0) == PLACE_OK);
    CHECK(city_begin_build(city,&day,&town,tree,0) && city_sync_story(city,&town));
    city_houses_replan(city);
    CHECK(day.kitchen.coins == coins-def.price && day.kitchen.xp == xp+1);
    CHECK(day_tree_at(&day,(Cell){tree.x,tree.y}) == slot);
    CHECK(city_at(city,(Cell){tree.x,tree.y}) == (CityId)(TREE_ID+slot));
    CHECK(day.trees[slot].kind == tree.kind && day.trees[slot].ticks == def.seconds*SIM_HZ);
    CHECK(day.trees[slot].yield >= 2 && day.trees[slot].yield <= 6);
}

static void expansion_start(int homes, int meals)
{
    full_town();
    CHECK(day_build(&day,&town,(Object){LANTERN,5,33})); // One step left at the first house.
    city = city_import(&day,123);
    CHECK(city && city_attach(city,&day));
    if (homes > 118) open_south(3); // More homes than the original sand fits.
    grow(homes);
    serve_until(meals);
}

static Object supplier_site(int kind)
{
    // Prefer the north end so new households can still fit in the south.
    for (int y = 0; y < TOWN_SIZE+2*DAY_EDGE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object plot = {kind,x,y};
            if (city_check_story(city,&town,plot,-1,0) == PLACE_OK) return plot;
        }
    CHECK(false);
    return (Object){0};
}

static void plant_next(int price, int city_count)
{
    int number = day_slots(&day,FARM)+1;
    int coins = day.kitchen.coins;
    Object plot = supplier_site(GARDEN);
    int slot = job_slot(FARM,number-1);
    CHECK(slot >= 0 && !day_start(&day,slot,ONION) && city_plot_price(city,&day) == price);
    CHECK(city_begin_build(city,&day,&town,plot,0) && city_sync_story(city,&town));
    city_houses_replan(city); // As in play, a civilian's next step can now be a plot.
    CHECK(day.kitchen.coins == coins-price && day.city_plots == city_count);
    CHECK(day_slots(&day,FARM) == number && day_start(&day,slot,ONION));
    CityRecord order;
    CHECK(city_get(city,JOB_ID+slot,&order) && order.type == CITY_ORDER && !order.order.slot);
    CHECK(order.order.kitchen == (CityId)(PLOT_ID+number-1-START_PLOTS));
    CHECK(city_at(city,(Cell){plot.x,plot.y}) == order.order.kitchen);
    CHECK(day_valid(&day) && city_stock_limit(city,&day,ONION) == 40+10*(number-START_PLOTS));
}

static void later_gardens(int steps)
{
    expansion_start(24,199);
    plant_next(25,0);
    plant_next(50,0);
    for (int i = 1; i <= 12; ++i) plant_next(400,i);
    for (int step = 2; step <= steps; ++step) {
        int homes = 5+10*step, meals = 100*step;
        if (step == 10) open_south(3);
        if (step == 11) open_south(2);
        grow(homes-1);
        serve_until(meals-1);
        CHECK(!city_plot_price(city,&day));
        if (step == 2) grow(homes);
        else serve_until(meals);
        if (step >= 4) {
            start_home();
            CHECK(city_home_count(city) == (size_t)homes);
            check_totals(city_progress(city),homes-1,meals);
        }
        Object at = supplier_site(GARDEN);
        int coins = day.kitchen.coins;
        CHECK(!city_plot_price(city,&day) && !city_begin_build(city,&day,&town,at,0));
        CHECK(coins == day.kitchen.coins && !city_at(city,(Cell){at.x,at.y}));
        if (step == 2) serve_until(meals);
        else grow(homes);
        CHECK(!city_branch_count(city) && city_plot_limit(city,&day) == 5+12*step);
        // The format follows the paid count even with just five Story plots.
        if (step >= 5) grower_save(grower_limits[step-1].version);
        for (int i = 1; i <= 12; ++i) {
            plant_next(400,12*(step-1)+i);
            if (step >= 5 && i == 1) grower_save(grower_limits[step].version);
        }
        CHECK(!city_plot_price(city,&day));
    }

    // Story can catch up after the entire paid garden, skipping all earlier pot runs.
    int paid = 12*steps, last = grower_limits[steps].last_plot_job, limit = grower_limits[steps].crops;
    CHECK(day_slots(&day,FARM) == 5+paid && day_story_plots(&day) == 5);
    CHECK(!day_slots(&day,POTS) && !day_trees(&day,-1));
    day.wishes[KRABS].served = day.growth_orders = 150;
    const int prices[] = {75,100,150,200,250,300,400};
    for (size_t i = 0; i < sizeof prices/sizeof *prices; ++i) plant_next(prices[i],paid);
    CHECK(day_slots(&day,FARM) == 12+paid && day_story_plots(&day) == 12 && !city_plot_price(city,&day));
    CHECK(!city_begin_build(city,&day,&town,supplier_site(GARDEN),0));
    for (int i = 0; i < POT_LIMIT; ++i) CHECK(day.kitchen.jobs[job_slot(POTS,i)].food == -1);
    CHECK(day.kitchen.jobs[113].food == ONION && day.kitchen.jobs[137].ticks == 120*SIM_HZ);
    CHECK(day.kitchen.jobs[last].food == ONION && city_stock_limit(city,&day,ONION) == limit);
    int xp = day.kitchen.xp;
    day_step(&day,120*SIM_HZ-1);
    CHECK(day.kitchen.jobs[last].ticks == 1 && day_step(&day,1));
    day.kitchen.stock[ONION] = limit-1;
    CHECK(!city_original_collect(city,&day,last) && day.kitchen.jobs[last].food == ONION);
    --day.kitchen.stock[ONION];
    CHECK(city_original_collect(city,&day,last) && day.kitchen.stock[ONION] == limit);
    CHECK(!city_original_collect(city,&day,last) && day.kitchen.xp == xp+recipes[ONION].xp);
    for (int i = 4; i < steps; ++i) {
        Job earlier = day.kitchen.jobs[grower_limits[i].last_plot_job];
        CHECK(earlier.food == ONION && !earlier.ticks);
    }
    CHECK(day_valid(&day));
    city_free(city);
}

static void orchard_start(int homes, int meals)
{
    expansion_start(homes,meals);
    CHECK(!city_tree_limit(city,&day,APPLE_TREE));
    CHECK(city_begin_build(city,&day,&town,(Object){MARKET,15,5},0) && city_sync_story(city,&town));
    CHECK(!city_tree_limit(city,&day,APPLE_TREE));
    CHECK(day_build_step(&day,build_ticks(MARKET_LOT)));
    for (int i = 0; i < 6; ++i) buy_tree((Object){APPLE_TREE,20+i,25});
    CHECK(!city_orchard(&day) && city_tree_limit(city,&day,APPLE_TREE) == 6);
}

static void open_corner(int kind)
{
    CityQuote q;
    Cell negative = {-1,-1};
    Object site = {kind,-1,-1};
    CHECK(city_quote(city,(Cell){-1,0},&q) && city_purchase(city,q));
    CHECK(!city_begin_build(city,&day,&town,site,0)); // Unowned
    CHECK(city_quote(city,negative,&q) && city_purchase(city,q));
    if (city_obstacle(city,negative)) {
        CHECK(!city_begin_build(city,&day,&town,site,0));
        CHECK(city_clear(city,negative,0));
        day.outer_cleared = true;
    }
    CHECK(city_pave(city,negative,true) && !city_begin_build(city,&day,&town,site,0));
    CHECK(city_pave(city,negative,false) && city_check_story(city,&town,site,-1,0) == PLACE_OK);
}

static void orchards(void)
{
    Object seventh = {APPLE_TREE,26,25};
    orchard_start(14,100);
    CHECK(city_house_buy(city,&town,(Cell){12,30},0));
    CHECK(city_tree_limit(city,&day,APPLE_TREE) == 6);
    CHECK(!city_begin_build(city,&day,&town,seventh,0));
    city_houses_away(city,HOUSE_BUILD,false);
    CHECK(city_tree_limit(city,&day,APPLE_TREE) == 12);
    city_free(city);

    orchard_start(15,99);
    CHECK(!city_begin_build(city,&day,&town,seventh,0));
    serve_until(100);
    CHECK(!city_branch_count(city) && city_tree_limit(city,&day,APPLE_TREE) == 12);
    CHECK(!city_tree_limit(city,&day,MARKET) && !city_tree_limit(city,NULL,APPLE_TREE));
    FirstDay before = day;
    CHECK(city_tree_limit(NULL,&day,APPLE_TREE) == 6 && city_tree_limit(city,&before,APPLE_TREE) == 6);
    day.stamps = 0;
    CHECK(city_tree_limit(city,&day,APPLE_TREE) == 6 && !city_begin_build(city,&day,&town,seventh,0));
    day = before;
    day.kitchen.xp = passport_xp(PASSPORT_LAST)-1;
    CHECK(city_tree_limit(city,&day,APPLE_TREE) == 6);
    day = before;
    day.kitchen.coins = tree_defs[0].price-1;
    CHECK(!city_begin_build(city,&day,&town,seventh,0) && day.kitchen.coins == tree_defs[0].price-1);
    day = before;
    day.kitchen.xp = INT_MAX;
    CHECK(!city_begin_build(city,&day,&town,seventh,0) && day.kitchen.coins == before.kitchen.coins);
    day = before;
    CHECK(!orchard_plant(&day,seventh) && !day_begin_build(&day,&town,seventh,0));
    CHECK(!city_begin_build(city,&day,&town,(Object){APPLE_TREE,3,33},0)); // House
    CHECK(!city_begin_build(city,&day,&town,(Object){APPLE_TREE,5,34},0)); // Last step
    Town stale = town;
    stale.paths[seventh.y][seventh.x] = true;
    CHECK(!city_begin_build(city,&day,&stale,seventh,0));
    CHECK(!memcmp(&before,&day,sizeof day));
    buy_tree(seventh);
    CHECK(day_trees(&day,-1) == 7 && city_orchard(&day) && day_valid(&day));
    CHECK(!day_build(&day,&town,(Object){ORANGE_TREE,20,26}));
    before = day;
    before.stamps = 0;
    CHECK(!orchard_valid(&before));
    before = day;
    before.construction[MARKET_LOT] = 1;
    CHECK(!orchard_valid(&before));

    open_corner(LIME_TREE);
    Cell negative = {-1,-1};
    for (int i = 0; i < TREE_TYPES; ++i) {
        int kind = APPLE_TREE+i;
        CHECK(day_tree_limit(&day,kind) == 6 && city_tree_limit(city,&day,kind) == 12);
        for (int j = day_trees(&day,kind); j < 12; ++j)
            buy_tree(kind == LIME_TREE && j == 11 ? (Object){kind,-1,-1} : (Object){kind,20+j,25+i});
        CHECK(!city_begin_build(city,&day,&town,(Object){kind,32,25+i},0));
    }
    CHECK(day_trees(&day,-1) == 48 && city_orchard_capacity(city,&day) == 48 && day_valid(&day));
    before = day;
    day.trees[0].kind = LIME_TREE;
    CHECK(orchard_valid(&day) && !city_slot_save(city,"orchard-over-allowance.town1"));
    day = before;

    int last = day_trees(&day,-1)-1, index = town_at(&town,footprints,negative);
    FruitTree tree = day.trees[last];
    unsigned seed = day.tree_seed;
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    day.saved_fast = true;
    day.saved_at = 1;
    day_elapsed(&day,2);
    CHECK(city_check_story(city,&town,(Object){LIME_TREE,31,28},index,0) == PLACE_OK);
    CHECK(day_move(&day,&town,index,(Cell){31,28}) && city_sync_story(city,&town));
    CHECK(!city_at(city,negative) && city_at(city,(Cell){31,28}) == (CityId)(TREE_ID+last));
    CHECK(day.kitchen.coins == coins && day.trees[last].ticks == tree.ticks-20);
    day_elapsed(&day,INT64_MAX);
    CHECK(!day.trees[last].ticks && day.trees[last].yield == tree.yield);
    int limit = city_stock_limit(city,&day,FOOD_LIME);
    day.kitchen.stock[FOOD_LIME] = limit-tree.yield+1;
    CHECK(!city_harvest_tree(city,&day,last) && day.tree_seed == seed && day.kitchen.xp == xp);
    --day.kitchen.stock[FOOD_LIME];
    CHECK(city_harvest_tree(city,&day,last) && !city_harvest_tree(city,&day,last));
    CHECK(day.kitchen.stock[FOOD_LIME] == limit && day.kitchen.xp == xp+1);
    CHECK(day.tree_seed != seed && day.trees[last].ticks == tree.ticks && day_valid(&day));
    city_free(city);
}

static void single_orchard(int homes, int meals, int limit, const char *before, const char *after)
{
    // One kind can require a newer reader long before the orchard is full.
    expansion_start(homes,meals);
    if (homes >= 115) open_south(0); // The homes leave no lot for the market.
    CHECK(day_build(&day,&town,supplier_site(MARKET)) && city_sync_story(city,&town));
    for (int i = 0; i < limit; ++i) buy_tree(supplier_site(APPLE_TREE));
    grower_save(before);
    buy_tree(supplier_site(APPLE_TREE));
    CHECK(day_trees(&day,APPLE_TREE) == limit+1 && day_trees(&day,-1) == limit+1);
    CHECK(!city_branch_count(city) && !day.city_plots && !day_slots(&day,POTS));
    grower_save(after);
    city_free(city);
}

static void open_land(int column, int row)
{
    CityQuote quote;
    Cell corner = {column*DAY_EDGE,row*DAY_EDGE};
    if (city_owned(city,corner)) return;
    CHECK(city_quote(city,(Cell){column,row},&quote) && city_purchase(city,quote));
    for (int i = 0; i < DAY_EDGE*DAY_EDGE; ++i) {
        Cell at = {corner.x+i%DAY_EDGE,corner.y+i/DAY_EDGE};
        if (!city_obstacle(city,at)) continue;
        CHECK(city_clear(city,at,0));
        day.outer_cleared = true;
    }
}

static void open_south(int column)
{
    open_land(column,4);
}

static void later_orchards(int steps)
{
    expansion_start(24,199);
    CHECK(city_orchard_capacity(city,&day) == STORY_TREES && !city_tree_limit(city,&day,APPLE_TREE));
    CHECK(day_build(&day,&town,(Object){MARKET,15,5}) && city_sync_story(city,&town));
    day.kitchen.coins = 700000;
    for (int step = 2; step <= steps; ++step) {
        if (step > 2) {
            int homes = 5+10*(step-1), meals = 100*(step-1);
            if (step >= 10) open_south(13-step); // The first 216 trees leave too few sites for homes.
            grow(homes-1);
            serve_until(meals-1);
            if (step == 3) grow(homes);
            else serve_until(meals);
            CHECK(city_orchard_capacity(city,&day) == (step-1)*24);
            FirstDay before = day;
            CHECK(!city_begin_build(city,&day,&town,supplier_site(ORANGE_TREE),0));
            CHECK(!memcmp(&before,&day,sizeof day));
            if (step == 3) serve_until(meals);
            else grow(homes);
        }
        CHECK(!city_branch_count(city) && !day.city_plots && !day_slots(&day,POTS));
        CHECK(city_orchard_capacity(city,&day) == 24*step);
        CHECK(city_orchard_capacity(NULL,&day) == STORY_TREES);
        for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind) {
            int limit = 6*step, fruit = tree_defs[kind-APPLE_TREE].food;
            CHECK(city_tree_limit(city,&day,kind) == limit && day_tree_limit(&day,kind) == 6);
            while (day_trees(&day,kind) < limit) buy_tree(supplier_site(kind));
            CHECK(city_stock_limit(city,&day,fruit) == 6*limit);
            CHECK(!city_begin_build(city,&day,&town,supplier_site(kind),0));
        }
        CHECK(day_trees(&day,-1) == 24*step && day_valid(&day));
    }

    city_houses_replan(city);
    grower_save(grower_limits[steps-1].version);
    // At 65/600 the 43rd lime fits the array, but still exceeds the town's allowance.
    day.trees[0].kind = LIME_TREE;
    CHECK(orchard_valid(&day));
    CHECK(!city_slot_save(city,"orchard-over-allowance.town1"));
    day.trees[0].kind = APPLE_TREE;
    // The highest tree ID remains distinct from pots, garden plots and lights.
    int last = 24*steps-1;
    CHECK(city_at(city,(Cell){day.trees[119].x,day.trees[119].y}) == TREE_ID+119);
    CHECK(city_at(city,(Cell){day.trees[143].x,day.trees[143].y}) == TREE_ID+143);
    CHECK(city_at(city,(Cell){day.trees[167].x,day.trees[167].y}) == TREE_ID+167);
    Cell original = {day.trees[last].x,day.trees[last].y}, corner = {-1,-1};
    CityId id = TREE_ID+last;
    CHECK(city_at(city,original) == id);
    open_corner(LIME_TREE);
    CHECK(day_move(&day,&town,town_at(&town,footprints,original),corner) && city_sync_story(city,&town));
    CHECK(!city_at(city,original) && city_at(city,corner) == id && day_tree_at(&day,corner) == last);
    CHECK(orchard_step(&day,INT_MAX));
    unsigned seed = day.tree_seed;
    int xp = day.kitchen.xp;
    // A full-size harvest fits even in a town with only the original market.
    for (int i = 0; i <= last; ++i) {
        day.trees[i].yield = 6;
        if (i == last) {
            CHECK(day.trees[i].kind == LIME_TREE && day.kitchen.stock[FOOD_LIME] == 36*steps-6);
            ++day.kitchen.stock[FOOD_LIME];
            unsigned before = day.tree_seed;
            CHECK(!city_harvest_tree(city,&day,i) && day.tree_seed == before);
            CHECK(!day.trees[i].ticks && day.trees[i].yield == 6 && day.kitchen.xp == xp+i);
            --day.kitchen.stock[FOOD_LIME];
        }
        CHECK(city_harvest_tree(city,&day,i) && !city_harvest_tree(city,&day,i));
        if (i >= 119 && (i+1)%24 == 0) {
            int amount = 6*((i+1)/TREE_TYPES);
            for (int j = 0; j < TREE_TYPES; ++j) CHECK(day.kitchen.stock[tree_defs[j].food] == amount);
            CHECK(day.tree_seed != seed && day.kitchen.xp == xp+i+1 && day_valid(&day));
        }
    }
    CHECK(!city_harvest_tree(city,&day,last+1));
    city_free(city);
}

static void buy_pot(int i, Object site)
{
    int lot = pot_lot(i), price = i < 6 ? 0 : 400;
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    CHECK(day_slots(&day,POTS) == i && !day_start(&day,job_slot(POTS,i),SEA_FLOWER));
    CHECK(city_pot_available(city,&day,lot) && !city_pot_available(city,&day,pot_lot(i+1)));
    CHECK(day_unlocked(&day,lot) == (i < 6) && lot_prices[lot] == price);
    CHECK(city_begin_build(city,&day,&town,site,i%2) && city_sync_story(city,&town));
    city_houses_replan(city);
    CHECK(!city_pot_available(city,&day,lot) && day_built(&day,lot) && day_lot_facing(&day,lot) == i%2);
    CHECK(day_pot_at(&day,(Cell){site.x,site.y}) == i && day_slots(&day,POTS) == i+1);
    CHECK(city_at(city,(Cell){site.x,site.y}) == (CityId)(256+lot));
    CHECK(city_stock_limit(city,&day,SEA_FLOWER) == 40+10*i && day_stock_limit(&day,CUP_CORAL) == 40+10*i);
    CHECK(!city_begin_build(city,&day,&town,site,0));
    CHECK(day.kitchen.coins == coins-price && day.kitchen.xp == xp+5 && day_valid(&day));
}

static void pots(void)
{
    Object shop = {FLOWER_SHOP,15,16}, seventh = {FLOWER_POT,26,25};
    expansion_start(14,100);
    CHECK(city_begin_build(city,&day,&town,shop,0) && city_sync_story(city,&town));
    CHECK(!city_pot_limit(city,&day) && !city_pot_available(city,&day,FIRST_POT));
    CHECK(day_build_step(&day,build_ticks(FLOWER_LOT)));
    CHECK(city_house_buy(city,&town,(Cell){12,30},0) && city_pot_limit(city,&day) == 6);
    city_houses_away(city,HOUSE_BUILD,false);
    CHECK(city_pot_limit(city,&day) == 12 && !city_pot_available(city,&day,FIRST_CITY_POT));
    CHECK(city_pot_available(city,&day,FIRST_POT) && city_pot_available(NULL,&day,FIRST_POT));
    city_free(city);
    city = city_import(&day,123);
    CHECK(city && !city_pot_available(city,city_story(city),FIRST_POT)); // Detached preview
    city_free(city);

    expansion_start(15,99);
    CHECK(!city_pot_limit(city,&day) && !city_pot_limit(city,NULL));
    CHECK(day_build(&day,&town,shop) && city_sync_story(city,&town));
    for (int i = 0; i < POT_COUNT; ++i) buy_pot(i,(Object){FLOWER_POT,20+i,25});
    CHECK(city_pot_limit(city,&day) == 6 && !city_pot_available(city,&day,FIRST_CITY_POT));
    CHECK(!city_begin_build(city,&day,&town,seventh,0));
    serve_until(100);
    CHECK(city_pot_limit(city,&day) == 12 && !city_branch_count(city));
    CHECK(!day_build(&day,&town,seventh) && !day_begin_build(&day,&town,seventh,0));
    CHECK(day_start(&day,52,SEA_FLOWER));
    FirstDay before = day;
    CHECK(city_pot_limit(city,&before) == 6 && !city_pot_available(city,&before,FIRST_CITY_POT));
    CHECK(!city_begin_build(city,&before,&town,seventh,0));
    day.stamps = 0;
    CHECK(city_pot_limit(city,&day) == 6 && !city_begin_build(city,&day,&town,seventh,0));
    day = before;
    day.kitchen.coins = 399;
    CHECK(city_pot_available(city,&day,FIRST_CITY_POT) && !city_begin_build(city,&day,&town,seventh,0));
    CHECK(day.kitchen.coins == 399 && day.kitchen.xp == before.kitchen.xp);
    day = before;
    day.kitchen.xp = INT_MAX;
    CHECK(!city_begin_build(city,&day,&town,seventh,0) && day.kitchen.coins == before.kitchen.coins);
    day = before;
    day.kitchen.jobs[84] = (Job){CUP_CORAL,0};
    CHECK(!city_pot_available(city,&day,FIRST_CITY_POT) && !city_begin_build(city,&day,&town,seventh,0));
    CHECK(day.kitchen.jobs[84].food == CUP_CORAL && !day_valid(&day));
    day = before;
    CHECK(!city_begin_build(city,&day,&town,(Object){FLOWER_POT,3,33},0)); // Occupied home
    CHECK(!city_begin_build(city,&day,&town,(Object){FLOWER_POT,5,34},0)); // Last step
    Town stale = town;
    stale.paths[25][26] = true;
    CHECK(!city_begin_build(city,&day,&stale,seventh,0));
    CHECK(!memcmp(&before,&day,sizeof day));
    open_corner(FLOWER_POT);
    day.kitchen.coins = 2400;
    for (int i = POT_COUNT; i < 12; ++i) buy_pot(i,(Object){FLOWER_POT,20+i,25});
    CHECK(!day.kitchen.coins);
    day.kitchen.coins = 1000;
    CHECK(!city_pot_available(city,&day,-1) && !city_begin_build(city,&day,&town,(Object){FLOWER_POT,32,25},0));
    CHECK(city_slots(city,&day,POTS) == 12 && day_slots(&day,FLORIST) == 1);
    CHECK(day_pot_at(&day,day.lots[ANCHOR_LOT]) == -1 && day_pot_at(&day,day.lots[JAIL_LOT]) == -1);
    FirstDay bad = day;
    bad.lots[FIRST_CITY_POT] = (Cell){-1,-1};
    CHECK(!day_town(&bad,&town) && !day_valid(&bad));
    bad = day;
    bad.stamps = 0;
    CHECK(!day_town(&bad,&town) && !day_valid(&bad));

    for (int i = 0; i < 12; ++i) {
        int slot = job_slot(POTS,i);
        if (i) CHECK(day_start(&day,slot,i%2 ? CUP_CORAL : SEA_FLOWER));
        CityRecord order;
        CHECK(city_get(city,JOB_ID+slot,&order) && order.type == CITY_ORDER && !order.order.slot);
        CHECK(order.order.kitchen == (CityId)(256+pot_lot(i)));
        CHECK(order.order.job.ticks == (i%2 ? 900 : 300)*SIM_HZ);
    }
    int index = day_lot_index(&day,pot_lot(11));
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    Cell corner = {-1,-1};
    CHECK(!day_move(&day,&town,index,(Cell){30,25}));
    CHECK(city_check_story(city,&town,(Object){FLOWER_POT,-1,-1},index,0) == PLACE_OK);
    CHECK(day_move_facing(&day,&town,index,corner,0) && city_sync_story(city,&town));
    CHECK(day_pot_at(&day,(Cell){31,25}) == -1 && day_pot_at(&day,corner) == 11);
    CHECK(city_at(city,corner) == 316 && day.kitchen.jobs[89].ticks == 900*SIM_HZ);
    CHECK(day.kitchen.coins == coins && day.kitchen.xp == xp && !day_lot_facing(&day,pot_lot(11)));
    day.jelly = 60;
    CHECK(city_upgrade(city,&day,POTS) && day_boost(&day,POTS,5));
    CHECK(day_step(&day,135*SIM_HZ) && !day.kitchen.jobs[52].ticks && !day.kitchen.jobs[84].ticks);
    CHECK(day.kitchen.jobs[89].ticks == 540*SIM_HZ && city_original_collect(city,&day,84));
    CHECK(day_step(&day,375*SIM_HZ) && !day.kitchen.jobs[89].ticks);
    day.kitchen.stock[CUP_CORAL] = 150;
    CHECK(!city_original_collect(city,&day,89) && day.kitchen.jobs[89].food == CUP_CORAL);
    --day.kitchen.stock[CUP_CORAL];
    CHECK(city_original_collect(city,&day,89) && !city_original_collect(city,&day,89));
    CHECK(day.kitchen.stock[CUP_CORAL] == 150 && day.kitchen.xp == xp+4 && day_valid(&day));
    city_free(city);
}

static PlotMask pot_bit(int pot)
{
    PlotMask mask = {0};
    plot_mask_set(&mask,pot-POT_COUNT,true);
    return mask;
}

static void later_pots(int steps)
{
    expansion_start(24,199);
    CHECK(day_build(&day,&town,(Object){FLOWER_SHOP,15,16}) && city_sync_story(city,&town));
    open_corner(FLOWER_POT);
    for (int i = 0; i < 12; ++i) buy_pot(i,supplier_site(FLOWER_POT));
    for (int step = 2; step <= steps; ++step) {
        int homes = 5+10*step, meals = 100*step, n = 6*step;
        if (step == 10) open_south(3);
        grow(homes-1);
        serve_until(meals-1);
        if (step == 2) serve_until(meals);
        else grow(homes);
        if (step >= 4) check_totals(city_progress(city),homes,meals-1);
        CHECK(city_pot_limit(city,&day) == n && !city_pot_available(city,&day,pot_lot(n)));
        CHECK(!city_begin_build(city,&day,&town,supplier_site(FLOWER_POT),0));
        if (step == 2) grow(homes);
        else serve_until(meals);
        CHECK(!city_branch_count(city) && city_pot_limit(city,&day) == n+6);
        if (step >= 5) grower_save(grower_limits[step-1].version);
        for (int i = n; i < n+6; ++i) {
            buy_pot(i,supplier_site(FLOWER_POT));
            if (step >= 5 && i == n) grower_save(grower_limits[step].version);
        }
    }
    int pots = 6*(steps+1), last = grower_limits[steps].last_pot_job, limit = grower_limits[steps].flowers;
    PlotMask turned = {0};
    for (int i = POT_COUNT+1; i < pots; i += 2) plot_mask_set(&turned,i-POT_COUNT,true);
    CHECK(!day.city_plots && !day_trees(&day,-1));
    CHECK(plot_mask_equal(day.pot_flips,turned) && !plot_mask_any(day.pot_seams));
    CHECK(day_slots(&day,POTS) == pots && !city_pot_available(city,&day,-1));
    CHECK(!city_begin_build(city,&day,&town,supplier_site(FLOWER_POT),0));
    CHECK(day_start(&day,125,CUP_CORAL));
    for (int i = 4; i <= steps; ++i) CHECK(day_start(&day,grower_limits[i].last_pot_job,CUP_CORAL));
    CHECK(day_stock_limit(&day,CUP_CORAL) == limit && day_stock_limit(&day,SEA_FLOWER) == limit);
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    uint64_t flips = day.lot_flips;
    for (int i = 12; i < pots; ++i) {
        int lot = pot_lot(i), index = day_lot_index(&day,lot);
        Cell original = day.lots[lot];
        CHECK(!day_move_facing(&day,&town,index,original,2));
        CHECK(day_move_facing(&day,&town,index,(Cell){-1,-1},1-i%2) && city_sync_story(city,&town));
        CHECK(day_lot_facing(&day,lot) == 1-i%2 && day.lot_flips == flips);
        CHECK(plot_mask_equal(day.pot_seams,pot_bit(i)) && !day_seam_word(&day));
        CHECK(day_pot_at(&day,(Cell){-1,-1}) == i && day_pot_at(&day,original) == -1);
        CHECK(city_at(city,(Cell){-1,-1}) == (CityId)(256+lot) && day_valid(&day));
        if (i >= 41 && (i+1)%6 == 0) {
            CHECK(day_move_facing(&day,&town,index,(Cell){-1,-1},1) && city_sync_story(city,&town));
            CHECK(plot_mask_equal(day.pot_seams,pot_bit(i)) && plot_mask_equal(day.pot_flips,turned));
            CHECK(day_lot_facing(&day,49+i) == 1 && day_valid(&day));
            if (i >= 47) grower_save(grower_limits[steps].version);
        }
        CHECK(day_move_facing(&day,&town,index,original,i%2) && city_sync_story(city,&town));
        CHECK(!plot_mask_any(day.pot_seams) && plot_mask_equal(day.pot_flips,turned));
    }
    CHECK(day.kitchen.coins == coins && day.kitchen.xp == xp);
    CHECK(day.kitchen.jobs[125].ticks == 900*SIM_HZ && day.kitchen.jobs[last].ticks == 900*SIM_HZ);
    CityRecord order;
    CHECK(city_get(city,JOB_ID+last,&order) && order.type == CITY_ORDER);
    CHECK(order.order.kitchen == (CityId)(256+pot_lot(pots-1)));
    day_step(&day,900*SIM_HZ-1);
    CHECK(day.kitchen.jobs[last].ticks == 1 && day_step(&day,1));
    day.kitchen.stock[CUP_CORAL] = limit;
    CHECK(!city_original_collect(city,&day,last) && day.kitchen.jobs[last].food == CUP_CORAL);
    --day.kitchen.stock[CUP_CORAL];
    CHECK(city_original_collect(city,&day,last) && day.kitchen.stock[CUP_CORAL] == limit && day_valid(&day));
    CHECK(!city_original_collect(city,&day,last) && day.kitchen.xp == xp+3);
    for (int i = 4; i < steps; ++i) {
        Job earlier = day.kitchen.jobs[grower_limits[i].last_pot_job];
        CHECK(earlier.food == CUP_CORAL && !earlier.ticks);
    }
    city_free(city);
}

static void move_plot_to_corner(int extra, int job)
{
    Cell original = day.extra_plots[extra], corner = {-1,-1};
    int plot = town_at(&town,footprints,original);
    CHECK(day_move(&day,&town,plot,corner) && city_sync_story(city,&town));
    PlotMask expected = {0};
    expected.words[extra/64] = UINT64_C(1) << (extra%64);
    CHECK(plot_mask_equal(day.seam_plots,expected));
    CHECK(city_at(city,corner) == (CityId)(PLOT_ID+extra) && day_valid(&day));
    CityRecord order;
    CHECK(city_get(city,JOB_ID+job,&order) && order.type == CITY_ORDER);
    CHECK(order.order.kitchen == city_at(city,corner) && order.order.job.food == ONION);
    grower_save(grower_limits[day.city_plots/12].version);
    CHECK(day_move(&day,&town,plot,original) && city_sync_story(city,&town));
    CHECK(!plot_mask_any(day.seam_plots) && !city_at(city,corner));
}

static void open_supplier_shops(int number)
{
    const Station stations[] = {FRUIT,FLORIST};
    for (int i = 0; i < 2; ++i) {
        Station s = stations[i];
        Object site = supplier_site(chain_kind(s));
        CHECK(city_branch_buy(city,&town,s,number,(Cell){site.x,site.y},0));
    }
    CHECK(city_branches_step(city,300*SIM_HZ,false));
    CHECK(city_locations(city,FRUIT,false) == number && city_locations(city,FLORIST,false) == number);
}

static void fill_growers(int steps)
{
    int paid = 12*steps, trees = 24*(steps+1), pots = 6*(steps+1);
    CHECK(city_plot_limit(city,&day) == 12+paid && city_orchard_capacity(city,&day) == trees);
    CHECK(city_pot_limit(city,&day) == pots);
    for (int i = day.city_plots+1; i <= paid; ++i) plant_next(400,i);
    for (int i = day_trees(&day,-1); i < trees; ++i) buy_tree(supplier_site(APPLE_TREE+i%TREE_TYPES));
    for (int i = day_slots(&day,POTS); i < pots; ++i) buy_pot(i,supplier_site(FLOWER_POT));
    CHECK(city_slots(city,&day,FARM) == 12+paid && city_slots(city,&day,POTS) == pots);
    CHECK(!city_plot_price(city,&day) && !city_pot_available(city,&day,pot_lot(pots)));
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind)
        CHECK(day_trees(&day,kind) == trees/TREE_TYPES && city_tree_limit(city,&day,kind) == trees/TREE_TYPES);
}

// Each candidate has a free site. Reject the purchase without changing stock,
// coins or occupancy when a goal is missing, the wallet is short or the town is full.
static void reject_suppliers(bool short_wallet)
{
    const int kinds[] = {GARDEN,FLOWER_POT,APPLE_TREE,ORANGE_TREE,LEMON_TREE,LIME_TREE};
    int coins = day.kitchen.coins;
    for (size_t i = 0; i < sizeof kinds/sizeof *kinds; ++i) {
        Object site = supplier_site(kinds[i]);
        if (short_wallet)
            day.kitchen.coins = orchard_kind(site.kind) ? tree_defs[site.kind-APPLE_TREE].price-1 : 399;
        FirstDay before = day;
        CHECK(!city_begin_build(city,&day,&town,site,0) && !memcmp(&before,&day,sizeof day));
        CHECK(!city_at(city,(Cell){site.x,site.y}));
    }
    day.kitchen.coins = coins;
}

static void last_grower_step(int steps, bool branches)
{
    // Fill every earlier space with one unfinished home or one meal still due.
    int homes = 5+10*steps, meals = 100*steps;
    bool site = city_home_count(city) == (size_t)homes-1;
    if (branches) for (int n = 2; n <= steps; ++n) open_supplier_shops(n);
    if (site) {
        start_home();
        CHECK(city_home_count(city) == (size_t)homes && city_home(city,homes-1)->construction);
        check_totals(city_progress(city),homes-1,meals);
    } else check_totals(city_progress(city),homes,meals-1);
    fill_growers(steps-1);
    reject_suppliers(false);
    if (site) grow(homes);
    else serve_until(meals);
    check_totals(city_progress(city),homes,meals);
    CHECK(city_plot_limit(city,&day) == 12*(steps+1) && city_plot_price(city,&day) == 400);
    CHECK(city_pot_limit(city,&day) == 6*(steps+1) && city_pot_available(city,&day,pot_lot(6*steps)));
    CHECK(city_orchard_capacity(city,&day) == 24*(steps+1));
    if (branches) open_supplier_shops(steps+1);
    CHECK(city_branch_count(city) == (branches ? 2u*steps : 0u));
    CHECK(city_slots(city,&day,FRUIT) == (branches ? 3+2*steps : 3));
    CHECK(city_stock_limit(city,&day,BANANA) == (branches ? 50+20*steps : 50));
    // Earning more sites doesn't expand storage until they are planted.
    CHECK(city_stock_limit(city,&day,ONION) == grower_limits[steps-1].crops);
    CHECK(city_stock_limit(city,&day,CUP_CORAL) == grower_limits[steps-1].flowers);
    CHECK(city_stock_limit(city,&day,APPLE) == 36*steps);
    reject_suppliers(true);
}

static void collect_once(int slot, int food)
{
    int count = day.kitchen.stock[food], xp = day.kitchen.xp;
    CHECK(day.kitchen.jobs[slot].food == food && !day.kitchen.jobs[slot].ticks);
    CHECK(city_original_collect(city,&day,slot) && !city_original_collect(city,&day,slot));
    CHECK(day.kitchen.stock[food] == count+recipes[food].yield && day.kitchen.xp == xp+recipes[food].xp);
    CityRecord order;
    CHECK(!city_get(city,JOB_ID+slot,&order));
}

// Every saved job number maps to one place and back. With all earned plots
// and pots planted, each job must appear in City at its own address.
static void every_job(int plots, int pots)
{
    int counts[STATION_COUNT] = {0};
    for (int slot = 0; slot < JOB_COUNT; ++slot) {
        int n;
        Station s = job_address(slot,&n);
        CHECK((unsigned)s < STATION_COUNT && job_slot(s,n) == slot);
        ++counts[s];
        if (s != FARM && s != POTS) continue;
        Job job = day.kitchen.jobs[slot];
        CityRecord order;
        if (n >= (s == FARM ? plots : pots)) {
            CHECK(job.food == -1 && !city_get(city,JOB_ID+slot,&order));
            continue;
        }
        CHECK(job.food >= 0 && recipes[job.food].station == s);
        CHECK(city_get(city,JOB_ID+slot,&order) && order.type == CITY_ORDER && order.id == (CityId)(JOB_ID+slot));
        CHECK(order.order.kitchen == (CityId)(s == POTS ? 256+pot_lot(n) : n < START_PLOTS ? 4+n : PLOT_ID+n-START_PLOTS));
        CHECK(order.order.job.food == job.food && order.order.job.ticks == job.ticks && !order.order.slot);
    }
    CHECK(counts[FARM] == 12*CITY_LOCATIONS && counts[POTS] == 6*CITY_LOCATIONS);
    for (Station s = FARM; s < STATION_COUNT; ++s) CHECK(job_slot(s,counts[s]) == -1);
    CHECK(job_address(JOB_COUNT,NULL) == STATION_COUNT);
    CHECK(day_slots(&day,FARM) == plots && day_slots(&day,POTS) == pots);
}

static void full_growers(int homes, int meals, int steps, bool branches)
{
    expansion_start(homes,meals);
    day.kitchen.coins = 1000000;
    day.wishes[KRABS].served = day.growth_orders = 150;
    if ((steps >= 8 && branches) || steps >= 10) {
        // The original sand lacks enough contiguous sites for all these shops.
        for (int column = 0; column < (steps >= 9 ? 4 : 2); ++column) open_south(column);
        for (int column = 0; steps >= 12 && column < 4; ++column) open_land(column,5);
    }
    CHECK(day_build(&day,&town,supplier_site(MARKET)) && city_sync_story(city,&town));
    CHECK(day_build(&day,&town,supplier_site(FLOWER_SHOP)) && city_sync_story(city,&town));
    open_corner(GARDEN);
    CHECK(!city_branch_count(city));

    // Every later lot shifts the packed indices of the planted gardens, trees and lights.
    while (day_lights(&day) < LIGHT_LIMIT)
        CHECK(city_begin_build(city,&day,&town,supplier_site(LANTERN),0) && city_sync_story(city,&town));
    const int prices[] = {25,50,75,100,150,200,250,300,400};
    for (size_t i = 0; i < sizeof prices/sizeof *prices; ++i) plant_next(prices[i],0);
    if (steps >= 6) last_grower_step(steps,branches);
    fill_growers(steps);
    city_houses_replan(city); // A new tree or pot can cover a civilian's next step.
    CHECK(day_start(&day,143,SEA_FLOWER));
    if (steps >= 5) CHECK(day_start(&day,161,CUP_CORAL));
    if (steps >= 6) CHECK(day_start(&day,174,SEA_FLOWER) && day_start(&day,179,CUP_CORAL));
    if (steps >= 7) CHECK(day_start(&day,192,SEA_FLOWER) && day_start(&day,197,CUP_CORAL));
    if (steps >= 8) CHECK(day_start(&day,210,SEA_FLOWER) && day_start(&day,215,CUP_CORAL));
    if (steps >= 9) CHECK(day_start(&day,228,SEA_FLOWER) && day_start(&day,233,CUP_CORAL));
    if (steps >= 10) CHECK(day_start(&day,246,SEA_FLOWER) && day_start(&day,251,CUP_CORAL));
    if (steps >= 11) CHECK(day_start(&day,264,SEA_FLOWER) && day_start(&day,269,CUP_CORAL));
    if (steps >= 12) CHECK(day_start(&day,282,SEA_FLOWER) && day_start(&day,287,CUP_CORAL));
    int last = town.count-1;
    CHECK(last > 255 && day_set_light(&day,&town,last,7));
    move_plot_to_corner(56,137);
    CityRecord order;
    if (steps >= 5) {
        move_plot_to_corner(63,150);
        move_plot_to_corner(64,151);
        move_plot_to_corner(68,155);
        CHECK(city_get(city,JOB_ID+161,&order) && order.type == CITY_ORDER);
        CHECK(order.order.kitchen == 340 && order.order.job.food == CUP_CORAL);
    }
    if (steps >= 6) {
        move_plot_to_corner(69,162);
        move_plot_to_corner(80,173);
        CHECK(city_get(city,JOB_ID+174,&order) && order.type == CITY_ORDER);
        CHECK(order.order.kitchen == 341 && order.order.job.food == SEA_FLOWER);
        CHECK(city_get(city,JOB_ID+179,&order) && order.type == CITY_ORDER);
        CHECK(order.order.kitchen == 346 && order.order.job.food == CUP_CORAL);
        if (steps >= 7) {
            move_plot_to_corner(81,180);
            move_plot_to_corner(92,191);
            CHECK(city_get(city,JOB_ID+192,&order) && order.type == CITY_ORDER);
            CHECK(order.order.kitchen == 347 && order.order.job.food == SEA_FLOWER);
            CHECK(city_get(city,JOB_ID+197,&order) && order.type == CITY_ORDER);
            CHECK(order.order.kitchen == 352 && order.order.job.food == CUP_CORAL);
        }
        if (steps >= 8) {
            move_plot_to_corner(93,198);
            move_plot_to_corner(95,200);
            move_plot_to_corner(96,201);
            move_plot_to_corner(104,209);
            CHECK(city_get(city,JOB_ID+210,&order) && order.type == CITY_ORDER);
            CHECK(order.order.kitchen == 353 && order.order.job.food == SEA_FLOWER);
            CHECK(city_get(city,JOB_ID+215,&order) && order.type == CITY_ORDER);
            CHECK(order.order.kitchen == 358 && order.order.job.food == CUP_CORAL);
        }
        if (steps >= 9) {
            move_plot_to_corner(105,216);
            move_plot_to_corner(116,227);
            CHECK(city_get(city,JOB_ID+228,&order) && order.type == CITY_ORDER);
            CHECK(order.order.kitchen == 359 && order.order.job.food == SEA_FLOWER);
            CHECK(city_get(city,JOB_ID+233,&order) && order.type == CITY_ORDER);
            CHECK(order.order.kitchen == 364 && order.order.job.food == CUP_CORAL);
        }
        if (steps >= 10) {
            move_plot_to_corner(117,234);
            move_plot_to_corner(127,244);
            move_plot_to_corner(128,245);
            CHECK(city_get(city,JOB_ID+246,&order) && order.order.kitchen == 365);
            CHECK(city_get(city,JOB_ID+251,&order) && order.order.kitchen == 370);
            // Town order is trees then lights, and so are the addresses.
            for (int i = 0; i < 24*(steps+1); ++i) {
                FruitTree t = day.trees[i];
                CityId id = TREE_ID+(CityId)i;
                CHECK(city_at(city,(Cell){t.x,t.y}) == id && city_get(city,id,&order));
                CHECK(order.type == CITY_BUILDING && order.building.object.kind == t.kind);
            }
            for (int i = 0; i < LIGHT_LIMIT; ++i) {
                Object o = day.lights[i];
                CHECK(city_at(city,(Cell){o.x,o.y}) == (CityId)(LIGHT_ID+i) && city_get(city,LIGHT_ID+i,&order));
                CHECK(order.type == CITY_BUILDING && order.building.object.kind == o.kind);
            }
        }
        if (steps >= 11) {
            move_plot_to_corner(129,252);
            move_plot_to_corner(140,263);
            CHECK(city_get(city,JOB_ID+264,&order) && order.order.kitchen == 371);
            CHECK(order.order.job.food == SEA_FLOWER);
            CHECK(city_get(city,JOB_ID+269,&order) && order.order.kitchen == 376);
            CHECK(order.order.job.food == CUP_CORAL);
            if (steps >= 12) {
                move_plot_to_corner(141,270);
                move_plot_to_corner(152,281);
                CHECK(city_get(city,JOB_ID+282,&order) && order.order.kitchen == 377);
                CHECK(order.order.job.food == SEA_FLOWER);
                CHECK(city_get(city,JOB_ID+287,&order) && order.order.kitchen == 382);
                CHECK(order.order.job.food == CUP_CORAL);
            }
            // Nothing answers to the addresses that are still free.
            for (CityId id = TREE_ID+24*(steps+1); id < LIGHT_ID; ++id) CHECK(!city_get(city,id,&order));
            CHECK(LIGHT_LIMIT == 24 && LIGHT_ID+LIGHT_LIMIT == JOB_ID && !city_get(city,JOB_ID+JOB_COUNT,&order));
            int pots = 6*(steps+1);
            for (int i = 0; i < START_PLOTS; ++i) CHECK(day_start(&day,job_slot(FARM,i),ONION));
            for (int i = 0; i < pots; ++i) {
                int slot = job_slot(POTS,i);
                if (day.kitchen.jobs[slot].food < 0) CHECK(day_start(&day,slot,i%6 == 5 ? CUP_CORAL : SEA_FLOWER));
            }
            every_job(12*(steps+1),pots);
            grower_save(grower_limits[steps].version);
        }
        CHECK(city_stock_limit(city,&day,ONION) == grower_limits[steps].crops);
        CHECK(city_stock_limit(city,&day,CUP_CORAL) == grower_limits[steps].flowers);
        for (int i = 0; i < TREE_TYPES; ++i) CHECK(city_stock_limit(city,&day,tree_defs[i].food) == 36*(steps+1));
        reject_suppliers(false);
        CHECK(city_branches_valid(city,&town));
        CHECK(day_production_step(&day,900*SIM_HZ,false));
        if (steps >= 12) {
            collect_once(287,CUP_CORAL);
            collect_once(281,ONION);
            collect_once(282,SEA_FLOWER);
            collect_once(270,ONION);
        }
        if (steps >= 11) {
            collect_once(269,CUP_CORAL);
            collect_once(263,ONION);
            collect_once(264,SEA_FLOWER);
            collect_once(252,ONION);
        }
        if (steps >= 10) {
            collect_once(251,CUP_CORAL);
            collect_once(245,ONION);
            collect_once(246,SEA_FLOWER);
            collect_once(234,ONION);
        }
        if (steps >= 9) {
            collect_once(233,CUP_CORAL);
            collect_once(227,ONION);
            collect_once(228,SEA_FLOWER);
            collect_once(216,ONION);
        }
        if (steps >= 8) {
            collect_once(215,CUP_CORAL);
            collect_once(209,ONION);
            collect_once(210,SEA_FLOWER);
            collect_once(198,ONION);
        }
        if (steps >= 7) {
            collect_once(197,CUP_CORAL);
            collect_once(191,ONION);
            collect_once(192,SEA_FLOWER);
            collect_once(180,ONION);
        }
        collect_once(179,CUP_CORAL);
        collect_once(173,ONION);
        collect_once(161,CUP_CORAL);
        collect_once(155,ONION);
        collect_once(174,SEA_FLOWER);
        collect_once(162,ONION);
    }
    CHECK(town.light_mode[last] == 7 && day_valid(&day));
    CHECK(city_get(city,JOB_ID+143,&order) && order.type == CITY_ORDER);
    CHECK(order.order.kitchen == 334 && order.order.job.food == SEA_FLOWER);
    city_free(city);
}

int main(void)
{
    original_shops();
    boundaries();
    every_step();
    switch_towns();
    story_plot_minimum();
    gardens();
    later_gardens(4);
    later_gardens(5);
    later_gardens(6);
    later_gardens(7);
    later_gardens(8);
    later_gardens(9);
    later_gardens(10);
    later_gardens(11);
    later_gardens(12);
    orchards();
    single_orchard(55,500,30,"BBCQ","BBCT");
    single_orchard(75,700,42,"BBCV","BBCX");
    single_orchard(85,800,48,"BBCX","BBCZ");
    single_orchard(95,900,54,"BBCZ","BBCb");
    single_orchard(105,1000,60,"BBCb","BBCd");
    single_orchard(115,1100,66,"BBCd","BBCf");
    single_orchard(125,1200,72,"BBCf","BBCi");
    later_orchards(7);
    later_orchards(8);
    later_orchards(9);
    later_orchards(10);
    later_orchards(11);
    later_orchards(12);
    later_orchards(13);
    pots();
    later_pots(4);
    later_pots(5);
    later_pots(6);
    later_pots(7);
    later_pots(8);
    later_pots(9);
    later_pots(10);
    later_pots(11);
    later_pots(12);
    full_growers(45,400,4,false);
    full_growers(55,500,5,false);
    full_growers(64,600,6,false);
    full_growers(65,599,6,false);
    full_growers(64,600,6,true);
    full_growers(65,599,6,true);
    full_growers(74,700,7,false);
    full_growers(75,699,7,false);
    full_growers(74,700,7,true);
    full_growers(75,699,7,true);
    full_growers(84,800,8,false);
    full_growers(85,799,8,false);
    full_growers(84,800,8,true);
    full_growers(85,799,8,true);
    full_growers(94,900,9,false);
    full_growers(95,899,9,false);
    full_growers(94,900,9,true);
    full_growers(95,899,9,true);
    full_growers(104,1000,10,false);
    full_growers(105,999,10,false);
    full_growers(104,1000,10,true);
    full_growers(105,999,10,true);
    full_growers(114,1100,11,false);
    full_growers(115,1099,11,false);
    full_growers(114,1100,11,true);
    full_growers(115,1099,11,true);
    full_growers(124,1200,12,false);
    full_growers(125,1199,12,false);
    full_growers(124,1200,12,true);
    full_growers(125,1199,12,true);
    return 0;
}
