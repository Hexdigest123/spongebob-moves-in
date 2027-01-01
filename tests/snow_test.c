/* HEX-790: Snow Wars with winter, the two overlapping quests and the permanent Fort. */
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "core/season.h"
#include "core/snow.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: step %d: %s\n",__FILE__,__LINE__,day.snow.step,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { MINUTE = SIM_HZ*60, START = 20261201, END = 20270107, AGAIN = 20271201 };
static FirstDay day, stages[SNOW_STEPS+1];
static Town town;
static const int quests[] = {0,3800,3802,3804,3806,3808,3810,3812,3814,3816,3818,
                             3822,3826,3828,3830,3832,3834,3836,3838};

static void rebuild(void)
{
    CHECK(day_valid(&day) && day_town(&day,&town));
}

static void reload(void)
{
    static uint8_t one[DAY_SAVE_BYTES], two[DAY_SAVE_BYTES];
    FirstDay back;
    size_t bytes = day_encode(&day,one);
    CHECK(bytes && day_decode(&back,one,bytes));
    CHECK(!memcmp(&day.snow,&back.snow,sizeof day.snow));
    CHECK(bytes == day_encode(&back,two) && !memcmp(one,two,bytes));
    day = back;
    rebuild();
}

static Object room(int kind)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (day_check(&day,&town,(Object){kind,x,y},-1) == PLACE_OK) return (Object){kind,x,y};
    CHECK(!"no room");
    return (Object){0};
}

static void settle(void)
{
    day_init(&day);
    day.kitchen.coins = 100000;
    day.kitchen.xp = 100000; // Keep level rewards separate.
    day.harvests = 63;
    day.lots[PINEAPPLE_LOT] = (Cell){11,22};
    day.lots[DAVE_LOT] = (Cell){20,21};
    day.wishes[DAVE].served = 1;
    day.lots[BAKERY_LOT] = (Cell){20,9};
    day.sectors = 0xffff;
    CHECK(day_clear(&day,(Cell){26,9},0));
    day.lots[PATRICK_LOT] = (Cell){15,1};
    day.lots[SQUIDWARD_LOT] = (Cell){10,1};
    day.lots[NET_LOT] = (Cell){10,5};
    day.fishing_seed = 10;
    day.lots[CHUM_LOT] = (Cell){13,5};
    rebuild();
    CHECK(day_build(&day,&town,room(TREEDOME)));
    day.kitchen.xp = 100000;
    CHECK(!snow_open(&day) && season_date(&day,START) == SEASON_STARTED);
    reload();
}

static void entry(void)
{
    settle();
    FirstDay initial = day;
    uint8_t a[DAY_SAVE_BYTES], b[DAY_SAVE_BYTES];
    size_t bytes = day_encode(&day,a);
    CHECK(bytes && snow_open(&day) && snow_dialogue(&day) == 3800);
    CHECK(!snow_task_start(&day,snow_goal(&day)->tasks[0]) && !snow_told(&day,3802));
    CHECK(!snow_fights_open(&day) && !snow_fight_start(&day,KRABS,SANDY));
    CHECK(!snow_fort_place(&day,&town,room(FORT_SQUIDWARD),0));
    CHECK(day_encode(&day,b) == bytes && !memcmp(a,b,bytes));
    day.kitchen.xp = 1874;
    CHECK(!snow_open(&day) && !snow_dialogue(&day));
    day.kitchen.xp++;
    CHECK(snow_open(&day));
    day.lots[CHUM_LOT] = (Cell){-1,-1};
    CHECK(!snow_open(&day) && !snow_goal(&day) && !snow_told(&day,3800));
    reload();
    CHECK(season_date(&day,END) == SEASON_ENDED && !day.snow.step && !snow_dialogue(&day));
    day = initial;
    CHECK(snow_told(&day,3800) && day_encode(&day,b) == bytes+8+26*4);
    CHECK(!memcmp(b+bytes-4,"SNOW",4));
    reload();
}

static void tell(int sequence)
{
    CHECK(snow_dialogue(&day) == sequence && snow_told(&day,sequence));
    CHECK(!snow_told(&day,sequence));
    reload();
}

static int task(int row)
{
    const SnowGoal *g = snow_goal(&day);
    CHECK(g && row < SNOW_ROWS && g->tasks[row]);
    return g->tasks[row];
}

static void start(int row)
{
    int id = task(row);
    const SnowTask *t = &snow_tasks[id];
    CHECK(snow_task_open(&day,id) && snow_task_start(&day,id));
    CHECK(!snow_task_start(&day,id) && !day_idle(&day,t->who) && day_working(&day,t->who));
    CHECK(day_job(&day,t->who).phase == WORK_GOING && !snow_claim(&day,t->who,NULL));
    CHECK(snow_task(&day,t->who) == t && !day_work_start(&day,t->who));
    int target = snow_target(&day,&town,t->who);
    CHECK(target >= 0 && town.objects[target].kind == t->target);
    reload();
}

static void claim(int who)
{
    const SnowTask *t = snow_task(&day,who);
    Payout paid;
    CHECK(t && day_job(&day,who).phase == WORK_READY && !day_working(&day,who));
    CHECK(!day_idle(&day,who) && !day_work_claim(&day,who,NULL));
    CHECK(snow_claim(&day,who,&paid) && !snow_claim(&day,who,NULL));
    CHECK(paid.coins == t->reward.coins && paid.xp == t->reward.xp && !paid.jelly);
    CHECK(!snow_task(&day,who) && day_job(&day,who).phase == WORK_IDLE);
    reload();
}

// Take the same town through the thaw, roll back and then open a year later.
static void interrupt(void)
{
    FirstDay before = day;
    int step = day.snow.step;
    CHECK(season_date(&day,END) == SEASON_ENDED && !snow_open(&day) && !snow_goal(&day));
    reload();
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (snow_job(&before,i).phase) CHECK(snow_job(&day,i).phase == WORK_READY);
    tell(3840);
    CHECK(!snow_dialogue(&day) && !snow_fight_start(&day,KRABS,SANDY));
    CHECK(season_date(&day,START) == SEASON_SAME && !snow_open(&day));
    CHECK(season_date(&day,AGAIN) == SEASON_STARTED && day.snow.step == step);
    CHECK(day.snow.done == before.snow.done);
    tell(quests[step]);
    CHECK(prize_count(&day,-1) == prize_count(&before,-1));
    CHECK(day.kitchen.coins == before.kitchen.coins && day.kitchen.xp == before.kitchen.xp);
    day = before;
    rebuild();
}

static void solo(int who, int kind, int minutes, int coins, int xp)
{
    start(0);
    const SnowTask *t = snow_task(&day,who);
    CHECK(t && t->target == kind && t->seconds == minutes*60);
    CHECK(t->reward.coins == coins && t->reward.xp == xp);
    interrupt();
    CHECK(!snow_run(&day,SNOW_TRAVEL) && day_away(&day,who) == t->indoors);
    CHECK(day_job(&day,who).phase == (t->indoors ? WORK_INSIDE : WORK_OUTSIDE));
    CHECK(!snow_run(&day,minutes*MINUTE-1) && day_job(&day,who).ticks == 1);
    reload();
    CHECK(!snow_run(&day,1) && day_job(&day,who).phase == WORK_GOING && !day_away(&day,who));
    reload();
    CHECK(snow_run(&day,SNOW_TRAVEL));
    claim(who);
}

static void tree(int kind)
{
    int slot = prize_count(&day,-1)-1;
    CHECK(slot >= 0 && prizes_stored(&day,kind) == 1);
    CHECK(prize_place(&day,&town,slot,room(kind),1));
    int step = day.snow.step;
    reload();
    CHECK(prize_store(&day,&town,slot) && prize_place(&day,&town,slot,room(kind),0));
    CHECK(step == day.snow.step && !snow_check_place(&day));
}

static void war(bool second)
{
    const int who[] = {SQUIDWARD,SPONGEBOB,PATRICK};
    const int targets[] = {PINEAPPLE,CHUM_BUCKET,ROCK_HOME,CHUM_BUCKET,PINEAPPLE,MOAI};
    if (second) {
        CHECK(snow_task(&day,PLANKTON) == &snow_tasks[task(6)] && !snow_task_open(&day,task(6)));
        CHECK(!day_lab_start(&day));
    } else {
        start(6);
        CHECK(snow_task(&day,PLANKTON)->target == PINEAPPLE);
    }
    for (int round = 0; round < 2; ++round) {
        for (int i = 0; i < 3; ++i) {
            int row = 2*i+round;
            start(row);
            CHECK(snow_task(&day,who[i])->target == targets[row]);
            CHECK(!snow_task_start(&day,task(2*i+1-round)));
        }
        CHECK(!day_fish_start(&day,SPONGEBOB,true));
        interrupt();
        CHECK(snow_run(&day,2*MINUTE+2*SNOW_TRAVEL));
        if (!second && !round) claim(PLANKTON);
        for (int i = 0; i < 3; ++i) claim(who[i]);
    }
    if (second) {
        CHECK(day.snow.step == 14 && day.snow.done == 63 && !snow_dialogue(&day));
        CHECK(snow_run(&day,24*MINUTE));
        claim(PLANKTON);
        CHECK(!day.snow.fort);
        tell(3829);
    }
}

// A direct jump to next December with a full prize list, a full wallet,
// one finished delivery and one in progress. Both stories must survive.
static void full_winter(void)
{
    FirstDay before = day;
    CHECK(day.snow.owed == 3 && prize_count(&day,-1) == PRIZE_LIMIT);
    start(0);
    CHECK(season_run(&day,MINUTE+2*SNOW_TRAVEL));
    start(1);
    CHECK(snow_job(&day,SPONGEBOB).phase == WORK_READY && snow_hand(&day,PATRICK)->ticks == MINUTE);
    while (season_goal(&day)->type != GOAL_PLACE) ++day.season.goal;
    season_told(&day);
    CHECK(season_place(&day,&town,room(BOTTLE_SHOOTER)));
    day.season.goal = 14; // Make a Santa Suit, one bottle short of the second gift.
    day.season.count = 119;
    season_told(&day);
    int suit = season_goal(&day)->tasks[0]-1;
    CHECK(season_task_start(&day,suit) && !outfit_owned(&day,OUTFIT_SQUIDWARD_SANTA));
    day.kitchen.coins = INT_MAX;
    reload();
    CHECK(season_date(&day,AGAIN) == SEASON_ENDED);
    CHECK(day.season.count == 120 && !day.season.placed && day.season.owed[SEASON_WINTER][SEASON_LOAD] == 1);
    CHECK(day.snow.step == 17 && day.snow.owed == 3 && day.snow.rent == before.snow.rent);
    CHECK(!snow_claim(&day,PATRICK,NULL));
    reload();
    CHECK(season_date(&day,AGAIN) == SEASON_STARTED);
    CHECK(!day.season.count && !day.season.claimed && !day.season.goal);
    CHECK(outfit_owned(&day,OUTFIT_SQUIDWARD_SANTA) && day.season.owed[SEASON_WINTER][SEASON_TASK_PAY+suit] == 1);
    CHECK(day.season.owed[SEASON_WINTER][0] == 1 && day.season.owed[SEASON_WINTER][1] == 1);
    CHECK(day.snow.owed == 3 && !memcmp(day.prizes,before.prizes,sizeof day.prizes));
    reload();
    day.kitchen.coins = before.kitchen.coins;
    CHECK(season_date(&day,START) == SEASON_SAME && day.season.opened == AGAIN);
    CHECK(day.kitchen.coins == before.kitchen.coins+6+70 && day.kitchen.xp == before.kitchen.xp+1+18);
    claim(PATRICK);
    claim(SPONGEBOB);
    CHECK(day.snow.step == 18 && day.snow.owed == 3);
    CHECK(season_date(&day,AGAIN) == SEASON_SAME && !day.season.count);
    CHECK(day.kitchen.coins == before.kitchen.coins+6+70+55 && day.kitchen.xp == before.kitchen.xp+1+18+37);

    // Simulate four slots becoming available. Storing a prize cannot do this.
    for (int i = PRIZE_LIMIT-4; i < PRIZE_LIMIT; ++i) day.prizes[i] = (Prize){0};
    CHECK(season_date(&day,AGAIN+10000) == SEASON_ENDED);
    reload();
    CHECK(season_date(&day,AGAIN+10000) == SEASON_STARTED);
    reload();
    const int codes[] = {118,119,20112,20101};
    for (int i = 0; i < 4; ++i) CHECK(prize_code(day.prizes[PRIZE_LIMIT-4+i].kind) == codes[i]);
    CHECK(!day.snow.owed && day.snow.step == 18 && day.snow.fort == FORT_PLACED);
    for (int i = 0; i < SEASON_DUES; ++i) CHECK(!day.season.owed[SEASON_WINTER][i]);
    CHECK(day.kitchen.coins == before.kitchen.coins+131 && day.kitchen.xp == before.kitchen.xp+56);
    day = before;
    rebuild();
}

static void story(int free_slots)
{
    settle();
    for (int i = free_slots; i < PRIZE_LIMIT; ++i) CHECK(prize_win(&day,HOLIDAY_TREE));
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    for (int i = 1; i <= SNOW_STEPS; ++i) {
        CHECK(snow_goal(&day)->quest == quests[i]);
        CHECK(!snow_task_open(&day,snow_goal(&day)->tasks[0]));
        tell(quests[i]);
        if ((i == 4 && !free_slots) || (i == 8 && free_slots < 2)) {
            CHECK(day.snow.step == i+1 && day.snow.owed == (i == 4 ? 1 : free_slots ? 2 : 3));
            CHECK(!prize_count(&day,i == 4 ? PINK_CORAL_TREE : SILVER_TREE));
            continue;
        }
        CHECK(day.snow.step == i && snow_fights_open(&day) == (i >= 4));
        stages[i] = day;
        interrupt();
        switch (i) {
        case 1: solo(SQUIDWARD,PINEAPPLE,2,50,11); break;
        case 2: solo(SPONGEBOB,ROCK_HOME,2,50,11); break;
        case 3: solo(PATRICK,PINEAPPLE,2,50,11); break;
        case 4: tree(PINK_CORAL_TREE); break;
        case 5: solo(PATRICK,MOAI,2,50,11); break;
        case 6: solo(SQUIDWARD,CHUM_BUCKET,2,50,11); break;
        case 7: solo(PLANKTON,PINEAPPLE,2,50,11); break;
        case 8: tree(SILVER_TREE); break;
        case 9: solo(SPONGEBOB,CHUM_BUCKET,2,50,11); break;
        case 10: war(false); break;
        case 11: solo(SPONGEBOB,KRUSTY_KRAB,6,0,60); break;
        case 12: solo(PATRICK,BAKERY,6,0,84); break;
        case 13:
            start(0);
            CHECK(snow_task(&day,PLANKTON)->seconds == 24*60);
            CHECK(!snow_task_start(&day,task(0)));
            break;
        case 14: war(true); break;
        case 15:
            CHECK(day.snow.fort == FORT_STORED && !snow_fort_place(&day,&town,room(BENCH),0));
            CHECK(!snow_fort_place(&day,&town,(Object){FORT_SQUIDWARD,11,22},0));
            CHECK(snow_fort_place(&day,&town,room(FORT_SQUIDWARD),0));
            CHECK(!snow_fort_place(&day,&town,room(FORT_SQUIDWARD),0));
            break;
        case 16: case 17:
            if (i == 17 && !free_slots) full_winter();
            start(0);
            start(1);
            interrupt();
            CHECK(snow_run(&day,(i == 16 ? 2 : 1)*MINUTE+2*SNOW_TRAVEL));
            claim(i == 16 ? SQUIDWARD : SPONGEBOB);
            claim(i == 16 ? PLANKTON : PATRICK);
            break;
        case 18: solo(SPONGEBOB,FORT_SQUIDWARD,2,50,11); break;
        }
        CHECK(day.snow.step == i+1);
        reload();
    }
    tell(3839);
    CHECK(day.kitchen.coins-coins == 1750 && day.kitchen.xp-xp == 889);
    CHECK(day.snow.owed == (!free_slots ? 3 : free_slots == 1 ? 2 : 0));
    CHECK(prize_count(&day,PINK_CORAL_TREE) == (free_slots >= 1));
    CHECK(prize_count(&day,SILVER_TREE) == (free_slots >= 2));
    CHECK(day.kitchen.coins == coins+18*25+23*50+120+2*15);
    CHECK(day.kitchen.xp == xp+18*25+23*11+60+84+30+2*6);
    CHECK(!snow_goal(&day) && !snow_dialogue(&day));
    CHECK(season_date(&day,END) == SEASON_ENDED && !snow_dialogue(&day));
    CHECK(season_date(&day,AGAIN) == SEASON_STARTED && !snow_goal(&day) && !snow_dialogue(&day));
    CHECK(snow_fight_start(&day,SANDY,KRABS));
    reload();
}

static void resume(int step)
{
    day = stages[step];
    rebuild();
}

static void concurrency(void)
{
    resume(2);
    int id = task(0);
    season_told(&day);
    int attic = season_goal(&day)->tasks[0]-1; // SpongeBob in the attic.
    CHECK(season_task_start(&day,attic) && !snow_task_start(&day,task(0)));
    reload();
    CHECK(season_run(&day,2*MINUTE) && season_task_claim(&day,SPONGEBOB,NULL));
    start(0);
    CHECK(!day_fish_start(&day,SPONGEBOB,false) && !day_leash_start(&day,LEASH_GARY));
    CHECK(!snow_run(&day,SNOW_TRAVEL+1));
    Object to = room(ROCK_HOME);
    int target = snow_target(&day,&town,SPONGEBOB);
    CHECK(day_move(&day,&town,target,(Cell){to.x,to.y}));
    CHECK(snow_hand(&day,SPONGEBOB)->travel == SNOW_TRAVEL && snow_hand(&day,SPONGEBOB)->ticks == 2*MINUTE-1);
    reload();
    CHECK(season_date(&day,END) == SEASON_ENDED);
    claim(SPONGEBOB);
    tell(3840);
    CHECK(day.snow.step == 3 && !snow_task_start(&day,id));
    CHECK(season_date(&day,AGAIN) == SEASON_STARTED);
    tell(3804);

    // The invention can finish while the invitation to the second fight is
    // still waiting. Even after the thaw, the invitation precedes Eureka.
    resume(13);
    start(0);
    CHECK(season_date(&day,END) == SEASON_ENDED);
    claim(PLANKTON);
    tell(3840);
    CHECK(season_date(&day,AGAIN) == SEASON_STARTED);
    tell(3830);
    tell(3829);
    CHECK(day.snow.done == (1 << 6) && !day.snow.fort);

    resume(14);
    CHECK(snow_run(&day,24*MINUTE+2*SNOW_TRAVEL));
    claim(PLANKTON);
    tell(3829);
    CHECK(day.snow.step == 14 && !day.snow.fort);
    for (int row = 0; row < 6; ++row) {
        start(row);
        CHECK(snow_run(&day,3*MINUTE));
        claim(snow_tasks[task(row)].who);
    }
    CHECK(snow_dialogue(&day) == 3832 && !day.snow.fort);

    resume(10);
    start(2);
    season_told(&day);
    CHECK(!season_task_start(&day,attic));
    FirstDay bad = day;
    bad.season.jobs[0] = (SeasonJob){attic+1,{WORK_INSIDE,MINUTE}};
    CHECK(!day_valid(&bad));
    start(0);
    start(4);
    start(6);
    CHECK(snow_fight_start(&day,KRABS,SANDY));
    reload();
    CHECK(season_date(&day,END) == SEASON_ENDED);
    reload();
    CHECK(snow_claim(&day,SANDY,NULL) && snow_claim(&day,KRABS,NULL));
    claim(SPONGEBOB);
    CHECK(season_date(&day,AGAIN) == SEASON_STARTED);
    tell(3818);
    CHECK(!snow_task_open(&day,task(2)) && snow_task_open(&day,task(3)));
    claim(PLANKTON);
    claim(SQUIDWARD);
    claim(PATRICK);
}

static void fight(int who, int other)
{
    CHECK(snow_fight_start(&day,who,other) && !snow_fight_start(&day,KRABS,SANDY));
    CHECK(snow_partner(&day,who) == other && snow_partner(&day,other) == who);
    CHECK(day_working(&day,who) && !day_idle(&day,other));
    CHECK(!snow_claim(&day,who,NULL) && !snow_run(&day,SNOW_FIGHT_TICKS-1));
    reload();
    CHECK(snow_run(&day,1) && snow_partner(&day,who) == -1);
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    CHECK(snow_claim(&day,who,NULL) && !snow_claim(&day,who,NULL));
    reload();
    CHECK(!snow_fight_start(&day,SANDY,KRABS) && snow_claim(&day,other,NULL));
    CHECK(day.kitchen.coins == coins+130 && day.kitchen.xp == xp+28);
    snow_run(&day,ACTIVITY_COOLDOWN_TICKS-1);
    CHECK(!snow_fight_start(&day,who,other));
    snow_run(&day,1);
}

// The saved mask uses the original resident IDs, including bit zero.
// A 33rd resident must never inherit Mr. Krabs's partner or payout.
static void fighter_ids(void)
{
    const int others[] = {INT_MIN,-1,DAVE,JUDY,HARRY,RESIDENT_COUNT-1,RESIDENT_COUNT,31,32,INT_MAX};
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        bool eligible = i == KRABS || i == SPONGEBOB || i == PATRICK ||
                        i == SQUIDWARD || i == SANDY || i == PLANKTON;
        CHECK(snow_fighter(&day,i) == eligible);
    }
    for (size_t j = 0; j < sizeof others/sizeof *others; ++j) {
        int who = others[j];
        CHECK(!snow_fighter(&day,who) && !snow_fight_start(&day,who,KRABS));
        CHECK(!snow_fight_start(&day,KRABS,who));
    }
    CHECK(snow_fight_start(&day,KRABS,PLANKTON));
    CHECK(day.snow.fighters == 0x101 && snow_valid(&day));
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    for (int ready = 0; ready <= 1; ++ready) {
        if (ready) CHECK(snow_run(&day,SNOW_FIGHT_TICKS));
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            bool playing = i == KRABS || i == PLANKTON;
            CHECK(snow_job(&day,i).phase == (!playing ? WORK_IDLE : ready ? WORK_READY : WORK_OUTSIDE));
            CHECK(snow_partner(&day,i) == (!playing || ready ? -1 : i == KRABS ? PLANKTON : KRABS));
            if (!playing) CHECK(!snow_claim(&day,i,NULL));
        }
        for (size_t j = 0; j < sizeof others/sizeof *others; ++j) {
            int who = others[j];
            CHECK(snow_job(&day,who).phase == WORK_IDLE && snow_partner(&day,who) == -1);
            CHECK(!snow_claim(&day,who,NULL));
        }
        CHECK(day.snow.fighters == 0x101 && day.kitchen.coins == coins && day.kitchen.xp == xp);
    }
    day.snow.fighters = 1 << DAVE;
    CHECK(!snow_valid(&day) && !snow_claim(&day,DAVE,NULL));
    day.snow.fighters = INT_MIN;
    CHECK(!snow_valid(&day) && !snow_claim(&day,31,NULL));
    day.snow.fighters = 0x101;
    CHECK(snow_claim(&day,KRABS,NULL) && day.snow.fighters == 0x100);
    CHECK(snow_claim(&day,PLANKTON,NULL) && !day.snow.fighters);
}

static void fights(void)
{
    resume(4);
    fighter_ids();
    resume(4);
    CHECK(!snow_fight_start(&day,SANDY,SANDY) && !snow_fight_start(&day,DAVE,KRABS));
    CHECK(!snow_fight_start(&day,INT_MIN,INT_MAX));
    const int roster[] = {SPONGEBOB,PATRICK,KRABS,SQUIDWARD,SANDY,PLANKTON};
    for (int i = 0; i < 6; ++i)
        for (int j = i+1; j < 6; ++j) fight(roster[i],roster[j]);
}

static void beside_winter(void)
{
    resume(16);
    CHECK(day_build(&day,&town,room(LANTERN)));
    CHECK(day_set_light(&day,&town,town.count-1,4));
    while (season_goal(&day) && season_goal(&day)->type != GOAL_PLACE) ++day.season.goal;
    season_told(&day);
    CHECK(season_place(&day,&town,room(BOTTLE_SHOOTER)));
    reload();
    int fort = snow_fort_index(&day,&town);
    CHECK(fort == season_index(&day,&town)+1 && prize_index(&day,&town,0) == fort+1);
    start(0);
    start(1);
    CHECK(!snow_run(&day,SNOW_TRAVEL+2*MINUTE));
    CHECK(snow_fort_store(&day,&town));
    reload();
    CHECK(prize_index(&day,&town,0) == fort && town.light_mode[town.count-1] == 4);
    CHECK(snow_run(&day,SNOW_TRAVEL));
    claim(SQUIDWARD);
    claim(PLANKTON);
    CHECK(snow_fort_place(&day,&town,room(FORT_SQUIDWARD),0));
    CHECK(season_date(&day,END) == SEASON_ENDED);
    reload();
    CHECK(season_index(&day,&town) == -1 && snow_fort_index(&day,&town) == fort-1);
    CHECK(prize_index(&day,&town,0) == fort && town.light_mode[town.count-1] == 4);
}

static uint32_t get32(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}

// A resting outfit job may coexist with a holiday job and both snow throwers.
static void combined_parts(bool wardrobe)
{
    resume(10);
    Object cinema = room(CINEMA);
    day.lots[CINEMA_LOT] = (Cell){cinema.x,cinema.y};
    CHECK(day_welcome_gene(&day) && day_critic_start(&day));
    CHECK(outfit_earn(&day,OUTFIT_TREE));
    CHECK(outfit_wear(&day,PATRICK,OUTFIT_TREE));
    while (prize_count(&day,-1) < PRIZE_LIMIT) CHECK(prize_win(&day,HOLIDAY_TREE));
    if (wardrobe) {
        day.wishes[KRABS].served = day.wishes[SPONGEBOB].served = 1;
        day.croutons_made = 1;
        day.learned[0] = recipes[CROUTONS].did;
        day.learned[1] = recipes[SEA_SIR_SALAD].did;
        day.wishes[SPONGEBOB].food = SALAD;
        day.kitchen.stock[SALAD] = day_story_servings(&day,SALAD);
        CHECK(outfit_earn(&day,OUTFIT_ABRASIVE) && outfit_wear(&day,SPONGEBOB,OUTFIT_ABRASIVE));
        CHECK(day_special_wish(&day,SPONGEBOB) && outfit_job_defs[0].did == 12);
        CHECK(day_outfit_job_start(&day,0) && work_step(&day,outfit_job_defs[0].ticks));
        CHECK(day_outfit_job_claim(&day,0,NULL));
    }
    CHECK(day_tuxedo_start(&day) && day_work_enter(&day,SQUIDWARD));
    season_told(&day);
    CHECK(season_task_start(&day,season_goal(&day)->tasks[0]-1));
    start(4);
    start(6);
    int attic = day_job(&day,SPONGEBOB).ticks;
    day_advance(&day,1,true);
    static uint8_t bytes[DAY_SAVE_BYTES];
    size_t size = day_encode(&day,bytes);
    CHECK(size && !memcmp(bytes,"BBF1",4));
    static const char *const tags[] = {"OUTF","OJOB","TUXE","CRIT","PRIZ","SEAS","SNOW"};
    size_t image = get32(bytes+4), pos = 12+image;
    CHECK(pos < size && get32(bytes+pos-4) == (wardrobe ? 7u : 6u));
    for (int i = 0; i < 7; ++i) {
        if (i == 1 && !wardrobe) continue;
        CHECK(pos+8 <= size && !memcmp(bytes+pos,tags[i],4));
        pos += 8+get32(bytes+pos+4);
    }
    CHECK(pos+4 == size && size-image <= (wardrobe ? 8248 : 8152));
    reload();
    CHECK(day_job(&day,GENE).phase == WORK_GOING && day.tuxedo.ticks == TUXEDO_TICKS-20);
    CHECK(day_job(&day,SPONGEBOB).ticks == attic-1 && outfit_worn(&day,PATRICK) == OUTFIT_TREE);
    CHECK(snow_hand(&day,PATRICK)->travel == SNOW_TRAVEL-1 && snow_hand(&day,PLANKTON)->travel == SNOW_TRAVEL-1);
    if (wardrobe) {
        FirstDay plain;
        CHECK(day_decode_image(&plain,bytes+8,image,0,false,NULL));
        CHECK(plain.wishes[SPONGEBOB].food == SALAD && !plain.usual_wish[SPONGEBOB]);
        CHECK(day.outfit_jobs[0].ticks == ACTIVITY_COOLDOWN_TICKS-20 && day_outfit_job(&day,SPONGEBOB) < 0);
        CHECK(day.wishes[SPONGEBOB].food == SEA_SIR_SALAD && day.usual_wish[SPONGEBOB] == SALAD+1);
        CHECK(day.kitchen.stock[SALAD] > 0 && !day_spare_servings(&day,SALAD));
        CHECK(!day_special_wish(&day,SPONGEBOB) && outfit_wear(&day,SPONGEBOB,-1));
        reload();
        CHECK(day.wishes[SPONGEBOB].food == SALAD && !day.usual_wish[SPONGEBOB]);
    }
}

static void clocks(void)
{
    resume(18);
    start(0);
    int index = snow_fort_index(&day,&town);
    CHECK(index == snow_target(&day,&town,SPONGEBOB));
    day_advance(&day,SNOW_TRAVEL+1,true);
    CHECK(day_job(&day,SPONGEBOB).ticks == 2*MINUTE-1);
    Object to = room(FORT_SQUIDWARD);
    CHECK(day_move(&day,&town,index,(Cell){to.x,to.y}));
    CHECK(day_job(&day,SPONGEBOB).phase == WORK_GOING);
    CHECK(snow_fort_store(&day,&town) && !snow_hand(&day,SPONGEBOB));
    CHECK(!snow_task_start(&day,task(0)) && !snow_fort_store(&day,&town));
    int left = day.snow.rent;
    CHECK(left == FORT_RENT_TICKS-20*(SNOW_TRAVEL+1));
    day_rent_step(&day,1);
    reload();
    CHECK(day.snow.rent == left && snow_fort_place(&day,&town,to,0));
    start(0);
    day.saved_fast = true;
    day.saved_at = 1000;
    day_elapsed(&day,1000+MINUTE);
    reload();
    CHECK(day_job(&day,SPONGEBOB).ticks == MINUTE+SNOW_TRAVEL);
    day_elapsed(&day,1000+2*MINUTE+2*SNOW_TRAVEL);
    CHECK(snow_fort_store(&day,&town) && !snow_fort_collect(&day,NULL));
    claim(SPONGEBOB);
    tell(3839);
    CHECK(season_date(&day,END) == SEASON_ENDED);
    CHECK(snow_fort_place(&day,&town,to,0));
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    day_rent_step(&day,day.snow.rent-1);
    CHECK(!snow_fort_collect(&day,NULL) && day_rent_step(&day,1));
    reload();
    CHECK(snow_fort_collect(&day,NULL) && !snow_fort_collect(&day,NULL));
    CHECK(day.kitchen.coins == coins+180 && day.kitchen.xp == xp+2 && day.snow.rent == FORT_RENT_TICKS);
}

static void check_slots(void)
{
    const char *paths[SAVE_COUNT] = {"snow-test.town1","snow-test.town2","snow-test.town3"};
    for (int n = 0; n < SAVE_COUNT; ++n) {
        remove(paths[n]);
        resume(16);
        City *city = city_import(&day,11+n);
        CHECK(city && city_attach(city,&day));
        CityQuote quote;
        CHECK(city_quote(city,(Cell){4,1},&quote) && city_purchase(city,quote));
        Cell to = {36+n*2,12};
        for (int i = 0; i < 4; ++i) {
            Cell c = {to.x+i%2,to.y+i/2};
            if (city_obstacle(city,c)) {
                CHECK(city_clear(city,c,0));
                day.outer_cleared = true;
            }
        }
        CHECK(city_ground(city,to) == GROUND_PLANKS);
        int index = snow_fort_index(&day,&town);
        CHECK(city_check_story(city,&town,(Object){FORT_SQUIDWARD,to.x,to.y},index,0) == PLACE_OK);
        CHECK(day_move(&day,&town,index,to) && city_sync_story(city,&town));
        CHECK(city_at(city,to) == 1049 && !city_step_cost(city,to));
        if (n == 1) CHECK(snow_fort_store(&day,&town) && city_sync_story(city,&town) && !city_at(city,to));
        if (n == 2) CHECK(snow_task_start(&day,task(1)));
        CHECK(city_slot_save(city,paths[n]));
        city_free(city);
    }
    for (int n = 0; n < SAVE_COUNT; ++n) {
        City *city = NULL;
        CHECK(city_slot_load(&city,paths[n],99) && city_attach(city,&day));
        rebuild();
        CHECK(city_validate_layout(city,&town));
        CHECK(day.snow.fort == (n == 1 ? FORT_STORED : FORT_PLACED));
        CHECK(day.snow.x == (n == 1 ? 0 : 36+n*2));
        CHECK((snow_task(&day,PLANKTON) != NULL) == (n == 2));
        if (n == 1) {
            day.snow = stages[13].snow;
            CHECK(day_valid(&day) && !city_slot_save(city,paths[n]));
        }
        city_free(city);
        CHECK(!remove(paths[n]));
    }
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static void sign(uint8_t *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t j = 0; j < size-4; ++j) hash = (hash ^ data[j])*16777619u;
    put32(data+size-4,hash);
}

// Changing a legal cooldown to a second job must fail even with a fresh checksum.
static void conflicting_job(int row)
{
    static uint8_t bytes[DAY_SAVE_BYTES];
    size_t size = day_encode(&day,bytes);
    CHECK(size && !memcmp(bytes,"BBF1",4));
    size_t job = 12+get32(bytes+4)+16;
    CHECK(job+20 < size && !memcmp(bytes+job,"OJOB",4));
    CHECK(get32(bytes+job+8) == (unsigned)outfit_job_defs[row].did);
    for (int ready = 0; ready <= 1; ++ready) {
        IndoorJob duplicate = ready ? (IndoorJob){WORK_READY,0} : (IndoorJob){WORK_OUTSIDE,1};
        FirstDay bad = day, keep = {.name="keep"};
        bad.outfit_jobs[row] = duplicate;
        CHECK(!snow_valid(&bad) && !day_valid(&bad));
        put32(bytes+job+12,duplicate.phase);
        put32(bytes+job+16,duplicate.ticks);
        sign(bytes,size);
        CHECK(day_intact(bytes,size) && !day_decode(&keep,bytes,size) && !strcmp(keep.name,"keep"));
    }
}

static void competing_jobs(int row, bool duel)
{
    resume(10);
    const OutfitJobDef *job = &outfit_job_defs[row];
    int who = outfit_defs[job->outfit].who, id = task(who == SQUIDWARD ? 0 : 2);
    CHECK(outfit_earn(&day,job->outfit) && outfit_wear(&day,who,job->outfit));
    CHECK(day_outfit_job_start(&day,row));
    for (int ready = 0; ready <= 1; ++ready) {
        if (ready) CHECK(work_step(&day,job->ticks));
        reload();
        CHECK(day_job(&day,who).phase == (ready ? WORK_READY : WORK_OUTSIDE));
        CHECK(!day_idle(&day,who) && !snow_task_start(&day,id));
        CHECK(!snow_fight_start(&day,who,SANDY) && !snow_fight_start(&day,SANDY,who));
        CHECK(!snow_claim(&day,who,NULL));
    }
    CHECK(day_outfit_job_claim(&day,row,NULL) && day_idle(&day,who));
    CHECK(duel ? snow_fight_start(&day,who,SANDY) : snow_task_start(&day,id));
    for (int ready = 0; ready <= 1; ++ready) {
        if (ready) CHECK(snow_run(&day,duel ? SNOW_FIGHT_TICKS : 2*MINUTE+2*SNOW_TRAVEL));
        reload();
        conflicting_job(row);
        // Also try starting the outfit job without a cooldown hiding the conflict.
        FirstDay trial = day;
        CHECK(work_step(&trial,ACTIVITY_COOLDOWN_TICKS) && !trial.outfit_jobs[row].ticks);
        CHECK(day_outfit_job_open(&trial,row) && !day_outfit_job_start(&trial,row));
        CHECK(!day_outfit_job_claim(&trial,row,NULL));
    }
    CHECK(work_step(&day,ACTIVITY_COOLDOWN_TICKS));
    CHECK(snow_claim(&day,who,NULL) && !snow_claim(&day,who,NULL));
    CHECK(day_outfit_job_start(&day,row)); // His partner can still have a pickup.
    if (duel) CHECK(snow_claim(&day,SANDY,NULL) && day.snow.fight_pause);
    reload();
}

// Midnight finishes the duel. Swagger keeps its production clock across the cutoff.
static void winter_close(bool fast)
{
    resume(10);
    int row = 4;
    CHECK(outfit_job_defs[row].did == 225 && outfit_earn(&day,OUTFIT_TUXEDO));
    CHECK(outfit_wear(&day,SQUIDWARD,OUTFIT_TUXEDO) && day_outfit_job_start(&day,row));
    CHECK(snow_fight_start(&day,SPONGEBOB,SANDY));
    CHECK(outfit_earn(&day,OUTFIT_SQUIDWARD_SANTA) && outfit_wear(&day,SQUIDWARD,OUTFIT_SQUIDWARD_SANTA));
    CHECK(outfit_earn(&day,OUTFIT_SANTA) && outfit_wear(&day,SPONGEBOB,OUTFIT_SANTA));
    struct tm end = {.tm_year=127,.tm_mon=0,.tm_mday=7,.tm_isdst=-1};
    int64_t midnight = (int64_t)mktime(&end)*SIM_HZ;
    CHECK(midnight > SIM_HZ);
    day.saved_at = midnight-SIM_HZ;
    day.saved_fast = fast;
    reload();
    day_elapsed(&day,midnight-1);
    CHECK(day.snow.fight_ticks == SNOW_FIGHT_TICKS-SIM_HZ+1);
    day_elapsed(&day,midnight+2);
    CHECK(day.season.closed && !day.snow.fight_ticks);
    int left = outfit_job_defs[row].ticks-production_ticks(SIM_HZ+2,fast);
    CHECK(day_job(&day,SQUIDWARD).ticks == left && snow_job(&day,SPONGEBOB).phase == WORK_READY);
    reload();
    day_elapsed(&day,midnight+2);
    CHECK(day_job(&day,SQUIDWARD).ticks == left && season_date(&day,END) == SEASON_ENDED);
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    CHECK(snow_claim(&day,SANDY,NULL));
    reload();
    day_elapsed(&day,midnight+INT64_C(150)*86400*SIM_HZ);
    CHECK(season_date(&day,20270606) == SEASON_SAME && !season_running(&day));
    CHECK(day_job(&day,SQUIDWARD).phase == WORK_READY && !day_idle(&day,SPONGEBOB));
    day.kitchen.coins = INT_MAX;
    CHECK(!day_outfit_job_claim(&day,row,NULL) && !snow_claim(&day,SPONGEBOB,NULL));
    reload();
    day.kitchen.coins = coins+65;
    CHECK(day_outfit_job_claim(&day,row,NULL) && snow_claim(&day,SPONGEBOB,NULL));
    CHECK(season_date(&day,AGAIN) == SEASON_STARTED);
    reload();
    CHECK(!day_outfit_job_claim(&day,row,NULL) && !snow_claim(&day,SPONGEBOB,NULL) && !snow_claim(&day,SANDY,NULL));
    CHECK(day.kitchen.coins == coins+195 && day.kitchen.xp == xp+42);
    CHECK(outfit_worn(&day,SQUIDWARD) == OUTFIT_SQUIDWARD_SANTA && outfit_worn(&day,SPONGEBOB) == OUTFIT_SANTA);
}

static void damaged(void)
{
    resume(14);
    start(0);
    static uint8_t good[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES];
    size_t size = day_encode(&day,good);
    CHECK(size > 116 && !memcmp(good+size-116,"SNOW",4));
    FirstDay keep = {.name="keep"};
    for (size_t i = size-116; i < size; ++i) {
        memcpy(bad,good,size);
        bad[i] ^= 0x80;
        CHECK(!day_decode(&keep,bad,size) && !strcmp(keep.name,"keep"));
    }
    for (int i = -1; i < 26; ++i) {
        memcpy(bad,good,size);
        put32(bad+size-108+4*i,UINT32_MAX);
        sign(bad,size);
        CHECK(!day_decode(&keep,bad,size) && !strcmp(keep.name,"keep"));
    }
    CHECK(!day_decode(&keep,good,size-1));
    day.snow.hands[3] = (SnowHand){0};
    CHECK(!day_valid(&day));
    resume(16);
    day.snow.x = INT_MAX;
    CHECK(!day_valid(&day));
}

static void full(void)
{
    resume(3);
    while (prize_count(&day,-1) < PRIZE_LIMIT) CHECK(prize_win(&day,HOLIDAY_TREE));
    start(0);
    CHECK(snow_run(&day,INT_MAX));
    int coins = day.kitchen.coins;
    day.kitchen.coins = INT_MAX-50;
    CHECK(!snow_claim(&day,PATRICK,NULL) && day.snow.step == 3 && day.kitchen.coins == INT_MAX-50);
    day.kitchen.coins = coins;
    claim(PATRICK);
    tell(3806);
    CHECK(day.snow.step == 5 && day.snow.owed == 1 && !prize_count(&day,PINK_CORAL_TREE));
}

int main(void)
{
    entry();
    story(0);
    story(1);
    story(2);
    story(PRIZE_LIMIT); // Keep the ordinary snapshots for the checks below.
    concurrency();
    fights();
    beside_winter();
    combined_parts(false);
    combined_parts(true);
    for (int duel = 0; duel <= 1; ++duel) {
        competing_jobs(0,duel); // Frown Around Town
        competing_jobs(4,duel); // Swagger
    }
    winter_close(false);
    winter_close(true);
    clocks();
    check_slots();
    damaged();
    full();
    puts("Snow Wars: 18 steps, two winters, both battles, fights, gifts, Fort and three City slots.");
    return 0;
}
