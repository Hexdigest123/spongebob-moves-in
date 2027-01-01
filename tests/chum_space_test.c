/* HEX-788: exercise the part writers with their exact caller-supplied room,
 * including the canonical write made before the restored town is validated. */
#include "dish_town.h"
#include "core/preferences.h"
#include "core/day_parts.c"

static const int diners[] = {PLANKTON, BOT_RED, BOT_GREEN, BOT_BLUE};
static const int slots[] = {25,26,34,35,36,37,39,41};
static uint8_t bytes[DAY_SAVE_BYTES], copy[DAY_SAVE_BYTES];
static const char file[] = "chum-space-test.town";

// Before longer recipes are learned, Fries can outlast the entire old menu.
static FirstDay early(void)
{
    FirstDay d;
    Town town;
    day_init(&d);
    d.sectors = 0xffff;
    d.kitchen.coins = 50000;
    d.kitchen.xp = 2325;
    CHECK(day_town(&d,&town) && day_build(&d,&town,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&town,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&town,(Object){BAKERY,20,9}) && day_clear(&d,(Cell){26,9},0));
    const int sites[] = {MOAI, ROCK_HOME, NET_STORE, CHUM_BUCKET, CHUMINATOR, MARKET};
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) put(&d,sites[i]);
    d.chum_made = d.chum_served = d.lab_done = d.work_done[PLANKTON] = 1;
    d.wishes[PLANKTON].served = 1;
    put(&d,WORKSHOP);
    CHECK(day_valid(&d) && day_wish_wait_limit(&d,PAPRIKA) == 10890);
    CHECK(day_wish_wait_limit(&d,FOOD_COUNT) == 14490);
    return d;
}

static void menu(void)
{
    int jobs = 0, wishes = 0;
    for (int i = 0; i < JOB_COUNT; ++i) {
        bool used = false;
        for (int f = PAPRIKA; f <= CHUM_FRIES; ++f)
            if (recipes[f].station == job_station(i)) used = true;
        if (used) {
            CHECK(jobs < 8 && i < STORY_JOBS && i == slots[jobs]);
            ++jobs;
        }
    }
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        bool diner = i == PLANKTON || i == BOT_RED || i == BOT_GREEN || i == BOT_BLUE;
        CHECK(chum_diner(i) == diner && !chum_product(first_meal(i)));
        for (int f = PAPRIKA; f <= CHUM_FRIES; ++f)
            CHECK(unit_accepts_food(resident_unit(i),f) == (diner && (f == CHUM_SHAKE || f == CHUM_FRIES)));
        wishes += diner;
    }
    CHECK(jobs == CHUM_JOB_LIMIT && wishes == CHUM_DINERS);
}

static void room(const FirstDay *d, size_t (*write)(const FirstDay *, uint8_t *, size_t), size_t n)
{
    memset(bytes,0xa5,sizeof bytes);
    memcpy(copy,bytes,sizeof copy);
    CHECK(write(d,bytes,0) == SIZE_MAX && write(d,bytes,n-1) == SIZE_MAX);
    CHECK(!memcmp(bytes,copy,sizeof bytes));
    CHECK(write(d,bytes,n) == n && !memcmp(bytes+n,copy+n,sizeof bytes-n));
}

static void round_trip(const FirstDay *d)
{
    FirstDay back;
    size_t n = day_encode(d,bytes);
    CHECK(n && day_decode(&back,bytes,n));
    CHECK(!memcmp(&d->kitchen,&back.kitchen,sizeof d->kitchen));
    CHECK(!memcmp(d->wishes,back.wishes,sizeof d->wishes));
    CHECK(day_encode(&back,copy) == n && !memcmp(bytes,copy,n));
}

static void add_jobs(FirstDay *d)
{
    const int foods[] = {PAPRIKA,PAPRIKA,CHUM_SLURRY,CHUM_GREASE,CHUM_SHAKE,CHUM_FRIES,PAPRIKA,CHUM_FRIES};
    for (int i = 0; i < 8; ++i) d->kitchen.jobs[slots[i]] = (Job){foods[i],i};
}

static void valid_lists(FirstDay d)
{
    CHECK(!write_chum(&d,NULL,0));
    d.kitchen.stock[PAPRIKA] = INT_MAX; // old inventory can exceed today's cap
    room(&d,write_chum,28);
    round_trip(&d);
    d.kitchen.stock[PAPRIKA] = 0;
    d.wishes[PLANKTON].wait = 10890;
    CHECK(!write_chum(&d,NULL,0));
    ++d.wishes[PLANKTON].wait;
    room(&d,write_chum,40);
    round_trip(&d);

    // Every combination of empty, wait alone, meal alone, and meal plus wait.
    const Wish variants[] = {{TOAST,10890,1}, {TOAST,10891,1}, {CHUM_FRIES,0,1}, {CHUM_SHAKE,14490,1}};
    for (int mask = 0; mask < 256; ++mask) {
        int count = 0;
        for (int i = 0; i < 4; ++i) {
            int choice = (mask >> (2*i)) & 3;
            d.wishes[diners[i]] = variants[choice];
            count += choice != 0;
        }
        FirstDay used = d;
        add_jobs(&used);
        size_t n = 28 + 12*(8 + count);
        room(&used,write_chum,n);
        CHECK(get32(bytes+20) == 8 && get32(bytes+120) == (unsigned)count);
        for (int i = 0; i < 8; ++i) CHECK(get_int(bytes+24+12*i) == slots[i]);
        int at = 124;
        for (int i = 0; i < 4; ++i) {
            if (!((mask >> (2*i)) & 3)) continue;
            Wish w = used.wishes[diners[i]];
            CHECK(get_int(bytes+at) == diners[i] && get_int(bytes+at+4) == w.food &&
                  get_int(bytes+at+8) == w.wait);
            at += 12;
        }
        CHECK((size_t)at == n && n <= 172);
        round_trip(&used);
    }
}

static void invalid_writer(FirstDay d)
{
    FirstDay keep = d, valid;
    day_init(&valid);
    remove(file);
    CHECK(day_save_slot(&valid,file,true));
    memset(bytes,0x6a,sizeof bytes);
    memcpy(copy,bytes,sizeof copy);
    CHECK(write_chum(&d,bytes,sizeof bytes) == SIZE_MAX);
    CHECK(!day_encode(&d,bytes) && !memcmp(bytes,copy,sizeof bytes));
    CHECK(!day_save_slot(&d,file,false));
    CHECK(!memcmp(&d,&keep,sizeof d));
    size_t n = day_encode(&valid,bytes);
    FILE *f = fopen(file,"rb");
    CHECK(n && f && fread(copy,1,sizeof copy,f) == n && feof(f) && !fclose(f));
    CHECK(!memcmp(bytes,copy,n) && !remove(file));
}

static void refused(const FirstDay *d, const uint8_t *part, size_t n)
{
    FirstDay back = *d;
    CHECK(!read_chum(&back,part,n) && !memcmp(&back,d,sizeof back));
}

// Valid framing and checksum. Even a load followed by an attempted replacement
// must leave the entire slot and the caller's town untouched.
static void bad_file(const FirstDay *prior, const uint8_t *part, size_t n)
{
    FirstDay back = *prior;
    size_t image = day_encode_image(prior,bytes);
    CHECK(image);
    memmove(bytes+8,bytes,image);
    memcpy(bytes,"BBF1",4);
    put32(bytes+4,(uint32_t)image);
    put32(bytes+8+image,1);
    memcpy(bytes+12+image,"CHUM",4);
    put32(bytes+16+image,(uint32_t)n);
    memcpy(bytes+20+image,part,n);
    size_t length = 24+image+n;
    put32(bytes+length-4,checksum(bytes,length-4));
    CHECK(!day_decode(&back,bytes,length) && !memcmp(&back,prior,sizeof back));
    FILE *f = fopen(file,"wb");
    CHECK(f && fwrite(bytes,1,length,f) == length && !fclose(f));
    uint64_t revision = 1;
    CHECK(city_slot_inspect(&back,file,&revision) == STORY_UNREADABLE && !revision);
    CHECK(!day_load(&back,file) && !memcmp(&back,prior,sizeof back));
    CHECK(!day_save_slot(prior,file,true) && !day_save_slot(prior,file,false));
    f = fopen(file,"rb");
    CHECK(f && fread(copy,1,sizeof copy,f) == length && feof(f) && !fclose(f));
    CHECK(!memcmp(bytes,copy,length) && !remove(file));
}

static void invalid_lists(FirstDay d)
{
    FirstDay full = d;
    add_jobs(&full);
    for (int i = 0; i < 4; ++i) full.wishes[diners[i]] = (Wish){TOAST,14430,1};
    uint8_t part[184];
    CHECK(write_chum(&full,part,sizeof part) == 172);
    Orders orders;
    FirstDay prior;
    CHECK(plan_chum(&full,&orders,&prior) == 172);
    FirstDay back = prior;
    CHECK(read_chum(&back,part,172) && !memcmp(&back,&full,sizeof back));
    for (size_t n = 0; n < 172; ++n) refused(&prior,part,n);
    part[172] = 0;
    refused(&prior,part,173);
    bad_file(&prior,part,171);
    bad_file(&prior,part,173);

    // Keep the total at or below 12 as well as trying 13. A single bound on
    // the combined count would accept 9+3 or 7+5 into the restoration pass.
    for (int extra = 0; extra < 2; ++extra) {
        uint8_t bad[184];
        memcpy(bad,part,120);
        put32(bad+20,9);
        memcpy(bad+120,part+108,12);
        put32(bad+132,3+extra);
        memcpy(bad+136,part+124,12*(3+extra));
        Words words = {bad+20,bad+172+12*extra,false};
        read_orders(&back,&words,CHUM_FRIES,CHUM_JOB_LIMIT,CHUM_DINERS);
        CHECK(words.bad && words.at == bad+20);
        refused(&prior,bad,172+12*extra);
        bad_file(&prior,bad,172+12*extra);
        int at = 24+12*(7+extra);
        memcpy(bad,part,at);
        put32(bad+20,7+extra);
        put32(bad+at,5);
        memcpy(bad+at+4,part+124,48);
        memcpy(bad+at+52,part+160,12);
        words = (Words){bad+20,bad+172+12*extra,false};
        read_orders(&back,&words,CHUM_FRIES,CHUM_JOB_LIMIT,CHUM_DINERS);
        CHECK(words.bad && words.at == bad+at);
        refused(&prior,bad,172+12*extra);
        bad_file(&prior,bad,172+12*extra);
    }

    // Bad projected state must fail even when the incoming counts fit.
    FirstDay bad = full;
    bad.kitchen.jobs[STORY_JOBS-1] = (Job){PAPRIKA,1};
    invalid_writer(bad);
    refused(&bad,part,172);
    bad = full;
    bad.wishes[RESIDENT_COUNT-1] = (Wish){TOAST,10891,1};
    invalid_writer(bad);
    refused(&bad,part,172);
    bad = d;
    bad.kitchen.jobs[JOB_COUNT-1] = (Job){CHUM_GREASE,0};
    invalid_writer(bad);
    bad = d;
    bad.wishes[DAVE].food = CHUM_FRIES;
    invalid_writer(bad);
    bad = d;
    bad.wishes[PLANKTON].food = PAPRIKA;
    invalid_writer(bad);
}

static void other_parts(void)
{
    FirstDay d = {0};
    d.outfits = 1;
    d.tuxedo.phase = WORK_READY;
    d.critic.done = 1;
    for (int i = 0; i < PRIZE_LIMIT; ++i) d.prizes[i].kind = BENCH;
    room(&d,write_outfits,OUTFITS_BYTES);
    d.outfit_wishes = resident_bit(SPONGEBOB);
    room(&d,write_outfits,OUTFITS_BYTES+OWNER_BYTES);
    room(&d,write_tuxedo,TUXEDO_BYTES);
    room(&d,write_critic,CRITIC_BYTES);
    room(&d,write_prizes,PRIZES_BYTES);
}

static void dishes(void)
{
    FirstDay d = dish_town();
    CHECK(!write_homes(&d,NULL,0));
    add_dish_homes(&d);
    room(&d,write_homes,HOMES_BYTES);
    CHECK(HOME_BYTES == 64 && HOMES_BYTES == 512 && DISH_BYTES == 1324);
    CHECK(IMAGE_AT + 4 + 4 STORY_PARTS(PART_BYTES) == 7240);
    for (int f = FIRST_DISH; f <= SAILORS_SURPRISE; ++f) CHECK(dish_learn(&d,f));
    // A real town with more jobs and waits than the CHUM limits, including
    // a long wait at the last resident and a CHUM meal with a DISH wait.
    d.extra_freezers = FREEZER_COUNT-1;
    for (int i = 0; i < FREEZER_COUNT; ++i) d.kitchen.jobs[job_slot(FREEZER,i)] = (Job){LEMON_GELATO,1};
    for (int i = 0; i < 2; ++i) d.kitchen.jobs[job_slot(JUICER,i)] = (Job){WANNANANA,0};
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        d.wishes[i].served += 1;
        d.wishes[i].wait = meal_fullness(TOMATO_BISQUE);
    }
    d.wishes[PLANKTON].food = KRABBY_KLONE;
    d.wishes[BOT_BLUE].food = CHUM_SHAKE;
    add_jobs(&d);
    CHECK(day_valid(&d));
    round_trip(&d);
    FirstDay prior;
    Orders orders;
    CHECK(plan_chum(&d,&orders,&prior) == 28+9*12);
    room(&prior,write_dishes,4*(1+DISH_COUNT+2)+8+12*(9+RESIDENT_COUNT));

    // Exercise every possible index at the codec boundary, independently
    // of which stations and diets are currently unlocked in the game.
    for (int i = 0; i < STORY_JOBS; ++i) prior.kitchen.jobs[i] = (Job){TOMATO_BISQUE,i};
    FirstDay image = dishes_hidden(&prior);
    room(&prior,write_dishes,DISH_BYTES);
    CHECK(get32(bytes+4*(1+DISH_COUNT)) == STORY_JOBS);
    CHECK(get32(bytes+4*(2+DISH_COUNT)+12*STORY_JOBS) == RESIDENT_COUNT);
    CHECK(read_dishes(&image,bytes,DISH_BYTES));
    CHECK(!memcmp(image.kitchen.jobs,prior.kitchen.jobs,sizeof image.kitchen.jobs));
    CHECK(!memcmp(image.wishes,prior.wishes,sizeof image.wishes));
}

int main(void)
{
    menu();
    FirstDay d = early();
    valid_lists(d);
    invalid_lists(d);
    other_parts();
    dishes();
    printf("CHUM: 8 jobs + 4 diners, 256 projections. DISH: %d jobs + %d wishes, %d bytes.\n",
           STORY_JOBS,RESIDENT_COUNT,DISH_BYTES);
}
