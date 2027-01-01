/* HEX-279, HEX-300: outfits, Squidward's search for his tuxedo, and the optional parts
 * that a Story save can carry. HEX-302: the wishes and jobs that come with an outfit. */
#include "core/city.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/preferences.h"
#include "core/prizes.h"
#include "core/quests.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static const char path[] = "outfits-test.town1";
// Like prizes_test, use a kind that the Story doesn't sell.
const int prize_kinds[MAX_KINDS] = {[BENCH]=BENCH};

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
    CHECK(outfit_owner_mask() == ((1u<<KRABS) | (1u<<SPONGEBOB) | (1u<<PATRICK) | (1u<<SQUIDWARD)));
    for (int who = 0; who < RESIDENT_COUNT; ++who) CHECK(outfit_worn(&d,who) == -1);
    CHECK(!outfit_wear(&d,SPONGEBOB,OUTFIT_SANTA) && outfit_wear(&d,SPONGEBOB,-1) && !d.outfits_worn);
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        CHECK(outfit_defs[i].name && outfit_defs[i].did > 0 && !outfit_owned(&d,i));
        CHECK((unsigned)outfit_defs[i].who < 32 && (unsigned)outfit_defs[i].who < RESIDENT_COUNT);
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

static int reach(int level)
{
    int xp = 0;
    while (town_level(xp).number < level) ++xp;
    return xp;
}

static int abrasive_xp(void) { return reach(ABRASIVE_LEVEL); }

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
    CHECK(day_job(&d,SQUIDWARD).phase == WORK_GOING && d.work[SQUIDWARD].phase == WORK_IDLE);
    CHECK(day_job(&d,SPONGEBOB).phase == WORK_IDLE);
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

/* ---- what comes with an outfit --------------------------------------------------- */

static const int dressed[] = {OUTFIT_ABRASIVE,OUTFIT_TUXEDO};
enum { DRESSED = sizeof dressed/sizeof *dressed };

static bool patty(int food) { return food == BURGER || food == JELLY_PATTY || food == CHUM_BURGER; }

static void tables(void)
{
    CHECK(!outfit_wish(-1) && !outfit_wish(OUTFIT_COUNT) && !outfit_wish(OUTFIT_SANTA));
    for (int i = 0; i < DRESSED; ++i) CHECK(outfit_wish(dressed[i]));
    CHECK(!strcmp(outfit_wish(OUTFIT_ABRASIVE)->line,
                  "Sea Sir Salad is my Special Wish only when I'm wearing my Abrasive Side."));
    CHECK(!strcmp(outfit_wish(OUTFIT_TUXEDO)->line,
                  "Banana Banana Bread is my Special Wish only when I'm wearing my Tux."));
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        const OutfitWish *wish = outfit_wish(i);
        if (!wish) continue;
        // He never orders it otherwise, and it pays more than anything he does order.
        int who = outfit_defs[i].who;
        CHECK(recipes[wish->food].name && strstr(wish->line,recipes[wish->food].name));
        CHECK(!preference_weight(who,wish->food) && wish->food != KELP_SHAKE);
        CHECK(who != SQUIDWARD || !patty(wish->food));
        CHECK(wish->reward.coins > meal_coins(wish->food) && wish->reward.xp > 1 && !wish->reward.jelly);
        for (int food = 0; food < FOOD_COUNT; ++food)
            CHECK(!preference_weight(who,food) || wish->reward.coins > meal_coins(food));
    }
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) {
        const OutfitJobDef *def = &outfit_job_defs[i];
        // Saves look the number up in this order.
        CHECK(def->did > (i ? outfit_job_defs[i-1].did : 0) && def->name && *def->name);
        CHECK((unsigned)def->outfit < OUTFIT_COUNT && def->place >= JOB_WANDER && def->place < LOT_COUNT);
        CHECK(def->ticks > 0 && def->reward.coins > 0 && def->reward.xp > 0);
    }
}

// Everything the two can be sent to, and a kitchen that knows both special dishes.
static FirstDay town(void)
{
    FirstDay d = street();
    d.kitchen.xp = reach(JAIL_LEVEL);
    d.sectors = 0xffff;
    d.fishing_seed = d.fishing_done = 1;
    d.lots[NET_LOT] = (Cell){10,9};
    d.lots[FIELDS_LOT] = (Cell){16,5};
    d.lots[TICKI_LOT] = (Cell){16,6};
    d.lots[LAGOON_LOT] = (Cell){16,7};
    d.lots[SANDY_LOT] = (Cell){17,4};
    d.lots[SCHOOL_LOT] = (Cell){20,1};
    d.lots[PUFF_LOT] = (Cell){24,1};
    d.lots[MARKET_LOT] = (Cell){24,9};
    d.lots[CINEMA_LOT] = (Cell){24,13};
    d.lots[JAIL_LOT] = (Cell){24,20};
    for (int i = 0; i < RESIDENT_COUNT; ++i) if (day_present(&d,i)) d.wishes[i].served = 1;
    d.croutons_made = 1;
    d.learned[0] = recipes[CROUTONS].did;
    d.learned[1] = recipes[SEA_SIR_SALAD].did;
    for (int i = 0; i < DRESSED; ++i) CHECK(outfit_earn(&d,dressed[i]) && outfit_wear(&d,outfit_defs[dressed[i]].who,dressed[i]));
    CHECK(day_valid(&d) && day_recipe(&d,SEA_SIR_SALAD) && day_recipe(&d,BANANA_BREAD));
    return d;
}

// Man Ray moves out with it.
static void without_jail(FirstDay *d)
{
    d->lots[JAIL_LOT] = (Cell){-1,-1};
    d->wishes[MAN_RAY].served = 0;
    CHECK(day_valid(d));
}

static FirstDay hungry(int who, int food)
{
    FirstDay d = town();
    // The others stay full, so theirs don't change.
    for (int i = 0; i < RESIDENT_COUNT; ++i) if (i != who && day_present(&d,i)) d.wishes[i].wait = SIM_HZ;
    d.wishes[who].food = food;
    CHECK(day_valid(&d) && day_hungry(&d,who));
    return d;
}

static int count_special(FirstDay *d, int who, int rolls)
{
    int count = 0;
    for (int i = 0; i < rolls; ++i) {
        bool before = d->usual_wish[who] != 0;
        CHECK(day_wish_step(d,WISH_TICKS) == 1u<<who && day_valid(d));
        bool now = d->usual_wish[who] != 0;
        CHECK(!now || !before);
        if (now) CHECK(d->wishes[who].food == outfit_wish(outfit_worn(d,who))->food && !d->wish_age[who]);
        count += now;
    }
    return count;
}

static void special_draw(void)
{
    enum { ROLLS = 4000 };
    for (int i = 0; i < DRESSED; ++i) {
        const int who = outfit_defs[dressed[i]].who, food = outfit_wish(dressed[i])->food;
        const FirstDay start = hungry(who,SALAD);
        FirstDay d = start, plain = start, bare = start;
        // One in four of the wishes after a usual one, apart from his rare drinks and jelly meals.
        d.kitchen.stock[food] = 1;
        int n = count_special(&d,who,ROLLS);
        CHECK(n > ROLLS/8 && n < ROLLS/4);
        // Nothing left over for him: never. The numbers stay those of a town without outfits.
        CHECK(!count_special(&bare,who,ROLLS));
        plain.outfits = plain.outfits_worn = 0;
        CHECK(!count_special(&plain,who,ROLLS) && plain.random == bare.random);
        d = start;
        d.kitchen.stock[food] = 1;
        CHECK(outfit_wear(&d,who,-1) && !count_special(&d,who,ROLLS) && d.random == bare.random);
        // The only portion belongs to whoever asked first.
        d = start;
        d.kitchen.stock[food] = 1;
        d.wishes[DAVE].food = food;
        CHECK(day_valid(&d) && !count_special(&d,who,ROLLS));
        d.kitchen.stock[food] = 2;
        CHECK((count_special(&d,who,ROLLS) > 0) == (food != SEA_SIR_SALAD)); // One such salad at a time
    }
}

// A change of clothes can bring the loaf back even after a save. Neither
// another special nor an ordinary order can take that last serving.
static void deferred_bread(void)
{
    static uint8_t bytes[DAY_SAVE_BYTES];
    const int guests[] = {SQUIDWARD,DAVE};
    for (int i = 0; i < 2; ++i) {
        int guest = guests[i];
        FirstDay start = hungry(SPONGEBOB,SALAD);
        start.wishes[guest] = (Wish){.food=SALAD,.served=1};
        start.wish_age[SPONGEBOB] = start.wish_age[guest] = WISH_TICKS-1;
        start.kitchen.stock[SEA_SIR_SALAD] = 1;
        for (int loaves = 1; loaves <= 2; ++loaves) {
            start.kitchen.stock[BANANA_BREAD] = loaves;
            for (unsigned seed = 1; seed <= 2048; ++seed) {
                FirstDay d = start;
                d.random = seed;
                CHECK(day_wish_step(&d,1) == ((1u<<SPONGEBOB) | (1u<<guest)));
                int orders = (d.wishes[guest].food == BANANA_BREAD) +
                             (d.wishes[SPONGEBOB].food == BANANA_BREAD) +
                             (d.usual_wish[SPONGEBOB] == BANANA_BREAD+1);
                CHECK(orders <= loaves);
                if (seed != (guest == SQUIDWARD ? 42u : 4u)) continue;
                CHECK(d.usual_wish[SPONGEBOB] == BANANA_BREAD+1 && d.wishes[SPONGEBOB].food == SEA_SIR_SALAD);
                CHECK(orders == loaves && day_valid(&d));
                FirstDay back;
                CHECK(day_decode(&back,bytes,day_encode(&d,bytes)));
                CHECK(outfit_wear(&back,SPONGEBOB,-1) && back.wishes[SPONGEBOB].food == BANANA_BREAD);
                if (loaves == 2) CHECK(day_deliver(&back,guest,1,NULL));
                CHECK(back.kitchen.stock[BANANA_BREAD] == 1 && day_deliver(&back,SPONGEBOB,1,NULL));
                CHECK(!back.kitchen.stock[BANANA_BREAD] && back.kitchen.stock[SEA_SIR_SALAD] == 1 && day_valid(&back));
            }
        }
    }
}

static void special_fit(void)
{
    for (int i = 0; i < DRESSED; ++i) {
        const int who = outfit_defs[dressed[i]].who, food = outfit_wish(dressed[i])->food;
        FirstDay d = hungry(who,SALAD), b;
        CHECK(!day_special_wish(&d,DAVE) && !day_special_wish(&d,KRABS));
        b = d;
        CHECK(outfit_wear(&b,who,-1) && !day_special_wish(&b,who));
        // Rare meals aren't put off.
        b = d;
        b.wishes[who].food = JELLIED_TOAST;
        CHECK(day_valid(&b) && !day_special_wish(&b,who));
        // The dish has to be on the menu.
        b = d;
        b.lots[MARKET_LOT] = (Cell){-1,-1};
        b.learned[1] = 0;
        CHECK(!day_recipe(&b,food) && !day_special_wish(&b,who) && !memcmp(&b.wishes,&d.wishes,sizeof d.wishes));
        // Made up by hand, none of these is a town.
        CHECK(day_special_wish(&d,who) && day_valid(&d));
        b = d;
        b.wishes[who].food = SALAD;
        CHECK(!day_valid(&b));
        b = d;
        b.outfits_worn = 0;
        CHECK(!day_valid(&b));
        static const int usual[] = {JELLIED_TOAST,LETTUCE,FOOD_COUNT,-2};
        for (size_t k = 0; k < sizeof usual/sizeof *usual; ++k) {
            b = d;
            b.usual_wish[who] = usual[k]+1;
            CHECK(!day_valid(&b));
        }
        b = d;
        b.usual_wish[who] = food+1;
        CHECK(!day_valid(&b));
        b = d;
        b.usual_wish[DAVE] = SALAD+1;
        CHECK(!day_valid(&b));
    }
}

static bool offers(const FirstDay *d, int who, int coins, int xp)
{
    Payout p = day_offer(d,who);
    return p.coins == coins && p.xp == xp && !p.jelly;
}

static void special_serving(void)
{
    for (int i = 0; i < DRESSED; ++i) {
        const OutfitWish *wish = outfit_wish(dressed[i]);
        const int who = outfit_defs[dressed[i]].who, food = wish->food;
        FirstDay d = hungry(who,SALAD), b, c;
        d.kitchen.stock[food] = d.kitchen.stock[SALAD] = 2;
        d.wish_age[who] = 1234;
        const Kitchen before = d.kitchen;
        CHECK(day_special_wish(&d,who) && !day_special_wish(&d,who) && day_valid(&d));
        CHECK(d.wishes[who].food == food && d.usual_wish[who] == SALAD+1 && d.wish_age[who] == 1234);
        CHECK(offers(&d,who,wish->reward.coins,wish->reward.xp) && !memcmp(&before,&d.kitchen,sizeof before));

        // Changed before he got it: the usual wish is back with a fresh clock. Nothing was used or paid.
        const int served = d.wishes[who].served;
        b = d;
        CHECK(outfit_wear(&b,who,dressed[i]) && b.usual_wish[who]); // It's what he has on.
        CHECK(outfit_wear(&b,who,-1) && day_valid(&b) && !memcmp(&before,&b.kitchen,sizeof before));
        CHECK(b.wishes[who].food == SALAD && b.wishes[who].served == served && !b.usual_wish[who] && !b.wish_age[who]);
        CHECK(b.random == d.random && offers(&b,who,meal_coins(SALAD),1));
        CHECK(outfit_wear(&b,who,dressed[i]) && !b.usual_wish[who] && b.wishes[who].food == SALAD);
        Payout paid;
        CHECK(day_deliver(&b,who,served,&paid) && paid.coins == meal_coins(SALAD));
        CHECK(b.kitchen.stock[SALAD] == 1 && b.kitchen.stock[food] == 2);
        // Another outfit ends it as well.
        b = d;
        const int other = who == SPONGEBOB ? OUTFIT_SANTA : OUTFIT_SQUIDWARD_SANTA;
        CHECK(outfit_earn(&b,other) && b.usual_wish[who] && outfit_wear(&b,who,other));
        CHECK(!b.usual_wish[who] && b.wishes[who].food == SALAD && day_valid(&b));

        // Neither an empty pantry nor a full wallet loses it.
        b = d;
        b.kitchen.stock[food] = 0;
        CHECK(!day_deliver(&b,who,served,&paid) && b.usual_wish[who] && b.wishes[who].served == served);
        b = d;
        b.kitchen.coins = INT_MAX;
        c = b;
        CHECK(!day_deliver(&b,who,served,&paid) && !memcmp(&b,&c,sizeof b));

        // Served: one portion, paid once, with the usual bonus on top.
        b = d;
        CHECK(day_deliver(&b,who,served,&paid) && day_valid(&b));
        const int bonus = paid.xp-wish->reward.xp;
        CHECK(paid.coins == wish->reward.coins && (paid.jelly ? !bonus : bonus == 5 || bonus == 10 || bonus == 15));
        CHECK(b.kitchen.stock[food] == 1 && b.kitchen.stock[SALAD] == 2 && b.kitchen.coins == before.coins+paid.coins);
        CHECK(b.wishes[who].served == served+1 && b.wishes[who].wait >= meal_fullness(food) && !b.usual_wish[who]);
        CHECK(!day_deliver(&b,who,served,&paid) && !day_deliver(&b,who,served+1,&paid));
        // A change of clothes while he eats doesn't touch the meal or the wish after it.
        c = b;
        CHECK(outfit_wear(&b,who,-1) && day_valid(&b));
        c.outfits_worn = b.outfits_worn;
        CHECK(!memcmp(&b,&c,sizeof b));

        // Lined up for after a meal, it goes with the clothes too.
        b = hungry(who,SALAD);
        b.wishes[who].wait = 7;
        CHECK(day_special_wish(&b,who) && day_valid(&b) && !day_hungry(&b,who) && !day_offer(&b,who).coins);
        CHECK(outfit_wear(&b,who,-1) && b.wishes[who].wait == 7 && b.wishes[who].food == SALAD && day_valid(&b));
        // Kept on, it's there when he's hungry again, and expires like any other.
        b = d;
        b.wish_age[who] = WISH_TICKS-1;
        CHECK(day_wish_step(&b,1) == 1u<<who && !b.usual_wish[who] && !memcmp(&before,&b.kitchen,sizeof before));
    }
}

// Lunch for two is planned around usual wishes only.
static void special_requests(void)
{
    FirstDay d = town();
    const unsigned outside = (1u<<SQUIDWARD) | (1u<<PATRICK);
    d.wishes[SQUIDWARD].food = SALAD;
    d.wishes[PATRICK].food = TOAST;
    d.kitchen.stock[SALAD] = d.kitchen.stock[TOAST] = d.kitchen.stock[BANANA_BREAD] = 2;
    CHECK(day_valid(&d) && requests_open(&d));
    TownRequest pair = request_preview(&d,outside,NULL);
    CHECK(pair.line[0].target && request_available(&d,outside,pair));
    FirstDay b = d;
    CHECK(day_special_wish(&b,SQUIDWARD) && !request_available(&b,outside,pair));
    CHECK(!request_preview(&b,outside,NULL).line[0].target);
    // One that's planned already stays what it is. Changing clothes doesn't cancel lunch.
    CHECK(day_request_accept(&d,outside,pair) && !day_timed_wish(&d,SQUIDWARD));
    CHECK(outfit_wear(&d,SQUIDWARD,-1) && outfit_wear(&d,SQUIDWARD,OUTFIT_TUXEDO) && request_pending(&d,SQUIDWARD));
    CHECK(day_deliver(&d,SQUIDWARD,d.wishes[SQUIDWARD].served,NULL) && request_progress(&d) == 1 && day_valid(&d));
}

static int job_row(int did)
{
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) if (outfit_job_defs[i].did == did) return i;
    CHECK(!"known job");
    return -1;
}

static void outfit_jobs(void)
{
    int list[OUTFIT_JOB_COUNT];
    FirstDay d;
    day_init(&d);
    CHECK(day_outfit_job(NULL,SPONGEBOB) == -1 && !day_outfit_jobs(NULL,SPONGEBOB,list) && !day_outfit_job_open(NULL,0));
    CHECK(!day_outfit_jobs(&d,-1,list) && !day_outfit_jobs(&d,RESIDENT_COUNT,list));
    CHECK(!day_outfit_job_open(&d,-1) && !day_outfit_job_open(&d,OUTFIT_JOB_COUNT) && !day_outfit_job_start(&d,0));
    CHECK(!day_outfit_job_claim(&d,-1,NULL) && !day_outfit_job_claim(&d,OUTFIT_JOB_COUNT,NULL));
    d = town();
    CHECK(day_outfit_jobs(&d,SPONGEBOB,list) == 3 && day_outfit_jobs(&d,SQUIDWARD,list) == 4 && !day_outfit_jobs(&d,DAVE,list));

    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) {
        const OutfitJobDef *def = &outfit_job_defs[i];
        const int who = outfit_defs[def->outfit].who;
        const bool wander = def->place == JOB_WANDER;
        d = town();
        IndoorJob *job = &d.outfit_jobs[i];
        FirstDay b;
        // On offer in this outfit only.
        CHECK(outfit_wear(&d,who,-1) && !day_outfit_jobs(&d,who,list) && !day_outfit_job_open(&d,i) && !day_outfit_job_start(&d,i));
        CHECK(outfit_wear(&d,who,def->outfit) && day_outfit_job_open(&d,i) && day_outfit_job(&d,who) == -1);
        CHECK(day_outfit_job_start(&d,i) && day_outfit_job(&d,who) == i && day_valid(&d));
        CHECK(day_job(&d,who).phase == job->phase && day_job(&d,who).ticks == job->ticks);
        CHECK(day_working(&d,who) && !day_away(&d,who) && d.work[who].phase == WORK_IDLE);
        for (int k = 0; k < OUTFIT_JOB_COUNT; ++k)
            CHECK(outfit_defs[outfit_job_defs[k].outfit].who != who || !day_outfit_job_start(&d,k));

        // From here on he's back in his usual clothes. The job goes on, and it's the only one listed.
        CHECK(outfit_wear(&d,who,-1) && day_outfit_job(&d,who) == i && !day_outfit_job_open(&d,i) && day_valid(&d));
        CHECK(day_outfit_jobs(&d,who,list) == 1 && list[0] == i && !day_outfit_job_claim(&d,i,NULL));
        if (wander) CHECK(job->phase == WORK_OUTSIDE && !day_work_enter(&d,who));
        else {
            // The clock waits until he's there. Without a way, he gives up, unpaid and without a rest.
            CHECK(!work_step(&d,INT_MAX) && job->phase == WORK_GOING && !job->ticks);
            b = d;
            for (int k = 1; k < TRIP_LIMIT; ++k) CHECK(!day_work_blocked(&b,who));
            // Waiting for a way through isn't work.
            CHECK(!work_step(&b,INT_MAX) && b.outfit_jobs[i].phase == WORK_GOING && b.outfit_jobs[i].ticks == TRIP_LIMIT-1);
            CHECK(day_valid(&b) && day_work_blocked(&b,who));
            day_work_abandon(&b,who);
            CHECK(day_outfit_job(&b,who) == -1 && !b.outfit_jobs[i].ticks && b.kitchen.coins == d.kitchen.coins && day_valid(&b));
            CHECK(outfit_wear(&b,who,def->outfit) && day_outfit_job_start(&b,i));
            CHECK(day_work_enter(&d,who) && !day_work_enter(&d,who) && job->phase == WORK_INSIDE && day_away(&d,who));
        }
        CHECK(job->ticks == def->ticks && day_valid(&d));

        // Normal speed, 20x, and with the game closed.
        b = d;
        CHECK(!day_step(&b,1) && b.outfit_jobs[i].ticks == def->ticks-1);
        day_advance(&b,1,true);
        CHECK(b.outfit_jobs[i].ticks == def->ticks-21);
        b = d;
        b.saved_at = 1;
        day_elapsed(&b,def->ticks);
        CHECK(b.outfit_jobs[i].phase == job->phase && b.outfit_jobs[i].ticks == 1);
        day_elapsed(&b,INT64_MAX);
        CHECK(b.outfit_jobs[i].phase == WORK_READY && !b.outfit_jobs[i].ticks && day_valid(&b));

        CHECK(!work_step(&d,def->ticks-1) && !day_outfit_job_claim(&d,i,NULL));
        CHECK(work_step(&d,1) && job->phase == WORK_READY && !work_step(&d,INT_MAX) && day_valid(&d));
        CHECK(!day_away(&d,who) && !day_working(&d,who) && day_outfit_job(&d,who) == i);

        // A full wallet keeps the pickup. Collected, it pays once, whatever he has on.
        const int coins = d.kitchen.coins, xp = d.kitchen.xp, jelly = d.jelly;
        Payout paid = {0};
        d.kitchen.coins = INT_MAX;
        CHECK(!day_outfit_job_claim(&d,i,&paid) && !paid.coins && job->phase == WORK_READY);
        d.kitchen.coins = coins;
        CHECK(day_outfit_job_claim(&d,i,&paid) && !day_outfit_job_claim(&d,i,&paid));
        CHECK(paid.coins == def->reward.coins && paid.xp == def->reward.xp && !paid.jelly);
        CHECK(d.kitchen.coins == coins+paid.coins && d.kitchen.xp == xp+paid.xp && d.jelly == jelly && day_valid(&d));

        // His usual jobs are back. This one rests, the others of the outfit don't.
        CHECK(!day_outfit_jobs(&d,who,list) && day_outfit_job(&d,who) == -1 && day_job(&d,who).phase == WORK_IDLE);
        b = d;
        CHECK(day_work_start(&b,who) && day_valid(&b));
        CHECK(outfit_wear(&d,who,def->outfit) && day_outfit_job_open(&d,i) && !day_outfit_job_start(&d,i));
        for (int k = 0; k < OUTFIT_JOB_COUNT; ++k) {
            b = d;
            CHECK(outfit_defs[outfit_job_defs[k].outfit].who != who || k == i || (day_outfit_job_start(&b,k) && day_valid(&b)));
        }
        CHECK(!work_step(&d,ACTIVITY_COOLDOWN_TICKS-1) && !day_outfit_job_start(&d,i));
        CHECK(work_step(&d,1) && !job->ticks && day_outfit_job_start(&d,i) && day_valid(&d));
    }

    // Without the Jail, its job is listed but closed.
    d = town();
    without_jail(&d);
    const int jail = job_row(13);
    CHECK(day_outfit_jobs(&d,SPONGEBOB,list) == 3 && !day_outfit_job_open(&d,jail) && !day_outfit_job_start(&d,jail));
    d.lots[JAIL_LOT] = (Cell){24,20};
    d.construction[JAIL_LOT] = 1;
    CHECK(!day_outfit_job_open(&d,jail) && !day_outfit_job_start(&d,jail));
}

enum { OTHERS = 9 };
static bool send(FirstDay *d, int who, int kind)
{
    switch (kind) {
    case 0: return day_work_start(d,who);
    case 1: return day_tiki_visit_for(d,who);
    case 2: return day_lagoon_visit(d,who);
    case 3: return day_school_start(d,who == SQUIDWARD ? COMPLAINT : DRIVING,0);
    default: break;
    }
    if (who != SPONGEBOB) return false;
    switch (kind) {
    case 4: return day_leash_start(d,LEASH_GARY);
    case 5: return day_fish_start(d,who,false);
    case 6: return day_fields_start(d,who,true);
    case 7: return day_outing_start(d,MOVIE_NIGHT);
    default: return day_spar_start(d);
    }
}

// An outfit's job stands in the way of the same things as an ordinary one, and they in its way.
static void job_conflicts(void)
{
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) {
        const OutfitJobDef *def = &outfit_job_defs[i];
        const int who = outfit_defs[def->outfit].who;
        const FirstDay start = town();
        FirstDay out = start, ready, usual = start, b;
        CHECK(day_outfit_job_start(&out,i));
        ready = out;
        if (def->place != JOB_WANDER) CHECK(day_work_enter(&ready,who));
        FirstDay inside = ready;
        CHECK(work_step(&ready,def->ticks) && ready.outfit_jobs[i].phase == WORK_READY);
        CHECK(day_work_start(&usual,who) && (usual.work[who].phase != WORK_GOING || day_work_enter(&usual,who)));
        CHECK(work_step(&usual,work_duration(who)) && usual.work[who].phase == WORK_READY);
        for (int kind = 0; kind < OTHERS; ++kind) {
            b = start;
            if (!send(&b,who,kind)) {
                CHECK(who == SQUIDWARD && kind > 3);
                continue;
            }
            CHECK(day_valid(&b) && !day_outfit_job_start(&b,i));
            // A file with both is refused, unless an ordinary uncollected job may be next to it, too.
            FirstDay c = b;
            b.outfit_jobs[i] = out.outfit_jobs[i];
            CHECK(!day_valid(&b));
            b.outfit_jobs[i] = inside.outfit_jobs[i];
            CHECK(!day_valid(&b));
            b.outfit_jobs[i] = ready.outfit_jobs[i];
            c.work[who] = usual.work[who];
            CHECK(day_valid(&b) == (kind && day_valid(&c)));
            b = out;
            CHECK(!send(&b,who,kind));
            b = inside;
            CHECK(!send(&b,who,kind));
            b = ready;
            c = usual;
            CHECK(send(&b,who,kind) == send(&c,who,kind) && day_valid(&b));
        }
        // Neither rent nor an empty stomach gets in his way.
        b = start;
        b.visits[who] = -1;
        CHECK(!day_outfit_job_start(&b,i));
        b = inside;
        b.visits[who] = -1;
        CHECK(day_valid(&b));
        // Two at once, the tuxedo search, or an outfit he never got.
        for (int k = 0; k < OUTFIT_JOB_COUNT; ++k) {
            b = ready;
            b.outfit_jobs[k] = (IndoorJob){WORK_READY,0};
            CHECK(day_valid(&b) == (k == i || outfit_defs[outfit_job_defs[k].outfit].who != who));
        }
        b = ready;
        b.tuxedo = (IndoorJob){WORK_READY,0};
        CHECK(day_valid(&b) == (who != SQUIDWARD));
        b = ready;
        CHECK(outfit_wear(&b,who,-1) && day_valid(&b));
        b.outfits &= ~(UINT32_C(1) << def->outfit);
        CHECK(!day_valid(&b));
    }
    // Both of them at the same time.
    FirstDay d = town();
    CHECK(day_outfit_job_start(&d,job_row(13)) && day_outfit_job_start(&d,job_row(226)) && day_valid(&d));
    CHECK(day_work_enter(&d,SPONGEBOB) && day_outfit_job(&d,SQUIDWARD) == job_row(226) && !day_away(&d,SQUIDWARD));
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
        {part+4,0}, {part+4,7}, {part+4,9}, {part+4,12}, {part+4,UINT32_MAX},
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

typedef struct { size_t at, size; } Part;

static size_t image_bytes(const uint8_t *data) { return memcmp(data,"BBF1",4) ? 0 : get32(data+4); }

static Part part(const uint8_t *data, const char *tag)
{
    size_t at = 8+image_bytes(data)+4;
    for (uint32_t n = get32(data+at-4); n; --n) {
        size_t size = get32(data+at+4);
        if (!memcmp(data+at,tag,4)) return (Part){at+8,size};
        at += 8+size;
    }
    return (Part){0};
}

static void wish_saves(void)
{
    static uint8_t plain[DAY_SAVE_BYTES], data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    FirstDay d = town(), back, keep;
    memset(&keep,0,sizeof keep);
    strcpy(keep.name,"keep");
    for (int i = 0; i < DRESSED; ++i) d.wishes[outfit_defs[dressed[i]].who].food = SALAD;
    d.wish_age[SQUIDWARD] = 77;
    d.wishes[SPONGEBOB].wait = 99;
    const size_t size = day_encode(&d,plain);
    CHECK(size && part(plain,"OUTF").size == 8);
    uint32_t mask = 0;
    for (int i = 0; i < DRESSED; ++i) {
        const int who = outfit_defs[dressed[i]].who;
        CHECK(day_special_wish(&d,who));
        mask |= 1u << who;
        // The image keeps the usual wishes, so only this part tells them apart.
        CHECK(day_encode(&d,data) == size+4 && part(data,"OUTF").size == 12);
        CHECK(!memcmp(data+8,plain+8,image_bytes(plain)) && get32(data+part(data,"OUTF").at+8) == mask);
        CHECK(day_decode(&back,data,size+4) && !memcmp(back.usual_wish,d.usual_wish,sizeof d.usual_wish));
        CHECK(!memcmp(back.wishes,d.wishes,sizeof d.wishes) && !memcmp(back.wish_age,d.wish_age,sizeof d.wish_age));
        CHECK(day_encode(&back,again) == size+4 && !memcmp(again,data,size+4));
    }
    CHECK(offers(&back,SQUIDWARD,outfit_wish(OUTFIT_TUXEDO)->reward.coins,outfit_wish(OUTFIT_TUXEDO)->reward.xp));
    // Loaded, changed and saved again, the usual wish and its price are back.
    CHECK(outfit_wear(&back,SQUIDWARD,-1) && offers(&back,SQUIDWARD,meal_coins(SALAD),1) && back.usual_wish[SPONGEBOB]);
    CHECK(outfit_wear(&back,SPONGEBOB,-1) && day_encode(&back,again) == size && part(again,"OUTF").size == 8);

    // Bits that belong to nobody in such an outfit.
    const Part outf = part(data,"OUTF");
    for (unsigned bit = 0; bit < 32; ++bit) {
        uint32_t flag = UINT32_C(1) << bit;
        if (outfit_owner_mask() & flag) continue;
        memcpy(bad,data,size+4);
        put32(bad+outf.at+8,mask|flag);
        sign(bad,size+4);
        CHECK(!day_decode(&keep,bad,size+4) && !strcmp(keep.name,"keep"));
    }
    const uint32_t wrong[] = {0, 1u<<DAVE, mask|1u<<KRABS, mask|1u<<PATRICK, UINT32_MAX};
    for (size_t i = 0; i < sizeof wrong/sizeof *wrong; ++i) {
        memcpy(bad,data,size+4);
        put32(bad+outf.at+8,wrong[i]);
        sign(bad,size+4);
        CHECK(!day_decode(&keep,bad,size+4) && !strcmp(keep.name,"keep"));
    }
    // Nor can he be in his usual clothes.
    memcpy(bad,data,size+4);
    put32(bad+outf.at+4,0);
    sign(bad,size+4);
    CHECK(!day_decode(&keep,bad,size+4));

    // Both residents have a bit, but only one still has an outfit with a special wish.
    memcpy(bad,data,size+4);
    put32(bad+outf.at,d.outfits | (1u<<OUTFIT_SQUIDWARD_SANTA));
    put32(bad+outf.at+4,(1u<<OUTFIT_ABRASIVE) | (1u<<OUTFIT_SQUIDWARD_SANTA));
    sign(bad,size+4);
    CHECK(!day_decode(&keep,bad,size+4) && !strcmp(keep.name,"keep"));

    // A rare meal can never be deferred, even when the special recipe is unavailable.
    for (int available = 0; available <= 1; ++available) {
        d = hungry(SQUIDWARD,JELLIED_TOAST);
        if (!available) d.lots[MARKET_LOT] = (Cell){-1,-1};
        const size_t n = day_encode(&d,bad);
        CHECK(n && day_decode(&back,bad,n) && back.wishes[SQUIDWARD].food == JELLIED_TOAST);
        const Part p = part(bad,"OUTF");
        CHECK(p.size == 8 && n == p.at+12);
        put32(bad+p.at-4,12);
        put32(bad+p.at+8,1u<<SQUIDWARD);
        sign(bad,n+4);
        CHECK(!day_decode(&keep,bad,n+4) && !strcmp(keep.name,"keep"));
    }

    // Another build may have picked a dish that this town can't cook. He keeps the usual wish then.
    d = town();
    d.lots[MARKET_LOT] = (Cell){-1,-1};
    d.wishes[SQUIDWARD].food = SALAD;
    d.wish_age[SQUIDWARD] = 55;
    CHECK(day_valid(&d) && !day_recipe(&d,BANANA_BREAD));
    const size_t small = day_encode(&d,plain);
    const Part at = part(plain,"OUTF");
    memcpy(bad,plain,at.at+8);
    put32(bad+at.at-4,12);
    put32(bad+at.at+8,1u<<SQUIDWARD);
    sign(bad,at.at+12+4);
    CHECK(small == at.at+8+4 && day_decode(&back,bad,at.at+12+4) && !back.usual_wish[SQUIDWARD]);
    CHECK(back.wishes[SQUIDWARD].food == SALAD && back.wish_age[SQUIDWARD] == 55 && day_encode(&back,again) == small);
    CHECK(!memcmp(again,plain,small));
}

// A cooldown can outlast the clothes, but the worker and venue can't be removed.
static void impossible_cooldowns(void)
{
    static uint8_t bytes[DAY_SAVE_BYTES];
    const int tasks[] = {13,224,225}; // Missing Jail, missing home, missing worker on a street job.
    for (size_t i = 0; i < sizeof tasks/sizeof *tasks; ++i) {
        FirstDay d, keep;
        if (tasks[i] == 13) {
            d = town();
            without_jail(&d);
        } else {
            day_init(&d);
            CHECK(outfit_earn(&d,OUTFIT_TUXEDO) && !day_present(&d,SQUIDWARD));
        }
        size_t n = day_encode(&d,bytes);
        CHECK(n && part(bytes,"OUTF").at+12 == n && day_decode(&keep,bytes,n));
        uint8_t *p = bytes+n-4;
        put32(bytes+8+image_bytes(bytes),2);
        memcpy(p,"OJOB",4);
        put32(p+4,12);
        put32(p+8,tasks[i]);
        put32(p+12,WORK_IDLE);
        int ticks = i ? ACTIVITY_COOLDOWN_TICKS : 1;
        put32(p+16,ticks);
        sign(bytes,n+20);
        strcpy(keep.name,"keep");
        CHECK(!day_decode(&keep,bytes,n+20) && !strcmp(keep.name,"keep"));
        d.outfit_jobs[job_row(tasks[i])] = (IndoorJob){WORK_IDLE,ticks};
        CHECK(!day_valid(&d) && !day_encode(&d,bytes));
    }
}

static void job_saves(void)
{
    static uint8_t plain[DAY_SAVE_BYTES], data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    const FirstDay start = town();
    FirstDay d, back, keep;
    memset(&keep,0,sizeof keep);
    strcpy(keep.name,"keep");
    const size_t size = day_encode(&start,plain), entry = 12, more = 8+entry;
    CHECK(size && !part(plain,"OJOB").at);
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) {
        const OutfitJobDef *def = &outfit_job_defs[i];
        const int who = outfit_defs[def->outfit].who;
        const bool wander = def->place == JOB_WANDER;
        const IndoorJob good[] = {
            {WORK_IDLE,1}, {WORK_IDLE,ACTIVITY_COOLDOWN_TICKS}, {WORK_READY,0},
            {wander ? WORK_OUTSIDE : WORK_INSIDE,1}, {wander ? WORK_OUTSIDE : WORK_INSIDE,def->ticks},
            {WORK_GOING,0}, {WORK_GOING,TRIP_LIMIT-1}
        };
        for (size_t k = 0; k < sizeof good/sizeof *good-(wander ? 2 : 0); ++k) {
            // Also in his usual clothes: the job belongs to the outfit, not to what he has on.
            for (int worn = 0; worn < 2; ++worn) {
                d = start;
                if (!worn) CHECK(outfit_wear(&d,who,-1));
                d.outfit_jobs[i] = good[k];
                CHECK(day_encode(&d,data) == size+more && part(data,"OJOB").size == entry);
                CHECK(!memcmp(data+8,plain+8,image_bytes(plain)) && get32(data+part(data,"OJOB").at) == (uint32_t)def->did);
                CHECK(day_decode(&back,data,size+more) && !memcmp(back.outfit_jobs,d.outfit_jobs,sizeof d.outfit_jobs));
                CHECK(outfit_worn(&back,who) == (worn ? def->outfit : -1));
                CHECK(day_encode(&back,again) == size+more && !memcmp(again,data,size+more));
            }
        }
        // Paid after the reload, once, with the reward of the outfit he no longer wears.
        d = start;
        d.outfit_jobs[i] = (IndoorJob){WORK_READY,0};
        CHECK(outfit_wear(&d,who,-1) && day_decode(&back,data,day_encode(&d,data)));
        Payout paid;
        CHECK(day_outfit_job_claim(&back,i,&paid) && paid.coins == def->reward.coins && paid.xp == def->reward.xp);
        CHECK(day_decode(&back,data,day_encode(&back,data)) && !day_outfit_job_claim(&back,i,&paid) && day_work_start(&back,who));
        // Rested, it leaves nothing behind.
        CHECK(work_step(&back,ACTIVITY_COOLDOWN_TICKS) && day_encode(&back,data) && !part(data,"OJOB").at);

        const struct { uint32_t did, phase, ticks; } wrong[] = {
            {0,WORK_READY,0}, {(uint32_t)def->did+100,WORK_READY,0}, {UINT32_MAX,WORK_READY,0},
            {(uint32_t)def->did,WORK_IDLE,0}, {(uint32_t)def->did,WORK_IDLE,ACTIVITY_COOLDOWN_TICKS+1},
            {(uint32_t)def->did,WORK_READY,1}, {(uint32_t)def->did,WORK_GOING,wander ? 0 : TRIP_LIMIT},
            {(uint32_t)def->did,wander ? WORK_INSIDE : WORK_OUTSIDE,1},
            {(uint32_t)def->did,wander ? WORK_OUTSIDE : WORK_INSIDE,0},
            {(uint32_t)def->did,wander ? WORK_OUTSIDE : WORK_INSIDE,(uint32_t)def->ticks+1},
            {(uint32_t)def->did,wander ? WORK_OUTSIDE : WORK_INSIDE,UINT32_MAX},
            {(uint32_t)def->did,WORK_SPAR_GOING,0}, {(uint32_t)def->did,WORK_SPAR_READY+1,0}, {(uint32_t)def->did,UINT32_MAX,0}
        };
        d = start;
        d.outfit_jobs[i] = good[2];
        CHECK(day_encode(&d,data) == size+more);
        const size_t at = part(data,"OJOB").at;
        for (size_t k = 0; k < sizeof wrong/sizeof *wrong; ++k) {
            memcpy(bad,data,size+more);
            put32(bad+at,wrong[k].did);
            put32(bad+at+4,wrong[k].phase);
            put32(bad+at+8,wrong[k].ticks);
            sign(bad,size+more);
            CHECK(!day_decode(&keep,bad,size+more) && !strcmp(keep.name,"keep"));
        }
        // Half an entry, and the same job twice.
        memcpy(bad,data,size+more);
        put32(bad+at-4,entry-1);
        sign(bad,size+more-1);
        CHECK(!day_decode(&keep,bad,size+more-1));
        memcpy(bad,data,size+more);
        memcpy(bad+at+entry,bad+at,entry);
        put32(bad+at-4,2*entry);
        sign(bad,size+more+entry);
        CHECK(!day_decode(&keep,bad,size+more+entry) && !strcmp(keep.name,"keep"));
    }

    // Jobs in the wrong order, and one whose place is missing.
    d = start;
    const int jail = job_row(13), krab = job_row(226);
    d.outfit_jobs[jail] = d.outfit_jobs[krab] = (IndoorJob){WORK_READY,0};
    CHECK(day_encode(&d,data) == size+more+entry && day_decode(&back,data,size+more+entry));
    const size_t at = part(data,"OJOB").at;
    memcpy(bad,data,size+more+entry);
    memcpy(bad+at,data+at+entry,entry);
    memcpy(bad+at+entry,data+at,entry);
    sign(bad,size+more+entry);
    CHECK(!day_decode(&keep,bad,size+more+entry));
    d = start;
    without_jail(&d);
    d.outfit_jobs[jail] = (IndoorJob){WORK_READY,0};
    CHECK(!day_valid(&d) && !day_encode(&d,data));

    // Every part at its fullest still fits, in the order of the table.
    d = start;
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) d.outfit_jobs[i] = (IndoorJob){WORK_IDLE,ACTIVITY_COOLDOWN_TICKS};
    for (int i = 0; i < DRESSED; ++i) {
        const int who = outfit_defs[dressed[i]].who;
        d.wishes[who].food = SALAD;
        CHECK(day_special_wish(&d,who));
    }
    d.tuxedo = (IndoorJob){WORK_INSIDE,5};
    const size_t full = day_encode(&d,data);
    CHECK(full == size+4+8+OUTFIT_JOB_COUNT*entry+16 && part(data,"OUTF").at < part(data,"OJOB").at);
    CHECK(part(data,"OJOB").at < part(data,"TUXE").at && day_decode(&back,data,full) && day_encode(&back,again) == full);
    CHECK(!memcmp(again,data,full) && back.tuxedo.ticks == 5);

    // All five parts in one file. The critic, search and an outfit job run independently.
    CHECK(day_welcome_gene(&d) && day_critic_start(&d) && day_critic_arrive(&d));
    d.outfit_jobs[job_row(12)] = (IndoorJob){WORK_OUTSIDE,7};
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(&d,BENCH));
    CHECK(!prize_win(&d,BENCH));
    size_t combined = day_encode(&d,data);
    CHECK(combined && get32(data+8+image_bytes(data)) == 5);
    CHECK(part(data,"TUXE").at < part(data,"CRIT").at && part(data,"CRIT").at < part(data,"PRIZ").at);
    CHECK(day_decode(&back,data,combined) && day_encode(&back,again) == combined && !memcmp(data,again,combined));
    CHECK(prize_count(&back,BENCH) == PRIZE_LIMIT && day_job(&back,GENE).phase == WORK_OUTSIDE);
    CHECK(!work_step(&back,2) && day_job(&back,SQUIDWARD).ticks == 3 && day_job(&back,SPONGEBOB).ticks == 5);
    CHECK(day_job(&back,GENE).ticks == CRITIC_LOOK_TICKS);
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
    tables();
    special_draw();
    deferred_bread();
    special_fit();
    special_serving();
    special_requests();
    outfit_jobs();
    job_conflicts();
    saves();
    search_saves();
    wish_saves();
    impossible_cooldowns();
    job_saves();
    slots();
    city_town();
    puts("Outfits and save parts passed.");
    return 0;
}
