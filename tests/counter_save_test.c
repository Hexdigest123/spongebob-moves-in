/* HEX-589: a counter owns each portion from stocking through the last hop. */
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/selling.h"
#include "pots.h"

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

enum {
    HEADER = 44, PORTION = 20, GRILLS = 8*PORTION, ALL_COUNTERS = 28*PORTION,
    ADDRESS = 8+COUNTER_SIZE*PORTION, FESTIVAL_HEADER = 36, BBED_SIZE = 6619, LIMIT = DAY_SAVE_BYTES+49152
};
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
    CHECK(city_at(city,day.opening[0]) == original);
    if (second) CHECK(city_at(city,city_second(city,GRILL)->at) == second);
    else CHECK(!city_second(city,GRILL));
}

static void neighborhood(bool shake_first)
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
    if (shake_first) {
        CHECK(day_build(&day,&town,(Object){MARKET,31,0}));
        CHECK(day_build(&day,&town,(Object){JUICE_BAR,9,5}));
        CHECK(day_build(&day,&town,(Object){ICE_CREAM,23,5}));
    }
    CHECK(day_save_slot(&day,path,true) && city_slot_load(&city,path,15) && city_attach(city,&day));
    CHECK(!city->has_slot_hash); // The first expanded save migrates a plain Story.

    // Both halves of IDs and offers must survive loading.
    city->next_id = UINT64_C(0x100001234);
    int homes = shake_first ? 10 : 5, meals = shake_first ? 50 : 20;
    for (int i = 0; i < homes; ++i) {
        CHECK(city_house_buy(city,&town,(Cell){3+3*i,33},0));
        city_houses_away(city,HOUSE_BUILD,false);
    }
    city_street_step(city,HOUSE_DOOR,false);
    const CityHome *h = city_home(city,0);
    for (int i = 0; i < meals; ++i) {
        ++day.kitchen.stock[h->wish.food];
        CHECK(city_deliver(city,h->fish,h->wish.offer,h->wish.food,NULL));
        city_wishes_step(city,h->wish.wait,false);
    }
    CHECK(city_served(city) == (uint64_t)meals);
    // Cover both direct Story migration and upgrading an existing City slot.
    if (shake_first) CHECK(city_slot_save(city,path) && city->has_slot_hash);
}

static void setup(Station first)
{
    bool shake_first = first == SHAKE_BAR;
    neighborhood(shake_first);
    CityId branch = city_branch_buy(city,&town,first,2,(Cell){9,28},1);
    CHECK(branch && !counter_open(city) && city_branches_step(city,branch_duration(first),false));
    second = shake_first ? 0 : branch;
    if (second) CHECK(!counter_open(city) && city_branch_welcome(city,second));
    CHECK(counter_open(city));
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
    size_t base = HEADER+story+16+16+4+homes*(84+44+1)+100*city_branch_count(city)+4;
    if (magic[3] >= '9') base += 100;
    if (magic[3] >= 'A') base += 12*homes;
    size_t counters = magic[3] == 'C' ? ALL_COUNTERS : magic[3] == 'B' ? GRILLS : 0;
    CHECK(size == base+counters && !memcmp(saved,magic,4) && !memcmp(saved+HEADER,image,story));
    const uint8_t *bytes = saved+base-4;
    for (size_t i = 0; i < counters/(4*PORTION); ++i) {
        for (int j = 0; j < 4; ++j, bytes += PORTION) {
            const CounterPortion *p = &city->counters[i][j];
            CHECK(bytes[0] == p->food && !bytes[1] && !bytes[2] && !bytes[3]);
            CHECK(get64(bytes+4) == p->fish && get64(bytes+12) == p->offer);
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
    size_t first = size-4-GRILLS, other = first+4*PORTION;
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
    memset(bad+first,0,GRILLS); // An empty counter has an earlier encoding.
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

static void retry_longer_save(void)
{
#ifdef __linux__
    // Let the old file fit but fail the longer write or final flush.
    // A retry must still compare against the original checksum.
    uint32_t previous = city->slot_hash;
    struct rlimit old;
    CHECK(!getrlimit(RLIMIT_FSIZE,&old));
    struct rlimit limit = old;
    limit.rlim_cur = size;
    void (*handler)(int) = signal(SIGXFSZ,SIG_IGN);
    CHECK(handler != SIG_ERR && !setrlimit(RLIMIT_FSIZE,&limit));
    bool wrote = city_slot_save(city,path);
    CHECK(!setrlimit(RLIMIT_FSIZE,&old) && signal(SIGXFSZ,handler) != SIG_ERR);
    CHECK(!wrote && city->has_slot_hash && city->slot_hash == previous);
    unchanged(saved,size);
#endif
    CHECK(city_slot_save(city,path));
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
    retry_longer_save();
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

static void retry_at_expiry(bool fast)
{
    enum { EXPIRY = 10*SIM_HZ+1 };
    setup(GRILL);
    day.saved_at = 1;
    day.saved_fast = fast;
    for (size_t i = 0; i < city_home_count(city); ++i) {
        CivilianWish *w = &city->homes[i].wish;
        w->food = w->excluded == BURGER ? TOAST : BURGER;
        w->age = WISH_TICKS-EXPIRY;
    }
    CHECK(counter_change(city,COUNTER_GRILL_2,SALAD,1));
    city_street_step(city,EXPIRY-2,fast);
    CHECK(city->counter_retry == 2 && !counter_claimed(city,COUNTER_GRILL_2,SALAD));
    CHECK(city_slot_save(city,path));
    FirstDay other;
    City *loaded = NULL;
    CHECK(city_slot_load(&loaded,path,0) && city_attach(loaded,&other) && other.saved_fast == fast);
    CHECK(!remove(path));
    CHECK(loaded->counter_retry == 2);

    // A reset would check one tick early, while nobody wants salad.
    // By the next check a different diner wins the portion.
    const CounterPortion *a = city->counters[COUNTER_GRILL_2-1];
    const CounterPortion *b = loaded->counters[COUNTER_GRILL_2-1];
    int coins = day.kitchen.coins;
    uint64_t served = city_served(city);
    for (int tick = EXPIRY-1; tick <= EXPIRY+5*SIM_HZ; ++tick) {
        city_street_step(city,1,fast);
        city_street_step(loaded,1,other.saved_fast);
        if (tick < EXPIRY) CHECK(!a->fish);
        if (tick == EXPIRY) CHECK(a->fish && city_address(city,a->fish)->wish.age == 0);
        CHECK(a->fish == b->fish && a->offer == b->offer && a->food == b->food);
        CHECK(city_served(city) == city_served(loaded) && day.kitchen.coins == other.kitchen.coins);
        CHECK(day.kitchen.xp == other.kitchen.xp && day.jelly == other.jelly);
    }
    CHECK(!counter_held(city,SALAD) && city_served(city) == served+1);
    CHECK(day.kitchen.coins == coins+meal_coins(SALAD));
    city_free(loaded);
    city_free(city);
    city = NULL;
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

// At five or ten homes a pending assignment can require BBCR before
// the festival is available. The idle festival header is still present.
static void retry_roundtrip(void)
{
    int ticks = city->counter_retry;
    CHECK(ticks > 0 && ticks <= SIM_HZ && city_home_count(city) < FESTIVAL_HOMES);
    CHECK(city_slot_save(city,path));
    size = read_file(saved);
    CHECK(size > FESTIVAL_HEADER+8 && !memcmp(saved,"BBCR",4));
    size_t delay = size-4-FESTIVAL_HEADER-4;
    CHECK(get64(saved+delay) == (uint64_t)ticks);
    CHECK(!memcmp(saved+delay+4,(uint8_t[FESTIVAL_HEADER]){0},FESTIVAL_HEADER));
    FirstDay summary;
    CHECK(city_slot_summary(&summary,path));
    resume();
    CHECK(city->counter_retry == ticks && counters_valid(city) && city_slot_update(city,path));
    unchanged(saved,size);

    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    put32(bad+delay,0); // Without a pending retry an earlier format is sufficient.
    reject(bad,size,true);
    put32(bad+delay,SIM_HZ+1);
    reject(bad,size,true);
    put32(bad+delay,UINT32_MAX);
    reject(bad,size,true);
    memcpy(bad,saved,size);
    put32(bad+delay+4,100); // Cannot start a festival before the first shared gate.
    reject(bad,size,true);
    city->counter_retry = SIM_HZ+1;
    CHECK(!city_slot_save(city,path));
    city->counter_retry = ticks;
    unchanged(saved,size);
}

static void stale_sessions(void)
{
    FirstDay other;
    City *stale = NULL;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&other));
    CHECK(counter_change(city,1,KELP_FRIES,1));
    roundtrip("BBCB");
    CHECK(!city_slot_save(stale,path)); // No wish age changed when the item was stocked.
    CHECK(city_slot_conflict(stale) && !city_slot_conflict(city));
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
    CHECK(counter_claimed(city,1,-1)+counter_claimed(city,2,-1) == 1);
    retry_roundtrip();
    city_wishes_step(stale,1,false);
    CHECK(!city_slot_save(stale,path));
    unchanged(saved,size);
    city_free(stale);

    // The slot was deleted and reused for a new, plain Story. Its lack of
    // a City checksum cannot authorize this session to migrate it again.
    CHECK(!remove(path));
    day_init(&other);
    CHECK(day_save_slot(&other,path,true));
    uint8_t fresh[LIMIT];
    size_t n = read_file(fresh);
    CHECK(city->has_slot_hash && !city_slot_save(city,path));
    unchanged(fresh,n);
}

static int dave_tastes(void)
{
    int elapsed = 0;
    for (int i = 0; i < 2; ++i) {
        Wish *w = &day.wishes[DAVE];
        elapsed += w->wait;
        day_advance(&day,w->wait,false);
        w->food = KELP_SHAKE;
        CHECK(day_deliver(&day,DAVE,w->served,NULL));
    }
    CHECK(day.kelp_furry && day.shakes_served == 2);
    return elapsed;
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
    dave_tastes();
    CHECK(!counter_change(city,COUNTER_SHAKE_2,KELP_SHAKE,1));
    CHECK(counter_change(city,COUNTER_SHAKE,KELP_SHAKE,1));
    roundtrip("BBCC"); // Krusty Krab 2 is the only branch.
    CHECK(counter_change(city,COUNTER_SHAKE,KELP_SHAKE,-1));
    roundtrip("BBC9");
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

static void before_transformation(void)
{
    uint8_t bad[LIMIT];
    size_t first = size-4-ALL_COUNTERS;
    for (int i = COUNTER_SHAKE; i <= COUNTER_SHAKE_2; ++i) {
        CHECK(!counter_change(city,i,KELP_SHAKE,1));
        // The drink really exists and both shops are open. Dave still has
        // priority, even for an unclaimed portion with a valid checksum.
        memcpy(bad,saved,size);
        FirstDay other = day;
        --other.kitchen.stock[KELP_SHAKE];
        CHECK(day_encode(&other,bad+HEADER));
        put32(bad+first+(i-1)*4*PORTION,KELP_SHAKE);
        reject(bad,size,true);
    }
    memcpy(bad,saved,size);
    put32(bad+first+4*PORTION,SALAD); // No second grill at this address.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memset(bad+first+GRILLS,0,ALL_COUNTERS-GRILLS);
    // Even the original grill needs Wave 38 when only KelpShake 2 exists.
    bad[3] = 'B';
    reject(bad,size-ALL_COUNTERS+GRILLS,true);
    bad[3] = 'C';
    memset(bad+first,0,GRILLS);
    reject(bad,size,true); // An empty BBCC is never canonical.
    memcpy(bad,saved,size);
    bad[3] = 'B';
    reject(bad,size,true);
    bad[3] = 'D';
    reject(bad,size,true);
    memcpy(bad,saved,size);
    reject(bad,size-PORTION,true);
}

static void shake_first(void)
{
    setup(SHAKE_BAR);
    CityId bar = city_second(city,SHAKE_BAR)->id;
    CHECK(!city_second(city,GRILL) && !day.kelp_furry);
    day.kitchen.stock[TOAST] = 20;
    day.kitchen.stock[APPLE_JUICE] = 5;
    day.kitchen.stock[SEA_SALT] = 5;
    day.kelp_harvests = 8;
    day.kitchen.stock[FOOD_KELP] = 16;
    roundtrip("BBC8");
    FirstDay old;
    City *stale = NULL;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    CHECK(branch_start(city,bar,0,KELP_SHAKE));
    roundtrip("BBC8");
    CHECK(!city_slot_save(stale,path)); // Same wish clocks, intervening blender order.
    unchanged(saved,size);
    for (int i = 0; i < 8; ++i) {
        if (i) CHECK(branch_start(city,bar,0,KELP_SHAKE));
        CHECK(city_branches_step(city,day_recipe_ticks(&day,KELP_SHAKE),false));
        CHECK(branch_collect(city,bar,0));
    }
    CHECK(day.shakes_made == 8 && !day.kitchen.stock[FOOD_KELP]);
    roundtrip("BBC8");
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    CHECK(counter_change(city,COUNTER_GRILL,BURGER,1));
    retry_longer_save();
    roundtrip("BBCC");
    CHECK(!city_slot_save(stale,path));
    unchanged(saved,size);

    uint8_t grill[LIMIT];
    size_t n = read_file(grill);
    CHECK(counter_change(city,COUNTER_BAKERY,TOAST,1));
    roundtrip("BBCC");
    before_transformation();
    CHECK(counter_change(city,COUNTER_BAKERY,TOAST,-1));
    roundtrip("BBCC");
    unchanged(grill,n);
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    CHECK(counter_change(city,COUNTER_GRILL,BURGER,-1));
    roundtrip("BBC8");
    CHECK(!city_slot_save(stale,path)); // Empty counters still need stale-write protection.
    unchanged(saved,size);
    city_free(stale);
}

static void shake_claim(void)
{
    dave_tastes();
    CityHome *a = &city->homes[0], *b = &city->homes[1];
    a->wish.food = b->wish.food = KELP_SHAKE;
    CityId fish = b->fish;
    uint64_t offer = b->wish.offer;
    CHECK(city_deliver(city,a->fish,a->wish.offer,KELP_SHAKE,NULL));
    CHECK(counter_change(city,COUNTER_SHAKE,KELP_SHAKE,1));
    CHECK(counter_change(city,COUNTER_SHAKE_2,KELP_SHAKE,2));
    roundtrip("BBCC");
    FirstDay old;
    City *stale = NULL;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    CHECK(counter_step(city));
    int assigned = counter_assigned(city,fish);
    CHECK(assigned == COUNTER_SHAKE || assigned == COUNTER_SHAKE_2);
    retry_roundtrip();
    CHECK(counter_assigned(city,fish) == assigned && counter_held(city,KELP_SHAKE) == 3);
    CHECK(counter_claimed(city,COUNTER_SHAKE,-1)+counter_claimed(city,COUNTER_SHAKE_2,-1) == 1);
    city_wishes_step(stale,1,false);
    CHECK(!city_slot_save(stale,path)); // A later clock cannot erase the new claim.
    unchanged(saved,size);
    city_free(stale);

    // Restocking one unclaimed drink resets the delay, so the existing
    // fixed-counter reader can represent the same stock and claimed walk.
    CHECK(counter_change(city,COUNTER_SHAKE_2,KELP_SHAKE,-1));
    CHECK(counter_change(city,COUNTER_SHAKE_2,KELP_SHAKE,1) && !city->counter_retry);
    roundtrip("BBCC");
    // Eight collected = two named + one civilian + two free + three held.
    // The Story image alone would accept one more free drink.
    CHECK(day.kitchen.stock[KELP_SHAKE] == 2 && city_home(city,0)->wish.shakes == 1);
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    ++day.kitchen.stock[KELP_SHAKE];
    CHECK(day_encode(&day,bad+HEADER) && !city_slot_save(city,path));
    --day.kitchen.stock[KELP_SHAKE];
    reject(bad,size,true);
    size_t first = size-4-ALL_COUNTERS, claim = first+(assigned-1)*4*PORTION;
    memcpy(bad,saved,size);
    put32(bad+first+GRILLS+PORTION,KELP_SHAKE); // No unaccounted drink to put here.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memcpy(bad+first+GRILLS+(assigned == COUNTER_SHAKE ? 4 : 0)*PORTION,bad+claim,PORTION);
    reject(bad,size,true); // One customer at both blenders.
    memcpy(bad,saved,size);
    bad[claim+12] ^= 1;
    reject(bad,size,true);

    city_street_step(city,WISH_TICKS/2,false);
    CHECK(!counter_assigned(city,fish) && city_address(city,fish)->wish.shakes == 1);
    CHECK(counter_held(city,KELP_SHAKE) == 2 && day.kitchen.stock[KELP_SHAKE] == 2);
    retry_roundtrip();
    CHECK(!city_deliver(city,fish,offer,KELP_SHAKE,NULL));
    CHECK(!city->counters[assigned-1][0].food);
    CHECK(counter_change(city,assigned,KELP_SHAKE,1));
}

static void mixed_stock(void)
{
    // Stock the originals with only KelpShake 2 open, then buy the grill.
    CHECK(counter_change(city,COUNTER_JUICE,APPLE_JUICE,1));
    CHECK(counter_change(city,COUNTER_ICE,SEA_SALT,1));
    CHECK(counter_change(city,COUNTER_BAKERY,TOAST,4));
    CHECK(counter_change(city,COUNTER_GRILL,BURGER,1));
    roundtrip("BBCC");
    second = city_branch_buy(city,&town,GRILL,2,(Cell){18,28},3);
    CHECK(second && city_branches_step(city,SECOND_GRILL_BUILD,false));
    CHECK(counter_open(city) && !counter_location(city,COUNTER_GRILL_2));
    CHECK(city_branch_welcome(city,second) && counter_change(city,COUNTER_GRILL_2,SALAD,1));
    roundtrip("BBCC");
    CHECK(city_branch(city,0)->station == SHAKE_BAR && city_branch(city,1)->station == GRILL);
    const uint8_t order[7][4] = {
        {BURGER}, {SALAD}, {KELP_SHAKE}, {KELP_SHAKE,KELP_SHAKE},
        {APPLE_JUICE}, {SEA_SALT}, {TOAST,TOAST,TOAST,TOAST}
    };
    size_t first = size-4-ALL_COUNTERS;
    for (size_t i = 0; i < 7; ++i)
        for (size_t j = 0; j < 4; ++j)
            CHECK(saved[first+(i*4+j)*PORTION] == order[i][j]);
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    put32(bad+size-4-PORTION,APPLE_JUICE); // Valid drink, wrong counter.
    reject(bad,size,true);
    city->counters[COUNTER_BAKERY-1][3].food = APPLE_JUICE;
    CHECK(!city_slot_save(city,path));
    city->counters[COUNTER_BAKERY-1][3].food = TOAST;
    unchanged(saved,size);
    for (int i = 3; i <= 7; ++i)
        CHECK(counter_change(city,i,order[i-1][0],-counter_count(city,i,-1)));
    roundtrip("BBCB");
    CHECK(counter_change(city,1,BURGER,-1) && counter_change(city,2,SALAD,-1));
    roundtrip("BBCA");
}

static size_t check_counter_records(size_t count)
{
    CHECK(size >= count+8);
    size_t pos = count+4;
    for (int i = 1; i <= COUNTER_SHOPS; ++i) {
        if (!counter_count(city,i,-1)) continue;
        CHECK(pos+ADDRESS <= size-4 && get64(saved+pos) == counter_location(city,i));
        pos += 8;
        for (int j = 0; j < COUNTER_SIZE; ++j, pos += PORTION) {
            const CounterPortion *p = &city->counters[i-1][j];
            CHECK(saved[pos] == p->food && get64(saved+pos+4) == p->fish && get64(saved+pos+12) == p->offer);
        }
    }
    CHECK(pos == count+4+saved[count]*ADDRESS);
    return pos;
}

static void shop_roundtrip(int stocked)
{
    uint8_t image[DAY_SAVE_BYTES];
    FirstDay before = day;
    size_t bytes = day_encode(&day,image);
    CHECK(bytes && city_slot_save(city,path));
    size = read_file(saved);
    size_t count = HEADER+bytes+16+16+100+4+city_home_count(city)*(84+44+1+12)+city_branch_count(city)*100;
    const char *magic = city_second(city,FLORIST) || city_second(city,PERFUMERY) ? "BBCF" :
                        city_second(city,JUICER) || city_second(city,FREEZER) ? "BBCE" : "BBCD";
    CHECK(check_counter_records(count) == size-4);
    CHECK(saved[count] == stocked && !memcmp(saved,magic,4));
    FirstDay summary;
    CHECK(city_slot_summary(&summary,path) && summary.builder == before.builder);
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
    CHECK(day.builder == before.builder && day.kitchen.coins == before.kitchen.coins);
    CHECK(!memcmp(&day.market,&before.market,sizeof day.market));
    CHECK(!memcmp(day.gifts,before.gifts,sizeof day.gifts));
    CHECK(!memcmp(day.kitchen.stock,before.kitchen.stock,sizeof day.kitchen.stock));
    CHECK(city_slot_save(city,path));
    unchanged(saved,size);
}

static void grow_street(void)
{
    for (int y = 28; y >= 0 && city_home_count(city) < 15; --y)
        for (int x = 33; x >= 23 && city_home_count(city) < 15; --x) {
            if (!city_house_buy(city,&town,(Cell){x,y},0)) continue;
            city_houses_away(city,HOUSE_BUILD,false);
        }
    city_street_step(city,HOUSE_DOOR,false);
    CHECK(city_occupied_homes(city) == 15);
    CivilianWish *wish = &city->homes[0].wish;
    CHECK(city_served(city) < 100);
    int extra = 100-(int)city_served(city);
    wish->served += extra;
    wish->offer += extra;
    CHECK(city_served(city) == 100);
}

static void orchard_capacity(void)
{
    neighborhood(true);
    grow_street();
    // Plant different numbers of each kind with just the original market.
    const int foods[] = {APPLE,FOOD_ORANGE,LEMON,FOOD_LIME};
    for (int i = 0; i < TREE_TYPES; ++i) {
        int planted = 0;
        for (int y = 0; y < 28 && planted < 12-i; ++y)
            for (int x = 0; x < TOWN_SIZE && planted < 12-i; ++x) {
                Object tree = {APPLE_TREE+i,x,y};
                if (city_check_story(city,&town,tree,-1,0) != PLACE_OK) continue;
                CHECK(city_begin_build(city,&day,&town,tree,0) && city_sync_story(city,&town));
                ++planted;
                int limit = planted <= 8 ? 50 : 6*planted;
                CHECK(day_stock_limit(&day,foods[i]) == limit && city_stock_limit(city,&day,foods[i]) == limit);
            }
        CHECK(planted == 12-i);
    }
    CHECK(city_slots(city,&day,FRUIT) == 3 && city_stock_limit(city,&day,BANANA) == 50);
    for (int i = 0; i < 12; ++i) {
        day.trees[i].ticks = 0;
        day.trees[i].yield = 6;
        CHECK(city_harvest_tree(city,&day,i));
    }
    CHECK(day.kitchen.stock[APPLE] == 72);
    int slot = job_slot(FRUIT,0);
    CHECK(day_sell(&day,APPLE,1));
    CHECK(day_start(&day,slot,APPLE) && kitchen_step(&day.kitchen,10*SIM_HZ));
    CHECK(!day_batch_fits(&day,APPLE) && !day_collect(&day,slot));
    CHECK(day_sell(&day,APPLE,1));
    CHECK(day_batch_fits(&day,APPLE) && !day_discard(&day,slot,APPLE));
    CHECK(day_collect(&day,slot) && day.kitchen.stock[APPLE] == 72);

    CityId market = city_branch_buy(city,&town,FRUIT,2,(Cell){9,28},0);
    CHECK(market && city_stock_limit(city,&day,FOOD_ORANGE) == 66);
    CHECK(city_branches_step(city,SECOND_FRUIT_BUILD,false));
    CHECK(city_slots(city,&day,FRUIT) == 5 && city_stock_limit(city,&day,BANANA) == 70);
    for (int i = 0; i < TREE_TYPES; ++i)
        CHECK(city_stock_limit(city,&day,foods[i]) == (i ? 70 : 72));

    // A batch can use the last two spaces at either address. Recheck a stale discard.
    CHECK(day_start(&day,slot,APPLE) && branch_start(city,market,0,APPLE) && branch_start(city,market,1,APPLE));
    CHECK(kitchen_step(&day.kitchen,10*SIM_HZ) && city_branches_step(city,10*SIM_HZ,false));
    CHECK(!city_original_collect(city,&day,slot) && !branch_collect(city,market,0));
    CHECK(day_sell(&day,APPLE,2));
    CHECK(!city_original_discard(city,&day,slot,APPLE) && !branch_discard(city,market,0,APPLE));
    CHECK(city_original_collect(city,&day,slot) && day.kitchen.stock[APPLE] == 72);
    CHECK(!branch_collect(city,market,0) && branch_discard(city,market,0,APPLE));
    CHECK(day_sell(&day,APPLE,2) && branch_collect(city,market,1) && day.kitchen.stock[APPLE] == 72);
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
}

static void shop_sites(Station first)
{
    neighborhood(true);
    grow_street();
    const Station next = first == OVEN ? FRUIT : OVEN;
    CityId a = city_branch_buy(city,&town,first,2,(Cell){9,28},0);
    CHECK(a > UINT32_MAX && city_send_builder(city,a));
    shop_roundtrip(0);
    CHECK(day.builder == -branch_builder(first) && city_at(city,(Cell){9,28}) == a);
    CityId b = city_branch_buy(city,&town,next,2,(Cell){18,28},0);
    CHECK(b && !city_work_slots(city,&day) && !counter_open(city));
    day.builder = branch_builder(first);
    shop_roundtrip(0);
    CHECK(city_location(city,a)->station == first && city_location(city,b)->station == next);
    city_houses_away(city,branch_duration(first)/2,false);
    CHECK(!day.builder && !city_location(city,a)->construction && !city_location(city,a)->opening);
    shop_roundtrip(0);
    city_houses_away(city,branch_duration(next),false);
    CHECK(city_work_slots(city,&day) == 2 && !counter_open(city));
    CityId oven = city_second(city,OVEN)->id, fruit = city_second(city,FRUIT)->id;
    CHECK(branch_start(city,oven,2,SPONGE_CAKE) && branch_start(city,fruit,1,BANANA));
    CHECK(branch_boost(city,fruit,5) && city_branch_move(city,&town,oven,(Cell){5,22},3));
    day.market = (MarketStock){.round=4,.elapsed=MARKET_TICKS-1};
    CHECK(city_market_buy(city,&day,2) && !city_market_buy(city,&day,2));
    shop_roundtrip(0);
    CHECK(!day_market_offer(&day,2).left && city_location(city,oven)->facing == 3);
    CHECK(city_location(city,oven)->jobs[2].food == SPONGE_CAKE);
    CHECK(city_location(city,fruit)->jobs[1].food == BANANA && city_location(city,fruit)->boost);
    market_step(&day,1);
    CHECK(day.market.round == 5 && day_market_offer(&day,2).left);

    // The trees and both markets use exactly the same new stack limit.
    CHECK(day_build(&day,&town,(Object){APPLE_TREE,9,0}) && city_sync_story(city,&town));
    day.trees[0].ticks = 0;
    int capacity = city_stock_limit(city,&day,APPLE);
    CHECK(capacity == day_stock_limit(&day,APPLE)+20);
    day.kitchen.stock[APPLE] = capacity-day.trees[0].yield+1;
    CHECK(!city_harvest_tree(city,&day,0) && !day.trees[0].ticks);
    --day.kitchen.stock[APPLE];
    CHECK(!day_harvest_tree(&day,0) && city_harvest_tree(city,&day,0));
    CHECK(day.kitchen.stock[APPLE] == capacity && day.trees[0].ticks > 0);
    shop_roundtrip(0);
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
}

static void bakery_pickup(void)
{
    // Migrate a stocked Wave 38 town with both restaurants already open.
    grow_street();
    day.kitchen.stock[TOAST] = 18;
    CHECK(counter_change(city,COUNTER_BAKERY,TOAST,1));
    roundtrip("BBCC");
    CityId bakery = city_branch_buy(city,&town,OVEN,2,(Cell){5,22},0);
    CityId market = city_branch_buy(city,&town,FRUIT,2,(Cell){14,26},2);
    CHECK(bakery && market && !counter_location(city,COUNTER_BAKERY_2));
    shop_roundtrip(1);
    city_houses_away(city,branch_duration(FRUIT),false);
    CHECK(city_branch_count(city) == 4 && counter_location(city,COUNTER_BAKERY_2) == bakery);
    CHECK(!counter_index(FRUIT,2) && !counter_change(city,COUNTER_BAKERY_2,BUN,1));
    CHECK(counter_change(city,COUNTER_BAKERY_2,TOAST,2));
    shop_roundtrip(2);
    size_t first = size-4-2*ADDRESS, last = first+ADDRESS;
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    put32(bad+first-4,UINT32_MAX);
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memcpy(bad+last,bad+first,8); // Same building twice.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    put32(bad+last,(uint32_t)market); // Existing address with no counter.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memset(bad+last+8,0,ADDRESS-8); // Empty shelves are always omitted.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    put32(bad+last+8,SALAD);
    reject(bad,size,true);
    CHECK(counter_change(city,COUNTER_BAKERY,TOAST,-1));
    CHECK(counter_change(city,COUNTER_BAKERY_2,TOAST,-1));
    for (size_t i = 0; i < city_home_count(city); ++i) {
        CityHome *h = city->homes+i;
        h->wish.food = h->wish.excluded == TOAST ? h->favorite : TOAST;
    }
    city_street_step(city,2,false);
    CityId fish = city->counters[COUNTER_BAKERY_2-1][0].fish;
    CHECK(fish && counter_assigned(city,fish) == COUNTER_BAKERY_2);
    shop_roundtrip(1);
    CHECK(counter_assigned(city,fish) == COUNTER_BAKERY_2);
    city_houses_away(city,60*SIM_HZ,true);
    CHECK(counter_assigned(city,fish) == COUNTER_BAKERY_2 && counter_held(city,TOAST) == 1);
    uint64_t served = city_served(city);
    int coins = day.kitchen.coins;
    city_street_step(city,120*SIM_HZ,false);
    CHECK(!counter_held(city,TOAST) && city_served(city) == served+1);
    CHECK(day.kitchen.coins == coins+meal_coins(TOAST) && day.kitchen.stock[TOAST] == 17);
    shop_roundtrip(0);
}

static void cold_shops(void)
{
    // Keep a stocked Bakery 2 portion in the Wave 39 format while adding
    // two more addresses. The shop IDs have nonzero upper words.
    day.kitchen.stock[BANANA_BREAD] = day.kitchen.stock[SEA_SALT] = 8;
    day.kitchen.stock[APPLE_JUICE] = 6;
    CHECK(counter_change(city,COUNTER_BAKERY_2,BANANA_BREAD,1));
    shop_roundtrip(1);
    CHECK(day_add_freezer(&day));
    CityId ice = city_branch_buy(city,&town,FREEZER,2,(Cell){6,27},0);
    CHECK(ice > UINT32_MAX && city_send_builder(city,ice));
    shop_roundtrip(1);
    CHECK(day.builder == -branch_builder(FREEZER) && !counter_location(city,COUNTER_ICE_2));
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    bad[3] = 'D';
    reject(bad,size,true); // Same layout, but a Wave 39 reader cannot resume these jobs.
    size_t site = size-4-ADDRESS-4-12*city_home_count(city)-100;
    CHECK(get64(saved+site) == ice);
    memcpy(bad,saved,size);
    put32(bad+site+36,2);
    reject(bad,size,true); // Additional freezers require an open shop.
    CityId juice = city_branch_buy(city,&town,JUICER,2,(Cell){13,22},1);
    CHECK(juice && !city_work_slots(city,&day));
    day.builder = branch_builder(FREEZER);
    shop_roundtrip(1);
    city_houses_away(city,150*SIM_HZ,false);
    CHECK(!day.builder && counter_location(city,COUNTER_ICE_2) == ice);
    CHECK(!counter_location(city,COUNTER_JUICE_2));
    CHECK(day_slots(&day,FREEZER) == 2 && city_slots(city,&day,FREEZER) == 3);
    CHECK(!strcmp(counter_title(city,COUNTER_ICE),"Ice Cream Shop 1"));
    CHECK(!strcmp(counter_title(city,COUNTER_JUICE_2),"Juice Bar 2"));
    CHECK(branch_add_freezer(city,ice,1));
    shop_roundtrip(1);
    CHECK(!branch_add_freezer(city,ice,1) && city_location(city,ice)->slots == 2);
    day.extra_freezers = 0;
    CHECK(!city_slot_save(city,path) && city_slot_conflict(city));
    day.extra_freezers = 1;
    CityBranch *b = &city->branches[4];
    CHECK(b->id == ice);
    b->slots = 1;
    CHECK(!city_slot_save(city,path) && city_slot_conflict(city));
    b->slots = 2;
    unchanged(saved,size);

    day.jelly = 500;
    for (int i = 2; i < FREEZER_COUNT; ++i) CHECK(branch_add_freezer(city,ice,i));
    CHECK(!branch_add_freezer(city,ice,FREEZER_COUNT));
    CHECK(day.jelly == 500-5*FREEZER_SLOT_PRICE && day_slots(&day,FREEZER) == 2);
    CHECK(branch_start(city,ice,6,SEA_SALT) && branch_boost(city,ice,5));
    CHECK(city_branch_move(city,&town,ice,(Cell){6,27},3));
    shop_roundtrip(1);
    CHECK(city_location(city,ice)->slots == 7 && city_location(city,ice)->jobs[6].food == SEA_SALT);
    CHECK(get64(saved+site) == ice);
    const int invalid[] = {0,6,8};
    for (size_t i = 0; i < sizeof invalid/sizeof *invalid; ++i) {
        memcpy(bad,saved,size);
        put32(bad+site+36,invalid[i]);
        reject(bad,size,true);
    }
    city_houses_away(city,150*SIM_HZ,false);
    CHECK(city_location(city,ice)->boost == 150*SIM_HZ && branch_collect(city,ice,6));
    CHECK(counter_location(city,COUNTER_JUICE_2) == juice && city_branch_count(city) == 6);
    CHECK(!counter_change(city,COUNTER_JUICE_2,SEA_SALT,1));
    CHECK(!counter_change(city,COUNTER_ICE_2,BANANA_ICE,1));
    CHECK(counter_change(city,COUNTER_JUICE_2,APPLE_JUICE,1));
    CHECK(counter_change(city,COUNTER_ICE_2,SEA_SALT,1));
    CHECK(counter_change(city,COUNTER_BAKERY_2,BANANA_BREAD,-1));
    CHECK(!counter_held(city,BANANA_BREAD));
    for (size_t i = 0; i < city_home_count(city); ++i) {
        CityHome *h = &city->homes[i];
        h->wish.food = i == 0 ? APPLE_JUICE : i == 1 ? SEA_SALT : h->favorite;
        h->wish.wait = h->wish.eating = 0;
        if (i < 2) {
            // Start away from either door so both claims can be saved mid-trip.
            h->cell = h->next = (Cell){2+(int)i,32};
            h->elapsed = h->rest = 0;
        }
    }
    city_street_step(city,4,false);
    CHECK(counter_claimed(city,COUNTER_JUICE_2,APPLE_JUICE) == 1);
    CHECK(counter_claimed(city,COUNTER_ICE_2,SEA_SALT) == 1);
    shop_roundtrip(2);
    CHECK(counter_assigned(city,city_home(city,0)->fish) == COUNTER_JUICE_2);
    CHECK(counter_assigned(city,city_home(city,1)->fish) == COUNTER_ICE_2);
    uint64_t served = city_served(city);
    int coins = day.kitchen.coins;
    city_houses_away(city,600*SIM_HZ,true);
    CHECK(counter_held(city,-1) == 2 && city_served(city) == served);
    city_street_step(city,120*SIM_HZ,false);
    CHECK(city_served(city) == served+2 && !counter_held(city,-1));
    CHECK(day.kitchen.coins == coins+meal_coins(APPLE_JUICE)+meal_coins(SEA_SALT));
    CHECK(day.kitchen.stock[SEA_SALT] == 8 && day.kitchen.stock[APPLE_JUICE] == 5);
    shop_roundtrip(0);
}

static void place_gift_lot(int kind)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object o = {kind,x,y};
            if (city_check_story(city,&town,o,-1,0) != PLACE_OK) continue;
            CHECK(day_build(&day,&town,o) && city_sync_story(city,&town));
            city_houses_replan(city);
            return;
        }
    CHECK(false);
}

// In counter order. Leave these lots and the walk between their doors
// free while fitting in the older shops and the extra households.
static const struct { Station station; int x, food; } storefronts[] = {
    {GRILL,5,SALAD}, {SHAKE_BAR,24,KELP_SHAKE}, {OVEN,28,BANANA_BREAD},
    {JUICER,13,APPLE_JUICE}, {FREEZER,9,SEA_SALT}
};

static bool on_counter_street(int x, int y, Footprint f)
{
    if (y+f.h <= 19) return false;
    if (y <= 19 && x < 32 && x+f.w > 5) return true;
    for (int i = 0; i < 5; ++i) {
        Footprint shop = footprints[chain_kind(storefronts[i].station)];
        // Include the first step to the right of each shop.
        if (x <= storefronts[i].x+shop.w && x+f.w > storefronts[i].x && y < 20+shop.h) return true;
    }
    return false;
}

static CityId buy_shop_number(Station s, int number)
{
    int kind = chain_kind(s);
    CHECK(kind >= 0);
    int height = TOWN_SIZE;
    while (city_owned(city,(Cell){0,height})) height += DAY_EDGE;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            if (on_counter_street(x,y,footprints[kind])) continue;
            Cell at = {x,y};
            if (city_branch_check(city,&town,s,at,0,0) == PLACE_OK)
                return city_branch_buy(city,&town,s,number,at,0);
        }
    return 0;
}

static CityId buy_gift_shop(Station s)
{
    return buy_shop_number(s,2);
}

// HEX-593: the six original pots precede Anchor House and Jail. The paid
// lots follow those buildings, with jobs on either side of plots 25–48.
static void pot_roundtrip(void)
{
    FirstDay before = day;
    int n = day_slots(&day,POTS);
    CHECK(n > POT_COUNT && n <= POT_LIMIT && city_slot_save(city,path));
    size = read_file(saved);
    CHECK(!memcmp(saved,n > 12 ? "BBCN" : "BBCI",4));
    FirstDay summary;
    CHECK(city_slot_summary(&summary,path) && day_slots(&summary,POTS) == n);
    CHECK(plot_mask_equal(summary.pot_flips,day.pot_flips) && plot_mask_equal(summary.pot_seams,day.pot_seams));
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
    CHECK(!memcmp(before.lots,day.lots,sizeof day.lots) && before.seam_lots == day.seam_lots &&
          before.lot_flips == day.lot_flips && before.builder == day.builder &&
          plot_mask_equal(before.pot_flips,day.pot_flips) && plot_mask_equal(before.pot_seams,day.pot_seams));
    CHECK(!memcmp(before.gifts,day.gifts,sizeof day.gifts) && before.stamps == day.stamps);
    CHECK(!memcmp(before.kitchen.jobs,day.kitchen.jobs,sizeof day.kitchen.jobs) &&
          !memcmp(before.kitchen.stock,day.kitchen.stock,sizeof day.kitchen.stock));
    CHECK(before.kitchen.coins == day.kitchen.coins && before.kitchen.xp == day.kitchen.xp);
    for (int i = 0; i < n; ++i) {
        int lot = pot_lot(i), slot = job_slot(POTS,i);
        CityId id = 256+lot;
        CHECK(day_lot_facing(&day,lot) == day_lot_facing(&before,lot));
        if (i >= 12) CHECK(lot == FIRST_CITY_POT+i-POT_COUNT && slot == 114+i-12);
        CHECK(day_pot_at(&day,day.lots[lot]) == i && city_at(city,day.lots[lot]) == id);
        CityRecord record;
        if (day.kitchen.jobs[slot].food != -1) {
            CHECK(city_get(city,1280+slot,&record) && record.type == CITY_ORDER);
            CHECK(record.order.kitchen == id && !record.order.slot);
        }
    }
    CHECK(city_slot_save(city,path));
    unchanged(saved,size);
}

static void add_pot(int ordinal)
{
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    CHECK(day_slots(&day,POTS) == ordinal);
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object o = {FLOWER_POT,x,y};
            if (city_check_story(city,&town,o,-1,ordinal%2) != PLACE_OK) continue;
            CHECK(city_begin_build(city,&day,&town,o,ordinal%2) && city_sync_story(city,&town));
            city_houses_replan(city);
            CHECK(day.kitchen.coins == coins-(ordinal < POT_COUNT ? 0 : 400) && day.kitchen.xp == xp+5);
            CHECK(day_pot_at(&day,(Cell){x,y}) == ordinal);
            return;
        }
    CHECK(false);
}

static Cell pot_corner(void)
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

static void city_pots(void)
{
    neighborhood(true);
    grow_street();
    place_gift_lot(FLOWER_SHOP);
    for (int i = 0; i < POT_COUNT; ++i) add_pot(i);
    CHECK(!city_branch_count(city) && !day.city_plots && !day_trees(&day,-1));
    CHECK(day_start(&day,52,SEA_FLOWER) && day_start(&day,57,CUP_CORAL));
    CHECK(city_slot_save(city,path));
    size = read_file(saved);
    CHECK(saved[3] < 'I');
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    for (int i = POT_COUNT; i < POT_COUNT+CITY_POT_STEP; ++i) {
        add_pot(i);
        CHECK(day_start(&day,job_slot(POTS,i),i%2 ? CUP_CORAL : SEA_FLOWER));
        CHECK(!day_save(&day,path));
        pot_roundtrip();
    }
    CHECK(!city_slot_save(stale,path) && city_slot_conflict(stale));
    unchanged(saved,size);
    city_free(stale);
    stale = NULL;
    uint8_t image[DAY_SAVE_BYTES], bad[LIMIT];
    size_t bytes = day_encode(&day,image);
    CHECK(bytes && day_decode(&old,image,bytes) && day_slots(&old,POTS) == 6);
    size_t count = HEADER+bytes+16+16+4+4; // No paid plots or expanded orchard.
    size_t first = count+4, last = first+5*20;
    size_t wishes = last+20+4+15*84;
    CHECK(saved[count] == 6 && saved[last+8] == 1 && saved[last+12] == CUP_CORAL);
    CHECK(size == wishes+15*(44+1+12)+4+4);
    const struct { size_t pos; uint32_t value; } faults[] = {
        {count,0},{count,7},{count-4,1},{last+8,2},{last+12,BOUQUET},
        {last+12,UINT32_MAX},{last+16,900*SIM_HZ+1},{wishes+36,99}
    };
    for (size_t i = 0; i < sizeof faults/sizeof *faults; ++i) {
        memcpy(bad,saved,size);
        put32(bad+faults[i].pos,faults[i].value);
        reject(bad,size,true);
    }
    memcpy(bad,saved,size);
    bad[3] = 'H';
    reject(bad,size,true);
    bad[3] = 'J';
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memcpy(bad+last,bad+first,8);
    reject(bad,size,true);
    memset(bad+last,0xff,8);
    reject(bad,size,true);

    Cell negative = pot_corner();
    int index = day_lot_index(&day,pot_lot(11));
    CHECK(city_check_story(city,&town,(Object){FLOWER_POT,-1,-1},index,1) == PLACE_OK);
    CHECK(day_move_facing(&day,&town,index,negative,1) && city_sync_story(city,&town));
    day.saved_at = 1;
    day.saved_fast = true;
    day_elapsed(&day,1+44*SIM_HZ);
    CHECK(day.kitchen.jobs[89].ticks == 20*SIM_HZ && !day.kitchen.jobs[84].ticks);
    pot_roundtrip();
    CHECK(day_seam_word(&day) == (UINT64_C(1)<<57) && day_pot_at(&day,negative) == 11);
    memcpy(bad,saved,size);
    bad[HEADER+bytes+7] = 0; // A pot at (-1,-1) must have its presence bit.
    reject(bad,size,true);
    day_elapsed(&day,1+45*SIM_HZ);
    day.kitchen.stock[CUP_CORAL] = 150;
    CHECK(!city_original_collect(city,&day,89));
    pot_roundtrip();
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    CHECK(day_sell(&day,CUP_CORAL,1) && city_original_collect(city,&day,89));
    CHECK(day.kitchen.stock[CUP_CORAL] == 150 && !city_original_collect(city,&day,89));
    pot_roundtrip();
    CHECK(!city_slot_save(stale,path) && city_slot_conflict(stale));
    unchanged(saved,size);
    city_free(stale);
    // Builder assignments are stored by shop, not by the size of the
    // Story lot array. Preserve both phases and the paid pot's own timer.
    CityId flowers = buy_gift_shop(FLORIST);
    CHECK(flowers && city_send_builder(city,flowers) && day_start(&day,89,SEA_FLOWER));
    pot_roundtrip();
    CHECK(day.builder == -branch_builder(FLORIST));
    day.builder = branch_builder(FLORIST);
    pot_roundtrip();
    city_houses_away(city,branch_duration(FLORIST)/2,false);
    day_production_step(&day,branch_duration(FLORIST)/2,false);
    CHECK(!day.builder && !city_location(city,flowers)->construction);
    CHECK(day.kitchen.jobs[89].ticks == 150*SIM_HZ);
    pot_roundtrip();
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
}

static void gift_shops(void)
{
    // Keep an unrelated counter intact while migrating a six-branch town.
    CHECK(counter_change(city,COUNTER_ICE_2,SEA_SALT,1));
    place_gift_lot(FLOWER_SHOP);
    shop_roundtrip(1);
    CHECK(!memcmp(saved,"BBCE",4));
    CityId flowers = buy_gift_shop(FLORIST);
    CHECK(flowers && city_send_builder(city,flowers));
    shop_roundtrip(1);
    CHECK(!memcmp(saved,"BBCF",4) && day.builder == -branch_builder(FLORIST));
    city_houses_away(city,branch_duration(FLORIST),false);
    CHECK(!day.builder && !day_slots(&day,POTS));
    shop_roundtrip(1);
    // A real site can open before the first pot, but cannot already have
    // made a bouquet. Check the payload independently of the checksum.
    size_t site = size-4-ADDRESS-4-12*city_home_count(city)-100;
    CHECK(get64(saved+site) == flowers);
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    bad[3] = 'E';
    reject(bad,size,true);
    memcpy(bad,saved,size);
    put32(bad+site+44,BOUQUET);
    reject(bad,size,true);

    place_gift_lot(FLOWER_POT);
    place_gift_lot(PERFUME_SHOP);
    CityId perfume = buy_gift_shop(PERFUMERY);
    CHECK(perfume && city_branch_count(city) == 8 && city_send_builder(city,perfume));
    day.builder = branch_builder(PERFUMERY);
    shop_roundtrip(1);
    city_houses_away(city,branch_duration(PERFUMERY)/2,false);
    CHECK(!day.builder && !city_location(city,perfume)->construction);
    CHECK(!counter_index(FLORIST,2) && !counter_index(PERFUMERY,2));

    day.jelly = 500;
    day.kitchen.stock[SEA_FLOWER] = 14;
    day.kitchen.stock[CUP_CORAL] = 4;
    for (int i = 0; i < 2; ++i) {
        Station station = i ? PERFUMERY : FLORIST;
        CityId id = i ? perfume : flowers;
        CHECK(day_add_gift_slot(&day,station));
        for (int j = 1; j < GIFT_SLOTS; ++j) CHECK(branch_add_gift_slot(city,id,station,j));
        CHECK(branch_start(city,id,GIFT_SLOTS-1,BOUQUET+i));
        CHECK(branch_boost(city,id,5) && day_start(&day,job_slot(station,1),BOUQUET+i));
    }
    CHECK(!day.kitchen.stock[SEA_FLOWER] && !day.kitchen.stock[CUP_CORAL]);
    shop_roundtrip(1);
    for (int i = 0; i < 2; ++i) {
        Station station = i ? PERFUMERY : FLORIST;
        const CityBranch *b = city_second(city,station);
        CHECK(b->slots == GIFT_SLOTS && b->jobs[GIFT_SLOTS-1].food == BOUQUET+i);
        CHECK(b->boost == 300*SIM_HZ && !day.boost[station] && day_slots(&day,station) == 2);
    }
    city_houses_away(city,90*SIM_HZ,true);
    day_production_step(&day,90*SIM_HZ,true);
    CHECK(!day.gifts[0].delivered && !day.gifts[1].delivered);
    uint64_t served = city_served(city);
    int coins = day.kitchen.coins;
    for (int i = 0; i < 2; ++i) {
        Station station = i ? PERFUMERY : FLORIST;
        CHECK(branch_collect(city,i ? perfume : flowers,GIFT_SLOTS-1));
        CHECK(city_original_collect(city,&day,job_slot(station,1)));
        int who = gift_recipient(&day,BOUQUET+i);
        CHECK(day_give(&day,who,BOUQUET+i,0,NULL));
        CHECK(!day_give(&day,who,BOUQUET+i,0,NULL));
    }
    CHECK(day.kitchen.coins == coins+395 && city_served(city) == served);
    CHECK(passport_claim(&day,29,NULL) && passport_claim(&day,31,NULL));
    shop_roundtrip(1);
    CHECK(!passport_claim(&day,29,NULL) && !passport_claim(&day,31,NULL));
    for (int i = 0; i < 2; ++i) {
        GiftOrder *order = &day.gifts[i];
        CHECK(order->delivered == 1 && order->cooldown == ACTIVITY_COOLDOWN_TICKS);
        CHECK(!day_give(&day,gift_recipient(&day,BOUQUET+i),BOUQUET+i,1,NULL));
        --order->extra_slots;
        CHECK(!city_slot_save(city,path) && city_slot_conflict(city));
        ++order->extra_slots;
        CityBranch *b = &city->branches[6+i];
        --b->slots;
        CHECK(!city_slot_save(city,path) && city_slot_conflict(city));
        ++b->slots;
        unchanged(saved,size);
    }
    day_production_step(&day,ACTIVITY_COOLDOWN_TICKS,false);
    shop_roundtrip(1);
    CHECK(counter_change(city,COUNTER_ICE_2,SEA_SALT,-1));
    CHECK(city_served(city) == served && !day.gifts[0].cooldown && !day.gifts[1].cooldown);
    shop_roundtrip(0);
    // Migrate a BBCF street with both gift histories and a held counter serving.
    CHECK(counter_change(city,COUNTER_ICE_2,SEA_SALT,1));
    for (int i = 1; i < POT_COUNT; ++i) add_pot(i);
    shop_roundtrip(1);
    for (int i = POT_COUNT; i < POT_COUNT+CITY_POT_STEP; ++i) add_pot(i);
    CHECK(day_start(&day,89,SEA_FLOWER));
    pot_roundtrip();
    CHECK(city_branch_count(city) == 8 && city_served(city) == served &&
          counter_count(city,COUNTER_ICE_2,SEA_SALT) == 1);
    CHECK(!passport_claim(&day,29,NULL) && !passport_claim(&day,31,NULL));
}

// HEX-594: numbered shops share the same records. Return the first home
// after the variable-length growers and any outer parcels.
static size_t numbered_roundtrip(const char *magic)
{
    FirstDay before = day;
    CityBranch branches[8*(BRANCH_LIMIT-1)];
    CityId counters[COUNTER_SHOPS];
    for (int i = 0; i < COUNTER_SHOPS; ++i) counters[i] = counter_location(city,i+1);
    size_t n = city_branch_count(city);
    CHECK(n >= 2 && n <= sizeof branches/sizeof *branches);
    if (magic[3] == 'J') CHECK(n <= 16);
    if (magic[3] < 'P') CHECK(n <= 24);
    if (magic[3] < 'S') CHECK(n <= 32);
    if (magic[3] < 'U') CHECK(n <= 40);
    if (magic[3] < 'W') CHECK(n <= 48);
    if (magic[3] < 'Y') CHECK(n <= 56);
    if (magic[3] < 'a') CHECK(n <= 64);
    if (magic[3] < 'c') CHECK(n <= 72);
    if (magic[3] < 'e') CHECK(n <= 80);
    memcpy(branches,city->branches,n*sizeof *branches);
    CHECK(city_slot_save(city,path));
    size = read_file(saved);
    CHECK(!memcmp(saved,magic,4));
    uint8_t image[DAY_SAVE_BYTES];
    size_t homes = city_home_count(city), base = HEADER+day_encode(&day,image)+16;
    if (magic[3] >= 'L') base += 4;
    if (magic[3] >= 'T') {
        uint8_t high[4];
        put32(high,(uint32_t)day.seam_plots.words[1]);
        CHECK(!memcmp(saved+base,high,4));
        base += 4;
        if (magic[3] >= 'Z') {
            put32(high,(uint32_t)(day.seam_plots.words[1] >> 32));
            CHECK(!memcmp(saved+base,high,4));
            base += 4;
        } else CHECK(!(day.seam_plots.words[1] >> 32));
    }
    if (magic[3] >= 'd') {
        uint8_t high[4];
        put32(high,(uint32_t)day.seam_plots.words[2]);
        CHECK(!memcmp(saved+base,high,4));
        base += 4;
    } else CHECK(!day.seam_plots.words[2]);
    CHECK(get64(saved+base) == homes && get64(saved+base+8) == n);
    int paid = day_slots(&day,POTS) > POT_COUNT ? day_slots(&day,POTS)-POT_COUNT : 0;
    int trees = city_orchard(&day) ? day_trees(&day,-1) : 0;
    size_t plots = base+16, orchard = plots+4+16*day.city_plots;
    size_t pots = orchard+4+(trees > 24 ? 20*(trees-24) : 0);
    CHECK(!memcmp(saved+plots,(uint8_t[4]){day.city_plots},4));
    uint8_t count[4];
    put32(count,trees);
    CHECK(!memcmp(saved+orchard,count,4) && !memcmp(saved+pots,(uint8_t[4]){paid},4));
    size_t clear = pots+4+20*paid;
    CHECK(!memcmp(saved+clear,(uint8_t[4]){day.outer_cleared},4)); // No pending clearing jobs.
    size_t first = clear+4+day.outer_parcels*(8+CITY_CELLS);
    size_t tail = check_counter_records(first+homes*(84+44+1+12)+n*100);
    int retry = city->counter_retry;
    if (magic[3] >= 'R') {
        CHECK(size >= tail+8 && !memcmp(saved+tail,(uint8_t[4]){retry},4));
        tail += 4;
    }
    if (magic[3] >= 'O') {
        const Festival *f = &city->festival;
        CHECK(size == tail+FESTIVAL_HEADER+20*f->count+24*city_pennant_count(city)+4);
        CHECK(get64(saved+tail) == f->started && get64(saved+tail+8) == f->eligible);
        CHECK(saved[tail+24] == f->count && get64(saved+tail+28) == city_pennant_count(city));
        if (!f->started && !city_pennant_count(city))
            CHECK(!memcmp(saved+tail,(uint8_t[FESTIVAL_HEADER]){0},FESTIVAL_HEADER));
    } else CHECK(tail == size-4);
    FirstDay summary;
    CHECK(city_slot_summary(&summary,path) && summary.builder == before.builder &&
          branch_sites_equal(summary.branch_sites,before.branch_sites));
    CHECK(summary.city_plots == before.city_plots && plot_mask_equal(summary.seam_plots,before.seam_plots));
    CHECK(day_trees(&summary,-1) == day_trees(&before,-1) && day_slots(&summary,POTS) == day_slots(&before,POTS));
    CHECK(plot_mask_equal(summary.pot_seams,before.pot_seams) && plot_mask_equal(summary.pot_flips,before.pot_flips));
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
    CHECK(plot_mask_equal(day.pot_seams,before.pot_seams) && plot_mask_equal(day.pot_flips,before.pot_flips));
    if (magic[3] >= 'R') CHECK(city->counter_retry == retry);
    for (int i = 0; i < COUNTER_SHOPS; ++i) CHECK(counter_location(city,i+1) == counters[i]);
    CHECK(city_branch_count(city) == n && day.builder == before.builder &&
          branch_sites_equal(day.branch_sites,before.branch_sites) && day.kitchen.coins == before.kitchen.coins &&
          day.jelly == before.jelly && day.kitchen.xp == before.kitchen.xp &&
          !memcmp(day.upgrades,before.upgrades,sizeof day.upgrades) &&
          !memcmp(day.boost,before.boost,sizeof day.boost) &&
          !memcmp(&day.kitchen,&before.kitchen,sizeof day.kitchen));
    for (size_t i = 0; i < n; ++i) {
        const CityBranch *b = city_branch(city,i), *a = branches+i;
        CHECK(b == city_numbered(city,a->station,a->number) && b->id == a->id && city_at(city,a->at) == a->id);
        CHECK(b->at.x == a->at.x && b->at.y == a->at.y && b->slots == a->slots &&
              b->construction == a->construction && b->boost == a->boost &&
              b->opening == a->opening && b->facing == a->facing && !memcmp(b->jobs,a->jobs,sizeof a->jobs));
    }
    CHECK(city_slot_save(city,path));
    unchanged(saved,size);
    return first;
}

static void add_homes(size_t count, bool leave_site)
{
    int height = TOWN_SIZE+(count >= 115 ? 4 : count >= 105 ? 3 : count >= 95 ? 2 : 0)*DAY_EDGE;
    for (int y = height-2; y >= 0 && city_home_count(city) < count; --y)
        for (int x = TOWN_SIZE-2; x >= 0 && city_home_count(city) < count; --x) {
            if (on_counter_street(x,y,footprints[CIVILIAN_HOME])) continue;
            if (!city_house_buy(city,&town,(Cell){x,y},1)) continue;
            if (!leave_site || city_home_count(city) < count) city_houses_away(city,HOUSE_BUILD,false);
        }
    city_wishes_init(city);
    CHECK(city_home_count(city) == count && city_occupied_homes(city) == count-leave_site);
}

// No paid garden or expanded orchard. BBCN gains only the BBCL high word
// and another 20-byte pot record when migrating from BBCI.
enum { LAYOUT = HEADER+BBED_SIZE, PAID_POTS = LAYOUT+20+16+4+4 };

static void pot_gate(int n, size_t homes, int meals)
{
    add_homes(homes,true);
    CivilianWish *wish = &city->homes[0].wish;
    wish->served = meals;
    wish->offer = meals+1;
    CHECK(city_pot_limit(city,&day) == n && !city_pot_available(city,&day,pot_lot(n)));
    --wish->served;
    pot_roundtrip();
    size_t home_at = PAID_POTS-(n == 12 ? 4 : 0)+4+(n-POT_COUNT)*20+4;
    uint8_t site[84], bad[LIMIT];
    memcpy(site,saved+home_at+(homes-1)*84,sizeof site);
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    CHECK(city_occupied_homes(city) == homes && city_pot_limit(city,&day) == n);
    const CityHome *h = city_home(city,0);
    ++day.kitchen.stock[h->wish.food];
    CHECK(city_deliver(city,h->fish,h->wish.offer,h->wish.food,NULL));
    CHECK(city_served(city) == (uint64_t)meals && city_pot_limit(city,&day) == n+6);
    pot_roundtrip(); // No format change until the purchase.
    City *stale = NULL;
    FirstDay old;
    uint64_t revision;
    CHECK(city_slot_inspect(&old,path,&revision) == STORY_SAVED && revision);
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    size_t previous = size;
    add_pot(n);
    CHECK(day_start(&day,job_slot(POTS,n),SEA_FLOWER));
    SaveLock lock;
    CHECK(save_lock(&lock,path) == SAVE_LOCKED);
    CHECK(!city_slot_update(city,path) && city_slot_busy(city) && !city_slot_conflict(city));
    save_unlock(&lock);
    unchanged(saved,size);
    pot_roundtrip();
    CHECK(size == previous+(n == 12 ? 24 : 20) && saved[PAID_POTS] == n+1-POT_COUNT);
    CHECK(!city_slot_delete(path,revision) && !city_slot_update(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    unchanged(saved,size);

    // Both checks must run after restoring the actual households.
    size_t wishes = PAID_POTS+4+(n+1-POT_COUNT)*20+4+homes*84;
    memcpy(bad,saved,size);
    put32(bad+wishes+36,meals-1);
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memcpy(bad+wishes-84,site,sizeof site);
    memset(bad+wishes+(homes-1)*44,0,44);
    reject(bad,size,true);
    for (int i = n+1; i < n+6; ++i) {
        add_pot(i);
        CHECK(day_start(&day,job_slot(POTS,i),i%2 ? CUP_CORAL : SEA_FLOWER));
    }
    pot_roundtrip();
    city_wishes_step(city,city->homes[0].wish.wait,false);
}

static void later_pots(void)
{
    neighborhood(true);
    grow_street();
    FirstDay no_shop = day;
    place_gift_lot(FLOWER_SHOP);
    for (int i = 0; i < 12; ++i) {
        add_pot(i);
        CHECK(day_start(&day,job_slot(POTS,i),i%2 ? CUP_CORAL : SEA_FLOWER));
    }
    pot_gate(12,25,200);
    pot_gate(18,35,300);
    CHECK(!city_branch_count(city) && !day.city_plots && !day_trees(&day,-1));
    CHECK(late_pots(day.pot_flips) == 0xaaa && !plot_mask_any(day.pot_seams) && !day.seam_lots);
    CHECK(day_slots(&day,POTS) == 24 && city_stock_limit(city,&day,CUP_CORAL) == 270);
    CHECK(!day_save(&day,path) && !day_load(&(FirstDay){0},path));
    uint8_t bad[LIMIT];
    size_t first = PAID_POTS+4+6*20, last = first+11*20;
    CHECK(!get64(saved+PAID_POTS-8) && saved[PAID_POTS] == 18);
    CHECK(size == last+20+4+35*(84+44+1+12)+4+4);
    const struct { size_t pos; uint32_t value; } faults[] = {
        {PAID_POTS,0},{PAID_POTS,6},{PAID_POTS,19},{PAID_POTS,UINT32_MAX},
        {first,INT32_MAX},{last+4,UINT32_C(0x80000000)},
        {first+8,2},{first+12,FOOD_KELP},{last+8,UINT32_MAX},{last+12,BOUQUET},
        {last+16,900*SIM_HZ+1},{last+16,UINT32_MAX}
    };
    for (size_t i = 0; i < sizeof faults/sizeof *faults; ++i) {
        memcpy(bad,saved,size);
        put32(bad+faults[i].pos,faults[i].value);
        reject(bad,size,true);
    }
    memcpy(bad,saved,size);
    bad[3] = 'O';
    reject(bad,size,true);
    memcpy(bad,saved,size);
    CHECK(day_encode(&no_shop,bad+HEADER) == BBED_SIZE);
    reject(bad,size,true); // Paid records cannot substitute for the original shop.
    memcpy(bad,saved,size);
    memcpy(bad+last,bad+first,8);
    reject(bad,size,true);
    memset(bad+last,0xff,8);
    reject(bad,size,true); // No signed land.
    reject(bad,last+19,false);

    // Cross both the old lot-mask boundary and the machine word boundary.
    Cell negative = pot_corner();
    const int ordinals[] = {11,12,17,18,23};
    for (size_t i = 0; i < sizeof ordinals/sizeof *ordinals; ++i) {
        int ordinal = ordinals[i], lot = pot_lot(ordinal), index = day_lot_index(&day,lot);
        Cell from = day.lots[lot];
        int flip = ordinal != 17;
        CHECK(city_check_story(city,&town,(Object){FLOWER_POT,-1,-1},index,flip) == PLACE_OK);
        CHECK(day_move_facing(&day,&town,index,negative,flip) && city_sync_story(city,&town));
        pot_roundtrip();
        CHECK(day_pot_at(&day,negative) == ordinal && day_lot_facing(&day,lot) == flip);
        CHECK(day_seam_word(&day) == (ordinal == 11 ? UINT64_C(1)<<57 : 0) && !day.seam_lots);
        CHECK(late_pots(day.pot_seams) == (ordinal < 12 ? 0 : UINT64_C(1)<<(ordinal-12)));
        CHECK(get64(saved+LAYOUT) == day_seam_word(&day));
        if (ordinal == 23) break;
        CHECK(day_move_facing(&day,&town,index,from,ordinal%2) && city_sync_story(city,&town));
        CHECK(!day.seam_lots && !plot_mask_any(day.pot_seams));
    }
    memcpy(bad,saved,size);
    bad[LAYOUT+7] |= 4; // Lot 58 must never use the original mask.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memset(bad+first,0xff,8); // Two paid pots cannot share the signed origin.
    reject(bad,size,true);
    day.saved_at = 1;
    day.saved_fast = true;
    day_elapsed(&day,45*SIM_HZ);
    pot_roundtrip();
    int slot = job_slot(POTS,23);
    CHECK(slot == 125 && day.kitchen.jobs[slot].ticks == 20 && !city_original_collect(city,&day,slot));
    day_elapsed(&day,1+45*SIM_HZ);
    day.kitchen.stock[CUP_CORAL] = 270;
    CHECK(!city_original_collect(city,&day,slot) && day_sell(&day,CUP_CORAL,1));
    pot_roundtrip();
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    int xp = day.kitchen.xp;
    CHECK(city_original_collect(city,&day,slot));
    pot_roundtrip();
    CHECK(!city_original_collect(city,&day,slot) && day.kitchen.xp == xp+recipes[CUP_CORAL].xp);
    CHECK(day.kitchen.stock[CUP_CORAL] == 270 && day_pot_at(&day,negative) == 23);
    CHECK(!city_slot_update(stale,path) && city_slot_conflict(stale));
    unchanged(saved,size);
    city_free(stale);
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
}

static void third_shops(void)
{
    neighborhood(true);
    grow_street();
    place_gift_lot(FLOWER_SHOP);
    place_gift_lot(FLOWER_POT);
    place_gift_lot(PERFUME_SHOP);
    add_homes(25,false);
    CHECK(city_occupied_homes(city) == 25 && city_served(city) == 100);
    day.jelly = 900;
    city->homes[0].wish.served += 99;
    city->homes[0].wish.offer += 99;
    CityId a = buy_shop_number(GRILL,2);
    CHECK(a && !buy_shop_number(GRILL,3));
    ++city->homes[0].wish.served;
    ++city->homes[0].wish.offer;
    CHECK(city_served(city) == 200 && city_slot_save(city,path));
    size = read_file(saved);
    CHECK(!memcmp(saved,"BBC7",4)); // Unlocking permission does not upgrade the file.
    City *stale = NULL;
    FirstDay prior;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&prior));
    CityId b = buy_shop_number(GRILL,3);
    CHECK(b && city_send_builder(city,b) && !city_work_slots(city,&day));
    size_t homes = numbered_roundtrip("BBCJ");
    CHECK(day.builder == -branch_target(GRILL,3));
    CHECK(!city_slot_save(stale,path) && city_slot_conflict(stale));
    unchanged(saved,size);
    city_free(stale);
    uint8_t bad[LIMIT];
    size_t wishes = homes+25*84, first = wishes+25*(44+1), third = first+100;
    CHECK(get64(saved+first) == a && get64(saved+third) == b && saved[third+40] == 2);
    const struct { size_t pos; uint32_t value; } faults[] = {
        {first+12,3}, {third+12,2}, {third+12,4}, {third+12,UINT32_MAX},
        {third+36,3}, {first+40,3}, {third+40,1}, {wishes+36,199},
        {homes-8,7}, {third+28,SECOND_GRILL_BUILD+1}
    };
    for (size_t i = 0; i < sizeof faults/sizeof *faults; ++i) {
        memcpy(bad,saved,size);
        put32(bad+faults[i].pos,faults[i].value);
        reject(bad,size,true);
    }
    memcpy(bad,saved,size);
    bad[3] = 'I';
    reject(bad,size,true);
    bad[3] = 'K';
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memcpy(bad+third+16,bad+first+16,8);
    reject(bad,size,true);

    day.builder = branch_target(GRILL,3);
    numbered_roundtrip("BBCJ");
    city_houses_away(city,SECOND_GRILL_BUILD/2,false);
    CHECK(!day.builder && city_location(city,a)->construction == SECOND_GRILL_BUILD/2);
    CHECK(!city_location(city,b)->construction && !city_location(city,b)->opening);
    CHECK(!counter_location(city,COUNTER_GRILL_2) && counter_location(city,COUNTER_GRILL_3) == b);
    CHECK(counter_change(city,COUNTER_GRILL_3,BURGER,2));
    CHECK(branch_boost(city,b,5) && branch_start(city,b,1,PATTY));
    numbered_roundtrip("BBCJ");
    CHECK(counter_held(city,BURGER) == 2 && city_location(city,b)->boost == 300*SIM_HZ);
    memcpy(bad,saved,size);
    put32(bad+third+40,1); // The only Grand Opening belongs to grill two.
    reject(bad,size,true);
    CHECK(city_branch_finish(city,a,branch_skip_cost(city_location(city,a))));
    CHECK(city_location(city,a)->opening && !city_branch_welcome(city,b));
    numbered_roundtrip("BBCJ");
    CHECK(city_branch_welcome(city,a) && counter_change(city,COUNTER_GRILL_2,BURGER,1));
    numbered_roundtrip("BBCJ");
    CHECK(counter_count(city,COUNTER_GRILL_2,BURGER) == 1 && counter_count(city,COUNTER_GRILL_3,BURGER) == 2);
    memcpy(bad,saved,size);
    memcpy(bad+size-4-ADDRESS,bad+size-4-2*ADDRESS,8);
    reject(bad,size,true);

    // Keep the grill servings through construction in every other chain.
    const Station other[] = {OVEN,JUICER,SHAKE_BAR,FRUIT,FREEZER,FLORIST,PERFUMERY};
    for (size_t i = 0; i < sizeof other/sizeof *other; ++i) {
        Station s = other[i];
        CityId two = buy_shop_number(s,2), three = buy_shop_number(s,3);
        CHECK(two && three && city_send_builder(city,two));
        numbered_roundtrip("BBCJ");
        CHECK(day.builder == -branch_target(s,2));
        city_houses_away(city,branch_duration(s),false);
        CHECK(!day.builder && city_locations(city,s,false) == 3);
        if (s == FREEZER) CHECK(branch_add_freezer(city,three,1));
        if (s == FLORIST || s == PERFUMERY) CHECK(branch_add_gift_slot(city,three,s,1));
        CHECK(branch_boost(city,three,5) && !city_location(city,two)->boost);
        numbered_roundtrip("BBCJ");
    }
    CHECK(city_branch_count(city) == 16 && !branch_sites_any(day.branch_sites));
    day.kitchen.stock[SEA_FLOWER] = 14;
    day.kitchen.stock[CUP_CORAL] = 4;
    CHECK(branch_start(city,city_numbered(city,FLORIST,3)->id,1,BOUQUET));
    CHECK(branch_start(city,city_numbered(city,PERFUMERY,3)->id,1,CAPSIZE));
    numbered_roundtrip("BBCJ");
    CHECK(day.kitchen.stock[SEA_FLOWER] == 7 && day.kitchen.stock[CUP_CORAL] == 2);
}

static void fourth_sites(void)
{
    // Keep a valid unfinished household to test the occupied-home gate on disk.
    add_homes(35,true);
    city->homes[0].wish.served += 100;
    city->homes[0].wish.offer += 100;
    size_t homes = numbered_roundtrip("BBCJ");
    uint8_t site[84], bad[LIMIT];
    memcpy(site,saved+homes+34*84,sizeof site);
    int coins = day.kitchen.coins;
    CityId next = city->next_id;
    CHECK(city_occupied_homes(city) == 34 && city_served(city) == 300 && !buy_shop_number(GRILL,4));
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    --city->homes[0].wish.served;
    CHECK(city_occupied_homes(city) == 35 && city_served(city) == 299 && !buy_shop_number(GRILL,4));
    ++city->homes[0].wish.served;
    CHECK(city_served(city) == 300 && day.kitchen.coins == coins && city->next_id == next);
    numbered_roundtrip("BBCJ"); // Eligibility alone must not require a new reader.
    size_t previous = size;
    memcpy(bad,saved,size);
    bad[3] = 'K';
    reject(bad,size,true);

    City *stale = NULL;
    FirstDay prior;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&prior));
    CityId grill = buy_shop_number(GRILL,4);
    coins -= SECOND_GRILL_PRICE;
    CHECK(grill == next && day.kitchen.coins == coins);
    retry_longer_save();
    CHECK(numbered_roundtrip("BBCK") == homes && size == previous+100 && !day.builder);
    CHECK(branch_sites_equal(day.branch_sites,branch_site_bit(GRILL,4)) && !counter_location(city,COUNTER_GRILL_4));
    CHECK(!city_slot_save(stale,path) && city_slot_conflict(stale));
    unchanged(saved,size);
    city_free(stale);

    CHECK(city_send_builder(city,grill));
    CHECK(numbered_roundtrip("BBCK") == homes);
    CHECK(day.builder == -branch_target(GRILL,4));
    size_t wishes = homes+35*84, first = wishes+35*(44+1), fourth = first+16*100;
    CHECK(get64(saved+fourth) == grill && saved[fourth+12] == 4 && saved[fourth+40] == 2);
    const struct { size_t pos; uint32_t value; } faults[] = {
        {wishes+36,299}, {fourth+12,3}, {fourth+12,5}, {fourth+12,UINT32_MAX},
        {fourth+32,1}, {fourth+36,3}, {fourth+40,1}, {fourth+44,PATTY}
    };
    for (size_t i = 0; i < sizeof faults/sizeof *faults; ++i) {
        memcpy(bad,saved,size);
        put32(bad+faults[i].pos,faults[i].value);
        reject(bad,size,true);
    }
    memcpy(bad,saved,size);
    memcpy(bad+homes+34*84,site,sizeof site);
    memset(bad+wishes+34*44,0,44); // 35 addresses, only 34 occupied.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    put32(bad+first+100+12,4);
    put32(bad+fourth+12,3); // Unique numbers, but four was purchased before three.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memcpy(bad+size-4-ADDRESS,saved+fourth,8); // A construction site cannot hold grill three's servings.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    bad[3] = 'J';
    reject(bad,size,true);
    bad[3] = 'L';
    reject(bad,size,true);

    // The highest builder target can coexist with the fourth grill's site.
    CityId perfume = buy_shop_number(PERFUMERY,4);
    CHECK(perfume && !city_work_slots(city,&day));
    day.builder = branch_target(GRILL,4);
    numbered_roundtrip("BBCK");
    BranchSites pair = branch_site_bit(GRILL,4);
    branch_site_set(&pair,PERFUMERY,4,true);
    CHECK(branch_sites_equal(day.branch_sites,pair));
    CHECK(saved[fourth+40] == 3 && !saved[fourth+100+40]);
    memcpy(bad,saved,size);
    put32(bad+fourth+100+40,2); // Patrick cannot be walking and hammering at different sites.
    reject(bad,size,true);
    city_houses_away(city,SECOND_GRILL_BUILD/2,false);
    CHECK(!day.builder && branch_sites_equal(day.branch_sites,branch_site_bit(PERFUMERY,4)));
    CHECK(city_location(city,perfume)->construction == SECOND_PERFUME_BUILD-SECOND_GRILL_BUILD/2);
    CHECK(counter_location(city,COUNTER_GRILL_4) == grill && !city_branch_welcome(city,grill));
    CHECK(counter_count(city,COUNTER_GRILL_2,BURGER) == 1 && counter_count(city,COUNTER_GRILL_3,BURGER) == 2);
    const Station other[] = {PERFUMERY,FREEZER,JUICER,FRUIT,FLORIST,OVEN,SHAKE_BAR};
    for (size_t i = 0; i < sizeof other/sizeof *other; ++i) {
        Station s = other[i];
        CityId id = i ? buy_shop_number(s,4) : perfume;
        CHECK(id && city_send_builder(city,id));
        coins -= branch_price(s);
        numbered_roundtrip("BBCK");
        CHECK(day.kitchen.coins == coins && city_location(city,id)->slots == branch_slots(s));
        CHECK(day.builder == -branch_target(s,4) && branch_sites_equal(day.branch_sites,branch_site_bit(s,4)));
        day.builder = branch_target(s,4);
        city_houses_away(city,branch_duration(s)/2,false);
        CHECK(!day.builder && !branch_sites_any(day.branch_sites) && city_locations(city,s,false) == 4);
        if (s == FREEZER) CHECK(branch_add_freezer(city,id,1));
        if (s == FLORIST || s == PERFUMERY) CHECK(branch_add_gift_slot(city,id,s,1));
    }
    CHECK(city_branch_count(city) == 24 && city_locations(city,GRILL,false) == 4);
    numbered_roundtrip("BBCK");
}

// HEX-592: fill every counter, including the five appended addresses. The
// fourth shops were purchased in a different order than their counter IDs.
static void fourth_counters(void)
{
    CityId shake = city_numbered(city,SHAKE_BAR,4)->id;
    day.kelp_harvests = 20;
    day.kitchen.stock[FOOD_KELP] = 40;
    for (int i = 0; i < 10; ++i) {
        CHECK(branch_start(city,shake,0,KELP_SHAKE) && branch_start(city,shake,1,KELP_SHAKE));
        CHECK(city_branches_step(city,day_recipe_ticks(&day,KELP_SHAKE),false));
        CHECK(branch_collect(city,shake,0) && branch_collect(city,shake,1));
    }
    CHECK(!counter_location(city,COUNTER_SHAKE_4));
    dave_tastes();
    CHECK(counter_change(city,COUNTER_GRILL_2,BURGER,-1) && counter_change(city,COUNTER_GRILL_3,BURGER,-2));
    numbered_roundtrip("BBCK");
    CHECK(!counter_held(city,-1));
    day.kitchen.stock[BURGER] = day.kitchen.stock[TOAST] = 25;
    day.kitchen.stock[SEA_SALT] = day.kitchen.stock[APPLE_JUICE] = 25;
    // The first east-side home has a clear walk to the new shop.
    CityHome *diner = &city->homes[10];
    CityId fish = diner->fish;
    diner->wish.food = SEA_SALT;
    CHECK(counter_change(city,COUNTER_ICE_4,SEA_SALT,1) && counter_step(city));
    CHECK(counter_assigned(city,fish) == COUNTER_ICE_4);
    const struct { Station station; int index, food; } shops[] = {
        {GRILL,COUNTER_GRILL_4,BURGER}, {SHAKE_BAR,COUNTER_SHAKE_4,KELP_SHAKE},
        {OVEN,COUNTER_BAKERY_4,TOAST}, {JUICER,COUNTER_JUICE_4,APPLE_JUICE}, {FREEZER,COUNTER_ICE_4,SEA_SALT}
    };
    for (int i = 0; i < 5; ++i) {
        Station s = shops[i].station;
        int food = shops[i].food;
        CHECK(shops[i].index == 16+i && counter_index(s,4) == shops[i].index);
        for (int n = 1; n <= 4; ++n) {
            int index = counter_index(s,n);
            int add = COUNTER_SIZE-counter_count(city,index,food);
            CHECK(counter_change(city,index,food,add));
        }
    }
    numbered_roundtrip("BBCK");
    CHECK(counter_held(city,-1) == 80 && counter_assigned(city,fish) == COUNTER_ICE_4);
    for (int i = 0; i < 5; ++i) {
        int index = shops[i].index;
        CHECK(counter_location(city,index) == city_numbered(city,shops[i].station,4)->id);
        CHECK(counter_count(city,index,shops[i].food) == 4);
    }
    size_t last = size-4-ADDRESS;
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    memcpy(bad+last,saved+last-5*ADDRESS,8); // Duplicate Ice Cream Shop 3.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memcpy(bad+last-ADDRESS,saved+last,ADDRESS);
    memcpy(bad+last,saved+last-ADDRESS,ADDRESS); // Valid shelves out of order.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    put32(bad+size-4-PORTION,APPLE_JUICE);
    reject(bad,size,true);
    memcpy(bad,saved,size);
    bad[last+8+12] ^= 1; // Right diner, wrong offer.
    reject(bad,size,true);
    City *stale = NULL;
    FirstDay prior;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&prior));
    CHECK(counter_change(city,COUNTER_ICE_4,SEA_SALT,-1));
    numbered_roundtrip("BBCK");
    CHECK(counter_held(city,-1) == 79 && counter_assigned(city,fish) == COUNTER_ICE_4);
    CHECK(!city_slot_save(stale,path) && city_slot_conflict(stale));
    unchanged(saved,size);
    city_free(stale);
}

// HEX-586: move one working restaurant. Its address, boost, counter and
// production stay local while the original and both siblings keep cooking.
static void four_grills(void)
{
    CityId id[4];
    for (int i = 0; i < 4; ++i) id[i] = counter_location(city,counter_index(GRILL,i+1));
    CHECK(branch_collect(city,id[2],1)); // The earlier patty at Krusty Krab 3.
    day.kitchen.stock[LETTUCE] = 2;
    day.kitchen.stock[TOMATO] = 4;
    day.kitchen.stock[KETCHUP] = 1;
    int slot = job_slot(GRILL,0);
    CHECK(day_start(&day,slot,PATTY) && branch_start(city,id[1],1,KETCHUP));
    CHECK(branch_start(city,id[2],1,SALAD) && branch_start(city,id[3],1,BURGER));
    CHECK(day_boost(&day,GRILL,10) && branch_boost(city,id[3],5));
    day_production_step(&day,SIM_HZ,false);
    city_houses_away(city,SIM_HZ,false);
    Cell old = city_location(city,id[3])->at;
    int coins = day.kitchen.coins, jelly = day.jelly;
    CityId next = city->next_id;
    bool moved = false;
    for (int y = TOWN_SIZE-1; y >= 0 && !moved; --y)
        for (int x = TOWN_SIZE-1; x >= 0 && !moved; --x)
            moved = city_branch_move(city,&town,id[3],(Cell){x,y},3);
    CHECK(moved && !city_at(city,old));
    numbered_roundtrip("BBCK");
    CHECK(day.kitchen.coins == coins && day.jelly == jelly && city->next_id == next && !city_at(city,old));
    CHECK(city_branch_count(city) == 24 && city_location(city,id[3])->facing == 3);
    const int food[] = {PATTY,KETCHUP,SALAD,BURGER};
    const int boost[] = {599,0,0,299};
    for (int i = 0; i < 4; ++i) {
        int index = counter_index(GRILL,i+1);
        CHECK(counter_location(city,index) == id[i] && counter_count(city,index,BURGER) == 4);
        const CityBranch *b = city_location(city,id[i]);
        Job job = i ? b->jobs[1] : day.kitchen.jobs[slot];
        CHECK((i ? b->boost : day.boost[GRILL]) == boost[i]*SIM_HZ);
        CHECK(job.food == food[i] && job.ticks == day_recipe_ticks(&day,food[i])-(boost[i] ? 2 : 1)*SIM_HZ);
    }
}

// Reaching both goals still permits the earlier format until a shop is bought.
// Keep the unopened last home to check the same gate on disk.
static size_t perfume_gate(int number, size_t count, uint64_t meals, const char *version, uint8_t site[84])
{
    add_homes(count,true);
    size_t homes = numbered_roundtrip(version);
    memcpy(site,saved+homes+(count-1)*84,84);
    int coins = day.kitchen.coins;
    CityId next = city->next_id;
    ++city->homes[0].wish.served;
    CHECK(city_occupied_homes(city) == count-1 && city_served(city) == meals);
    CHECK(!buy_shop_number(PERFUMERY,number));
    --city->homes[0].wish.served;
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    CHECK(city_occupied_homes(city) == count && city_served(city) == meals-1);
    CHECK(!buy_shop_number(PERFUMERY,number));
    CHECK(city->next_id == next && day.kitchen.coins == coins);
    numbered_roundtrip(version);
    const CityHome *h = city_home(city,0);
    ++day.kitchen.stock[h->wish.food];
    CHECK(city_deliver(city,h->fish,h->wish.offer,h->wish.food,NULL) && city_served(city) == meals);
    city_wishes_step(city,h->wish.wait,false);
    CHECK(numbered_roundtrip(version) == homes);
    return homes;
}

// A fifth address in just one chain needs BBCP, even if an earlier-numbered
// site is bought next. The first four perfume shops have no food counters.
static void fifth_sites(bool growers)
{
    neighborhood(true);
    grow_street();
    place_gift_lot(FLOWER_SHOP);
    place_gift_lot(FLOWER_POT);
    place_gift_lot(PERFUME_SHOP);
    day.kitchen.coins = 350000;
    day.jelly = 200;
    add_homes(35,false);
    city->homes[0].wish.served += 299;
    city->homes[0].wish.offer += 299;
    for (int n = 2; n <= 4; ++n) {
        CHECK(buy_shop_number(PERFUMERY,n));
        city_houses_away(city,SECOND_PERFUME_BUILD,false);
    }
    uint8_t site[84], bad[LIMIT];
    size_t homes = perfume_gate(5,45,400,"BBCK",site);
    CityId next = city->next_id;
    CHECK(city_plot_limit(city,&day) == day_plot_limit(&day)+48 &&
          city_orchard_capacity(city,&day) == 120 && city_pot_limit(city,&day) == 30);
    size_t previous = size;
    Festival offer;
    CHECK(festival_preview(city,&offer) && festival_accept(city,&offer));
    CHECK(numbered_roundtrip("BBCO") == homes+4 && size == previous+4+FESTIVAL_HEADER);
    memcpy(bad,saved,size);
    bad[3] = 'P';
    reject(bad,size,true); // No fifth shop, even though the household goals are met.
    memset(bad+size-4-FESTIVAL_HEADER,0,FESTIVAL_HEADER);
    reject(bad,size,true);
    bad[3] = 'O';
    reject(bad,size,true); // BBCO still requires an active round or a prize.

    City *stale = NULL;
    FirstDay prior;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&prior));
    CityId perfume = buy_shop_number(PERFUMERY,5);
    CHECK(perfume == next && city_send_builder(city,perfume));
    homes = numbered_roundtrip("BBCP");
    CHECK(size == previous+4+100+FESTIVAL_HEADER && city->festival.started == 400);
    BranchSites bit31 = {{UINT32_C(1)<<31}};
    CHECK(branch_sites_equal(branch_site_bit(PERFUMERY,5),bit31));
    CHECK(branch_sites_equal(day.branch_sites,branch_site_bit(PERFUMERY,5)) &&
          day.builder == -branch_target(PERFUMERY,5));
    CHECK(!city_slot_update(stale,path) && city_slot_conflict(stale));
    unchanged(saved,size);
    city_free(stale);
    memcpy(bad,saved,size);
    bad[3] = 'O';
    reject(bad,size,true); // A valid festival cannot hide a fifth site from an older reader.
    CHECK(festival_cancel(city));
    numbered_roundtrip("BBCP");
    CHECK(!festival_active(city) && !city_pennant_count(city));
    size_t wishes = homes+45*84, fifth = wishes+45*(44+1)+3*100;
    CHECK(get64(saved+fifth) == perfume && saved[fifth+12] == 5 && saved[fifth+40] == 2);
    const struct { size_t pos; uint32_t value; } faults[] = {
        {homes-16,37}, {homes-12,97}, {homes-8,19}, // Existing limits on paid plots, trees and paid pots.
        {wishes+36,399}, {fifth+12,4}, {fifth+12,6}, {fifth+36,2}, {fifth+40,1},
        {fifth+44,CAPSIZE}, {fifth+28,SECOND_PERFUME_BUILD+1}
    };
    for (size_t i = 0; i < sizeof faults/sizeof *faults; ++i) {
        memcpy(bad,saved,size);
        put32(bad+faults[i].pos,faults[i].value);
        reject(bad,size,true);
    }
    memcpy(bad,saved,size);
    memcpy(bad+wishes-84,site,sizeof site);
    memset(bad+wishes+44*44,0,44); // Keep the 45th address, but restore it as an unfinished home.
    reject(bad,size,true);
    memcpy(bad,saved,size);
    put32(bad+fifth-100+12,5);
    put32(bad+fifth+12,4);
    reject(bad,size,true);
    // Every word of the idle, prize-free header is required and zero.
    for (size_t at = size-4-FESTIVAL_HEADER; at < size-4; at += 4) {
        memcpy(bad,saved,size);
        put32(bad+at,1);
        reject(bad,size,true);
    }
    memcpy(bad,saved,size);
    reject(bad,size-FESTIVAL_HEADER,true);
    // Remove the high plot word and festival header to match BBCK's layout.
    size_t high = homes-16-16-4;
    memcpy(bad+high,saved+high+4,size-high-4);
    bad[3] = 'K';
    reject(bad,size-FESTIVAL_HEADER-4,true);
    memcpy(bad,saved,size);
    bad[3] = 'Q';
    reject(bad,size,true);

    const char *version = growers ? "BBCQ" : "BBCP";
    if (growers) {
        // The six new lot numbers once belonged to branch builder targets.
        // The branch record must restore the destination after the last pot.
        for (int i = 1; i < 24; ++i) add_pot(i);
        numbered_roundtrip("BBCP");
        size_t before = size;
        for (int i = 24; i < 30; ++i) add_pot(i);
        CHECK(day_start(&day,143,CUP_CORAL));
        numbered_roundtrip("BBCQ");
        CHECK(size == before+6*20 && day.builder == -branch_target(PERFUMERY,5));
        CHECK(late_pots(day.pot_flips) == 0x2aaaa && day.kitchen.jobs[143].food == CUP_CORAL);
        memcpy(bad,saved,size);
        bad[3] = 'P';
        reject(bad,size,true);
        fifth += 24*20;
    }
    CityId grill = buy_shop_number(GRILL,2);
    CHECK(grill && !city_work_slots(city,&day));
    day.builder = branch_target(PERFUMERY,5);
    numbered_roundtrip(version);
    CHECK(branch_sites_equal(day.branch_sites,(BranchSites){{UINT32_C(0x80000001)}}) && saved[fifth+40] == 3);
    memcpy(bad,saved,size);
    put32(bad+fifth+100+40,2); // Patrick is already hammering at Perfume Shop 5.
    reject(bad,size,true);
    city_houses_away(city,SECOND_GRILL_BUILD,false);
    numbered_roundtrip(version);
    CHECK(city_branch_welcome(city,grill) && day.builder == branch_target(PERFUMERY,5));
    CHECK(branch_sites_equal(day.branch_sites,bit31) && city_location(city,perfume)->construction == 60*SIM_HZ);
    city_houses_away(city,30*SIM_HZ,false);
    CHECK(!day.builder && !branch_sites_any(day.branch_sites) && city_locations(city,PERFUMERY,false) == 5);
    numbered_roundtrip(version);
}

static void festival_retry(const char *version, int number, uint64_t meals)
{
    int grill = counter_index(GRILL,number);
    const char *pending = version[3] >= 'R' ? version : "BBCR";
    day.kelp_harvests += 3;
    day.kitchen.stock[KELP_FRIES] = 2;
    CHECK(counter_change(city,grill,KELP_FRIES,1));
    numbered_roundtrip(version);
    size_t before = size;
    CHECK(!counter_step(city) && city->counter_retry == SIM_HZ);
    numbered_roundtrip(pending);
    CHECK(size == before+(version[3] >= 'R' ? 0 : 4) && city->festival.started == meals && city_pennant_count(city) == 1);
    FirstDay old;
    City *stale = NULL;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    // Only the live countdown changes. A different window cannot rewind it.
    for (int tick = 1; tick < SIM_HZ; ++tick) CHECK(!counter_step(city));
    CHECK(city->counter_retry == 1);
    numbered_roundtrip(pending);
    CHECK(!city_slot_update(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    unchanged(saved,size);
    city_houses_away(city,HOUSE_RENT,true);
    CHECK(city->counter_retry == 1 && city_served(city) == meals);
    numbered_roundtrip(pending);
    CHECK(counter_change(city,grill,KELP_FRIES,-1) && !city->counter_retry);
    numbered_roundtrip(version);
    CHECK(city->festival.started == meals && city_pennant_count(city) == 1);
}

static void open_through(Station s, int last)
{
    for (int n = city_locations(city,s,true)+1; n <= last; ++n) {
        CHECK(buy_shop_number(s,n));
        city_houses_away(city,branch_duration(s),false);
    }
}

// Undo each ninth purchase before trying the next chain. Even a town with
// fewer than 56 branches needs BBCY as soon as one chain has a ninth site.
static void first_ninth(void)
{
    const Station chains[] = {GRILL,SHAKE_BAR,OVEN,FRUIT,JUICER,FREEZER,FLORIST,PERFUMERY};
    int grill = counter_index(GRILL,8);
    uint8_t prior[LIMIT];
    for (int i = 0; i < 8; ++i) {
        Station s = chains[i];
        CHECK(city_allowance((CityProgress){75,700},s) == 8 && city_allowance((CityProgress){84,800},s) == 8);
        CHECK(city_allowance((CityProgress){85,799},s) == 8 && city_allowance(city_progress(city),s) == 9);
        open_through(s,8);
        if (s == GRILL) CHECK(counter_change(city,grill,BURGER,1));
        numbered_roundtrip("BBCW");
        size_t before = size;
        memcpy(prior,saved,before);
        CityId id = city_branch_buy(city,&town,s,9,(Cell){-8,28},0);
        CHECK(id && city_send_builder(city,id));
        numbered_roundtrip("BBCY");
        CHECK(size == before+100 && counter_count(city,grill,BURGER) == 1);
        CHECK(branch_sites_equal(day.branch_sites,(BranchSites){{0,UINT32_C(1)<<(24+i)}}));
        CHECK(day.builder == -(GRILL_BUILDER+56+i) && branch_builder_station(day.builder) == s);
        CHECK(city_locations(city,s,true) == 9 && city_locations(city,s,false) == 8);
        int index = counter_index(s,9);
        CHECK(!counter_location(city,index) && !city_branch_buy(city,&town,s,10,(Cell){-8,32},0));
        city_houses_away(city,branch_duration(s),false);
        numbered_roundtrip("BBCY");
        CHECK(!day.builder && !branch_sites_any(day.branch_sites) && city_locations(city,s,false) == 9);
        // Dave has not had his two tastings yet.
        if (index) CHECK(counter_location(city,index) == (s == SHAKE_BAR ? 0 : id));
        write_file(prior,before);
        CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
    }
    CHECK(city_branch_count(city) == 56 && counter_change(city,grill,BURGER,-1));
    numbered_roundtrip("BBCW");
}

// Two sites beyond the first 32 bits. The market opens while Patrick is
// still at the perfume shop, including when its signed target exceeds 127.
static void later_sites(int number, size_t count, uint64_t meals, const char *prior, const char *version)
{
    open_through(FRUIT,number-1);
    city->homes[0].wish.served += 99;
    city->homes[0].wish.offer += 99;
    uint8_t site[84], bad[LIMIT];
    size_t homes = perfume_gate(number,count,meals,prior,site);
    if (number == 9 && prior[3] == 'W') first_ninth();
    if (prior[3] >= 'T') {
        memcpy(bad,saved,size);
        bad[3] = version[3];
        reject(bad,size,true); // The goals alone do not justify the new version.
    }
    City *stale = NULL;
    FirstDay old;
    uint64_t revision;
    CHECK(city_slot_inspect(&old,path,&revision) == STORY_SAVED && revision);
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    size_t previous = size;
    CityId next = city->next_id, perfume = buy_shop_number(PERFUMERY,number);
    CHECK(perfume == next && perfume > UINT32_MAX && city_send_builder(city,perfume));
    int x = -8+3*((number-9)%3), y = number == 12 ? 30 : 28;
    if (number >= 9) CHECK(city_branch_move(city,&town,perfume,(Cell){x,y},1));
    // BBCS adds the retry word. BBCT, BBCZ and BBCd each add one layout word.
    size_t mask = (prior[3] < 'T' && version[3] >= 'T') || (prior[3] < 'Z' && version[3] >= 'Z') ||
                  (prior[3] < 'd' && version[3] >= 'd') ? 4 : 0;
    homes += mask;
    CHECK(numbered_roundtrip(version) == homes && size == previous+100+mask+(prior[3] < 'R' ? 4 : 0));
    CHECK(!city_slot_delete(path,revision) && !city_slot_update(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    unchanged(saved,size);
    size_t wishes = homes+count*84, record = wishes+count*(44+1)+100*(city_branch_count(city)-1);
    int target = branch_target(PERFUMERY,number);
    CHECK(get64(saved+record) == perfume && saved[record+12] == number && saved[record+40] == 2);
    CHECK(branch_building(&day,PERFUMERY) && day.builder == -target);
    CHECK(branch_sites_equal(day.branch_sites,branch_site_bit(PERFUMERY,number)));
    CHECK(branch_builder_station(day.builder) == PERFUMERY && branch_builder_number(day.builder) == number);
    if (number >= 9) {
        BranchSites expected = number == 9 ? (BranchSites){{0,UINT32_C(1)<<31}} :
                               (BranchSites){{0,0,number == 10 ? 0x80 : number == 11 ? 0x8000 : 0x800000}};
        CHECK(branch_sites_equal(day.branch_sites,expected));
        CHECK(get64(saved+record+16) == (((uint64_t)y<<32) | (uint32_t)x) && saved[record+24] == 1);
        CHECK(city_at(city,(Cell){x,y}) == perfume && city_locations(city,PERFUMERY,false) == number-1);
        memcpy(bad,saved,size);
        put32(bad+record+16,(uint32_t)-10); // West of the owned parcel.
        reject(bad,size,true);
        memcpy(bad,saved,size);
        bad[3] = number == 9 ? 'Z' : number == 10 ? 'b' : number == 11 ? 'd' : 'f';
        reject(bad,size,true);
    }
    const struct { size_t pos; uint32_t value; } faults[] = {
        {wishes+36,meals-1}, {record+12,number-1}, {record+12,number+1},
        {record+28,SECOND_PERFUME_BUILD+1}, {record+36,2}, {record+40,1}, {record+44,CAPSIZE}
    };
    for (size_t i = 0; i < sizeof faults/sizeof *faults; ++i) {
        memcpy(bad,saved,size);
        put32(bad+faults[i].pos,faults[i].value);
        reject(bad,size,true);
    }
    memcpy(bad,saved,size);
    memcpy(bad+wishes-84,site,sizeof site);
    memset(bad+wishes+(count-1)*44,0,44);
    reject(bad,size,true);
    memcpy(bad,saved,size);
    size_t delay = size-4-FESTIVAL_HEADER-4;
    put32(bad+delay,1);
    reject(bad,size,true); // No unclaimed food to retry.
    memcpy(bad,saved,size);
    memcpy(bad+delay,saved+delay+4,FESTIVAL_HEADER);
    if (number == 6) {
        // Drop the retry word to match the former BBCP or BBCQ layout.
        bad[3] = prior[3];
        reject(bad,size-4,true);
    } else {
        reject(bad,size-4,true); // Missing idle retry word.
        memcpy(bad,saved,size);
        reject(bad,size-FESTIVAL_HEADER,true);
        memcpy(bad,saved,size);
        bad[3] = number >= 11 ? version[3]-1 : number == 10 ? 'Z' : number == 9 ? 'X' : number == 8 ? prior[3] : 'T';
        reject(bad,size,true); // Identical layout, unsupported shop number.
        memcpy(bad,saved,size);
        put32(bad+LAYOUT+20,1); // No paid plots.
        reject(bad,size,true);
        memcpy(bad+LAYOUT+20,saved+LAYOUT+24,size-LAYOUT-24);
        reject(bad,size-4,true); // The high plot word is required even when zero.
        bad[3] = 'S';
        reject(bad,size-4,true);
    }

    CityId market = buy_shop_number(FRUIT,number);
    CHECK(market == perfume+1 && !city_work_slots(city,&day) && !city_send_builder(city,market));
    day.builder = target;
    numbered_roundtrip(version);
    CHECK(branch_building(&day,FRUIT) && branch_building(&day,PERFUMERY));
    if (number == 9) CHECK(branch_sites_equal(day.branch_sites,(BranchSites){{0,UINT32_C(0x88000000)}}));
    if (number == 10) CHECK(branch_sites_equal(day.branch_sites,(BranchSites){{0,0,0x88}}) && target == LOT_COUNT+72);
    if (number == 11) CHECK(branch_sites_equal(day.branch_sites,(BranchSites){{0,0,0x8800}}) && target == LOT_COUNT+80);
    if (number == 12) CHECK(branch_sites_equal(day.branch_sites,(BranchSites){{0,0,0x880000}}) && target == LOT_COUNT+88);
    CHECK(saved[record+40] == 3 && !saved[record+100+40]);
    memcpy(bad,saved,size);
    put32(bad+record+100+40,2); // Cannot reassign Patrick to the other site on load.
    reject(bad,size,true);
    city_houses_away(city,SECOND_FRUIT_BUILD,false);
    numbered_roundtrip(version);
    CHECK(!branch_building(&day,FRUIT) && !city_location(city,market)->construction);
    CHECK(day.builder == target && branch_building(&day,PERFUMERY));
    CHECK(city_location(city,perfume)->construction == 60*SIM_HZ);
    city_houses_away(city,30*SIM_HZ,false);
    numbered_roundtrip(version);
    CHECK(!day.builder && !branch_sites_any(day.branch_sites) && city_locations(city,PERFUMERY,false) == number);
}

static void clear_outer(Cell at)
{
    if (city_obstacle(city,at)) {
        CHECK(city_clear(city,at,0));
        day.outer_cleared = true;
    }
}

static void clear_parcel(int x, int y)
{
    CityQuote q;
    CHECK(city_quote(city,(Cell){x,y},&q) && city_purchase(city,q));
    for (int i = 0; i < CITY_CELLS; ++i)
        clear_outer((Cell){x*DAY_EDGE+i%DAY_EDGE,y*DAY_EDGE+i/DAY_EDGE});
}

static void plant_outer(Object o)
{
    clear_outer((Cell){o.x,o.y});
    CHECK(city_begin_build(city,&day,&town,o,0) && city_sync_story(city,&town));
}

// Keep every portion and the five claims while filling both supplier
// tiers. Move the signed origin from plot 72 to 84 without moving a job.
static const char *full_growers(int number, const char *version)
{
    day.kitchen.coins = 750000;
    day.wishes[KRABS].served = day.growth_orders = 150;
    Cell corner = pot_corner();
    CityQuote q;
    CHECK(city_quote(city,(Cell){-1,1},&q) && city_purchase(city,q));
    CHECK(city_quote(city,(Cell){-1,2},&q) && city_purchase(city,q));
    CHECK(city_plot_limit(city,&day) == 12*number && city_orchard_capacity(city,&day) == 24*number);
    int placed = day_slots(&day,POTS);
    CHECK(city_pot_limit(city,&day) == 6*number);
    CHECK(placed == (number == 7 ? 36 : number == 8 ? 37 : 43));
    for (int i = 68; i >= 0; --i)
        plant_outer((Object){GARDEN,-1-i%DAY_EDGE,-1-i/DAY_EDGE});
    for (int i = 0; i < 144; ++i)
        plant_outer((Object){APPLE_TREE+i%4,-1-i%DAY_EDGE,i/DAY_EDGE});
    CHECK(city_plot_price(city,&day) == 400 && day_start(&day,155,ONION));
    CHECK(day.seam_plots.words[1] == 16 && !day.seam_plots.words[0]);
    numbered_roundtrip(version);
    CHECK(day_slots(&day,FARM) == 72 && day.city_plots == 60 && city_at(city,corner) == 512+68);
    CHECK(day.seam_plots.words[1] == 16 && day.kitchen.jobs[155].food == ONION);
    CHECK(day_slots(&day,POTS) == placed && day.kitchen.jobs[161].food == CUP_CORAL);
    for (int i = 0; i < 4; ++i) CHECK(day_trees(&day,APPLE_TREE+i) == 36);
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    put32(bad+LAYOUT+20,16|32); // An extra bit would name a 73rd plot.
    reject(bad,size,true);
    size_t before = size;
    Cell other = {-9,-9};
    clear_outer(other);
    CHECK(day_move(&day,&town,town_at(&town,footprints,corner),other) && city_sync_story(city,&town));
    for (int i = 69; i < 80; ++i)
        plant_outer((Object){GARDEN,-1-i%DAY_EDGE,-1-i/DAY_EDGE});
    plant_outer((Object){GARDEN,corner.x,corner.y});
    CHECK(city_plot_price(city,&day) == (number == 7 ? 0 : 400) && day_start(&day,173,TOMATO));
    if (number == 7) version = "BBCV";
    numbered_roundtrip(version);
    CHECK(size == before+12*16 && city_at(city,corner) == 512+80 && city_at(city,other) == 512+68);
    CHECK(day.seam_plots.words[1] == (1u<<16) && day.kitchen.jobs[155].food == ONION);
    CHECK(day.kitchen.jobs[173].food == TOMATO && counter_held(city,-1) == 20*number);
    memcpy(bad,saved,size);
    bad[3] = version[3]-1;
    reject(bad,size,true);
    for (int i = 144; i < 168; ++i)
        plant_outer((Object){APPLE_TREE+i%4,-1-i%DAY_EDGE,i/DAY_EDGE});
    for (int i = 36; i < 42; ++i) {
        if (i >= placed) add_pot(i);
        CHECK(day_start(&day,job_slot(POTS,i),i%2 ? CUP_CORAL : SEA_FLOWER));
    }
    numbered_roundtrip(version);
    int pots = number >= 9 ? 43 : 42; // The BBCX fixture already had pot 43.
    CHECK(size == before+12*16+(24+pots-placed)*20 && day_slots(&day,FARM) == 84 && day.city_plots == 72);
    CHECK(day_trees(&day,-1) == 168 && day_slots(&day,POTS) == pots);
    CHECK(late_pots(day.pot_flips) == 0x2aaaaaaa && day.kitchen.jobs[179].food == CUP_CORAL);
    for (int i = 0; i < 4; ++i) CHECK(day_trees(&day,APPLE_TREE+i) == 42);
    memcpy(bad,saved,size);
    put32(bad+LAYOUT+20,3u<<16); // Plot 85 has not been bought.
    reject(bad,size,true);
    return version;
}

static void check_stocked(int number, const CityId address[5])
{
    // The originals and second locations predate the regular five-ID blocks.
    const int legacy[5][2] = {{1,2},{3,4},{7,8},{5,9},{6,10}};
    const CityId originals[] = {1,256+KELPSHAKE_LOT,256+BAKERY_LOT,256+JUICE_LOT,256+ICE_CREAM_LOT};
    CHECK(counter_held(city,-1) == 4*5*number && !day.kitchen.stock[KELP_SHAKE]);
    if (number == 7) CHECK(city_branch_count(city)+8 == 56 && counter_held(city,-1) == 140);
    if (number == 8) CHECK(city_branch_count(city)+8 == 64 && counter_held(city,-1) == 160);
    if (number == 9) CHECK(city_branch_count(city)+8 == 72 && counter_held(city,-1) == 180);
    if (number == 10) CHECK(city_branch_count(city)+8 == 80 && counter_held(city,-1) == 200);
    if (number == 11) CHECK(city_branch_count(city)+8 == 88 && counter_held(city,-1) == 220);
    if (number == 12) CHECK(city_branch_count(city)+8 == 96 && COUNTER_SHOPS == 60 && counter_held(city,-1) == 240);
    for (int i = 0; i < 5; ++i) {
        Station s = storefronts[i].station;
        for (int n = 1; n <= number; ++n) {
            int index = n <= 2 ? legacy[i][n-1] : 5*(n-1)+1+i;
            CHECK(counter_index(s,n) == index && counter_station(index) == s && counter_number(index) == n);
            const CityBranch *b = city_numbered(city,s,n);
            CHECK(n == 1 || b);
            CHECK(counter_location(city,index) == (n == 1 ? originals[i] : b->id));
            CHECK(counter_count(city,index,-1) == 4 && counter_count(city,index,storefronts[i].food) == 4);
        }
        int newest = 5*(number-1)+1+i;
        CHECK(counter_location(city,newest) == address[i] && city_numbered(city,s,number)->id == address[i]);
        CHECK(counter_claimed(city,newest,-1) == 1 && counter_assigned(city,city_home(city,i)->fish) == newest);
    }
}

// Plot 85 upgrades BBCW to BBCX. A town with a ninth shop stays on BBCY.
static void last_suppliers(int number, const CityId address[5], const char *version)
{
    int placed = day_slots(&day,POTS);
    CHECK(day.city_plots == 72 && placed == (number == 8 ? 42 : 43));
    size_t before = size;
    uint8_t bad[LIMIT];
    if (number == 8) {
        CHECK(!memcmp(saved,"BBCW",4));
        memcpy(bad,saved,size);
        bad[3] = 'X';
        reject(bad,size,true); // Eight shops alone still use BBCW.
    }
    City *stale = NULL;
    FirstDay old;
    uint64_t revision;
    CHECK(city_slot_inspect(&old,path,&revision) == STORY_SAVED && revision);
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));

    // Plot 85 adds just its own 16-byte record. Keep the old plot at (-1,-1) for now.
    plant_outer((Object){GARDEN,-1,26});
    CHECK(day_start(&day,180,LETTUCE));
    numbered_roundtrip(version);
    CHECK(size == before+16 && day.city_plots == 73 && day.seam_plots.words[1] == (1u<<16));
    CHECK(!city_slot_delete(path,revision) && !city_slot_update(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    unchanged(saved,size);
    check_stocked(number,address);
    memcpy(bad,saved,size);
    bad[3] = version[3]-1;
    reject(bad,size,true);

    for (int i = 1; i < 11; ++i) plant_outer((Object){GARDEN,-1-i%DAY_EDGE,26-i/DAY_EDGE});
    Cell corner = {-1,-1}, previous = {-3,25};
    clear_outer(previous);
    CHECK(day_move(&day,&town,town_at(&town,footprints,corner),previous) && city_sync_story(city,&town));
    plant_outer((Object){GARDEN,-1,-1});
    CHECK(city_plot_price(city,&day) == (number >= 9 ? 400 : 0) && day_slots(&day,FARM) == 96);
    for (int i = 181; i <= 191; ++i) CHECK(day_start(&day,i,ONION));
    for (int i = 168; i < 192; ++i)
        plant_outer((Object){APPLE_TREE+i%4,-1-i%DAY_EDGE,i/DAY_EDGE});
    for (int i = 42; i < 48; ++i) {
        if (i >= placed) add_pot(i);
        CHECK(day_start(&day,192+i-42,i%2 ? CUP_CORAL : SEA_FLOWER));
    }
    size_t homes = numbered_roundtrip(version);
    CHECK(size == before+12*16+(24+48-placed)*20 && day.city_plots == 84);
    CHECK(day.seam_plots.words[1] == (1u<<28) && !day.seam_plots.words[0] && city_at(city,corner) == 512+92);
    CHECK(city_at(city,previous) == 512+80 && day.kitchen.jobs[173].food == TOMATO);
    CHECK(day_trees(&day,-1) == 192 && day_slots(&day,POTS) == 48);
    for (int i = 0; i < 4; ++i) CHECK(day_trees(&day,APPLE_TREE+i) == 48);
    CHECK(late_pots(day.pot_flips) == UINT64_C(0xaaaaaaaaa) && day.kitchen.jobs[197].food == CUP_CORAL);
    check_stocked(number,address);

    size_t plots = LAYOUT+(number >= 12 ? 32 : number >= 10 ? 28 : 24)+16;
    size_t trees = plots+4+84*16, pots = trees+4+168*20;
    CHECK(saved[plots] == 84 && saved[trees] == 192 && saved[pots] == 42);
    // Last branch bought, first of the five new counters.
    size_t grill = homes+city_home_count(city)*(84+44+1)+(city_branch_count(city)-1)*100;
    size_t ice = size-4-FESTIVAL_HEADER-4-ADDRESS;
    CHECK(get64(saved+grill) == address[0] && get64(saved+ice) == address[4]);
    memcpy(bad,saved,size);
    bad[ice+8+12] ^= 1; // Last counter, stale offer.
    reject(bad,size,true);
    const struct { size_t pos; uint32_t value; } faults[] = {
        {grill+12,number+1}, {LAYOUT+20,3u<<28}, {plots,85}, {trees,193}, {pots,43},
        {plots+4+83*16+8,CUP_CORAL}, {trees+4+167*20+16,7},
        {pots+4+41*20+8,2}, {pots+4+41*20+12,ONION}, {pots+4+41*20+16,900*SIM_HZ+1}
    };
    for (size_t i = 0; i < sizeof faults/sizeof *faults; ++i) {
        memcpy(bad,saved,size);
        put32(bad+faults[i].pos,faults[i].value);
        reject(bad,size,true);
    }
    // Transfer the signed origin to pot 48. Its facing and job stay with its lot.
    Cell last = {-4,25};
    clear_outer(last);
    CHECK(day_move(&day,&town,town_at(&town,footprints,corner),last) && city_sync_story(city,&town));
    CHECK(day_move_facing(&day,&town,day_lot_index(&day,pot_lot(47)),corner,1) && city_sync_story(city,&town));
    numbered_roundtrip(version);
    CHECK(!day.seam_plots.words[1] && late_pots(day.pot_seams) == (UINT64_C(1)<<35));
    CHECK(city_at(city,last) == 512+92 && day.kitchen.jobs[191].food == ONION);
    CHECK(city_at(city,corner) == 256+FIRST_CITY_POT+41 && day_pot_at(&day,corner) == 47 && day_lot_facing(&day,pot_lot(47)));
    CHECK(day.kitchen.jobs[197].ticks == 900*SIM_HZ);
    check_stocked(number,address);
}

// Add pot 49 before the last plots and orchard. Keep pot 48 at (-1,-1)
// and all five assigned diners attached to their own counters during migration.
static void ninth_suppliers(int number, const CityId address[5])
{
    clear_parcel(-2,1);
    const char *version = number == 9 ? "BBCZ" : number == 10 ? "BBCa" : number == 11 ? "BBCc" : "BBCe";
    size_t word = number == 9 ? 4 : 0;
    numbered_roundtrip(number == 9 ? "BBCY" : version);
    size_t before = size;
    add_pot(48);
    numbered_roundtrip(version);
    CHECK(size == before+word+20 && late_pots(day.pot_seams) == (UINT64_C(1)<<35));
    check_stocked(number,address);
    uint8_t bad[LIMIT];
    memcpy(bad,saved,LAYOUT+24);
    memcpy(bad+LAYOUT+24,saved+LAYOUT+28,size-LAYOUT-28);
    bad[3] = 'Y';
    reject(bad,size-4,true);
    for (int i = 0; i < 36; ++i) {
        int kind = i < 12 ? GARDEN : APPLE_TREE+i%4;
        plant_outer((Object){kind,-10-i%9,9+i/9});
        if (i < 12) CHECK(day_start(&day,198+i,ONION));
    }
    for (int i = 48; i < 54; ++i) {
        if (i > 48) add_pot(i);
        CHECK(day_start(&day,210+i-48,i%2 ? CUP_CORAL : SEA_FLOWER));
    }
    numbered_roundtrip(version);
    CHECK(size == before+word+12*16+30*20 && day.city_plots == 96);
    CHECK(city_plot_price(city,&day) == (number == 9 ? 0 : 400));
    CHECK(day_slots(&day,FARM) == 108 && day_trees(&day,-1) == 216 && day_slots(&day,POTS) == 54);
    CHECK(late_pots(day.pot_flips) == UINT64_C(0x2aaaaaaaaaa) && day.kitchen.jobs[215].food == CUP_CORAL);
    CHECK(city_at(city,(Cell){-1,-1}) == 256+FIRST_CITY_POT+41 && day.kitchen.jobs[197].food == CUP_CORAL);
    check_stocked(number,address);
}

// The same parcel has four more rows. Add the first tree of the next
// tier with all portions stored, including the five active claims.
static void tenth_suppliers(int number, const CityId address[5])
{
    const char *version = number == 10 ? "BBCb" : number == 11 ? "BBCc" : "BBCe";
    numbered_roundtrip(number == 10 ? "BBCa" : version);
    size_t before = size;
    for (int i = 0; i < 36; ++i) {
        int kind = i < 24 ? APPLE_TREE+i%4 : GARDEN;
        plant_outer((Object){kind,-10-i%9,13+i/9});
        if (!i) {
            numbered_roundtrip(version);
            CHECK(size == before+20 && day_trees(&day,APPLE_TREE) == 55);
            uint8_t bad[LIMIT];
            memcpy(bad,saved,size);
            bad[3] = 'a';
            reject(bad,size,true);
            check_stocked(number,address);
        }
        if (i >= 24) CHECK(day_start(&day,216+i-24,ONION));
    }
    for (int i = 0; i < 6; ++i) {
        add_pot(54+i);
        CHECK(day_start(&day,228+i,i%2 ? CUP_CORAL : SEA_FLOWER));
    }
    numbered_roundtrip(version);
    CHECK(size == before+12*16+30*20 && day.city_plots == 108);
    CHECK(city_plot_price(city,&day) == (number == 10 ? 0 : 400));
    CHECK(day_slots(&day,FARM) == 120 && day_trees(&day,-1) == 240 && day_slots(&day,POTS) == 60);
    CHECK(late_pots(day.pot_flips) == UINT64_C(0xaaaaaaaaaaaa) && day.kitchen.jobs[233].food == CUP_CORAL);
    CHECK(city_at(city,(Cell){-1,-1}) == 256+FIRST_CITY_POT+41 && day.kitchen.jobs[197].food == CUP_CORAL);
    check_stocked(number,address);
}

// The twelfth shop has already reserved the fifth plot word. Fill the
// BBCd supplier slots with pot 48 at the seam and all five claims live.
static void eleventh_suppliers(const CityId address[5])
{
    clear_parcel(-2,2);
    numbered_roundtrip("BBCe");
    size_t before = size;
    for (int i = 0; i < 36; ++i) {
        plant_outer((Object){i < 12 ? GARDEN : APPLE_TREE+i%4,-10-i%9,18+i/9});
        if (i < 12) CHECK(day_start(&day,234+i,ONION));
    }
    for (int i = 0; i < 6; ++i) {
        add_pot(60+i);
        CHECK(day_start(&day,246+i,i%2 ? CUP_CORAL : SEA_FLOWER));
    }
    numbered_roundtrip("BBCe");
    CHECK(size == before+12*16+30*20 && day.city_plots == 120 && city_plot_price(city,&day) == 400);
    CHECK(day_slots(&day,FARM) == 132 && day_trees(&day,-1) == 264 && day_slots(&day,POTS) == 66);
    CHECK(late_pots(day.pot_flips) == UINT64_C(0x2aaaaaaaaaaaaa) && day.kitchen.jobs[251].food == CUP_CORAL);
    CHECK(city_at(city,(Cell){-1,-1}) == 256+FIRST_CITY_POT+41 && day.kitchen.jobs[197].food == CUP_CORAL);
    check_stocked(12,address);
}

// Pot 67 alone moves a town with twelve shops per chain from BBCe to BBCf.
// All sixty counters and the five claims keep their bytes behind its record.
static void twelfth_suppliers(const CityId address[5])
{
    day.kitchen.coins = 100000;
    size_t homes = numbered_roundtrip("BBCe"), before = size;
    uint8_t prior[LIMIT], bad[LIMIT];
    memcpy(prior,saved,size);
    memcpy(bad,saved,size);
    bad[3] = 'f';
    reject(bad,size,true); // Full counters and BBCd growers do not need it.
    City *stale = NULL;
    FirstDay old;
    uint64_t revision;
    CHECK(city_slot_inspect(&old,path,&revision) == STORY_SAVED && revision);
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&old));
    plant_outer((Object){FLOWER_POT,-10,26});
    CHECK(numbered_roundtrip("BBCf") == homes+20 && size == before+20 && day_slots(&day,POTS) == 67);
    CHECK(!memcmp(saved+homes+20,prior+homes,before-homes-4));
    CHECK(!city_slot_delete(path,revision) && !city_slot_update(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    unchanged(saved,size);
    check_stocked(12,address);
    for (int version = 'd'; version <= 'g'; ++version) {
        if (version == 'f') continue;
        memcpy(bad,saved,size);
        bad[3] = (uint8_t)version;
        reject(bad,size,true);
    }
    for (int i = 0; i < 36; ++i) {
        plant_outer((Object){i < 12 ? GARDEN : APPLE_TREE+i%4,-10-i%9,22+i/9});
        if (i < 12) CHECK(day_start(&day,252+i,ONION));
    }
    for (int i = 0; i < 6; ++i) {
        if (i) add_pot(66+i);
        CHECK(day_start(&day,264+i,i%2 ? CUP_CORAL : SEA_FLOWER));
    }
    numbered_roundtrip("BBCf");
    CHECK(size == before+12*16+30*20 && day.city_plots == 132 && !city_plot_price(city,&day));
    CHECK(day_slots(&day,FARM) == 144 && day_trees(&day,-1) == 288 && day_slots(&day,POTS) == 72);
    CHECK(late_pots(day.pot_flips) == UINT64_C(0xaaaaaaaaaaaaaaa) && day.kitchen.jobs[269].food == CUP_CORAL);
    CHECK(city_at(city,(Cell){-1,-1}) == 256+FIRST_CITY_POT+41 && day.kitchen.jobs[197].food == CUP_CORAL);
    check_stocked(12,address);
}

// Keep every counter full while the last two shops in each chain work on
// the same recipe. Only the newest address has a boost.
static void paired_jobs(int number, const CityId address[5], const char *version)
{
    const int menu[] = {PATTY,KELP_SHAKE,BUN,APPLE,APPLE_JUICE,SEA_SALT,BOUQUET,CAPSIZE};
    if (number >= 9) {
        CityId flowers = city_numbered(city,FLORIST,number)->id;
        day.jelly = 6*(GIFT_SLOT_PRICE+FREEZER_SLOT_PRICE);
        for (int i = 1; i < 7; ++i) {
            CHECK(branch_add_gift_slot(city,flowers,FLORIST,i));
            CHECK(branch_add_freezer(city,address[4],i));
        }
        CHECK(!day.jelly && city_numbered(city,FLORIST,number-1)->slots == 1 &&
              city_numbered(city,FREEZER,number-1)->slots == 1);
    }
    day.kitchen.stock[APPLE] = 8;
    day.kitchen.stock[SEA_FLOWER] = 12;
    day.kitchen.stock[CUP_CORAL] = 2;
    day.jelly = 7*boost_price(5);
    for (int i = 0; i < 8; ++i) {
        Station s = recipes[menu[i]].station;
        const CityBranch *a = city_numbered(city,s,number-1), *b = city_numbered(city,s,number);
        CHECK(a && b && branch_start(city,a->id,0,menu[i]));
        if (s == PERFUMERY) continue; // Already running in its seventh slot.
        CHECK(branch_start(city,b->id,b->slots-1,menu[i]) && branch_boost(city,b->id,5));
    }
    CHECK(!day.jelly && !city_branches_step(city,1,true));
    numbered_roundtrip(version);
    check_stocked(number,address);
    if (number >= 9) day.jelly = 8*upgrade_price(1);
    for (int i = 0; i < 8; ++i) {
        Station s = recipes[menu[i]].station;
        const CityBranch *a = city_numbered(city,s,number-1), *b = city_numbered(city,s,number);
        int ticks = day_recipe_ticks(&day,menu[i]);
        CHECK(a && b && !a->boost && b->boost == 300*SIM_HZ-1);
        CHECK(a->jobs[0].ticks == ticks-20 && b->jobs[b->slots-1].ticks == ticks-40);
        if (number >= 9) {
            CHECK(city_upgrade(city,&day,s) && day.upgrades[s] == 1);
            CHECK(a->jobs[0].ticks == (ticks-20)*9/10 && b->jobs[b->slots-1].ticks == (ticks-40)*9/10);
        }
    }
    if (number >= 9) {
        int limit = 5+5*(number+6);
        CHECK(!day.jelly && city_slots(city,&day,FREEZER) == number+6 && city_stock_limit(city,&day,SEA_SALT) == limit);
        // All held scoops still take space. Both finished batches must wait.
        CHECK(counter_held(city,SEA_SALT) == 4*number);
        day.kitchen.stock[SEA_SALT] = limit-4*number;
        numbered_roundtrip(version);
        uint8_t bad[LIMIT];
        memcpy(bad,saved,size);
        ++day.kitchen.stock[SEA_SALT];
        CHECK(day_encode(&day,bad+HEADER) == BBED_SIZE && !city_slot_save(city,path));
        --day.kitchen.stock[SEA_SALT];
        unchanged(saved,size);
        reject(bad,size,true);
    }
    CHECK(city_branches_step(city,1800*SIM_HZ,false));
    numbered_roundtrip(version);
    if (number >= 9) {
        CHECK(!city_batch_fits(city,&day,SEA_SALT) && !branch_collect(city,address[4],6));
        CHECK(!branch_collect(city,city_numbered(city,FREEZER,number-1)->id,0) && day_sell(&day,SEA_SALT,2));
    }
    for (int i = 0; i < 8; ++i) {
        int food = menu[i], before = day.kitchen.stock[food];
        for (int n = number; n >= number-1; --n) {
            const CityBranch *b = city_numbered(city,recipes[food].station,n);
            CHECK(b && !b->boost);
            int slot = n == number ? b->slots-1 : 0;
            CHECK(branch_collect(city,b->id,slot) && !branch_collect(city,b->id,slot));
        }
        CHECK(day.kitchen.stock[food] == before+2*recipes[food].yield);
    }
    CHECK(counter_held(city,-1) == 20*number && city_served(city) == (uint64_t)(100*(number-1)));
}

static void numbered_counters(int pots, int number, const char *version)
{
    const int counters = 5*number, first = counters-4;
    const uint64_t served = 100*(number-1);
    for (int s = 0; s < STATION_COUNT; ++s)
        if (branch_price(s)) open_through(s,counter_index(s,number) ? number-1 : number);
    // Buy in reverse counter order, regardless of which street the counter is on.
    CityId address[5];
    for (int i = 4; i >= 0; --i) {
        Station s = storefronts[i].station;
        CHECK(counter_index(s,number) == first+i);
        Cell at = number >= 9 && s == FREEZER ? (Cell){-7,32} : (Cell){storefronts[i].x,20};
        address[i] = city_branch_buy(city,&town,s,number,at,0);
        CHECK(address[i] > UINT32_MAX);
        CHECK(!counter_location(city,first+i));
        city_houses_away(city,branch_duration(s),false);
    }
    CHECK(city_branch_count(city) == (size_t)(8*(number-1)));
    for (int s = 0; s < STATION_COUNT; ++s)
        if (branch_price(s)) CHECK(!branch_building(&day,s) && city_locations(city,s,false) == number);
    day.kitchen.stock[KELP_SHAKE] = day.shakes_made = number*COUNTER_SIZE+2;
    day.kelp_harvests += day.shakes_made;
    int tasting_ticks = dave_tastes();
    CityId perfume = city_numbered(city,PERFUMERY,number)->id;
    for (int i = 1; i < GIFT_SLOTS; ++i) CHECK(branch_add_gift_slot(city,perfume,PERFUMERY,i));
    day.kitchen.stock[SEA_FLOWER] = day.kitchen.stock[CUP_CORAL] = 2;
    CHECK(branch_start(city,perfume,6,CAPSIZE) && branch_boost(city,perfume,5));
    // Older wishes get priority. Start fresh offers for all other diners.
    for (size_t i = 5; i < city_home_count(city); ++i) {
        ++city->homes[i].wish.offer;
        city->homes[i].wish.age = 0;
    }
    for (int i = 0; i < 5; ++i) {
        int food = storefronts[i].food;
        // Leave ten spare portions for named wishes and hand deliveries.
        if (food != KELP_SHAKE) day.kitchen.stock[food] = number*COUNTER_SIZE+10;
        CHECK(counter_change(city,first+i,food,1));
        CityHome *h = city->homes+i;
        h->wish.food = food;
        h->wish.age = WISH_TICKS/2;
        h->wish.offer += UINT64_C(0x200000000);
        h->cell = h->next = number >= 9 && food == SEA_SALT ? (Cell){-2,32} : (Cell){13+i,19};
        h->elapsed = h->rest = 0;
    }
    CHECK(counter_step(city));
    for (int i = 0; i < 5; ++i)
        for (int n = 1; n <= number; ++n) {
            int index = counter_index(storefronts[i].station,n);
            CHECK(counter_change(city,index,storefronts[i].food,n == number ? 3 : 4));
        }
    check_stocked(number,address);
    numbered_roundtrip(version);
    check_stocked(number,address);
    CHECK(city_location(city,perfume)->jobs[6].food == CAPSIZE && city_location(city,perfume)->boost);
    uint8_t bad[LIMIT];
    size_t last = size-4-FESTIVAL_HEADER-ADDRESS-(version[3] >= 'R' ? 4 : 0);
    memcpy(bad,saved,size);
    memcpy(bad+last,saved+last-ADDRESS,ADDRESS);
    reject(bad,size,true);
    memcpy(bad+last-ADDRESS,saved+last,ADDRESS);
    reject(bad,size,true); // Complete, distinct records in the wrong counter order.
    memcpy(bad,saved,size);
    bad[last+8+12] ^= 1;
    reject(bad,size,true); // Stale offer on the last counter.
    memcpy(bad,saved,size);
    put32(bad+last+8,APPLE_JUICE);
    reject(bad,size,true);
    if (number >= 9) {
        memcpy(bad,saved,size);
        put32(bad+last-(counters-1)*ADDRESS-4,counters+1);
        reject(bad,size,true);
        memcpy(bad,saved,size);
        put32(bad+last,counters+1);
        reject(bad,size,true);
    }

    if (pots > 1 && number >= 6) {
        // Pot 31 inserts the high plot word. Later towns start with the
        // first pot of the preceding supplier tier: 31, 37 or 43.
        size_t before = size;
        int placed = day_slots(&day,POTS);
        CHECK(placed == (number == 6 ? 30 : number == 7 ? 31 : number == 8 ? 37 : 43));
        if (number == 6) version = "BBCT";
        for (int i = 30; i < 36; ++i) {
            if (i >= placed) add_pot(i);
            CHECK(day_start(&day,job_slot(POTS,i),i%2 ? CUP_CORAL : SEA_FLOWER));
            numbered_roundtrip(version);
            int added = i >= placed ? i+1-placed : 0;
            CHECK(size == before+(number == 6 ? 4 : 0)+20*added && counter_held(city,-1) == 4*counters);
        }
        CHECK(late_pots(day.pot_flips) == (number >= 9 ? 0x2aaaaaaa : 0xaaaaaa) && day.kitchen.jobs[161].food == CUP_CORAL);
        // Strip the extra word to present precisely the old layout. BBCS
        // still cannot carry 30 paid pots, even with six shops in every chain.
        memcpy(bad,saved,LAYOUT+20);
        memcpy(bad+LAYOUT+20,saved+LAYOUT+24,size-LAYOUT-24);
        bad[3] = 'S';
        reject(bad,size-4,true);
        if (number >= 7) version = full_growers(number,version);
        if (pots >= 48) {
            if (number == 8) version = "BBCX";
            last_suppliers(number,address,version);
            if (pots >= 54) {
                ninth_suppliers(number,address);
                if (number == 9) version = "BBCZ";
            }
            if (pots >= 60) {
                tenth_suppliers(number,address);
                if (number == 10) version = "BBCb";
            }
            if (pots >= 66) eleventh_suppliers(address);
            if (pots == 72) {
                twelfth_suppliers(address);
                version = "BBCf";
            }
        }
        check_stocked(number,address);
    }
    if (number >= 8) paired_jobs(number,address,version);

    Festival offer;
    CHECK(festival_preview(city,&offer) && festival_accept(city,&offer));
    day.kitchen.stock[TOAST] = 20;
    for (int i = 5; i < 12; ++i) {
        CityHome *h = city->homes+i;
        h->wish.food = h->favorite;
        CHECK(city_deliver(city,h->fish,h->wish.offer,h->wish.food,NULL));
    }
    numbered_roundtrip(version);
    CHECK(city->festival.count == 7 && counter_held(city,-1) == 4*counters);
    // Leave only the five assigned servings. They finish the festival after reload.
    for (int i = 0; i < 5; ++i)
        for (int n = 1; n <= number; ++n) {
            int index = counter_index(storefronts[i].station,n);
            CHECK(counter_change(city,index,storefronts[i].food,n == number ? -3 : -4));
        }
    // Only the last counter has a spare scoop. Preserve its retry and the
    // festival log together. All versions since BBCR share this trailer.
    CHECK(counter_change(city,counters,SEA_SALT,1));
    CHECK(!counter_step(city) && !counter_step(city) && city->counter_retry == SIM_HZ-1);
    numbered_roundtrip(number == 5 ? "BBCR" : version);
    CHECK(city->festival.count == 7 && counter_claimed(city,counters,-1) == 1);
    if (number >= 9) {
        memcpy(bad,saved,size);
        put32(bad+size-4-7*20-FESTIVAL_HEADER-4,SIM_HZ+1);
        reject(bad,size,true);
    }
    memcpy(bad,saved,size);
    bad[3] = number == 5 ? 'S' : number == 6 ? 'R' : version[3]-1;
    reject(bad,size,true);
    CHECK(counter_change(city,counters,SEA_SALT,-1) && !city->counter_retry);
    city_street_step(city,1,false);
    size_t homes = numbered_roundtrip(version);
    CHECK(counter_held(city,-1) == 5 && city_served(city) == served+7);
    if (number >= 9) {
        const CityHome *h = city_home(city,4);
        CHECK(h->cell.x == -2 && h->next.x == -3 && h->cell.y == 32 && h->next.y == 32 && h->elapsed == 1);
        CHECK(counter_assigned(city,h->fish) == counters && counter_location(city,counters) == address[4]);
        memcpy(bad,saved,size);
        put32(bad+homes+4*84+64,(uint32_t)-10); // Invalid next step on the way to the last counter.
        reject(bad,size,true);
    }
    city_street_step(city,60*SIM_HZ,false);
    numbered_roundtrip(version);
    CHECK(!counter_held(city,-1) && city_served(city) == served+12);
    CHECK(festival_progress(festival_active(city)).complete);
    CityId prize = festival_claim(city);
    CHECK(prize && !festival_claim(city));
    numbered_roundtrip(version);
    CHECK(!festival_active(city) && city_pennant_count(city) == 1 && city_pennant(city,0)->id == prize);
    memcpy(bad,saved,size);
    bad[3] = 'O';
    reject(bad,size,true);
    CHECK(festival_preview(city,&offer) && festival_accept(city,&offer));
    numbered_roundtrip(version);
    CHECK(city->festival.started == served+12 && city_pennant(city,0)->id == prize);
    CHECK(day_slots(&day,POTS) == pots && city_stock_limit(city,&day,CUP_CORAL) == 30+10*pots);
    if (pots > 1) {
        // Only the wait for Dave's tastings has advanced Story production.
        int left = day_recipe_ticks(&day,CUP_CORAL)-tasting_ticks;
        CHECK(left > 1 && day.kitchen.jobs[143].food == CUP_CORAL && day.kitchen.jobs[143].ticks == left);
        day_production_step(&day,left-1,false);
        CHECK(!city_original_collect(city,&day,143));
        numbered_roundtrip(version);
        day_production_step(&day,1,false);
        CHECK(city_original_collect(city,&day,143));
        numbered_roundtrip(version);
        CHECK(!city_original_collect(city,&day,143));
        if (number >= 6) {
            CHECK(day.kitchen.jobs[161].ticks == tasting_ticks);
            day_production_step(&day,tasting_ticks,false);
            CHECK(city_original_collect(city,&day,161));
            numbered_roundtrip(version);
            CHECK(!city_original_collect(city,&day,161));
        }
        if (number >= 7) {
            CHECK(city_original_collect(city,&day,173) && city_original_collect(city,&day,179));
            numbered_roundtrip(version);
            CHECK(!city_original_collect(city,&day,173) && !city_original_collect(city,&day,179));
        }
        if (pots >= 48) {
            int xp = day.kitchen.xp;
            int tiers = (pots-42)/6, end = 180+18*tiers;
            for (int i = 180; i < end; ++i) CHECK(city_original_collect(city,&day,i));
            numbered_roundtrip(version);
            CHECK(day.kitchen.xp == xp+tiers*(12+3*(1+3)));
            CHECK(late_pots(day.pot_seams) == (UINT64_C(1)<<35));
            for (int i = 180; i < end; ++i) CHECK(!city_original_collect(city,&day,i));
        }
    }
    festival_retry(version,number,served+12);
}

int main(void)
{
    retry_at_expiry(false);
    retry_at_expiry(true);
    setup(GRILL);
    inventory();
    trips();
    garden_and_tasting();
    stale_sessions();
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
    shake_first();
    shake_claim();
    mixed_stock();
    bakery_pickup();
    cold_shops();
    gift_shops();
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
    shop_sites(OVEN);
    shop_sites(FRUIT);
    orchard_capacity();
    city_pots();
    later_pots();
    third_shops();
    fourth_sites();
    fourth_counters();
    four_grills();
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
    // Keep each earlier encoding. Exercise the new addresses both with and without paid suppliers.
    const struct { int number, pots; } cases[] = {
        {5,1}, {6,1}, {7,1}, {8,1}, {9,1}, {10,1}, {11,1}, {12,1},
        {5,30}, {6,36}, {7,42}, {8,42}, {8,48}, {9,48}, {9,54}, {10,54}, {10,60}, {11,60}, {12,66}, {12,72}
    };
    for (size_t i = 0; i < sizeof cases/sizeof *cases; ++i) {
        int number = cases[i].number;
        bool growers = cases[i].pots > 1;
        fifth_sites(growers);
        const char *version = growers ? "BBCQ" : "BBCP";
        if (number >= 6) {
            later_sites(6,55,500,version,"BBCS");
            version = "BBCS";
        }
        if (number >= 7) {
            if (growers) add_pot(30);
            later_sites(7,65,600,growers ? "BBCT" : version,"BBCU");
            version = "BBCU";
        }
        if (number >= 8) {
            if (growers) for (int j = 31; j < 37; ++j) add_pot(j);
            later_sites(8,75,700,growers ? "BBCV" : version,"BBCW");
            version = "BBCW";
            // Fit older shops to the south, leaving the counter street free.
            if (number >= 9) day.kitchen.coins = 550000;
            for (int column = 0; column < (number == 8 ? 3 : 4); ++column) clear_parcel(column,4);
        }
        if (number >= 9) {
            clear_parcel(-1,3);
            if (growers) for (int j = 37; j < 43; ++j) add_pot(j);
            later_sites(9,85,800,growers ? "BBCX" : version,"BBCY");
            version = "BBCY";
            CHECK(city_plot_limit(city,&day) == day_plot_limit(&day)+96 &&
                  city_orchard_capacity(city,&day) == 216 && city_pot_limit(city,&day) == 54);
        }
        if (number >= 10) {
            for (int column = 0; column < 4; ++column) clear_parcel(column,5);
            later_sites(10,95,900,version,"BBCa");
            version = "BBCa";
            CHECK(city_plot_limit(city,&day) == day_plot_limit(&day)+108 &&
                  city_orchard_capacity(city,&day) == 240 && city_pot_limit(city,&day) == 60);
        }
        if (number >= 11) {
            day.kitchen.coins = 550000;
            for (int column = 0; column < 4; ++column) clear_parcel(column,6);
            later_sites(11,105,1000,version,"BBCc");
            version = "BBCc";
            CHECK(city_plot_limit(city,&day) == day_plot_limit(&day)+120 &&
                  city_orchard_capacity(city,&day) == 264 && city_pot_limit(city,&day) == 66);
        }
        if (number == 12) {
            day.kitchen.coins = 750000;
            for (int column = 0; column < 4; ++column) clear_parcel(column,7);
            later_sites(12,115,1100,version,"BBCe");
            version = "BBCe";
            CHECK(city_plot_limit(city,&day) == day_plot_limit(&day)+132 &&
                  city_orchard_capacity(city,&day) == 288 && city_pot_limit(city,&day) == 72);
        }
        numbered_counters(cases[i].pots,number,version);
        city_free(city);
        city = NULL;
        CHECK(!remove(path));
    }
    return 0;
}
