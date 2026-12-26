/* HEX-585 / HEX-588: a festival is optional, but each prize is permanent. */
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/level.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { HEADER = 36, MEAL = 20, PENNANT = 24, LIMIT = DAY_SAVE_BYTES+8192 };
static const char path[] = "festival-save-test.town1";
static FirstDay day;
static Town town;
static City *city;
static uint8_t saved[LIMIT];
static size_t size, festival;
static uint64_t revision;

static void hand(size_t index)
{
    const CityHome *h = city_home(city,index);
    CHECK(civilian_hungry(h));
    int food = h->wish.food;
    if (!day.kitchen.stock[food]) ++day.kitchen.stock[food];
    CHECK(city_deliver(city,h->fish,h->wish.offer,food,NULL));
}

static CityId add_house(void)
{
    for (int y = 28; y >= 0; --y)
        for (int x = 33; x >= 23; --x) {
            CityId id = city_house_buy(city,&town,(Cell){x,y},0);
            if (!id) continue;
            city_houses_away(city,HOUSE_BUILD,false);
            return id;
        }
    return 0;
}

static void setup(void)
{
    day_init(&day);
    day.sectors = 0xffff;
    day.kitchen.xp = passport_xp(PASSPORT_LAST);
    day.kitchen.coins = 200000;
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
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(&day,&town,sites[i]));
    day.larry_met = 1;
    CHECK(day_build(&day,&town,(Object){GYM,0,25}));
    CHECK(day_welcome_gene(&day) && day_welcome_neptune(&day) && passport_claim(&day,PASSPORT_LAST,NULL));
    day.kitchen.stock[TOAST] = 1;
    day.wishes[KRABS].food = TOAST;
    CHECK(day_deliver(&day,KRABS,0,NULL) && day_recipe(&day,KELP_FRIES));
    CHECK(day_save_slot(&day,path,true) && city_slot_load(&city,path,15) && city_attach(city,&day));

    // Both halves of the permanent IDs and the per-diner serials matter.
    city->next_id = UINT64_C(0x100001234);
    for (int i = 0; i < 10; ++i) {
        CHECK(city_house_buy(city,&town,(Cell){3+3*i,33},0));
        city_houses_away(city,HOUSE_BUILD,false);
    }
    for (int i = 10; i < 15; ++i) CHECK(add_house());
    city_street_step(city,HOUSE_DOOR,false);
    for (size_t i = 0; i < city_home_count(city); ++i)
        city->homes[i].wish.offer += UINT64_C(0x200000000);
    for (int i = 0; i < 100; ++i) {
        hand(0);
        city_wishes_step(city,city_home(city,0)->wish.wait,false);
    }
    CHECK(city_occupied_homes(city) == 15 && city_served(city) == 100);
    day.kitchen.stock[SALAD] = day.kitchen.stock[BURGER] = day.kitchen.stock[TOAST] = 20;
}

static uint32_t get32(const uint8_t *p)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= (uint32_t)p[i] << (8*i);
    return v;
}

static uint64_t get64(const uint8_t *p)
{
    return get32(p) | ((uint64_t)get32(p+4) << 32);
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static size_t read_file(uint8_t *data)
{
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t n = fread(data,1,LIMIT,f);
    CHECK(feof(f) && !ferror(f) && !fclose(f));
    return n;
}

static void write_file(const uint8_t *data, size_t n)
{
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,n,f) == n && !fclose(f));
}

static void unchanged(const uint8_t *data, size_t n)
{
    uint8_t disk[LIMIT];
    CHECK(read_file(disk) == n && !memcmp(data,disk,n));
}

static void check_tail(void)
{
    // This fixture has no paid garden, orchard, pots or clearing jobs.
    uint8_t image[DAY_SAVE_BYTES];
    festival = 44+day_encode(&day,image)+20+16+12+4+89*day.outer_parcels+
               (84+44+1+12)*city_home_count(city)+100*city_branch_count(city)+4;
    for (int i = 1; i <= COUNTER_SHOPS; ++i)
        if (counter_count(city,i,-1)) festival += 8+4*20;
    const Festival *f = &city->festival;
    CHECK(size == festival+HEADER+MEAL*f->count+PENNANT*city_pennant_count(city)+4);
    const uint8_t *p = saved+festival;
    CHECK(get64(p) == f->started && get64(p+8) == f->eligible);
    CHECK(get32(p+16) == (uint32_t)f->featured && get32(p+20) == (uint32_t)f->dish_goal);
    CHECK(get32(p+24) == (uint32_t)f->count);
    CHECK(get64(p+28) == city_pennant_count(city));
    if (!f->started) for (int i = 0; i < 28; ++i) CHECK(!p[i]);
    p += HEADER;
    for (int i = 0; i < f->count; ++i, p += MEAL) {
        CHECK(get64(p) == f->log[i].fish && get64(p+8) == f->log[i].offer);
        CHECK(get32(p+16) == (uint32_t)f->log[i].food);
    }
    for (size_t i = 0; i < city_pennant_count(city); ++i, p += PENNANT) {
        const CityPennant *item = city_pennant(city,i);
        CHECK(get64(p) == item->id && get32(p+16) == (uint32_t)item->facing && get32(p+20) == item->placed);
        CHECK(get32(p+8) == (uint32_t)item->at.x && get32(p+12) == (uint32_t)item->at.y);
    }
}

static void roundtrip(const char *magic)
{
    uint64_t served = city_served(city), next = city->next_id;
    int coins = day.kitchen.coins, xp = day.kitchen.xp, jelly = day.jelly;
    CHECK(city_slot_update(city,path));
    size = read_file(saved);
    CHECK(size >= 4 && !memcmp(saved,magic,4));
    if (magic[3] == 'O') check_tail();
    FirstDay summary;
    CHECK(city_slot_inspect(&summary,path,&revision) == STORY_SAVED && revision);
    CHECK(summary.kitchen.coins == coins && summary.kitchen.xp == xp && summary.jelly == jelly);
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
    CHECK(city->next_id == next && city_served(city) == served);
    CHECK(festival_valid(city) && city_pennants_valid(city,&town));
    CHECK(city_slot_update(city,path));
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
    uint64_t token = revision;
    CHECK(city_slot_inspect(&summary,path,&token) == STORY_UNREADABLE && !token);
    CHECK(!strcmp(summary.name,"keep") && !city_slot_load(&city,path,0));
    CHECK(city == before && city_story(city) == &day && festival_valid(city));
    CHECK(!city_slot_save(city,path) && !city_slot_update(city,path) && !city_slot_delete(path,revision));
    unchanged(bad,n);
    write_file(saved,size);
}

static void fault(size_t offset, uint32_t value)
{
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    put32(bad+offset,value);
    reject(bad,size,true);
}

static void accept(void)
{
    Festival offer;
    CHECK(festival_preview(city,&offer) && festival_accept(city,&offer));
    CHECK(festival_active(city)->started == city_served(city) && !festival_active(city)->count);
    CHECK(festival_active(city)->eligible & (UINT64_C(1)<<KELP_FRIES));
}

static void cancel_first(void)
{
    Festival offer;
    CHECK(festival_preview(city,&offer) && !festival_active(city));
    roundtrip("BBC6");
    accept();
    roundtrip("BBCO");
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    memset(bad+festival,0,HEADER);
    reject(bad,size,true); // An idle town without prizes still belongs in BBC6.
    hand(0);
    roundtrip("BBCO");
    CHECK(festival_cancel(city) && !festival_claim(city));
    roundtrip("BBC6");
    CHECK(!festival_active(city) && !city_pennant_count(city) && city_served(city) == 101);
    city_wishes_step(city,city_home(city,0)->wish.wait,false);
}

static void bad_round(void)
{
    size_t log = festival+HEADER;
    CHECK(get64(saved+log) > UINT32_MAX && get64(saved+log+8) > UINT32_MAX);
    fault(festival,0);
    fault(festival,99);
    fault(festival,102); // Only ten successes would fit since acceptance.
    fault(festival+12,UINT32_MAX);
    fault(festival+16,FOOD_COUNT);
    fault(festival+20,0);
    fault(festival+24,FESTIVAL_LOG+1);
    fault(festival+32,UINT32_MAX);
    fault(log,(uint32_t)city_home(city,0)->id);
    fault(log+4,0);
    fault(log+16,BOUQUET);
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    memset(bad+log+8,0,8);
    reject(bad,size,true);
    memcpy(bad,saved,size);
    memcpy(bad+log+MEAL,bad+log,MEAL);
    reject(bad,size,true);
    memcpy(bad,saved,size);
    bad[3] = 'P';
    reject(bad,size,true);
    memcpy(bad,saved,size);
    reject(bad,size-5,false);
    bad[size] = 0;
    reject(bad,size+1,false);
    bad[size-1] ^= 1;
    reject(bad,size,false);
    int used = city->festival.count;
    city->festival.count = FESTIVAL_LOG+1;
    CHECK(!city_slot_update(city,path));
    city->festival.count = used;
    unchanged(saved,size);
}

static CityId finish_at_counter(void)
{
    CityId grill = city_branch_buy(city,&town,GRILL,2,(Cell){9,28},1);
    CHECK(grill && city_branches_step(city,SECOND_GRILL_BUILD,false) && city_branch_welcome(city,grill));
    roundtrip("BBC7");
    accept();
    for (size_t i = 4; i < 15; ++i) hand(i);
    FestivalProgress progress = festival_progress(festival_active(city));
    CHECK(progress.meals == 11 && progress.diners >= 6 && progress.dishes >= 3 && !progress.complete);
    CHECK(!festival_claim(city));
    int food = city_home(city,0)->wish.food;
    int counter = food == TOAST ? COUNTER_BAKERY : COUNTER_GRILL_2;
    CHECK(counter_change(city,counter,food,1));
    city_street_step(city,1,false);
    CHECK(counter_claimed(city,counter,food) == 1);
    CounterPortion last = city->counters[counter-1][0];
    roundtrip("BBCO");
    CHECK(city_served(city) == 112 && festival_active(city)->count == 11);
    CHECK(counter_assigned(city,last.fish) == counter);
    bad_round();
    for (int i = 0; i < WISH_TICKS && counter_held(city,food); ++i) city_street_step(city,1,false);
    CHECK(city_served(city) == 113 && !counter_held(city,-1));
    CHECK(!city_deliver(city,last.fish,last.offer,food,NULL));
    roundtrip("BBCO");
    const Festival *f = festival_active(city);
    CHECK(f && f->count == 12 && festival_progress(f).complete);
    CHECK(f->log[11].fish == last.fish && f->log[11].offer == last.offer && f->log[11].food == food);
    Festival ready = *f;
    city->festival = (Festival){0};
    CHECK(!city_slot_update(city,path) && city_slot_conflict(city));
    city->festival = ready;
    unchanged(saved,size);
    FirstDay other;
    City *stale = NULL;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&other));
    CityId prize = festival_claim(city);
    CHECK(prize == grill+1 && !festival_claim(city));
    roundtrip("BBCO");
    CHECK(!city_slot_update(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    CHECK(!festival_active(city) && !festival_claim(city) && city_pennant_count(city) == 1);
    CHECK(!city_pennant_by_id(city,prize)->placed);

    // Even with a current revision and a consistent cursor, dropping an
    // earned item cannot turn this town back into an ordinary BBC7.
    city->pennant_count = 0;
    --city->next_id;
    CHECK(!city_slot_update(city,path) && city_slot_conflict(city));
    city->pennant_count = 1;
    ++city->next_id;
    ++city->pennants[0].id;
    ++city->next_id;
    CHECK(!city_slot_update(city,path) && city_slot_conflict(city));
    city->pennants[0].id = prize;
    --city->next_id;
    unchanged(saved,size);
    return prize;
}

static void display_and_store(CityId prize)
{
    fault(festival+16,BURGER); // Idle fields are always zero.
    fault(festival+HEADER+8,1); // Stored items have no position.
    // This second record fits the file and ID space, but there have only
    // been thirteen meals since the town unlocked its first round.
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    put32(bad+20,(uint32_t)city->next_id+1);
    put32(bad+festival+28,2);
    memcpy(bad+size-4,saved+festival+HEADER,PENNANT);
    put32(bad+size-4,(uint32_t)city->next_id);
    reject(bad,size+PENNANT,true);
    CityQuote q;
    CHECK(city_quote(city,(Cell){-1,0},&q) && city_purchase(city,q));
    Cell at = {-DAY_EDGE,1};
    while (at.x < 0 && city_pennant_check(city,&town,prize,at,1) != PLACE_OK) ++at.x;
    CHECK(at.x < 0 && city_pennant_place(city,&town,prize,at,1));
    roundtrip("BBCO");
    CHECK(city_at(city,at) == prize && city_pennant_by_id(city,prize)->facing == 1);
    size_t p = festival+HEADER;
    fault(p+8,INT32_MAX);
    fault(p+12,(uint32_t)INT32_MIN);
    fault(p+16,2);
    fault(p+20,2);
    fault(p+20,0);
    CHECK(city_pennant_store(city,prize));
    roundtrip("BBCO");
    CHECK(!city_at(city,at) && !city_pennant_by_id(city,prize)->placed);
    CHECK(city_pennant_by_id(city,prize)->facing == 1);
    CHECK(city_pennant_place(city,&town,prize,(Cell){16,29},0));
    roundtrip("BBCO");
    CHECK(city_at(city,(Cell){16,29}) == prize);
    accept();
    roundtrip("BBCO");
    CHECK(festival_cancel(city));
    roundtrip("BBCO");
    CHECK(city_pennant_by_id(city,prize)->placed && !festival_active(city));
}

static void mixed_purchases(CityId first)
{
    CHECK(add_house() == first+1);
    city_street_step(city,HOUSE_DOOR,false);
    roundtrip("BBCO"); // Latest ID is a fish.
    CityId bakery = city_branch_buy(city,&town,OVEN,2,(Cell){18,28},0);
    CHECK(bakery == first+3);
    roundtrip("BBCO"); // Latest ID is a branch.
    CHECK(city_location(city,bakery)->construction == SECOND_OVEN_BUILD);
    CHECK(city_at(city,(Cell){16,29}) == first);

    // A repeat diner can fill the meal goal before the variety goals.
    city_wishes_step(city,400*SIM_HZ,false);
    accept();
    for (int i = 0; i < 12; ++i) {
        hand(0);
        city_wishes_step(city,city_home(city,0)->wish.wait,false);
    }
    roundtrip("BBCO");
    CHECK(festival_active(city)->count == 12 && !festival_claim(city));
    for (size_t i = 1; i < city_home_count(city) && !festival_progress(festival_active(city)).complete; ++i)
        hand(i);
    CHECK(festival_active(city)->count > 12);
    roundtrip("BBCO");
    CityId second = festival_claim(city);
    CHECK(second == bakery+1 && city_pennant_count(city) == 2);
    roundtrip("BBCO");
    CHECK(city_pennant(city,0)->id == first && city_pennant(city,1)->id == second);
    CHECK(!city_pennant(city,1)->placed && !festival_claim(city));
    size_t p = festival+HEADER;
    fault(20,(uint32_t)city->next_id+1);
    fault(p+4,0); // A free ID from before the first household.
    fault(p,(uint32_t)bakery);
    fault(p,(uint32_t)city_home(city,15)->fish);
    fault(p+PENNANT,(uint32_t)first);
    fault(p+PENNANT,(uint32_t)city->next_id);
    uint8_t bad[LIMIT];
    memcpy(bad,saved,size);
    memcpy(bad+p+PENNANT+8,bad+p+8,16); // Duplicate placement.
    reject(bad,size,true);
    const Cell blocked[] = {day.opening[0],city_home(city,0)->at,city_location(city,bakery)->at,{18,15}};
    for (size_t i = 0; i < sizeof blocked/sizeof *blocked; ++i) {
        memcpy(bad,saved,size);
        put32(bad+p+8,(uint32_t)blocked[i].x);
        put32(bad+p+12,(uint32_t)blocked[i].y);
        reject(bad,size,true);
    }
}

int main(void)
{
    setup();
    cancel_first();
    CityId prize = finish_at_counter();
    display_and_store(prize);
    mixed_purchases(prize);
    CHECK(city_slot_delete(path,revision));
    city_free(city);
    return 0;
}
