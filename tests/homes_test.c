/* HEX-146 and HEX-295: Kevin opens his stand after 25 catches, and Reg guards
 * the Salty Spitoon. Theirs are the first homes that a save keeps in the HOME
 * part, and the first on the second page of the lists. For the residents who
 * follow, most of this only takes another row in the two tables. */
#include "editor.h"
#include "ui/widgets.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/preferences.h"
#include "core/prizes.h"
#include "core/quests.h"
#include "core/streets.h"
#include "render/encounters.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#define REJECT(day, field, value) do { \
    FirstDay bad = (day); bad.field = (value); CHECK(!day_valid(&bad)); \
} while (0)

// Reach card_hint, which has no other way out than the pixels of a card.
#include "ui/neighborhood.c"

// Buildings.csv, Units.csv and Tasks.csv. Prices are ten times those in jelly.
static const struct {
    int who, lot, kind, price, coins, xp, first;
    int build, rent_every, shift; // minutes
    int work; // the phase of their job, indoors or out
    Payout rent, pay;
    const char *name, *job, *started;
} homes[] = {
    {KEVIN,KEVIN_LOT,JELLY_STAND,80000,10,10,SALAD,10,8*60,1,WORK_OUTSIDE,{60,5,0},{6,3,0},
     "Kevin","Sell ointment","Kevin is heading to his stand to sell ointment."},
    {REG,REG_LOT,SALTY_SPITOON,28000,0,10,BURGER,10,12*60,90,WORK_OUTSIDE,{70,6,0},{85,26,0},
     "Reg","Keep out the weenies","Reg is heading to the Salty Spitoon to keep out the weenies."}
};
enum { HOMES = sizeof homes/sizeof *homes, MINUTE = 60*SIM_HZ };

// Wishtables.csv 18 and 21, with a dish the desktop town knows for each one it doesn't.
static const struct { int who, food; unsigned weight; } wishes[] = {
    {KEVIN,SALAD,999999}, {KEVIN,JELLY_PATTY,999999}, {KEVIN,JELLIED_TOAST,999999}, {KEVIN,ORANGE_JUICE,999999},
    {KEVIN,ORANGE_NUT,999999}, {KEVIN,SEA_SALT,999999}, {KEVIN,SALTY_BANANA,999999}, {KEVIN,BANANA_BREAD,999999},
    {KEVIN,TOAST,10},
    {REG,BURGER,999999}, {REG,KELP_FRIES,999999}, {REG,JELLY_PATTY,999999}, {REG,SALTY_BANANA,999999},
    {REG,BANANA_BREAD,999999}, {REG,TOAST,10}
};
enum { WISHES = sizeof wishes/sizeof *wishes };

static const char path[] = "homes-test.town1";
// As in prizes_test.c, register a fixture decoration only in this test binary.
const bool prize_kinds[MAX_KINDS] = {[BENCH]=true};

static int build_time(int i) { return homes[i].build*MINUTE; }
static int rent_time(int i) { return homes[i].rent_every*MINUTE; }
static int shift_time(int i) { return homes[i].shift*MINUTE; }
static int elsewhere(int i) { return homes[i].work == WORK_OUTSIDE ? WORK_INSIDE : WORK_OUTSIDE; }
static int rent_left(const FirstDay *d, int i) { return d->household_rent[homes[i].who-FRANK]; }

static int level_start(int level)
{
    int xp = 0;
    while (town_level(xp).number < level) ++xp;
    return xp;
}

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

static uint64_t get64(const uint8_t *p)
{
    return get32(p) | (uint64_t)get32(p+4) << 32;
}

static void sign(uint8_t *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size-4; ++i) hash = (hash ^ data[i])*16777619u;
    put32(data+size-4,hash);
}

/* ---- towns --------------------------------------------------------------- */

static void add(FirstDay *d, const Object *sites, int count)
{
    Town t;
    CHECK(day_town(d,&t));
    for (int i = 0; i < count; ++i) CHECK(day_build(d,&t,sites[i]));
}

// The opening minutes and the first neighbors.
static FirstDay opening_town(void)
{
    static const Object sites[] = {{MOAI,10,1}, {ROCK_HOME,15,1}, {NET_STORE,12,5}};
    FirstDay d;
    Town t;
    day_init(&d);
    d.sectors = 0xffff;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.coins = 20000;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    add(&d,&(Object){BAKERY,20,9},1);
    CHECK(day_clear(&d,(Cell){26,9},0));
    add(&d,sites,sizeof sites/sizeof *sites);
    return d;
}

// Everybody who came before Kevin.
static FirstDay full_town(void)
{
    static const Object sites[] = {
        {JUDY_HOME,24,13}, {HARRY_HOME,26,13}, {JAIL,9,9}, {GOO_SIGN,16,4}, {CINEMA,23,17}, {TREEDOME,18,0},
        {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9}, {PUFF_HOME,0,16},
        {MUSEUM,0,20}, {CHUM_BUCKET,0,29}, {FLOWER_SHOP,31,0},
        {FRANK_HOME,20,29}, {MARTHA_HOME,24,29}, {TOMMY_HOME,28,29}, {BILL_HOME,8,33}, {HAMMOCK,8,2}
    };
    FirstDay d = opening_town();
    d.kitchen.xp = passport_xp(PASSPORT_LAST);
    d.kitchen.coins = 500000;
    add(&d,sites,sizeof sites/sizeof *sites);
    d.larry_met = 1;
    d.wishes[SQUIDWARD].served = 2;
    for (int step = 0; step < QUEST_STEPS; ++step) CHECK(day_quest_claim(&d,QUEST_STEPS*PEACE_AT_LAST+step,NULL));
    add(&d,&(Object){TOWER_HOME,12,33},1);
    d.newcomer_line[0] = d.newcomer_line[1] = LINES_DONE;
    CHECK(day_valid(&d) && day_present(&d,SQUILLIAM));
    return d;
}

// The first free place, row by row.
static Object spot(const FirstDay *d, int kind, int facing)
{
    Town t;
    CHECK(day_town(d,&t));
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (day_check_facing(d,&t,(Object){kind,x,y},-1,facing) == PLACE_OK) return (Object){kind,x,y};
    CHECK(!"No room for another building");
    return (Object){0};
}

// Fulfil what they ask for, but build nothing yet.
static void welcome(FirstDay *d)
{
    d->fishing_seed = 1;
    d->fishing_done = KEVIN_CATCHES;
    if (town_level(d->kitchen.xp).number < REG_LEVEL) d->kitchen.xp = level_start(REG_LEVEL);
    d->kitchen.coins = 500000;
    CHECK(day_valid(d));
}

static FirstDay settled(FirstDay d)
{
    welcome(&d);
    for (int i = 0; i < HOMES; ++i) {
        Object site = spot(&d,homes[i].kind,0);
        CHECK(day_unlocked(&d,homes[i].lot));
        add(&d,&site,1);
        CHECK(day_present(&d,homes[i].who));
    }
    CHECK(day_valid(&d));
    return d;
}

/* ---- the file ------------------------------------------------------------ */

enum { NUMBER, AT_X, AT_Y, FACING, FLAGS, BUILD_LEFT, RENT_LEFT, FOOD, WAIT, SERVED, AGE, VISIT,
       WORK_PHASE, WORK_LEFT, WORK_DONE, WORK_REST, WORDS, RECORD = 4*WORDS };
enum { AT_SEAM = 1, IN_CLASS = 2 };

// Where the records begin. HOME is the last part, and it fills the file up to the checksum.
static size_t records(const uint8_t *data, size_t size, int *count)
{
    CHECK(!memcmp(data,"BBF1",4));
    size_t at = 8+get32(data+4);
    uint32_t parts = get32(data+at);
    for (at += 4; memcmp(data+at,"HOME",4); at += 8+get32(data+at+4)) CHECK(--parts);
    CHECK(parts == 1 && at+8+get32(data+at+4)+4 == size && !(get32(data+at+4)%RECORD));
    if (count) *count = (int)(get32(data+at+4)/RECORD);
    return at+8;
}

static bool same(const FirstDay *a, const FirstDay *b)
{
    return !memcmp(a->lots,b->lots,sizeof a->lots) && a->lot_flips == b->lot_flips &&
           a->lot_backs == b->lot_backs && a->seam_lots == b->seam_lots &&
           !memcmp(a->construction,b->construction,sizeof a->construction) && a->builder == b->builder &&
           branch_sites_equal(a->branch_sites,b->branch_sites) &&
           !memcmp(a->household_rent,b->household_rent,sizeof a->household_rent) &&
           !memcmp(a->wishes,b->wishes,sizeof a->wishes) && !memcmp(a->wish_age,b->wish_age,sizeof a->wish_age) &&
           !memcmp(a->visits,b->visits,sizeof a->visits) && !memcmp(a->work,b->work,sizeof a->work) &&
           !memcmp(a->work_done,b->work_done,sizeof a->work_done) &&
           !memcmp(a->cooldown,b->cooldown,sizeof a->cooldown) && a->school.members == b->school.members &&
           !memcmp(&a->lagoon,&b->lagoon,sizeof a->lagoon) && !memcmp(&a->request,&b->request,sizeof a->request) &&
           !memcmp(&a->kitchen,&b->kitchen,sizeof a->kitchen) && a->outfits == b->outfits &&
           a->outfits_worn == b->outfits_worn && !memcmp(&a->critic,&b->critic,sizeof a->critic) &&
           a->outfit_wishes == b->outfit_wishes && !memcmp(&a->tuxedo,&b->tuxedo,sizeof a->tuxedo) &&
           !memcmp(a->prizes,b->prizes,sizeof a->prizes) &&
           a->fishing_done == b->fishing_done && day_population(a) == day_population(b);
}

static int placed(const FirstDay *d)
{
    int count = 0;
    for (int who = KEVIN; who < RESIDENT_COUNT; ++who) count += day_placed(d,day_home_lot(who));
    return count;
}

// Every stage must come back from a plain Story slot as it was, with one record for each home.
static void reload(FirstDay *d)
{
    uint8_t before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    size_t size = day_encode(d,before);
    bool parts = placed(d) || d->outfits || d->tuxedo.phase || d->critic.phase || d->critic.done || d->prizes[0].kind;
    CHECK(size && (memcmp(before,"BBF1",4) == 0) == parts);
    if (placed(d)) {
        int count;
        records(before,size,&count);
        CHECK(count == placed(d));
    }
    FirstDay back;
    CHECK(day_save(d,path) && day_load(&back,path) && !remove(path));
    CHECK(day_encode(&back,after) == size && !memcmp(before,after,size));
    CHECK(same(&back,d));
    *d = back;
}

/* ---- arrival, rent, work and wishes -------------------------------------- */

static void absent(FirstDay d, int i)
{
    int who = homes[i].who;
    CHECK(day_valid(&d) && !day_present(&d,who) && !day_hungry(&d,who) && !day_timed_wish(&d,who));
    CHECK(rent_left(&d,i) == rent_time(i) && day_rent_left(&d,who) == -1);
    CHECK(d.wishes[who].food == homes[i].first && !day_take_rent(&d,who));
    CHECK(!day_work_unlocked(&d,who) && !day_work_start(&d,who) && !school_guest(&d,who));
    CHECK(!day_lagoon_visit(&d,who));
    REJECT(d,household_rent[who-FRANK],rent_time(i)-1);
    REJECT(d,visits[who],-1);
    REJECT(d,wishes[who].food,homes[i].first == TOAST ? BURGER : TOAST);
    REJECT(d,wishes[who].served,1);
    REJECT(d,wishes[who].wait,1);
    REJECT(d,wish_age[who],1);
    REJECT(d,work[who].phase,WORK_GOING);
    REJECT(d,work_done[who],1);
    REJECT(d,cooldown[who],1);
}

static void locked(FirstDay d, int i)
{
    Town t;
    d.kitchen.coins = 500000;
    CHECK(day_town(&d,&t) && !day_unlocked(&d,homes[i].lot));
    CHECK(!day_begin_build(&d,&t,spot(&d,homes[i].kind,0),0));
    absent(d,i);
}

static void catch_one(FirstDay *d, bool fields)
{
    int before = d->fishing_done;
    memset(d->cooldown,0,sizeof d->cooldown);
    CHECK(fields ? day_fields_start(d,SPONGEBOB,false) : day_fish_start(d,SPONGEBOB,false));
    while (d->trips[day_trip(d,SPONGEBOB)].ticks > 0) fishing_step(d,SIM_HZ);
    CHECK(d->fishing_done == before && day_fish_claim(d,SPONGEBOB,NULL) && d->fishing_done == before+1);
}

// Kevin only counts collected catches, from the Net Store and from the Fields.
static void catches(void)
{
    FirstDay d = opening_town(), expert = d;
    CHECK(town_level(d.kitchen.xp).number < 10);
    expert.kitchen.xp = passport_xp(PASSPORT_LAST); // No level makes up for them.
    locked(expert,0);
    for (int n = 0; n < KEVIN_CATCHES; ++n) {
        locked(d,0);
        catch_one(&d,n%2);
        if (n) continue;
        Object field = spot(&d,FIELDS_SIGN,0);
        add(&d,&field,1);
    }
    CHECK(d.fishing_done == 25 && town_level(d.kitchen.xp).number < 10 && day_unlocked(&d,KEVIN_LOT));
    reload(&d);
    CHECK(day_unlocked(&d,KEVIN_LOT));
}

// Moving the house or starting the game again must not pay for the opening
// a second time or put the rent forward.
static void once(FirstDay d, int i)
{
    Town t;
    int lot = homes[i].lot, xp = d.kitchen.xp, coins = d.kitchen.coins, left = rent_left(&d,i);
    CHECK(day_town(&d,&t));
    for (int facing = 0; facing < 4; ++facing) {
        Object to = spot(&d,homes[i].kind,facing);
        CHECK(day_move_facing(&d,&t,day_lot_index(&d,lot),(Cell){to.x,to.y},facing));
        CHECK(!day_move_facing(&d,&t,day_lot_index(&d,lot),(Cell){to.x,to.y},4));
        reload(&d);
        CHECK(day_town(&d,&t) && !day_build_step(&d,INT_MAX) && !day_skip_build(&d,lot) && !day_unlocked(&d,lot));
        int index = day_lot_index(&d,lot);
        CHECK(t.objects[index].kind == homes[i].kind && t.objects[index].x == to.x && t.objects[index].y == to.y);
        CHECK(t.flipped[index] == facing && day_lot_facing(&d,lot) == facing);
        CHECK(!day_begin_build(&d,&t,spot(&d,homes[i].kind,0),0) && day_present(&d,homes[i].who));
        CHECK(d.kitchen.xp == xp && d.kitchen.coins == coins && rent_left(&d,i) == left);
    }
}

static void build(FirstDay *d, int i)
{
    Town t;
    CHECK(day_town(d,&t));
    int who = homes[i].who, lot = homes[i].lot, xp = d->kitchen.xp, people = day_population(d);
    Object site = spot(d,homes[i].kind,3);
    CHECK(day_unlocked(d,lot));
    d->kitchen.coins = homes[i].price-1;
    CHECK(!day_begin_build(d,&t,site,3));
    ++d->kitchen.coins;
    reload(d);
    CHECK(day_begin_build(d,&t,site,3) && !d->kitchen.coins && !day_unlocked(d,lot));
    CHECK(d->construction[lot] == build_time(i) && day_skip_cost(d,lot) == 2*homes[i].build);
    CHECK(day_population(d) == people && day_lot_facing(d,lot) == 3);
    CHECK(!day_begin_build(d,&t,spot(d,homes[i].kind,0),0));
    absent(*d,i);
    REJECT(*d,construction[lot],build_time(i)+1);
    // Patrick helps out, and his site is a lot that only the part describes.
    CHECK(day_send_builder(d,lot));
    reload(d);
    CHECK(d->builder == -(lot+1));
    d->builder = lot+1;
    reload(d);
    CHECK(d->builder == lot+1);
    d->builder = 0;
    FirstDay skip = *d;
    skip.jelly = 2*homes[i].build;
    CHECK(day_skip_build(&skip,lot) && !skip.jelly && day_present(&skip,who));
    CHECK(!day_skip_build(&skip,lot) && day_valid(&skip) && skip.kitchen.xp == xp+homes[i].xp);

    CHECK(!day_build_step(d,build_time(i)-1));
    absent(*d,i);
    reload(d);
    // The last tick can also pass while the game is closed, or with a full wallet.
    LotMask opened = lot_bit(lot);
    FirstDay away = *d, rich = *d;
    away.saved_at = 1;
    away.saved_fast = true;
    CHECK(day_elapsed(&away,2) == opened && rent_left(&away,i) == rent_time(i)-19 && day_valid(&away));
    CHECK(away.kitchen.xp == xp+homes[i].xp && away.kitchen.coins == homes[i].coins);
    rich.kitchen.coins = INT_MAX;
    CHECK((day_build_step(&rich,1) == 0) == (homes[i].coins > 0) && day_valid(&rich));
    CHECK(day_build_step(d,1) == opened && !day_build_step(d,1) && !day_build_step(d,INT_MAX));
    CHECK(day_present(d,who) && day_population(d) == people+1 && day_valid(d) && !d->visits[who]);
    CHECK(d->kitchen.xp == xp+homes[i].xp && d->kitchen.coins == homes[i].coins);
    CHECK(day_rent_left(d,who) == rent_time(i) && day_timed_wish(d,who));
    reload(d);
    once(*d,i);
    // The town can already make the first dish.
    CHECK(d->wishes[who].food == homes[i].first && day_recipe(d,homes[i].first));
    d->kitchen.stock[homes[i].first] = 1;
    CHECK(day_hungry(d,who) && day_deliver(d,who,0,NULL) && !day_deliver(d,who,0,NULL));
    CHECK(d->wishes[who].served == 1 && day_valid(d));
    reload(d);
}

static void arrivals(void)
{
    // Saved files count residents and lots by these numbers.
    CHECK(SQUILLIAM == 24 && KEVIN == 25 && REG == 26 && SQUILLIAM_LOT == 56 && KEVIN_LOT == 57 && REG_LOT == 58);
    CHECK(FULL_TOWN == 17 && passport_goal(PASSPORT_LAST)->subject == 17);
    CHECK(footprints[JELLY_STAND].w == 4 && footprints[JELLY_STAND].h == 4);
    CHECK(footprints[SALTY_SPITOON].w == 2 && footprints[SALTY_SPITOON].h == 2);
    CHECK(!is_household(KEVIN) && !is_household(REG));
    for (int i = 0; i < HOMES; ++i) {
        int who = homes[i].who, lot = homes[i].lot;
        CHECK(day_tenant(lot) == who && day_home_lot(who) == lot && lot_kinds[lot] == homes[i].kind);
        CHECK(!strcmp(resident_names[who],homes[i].name) && lot_prices[lot] == homes[i].price);
        CHECK(build_ticks(lot) == build_time(i) && !newcomer_lines(who));
        CHECK(catalog_rotatable(homes[i].kind) && !catalog_placeable(homes[i].kind)); // Story only
        for (int tab = 0; tab < TAB_COUNT; ++tab)
            for (int slot = 0; slot < TAB_SIZE; ++slot) CHECK(catalog_item(tab,slot) != homes[i].kind);
    }
    catches();
    // Reg needs the level and somewhere to get his dinner.
    FirstDay d;
    Town t;
    day_init(&d);
    d.sectors = 0xffff;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.kitchen.xp = passport_xp(PASSPORT_LAST);
    locked(d,1);
    d = opening_town();
    d.kitchen.xp = level_start(REG_LEVEL)-1;
    locked(d,1);
    ++d.kitchen.xp;
    CHECK(REG_LEVEL == 21 && day_unlocked(&d,REG_LOT) && !day_unlocked(&d,KEVIN_LOT));
    // Neither of them needs the other.
    FirstDay alone = d;
    build(&alone,1);
    REJECT(alone,kitchen.xp,level_start(REG_LEVEL)-1);
    REJECT(alone,construction[BAKERY_LOT],1);
    d.kitchen.xp = 0;
    d.fishing_done = KEVIN_CATCHES;
    d.fishing_seed = 1;
    build(&d,0);
    REJECT(d,fishing_done,KEVIN_CATCHES-1);
    int people = day_population(&d);
    d.kitchen.xp = level_start(REG_LEVEL);
    build(&d,1);
    CHECK(people == 6 && day_population(&d) == 7);
    // They also find a town where everyone else already lives.
    d = full_town();
    welcome(&d);
    people = day_population(&d);
    for (int i = 0; i < HOMES; ++i) build(&d,i);
    CHECK(day_population(&d) == people+HOMES);
}

static void rent(FirstDay d)
{
    for (int i = 0; i < HOMES; ++i) CHECK(rent_left(&d,i) == rent_time(i));
    for (int minutes = 30; minutes <= 24*60; minutes += 30) {
        day_step(&d,30*MINUTE-1);
        for (int i = 0; i < HOMES; ++i) CHECK(rent_left(&d,i) > 0 && !day_take_rent(&d,homes[i].who));
        reload(&d);
        day_step(&d,1);
        for (int i = 0; i < HOMES; ++i) {
            int who = homes[i].who, before[RESIDENT_COUNT-FRANK];
            CHECK((day_rent_left(&d,who) == 0) == (minutes%homes[i].rent_every == 0));
            if (minutes%homes[i].rent_every) continue;
            CHECK(d.visits[who] == -1 && !day_work_start(&d,who));
            memcpy(before,d.household_rent,sizeof before);
            int xp = d.kitchen.xp;
            d.kitchen.coins = INT_MAX-homes[i].rent.coins+1;
            CHECK(!day_take_rent(&d,who) && !rent_left(&d,i) && d.kitchen.xp == xp);
            d.kitchen.coins = 0;
            CHECK(day_take_rent(&d,who) && !day_take_rent(&d,who));
            CHECK(d.kitchen.coins == homes[i].rent.coins && d.kitchen.xp == xp+homes[i].rent.xp);
            before[who-FRANK] = rent_time(i);
            CHECK(!memcmp(before,d.household_rent,sizeof before) && day_valid(&d));
            REJECT(d,household_rent[who-FRANK],-1);
            REJECT(d,household_rent[who-FRANK],rent_time(i)+1);
        }
    }
}

static void jobs(FirstDay d)
{
    for (int i = 0; i < HOMES; ++i) {
        int who = homes[i].who, shift = shift_time(i);
        Payout pay = work_reward(who);
        CHECK(!strcmp(work_name(who),homes[i].job) && work_duration(who) == shift && day_work_unlocked(&d,who));
        CHECK(!memcmp(&pay,&homes[i].pay,sizeof pay));
        // First they walk there. Only outdoors can a meal still reach them.
        CHECK(day_work_start(&d,who) && !day_work_start(&d,who) && d.work[who].phase == WORK_GOING);
        reload(&d);
        day_work_abandon(&d,who);
        CHECK(!d.cooldown[who] && day_work_start(&d,who) && day_work_enter(&d,who));
        CHECK(d.work[who].phase == homes[i].work && d.work[who].ticks == shift && !day_lagoon_visit(&d,who));
        CHECK(day_away(&d,who) == (homes[i].work == WORK_INSIDE));
        REJECT(d,work[who].phase,elsewhere(i));
        REJECT(d,work[who].ticks,shift+1);
        REJECT(d,visits[who],1);
    }
    for (int i = 0; i < HOMES; ++i) {
        int who = homes[i].who, shift = shift_time(i);
        FirstDay own = d;
        Payout paid;
        own.kitchen.coins = 0;
        day_advance(&own,shift-1,false);
        CHECK(own.work[who].ticks == 1 && !day_work_claim(&own,who,NULL));
        reload(&own);
        CHECK(day_advance(&own,1,false) && own.work[who].phase == WORK_READY && !day_away(&own,who));
        reload(&own);
        int xp = own.kitchen.xp;
        own.kitchen.coins = INT_MAX-homes[i].pay.coins+1;
        CHECK(!day_work_claim(&own,who,NULL) && !own.work_done[who]);
        own.kitchen.coins = 0;
        CHECK(day_work_claim(&own,who,&paid) && !day_work_claim(&own,who,NULL) && own.work_done[who] == 1);
        CHECK(!memcmp(&paid,&homes[i].pay,sizeof paid));
        CHECK(own.kitchen.coins == paid.coins && own.kitchen.xp == xp+paid.xp);
        CHECK(own.cooldown[who] == ACTIVITY_COOLDOWN_TICKS && !own.cooldown[COOLDOWN_SPAR] && !day_work_start(&own,who));
        reload(&own);
        for (int k = 0; k < HOMES; ++k) own.household_rent[homes[k].who-FRANK] = rent_time(k); // He could be due by now.
        own.visits[who] = 0;
        day_advance(&own,ACTIVITY_COOLDOWN_TICKS,false);
        CHECK(day_work_start(&own,who) && day_valid(&own));
    }
}

// Wait out one wish after the other. Nobody may get stuck on the same
// impossible dish, even with nothing but Toast left to ask for.
static void patience(FirstDay d, int who)
{
    d.wishes[who].wait = 0;
    for (int n = 0; n < 60; ++n) {
        int food = d.wishes[who].food;
        CHECK(day_recipe(&d,food) && preference_weight(who,food));
        d.wish_age[who] = WISH_TICKS-1;
        CHECK((day_wish_step(&d,1) & resident_bit(who)) && !d.wish_age[who] && day_valid(&d));
        CHECK(d.wishes[who].food != food || food == TOAST); // Only Toast can follow itself.
    }
}

static void wish_cycle(void)
{
    for (int i = 0; i < HOMES; ++i)
        for (int food = 0; food < FOOD_COUNT; ++food) {
            unsigned weight = 0;
            for (int n = 0; n < WISHES; ++n)
                if (wishes[n].who == homes[i].who && wishes[n].food == food) weight = wishes[n].weight;
            CHECK(preference_weight(homes[i].who,food) == weight);
            CHECK(unit_accepts_food(resident_unit(homes[i].who),food) == (weight != 0));
            CHECK(!gift_accepts(homes[i].who,food));
        }
    // The smallest town they can move to knows only a few of these dishes.
    FirstDay d = settled(opening_town());
    for (int i = 0; i < HOMES; ++i) patience(d,homes[i].who);

    // Every dish on both tables, cooked and paid for.
    d.kitchen.xp = level_start(30);
    d.jelly_toast_made = 1;
    d.kelp_harvests = recipes[KELP_FRIES].needs[FOOD_KELP]; // Fries need kelp that somebody has picked.
    for (int who = KRABS; who <= SPONGEBOB; ++who) { // Two lessons. The first one brings the croutons.
        d.wishes[who] = (Wish){TOAST,0,d.wishes[who].served};
        ++d.kitchen.stock[TOAST];
        CHECK(day_deliver(&d,who,d.wishes[who].served,NULL));
        d.croutons_made = 1;
    }
    static const int places[] = {MARKET,JUICE_BAR,ICE_CREAM,ORANGE_TREE};
    for (size_t n = 0; n < sizeof places/sizeof *places; ++n) {
        Object site = spot(&d,places[n],0);
        add(&d,&site,1);
    }
    for (int i = 0; i < HOMES; ++i) patience(d,homes[i].who);
    for (int n = 0; n < WISHES; ++n) {
        FirstDay own = d;
        int who = wishes[n].who, food = wishes[n].food;
        own.wishes[who].food = food;
        own.wishes[who].wait = own.wish_age[who] = 0;
        own.kitchen.stock[food] = 1;
        CHECK(day_recipe(&own,food) && day_valid(&own));
        reload(&own);
        int served = own.wishes[who].served, coins = own.kitchen.coins, xp = own.kitchen.xp;
        Payout paid, offer = day_offer(&own,who);
        CHECK(offer.coins == meal_coins(food) && day_deliver(&own,who,served,&paid) && !own.kitchen.stock[food]);
        CHECK(paid.coins == offer.coins && own.kitchen.coins == coins+paid.coins && own.kitchen.xp == xp+paid.xp);
        CHECK(own.wishes[who].served == served+1 && own.wishes[who].wait > 0);
        reload(&own);
    }
}

/* ---- the HOME part ------------------------------------------------------- */

static void refuse(const uint8_t *data, size_t size)
{
    FirstDay d = {.name="keep"};
    uint8_t bad[DAY_SAVE_BYTES+RECORD];
    memcpy(bad,data,size);
    sign(bad,size);
    CHECK(!day_decode(&d,bad,size) && !strcmp(d.name,"keep"));
}

static void refuse_word(const uint8_t *data, size_t size, size_t at, uint32_t value)
{
    uint8_t bad[DAY_SAVE_BYTES];
    memcpy(bad,data,size);
    CHECK(get32(bad+at) != value);
    put32(bad+at,value);
    refuse(bad,size);
}

// The same town before any of them moved in.
static FirstDay without(FirstDay d)
{
    FirstDay first;
    day_init(&first);
    for (int i = 0; i < HOMES; ++i) {
        int who = homes[i].who, lot = homes[i].lot;
        d.lots[lot] = (Cell){-1,-1};
        d.lot_flips &= ~lot_bit(lot);
        d.lot_backs &= ~lot_bit(lot);
        d.seam_lots &= ~lot_bit(lot);
        d.construction[lot] = d.visits[who] = d.wish_age[who] = d.work_done[who] = d.cooldown[who] = 0;
        d.household_rent[who-FRANK] = first.household_rent[who-FRANK];
        d.wishes[who] = first.wishes[who];
        d.work[who] = (IndoorJob){0};
    }
    return d;
}

/* What the game wrote for three of these towns before anybody from Kevin on
 * existed: format, size and the checksum that covers all of it. */
static void old_bytes(void)
{
    static const struct { char magic[5]; size_t size; uint32_t sum; } originals[] = {
        {"BBD6",1061,0x939bc0d6}, {"BBEF",6915,0xb8e1e79a}, {"BBF1",6947,0xadb3d29e}
    };
    FirstDay towns[3] = {opening_town(),full_town(),full_town()};
    CHECK(outfit_earn(&towns[2],OUTFIT_SANTA) && outfit_wear(&towns[2],SPONGEBOB,OUTFIT_SANTA));
    for (int n = 0; n < 3; ++n) {
        uint8_t data[DAY_SAVE_BYTES], image[DAY_SAVE_BYTES], more[DAY_SAVE_BYTES];
        size_t size = day_encode(&towns[n],data);
        CHECK(size == originals[n].size && !memcmp(data,originals[n].magic,4) && get32(data+size-4) == originals[n].sum);
        reload(&towns[n]);
        // The two homes leave the image alone. They only add a part behind it.
        FirstDay d = settled(towns[n]), plain = without(d);
        size_t whole = day_encode(&d,more), old = day_encode_image(&plain,image);
        int count;
        size_t at = records(more,whole,&count);
        CHECK(count == HOMES && get32(more+4) == old && !memcmp(more+8,image,old));
        CHECK(at == 8+old+4+(d.outfits ? 16 : 0)+8 && whole == at+HOMES*RECORD+4);
        if (d.outfits) CHECK(!memcmp(more+8+old+4,"OUTF",4));
        reload(&d);
        if (!d.outfits) continue;
        // The parts have one order.
        memcpy(data,more,whole);
        memcpy(data+8+old+4,more+at-8,8+HOMES*RECORD);
        memcpy(data+8+old+4+8+HOMES*RECORD,more+8+old+4,16);
        refuse(data,whole);
    }
}

static void format(FirstDay d)
{
    CHECK(DAY_PART_BYTES == 8192 && DAY_PART_BYTES >= 16+5*8+12+8+16+4+256*20+RECORD*HOMES);
    Town t;
    CHECK(day_town(&d,&t));
    for (int i = 0; i < HOMES; ++i) {
        int who = homes[i].who;
        Object to = spot(&d,homes[i].kind,3-i%4);
        CHECK(day_move_facing(&d,&t,day_lot_index(&d,homes[i].lot),(Cell){to.x,to.y},3-i%4));
        d.wishes[who].served = 3+i;
        d.wishes[who].wait = 41+i;
        d.household_rent[who-FRANK] = 12345+i;
        d.work_done[who] = 6+i;
        CHECK(day_work_start(&d,who) && day_work_enter(&d,who));
        d.work[who].ticks -= 7+i;
    }
    uint8_t data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES+RECORD];
    int count;
    const size_t size = day_encode(&d,data), first = records(data,size,&count);
    CHECK(count == HOMES);
    for (int i = 0; i < HOMES; ++i) {
        const uint8_t *p = data+first+i*RECORD;
        int who = homes[i].who, lot = homes[i].lot;
        const int words[] = {who,d.lots[lot].x,d.lots[lot].y,3-i%4,0,0,12345+i,d.wishes[who].food,41+i,3+i,
                             d.wish_age[who],d.visits[who],homes[i].work,shift_time(i)-7-i,6+i,d.cooldown[who]};
        CHECK(sizeof words == RECORD);
        for (int n = 0; n < WORDS; ++n) CHECK((int32_t)get32(p+4*n) == words[n]);
    }

    // One wrong word at a time, with a correct checksum.
    for (int i = 0; i < HOMES; ++i) {
        size_t record = first+(size_t)i*RECORD;
        const struct { int word; uint32_t value; } faults[] = {
            {NUMBER,0}, {NUMBER,SQUILLIAM}, {NUMBER,(uint32_t)homes[(i+1)%HOMES].who}, {NUMBER,UINT32_MAX},
            {NUMBER,RESIDENT_COUNT}, {NUMBER,RESIDENT_COUNT+1}, // Someone from a newer build.
            {AT_X,TOWN_SIZE}, {AT_X,UINT32_MAX}, {AT_Y,(uint32_t)-2}, {AT_Y,INT32_MAX}, {AT_Y,(uint32_t)INT32_MIN},
            {FACING,4}, {FACING,UINT32_MAX}, {FLAGS,AT_SEAM}, {FLAGS,IN_CLASS}, {FLAGS,4}, {FLAGS,UINT32_MAX},
            {BUILD_LEFT,UINT32_MAX}, {BUILD_LEFT,(uint32_t)build_time(i)+1},
            {BUILD_LEFT,1}, // The door has already opened: a wish was served.
            {RENT_LEFT,UINT32_MAX}, {RENT_LEFT,(uint32_t)rent_time(i)+1},
            {FOOD,LIMEADE}, {FOOD,FOOD_COUNT}, {FOOD,UINT32_MAX}, {WAIT,UINT32_MAX}, {WAIT,INT32_MAX},
            {SERVED,0}, {SERVED,UINT32_MAX}, {AGE,WISH_TICKS}, {AGE,UINT32_MAX},
            {VISIT,VISIT_TICKS+1}, {VISIT,(uint32_t)-TRIP_LIMIT-1}, {WORK_PHASE,(uint32_t)elsewhere(i)}, {WORK_PHASE,99},
            {WORK_LEFT,(uint32_t)shift_time(i)+1}, {WORK_LEFT,UINT32_MAX}, {WORK_DONE,UINT32_MAX},
            {WORK_REST,ACTIVITY_COOLDOWN_TICKS+1}, {WORK_REST,UINT32_MAX}
        };
        for (size_t n = 0; n < sizeof faults/sizeof *faults; ++n)
            refuse_word(data,size,record+4*(size_t)faults[n].word,faults[n].value);
        memcpy(bad,data,size); // A record without a home has nothing to say.
        put32(bad+record+4*AT_X,UINT32_MAX);
        put32(bad+record+4*AT_Y,UINT32_MAX);
        refuse(bad,size);
        put32(bad+record+4*FLAGS,AT_SEAM); // Nor does a plain Story know signed land.
        refuse(bad,size);
    }
    memcpy(bad,data,size); // Two homes can't share a tile, and records come in resident order.
    memcpy(bad+first+RECORD+4,data+first+4,8);
    refuse(bad,size);
    memcpy(bad+first,data+first+RECORD,RECORD);
    memcpy(bad+first+RECORD,data+first,RECORD);
    refuse(bad,size);
    memcpy(bad,data,first+RECORD); // Twice the same resident.
    memcpy(bad+first+RECORD,data+first,RECORD);
    refuse(bad,size);

    // The part ends where its records end, and there is only one.
    size_t header = first-8;
    refuse_word(data,size,header,get32((const uint8_t *)"HOMF"));
    refuse_word(data,size,header+4,0);
    refuse_word(data,size,header+4,HOMES*RECORD-4);
    refuse_word(data,size,header+4,HOMES*RECORD+4);
    refuse_word(data,size,header+4,UINT32_MAX);
    refuse_word(data,size,header-4,0);
    refuse_word(data,size,header-4,2);
    for (size_t less = 4; less < (size_t)HOMES*RECORD; less += 4) {
        memcpy(bad,data,size-less); // Cut off, once with the old length and once with the new one.
        refuse(bad,size-less);
        put32(bad+header+4,(uint32_t)(HOMES*RECORD-less));
        if (less%RECORD) refuse(bad,size-less);
    }
    memcpy(bad,data,size-4);
    memcpy(bad+size-4,data+header,8+HOMES*RECORD);
    put32(bad+header-4,2);
    refuse(bad,size+8+HOMES*RECORD);

    // Each of them alone. Without a record the home is absent and its resident as on the first day.
    for (int i = 0; i < HOMES; ++i) {
        memcpy(bad,data,first);
        memcpy(bad+first,data+first+(size_t)i*RECORD,RECORD);
        put32(bad+header+4,RECORD);
        sign(bad,first+RECORD+4);
        FirstDay one, none = without(d);
        CHECK(day_decode(&one,bad,first+RECORD+4) && placed(&one) == 1 && day_present(&one,homes[i].who));
        for (int k = 0; k < HOMES; ++k) if (k != i) absent(one,k);
        one = without(one);
        CHECK(same(&one,&none));
    }
}

/* The image has room for one resident or one lot in some places: where Patrick
 * works, who is on the beach, who placed an order. It can name someone whose
 * home only the part describes, so nothing is checked before both are read. */
static void named(FirstDay d, int pair)
{
    Town t;
    Object sign_post = spot(&d,GOO_SIGN,0);
    add(&d,&sign_post,1);
    uint8_t data[DAY_SAVE_BYTES];
    uint64_t outside = 0;
    const int one = homes[pair].who, two = homes[pair+1].who;
    for (int i = pair; i < pair+2; ++i) {
        int who = homes[i].who;
        FirstDay beach = d;
        beach.wishes[who].wait = 0;
        CHECK(day_lagoon_visit(&beach,who) && !day_hungry(&beach,who) && !day_work_start(&beach,who));
        reload(&beach);
        CHECK(beach.lagoon.visitor == who && day_step(&beach,LAGOON_TRAVEL) && day_hungry(&beach,who));
        size_t size = day_encode(&beach,data);
        CHECK(size && !day_decode(&(FirstDay){0},data+8,get32(data+4))); // The image alone is no town.
        CHECK(day_lagoon_return(&beach) && day_valid(&beach));
        // Orders take clouds that the pantry can fill right away.
        d.wishes[who].wait = 0;
        d.wishes[who].food = homes[i].first;
        d.kitchen.stock[homes[i].first] = 2;
        outside |= resident_bit(who);
    }
    TownRequest order = request_preview(&d,outside,NULL);
    CHECK(order.line[0].who == one && order.line[1].who == two && day_request_accept(&d,outside,order));
    reload(&d);
    CHECK(day_encode(&d,data) && !day_decode(&(FirstDay){0},data+8,get32(data+4)));
    CHECK(!memcmp(&d.request,&order,sizeof order));
    CHECK(day_deliver(&d,one,d.wishes[one].served,NULL) && day_deliver(&d,two,d.wishes[two].served,NULL));
    CHECK(request_progress(&d) == 2 && day_request_claim(&d,NULL) && day_valid(&d));

    // Mrs. Puff takes three pupils, for the same reward as any three.
    static const int campus[] = {BOATING_SCHOOL,PUFF_HOME,MUSEUM};
    for (int i = 0; i < 3; ++i) {
        Object site = spot(&d,campus[i],0);
        add(&d,&site,1);
    }
    const uint64_t class = resident_bit(SQUIDWARD) | resident_bit(one) | resident_bit(two);
    CHECK(day_town(&d,&t) && !day_school_start(&d,FIELD_TRIP,class | resident_bit(DAVE)));
    CHECK(!day_school_start(&d,FIELD_TRIP,resident_bit(RESIDENT_COUNT)));
    Payout three = school_reward(FIELD_TRIP,class);
    Payout others = school_reward(FIELD_TRIP,resident_bit(DAVE) | resident_bit(PATRICK) | resident_bit(SPONGEBOB));
    CHECK(!memcmp(&three,&others,sizeof three));
    CHECK(day_school_start(&d,FIELD_TRIP,class) && school_busy(&d,one) && !day_work_start(&d,two));
    reload(&d);
    CHECK(d.school.members == (class | resident_bit(PUFF)));
    int count;
    size_t size = day_encode(&d,data), first = records(data,size,&count);
    CHECK(count == HOMES && !day_decode(&(FirstDay){0},data+8,get32(data+4)));
    for (int i = 0; i < HOMES; ++i)
        CHECK(get32(data+first+(size_t)i*RECORD+4*FLAGS) == (i == pair || i == pair+1 ? IN_CLASS : 0));
    // The image's own field for the class ends with Squilliam.
    enum { CLASS_MEMBERS = 8+3899 };
    CHECK(get32(data+CLASS_MEMBERS) == (1u << PUFF | 1u << SQUIDWARD));
    put32(data+CLASS_MEMBERS,1u << PUFF | 1u << SQUIDWARD | 1u << one);
    put32(data+first+(size_t)pair*RECORD+4*FLAGS,0);
    sign(data+8,get32(data+4));
    refuse(data,size);
}

// A file from a newer build has someone this one doesn't know. Leave it alone.
static void newer_file(void)
{
    FirstDay d = settled(opening_town()), back = {.name="keep"};
    uint8_t data[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES+1];
    size_t size = day_encode(&d,data), at = records(data,size,NULL)+(HOMES-1)*RECORD;
    put32(data+at,RESIDENT_COUNT);
    sign(data,size);
    remove(path);
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,size,f) == size && !fclose(f));
    City *city = NULL;
    CHECK(!day_load(&back,path) && day_read_file(&back,path) != STORY_SAVED && !city_slot_summary(&back,path));
    CHECK(!city_slot_load(&city,path,1) && !city && !strcmp(back.name,"keep") && !day_save_slot(&d,path,true));
    f = fopen(path,"rb");
    CHECK(f && fread(again,1,sizeof again,f) == size && !fclose(f) && !memcmp(data,again,size) && !remove(path));
}

/* ---- City files ---------------------------------------------------------- */

enum { HEADER = 44, LIMIT = DAY_SAVE_BYTES+65536 };
static FirstDay day;
static Town town;
static City *city;
static uint8_t saved[LIMIT];
static size_t file_size, story; // The whole file and the Story save inside it.

static size_t read_file(uint8_t *data)
{
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t n = fread(data,1,LIMIT,f);
    CHECK(n && feof(f) && !ferror(f) && !fclose(f));
    return n;
}

static void write_file(const uint8_t *data, size_t n)
{
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,n,f) == n && !fclose(f));
}

static void land(int x, int y)
{
    CityQuote quote;
    CHECK(city_quote(city,(Cell){x,y},&quote) && city_purchase(city,quote));
}

// Take a Story town into the City and buy the land around (-1,-1).
static void settle(FirstDay start)
{
    day = start;
    day.kitchen.coins = 10000000;
    CHECK(day_save_slot(&day,path,true) && city_slot_load(&city,path,15));
    CHECK(city_attach(city,&day) && day_town(&day,&town));
    land(-1,0);
    land(-1,-1);
    land(0,-1);
    for (int y = -1; y < 3; ++y)
        for (int x = -1; x < 3; ++x) {
            if (!city_obstacle(city,(Cell){x,y})) continue;
            CHECK(city_clear(city,(Cell){x,y},0));
            if (x < 0 || y < 0) day.outer_cleared = true;
        }
}

static void leave(void)
{
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
}

static void resume(const char *magic, const char *inside)
{
    uint8_t image[DAY_SAVE_BYTES], again[LIMIT];
    FirstDay before = day, summary;
    story = day_encode(&day,image);
    CHECK(story && city_slot_save(city,path));
    file_size = read_file(saved);
    CHECK(!memcmp(saved,magic,4) && !memcmp(image,inside,4));
    CHECK(get32(saved+4) == story && !memcmp(saved+HEADER,image,story));
    if (magic[3] > '2') CHECK(get64(saved+HEADER+story) == day_seam_word(&day));
    CHECK(city_slot_summary(&summary,path) && day_population(&summary) == day_population(&day));
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
    CHECK(city_validate_layout(city,&town) && same(&before,&day));
    CHECK(city_slot_save(city,path) && read_file(again) == file_size && !memcmp(again,saved,file_size));
}

// The running town keeps its state, and the file nobody understands stays as it is.
static void reject(uint8_t *bad)
{
    static uint8_t after[LIMIT];
    if (!memcmp(bad+HEADER,"BBF1",4)) sign(bad+HEADER,story);
    sign(bad,file_size);
    write_file(bad,file_size);
    City *before = city;
    FirstDay summary = {.name="keep"};
    CHECK(!city_slot_summary(&summary,path) && !strcmp(summary.name,"keep"));
    CHECK(!city_slot_load(&city,path,0) && city == before && city_story(city) == &day);
    CHECK(!city_slot_save(city,path) && read_file(after) == file_size && !memcmp(after,bad,file_size));
    write_file(saved,file_size);
}

static void reject_word(size_t at, uint32_t value)
{
    uint8_t bad[LIMIT];
    memcpy(bad,saved,file_size);
    CHECK(get32(bad+at) != value);
    put32(bad+at,value);
    reject(bad);
}

static void turn(int lot, Cell at, int facing)
{
    CHECK(day_move_facing(&day,&town,day_lot_index(&day,lot),at,facing) && city_sync_story(city,&town));
    CHECK(city_at(city,at) == (CityId)(256+lot) && day_lot_facing(&day,lot) == facing);
}

// Neither the school trip nor the builder can be validated until HOME is read.
// The last lot is first a construction site and then the last pupil's home.
static void all_parts(void)
{
    FirstDay d = full_town();
    welcome(&d);
    d.chum_made = d.chum_served = d.wishes[PLANKTON].served = 1;
    d.lab_done = d.work_done[PLANKTON] = 1;
    const int rest[] = {CHUMINATOR,WORKSHOP,GYM};
    for (size_t i = 0; i < sizeof rest/sizeof *rest; ++i) {
        Object o = spot(&d,rest[i],0);
        add(&d,&o,1);
    }
    CHECK(day_welcome_gene(&d) && day_welcome_neptune(&d));
    const int last = homes[HOMES-1].lot, pupil = homes[HOMES-1].who;
    for (int i = 0; i < HOMES-1; ++i) {
        Object site = spot(&d,homes[i].kind,0);
        add(&d,&site,1);
    }
    Object site = spot(&d,lot_kinds[last],3);
    CHECK(day_town(&d,&town) && day_begin_build(&d,&town,site,3) && day_send_builder(&d,last));
    CHECK(day_tuxedo_start(&d) && day_work_enter(&d,SQUIDWARD));
    CHECK(day_critic_start(&d) && day_critic_arrive(&d));
    CHECK(day_job(&d,GENE).phase == WORK_OUTSIDE && day_job(&d,SQUIDWARD).phase == WORK_INSIDE);
    CHECK(!day_work_start(&d,SQUIDWARD) && !day_work_start(&d,GENE));
    CHECK(outfit_earn(&d,OUTFIT_ABRASIVE) && outfit_wear(&d,SPONGEBOB,OUTFIT_ABRASIVE));
    for (int i = 0; i < 256; ++i) CHECK(prize_win(&d,BENCH));
    CHECK(!prize_win(&d,BENCH) && prize_place(&d,&town,255,spot(&d,BENCH,0),0));
    for (int stage = 0; stage < 3; ++stage) {
        if (stage == 1) d.builder = last+1;
        if (stage == 2) {
            CHECK(day_build_step(&d,build_time(HOMES-1)) == lot_bit(last) && !d.builder);
            CHECK(day_population(&d) == RESIDENT_COUNT);
            CHECK(day_school_start(&d,FIELD_TRIP,resident_bit(KEVIN)|resident_bit(pupil)));
        }
        for (int extended = 0; extended <= 1; ++extended) {
            d.outfit_wishes = extended ? (uint32_t)resident_bit(SPONGEBOB) : 0;
            reload(&d);
            uint8_t bytes[DAY_SAVE_BYTES];
            size_t n = day_encode(&d,bytes);
            CHECK(get32(bytes+4) == DAY_IMAGE_BYTES && !memcmp(bytes+8,"BBEF",4));
            const char *tags[] = {"OUTF","TUXE","CRIT","PRIZ","HOME"};
            const int lengths[] = {extended ? 12 : 8,8,16,5124,64*HOMES};
            size_t start = 12+DAY_IMAGE_BYTES, at = start;
            CHECK(get32(bytes+start-4) == 5);
            for (int i = 0; i < 5; ++i) {
                CHECK(!memcmp(bytes+at,tags[i],4) && get32(bytes+at+4) == (uint32_t)lengths[i]);
                if (i == 3) CHECK(get32(bytes+at+8) == 256);
                if (i == 4) CHECK(get32(bytes+at+8+RECORD*(HOMES-1)) == (uint32_t)pupil);
                if (i) refuse_word(bytes,n,at,get32((const uint8_t *)tags[i-1]));
                at += 8+lengths[i];
            }
            CHECK(n == at+4 && !day_decode(&(FirstDay){0},bytes+8,DAY_IMAGE_BYTES));
            if (extended) {
                refuse_word(bytes,n,start+16,0);
                for (int i = 0; i < 32; ++i)
                    if (i != SPONGEBOB) refuse_word(bytes,n,start+16,UINT32_C(1)<<i);
                FirstDay change = d;
                CHECK(outfit_wear(&change,SPONGEBOB,-1) && !change.outfit_wishes);
                CHECK(day_encode(&change,bytes) == n-4);
            }
            settle(d);
            turn(last,(Cell){-5,-5},3);
            if (stage == 1) {
                CHECK(day.builder == -last-1); // Moving the site sends Patrick back out.
                day.builder = last+1;
            }
            resume("BBC3","BBF1");
            CHECK(story == n && day.lots[last].x == -5 && day.lots[last].y == -5 && prize_count(&day,-1) == 256);
            if (stage == 2) CHECK(school_busy(&day,KEVIN) && school_busy(&day,pupil));
            else CHECK(day.builder == (stage ? last+1 : -last-1));
            if (extended) reject_word(HEADER+start+16,UINT32_C(1)<<31);
            leave();
        }
    }
    // OUTF uses resident numbers, not outfit numbers or the size of the roster.
    const int outfits[] = {OUTFIT_NAVY,OUTFIT_TREE,OUTFIT_TUXEDO};
    for (int i = 0; i < 3; ++i) {
        int id = outfits[i], who = outfit_defs[id].who;
        CHECK(outfit_earn(&d,id) && outfit_wear(&d,who,id));
        d.outfit_wishes |= (uint32_t)resident_bit(who);
    }
    reload(&d);
    CHECK(d.outfit_wishes == 0x1b);
    d.kitchen.stock[d.wishes[SPONGEBOB].food] = 1;
    CHECK(day_deliver(&d,SPONGEBOB,d.wishes[SPONGEBOB].served,NULL) && d.outfit_wishes == 0x19);
    d.wish_age[PATRICK] = WISH_TICKS-1;
    CHECK(day_wish_step(&d,1) == resident_bit(PATRICK) && d.outfit_wishes == 0x11);
    reload(&d);
}

// Build, finish and turn each house exactly at (-1,-1), which otherwise
// means that a building is not in town. The City file keeps its format.
static void corner(void)
{
    const Cell at = {-1,-1};
    FirstDay start = full_town();
    welcome(&start);
    settle(start);
    resume("BBC2","BBEF"); // Nothing new yet.
    for (int i = 0; i < HOMES; ++i) {
        int lot = homes[i].lot, count;
        CHECK(city_check_story(city,&town,(Object){homes[i].kind,-1,-1},-1,3) == PLACE_OK);
        CHECK(city_begin_build(city,&day,&town,(Object){homes[i].kind,-1,-1},3) && city_sync_story(city,&town));
        CHECK(day.seam_lots == lot_bit(lot) && day_placed(&day,lot) && !day_seam_word(&day));
        CHECK(day_send_builder(&day,lot));
        resume("BBC3","BBF1");
        CHECK(day.builder == -(lot+1));
        day.builder = lot+1;
        resume("BBC3","BBF1");
        CHECK(day.builder == lot+1 && day.construction[lot] == build_time(i) && !day_present(&day,homes[i].who));
        CHECK(day_build_step(&day,build_time(i)) == lot_bit(lot) && !day.builder);
        size_t record = HEADER+records(saved+HEADER,story,&count)+(size_t)i*RECORD;
        CHECK(count == i+1);
        for (int facing = 0; facing < 4; ++facing) {
            turn(lot,at,facing);
            resume("BBC3","BBF1");
            CHECK(day.seam_lots == lot_bit(lot) && day_present(&day,homes[i].who));
            CHECK(get32(saved+record+4*NUMBER) == (uint32_t)homes[i].who && get64(saved+record+4*AT_X) == UINT64_MAX);
            CHECK(get32(saved+record+4*FACING) == (uint32_t)facing && get32(saved+record+4*FLAGS) == AT_SEAM);
            CHECK(!get64(saved+HEADER+story)); // The older mask has no bit for these lots.
        }
        // No other save path may keep or accept that claim.
        CHECK(!day_save(&day,path) && !day_load(&(FirstDay){0},path));
        CHECK(!day_decode(&(FirstDay){0},saved+HEADER,story));
        reject_word(record+4*FLAGS,0);
        reject_word(record+4*FLAGS,AT_SEAM | IN_CLASS);
        reject_word(record+4*NUMBER,RESIDENT_COUNT);
        for (int bit = 0; bit < 64; ++bit) // Nor can an older lot stand there.
            reject_word(HEADER+story+(size_t)bit/32*4,1u << bit%32);
        reject_word(28,0); // The signed parcels are gone.
        // Outer land in every direction works like any other.
        turn(lot,(Cell){-1,-5},i);
        resume("BBC3","BBF1");
        CHECK(!day.seam_lots && get32(saved+record+4*AT_Y) == (uint32_t)-5 && !get32(saved+record+4*FLAGS));
        reject_word(record+4*FLAGS,AT_SEAM); // The mark belongs to one cell.
        turn(lot,(Cell){-6,-6-3*i},i);
        resume("BBC3","BBF1");
    }
    leave();
}

static void add_homes(size_t count)
{
    for (int y = 2*TOWN_SIZE-2; y >= TOWN_SIZE && city_home_count(city) < count; --y)
        for (int x = TOWN_SIZE-2; x >= 0 && city_home_count(city) < count; --x)
            if (city_house_buy(city,&town,(Cell){x,y},1)) city_houses_away(city,HOUSE_BUILD,false);
    city_wishes_init(city);
    CHECK(city_occupied_homes(city) == count);
}

static void build_home(int i)
{
    for (int y = 3; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object site = {homes[i].kind,x,y};
            if (city_check_story(city,&town,site,-1,i) != PLACE_OK) continue;
            CHECK(city_begin_build(city,&day,&town,site,i) && city_sync_story(city,&town));
            return;
        }
    CHECK(!"No room for another home");
}

// Builder targets, branch sites and paid pots are numbered from the lot count,
// which has moved again. Stop a home and a second grill halfway and load both.
static void sites(void)
{
    FirstDay start = full_town();
    welcome(&start);
    CHECK(passport_claim(&start,PASSPORT_LAST,NULL)); // "Full house" doesn't wait for the two.
    settle(start);
    land(3,4);
    add_homes(5);
    CivilianWish *wish = &city->homes[0].wish;
    wish->served = 20;
    wish->offer = 21;
    wish->previous = wish->fallback;
    resume("BBC6","BBEF");
    const size_t old = HEADER+story, tail = file_size-old-4;
    uint8_t before[LIMIT];
    memcpy(before,saved+old,tail);
    build_home(0);
    resume("BBC6","BBF1"); // Only the Story save grows. Everything behind it stays.
    CHECK(file_size == HEADER+story+tail+4 && !memcmp(saved+HEADER+story,before,tail));
    CityId grill = 0;
    for (int y = 0; y < TOWN_SIZE && !grill; ++y)
        for (int x = 0; x < TOWN_SIZE && !grill; ++x)
            if (city_branch_check(city,&town,GRILL,(Cell){x,y},0,0) == PLACE_OK)
                grill = city_branch_buy(city,&town,GRILL,2,(Cell){x,y},0);
    CHECK(grill && !city_work_slots(city,&day)); // Both workers are busy.
    CHECK(!day_build_step(&day,100) && !city_branches_step(city,100,false) && city_send_builder(city,grill));
    resume("BBC7","BBF1");
    CHECK(day.builder == -branch_target(GRILL,2) && city_location(city,grill)->construction == SECOND_GRILL_BUILD-100);
    CHECK(day.construction[KEVIN_LOT] == build_time(0)-100 && branch_sites_any(day.branch_sites));
    day.builder = 0;
    CHECK(day_send_builder(&day,KEVIN_LOT));
    resume("BBC7","BBF1");
    CHECK(day.builder == -(KEVIN_LOT+1) && !day_present(&day,KEVIN));
    CHECK(day_build_step(&day,build_time(0)) == lot_bit(KEVIN_LOT));
    CHECK(city_branches_step(city,SECOND_GRILL_BUILD,false) && !branch_sites_any(day.branch_sites));
    build_home(1);
    CHECK(day_build_step(&day,build_time(1)) == lot_bit(REG_LOT));
    resume("BBC7","BBF1");
    CHECK(day_present(&day,KEVIN) && day_present(&day,REG) && !day.builder && city_work_slots(city,&day) == 2);
    leave();
}

/* ---- screens ------------------------------------------------------------- */

static Game game;
static Art art;

// Exercise the desktop press, capture and release path without a window.
// Keep this simulated device local to the test; render probes also use
// these town fixtures alongside the normal input translation unit.
enum { DOWN = 1, HELD, UP };
static int pointer_phase;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && pointer_phase == DOWN)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (pointer_phase == DOWN || pointer_phase == HELD))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && pointer_phase == UP)
#define IsKeyPressed(k) false
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) false
#define GetMouseWheelMove() 0
#define editor_update homes_input
#define editor_cancel_pointer homes_cancel
#include "platform/input.c"
#undef editor_cancel_pointer
#undef editor_update
#undef GetMouseWheelMove
#undef IsKeyDown
#undef IsKeyPressedRepeat
#undef IsKeyPressed
#undef IsMouseButtonReleased
#undef IsMouseButtonDown
#undef IsMouseButtonPressed

static void pointer_at(Viewport view, Vector2 p, int phase)
{
    pointer_phase = phase;
    game.pointer = viewport_pointer(view,(Vector2){roundf(p.x*view.scale),roundf(p.y*view.scale)});
    homes_input(&game,&art,1.f/60);
}

static Action button_at(int x, int y, ActionType type)
{
    game.pointer = (Vector2){x,y};
    Action hit = menus(&game,&art,false);
    if (hit.type != type)
        fprintf(stderr,"At (%d, %d), panel %d: expected action %d, got %d (%d)\n",
                x,y,game.panel,type,hit.type,hit.value);
    CHECK(hit.type == type);
    return hit;
}

static void press(int x, int y, ActionType type)
{
    editor_action(&game,button_at(x,y,type));
}

static void act(ActionType type, int value)
{
    editor_action(&game,(Action){type,value});
}

static void play(FirstDay d)
{
    CHECK(day_valid(&d));
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 146;
    game.day = d;
    CHECK(day_town(&game.day,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
}

// Nine homes fill the first page. The pager sits in the tab below them.
static void open_homes(int page)
{
    act(ACT_BUILD,0);
    press(575,148,ACT_BUILD_PAGE);
    press(400,650,ACT_BUILD_PAGE);
    CHECK(game.panel == BUILD_PANEL && game.build_page == HOMES_PAGE);
    button_at(496,650,ACT_BLOCK);
    if (page) press(602,650,ACT_BUILD_PAGE);
    CHECK(game.build_page == HOMES_PAGE+page);
    if (game.build_page == MORE_HOMES_PAGE) button_at(602,650,ACT_BLOCK);
}

static Action card_at(int n, bool button, ActionType type)
{
    return button_at(139+341*(n%3)+(button ? 207 : 55),188+146*(n/3)+(button ? 113 : 60),type);
}

static void move_in(int i)
{
    FirstDay *d = &game.day;
    int who = homes[i].who, lot = homes[i].lot, kind = homes[i].kind, xp = d->kitchen.xp;
    int card = HOMES_PER_PAGE+i;
    CHECK(!strcmp(card_hint(&game,lot,true),TextFormat("Welcome %s   +%d XP",homes[i].name,homes[i].xp)));
    d->kitchen.coins = homes[i].price-1;
    open_homes(card/HOMES_PER_PAGE);
    card_at(card%HOMES_PER_PAGE,true,ACT_BLOCK);
    ++d->kitchen.coins;
    CHECK(card_at(card%HOMES_PER_PAGE,false,ACT_LOT).value == lot);
    editor_action(&game,card_at(card%HOMES_PER_PAGE,true,ACT_LOT));
    CHECK(game.panel == NO_PANEL && game.tool == PLACE && game.preview.kind == kind);
    CHECK(placement_needs_work(&game) && construction_site(&game,kind) < 0);
    game.preview = spot(d,kind,0);
    game.pinned = true;
    act(ACT_CONFIRM,0);
    CHECK(!d->kitchen.coins && d->construction[lot] == build_time(i));
    CHECK(construction_site(&game,kind) == lot && !day_present(d,who));

    int index = day_lot_index(d,lot);
    story_click(&game,index);
    CHECK(game.panel == CONSTRUCTION_PANEL && game.construction_lot == lot);
    game.cue = CUE_NONE;
    story_build_step(&game,build_time(i));
    CHECK(day_present(d,who) && resident_available(&game,who));
    CHECK(!strcmp(game.message,TextFormat("%s moved in!",homes[i].name)));
    CHECK(!game.arrivals && game.cue == CUE_READY && game.speech == SPEECH_NONE); // No film, no voice.
    CHECK(d->kitchen.xp == xp+homes[i].xp && d->kitchen.coins == homes[i].coins);
    CHECK(resident_box(&game,who).height > 80);
    for (int n = 0; n < 3; ++n) story_milestone(&game,story_stage(d));
    CHECK(game.panel == NO_PANEL && !game.pending_talk); // Nor a conversation.

    // Rent waits at the front door.
    story_click(&game,index);
    CHECK(d->kitchen.coins == homes[i].coins && !strncmp(game.message,catalog[kind].name,strlen(catalog[kind].name)));
    CHECK(strstr(game.message,"rent ready in"));
    d->household_rent[who-FRANK] = 1;
    CHECK(day_rent_step(d,1));
    FirstDay paid = *d;
    CHECK(day_take_rent(&paid,who));
    story_click(&game,index);
    CHECK(d->kitchen.coins == paid.kitchen.coins && d->kitchen.xp == paid.kitchen.xp && day_valid(d));
    CHECK(!strncmp(game.message,"Rent collected!",15));

    open_homes(card/HOMES_PER_PAGE);
    CHECK(card_at(card%HOMES_PER_PAGE,false,ACT_MOVE).value == index); // One of each: now it only moves.
    act(ACT_CLOSE,0);
}

static void cards(void)
{
    // Kevin's card counts along. Reg's names what he waits for.
    FirstDay start = opening_town();
    for (int n = 0; n <= 24; n += 12) {
        start.fishing_done = n;
        start.fishing_seed = 1;
        play(start);
        CHECK(!strcmp(card_hint(&game,KEVIN_LOT,false),TextFormat("%d of 25 catches",n)));
        CHECK(!strcmp(card_hint(&game,REG_LOT,false),"Level 21 + Bakery"));
        open_homes(1);
        for (int i = 0; i < HOMES; ++i) {
            card_at(i,true,ACT_BLOCK);
            act(ACT_LOT,homes[i].lot);
            CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
        }
    }
    CHECK(MORE_HOMES_PAGE == HOMES_PAGE+1);
    press(496,650,ACT_BUILD_PAGE); // Back to the first page, or over to the shops.
    CHECK(game.build_page == HOMES_PAGE);
    press(850,650,ACT_BUILD_PAGE);
    CHECK(game.build_page == 1);
    act(ACT_BUILD_PAGE,MORE_HOMES_PAGE+1);
    CHECK(game.build_page == 1);

    welcome(&start);
    start.newcomer_line[0] = LINES_DONE; // Bill has already asked about the Bakery.
    play(start);
    for (int i = 0; i < HOMES; ++i) move_in(i);
}

// Twenty-five names fill a page of the Level panel, fifteen pupils one of the roster.
static void lists(void)
{
    play(settled(full_town()));
    FirstDay *d = &game.day;
    act(ACT_LEVEL,0);
    CHECK(game.panel == LEVEL_PANEL && !game.level_page && RESIDENTS_PER_PAGE == 25);
    for (int who = 0; who < RESIDENTS_PER_PAGE; ++who) {
        Action hit = button_at(208+150*(who%5),269+28*(who/5),day_present(d,who) ? ACT_FOLLOW : ACT_BLOCK);
        if (day_present(d,who)) CHECK(hit.value == who);
    }
    button_at(747,239,ACT_BLOCK);
    press(853,239,ACT_LEVEL_PAGE);
    CHECK(game.panel == LEVEL_PANEL && game.level_page == 1);
    button_at(853,239,ACT_BLOCK);
    for (int i = 0; i < HOMES; ++i) CHECK(button_at(208+150*(i%5),269+28*(i/5),ACT_FOLLOW).value == homes[i].who);
    button_at(208+150*(HOMES%5),269+28*(HOMES/5),ACT_BLOCK);
    act(ACT_LEVEL_PAGE,2);
    act(ACT_LEVEL_PAGE,-1);
    act(ACT_LEVEL_PAGE,INT_MAX);
    CHECK(game.level_page == 1);
    press(747,239,ACT_LEVEL_PAGE);
    CHECK(!game.level_page);
    act(ACT_LEVEL_PAGE,1);
    press(208,269,ACT_FOLLOW);
    CHECK(game.panel == NO_PANEL && game.following == KEVIN+1);
    story_deselect(&game);
    act(ACT_LEVEL,0);
    CHECK(game.panel == LEVEL_PANEL && !game.level_page); // It opens where everybody knows their way.
    act(ACT_CLOSE,0);

    act(ACT_SCHOOL_PANEL,FIELD_TRIP);
    CHECK(game.panel == SCHOOL_PANEL && PUPILS_PER_PAGE == 15);
    act(ACT_CLASS_PAGE,school_roster_pages());
    act(ACT_CLASS_PAGE,-1);
    act(ACT_CLASS_PAGE,INT_MAX);
    CHECK(!game.class_page);
    for (int i = 0; i < HOMES; ++i) {
        int at = 13+i;
        Action hit = button_at(661+98*(at%5),243+58*(at/5),ACT_CLASS_GUEST);
        CHECK(hit.value == homes[i].who);
        editor_action(&game,hit);
    }
    CHECK(game.class_guests == (resident_bit(KEVIN) | resident_bit(REG)));
    act(ACT_CLASS_START,FIELD_TRIP);
    CHECK(d->school.kind == FIELD_TRIP && d->school.members == (resident_bit(PUFF) | resident_bit(KEVIN) | resident_bit(REG)));
}

/* ---- on the street ------------------------------------------------------- */

// Everybody but one stays where he is, so that only the tested walk decides.
static int mover;
static void still(int who)
{
    mover = who;
    for (int i = 0; i < RESIDENT_COUNT; ++i) game.walkers[i].rest = i == who ? 0 : INT_MAX/2;
}

// A change to the town makes the others plan again. Keep them where they are.
static void rearranged(int kind)
{
    CHECK(story_layout_changed(&game,kind));
    still(mover);
}

static void restart(int who)
{
    FirstDay d = game.day;
    reload(&d);
    play(d);
    CHECK(game.panel == NO_PANEL);
    still(who);
}

static void stand(int who, Cell c)
{
    CHECK(town_at(&game.town,footprints,c) < 0 && town_inside(c));
    Walker *w = &game.walkers[who];
    w->cell = c;
    w->position = (Vector2){c.x,c.y};
    w->phase = STROLL;
    w->remaining = w->elapsed = w->rest = 0;
}

// Nobody but the two of them within six tiles of that place.
static bool deserted(Cell c, Footprint f)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        Cell p = game.walkers[i].cell;
        if (i != KEVIN && i != REG && day_present(&game.day,i) && p.x >= c.x-6 && p.x < c.x+f.w+6 && p.y >= c.y-6 && p.y < c.y+f.h+6) return false;
    }
    return true;
}

// Move a home to a place with free sand on all sides. The others go back to
// their doorsteps first, so that nobody is in the way by chance.
static Object clearing_for(int i, int facing)
{
    story_neighbors(&game);
    still(mover);
    FirstDay *d = &game.day;
    int index = day_lot_index(d,homes[i].lot);
    Object o = game.town.objects[index];
    Footprint f = footprints[homes[i].kind];
    for (o.y = 4; o.y < TOWN_SIZE-8; ++o.y)
        for (o.x = 4; o.x < TOWN_SIZE-8; ++o.x) {
            bool room = day_check_facing(d,&game.town,o,index,facing) == PLACE_OK && deserted((Cell){o.x,o.y},f);
            for (int y = -4; room && y < f.h+4; ++y)
                for (int x = -4; room && x < f.w+4; ++x) {
                    int at = town_at(&game.town,footprints,(Cell){o.x+x,o.y+y});
                    room = at < 0 || at == index;
                }
            if (!room) continue;
            CHECK(day_move_facing(d,&game.town,index,(Cell){o.x,o.y},facing));
            rearranged(homes[i].kind);
            return o;
        }
    CHECK(!"No clearing for this home");
    return o;
}

static void start_job(int i)
{
    int who = homes[i].who;
    act(ACT_RESIDENT,who);
    CHECK(game.activity_open && game.focus_who == who);
    act(ACT_WORK_PANEL,who);
    CHECK(game.panel == WORK_PANEL && game.worker == who);
    press(640,536,ACT_WORK_START);
    CHECK(game.panel == NO_PANEL && !strcmp(game.message,homes[i].started));
    CHECK(game.day.work[who].phase == WORK_GOING);
}

static void finish_job(int i)
{
    FirstDay *d = &game.day;
    int who = homes[i].who;
    CHECK(d->work[who].phase == WORK_OUTSIDE);
    day_production_step(d,d->work[who].ticks,false);
    CHECK(d->work[who].phase == WORK_READY);
    int coins = d->kitchen.coins = 0, xp = d->kitchen.xp;
    act(ACT_WORK_CLAIM,who);
    CHECK(d->kitchen.coins == coins+homes[i].pay.coins && d->kitchen.xp == xp+homes[i].pay.xp);
    d->cooldown[who] = 0;
}

static bool at(int who, float x, float y)
{
    Vector2 p = game.walkers[who].position;
    return fabsf(p.x-x) < .001f && fabsf(p.y-y) < .001f;
}

// Kevin's fence is open under the banner, on the side he faces.
static bool gap(Cell c, Object o, int facing)
{
    int edge = facing & 2 ? -1 : 4;
    return facing & 1 ? c.y-o.y == edge && c.x >= o.x && c.x < o.x+4 :
                        c.x-o.x == edge && c.y >= o.y && c.y < o.y+4;
}

static void in_the_yard(Object o, int facing)
{
    const Walker *w = &game.walkers[KEVIN];
    CHECK(w->lifting && w->phase == STROLL && w->left == (facing == 1 || facing == 2));
    CHECK(at(KEVIN,o.x+1.53f,o.y+1.53f) && game.day.work[KEVIN].phase == WORK_OUTSIDE);
    CHECK(!day_away(&game.day,KEVIN) && resident_available(&game,KEVIN) && !w->at_work);
}

// Check the actual Requests button with only the final two residents
// hungry. This also covers bits 31 and 32 when the roster reaches 33.
static void end_of_roster(FirstDay d)
{
    int last = RESIDENT_COUNT-1;
    for (int i = 0; i < last-1; ++i) {
        if (!day_present(&d,i)) continue;
        d.wishes[i].served = 3;
        d.wishes[i].wait = 90;
        d.wish_age[i] = 0;
    }
    for (int i = last-1; i <= last; ++i) d.wishes[i] = (Wish){TOAST,0,3};
    d.kitchen.stock[TOAST] = 2;
    play(d);
    act(ACT_GUIDE,0);
    press(965,77,ACT_QUEST_PAGE);
    CHECK(game.request_offer.line[0].who == last-1 && game.request_offer.line[1].who == last);
    game.day.kitchen.stock[TOAST] = 1;
    button_at(975,615,ACT_BLOCK);
    game.day.kitchen.stock[TOAST] = 2;
    press(975,615,ACT_REQUEST_ACCEPT);
    reload(&game.day);
    CHECK(request_pending(&game.day,last) && request_pending(&game.day,last-1));
}

// A due rent coin used to cover Kevin's Salad at the two smaller zooms.
// Hit the actual markers through the HUD, rounded to physical pixels.
static void stand_markers(FirstDay start)
{
    const int zooms[] = {ZOOM_MIN,ZOOM_HOME,ZOOM_MAX};
    start.kitchen.stock[SALAD] = 1;
    for (int width = 640; width <= 1280; width *= 2)
        for (int z = 0; z < 3; ++z) {
            play(start);
            game.display_width = width;
            game.display_height = width*9/16;
            Viewport v = viewport_fit(width,game.display_height);
            FirstDay *d = &game.day;
            still(KEVIN);
            Object o = clearing_for(0,0);
            stand(KEVIN,(Cell){o.x+5,o.y+1});
            start_job(0);
            for (int t = 0; t < TRIP_LIMIT && !game.walkers[KEVIN].lifting; ++t) walk_step(&game,1);
            walk_step(&game,2*SIM_HZ);
            in_the_yard(o,0);
            game.camera = (TownCamera){project(o.x+1.5f,o.y+1.5f),zooms[z]};
            game.message_time = 0;
            Rectangle meal = meal_cloud_box(&game,KEVIN);
            int x = lroundf((meal.x+43)*v.scale)/v.scale, y = lroundf((meal.y+24.5f)*v.scale)/v.scale;
            CHECK(button_at(x,y,ACT_RESIDENT).value == KEVIN);
            d->household_rent[KEVIN-FRANK] = 1;
            CHECK(day_advance(d,1,false) && !day_rent_left(d,KEVIN));
            reload(d);
            CHECK(button_at(x,y,ACT_RESIDENT).value == KEVIN);
            Ui ui = {.game=&game,.art=&art,.live=true};
            Rectangle boxes[PICKUP_CAPACITY];
            int n = pickup_targets(&ui,boxes), rent = -1;
            for (int j = 0; j < n; ++j) {
                Rectangle b = boxes[j];
                game.pointer = (Vector2){roundf((b.x+b.width/2)*v.scale)/v.scale,
                                         roundf((b.y+b.height/2)*v.scale)/v.scale};
                Action a = menus(&game,&art,false);
                if (a.type == ACT_RENT && a.value == KEVIN_LOT) rent = j;
            }
            CHECK(rent >= 0 && !CheckCollisionRecs(meal,boxes[rent]));
            bool timer = false;
            for (int ty = 114; !timer && ty < 550; ty += 24)
                for (int tx = 300; !timer && tx < 980; tx += 32) {
                    game.pointer = (Vector2){tx,ty};
                    ui.act = (Action){0};
                    activity_hud_avoiding(&ui,boxes,n);
                    if (ui.act.type != ACT_WORK_PANEL || ui.act.value != KEVIN) continue;
                    press(tx,ty,ACT_WORK_PANEL);
                    CHECK(game.panel == WORK_PANEL && game.worker == KEVIN);
                    act(ACT_CLOSE,0);
                    timer = true;
                }
            CHECK(timer && !day_rent_left(d,KEVIN));
            press(x,y,ACT_RESIDENT);
            CHECK(game.activity_open && game.focus_who == KEVIN && !day_rent_left(d,KEVIN));
            story_deselect(&game);
            game.drag_food = SALAD;
            CHECK(button_at(x,y,ACT_RESIDENT).value == KEVIN);
            story_drop(&game,KEVIN);
            game.drag_food = -1;
            CHECK(!d->kitchen.stock[SALAD] && !day_rent_left(d,KEVIN) && d->work[KEVIN].phase == WORK_OUTSIDE);
            Rectangle b = boxes[rent];
            int coins = d->kitchen.coins;
            press(lroundf((b.x+b.width/2)*v.scale)/v.scale,lroundf((b.y+b.height/2)*v.scale)/v.scale,ACT_RENT);
            CHECK(d->kitchen.coins == coins+60 && day_rent_left(d,KEVIN) == KEVIN_RENT_TICKS);
        }
}

static FirstDay at_posts(Cell stand_at, Cell door_at)
{
    FirstDay d = opening_town();
    welcome(&d);
    d.newcomer_line[0] = LINES_DONE;
    d.kitchen.stock[SALAD] = d.kitchen.stock[BURGER] = 1;
    add(&d,&(Object){SALTY_SPITOON,door_at.x,door_at.y},1);
    add(&d,&(Object){JELLY_STAND,stand_at.x,stand_at.y},1);
    CHECK(day_work_start(&d,KEVIN) && day_work_start(&d,REG));
    play(d);
    for (int i = 0; i < TRIP_LIMIT; ++i) {
        walk_step(&game,1);
        day_advance(&game.day,1,false);
        if (game.day.work[KEVIN].phase == WORK_OUTSIDE && game.day.work[REG].phase == WORK_OUTSIDE) break;
    }
    walk_step(&game,2*SIM_HZ);
    for (int who = KEVIN; who <= REG; ++who) {
        CHECK(game.day.work[who].phase == WORK_OUTSIDE && day_timed_wish(&game.day,who));
        game.day.wish_age[who] = WISH_TICKS-25*SIM_HZ;
    }
    return game.day;
}

static Vector2 food_point(Rectangle b)
{
    return (Vector2){b.x+43,b.y+24.5f};
}

// Both hit boxes and the space above them for the final countdown must
// stay clear, even between pointer down and release on a rent tick.
static void post_targets(Viewport view, const Rectangle meals[2], int due)
{
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle pickups[PICKUP_CAPACITY], clocks[2];
    int n = pickup_targets(&ui,pickups);
    CHECK(n == (due & 1)+(due >> 1));
    for (int j = 0; j < ui.pending_count; ++j) {
        Rectangle b = ui.pending_rent[j];
        game.pointer = (Vector2){b.x+b.width/2,b.y+b.height/2};
        CHECK(menus(&game,&art,false).type != ACT_RENT);
    }
    for (int i = 0; i < 2; ++i) {
        int who = KEVIN+i;
        Rectangle b = meal_cloud_box(&game,who);
        CHECK(!memcmp(&b,&meals[i],sizeof b));
        clocks[i] = (Rectangle){b.x,b.y-16,b.width,b.height+16};
        for (int j = 0; j < n; ++j) CHECK(!CheckCollisionRecs(clocks[i],pickups[j]));
        Vector2 p = food_point(b);
        int x = roundf(p.x*view.scale)/view.scale, y = roundf(p.y*view.scale)/view.scale;
        for (int dx = -20; dx <= 20; dx += 20)
            for (int dy = -20; dy <= 20; dy += 20)
                CHECK(button_at(x+dx,y+dy,ACT_RESIDENT).value == who);
        for (int dx = -24; dx <= 24; dx += 12) {
            game.pointer = (Vector2){x+dx,y-32};
            ui.act = (Action){0};
            activity_hud_avoiding(&ui,pickups,n);
            CHECK(ui.act.type != ACT_WORK_PANEL);
        }
    }
    CHECK(!CheckCollisionRecs(clocks[0],clocks[1]));
    int found = 0;
    for (int j = 0; j < n; ++j) {
        Rectangle b = pickups[j];
        game.pointer = (Vector2){roundf((b.x+b.width/2)*view.scale)/view.scale,
                                 roundf((b.y+b.height/2)*view.scale)/view.scale};
        Action hit = menus(&game,&art,false);
        if (hit.type == ACT_RENT && hit.value == KEVIN_LOT) found |= 1;
        if (hit.type == ACT_RENT && hit.value == REG_LOT) found |= 2;
    }
    CHECK(found == due);
}

static void collect_post_rent(Viewport view, int i)
{
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle pickups[PICKUP_CAPACITY];
    int n = pickup_targets(&ui,pickups);
    for (int j = 0; j < n; ++j) {
        Rectangle b = pickups[j];
        Vector2 p = {b.x+b.width/2,b.y+b.height/2};
        game.pointer = p;
        Action hit = menus(&game,&art,false);
        if (hit.type != ACT_RENT || hit.value != homes[i].lot) continue;
        int coins = game.day.kitchen.coins, xp = game.day.kitchen.xp;
        pointer_at(view,p,DOWN);
        pointer_at(view,p,UP);
        CHECK(game.day.kitchen.coins == coins+homes[i].rent.coins && game.day.kitchen.xp == xp+homes[i].rent.xp);
        CHECK(rent_left(&game.day,i) == rent_time(i) && !day_take_rent(&game.day,homes[i].who));
        return;
    }
    CHECK(!"Missing rent at a worker's post");
}

// At both ends of a worker's timer the middle is painted but the four
// corners are clear. Check the actual menu hit, even with no wish below.
static Vector2 post_timer(int who, Viewport view)
{
    Rectangle controls[POST_CONTROLS];
    CHECK(post_controls(&game,&art,controls) == 8);
    Rectangle timer = controls[6+who-KEVIN];
    Vector2 p = {timer.x+timer.width/2,timer.y+timer.height/2};
    CHECK(timer.width == 114 && timer.height == 52);
    for (int side = -1; side <= 1; side += 2) {
        int x = roundf((p.x+side*52)*view.scale)/view.scale;
        int y = roundf(p.y*view.scale)/view.scale;
        CHECK(button_at(x,y,ACT_WORK_PANEL).value == who);
        for (int edge = -1; edge <= 1; edge += 2) {
            game.pointer = (Vector2){x,y+edge*20};
            CHECK(CheckCollisionPointRec(game.pointer,timer));
            CHECK(menus(&game,&art,false).type != ACT_WORK_PANEL);
        }
    }
    return p;
}

// Keep the pointer over the other order across the start or end of the
// reaction. Even the hidden order still anchors its own timer and rent.
static void post_release(Viewport view, const Rectangle meals[2], int first, bool end)
{
    int diner = KEVIN+first, other = KEVIN+1-first;
    int food = game.day.wishes[other].food;
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle before[PICKUP_CAPACITY], after[PICKUP_CAPACITY];
    int n = pickup_targets(&ui,before);
    CHECK(n == 2 && game.meals[diner].left == MEAL_TICKS);
    Vector2 timer = post_timer(diner,view);
    animate_steps(&game,MEAL_TICKS-1+(end ? CELEBRATION_TICKS : 0));
    CHECK(game.meals[diner].left == !end && game.celebration_left[diner] == end);
    Vector2 p = food_point(meals[1-first]);
    pointer_at(view,meal_center(&game,food),DOWN);
    pointer_at(view,p,HELD);
    CHECK(game.drag_food == food);
    animate_steps(&game,1);
    CHECK(game.celebration_left[diner] == (end ? 0 : CELEBRATION_TICKS));
    pointer_at(view,p,UP);
    CHECK(!game.day.kitchen.stock[food] && game.meals[other].left == MEAL_TICKS);
    CHECK(pickup_targets(&ui,after) == n && !memcmp(before,after,n*sizeof *after));
    pointer_at(view,timer,DOWN);
    pointer_at(view,timer,UP);
    CHECK(game.panel == WORK_PANEL && game.worker == diner);
    act(ACT_CLOSE,0);
    for (int i = 0; i < 2; ++i) {
        Rectangle box = meal_cloud_box(&game,KEVIN+i);
        CHECK(!memcmp(&box,&meals[i],sizeof box));
    }
}

// Hold the opposite timer through both a reaction boundary and the rent
// tick. First release off the timer to check cancellation, then on it.
static void timer_maturity(Viewport view, int diner, bool end)
{
    int other = diner == REG ? KEVIN : REG;
    int food = game.day.wishes[diner].food;
    Vector2 meal = food_point(meal_cloud_box(&game,diner));
    pointer_at(view,meal_center(&game,food),DOWN);
    pointer_at(view,meal,HELD);
    pointer_at(view,meal,UP);
    CHECK(game.meals[diner].left == MEAL_TICKS);
    animate_steps(&game,MEAL_TICKS-1+(end ? CELEBRATION_TICKS : 0));
    CHECK(game.meals[diner].left == !end && game.celebration_left[diner] == end);
    game.day.household_rent[KEVIN-FRANK] = 1;
    game.day.household_rent[REG-FRANK] = 1;
    int wallet = game.day.kitchen.coins;
    Vector2 p = post_timer(other,view);
    p.x += end ? -52 : 52;
    pointer_at(view,p,DOWN);
    pointer_at(view,meal,HELD);
    pointer_at(view,meal,UP);
    CHECK(!game.panel && !game.activity_open && !game.pressed);
    Rectangle before[POST_CONTROLS], after[POST_CONTROLS];
    CHECK(post_controls(&game,&art,before) == 8);
    pointer_at(view,p,DOWN);
    animate_steps(&game,1);
    CHECK(game.celebration_left[diner] == (end ? 0 : CELEBRATION_TICKS));
    CHECK(day_advance(&game.day,1,false));
    CHECK(post_controls(&game,&art,after) == 8 && !memcmp(before,after,8*sizeof *before));
    pointer_at(view,p,HELD);
    pointer_at(view,p,UP);
    CHECK(game.panel == WORK_PANEL && game.worker == other && game.day.kitchen.coins == wallet);
    CHECK(!day_rent_left(&game.day,KEVIN) && !day_rent_left(&game.day,REG));
    act(ACT_CLOSE,0);
}

static void neighboring_workers(Cell stand_at, Cell door_at)
{
    FirstDay d = at_posts(stand_at,door_at);
    d.household_rent[REG-FRANK] = 1;
    d.household_rent[KEVIN-FRANK] = 2;
    for (int width = 640; width <= 1280; width *= 2) {
        Viewport view = viewport_fit(width,width*9/16);
        for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
            TownCamera camera = {project(stand_at.x+1.5f,stand_at.y+1.5f),z};
            play(d);
            game.display_width = width;
            game.display_height = width*9/16;
            game.camera = camera;
            Rectangle meals[] = {meal_cloud_box(&game,KEVIN),meal_cloud_box(&game,REG)};
            post_targets(view,meals,0);
            pointer_at(view,food_point(meals[0]),DOWN);
            CHECK(day_advance(&game.day,1,false));
            post_targets(view,meals,2);
            pointer_at(view,food_point(meals[0]),UP);
            CHECK(game.activity_open && game.focus_who == KEVIN && !day_rent_left(&game.day,REG));
            story_deselect(&game);
            CHECK(day_advance(&game.day,1,false));
            post_targets(view,meals,3);
            FirstDay both = game.day;
            reload(&both);
            collect_post_rent(view,1);
            post_targets(view,meals,1);
            collect_post_rent(view,0);
            post_targets(view,meals,0);
            for (int i = 0; i < 2; ++i) {
                play(d);
                game.display_width = width;
                game.display_height = width*9/16;
                game.camera = camera;
                timer_maturity(view,KEVIN+i,width == 1280);
                play(both);
                game.display_width = width;
                game.display_height = width*9/16;
                game.camera = camera;
                post_targets(view,meals,3);
                int who = KEVIN+i, food = game.day.wishes[who].food;
                Vector2 p = food_point(meals[i]);
                pointer_at(view,p,DOWN);
                pointer_at(view,p,UP);
                CHECK(game.activity_open && game.focus_who == who && game.day.kitchen.coins == d.kitchen.coins);
                story_deselect(&game);
                pointer_at(view,meal_center(&game,food),DOWN);
                pointer_at(view,p,HELD);
                CHECK(game.drag_food == food && game.day.kitchen.stock[food] == 1);
                pointer_at(view,p,UP);
                CHECK(!game.day.kitchen.stock[food] && game.day.wishes[who].served == d.wishes[who].served+1);
                CHECK(!day_rent_left(&game.day,KEVIN) && !day_rent_left(&game.day,REG));
                CHECK(game.day.kitchen.stock[i ? SALAD : BURGER] == 1);
                post_release(view,meals,i,width == 1280);
                collect_post_rent(view,i);
                collect_post_rent(view,1-i);
            }
        }
    }
}

static void open_block(Viewport view, int zoom)
{
    game_init(&game);
    game.mode = STORY;
    game.display_width = view.width;
    game.display_height = view.height;
    CHECK(city_slot_load(&game.city,path,15) && city_attach(game.city,&game.day));
    CHECK(day_town(&game.day,&game.town) && city_validate_layout(game.city,&game.town));
    game.camera = (TownCamera){project(-4.5f,-4.5f),zoom};
    story_neighbors(&game);
}

// Signed parcels, no restaurant branches. Reserve the blue house's roof
// even on the last tick before its rent and both Story rents come due.
static void post_neighbors(int count)
{
    FirstDay d = settled(full_town());
    CHECK(passport_claim(&d,PASSPORT_LAST,NULL));
    settle(d);
    for (int y = -8; y <= 5; ++y)
        for (int x = -8; x <= 5; ++x) {
            Cell at = {x,y};
            if ((x >= 0 && y >= 0) || !city_obstacle(city,at)) continue;
            CHECK(city_clear(city,at,0));
            day.outer_cleared = true;
        }
    turn(KEVIN_LOT,(Cell){-6,-6},0);
    turn(REG_LOT,(Cell){-1,-6},0);
    Cell sites[] = {{-3,0},{-6,0},{-1,-2},{-7,3},{2,-3}};
    for (int i = 0; i < count; ++i) {
        CityId id = city_house_buy(city,&town,sites[i],0);
        CHECK(id);
        city_houses_away(city,HOUSE_BUILD,false);
        int kind = city_house_kind(id);
        HouseFrame f = house_frame(kind);
        art.objects[kind] = (Texture2D){.id=1,.width=f.width,.height=f.height};
    }
    city_wishes_init(city);
    CHECK(!city_branch_count(city) && city_occupied_homes(city) == (size_t)count);
    for (int i = 0; i < count; ++i) city->homes[i].rent = 1;
    for (int i = KEVIN; i <= REG; ++i) {
        CHECK(day_work_start(&day,i) && day_work_enter(&day,i));
        day.household_rent[i-FRANK] = 1;
    }
    day.kitchen.stock[SALAD] = day.kitchen.stock[BURGER] = 1;
    CHECK(city_slot_save(city,path));
    file_size = read_file(saved);
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        Viewport view = viewport_fit(640,360);
        write_file(saved,file_size);
        open_block(view,z);
        Rectangle orders[] = {meal_cloud_box(&game,KEVIN),meal_cloud_box(&game,REG)};
        post_targets(view,orders,0);
        city_street_step(game.city,1,false);
        CHECK(day_advance(&game.day,1,false));
        post_targets(view,orders,3);
        CHECK(city_slot_save(game.city,path));
        city_free(game.city);
        open_block(view,z);
        post_targets(view,orders,3);
        int balance = game.day.kitchen.coins;
        for (int i = 0; i < count; ++i) {
            const CityHome *home = city_home(game.city,i);
            Rectangle b = object_box(&game,&art,home_object(home),home->facing);
            float r = fminf(28,27*zoom_scale(z));
            Vector2 p = {b.x+b.width/2,b.y-r-8};
            CHECK(!home->rent);
            for (int j = 0; j < 2; ++j)
                CHECK(!CheckCollisionCircleRec(p,r+6,meal_clearance(orders[j])));
            pointer_at(view,p,DOWN);
            pointer_at(view,p,UP);
            CHECK(home->rent == HOUSE_RENT && !city_house_collect(game.city,home->id,NULL));
            CHECK(game.day.kitchen.coins == balance+HOUSE_COINS*(i+1));
        }
        post_targets(view,orders,3);
        collect_post_rent(view,0);
        collect_post_rent(view,1);
        city_free(game.city);
        game.city = NULL;
    }
    for (int i = CIVILIAN_HOME; i <= CIVILIAN_LAST; ++i) art.objects[i] = (Texture2D){0};
    leave();
}

// A numbered Grill pushes these coins up into a meal, down into Kevin's
// timer or across Reg's timer. Use each roof's final position, including
// after saving with all three rents due.
static void shifted_post_rents(void)
{
    // Style, house, second Grill, Grill facing and zoom from the signed
    // parcel sweep. Rebuild each address before saving, including the
    // near-tangent cases where rounding differs between the two windows.
    static const struct { int index; Cell house, shop; int facing, zoom; } cases[] = {
        {3,{5,-4},{0,-9},1,3}, {2,{4,-4},{0,-9},1,4}, {2,{3,-4},{-1,-9},1,4},
        {1,{4,-4},{0,-9},1,4}, {1,{4,-4},{0,-9},1,3}, {1,{3,-4},{-1,-9},1,4},
        {4,{-5,0},{-9,-3},0,5}, {3,{-4,5},{-8,2},0,2}, {3,{-4,5},{-7,1},1,2},
        {3,{-4,2},{-9,-2},0,5}, {3,{-4,2},{-7,-1},1,4}, {3,{-4,2},{-7,-1},0,4},
        {3,{-4,1},{-9,-3},0,5}, {2,{-4,5},{-8,2},0,2}, {2,{-4,5},{-7,1},1,2},
        {2,{-3,2},{-7,-2},0,1}, {2,{-3,2},{-7,-1},0,2}, {2,{-3,2},{-6,-2},1,2},
        {2,{-3,2},{-6,-2},1,1}, {1,{-4,5},{-8,1},0,1}, {1,{-4,3},{-8,-1},0,0},
        {1,{-4,3},{-7,-1},1,0}, {1,{-4,2},{-8,-1},0,1}, {1,{-4,2},{-7,-2},1,1},
        {1,{-3,2},{-6,-2},1,2}, {0,{-5,4},{-8,2},0,2}, {0,{-5,4},{-7,1},1,2},
        {0,{-5,2},{-8,0},0,3}, {0,{-5,2},{-7,-1},1,3}, {0,{-5,1},{-9,-2},0,5},
        {0,{-5,0},{-9,-3},0,5}, {0,{-4,1},{-7,-1},0,2}, {0,{-4,1},{-6,-2},1,2},
        {3,{0,-4},{-4,-9},1,2}, {4,{-4,0},{-7,-2},0,1}, {3,{-3,2},{-7,-1},0,1},
        {3,{-3,2},{-6,-2},1,1}, {3,{-2,1},{-6,-2},0,2}, {3,{-2,1},{-6,-2},0,1},
        {2,{-4,2},{-8,-2},1,1}, {2,{-4,2},{-8,-1},0,1}, {2,{-3,2},{-7,-2},1,1},
        {2,{-3,2},{-7,-1},0,1}, {2,{-3,1},{-7,-2},0,2}, {2,{-3,1},{-7,-2},0,1},
        {2,{-2,1},{-6,-2},0,2}, {2,{-2,1},{-6,-2},0,1}, {1,{-4,3},{-8,-1},1,0},
        {1,{-4,2},{-8,-2},1,1}, {1,{-3,2},{-7,-2},1,0}, {1,{-3,2},{-7,-2},0,0},
        {1,{-3,2},{-7,-1},0,2}, {1,{-3,2},{-7,-1},0,1}, {1,{-3,2},{-7,-1},0,0},
        {1,{-3,2},{-6,-2},1,1}, {1,{-3,2},{-6,-2},1,0}, {1,{-3,1},{-7,-2},0,2},
        {1,{-3,1},{-7,-2},0,1}, {1,{-2,1},{-6,-2},0,2}, {1,{-2,1},{-6,-2},0,1},
        {1,{-2,1},{-6,-2},0,0}, {0,{-3,0},{-6,-2},0,2},
        // A narrow roof needs clearance beside the house to avoid a wish
        // farther down the street.
        {1,{-3,-1},{-9,-6},0,0}, {1,{-2,2},{-5,0},0,0}
    };
    art.objects[KRUSTY_KRAB] = (Texture2D){.id=1,.width=682,.height=546};
    for (int k = CIVILIAN_HOME; k <= CIVILIAN_LAST; ++k) {
        HouseFrame f = house_frame(k);
        art.objects[k] = (Texture2D){.id=1,.width=f.width,.height=f.height};
    }
    FirstDay d = full_town();
    welcome(&d);
    d.chum_made = d.chum_served = d.wishes[PLANKTON].served = 1;
    d.lab_done = d.work_done[PLANKTON] = 1;
    const int extra[] = {CHUMINATOR,WORKSHOP,GYM};
    for (size_t i = 0; i < sizeof extra/sizeof *extra; ++i) {
        Object site = spot(&d,extra[i],0);
        add(&d,&site,1);
    }
    CHECK(day_welcome_gene(&d) && day_welcome_neptune(&d));
    d = settled(d);
    CHECK(day_population(&d) == RESIDENT_COUNT && passport_claim(&d,PASSPORT_LAST,NULL));
    for (size_t t = 0; t < sizeof cases/sizeof *cases; ++t) {
        settle(d);
        land(-1,1);
        for (int y = -9; y <= 16; ++y)
            for (int x = -9; x <= 6; ++x) {
                Cell at = {x,y};
                if ((x >= 0 && y >= 0) || !city_obstacle(city,at)) continue;
                CHECK(city_clear(city,at,0));
                day.outer_cleared = true;
            }
        turn(KEVIN_LOT,(Cell){-6,-6},0);
        turn(REG_LOT,(Cell){-1,-6},0);
        Cell sites[] = {{-9,11},{-7,11},{-5,11},{-3,11},{-8,14}};
        int index = cases[t].index;
        sites[index] = cases[t].house;
        for (int i = 0; i < 5; ++i) {
            CHECK(city_house_buy(city,&town,sites[i],1));
            city_houses_away(city,HOUSE_BUILD,false);
        }
        city_wishes_init(city);
        CivilianWish *wish = &city->homes[0].wish;
        wish->served = 20;
        wish->offer = 21;
        wish->previous = wish->fallback;
        CityId grill = city_branch_buy(city,&town,GRILL,2,cases[t].shop,cases[t].facing);
        CHECK(grill && city_branches_step(city,SECOND_GRILL_BUILD,false) && city_branch_welcome(city,grill));
        for (int i = 0; i < 5; ++i) city->homes[i].rent = 1;
        for (int i = KEVIN; i <= REG; ++i) {
            CHECK(day_work_start(&day,i) && day_work_enter(&day,i));
            day.household_rent[i-FRANK] = 1;
            day.kitchen.stock[day.wishes[i].food] = 1;
        }
        CHECK(city_slot_save(city,path));
        file_size = read_file(saved);
        for (int width = 640; width <= 1280; width *= 2) {
            Viewport view = viewport_fit(width,width*9/16);
            write_file(saved,file_size);
            open_block(view,cases[t].zoom);
            Rectangle orders[] = {meal_cloud_box(&game,KEVIN),meal_cloud_box(&game,REG)};
            Rectangle before[POST_CONTROLS], controls[POST_CONTROLS];
            CHECK(post_controls(&game,&art,before) == 8);
            city_street_step(game.city,1,false);
            CHECK(day_advance(&game.day,1,false));
            Vector2 point = {0};
            for (int pass = 0; pass < 2; ++pass) {
                post_targets(view,orders,3);
                const CityHome *h = city_home(game.city,index);
                const CityBranch *b = city_branch(game.city,0);
                Rectangle shop = object_box(&game,&art,branch_object(b),b->facing);
                Rectangle number = shop_number_box(&game,KRUSTY_KRAB,shop,b->facing,b,NULL);
                Rectangle roof = roof_rent_box(&game,h);
                Vector2 p = {roof.x+roof.width/2,roof.y+roof.height/2};
                CHECK(CheckCollisionCircleRec(p,roof.width/2,number));
                HomeView v = scene_homes(&game,&art);
                int found = 0;
                for (size_t j = 0; j < v.count; ++j) {
                    HomeSprite s = v.items[j];
                    if (s.home != h || s.fish) continue;
                    CHECK(s.rent_offset.x || s.rent_offset.y);
                    p.x += s.rent_offset.x;
                    p.y += s.rent_offset.y;
                    CHECK(rent_hit(&game,v,s,p) && !CheckCollisionCircleRec(p,roof.width/2,number));
                    ++found;
                }
                CHECK(found == 1);
                free_home_view(v);
                int n = post_controls(&game,&art,controls);
                CHECK(n == 8 && !memcmp(before,controls,n*sizeof *controls));
                for (int i = 0; i < n; ++i) CHECK(!CheckCollisionCircleRec(p,roof.width/2,controls[i]));
                game.pointer = viewport_pointer(view,(Vector2){roundf(p.x*view.scale),roundf(p.y*view.scale)});
                CHECK(menus(&game,&art,false).type == ACT_NONE);
                CHECK(pick_house(&game,&art,game.pointer,NULL) == h->id);
                if (!pass) {
                    point = p;
                    int wallet = game.day.kitchen.coins;
                    Vector2 away = {p.x+64,p.y+42};
                    pointer_at(view,p,DOWN);
                    CHECK(game.rent_press && game.house_press == h->id);
                    pointer_at(view,away,HELD);
                    CHECK(game.panning);
                    pointer_at(view,away,UP);
                    CHECK(!game.panning && !game.pressed && !h->rent && game.day.kitchen.coins == wallet);
                    CHECK(city_slot_update(game.city,path));
                    city_free(game.city);
                    open_block(view,cases[t].zoom);
                    continue;
                }
                CHECK(point.x == p.x && point.y == p.y);
                int wallet = game.day.kitchen.coins;
                pointer_at(view,p,DOWN);
                CHECK(game.rent_press && game.house_press == h->id);
                pointer_at(view,p,HELD);
                pointer_at(view,p,UP);
                CHECK(h->rent == HOUSE_RENT && !city_house_collect(game.city,h->id,NULL));
                CHECK(game.day.kitchen.coins == wallet+HOUSE_COINS && !game.panel && !game.activity_open);
                collect_post_rent(view,0);
                collect_post_rent(view,1);
                CHECK(game.day.kitchen.coins == wallet+155);
            }
            city_free(game.city);
            game.city = NULL;
        }
        leave();
    }
    art.objects[KRUSTY_KRAB] = (Texture2D){0};
    for (int k = CIVILIAN_HOME; k <= CIVILIAN_LAST; ++k) art.objects[k] = (Texture2D){0};
}

static void walk_past_posts(int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        ++game.clock.ticks;
        mood_step(&game,1);
        animate_steps(&game,1);
        day_wish_step(&game.day,1);
        day_advance(&game.day,1,false);
    }
}

// The dish is visible just beyond the timer's normal stroke. The clock
// stays in place while the neighbor walks behind it.
static void passing_dish(Cell stand_at, Cell door_at, int zoom, int ticks, int who)
{
    FirstDay d = at_posts(stand_at,door_at);
    d.household_rent[REG-FRANK] = 1;
    d.household_rent[KEVIN-FRANK] = 2;
    for (int width = 640; width <= 1280; width *= 2) {
        Viewport view = viewport_fit(width,width*9/16);
        play(d);
        game.display_width = width;
        game.display_height = width*9/16;
        game.camera = (TownCamera){project(stand_at.x+1.5f,stand_at.y+1.5f),zoom};
        Rectangle before[POST_CONTROLS], after[POST_CONTROLS];
        CHECK(post_controls(&game,&art,before) == 8);
        walk_past_posts(ticks);
        Vector2 p = food_point(meal_cloud_box(&game,who));
        CHECK(post_controls(&game,&art,after) == 8 && !memcmp(before,after,8*sizeof *before));
        CHECK(roundf(p.x*view.scale) == (who == KRABS ? 203 : 456)*(width/640));
        CHECK(roundf(p.y*view.scale) == (who == KRABS ? (width == 640 ? 174 : 349) : (width == 640 ? 101 : 201)));
        int wallet = game.day.kitchen.coins, food = game.day.wishes[who].food;
        pointer_at(view,p,DOWN);
        pointer_at(view,p,HELD);
        pointer_at(view,p,UP);
        CHECK(!game.panel && game.activity_open && game.focus_who == who);
        CHECK(game.day.kitchen.coins == wallet && game.day.kitchen.stock[food] == 1);
        story_deselect(&game);
        pointer_at(view,meal_center(&game,food),DOWN);
        pointer_at(view,p,HELD);
        pointer_at(view,p,UP);
        CHECK(!game.day.kitchen.stock[food] && game.day.wishes[who].served == d.wishes[who].served+1);
        CHECK(!game.day.wishes[KEVIN].served && !game.day.wishes[REG].served);
        CHECK(!day_rent_left(&game.day,KEVIN) && !day_rent_left(&game.day,REG));
    }
}

// On successive ticks a small move within the intersection of two burger
// orders changes which resident is closer. Only that one should eat.
static void shared_burger(void)
{
    FirstDay d = at_posts((Cell){10,8},(Cell){16,11});
    d.household_rent[REG-FRANK] = 1;
    d.household_rent[KEVIN-FRANK] = 2;
    for (int width = 640; width <= 1280; width *= 2) {
        Viewport view = viewport_fit(width,width*9/16);
        for (int i = 0; i < 2; ++i) {
            play(d);
            game.display_width = width;
            game.display_height = width*9/16;
            game.camera = (TownCamera){project(11.5f,9.5f),ZOOM_MIN};
            game.walk_seed = 295;
            walk_reset(&game);
            walk_past_posts(175+i);
            int who = i ? REG : KRABS, other = i ? KRABS : REG;
            Vector2 p = i ? (Vector2){670,372} : (Vector2){660,378};
            Rectangle a = meal_cloud_box(&game,who), b = meal_cloud_box(&game,other);
            CHECK(CheckCollisionPointRec(p,a) && CheckCollisionPointRec(p,b));
            CHECK(hypotf(p.x-a.x-a.width/2,p.y-a.y-a.height/2) < hypotf(p.x-b.x-b.width/2,p.y-b.y-b.height/2));
            CHECK(game.day.wishes[who].food == BURGER && game.day.wishes[other].food == BURGER);
            pointer_at(view,meal_center(&game,BURGER),DOWN);
            pointer_at(view,p,HELD);
            pointer_at(view,p,UP);
            CHECK(!game.day.kitchen.stock[BURGER] && game.day.wishes[who].served == d.wishes[who].served+1);
            CHECK(game.day.wishes[other].served == d.wishes[other].served && !game.day.wishes[KEVIN].served);
            CHECK(!day_rent_left(&game.day,KEVIN) && !day_rent_left(&game.day,REG));
        }
    }
}

// Pan until the other side would land under the tray or off the right
// edge. Check a second street on the opposite side of the Stand, too.
static void posts_at_edges(void)
{
    Viewport view = viewport_fit(640,360);
    for (int side = 0; side < 2; ++side) {
        FirstDay d = at_posts((Cell){8,8},side ? (Cell){8,13} : (Cell){13,8});
        d.household_rent[REG-FRANK] = d.household_rent[KEVIN-FRANK] = 0;
        for (int facing = 0; facing < 4; ++facing) {
            for (int lot = KEVIN_LOT; lot <= REG_LOT; ++lot) {
                CHECK(day_town(&d,&town));
                CHECK(day_move_facing(&d,&town,day_lot_index(&d,lot),d.lots[lot],facing));
            }
            reload(&d);
            play(d);
            game.display_width = view.width;
            game.display_height = view.height;
            for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
                game.camera = (TownCamera){project(9.5f,9.5f),z};
                story_pan(&game.camera,(Vector2){side ? 550 : -420,0});
                Rectangle meals[] = {meal_cloud_box(&game,KEVIN),meal_cloud_box(&game,REG)};
                CHECK(meals[0].x > 142 && meals[0].x+meals[0].width < VIEW_W);
                post_targets(view,meals,3);
            }
        }
    }
}

static void yard(int facing, bool sealed)
{
    FirstDay *d = &game.day;
    Walker *w = &game.walkers[KEVIN];
    still(KEVIN);
    Object o = clearing_for(0,facing);
    if (sealed) { // With the opening at the edge of the map nobody can walk in.
        int index = day_lot_index(d,KEVIN_LOT);
        bool moved = false;
        for (int along = 0; along < TOWN_SIZE-4 && !moved; ++along) {
            Cell c = facing & 1 ? (Cell){along,facing & 2 ? 0 : TOWN_SIZE-4} :
                                  (Cell){facing & 2 ? 0 : TOWN_SIZE-4,along};
            moved = deserted(c,footprints[JELLY_STAND]) && day_move_facing(d,&game.town,index,c,facing);
        }
        CHECK(moved);
        rearranged(JELLY_STAND);
        o = game.town.objects[index];
    }
    // He starts behind the yard and has to go all the way around it.
    int back = facing & 2 ? 6 : -3;
    Cell from = facing & 1 ? (Cell){o.x+1,o.y+back} : (Cell){o.x+back,o.y+1};
    if (!sealed) stand(KEVIN,from);
    start_job(0);
    Cell last = w->cell;
    bool transfer = false;
    for (int t = 0; t < 2*TRIP_LIMIT && !w->lifting; ++t) {
        last = w->cell;
        CHECK(town_at(&game.town,footprints,last) < 0);
        transfer |= w->phase == ENTER_HOUSE && w->teleport;
        walk_step(&game,1);
    }
    in_the_yard(o,facing);
    CHECK(transfer == sealed && (sealed || gap(last,o,facing)));
    walk_step(&game,20*SIM_HZ);
    in_the_yard(o,facing);

    // Leaving the game or moving the stand doesn't interrupt him. Neither does lunch.
    day_production_step(d,20*SIM_HZ,false);
    restart(KEVIN);
    in_the_yard(o,facing);
    CHECK(d->work[KEVIN].ticks == 40*SIM_HZ);
    d->wishes[KEVIN] = (Wish){SALAD,0,d->wishes[KEVIN].served};
    d->kitchen.stock[SALAD] = 1;
    game.drag_food = SALAD;
    story_drop(&game,KEVIN);
    CHECK(game.meals[KEVIN].left == MEAL_TICKS && !d->kitchen.stock[SALAD]);
    game.drag_food = -1;
    walk_step(&game,MEAL_TICKS+CELEBRATION_TICKS);
    in_the_yard(o,facing);
    if (!sealed) {
        o = clearing_for(0,(facing+1)%4);
        in_the_yard(o,(facing+1)%4);
        o = clearing_for(0,facing);
        in_the_yard(o,facing);
    }

    finish_job(0);
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && (sealed || gap(w->cell,o,facing)));
    walk_step(&game,DOOR_TICKS);
    CHECK(!w->lifting && w->phase == STROLL && town_at(&game.town,footprints,w->cell) < 0);
    CHECK(at(KEVIN,w->cell.x,w->cell.y) && day_valid(d));
}

// A tall house can hide the opening while a street runs along the fence.
// Kevin still comes out where he can.
static void hidden_opening(void)
{
    const FirstDay base = settled(opening_town());
    int tried = 0;
    for (int facing = 0; facing < 4; ++facing)
        for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i) {
            Cell c = {i%TOWN_SIZE,i/TOWN_SIZE}, front = c;
            *(facing & 1 ? &front.y : &front.x) += facing & 2 ? -4 : 5; // One tile apart.
            FirstDay d = base;
            Town t;
            CHECK(day_town(&d,&t));
            if (!day_move_facing(&d,&t,day_lot_index(&d,KEVIN_LOT),c,facing) ||
                !day_move_facing(&d,&t,day_lot_index(&d,SQUIDWARD_LOT),front,0)) continue;
            d.work[KEVIN] = (IndoorJob){WORK_OUTSIDE,1};
            play(d);
            finish_job(0);
            walk_step(&game,1);
            const Walker *w = &game.walkers[KEVIN];
            int out = facing & 1 ? w->cell.y-c.y : w->cell.x-c.x;
            CHECK(w->phase == EXIT_HOUSE && (facing & 2 ? out <= -1 : out >= 4));
            ++tried;
        }
    CHECK(tried > 1000);
}

// Reg stands beside the arch, or at the corner in front when the house shows its back.
static const Vector2 posts[4] = {{.45f,2}, {2,.45f}, {.25f,2.5f}, {2.5f,.25f}};

static void at_the_door(Object o, int facing)
{
    const Walker *w = &game.walkers[REG];
    CHECK(w->lifting && w->phase == STROLL && w->left == (facing == 1 || facing == 2));
    CHECK(at(REG,o.x+posts[facing].x,o.y+posts[facing].y) && game.day.work[REG].phase == WORK_OUTSIDE);
    CHECK(!day_away(&game.day,REG) && resident_available(&game,REG) && !w->at_work);
    CHECK(town_at(&game.town,footprints,w->cell) < 0);
}

static void go_on_duty(void)
{
    const Walker *w = &game.walkers[REG];
    start_job(1);
    for (int t = 0; t < 2*TRIP_LIMIT && !(w->lifting && w->phase == STROLL); ++t) walk_step(&game,1);
}

static void door(int facing)
{
    FirstDay *d = &game.day;
    Walker *w = &game.walkers[REG];
    still(REG);
    Object o = clearing_for(1,facing);
    stand(REG,(Cell){o.x+4,o.y+4});
    go_on_duty();
    at_the_door(o,facing);
    walk_step(&game,60*SIM_HZ);
    at_the_door(o,facing);
    day_production_step(d,30*60*SIM_HZ,false);
    restart(REG);
    at_the_door(o,facing);
    CHECK(d->work[REG].ticks == 60*60*SIM_HZ);
    o = clearing_for(1,(facing+1)%4);
    at_the_door(o,(facing+1)%4);
    o = clearing_for(1,facing);
    at_the_door(o,facing);

    // Someone puts a lamp on his place. He moves aside and comes back once it is gone.
    Object lamp = {LANTERN,w->cell.x,w->cell.y};
    d->kitchen.coins = 1000;
    CHECK(day_build(d,&game.town,lamp));
    rearranged(LANTERN);
    CHECK(w->lifting && town_at(&game.town,footprints,w->cell) < 0 && at(REG,w->cell.x,w->cell.y));
    CHECK(abs(w->cell.x-o.x) <= 4 && abs(w->cell.y-o.y) <= 4 && d->work[REG].phase == WORK_OUTSIDE);
    CHECK(day_remove_light(d,&game.town,town_at(&game.town,footprints,(Cell){lamp.x,lamp.y})));
    rearranged(LANTERN);
    at_the_door(o,facing);

    // At the end of the shift he steps back onto his tile and walks on from there.
    finish_job(1);
    for (int t = 0; t < 2*SIM_HZ && w->lifting; ++t) walk_step(&game,1);
    CHECK(!w->lifting && w->phase == STROLL && at(REG,w->cell.x,w->cell.y) && day_valid(d));
    w->rest = 0;
    for (int t = 0; t < 10*SIM_HZ && !w->elapsed; ++t) walk_step(&game,1);
    CHECK(w->elapsed);
}

static void come_out(int who)
{
    for (int t = 0; t < VISIT_TICKS && game.day.visits[who]; ++t) {
        day_step(&game.day,1);
        walk_step(&game,1);
    }
    walk_step(&game,2*DOOR_TICKS);
}

// Both still go home for their rent, through whichever side their door is on.
static void go_home(int i, int facing)
{
    FirstDay *d = &game.day;
    int who = homes[i].who;
    Walker *w = &game.walkers[who];
    still(who);
    Object o = clearing_for(i,facing);
    stand(who,(Cell){o.x+footprints[o.kind].w+2,o.y-2});
    Vector2 sill = building_door(o,facing);
    d->household_rent[who-FRANK] = 1;
    CHECK(day_rent_step(d,1) && d->visits[who] == -1);
    for (int t = 0; t < TRIP_LIMIT && d->visits[who] <= 0; ++t) walk_step(&game,1);
    CHECK(d->visits[who] > 0 && at(who,sill.x,sill.y));
    come_out(who);
    CHECK(resident_available(&game,who) && town_at(&game.town,footprints,w->cell) < 0);
    CHECK(day_take_rent(d,who) && day_valid(d));
}

// Kevin walks from there to his yard. Returns the longest time he stood still.
static int pass_by(Cell from, Object door_of, bool rent)
{
    FirstDay *d = &game.day;
    Walker *w = &game.walkers[KEVIN];
    still(KEVIN);
    stand(KEVIN,from);
    if (rent) {
        d->household_rent[KEVIN-FRANK] = 1;
        CHECK(day_rent_step(d,1) && d->visits[KEVIN] == -1);
    } else start_job(0);
    int pause = 0, longest = 0;
    for (int t = 0; !w->lifting && d->visits[KEVIN] <= 0; ++t) {
        Vector2 before = w->position;
        CHECK(t < 3*TRIP_LIMIT);
        walk_step(&game,1);
        at_the_door(door_of,0);
        pause = at(KEVIN,before.x,before.y) ? pause+1 : 0;
        if (pause > longest) longest = pause;
    }
    if (rent) {
        come_out(KEVIN);
        CHECK(day_take_rent(d,KEVIN));
    } else {
        finish_job(0);
        walk_step(&game,1+DOOR_TICKS);
    }
    CHECK(!w->lifting && w->phase == STROLL);
    return longest;
}

// Reg is on duty for an hour and a half. Nobody else may have to wait for that.
static void passers_by(void)
{
    FirstDay *d = &game.day;
    still(REG);
    Object o = clearing_for(1,0);
    stand(REG,(Cell){o.x+4,o.y+4});
    go_on_duty();
    at_the_door(o,0);
    const Cell tile = game.walkers[REG].cell;
    CHECK(tile.x == o.x && tile.y == o.y+2);
    for (int rent = 0; rent < 2; ++rent) CHECK(pass_by((Cell){tile.x-3,tile.y},o,rent) < SIM_HZ);
    // Lamps on both sides of the street leave one way out, across his tile.
    d->kitchen.coins = 1000;
    for (int x = -4; x < 2; ++x)
        for (int y = -1; y < 2; ++y) {
            Cell c = {tile.x+x,tile.y+y};
            if ((!y && x > -4) || town_at(&game.town,footprints,c) >= 0) continue;
            CHECK(day_build(d,&game.town,(Object){LANTERN,c.x,c.y}));
        }
    rearranged(LANTERN);
    at_the_door(o,0);
    for (int rent = 0; rent < 2; ++rent) {
        int longest = pass_by((Cell){tile.x-3,tile.y},o,rent);
        CHECK(longest >= SIM_HZ/2 && longest < 3*SIM_HZ); // He asks first.
    }
    while (day_lights(d)) {
        int last = -1;
        for (int i = 0; i < game.town.count; ++i) if (game.town.objects[i].kind == LANTERN) last = i;
        CHECK(last >= 0 && day_remove_light(d,&game.town,last));
    }
    rearranged(LANTERN);

    // Those with time on their hands walk past, but don't stop right in front of him.
    int plans = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) if (i != REG) game.walkers[i].rest = 0;
    for (int t = 0; t < 900*SIM_HZ; ++t) {
        int before[RESIDENT_COUNT];
        for (int i = 0; i < RESIDENT_COUNT; ++i) before[i] = game.walkers[i].remaining;
        walk_step(&game,1);
        at_the_door(o,0);
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            const Walker *w = &game.walkers[i];
            if (i == REG || !day_present(d,i) || before[i] || w->remaining < 2 || w->phase != STROLL) continue;
            Vector2 p = project(o.x+posts[0].x,o.y+posts[0].y), q = project(w->route[0].x,w->route[0].y);
            CHECK(fabsf(p.x-q.x) >= 64 || fabsf(p.y-q.y) >= 96);
            ++plans;
        }
    }
    CHECK(plans > 100);
    finish_job(1);
}

// Patrick also needs a place to stand, for as long as the building site next door takes.
static void next_door(void)
{
    int tried = 0;
    for (int facing = 0; facing < 4; ++facing) {
        still(REG);
        Object o = clearing_for(1,facing);
        FirstDay base = game.day;
        base.kitchen.coins = 10000;
        for (int side = 0; side < 64; ++side) {
            Object site = {JUDY_HOME,o.x-3+side%8,o.y-3+side/8};
            for (int late = 0; late < 2; ++late) { // Either of them can be there first.
                play(base);
                still(REG);
                FirstDay *d = &game.day;
                if (day_check_facing(d,&game.town,site,-1,0) != PLACE_OK) break;
                stand(REG,(Cell){o.x+4,o.y+4});
                if (late) go_on_duty();
                CHECK(day_begin_build(d,&game.town,site,0));
                d->builder = JUDY_LOT+1;
                rearranged(JUDY_HOME);
                const Walker *reg = &game.walkers[REG], *patrick = &game.walkers[PATRICK];
                if (!late && town_at(&game.town,footprints,reg->cell) < 0) go_on_duty();
                if (!reg->lifting) break; // The site covers the spot he started from.
                CHECK(patrick->build_site == JUDY_LOT+1 && d->builder == JUDY_LOT+1);
                walk_step(&game,5*SIM_HZ);
                CHECK(reg->lifting && town_at(&game.town,footprints,reg->cell) < 0);
                Vector2 p = project(reg->post.x,reg->post.y);
                Vector2 q = project(patrick->build_mark.x,patrick->build_mark.y);
                CHECK((fabsf(p.x-q.x) >= 64 || fabsf(p.y-q.y) >= 96) && at(REG,reg->post.x,reg->post.y));
                ++tried;
            }
        }
        play(base);
    }
    CHECK(tried > 150);
}

// They are greeted like the others, but wouldn't start it themselves, least
// of all at work.
static void encounters(void)
{
    static const int cast[] = {BILL,KEVIN,REG};
    FirstDay d = settled(full_town());
    for (int busy = 0; busy < 2; ++busy) {
        play(d);
        game.camera = (TownCamera){project(13,19),ZOOM_HOME};
        for (int who = 0; who < RESIDENT_COUNT; ++who)
            game.walkers[who].offsite = who != BILL && who != KEVIN && who != REG;
        for (int i = 0; i < 3; ++i) game.walkers[cast[i]].position = (Vector2){12+2*i,19};
        if (busy)
            for (int i = 0; i < 2; ++i) game.day.work[homes[i].who] = (IndoorJob){WORK_OUTSIDE,shift_time(i)};
        uint64_t started = 0, greeted = 0;
        for (int t = 0; t < 3600*SIM_HZ; ++t) {
            bool idle = !game.encounters.left;
            encounter_step(&game,1);
            const Encounters *e = &game.encounters;
            if (!idle || !e->left) continue;
            started |= resident_bit(e->lead);
            if (e->kind == STREET_HELLO) greeted |= e->audience;
        }
        CHECK(started == resident_bit(BILL));
        CHECK(greeted == (busy ? 0 : resident_bit(KEVIN) | resident_bit(REG)));
    }
    for (int i = 0; i < HOMES; ++i) CHECK(good_deed_neighbor(homes[i].who));
}

// An inspection can overlap both shifts, or a trip with the last pupil on the roster.
static void inspection(void)
{
    FirstDay d = settled(full_town());
    CHECK(day_welcome_gene(&d) && outfit_earn(&d,OUTFIT_SANTA) && outfit_wear(&d,SPONGEBOB,OUTFIT_SANTA));
    CHECK(day_critic_start(&d) && day_critic_arrive(&d));
    FirstDay trip = d;
    uint64_t guests = resident_bit(KEVIN) | resident_bit(RESIDENT_COUNT-1);
    CHECK(day_school_start(&trip,FIELD_TRIP,guests));
    reload(&trip);
    CHECK(trip.school.members == (guests | resident_bit(PUFF)) && day_job(&trip,GENE).phase == WORK_OUTSIDE);

    for (int i = KEVIN; i <= REG; ++i) CHECK(day_work_start(&d,i) && day_work_enter(&d,i));
    reload(&d);
    uint8_t bytes[DAY_SAVE_BYTES], swapped[DAY_SAVE_BYTES];
    size_t size = day_encode(&d,bytes);
    CHECK(size && !memcmp(bytes,"BBF1",4));
    size_t parts = 8+get32(bytes+4), critic = parts+4+16, home = critic+24;
    CHECK(get32(bytes+parts) == 3 && !memcmp(bytes+parts+4,"OUTF",4));
    CHECK(!memcmp(bytes+critic,"CRIT",4) && !memcmp(bytes+home,"HOME",4));
    CHECK(records(bytes,size,NULL) == home+8);
    memcpy(swapped,bytes,size);
    memcpy(swapped+critic,bytes+home,size-home-4);
    memcpy(swapped+size-4-24,bytes+critic,24);
    refuse(swapped,size);
    refuse_word(bytes,size,home+8,RESIDENT_COUNT);

    play(d);
    CHECK(game.walkers[KEVIN].lifting && game.walkers[REG].lifting);
    CHECK(!day_school_start(&game.day,FIELD_TRIP,guests));
    for (int t = 0; game.day.critic.phase != CRITIC_INSIDE; ++t) {
        CHECK(t < CRITIC_LOOK_TICKS+TRIP_LIMIT && game.day.critic.phase);
        walk_step(&game,1);
        day_advance(&game.day,1,false);
    }
    reload(&game.day);
    play(game.day);
    CHECK(game.walkers[GENE].at_work && game.walkers[GENE].venue == -1);
    CHECK(game.walkers[KEVIN].lifting && game.walkers[REG].lifting);
    CHECK(!(request_guests(&game) & resident_bit(GENE)));
    CHECK(day_critic_step(&game.day,CRITIC_TICKS+CRITIC_LEAVE_TICKS,false,true));
    CHECK(day_critic_claim(&game.day,NULL) && !day_critic_claim(&game.day,NULL));
    CHECK(day_lagoon_visit(&game.day,GENE));
    reload(&game.day);
    size = day_encode(&game.day,bytes);
    CHECK(size && !memcmp(bytes+critic,"CRIT",4));
    // The lagoon must not look up an invalid inspection phase.
    refuse_word(bytes,size,critic+8,CRITIC_READY+1);
}

static void street(void)
{
    play(settled(opening_town()));
    for (int facing = 0; facing < 4; ++facing) {
        yard(facing,false);
        yard(facing,true);
        door(facing);
        for (int i = 0; i < HOMES; ++i) go_home(i,facing);
    }
    hidden_opening();
    passers_by();
    next_door();
}

int main(void)
{
    remove(path);
    arrivals();
    FirstDay d = settled(opening_town());
    rent(d);
    jobs(d);
    wish_cycle();
    old_bytes();
    format(d);
    for (int i = 0; i+1 < HOMES; i += 2) named(d,i);
    newer_file();
    all_parts();
    corner();
    sites();
    cards();
    end_of_roster(d);
    stand_markers(d);
    neighboring_workers((Cell){10,8},(Cell){16,11});
    neighboring_workers((Cell){8,8},(Cell){13,8});
    post_neighbors(1);
    post_neighbors(5);
    shifted_post_rents();
    passing_dish((Cell){10,8},(Cell){16,11},ZOOM_MIN,316,KRABS);
    passing_dish((Cell){8,8},(Cell){13,8},1,36,SQUIDWARD);
    shared_burger();
    posts_at_edges();
    lists();
    street();
    encounters();
    inspection();
    return 0;
}
