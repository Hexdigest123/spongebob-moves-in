#include "core/branches.h"
#include "core/city_clear.h"
#include "core/day_codec.h"
#include "core/level.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static const char path[] = "outer-save-test.town1";
static FirstDay day;
static Town town;
static City *city;

static void setup(void)
{
    day_init(&day);
    day.sectors = 0xffff;
    day.kitchen.coins = 10000000;
    CHECK(day_save_slot(&day,path,true));
    CHECK(city_slot_load(&city,path,11) && city_attach(city,&day) && day_town(&day,&town));
}

static void finish(void)
{
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
}

static void buy(int x, int y)
{
    CityQuote quote;
    CHECK(city_quote(city,(Cell){x,y},&quote) && city_purchase(city,quote));
}

static void clear_site(int x, int y, int w, int h)
{
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            Cell c = {x+i,y+j};
            if (!city_obstacle(city,c)) continue;
            CHECK(city_clear(city,c,0));
            day.outer_cleared = true;
        }
}

static void bakery(void)
{
    day.harvests = 63;
    day.kitchen.xp = passport_xp(35);
    day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,24,13}));
    CHECK(day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}));
}

static void save(const char *magic)
{
    CHECK(city_slot_save(city,path));
    FILE *f = fopen(path,"rb");
    char header[4];
    CHECK(f && fread(header,1,4,f) == 4 && !fclose(f) && !memcmp(header,magic,4));
}

static void roundtrip(const char *magic)
{
    uint8_t before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    size_t size = day_encode(&day,before);
    CHECK(size);
    save(magic);
    FirstDay summary;
    CHECK(city_slot_summary(&summary,path));
    CHECK(summary.signed_layout == !memcmp(magic,"BBC3",4));
    CHECK(summary.seam_lots == day.seam_lots && plot_mask_equal(summary.seam_plots,day.seam_plots));
    CHECK(summary.outer_campus == day.outer_campus && summary.outer_parcels == day.outer_parcels);
    CHECK(city_slot_load(&city,path,123) && city_seed(city) == 11);
    CHECK(city_attach(city,&day) && day_town(&day,&town) && city_validate_layout(city,&town));
    CHECK(size == day_encode(&day,after) && !memcmp(before,after,size));
}

static void orchard_conflict(City *stale)
{
    uint8_t before[DAY_SAVE_BYTES+256]; // Plain Story or BBC2 with one outer parcel.
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t size = fread(before,1,sizeof before,f);
    CHECK(size && feof(f) && !ferror(f) && !fclose(f));
    CHECK(!city_slot_save(stale,path) && city_slot_conflict(stale));
    f = fopen(path,"rb");
    CHECK(f);
    for (size_t i = 0; i < size; ++i) CHECK(fgetc(f) == before[i]);
    CHECK(fgetc(f) == EOF && !ferror(f) && !fclose(f));
}

static void story_orchard(void)
{
    setup();
    CHECK(day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    bakery();
    CHECK(day_clear(&day,(Cell){26,9},0));
    CHECK(day_build(&day,&town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&day,&town,(Object){MOAI,10,1}));
    CHECK(day_build(&day,&town,(Object){NET_STORE,12,5}));
    CHECK(day_build(&day,&town,(Object){MARKET,15,5}));
    CHECK(city_slot_save(city,path));

    City *stale = NULL;
    FirstDay old;
    Town map;
    Object tree = {ORANGE_TREE,9,0};
    CHECK(city_slot_load(&stale,path,11) && city_attach(stale,&old));
    day.saved_at = 1;
    save("BBDT");
    CHECK(day_town(&old,&map) && day_build(&old,&map,tree));
    orchard_conflict(stale); // Only the stale session has planted a tree.

    CHECK(city_slot_load(&stale,path,11) && city_attach(stale,&old));
    CHECK(day_build(&day,&town,tree) && orchard_step(&day,1200*SIM_HZ));
    save("BBDT");
    orchard_conflict(stale); // Only the committed slot has a tree.

    CHECK(city_slot_load(&stale,path,11) && city_attach(stale,&old));
    CHECK(city_harvest_tree(city,&day,0));
    save("BBDT");
    orchard_conflict(stale);
    CityQuote quote;
    CHECK(city_quote(stale,(Cell){1,4},&quote) && city_purchase(stale,quote));
    orchard_conflict(stale); // Migrating cannot roll back the harvest either.

    CHECK(day_build(&day,&town,(Object){JAIL,9,9}));
    save("BBED");
    CHECK(city_slot_load(&stale,path,11) && city_attach(stale,&old));
    int index = town_at(&town,footprints,(Cell){tree.x,tree.y});
    CHECK(day_move(&day,&town,index,(Cell){10,0}) && city_sync_story(city,&town));
    save("BBED");
    orchard_conflict(stale);

    CHECK(city_slot_load(&stale,path,11) && city_attach(stale,&old));
    buy(1,4);
    save("BBC2");
    orchard_conflict(stale);
    const char *copy = "outer-save-test.town2";
    CHECK(city_slot_save(stale,copy) && !city_slot_conflict(stale));
    CHECK(day_load(&old,copy) && !remove(copy));
    city_free(stale);
    roundtrip("BBC2");
    finish();
}

static void crossing(void)
{
    setup();
    CHECK(day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    bakery();
    // The old compact school remains 3x3 even after buying the land beside it.
    CHECK(day_build(&day,&town,(Object){BOATING_SCHOOL,10,33}));
    buy(1,4);
    clear_site(9,36,9,3);
    roundtrip("BBC2");
    CHECK(!day.outer_campus && !town.expanded_index_plus1 && !city_at(city,(Cell){10,36}));
    int school = day_lot_index(&day,SCHOOL_LOT);
    CHECK(day_move(&day,&town,school,(Cell){10,32}));
    CHECK(day.outer_campus && town.expanded_index_plus1 == school+1);
    roundtrip("BBC3");
    CHECK(city_at(city,(Cell){15,37}) && city_at(city,(Cell){15,37}) == city_at(city,(Cell){10,32}));
    CHECK(day_move(&day,&town,school,(Cell){1,1}) && !day.outer_campus);
    CHECK(!remove(path)); // No previous file to tell the writer which version to keep.
    roundtrip("BBC3");
    finish();

    setup();
    buy(1,4);
    clear_site(12,36,3,1);
    // Only the upright footprint reaches y=36. Reversing the move in the
    // same session must not downgrade an already committed BBC3 slot.
    CHECK(day_move_facing(&day,&town,0,(Cell){12,32},1));
    save("BBC2");
    CHECK(day_move_facing(&day,&town,0,(Cell){12,32},0));
    save("BBC3");
    CHECK(day_move_facing(&day,&town,0,(Cell){12,14},0));
    roundtrip("BBC3");
    finish();
}

static void signed_sites(void)
{
    setup();
    buy(-1,1);
    buy(-1,0);
    buy(-1,-1);
    buy(0,-1);
    clear_site(-1,-1,4,4);
    CHECK(day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    // The early Story image has no Sign fields. Its default (-1,-1) must
    // not become a free placement just because a mask claims the slot.
    FirstDay decoded;
    uint8_t image[DAY_SAVE_BYTES];
    size_t bytes = day_encode(&day,image);
    DayLayout layout = {0};
    CHECK(bytes && !day_decode_city(&decoded,image,bytes,0,false,&layout));
    CHECK(day_decode_city(&decoded,image,bytes,day.outer_parcels,day.outer_cleared,&layout));
    layout.seam_lots = UINT64_C(1) << SIGN_LOT;
    CHECK(!day_decode_city(&decoded,image,bytes,day.outer_parcels,day.outer_cleared,&layout));
    CHECK(day_build(&day,&town,(Object){SIGN,-1,-1}));
    roundtrip("BBC3");
    CHECK(day.seam_lots == (UINT64_C(1) << SIGN_LOT) && day_placed(&day,SIGN_LOT));
    CHECK(city_at(city,(Cell){-1,-1}) && day_store_decor(&day,&town,SIGN_LOT));
    CHECK(!day.seam_lots && day_stored(&day,SIGN_LOT));
    bakery();
    CHECK(day_clear(&day,(Cell){26,9},0));
    CHECK(day_build(&day,&town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&day,&town,(Object){GARDEN,-1,-1}));
    int job = job_slot(FARM,START_PLOTS);
    CHECK(day_start(&day,job,LETTUCE));
    roundtrip("BBC3");
    CityId garden = city_at(city,(Cell){-1,-1});
    CHECK(garden && day.seam_plots.words[0] == 1 && day_slots(&day,FARM) == START_PLOTS+1);
    CHECK(day_stored(&day,SIGN_LOT) && !day_placed(&day,SIGN_LOT) && !day.seam_lots);

    // Exercise every group of Story positions past the old -900 bound.
    for (int x = -2; x >= -103; --x) buy(x,1);
    clear_site(-927,9,18,9);
    CHECK(day_move(&day,&town,town_at(&town,footprints,(Cell){-1,-1}),(Cell){-921,9}));
    CHECK(day_move_facing(&day,&town,0,(Cell){-927,10},3));
    CHECK(day_move(&day,&town,day_lot_index(&day,PINEAPPLE_LOT),(Cell){-918,9}));
    CHECK(day_build(&day,&town,(Object){MOAI,10,1}));
    CHECK(day_build(&day,&town,(Object){NET_STORE,12,5}));
    CHECK(day_build(&day,&town,(Object){MARKET,15,5}));
    CHECK(day_build(&day,&town,(Object){APPLE_TREE,-920,10}));
    CHECK(day_build_facing(&day,&town,(Object){LANTERN,-919,10},1));
    CHECK(day_set_light(&day,&town,town.count-1,7));
    CHECK(day_begin_build(&day,&town,(Object){JAIL,-1,-1},3));
    CHECK(city_pave(city,(Cell){-916,10},true));
    CityId bench = city_add(city,(CityRecord){.type=CITY_BUILDING,
        .building={.object={BENCH,-915,10},.placement=CITY_PLACED}});
    CHECK(bench && city_start_clearing(city,&day,(Cell){-4,10},0,BLUE_CORAL,NULL));
    day.saved_at = 1800000000LL*SIM_HZ;
    day.saved_fast = true;
    roundtrip("BBC3");
    CHECK(day.seam_lots == (UINT64_C(1) << JAIL_LOT) && !plot_mask_any(day.seam_plots));
    CHECK(day.construction[JAIL_LOT] && day_lot_facing(&day,JAIL_LOT) == 3);
    CHECK(city_at(city,(Cell){-1,-1}) && city_at(city,(Cell){-1,-1}) == city_at(city,(Cell){2,2}));
    CHECK(city_at(city,(Cell){-921,9}) == garden && day.kitchen.jobs[job].ticks > 0);
    CHECK(city_at(city,(Cell){-927,10}) && city_at(city,(Cell){-923,12}) == city_at(city,(Cell){-927,10}));
    CHECK(city_at(city,(Cell){-920,10}) && city_at(city,(Cell){-919,10}) && day.light_modes[0] == 7);
    CHECK(city_at(city,(Cell){-915,10}) == bench && city_paved(city,(Cell){-916,10}));
    CHECK(day_clearing(&day,(Cell){-4,10},0) == 0 && day.clearing[0].ticks > 0);
    day_init(&decoded);
    CHECK(!day_save(&day,path) && !day_load(&decoded,path) && !day_save_slot(&decoded,path,false));
    City *review = NULL;
    CHECK(!city_load(&review,path,11) && !review);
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

static void reject(const uint8_t *data, size_t size)
{
    City *before = city;
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,size,f) == size && !fclose(f));
    FirstDay summary = {.name="keep"};
    CHECK(!city_slot_summary(&summary,path) && !strcmp(summary.name,"keep"));
    CHECK(!city_slot_load(&city,path,11) && city == before && city_story(city) == &day);
    CHECK(!city_slot_save(city,path));
    f = fopen(path,"rb");
    CHECK(f);
    for (size_t i = 0; i < size; ++i) CHECK(fgetc(f) == data[i]);
    CHECK(fgetc(f) == EOF && !ferror(f) && !fclose(f));
}

static void malformed(void)
{
    enum { HEADER = 44, BBED_SIZE = 6619, LAYOUT = HEADER+BBED_SIZE, LIGHT_X = HEADER+1285+4 };
    uint8_t original[20000], changed[sizeof original];
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t size = fread(original,1,sizeof original,f);
    CHECK(size > LAYOUT+20 && size < sizeof original && feof(f) && !ferror(f) && !fclose(f));
    CHECK(!memcmp(original+HEADER,"BBED",4));
    // Ownership, generated roots, roads and dynamic occupants need the City
    // as well as a structurally valid Story. Refuse them on save and load.
    const int blocked[] = {50,-3,-916,-915};
    for (size_t i = 0; i < sizeof blocked/sizeof *blocked; ++i) {
        day.lights[0].x = blocked[i];
        CHECK(day_valid(&day) && !city_slot_save(city,path));
    }
    day.lights[0].x = -919;
    CHECK(city_slot_summary(&(FirstDay){0},path));

    // Repair both checksums to reach the individual validation rules.
    const struct { size_t offset; uint32_t value; } faults[] = {
        {28,0}, {LAYOUT,1u << SIGN_LOT}, {LAYOUT,1u << PINEAPPLE_LOT},
        {LAYOUT+4,0}, {LAYOUT+4,1u << 31}, {LAYOUT+8,1}, {LAYOUT+8,1u << STORY_EXTRA_PLOTS},
        {LAYOUT+12,1}, {LAYOUT+12,2}, {LAYOUT+16,1u << 31},
        {HEADER+4,(uint32_t)-901}, {HEADER+3683,(uint32_t)-901},
        {LIGHT_X,INT32_MAX}, {LIGHT_X,(uint32_t)INT32_MIN},
        {LIGHT_X,(uint32_t)-920}, {LIGHT_X,(uint32_t)-4},
        {LIGHT_X,50}, {LIGHT_X,(uint32_t)-3}, {LIGHT_X,(uint32_t)-916}, {LIGHT_X,(uint32_t)-915}
    };
    for (size_t i = 0; i < sizeof faults/sizeof *faults; ++i) {
        memcpy(changed,original,size);
        put32(changed+faults[i].offset,faults[i].value);
        sign(changed+HEADER,BBED_SIZE);
        sign(changed,size);
        reject(changed,size);
    }
    memcpy(changed,original,size);
    changed[3] = '2';
    memmove(changed+LAYOUT,changed+LAYOUT+16,size-LAYOUT-16);
    sign(changed,size-16);
    reject(changed,size-16); // BBC2 cannot authorize signed Story positions.
    reject(original,LAYOUT+15);
    reject(original,size-1);
    original[size] = 1;
    reject(original,size+1);
    original[size-1] ^= 1;
    reject(original,size);
    reject((const uint8_t *)"BBC9",4);
    finish();
}

int main(void)
{
    story_orchard();
    crossing();
    signed_sites();
    malformed();
    return 0;
}
