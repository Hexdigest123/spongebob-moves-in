/* HEX-582 / HEX-577: live civilian homes, with and without outer parcels. */
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/level.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#define remove_dir(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define make_dir(p) mkdir(p,0700)
#define remove_dir(p) rmdir(p)
#endif

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { HEADER = 44, HOME = 84, WISH = 44, CROWD = 140, LIMIT = DAY_SAVE_BYTES+2048+CROWD*(HOME+WISH+1) };
static const char path[] = "house-save-test.town1";
static const uint64_t seed = UINT64_C(0x76543210fedcba98);
static FirstDay day;
static Town town;
static City *city;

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
    for (size_t i = 0; i < sizeof sites/sizeof sites[0]; ++i) CHECK(day_build(&day,&town,sites[i]));
    day.larry_met = 1;
    CHECK(day_build(&day,&town,(Object){GYM,0,25}));
    CHECK(day_welcome_gene(&day) && day_welcome_neptune(&day) && day_population(&day) == FULL_TOWN);
    CHECK(passport_claim(&day,PASSPORT_LAST,NULL) && day_housing_status(&day) == HOUSING_READY);
    day.saved_at = 1800000000LL*SIM_HZ;
    day.saved_fast = true;
    CHECK(day_save_slot(&day,path,true) && city_slot_load(&city,path,seed));
    CHECK(city_attach(city,&day) && day_town(&day,&town) && !city_home_count(city));
}

static void finish(void)
{
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
}

static size_t read_file(uint8_t data[LIMIT])
{
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t size = fread(data,1,LIMIT,f);
    CHECK(feof(f) && !ferror(f) && !fclose(f));
    return size;
}

static void unchanged(const uint8_t *data, size_t size)
{
    uint8_t on_disk[LIMIT];
    CHECK(read_file(on_disk) == size && !memcmp(data,on_disk,size));
}

static void same_home(CityHome a, const CityHome *b)
{
    CHECK(b && a.id == b->id && a.fish == b->fish);
    CHECK(city_address(city,a.id) == b && city_address(city,a.fish) == b);
    CHECK(a.at.x == b->at.x && a.at.y == b->at.y && a.facing == b->facing);
    CHECK(a.construction == b->construction && a.rent == b->rent);
    CHECK(a.appearance == b->appearance && a.random == b->random && a.look == b->look);
    CHECK(a.name == b->name && a.favorite == b->favorite && a.phase == b->phase);
    CHECK(a.cell.x == b->cell.x && a.cell.y == b->cell.y && a.next.x == b->next.x && a.next.y == b->next.y);
    CHECK(a.elapsed == b->elapsed && a.rest == b->rest && a.left == b->left);
    CHECK(city_at(city,a.at) == a.id && city_at(city,(Cell){a.at.x+1,a.at.y+1}) == a.id);
}

static void roundtrip(const char *magic)
{
    size_t count = city_home_count(city);
    CityHome before[CROWD];
    CHECK(count <= CROWD);
    for (size_t i = 0; i < count; ++i) before[i] = *city_home(city,i);
    CityId next = city->next_id;
    uint8_t data[LIMIT], image[DAY_SAVE_BYTES];
    size_t bytes = day_encode(&day,image);
    CHECK(bytes && city_slot_save(city,path));
    size_t size = read_file(data);
    CHECK(size >= HEADER+bytes && !memcmp(data,magic,4) && !memcmp(data+HEADER,image,bytes));
    FirstDay summary;
    CHECK(city_slot_summary(&summary,path) && day_housing_status(&summary) == HOUSING_READY);
    CHECK(summary.outer_parcels == day.outer_parcels && summary.seam_lots == day.seam_lots);
    CHECK(summary.signed_layout == (day.outer_parcels && memcmp(magic,"BBC2",4)));
    CHECK(city_slot_load(&city,path,123) && city_seed(city) == seed && city->next_id == next);
    CHECK(city_attach(city,&day) && day_town(&day,&town) && city_home_count(city) == count);
    for (size_t i = 0; i < count; ++i) same_home(before[i],city_home(city,i));
    CHECK(city_slot_save(city,path));
    unchanged(data,size);
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static void sign(uint8_t *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size-4; ++i) hash = (hash ^ data[i])*16777619u;
    put32(data+size-4,hash);
}

// Neither the selector nor a failed reload may disturb the current session.
// Retrying a save against the same unreadable slot must preserve every byte.
static void reject(const uint8_t *data, size_t size)
{
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,size,f) == size && !fclose(f));
    City *before = city;
    FirstDay summary = {.name="keep"};
    CHECK(!city_slot_summary(&summary,path) && !strcmp(summary.name,"keep"));
    CHECK(!city_slot_load(&city,path,1) && city == before && city_story(city) == &day);
    CHECK(!city_slot_save(city,path));
    unchanged(data,size);
}

static void failed_writes(void)
{
    uint8_t data[LIMIT];
    size_t size = read_file(data);
    City *review = NULL;
    CHECK(!city_load(&review,path,seed) && !review);
    FirstDay old;
    day_init(&old);
    CHECK(!day_load(&old,path) && !day_save_slot(&old,path,false) && !day_save_slot(&old,path,true));
    review = city_import(&old,seed);
    CHECK(review && !city_save(review,path));
    CHECK(city_attach(review,&old) && !city_slot_save(review,path));
    CityQuote q;
    CHECK(city_quote(review,(Cell){0,1},&q) && city_purchase(review,q));
    CHECK(!city_slot_save(review,path)); // An earlier BBC2 session cannot drop all homes.
    city_free(review);
    CityHome saved = city->homes[0];
    city->homes[0].facing = 4;
    CHECK(!city_slot_save(city,path));
    city->homes[0] = saved;
    city->homes[0].fish = saved.id;
    CHECK(!city_slot_save(city,path));
    city->homes[0] = saved;
    city->homes[0].look = CIVILIAN_LOOKS;
    CHECK(!city_slot_save(city,path));
    city->homes[0] = saved;
    city->homes[0].appearance ^= 4;
    CHECK(!city_slot_save(city,path));
    city->homes[0] = saved;
    ++city->next_id;
    CHECK(!city_slot_save(city,path));
    --city->next_id;
    size_t count = city->home_count;
    city->home_count = city->home_capacity+1;
    CHECK(!city_slot_save(city,path));
    city->home_count = count;
    uint32_t stamps = day.stamps;
    day.stamps = 0;
    CHECK(day_valid(&day) && !city_slot_save(city,path));
    day.stamps = stamps;
    const char *tmp = "house-save-test.town1.tmp";
    CHECK(!make_dir(tmp));
    --day.kitchen.coins;
    CHECK(!city_slot_save(city,path) && !remove_dir(tmp));
    ++day.kitchen.coins;
    unchanged(data,size);
    CHECK(city_slot_save(city,path));
    unchanged(data,size);
}

static void malformed(void)
{
    uint8_t original[LIMIT], changed[LIMIT];
    size_t size = read_file(original);
    size_t layout = HEADER+day_encode(&day,changed);
    size_t first = size-4-2*HOME, second = first+HOME;
    CHECK(first == layout+28 && !memcmp(original+HEADER,"BBED",4));
    for (size_t i = layout; i < layout+16; ++i) CHECK(!original[i]);
    CHECK(original[layout+16] == 2);
    // Keep checksums valid so individual field checks have to catch these.
    const struct { size_t offset; uint32_t value; } faults[] = {
        {20,(uint32_t)city->homes[1].fish}, {20,(uint32_t)city->next_id+1}, {24,UINT32_MAX},
        {28,1}, {32,UINT32_MAX}, {36,1}, {40,UINT32_MAX},
        {layout,1}, {layout+4,1}, {layout+8,1}, {layout+12,1}, {layout+12,2},
        {layout+16,0}, {layout+16,1}, {layout+16,3}, {layout+20,UINT32_MAX},
        {layout+24,1}, {layout+24,2}, {layout+24,1u<<31},
        {first,1}, {first+8,0}, {first+8,(uint32_t)city->homes[0].id}, {first+12,UINT32_MAX},
        {first+16,INT32_MAX}, {first+20,(uint32_t)INT32_MIN}, {first+24,4},
        {first+28,HOUSE_BUILD+1}, {first+32,HOUSE_RENT+1}, {first+36,0}, {first+40,0},
        {first+44,129}, {first+44,136}, {first+44,UINT32_MAX}, {first+48,INT32_MAX}, {first+52,HOUSE_SITE},
        {first+52,HOUSE_EXIT+1}, {first+56,(uint32_t)INT32_MIN},
        {first+68,INT32_MAX}, {first+72,UINT32_MAX}, {first+76,INT32_MAX}, {first+80,2},
        {second,(uint32_t)city->homes[0].fish}, {second+8,(uint32_t)city->homes[0].id},
        {second+16,(uint32_t)city->homes[0].at.x}, {second+28,0}
    };
    for (size_t i = 0; i < sizeof faults/sizeof *faults; ++i) {
        memcpy(changed,original,size);
        put32(changed+faults[i].offset,faults[i].value);
        sign(changed,size);
        reject(changed,size);
    }
    const Cell occupied[] = {{11,22},{18,15}}; // Story footprint and road
    for (size_t i = 0; i < sizeof occupied/sizeof *occupied; ++i) {
        memcpy(changed,original,size);
        put32(changed+first+16,(uint32_t)occupied[i].x);
        put32(changed+first+20,(uint32_t)occupied[i].y);
        sign(changed,size);
        reject(changed,size);
    }
    memcpy(changed,original,size);
    FirstDay locked = day;
    locked.stamps = 0;
    CHECK(day_encode(&locked,changed+HEADER) == layout-HEADER);
    sign(changed,size);
    reject(changed,size);
    reject(original,layout+23);
    reject(original,second+HOME-1);
    reject(original,size-1);
    original[size] = 1;
    reject(original,size+1);
    original[size-1] ^= 1;
    reject(original,size);
    reject((const uint8_t *)"BBC9",4);

    // A valid isolated review is also off limits to the live writer.
    City *review = city_import(&day,seed);
    CHECK(review && !remove(path) && city_save(review,path) && city_load(&review,path,0));
    city_free(review);
    size = read_file(original);
    CHECK(size >= HEADER && !memcmp(original,"BBC1",4));
    reject(original,size);
}

static void original_land(void)
{
    setup();
    int coins = day.kitchen.coins;
    CityId first = city_house_buy(city,&town,(Cell){30,30},3);
    CHECK(first && day.kitchen.coins == coins-HOUSE_PRICE);
    city_houses_away(city,HOUSE_BUILD/2,false);
    roundtrip("BBC4");
    CHECK(city_home(city,0)->construction == HOUSE_BUILD/2 && !city_occupied_homes(city));
    city_houses_away(city,HOUSE_BUILD,false);
    CityId second = city_house_buy(city,&town,(Cell){26,30},1);
    CHECK(second > city_home(city,0)->fish);
    // Recreate a pre-expansion second purchase for the BBC4 layout checks.
    city->homes[1].look = city_fish_look(city->homes[1].appearance);
    city->homes[1].name = 104;
    city_houses_step(city,23,false);
    roundtrip("BBC4");
    CHECK(city_occupied_homes(city) == 1 && day.kitchen.coins == coins-2*HOUSE_PRICE);
    failed_writes();
    malformed();
    finish();
}

static void legacy_names(void)
{
    setup();
    CHECK(city_house_buy(city,&town,(Cell){30,30},3));
    CHECK(city_house_buy(city,&town,(Cell){26,30},1));
    // The original purchases for this town used both unmodified hashes.
    // In particular, the first fish already has look 0 and a town name.
    city->homes[0].appearance = 0x87189af0u;
    city->homes[0].look = 0;
    city->homes[0].name = 104;
    city->homes[1].appearance = 0x16586efbu;
    city->homes[1].look = 3;
    city->homes[1].name = 81;
    roundtrip("BBC4");
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    roundtrip("BBC5");
    CHECK(!strcmp(city_first_name(city->homes[0].name),"Wren"));
    CHECK(!strcmp(city_first_name(city->homes[1].name),"Ada"));
    CHECK(city_house_buy(city,&town,(Cell){22,30},1));
    CHECK(!strcmp(city_first_name(city->homes[2].name),"Noor"));
    int bits = city_fish_look(city->homes[2].appearance);
    CHECK((bits == 1 || bits == 2) && city->homes[2].look >= 4);
    roundtrip("BBC6");
    CHECK(city->homes[0].look == 0 && city->homes[0].appearance == 0x87189af0u);
    CHECK(city->homes[1].look == 3 && city->homes[1].appearance == 0x16586efbu);
    finish();
}

static void zero_hash(void)
{
    setup();
    // Cancel the first address's contribution to the identity hash.
    uint64_t special = UINT64_C(0x8864680b583eb000);
    CHECK(city_slot_load(&city,path,special) && city_attach(city,&day) && city_seed(city) == special);
    CHECK(city_house_buy(city,&town,(Cell){30,30},3));
    CHECK(city_slot_save(city,path) && city_slot_load(&city,path,seed));
    const CityHome *h = city_home(city,0);
    CHECK(h && h->appearance == 4 && h->look == 0);
    CHECK(!strcmp(city_first_name(h->name),"Fred") && h->favorite == BURGER);
    finish();
}

static void construction_only(void)
{
    setup();
    CHECK(city_house_buy(city,&town,(Cell){30,30},3));
    CHECK(city_house_buy(city,&town,(Cell){26,30},1));
    // Even a look in 0..3 needs BBC6 if the seed would select another fish.
    int bits = city_fish_look(city->homes[1].appearance);
    city->homes[1].look = 1+bits%3;
    city->homes[1].name = 104;
    roundtrip("BBC6");
    City *stale = NULL;
    FirstDay earlier;
    CHECK(city_slot_load(&stale,path,0) && city_attach(stale,&earlier));
    city_houses_away(city,HOUSE_BUILD/2,false);
    roundtrip("BBC6");
    uint8_t data[LIMIT];
    size_t size = read_file(data);
    CHECK(!city_slot_save(stale,path));
    unchanged(data,size);
    city_free(stale);
    CHECK(!city_occupied_homes(city) && city->homes[1].look != bits);
    finish();
}

// This seed's original sequence begins Wren, Ada, Noor and wraps after 128.
static int town_name(int index)
{
    return (104+105*index)%128;
}

typedef enum { FRESH, OLD_FOUR, BEFORE_LABELS } CrowdStart;

static void check_names(CrowdStart start)
{
    static const struct { int look; const char *name; } labels[] = {
        {0,"Fred"}, {4,"Morty"}, {5,"Scooter"}, {7,"Lou"}, {8,"Harold"},
        {27,"Suzy"}, {37,"Old Man Walker"}, {47,"Steve"}
    };
    bool seen[CIVILIAN_LOOKS] = {false};
    int ordinary = 0;
    for (int i = 0; i < CROWD; ++i) {
        const CityHome *h = city_home(city,i);
        const char *name = city_first_name(h->name);
        CHECK(*name);
        // The older slot has Wren instead of Fred. The first BBC6 build
        // already gave town names to the other seven designs.
        bool existing = (start == OLD_FOUR && !i) ||
                        (start == BEFORE_LABELS && i > 0 && i < CIVILIAN_LOOKS);
        int special = -1;
        if (!existing && !seen[h->look]) {
            for (size_t j = 0; j < sizeof labels/sizeof *labels; ++j)
                if (labels[j].look == h->look) special = (int)j;
        }
        seen[h->look] = true;
        if (special >= 0) {
            CHECK(h->name == 128+special && !strcmp(name,labels[special].name));
        } else {
            CHECK(h->name == town_name(ordinary));
            ++ordinary;
        }
        if (ordinary <= 128) {
            for (int j = 0; j < i; ++j) CHECK(strcmp(name,city_first_name(city_home(city,j)->name)));
        }
    }
    CHECK(CROWD-ordinary == (start == FRESH ? 8 : start == OLD_FOUR ? 7 : 1));
    CHECK(!*city_first_name(136));
}

static void crowd(CrowdStart start)
{
    enum { OLD = 65 };
    bool legacy = start == OLD_FOUR;
    setup();
    CHECK(CIVILIAN_LOOKS == 53);
    for (int i = 0; i < 4; ++i) CHECK(city_fish_look(0xfffffffcu+i) == i);

    // Nine houses per extension, enough to see the town names wrap once.
    day.kitchen.coins = 500000;
    for (int p = 0; p*9 < CROWD; ++p) {
        CityQuote q;
        CHECK(city_quote(city,(Cell){4+p,0},&q) && city_purchase(city,q));
        for (int j = 0; j < CITY_CELLS; ++j) {
            Cell c = {(4+p)*DAY_EDGE+j%DAY_EDGE,j/DAY_EDGE};
            if (!city_obstacle(city,c)) continue;
            CHECK(city_clear(city,c,0));
            day.outer_cleared = true;
        }
    }
    uint32_t random = day.random;
    uint32_t profile = 2166136261u;
    bool seen[CIVILIAN_LOOKS] = {false};
    int distinct = 0;
    for (int i = 0; i < CROWD; ++i) {
        if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
        Cell at = {TOWN_SIZE+3*(i/3),3*(i%3)};
        CHECK(city_house_buy(city,&town,at,0));
        if (legacy && i < OLD) {
            // This save predates explicit looks. Even an identical seed on
            // two residents with different names must survive both formats.
            if (i == OLD-1) city->homes[i].appearance = city->homes[0].appearance;
            city->homes[i].look = city_fish_look(city->homes[i].appearance);
            city->homes[i].name = town_name(i);
        } else if (start == BEFORE_LABELS && i > 0 && i < CIVILIAN_LOOKS) {
            city->homes[i].name = town_name(i-1);
        }
        const CityHome *h = city_home(city,i);
        int look = h->look;
        CHECK(h->appearance && look < CIVILIAN_LOOKS);
        const uint32_t fields[] = {h->appearance,h->random,h->favorite};
        for (size_t j = 0; j < sizeof fields/sizeof *fields; ++j)
            profile = (profile ^ fields[j])*16777619u;
        // Snapshot of the first 132 purchases from before the name expansion.
        if (!legacy && i == 131) CHECK(profile == 0x70875e29u);
        if (!legacy || i >= OLD) {
            CHECK(!seen[look]);
            if (i) CHECK(look != city_home(city,i-1)->look);
            if (i && !distinct) CHECK(look != city_home(city,i-CIVILIAN_LOOKS)->look);
        }
        if (!seen[look]) ++distinct;
        seen[look] = true;
        if (distinct == CIVILIAN_LOOKS) {
            memset(seen,0,sizeof seen);
            distinct = 0;
        }
        if (legacy && i >= OLD && i < OLD+CIVILIAN_LOOKS-4) CHECK(look >= 4);
        if (!i) CHECK(!look);
        if (h->name >= 128) {
            int name = h->name;
            CHECK(city_house_move(city,&town,h->id,(Cell){30,30},3));
            CHECK(city_house_move(city,&town,h->id,at,0));
            CHECK(h->name == name && h->look == look);
        }
        if (!legacy && i == CIVILIAN_LOOKS-1) roundtrip("BBC6");
        if (legacy && i == OLD-1) {
            CHECK(distinct == 4);
            roundtrip("BBC4");
            city_houses_away(city,HOUSE_BUILD,false);
            city_wishes_init(city);
            roundtrip("BBC5");
        }
        if (i == OLD+5) roundtrip("BBC6"); // Resume partway through a group.
    }
    check_names(start);
    roundtrip("BBC6");
    city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    roundtrip("BBC6");
    check_names(start);
    if (legacy) {
        CHECK(city->homes[OLD-1].appearance == city->homes[0].appearance);
        for (int i = 0; i < OLD; ++i)
            CHECK(city->homes[i].look == city_fish_look(city->homes[i].appearance));
    }
    const CityHome *second = city_home(city,1);
    CHECK(day.random == random && second->favorite == BURGER && second->random == 0xff6851bcu);
    CHECK(second->wish.random == 0x0cba7846u);
    finish();
}

static void outer_land(void)
{
    setup();
    for (int y = 1; y >= -1; --y) {
        CityQuote q;
        CHECK(city_quote(city,(Cell){-1,y},&q) && city_purchase(city,q));
    }
    for (int y = -1; y < 18; ++y)
        for (int x = -9; x < 0; ++x)
            if (city_obstacle(city,(Cell){x,y})) {
                CHECK(city_clear(city,(Cell){x,y},0));
                day.outer_cleared = true;
            }
    CHECK(city_pave(city,(Cell){-8,6},true));
    roundtrip("BBC2");
    CHECK(day_build(&day,&town,(Object){SIGN,-1,-1}) && city_sync_story(city,&town));
    // Existing dynamic records precede BBC4 homes and share their ID space.
    city->next_id = UINT64_C(0x100001234);
    CityId cone = city_add(city,(CityRecord){.type=CITY_BUILDING,
        .building={.object={CONE_HOME,-7,10},.placement=CITY_PLACED}});
    CityId tenant = city_add(city,(CityRecord){.type=CITY_NEIGHBOR,.neighbor={cone,BURGER,0,1}});
    CHECK(cone && tenant);
    roundtrip("BBC3");
    CityId first = city_house_buy(city,&town,(Cell){-1,5},2);
    CityId second = city_house_buy(city,&town,(Cell){-7,14},0);
    CHECK(first > tenant && second > first);
    city_houses_away(city,HOUSE_BUILD+HOUSE_RENT,false);
    roundtrip("BBC6");
    CityRecord r;
    CHECK(city_get(city,tenant,&r) && r.neighbor.home == cone && city_at(city,(Cell){-7,10}) == cone);
    CHECK(day.seam_lots == (UINT64_C(1)<<SIGN_LOT) && city_at(city,(Cell){-1,-1}));
    CHECK(city_at(city,(Cell){0,5}) == first && city_paved(city,(Cell){-8,6}));
    CHECK(city_house_collect(city,first,NULL) && !city_house_collect(city,first,NULL));
    roundtrip("BBC6");
    CHECK(!city_house_collect(city,first,NULL) && city_house_collect(city,second,NULL));

    uint8_t data[LIMIT];
    size_t size = read_file(data);
    size_t home = size-4-2*(HOME+WISH+1), neighbor = home-32;
    CHECK(home == HEADER+6619+28+3*89+40+32); // The Story part is a full BBED.
    // Both IDs have the same high word. The old tenant cannot refer forward
    // to a new household even if its own record still looks well formed.
    put32(data+neighbor+12,(uint32_t)first);
    sign(data,size);
    reject(data,size);
    put32(data+neighbor+12,(uint32_t)cone);
    put32(data+home,(uint32_t)tenant);
    sign(data,size);
    reject(data,size);
    finish();
}

int main(void)
{
    original_land();
    legacy_names();
    zero_hash();
    construction_only();
    crowd(FRESH);
    crowd(OLD_FOUR);
    crowd(BEFORE_LABELS);
    outer_land();
    return 0;
}
