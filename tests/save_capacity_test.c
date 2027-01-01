/* Fill BBF1 to its limit without enabling any future part in the game. */
#include "core/city.h"
#include "core/day_codec.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { PAD = DAY_PART_BYTES - 24, CITY_HEADER = 44 };
static size_t requested;

static size_t write_padding(const FirstDay *day, uint8_t *p, size_t room)
{
    CHECK(day && room == PAD);
    if (requested > room) return SIZE_MAX;
    memset(p,0,requested);
    return requested;
}

static bool read_padding(FirstDay *day, const uint8_t *p, size_t n)
{
    // Both loading and diagnosing a later wrapper must start from the real
    // BBEF image. An empty scratch town would lose this conversation.
    CHECK(day && day->newcomer_line[0] == LINES_DONE && n);
    for (size_t i = 0; i < n; ++i) if (p[i]) return false;
    return true;
}

// Use the real codec with one synthetic row, including when called by the file APIs.
#define DAY_PARTS(X) X("TEST", padding, PAD)
#include "core/day_parts.c"

static FirstDay day, back;
static uint8_t data[DAY_SAVE_BYTES + 128], copy[sizeof data];
static const char file[] = "save-capacity-test.town";

static void check_writers(void)
{
    static const DayPart real[] = { STORY_PARTS(PART_ROW) };
    CHECK(DAY_IMAGE_BYTES == 6915 && DAY_PART_BYTES == 16384 && DAY_SAVE_BYTES == 23299);
    FirstDay d = {0};
    CHECK(IMAGE_AT + 4 + 4 STORY_PARTS(PART_BYTES) == 8248);
    for (size_t i = 0; i < sizeof real / sizeof *real; ++i) CHECK(real[i].write(&d,data,0) == 0);
    CHECK(4 * SNOW_FIELDS == 104);
    d.snow.step = 1;
    d.outfits = 1;
    CHECK(write_outfits(&d,data,7) == SIZE_MAX && write_outfits(&d,data,8) == 8);
    d.usual_wish[SPONGEBOB] = SALAD+1;
    // A one-byte shortage must leave even the first job untouched.
    for (int n = 1; n <= OUTFIT_JOB_COUNT; ++n) {
        d.outfit_jobs[OUTFIT_JOB_COUNT-n] = (IndoorJob){WORK_IDLE,1};
        size_t bytes = n * OUTFIT_JOB_BYTES;
        memset(data,0xab,sizeof data);
        memcpy(copy,data,sizeof data);
        CHECK(write_outfit_jobs(&d,data,bytes-1) == SIZE_MAX && !memcmp(data,copy,sizeof data));
        CHECK(write_outfit_jobs(&d,data,bytes) == bytes && data[bytes] == 0xab);
    }
    d.tuxedo.phase = WORK_READY;
    d.critic.done = 1;
    for (int i = 0; i < PRIZE_LIMIT; ++i) d.prizes[i].kind = WINTER_PLANT_2;
    d.season.id = SEASON_WINTER;
    d.season.credited_until = 1;
    for (int id = 1; id < SEASON_COUNT; ++id)
        for (int key = 0; key < SEASON_DUES; ++key)
            d.season.owed[id][key] = key == SEASON_LOAD ? 65536 : 1;
    for (size_t i = 0; i < sizeof real / sizeof *real; ++i) {
        size_t n = real[i].write(&d,data,real[i].maximum);
        CHECK(n && n <= real[i].maximum);
        memset(data,0xab,sizeof data);
        memcpy(copy,data,sizeof data);
        CHECK(real[i].write(&d,data,n-1) == SIZE_MAX && !memcmp(data,copy,sizeof data));
        CHECK(real[i].write(&d,data,n) == n && data[n] == 0xab);
    }
    d.season.owed[1][SEASON_TASK_PAY] = 65536;
    CHECK(write_season(&d,data,sizeof data) == SIZE_MAX);
}

static size_t fetch(void)
{
    FILE *f = fopen(file,"rb");
    CHECK(f);
    size_t n = fread(data,1,sizeof data,f);
    CHECK(n && feof(f) && !fclose(f));
    return n;
}

// Make a checksummed oversize file. The inner Story may start after a City header.
static void too_big(size_t n, size_t at)
{
    uint8_t *story = data + at;
    size_t size = DAY_SAVE_BYTES + 1;
    CHECK(get32(story+4) == DAY_IMAGE_BYTES);
    memmove(story+size,story+size-1,n-at-DAY_SAVE_BYTES);
    put32(story+DAY_IMAGE_BYTES+16,PAD+1);
    story[size-5] = 0;
    put32(story+size-4,checksum(story,size-4));
    if (at) {
        put32(data+4,(uint32_t)size);
        put32(data+n-3,checksum(data,n-3));
    }
    FILE *f = fopen(file,"wb");
    CHECK(f && fwrite(data,1,n+1,f) == n+1 && !fclose(f));
    memcpy(copy,data,n+1);
    FirstDay keep;
    memcpy(&keep,&back,sizeof keep);
    City *city = NULL;
    uint64_t revision = 1;
    CHECK(!day_decode(&back,story,size) && !day_load(&back,file));
    CHECK(!city_load(&city,file,7) && !city_slot_load(&city,file,7) && !city);
    CHECK(city_slot_inspect(&back,file,&revision) == STORY_UNREADABLE && !revision);
    CHECK(!memcmp(&keep,&back,sizeof back) && !day_save_slot(&day,file,false));
    CHECK(fetch() == n+1 && !memcmp(data,copy,n+1));

    // Same oversized envelope, now a valid TEST followed by a
    // genuinely later record. Neither version is loadable or replaceable.
    uint8_t original[sizeof data];
    memcpy(original,data,n+1);
    put32(story+DAY_IMAGE_BYTES+8,2);
    put32(story+DAY_IMAGE_BYTES+16,PAD-8);
    memcpy(story+size-13,"NEXT\1\0\0\0x",9);
    put32(story+size-4,checksum(story,size-4));
    if (at) put32(data+n-3,checksum(data,n-3));
    f = fopen(file,"wb");
    CHECK(f && fwrite(data,1,n+1,f) == n+1 && !fclose(f));
    memcpy(copy,data,n+1);
    bool newer = false;
    CHECK(city_slot_preview(&back,file,&revision,&newer) == STORY_UNREADABLE && !revision);
    CHECK(newer == (!at || !memcmp(data,"BBC2",4))); // BBC1 isn't a live slot.
    CHECK(!city_slot_load(&city,file,7) && !city && !day_save_slot(&day,file,false));
    CHECK(fetch() == n+1 && !memcmp(data,copy,n+1));
    // The caller also checks replacement of the oversized known part.
    f = fopen(file,"wb");
    CHECK(f && fwrite(original,1,n+1,f) == n+1 && !fclose(f));
}

static void files(size_t size)
{
    remove(file);
    CHECK(day_save_slot(&day,file,true) && day_save_slot(&day,file,false));
    CHECK(fetch() == size && day_load(&back,file));
    CHECK(day_encode(&back,copy) == size && !memcmp(data,copy,size));
    City *city = NULL;
    CHECK(city_slot_summary(&back,file) && city_slot_load(&city,file,7));
    CHECK(city_attach(city,&back) && city_slot_update(city,file));
    CHECK(fetch() == size);
    if (size == DAY_SAVE_BYTES) {
        too_big(size,0);
        CHECK(!city_slot_update(city,file));
        CHECK(day_encode(&day,copy) == size);
    }
    city_free(city);
    CHECK(!remove(file));
    for (int live = 0; live <= 1; ++live) {
        city = city_import(&day,7);
        CHECK(city && (!live || city_attach(city,&day)));
        CHECK(city_save(city,file));
        CHECK(live ? city_slot_load(&city,file,7) : city_load(&city,file,7));
        if (live) {
            CHECK(city_slot_summary(&back,file));
            CHECK(city_attach(city,&back) && city_slot_update(city,file));
        } else CHECK(city_save(city,file));
        size_t n = fetch();
        CHECK(!memcmp(data,live ? "BBC2" : "BBC1",4) && get32(data+4) == size);
        CHECK(n >= CITY_HEADER+size+4 && !memcmp(data+CITY_HEADER,copy,size));
        if (size == DAY_SAVE_BYTES) {
            too_big(n,CITY_HEADER);
            CHECK(!(live ? city_slot_update(city,file) : city_save(city,file)));
        }
        city_free(city);
        CHECK(!remove(file));
        CHECK(day_encode(&day,copy) == size);
    }
}

int main(void)
{
    check_writers();
    day_init(&day);
    Town town;
    CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    day.harvests = 63;
    day.kitchen.coins = 20000;
    day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,20,21}) && day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}));
    day.newcomer_line[0] = LINES_DONE;
    CHECK(day_encode(&day,data) == 6915 && !memcmp(data,"BBEF",4));
    CHECK(day_encode_image(&day,copy) == 6915 && !memcmp(data,copy,6915));
    for (requested = PAD-1; requested <= PAD; ++requested) {
        size_t n = DAY_IMAGE_BYTES + 24 + requested;
        data[n] = 0xcd;
        CHECK(day_encode(&day,data) == n && data[n] == 0xcd);
        CHECK(day_decode(&back,data,n));
        files(n);
    }
    CHECK(requested == PAD+1 && !day_encode(&day,data) && !day_save(&day,file));
    remove("save-capacity-test.town.lck");
    return 0;
}
