#include "core/elapsed.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay progression(void)
{
    FirstDay d;
    day_init(&d);
    CHECK(!day_leash_start(&d,LEASH_GARY));
    d.lots[PINEAPPLE_LOT] = (Cell){13,21};
    d.construction[PINEAPPLE_LOT] = 1;
    CHECK(!day_leash_unlocked(&d,LEASH_GARY));
    CHECK(day_build_step(&d,1) && day_leash_start(&d,LEASH_GARY));
    CHECK(!day_leash_unlocked(&d,LEASH_JELLY) && day_valid(&d));
    CHECK(d.leash.ticks == 300*SIM_HZ && !day_leash_claim(&d,LEASH_GARY,NULL));
    d.rent = 1;
    CHECK(day_step(&d,1) && d.visits[SPONGEBOB] == -1 && day_valid(&d));
    d.visits[SPONGEBOB] = 1;
    CHECK(!day_valid(&d));
    d.visits[SPONGEBOB] = -1;
    day_step(&d,LEASH_TICKS-2);
    CHECK(d.leash.ticks == 1 && day_working(&d,SPONGEBOB));
    CHECK(day_step(&d,1) && !day_working(&d,SPONGEBOB));
    d.visits[SPONGEBOB] = VISIT_TICKS;
    CHECK(day_valid(&d) && day_leash_claim(&d,LEASH_GARY,NULL));
    CHECK(!day_leash_claim(&d,LEASH_GARY,NULL));
    d.visits[SPONGEBOB] = 0;
    d.harvests = 3;
    d.lots[DAVE_LOT] = (Cell){20,21};
    d.wishes[DAVE].served = 1;
    d.lots[BAKERY_LOT] = (Cell){20,9};
    d.sectors |= (1<<1) | (1<<2);
    CHECK(day_clear(&d,(Cell){10,2},0));
    d.lots[PATRICK_LOT] = (Cell){10,4};
    d.lots[SQUIDWARD_LOT] = (Cell){13,4};
    d.lots[NET_LOT] = (Cell){10,9};
    d.construction[NET_LOT] = 1;
    CHECK(!day_leash_start(&d,LEASH_JELLY));
    d.leash.done[1] = 1;
    CHECK(!day_valid(&d));
    d.leash.done[1] = 0;
    CHECK(day_build_step(&d,1) && day_leash_unlocked(&d,LEASH_JELLY));
    CHECK(day_valid(&d));
    return d;
}

static void timers(FirstDay d)
{
    int seed = d.fishing_seed;
    CHECK(!day_leash_start(&d,LEASH_GARY) && day_leash_start(&d,LEASH_JELLY));
    CHECK(!day_leash_start(&d,LEASH_JELLY) && !day_away(&d,SPONGEBOB));
    CHECK(!day_moment_ready(&d,SPONGEBOB,0));
    d.kitchen.stock[SALAD] = 1;
    CHECK(day_deliver(&d,SPONGEBOB,0,NULL) && day_valid(&d));
    day_advance(&d,1,true);
    CHECK(d.leash.ticks == LEASH_TICKS-20);
    d.saved_at = 1;
    d.saved_fast = true;
    day_elapsed(&d,d.saved_at+LEASH_TICKS/20-2);
    CHECK(!d.leash.cooldown[0] && d.leash.ticks == 20);
    day_elapsed(&d,d.saved_at+1);
    CHECK(!d.leash.ticks && !day_working(&d,SPONGEBOB));
    CHECK(!day_leash_start(&d,LEASH_GARY) && !day_leash_claim(&d,LEASH_GARY,NULL));
    CHECK(day_work_start(&d,SPONGEBOB) && day_valid(&d));
    d.kitchen.coins = INT_MAX;
    CHECK(!day_leash_claim(&d,LEASH_JELLY,NULL) && !d.leash.done[1]);
    d.kitchen.coins = 0;
    d.kitchen.xp = 150;
    int jelly = d.jelly;
    Payout paid;
    CHECK(day_leash_claim(&d,LEASH_JELLY,&paid));
    CHECK(paid.coins == 25 && paid.xp == 5 && !paid.jelly);
    CHECK(d.kitchen.coins == 25+115 && d.kitchen.xp == 155 && d.jelly == jelly+10);
    CHECK(!d.fishing_done && d.fishing_seed == seed && !day_unlocked(&d,FIELDS_LOT));
    CHECK(d.leash.done[0] == 1 && d.leash.done[1] == 1 && d.leash.cooldown[1] == 120*SIM_HZ);
    CHECK(!day_leash_claim(&d,LEASH_JELLY,NULL) && day_working(&d,SPONGEBOB));
    d.saved_fast = false;
    day_elapsed(&d,d.saved_at+ACTIVITY_COOLDOWN_TICKS-1);
    CHECK(d.leash.cooldown[1] == 1 && day_step(&d,1) && !d.leash.cooldown[1]);
    CHECK(day_valid(&d));
}

static void busy(FirstDay d)
{
    CHECK(day_valid(&d) && !day_leash_start(&d,LEASH_JELLY));
    d.leash.kind = LEASH_JELLY;
    d.leash.ticks = 1;
    CHECK(!day_valid(&d));
    d.leash.ticks = 0;
    CHECK(day_valid(&d) && day_leash_claim(&d,LEASH_JELLY,NULL));
}

static void conflicts(FirstDay d)
{
    d.fishing_done = 1;
    d.lots[FIELDS_LOT] = (Cell){16,5};
    d.lots[TICKI_LOT] = (Cell){16,6};
    d.lots[SANDY_LOT] = (Cell){17,4};
    d.kitchen.xp = 800;
    d.lots[SCHOOL_LOT] = (Cell){20,1};
    d.lots[PUFF_LOT] = (Cell){24,1};
    CHECK(day_valid(&d));
    FirstDay b = d;
    CHECK(day_spar_start(&b));
    busy(b);
    b = d;
    CHECK(day_work_start(&b,SPONGEBOB) && day_work_enter(&b,SPONGEBOB));
    busy(b);
    b = d;
    CHECK(day_tiki_visit(&b));
    busy(b);
    b = d;
    CHECK(day_school_start(&b,DRIVING,0));
    busy(b);
    b = d;
    CHECK(day_fields_start(&b,PATRICK,true));
    busy(b);
    d.visits[SPONGEBOB] = -1;
    CHECK(!day_leash_start(&d,LEASH_JELLY));
    d.visits[SPONGEBOB] = 0;
    CHECK(day_leash_start(&d,LEASH_JELLY));
    CHECK(!day_spar_start(&d) && !day_work_start(&d,SPONGEBOB));
    CHECK(!day_tiki_visit(&d) && !day_school_start(&d,DRIVING,0));
    CHECK(!day_fish_start(&d,SPONGEBOB,false) && !day_fields_start(&d,PATRICK,true));
    CHECK(day_fish_start(&d,PATRICK,false) && day_valid(&d));
    d.saved_at = 1;
    day_elapsed(&d,INT64_MAX);
    CHECK(!d.leash.ticks && !d.leash.cooldown[1] && day_tiki_visit(&d) && day_valid(&d));
}

static void boundaries(FirstDay d)
{
    CHECK(!day_leash_start(NULL,LEASH_GARY) && !day_leash_claim(NULL,LEASH_GARY,NULL));
    CHECK(!day_leash_start(&d,INT_MIN) && !day_leash_start(&d,LEASH_COUNT));
    CHECK(!day_leash_claim(&d,LEASH_NONE,NULL));
    LeashJob bad[] = {
        {.kind=-1}, {.kind=LEASH_COUNT}, {.ticks=1},
        {.kind=LEASH_GARY,.ticks=-1}, {.kind=LEASH_JELLY,.ticks=LEASH_TICKS+1},
        {.done={-1}}, {.cooldown={0,1}}, {.done={1},.cooldown={-1}},
        {.done={1},.cooldown={ACTIVITY_COOLDOWN_TICKS+1}},
        {.kind=LEASH_GARY,.done={1},.cooldown={1}}
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        d.leash = bad[i];
        CHECK(!day_valid(&d));
    }
    d.leash = (LeashJob){.kind=LEASH_GARY,.done={INT_MAX}};
    CHECK(day_leash_claim(&d,LEASH_GARY,NULL) && d.leash.done[0] == INT_MAX);
}

int main(void)
{
    FirstDay d = progression();
    timers(d);
    conflicts(d);
    boundaries(d);
    return 0;
}
