/* HEX-324: the rules of the clarinet duel, from the first note to the saved result. */
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "core/quests.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static const char path[] = "duel-rules-test.town1";
static const int players[] = {SQUIDWARD,SQUILLIAM};

// Squidward has had his two meals and his quest, and Squilliam lives in the Tower.
static FirstDay neighbors(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    d.sectors = 0xffff;
    d.kitchen.coins = 100000;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&t,(Object){BAKERY,20,9}) && day_clear(&d,(Cell){26,9},0));
    CHECK(day_build(&d,&t,(Object){MOAI,10,1}) && day_build(&d,&t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&d,&t,(Object){HAMMOCK,8,2}) && !day_duel_unlocked(&d) && !day_duel_start(&d));
    while (d.wishes[SQUIDWARD].served < 2) {
        Wish *w = &d.wishes[SQUIDWARD];
        w->wait = 0;
        ++d.kitchen.stock[w->food];
        CHECK(day_deliver(&d,SQUIDWARD,w->served,NULL));
    }
    for (int step = 0; step < QUEST_STEPS; ++step) CHECK(day_quest_claim(&d,QUEST_STEPS*PEACE_AT_LAST+step,NULL));
    CHECK(day_build(&d,&t,(Object){TOWER_HOME,12,33}) && day_duel_unlocked(&d) && day_valid(&d));
    memset(d.visits,0,sizeof d.visits);
    return d;
}

static FirstDay playing(void)
{
    FirstDay d = neighbors();
    CHECK(day_duel_start(&d) && day_duel_begin(&d));
    return d;
}

static FirstDay finished(void)
{
    FirstDay d = playing();
    CHECK(day_duel_step(&d,DUEL_TICKS) && d.duel.phase == WORK_READY);
    return d;
}

static void whole_duel(void)
{
    CHECK(!day_duel_start(NULL) && !day_duel_begin(NULL) && !day_duel_step(NULL,1) && !day_dueling(NULL));
    CHECK(!day_duel_claim(NULL,NULL,NULL) && !day_duel_unlocked(NULL));
    FirstDay d = neighbors(), before = d;
    CHECK(!day_duel_begin(&d) && !day_duel_step(&d,1) && !day_duel_claim(&d,NULL,NULL) && !memcmp(&before,&d,sizeof d));
    CHECK(day_duel_start(&d) && day_dueling(&d) && !day_duel_start(&d) && !day_duel_step(&d,INT_MAX));
    CHECK(day_duel_begin(&d) && !day_duel_begin(&d) && d.duel.ticks == DUEL_TICKS);
    for (int i = 0; i < 2; ++i) {
        CHECK(day_working(&d,players[i]) && !day_away(&d,players[i]) && !day_work_start(&d,players[i]));
        CHECK(!d.work[players[i]].phase && !d.cooldown[players[i]]);
    }
    CHECK(!day_duel_step(&d,0) && !day_duel_step(&d,-1) && d.duel.ticks == DUEL_TICKS);
    // The kitchen's speed doesn't touch the show.
    day_production_step(&d,1000,true);
    CHECK(d.duel.ticks == DUEL_TICKS && !day_duel_step(&d,DUEL_TICKS-1) && d.duel.ticks == 1);
    CHECK(!day_duel_claim(&d,NULL,NULL) && day_duel_step(&d,1) && !day_duel_step(&d,1) && !day_dueling(&d));

    // Both are free again, and the result waits without holding anybody up.
    CHECK(!day_duel_start(&d));
    for (int i = 0; i < 2; ++i) CHECK(day_work_start(&d,players[i]));
    CHECK(day_valid(&d));
    int coins = d.kitchen.coins, xp = d.kitchen.xp, jelly = d.jelly;
    Payout paid;
    bool won;
    CHECK(day_duel_claim(&d,&paid,&won) && won && paid.coins == 12 && paid.xp == 6 && !paid.jelly);
    CHECK(d.kitchen.coins == coins+12 && d.kitchen.xp == xp+6 && d.jelly == jelly);
    CHECK(prize_count(&d,RECORD_PLAYER) == 1 && prizes_stored(&d,RECORD_PLAYER) == 1);
    CHECK(!day_duel_claim(&d,&paid,&won) && d.kitchen.coins == coins+12 && prize_count(&d,-1) == 1);
    CHECK(d.duel.cooldown == 180*SIM_HZ && !d.duel.phase && !d.cooldown[SQUIDWARD] && day_valid(&d));
}

static void pauses(void)
{
    // The pause runs with the kitchen, level with karate: nine seconds at 20x.
    for (int fast = 0; fast < 2; ++fast) {
        FirstDay d = finished();
        CHECK(day_duel_claim(&d,NULL,NULL));
        const int left = fast ? 9*SIM_HZ : DUEL_PAUSE;
        day_production_step(&d,left-1,fast);
        CHECK(d.duel.cooldown == (fast ? 20 : 1) && !day_duel_start(&d) && day_work_start(&d,SQUIDWARD));
        d.work[SQUIDWARD] = (IndoorJob){0};
        CHECK(day_production_step(&d,1,fast) && !d.duel.cooldown && day_duel_start(&d));
        // The second win pays the same, and never a second Record Player.
        CHECK(day_duel_begin(&d) && day_duel_step(&d,DUEL_TICKS));
        int coins = d.kitchen.coins, xp = d.kitchen.xp;
        bool won = true;
        CHECK(day_duel_claim(&d,NULL,&won) && !won && prize_count(&d,RECORD_PLAYER) == 1);
        CHECK(d.kitchen.coins == coins+12 && d.kitchen.xp == xp+6 && day_valid(&d));
    }
    // One that stands in town counts as well.
    FirstDay d = finished();
    Town t;
    CHECK(prize_win(&d,RECORD_PLAYER) && day_town(&d,&t) && prize_place(&d,&t,0,(Object){RECORD_PLAYER,16,16},0));
    bool won = true;
    CHECK(!prizes_stored(&d,-1) && day_duel_claim(&d,NULL,&won) && !won && prize_count(&d,-1) == 1);
}

static void full_hands(void)
{
    // No room on the list: pay coins and XP without promising a prize.
    FirstDay d = finished();
    bool won = true;
    Payout paid;
    for (int i = 0; i < PRIZE_LIMIT; ++i) d.prizes[i].kind = BENCH;
    int had = d.kitchen.coins;
    CHECK(!day_duel_prize(&d));
    CHECK(day_duel_claim(&d,&paid,&won) && !won && paid.coins == 12 && d.kitchen.coins == had+12);
    CHECK(!prize_count(&d,RECORD_PLAYER) && prize_count(&d,-1) == PRIZE_LIMIT);
    // A separate town with one slot left gets the Record Player exactly once.
    d.prizes[PRIZE_LIMIT-1] = (Prize){0};
    d.duel = (DuelJob){WORK_READY,0,0};
    CHECK(day_duel_prize(&d));
    CHECK(day_duel_claim(&d,&paid,&won) && won && d.kitchen.coins == had+24 && prize_count(&d,RECORD_PLAYER) == 1);
    CHECK(!day_duel_prize(&d));

    d = finished();
    d.kitchen.coins = INT_MAX-11;
    FirstDay before = d;
    CHECK(!day_duel_claim(&d,&paid,&won) && !memcmp(&before,&d,sizeof d)); // A full wallet keeps it waiting.
    d.kitchen.coins = 0;
    d.kitchen.xp = INT_MAX-5;
    CHECK(!day_duel_claim(&d,&paid,&won) && d.duel.phase == WORK_READY && !prize_count(&d,-1));
    d.kitchen.xp = 1000;
    CHECK(day_duel_claim(&d,&paid,&won) && won && d.kitchen.coins == 12 && d.kitchen.xp == 1006);
}

static void only_together(void)
{
    // Either of them being tied up is enough to put it off, and the other way round.
    for (int i = 0; i < 2; ++i) {
        int who = players[i];
        FirstDay d = neighbors();
        CHECK(day_work_start(&d,who) && !day_duel_start(&d));
        d.work[who] = (IndoorJob){WORK_READY,0};
        CHECK(day_valid(&d) && !day_duel_start(&d) && day_work_claim(&d,who,NULL) && day_duel_start(&d));
        d = neighbors();
        d.visits[who] = -1;
        CHECK(!day_duel_start(&d));
        // Rent that comes in during the show waits for the last note.
        d = playing();
        d.visits[who] = -1;
        CHECK(day_valid(&d) && day_duel_step(&d,DUEL_TICKS) && !day_working(&d,who));
    }
    FirstDay d = playing();
    CHECK(!day_lagoon_visit(&d,SQUIDWARD) && !day_tiki_visit_for(&d,SQUIDWARD) && !day_fish_start(&d,SQUIDWARD,false));
    CHECK(day_work_start(&d,DAVE) && day_valid(&d)); // Everybody else carries on.
}

/* ---- closing the game ------------------------------------------------------------- */

static void closed(void)
{
    // On the way there it waits. While they play it goes on, at any speed of the kitchen.
    for (int fast = 0; fast < 2; ++fast) {
        FirstDay d = neighbors();
        CHECK(day_duel_start(&d));
        d.saved_at = 1000;
        d.saved_fast = fast;
        day_elapsed(&d,1000+3600*SIM_HZ);
        CHECK(d.duel.phase == WORK_GOING && !d.duel.ticks && day_duel_begin(&d));
        d.saved_fast = fast;
        d.saved_at = 1000;
        day_elapsed(&d,1100);
        CHECK(d.duel.phase == WORK_OUTSIDE && d.duel.ticks == DUEL_TICKS-100 && day_valid(&d));
        day_elapsed(&d,1100); // The same moment twice
        CHECK(d.duel.ticks == DUEL_TICKS-100);
        day_elapsed(&d,900);  // A clock that was set back
        CHECK(d.duel.ticks == DUEL_TICKS-100);
        d.saved_at = 1100;
        day_elapsed(&d,1000+DUEL_TICKS);
        CHECK(d.duel.phase == WORK_READY && !d.duel.ticks);
        // It waits for the player for as long as it takes, once.
        int coins = d.kitchen.coins;
        day_elapsed(&d,1000+INT64_C(365)*24*3600*SIM_HZ);
        CHECK(d.duel.phase == WORK_READY && day_duel_claim(&d,NULL,NULL) && d.kitchen.coins == coins+12);
        d.saved_fast = fast;
        int64_t then = d.saved_at;
        day_elapsed(&d,then+30);
        CHECK(d.duel.cooldown == DUEL_PAUSE-(fast ? 600 : 30));
        day_elapsed(&d,then+DUEL_PAUSE);
        CHECK(!d.duel.cooldown && d.visits[SQUIDWARD] == -1 && !day_duel_start(&d)); // Rent first
        memset(d.visits,0,sizeof d.visits);
        CHECK(day_duel_start(&d));
    }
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

static void sign(uint8_t *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size-4; ++i) hash = (hash ^ data[i])*16777619u;
    put32(data+size-4,hash);
}

static void same_again(const FirstDay *d)
{
    static uint8_t data[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    static FirstDay back;
    size_t size = day_encode(d,data);
    CHECK(size && day_decode(&back,data,size) && day_encode(&back,again) == size && !memcmp(data,again,size));
    CHECK(!memcmp(&back.duel,&d->duel,sizeof d->duel) && !memcmp(back.prizes,d->prizes,sizeof d->prizes));
}

static void wardrobe(void)
{
    FirstDay d = neighbors();
    CHECK(day_tuxedo_start(&d) && !day_duel_start(&d));
    CHECK(day_work_enter(&d,SQUIDWARD) && !day_duel_start(&d));
    day_production_step(&d,TUXEDO_TICKS,false);
    CHECK(day_job(&d,SQUIDWARD).phase == WORK_READY && !day_duel_start(&d));
    CHECK(day_tuxedo_claim(&d,NULL) && outfit_wear(&d,SQUIDWARD,OUTFIT_TUXEDO));
    CHECK(day_duel_start(&d) && day_duel_begin(&d));
    same_again(&d);

    d = playing();
    CHECK(!day_tuxedo_start(&d));
    // A corrupt combination must be refused even though the two work[] slots are empty.
    d.tuxedo = (IndoorJob){WORK_INSIDE,100};
    CHECK(!day_valid(&d));
    d.duel = (DuelJob){WORK_READY,0,0};
    CHECK(day_valid(&d));
    // All five optional parts, including the last prize slot.
    Town t;
    d.kitchen.xp = 1900;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){CINEMA,23,17}) && day_welcome_gene(&d));
    CHECK(day_critic_start(&d) && day_critic_arrive(&d));
    CHECK(outfit_earn(&d,OUTFIT_NAVY) && outfit_wear(&d,KRABS,OUTFIT_NAVY));
    CHECK(PRIZE_LIMIT == 256);
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(&d,RECORD_PLAYER));
    CHECK(day_valid(&d));
    same_again(&d);
    CHECK(day_duel_claim(&d,NULL,NULL) && day_tuxedo_running(&d) && critic_busy(&d,GENE));
    d.critic.phase = INT_MAX;
    CHECK(day_job(&d,GENE).phase == WORK_IDLE && !day_valid(&d));
}

static void part(void)
{
    static uint8_t plain[DAY_SAVE_BYTES], data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES];
    static FirstDay back, keep;
    FirstDay d = neighbors();
    const size_t image = day_encode(&d,plain), at = 8+image+4;
    CHECK(image && !memcmp(plain,"BBE",3)); // No duel yet, no part and no wrapper.
    same_again(&d);

    // Each phase takes the same 12 bytes behind an unchanged image.
    CHECK(day_duel_start(&d));
    d.duel.ticks = 77;
    const DuelJob jobs[] = {{WORK_GOING,0,0},{WORK_GOING,TRIP_LIMIT-1,0},{WORK_OUTSIDE,DUEL_TICKS,0},{WORK_OUTSIDE,1,0},
                            {WORK_READY,0,0},{WORK_IDLE,0,DUEL_PAUSE},{WORK_IDLE,0,1}};
    size_t size = 0;
    for (size_t i = 0; i < sizeof jobs/sizeof *jobs; ++i) {
        d.duel = jobs[i];
        size = day_encode(&d,data);
        CHECK(size == at+8+12+4 && !memcmp(data,"BBF1",4) && !memcmp(data+8,plain,image));
        CHECK(get32(data+at-4) == 1 && !memcmp(data+at,"DUEL",4) && get32(data+at+4) == 12);
        CHECK((int)get32(data+at+8) == jobs[i].phase && (int)get32(data+at+12) == jobs[i].ticks &&
              (int)get32(data+at+16) == jobs[i].cooldown);
        same_again(&d);
    }
    // Once the pause is over, the town has its old bytes back.
    d.duel = (DuelJob){0};
    CHECK(day_encode(&d,data) == image && !memcmp(data,plain,image));

    // Any flipped bit or missing end is noticed, and nothing is taken over.
    d.duel = (DuelJob){WORK_OUTSIDE,500,0};
    size = day_encode(&d,data);
    memset(&keep,0,sizeof keep);
    strcpy(keep.name,"keep");
    for (size_t i = 0; i < size; ++i) {
        memcpy(bad,data,size);
        bad[i] ^= 1u << (i%8);
        CHECK(!day_decode(&keep,bad,size) && !day_decode(&keep,data,i) && !strcmp(keep.name,"keep"));
    }
    // Correctly signed, but impossible.
    const DuelJob wrong[] = {
        {0,0,0}, {WORK_IDLE,1,0}, {WORK_IDLE,0,-1}, {WORK_IDLE,0,DUEL_PAUSE+1}, {WORK_IDLE,0,INT_MIN}, {WORK_IDLE,0,INT_MAX},
        {WORK_GOING,-1,0}, {WORK_GOING,TRIP_LIMIT,0}, {WORK_GOING,0,1}, {WORK_OUTSIDE,0,0}, {WORK_OUTSIDE,-1,0},
        {WORK_OUTSIDE,DUEL_TICKS+1,0}, {WORK_OUTSIDE,1,1}, {WORK_READY,1,0}, {WORK_READY,0,1}, {WORK_INSIDE,1,0},
        {WORK_SPAR,1,0}, {WORK_SPAR_GOING,1,0}, {WORK_SPAR_READY,0,0}, {-1,0,0}, {INT_MAX,1,0}, {INT_MIN,1,0}
    };
    for (size_t i = 0; i < sizeof wrong/sizeof *wrong; ++i) {
        memcpy(bad,data,size);
        put32(bad+at+8,(uint32_t)wrong[i].phase);
        put32(bad+at+12,(uint32_t)wrong[i].ticks);
        put32(bad+at+16,(uint32_t)wrong[i].cooldown);
        sign(bad,size);
        CHECK(!day_decode(&keep,bad,size) && !strcmp(keep.name,"keep"));
        FirstDay odd = d;
        odd.duel = wrong[i];
        if (i) CHECK(!day_valid(&odd) && !day_encode(&odd,bad));
    }
    // A length that isn't twelve, a second copy and an unknown neighbor.
    for (int bytes = 8; bytes <= 16; bytes += 8) {
        memcpy(bad,data,at+8+12);
        memset(bad+at+20,0,8);
        put32(bad+at+4,(uint32_t)bytes);
        sign(bad,at+8+bytes+4);
        CHECK(!day_decode(&back,bad,at+8+bytes+4));
    }
    memcpy(bad,data,at+20);
    memcpy(bad+at+20,data+at,20);
    put32(bad+at-4,2);
    sign(bad,at+40+4);
    CHECK(!day_decode(&back,bad,at+40+4));
    memcpy(bad+at+20,"DUET",4);
    sign(bad,at+40+4);
    CHECK(!day_decode(&back,bad,at+40+4));

    // Nobody can be in two places, and without Squilliam there's no duel.
    for (int i = 0; i < 2; ++i) {
        FirstDay odd = d;
        odd.work[players[i]] = (IndoorJob){WORK_OUTSIDE,100};
        CHECK(!day_valid(&odd));
        odd.duel = (DuelJob){WORK_READY,0,0};
        CHECK(day_valid(&odd));
        odd = d;
        odd.visits[players[i]] = 1;
        CHECK(!day_valid(&odd));
    }
    FirstDay alone = d;
    alone.lots[SQUILLIAM_LOT] = (Cell){-1,-1};
    CHECK(!day_valid(&alone));

    // Together with a full list of prizes and an outfit it still fits.
    d.outfits = 1;
    while (prize_win(&d,RECORD_PLAYER)) {}
    CHECK(prize_count(&d,-1) == PRIZE_LIMIT && day_encode(&d,data) <= DAY_SAVE_BYTES);
    same_again(&d);
    d.duel = (DuelJob){WORK_READY,0,0};
    memset(d.prizes,0,sizeof d.prizes);
    CHECK(day_duel_claim(&d,NULL,NULL));
    same_again(&d);
}

// Close and open the town after every step. Nothing is lost and nothing pays twice.
static void slots(bool outer)
{
    remove(path);
    FirstDay start = neighbors();
    static FirstDay d;
    Town t;
    d = start;
    City *city = city_import(&d,11);
    CHECK(city && city_attach(city,&d) && day_town(&d,&t));
    if (outer) {
        CityQuote quote;
        CHECK(city_quote(city,(Cell){-1,1},&quote) && city_purchase(city,quote));
    }
    int coins = d.kitchen.coins;
    for (int step = 0; step < 6; ++step) {
        bool won = false;
        if (step == 0) CHECK(day_duel_start(&d));
        if (step == 1) CHECK(day_duel_begin(&d));
        if (step == 2) CHECK(!day_duel_step(&d,DUEL_TICKS-1));
        if (step == 3) CHECK(day_duel_step(&d,1));
        if (step == 4) CHECK(day_duel_claim(&d,NULL,&won) && won);
        if (step == 5) CHECK(!day_duel_claim(&d,NULL,&won) && day_production_step(&d,DUEL_PAUSE,false));
        DuelJob job = d.duel;
        CHECK(city_slot_save(city,path) && city_slot_load(&city,path,99) && city_attach(city,&d) && day_town(&d,&t));
        CHECK(!memcmp(&job,&d.duel,sizeof job) && d.kitchen.coins == coins+(step > 3 ? 12 : 0));
        CHECK(prize_count(&d,-1) == (step > 3));
    }
    CHECK(!d.duel.cooldown && day_duel_start(&d));
    city_free(city);
    CHECK(!remove(path));
}

int main(void)
{
    whole_duel();
    pauses();
    full_hands();
    only_together();
    closed();
    wardrobe();
    part();
    slots(false);
    slots(true);
    puts("duel rules: ok");
    return EXIT_SUCCESS;
}
