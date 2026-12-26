#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/level.h"
#include "core/terrain.h"

#include <limits.h>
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

static char folder[64], paths[SAVE_COUNT][96];
static const uint64_t seed = UINT64_C(0xe4f1020304050607);

static CityId place(City *city, int kind, int x, int y)
{
    return city_add(city,(CityRecord){.type=CITY_BUILDING,
        .building={.object={kind,x,y},.placement=CITY_PLACED}});
}

static CityId batch(City *city, CityId kitchen, int slot, int food, int ticks)
{
    return city_add(city,(CityRecord){.type=CITY_ORDER,.order={kitchen,slot,{food,ticks}}});
}

static void check_story(City *city, const FirstDay *day)
{
    uint8_t before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    size_t size = day_encode(day,before);
    CHECK(size && size == day_encode(city_story(city),after) && !memcmp(before,after,size));
    CHECK(city_generation(city) == TERRAIN_VERSION && city_seed(city) == seed);
    Town t;
    CHECK(day_town(day,&t));
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Cell c = {x,y};
            if (!day_owned(day,c)) continue;
            CHECK(city_owned(city,c) && city_paved(city,c) == t.paths[y][x]);
            for (int part = 0; part < 2; ++part)
                CHECK(city_cleared(city,c,part) == day_cleared(day,c,part));
            int i = town_at(&t,footprints,c);
            CityId id = city_at(city,c);
            CHECK(!!id == (i >= 0));
            if (id) {
                CityRecord r;
                CHECK(city_get(city,id,&r) && r.type == CITY_BUILDING);
                CHECK(r.building.object.kind == t.objects[i].kind && r.building.facing == t.flipped[i]);
                CHECK(r.building.object.x == t.objects[i].x && r.building.object.y == t.objects[i].y);
            }
        }
}

static void old_town(FirstDay *day, int slot)
{
    day_init(day);
    snprintf(day->name,sizeof day->name,"City test %d",slot+1);
    if (slot == 0) return;
    Town town;
    CHECK(day_town(day,&town));
    CHECK(day_build(day,&town,(Object){PINEAPPLE,11,22}));
    day->harvests = 63;
    day->kitchen.coins = 50000;
    day->kitchen.xp = passport_xp(slot == 1 ? 18 : 35);
    day->kitchen.stock[BURGER] = 4;
    CHECK(day_build(day,&town,(Object){DAVE_HOME,24,13}));
    CHECK(day_deliver(day,DAVE,0,NULL));
    CHECK(day_build(day,&town,(Object){BAKERY,20,9}));
    day->sectors = slot == 1 ? 0x0662 : 0xffff;
    CHECK(day_clear(day,(Cell){13,5},1));
    CHECK(day_road(day,&town,(Cell){18,17},false));
    CHECK(day_road(day,&town,(Cell){16,4},true));
    CHECK(day_build(day,&town,(Object){ANCHOR_HOME,11,1}));
    day->pearl_line = 0;
    CHECK(day_allowance_start(day) && day_work_enter(day,PEARL) && day_work_enter(day,KRABS));
    CHECK(day_start(day,job_slot(OVEN,0),TOAST));
    CHECK(day_start(day,job_slot(FARM,0),LETTUCE));
    CHECK(day_step(day,100*SIM_HZ));
    CHECK(!day->kitchen.jobs[job_slot(OVEN,0)].ticks && day->work[PEARL].ticks);
    if (slot == 2) {
        CHECK(day_begin_build(day,&town,(Object){JAIL,1,1},2));
        CHECK(day_build(day,&town,(Object){SIGN,7,9}));
        CHECK(day_store_decor(day,&town,SIGN_LOT));
    }
    day->saved_at = 1800000000LL*SIM_HZ+slot;
    day->saved_fast = slot == 2;
    CHECK(day_valid(day));
}

static void coordinates(void)
{
    const int cells[] = {INT_MIN,-19,-18,-17,-10,-9,-8,-1,0,1,8,9,10,35,36,INT_MAX};
    for (size_t i = 0; i < sizeof cells/sizeof *cells; ++i) {
        int v = cells[i];
        Cell p = city_parcel((Cell){v,v});
        int64_t local = v-(int64_t)p.x*DAY_EDGE;
        CHECK(p.x == p.y && local >= 0 && local < DAY_EDGE);
    }
}

static void prices(const char *path)
{
    CHECK(city_price(0) == 10 && city_price(1) == 50 && city_price(2) == 160);
    CHECK(city_price(3) == 240 && city_price(4) == 400 && city_price(5) == 700);
    CHECK(city_price(6) == 1200 && city_price(7) == 2200 && city_price(11) == 6200);
    CHECK(city_price(12) == 7200 && city_price(54) == 49200 && city_price(55) == 50000);
    CHECK(city_price(56) == 50000 && city_price(SIZE_MAX) == 50000);
    FirstDay d;
    day_init(&d);
    d.kitchen.coins = 9;
    City *city = city_import(&d,seed);
    CityQuote west, north;
    CHECK(city && !city_quote(city,(Cell){0,0},&west));
    CHECK(city_quote(city,(Cell){0,1},&west) && west.balance == -1);
    CHECK(!city_purchase(city,west) && !city_purchases(city));
    city_free(city);
    d.kitchen.coins = 2000000;
    d.kitchen.xp = INT_MAX;
    city = city_import(&d,seed);
    CHECK(city && !city_quote(city,(Cell){0,1},&west));
    CHECK(!city_purchases(city) && city_story(city)->kitchen.coins == d.kitchen.coins);
    city_free(city);
    d.kitchen.xp = 0;
    city = city_import(&d,seed);
    CHECK(city_quote(city,(Cell){0,1},&west) && city_quote(city,(Cell){1,0},&north));
    CHECK(west.first_bonus && west.balance == d.kitchen.coins && west.next_cost == 50);
    CHECK(city_purchase(city,west) && !city_purchase(city,west) && !city_purchase(city,north));
    CHECK(city_story(city)->kitchen.xp == 25 && city_story(city)->kitchen.coins == west.balance);
    CHECK(!day_placed(city_story(city),PINEAPPLE_LOT) && !day_unlocked(city_story(city),PATRICK_LOT));
    CHECK(city_save(city,path) && city_load(&city,path,0));
    CHECK(city_purchases(city) == 1 && city_story(city)->kitchen.xp == 25);
    for (int n = 2; n <= 57; ++n) {
        int coins = city_story(city)->kitchen.coins;
        CHECK(city_quote(city,(Cell){1-n,1},&west));
        CHECK(!west.first_bonus && west.cost == city_price(n-1) && west.balance == coins-west.cost);
        CHECK(city_quote(city,(Cell){1,0},&north));
        CHECK(city_purchase(city,west) && !city_purchase(city,north));
        CHECK(city_story(city)->kitchen.coins == west.balance && city_story(city)->kitchen.xp == 25);
    }
    CHECK(city_save(city,path) && city_load(&city,path,0));
    CHECK(city_quote(city,(Cell){-57,1},&west) && west.purchased == 57 && west.cost == 50000);
    city_free(city);
}

static void extend(City *city)
{
    CHECK(city_purchases(city) == 12);
    CityQuote next;
    CHECK(city_quote(city,(Cell){-1,0},&next) && next.cost == 7200 && !next.first_bonus);
    CHECK(!city_extend(city,(Cell){-1,-1}) && !city_extend(city,(Cell){0,0}));
    CHECK(!city_extend(city,(Cell){INT_MIN,INT_MAX}));
    CHECK(city_extend(city,(Cell){-1,0}) && city_extend(city,(Cell){-1,-1}));
    CHECK(city_extend(city,(Cell){0,-1}));
    CHECK(city_purchases(city) == 15);
    // Four-way corner west of the original map. The last unowned tile
    // rejects the entire footprint, including any overlapping move.
    CHECK(city_extend(city,(Cell){-2,0}));
    CHECK(!place(city,KRUSTY_KRAB,-10,-2));
    CHECK(city_extend(city,(Cell){-2,-1}));
    int roots = 0;
    for (int x = -18; x < 0; ++x)
        for (int y = -9; y < 9; ++y) {
            Cell c = {x,y};
            if (!city_obstacle(city,c)) continue;
            CHECK(!city_pave(city,c,true) && !place(city,BENCH,x,y));
            CHECK(city_clear(city,c,0) && !city_obstacle(city,c));
            ++roots;
        }
    CHECK(roots > 0);
    CHECK(city_pave(city,(Cell){-1,0},true) && city_pave(city,(Cell){-2,0},true));
    if (!city_cleared(city,(Cell){-3,-1},0)) CHECK(city_clear(city,(Cell){-3,-1},0));
    CHECK(city_clear(city,(Cell){-3,-1},1));
    CHECK(!city_clear(city,(Cell){-3,-1},2));
    CHECK(!city_pave(city,(Cell){-1,0},true) && !place(city,BENCH,-1,0));
    CHECK(!place(city,BENCH,INT_MIN,0) && !place(city,KRUSTY_KRAB,INT_MAX,INT_MAX));
}

static void signed_town(City **town, const FirstDay *day, const char *path)
{
    City *c = *town;
    extend(c);
    CityId origin = place(c,BENCH,-1,-1);
    CityId first = place(c,KRUSTY_KRAB,-10,-2);
    CityId second = place(c,KRUSTY_KRAB,-17,1);
    CityId home = place(c,CONE_HOME,-6,5);
    CHECK(origin && first && second && home && first != second);
    CHECK(!place(c,BENCH,-10,0) && !city_pave(c,(Cell){-8,2},true));
    CHECK(!city_move(c,first,(Cell){-1,0},0) && city_at(c,(Cell){-10,-2}) == first);
    CityRecord neighbor = {.type=CITY_NEIGHBOR,.neighbor={home,BURGER,0,9}};
    CityId resident = city_add(c,neighbor);
    CHECK(resident && !city_add(c,neighbor) && !city_remove(c,home));
    neighbor.neighbor.home = first;
    CHECK(!city_add(c,neighbor));
    CHECK(!batch(c,resident,0,BURGER,0) && !batch(c,home,0,BURGER,0));
    CHECK(!batch(c,first,-1,BURGER,0) && !batch(c,second,0,TOAST,0));
    CHECK(!batch(c,first,0,BURGER,-1) && !batch(c,second,0,BURGER,INT_MAX));
    CityId hot = batch(c,first,0,BURGER,73), ready = batch(c,second,0,PATTY,0);
    CHECK(hot && ready && !batch(c,first,0,PATTY,0) && !city_remove(c,second));
    CHECK(city_move(c,first,(Cell){-12,-3},3));
    CHECK(city_at(c,(Cell){-8,-1}) == first && !city_at(c,(Cell){-8,2}));
    CHECK(city_move(c,home,(Cell){-7,4},1));
    CityId stored = city_add(c,(CityRecord){.type=CITY_BUILDING,
        .building={.object.kind=BENCH,.placement=CITY_STORED}});
    CHECK(stored && !city_move(c,stored,(Cell){-1,-1},0));
    // Force parcel and object reallocations. Compact a nonterminal record.
    CityId removed = 0;
    for (int i = 0; i < 9; ++i) {
        CHECK(city_extend(c,(Cell){-3-i,0}));
        for (int j = 0; j < 81; ++j) {
            Cell at = {(-3-i)*9+j%9,j/9};
            if (city_obstacle(c,at)) CHECK(city_clear(c,at,0));
            CityId id = place(c,BENCH,at.x,at.y);
            CHECK(id);
            if (!i && !j) removed = id;
        }
    }
    CHECK(city_remove(c,removed));
    CityId high = place(c,BENCH,-27,0);
    CHECK(high > removed && city_remove(c,high));
    CHECK(city_save(c,path));
    FirstDay old = *day;
    CHECK(!day_load(&old,path) && !memcmp(day,&old,sizeof old));
    CHECK(!day_save_slot(&old,path,false) && !day_save_slot(&old,path,true));
    CHECK(city_load(town,path,0));
    c = *town;
    check_story(c,day);
    CHECK(city_purchases(c) == 26 && city_at(c,(Cell){-1,-1}) == origin);
    CHECK(city_cleared(c,(Cell){-3,-1},0) && city_cleared(c,(Cell){-3,-1},1));
    CHECK(city_paved(c,(Cell){-1,0}) && city_paved(c,(Cell){-2,0}));
    CHECK(city_at(c,(Cell){-8,-1}) == first && city_at(c,(Cell){-6,5}) == home);
    CHECK(city_at(c,(Cell){-99,8}) && !city_at(c,(Cell){-27,0}));
    CityRecord r;
    CHECK(city_get(c,resident,&r) && r.neighbor.home == home && r.neighbor.served == 9);
    CHECK(city_get(c,hot,&r) && r.order.kitchen == first && r.order.job.ticks == 73);
    CHECK(city_get(c,ready,&r) && r.order.kitchen == second && !r.order.job.ticks);
    CHECK(city_get(c,first,&r) && r.building.facing == 3);
    CHECK(city_get(c,stored,&r) && r.building.placement == CITY_STORED);
    CHECK(!city_get(c,removed,&r) && !city_get(c,high,&r));
    CHECK(place(c,BENCH,-27,0) > high);
    CHECK(city_remove(c,origin) && city_move(c,stored,(Cell){-1,-1},0));
    CHECK(city_at(c,(Cell){-1,-1}) == stored);
}

static void interruption(City **town, const char *path)
{
    char tmp[128];
    snprintf(tmp,sizeof tmp,"%s.tmp",path);
    CHECK(make_dir(tmp) == 0);
    CHECK(!city_save(*town,path) && remove_dir(tmp) == 0);
    CHECK(city_load(town,path,0) && !city_at(*town,(Cell){-27,0}));
    City *previous = *town;
    FILE *f = fopen(path,"ab");
    CHECK(f && fputc('!',f) != EOF && !fclose(f));
    CHECK(!city_load(town,path,0) && *town == previous);
    CHECK(!city_save(*town,path));
    f = fopen(path,"wb");
    CHECK(f && fwrite("BBC9",1,4,f) == 4 && !fclose(f));
    CHECK(!city_load(town,path,0) && *town == previous && !city_save(*town,path));
    f = fopen(path,"rb");
    char data[5];
    CHECK(f && fread(data,1,5,f) == 4 && !memcmp(data,"BBC9",4) && !fclose(f));
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static void damage(City **city, const char *path, uint8_t *data, size_t size)
{
    City *before = *city;
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,size,f) == size && fclose(f) == 0);
    CHECK(!city_load(city,path,4) && *city == before && city_seed(*city) == seed);
}

// Keep the outer checksum correct while changing IDs, bindings and counts,
// so the test exercises the format and the model's ownership rules.
static void malformed(City **city, const char *path)
{
    uint8_t original[DAY_SAVE_BYTES+1024], changed[sizeof original];
    FirstDay d;
    day_init(&d);
    City *fixture = city_import(&d,seed);
    CHECK(city_extend(fixture,(Cell){0,1}));
    CityId home = place(fixture,CONE_HOME,2,10);
    CityId grill = place(fixture,KRUSTY_KRAB,5,11);
    CHECK(home && grill && city_add(fixture,(CityRecord){.type=CITY_NEIGHBOR,.neighbor={home,BURGER,0,1}}));
    CHECK(batch(fixture,grill,0,PATTY,5) && batch(fixture,grill,1,BURGER,0));
    CHECK(city_save(fixture,path));
    size_t parcel = 44+day_encode(&d,changed);
    size_t first = parcel+89, second = first+40, fish = second+40, order = fish+32;
    city_free(fixture);
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t size = fread(original,1,sizeof original,f);
    CHECK(fclose(f) == 0 && size == order+64+4 && !memcmp(original,"BBC1",4));
    CHECK(city_load(city,path,0));
    struct Fault { size_t offset; uint32_t value; };
    const struct Fault faults[] = {
        {4,UINT32_MAX},{16,TERRAIN_VERSION+1},{20,1},{32,UINT32_MAX},{36,4},{40,UINT32_MAX},
        {parcel,INT_MAX},{parcel,1},{parcel+8,8},{parcel+8+11,CITY_ROAD},
        {first+8,0},{first+16,INT_MAX},{first+28,2},{second,(uint32_t)home},
        {second+16,2},{second+24,4},{second+32,1},{fish+12,0},{fish+12,(uint32_t)grill},
        {order+12,(uint32_t)home},{order+24,BUN},{order+28,UINT32_MAX},{order+32+20,0}
    };
    for (size_t i = 0; i < sizeof faults/sizeof *faults; ++i) {
        memcpy(changed,original,size);
        put32(changed+faults[i].offset,faults[i].value);
        uint32_t sum = 2166136261u;
        for (size_t j = 0; j < size-4; ++j) sum = (sum^changed[j])*16777619u;
        put32(changed+size-4,sum);
        damage(city,path,changed,size);
    }
    for (size_t n = 0; n < size; n += 7) damage(city,path,original,n);
    damage(city,path,original,size-1);
    original[size-1] ^= 1;
    damage(city,path,original,size);
    CHECK(!city_save(*city,path) && city_at(*city,(Cell){2,10}) == home);
}

int main(void)
{
    coordinates();
    int i;
    for (i = 0; i < 1000; ++i) {
        snprintf(folder,sizeof folder,"city-test-%d",i);
        if (!make_dir(folder)) break;
    }
    CHECK(i < 1000);
    FirstDay originals[SAVE_COUNT];
    City *city = NULL;
    for (int slot = 0; slot < SAVE_COUNT; ++slot) {
        FirstDay *d = originals+slot;
        old_town(d,slot);
        snprintf(paths[slot],sizeof paths[slot],"%s/layout.town%d",folder,slot+1);
        CHECK(day_save(d,paths[slot]) && city_load(&city,paths[slot],seed));
        CHECK(city_purchases(city) == (size_t)day_expansions(d));
        check_story(city,d);
        CHECK(!city_save(city,paths[slot]));
        FirstDay protected;
        CHECK(day_load(&protected,paths[slot]) && !memcmp(&protected,d,sizeof protected));
        CHECK(!remove(paths[slot]));
        CHECK(city_save(city,paths[slot]));
    }
    signed_town(&city,&originals[2],paths[2]);
    interruption(&city,paths[2]);
    for (int slot = 1; slot >= 0; --slot) {
        CHECK(city_load(&city,paths[slot],4));
        check_story(city,&originals[slot]);
        CHECK(!city_owned(city,(Cell){-1,-1}));
    }
    prices(paths[0]);
    malformed(&city,paths[1]);
    city_free(city);
    for (int slot = 0; slot < SAVE_COUNT; ++slot) {
        char lock[sizeof paths[slot] + 4];
        snprintf(lock,sizeof lock,"%.*s.lck",(int)sizeof paths[slot]-1,paths[slot]);
        CHECK(!remove(paths[slot]) && !remove(lock));
    }
    CHECK(!remove_dir(folder));
    puts("Story migration: 3 slots, 12 original purchases, signed sites, independent kitchens, 728 benches and recovery");
    return 0;
}
