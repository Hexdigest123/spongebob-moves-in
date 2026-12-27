/* HEX-591, HEX-593, HEX-594: branch, garden, orchard and pot records through BBCf. */
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/drops.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/selling.h"
#include "pots.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { HEADER = 44, HOME = 84, WISH = 44, BRANCH = 100, COUNTER_RECORD = 88, FESTIVAL_HEADER = 36,
       LIMIT = DAY_SAVE_BYTES+32768 };
static const char path[] = "shake-branch-save-test.town1";
static FirstDay day;
static Town town;
static City *city;
static uint8_t saved[LIMIT];
static size_t size, layout_at, count_at, shops;

static void setup(void)
{
    day_init(&day);
    day.sectors = 0xffff;
    day.kitchen.xp = passport_xp(PASSPORT_LAST);
    day.kitchen.coins = 200000;
    day.jelly = 100;
    CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    day.harvests = 63;
    day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,20,21}) && day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}) && day_clear(&day,(Cell){26,9},0));
    const Object sites[] = {
        {JAIL,9,9}, {MOAI,10,1}, {ROCK_HOME,15,1}, {NET_STORE,12,5}, {GOO_SIGN,16,4},
        {CINEMA,23,17}, {JUDY_HOME,0,0}, {HARRY_HOME,2,0}, {TREEDOME,18,0},
        {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9},
        {PUFF_HOME,0,16}, {MUSEUM,0,20}, {CHUM_BUCKET,0,29}, {MARKET,31,0}
    };
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(&day,&town,sites[i]));
    day.larry_met = 1;
    day.kelp_harvests = 4;
    day.kitchen.stock[FOOD_KELP] = 8;
    CHECK(day_build(&day,&town,(Object){GYM,0,25}) && day_build(&day,&town,(Object){KELPSHAKE,5,0}));
    CHECK(day_welcome_gene(&day) && day_welcome_neptune(&day) && passport_claim(&day,PASSPORT_LAST,NULL));
    CHECK(day_save_slot(&day,path,true) && city_slot_load(&city,path,15) && city_attach(city,&day));
    for (int i = 0; i < 10; ++i) {
        CHECK(city_house_buy(city,&town,(Cell){3+3*i,33},0));
        if (i%2) city_houses_away(city,HOUSE_BUILD,false);
    }
    city_wishes_init(city);
    CivilianWish *wish = &city->homes[0].wish;
    wish->served = 50;
    wish->offer = 51;
    wish->previous = wish->food;
    CHECK(city_occupied_homes(city) == 10 && city_served(city) == 50);
}

static void teardown(void)
{
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
}

static size_t read_file(uint8_t data[LIMIT])
{
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t n = fread(data,1,LIMIT,f);
    CHECK(feof(f) && !ferror(f) && !fclose(f));
    return n;
}

static void write_file(const uint8_t *data, size_t bytes)
{
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,bytes,f) == bytes && !fclose(f));
}

static void unchanged(const uint8_t *data)
{
    uint8_t disk[LIMIT];
    CHECK(read_file(disk) == size && !memcmp(data,disk,size));
}

static uint32_t get32(const uint8_t *p)
{
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) value |= (uint32_t)p[i] << (8*i);
    return value;
}

static uint64_t get64(const uint8_t *p)
{
    return get32(p) | ((uint64_t)get32(p+4) << 32);
}

static void check_tree_records(size_t count)
{
    int trees = day_trees(&day,-1);
    CHECK(get32(saved+count) == (city_orchard(&day) ? (uint32_t)trees : 0));
    // BBDT's first 24 records and seed have fixed offsets even at 288 trees.
    CHECK(get32(saved+HEADER+4763) == day.tree_seed);
    for (int i = 0; i < trees; ++i) {
        const uint8_t *p = i < 24 ? saved+HEADER+4283+20*i : saved+count+4+20*(i-24);
        const FruitTree *t = &day.trees[i];
        CHECK(get32(p) == (uint32_t)t->kind && get32(p+4) == (uint32_t)t->x &&
              get32(p+8) == (uint32_t)t->y && get32(p+12) == (uint32_t)t->ticks &&
              get32(p+16) == (uint32_t)t->yield);
    }
}

static void roundtrip(const char *magic)
{
    size_t n = city_branch_count(city), homes = city_home_count(city);
    uint64_t served = city_served(city);
    bool drinks = magic[3] >= 'A';
    uint8_t image[DAY_SAVE_BYTES];
    size_t bytes = day_encode(&day,image);
    CHECK(bytes && city_slot_update(city,path));
    size = read_file(saved);
    CHECK(size >= HEADER+bytes && !memcmp(saved,magic,4));
    CHECK(get32(saved+4) == bytes && !memcmp(saved+HEADER,image,bytes));
    layout_at = HEADER+bytes;
    count_at = layout_at+16+(magic[3] >= 'L' ? 4 : 0)+(magic[3] >= 'T' ? 4 : 0)+
               (magic[3] >= 'Z' ? 4 : 0)+(magic[3] >= 'd' ? 4 : 0)+8;
    size_t garden = magic[3] >= 'G' ? 4+16*day.city_plots : magic[3] >= '9' ? 100 : 0;
    int extra = day_trees(&day,-1)-STORY_TREES;
    size_t orchard = magic[3] >= 'H' ? 4+(extra > 0 ? 20*extra : 0) : 0;
    int total = day_slots(&day,POTS), paid = total > POT_COUNT ? total-POT_COUNT : 0;
    size_t pots = magic[3] >= 'I' ? 4+20*paid : 0;
    shops = count_at+8+garden+orchard+pots+4+89*day.outer_parcels+homes*(HOME+WISH+1);
    size_t tail = shops+n*BRANCH+(drinks ? homes*12 : 0);
    // BBCC stores seven fixed counters, each with four 20-byte portions.
    if (magic[3] == 'C') tail += 7*4*20;
    if (magic[3] >= 'D') {
        size_t stocked = 0;
        for (int i = 1; i <= COUNTER_SHOPS; ++i) stocked += counter_count(city,i,-1) != 0;
        CHECK(tail+4 <= size && get32(saved+tail) == stocked);
        tail += 4+COUNTER_RECORD*stocked;
    }
    if (magic[3] >= 'R') {
        CHECK(tail+4 <= size && get32(saved+tail) == (uint32_t)city->counter_retry);
        tail += 4;
    }
    if (magic[3] >= 'O') {
        CHECK(tail+FESTIVAL_HEADER <= size);
        const Festival *f = &city->festival;
        if (f->started) {
            CHECK(get64(saved+tail) == f->started && get64(saved+tail+8) == f->eligible &&
                  get32(saved+tail+16) == (uint32_t)f->featured && get32(saved+tail+20) == (uint32_t)f->dish_goal);
            CHECK(!get32(saved+tail+24) && !get64(saved+tail+28)); // No logged meals or prizes yet.
        } else CHECK(!memcmp(saved+tail,(uint8_t[FESTIVAL_HEADER]){0},FESTIVAL_HEADER));
        tail += FESTIVAL_HEADER;
    }
    CHECK(size == tail+4);
    CHECK(get64(saved+count_at) == n && get64(saved+count_at-8) == homes);
    CHECK(get64(saved+layout_at) == day.seam_lots && get32(saved+layout_at+8) == (uint32_t)day.seam_plots.words[0] &&
          get32(saved+layout_at+12) == day.outer_campus);
    if (magic[3] >= 'L') CHECK(get32(saved+layout_at+16) == day.seam_plots.words[0] >> 32);
    if (magic[3] >= 'Z') CHECK(get64(saved+layout_at+20) == day.seam_plots.words[1]);
    else if (magic[3] >= 'T') CHECK(get32(saved+layout_at+20) == day.seam_plots.words[1]);
    else CHECK(!day.seam_plots.words[1]);
    if (magic[3] >= 'd') CHECK(get32(saved+layout_at+28) == day.seam_plots.words[2]);
    else CHECK(!day.seam_plots.words[2]);
    if (garden) CHECK(get32(saved+count_at+8) == (uint32_t)day.city_plots);
    if (orchard) check_tree_records(count_at+8+garden);
    if (pots) {
        const uint8_t *p = saved+count_at+8+garden+orchard;
        CHECK(get32(p) == (uint32_t)paid);
        p += 4;
        for (int i = 0; i < paid; ++i, p += 20) {
            int lot = pot_lot(POT_COUNT+i);
            Job j = day.kitchen.jobs[job_slot(POTS,POT_COUNT+i)];
            CHECK(get32(p) == (uint32_t)day.lots[lot].x && get32(p+4) == (uint32_t)day.lots[lot].y &&
                  get32(p+8) == (uint32_t)day_lot_facing(&day,lot) &&
                  get32(p+12) == (uint32_t)j.food && get32(p+16) == (uint32_t)j.ticks);
        }
    }
    for (int i = 0; i < day.city_plots; ++i) {
        const uint8_t *p = saved+count_at+12+16*i;
        Cell c = day.extra_plots[STORY_EXTRA_PLOTS+i];
        Job j = day.kitchen.jobs[job_slot(FARM,PLOT_COUNT+i)];
        CHECK(get32(p) == (uint32_t)c.x && get32(p+4) == (uint32_t)c.y &&
              get32(p+8) == (uint32_t)j.food && get32(p+12) == (uint32_t)j.ticks);
    }
    FirstDay summary;
    if (!day.city_plots && !orchard)
        CHECK(day_decode(&summary,image,bytes) && !summary.builder && !branch_sites_any(summary.branch_sites));
    CHECK(city_slot_summary(&summary,path) && summary.builder == day.builder &&
          branch_sites_equal(summary.branch_sites,day.branch_sites) &&
          summary.tree_seed == day.tree_seed && !memcmp(summary.trees,day.trees,sizeof day.trees) &&
          summary.city_plots == day.city_plots && plot_mask_equal(summary.seam_plots,day.seam_plots) &&
          !memcmp(summary.extra_plots,day.extra_plots,sizeof day.extra_plots) &&
          !memcmp(summary.lots,day.lots,sizeof day.lots) && summary.lot_flips == day.lot_flips &&
          summary.seam_lots == day.seam_lots && summary.stored_decor == day.stored_decor &&
          plot_mask_equal(summary.pot_seams,day.pot_seams) &&
          plot_mask_equal(summary.pot_flips,day.pot_flips) &&
          summary.saved_at == day.saved_at && summary.saved_fast == day.saved_fast &&
          !memcmp(summary.boost,day.boost,sizeof day.boost) &&
          !memcmp(&summary.kitchen,&day.kitchen,sizeof day.kitchen));
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
    CHECK(city_branch_count(city) == n && city_home_count(city) == homes && city_served(city) == served);
    for (size_t i = 0; i < n; ++i) {
        const CityBranch *b = city_branch(city,i);
        CHECK(city_at(city,b->at) == b->id && city_numbered(city,b->station,b->number) == b);
        if (magic[3] < 'J') CHECK(b->number == 2 && city_second(city,b->station) == b);
        CHECK(saved[shops+i*BRANCH+8] == b->station && saved[shops+i*BRANCH+12] == b->number && b->slots == 2);
    }
    CHECK(city_slot_save(city,path));
    unchanged(saved);
}

static void put32(uint8_t *p, uint32_t value)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (8*i));
}

static void reject_file(const uint8_t *bad, size_t bytes)
{
    write_file(bad,bytes);
    City *before = city;
    FirstDay summary = {.name="keep"};
    uint64_t revision = 1;
    CHECK(city_slot_inspect(&summary,path,&revision) == STORY_UNREADABLE && !revision &&
          !strcmp(summary.name,"keep"));
    CHECK(!city_slot_load(&city,path,1) && city == before && city_story(city) == &day);
    CHECK(!city_slot_update(city,path));
    uint8_t disk[LIMIT];
    CHECK(read_file(disk) == bytes && !memcmp(bad,disk,bytes));
    write_file(saved,size);
}

// Recompute the checksum so a bad address, state or version reaches validation.
static void reject_bytes(uint8_t *bad, size_t bytes)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < bytes-4; ++i) hash = (hash ^ bad[i])*16777619u;
    put32(bad+bytes-4,hash);
    reject_file(bad,bytes);
}

static void reject(uint8_t *bad)
{
    reject_bytes(bad,size);
}

static void fault(size_t offset, uint32_t value)
{
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    if (offset == 3) bad[3] = (uint8_t)value;
    else put32(bad+offset,value);
    reject(bad);
}

static void reject_story(const FirstDay *other)
{
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    CHECK(day_encode(other,bad+HEADER) == layout_at-HEADER);
    reject(bad);
}

static void shake_gates(void)
{
    size_t wishes = shops-10*(WISH+1), last = wishes-HOME;
    fault(wishes+36,49);
    // Return the newest household to its paid site, leaving nine occupants.
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    put32(bad+last+28,1);
    put32(bad+last+52,HOUSE_SITE);
    memcpy(bad+last+56,bad+last+16,8);
    memcpy(bad+last+64,bad+last+16,8);
    memset(bad+wishes+9*WISH,0,WISH);
    reject(bad);

    FirstDay other = day;
    other.builder = 0;
    other.construction[KELPSHAKE_LOT] = 1;
    reject_story(&other); // The original must already be open.
    other.construction[KELPSHAKE_LOT] = 0;
    other.construction[MARKET_LOT] = 1;
    other.builder = MARKET_LOT+1;
    reject_story(&other); // Patrick is already working in Story.
}

static void shake_only(void)
{
    setup();
    CityId id = city_branch_buy(city,&town,SHAKE_BAR,2,(Cell){9,28},1);
    CHECK(id);
    roundtrip("BBC8");
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    city_houses_away(city,300*SIM_HZ,false);
    CHECK(branch_start(city,id,1,KELP_SHAKE) && branch_boost(city,id,5));
    roundtrip("BBC8");
    CHECK(city_branch_count(city) == 1 && !city_second(city,GRILL));
    CHECK(city_location(city,id)->jobs[1].food == KELP_SHAKE && city_location(city,id)->boost);
    CHECK(!city_slot_save(stale,path)); // Same address, still under construction.
    unchanged(saved);
    city_free(stale);
    teardown();
}

static void production(CityId shake, CityId grill)
{
    CHECK(!city_location(city,shake)->opening && !city_branch_welcome(city,shake));
    CHECK(city_branch_welcome(city,grill) && branch_start(city,grill,0,PATTY));
    for (int i = 0; i < 2; ++i) {
        CHECK(day_start(&day,job_slot(SHAKE_BAR,i),KELP_SHAKE));
        CHECK(branch_start(city,shake,i,KELP_SHAKE));
    }
    CHECK(!day.kitchen.stock[FOOD_KELP] && branch_boost(city,shake,5));
    city_houses_away(city,7,false);
    day_step(&day,7);
    roundtrip("BBC8");
    const CityBranch *b = city_location(city,shake);
    CHECK(b && b->boost == 300*SIM_HZ-7 && !day.boost[SHAKE_BAR]);
    CHECK(city_location(city,grill)->jobs[0].food == PATTY && !city_location(city,grill)->boost);
    int ticks = day_recipe_ticks(&day,KELP_SHAKE);
    for (int i = 0; i < 2; ++i) {
        Job job = day.kitchen.jobs[job_slot(SHAKE_BAR,i)];
        CHECK(job.food == KELP_SHAKE && job.ticks == ticks-7);
        CHECK(b->jobs[i].food == KELP_SHAKE && b->jobs[i].ticks == ticks-14);
    }
    FirstDay other = day;
    --other.kelp_harvests; // Enough for Story alone, too little for all four drinks.
    reject_story(&other);
    size_t record = shops+(b == city_branch(city,0) ? 0 : BRANCH);
    fault(record+32,BOOST_MAX_TICKS+1);
    fault(record+36,3);
    fault(record+40,1); // No opening banner for KelpShake.
    fault(record+40,2); // No builder at a finished site.
    fault(record+44,PATTY);
    fault(record+56,ticks+1);
    fault(record+60,KELP_SHAKE);
    CHECK(city_branches_step(city,ticks,false));
    CHECK(branch_collect(city,shake,0));
    roundtrip("BBC8");
    CHECK(day.shakes_made == 1 && day.kitchen.stock[KELP_SHAKE] == 1);
    CHECK(!branch_collect(city,shake,0) && branch_collect(city,shake,1));
}

static void purchase(Station first)
{
    setup();
    Station second = first == GRILL ? SHAKE_BAR : GRILL;
    CityId a = city_branch_buy(city,&town,first,2,(Cell){9,28},1);
    CHECK(a && city_send_builder(city,a));
    const char *magic = first == GRILL ? "BBC7" : "BBC8";
    roundtrip(magic);
    CHECK(!city_second(city,second) && day.builder == -branch_builder(first));
    CHECK(city_location(city,a)->construction == branch_duration(first));
    fault(3,first == GRILL ? '8' : '7'); // A single shop has exactly one canonical version.
    if (first == SHAKE_BAR) {
        fault(count_at,0);
        fault(count_at,3);
        fault(count_at+4,1);
        fault(shops+28,300*SIM_HZ+1);
        shake_gates();
    }

    CHECK(city_house_buy(city,&town,(Cell){33,33},0) == a+1);
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    roundtrip(magic);
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    CityId b = city_branch_buy(city,&town,second,2,(Cell){18,28},3);
    CHECK(b == a+3 && !city_send_builder(city,b));
    day.builder = branch_builder(first);
    city_houses_away(city,5,false);
    roundtrip("BBC8");
    CHECK(!city_slot_save(stale,path) && !day_save_slot(&old,path,false));
    city_free(stale);
    unchanged(saved);
    CHECK(city_home(city,10)->fish == b-1 && city->next_id == b+1);
    CHECK(branch_building(&day,GRILL) && branch_building(&day,SHAKE_BAR) && day.builder == branch_builder(first));
    CHECK(city_location(city,a)->construction == branch_duration(first)-HOUSE_BUILD-10);
    CHECK(city_location(city,b)->construction == branch_duration(second)-5);
    CHECK(saved[shops+40] == 3 && !saved[shops+BRANCH+40]);
    size_t shake = first == SHAKE_BAR ? shops : shops+BRANCH;
    size_t grill = first == GRILL ? shops : shops+BRANCH;
    fault(3,'7');
    fault(shops,(uint32_t)b);
    fault(shops,(uint32_t)city_home(city,10)->fish);
    fault(shops+BRANCH+16,9); // Overlapping shops.
    fault(shops+BRANCH+40,2); // Patrick cannot appear in both records.
    fault(grill+8,SHAKE_BAR);
    fault(shake+8,OVEN);
    fault(shake+12,3);

    day.builder = 0;
    CHECK(city_send_builder(city,b));
    roundtrip("BBC8");
    CHECK(!saved[shops+40] && saved[shops+BRANCH+40] == 2 && day.builder == -branch_builder(second));
    city_houses_away(city,300*SIM_HZ,false);
    roundtrip("BBC8");
    CHECK(!day.builder && !branch_sites_any(day.branch_sites));
    production(first == SHAKE_BAR ? a : b,first == GRILL ? a : b);
    teardown();
}

static Object garden_site(void)
{
    // Fill the southeast first, then use gaps between the northern homes.
    for (int side = 0; side < 2; ++side)
        for (int row = 0; row < TOWN_SIZE; ++row)
            for (int x = side ? 0 : 14; x < (side ? 14 : 35); ++x) {
                Object o = {GARDEN,x,(22+row)%TOWN_SIZE};
                if (city_check_story(city,&town,o,-1,0) == PLACE_OK) return o;
            }
    for (int y = -DAY_EDGE; y < 0; ++y)
        for (int x = 0; x < 2*DAY_EDGE; ++x) {
            Object o = {GARDEN,x,y};
            if (city_check_story(city,&town,o,-1,0) == PLACE_OK) return o;
        }
    CHECK(false);
    return (Object){0};
}

static void add_plot(int price)
{
    Object o = garden_site();
    int total = day_slots(&day,FARM), coins = day.kitchen.coins;
    CHECK(city_plot_price(city,&day) == price && price > 0);
    CHECK(city_begin_build(city,&day,&town,o,0) && city_sync_story(city,&town));
    CHECK(day.kitchen.coins == coins-price && day_slots(&day,FARM) == total+1);
    CHECK(!city_begin_build(city,&day,&town,o,0) && day.kitchen.coins == coins-price);
}

static void story_gardens(void)
{
    day.wishes[DAVE].served += 150;
    day.growth_orders = 150;
    CHECK(day_valid(&day) && day_plot_limit(&day) == 12 && city_plot_limit(city,&day) == 18);
}

static void garden_saves(void)
{
    setup();
    int grills = day_slots(&day,GRILL);
    CHECK(day_plot_limit(&day) == 5 && city_plot_limit(city,&day) == 11);
    city->homes[0].wish.served = 19;
    CHECK(city_plot_limit(city,&day) == 5);
    add_plot(25);
    add_plot(50);
    CHECK(!city_begin_build(city,&day,&town,garden_site(),0));
    city->homes[0].wish.served = 20;
    CHECK(city_plot_limit(city,&day) == 8);
    int purse = day.kitchen.coins;
    day.kitchen.coins = 399;
    CHECK(!city_begin_build(city,&day,&town,garden_site(),0) && day.kitchen.coins == 399);
    day.kitchen.coins = purse;
    for (int i = 0; i < 3; ++i) add_plot(400);
    CHECK(day.city_plots == 3 && !city_plot_price(city,&day));
    city->homes[0].wish.served = 50;
    CHECK(day_slots(&day,GRILL) == grills && day_slots(&day,FARM) == 8);
    CHECK(day_start(&day,job_slot(FARM,7),FOOD_KELP));
    CHECK(!day_save(&day,path));
    roundtrip("BBC9"); // In the original square, no branches, five Story plots unlocked.
    fault(count_at+12+3*16+8,LETTUCE); // Fixed padding beyond three paid records.
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    add_plot(400);
    roundtrip("BBC9");
    CHECK(!city_slot_save(stale,path));
    unchanged(saved);
    city_free(stale);
    fault(shops-10*(WISH+1)+36,49); // Fourth City plot needs fifty meals.
    story_gardens();
    const int rest[] = {75,100,150,200,250,300,400,400,400};
    for (size_t i = 0; i < sizeof rest/sizeof *rest; ++i) add_plot(rest[i]);
    CHECK(day.city_plots == 6 && day_slots(&day,FARM) == 18 && !city_plot_price(city,&day));
    CHECK(!city_begin_build(city,&day,&town,garden_site(),0));
    CHECK(day_stock_limit(&day,FOOD_KELP) == 190);
    int last = job_slot(FARM,17);
    CHECK(last == 77 && day_start(&day,last,FOOD_KELP));
    CHECK(city_upgrade(city,&day,FARM) && day.kitchen.jobs[last].ticks == 540*SIM_HZ);
    Cell origin = day.extra_plots[14];
    CityId plot = city_at(city,origin);
    int index = town_at(&town,footprints,origin);
    Object o = garden_site();
    CHECK(plot && index > 0 && day_move(&day,&town,index,(Cell){o.x,o.y}));
    CHECK(city_sync_story(city,&town) && !city_at(city,origin) && city_at(city,day.extra_plots[14]) == plot);
    CHECK(day.kitchen.jobs[last].ticks == 540*SIM_HZ);
    roundtrip("BBC9");
    fault(3,'8');
    fault(count_at+8,0);
    fault(count_at+8,7);
    fault(count_at+12+5*16+8,KELP_SHAKE);
    fault(count_at+12+5*16+12,540*SIM_HZ+1);
    CityId shake = city_branch_buy(city,&town,SHAKE_BAR,2,(Cell){9,28},1);
    CHECK(shake && city_branch_buy(city,&town,GRILL,2,(Cell){4,26},0));
    CHECK(city_send_builder(city,shake));
    roundtrip("BBC9");
    day.saved_at = 1;
    day.saved_fast = true;
    day.kelp_harvests = 95;
    day.kitchen.stock[FOOD_KELP] = 190;
    city_houses_away(city,27*SIM_HZ,true);
    day_elapsed(&day,1+27*SIM_HZ);
    CHECK(!day.kitchen.jobs[last].ticks && !city_original_collect(city,&day,last));
    CHECK(day.kitchen.jobs[last].food == FOOD_KELP && day.kelp_harvests == 95);
    CHECK(branch_start(city,shake,1,KELP_SHAKE) && city_original_collect(city,&day,last));
    CHECK(day.kelp_harvests == 96 && day.kitchen.stock[FOOD_KELP] == 190);
    roundtrip("BBC9");
    teardown();
}

static void garden_permit(void)
{
    for (int y = 27; y < 32 && city_home_count(city) < 15; ++y)
        for (int x = 14; x < 34 && city_home_count(city) < 15; ++x) {
            if (!city_house_buy(city,&town,(Cell){x,y},1)) continue;
            city_houses_away(city,HOUSE_BUILD,false);
        }
    city_wishes_init(city);
    CHECK(city_occupied_homes(city) == 15);
    city->homes[0].wish.served = 100;
    city->homes[0].wish.offer = 101;
    CHECK(city_plot_limit(city,&day) == day_plot_limit(&day)+12);
}

static void finish_story_gardens(void)
{
    int paid = day.city_plots;
    day.wishes[DAVE].served += 150;
    day.growth_orders = 150;
    const int prices[] = {75,100,150,200,250,300,400};
    for (size_t i = 0; i < sizeof prices/sizeof *prices; ++i) {
        add_plot(prices[i]);
        CHECK(day.city_plots == paid);
    }
}

static Cell open_corner(void)
{
    CityQuote q;
    CHECK(city_quote(city,(Cell){-1,0},&q) && city_purchase(city,q));
    CHECK(city_quote(city,(Cell){-1,-1},&q) && city_purchase(city,q));
    Cell negative = {-1,-1};
    if (city_obstacle(city,negative)) {
        CHECK(city_clear(city,negative,0));
        day.outer_cleared = true;
    }
    return negative;
}

static void larger_garden(void)
{
    setup();
    garden_permit();
    // At only five Story plots the seventh paid City plot is physical
    // plot twelve. The Story image can hold it but not its paid entitlement.
    add_plot(25);
    add_plot(50);
    for (int i = 0; i < 6; ++i) add_plot(400);
    roundtrip("BBC9");
    fault(3,'G');
    add_plot(400);
    CHECK(day_slots(&day,FARM) == 12 && day.city_plots == 7 && !city_branch_count(city));
    CHECK(day_start(&day,job_slot(FARM,11),ONION));
    roundtrip("BBCG");
    fault(3,'F');
    fault(count_at+8,6);
    fault(count_at+8,13);
    fault(count_at+12+6*16+8,LETTUCE); // No job in an unplaced tail slot.
    fault(shops-15*(WISH+1)+36,99); // Both permit requirements survive load.
    for (int i = 8; i <= 12; ++i) {
        add_plot(400);
        CHECK(day.city_plots == i);
        roundtrip("BBCG");
    }
    CHECK(day_slots(&day,FARM) == 17 && !city_plot_price(city,&day));
    // Drop the seventeenth physical plot while retaining twelve City
    // purchases. Only four Story plots would remain, below the initial five.
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    memset(bad+count_at+12+4*16,0xff,8);
    reject(bad);

    // The remaining seven Story unlocks keep their original prices. They
    // never displace a crop at a physical plot already purchased.
    finish_story_gardens();
    CHECK(day_slots(&day,FARM) == 24 && day.city_plots == 12 && !city_plot_price(city,&day));
    CHECK(day.kitchen.jobs[job_slot(FARM,11)].food == ONION && day_stock_limit(&day,TOMATO) == 250);
    for (int i = 0; i < 24; ++i)
        if (i != 11) CHECK(day_start(&day,job_slot(FARM,i),i%2 ? FOOD_KELP : TOMATO));
    CHECK(city_upgrade(city,&day,FARM) && day_boost(&day,FARM,5));
    int kelp = job_slot(FARM,23);
    CHECK(kelp == 83 && day.kitchen.jobs[kelp].food == FOOD_KELP && day.kitchen.jobs[kelp].ticks == 540*SIM_HZ);
    roundtrip("BBCG");
    size_t last = count_at+12+11*16;
    fault(last+8,BURGER);
    fault(last+12,540*SIM_HZ+1);
    fault(count_at+8,11);
    fault(3,'H');
    // A second session cannot overwrite a garden-only collection.
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    int tomatoes = day.kitchen.stock[TOMATO];
    day.saved_at = 1;
    day.saved_fast = true;
    day_elapsed(&day,1+14*SIM_HZ);
    CHECK(!day.kitchen.jobs[kelp].ticks && city_original_collect(city,&day,job_slot(FARM,22)));
    CHECK(day.kitchen.stock[TOMATO] == tomatoes+2);
    roundtrip("BBCG");
    CHECK(!city_slot_save(stale,path) && city_slot_conflict(stale));
    unchanged(saved);
    city_free(stale);

    // The last physical plot can use the sentinel coordinates on a real
    // signed parcel. Its address, job and paid count stay fixed.
    Cell negative = open_corner(), origin = day.extra_plots[20];
    CityId id = city_at(city,origin);
    int index = town_at(&town,footprints,origin);
    CHECK(id && city_check_story(city,&town,(Object){GARDEN,-1,-1},index,0) == PLACE_OK);
    CHECK(day_move(&day,&town,index,negative) && city_sync_story(city,&town));
    CHECK(day.seam_plots.words[0] == (UINT64_C(1)<<20) && city_at(city,negative) == id);
    roundtrip("BBCG");
    fault(count_at-16,0);
    CHECK(city_at(city,negative) == id && day_slots(&day,FARM) == 24);
    CHECK(day.kitchen.jobs[kelp].food == FOOD_KELP && !day.kitchen.jobs[kelp].ticks);
    CHECK(city_original_collect(city,&day,kelp) && !city_original_collect(city,&day,kelp));
    roundtrip("BBCG");
    teardown();
}

static void add_tree(int kind)
{
    Object tree = garden_site();
    tree.kind = kind;
    int count = day_trees(&day,-1);
    CHECK(city_begin_build(city,&day,&town,tree,0) && city_sync_story(city,&town));
    CHECK(day_tree_at(&day,(Cell){tree.x,tree.y}) == count);
}

static void larger_orchard(void)
{
    setup();
    garden_permit();
    for (int i = 0; i < 6; ++i) add_tree(ORANGE_TREE);
    CHECK(orchard_step(&day,1200*SIM_HZ));
    CHECK(city_slot_save(city,path));
    size = read_file(saved);
    CHECK(saved[3] < 'H' && !city_orchard(&day));
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
    // A harvest alone must invalidate a second session even before BBCH.
    CHECK(day_trees(&day,ORANGE_TREE) == 6 && !day.city_plots && !city_branch_count(city));
    City *earlier = NULL;
    FirstDay ripe;
    CHECK(city_slot_load(&earlier,path,0) && city_attach(earlier,&ripe));
    CHECK(city_harvest_tree(city,&day,5) && city_slot_save(city,path));
    size = read_file(saved);
    CHECK(!city_slot_save(earlier,path) && city_slot_conflict(earlier));
    unchanged(saved);
    city_free(earlier);

    add_tree(ORANGE_TREE);
    // At only seven total trees this already needs BBCH, without any
    // second shops, City garden plots or outer land.
    CHECK(city_orchard(&day) && !day_save(&day,path));
    roundtrip("BBCH");
    FirstDay old;
    CHECK(!day_decode(&old,saved+HEADER,count_at-HEADER-24));
    fault(3,'G');
    fault(3,'I');
    fault(count_at+12,6);
    fault(count_at+12,8);
    fault(count_at+12,49);
    fault(shops-15*(WISH+1)+36,99);
    FirstDay other = day;
    other.trees[6].kind = APPLE_TREE;
    reject_story(&other); // No orchard expansion remains to justify the header.
    // A same-session replacement must not repurpose the seventh tree ID.
    day.trees[6].kind = APPLE_TREE;
    CHECK(day_valid(&day) && !city_slot_save(city,path) && city_slot_conflict(city));
    unchanged(saved);
    day.trees[6].kind = ORANGE_TREE;
    City *stale = NULL;
    orchard_step(&day,1200*SIM_HZ);
    roundtrip("BBCH");
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    CHECK(city_harvest_tree(city,&day,6) && !city_harvest_tree(city,&day,6));
    roundtrip("BBCH");
    CHECK(!city_slot_save(stale,path) && city_slot_conflict(stale));
    unchanged(saved);
    city_free(stale);

    for (int i = 7; i < 12; ++i) add_tree(ORANGE_TREE);
    for (int i = 0; i < 12; ++i) add_tree(APPLE_TREE);
    roundtrip("BBCH");
    add_tree(LEMON_TREE);
    roundtrip("BBCH");
    size_t tail = count_at+16;
    fault(tail,APPLE_TREE); // Thirteenth of one kind.
    fault(tail,0);
    fault(tail+4,UINT32_MAX);
    fault(tail+12,21600*SIM_HZ+1);
    fault(tail+16,1);
    for (int i = 1; i < 12; ++i) add_tree(LEMON_TREE);
    for (int i = 0; i < 12; ++i) add_tree(LIME_TREE);
    CHECK(day_trees(&day,-1) == 48);
    roundtrip("BBCH");
    fault(tail+23*20+16,7);
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    memcpy(bad+tail+23*20+4,bad+tail+4,8); // Overlapping tree origins.
    reject(bad);
    // BBCH counts exactly the paid garden records, including below seven.
    add_plot(25);
    add_plot(50);
    for (int i = 0; i < 12; ++i) {
        add_plot(400);
        roundtrip("BBCH");
    }

    Cell negative = open_corner();
    FruitTree last = day.trees[47];
    Cell from = {last.x,last.y};
    CityId id = city_at(city,from);
    int index = town_at(&town,footprints,from);
    CHECK(id && city_check_story(city,&town,(Object){LIME_TREE,-1,-1},index,0) == PLACE_OK);
    CHECK(day_move(&day,&town,index,negative) && city_sync_story(city,&town));
    roundtrip("BBCH");
    CHECK(city_at(city,negative) == id && day_tree_at(&day,negative) == 47);
    CHECK(last.ticks == day.trees[47].ticks && last.yield == day.trees[47].yield);
    day.saved_at = 1;
    day.saved_fast = true;
    day_elapsed(&day,1+1800*SIM_HZ);
    CHECK(!day.trees[47].ticks && !day.kitchen.stock[FOOD_LIME]);
    day.kitchen.stock[FOOD_LIME] = 73-last.yield;
    CHECK(!city_harvest_tree(city,&day,47));
    roundtrip("BBCH");
    FirstDay direct = day;
    CHECK(day_sell(&day,FOOD_LIME,1) && city_harvest_tree(city,&day,47));
    CHECK(day_sell(&direct,FOOD_LIME,1) && day_harvest_tree(&direct,47));
    CHECK(day.kitchen.stock[FOOD_LIME] == 72 && !city_harvest_tree(city,&day,47));
    roundtrip("BBCH");
    CHECK(day.tree_seed == direct.tree_seed && day.trees[47].yield == direct.trees[47].yield);
    teardown();
}

static void clear_parcel(int x, int y)
{
    CityQuote q;
    CHECK(city_quote(city,(Cell){x,y},&q) && city_purchase(city,q));
    for (int i = 0; i < CITY_CELLS; ++i) {
        Cell c = {x*DAY_EDGE+i%DAY_EDGE,y*DAY_EDGE+i/DAY_EDGE};
        if (!city_obstacle(city,c)) continue;
        CHECK(city_clear(city,c,0));
        day.outer_cleared = true;
    }
}

static void more_homes(size_t homes, int meals, bool leave_site)
{
    // The parcel for 115 homes borders the one for 105. A new town needs both.
    for (int column = 0; column < 2 && homes >= (size_t)(105+10*column); ++column)
        if (!city_owned(city,(Cell){column*DAY_EDGE,-1})) clear_parcel(column,-1);
    for (int y = -DAY_EDGE; y < TOWN_SIZE && city_home_count(city) < homes; ++y)
        for (int x = 0; x < TOWN_SIZE && city_home_count(city) < homes; ++x) {
            if (!city_house_buy(city,&town,(Cell){x,y},1)) continue;
            if (!leave_site || city_home_count(city) < homes) city_houses_away(city,HOUSE_BUILD,false);
        }
    city_wishes_init(city);
    CHECK(city_home_count(city) == homes && city_occupied_homes(city) == homes-leave_site);
    city->homes[0].wish.served = meals;
    city->homes[0].wish.offer = meals+1;
    CHECK(city_served(city) == (uint64_t)meals);
}

static void reject_shortfall(size_t homes, int meals, const uint8_t site[HOME])
{
    size_t wishes = shops-homes*(WISH+1);
    fault(wishes+36,meals-1);
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    memcpy(bad+wishes-HOME,site,HOME);
    memset(bad+wishes+(homes-1)*WISH,0,WISH);
    reject(bad);
}

// Each species can require BBCM before the first continuation record.
// Complete the last home and deliver the last meal at each threshold.
static void orchard_gates(int kind)
{
    setup();
    more_homes(15,100,false);
    city_street_step(city,HOUSE_DOOR+1,false);
    for (int i = 0; i < 12; ++i) add_tree(kind);
    for (int step = 2; step <= 3; ++step) {
        const char *before = step == 2 ? "BBCH" : "BBCM";
        int meals = 100*step, previous = 6*step;
        size_t homes = 5+10*step;
        more_homes(homes,meals-1,true);
        Object tree = garden_site();
        tree.kind = kind;
        ++city->homes[0].wish.served;
        CHECK(city_tree_limit(city,&day,kind) == previous && !city_begin_build(city,&day,&town,tree,0));
        --city->homes[0].wish.served;
        roundtrip(before);
        uint8_t site[HOME];
        memcpy(site,saved+shops-homes*(WISH+1)-HOME,HOME);
        city_houses_away(city,HOUSE_BUILD,false);
        city_wishes_init(city);
        CHECK(city_occupied_homes(city) == homes && !city_begin_build(city,&day,&town,tree,0));
        const CityHome *h = city_home(city,0);
        ++day.kitchen.stock[h->wish.food];
        CHECK(city_deliver(city,h->fish,h->wish.offer,h->wish.food,NULL));
        CHECK(city_served(city) == (uint64_t)meals && city_tree_limit(city,&day,kind) == previous+6);
        roundtrip(before);
        size_t old_size = size;
        City *stale = NULL;
        FirstDay old;
        uint64_t revision;
        CHECK(city_slot_inspect(&old,path,&revision) == STORY_SAVED && revision);
        CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
        add_tree(kind);
        SaveLock lock;
        CHECK(save_lock(&lock,path) == SAVE_LOCKED);
        CHECK(!city_slot_update(city,path) && city_slot_busy(city) && !city_slot_conflict(city));
        save_unlock(&lock);
        unchanged(saved);
        roundtrip("BBCM");
        CHECK(size == old_size+(step == 2 ? 8 : 0)); // High mask word and zero paid-pot count.
        CHECK(!day.city_plots && !city_branch_count(city) && !get32(saved+layout_at+16));
        CHECK(!city_slot_delete(path,revision) && !city_slot_update(stale,path) && city_slot_conflict(stale));
        city_free(stale);
        unchanged(saved);
        reject_shortfall(homes,meals,site);
        fault(count_at+12,previous);
        fault(count_at+12,previous+2);
        if (step == 2) {
            CHECK(!day_decode(&old,saved+HEADER,layout_at-HEADER));
            fault(3,'N');
            fault(layout_at+16,1);
            fault(count_at+12,0);
            // Thirteen total, but only twelve of the original kind: use BBCH.
            FirstDay other = day;
            other.trees[12].kind = kind == LIME_TREE ? APPLE_TREE : LIME_TREE;
            other.trees[12].ticks = 1;
            reject_story(&other);
        }
        for (int i = 1; i < 6; ++i) add_tree(kind);
        tree = garden_site();
        tree.kind = kind;
        CHECK(day_trees(&day,-1) == previous+6 && !city_begin_build(city,&day,&town,tree,0));
        roundtrip("BBCM");
        city_wishes_step(city,city->homes[0].wish.wait,false);
    }
    if (kind == ORANGE_TREE) {
        add_plot(25);
        add_plot(50);
        for (int i = 0; i < 12; ++i) add_plot(400);
        roundtrip("BBCM");
    }
    teardown();
}

// Keep an actual construction record to distinguish paid sites from occupied
// homes on disk. Neither gate needs the corresponding numbered shop.
static void garden_gate(size_t homes, int meals, int allowance)
{
    more_homes(homes,meals,true);
    const char *before = day.city_plots == 12 ? "BBCG" : "BBCL";
    CHECK(!city_plot_price(city,&day) && !city_begin_build(city,&day,&town,garden_site(),0));
    roundtrip(before);
    uint8_t site[HOME];
    memcpy(site,saved+shops-homes*(WISH+1)-HOME,HOME);
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    --city->homes[0].wish.served;
    CHECK(city_occupied_homes(city) == homes && !city_plot_price(city,&day));
    ++city->homes[0].wish.served;
    CHECK(city_plot_limit(city,&day) == 5+allowance);
    roundtrip(before); // Eligibility alone leaves the file unchanged in format.
    City *stale = NULL;
    FirstDay old;
    uint64_t revision;
    CHECK(city_slot_inspect(&old,path,&revision) == STORY_SAVED && revision);
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    size_t previous = size;
    add_plot(400);
    roundtrip("BBCL");
    // BBCG also gains the high word and empty orchard and pot counts.
    CHECK(size == previous+16+(before[3] == 'G' ? 12 : 0));
    CHECK(!city_slot_delete(path,revision) && !city_slot_update(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    unchanged(saved);
    reject_shortfall(homes,meals,site);
    fault(count_at+12+16*(day.city_plots-1)+8,TOMATO); // Seven unplaced records.
    fault(layout_at+16,1); // No signed land.
    while (day.city_plots < allowance) add_plot(400);
    CHECK(day_slots(&day,FARM) == 5+allowance && !city_plot_price(city,&day));
    roundtrip("BBCL");
}

static void signed_garden(void)
{
    setup();
    garden_permit();
    add_plot(25);
    add_plot(50);
    for (int i = 0; i < 12; ++i) add_plot(400);
    CHECK(day_start(&day,job_slot(FARM,16),ONION));
    garden_gate(25,200,24);
    CHECK(day_start(&day,job_slot(FARM,24),POTATO));
    garden_gate(35,300,36);
    // These seven Story purchases fill physical plots 42–48 in order.
    CHECK(day_slots(&day,FARM) == 41 && !city_branch_count(city));
    finish_story_gardens();
    CHECK(day_slots(&day,FARM) == 48 && !city_plot_price(city,&day));
    CHECK(day.kitchen.jobs[job_slot(FARM,16)].food == ONION &&
          day.kitchen.jobs[job_slot(FARM,24)].food == POTATO);
    CHECK(day_start(&day,job_slot(FARM,47),FOOD_KELP));
    Cell negative = open_corner();
    const int bits[] = {31,32,44};
    for (size_t j = 0; j < sizeof bits/sizeof *bits; ++j) {
        int i = bits[j];
        Cell from = day.extra_plots[i];
        CityId id = city_at(city,from);
        int index = town_at(&town,footprints,from);
        CHECK(id && city_check_story(city,&town,(Object){GARDEN,-1,-1},index,0) == PLACE_OK);
        CHECK(day_move(&day,&town,index,negative) && city_sync_story(city,&town));
        roundtrip("BBCL");
        CHECK(day.seam_plots.words[0] == (UINT64_C(1)<<i) && city_at(city,negative) == id && !city_at(city,from));
        if (i == 44) break;
        CHECK(day_move(&day,&town,index,from) && city_sync_story(city,&town) && !day.seam_plots.words[0]);
    }
    CHECK(day_slots(&day,FARM) == 48 && day.kitchen.jobs[job_slot(FARM,47)].ticks == 600*SIM_HZ);
    size_t first = count_at+12, last = first+35*16;
    fault(3,'M');
    fault(count_at+8,37);
    fault(count_at+8,UINT32_MAX);
    fault(layout_at+16,0);
    fault(layout_at+16,(1u<<12)|(1u<<13)); // Beyond plot 48.
    fault(layout_at+16,(1u<<12)|(1u<<31));
    fault(layout_at+8,1u<<31); // A second mask bit over an ordinary origin.
    fault(last,0);
    fault(last+8,CUP_CORAL);
    fault(last+12,600*SIM_HZ+1);
    fault(last+12,UINT32_MAX);
    reject_file(saved,layout_at+19); // Partial high word.
    reject_file(saved,last+15);
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    bad[size-1] ^= 1;
    reject_file(bad,size);
    bad[size-1] ^= 1;
    bad[size] = 0;
    reject_file(bad,size+1);
    memcpy(bad+first+12*16,bad+first,8); // Plot 25 overlaps plot 13.
    reject(bad);
    CHECK(!day_save(&day,path) && !day_load(&(FirstDay){0},path));
    unchanged(saved);
    teardown();
}

// Change only the magic and one plot word when crossing BBCK/BBCL or BBCS/BBCT.
// A correctly sized, checksummed file still needs the right version.
static void wrong_garden_version(void)
{
    uint8_t bad[LIMIT];
    size_t high = layout_at+(saved[3] >= 'S' ? 20 : 16);
    memcpy(bad,saved,high);
    if (saved[3] == 'K' || saved[3] == 'S') {
        ++bad[3];
        memset(bad+high,0,4);
        memcpy(bad+high+4,saved+high,size-high);
        reject_bytes(bad,size+4);
    } else {
        --bad[3];
        memcpy(bad+high,saved+high+4,size-high-4);
        reject_bytes(bad,size-4);
    }
}

static void plant_pot(int ordinal)
{
    Object pot = garden_site();
    pot.kind = FLOWER_POT;
    CHECK(day_slots(&day,POTS) == ordinal);
    CHECK(city_begin_build(city,&day,&town,pot,ordinal%2) && city_sync_story(city,&town));
    CHECK(day_start(&day,job_slot(POTS,ordinal),ordinal%2 ? CUP_CORAL : SEA_FLOWER));
}

static CityId mixed_garden(bool fast)
{
    setup();
    story_gardens();
    more_homes(35,300,false);
    while (day_slots(&day,FARM) < 24) add_plot(city_plot_price(city,&day));
    roundtrip("BBCG");
    for (int i = 0; i < 7; ++i) add_tree(ORANGE_TREE);
    roundtrip("BBCH");
    CHECK(day_build(&day,&town,(Object){FLOWER_SHOP,5,22}) && city_sync_story(city,&town));
    for (int i = 0; i < POT_COUNT+CITY_POT_STEP; ++i) plant_pot(i);
    roundtrip("BBCI");
    CHECK(city_branch_buy(city,&town,SHAKE_BAR,2,(Cell){9,28},1));
    CHECK(city_branch_buy(city,&town,SHAKE_BAR,3,(Cell){4,26},0));
    city_houses_away(city,SECOND_SHAKE_BUILD,false);
    roundtrip("BBCJ");
    CityId bar = city_branch_buy(city,&town,SHAKE_BAR,4,(Cell){4,30},0);
    CHECK(bar);
    city_houses_away(city,SECOND_SHAKE_BUILD,false);
    CHECK(branch_start(city,bar,1,KELP_SHAKE));
    for (int i = 0; i < 24; ++i) CHECK(day_start(&day,job_slot(FARM,i),FOOD_KELP));
    roundtrip("BBCK");
    wrong_garden_version();
    size_t previous = size;
    for (int i = 24; i < 48; ++i) {
        add_plot(400);
        CHECK(day_start(&day,job_slot(FARM,i),FOOD_KELP));
        if (i == 24) {
            roundtrip("BBCL");
            CHECK(size == previous+20 && !get32(saved+layout_at+16));
            wrong_garden_version();
        }
    }
    CHECK(city_upgrade(city,&day,FARM) && day_boost(&day,FARM,5));
    day.saved_at = 1;
    day.saved_fast = fast;
    roundtrip("BBCL");
    CHECK(day.city_plots == 36 && city_stock_limit(city,&day,FOOD_KELP) == 490);
    CHECK(city_numbered(city,SHAKE_BAR,4)->id == bar && city_location(city,bar)->jobs[1].food == KELP_SHAKE);
    return bar;
}

// BBCL and BBCM already carry both plot words. The only new bytes in
// BBCN are the purchased pots, even when plot 48 occupies (-1,-1).
static void migrate_pots(const char *before, CityId bar, Cell corner)
{
    Cell adjacent = {-1,0};
    int plot = town_at(&town,footprints,day.extra_plots[44]);
    if (city_obstacle(city,adjacent)) {
        CHECK(city_clear(city,adjacent,0));
        day.outer_cleared = true;
    }
    CHECK(day_move(&day,&town,plot,corner) && city_sync_story(city,&town));
    roundtrip(before);
    fault(3,'N'); // Six paid records cannot require BBCN.
    size_t previous = size;
    Job garden = day.kitchen.jobs[113], pot = day.kitchen.jobs[89];
    Job shake = city_location(city,bar)->jobs[1];
    int trees = day_trees(&day,-1);
    plant_pot(12);
    roundtrip("BBCN");
    CHECK(size == previous+20 && day.seam_plots.words[0] == (UINT64_C(1)<<44));
    fault(3,before[3]);
    fault(layout_at+16,0);
    for (int i = 13; i < 24; ++i) plant_pot(i);
    int index = day_lot_index(&day,pot_lot(23));
    CHECK(day_move_facing(&day,&town,index,adjacent,1) && city_sync_story(city,&town));
    roundtrip("BBCN");
    CHECK(size == previous+12*20 && day_pot_at(&day,adjacent) == 23 && !plot_mask_any(day.pot_seams));
    CHECK(day.seam_plots.words[0] == (UINT64_C(1)<<44) && late_pots(day.pot_flips) == 0xaaa);
    CHECK(day_trees(&day,-1) == trees && day_slots(&day,FARM) == 48 && day_slots(&day,POTS) == 24);
    CHECK(!memcmp(&garden,&day.kitchen.jobs[113],sizeof garden) &&
          !memcmp(&pot,&day.kitchen.jobs[89],sizeof pot) &&
          !memcmp(&shake,&city_location(city,bar)->jobs[1],sizeof shake));
    CHECK(day.kitchen.jobs[114].ticks == 300*SIM_HZ && day.kitchen.jobs[125].ticks == 900*SIM_HZ);

    // The new pots change the plot's Town index and may use its old site.
    plot = town_at(&town,footprints,corner);
    Object site = garden_site();
    CHECK(day_move(&day,&town,plot,(Cell){site.x,site.y}) && city_sync_story(city,&town));
    CHECK(day_move_facing(&day,&town,index,corner,1) && city_sync_story(city,&town));
    roundtrip("BBCN");
    CHECK(!day.seam_plots.words[0] && !day_seam_word(&day) && late_pots(day.pot_seams) == (1u<<11));
    CHECK(day_pot_at(&day,corner) == 23 && city_at(city,corner) == 256+74);
    fault(layout_at+16,1u<<12);
}

static void garden_and_pots(bool fast)
{
    CityId bar = mixed_garden(fast);
    fault(count_at+12+12*16+8,SEA_FLOWER);
    fault(count_at+12+35*16+12,540*SIM_HZ+1);
    fault(count_at+12+36*16+4+4+12,FOOD_KELP); // First paid pot after the orchard count.
    int rate = fast ? 20 : 1, elapsed = 270*SIM_HZ/rate-1;
    city_houses_away(city,elapsed,fast);
    day_elapsed(&day,1+elapsed);
    roundtrip("BBCL");
    day_elapsed(&day,1+elapsed); // A second resume at the same instant costs no ticks.
    for (int i = 0; i < day.city_plots; ++i) {
        int slot = job_slot(FARM,PLOT_COUNT+i);
        CityRecord order;
        CHECK(slot == (i < 12 ? 72+i : 90+i-12));
        CHECK(city_get(city,1280+slot,&order) && order.type == CITY_ORDER && !order.order.slot);
        CHECK(order.order.kitchen == city_at(city,day.extra_plots[STORY_EXTRA_PLOTS+i]));
        CHECK(order.order.job.food == FOOD_KELP && order.order.job.ticks == 2*rate);
    }
    CHECK(day.boost[FARM] == 300*SIM_HZ-elapsed && !city_location(city,bar)->jobs[1].ticks);
    day_elapsed(&day,2+elapsed);
    roundtrip("BBCL");
    for (int i = 0; i < CITY_POT_STEP; ++i) {
        int slot = job_slot(POTS,POT_COUNT+i);
        CHECK(slot == 84+i && day.kitchen.jobs[slot].food == (i%2 ? CUP_CORAL : SEA_FLOWER));
        CHECK(day.kitchen.jobs[slot].ticks == (i%2 ? 630 : 30)*SIM_HZ);
    }
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    int last = job_slot(FARM,47), stock = day.kitchen.stock[FOOD_KELP];
    CHECK(city_original_collect(city,&day,last) && day.kitchen.stock[FOOD_KELP] == stock+2);
    roundtrip("BBCL");
    CHECK(!city_original_collect(city,&day,last) && !city_slot_update(stale,path) && city_slot_conflict(stale));
    unchanged(saved);
    city_free(stale);
    if (!fast) {
        CHECK(day_start(&day,last,FOOD_KELP));
        migrate_pots("BBCL",bar,open_corner());
    }
    teardown();
}

static void full_orchard(void)
{
    CityId bar = mixed_garden(true);
    CHECK(day_credit(&day,(Payout){.coins=200000}));
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind)
        while (day_trees(&day,kind) < 12) add_tree(kind);
    // Keep a live job on plot 48 at the signed sentinel during migration.
    Cell negative = open_corner();
    int plot = town_at(&town,footprints,day.extra_plots[44]);
    CHECK(day_move(&day,&town,plot,negative) && city_sync_story(city,&town));
    roundtrip("BBCL");
    CHECK(day_trees(&day,-1) == 48 && day.seam_plots.words[0] == (UINT64_C(1)<<44));
    size_t previous = size, count = count_at+12+36*16, tail = count+4;
    fault(3,'M'); // All four species still fit the old allowance.
    fault(tail,LIME_TREE); // A thirteenth lime in BBCL, with a legal timer.
    for (int n = 13; n <= 24; ++n) {
        for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind) {
            add_tree(kind);
            int trees = day_trees(&day,-1);
            if (trees != 49 && trees != 72 && trees != 73 && trees != 96) continue;
            roundtrip("BBCM");
            CHECK(size == previous+20*(trees-48) && get32(saved+count) == (uint32_t)trees);
            CHECK(day.seam_plots.words[0] == (UINT64_C(1)<<44) && get32(saved+layout_at+16) == (1u<<12));
            CHECK(day.kitchen.jobs[job_slot(FARM,47)].ticks == 540*SIM_HZ);
            CHECK(day.kitchen.jobs[job_slot(POTS,11)].ticks == 900*SIM_HZ);
            CHECK(city_location(city,bar)->jobs[1].ticks == 180*SIM_HZ);
        }
    }
    CHECK(day_trees(&day,-1) == 96 && city_stock_limit(city,&day,FOOD_LIME) == 144);
    for (int i = 0; i < TREE_TYPES; ++i) CHECK(day_trees(&day,APPLE_TREE+i) == 24);
    size_t last = tail+71*20;
    fault(3,'L');
    fault(count,95);
    fault(count,97);
    fault(count,UINT32_MAX);
    fault(tail+24*20,LIME_TREE); // Twenty-fifth lime, still 96 trees total.
    fault(last,0);
    fault(last+4,INT32_MAX);
    fault(last+12,36000*SIM_HZ+1);
    fault(last+16,7);
    fault(layout_at+16,0);
    fault(last+20,7); // Paid pots immediately follow tree 96.
    reject_file(saved,last+19);
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    memcpy(bad+last+4,bad+HEADER+4283+4,8); // Overlap an embedded tree.
    reject(bad);

    // Move the final tree onto (-1,-1). Its kind carries presence, so both
    // plot-mask words must now be clear. A move alone invalidates old sessions.
    Object site = garden_site();
    CHECK(day_move(&day,&town,plot,(Cell){site.x,site.y}) && city_sync_story(city,&town));
    roundtrip("BBCM");
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    FruitTree t = day.trees[95];
    Cell from = {t.x,t.y};
    int index = town_at(&town,footprints,from);
    CityId id = city_at(city,from);
    CHECK(id == 768+95 && city_check_story(city,&town,(Object){LIME_TREE,-1,-1},index,0) == PLACE_OK);
    CHECK(day_move(&day,&town,index,negative) && city_sync_story(city,&town));
    roundtrip("BBCM");
    CHECK(!day.seam_plots.words[0] && city_at(city,negative) == id && day_tree_at(&day,negative) == 95);
    CHECK(!city_at(city,from) && day.trees[95].ticks == t.ticks && day.trees[95].yield == t.yield);
    CHECK(!city_slot_update(stale,path) && city_slot_conflict(stale));
    unchanged(saved);
    fault(layout_at+16,1u<<12);

    int elapsed = t.ticks/20-1;
    city_houses_away(city,elapsed,true);
    day_elapsed(&day,day.saved_at+elapsed);
    roundtrip("BBCM");
    CHECK(day.trees[95].ticks == 20 && !city_harvest_tree(city,&day,95));
    day_elapsed(&day,day.saved_at+1);
    day.kitchen.stock[FOOD_LIME] = 145-t.yield;
    CHECK(!day.trees[95].ticks && !city_harvest_tree(city,&day,95));
    CHECK(day_sell(&day,FOOD_LIME,1));
    roundtrip("BBCM");
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    CHECK(city_harvest_tree(city,&day,95) && day.kitchen.stock[FOOD_LIME] == 144);
    roundtrip("BBCM");
    CHECK(day.trees[95].ticks == t.ticks && !city_harvest_tree(city,&day,95));
    CHECK(!city_slot_update(stale,path) && city_slot_conflict(stale));
    unchanged(saved);
    city_free(stale);
    CHECK(day_move(&day,&town,index,from) && city_sync_story(city,&town));
    migrate_pots("BBCM",bar,negative);
    teardown();
}

typedef struct {
    size_t homes;
    int meals;
    int plots, per_kind; // Previous limits: paid plots, trees per kind and total pots.
    int first_job, extra_bytes;
    const char *before, *after;
} SupplierGate;

// Each purchase alone changes the version. Keep the last house as a paid
// site so the reader must count actual occupants.
static void supplier_gate(int kind, SupplierGate gate)
{
    int meals = gate.meals, plots = gate.plots, per_kind = gate.per_kind;
    size_t homes = gate.homes;
    const char *before = gate.before ? gate.before :
                         kind == GARDEN ? "BBCL" : kind == FLOWER_POT ? "BBCN" : "BBCM";
    const char *after = gate.after;
    setup();
    if (meals >= 700) CHECK(day_credit(&day,(Payout){.coins=165000}));
    more_homes(homes,meals,true);
    if (kind == GARDEN) {
        add_plot(25);
        add_plot(50);
        for (int i = 0; i < plots; ++i) add_plot(400);
    } else if (kind == FLOWER_POT) {
        CHECK(day_build(&day,&town,(Object){FLOWER_SHOP,5,22}) && city_sync_story(city,&town));
        for (int i = 0; i < per_kind; ++i) plant_pot(i);
    } else {
        for (int i = 0; i < per_kind; ++i) add_tree(kind);
    }
    city_houses_replan(city);
    Object next = garden_site();
    next.kind = kind;
    CHECK(city_occupied_homes(city) == homes-1 && city_served(city) == (uint64_t)meals &&
          !city_begin_build(city,&day,&town,next,0));
    roundtrip(before);
    uint8_t site[HOME];
    memcpy(site,saved+shops-homes*(WISH+1)-HOME,HOME);
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    --city->homes[0].wish.served;
    CHECK(city_occupied_homes(city) == homes && city_served(city) == (uint64_t)meals-1 &&
          !city_begin_build(city,&day,&town,next,0));
    ++city->homes[0].wish.served;
    roundtrip(before); // Eligibility alone must not change the version.
    if (meals >= 600) fault(3,after[3]);
    size_t previous = size;
    FirstDay old = day;
    CHECK(city_begin_build(city,&day,&town,next,0) && city_sync_story(city,&town));
    city_houses_replan(city);
    if (orchard_kind(kind)) {
        const int prices[] = {1100,600,2500,3600}, seconds[] = {10800,1200,21600,36000};
        CHECK(day.kitchen.coins == old.kitchen.coins-prices[kind-APPLE_TREE] &&
              day.trees[per_kind].ticks == seconds[kind-APPLE_TREE]*SIM_HZ);
    } else {
        CHECK(day.kitchen.coins == old.kitchen.coins-400);
        roundtrip(after); // The purchase alone must suffice, even when idle.
    }
    int crop = job_slot(FARM,5+plots), pot = gate.first_job+12;
    if (kind == GARDEN) CHECK(day_start(&day,crop,ONION));
    if (kind == FLOWER_POT) CHECK(day_start(&day,pot,SEA_FLOWER));
    roundtrip(after);
    CHECK(!city_branch_count(city) && size == previous+gate.extra_bytes+(kind == GARDEN ? 16 : 20));
    reject_shortfall(homes,meals,site);
    if (meals >= 600) {
        fault(3,before[3]);
        fault(3,after[3]-1); // The intervening shop version keeps the previous grower limits.
        // Even a writer with the current revision cannot drop the purchase.
        day = old;
        CHECK(day_town(&day,&town) && city_sync_story(city,&town));
        CHECK(!city_slot_update(city,path) && city_slot_conflict(city));
        unchanged(saved);
        CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
    }
    // Keep the checksum valid when removing even an all-zero field.
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    if (meals >= 500) {
        size_t word = layout_at+(meals >= 1000 ? 28 : meals >= 800 ? 24 : 20), retry = size-4-FESTIVAL_HEADER-4;
        fault(word,1); // No plot on the seam.
        fault(retry,1); // No counter portions.
        fault(retry+4,1); // No active festival.
        memcpy(bad+retry,saved+retry+4,FESTIVAL_HEADER);
        reject_bytes(bad,size-4); // The zero retry word cannot be omitted.
        if (meals == 500) {
            bad[3] = before[3];
            memcpy(bad+word,saved+word+4,retry-word-4);
            memcpy(bad+retry-4,saved+retry+4,FESTIVAL_HEADER);
            reject_bytes(bad,size-8);
        } else {
            reject_bytes(bad,size-FESTIVAL_HEADER);
            memcpy(bad+word,saved+word+4,size-word-4);
            reject_bytes(bad,size-4); // The last plot word is mandatory even when zero.
            if (meals == 800 || meals == 1000) {
                bad[3] = after[3]-1;
                reject_bytes(bad,size-4); // The prior shop version cannot represent the purchase.
            }
        }
    } else {
        fault(3,'P');
        bad[3] = before[3];
        reject_bytes(bad,size-FESTIVAL_HEADER);
    }
    if (kind == GARDEN) {
        // With only five Story plots, the last seven saved records must be empty.
        CHECK(day.city_plots == plots+1 && day_slots(&day,FARM) == plots+6 && day_plot_limit(&day) == 5);
        fault(count_at+12+plots*16+8,ONION);
        finish_story_gardens();
        CHECK(day_slots(&day,FARM) == plots+13 && day_start(&day,gate.first_job,FOOD_KELP));
        roundtrip(after);
        CHECK(day.city_plots == plots+1 && day.kitchen.jobs[crop].food == ONION);
        if (meals == 500 || meals == 800 || meals >= 1000) {
            // Without any branches, buy the first plot in a new word or the last plot of all on the seam.
            Cell corner = open_corner();
            int bit = meals == 500 ? 64 : meals == 800 ? 96 : meals == 1000 ? 128 : 140;
            while (day.city_plots < bit-STORY_EXTRA_PLOTS) add_plot(400);
            CHECK(city_begin_build(city,&day,&town,(Object){GARDEN,-1,-1},0) && city_sync_story(city,&town));
            roundtrip(after);
            CHECK(day.city_plots == bit-STORY_EXTRA_PLOTS+1 && plot_mask_has(day.seam_plots,bit) &&
                  city_at(city,corner) == 512u+bit && day_slots(&day,FARM) == bit+START_PLOTS+1);
            fault(layout_at+12+4*(bit/32),3u<<(bit%32)); // Next plot hasn't been bought yet.
            if (meals == 1100) CHECK(day.city_plots == CITY_PLOTS && !city_plot_price(city,&day));
        }
    } else if (kind == FLOWER_POT) {
        CHECK(day_slots(&day,POTS) == per_kind+1 && day.kitchen.jobs[pot].food == SEA_FLOWER);
    } else {
        CHECK(day_trees(&day,kind) == per_kind+1 && day_trees(&day,-1) == per_kind+1);
        FirstDay other = day;
        other.trees[0].kind = kind == LIME_TREE ? APPLE_TREE : LIME_TREE;
        other.trees[0].ticks = 1;
        reject_story(&other); // Splitting the same total across two kinds still fits the prior version.
    }
    teardown();
}

static void move_supplier(Cell from, Cell to, CityId id, const char *magic)
{
    int index = town_at(&town,footprints,from);
    CHECK(city_at(city,from) == id && day_move(&day,&town,index,to) && city_sync_story(city,&town));
    roundtrip(magic);
    CHECK(!city_at(city,from) && city_at(city,to) == id);
}

// Start with a signed BBCQ at all three former limits. Preserve a sixth
// construction site, a live retry and the active festival across the upgrade.
static void migrate_suppliers(Cell corner)
{
    CHECK(day_credit(&day,(Payout){.coins=100000}));
    more_homes(55,500,false);
    CHECK(day_build(&day,&town,(Object){SIGN,-1,-1}) && day_store_decor(&day,&town,SIGN_LOT) &&
          city_sync_story(city,&town));
    CHECK(day_start(&day,137,TOMATO) && day_start(&day,143,CUP_CORAL) && day_boost(&day,FARM,5));
    city_houses_away(city,1,true);
    day_elapsed(&day,day.saved_at+1);
    move_supplier(day.extra_plots[56],corner,512+56,"BBCQ");
    Festival offer;
    CHECK(festival_preview(city,&offer) && festival_accept(city,&offer));
    day.kitchen.stock[SALAD] = 21;
    CHECK(counter_change(city,COUNTER_GRILL,SALAD,1) && !counter_step(city));
    roundtrip("BBCR");
    CityId sixth = city_branch_buy(city,&town,SHAKE_BAR,6,(Cell){-6,-6},0);
    CHECK(sixth && city_send_builder(city,sixth));
    roundtrip("BBCS");
    wrong_garden_version(); // A sixth location alone cannot justify BBCT.
    CHECK(!counter_step(city) && !counter_step(city) && city->counter_retry == SIM_HZ-1);
    roundtrip("BBCS");
    size_t previous = size, old_shops = shops;
    uint8_t prior[LIMIT];
    memcpy(prior,saved,size);
    City *stale = NULL;
    FirstDay old;
    uint64_t revision;
    CHECK(city_slot_inspect(&old,path,&revision) == STORY_SAVED && revision);
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    add_plot(400);
    CHECK(job_slot(FARM,60) == 144 && day_start(&day,144,FOOD_KELP));
    roundtrip("BBCT");
    CHECK(size == previous+4+16 && shops == old_shops+20 &&
          !memcmp(saved+shops,prior+old_shops,previous-old_shops-4));
    CHECK(day.seam_plots.words[0] == (UINT64_C(1)<<56) && !day.seam_plots.words[1] && city_at(city,corner) == 512+56);
    CHECK(day.kitchen.jobs[137].ticks == 36*SIM_HZ-40 && day.kitchen.jobs[143].ticks == 900*SIM_HZ-20 &&
          day.trees[119].ticks == 36000*SIM_HZ-20);
    const CityBranch *b = city_location(city,sixth);
    CHECK(b && b->construction == SECOND_SHAKE_BUILD && day.builder == -branch_target(SHAKE_BAR,6) &&
          saved[shops+4*BRANCH+40] == 2);
    CHECK(counter_held(city,SALAD) == 1 && city->counter_retry == SIM_HZ-1 && city->festival.started == 500);
    wrong_garden_version(); // Removing the zero high word cannot hide plot 61 in BBCS.
    fault(size-4-FESTIVAL_HEADER-4,SIM_HZ+1);
    fault(size-4-FESTIVAL_HEADER,501);
    CHECK(!city_slot_delete(path,revision) && !city_slot_update(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    unchanged(saved);
    CHECK(counter_change(city,COUNTER_GRILL,SALAD,-1) && festival_cancel(city));
    Object site = garden_site(); // Plot 61 may already occupy plot 60's former cell.
    move_supplier(corner,(Cell){site.x,site.y},512+56,"BBCT");
    fault(layout_at+20,1); // Signed land, but no record yet for plot 68.
    for (int i = 1; i < 12; ++i) {
        add_plot(400);
        CHECK(job_slot(FARM,60+i) == 144+i && day_start(&day,144+i,i%2 ? TOMATO : FOOD_KELP));
    }
    for (int i = 0; i < 6; ++i) {
        CHECK(pot_lot(30+i) == 81+i && job_slot(POTS,30+i) == 156+i);
        plant_pot(30+i);
    }
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind)
        for (int i = 0; i < 6; ++i) add_tree(kind);
    roundtrip("BBCT");
    CHECK(day.city_plots == 60 && day_slots(&day,FARM) == 72 && day_slots(&day,POTS) == 36 &&
          day_trees(&day,-1) == 144 && !city_plot_price(city,&day));
    CHECK(city_locations(city,SHAKE_BAR,true) == 6 && !day_start(&day,162,TOMATO) &&
          !day_start(&day,174,SEA_FLOWER));
    CHECK(city_stock_limit(city,&day,TOMATO) == 730 && city_stock_limit(city,&day,CUP_CORAL) == 390);
    for (int i = 0; i < TREE_TYPES; ++i)
        CHECK(day_trees(&day,APPLE_TREE+i) == 36 && city_stock_limit(city,&day,tree_defs[i].food) == 216);
}

static void signed_suppliers(Cell corner)
{
    // Plot 67 is bit 63. Plot 68 starts the added LE32; plot 72 uses its last legal bit.
    const int bits[] = {57,63,64,68};
    for (size_t j = 0; j < sizeof bits/sizeof *bits; ++j) {
        int i = bits[j];
        Cell from = day.extra_plots[i];
        move_supplier(from,corner,512+i,"BBCT");
        CHECK(day.seam_plots.words[0] == (i < 64 ? UINT64_C(1)<<i : 0));
        CHECK(day.seam_plots.words[1] == (i < 64 ? 0 : UINT64_C(1)<<(i-64)));
        fault(layout_at+(i < 64 ? 16 : 20),0);
        if (i == 68) {
            CHECK(day_stored(&day,SIGN_LOT) && !day_placed(&day,SIGN_LOT) &&
                  !day_restore_decor(&day,&town,(Object){SIGN,-1,-1},0));
            fault(layout_at+20,0x30); // Bit 69.
            fault(layout_at+20,0x80000010u); // Bit 95.
            fault(layout_at+16,1u<<31); // Bit 63 still has an ordinary origin.
            reject_file(saved,layout_at+23);
            day.seam_plots.words[1] |= UINT64_C(1)<<32; // Bit 96 must not disappear on write.
            CHECK(!city_slot_update(city,path));
            unchanged(saved);
            day.seam_plots.words[1] = 1u<<4;
        }
        move_supplier(corner,from,512+i,"BBCT");
        CHECK(!day.seam_plots.words[0] && !day.seam_plots.words[1]);
    }
    CHECK(day_restore_decor(&day,&town,(Object){SIGN,-1,-1},0) && city_sync_story(city,&town));
    roundtrip("BBCT");
    CHECK(!day_storage_count(&day) && day.seam_lots == (UINT64_C(1)<<SIGN_LOT) &&
          city_at(city,corner) == 256+SIGN_LOT);
    CHECK(day_store_decor(&day,&town,SIGN_LOT) && city_sync_story(city,&town));
    Cell pot = day.lots[86];
    move_supplier(pot,corner,256+86,"BBCT");
    CHECK(!day_seam_word(&day) && late_pots(day.pot_seams) == (1u<<23) && late_pots(day.pot_flips) == 0xaaaaaa &&
          day_pot_at(&day,corner) == 35 && day_lot_facing(&day,86) == 1);
    CityRecord order;
    CHECK(city_get(city,1280+161,&order) && order.type == CITY_ORDER && order.order.kitchen == 256+86 &&
          order.order.job.food == CUP_CORAL && order.order.job.ticks == 900*SIM_HZ);
    CHECK(city_get(city,1280+155,&order) && order.type == CITY_ORDER && order.order.kitchen == 512+68 &&
          order.order.job.food == TOMATO && order.order.job.ticks == 36*SIM_HZ);
    move_supplier(corner,pot,256+86,"BBCT");
    FruitTree lime = day.trees[143];
    move_supplier((Cell){lime.x,lime.y},corner,768+143,"BBCT");
    CHECK(!plot_mask_any(day.pot_seams) && day_tree_at(&day,corner) == 143 &&
          day.trees[143].yield == lime.yield && day.trees[143].ticks == 36000*SIM_HZ);
    size_t orchard = count_at+12+60*16, pots = orchard+4+120*20, last = pots+4+29*20;
    fault(count_at+8,61);
    fault(orchard-8,CUP_CORAL);
    fault(orchard-4,36*SIM_HZ+1);
    fault(orchard,145);
    fault(orchard+4,LIME_TREE); // 37 limes with 144 total trees.
    fault(pots-8,36000*SIM_HZ+1);
    fault(pots-4,7);
    fault(pots,31);
    fault(last+8,2);
    fault(last+12,TOMATO);
    fault(last+16,900*SIM_HZ+1);
    reject_file(saved,last+19);
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    memcpy(bad+last,bad+orchard-16,8); // Pot 36 overlaps plot 72.
    reject(bad);
}

static void resume_suppliers(const char *magic, int ticks)
{
    city_houses_away(city,ticks,day.saved_fast);
    day_elapsed(&day,day.saved_at+ticks);
    roundtrip(magic);
    day_elapsed(&day,day.saved_at); // Resuming twice must not consume the last tick.
}

// Each old job started one 20x tick earlier than its new counterpart.
static void supplier_harvests(void)
{
    resume_suppliers("BBCT",36*SIM_HZ/40-1);
    CHECK(!day.kitchen.jobs[137].ticks && day.kitchen.jobs[155].ticks == 40 &&
          !city_original_collect(city,&day,155));
    resume_suppliers("BBCT",day.kitchen.jobs[161].ticks/20-1);
    CHECK(!day.kitchen.jobs[143].ticks && day.kitchen.jobs[161].ticks == 20 &&
          !city_original_collect(city,&day,161));
    resume_suppliers("BBCT",day.trees[143].ticks/20-1);
    CHECK(!day.trees[119].ticks && day.trees[143].ticks == 20 && !city_harvest_tree(city,&day,143));
    CHECK(!day.builder && city_locations(city,SHAKE_BAR,false) == 6);
    day.saved_fast = false;
    roundtrip("BBCT");
    resume_suppliers("BBCT",19);
    CHECK(day.trees[143].ticks == 1 && !city_harvest_tree(city,&day,143));
    day.kitchen.stock[TOMATO] = 729;
    day.kitchen.stock[CUP_CORAL] = 390;
    day.kitchen.stock[FOOD_LIME] = 217-day.trees[143].yield;
    resume_suppliers("BBCT",1);
    CHECK(!day.kitchen.jobs[155].ticks && !day.kitchen.jobs[161].ticks && !day.trees[143].ticks);
    CHECK(!city_original_collect(city,&day,155) && !city_original_collect(city,&day,161) &&
          !city_harvest_tree(city,&day,143));
    roundtrip("BBCT");
    CHECK(day_sell(&day,TOMATO,1) && day_sell(&day,CUP_CORAL,1) && day_sell(&day,FOOD_LIME,1));
    CHECK(city_original_collect(city,&day,155) && city_original_collect(city,&day,161) &&
          city_harvest_tree(city,&day,143));
    roundtrip("BBCT");
    CHECK(day.kitchen.stock[TOMATO] == 730 && day.kitchen.stock[CUP_CORAL] == 390 &&
          day.kitchen.stock[FOOD_LIME] == 216 && day.trees[143].ticks == 36000*SIM_HZ);
    CHECK(day.kitchen.jobs[155].food == -1 && day.kitchen.jobs[161].food == -1 &&
          day.kitchen.jobs[137].food == TOMATO && day.kitchen.jobs[143].food == CUP_CORAL);
    CHECK(!city_original_collect(city,&day,155) && !city_original_collect(city,&day,161) &&
          !city_harvest_tree(city,&day,143));
}

// A seventh site changes the version without moving the plot mask, the
// supplier records, or any of the original six addresses. The corner plot
// still owns the same order after the new blenders finish construction.
static CityId seventh_bar(Cell corner)
{
    CHECK(day_credit(&day,(Payout){.coins=50000}));
    more_homes(65,600,false);
    Object space = garden_site();
    move_supplier(corner,(Cell){space.x,space.y},768+143,"BBCT");
    CHECK(day_start(&day,155,FOOD_KELP));
    move_supplier(day.extra_plots[68],corner,512+68,"BBCT");
    CHECK(day.seam_plots.words[1] == 16 && city_branch_count(city) == 5);
    fault(3,'U'); // Being eligible for a seventh bar does not require the new reader.
    size_t previous = size, start = count_at+8;
    uint8_t prior[LIMIT];
    memcpy(prior,saved,size);
    CityId bar = city_branch_buy(city,&town,SHAKE_BAR,7,(Cell){-6,-9},0);
    CHECK(bar && day.visits[PATRICK] == -1 && !city_send_builder(city,bar));
    day.visits[PATRICK] = 0; // Finish the rent visit queued during the long lime harvest.
    CHECK(city_send_builder(city,bar));
    roundtrip("BBCU");
    CHECK(size == previous+BRANCH && day.seam_plots.words[1] == 16 && city_at(city,corner) == 512+68);
    CHECK(!memcmp(prior+start,saved+start,shops+5*BRANCH-start));
    CHECK(day.builder == -branch_target(SHAKE_BAR,7) && branch_site_has(day.branch_sites,SHAKE_BAR,7));
    fault(3,'T');
    fault(3,'V'); // A seventh site with the BBCT growers still uses BBCU.
    fault(layout_at+20,0);
    fault(shops+5*BRANCH+12,8);
    city_houses_away(city,SECOND_SHAKE_BUILD,false);
    day_elapsed(&day,day.saved_at+SECOND_SHAKE_BUILD);
    roundtrip("BBCU");
    CHECK(!day.builder && !branch_sites_any(day.branch_sites) && city_locations(city,SHAKE_BAR,false) == 7);
    CHECK(counter_index(SHAKE_BAR,7) == 32 && city_slots(city,&day,SHAKE_BAR) == 14);
    CHECK(!day.kelp_furry && !counter_location(city,32)); // Dave has not turned green yet.
    CHECK(day.kitchen.jobs[155].ticks > 0 && !city_original_collect(city,&day,155));
    day_elapsed(&day,day.saved_at+day.kitchen.jobs[155].ticks);
    CHECK(city_original_collect(city,&day,155) && branch_start(city,bar,1,KELP_SHAKE));
    roundtrip("BBCU");
    CHECK(city_location(city,bar)->jobs[1].food == KELP_SHAKE && !city_original_collect(city,&day,155));
    return bar;
}

// Keep the seventh bar working through the first BBCV purchase. The new
// garden record shifts every later section by exactly sixteen bytes.
static void seventh_suppliers(Cell corner, CityId bar)
{
    Festival offer;
    CHECK(festival_preview(city,&offer) && festival_accept(city,&offer));
    CHECK(counter_change(city,COUNTER_GRILL,SALAD,1) && !counter_step(city) && !counter_step(city));
    CHECK(day_start(&day,155,FOOD_KELP) && day_start(&day,161,CUP_CORAL));
    resume_suppliers("BBCU",1);
    fault(3,'V');
    uint8_t prior[LIMIT];
    memcpy(prior,saved,size);
    size_t previous = size, tail = count_at+12+60*16;
    add_plot(400);
    roundtrip("BBCV");
    CHECK(size == previous+16 && !memcmp(saved+tail+16,prior+tail,previous-tail-4));
    CHECK(city_at(city,corner) == 512+68 && day.seam_plots.words[1] == 16 &&
          city_location(city,bar)->jobs[1].ticks == 180*SIM_HZ-1 &&
          city->counter_retry == SIM_HZ-1 && city->festival.started == 600);
    fault(3,'U'); // A valid seventh address cannot hide the extra purchase.
    CHECK(counter_change(city,COUNTER_GRILL,SALAD,-1) && festival_cancel(city));
    Object site = garden_site();
    move_supplier(corner,(Cell){site.x,site.y},512+68,"BBCV");
    for (int i = 0; i < 12; ++i) {
        if (i) add_plot(400);
        CHECK(job_slot(FARM,72+i) == 162+i && day_start(&day,162+i,i%2 ? FOOD_KELP : TOMATO));
    }
    for (int i = 0; i < 6; ++i) {
        CHECK(job_slot(POTS,36+i) == 174+i && pot_lot(36+i) == 87+i);
        plant_pot(36+i);
    }
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind)
        for (int i = 0; i < 6; ++i) add_tree(kind);
    roundtrip("BBCV");
    CHECK(size == previous+12*16+(24+6)*20-COUNTER_RECORD);
    CHECK(day.city_plots == 72 && day_slots(&day,FARM) == 84 && day_slots(&day,POTS) == 42 &&
          day_trees(&day,-1) == 168 && !city_plot_price(city,&day));
    CHECK(!day_start(&day,180,TOMATO) && !day_start(&day,192,SEA_FLOWER));
    CHECK(city_stock_limit(city,&day,FOOD_KELP) == 850 && city_stock_limit(city,&day,CUP_CORAL) == 450);
    for (int i = 0; i < TREE_TYPES; ++i)
        CHECK(day_trees(&day,APPLE_TREE+i) == 42 && city_stock_limit(city,&day,tree_defs[i].food) == 252);
}

static void check_supplier_records(int paid_plots, int trees, int paid_pots)
{
    size_t orchard = count_at+12+paid_plots*16, pot_count = orchard+4+(trees-24)*20;
    size_t last = pot_count+4+(paid_pots-1)*20;
    fault(count_at+8,paid_plots+1);
    fault(orchard-8,CUP_CORAL);
    fault(orchard-4,540*SIM_HZ+1);
    fault(orchard,trees+1);
    fault(orchard+4,LIME_TREE); // One too many limes without changing the total.
    fault(pot_count-8,36000*SIM_HZ+1);
    fault(pot_count-4,7);
    fault(pot_count,paid_pots+1);
    fault(last+8,2);
    fault(last+12,FOOD_KELP);
    fault(last+16,900*SIM_HZ+1);
    reject_file(saved,last+19);
    // Inside the signed coordinate range, but one parcel west of the owned land.
    fault(orchard-16,(uint32_t)-10);
    fault(pot_count-16,(uint32_t)-10);
    fault(last,(uint32_t)-10);
}

static void signed_plots(Cell corner, const char *magic, int first_bit, int first_job)
{
    CityRecord order;
    for (int i = first_bit; i < first_bit+12; ++i) {
        Cell plot = day.extra_plots[i];
        move_supplier(plot,corner,512+i,magic);
        PlotMask expected = {0};
        expected.words[i/64] = UINT64_C(1)<<(i%64);
        CHECK(plot_mask_equal(expected,day.seam_plots));
        size_t word = layout_at+12+4*(i/32);
        uint32_t bit = UINT32_C(1)<<(i%32);
        CHECK(get32(saved+word) == bit);
        int job = first_job+i-first_bit;
        CHECK(city_get(city,1280+job,&order) && order.type == CITY_ORDER && order.order.kitchen == 512u+i &&
              order.order.job.food == (job%2 ? FOOD_KELP : TOMATO) &&
              order.order.job.ticks == (job%2 ? 540 : 36)*SIM_HZ);
        fault(word,0);
        if (i%32 == 31) fault(word+4,1);
        if (i%32 == 0) fault(word-4,UINT32_C(1)<<31);
        if (i == first_bit+11) {
            fault(word,bit | (bit<<1)); // First unused bit.
            fault(word,bit | (UINT32_C(1)<<31));
        }
        move_supplier(corner,plot,512+i,magic);
    }
}

static void signed_pot(Cell corner, const char *magic, int lot, int job, uint64_t flips)
{
    Cell pot = day.lots[lot];
    int index = day_lot_index(&day,lot), facing = (lot-FIRST_CITY_POT)%2;
    uint64_t bit = UINT64_C(1) << (lot-FIRST_CITY_POT-CITY_POT_STEP);
    move_supplier(pot,corner,256+lot,magic);
    CHECK(!plot_mask_any(day.seam_plots) && !day_seam_word(&day) && late_pots(day.pot_seams) == bit &&
          late_pots(day.pot_flips) == flips && day_pot_at(&day,corner) == POT_COUNT+lot-FIRST_CITY_POT);
    CHECK(day_move_facing(&day,&town,index,corner,!facing) && city_sync_story(city,&town));
    roundtrip(magic);
    CityRecord order;
    CHECK(late_pots(day.pot_seams) == bit && late_pots(day.pot_flips) == (flips^bit) &&
          city_get(city,1280+job,&order) && order.type == CITY_ORDER && order.order.kitchen == 256u+lot &&
          order.order.job.food == (facing ? CUP_CORAL : SEA_FLOWER) &&
          order.order.job.ticks == (facing ? 900 : 300)*SIM_HZ);
    CHECK(day_move_facing(&day,&town,index,pot,facing) && city_sync_story(city,&town));
}

static void signed_last_tree(Cell corner, const char *magic, int tree, uint64_t flips)
{
    int unpaid = day_slots(&day,POTS)-POT_COUNT;
    plot_mask_set(&day.pot_flips,unpaid,true); // No paid record can carry this bit.
    CHECK(!city_slot_update(city,path));
    unchanged(saved);
    plot_mask_set(&day.pot_flips,unpaid,false);
    plot_mask_set(&day.pot_seams,PLOT_MASK_BITS-1,true);
    CHECK(!city_slot_update(city,path));
    unchanged(saved);
    plot_mask_set(&day.pot_seams,PLOT_MASK_BITS-1,false);
    FruitTree lime = day.trees[tree];
    move_supplier((Cell){lime.x,lime.y},corner,tree < 256 ? 768+tree : 1056+tree-256,magic);
    CHECK(!plot_mask_any(day.pot_seams) && late_pots(day.pot_flips) == flips && day_tree_at(&day,corner) == tree &&
          day.trees[tree].yield == lime.yield && day.trees[tree].ticks == 36000*SIM_HZ);
}

// The old jobs are one tick ahead. Use the last plot's harvest to restart
// the seventh bar, then finish the last tree at normal speed after time away.
static void seventh_supplier_harvests(CityId bar)
{
    resume_suppliers("BBCV",180*SIM_HZ-2);
    CHECK(city_location(city,bar)->jobs[1].ticks == 1 && !branch_collect(city,bar,1));
    resume_suppliers("BBCV",day.kitchen.jobs[173].ticks-1);
    CHECK(branch_collect(city,bar,1) && !day.kitchen.jobs[155].ticks && day.kitchen.jobs[173].ticks == 1 &&
          !city_original_collect(city,&day,173));
    resume_suppliers("BBCV",1);
    int kelp = day.kitchen.stock[FOOD_KELP];
    CHECK(city_original_collect(city,&day,173) && day.kitchen.stock[FOOD_KELP] == kelp+2 &&
          branch_start(city,bar,1,KELP_SHAKE) && day.kitchen.stock[FOOD_KELP] == kelp);
    resume_suppliers("BBCV",day.kitchen.jobs[179].ticks-1);
    CHECK(!day.kitchen.jobs[161].ticks && day.kitchen.jobs[179].ticks == 1 &&
          !city_original_collect(city,&day,179) && !city_original_collect(city,&day,173));
    day.saved_fast = true;
    resume_suppliers("BBCV",day.trees[167].ticks/20);
    CHECK(day.trees[167].ticks == 1 && !city_harvest_tree(city,&day,167));
    day.saved_fast = false;
    day.kitchen.stock[CUP_CORAL] = 450;
    day.kitchen.stock[FOOD_LIME] = 253-day.trees[167].yield;
    resume_suppliers("BBCV",1);
    CHECK(!city_original_collect(city,&day,179) && !city_harvest_tree(city,&day,167));
    CHECK(day_sell(&day,CUP_CORAL,1) && day_sell(&day,FOOD_LIME,1));
    CHECK(city_original_collect(city,&day,179) && city_harvest_tree(city,&day,167));
    roundtrip("BBCV");
    CHECK(day.kitchen.stock[CUP_CORAL] == 450 && day.kitchen.stock[FOOD_LIME] == 252 &&
          day.trees[167].ticks == 36000*SIM_HZ && !city_harvest_tree(city,&day,167));
    CHECK(day.kitchen.jobs[155].food == FOOD_KELP && day.kitchen.jobs[161].food == CUP_CORAL &&
          day.kitchen.jobs[173].food == -1 && day.kitchen.jobs[179].food == -1 &&
          !city_original_collect(city,&day,179) && !city_original_collect(city,&day,173));
}

static CityId bar_permit(int number, size_t homes, int meals, Cell at, const char *before, uint8_t site[HOME])
{
    more_homes(homes,meals,true);
    CityId next = city->next_id;
    int coins = day.kitchen.coins;
    CHECK(!city_branch_buy(city,&town,SHAKE_BAR,number,at,0)); // The last home is only a site.
    roundtrip(before);
    memcpy(site,saved+shops-homes*(WISH+1)-HOME,HOME);
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    --city->homes[0].wish.served;
    CHECK(city_occupied_homes(city) == homes && city_served(city) == (uint64_t)meals-1 &&
          !city_branch_buy(city,&town,SHAKE_BAR,number,at,0));
    CHECK(city->next_id == next && day.kitchen.coins == coins);
    ++city->homes[0].wish.served;
    CHECK(city_branch_check(city,&town,SHAKE_BAR,at,0,0) == PLACE_OK);
    return next;
}

// Keep plot 84 at (-1,-1), the last pot working and a serving on the grill.
// Buying the eighth bar inserts one ordinary branch record into BBCV.
static void eighth_bar(Cell corner, CityId seventh)
{
    CHECK(day_credit(&day,(Payout){.coins=50000}));
    Object space = garden_site();
    move_supplier(corner,(Cell){space.x,space.y},768+167,"BBCV");
    move_supplier(day.extra_plots[80],corner,512+80,"BBCV");
    Cell at = {-6,-3};
    uint8_t site[HOME];
    CityId next = bar_permit(8,75,700,at,"BBCV",site);
    CityMilestone preview = city_milestone(city_progress(city),0);
    CHECK(preview.locations == 9 && preview.goal.homes == 85 && preview.goal.meals == 800);
    CHECK(city_plot_allowance(preview.goal) == 96 && city_tree_allowance(preview.goal) == 192 &&
          city_pot_allowance(preview.goal) == 48 && branch_target(SHAKE_BAR,9) == 181);
    CHECK(city_plot_limit(city,&day) == 96 && city_orchard_capacity(city,&day) == 192 &&
          city_pot_limit(city,&day) == 48 && city_plot_price(city,&day) == 400);
    CHECK(day_start(&day,173,FOOD_KELP) && day_start(&day,179,CUP_CORAL));
    CHECK(counter_change(city,COUNTER_GRILL,SALAD,1) && !counter_step(city) && !counter_step(city));
    day.visits[PATRICK] = 0; // Finish the rent visit after the last harvest.
    roundtrip("BBCV");
    fault(3,'W'); // Eligibility and a live retry still fit BBCV.
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    uint8_t prior[LIMIT];
    memcpy(prior,saved,size);
    size_t previous = size, start = count_at+8, record = shops+6*BRANCH;
    CityId bar = city_branch_buy(city,&town,SHAKE_BAR,8,at,0);
    CHECK(bar == next && day.kitchen.coins == old.kitchen.coins-2500 && city_send_builder(city,bar));
    // Building replans routes. Let the same unmatched serving retry again.
    CHECK(!city->counter_retry && !counter_step(city) && !counter_step(city));
    roundtrip("BBCW");
    CHECK(size == previous+BRANCH && !memcmp(saved+start,prior+start,record-start) &&
          !memcmp(saved+record+BRANCH,prior+record,previous-record-4));
    CHECK(get64(saved+record) == bar && saved[record+40] == 2 && day.builder == -branch_target(SHAKE_BAR,8) &&
          branch_sites_equal(day.branch_sites,(BranchSites){{0,1u<<17}}));
    CHECK(city_locations(city,SHAKE_BAR,false) == 7 && city_locations(city,SHAKE_BAR,true) == 8 &&
          !branch_start(city,bar,1,KELP_SHAKE) && city_branch_check(city,&town,SHAKE_BAR,at,0,0) == PLACE_INVALID);
    CHECK(!city_slot_update(stale,path) && city_slot_conflict(stale));
    unchanged(saved);
    city_free(stale);
    day.branch_sites.words[1] |= 1u<<24; // No paid Grill 9 site for bit 56.
    CHECK(!city_slot_update(city,path));
    unchanged(saved);
    day.branch_sites.words[1] &= ~(1u<<24);
    reject_shortfall(75,700,site);
    fault(3,'V');
    fault(count_at,57);
    fault(count_at+8,73);
    fault(layout_at+20,0);
    fault(record+12,7);
    fault(record+12,9);
    fault(record+44,KELP_SHAKE);
    reject_file(saved,record+BRANCH-1);

    Festival offer;
    CHECK(festival_preview(city,&offer) && festival_accept(city,&offer));
    day.builder = branch_target(SHAKE_BAR,8);
    resume_suppliers("BBCW",SECOND_SHAKE_BUILD/2-1);
    CHECK(saved[record+40] == 3 && day.builder == branch_target(SHAKE_BAR,8) &&
          city_location(city,bar)->construction == 2);
    resume_suppliers("BBCW",1);
    CHECK(!day.builder && !branch_sites_any(day.branch_sites) && city_slots(city,&day,SHAKE_BAR) == 16);
    CHECK(day.seam_plots.words[1] == (1u<<16) && city_at(city,corner) == 512+80 &&
          day.kitchen.jobs[173].food == FOOD_KELP && day.kitchen.jobs[179].food == CUP_CORAL);
    CHECK(city->counter_retry == SIM_HZ-1 && city->festival.started == 700);
    CHECK(city_original_collect(city,&day,155) && branch_start(city,bar,1,KELP_SHAKE) && branch_boost(city,bar,5));
    resume_suppliers("BBCW",1);
    CHECK(city_numbered(city,SHAKE_BAR,7)->id == seventh && city_location(city,seventh)->jobs[1].ticks == 0);
    CHECK(city_numbered(city,SHAKE_BAR,8)->id == bar && city_location(city,bar)->jobs[1].ticks == 180*SIM_HZ-2);
    CHECK(counter_index(SHAKE_BAR,8) == 37 && !counter_location(city,37));
    fault(3,'V'); // A finished location also requires BBCW.
    fault(record+40,3);
    fault(record+56,180*SIM_HZ+1);

    // Dave's two tastings still gate the new counter. Spend the older
    // drinks first, then stock the shake made at the eighth address.
    CHECK(branch_collect(city,city_numbered(city,SHAKE_BAR,4)->id,1) && branch_collect(city,seventh,1));
    for (int i = 0; i < 2; ++i) {
        Wish *w = &day.wishes[DAVE];
        day_advance(&day,w->wait,false);
        w->food = KELP_SHAKE;
        CHECK(day_deliver(&day,DAVE,w->served,NULL));
    }
    CHECK(counter_location(city,37) == bar && counter_location(city,32) == seventh);
    resume_suppliers("BBCW",90*SIM_HZ-1);
    CHECK(branch_collect(city,bar,1) && !branch_collect(city,bar,1) && counter_change(city,37,KELP_SHAKE,1));
    roundtrip("BBCW");
    size_t counters = record+BRANCH+75*12, last = counters+4+COUNTER_RECORD;
    CHECK(get32(saved+counters) == 2 && get64(saved+last) == bar && get32(saved+last+8) == KELP_SHAKE);
    CHECK(counter_count(city,37,KELP_SHAKE) == 1 && !counter_count(city,32,-1));
    fault(3,'V');
    fault(counters,41);
    fault(last+8,SALAD);
}

// Keep the signed plot, both stocked addresses, the pending retry and the
// festival through the first BBCX purchase. Only one garden record is added.
static void eighth_suppliers(Cell corner)
{
    CHECK(BRANCH_LIMIT == 12 && CITY_GROWER_STEPS == 11 && LOT_COUNT == 123 && JOB_COUNT == 270);
    CHECK(day_credit(&day,(Payout){.coins=60000}));
    CHECK(!counter_step(city) && !counter_step(city) && city->counter_retry == SIM_HZ-1);
    CityId bar = counter_location(city,37), next = city->next_id;
    roundtrip("BBCW");
    fault(3,'X'); // Even a stocked eighth counter needs no new grower records.
    fault(count_at+12+72*16+4,LIME_TREE); // BBCW allows only 42 of one kind at 75/700.
    City *stale = NULL;
    FirstDay old;
    uint64_t revision;
    CHECK(city_slot_inspect(&old,path,&revision) == STORY_SAVED && revision);
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    uint8_t prior[LIMIT];
    memcpy(prior,saved,size);
    size_t previous = size, tail = count_at+12+72*16;
    add_plot(400);
    roundtrip("BBCX");
    CHECK(size == previous+16 && !memcmp(saved+tail+16,prior+tail,previous-tail-4));
    CHECK(day.seam_plots.words[1] == (1u<<16) && city_at(city,corner) == 512+80 &&
          day.kitchen.jobs[173].ticks == old.kitchen.jobs[173].ticks &&
          day.kitchen.jobs[179].ticks == old.kitchen.jobs[179].ticks);
    fault(3,'W');
    fault(3,'Y');
    CHECK(!city_slot_delete(path,revision) && !city_slot_update(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    unchanged(saved);
    Object site = garden_site();
    move_supplier(corner,(Cell){site.x,site.y},512+80,"BBCX");
    for (int i = 0; i < 12; ++i) {
        if (i) add_plot(400);
        CHECK(job_slot(FARM,84+i) == 180+i && job_station(180+i) == FARM &&
              day_start(&day,180+i,i%2 ? FOOD_KELP : TOMATO));
    }
    for (int i = 0; i < 6; ++i) {
        CHECK(job_slot(POTS,42+i) == 192+i && job_station(192+i) == POTS && pot_lot(42+i) == 93+i);
        CHECK(branch_builder_station(89+i) == STATION_COUNT && !branch_builder_number(-89-i));
        plant_pot(42+i);
    }
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind) {
        for (int i = 0; i < 6; ++i) add_tree(kind);
        CHECK(day_trees(&day,kind) == 48 && city_stock_limit(city,&day,tree_defs[kind-APPLE_TREE].food) == 288);
        site = garden_site();
        site.kind = kind;
        CHECK(!city_begin_build(city,&day,&town,site,0)); // Check each kind before filling the orchard.
    }
    roundtrip("BBCX");
    CHECK(size == previous+12*16+(24+6)*20 && day.city_plots == 84 && day_slots(&day,FARM) == 96 &&
          day_trees(&day,-1) == 192 && day_slots(&day,POTS) == 48 && !city_plot_price(city,&day));
    CHECK(!day_start(&day,198,TOMATO) && !day_start(&day,210,SEA_FLOWER));
    CHECK(city_stock_limit(city,&day,TOMATO) == 970 && city_stock_limit(city,&day,CUP_CORAL) == 510);
    CHECK(city->next_id == next && city_locations(city,SHAKE_BAR,true) == 8 &&
          counter_location(city,37) == bar && counter_count(city,37,KELP_SHAKE) == 1 &&
          counter_held(city,SALAD) == 1 && city->counter_retry == SIM_HZ-1 && city->festival.started == 700);
    site.kind = GARDEN;
    CHECK(!city_begin_build(city,&day,&town,site,0));
    site.kind = FLOWER_POT;
    CHECK(!city_begin_build(city,&day,&town,site,0));
    check_supplier_records(84,192,42);
    signed_plots(corner,"BBCX",81,180);
    const uint64_t flips = UINT64_C(0xaaaaaaaaa);
    for (int i = 0; i < 6; ++i) signed_pot(corner,"BBCX",93+i,192+i,flips);
    signed_last_tree(corner,"BBCX",191,flips);
}

static void later_supplier_harvests(const char *magic, int first, int tree, int crops, int flowers, int fruit)
{
    int last = first+11, pot = first+17;
    resume_suppliers(magic,540*SIM_HZ-1);
    CHECK(day.kitchen.jobs[last].ticks == 1 && !city_original_collect(city,&day,last));
    resume_suppliers(magic,1);
    int kelp = day.kitchen.stock[FOOD_KELP];
    CHECK(city_original_collect(city,&day,last) && day.kitchen.stock[FOOD_KELP] == kelp+2);
    resume_suppliers(magic,day.kitchen.jobs[pot].ticks-1);
    CHECK(day.kitchen.jobs[pot].ticks == 1 && !city_original_collect(city,&day,pot));
    day.saved_fast = true;
    resume_suppliers(magic,day.trees[tree].ticks/20);
    CHECK(day.trees[tree].ticks == 1 && !city_harvest_tree(city,&day,tree));
    day.saved_fast = false;
    day.kitchen.stock[TOMATO] = crops-1;
    day.kitchen.stock[CUP_CORAL] = flowers;
    day.kitchen.stock[FOOD_LIME] = fruit+1-day.trees[tree].yield;
    resume_suppliers(magic,1);
    CHECK(!city_original_collect(city,&day,first) && !city_original_collect(city,&day,pot) &&
          !city_harvest_tree(city,&day,tree));
    CHECK(day_sell(&day,TOMATO,1) && day_sell(&day,CUP_CORAL,1) && day_sell(&day,FOOD_LIME,1));
    CHECK(city_original_collect(city,&day,first) && city_original_collect(city,&day,pot) &&
          city_harvest_tree(city,&day,tree));
    roundtrip(magic);
    CHECK(day.kitchen.stock[TOMATO] == crops && day.kitchen.stock[CUP_CORAL] == flowers &&
          day.kitchen.stock[FOOD_LIME] == fruit && day.trees[tree].ticks == 36000*SIM_HZ);
    CHECK(!city_original_collect(city,&day,first) && !city_original_collect(city,&day,last) &&
          !city_original_collect(city,&day,pot) && !city_harvest_tree(city,&day,tree));
}

// At full BBCX capacity the ninth bar adds just its own 100-byte record.
// Keep the signed tree, the two older counters and the last plot and pot jobs.
static void ninth_bar(Cell corner)
{
    CHECK(festival_cancel(city) && day_credit(&day,(Payout){.coins=20000}));
    Cell at = {-6,0};
    uint8_t site[HOME], prior[LIMIT];
    CityId next = bar_permit(9,85,800,at,"BBCX",site);
    CityMilestone preview = city_milestone(city_progress(city),0);
    CHECK(preview.locations == 10 && preview.goal.homes == 95 && preview.goal.meals == 900 &&
           branch_target(SHAKE_BAR,10) == 189);
    CHECK(city_plot_limit(city,&day) == 108 && city_orchard_capacity(city,&day) == 216 &&
          city_pot_limit(city,&day) == 54 && city_plot_price(city,&day) == 400);
    CHECK(day_start(&day,191,FOOD_KELP) && day_start(&day,197,CUP_CORAL));
    day.visits[PATRICK] = 0;
    roundtrip("BBCX");
    fault(3,'Y'); // Eligibility alone leaves the version unchanged.
    memcpy(prior,saved,size);
    size_t previous = size, start = count_at+8, record = shops+7*BRANCH;
    CityId eighth = counter_location(city,37);
    int coins = day.kitchen.coins;
    CityId bar = city_branch_buy(city,&town,SHAKE_BAR,9,at,0);
    CHECK(bar == next && day.kitchen.coins == coins-2500 && city_send_builder(city,bar));
    roundtrip("BBCY");
    CHECK(size == previous+BRANCH && !memcmp(saved+start,prior+start,record-start) &&
          !memcmp(saved+record+BRANCH,prior+record,previous-record-4));
    CHECK(get64(saved+record) == bar && saved[record+40] == 2 && day.builder == -181 &&
          branch_sites_equal(day.branch_sites,(BranchSites){{0,1u<<25}}));
    CHECK(city_locations(city,SHAKE_BAR,false) == 8 && city_locations(city,SHAKE_BAR,true) == 9 &&
          !counter_location(city,42) && city_branch_check(city,&town,SHAKE_BAR,at,0,0) == PLACE_INVALID);
    reject_shortfall(85,800,site);
    fault(3,'X');
    fault(3,'Z');
    fault(count_at,65);
    fault(count_at+8,85); // BBCY still allows only 84 paid plots.
    fault(record+12,8);
    fault(record+12,10);
    fault(record+44,KELP_SHAKE);

    day.builder = 181;
    resume_suppliers("BBCY",SECOND_SHAKE_BUILD/2-1);
    CHECK(saved[record+40] == 3 && day.builder == 181 && city_location(city,bar)->construction == 2);
    resume_suppliers("BBCY",1);
    CHECK(!day.builder && !branch_sites_any(day.branch_sites) && city_slots(city,&day,SHAKE_BAR) == 18);
    CHECK(city_at(city,corner) == 768+191 && day.kitchen.jobs[191].ticks == (540-150)*SIM_HZ &&
          day.kitchen.jobs[197].ticks == (900-150)*SIM_HZ);
    CHECK(counter_index(SHAKE_BAR,9) == 42 && counter_location(city,42) == bar &&
          city_stock_limit(city,&day,KELP_SHAKE) == 90 && branch_start(city,bar,1,KELP_SHAKE));
    resume_suppliers("BBCY",180*SIM_HZ-1);
    CHECK(city_location(city,bar)->jobs[1].ticks == 1 && !branch_collect(city,bar,1));
    resume_suppliers("BBCY",1);
    CHECK(branch_collect(city,bar,1) && !branch_collect(city,bar,1) && counter_change(city,42,KELP_SHAKE,1));
    roundtrip("BBCY");
    CHECK(counter_location(city,37) == eighth && counter_count(city,37,KELP_SHAKE) == 1 &&
          counter_count(city,42,KELP_SHAKE) == 1 && counter_held(city,-1) == 3);
    fault(3,'X'); // A finished ninth shop also requires BBCY.
}

static void ninth_suppliers(Cell corner)
{
    CHECK(day_credit(&day,(Payout){.coins=80000}));
    CityId bar = counter_location(city,42);
    Object site = garden_site();
    move_supplier(corner,(Cell){site.x,site.y},768+191,"BBCY");
    move_supplier(day.extra_plots[92],corner,512+92,"BBCY");
    City *stale = NULL;
    FirstDay old;
    uint64_t revision;
    CHECK(city_slot_inspect(&old,path,&revision) == STORY_SAVED && revision);
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    uint8_t prior[LIMIT];
    memcpy(prior,saved,size);
    size_t previous = size, tail = count_at+12+84*16;
    add_plot(400);
    roundtrip("BBCZ");
    // The fourth plot word precedes the home counts. Everything from the
    // orchard through the last stocked counter and festival keeps its bytes.
    CHECK(size == previous+4+16 && !memcmp(saved+tail+20,prior+tail,previous-tail-4));
    CHECK(day.seam_plots.words[1] == (UINT64_C(1)<<28) && city_at(city,corner) == 512+92 &&
          day.kitchen.jobs[191].ticks == old.kitchen.jobs[191].ticks &&
          day.kitchen.jobs[197].ticks == old.kitchen.jobs[197].ticks);
    CHECK(!city_slot_delete(path,revision) && !city_slot_update(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    unchanged(saved);
    for (int version = 'Z'+1; version <= 'a'; ++version) fault(3,version);
    fault(layout_at+24,1);
    reject_file(saved,layout_at+27);
    site = garden_site();
    move_supplier(corner,(Cell){site.x,site.y},512+92,"BBCZ");
    for (int i = 0; i < 12; ++i) {
        if (i) add_plot(400);
        CHECK(job_slot(FARM,96+i) == 198+i && job_station(198+i) == FARM &&
              day_start(&day,198+i,i%2 ? FOOD_KELP : TOMATO));
    }
    for (int i = 0; i < 6; ++i) {
        CHECK(job_slot(POTS,48+i) == 210+i && job_station(210+i) == POTS && pot_lot(48+i) == 99+i);
        CHECK(branch_builder_station(95+i) == STATION_COUNT && !branch_builder_number(-95-i));
        plant_pot(48+i);
    }
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind) {
        for (int i = 0; i < 6; ++i) add_tree(kind);
        CHECK(day_trees(&day,kind) == 54 && city_stock_limit(city,&day,tree_defs[kind-APPLE_TREE].food) == 324);
    }
    roundtrip("BBCZ");
    CHECK(size == previous+4+12*16+(24+6)*20 && day.city_plots == 96 && day_slots(&day,FARM) == 108 &&
          day_trees(&day,-1) == 216 && day_slots(&day,POTS) == 54 && !city_plot_price(city,&day));
    CHECK(!day_start(&day,216,TOMATO) && !day_start(&day,228,SEA_FLOWER));
    CHECK(city_stock_limit(city,&day,TOMATO) == 1090 && city_stock_limit(city,&day,CUP_CORAL) == 570);
    CHECK(counter_location(city,42) == bar && counter_count(city,42,KELP_SHAKE) == 1 &&
          counter_count(city,37,KELP_SHAKE) == 1 && counter_held(city,-1) == 3);
    check_supplier_records(96,216,48);
    signed_plots(corner,"BBCZ",93,198);
    const uint64_t flips = UINT64_C(0x2aaaaaaaaaa);
    for (int i = 0; i < 6; ++i) signed_pot(corner,"BBCZ",99+i,210+i,flips);
    signed_last_tree(corner,"BBCZ",215,flips);
}

// Reach the goal for the next location before buying the shop or any suppliers.
// Keep the unfinished record of the last home for reject_shortfall.
static void later_permit(int number, uint8_t site[HOME])
{
    CHECK(number >= 10 && number <= 12);
    const char *before = number == 10 ? "BBCZ" : number == 11 ? "BBCb" : "BBCd";
    int homes = 5+10*(number-1), meals = 100*(number-1);
    CHECK(day_credit(&day,(Payout){.coins=number == 12 ? 150000 : 50000}));
    Cell at = {-6,3*(number-9)};
    if (number == 12) {
        CityQuote q;
        CHECK(city_quote(city,(Cell){-1,1},&q) && city_purchase(city,q));
    }
    for (int y = at.y; y < at.y+3; ++y)
        for (int x = at.x; x < at.x+3; ++x)
            if (city_obstacle(city,(Cell){x,y})) {
                CHECK(city_clear(city,(Cell){x,y},0));
                day.outer_cleared = true;
            }
    bar_permit(number,homes,meals,at,before,site);
    CityMilestone preview = city_milestone(city_progress(city),0);
    CHECK(preview.locations == (uint64_t)number+1 && preview.goal.homes == (uint64_t)homes+10 &&
          preview.goal.meals == (uint64_t)meals+100);
    CHECK(city_plot_limit(city,&day) == 12*number && city_plot_price(city,&day) == 400 &&
          city_orchard_capacity(city,&day) == 24*number && city_pot_limit(city,&day) == 6*number);
    roundtrip(before); // Neither the next shop nor the next suppliers have been bought.
}

// Each new shop adds a single record after the previous supplier tier.
// The signed tree, paid plots, pots, earlier shops and portions keep their bytes.
// A twelfth bar needs BBCe, unless the town already has BBCf suppliers.
static void later_bar(Cell corner, int number, const uint8_t site[HOME])
{
    bool grown = day.city_plots == 132;
    const char *before = number == 10 ? "BBCZ" : number == 11 ? "BBCb" : grown ? "BBCf" : "BBCd";
    const char *version = number == 10 ? "BBCa" : number == 11 ? "BBCc" : grown ? "BBCf" : "BBCe";
    int homes = 5+10*(number-1), meals = 100*(number-1);
    int target = 189+8*(number-10), index = 47+5*(number-10);
    int tier = number-1+grown, plot = 47+18*tier, pot = plot+6, last = 24*tier-1;
    CityId tree = last < 256 ? 768+last : 1056+last-256, next = city->next_id;
    Cell at = {-6,3*(number-9)};
    uint8_t prior[LIMIT];
    CHECK(day_start(&day,plot,FOOD_KELP) && day_start(&day,pot,CUP_CORAL));
    day.visits[PATRICK] = 0;
    roundtrip(before);
    if (!grown) fault(3,version[3]);
    memcpy(prior,saved,size);
    size_t previous = size, start = count_at+8, record = shops+(number-2)*BRANCH;
    CityId earlier = counter_location(city,index-5);
    int coins = day.kitchen.coins;
    CityId bar = city_branch_buy(city,&town,SHAKE_BAR,number,at,0);
    CHECK(bar == next && day.kitchen.coins == coins-2500 && city_send_builder(city,bar));
    roundtrip(version);
    CHECK(size == previous+BRANCH && !memcmp(saved+start,prior+start,record-start) &&
          !memcmp(saved+record+BRANCH,prior+record,previous-record-4));
    CHECK(get64(saved+record) == bar && saved[record+40] == 2 && day.builder == -target &&
          branch_sites_equal(day.branch_sites,(BranchSites){{0,0,UINT32_C(2) << (8*(number-10))}}));
    CHECK(city_locations(city,SHAKE_BAR,false) == number-1 && city_locations(city,SHAKE_BAR,true) == number &&
          !counter_location(city,index) && city_branch_check(city,&town,SHAKE_BAR,at,0,0) ==
          (number == 12 ? PLACE_FULL : PLACE_INVALID));
    reject_shortfall(homes,meals,site);
    for (int v = 'Z'; v <= 'z'; ++v) if (v != version[3]) fault(3,v);
    fault(3,255);
    fault(count_at,89);
    if (number == 12) fault(layout_at+28,2);
    else fault(layout_at+24,1u<<(number == 10 ? 9 : 21));
    fault(record+12,number-1);
    fault(record+12,number+1);
    fault(record+44,KELP_SHAKE);
    day.builder = target;
    resume_suppliers(version,SECOND_SHAKE_BUILD/2-1);
    CHECK(saved[record+40] == 3 && day.builder == target && city_location(city,bar)->construction == 2);
    resume_suppliers(version,1);
    CHECK(!day.builder && !branch_sites_any(day.branch_sites) && city_slots(city,&day,SHAKE_BAR) == 2*number);
    CHECK(city_at(city,corner) == tree && day.kitchen.jobs[plot].ticks == (540-150)*SIM_HZ &&
          day.kitchen.jobs[pot].ticks == (900-150)*SIM_HZ);
    CHECK(counter_index(SHAKE_BAR,number) == index && counter_location(city,index) == bar &&
          city_stock_limit(city,&day,KELP_SHAKE) == 10*number && branch_start(city,bar,1,KELP_SHAKE));
    resume_suppliers(version,180*SIM_HZ-1);
    CHECK(city_location(city,bar)->jobs[1].ticks == 1 && !branch_collect(city,bar,1));
    resume_suppliers(version,1);
    CHECK(branch_collect(city,bar,1) && !branch_collect(city,bar,1) && counter_change(city,index,KELP_SHAKE,1));
    roundtrip(version);
    CHECK(counter_location(city,index-5) == earlier && counter_count(city,index-5,KELP_SHAKE) == 1 &&
          counter_count(city,index,KELP_SHAKE) == 1 && counter_held(city,-1) == number-6);
    if (!grown) fault(3,before[3]);
}

// At 95/900, plot 109 adds a single record. The signed plot stays
// in the fourth word through the upgrade.
static void tenth_suppliers(Cell corner)
{
    CHECK(day_credit(&day,(Payout){.coins=80000}));
    Object site = garden_site();
    move_supplier(corner,(Cell){site.x,site.y},768+215,"BBCa");
    move_supplier(day.extra_plots[104],corner,512+104,"BBCa");
    CityId bar = counter_location(city,47);
    City *stale = NULL;
    FirstDay old;
    uint64_t revision;
    CHECK(city_slot_inspect(&old,path,&revision) == STORY_SAVED && revision);
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    uint8_t prior[LIMIT];
    memcpy(prior,saved,size);
    size_t previous = size, tail = count_at+12+96*16;
    add_plot(400);
    roundtrip("BBCb");
    CHECK(size == previous+16 && !memcmp(saved+tail+16,prior+tail,previous-tail-4));
    CHECK(day.seam_plots.words[1] == (UINT64_C(1)<<40) && city_at(city,corner) == 512+104 &&
          day.kitchen.jobs[209].ticks == old.kitchen.jobs[209].ticks &&
          day.kitchen.jobs[215].ticks == old.kitchen.jobs[215].ticks);
    fault(3,'a');
    fault(3,'c');
    CHECK(!city_slot_delete(path,revision) && !city_slot_update(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    unchanged(saved);
    site = garden_site();
    move_supplier(corner,(Cell){site.x,site.y},512+104,"BBCb");
    for (int i = 0; i < 12; ++i) {
        if (i) add_plot(400);
        CHECK(job_slot(FARM,108+i) == 216+i && job_station(216+i) == FARM &&
              day_start(&day,216+i,i%2 ? FOOD_KELP : TOMATO));
    }
    for (int i = 0; i < 6; ++i) {
        CHECK(job_slot(POTS,54+i) == 228+i && job_station(228+i) == POTS && pot_lot(54+i) == 105+i);
        CHECK(branch_builder_station(101+i) == STATION_COUNT && !branch_builder_number(-101-i));
        plant_pot(54+i);
    }
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind) {
        for (int i = 0; i < 6; ++i) add_tree(kind);
        CHECK(day_trees(&day,kind) == 60 && city_stock_limit(city,&day,tree_defs[kind-APPLE_TREE].food) == 360);
    }
    roundtrip("BBCb");
    CHECK(size == previous+12*16+30*20 && day.city_plots == 108 && day_slots(&day,FARM) == 120 &&
          day_trees(&day,-1) == 240 && day_slots(&day,POTS) == 60 && !city_plot_price(city,&day));
    CHECK(!day_start(&day,234,TOMATO) && !day_start(&day,246,SEA_FLOWER));
    CHECK(city_stock_limit(city,&day,TOMATO) == 1210 && city_stock_limit(city,&day,CUP_CORAL) == 630);
    CHECK(counter_location(city,47) == bar && counter_count(city,47,KELP_SHAKE) == 1 &&
          counter_count(city,42,KELP_SHAKE) == 1 && counter_held(city,-1) == 4);
    check_supplier_records(108,240,54);
    signed_plots(corner,"BBCb",105,216);
    const uint64_t flips = UINT64_C(0xaaaaaaaaaaaa);
    for (int i = 0; i < 6; ++i) signed_pot(corner,"BBCb",105+i,228+i,flips);
    signed_last_tree(corner,"BBCb",239,flips);
}

// The first purchase inserts a zero fifth word before the household counts.
// The signed origin moves from plot 120 to every later plot, then to pots and tree 264.
static void eleventh_suppliers(Cell corner)
{
    CHECK(day_credit(&day,(Payout){.coins=100000}));
    Object site = garden_site();
    move_supplier(corner,(Cell){site.x,site.y},768+239,"BBCc");
    move_supplier(day.extra_plots[116],corner,512+116,"BBCc");
    uint8_t prior[LIMIT];
    memcpy(prior,saved,size);
    size_t previous = size, tail = count_at+12+108*16;
    add_plot(400);
    roundtrip("BBCd");
    CHECK(size == previous+20 && !get32(saved+layout_at+28));
    CHECK(!memcmp(saved+tail+20,prior+tail,previous-tail-4));
    CHECK(city_at(city,corner) == 512+116 && day.seam_plots.words[1] == (UINT64_C(1)<<52));
    for (int v = 'Z'; v <= 'z'; ++v) if (v != 'd') fault(3,v);
    fault(layout_at+28,1);
    site = garden_site();
    move_supplier(corner,(Cell){site.x,site.y},512+116,"BBCd");
    for (int i = 0; i < 12; ++i) {
        if (i) add_plot(400);
        CHECK(job_slot(FARM,120+i) == 234+i && job_station(234+i) == FARM &&
              day_start(&day,234+i,i%2 ? FOOD_KELP : TOMATO));
    }
    for (int i = 0; i < 6; ++i) {
        CHECK(job_slot(POTS,60+i) == 246+i && job_station(246+i) == POTS && pot_lot(60+i) == 111+i);
        CHECK(branch_builder_station(107+i) == STATION_COUNT && !branch_builder_number(-107-i));
        plant_pot(60+i);
    }
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind) {
        for (int i = 0; i < 6; ++i) add_tree(kind);
        CHECK(day_trees(&day,kind) == 66 && city_stock_limit(city,&day,tree_defs[kind-APPLE_TREE].food) == 396);
    }
    city_houses_replan(city);
    roundtrip("BBCd");
    CHECK(size == previous+4+12*16+30*20 && day.city_plots == 120 && day_slots(&day,FARM) == 132 &&
          day_trees(&day,-1) == 264 && day_slots(&day,POTS) == 66 && !city_plot_price(city,&day));
    CHECK(!day_start(&day,252,TOMATO) && !day_start(&day,264,SEA_FLOWER));
    CHECK(city_stock_limit(city,&day,TOMATO) == 1330 && city_stock_limit(city,&day,CUP_CORAL) == 690);
    CHECK(counter_count(city,52,KELP_SHAKE) == 1 && counter_held(city,-1) == 5);
    check_supplier_records(120,264,60);
    signed_plots(corner,"BBCd",117,234);
    const uint64_t flips = UINT64_C(0x2aaaaaaaaaaaaa);
    for (int i = 0; i < 6; ++i) signed_pot(corner,"BBCd",111+i,246+i,flips);
    signed_last_tree(corner,"BBCd",263,flips);
}

// BBCf keeps the BBCd layout and needs no twelfth bar. Start with plot 132 on
// the last BBCd bit, then use that origin for every new plot, pot and tree 288.
static void twelfth_suppliers(Cell corner, const char *before, const uint8_t site[HOME])
{
    int bars = before[3] == 'e' ? 12 : 11;
    CHECK(city_locations(city,SHAKE_BAR,true) == bars && counter_held(city,-1) == bars-6);
    CHECK(day_credit(&day,(Payout){.coins=60000}));
    Object space = garden_site();
    move_supplier(corner,(Cell){space.x,space.y},1063,before);
    move_supplier(day.extra_plots[128],corner,512+128,before);
    fault(3,'f'); // Eligibility alone does not justify the new version.
    City *stale = NULL;
    FirstDay old;
    uint64_t revision;
    CHECK(city_slot_inspect(&old,path,&revision) == STORY_SAVED && revision);
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    uint8_t prior[LIMIT], story[DAY_SAVE_BYTES];
    memcpy(prior,saved,size);
    size_t previous = size, plots = count_at+12, tail = plots+120*16;
    add_plot(400);
    roundtrip("BBCf");
    // Only the version, the purse and the plot count change before the new record.
    FirstDay paid = old;
    paid.kitchen.coins -= 400;
    CHECK(day_encode(&paid,story) == layout_at-HEADER && !memcmp(saved+HEADER,story,layout_at-HEADER));
    CHECK(size == previous+16 && plots == count_at+12 && !memcmp(saved+4,prior+4,HEADER-4) &&
          !memcmp(saved+layout_at,prior+layout_at,count_at+8-layout_at) && get32(saved+count_at+8) == 121 &&
          !memcmp(saved+plots,prior+plots,120*16) && !memcmp(saved+tail+16,prior+tail,previous-tail-4));
    CHECK(day.seam_plots.words[2] == 1 && city_at(city,corner) == 512+128);
    for (int v = 'Z'; v <= 'z'; ++v) if (v != 'f') fault(3,v);
    fault(layout_at+28,0);
    fault(layout_at+28,3); // Plot 133 has an ordinary origin.
    fault(layout_at+28,5); // Plot 134 has not been bought.
    reject_shortfall(115,1100,site);
    CHECK(!city_slot_delete(path,revision) && !city_slot_update(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    unchanged(saved);
    space = garden_site();
    move_supplier(corner,(Cell){space.x,space.y},512+128,"BBCf");
    for (int i = 0; i < 12; ++i) {
        if (i) add_plot(400);
        CHECK(job_slot(FARM,132+i) == 252+i && job_station(252+i) == FARM &&
              day_start(&day,252+i,i%2 ? FOOD_KELP : TOMATO));
    }
    for (int i = 0; i < 6; ++i) {
        CHECK(job_slot(POTS,66+i) == 264+i && job_station(264+i) == POTS && pot_lot(66+i) == 117+i);
        CHECK(branch_builder_station(118+i) == STATION_COUNT && !branch_builder_number(-118-i));
        plant_pot(66+i);
    }
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind) {
        for (int i = 0; i < 6; ++i) add_tree(kind);
        CHECK(day_trees(&day,kind) == 72 && city_stock_limit(city,&day,tree_defs[kind-APPLE_TREE].food) == 432);
    }
    city_houses_replan(city);
    roundtrip("BBCf");
    CHECK(size == previous+12*16+30*20 && day.city_plots == 132 && day_slots(&day,FARM) == 144 &&
          day_trees(&day,-1) == 288 && day_slots(&day,POTS) == 72 && !city_plot_price(city,&day));
    CHECK(job_slot(FARM,144) == -1 && job_slot(POTS,72) == -1 && pot_lot(72) == -1);
    CHECK(city_stock_limit(city,&day,TOMATO) == 1450 && city_stock_limit(city,&day,CUP_CORAL) == 750);
    CHECK(city_locations(city,SHAKE_BAR,true) == bars && counter_held(city,-1) == bars-6);
    check_supplier_records(132,288,66);
    signed_plots(corner,"BBCf",129,252);
    const uint64_t flips = UINT64_C(0xaaaaaaaaaaaaaaa);
    for (int i = 0; i < 6; ++i) signed_pot(corner,"BBCf",117+i,264+i,flips);
    signed_last_tree(corner,"BBCf",287,flips);
    later_supplier_harvests("BBCf",252,287,1450,750,432);
}

static void full_suppliers(void)
{
    mixed_garden(true);
    more_homes(45,400,false);
    CHECK(day_credit(&day,(Payout){.coins=200000}));
    CHECK(city_branch_buy(city,&town,SHAKE_BAR,5,(Cell){9,24},0));
    for (int i = 0; i < 12; ++i) {
        CHECK(job_slot(POTS,12+i) == 114+i);
        plant_pot(12+i);
    }
    roundtrip("BBCP");
    fault(3,'Q');
    size_t previous = size;
    // Distinguish the old running jobs from the new ones at the boundary.
    day_elapsed(&day,day.saved_at+1);
    for (int i = 0; i < 12; ++i) {
        add_plot(400);
        CHECK(job_slot(FARM,48+i) == 126+i && day_start(&day,126+i,i%2 ? FOOD_KELP : POTATO));
        if (!i) {
            roundtrip("BBCQ");
            CHECK(size == previous+16);
            fault(3,'P'); // Even a valid fifth site cannot hide the extra plot.
        }
    }
    for (int i = 0; i < 6; ++i) {
        CHECK(pot_lot(24+i) == 75+i && job_slot(POTS,24+i) == 138+i);
        plant_pot(24+i);
    }
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind)
        while (day_trees(&day,kind) < 30) add_tree(kind);
    Cell corner = open_corner(), plot = day.extra_plots[56], pot = day.lots[80];
    FruitTree lime = day.trees[119];
    move_supplier(plot,corner,512+56,"BBCQ");
    CHECK(day.seam_plots.words[0] == (UINT64_C(1)<<56) && day_slots(&day,FARM) == 60 &&
          day_slots(&day,POTS) == 30 && day_trees(&day,-1) == 120);
    CHECK(day.kitchen.jobs[113].ticks == 540*SIM_HZ-40 && day.kitchen.jobs[125].ticks == 900*SIM_HZ-20);
    size_t orchard = count_at+12+48*16, pots = orchard+4+96*20;
    fault(layout_at+16,0);
    fault(count_at+8,49);
    fault(orchard-8,CUP_CORAL);
    fault(orchard,121);
    fault(orchard+4,LIME_TREE); // 31 limes with 120 total trees.
    fault(pots-4,7);
    fault(pots,25);
    fault(pots+4+23*20+8,2);
    fault(pots+4+23*20+12,FOOD_KELP);
    move_supplier(corner,plot,512+56,"BBCQ");
    move_supplier(pot,corner,256+80,"BBCQ");
    CHECK(!day.seam_plots.words[0] && !day_seam_word(&day) && late_pots(day.pot_seams) == (1u<<17) &&
          late_pots(day.pot_flips) == 0x2aaaa && day_pot_at(&day,corner) == 29);
    move_supplier(corner,pot,256+80,"BBCQ");
    move_supplier((Cell){lime.x,lime.y},corner,768+119,"BBCQ");
    CHECK(!plot_mask_any(day.pot_seams) && day_tree_at(&day,corner) == 119 &&
          day.trees[119].yield == lime.yield && day.trees[119].ticks == lime.ticks);
    CityRecord order;
    CHECK(city_get(city,1280+137,&order) && order.type == CITY_ORDER &&
          order.order.kitchen == city_at(city,plot) && order.order.job.food == FOOD_KELP &&
          order.order.job.ticks == 540*SIM_HZ);
    CHECK(city_get(city,1280+143,&order) && order.type == CITY_ORDER &&
          order.order.kitchen == city_at(city,pot) && order.order.job.food == CUP_CORAL &&
          order.order.job.ticks == 900*SIM_HZ);
    city_houses_away(city,lime.ticks/20,true);
    day_elapsed(&day,day.saved_at+lime.ticks/20);
    roundtrip("BBCQ");
    CHECK(city_locations(city,SHAKE_BAR,false) == 5);
    CHECK(city_original_collect(city,&day,137) && city_original_collect(city,&day,143) &&
          city_harvest_tree(city,&day,119));
    roundtrip("BBCQ");
    CHECK(!city_original_collect(city,&day,137) && !city_original_collect(city,&day,143) &&
          !city_harvest_tree(city,&day,119) && day.trees[119].ticks == lime.ticks);
    move_supplier(corner,(Cell){lime.x,lime.y},768+119,"BBCQ");
    migrate_suppliers(corner);
    signed_suppliers(corner);
    supplier_harvests();
    CityId bar = seventh_bar(corner);
    seventh_suppliers(corner,bar);
    check_supplier_records(72,168,36);
    signed_plots(corner,"BBCV",69,162);
    signed_pot(corner,"BBCV",92,179,0x2aaaaaaa);
    signed_last_tree(corner,"BBCV",167,0x2aaaaaaa);
    seventh_supplier_harvests(bar);
    eighth_bar(corner,bar);
    eighth_suppliers(corner);
    later_supplier_harvests("BBCX",180,191,970,510,288);
    ninth_bar(corner);
    ninth_suppliers(corner);
    later_supplier_harvests("BBCZ",198,215,1090,570,324);
    uint8_t site[HOME], prior[LIMIT];
    later_permit(10,site);
    later_bar(corner,10,site);
    tenth_suppliers(corner);
    later_supplier_harvests("BBCb",216,239,1210,630,360);
    later_permit(11,site);
    later_bar(corner,11,site);
    eleventh_suppliers(corner);
    later_supplier_harvests("BBCd",234,263,1330,690,396);

    // At 115/1,100 open the twelfth bar and then grow. Go back to the same
    // BBCd save and buy the suppliers first.
    later_permit(12,site);
    size_t before = size;
    memcpy(prior,saved,before);
    later_bar(corner,12,site);
    twelfth_suppliers(corner,"BBCe",site);
    write_file(prior,before);
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
    twelfth_suppliers(corner,"BBCd",site);
    later_bar(corner,12,site);
    teardown();
}

// One production hour from the first harvest. The starting eight kelp
// buffer the gap between each three-minute batch and ten-minute harvest.
// Collect immediately; sell shakes to keep pantry space out of the result.
static void four_blenders(int plots, bool fast)
{
    setup();
    story_gardens();
    if (plots > 18) garden_permit();
    while (day_slots(&day,FARM) < plots) add_plot(city_plot_price(city,&day));
    CityId bar = city_branch_buy(city,&town,SHAKE_BAR,2,(Cell){9,28},1);
    CHECK(bar);
    city_houses_away(city,branch_duration(SHAKE_BAR),false);
    int minute = (fast ? 3 : 60)*SIM_HZ;
    for (int i = 0; i < plots; ++i) CHECK(day_start(&day,job_slot(FARM,i),FOOD_KELP));
    CHECK(day_production_step(&day,10*minute,fast));
    for (int m = 0; m <= 60; ++m) {
        if (m % 10 == 0 && m < 60) {
            for (int i = 0; i < plots; ++i) {
                int slot = job_slot(FARM,i);
                CHECK(city_original_collect(city,&day,slot));
                if (m < 50) CHECK(day_start(&day,slot,FOOD_KELP));
            }
        }
        for (int i = 0; i < 2; ++i) {
            int slot = job_slot(SHAKE_BAR,i);
            city_original_collect(city,&day,slot);
            branch_collect(city,bar,i);
            if (m < 60) {
                day_start(&day,slot,KELP_SHAKE);
                branch_start(city,bar,i,KELP_SHAKE);
            }
        }
        int ready = day.kitchen.stock[KELP_SHAKE];
        if (ready) CHECK(day_sell(&day,KELP_SHAKE,ready));
        if (m == 30) roundtrip(plots == 12 ? "BBC8" : plots <= 18 ? "BBC9" : "BBCG");
        if (m == 60) break;
        day_production_step(&day,minute,fast);
        city_branches_step(city,minute,fast);
    }
    CHECK(day.shakes_made == (plots == 12 ? 76 : 80));
    CHECK(day.kitchen.stock[FOOD_KELP] == 8+12*plots-2*day.shakes_made);
    CHECK(day_valid(&day) && !day.shakes_served && !day.kelp_reward);
    teardown();
}

// Three civilian tastings, two for Dave and three portions still in town.
// The counter owns its portion even after the street pickup is saved.
static void street_shakes(void)
{
    CHECK(counter_change(city,COUNTER_SHAKE,KELP_SHAKE,1));
    CHECK(day.kitchen.stock[KELP_SHAKE] == 2 && day.shakes_made == 8);
    Cell at = {15,20};
    CHECK(drop_offer(&day,&town,city,at,11,0));
    day.drops[0].item = KELP_SHAKE;
    roundtrip("BBCC");
    int paid;
    CHECK(drop_claim(&day,city,11,&paid) && paid == KELP_SHAKE);
    CHECK(day.shakes_made == 8 && day.kelp_harvests == 8 && day.kitchen.stock[KELP_SHAKE] == 3);
    CHECK(counter_held(city,KELP_SHAKE) == 1 && day.shakes_served == 2 && city_served(city) == 53);
    roundtrip("BBCC");
    CHECK(day.supply.shakes == 1 && counter_held(city,KELP_SHAKE) == 1);
    for (int id = 13; id < 15; ++id) {
        CHECK(drop_offer(&day,&town,city,at,id,0));
        day.drops[0].item = FOOD_KELP;
        CHECK(drop_claim(&day,city,id,&paid) && paid == FOOD_KELP);
    }
    CityId bar = city->branches[0].id;
    CHECK(branch_start(city,bar,0,KELP_SHAKE));
    roundtrip("BBCC");
    CHECK(day.supply.kelp == 2 && day.shakes_made == 8 && day.kelp_harvests == 8);
    city_branches_step(city,180*SIM_HZ,false);
    CHECK(branch_collect(city,bar,0));
    roundtrip("BBCC");
    CHECK(day.shakes_made == 9 && day.kelp_harvests == 8);

    // At capacity, putting one serving on display doesn't make room.
    int limit = city_stock_limit(city,&day,BURGER);
    day.kitchen.stock[BURGER] = limit;
    CHECK(counter_change(city,COUNTER_GRILL,BURGER,1));
    CHECK(drop_offer(&day,&town,city,at,12,0));
    day.drops[0].item = BURGER;
    roundtrip("BBCC");
    int coins = day.kitchen.coins;
    CHECK(drop_claim(&day,city,12,&paid) && paid == DROP_COINS && day.kitchen.coins == coins+10);
    CHECK(counter_change(city,COUNTER_GRILL,BURGER,-1) && day.kitchen.stock[BURGER] == limit);
    roundtrip("BBCC");
}

static void personal_tastings(bool garden)
{
    setup();
    day.kelp_harvests = 8;
    day.kitchen.stock[FOOD_KELP] = 16;
    if (garden) {
        add_plot(25);
        add_plot(50);
        add_plot(400);
    }
    CityId bar = city_branch_buy(city,&town,SHAKE_BAR,2,(Cell){9,28},1);
    CHECK(bar);
    city_houses_away(city,branch_duration(SHAKE_BAR),false);
    for (int batch = 0; batch < 2; ++batch) {
        for (int i = 0; i < 2; ++i) {
            CHECK(day_start(&day,job_slot(SHAKE_BAR,i),KELP_SHAKE));
            CHECK(branch_start(city,bar,i,KELP_SHAKE));
        }
        city_branches_step(city,180*SIM_HZ,false);
        day_advance(&day,180*SIM_HZ,false);
        for (int i = 0; i < 2; ++i) {
            CHECK(city_original_collect(city,&day,job_slot(SHAKE_BAR,i)));
            CHECK(branch_collect(city,bar,i));
        }
    }
    CHECK(day.shakes_made == 8 && !day.kitchen.stock[FOOD_KELP]);
    city_street_step(city,HOUSE_DOOR+1,false);
    CityHome *a = &city->homes[0], *b = &city->homes[1];
    CHECK(civilian_hungry(a) && civilian_hungry(b));
    int meal = a->wish.food;
    a->wish.food = KELP_SHAKE;
    CHECK(!city_deliver(city,a->fish,a->wish.offer,KELP_SHAKE,NULL));
    a->wish.food = meal;
    for (int i = 0; i < 2; ++i) {
        Wish *w = &day.wishes[DAVE];
        day_advance(&day,w->wait,false);
        w->food = KELP_SHAKE;
        CHECK(day_deliver(&day,DAVE,w->served,NULL) && day_valid(&day));
    }
    CHECK(day.kelp_furry && day.shakes_served == 2 && !day_kelp_ready(&day));
    a->wish.food = b->wish.food = KELP_SHAKE;
    CityId first = a->fish, second = b->fish;
    uint64_t offer = a->wish.offer;
    CHECK(city_deliver(city,first,offer,KELP_SHAKE,NULL));
    CHECK(a->wish.shake_window == SHAKE_WINDOW && a->wish.shakes == 1 && !b->wish.shakes);
    CHECK(!city_deliver(city,first,offer,KELP_SHAKE,NULL));
    roundtrip("BBCA");
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    a = &city->homes[0];
    b = &city->homes[1];
    CHECK(a->wish.shake_window == SHAKE_WINDOW && a->wish.eating == CIVILIAN_MEAL_TICKS);
    CHECK(city_deliver(city,second,b->wish.offer,KELP_SHAKE,NULL));
    int elapsed = (a->wish.wait+19)/20;
    city_wishes_step(city,elapsed,true);
    CHECK(a->wish.shake_window == SHAKE_WINDOW-elapsed && !a->wish.eating && !a->wish.wait);
    CHECK(a->wish.food == KELP_SHAKE && city_deliver(city,first,a->wish.offer,KELP_SHAKE,NULL));
    CHECK(a->wish.fur_ticks == FUR_TICKS && !a->wish.shake_window && a->wish.shakes == 2);
    CHECK(!b->wish.fur_ticks && b->wish.shake_window == SHAKE_WINDOW-elapsed);
    CHECK(day.shakes_served == 2 && day.kitchen.stock[KELP_SHAKE] == 3 && city_served(city) == 53);
    city_wishes_step(city,5,true);
    city_houses_away(city,SHAKE_WINDOW,false);
    roundtrip("BBCA");
    CHECK(!city_slot_save(stale,path));
    unchanged(saved);

    // Keep every delivery and offer current; rewind only one active timer.
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    ++stale->homes[1].wish.shake_window;
    CHECK(stale->homes[1].wish.shakes == 1 && city_wish_valid(&old,&stale->homes[1]));
    CHECK(!city_slot_save(stale,path));
    unchanged(saved);

    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    ++stale->homes[0].wish.fur_ticks;
    CHECK(stale->homes[0].wish.shakes == 2 && city_wish_valid(&old,&stale->homes[0]));
    CHECK(!city_slot_save(stale,path));
    unchanged(saved);
    city_free(stale);
    size_t counters = shops+BRANCH;
    fault(3,'9');
    fault(counters,3); // More shakes than the town collected.
    fault(counters,1); // Fur cannot follow a single drink.
    fault(counters+4,1);
    fault(counters+8,FUR_TICKS+1);
    fault(counters+16,SHAKE_WINDOW+1);
    if (!garden) fault(count_at+12,1); // Unused garden tail.
    CHECK(city_address(city,first)->wish.fur_ticks == FUR_TICKS-5);
    CHECK(city_address(city,second)->wish.shake_window == SHAKE_WINDOW-elapsed-5);
    CHECK(!day_kelp_claim(&day,NULL));
    day_advance(&day,FUR_TICKS,false);
    CHECK(day_kelp_claim(&day,NULL) && !day_kelp_claim(&day,NULL));
    city_wishes_step(city,FUR_TICKS-6,true);
    CHECK(city_address(city,first)->wish.fur_ticks == 1);
    city_wishes_step(city,1,false);
    CHECK(!city_address(city,first)->wish.fur_ticks);
    roundtrip("BBCA");
    CHECK(!day_kelp_claim(&day,NULL) && day.shakes_served == 2);
    if (!garden) street_shakes();
    teardown();
}

int main(void)
{
    shake_only();
    purchase(GRILL);
    purchase(SHAKE_BAR);
    garden_saves();
    larger_garden();
    larger_orchard();
    for (int i = 0; i < TREE_TYPES; ++i) orchard_gates(APPLE_TREE+i);
    full_orchard();
    signed_garden();
    const SupplierGate gates[] = {
        {45,400,36,24,126,FESTIVAL_HEADER,NULL,"BBCQ"},
        {55,500,48,30,144,8,"BBCQ","BBCT"},
        {65,600,60,36,162,0,"BBCT","BBCV"},
        {75,700,72,42,180,0,"BBCV","BBCX"},
        {85,800,84,48,198,4,"BBCX","BBCZ"},
        {95,900,96,54,216,0,"BBCZ","BBCb"},
        {105,1000,108,60,234,4,"BBCb","BBCd"},
        {115,1100,120,66,252,0,"BBCd","BBCf"}
    };
    for (size_t g = 0; g < sizeof gates/sizeof *gates; ++g) {
        supplier_gate(GARDEN,gates[g]);
        supplier_gate(FLOWER_POT,gates[g]);
        for (int i = 0; i < TREE_TYPES; ++i) supplier_gate(APPLE_TREE+i,gates[g]);
    }
    full_suppliers();
    for (int fast = 0; fast <= 1; ++fast) {
        garden_and_pots(fast);
        four_blenders(12,fast);
        four_blenders(14,fast);
        four_blenders(18,fast);
        four_blenders(24,fast);
    }
    personal_tastings(false);
    personal_tastings(true);
    return 0;
}
