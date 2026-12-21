/* HEX-589: a counter owns each portion from stocking through the last hop. */
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/level.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __linux__
#include <signal.h>
#include <sys/resource.h>
#endif

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { HEADER = 44, PORTION = 20, COUNTERS = 8*PORTION, LIMIT = DAY_SAVE_BYTES+2048 };
static const char path[] = "counter-save-test.town1";
static FirstDay day;
static Town town;
static City *city;
static CityId original, second;
static uint8_t saved[LIMIT];
static size_t size;

static void resume(void)
{
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
    CHECK(counter_location(city,1) == original && counter_location(city,2) == second);
    CHECK(city_at(city,day.opening[0]) == original && city_at(city,city_second(city,GRILL)->at) == second);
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
    day.kitchen.stock[BURGER] = 21;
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
    day.kelp_harvests = 4;
    day.kitchen.stock[FOOD_KELP] = 8;
    day.kitchen.stock[POTATO] = 10;
    day.kitchen.stock[SALAD] = 20;
    day.kitchen.stock[TOAST] = 1;
    day.wishes[KRABS].food = TOAST;
    CHECK(day_deliver(&day,KRABS,0,NULL) && day_recipe(&day,KELP_FRIES));
    CHECK(day_build(&day,&town,(Object){GYM,0,25}) && day_build(&day,&town,(Object){KELPSHAKE,5,0}));
    CHECK(day_welcome_gene(&day) && day_welcome_neptune(&day) && passport_claim(&day,PASSPORT_LAST,NULL));
    CHECK(day_save_slot(&day,path,true) && city_slot_load(&city,path,15) && city_attach(city,&day));
    CHECK(!city->has_slot_hash); // The first expanded save migrates a plain Story.

    // Both halves of IDs and offers must survive loading.
    city->next_id = UINT64_C(0x100001234);
    for (int i = 0; i < 5; ++i) {
        CHECK(city_house_buy(city,&town,(Cell){3+3*i,33},0));
        city_houses_away(city,HOUSE_BUILD,false);
    }
    city_street_step(city,HOUSE_DOOR,false);
    const CityHome *h = city_home(city,0);
    for (int i = 0; i < 20; ++i) {
        ++day.kitchen.stock[h->wish.food];
        CHECK(city_deliver(city,h->fish,h->wish.offer,h->wish.food,NULL));
        city_wishes_step(city,h->wish.wait,false);
    }
    CHECK(city_served(city) == 20);
    second = city_branch_buy(city,&town,GRILL,2,(Cell){9,28},1);
    CHECK(second && city_branches_step(city,SECOND_GRILL_BUILD,false));
    CHECK(city_branch_welcome(city,second) && counter_open(city));
    original = counter_location(city,1);
    CHECK(original && original != second);
    for (size_t i = 0; i < city_home_count(city); ++i) {
        CivilianWish *w = &city->homes[i].wish;
        w->offer += UINT64_C(0x200000000);
        w->food = w->excluded == BURGER ? SALAD : BURGER;
    }
}

static size_t read_file(uint8_t *bytes)
{
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t n = fread(bytes,1,LIMIT,f);
    CHECK(feof(f) && !ferror(f) && !fclose(f));
    return n;
}

static void write_file(const uint8_t *bytes, size_t n)
{
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(bytes,1,n,f) == n && !fclose(f));
}

static void unchanged(const uint8_t *bytes, size_t n)
{
    uint8_t disk[LIMIT];
    CHECK(read_file(disk) == n && !memcmp(bytes,disk,n));
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static uint64_t get64(const uint8_t *p)
{
    uint64_t value = 0;
    for (int i = 0; i < 8; ++i) value |= (uint64_t)p[i] << (8*i);
    return value;
}

static void roundtrip(const char *magic)
{
    uint8_t image[DAY_SAVE_BYTES];
    size_t story = day_encode(&day,image), homes = city_home_count(city);
    CHECK(story && city_slot_save(city,path));
    size = read_file(saved);
    uint8_t hash[4];
    put32(hash,city->slot_hash);
    CHECK(city->has_slot_hash && size >= 4 && !memcmp(hash,saved+size-4,4));
    // No outer purchases or optional clearing records in this fixture.
    size_t base = HEADER+story+16+16+4+homes*(84+44+1)+100+4;
    if (magic[3] >= '9') base += 100;
    if (magic[3] >= 'A') base += 12*homes;
    if (magic[3] == 'B') base += COUNTERS;
    CHECK(size == base && !memcmp(saved,magic,4) && !memcmp(saved+HEADER,image,story));
    if (magic[3] == 'B') {
        const uint8_t *bytes = saved+size-4-COUNTERS;
        for (int i = 0; i < COUNTER_SHOPS; ++i) {
            for (int j = 0; j < COUNTER_SIZE; ++j, bytes += PORTION) {
                const CounterPortion *p = &city->counters[i][j];
                CHECK(bytes[0] == p->food && !bytes[1] && !bytes[2] && !bytes[3]);
                CHECK(get64(bytes+4) == p->fish && get64(bytes+12) == p->offer);
            }
        }
    }
    FirstDay summary;
    CHECK(city_slot_summary(&summary,path) && summary.city_plots == day.city_plots);
    CHECK(!memcmp(summary.kitchen.stock,day.kitchen.stock,sizeof day.kitchen.stock));
    resume();
    put32(hash,city->slot_hash);
    CHECK(city->has_slot_hash && !memcmp(hash,saved+size-4,4));
    CHECK(counters_valid(city) && city_slot_save(city,path));
    unchanged(saved,size);
}

static void reject(uint8_t *bad, size_t n, bool resign)
{
    if (resign) {
        uint32_t hash = 2166136261u;
        for (size_t i = 0; i < n-4; ++i) hash = (hash ^ bad[i])*16777619u;
        put32(bad+n-4,hash);
    }
    write_file(bad,n);
    City *before = city;
    FirstDay summary = {.name="keep"};
    CHECK(!city_slot_summary(&summary,path) && !strcmp(summary.name,"keep"));
    CHECK(!city_slot_load(&city,path,1) && city == before && city_story(city) == &day);
    CHECK(!city_slot_save(city,path));
    unchanged(bad,n);
    write_file(saved,size);
}

static void malformed(void)
{
    uint8_t bad[LIMIT];
    size_t first = size-4-COUNTERS, other = first+4*PORTION;
    CHECK(get64(saved+first+4) > UINT32_MAX && get64(saved+first+12) > UINT32_MAX);
    CHECK(get64(saved+other+4) && get64(saved+other+4) != get64(saved+first+4));
    const struct { size_t at; uint32_t value; } faults[] = {
        {first,0}, {first,UINT32_MAX}, {first,FOOD_COUNT}, {first,PATTY}, {first,SALAD},
        {first+4,(uint32_t)original}, {first+8,0}, {first+12,0}, {first+16,0},
        {first+PORTION,KETCHUP}, {first+PORTION+4,1}, {other+PORTION+12,1},
        {first-8,1} // Zero shake history cannot contain a tasting.
    };
    for (size_t i = 0; i < sizeof faults/sizeof *faults; ++i) {
        memcpy(bad,saved,size);
        put32(bad+faults[i].at,faults[i].value);
        reject(bad,size,true);
    }
    memcpy(bad,saved,size);
    memcpy(bad+other,bad+first,PORTION); // One live fish cannot claim at both shops.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memset(bad+first+4,0,8); // Offer without diner.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memset(bad+first+12,0,8); // Diner without offer.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memset(bad+first,0,COUNTERS); // An empty counter has an earlier encoding.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    FirstDay full = day;
    full.kitchen.stock[BURGER] = city_stock_limit(city,&day,BURGER);
    CHECK(day_encode(&full,bad+HEADER));
    reject(bad,size,true); // No room to return the held burger.
    memcpy(bad,saved,size);
    bad[3] = 'A';
    reject(bad,size,true);
    memcpy(bad,saved,size);
    reject(bad,size-5,false);
    bad[size] = 0;
    reject(bad,size+1,false);
    bad[first+PORTION] = SALAD;
    reject(bad,size,false);

    CounterPortion old = city->counters[1][0];
    city->counters[1][0] = city->counters[0][0];
    CHECK(!city_slot_save(city,path));
    city->counters[1][0] = old;
    unchanged(saved,size);
}

static void inventory(void)
{
    CHECK(branch_start(city,second,0,KELP_FRIES));
    CHECK(city_branches_step(city,day_recipe_ticks(&day,KELP_FRIES),false));
    CHECK(branch_collect(city,second,0) && branch_start(city,second,1,KELP_FRIES));
    roundtrip("BBC7");
    uint8_t empty[LIMIT];
    size_t n = read_file(empty);
    CHECK(counter_change(city,2,KELP_FRIES,1) && !day.kitchen.stock[KELP_FRIES]);
#ifdef __linux__
    // Let the old file fit but fail the longer BBCB write or final flush.
    // A retry must still compare against the original BBC7 checksum.
    uint32_t previous = city->slot_hash;
    struct rlimit old;
    CHECK(!getrlimit(RLIMIT_FSIZE,&old));
    struct rlimit limit = old;
    limit.rlim_cur = n;
    void (*handler)(int) = signal(SIGXFSZ,SIG_IGN);
    CHECK(handler != SIG_ERR && !setrlimit(RLIMIT_FSIZE,&limit));
    bool wrote = city_slot_save(city,path);
    CHECK(!setrlimit(RLIMIT_FSIZE,&old) && signal(SIGXFSZ,handler) != SIG_ERR);
    CHECK(!wrote && city->has_slot_hash && city->slot_hash == previous);
    unchanged(empty,n);
#endif
    CHECK(city_slot_save(city,path));
    roundtrip("BBCB");
    CHECK(counter_held(city,KELP_FRIES) == 1 && !counter_claimed(city,2,-1));
    // Two loose kelp + three in a branch job fit six. The held fries need three more.
    --day.kelp_harvests;
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    CHECK(day_encode(&day,bad+HEADER) && !city_slot_save(city,path));
    ++day.kelp_harvests;
    reject(bad,size,true);
    CHECK(counter_change(city,2,KELP_FRIES,-1) && day.kitchen.stock[KELP_FRIES] == 1);
    CHECK(city_slot_save(city,path)); // Keep saving after withdrawing the last portion.
    roundtrip("BBC7");
    unchanged(empty,n);
}

static void trips(void)
{
    CHECK(counter_change(city,1,BURGER,1) && counter_change(city,2,SALAD,1));
    roundtrip("BBCB");
    city_street_step(city,7,false);
    CHECK(counter_claimed(city,1,BURGER) == 1 && counter_claimed(city,2,SALAD) == 1);
    CityId a = city->counters[0][0].fish, b = city->counters[1][0].fish;
    CHECK(city_address(city,a)->elapsed && city_address(city,b)->elapsed);
    roundtrip("BBCB");
    malformed();
    CHECK(city_branch_move(city,&town,second,(Cell){18,28},3));
    CHECK(day_move_facing(&day,&town,0,(Cell){9,28},1) && city_sync_story(city,&town));
    city_houses_replan(city);
    roundtrip("BBCB");
    CHECK(counter_assigned(city,a) == 1 && counter_assigned(city,b) == 2);

    // Locate the exact arrival tick in an uninterrupted run, then rewind to
    // the saved walk and reload again just one tick before the handoff.
    int ticks = 0, coins = day.kitchen.coins, xp = day.kitchen.xp;
    int burgers = day.kitchen.stock[BURGER], salads = day.kitchen.stock[SALAD];
    while (city_served(city) == 20 && ticks < WISH_TICKS) {
        city_street_step(city,1,false);
        ++ticks;
    }
    CHECK(ticks > 1 && city_served(city) == 21);
    CityId fish = counter_assigned(city,a) ? b : a;
    int food = fish == a ? BURGER : SALAD;
    CHECK(day.kitchen.coins == coins+meal_coins(food) && day.kitchen.xp > xp);
    int earned = day.kitchen.xp, jelly = day.jelly;
    CivilianWish after = city_address(city,fish)->wish;
    resume();
    city_street_step(city,ticks-1,false);
    CHECK(city_served(city) == 20 && counter_assigned(city,fish));
    roundtrip("BBCB");
    const CityHome *h = city_address(city,fish);
    uint64_t offer = h->wish.offer;
    CHECK(h->elapsed == HOUSE_STEP-1 && after.served == h->wish.served+1);
    city_street_step(city,1,false);
    CHECK(city_served(city) == 21 && !counter_assigned(city,fish) && !counter_held(city,food));
    CHECK(h->wish.offer == after.offer && h->wish.random == after.random && h->wish.eating == after.eating);
    CHECK(day.kitchen.coins == coins+meal_coins(food) && day.kitchen.xp == earned && day.jelly == jelly);
    roundtrip("BBCB");
    CHECK(!city_deliver(city,fish,offer,food,NULL));
    city_street_step(city,WISH_TICKS/2,false);
    CHECK(city_served(city) == 22 && !counter_held(city,BURGER) && !counter_held(city,SALAD));
    CHECK(day.kitchen.stock[BURGER] == burgers && day.kitchen.stock[SALAD] == salads);
    CHECK(day.kitchen.coins == coins+meal_coins(BURGER)+meal_coins(SALAD));
    roundtrip("BBC7");
}

static void stale_sessions(void)
{
    FirstDay other;
    City *stale = NULL;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&other));
    CHECK(counter_change(city,1,KELP_FRIES,1));
    roundtrip("BBCB");
    CHECK(!city_slot_save(stale,path)); // No wish age changed when the item was stocked.
    unchanged(saved,size);
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&other));
    CHECK(counter_change(city,1,KELP_FRIES,-1));
    roundtrip("BBCA");
    CHECK(!city_slot_save(stale,path)); // A stale autosave would put it back.
    unchanged(saved,size);

    // Let two sessions see the same food and wish clocks. Only one assigns a
    // diner. The other cannot erase the claim, even with a later wish age.
    CHECK(counter_change(city,1,BURGER,1) && counter_change(city,2,SALAD,1));
    roundtrip("BBCB");
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&other));
    CHECK(counter_step(city));
    CHECK(counter_claimed(city,1,-1)+counter_claimed(city,2,-1) > 0);
    roundtrip("BBCB");
    city_wishes_step(stale,1,false);
    CHECK(!city_slot_save(stale,path));
    unchanged(saved,size);
    city_free(stale);
}

static void garden_and_tasting(void)
{
    for (int y = 22; y < 32 && !day.city_plots; ++y) {
        for (int x = 14; x < 35 && !day.city_plots; ++x) {
            Object plot = {GARDEN,x,y};
            if (city_check_story(city,&town,plot,-1,0) != PLACE_OK) continue;
            CHECK(city_begin_build(city,&day,&town,plot,0) && city_sync_story(city,&town));
        }
    }
    CHECK(day.city_plots == 1);
    int farm = job_slot(FARM,day_slots(&day,FARM)-1);
    CHECK(day_start(&day,farm,FOOD_KELP));
    roundtrip("BBC9");
    CHECK(counter_change(city,1,SALAD,COUNTER_SIZE) && counter_change(city,2,BURGER,COUNTER_SIZE));
    roundtrip("BBCB");
    CHECK(day.kitchen.jobs[farm].food == FOOD_KELP);
    CHECK(counter_change(city,1,SALAD,-COUNTER_SIZE) && counter_change(city,2,BURGER,-COUNTER_SIZE));
    roundtrip("BBC9");
    CHECK(day_start(&day,job_slot(FARM,0),FOOD_KELP));
    day_advance(&day,day_recipe_ticks(&day,FOOD_KELP),false);
    CHECK(city_original_collect(city,&day,farm) && city_original_collect(city,&day,job_slot(FARM,0)));
    int blender = job_slot(SHAKE_BAR,0);
    for (int i = 0; i < 3; ++i) {
        CHECK(day_start(&day,blender,KELP_SHAKE));
        day_advance(&day,day_recipe_ticks(&day,KELP_SHAKE),false);
        CHECK(city_original_collect(city,&day,blender));
    }
    for (int i = 0; i < 2; ++i) {
        Wish *w = &day.wishes[DAVE];
        day_advance(&day,w->wait,false);
        w->food = KELP_SHAKE;
        CHECK(day_deliver(&day,DAVE,w->served,NULL));
    }
    CHECK(day.kelp_furry);
    size_t i = 0;
    while (i < city_home_count(city) && !civilian_hungry(city_home(city,i))) ++i;
    CHECK(i < city_home_count(city));
    CityHome *h = &city->homes[i];
    h->wish.food = KELP_SHAKE;
    CHECK(city_deliver(city,h->fish,h->wish.offer,KELP_SHAKE,NULL));
    roundtrip("BBCA");
    uint8_t before[LIMIT];
    size_t n = read_file(before);
    CHECK(counter_change(city,2,SALAD,1));
    roundtrip("BBCB");
    CHECK(city_home(city,i)->wish.shakes == 1 && city_home(city,i)->wish.shake_window == SHAKE_WINDOW);
    CHECK(counter_change(city,2,SALAD,-1));
    roundtrip("BBCA");
    unchanged(before,n);
}

int main(void)
{
    setup();
    inventory();
    trips();
    garden_and_tasting();
    stale_sessions();
    city_free(city);
    CHECK(!remove(path));
    return 0;
}
