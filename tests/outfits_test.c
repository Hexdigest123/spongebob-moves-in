/* HEX-279: outfits, and the optional parts that a Story save can carry. */
#include "core/city.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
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
    saves();
    slots();
    puts("Outfits and save parts passed.");
    return 0;
}
