/* HEX-584: legacy and explicit looks, saved personal offers and stale autosaves. */
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/level.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { HEADER = 44, HOME = 84, WISH = 44, LIMIT = DAY_SAVE_BYTES+1024 };
static const char path[] = "civilian-save-test.town1";
static FirstDay day;
static City *city;
static bool expanded;

static void setup(void)
{
    Town town;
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
    for (size_t i = 0; i < sizeof sites/sizeof sites[0]; ++i) CHECK(day_build(&day,&town,sites[i]));
    day.larry_met = 1;
    CHECK(day_build(&day,&town,(Object){GYM,0,25}));
    CHECK(day_welcome_gene(&day) && day_welcome_neptune(&day) && passport_claim(&day,PASSPORT_LAST,NULL));
    day.kitchen.stock[SALAD] = day.kitchen.stock[TOAST] = 4;
    CHECK(day_save_slot(&day,path,true) && city_slot_load(&city,path,123) && city_attach(city,&day));
    CHECK(city_house_buy(city,&town,(Cell){30,30},3));
    CHECK(city_houses_step(city,HOUSE_BUILD+HOUSE_DOOR,false));
    CHECK(city_house_buy(city,&town,(Cell){26,30},1));
    CHECK(city->homes[0].look == 0 && city->homes[1].look >= 4);
    if (!expanded) {
        city->homes[1].look = city_fish_look(city->homes[1].appearance);
        city->homes[1].name = 84;
    }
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

static void put32(uint8_t *p, uint32_t value)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (8*i));
}

static void check_record(const uint8_t *data, const CivilianWish *w)
{
    const uint32_t fields[] = {
        (uint32_t)w->offer, (uint32_t)(w->offer >> 32), w->random, w->food, w->fallback,
        w->excluded, w->previous, w->age, w->wait, w->served, w->eating
    };
    uint8_t expected[WISH];
    CHECK(sizeof fields == WISH);
    for (size_t i = 0; i < WISH/4; ++i) put32(expected+4*i,fields[i]);
    CHECK(!memcmp(data,expected,WISH));
}

static void roundtrip(void)
{
    uint8_t data[LIMIT];
    uint8_t looks[] = {city->homes[0].look,city->homes[1].look};
    CHECK(city_slot_save(city,path));
    size_t size = read_file(data);
    CHECK(size >= HEADER+2*(HOME+WISH)+4 && !memcmp(data,expanded ? "BBC6" : "BBC5",4));
    size_t end = size-4-(expanded ? sizeof looks : 0);
    if (expanded) CHECK(!memcmp(data+end,looks,sizeof looks));
    for (size_t i = 0; i < 2; ++i)
        check_record(data+end-(2-i)*WISH,&city_home(city,i)->wish);
    FirstDay summary;
    CHECK(city_slot_summary(&summary,path) && summary.signed_layout == (day.outer_parcels != 0));
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && city_home_count(city) == 2);
    CHECK(city->homes[0].look == looks[0] && city->homes[1].look == looks[1]);
    city_wishes_init(city);
    CHECK(city_slot_save(city,path));
    unchanged(data,size);
}

static void migrate(void)
{
    uint8_t old[LIMIT], data[LIMIT];
    CHECK(city_slot_save(city,path));
    size_t bytes = read_file(old);
    size_t homes_end = HEADER+day_encode(&day,data)+28+2*HOME;
    CHECK(bytes == homes_end+4+(expanded ? 2*(WISH+1) : 0));
    CHECK(!memcmp(old,expanded ? "BBC6" : "BBC4",4));
    if (expanded) {
        for (size_t i = 0; i < 2*WISH; ++i) CHECK(!old[homes_end+i]);
        CHECK(!old[bytes-6] && old[bytes-5] == city->homes[1].look);
    }
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day));
    CHECK(!city_home(city,0)->wish.offer && !city_home(city,1)->wish.offer);
    CHECK(city_slot_save(city,path));
    unchanged(old,bytes);
    city->homes[1].wish.random = 1; // Zero serial must not silently discard a partial record.
    CHECK(!city_slot_save(city,path));
    city->homes[1].wish.random = 0;
    uint8_t look = city->homes[1].look;
    city->homes[1].look = expanded ? city_fish_look(city->homes[1].appearance) : 52;
    CHECK(!city_slot_save(city,path)); // Same IDs and no offers; the site's look is permanent.
    city->homes[1].look = look;
    unchanged(old,bytes);

    City *stale = NULL;
    FirstDay other;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&other));
    city_wishes_init(city);
    city_wishes_step(city,29,false);
    CHECK(civilian_hungry(city_home(city,0)) && city_home(city,0)->wish.age == 29);
    CHECK(!city_home(city,1)->wish.offer && !city_served(city));
    roundtrip();
    size_t size = read_file(data);
    CHECK(size == bytes+(expanded ? 0 : 2*WISH) && !memcmp(old+4,data+4,homes_end-4));
    CHECK(!city_slot_save(stale,path) && !day_save_slot(&other,path,false));
    city_wishes_init(stale);
    CHECK(!city_slot_save(stale,path)); // Same offer, before the saved 29 ticks.
    city_free(stale);
    City *review = NULL;
    CHECK(!city_load(&review,path,0) && !review);
    city->homes[0].wish.age = WISH_TICKS;
    CHECK(!city_slot_save(city,path));
    city->homes[0].wish.age = 29;
    unchanged(data,size);
}

static void reject(uint8_t *data, size_t size, bool checksum)
{
    if (checksum) {
        uint32_t hash = 2166136261u;
        for (size_t i = 0; i < size-4; ++i) hash = (hash ^ data[i])*16777619u;
        put32(data+size-4,hash);
    }
    write_file(data,size);
    City *before = city;
    FirstDay summary = {.name="keep"};
    CHECK(!city_slot_summary(&summary,path) && !strcmp(summary.name,"keep"));
    CHECK(!city_slot_load(&city,path,0) && city == before && city_story(city) == &day);
    CHECK(!city_slot_save(city,path));
    unchanged(data,size);
}

static void malformed(void)
{
    uint8_t original[LIMIT], bad[LIMIT];
    size_t size = read_file(original), first = size-4-2*WISH-(expanded ? 2 : 0);
    const struct { int offset; uint32_t value; } faults[] = {
        {0,0}, {8,0}, {12,FOOD_COUNT}, {16,FOOD_COUNT}, {20,FOOD_COUNT}, {24,FOOD_COUNT},
        {28,WISH_TICKS}, {32,UINT32_MAX}, {36,UINT32_MAX}, {40,CIVILIAN_MEAL_TICKS+1},
        {WISH+8,1}, {WISH+36,1}
    };
    for (size_t i = 0; i < sizeof faults/sizeof faults[0]; ++i) {
        memcpy(bad,original,size);
        put32(bad+first+faults[i].offset,faults[i].value);
        reject(bad,size,true);
    }
    memcpy(bad,original,size);
    memcpy(bad+first+WISH,bad+first,WISH); // A construction site cannot have an offer.
    reject(bad,size,true);
    if (expanded) {
        size_t looks = first+2*WISH;
        // A reserved name requires its matching look and its first purchase.
        memcpy(bad,original,size);
        put32(bad+first-HOME+44,129);
        bad[looks+1] = 5; // Morty's name on Scooter.
        reject(bad,size,true);
        bad[looks] = bad[looks+1] = 4;
        put32(bad+first-2*HOME+44,84); // The earlier look 4 already has a town name.
        reject(bad,size,true);
        put32(bad+first-2*HOME+44,129);
        reject(bad,size,true);
        memcpy(bad,original,size);
        bad[looks] = CIVILIAN_LOOKS;
        reject(bad,size,true);
        memcpy(bad,original,size);
        bad[looks+1] = UINT8_MAX;
        reject(bad,size,true);
        bad[looks+1] = city_fish_look(city->homes[1].appearance); // Both fit BBC5.
        reject(bad,size,true);
        reject(original,looks+1,false);
        memcpy(bad,original,size);
        bad[looks+1] ^= 1;
        reject(bad,size,false);
    } else {
        memset(bad+first,0,2*WISH); // An entirely inactive legacy town belongs in BBC4.
        reject(bad,size,true);
    }
    memcpy(bad,original,size);
    bad[3] = expanded ? '5' : '6';
    reject(bad,size,true);
    reject(original,first+WISH-1,false);
    reject(original,size-1,false);
    memcpy(bad,original,size);
    bad[first+28] ^= 1;
    reject(bad,size,false);
    write_file(original,size);
}

static void serve_once(void)
{
    City *stale = NULL;
    FirstDay other;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&other));
    CityHome before = *city_home(city,0);
    int food = before.wish.food, stock = day.kitchen.stock[food];
    int coins = day.kitchen.coins, xp = day.kitchen.xp, jelly = day.jelly;
    Payout paid;
    CHECK(city_deliver(city,before.fish,before.wish.offer,food,&paid));
    city_wishes_step(city,7,false);
    roundtrip();
    CivilianWish mid_meal = city_home(city,0)->wish;
    CHECK(mid_meal.eating == CIVILIAN_MEAL_TICKS-7);
    CHECK(!city_deliver(city,before.fish,before.wish.offer,food,NULL));
    city_wishes_step(city,CIVILIAN_MEAL_TICKS+100,false);
    roundtrip();
    CivilianWish full = city_home(city,0)->wish;
    CHECK(!full.eating && full.wait > 0 && full.served == 1 && city_served(city) == 1);
    CHECK(!civilian_hungry(city_home(city,0)));

    // A competing session expired this fish's offer twice and served the
    // other fish instead. Its total is equal, but this fish would lose credit.
    CHECK(city_houses_step(stale,HOUSE_BUILD+HOUSE_DOOR,false));
    city_wishes_init(stale);
    city_wishes_step(stale,2*WISH_TICKS,false);
    const CityHome *second = city_home(stale,1);
    CHECK(city_deliver(stale,second->fish,second->wish.offer,second->wish.food,NULL));
    CHECK(city_home(stale,0)->wish.offer > full.offer && city_served(stale) == city_served(city));
    uint8_t data[LIMIT];
    size_t size = read_file(data);
    CHECK(!city_slot_save(stale,path));
    city_free(stale);
    city->homes[0].wish = mid_meal;
    CHECK(!city_slot_save(city,path));
    city->homes[0].wish = full;
    unchanged(data,size);

    city_wishes_step(city,full.wait,false);
    CHECK(civilian_hungry(city_home(city,0)));
    CHECK(!city_deliver(city,before.fish,before.wish.offer,city_home(city,0)->wish.food,NULL));
    CHECK(day.kitchen.stock[food] == stock-1 && day.kitchen.coins == coins+paid.coins &&
          day.kitchen.xp == xp+paid.xp && day.jelly == jelly+paid.jelly && city_served(city) == 1);
}

static void wrapped_serial(void)
{
    CHECK(city_houses_step(city,HOUSE_BUILD+HOUSE_DOOR,false));
    CHECK(city_slot_save(city,path) && city_slot_load(&city,path,0) && city_attach(city,&day));
    CHECK(!city_home(city,1)->wish.offer); // Only the running game activates a newly opened house.
    city_wishes_init(city);
    CHECK(city_home(city,1)->wish.offer);
    city->homes[1].wish.offer = UINT64_MAX;
    CityQuote quote;
    CHECK(city_quote(city,(Cell){4,1},&quote) && city_purchase(city,quote));
    roundtrip();
    CivilianWish last = city_home(city,1)->wish;
    CHECK(last.offer == UINT64_MAX);
    CHECK(city_wishes_step(city,WISH_TICKS,false));
    roundtrip();
    CHECK(city_home(city,1)->wish.offer == 1 && city_served(city) == 1);
    city->homes[1].wish = last;
    CHECK(!city_slot_save(city,path));
}

static void run(bool with_looks)
{
    expanded = with_looks;
    setup();
    migrate();
    malformed();
    serve_once();
    wrapped_serial();
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
}

int main(void)
{
    run(false);
    run(true);
    return 0;
}
