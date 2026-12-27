/* HEX-279, HEX-300: outfits, Squidward's search for his tuxedo, and the optional parts
 * that a Story save can carry. */
#include "core/city.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/outfits.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static const char path[] = "outfits-test.town1";

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static uint32_t get32(const uint8_t *p)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= (uint32_t)p[i] << (8*i);
    return v;
}

static void sign(uint8_t *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size-4; ++i) hash = (hash ^ data[i])*16777619u;
    put32(data+size-4,hash);
}

static void rules(void)
{
    FirstDay d;
    day_init(&d);
    CHECK(day_valid(&d) && !d.outfits && !d.outfits_worn);
    for (int who = 0; who < RESIDENT_COUNT; ++who) CHECK(outfit_worn(&d,who) == -1);
    CHECK(!outfit_wear(&d,SPONGEBOB,OUTFIT_SANTA) && outfit_wear(&d,SPONGEBOB,-1) && !d.outfits_worn);
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        CHECK(outfit_defs[i].name && outfit_defs[i].did > 0 && !outfit_owned(&d,i));
        for (int k = 0; k < i; ++k) CHECK(outfit_defs[k].did != outfit_defs[i].did);
        CHECK(outfit_earn(&d,i) && outfit_owned(&d,i) && !outfit_earn(&d,i) && !d.outfits_worn && day_valid(&d));
    }
    CHECK(!outfit_earn(&d,-1) && !outfit_earn(&d,OUTFIT_COUNT) && !outfit_owned(&d,-1) && !outfit_owned(&d,32));
    // A new outfit replaces the old one, and only for the resident it belongs to.
    CHECK(outfit_wear(&d,SPONGEBOB,OUTFIT_SANTA) && outfit_wear(&d,PATRICK,OUTFIT_MUMMY));
    CHECK(outfit_wear(&d,SPONGEBOB,OUTFIT_CUPID) && !outfit_wear(&d,SPONGEBOB,OUTFIT_TUXEDO));
    CHECK(outfit_worn(&d,SPONGEBOB) == OUTFIT_CUPID && outfit_worn(&d,PATRICK) == OUTFIT_MUMMY && outfit_worn(&d,DAVE) == -1);
    CHECK(outfit_wear(&d,SPONGEBOB,-1) && outfit_worn(&d,SPONGEBOB) == -1 && outfit_worn(&d,PATRICK) == OUTFIT_MUMMY);
    CHECK(day_valid(&d));

    FirstDay bad = d;
    bad.outfits |= UINT32_C(1) << OUTFIT_COUNT;
    CHECK(!day_valid(&bad));
    bad = d;
    bad.outfits &= ~(UINT32_C(1) << OUTFIT_MUMMY);
    CHECK(!day_valid(&bad)); // Worn, but not owned
    bad = d;
    bad.outfits_worn |= UINT32_C(1) << OUTFIT_TREE;
    CHECK(!day_valid(&bad)); // Two on Patrick
}

/* ---- earning ------------------------------------------------------------------ */

// A small town with Squidward's house. He, Patrick, Dave and SpongeBob live there.
static FirstDay street(void)
{
    FirstDay d;
    day_init(&d);
    d.lots[PINEAPPLE_LOT] = (Cell){13,21};
    d.harvests = 3;
    d.lots[DAVE_LOT] = (Cell){20,21};
    d.wishes[DAVE].served = 1;
    d.lots[BAKERY_LOT] = (Cell){20,9};
    d.sectors |= (1<<1) | (1<<2);
    CHECK(day_clear(&d,(Cell){10,2},0));
    d.lots[PATRICK_LOT] = (Cell){10,4};
    d.lots[SQUIDWARD_LOT] = (Cell){13,4};
    CHECK(day_valid(&d));
    return d;
}

static int abrasive_xp(void)
{
    int xp = 0;
    while (town_level(xp).number < ABRASIVE_LEVEL) ++xp;
    return xp;
}

static bool lists(const FirstDay *d, int who, int first, int second)
{
    int list[OUTFIT_COUNT], n = outfits_shown(d,who,list);
    return n == (first >= 0)+(second >= 0) && (first < 0 || list[0] == first) && (second < 0 || list[1] == second);
}

static void earning(void)
{
    const int xp = abrasive_xp();
    FirstDay d;
    day_init(&d);
    d.kitchen.xp = xp;
    CHECK(!outfits_step(&d));
    // Nobody but Mr. Krabs has moved in, and events may be early.
    CHECK(outfit_earn(&d,OUTFIT_TREE));
    for (int who = -1; who <= RESIDENT_COUNT; ++who) CHECK(lists(&d,who,-1,-1));

    d = street();
    CHECK(lists(&d,SPONGEBOB,OUTFIT_ABRASIVE,-1) && lists(&d,SQUIDWARD,OUTFIT_TUXEDO,-1));
    CHECK(lists(&d,PATRICK,-1,-1) && lists(&d,KRABS,-1,-1) && lists(&d,DAVE,-1,-1));
    // It takes the level and the finished house.
    d.kitchen.xp = xp-1;
    CHECK(!outfits_step(&d));
    d.kitchen.xp = xp;
    d.construction[SQUIDWARD_LOT] = 1;
    CHECK(!outfits_step(&d) && !d.outfits);
    d.construction[SQUIDWARD_LOT] = 0;
    CHECK(outfits_step(&d) && !outfits_step(&d));
    CHECK(d.outfits == 1u << OUTFIT_ABRASIVE && !d.outfits_worn && day_valid(&d));
    CHECK(lists(&d,SPONGEBOB,OUTFIT_ABRASIVE,-1));
    // The event outfits stay a secret until somebody owns them.
    CHECK(outfit_earn(&d,OUTFIT_SANTA) && outfit_earn(&d,OUTFIT_TREE) && outfit_earn(&d,OUTFIT_NAVY));
    CHECK(lists(&d,SPONGEBOB,OUTFIT_ABRASIVE,OUTFIT_SANTA) && lists(&d,SQUIDWARD,OUTFIT_TUXEDO,-1));
    CHECK(lists(&d,PATRICK,OUTFIT_TREE,-1) && lists(&d,KRABS,OUTFIT_NAVY,-1));
}

/* ---- the search for the tuxedo ------------------------------------------------- */

static void search(void)
{
    FirstDay d;
    day_init(&d);
    CHECK(!day_tuxedo_offered(NULL) && !day_tuxedo_offered(&d) && !day_tuxedo_start(&d) && !day_tuxedo_claim(&d,NULL));
    d = street();
    CHECK(day_tuxedo_offered(&d) && !day_tuxedo_running(&d) && !day_work_enter(&d,SQUIDWARD));
    CHECK(day_tuxedo_start(&d) && !day_tuxedo_start(&d) && day_tuxedo_running(&d) && day_valid(&d));
    CHECK(day_errand(&d,SQUIDWARD) == &d.tuxedo && d.work[SQUIDWARD].phase == WORK_IDLE);
    CHECK(day_errand(&d,SPONGEBOB) == &d.work[SPONGEBOB]);
    CHECK(day_working(&d,SQUIDWARD) && !day_away(&d,SQUIDWARD) && !day_working(&d,SPONGEBOB));

    // The clock waits for him to get home. Without a way there, he gives up unpaid.
    CHECK(!work_step(&d,INT_MAX) && d.tuxedo.phase == WORK_GOING && !d.tuxedo.ticks);
    for (int i = 1; i < TRIP_LIMIT; ++i) CHECK(!day_work_blocked(&d,SQUIDWARD));
    CHECK(day_valid(&d) && day_work_blocked(&d,SQUIDWARD));
    day_work_abandon(&d,SQUIDWARD);
    CHECK(!d.tuxedo.phase && !d.tuxedo.ticks && !d.outfits && day_valid(&d) && !day_working(&d,SQUIDWARD));

    CHECK(day_tuxedo_start(&d) && day_work_enter(&d,SQUIDWARD) && !day_work_enter(&d,SQUIDWARD));
    CHECK(d.tuxedo.phase == WORK_INSIDE && d.tuxedo.ticks == TUXEDO_TICKS && day_away(&d,SQUIDWARD));
    day_work_abandon(&d,SQUIDWARD);
    CHECK(d.tuxedo.phase == WORK_INSIDE);
    // Rent that falls due meanwhile waits for him.
    d.visits[SQUIDWARD] = -1;
    CHECK(day_valid(&d));
    d.visits[SQUIDWARD] = VISIT_TICKS;
    CHECK(!day_valid(&d));
    d.visits[SQUIDWARD] = 0;

    // Normal speed, 20x, and with the game closed.
    FirstDay b = d;
    CHECK(!day_step(&b,1) && b.tuxedo.ticks == TUXEDO_TICKS-1);
    day_advance(&b,1,true);
    CHECK(b.tuxedo.ticks == TUXEDO_TICKS-21);
    b = d;
    b.saved_at = 1;
    day_elapsed(&b,TUXEDO_TICKS);
    CHECK(b.tuxedo.phase == WORK_INSIDE && b.tuxedo.ticks == 1);
    day_elapsed(&b,INT64_MAX);
    CHECK(b.tuxedo.phase == WORK_READY && !b.tuxedo.ticks && day_valid(&b));
    b = d;
    b.saved_at = 1;
    b.saved_fast = true;
    day_elapsed(&b,1+TUXEDO_TICKS/20);
    CHECK(b.tuxedo.phase == WORK_READY && day_valid(&b));

    CHECK(!work_step(&d,TUXEDO_TICKS-1) && !day_tuxedo_claim(&d,NULL));
    CHECK(work_step(&d,1) && d.tuxedo.phase == WORK_READY && !work_step(&d,INT_MAX));
    CHECK(!day_away(&d,SQUIDWARD) && !day_working(&d,SQUIDWARD) && !day_tuxedo_running(&d));
    CHECK(day_tuxedo_offered(&d) && !day_tuxedo_start(&d) && !d.outfits && day_valid(&d));

    // A full wallet keeps the pickup, tuxedo included.
    const int coins = d.kitchen.coins, xp = d.kitchen.xp, jelly = d.jelly;
    Payout paid = {0};
    d.kitchen.coins = INT_MAX;
    CHECK(!day_tuxedo_claim(&d,&paid) && !paid.coins && d.tuxedo.phase == WORK_READY && !d.outfits);
    d.kitchen.coins = coins;
    CHECK(day_tuxedo_claim(&d,&paid) && paid.coins == 65 && paid.xp == 14 && !paid.jelly);
    CHECK(d.kitchen.coins == coins+65 && d.kitchen.xp == xp+14 && d.jelly == jelly);
    CHECK(d.outfits == 1u << OUTFIT_TUXEDO && outfit_worn(&d,SQUIDWARD) == -1 && day_valid(&d));
    // Once per town.
    CHECK(!day_tuxedo_claim(&d,NULL) && !day_tuxedo_offered(&d) && !day_tuxedo_start(&d));
    CHECK(lists(&d,SQUIDWARD,OUTFIT_TUXEDO,-1) && day_work_start(&d,SQUIDWARD) && day_valid(&d));

    // He finds it even if something else has given him one by then, but only this once.
    b = street();
    CHECK(day_tuxedo_start(&b) && day_work_enter(&b,SQUIDWARD) && outfit_earn(&b,OUTFIT_TUXEDO) && day_valid(&b));
    CHECK(day_tuxedo_offered(&b) && work_step(&b,TUXEDO_TICKS) && day_tuxedo_claim(&b,NULL) && !day_tuxedo_offered(&b));
}

// While he's busy with one thing, nobody can send him to another.
static bool can_start(FirstDay d, int job)
{
    switch (job) {
    case 0: return day_work_start(&d,SQUIDWARD);
    case 1: return day_school_start(&d,COMPLAINT,0);
    case 2: return day_tiki_visit_for(&d,SQUIDWARD);
    case 3: return day_lagoon_visit(&d,SQUIDWARD);
    default: return day_tuxedo_start(&d);
    }
}

static void conflicts(void)
{
    FirstDay d = street();
    d.kitchen.xp = 800;
    d.fishing_seed = d.fishing_done = 1;
    d.sectors = 0xffff;
    d.lots[NET_LOT] = (Cell){10,9};
    d.lots[FIELDS_LOT] = (Cell){16,5};
    d.lots[TICKI_LOT] = (Cell){16,6};
    d.lots[LAGOON_LOT] = (Cell){16,7};
    d.lots[SANDY_LOT] = (Cell){17,4};
    d.lots[SCHOOL_LOT] = (Cell){20,1};
    d.lots[PUFF_LOT] = (Cell){24,1};
    CHECK(day_valid(&d));
    enum { TUXEDO = 4, JOBS };
    for (int job = 0; job < JOBS; ++job) CHECK(can_start(d,job));

    FirstDay b = d;
    CHECK(day_tuxedo_start(&b));
    for (int phase = 0; phase < 3; ++phase) { // On his way, searching, and with the pickup waiting
        if (phase == 1) CHECK(day_work_enter(&b,SQUIDWARD));
        if (phase == 2) CHECK(work_step(&b,TUXEDO_TICKS));
        for (int job = 0; job < JOBS; ++job) CHECK(!can_start(b,job));
        CHECK(day_valid(&b));
        FirstDay other = b;
        CHECK(day_work_start(&other,SPONGEBOB) && day_valid(&other));
    }
    CHECK(day_tuxedo_claim(&b,NULL));
    for (int job = 0; job < TUXEDO; ++job) CHECK(can_start(b,job));

    b = d;
    CHECK(day_work_start(&b,SQUIDWARD) && !can_start(b,TUXEDO));
    CHECK(work_step(&b,work_duration(SQUIDWARD)) && !can_start(b,TUXEDO));
    CHECK(day_work_claim(&b,SQUIDWARD,NULL) && day_work_cooldown(&b,SQUIDWARD,false) && can_start(b,TUXEDO));
    b = d;
    CHECK(day_school_start(&b,COMPLAINT,0) && !can_start(b,TUXEDO));
    b = d;
    CHECK(day_tiki_visit_for(&b,SQUIDWARD) && !can_start(b,TUXEDO));
    b = d;
    CHECK(day_lagoon_visit(&b,SQUIDWARD) && !can_start(b,TUXEDO));
    b = d;
    b.visits[SQUIDWARD] = -1;
    CHECK(day_valid(&b) && !can_start(b,TUXEDO));

    // Two of them at once can't come from the game, so a file with both is refused.
    b = d;
    CHECK(day_work_start(&b,SQUIDWARD));
    b.tuxedo = (IndoorJob){WORK_GOING,0};
    CHECK(!day_valid(&b));
    for (int phase = WORK_GOING; phase <= WORK_READY; ++phase) {
        const IndoorJob job = {phase,phase == WORK_INSIDE};
        if (phase == WORK_OUTSIDE) continue;
        for (int trip = 1; trip < TUXEDO; ++trip) {
            b = d;
            CHECK(trip == 1 ? day_school_start(&b,COMPLAINT,0) : trip == 2 ? day_tiki_visit_for(&b,SQUIDWARD) :
                  day_lagoon_visit(&b,SQUIDWARD));
            CHECK(day_valid(&b));
            b.tuxedo = job;
            CHECK(!day_valid(&b));
        }
    }
}

// The search can bring the level that Abrasive waits for.
static void both(void)
{
    FirstDay d = street(), back;
    static uint8_t data[DAY_SAVE_BYTES];
    d.kitchen.xp = abrasive_xp()-1;
    CHECK(!outfits_step(&d) && day_tuxedo_start(&d) && day_work_enter(&d,SQUIDWARD) && work_step(&d,TUXEDO_TICKS));
    CHECK(day_tuxedo_claim(&d,NULL) && outfits_step(&d));
    CHECK(d.outfits == (1u << OUTFIT_ABRASIVE | 1u << OUTFIT_TUXEDO) && !d.outfits_worn);
    CHECK(outfit_wear(&d,SPONGEBOB,OUTFIT_ABRASIVE) && outfit_wear(&d,SQUIDWARD,OUTFIT_TUXEDO));
    CHECK(day_decode(&back,data,day_encode(&d,data)) && !outfits_step(&back) && !day_tuxedo_offered(&back));
    CHECK(outfit_worn(&back,SPONGEBOB) == OUTFIT_ABRASIVE && outfit_worn(&back,SQUIDWARD) == OUTFIT_TUXEDO);
}

/* ---- files --------------------------------------------------------------------- */

static void saves(void)
{
    static uint8_t plain[DAY_SAVE_BYTES], data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES+1], again[DAY_SAVE_BYTES];
    FirstDay d, back, keep;
    day_init(&d);
    size_t image = day_encode(&d,plain);
    CHECK(image && image <= DAY_IMAGE_BYTES && memcmp(plain,"BBF",3));
    CHECK(outfit_earn(&d,OUTFIT_ABRASIVE) && outfit_earn(&d,OUTFIT_TUXEDO) && outfit_wear(&d,SQUIDWARD,OUTFIT_TUXEDO));
    const size_t size = day_encode(&d,data), part = 8+image+4;
    CHECK(size == part+8+8+4 && !memcmp(data,"BBF1",4) && get32(data+4) == image);
    CHECK(!memcmp(data+8,plain,image) && get32(data+part-4) == 1 && !memcmp(data+part,"OUTF",4) && get32(data+part+4) == 8);
    CHECK(day_decode(&back,data,size) && back.outfits == d.outfits && back.outfits_worn == d.outfits_worn);
    CHECK(day_encode(&back,again) == size && !memcmp(again,data,size));
    // The outfits are all that tells the two towns apart.
    back.outfits = back.outfits_worn = 0;
    CHECK(day_encode(&back,again) == image && !memcmp(again,plain,image));

    // No single wrong byte and no shorter or longer file gets through, and the town in memory stays.
    memset(&keep,0,sizeof keep);
    strcpy(keep.name,"keep");
    for (size_t i = 0; i < size; ++i) {
        memcpy(bad,data,size);
        bad[i] ^= 1u << (i%8);
        CHECK(!day_decode(&keep,bad,size) && !strcmp(keep.name,"keep"));
    }
    for (size_t n = 0; n < size; ++n) CHECK(!day_decode(&keep,data,n));
    memcpy(bad,data,size);
    bad[size] = 0;
    CHECK(!day_decode(&keep,bad,size+1));

    // Signed again, each field of the wrapper still has to make sense.
    const struct { size_t at; uint32_t value; } wrong[] = {
        {4,0}, {4,(uint32_t)image-1}, {4,(uint32_t)image+1}, {4,UINT32_MAX},
        {part-4,0}, {part-4,2}, {part-4,UINT32_MAX},
        {part,get32((const uint8_t *)"OUTG")}, {part,get32((const uint8_t *)"BBF1")},
        {part+4,0}, {part+4,7}, {part+4,9}, {part+4,UINT32_MAX},
        {part+8,0}, {part+8,UINT32_C(1) << OUTFIT_COUNT}, {part+8,UINT32_C(1) << OUTFIT_ABRASIVE},
        {part+12,UINT32_C(1) << OUTFIT_MUMMY}
    };
    for (size_t i = 0; i < sizeof wrong/sizeof *wrong; ++i) {
        memcpy(bad,data,size);
        put32(bad+wrong[i].at,wrong[i].value);
        sign(bad,size);
        CHECK(!day_decode(&keep,bad,size) && !strcmp(keep.name,"keep"));
    }
    // The same part twice, and a wrapper inside a wrapper.
    memcpy(bad,data,size-4);
    memcpy(bad+size-4,data+part,16);
    put32(bad+part-4,2);
    sign(bad,size+16);
    CHECK(!day_decode(&keep,bad,size+16));
    memcpy(bad,"BBF1",4);
    put32(bad+4,(uint32_t)size);
    memcpy(bad+8,data,size);
    put32(bad+8+size,1);
    memcpy(bad+8+size+4,data+part,16);
    sign(bad,8+size+4+16+4);
    CHECK(!day_decode(&keep,bad,8+size+4+16+4) && !strcmp(keep.name,"keep"));
    // An older image can be wrapped as well.
    memcpy(bad,data,size);
    CHECK(day_decode(&back,bad,size));
}

static void search_saves(void)
{
    static uint8_t plain[DAY_SAVE_BYTES], data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    FirstDay d = street(), back, keep;
    memset(&keep,0,sizeof keep);
    strcpy(keep.name,"keep");
    const size_t image = day_encode(&d,plain), part = 8+image+4, size = part+8+8+4;
    CHECK(image && memcmp(plain,"BBF",3));
    const IndoorJob good[] = {
        {WORK_GOING,0}, {WORK_GOING,TRIP_LIMIT-1}, {WORK_INSIDE,TUXEDO_TICKS}, {WORK_INSIDE,1}, {WORK_READY,0}
    };
    for (size_t i = 0; i < sizeof good/sizeof *good; ++i) {
        d.tuxedo = good[i];
        CHECK(day_encode(&d,data) == size && !memcmp(data,"BBF1",4) && !memcmp(data+8,plain,image));
        CHECK(get32(data+part-4) == 1 && !memcmp(data+part,"TUXE",4) && get32(data+part+4) == 8);
        CHECK(day_decode(&back,data,size) && back.tuxedo.phase == good[i].phase && back.tuxedo.ticks == good[i].ticks);
        CHECK(day_encode(&back,again) == size && !memcmp(again,data,size));
        // Nothing is left of it afterwards.
        back.tuxedo = (IndoorJob){0};
        CHECK(day_encode(&back,again) == image && !memcmp(again,plain,image));
    }
    const struct { uint32_t phase, ticks; } wrong[] = {
        {WORK_IDLE,0}, {WORK_IDLE,1}, {WORK_GOING,TRIP_LIMIT}, {WORK_GOING,UINT32_MAX}, {WORK_INSIDE,0},
        {WORK_INSIDE,TUXEDO_TICKS+1}, {WORK_INSIDE,UINT32_MAX}, {WORK_READY,1}, {WORK_OUTSIDE,1},
        {WORK_SPAR_GOING,0}, {WORK_SPAR,1}, {WORK_SPAR_READY,0}, {WORK_SPAR_READY+1,0}, {UINT32_MAX,0}
    };
    for (size_t i = 0; i < sizeof wrong/sizeof *wrong; ++i) {
        memcpy(bad,data,size);
        put32(bad+part+8,wrong[i].phase);
        put32(bad+part+12,wrong[i].ticks);
        sign(bad,size);
        CHECK(!day_decode(&keep,bad,size) && !strcmp(keep.name,"keep"));
    }
    // Squidward has to live there.
    day_init(&back);
    const size_t early = day_encode(&back,again);
    memcpy(bad,"BBF1",4);
    put32(bad+4,(uint32_t)early);
    memcpy(bad+8,again,early);
    memcpy(bad+8+early,data+part-4,4+16);
    sign(bad,8+early+4+16+4);
    CHECK(!day_decode(&keep,bad,8+early+4+16+4));

    // Together with outfits, in the order of the table only.
    d.tuxedo = (IndoorJob){WORK_INSIDE,77};
    CHECK(outfit_earn(&d,OUTFIT_ABRASIVE) && day_encode(&d,data) == size+16 && get32(data+part-4) == 2);
    CHECK(!memcmp(data+part,"OUTF",4) && !memcmp(data+part+16,"TUXE",4));
    CHECK(day_decode(&back,data,size+16) && back.tuxedo.ticks == 77 && back.outfits == d.outfits);
    memcpy(bad,data,size+16);
    memcpy(bad+part,data+part+16,16);
    memcpy(bad+part+16,data+part,16);
    sign(bad,size+16);
    CHECK(!day_decode(&keep,bad,size+16) && !strcmp(keep.name,"keep"));
}

// A town that has grown past the old border keeps the parts inside its own format.
static void city_town(void)
{
    remove(path);
    FirstDay d = street(), back;
    d.sectors = 0xffff;
    d.kitchen.coins = 100000;
    d.kitchen.xp = abrasive_xp();
    CHECK(day_save_slot(&d,path,true));
    City *city = NULL;
    CityQuote land;
    CHECK(city_slot_load(&city,path,7) && city_attach(city,&d));
    CHECK(city_quote(city,(Cell){-1,1},&land) && city_purchase(city,land) && city_slot_save(city,path));
    char magic[2][4];
    size_t size[2];
    for (int i = 0; i < 2; ++i) {
        FILE *f = fopen(path,"rb");
        CHECK(f && fread(magic[i],1,4,f) == 4 && !fseek(f,0,SEEK_END));
        size[i] = (size_t)ftell(f);
        CHECK(!fclose(f) && !memcmp(magic[i],"BBC",3));
        if (i) break;
        CHECK(outfits_step(&d) && outfit_wear(&d,SPONGEBOB,OUTFIT_ABRASIVE));
        CHECK(day_tuxedo_start(&d) && day_work_enter(&d,SQUIDWARD) && !work_step(&d,100));
        CHECK(city_slot_save(city,path));
    }
    CHECK(!memcmp(magic[0],magic[1],4) && size[1] == size[0]+8+4+2*16+4);
    city_free(city);
    city = NULL;
    CHECK(city_slot_summary(&back,path) && back.outfits == 1u << OUTFIT_ABRASIVE);
    CHECK(city_slot_load(&city,path,7) && city_attach(city,&back));
    CHECK(outfit_worn(&back,SPONGEBOB) == OUTFIT_ABRASIVE && back.tuxedo.ticks == TUXEDO_TICKS-100);
    // Taken off, searched and claimed, only the outfits themselves are left in the file.
    CHECK(work_step(&back,TUXEDO_TICKS) && day_tuxedo_claim(&back,NULL) && outfit_wear(&back,SPONGEBOB,-1));
    CHECK(city_slot_save(city,path));
    city_free(city);
    CHECK(city_slot_summary(&d,path) && d.outfits == (1u << OUTFIT_ABRASIVE | 1u << OUTFIT_TUXEDO) && !d.outfits_worn);
    CHECK(!d.tuxedo.phase && !remove(path));
}

static void slots(void)
{
    remove(path);
    FirstDay d, back;
    day_init(&d);
    CHECK(outfit_earn(&d,OUTFIT_SKELETON) && outfit_wear(&d,SPONGEBOB,OUTFIT_SKELETON));
    CHECK(day_save_slot(&d,path,true) && day_read_file(&back,path) == STORY_SAVED);
    CHECK(outfit_worn(&back,SPONGEBOB) == OUTFIT_SKELETON);
    uint64_t revision = 0;
    CHECK(city_slot_inspect(&back,path,&revision) == STORY_SAVED && outfit_worn(&back,SPONGEBOB) == OUTFIT_SKELETON);
    // The live session keeps working on its own copy, and the next file carries the change.
    City *city = NULL;
    CHECK(city_slot_load(&city,path,7) && city_attach(city,&d) && outfit_worn(&d,SPONGEBOB) == OUTFIT_SKELETON);
    CHECK(outfit_earn(&d,OUTFIT_MUMMY) && outfit_wear(&d,SPONGEBOB,-1) && city_slot_save(city,path));
    city_free(city);
    CHECK(city_slot_summary(&back,path) && outfit_owned(&back,OUTFIT_MUMMY) && outfit_worn(&back,SPONGEBOB) == -1);
    CHECK(!remove(path));
}

int main(void)
{
    rules();
    earning();
    search();
    conflicts();
    both();
    saves();
    search_saves();
    slots();
    city_town();
    puts("Outfits and save parts passed.");
    return 0;
}
