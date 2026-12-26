/* HEX-577 / HEX-579: one live second grill, sharing permanent IDs with homes. */
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/level.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { HEADER = 44, HOME = 84, WISH = 44, BRANCH = 100, LIMIT = DAY_SAVE_BYTES+2048 };
static const char path[] = "branch-save-test.town1";
static const uint64_t seed = UINT64_C(0x76543210fedcba98);
static FirstDay day;
static Town town;
static City *city;
static CityId grill;

static CityId buy_home(void)
{
    for (int y = TOWN_SIZE-2; y >= 0; --y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Cell at = {x,y};
            if (city_house_check(city,&town,at,0,0) == PLACE_OK)
                return city_house_buy(city,&town,at,0);
        }
    return 0;
}

static void setup(void)
{
    day_init(&day);
    day.sectors = 0xffff;
    day.kitchen.xp = passport_xp(PASSPORT_LAST);
    day.kitchen.coins = 200000;
    day.jelly = 100;
    CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    day.harvests = 63;
    day.kitchen.stock[BURGER] = 4;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,20,21}) && day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}) && day_clear(&day,(Cell){26,9},0));
    const Object sites[] = {
        {JAIL,9,9}, {MOAI,10,1}, {ROCK_HOME,15,1}, {NET_STORE,12,5}, {GOO_SIGN,16,4},
        {CINEMA,23,17}, {JUDY_HOME,0,0}, {HARRY_HOME,2,0}, {TREEDOME,18,0},
        {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9},
        {PUFF_HOME,0,16}, {MUSEUM,0,20}, {CHUM_BUCKET,0,29}
    };
    for (size_t i = 0; i < sizeof sites/sizeof sites[0]; ++i) CHECK(day_build(&day,&town,sites[i]));
    day.larry_met = 1;
    CHECK(day_build(&day,&town,(Object){GYM,0,25}));
    CHECK(day_welcome_gene(&day) && day_welcome_neptune(&day) && passport_claim(&day,PASSPORT_LAST,NULL));
    day.saved_at = 1800000000LL*SIM_HZ;
    day.saved_fast = true;
    // Even a lone site in the last word requires City records.
    day.branch_sites = branch_site_bit(PERFUMERY,BRANCH_LIMIT);
    CHECK(day_valid(&day) && !day_save(&day,path));
    day.branch_sites = (BranchSites){0};
    CHECK(day_save_slot(&day,path,true) && city_slot_load(&city,path,seed));
    CHECK(city_attach(city,&day) && day_town(&day,&town));

    // Keep a gap from old, removed records and exercise both words of each ID.
    city->next_id = UINT64_C(0x100001234);
    for (int i = 0; i < 5; ++i) {
        CHECK(buy_home());
        city_houses_away(city,HOUSE_BUILD,false);
    }
    city_houses_step(city,HOUSE_DOOR,false);
    city_wishes_init(city);
    const CityHome *h = city_home(city,0);
    for (int i = 0; i < 20; ++i) {
        CHECK(civilian_hungry(h));
        ++day.kitchen.stock[h->wish.food];
        CHECK(city_deliver(city,h->fish,h->wish.offer,h->wish.food,NULL));
        city_wishes_step(city,h->wish.wait,false);
    }
    CHECK(city_occupied_homes(city) == 5 && city_served(city) == 20);
    CHECK(city_allowance(city_progress(city),GRILL) == 2 && city_slot_save(city,path));
}

static size_t read_file(uint8_t data[LIMIT])
{
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t size = fread(data,1,LIMIT,f);
    CHECK(feof(f) && !ferror(f) && !fclose(f));
    return size;
}

static void write_file(const uint8_t *data, size_t size)
{
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,size,f) == size && !fclose(f));
}

static void unchanged(const uint8_t *data, size_t size)
{
    uint8_t disk[LIMIT];
    CHECK(read_file(disk) == size && !memcmp(data,disk,size));
}

static uint64_t get64(const uint8_t *p)
{
    uint64_t value = 0;
    for (int i = 0; i < 8; ++i) value |= (uint64_t)p[i] << (8*i);
    return value;
}

static void roundtrip(void)
{
    CHECK(city_branch_count(city) == 1 && city_branch(city,0) &&
          city_location(city,grill) == city_branch(city,0));
    CityBranch before = *city_branch(city,0);
    CityId next = city->next_id;
    size_t homes = city_home_count(city);
    uint8_t data[LIMIT], image[DAY_SAVE_BYTES];
    size_t bytes = day_encode(&day,image);
    CHECK(bytes && city_slot_save(city,path));
    size_t size = read_file(data), counts = HEADER+bytes+16;
    CHECK(size == counts+20+89*day.outer_parcels+homes*(HOME+WISH+1)+BRANCH+4);
    CHECK(!memcmp(data,"BBC7",4) && !memcmp(data+HEADER,image,bytes));
    CHECK(get64(data+20) == next && get64(data+counts) == homes && get64(data+counts+8) == 1);
    size_t record = size-4-BRANCH;
    CHECK(get64(data+record) == grill);
    for (size_t i = 0; i < homes; ++i) CHECK(data[record-homes+i] == city_home(city,i)->look);

    FirstDay summary;
    CHECK(city_slot_summary(&summary,path) && summary.kitchen.coins == day.kitchen.coins);
    CHECK(summary.jelly == day.jelly && summary.saved_at == day.saved_at && summary.saved_fast);
    CHECK(summary.outer_parcels == day.outer_parcels && summary.signed_layout == (day.outer_parcels > 0));
    CHECK(city_slot_load(&city,path,0) && city_seed(city) == seed && city->next_id == next);
    CHECK(city_attach(city,&day) && day_town(&day,&town) && city_home_count(city) == homes);
    CHECK(city_served(city) == 20 && city_branch_count(city) == 1);
    const CityBranch *b = city_location(city,grill);
    CHECK(b && b == city_branch(city,0) && b->id == grill && b->station == GRILL && b->number == 2);
    CHECK(b->at.x == before.at.x && b->at.y == before.at.y && b->facing == before.facing);
    CHECK(city_at(city,b->at) == grill && b->construction == before.construction);
    CHECK(b->boost == before.boost && b->slots == before.slots && b->opening == before.opening);
    for (int i = 0; i < BRANCH_JOB_COUNT; ++i)
        CHECK(b->jobs[i].food == before.jobs[i].food && b->jobs[i].ticks == before.jobs[i].ticks);
    CHECK(city_slot_save(city,path));
    unchanged(data,size);
}

static void purchase(void)
{
    uint8_t data[LIMIT];
    CHECK(read_file(data) > HEADER && !memcmp(data,"BBC6",4));
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    int coins = day.kitchen.coins;
    for (int y = 0; y < TOWN_SIZE && !grill; ++y)
        for (int x = 0; x < TOWN_SIZE && !grill; ++x) {
            Cell at = {x,y};
            if (city_branch_check(city,&town,GRILL,at,1,0) == PLACE_OK)
                grill = city_branch_buy(city,&town,GRILL,2,at,1);
        }
    CHECK(grill == city_home(city,4)->fish+1 && day.kitchen.coins == coins-SECOND_GRILL_PRICE);
    city_branches_step(city,37,false);
    CHECK(city_location(city,grill)->construction == SECOND_GRILL_BUILD-37);
    roundtrip(); // The branch is the newest permanent ID.
    CHECK(city_send_builder(city,grill) && !city_send_builder(city,grill));
    roundtrip();
    CHECK(day.builder == -GRILL_BUILDER);
    day.builder = GRILL_BUILDER;
    roundtrip();
    CHECK(day.builder == GRILL_BUILDER);
    const CityBranch *site = city_location(city,grill);
    CHECK(city_branch_move(city,&town,grill,site->at,site->facing));
    CHECK(day.builder == GRILL_BUILDER);
    city_houses_away(city,7,false);
    CHECK(city_location(city,grill)->construction == SECOND_GRILL_BUILD-51);
    roundtrip();
    size_t size = read_file(data);
    CHECK(!city_slot_save(stale,path) && !day_save_slot(&old,path,false));
    city_free(stale);
    unchanged(data,size);

    city_branches_step(city,SECOND_GRILL_BUILD-37,false);
    CHECK(!city_location(city,grill)->construction && city_location(city,grill)->opening);
    CHECK(!day.builder && !branch_sites_any(day.branch_sites));
    roundtrip();
    CHECK(city_branch_welcome(city,grill));
    roundtrip();
    city->branches[0].opening = true;
    CHECK(!city_slot_save(city,path)); // A stale autosave cannot replay the welcome.
    city->branches[0].opening = false;
    CHECK(buy_home() == grill+1);
    roundtrip(); // Later homes sort ahead of the branch on disk.
    CHECK(!city_location(city,grill)->opening && city_home(city,5)->id == grill+1);
    CHECK(city->next_id == grill+3);
}

static void production(void)
{
    int original = job_slot(GRILL,0), ticks = day_recipe_ticks(&day,PATTY);
    CHECK(day_start(&day,original,PATTY) && branch_start(city,grill,0,PATTY));
    CHECK(branch_boost(city,grill,5));
    city_houses_away(city,3,true);
    CHECK(city->branches[0].jobs[0].ticks == ticks-120);
    CHECK(city->branches[0].boost == 300*SIM_HZ-3 && !day.boost[GRILL]);
    roundtrip();
    CHECK(day.kitchen.jobs[original].ticks == ticks);
    CHECK(city_branches_step(city,ticks,false));
    CHECK(!city->branches[0].jobs[0].ticks && city->branches[0].jobs[0].food == PATTY);
    CHECK(branch_start(city,grill,1,PATTY));
    city_branches_step(city,7,false);
    CHECK(city->branches[0].jobs[1].ticks == ticks-14);
    roundtrip();
    CHECK(city->branches[0].boost == 300*SIM_HZ-10-ticks);

    CityQuote q;
    CHECK(city_quote(city,(Cell){-1,0},&q) && city_purchase(city,q));
    for (int y = 0; y < DAY_EDGE; ++y)
        for (int x = -DAY_EDGE; x < 0; ++x)
            if (city_obstacle(city,(Cell){x,y})) {
                CHECK(city_clear(city,(Cell){x,y},0));
                day.outer_cleared = true;
            }
    CHECK(city_branch_move(city,&town,grill,(Cell){-8,1},3));
    roundtrip();
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static void reject(uint8_t *data, size_t size, bool resign)
{
    if (resign) {
        uint32_t hash = 2166136261u;
        for (size_t i = 0; i < size-4; ++i) hash = (hash ^ data[i])*16777619u;
        put32(data+size-4,hash);
    }
    write_file(data,size);
    City *before = city;
    FirstDay summary = {.name="keep"};
    CHECK(!city_slot_summary(&summary,path) && !strcmp(summary.name,"keep"));
    CHECK(!city_slot_load(&city,path,1) && city == before && city_story(city) == &day);
    CHECK(!city_slot_save(city,path));
    unchanged(data,size);
}

static void malformed(void)
{
    uint8_t data[LIMIT], bad[LIMIT];
    size_t size = read_file(data), count = HEADER+day_encode(&day,bad)+24;
    size_t b = size-4-BRANCH, looks = b-city_home_count(city), wishes = looks-city_home_count(city)*WISH;
    const struct { size_t at; uint32_t value; } faults[] = {
        {20,(uint32_t)city->next_id+1}, {24,0}, {count-4,UINT32_MAX},
        {count,0}, {count,2}, {count+4,UINT32_MAX},
        {wishes+36,19}, // A valid meal count, below the second grill's unlock.
        {wishes+28,WISH_TICKS}, {b,(uint32_t)city_home(city,0)->id},
        {b,(uint32_t)city_home(city,5)->fish}, {b,(uint32_t)city->next_id}, {b+4,UINT32_MAX},
        {b+8,OVEN}, {b+8,UINT32_MAX}, {b+12,1}, {b+12,3},
        {b+16,INT32_MAX}, {b+20,(uint32_t)INT32_MIN}, {b+24,4},
        {b+28,SECOND_GRILL_BUILD+1}, {b+28,1}, {b+32,BOOST_MAX_TICKS+1},
        {b+36,0}, {b+36,BRANCH_JOB_COUNT+1}, {b+40,2},
        {b+44,TOMATO}, {b+44,FOOD_COUNT}, {b+48,UINT32_MAX},
        {b+52,UINT32_MAX}, {b+56,INT32_MAX}, {b+BRANCH-4,1}
    };
    for (size_t i = 0; i < sizeof faults/sizeof faults[0]; ++i) {
        memcpy(bad,data,size);
        put32(bad+faults[i].at,faults[i].value);
        reject(bad,size,true);
    }
    memcpy(bad,data,size);
    bad[looks] = CIVILIAN_LOOKS;
    reject(bad,size,true);
    memcpy(bad,data,size);
    put32(bad+b+16,(uint32_t)city_home(city,0)->at.x);
    put32(bad+b+20,(uint32_t)city_home(city,0)->at.y);
    reject(bad,size,true);
    // Both ends of this walk are clear until the final branch is indexed.
    size_t home = wishes-city_home_count(city)*HOME;
    memcpy(bad,data,size);
    memcpy(bad+home+56,data+b+16,8);
    memcpy(bad+home+64,data+b+16,8);
    reject(bad,size,true);
    reject(data,count+7,false);
    reject(data,b+BRANCH-1,false);
    reject(data,size-1,false);
    data[size] = 0;
    reject(data,size+1,false);
    memcpy(bad,data,size);
    bad[b+32] ^= 1; // Still a legal boost, wrong checksum.
    reject(bad,size,false);
    write_file(data,size);

    CityBranch saved = city->branches[0];
    city->branches[0].jobs[1].food = TOMATO;
    CHECK(!city_slot_save(city,path));
    city->branches[0] = saved;
    city->branches[0].id = city_home(city,5)->fish;
    CHECK(!city_slot_save(city,path));
    city->branches[0] = saved;
    city->branch_count = 2;
    CHECK(!city_slot_save(city,path));
    city->branch_count = 1;
    ++city->next_id;
    CHECK(!city_slot_save(city,path));
    --city->next_id;
    branch_site_set(&day.branch_sites,PERFUMERY,BRANCH_LIMIT,true);
    CHECK(!city_slot_save(city,path)); // No corresponding construction record.
    branch_site_set(&day.branch_sites,PERFUMERY,BRANCH_LIMIT,false);
    unchanged(data,size);
    CHECK(branch_collect(city,grill,0));
    roundtrip();
    CHECK(!branch_collect(city,grill,0));
}

int main(void)
{
    setup();
    purchase();
    production();
    malformed();
    city_free(city);
    CHECK(!remove(path));
    return 0;
}
