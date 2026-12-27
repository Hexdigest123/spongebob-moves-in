/* HEX-600: the critic inspects the Krusty Krab. The rules, time away and the CRIT part. */
#include "core/city.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/outfits.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#define REJECT(day, change) do { \
    FirstDay bad = (day); bad.change; CHECK(!day_valid(&bad)); \
} while (0)

static const char path[] = "critic-test.town1";
enum { FAST = 20, VISIT = CRITIC_LOOK_TICKS+CRITIC_TICKS+CRITIC_LEAVE_TICKS };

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

static FirstDay town(bool joined)
{
    FirstDay d;
    day_init(&d);
    d.kitchen.xp = 900;
    d.harvests = 63;
    d.lots[PINEAPPLE_LOT] = (Cell){11,21};
    d.lots[DAVE_LOT] = (Cell){16,13};
    d.wishes[DAVE].served = 1;
    d.lots[BAKERY_LOT] = (Cell){20,9};
    d.sectors |= 1<<1;
    CHECK(day_clear(&d,(Cell){10,2},0));
    d.lots[PATRICK_LOT] = (Cell){15,21};
    d.lots[CINEMA_LOT] = (Cell){15,16};
    if (joined) CHECK(day_welcome_gene(&d));
    CHECK(day_valid(&d));
    return d;
}

// A town in which the inspection has got this far, with some of the time used up.
static FirstDay during(int phase)
{
    FirstDay d = town(true);
    d.work_done[GENE] = 3; // Three reviews before it.
    if (phase >= CRITIC_GOING) CHECK(day_critic_start(&d));
    if (phase >= CRITIC_LOOKING) CHECK(day_critic_arrive(&d));
    if (phase >= CRITIC_ENTERING) CHECK(day_critic_step(&d,CRITIC_LOOK_TICKS,false,false));
    if (phase >= CRITIC_INSIDE) CHECK(day_work_enter(&d,GENE));
    if (phase >= CRITIC_LEAVING) CHECK(day_critic_step(&d,CRITIC_TICKS,false,false));
    if (phase >= CRITIC_READY) CHECK(day_critic_step(&d,CRITIC_LEAVE_TICKS,false,false));
    CHECK(d.critic.phase == phase);
    if (d.critic.ticks > 40) CHECK(!day_critic_step(&d,40,false,false));
    else if (critic_walking(&d,GENE)) d.critic.ticks = 40; // Held up by someone.
    CHECK(day_valid(&d));
    return d;
}

static void rules(void)
{
    FirstDay d = town(false);
    CHECK(!day_critic_start(&d) && !day_critic_start(NULL)); // Nobody to send yet.
    CHECK(day_welcome_gene(&d));
    CHECK(!strcmp(resident_names[GENE],"The critic") && !strcmp(resident_mention(GENE),"the critic"));
    CHECK(resident_mention(KRABS) == resident_names[KRABS]);
    CHECK(critic_reward.coins == 40 && critic_reward.xp == 10 && !critic_reward.jelly);
    CHECK(!critic_busy(&d,GENE) && day_job(&d,GENE).phase == WORK_IDLE);
    CHECK(!day_critic_arrive(&d) && !day_work_enter(&d,GENE) && !day_critic_claim(&d,NULL));

    // Busy from the first step until he's back, but away only while inside.
    static const int seen[] = {WORK_IDLE,WORK_GOING,WORK_OUTSIDE,WORK_GOING,WORK_INSIDE,WORK_OUTSIDE,WORK_READY};
    for (int phase = CRITIC_GOING; phase <= CRITIC_READY; ++phase) {
        d = during(phase);
        CHECK(day_job(&d,GENE).phase == seen[phase] && day_job(&d,GENE).ticks == d.critic.ticks);
        CHECK(critic_busy(&d,GENE) == (phase < CRITIC_READY) && !critic_busy(&d,KRABS));
        CHECK(critic_walking(&d,GENE) == (phase == CRITIC_GOING || phase == CRITIC_ENTERING));
        CHECK(day_away(&d,GENE) == (phase == CRITIC_INSIDE));
        CHECK(d.work[GENE].phase == WORK_IDLE && !day_work_start(&d,GENE) && !day_critic_start(&d));
        CHECK(!day_lagoon_visit(&d,GENE) && day_movie_start(&d) && day_valid(&d)); // Dave isn't involved.
        if (phase != CRITIC_READY) CHECK(!day_critic_claim(&d,NULL));
    }

    // One of his two tasks at a time, each with its own pause.
    d = town(true);
    CHECK(day_work_start(&d,GENE) && !day_critic_start(&d) && day_work_enter(&d,GENE));
    CHECK(!day_critic_start(&d) && day_production_step(&d,GENE_JOB_TICKS,false));
    CHECK(d.work[GENE].phase == WORK_READY && !day_critic_start(&d));
    CHECK(day_work_claim(&d,GENE,NULL) && d.cooldown[GENE] && !d.critic.done && day_critic_start(&d));
    // A rent visit goes first.
    d = town(true);
    d.gene_rent = 0;
    d.visits[GENE] = -1;
    CHECK(day_valid(&d) && !day_critic_start(&d));

    // Turning back costs nothing. Once he looks, he stays.
    for (int phase = CRITIC_GOING; phase <= CRITIC_READY; ++phase) {
        d = during(phase);
        CriticVisit before = d.critic;
        day_work_abandon(&d,GENE);
        if (phase == CRITIC_GOING || phase == CRITIC_ENTERING) {
            CHECK(!d.critic.phase && !d.critic.ticks && !d.critic.cooldown && !d.critic.done);
            CHECK(day_valid(&d) && day_critic_start(&d));
        } else CHECK(!memcmp(&before,&d.critic,sizeof before));
        // Only the look itself starts over when the restaurant moves.
        d = during(phase);
        before = d.critic;
        day_critic_restart(&d);
        if (phase == CRITIC_LOOKING) CHECK(d.critic.phase == CRITIC_GOING && !d.critic.ticks && day_valid(&d));
        else CHECK(!memcmp(&before,&d.critic,sizeof before));
        d = during(phase);
        day_critic_skip_look(&d);
        if (phase == CRITIC_LOOKING) CHECK(d.critic.phase == CRITIC_ENTERING && !d.critic.ticks && day_valid(&d));
        else CHECK(!memcmp(&before,&d.critic,sizeof before));
    }
}

static void timing(void)
{
    for (int fast = 0; fast <= 1; ++fast) {
        // The walk waits for the street. Both looks take the same time at 20x.
        FirstDay d = during(CRITIC_GOING);
        d.critic.ticks = 0;
        day_advance(&d,5*60*SIM_HZ,fast);
        CHECK(d.critic.phase == CRITIC_GOING && !d.critic.ticks && day_critic_arrive(&d));
        CHECK(!day_critic_arrive(&d) && d.critic.ticks == CRITIC_LOOK_TICKS);
        CHECK(!day_critic_step(&d,CRITIC_LOOK_TICKS-1,fast,false) && d.critic.ticks == 1);
        CHECK(!day_work_enter(&d,GENE) && day_critic_step(&d,1,fast,false));
        CHECK(d.critic.phase == CRITIC_ENTERING && !d.critic.ticks);
        day_advance(&d,SIM_HZ,fast);
        CHECK(d.critic.phase == CRITIC_ENTERING && !d.critic.ticks && day_work_enter(&d,GENE));
        CHECK(!day_work_enter(&d,GENE) && d.critic.ticks == CRITIC_TICKS && CRITIC_TICKS == 30*60*SIM_HZ);
        int inside = fast ? CRITIC_TICKS/FAST : CRITIC_TICKS;
        CHECK(!day_critic_step(&d,inside-1,fast,false) && d.critic.phase == CRITIC_INSIDE);
        CHECK(d.critic.ticks == (fast ? FAST : 1) && day_critic_step(&d,1,fast,false));
        CHECK(d.critic.phase == CRITIC_LEAVING && !day_critic_claim(&d,NULL));
        CHECK(!day_critic_step(&d,CRITIC_LEAVE_TICKS-1,fast,false) && day_critic_step(&d,1,fast,false));
        CHECK(d.critic.phase == CRITIC_READY && !d.critic.ticks);

        // The verdict waits, and a full wallet keeps it.
        CHECK(!day_critic_step(&d,INT_MAX,fast,true) && d.critic.phase == CRITIC_READY && day_valid(&d));
        int coins = d.kitchen.coins, xp = d.kitchen.xp, rent = d.gene_rent, reviews = d.work_done[GENE];
        d.kitchen.coins = INT_MAX-39;
        FirstDay full = d;
        CHECK(!day_critic_claim(&d,NULL) && !memcmp(&full,&d,sizeof d));
        d.kitchen.coins = coins;
        Payout paid;
        CHECK(day_critic_claim(&d,&paid) && paid.coins == 40 && paid.xp == 10 && !paid.jelly);
        CHECK(d.kitchen.coins == coins+40 && d.kitchen.xp == xp+10 && d.gene_rent == rent);
        CHECK(d.work_done[GENE] == reviews && !d.cooldown[GENE] && d.critic.done == 1 && !d.critic.phase);
        FirstDay once = d;
        CHECK(!day_critic_claim(&d,NULL) && !memcmp(&once,&d,sizeof d) && day_valid(&d));

        // The usual two minutes, during which he can write.
        CHECK(d.critic.cooldown == ACTIVITY_COOLDOWN_TICKS && !day_critic_start(&d) && day_work_start(&d,GENE));
        day_work_abandon(&d,GENE);
        int pause = fast ? ACTIVITY_COOLDOWN_TICKS/FAST : ACTIVITY_COOLDOWN_TICKS;
        CHECK(!day_critic_step(&d,pause-1,fast,false) && !day_critic_start(&d));
        CHECK(day_critic_step(&d,1,fast,false) && !d.critic.cooldown && day_critic_start(&d));
        CHECK(d.critic.done == 1 && day_valid(&d));
    }
    FirstDay d = during(CRITIC_READY);
    d.critic.done = INT_MAX;
    CHECK(day_critic_claim(&d,NULL) && d.critic.done == INT_MAX);
    CHECK(!day_critic_step(&d,0,false,false) && !day_critic_step(&d,-1,true,false) && !day_critic_step(NULL,1,false,false));
}

// Frames of any length add up to the same visit.
static void frames(void)
{
    uint32_t random = 77;
    for (int run = 0; run < 60; ++run) {
        int phase = run%2 ? CRITIC_INSIDE : CRITIC_LOOKING;
        bool fast = run%4 > 1, away = run%3 == 0;
        FirstDay whole = during(phase), parts = whole;
        int total = 1+(int)((random = random*1664525u+1013904223u)>>8)%((fast ? 1 : FAST)*CRITIC_TICKS/FAST+300);
        day_critic_step(&whole,total,fast,away);
        for (int left = total; left > 0;) {
            int n = 1+(int)((random = random*1664525u+1013904223u)>>8)%(run%5 ? 7 : 900);
            if (n > left) n = left;
            day_critic_step(&parts,n,fast,away);
            left -= n;
        }
        CHECK(!memcmp(&whole.critic,&parts.critic,sizeof whole.critic) && day_valid(&whole));
    }
}

static FirstDay after(FirstDay d, int64_t ticks, bool fast)
{
    d.saved_at = 1000;
    d.saved_fast = fast;
    day_elapsed(&d,1000+ticks);
    CHECK(day_valid(&d));
    return d;
}

static void time_away(void)
{
    // He sets off with the player watching. Later steps go on without them.
    FirstDay d = after(during(CRITIC_GOING),1000000,false);
    CHECK(d.critic.phase == CRITIC_GOING && d.critic.ticks == 40);
    d = during(CRITIC_LOOKING);
    d.critic.ticks = CRITIC_LOOK_TICKS;
    CHECK(after(d,CRITIC_LOOK_TICKS-1,false).critic.phase == CRITIC_LOOKING);
    FirstDay in = after(d,CRITIC_LOOK_TICKS,false);
    CHECK(in.critic.phase == CRITIC_INSIDE && in.critic.ticks == CRITIC_TICKS);
    in = after(d,CRITIC_LOOK_TICKS+CRITIC_TICKS,false);
    CHECK(in.critic.phase == CRITIC_LEAVING && in.critic.ticks == CRITIC_LEAVE_TICKS);
    in = after(d,VISIT-1,false);
    CHECK(in.critic.phase == CRITIC_LEAVING && in.critic.ticks == 1);
    in = after(d,VISIT,false);
    CHECK(in.critic.phase == CRITIC_READY && !in.critic.done && day_critic_claim(&in,NULL));
    in = after(d,CRITIC_LOOK_TICKS+CRITIC_TICKS/FAST+CRITIC_LEAVE_TICKS-1,true);
    CHECK(in.critic.phase == CRITIC_LEAVING && in.critic.ticks == 1);
    in = after(d,INT64_C(1) << 40,true);
    CHECK(in.critic.phase == CRITIC_READY && !in.critic.ticks);
    in = after(during(CRITIC_ENTERING),1,false);
    CHECK(in.critic.phase == CRITIC_INSIDE && in.critic.ticks == CRITIC_TICKS-1);
    // Neither a second start nor a clock set back changes anything.
    in = after(during(CRITIC_INSIDE),0,false);
    CHECK(in.critic.ticks == CRITIC_TICKS-40 && after(in,-500,false).critic.ticks == in.critic.ticks);
    d = during(CRITIC_READY);
    CHECK(day_critic_claim(&d,NULL) && after(d,ACTIVITY_COOLDOWN_TICKS-1,false).critic.cooldown == 1);
    CHECK(!after(d,ACTIVITY_COOLDOWN_TICKS/FAST,true).critic.cooldown);
}

static void invalid(void)
{
    FirstDay d = town(true);
    REJECT(d,critic.phase = -1);
    REJECT(d,critic.phase = CRITIC_READY+1);
    REJECT(d,critic.ticks = 1);
    REJECT(d,critic.done = -1);
    REJECT(d,critic.cooldown = 1); // Nothing to rest from.
    d.critic.done = 1;
    d.critic.cooldown = ACTIVITY_COOLDOWN_TICKS;
    CHECK(day_valid(&d));
    REJECT(d,critic.cooldown = ACTIVITY_COOLDOWN_TICKS+1);
    REJECT(d,critic.cooldown = -1);
    REJECT(d,critic.phase = CRITIC_GOING);
    static const int limit[] = {0,TRIP_LIMIT-1,CRITIC_LOOK_TICKS,TRIP_LIMIT-1,CRITIC_TICKS,CRITIC_LEAVE_TICKS,0};
    for (int phase = CRITIC_GOING; phase <= CRITIC_READY; ++phase) {
        d = during(phase);
        REJECT(d,critic.ticks = -1);
        REJECT(d,critic.ticks = limit[phase]+1);
        if (phase != CRITIC_READY && !critic_walking(&d,GENE)) REJECT(d,critic.ticks = 0);
        REJECT(d,critic.cooldown = 1);
        REJECT(d,work[GENE].phase = WORK_GOING);
        REJECT(d,gene_joined = 0);
    }
    d = town(false);
    REJECT(d,critic.phase = CRITIC_GOING);
    REJECT(d,critic.done = 1);
}

static void saves(void)
{
    static uint8_t plain[DAY_SAVE_BYTES], data[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES+1];
    // Without an inspection the file stays as it was before there was one.
    FirstDay d = town(true), back, keep;
    d.work_done[GENE] = 3;
    const size_t image = day_encode(&d,plain), part = 8+image+4, size = part+8+16+4;
    CHECK(image == 6563 && !memcmp(plain,"BBEC",4));
    CHECK(day_decode(&back,plain,image) && !back.critic.phase && !back.critic.done && back.work_done[GENE] == 3);

    for (int phase = CRITIC_GOING; phase <= CRITIC_READY+1; ++phase) {
        bool claimed = phase > CRITIC_READY;
        d = during(claimed ? CRITIC_READY : phase);
        FirstDay old = d; // The same town without his visits.
        if (claimed) {
            CHECK(day_critic_claim(&d,NULL) && !day_critic_step(&d,50,false,false));
            old = d;
        }
        old.critic = (CriticVisit){0};
        CHECK(day_encode(&old,plain) == image && day_encode(&d,data) == size);
        CHECK(!memcmp(data,"BBF1",4) && get32(data+4) == image && !memcmp(data+8,plain,image));
        CHECK(get32(data+part-4) == 1 && !memcmp(data+part,"CRIT",4) && get32(data+part+4) == 16);
        const int fields[] = {d.critic.phase,d.critic.ticks,d.critic.done,d.critic.cooldown};
        for (int i = 0; i < 4; ++i) CHECK(get32(data+part+8+4*i) == (uint32_t)fields[i]);
        CHECK(day_decode(&back,data,size) && !memcmp(&back.critic,&d.critic,sizeof d.critic));
        CHECK(day_encode(&back,again) == size && !memcmp(again,data,size));

        // Through a real file: same place, one reward, his reviews untouched.
        CHECK(day_save(&d,path));
        day_init(&back);
        CHECK(day_load(&back,path) && !remove(path) && !memcmp(&back.critic,&d.critic,sizeof d.critic));
        CHECK(back.work_done[GENE] == 3 && back.gene_joined && back.gene_rent == d.gene_rent);
        if (phase == CRITIC_GOING) CHECK(day_critic_arrive(&back));
        if (phase <= CRITIC_LOOKING) CHECK(day_critic_step(&back,CRITIC_LOOK_TICKS,true,false));
        if (phase <= CRITIC_ENTERING) CHECK(day_work_enter(&back,GENE));
        if (phase <= CRITIC_LEAVING) CHECK(day_critic_step(&back,CRITIC_TICKS,true,false));
        CHECK(day_critic_claim(&back,NULL) == !claimed && !day_critic_claim(&back,NULL));
        CHECK(back.critic.done == 1 && back.work_done[GENE] == 3 && back.kitchen.coins == old.kitchen.coins+(claimed ? 0 : 40));
    }

    // Nothing damaged gets in, and the town in memory stays.
    d = during(CRITIC_INSIDE);
    CHECK(day_encode(&d,data) == size);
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
    const struct { size_t at; uint32_t value; } wrong[] = {
        {part-4,0}, {part-4,2}, {part,get32((const uint8_t *)"CRIS")}, {part,get32((const uint8_t *)"OUTF")},
        {part+4,0}, {part+4,15}, {part+4,17}, {part+4,UINT32_MAX},
        {part+8,CRITIC_HOME}, {part+8,CRITIC_LOOKING}, {part+8,CRITIC_READY}, {part+8,CRITIC_READY+1}, {part+8,UINT32_MAX},
        {part+12,0}, {part+12,CRITIC_TICKS+1}, {part+12,UINT32_MAX}, {part+16,UINT32_C(1) << 31}, {part+20,1}, {part+20,UINT32_MAX}
    };
    for (size_t i = 0; i < sizeof wrong/sizeof *wrong; ++i) {
        memcpy(bad,data,size);
        put32(bad+wrong[i].at,wrong[i].value);
        sign(bad,size);
        CHECK(!day_decode(&keep,bad,size) && !strcmp(keep.name,"keep"));
    }

    // A town without a visit has no part. An empty one isn't ours.
    memcpy(bad,data,size);
    memset(bad+part+8,0,16);
    sign(bad,size);
    CHECK(!day_decode(&keep,bad,size) && !strcmp(keep.name,"keep"));

    // On disk a damaged file is neither read nor written over.
    memcpy(bad,data,size);
    bad[part+12] ^= 1;
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(bad,1,size,f) == size && !fclose(f));
    CHECK(day_read_file(&keep,path) == STORY_UNREADABLE && !day_load(&keep,path) && !strcmp(keep.name,"keep"));
    CHECK(!day_save_slot(&d,path,true));
    f = fopen(path,"rb");
    CHECK(f && fread(again,1,sizeof again,f) == size && feof(f) && !fclose(f) && !memcmp(again,bad,size));
    CHECK(!remove(path));

    // Next to the outfits, in the order of the table.
    CHECK(outfit_earn(&d,OUTFIT_SANTA) && outfit_wear(&d,SPONGEBOB,OUTFIT_SANTA));
    CHECK(day_encode(&d,data) == size+16 && get32(data+part-4) == 2);
    CHECK(!memcmp(data+part,"OUTF",4) && !memcmp(data+part+16,"CRIT",4));
    CHECK(day_decode(&back,data,size+16) && back.outfits == d.outfits && back.critic.ticks == d.critic.ticks);
    memcpy(bad,data,part);
    memcpy(bad+part,data+part+16,24);
    memcpy(bad+part+24,data+part,16);
    sign(bad,size+16);
    CHECK(!day_decode(&keep,bad,size+16));

    // A City keeps the same part around its own land.
    City *city = city_import(&d,7);
    CHECK(city && city_attach(city,&d) && city_slot_save(city,path));
    city_free(city);
    city = NULL;
    CHECK(city_slot_load(&city,path,7) && city_attach(city,&back));
    CHECK(!memcmp(&back.critic,&d.critic,sizeof d.critic) && outfit_worn(&back,SPONGEBOB) == OUTFIT_SANTA);
    city_free(city);
    CHECK(!remove(path));
}

int main(void)
{
    remove(path);
    rules();
    timing();
    frames();
    time_away();
    invalid();
    saves();
    puts("The critic's inspection passed.");
    return 0;
}
