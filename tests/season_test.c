/* HEX-285, HEX-305: events with a window in the calendar, and the winter one from start to end. */
#include "core/branches.h"
#include "core/city.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "core/season.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { MINUTE = 60*SIM_HZ, HOUR = 60*MINUTE, OPENING = 20261201, REWARDS = 14 };
// The goals as they come, see season_table.c.
enum { G_ATTIC, G_OUTFIT, G_CHEER, G_TREATS, G_AGAIN, G_BASEMENT, G_IDEA, G_PLACE, G_LAUNCH, G_FIRST,
       G_HIDE, G_WOOD, G_CRAFT, G_FETCH, G_SUIT, G_SQUID, G_ALL, G_END };

static const SeasonDef *const winter = &season_defs[SEASON_WINTER];
static FirstDay day;
static Town town;
static City *city; // Only in the towns with outer land
static const char *slot;

/* ---- towns ---------------------------------------------------------------- */

static void settle(bool patrick, bool squidward)
{
    day_init(&day);
    day.kitchen.coins = 5000;
    day.kitchen.xp = 900;
    day.harvests = 63;
    day.lots[PINEAPPLE_LOT] = (Cell){11,21};
    day.lots[DAVE_LOT] = (Cell){16,13};
    day.wishes[DAVE].served = 1;
    day.lots[BAKERY_LOT] = (Cell){20,9};
    day.sectors |= 1<<1;
    CHECK(day_clear(&day,(Cell){10,2},0));
    if (patrick) day.lots[PATRICK_LOT] = (Cell){15,21};
    if (squidward) day.lots[SQUIDWARD_LOT] = (Cell){13,5};
    CHECK(day_valid(&day) && day_town(&day,&town));
}

// Any free place for one more building
static Cell room(int kind)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (day_check_facing(&day,&town,(Object){kind,x,y},-1,0) == PLACE_OK) return (Cell){x,y};
    CHECK(!"no room");
    return (Cell){0};
}

static void same_town(const FirstDay *a, const FirstDay *b)
{
    static uint8_t one[DAY_SAVE_BYTES], two[DAY_SAVE_BYTES];
    size_t size = day_encode(a,one);
    CHECK(size && size == day_encode(b,two) && !memcmp(one,two,size));
}

// Every state on the way has to survive a save, and look the same afterwards.
static void reload(void)
{
    static uint8_t data[DAY_SAVE_BYTES];
    FirstDay back;
    if (city) {
        back = day;
        CHECK(city_sync_story(city,&town) && city_slot_save(city,slot));
        CHECK(city_slot_load(&city,slot,99) && city_attach(city,&day) && day_town(&day,&town));
        CHECK(!memcmp(&back.season,&day.season,sizeof day.season) && back.outfits == day.outfits);
        CHECK(!memcmp(back.prizes,day.prizes,sizeof day.prizes) && city_validate_layout(city,&town));
        return;
    }
    size_t size = day_encode(&day,data);
    CHECK(size && day_decode(&back,data,size));
    CHECK(!memcmp(&back.season,&day.season,sizeof day.season) && back.outfits == day.outfits);
    CHECK(!memcmp(back.prizes,day.prizes,sizeof day.prizes));
    same_town(&day,&back);
    day = back;
    Town rebuilt;
    CHECK(day_town(&day,&rebuilt) && rebuilt.count == town.count);
    town = rebuilt;
}

/* ---- playing -------------------------------------------------------------- */

static int task_named(int who, bool story)
{
    for (int i = 0; i < winter->task_count; ++i)
        if (winter->tasks[i].who == who && !winter->tasks[i].opens == story && season_task_open(&day,i)) return i;
    return -1;
}

static SeasonPay work(int who)
{
    int task = task_named(who,true), count = day.season.count;
    day.visits[who] = 0; // Nobody walks here, so a trip home for the rent ends at once.
    CHECK(task >= 0 && !season_task(&day,who) && season_task_start(&day,task) && !season_task_start(&day,task));
    const SeasonTask *t = season_task(&day,who);
    CHECK(t == &winter->tasks[task] && day_working(&day,who) && !day_idle(&day,who) && !season_task_claim(&day,who,NULL));
    CHECK(day_away(&day,who) == t->indoors && day_job(&day,who).phase == (t->indoors ? WORK_INSIDE : WORK_OUTSIDE));
    CHECK(!season_run(&day,t->seconds*SIM_HZ-1) && day_job(&day,who).ticks == 1);
    reload();
    CHECK(season_run(&day,1) && day_job(&day,who).phase == WORK_READY && !day_working(&day,who) && !day_away(&day,who));
    CHECK(!day_idle(&day,who)); // The pickup comes first.
    reload();
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    SeasonPay paid;
    CHECK(season_task_claim(&day,who,&paid) && !season_task_claim(&day,who,NULL));
    CHECK(day.kitchen.coins >= coins+t->reward.coins && day.kitchen.xp >= xp+t->reward.xp);
    CHECK(paid.pay.coins == t->reward.coins && paid.pay.xp == t->reward.xp && paid.count == t->count);
    CHECK(day.season.count == count+t->count && !season_task(&day,who));
    return paid;
}

// Show the scene, check that nothing of the goal works before it, and that it is the expected one.
static void open_goal(int number)
{
    CHECK(day.season.goal == number && season_untold(&day));
    CHECK(task_named(SPONGEBOB,true) < 0 && task_named(PATRICK,true) < 0 && task_named(SQUIDWARD,true) < 0);
    season_told(&day);
    CHECK(!season_untold(&day) && season_goal(&day) == &winter->goals[number]);
}

static void bake(int food, int batches)
{
    for (int i = 0; i < batches; ++i) {
        int slot = job_slot(recipes[food].station,0);
        day.kitchen.coins += 100;
        day.kitchen.stock[food] = 0;
        CHECK(day_start(&day,slot,food));
        day_advance(&day,recipes[food].seconds*SIM_HZ,false);
        CHECK(day_collect(&day,slot));
    }
}

static void play_to(int goal);

static void step_goal(void)
{
    int number = day.season.goal, total;
    open_goal(number);
    switch (number) {
    case G_ATTIC:
        CHECK(!outfit_owned(&day,OUTFIT_SANTA) && !season_can_place(&day));
        work(SPONGEBOB);
        CHECK(outfit_owned(&day,OUTFIT_SANTA) && outfit_worn(&day,SPONGEBOB) == -1);
        break;
    case G_OUTFIT:
        work(PATRICK);
        CHECK(outfit_owned(&day,OUTFIT_TREE) && !outfit_owned(&day,OUTFIT_SQUIDWARD_SANTA));
        break;
    case G_CHEER: case G_AGAIN:
        work(PATRICK);
        CHECK(day.season.goal == number && season_progress(&day,&total) == 1 && total == 2);
        CHECK(task_named(PATRICK,true) < 0); // Once each
        work(SPONGEBOB);
        break;
    case G_TREATS: {
        bake(BUN,1);
        CHECK(season_progress(&day,&total) == 0 && total == 10);
        bake(TOAST,9);
        CHECK(season_progress(&day,NULL) == 9);
        reload();
        Payout before = {day.kitchen.coins,day.kitchen.xp,0};
        bake(TOAST,1);
        CHECK(day.kitchen.coins == before.coins+100-10+250 && day.kitchen.xp == before.xp+7+25);
        break;
    }
    case G_BASEMENT: work(PATRICK); break;
    case G_IDEA: work(SPONGEBOB); break;
    case G_PLACE: {
        int objects = town.count;
        CHECK(season_can_place(&day) && season_index(&day,&town) == -1 && !season_launch(&day,NULL));
        CHECK(!season_place(&day,&town,(Object){BOTTLE_SHOOTER,11,21}) && !season_place(&day,&town,(Object){BENCH,12,13}));
        CHECK(season_place(&day,&town,(Object){BOTTLE_SHOOTER,12,13}) && town.count == objects+1);
        CHECK(season_index(&day,&town) >= 0 && !season_place(&day,&town,(Object){BOTTLE_SHOOTER,12,14}));
        break;
    }
    case G_LAUNCH: {
        SeasonPay paid;
        CHECK(day.season.loaded == 1 && !day.season.count && season_launch(&day,&paid));
        CHECK(paid.count == 1 && paid.pay.coins == 6 && paid.pay.xp == 1 && day.season.count == 1);
        CHECK(!season_launch(&day,NULL));
        break;
    }
    case G_FIRST: day.season.count = 60; season_run(&day,1); break;
    case G_HIDE: CHECK(work(SQUIDWARD).count == 9); break;
    case G_WOOD:
        season_wood(&day,24);
        CHECK(season_progress(&day,&total) == 24 && total == 25);
        season_wood(&day,5);
        break;
    case G_CRAFT: CHECK(work(SPONGEBOB).count == 12); break;
    case G_FETCH: CHECK(work(SPONGEBOB).count == 7); break;
    case G_SUIT:
        CHECK(work(SQUIDWARD).count == 7 && outfit_owned(&day,OUTFIT_SQUIDWARD_SANTA));
        break;
    case G_SQUID: CHECK(work(SQUIDWARD).count == 7); break;
    case G_ALL: day.season.count = 1080; season_run(&day,1); break;
    }
    CHECK(day.season.goal == number+1 && day.season.done == 0 && day_valid(&day));
    CHECK(season_untold(&day) == (season_missing(&day) < 0));
    reload();
}

static void play_to(int goal)
{
    while (day.season.goal < goal) step_goal();
}

static void start(int goal)
{
    settle(true,true);
    CHECK(season_date(&day,OPENING) == SEASON_STARTED);
    play_to(goal);
}

/* ---- the calendar --------------------------------------------------------- */

static void calendar(void)
{
    settle(true,true);
    FirstDay quiet = day;
    // The January tail of the 1969 event predates the save calendar.
    for (int date = 19700101; date <= 19700107; ++date) {
        CHECK(season_date(&day,date) == SEASON_SAME && !day.season.opened);
        reload();
        same_town(&day,&quiet);
    }
    static const int outside[] = {0,-1,20260107,20260715,20261130,20261301,20270107};
    for (size_t i = 0; i < sizeof outside/sizeof *outside; ++i)
        CHECK(season_date(&day,outside[i]) == SEASON_SAME && !memcmp(&day,&quiet,sizeof day));
    // Any day of the window starts it, also in the new year.
    static const int inside[][3] = {{20261201,20261201,37}, {20261231,20261201,7}, {20270101,20261201,6}, {20270106,20261201,1}};
    for (size_t i = 0; i < sizeof inside/sizeof *inside; ++i) {
        day = quiet;
        CHECK(!season_running(&day) && !season_def(&day) && !season_goal(&day) && !season_days_left(&day,inside[i][0]));
        CHECK(season_date(&day,inside[i][0]) == SEASON_STARTED && season_running(&day) && day_valid(&day));
        CHECK(day.season.opened == inside[i][1] && season_days_left(&day,inside[i][0]) == inside[i][2]);
        CHECK(season_date(&day,inside[i][0]) == SEASON_SAME);
        reload();
        CHECK(season_date(&day,20270106) == SEASON_SAME && season_running(&day));
        CHECK(season_date(&day,20270107) == SEASON_ENDED && !season_running(&day) && !season_goal(&day));
        CHECK(!season_days_left(&day,20270107) && day_valid(&day));
        CHECK(season_date(&day,20270107) == SEASON_SAME);
        reload();
    }
}

// Nobody gives away decorations before Patrick lives in town.
static void without_patrick(void)
{
    static uint8_t before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    settle(false,true);
    size_t size = day_encode(&day,before);
    CHECK(memcmp(before,"BBF",3));
    CHECK(season_date(&day,20261215) == SEASON_SAME && !day.season.id);
    season_treat(&day,TOAST);
    season_wood(&day,5);
    CHECK(!season_run(&day,HOUR) && day_encode(&day,after) == size && !memcmp(before,after,size));
    // He moves in on December 20, while the town is open.
    day.lots[PATRICK_LOT] = (Cell){15,21};
    day.construction[PATRICK_LOT] = 1;
    CHECK(season_date(&day,20261220) == SEASON_SAME);
    day.construction[PATRICK_LOT] = 0;
    CHECK(season_date(&day,20261220) == SEASON_STARTED && day_valid(&day));
}

/* ---- the story ------------------------------------------------------------ */

static void story(void)
{
    settle(true,true);
    CHECK(season_date(&day,OPENING) == SEASON_STARTED && season_goal(&day) == winter->goals && !day.season.count);
    // The bottles, their jobs and the shooter wait for the first launch.
    for (int who = 0; who < RESIDENT_COUNT; ++who) CHECK(task_named(who,false) < 0);
    play_to(G_FIRST);
    CHECK(task_named(SPONGEBOB,false) < 0);
    CHECK(day.season.placed && day.season.count == 1);
    season_told(&day);
    CHECK(task_named(SPONGEBOB,false) >= 0 && task_named(PATRICK,false) >= 0 && task_named(SQUIDWARD,false) >= 0);
    int open = 0;
    for (int i = 0; i < winter->task_count; ++i) open += season_task_open(&day,i);
    CHECK(open == 8); // Squidward doesn't spread any spirit yet.
    day.season.told = 0;
    play_to(G_ALL);
    season_told(&day);
    open = 0;
    for (int i = 0; i < winter->task_count; ++i) open += season_task_open(&day,i);
    CHECK(open == 9);
    day.season.told = 0;
    play_to(G_END);
    // The last scene follows the last goal. Then the jobs and the track go on.
    CHECK(!season_goal(&day) && season_untold(&day));
    season_told(&day);
    CHECK(!season_untold(&day) && season_running(&day) && task_named(SQUIDWARD,false) >= 0);
    CHECK(season_task_start(&day,task_named(SQUIDWARD,false)) && day_valid(&day));
}

// Without Squidward the story waits for him, and the bottles go on.
static void alone(void)
{
    settle(true,false);
    CHECK(season_date(&day,OPENING) == SEASON_STARTED);
    play_to(G_HIDE);
    CHECK(season_missing(&day) == SQUIDWARD && task_named(SQUIDWARD,true) < 0 && task_named(SQUIDWARD,false) < 0);
    season_told(&day); // His scene can't have been shown.
    CHECK(!season_untold(&day) && !day.season.told);
    CHECK(season_task_start(&day,task_named(SPONGEBOB,false)) && season_run(&day,HOUR) && season_task_claim(&day,SPONGEBOB,NULL));
    CHECK(season_launch(&day,NULL) && season_claim(&day,0));
    reload();
    day.lots[SQUIDWARD_LOT] = (Cell){13,5};
    CHECK(day_valid(&day) && day_town(&day,&town) && season_missing(&day) == -1);
    open_goal(G_HIDE);
    work(SQUIDWARD);
    CHECK(day.season.goal == G_WOOD);
}

// Someone with an event job does nothing else, and nobody starts one from another job.
static void one_thing_at_a_time(void)
{
    start(G_FIRST);
    season_told(&day);
    day.lots[NET_LOT] = room(NET_STORE);
    day.jelly = 50;
    day.fishing_seed = 7;
    CHECK(day_valid(&day) && day_town(&day,&town));
    CHECK(day_fish_start(&day,SPONGEBOB,false));
    CHECK(!season_task_start(&day,task_named(SPONGEBOB,false)));
    day.trips[0] = (FishingTrip){0};
    CHECK(day_work_start(&day,SPONGEBOB) && !season_task_start(&day,task_named(SPONGEBOB,false)));
    day_work_abandon(&day,SPONGEBOB);
    day.visits[SPONGEBOB] = -1; // On the way home to pay rent
    day.rent = 0;
    CHECK(!season_task_start(&day,task_named(SPONGEBOB,false)));
    day.visits[SPONGEBOB] = 0;
    int spirit = -1;
    for (int i = 0; i < winter->task_count; ++i)
        if (winter->tasks[i].who == SPONGEBOB && winter->tasks[i].opens && !winter->tasks[i].indoors) spirit = i;
    CHECK(season_task_start(&day,spirit) && day_valid(&day));
    CHECK(!day_fish_start(&day,SPONGEBOB,false) && !day_fish_start(&day,PATRICK,true) && !day_work_start(&day,SPONGEBOB));
    CHECK(!day_away(&day,SPONGEBOB)); // He is out and about, so he can still be fed.
    for (int i = 0; i < winter->task_count; ++i)
        if (winter->tasks[i].who == SPONGEBOB) CHECK(!season_task_start(&day,i));
    CHECK(day_fish_start(&day,PATRICK,false)); // The others go on with their day.
    // A pickup still blocks the next job, like every other one.
    CHECK(season_run(&day,HOUR) && !day_work_start(&day,SPONGEBOB) && season_task_claim(&day,SPONGEBOB,NULL));
    CHECK(day_work_start(&day,SPONGEBOB) && day_valid(&day));
}

/* ---- bottles -------------------------------------------------------------- */

static void shooter(void)
{
    start(G_FIRST);
    season_told(&day);
    CHECK(day.season.loaded == 0 && day.season.loading == 10*MINUTE);
    CHECK(!season_run(&day,10*MINUTE-1) && day.season.loaded == 0 && !season_launch(&day,NULL));
    CHECK(!season_run(&day,1) && day.season.loaded == 1 && day.season.loading == 10*MINUTE);
    // Launching early keeps what the next bottle already has.
    CHECK(!season_run(&day,4*MINUTE));
    int count = day.season.count;
    CHECK(season_launch(&day,NULL) && day.season.count == count+1 && day.season.loading == 6*MINUTE);
    CHECK(!season_run(&day,76*MINUTE-1) && day.season.loaded == 7);
    CHECK(season_run(&day,1) && day.season.loaded == 8 && !day.season.loading); // Full is news.
    reload();
    CHECK(!season_run(&day,INT_MAX) && day.season.loaded == 8);
    SeasonPay paid;
    CHECK(season_launch(&day,&paid) && paid.count == 8 && paid.pay.coins == 48 && paid.pay.xp == 8);
    CHECK(day.season.count == count+9 && day.season.loading == 10*MINUTE);
    // One long step or many short ones, it loads the same.
    FirstDay long_step = day;
    season_run(&long_step,25*MINUTE);
    for (int i = 0; i < 25*60; ++i) season_run(&day,SIM_HZ);
    CHECK(!memcmp(&day.season,&long_step.season,sizeof day.season) && day.season.loaded == 2);

    // It moves like everything else, but only where there's room.
    int index = season_index(&day,&town);
    CHECK(!day_move(&day,&town,index,(Cell){11,21}) && day_move(&day,&town,index,(Cell){10,14}));
    CHECK(day.season.x == 10 && day.season.y == 14 && season_index(&day,&town) == index);
    CHECK(!day_move_facing(&day,&town,index,(Cell){10,15},1));
    reload();

    // The counter stops at the supplied maximum.
    day.season.count = SEASON_TOP-1;
    CHECK(season_launch(&day,&paid) && day.season.count == SEASON_TOP && day_valid(&day));
}

// The event runs by the calendar, so the town's speed doesn't change it, open or closed.
static void real_time(void)
{
    start(G_FIRST);
    season_told(&day);
    CHECK(season_task_start(&day,task_named(PATRICK,false)));
    int left = day_job(&day,PATRICK).ticks;
    FirstDay slow = day, fast = day, shut = day;
    day_advance(&slow,20*MINUTE,false);
    day_advance(&fast,20*MINUTE,true);
    CHECK(day_job(&fast,PATRICK).ticks == left-20*MINUTE && !memcmp(&slow.season,&fast.season,sizeof slow.season));
    shut.saved_at = 1;
    shut.saved_fast = true;
    day_elapsed(&shut,1+20*MINUTE);
    CHECK(!memcmp(&shut.season,&slow.season,sizeof slow.season) && day_valid(&shut));
}

/* ---- the track ------------------------------------------------------------ */

static void track(void)
{
    start(G_HIDE);
    season_told(&day);
    CHECK(winter->reward_count == REWARDS && !season_can_claim(&day,-1) && !season_can_claim(&day,REWARDS));
    static const int counts[REWARDS] = {60,120,180,240,300,360,420,480,540,600,720,840,960,1080};
    for (int i = 0; i < REWARDS; ++i) {
        int kind = winter->rewards[i].kind;
        CHECK(winter->rewards[i].count == counts[i] && kind >= WINTER_PLANT_2 && kind <= NUTCRACKER_PLANKTON);
        for (int k = 0; k < i; ++k) CHECK(winter->rewards[k].kind != kind);
        day.season.count = counts[i]-1;
        CHECK(!season_can_claim(&day,i) && !season_claim(&day,i) && !prize_count(&day,kind));
        day.season.count = counts[i];
        CHECK(season_can_claim(&day,i) && season_claim(&day,i) && prize_count(&day,kind) == 1);
        CHECK(!season_can_claim(&day,i) && !season_claim(&day,i) && prize_count(&day,-1) == i+1 && season_claimed(&day,i));
        CHECK(day_valid(&day));
    }
    reload();
    CHECK(prize_count(&day,-1) == REWARDS);
    for (int i = 0; i < REWARDS; ++i) CHECK(!season_claim(&day,i));
}

/* ---- the end -------------------------------------------------------------- */

// Three jobs, some bottles in the shooter, rewards nobody claimed.
static void busy_evening(void)
{
    start(G_FIRST);
    season_told(&day);
    day.season.count = 178;
    season_run(&day,1);
    CHECK(season_claim(&day,0));
    const int who[] = {SPONGEBOB,PATRICK,SQUIDWARD};
    for (int i = 0; i < 3; ++i) CHECK(season_task_start(&day,task_named(who[i],false)));
}

static void midnight(void)
{
    busy_evening();
    day_advance(&day,15*MINUTE,false);
    CHECK(day.season.loaded == 1 && season_date(&day,20270106) == SEASON_SAME);
    int objects = town.count, coins = day.kitchen.coins;
    FirstDay open = day, shut = day;

    // The town is open at midnight.
    CHECK(season_date(&open,20270107) == SEASON_ENDED && day_town(&open,&town) && town.count == objects-1);
    CHECK(!season_running(&open) && !open.season.placed && open.season.count == 179 && open.kitchen.coins == coins+6);
    CHECK(!season_launch(&open,NULL) && !season_goal(&open) && season_index(&open,&town) == -1);
    for (int i = 0; i < winter->task_count; ++i) CHECK(!season_task_open(&open,i));
    // The second reward was reached and is there. The third comes with the last bottles.
    CHECK(prize_count(&open,WINTER_PLANT_2) == 1 && prize_count(&open,WINTER_PLANT_5) == 1 && prize_count(&open,-1) == 2);
    day = open;
    reload();
    const int who[] = {PATRICK,SQUIDWARD,SPONGEBOB};
    for (int i = 0; i < 3; ++i) {
        CHECK(day_job(&day,who[i]).phase == WORK_READY && season_task_claim(&day,who[i],NULL));
        CHECK(!season_task_claim(&day,who[i],NULL));
        reload();
    }
    CHECK(day.season.count == 179+15 && prize_count(&day,CANDY_ARCH) == 1 && prize_count(&day,-1) == 3);
    CHECK(season_untold(&day)); // The farewell
    season_told(&day);
    reload();
    CHECK(!season_untold(&day) && season_date(&day,20270201) == SEASON_SAME && prize_count(&day,-1) == 3);
    int claimed = day.season.count;

    // The other one was closed that evening and opens in July. The shooter had time to fill up.
    shut.saved_at = 1;
    day_elapsed(&shut,1+(int64_t)190*24*HOUR);
    CHECK(shut.season.loaded == 8 && season_date(&shut,20270715) == SEASON_ENDED && day_valid(&shut));
    CHECK(shut.season.count == 178+8 && prize_count(&shut,-1) == 3);
    for (int i = 0; i < 3; ++i) CHECK(season_task_claim(&shut,who[i],NULL));
    CHECK(shut.season.count == claimed+7 && prize_count(&shut,-1) == 3 && day_valid(&shut));
}

static void local_midnight(void)
{
    struct tm last = {.tm_year=127,.tm_mon=0,.tm_mday=6,.tm_hour=23,.tm_min=59,.tm_isdst=-1};
    int64_t stamp = (int64_t)mktime(&last)*SIM_HZ;
    CHECK(stamp > 0);
    for (int extra = -1; extra <= 1; ++extra) {
        start(G_FIRST);
        season_told(&day);
        day.season.count = 52;
        day.season.loading = MINUTE+extra;
        CHECK(season_task_start(&day,task_named(PATRICK,false)));
        day.saved_at = stamp;
        reload();
        FirstDay live = day, away = day;
        int64_t midnight = stamp+MINUTE;
        day_advance(&live,MINUTE-1,true);
        day_checkpoint(&live,midnight-1);
        CHECK(season_close(&live,20270107,midnight+2));
        day_elapsed(&day,midnight);
        day_elapsed(&away,midnight+119*MINUTE);
        CHECK(!memcmp(&day.season,&live.season,sizeof day.season));
        CHECK(!memcmp(&day.season,&away.season,sizeof day.season));
        CHECK(day.season.closed && day.season.loaded == (extra <= 0));
        CHECK(day_job(&day,PATRICK).phase == WORK_READY && !season_launch(&day,NULL));
        reload();
        CHECK(!season_run(&day,HOUR) && season_date(&day,20270106) == SEASON_ENDED);
        CHECK(day.season.count == 52+(extra <= 0) && !prize_count(&day,-1));
        CHECK(season_task_claim(&day,PATRICK,NULL) && !season_task_claim(&day,PATRICK,NULL));
    }
}

static void second_winter(void)
{
    start(G_END);
    for (int i = 0; i < REWARDS; ++i) CHECK(season_claim(&day,i));
    CHECK(season_date(&day,20270107) == SEASON_ENDED);
    FirstDay after = day;
    // A clock that is set back can't bring it back, and neither can the next days of the same window.
    static const int again[] = {20270106,20261224,20261201,20261130,20201225,19700101};
    for (size_t i = 0; i < sizeof again/sizeof *again; ++i)
        CHECK(season_date(&day,again[i]) == SEASON_SAME && !memcmp(&day,&after,sizeof day));
    CHECK(season_date(&day,20271130) == SEASON_SAME && season_date(&day,20271201) == SEASON_STARTED);
    CHECK(day.season.count == 0 && day.season.goal == 0 && !day.season.claimed && !day.season.placed && day_valid(&day));
    CHECK(prize_count(&day,-1) == REWARDS && outfit_owned(&day,OUTFIT_SANTA)); // What was won stays.
    CHECK(day_town(&day,&town));
    season_told(&day);
    int task = task_named(SPONGEBOB,true);
    CHECK(season_task_start(&day,task) && season_run(&day,HOUR) && season_task_claim(&day,SPONGEBOB,NULL));
    CHECK(day.season.goal == G_OUTFIT); // He owns the suit already.
    day.season.over = 0;
    CHECK(season_date(&day,20280107) == SEASON_ENDED && season_date(&day,20271224) == SEASON_SAME);
}

// Jobs nobody picked up are paid when the next event starts.
static void left_behind(void)
{
    busy_evening();
    CHECK(season_date(&day,20270107) == SEASON_ENDED);
    int coins = day.kitchen.coins, prizes = prize_count(&day,-1);
    CHECK(day.season.count == 178 && season_date(&day,20271224) == SEASON_STARTED && day_valid(&day));
    CHECK(day.kitchen.coins >= coins+150 && prize_count(&day,-1) == prizes+1 && !season_task(&day,SPONGEBOB));
}

static void late_outfits(void)
{
    const int goals[] = {G_ATTIC,G_OUTFIT,G_SUIT};
    for (int i = 0; i < 3; ++i) {
        start(goals[i]);
        open_goal(goals[i]);
        const SeasonGoal *goal = season_goal(&day);
        int task = goal->tasks[0]-1, who = winter->tasks[task].who;
        day.visits[who] = 0;
        CHECK(season_task_start(&day,task) && season_run(&day,HOUR));
        CHECK(!outfit_owned(&day,goal->outfit-1));
        CHECK(season_date(&day,20270107) == SEASON_ENDED && day_town(&day,&town));
        reload();
        FirstDay manual = day, full = day;
        CHECK(season_task_claim(&manual,who,NULL) && !season_task_claim(&manual,who,NULL));
        CHECK(season_date(&manual,20271201) == SEASON_STARTED);
        CHECK(season_date(&day,20271201) == SEASON_STARTED && outfit_owned(&day,goal->outfit-1));
        same_town(&manual,&day);
        day = full;
        int coins = day.kitchen.coins;
        day.kitchen.coins = INT_MAX;
        CHECK(!season_task_claim(&day,who,NULL) && season_date(&day,20271201) == SEASON_STARTED);
        CHECK(outfit_owned(&day,goal->outfit-1) && day.season.owed[SEASON_WINTER][SEASON_TASK_PAY+task] == 1);
        reload();
        day.kitchen.coins = coins;
        for (int j = 0; j < 2; ++j) CHECK(season_date(&day,20271201) == SEASON_SAME);
        same_town(&manual,&day);
    }
}

static void offline_rewind(void)
{
    start(G_FIRST);
    season_told(&day);
    CHECK(season_task_start(&day,task_named(PATRICK,false)));
    const int64_t noon = INT64_C(1798372800)*SIM_HZ;
    day.saved_at = noon;
    int left = day_job(&day,PATRICK).ticks;
    for (int i = 0; i < 8; ++i) {
        if (i%2) day_checkpoint(&day,noon-80*MINUTE); // Live clock reset.
        else day_elapsed(&day,noon-80*MINUTE);
        CHECK(day.saved_at == noon-80*MINUTE && day.season.credited_until == noon);
        reload();
        day_elapsed(&day,noon-30*MINUTE);
        reload();
        day_elapsed(&day,noon);
        CHECK(!day.season.credited_until && !season_launch(&day,NULL));
        CHECK(day_job(&day,PATRICK).ticks == left && day.season.count == 1);
        reload();
    }
    day_elapsed(&day,noon-80*MINUTE);
    CHECK(day_start(&day,job_slot(OVEN,0),TOAST));
    day_elapsed(&day,noon+10*MINUTE);
    CHECK(day_collect(&day,job_slot(OVEN,0))); // Ordinary production keeps its original clock.
    CHECK(day_job(&day,PATRICK).ticks == left-10*MINUTE && day.season.loaded == 1);
    CHECK(season_launch(&day,NULL) && day.season.count == 2);
    reload();
}

static void clock_set_back(void)
{
    start(G_HIDE);
    season_told(&day);
    CHECK(season_claim(&day,0));
    FirstDay before = day;
    static const int back[] = {20261130,20260715,20260103,20201224,19700101};
    for (size_t i = 0; i < sizeof back/sizeof *back; ++i) {
        CHECK(season_date(&day,back[i]) == SEASON_SAME && !memcmp(&day,&before,sizeof day));
        CHECK(season_days_left(&day,back[i]) == 37 && !season_claim(&day,0));
    }
    // Forward past the end, it's over for good.
    CHECK(season_date(&day,20270301) == SEASON_ENDED && season_date(&day,20261215) == SEASON_SAME);
    CHECK(!season_running(&day) && prize_count(&day,-1) == 1);
    // A wrong year uses up the winters before it. Each window still pays once at most.
    CHECK(season_date(&day,20301224) == SEASON_STARTED && season_date(&day,20310201) == SEASON_ENDED);
    CHECK(season_date(&day,20271224) == SEASON_SAME && season_date(&day,20311224) == SEASON_STARTED);
}

// Storage holds PRIZE_LIMIT prizes. What doesn't fit stays owed.
static void full_storage(void)
{
    start(G_FIRST);
    season_told(&day);
    day.season.count = 250;
    while (prize_count(&day,-1) < PRIZE_LIMIT-1) CHECK(prize_win(&day,HOLIDAY_TREE));
    CHECK(season_claim(&day,0) && !season_claim(&day,1) && !season_claimed(&day,1) && season_can_claim(&day,1));
    CHECK(season_date(&day,20270107) == SEASON_ENDED && day_valid(&day) && day_town(&day,&town));
    uint32_t *due = day.season.owed[SEASON_WINTER];
    CHECK(!due[0] && due[1] == 1 && due[2] == 1 && due[3] == 1 && prize_count(&day,-1) == PRIZE_LIMIT);
    reload();
    CHECK(season_date(&day,20271224) == SEASON_STARTED && due[1] && due[2] && due[3] && !day.season.claimed);
    reload();
    // Room for two
    day.prizes[PRIZE_LIMIT-1] = day.prizes[PRIZE_LIMIT-2] = (Prize){0};
    CHECK(season_date(&day,20271225) == SEASON_SAME && !due[1] && !due[2] && due[3] == 1);
    CHECK(day.prizes[PRIZE_LIMIT-2].kind == WINTER_PLANT_5 && day.prizes[PRIZE_LIMIT-1].kind == CANDY_ARCH);
    CHECK(day_valid(&day));

    // Earn another copy of the fourth gift with storage still full.
    open_goal(G_ATTIC);
    work(SPONGEBOB);
    play_to(G_FIRST);
    season_told(&day);
    day.season.count = 240;
    CHECK(season_date(&day,20280107) == SEASON_ENDED && day_town(&day,&town));
    CHECK(due[0] == 1 && due[1] == 1 && due[2] == 1 && due[3] == 2);
    reload();
    for (int i = 0; i < 5; ++i) {
        CHECK(day.prizes[i].kind == HOLIDAY_TREE);
        day.prizes[i] = day.prizes[PRIZE_LIMIT-1];
        day.prizes[PRIZE_LIMIT-1] = (Prize){0};
        CHECK(season_date(&day,20280108) == SEASON_SAME && prize_count(&day,-1) == PRIZE_LIMIT);
        int remaining = i < 3 ? 2 : 4-i;
        CHECK(due[3] == (uint32_t)remaining && prize_count(&day,GIFT_STACK_2) == 2-remaining);
        reload();
    }
    CHECK(season_date(&day,20280109) == SEASON_SAME && !due[3] && prize_count(&day,GIFT_STACK_2) == 2);
}

// A wallet without room keeps the pay where it is, and never blocks the end.
static void full_wallet(void)
{
    start(G_FIRST);
    season_told(&day);
    CHECK(season_task_start(&day,task_named(PATRICK,false)) && season_run(&day,HOUR));
    int count = day.season.count, coins = day.kitchen.coins;
    day.kitchen.coins = INT_MAX;
    CHECK(!season_task_claim(&day,PATRICK,NULL) && !season_launch(&day,NULL) && day.season.count == count);
    FirstDay end = day;
    CHECK(season_date(&end,20270107) == SEASON_ENDED && end.season.count == count+6 && end.kitchen.coins == INT_MAX);
    day.kitchen.coins = coins;
    CHECK(season_task_claim(&day,PATRICK,NULL) && season_launch(&day,NULL) && day.season.count == count+11);
    FirstDay paid = day;
    day = end;
    CHECK(day_town(&day,&town) && day.season.owed[SEASON_WINTER][SEASON_LOAD] == 6);
    reload();
    CHECK(season_date(&day,20271201) == SEASON_STARTED && !season_task(&day,PATRICK));
    reload();
    day.kitchen.coins = coins;
    for (int j = 0; j < 2; ++j) CHECK(season_date(&day,20271201) == SEASON_SAME);
    CHECK(day.kitchen.coins == paid.kitchen.coins && day.kitchen.xp == paid.kitchen.xp && !day.season.count);
    reload();
    // The treat goal pays coins, too. It waits for room, and the treats aren't lost.
    start(G_TREATS);
    season_told(&day);
    day.kitchen.coins = INT_MAX;
    for (int i = 0; i < 12; ++i) season_treat(&day,i%2 ? SPONGE_CAKE : BANANA_BREAD);
    CHECK(day.season.goal == G_TREATS && day.season.done == 10 && !season_run(&day,1) && day_valid(&day));
    end = day;
    day.kitchen.coins = 0;
    CHECK(season_run(&day,1) && day.season.goal == G_AGAIN && day.kitchen.coins >= 250);
    paid = day;
    day = end;
    CHECK(season_date(&day,20270107) == SEASON_ENDED && day.season.goal == G_AGAIN);
    reload();
    day.kitchen.coins = 0;
    CHECK(season_date(&day,20270108) == SEASON_SAME && season_date(&day,20271201) == SEASON_STARTED);
    CHECK(day.kitchen.coins == paid.kitchen.coins && day.kitchen.xp == paid.kitchen.xp);
}

// The original writer could end winter with ten treats and no payment or debt.
static void ended_treats(void)
{
    start(G_TREATS);
    season_told(&day);
    bake(TOAST,9);
    day.kitchen.coins = INT_MAX;
    day.kitchen.stock[TOAST] = 0;
    int oven = job_slot(OVEN,0);
    CHECK(day_start(&day,oven,TOAST));
    day_advance(&day,recipes[TOAST].seconds*SIM_HZ,false);
    CHECK(day_collect(&day,oven) && day.season.done == 10 && day.season.goal == G_TREATS);
    day.season.over = 1;
    day.season.told = 0;
    uint8_t old[DAY_SAVE_BYTES];
    size_t size = day_encode(&day,old);
    CHECK(size >= 112 && !memcmp(old+size-112,"SEAS",4));
    int xp = day.kitchen.xp;
    uint32_t *due = &day.season.owed[SEASON_WINTER][SEASON_GOAL_PAY+G_TREATS];
    // Room immediately, a debt carried into December, first open in December,
    // or the wallet stays full through another whole winter.
    for (int when = 0; when < 4; ++when) {
        CHECK(day_decode(&day,old,size) && day_town(&day,&town));
        CHECK(day.season.over && day.season.done == 10 && !*due && day.kitchen.coins == INT_MAX-10);
        reload();
        if (when == 1 || when == 3) {
            CHECK(season_date(&day,20270108) == SEASON_SAME);
            CHECK(day.season.goal == G_AGAIN && !day.season.done && *due == 1);
            reload();
        }
        if (when) {
            CHECK(season_date(&day,20271201) == SEASON_STARTED);
            reload();
            CHECK(*due == 1 && day.season.goal == G_ATTIC && !day.season.done);
        }
        if (when == 3) {
            CHECK(season_date(&day,20280107) == SEASON_ENDED);
            reload();
            CHECK(*due == 1);
        }
        CHECK(day.kitchen.coins == INT_MAX-10 && day.kitchen.xp == xp);
        for (int i = 0; i < 10; ++i) {
            Cell c = room(GAS_LAMP);
            CHECK(day_begin_build(&day,&town,(Object){GAS_LAMP,c.x,c.y},0));
        }
        CHECK(day.kitchen.coins == INT_MAX-260);
        reload();
        CHECK(day.kitchen.coins == INT_MAX-260 && day.kitchen.xp == xp);
        int date = when == 3 ? 20280108 : when ? 20271202 : 20270110;
        for (int i = 0; i < 3; ++i) {
            CHECK(season_date(&day,date) == SEASON_SAME);
            reload();
            CHECK(day.season.goal == (when ? G_ATTIC : G_AGAIN) && !day.season.done && !*due);
            CHECK(day.kitchen.coins == INT_MAX-10 && day.kitchen.xp == xp+25);
        }
    }
}

/* ---- saves ---------------------------------------------------------------- */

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

static void prize_codes(void)
{
    static uint8_t data[DAY_SAVE_BYTES];
    start(G_END);
    for (int i = 0; i < REWARDS; ++i) CHECK(season_claim(&day,i));
    size_t size = day_encode(&day,data);
    CHECK(size > 112+12+20*REWARDS);
    size_t list = size-112-12-20*REWARDS;
    CHECK(!memcmp(data+list,"PRIZ",4) && get32(data+list+8) == REWARDS);
    for (int i = 0; i < REWARDS; ++i)
        CHECK(get32(data+list+12+20*i) == 118u+i);
    reload();
    for (int i = 0; i < REWARDS; ++i) CHECK(day.prizes[i].kind == winter->rewards[i].kind);
    // Fresh awards: original winter track followed by the two Decorations.csv DIDs.
    CHECK(prize_win(&day,PINK_CORAL_TREE) && prize_win(&day,SILVER_TREE));
    size = day_encode(&day,data);
    CHECK(size == list+112+12+20*(REWARDS+2));
    CHECK(get32(data+list+8) == REWARDS+2);
    uint8_t *pink = data+list+12+20*REWARDS;
    CHECK(get32(pink) == 20112 && get32(pink+20) == 20101);
    for (int i = 0; i < REWARDS; ++i) {
        CHECK(get32(data+list+12+20*i) == 118u+i);
        CHECK(day.prizes[i].kind == 119+i);
    }
    FirstDay decoded;
    CHECK(day_decode(&decoded,data,size));
    CHECK(!memcmp(decoded.prizes,day.prizes,sizeof day.prizes));
    put32(pink,20101);
    put32(pink+20,20112);
    sign(data,size);
    CHECK(day_decode(&decoded,data,size));
    CHECK(decoded.prizes[REWARDS].kind == SILVER_TREE && decoded.prizes[REWARDS+1].kind == PINK_CORAL_TREE);
    const uint32_t invalid[] = {0,132,BOTTLE_SHOOTER,FORT_SQUIDWARD,PINK_CORAL_TREE,SILVER_TREE,
                                20100,20113,20622,INT_MAX,UINT32_MAX};
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
        put32(pink,invalid[i]);
        sign(data,size);
        CHECK(!day_decode(&decoded,data,size));
    }
}

// A busy holiday town without outfit jobs keeps the same five parts. The tuxedo search
// shares Squidward's time with the event, but runs on the town's clock.
static void combined_jobs(void)
{
    start(G_HIDE);
    season_told(&day);
    int hide = task_named(SQUIDWARD,true);
    CHECK(hide >= 0 && season_task_start(&day,hide) && !day_tuxedo_start(&day));
    day.tuxedo = (IndoorJob){WORK_READY,0};
    CHECK(!day_valid(&day) && day_job(&day,SQUIDWARD).phase == WORK_INSIDE);

    start(G_HIDE);
    season_told(&day);
    day.lots[CINEMA_LOT] = room(CINEMA);
    CHECK(day_welcome_gene(&day) && day_town(&day,&town) && day_critic_start(&day));
    CHECK(outfit_wear(&day,SPONGEBOB,OUTFIT_SANTA) && outfit_wear(&day,PATRICK,OUTFIT_TREE));
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(&day,HOLIDAY_TREE));
    CHECK(day_tuxedo_start(&day) && !season_task_start(&day,hide) && day_work_enter(&day,SQUIDWARD));
    CHECK(season_task_start(&day,task_named(PATRICK,false)));
    int left = day_job(&day,PATRICK).ticks;
    day_advance(&day,1,true);
    CHECK(day_job(&day,SQUIDWARD).ticks == TUXEDO_TICKS-20 && day_job(&day,PATRICK).ticks == left-1);

    static const char *const tags[] = {"OUTF","TUXE","CRIT","PRIZ","SEAS"};
    static uint8_t data[DAY_SAVE_BYTES];
    size_t size = day_encode(&day,data);
    CHECK(size && !memcmp(data,"BBF1",4));
    size_t pos = 12+get32(data+4);
    CHECK(pos < size && get32(data+pos-4) == 5);
    for (int i = 0; i < 5; ++i) {
        CHECK(pos+8 <= size && !memcmp(data+pos,tags[i],4));
        pos += 8+get32(data+pos+4);
    }
    CHECK(pos+4 == size);
    reload();
    CHECK(day_job(&day,GENE).phase == WORK_GOING && day_job(&day,PATRICK).ticks == left-1);
    CHECK(work_step(&day,TUXEDO_TICKS) && !season_task_start(&day,hide));
    CHECK(day_job(&day,PATRICK).ticks == left-1 && !day_work_claim(&day,SQUIDWARD,NULL));
    CHECK(day_tuxedo_claim(&day,NULL) && season_task_start(&day,hide));
    CHECK(season_run(&day,HOUR) && !day_tuxedo_claim(&day,NULL) && season_task_claim(&day,SQUIDWARD,NULL));
    reload();
}

// One resident can hold a special wish alongside either job, but never both jobs.
static void outfit_and_season(void)
{
    start(G_HIDE);
    season_told(&day);
    day.lots[CINEMA_LOT] = room(CINEMA);
    CHECK(day_welcome_gene(&day) && day_town(&day,&town) && day_critic_start(&day));
    CHECK(day_tuxedo_start(&day) && day_work_enter(&day,SQUIDWARD));
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(&day,HOLIDAY_TREE));
    day.wishes[KRABS].served = day.wishes[SPONGEBOB].served = 1;
    day.croutons_made = 1;
    day.learned[0] = recipes[CROUTONS].did;
    day.learned[1] = recipes[SEA_SIR_SALAD].did;
    day.wishes[SPONGEBOB].food = SALAD;
    CHECK(outfit_earn(&day,OUTFIT_ABRASIVE) && outfit_wear(&day,SPONGEBOB,OUTFIT_ABRASIVE));
    CHECK(day_special_wish(&day,SPONGEBOB));
    int cocoa = task_named(SPONGEBOB,false);
    CHECK(cocoa >= 0 && outfit_job_defs[0].did == 12 && day_outfit_job_start(&day,0));
    CHECK(!season_task_start(&day,cocoa) && season_task_start(&day,task_named(PATRICK,false)));
    int left = day_job(&day,PATRICK).ticks;
    day_advance(&day,1,true);
    CHECK(day_job(&day,PATRICK).ticks == left-1 && day_job(&day,SQUIDWARD).ticks == TUXEDO_TICKS-20);
    CHECK(day_job(&day,SPONGEBOB).ticks == outfit_job_defs[0].ticks-20);

    static const char *const tags[] = {"OUTF","OJOB","TUXE","CRIT","PRIZ","SEAS"};
    static uint8_t data[DAY_SAVE_BYTES];
    size_t size = day_encode(&day,data);
    CHECK(size && !memcmp(data,"BBF1",4));
    size_t pos = 12+get32(data+4);
    CHECK(pos < size && get32(data+pos-4) == 6 && get32(data+pos+4) == 12);
    CHECK(get32(data+pos+16) == (1u << SPONGEBOB));
    for (int i = 0; i < 6; ++i) {
        CHECK(pos+8 <= size && !memcmp(data+pos,tags[i],4));
        pos += 8+get32(data+pos+4);
    }
    CHECK(pos+4 == size);
    reload();
    CHECK(day.usual_wish[SPONGEBOB] == SALAD+1 && day.wishes[SPONGEBOB].food == SEA_SIR_SALAD);
    CHECK(outfit_wear(&day,SPONGEBOB,OUTFIT_SANTA) && day.wishes[SPONGEBOB].food == SALAD);
    CHECK(day_encode(&day,data) == size-4 && get32(data+16+get32(data+4)) == 8);
    CHECK(work_step(&day,outfit_job_defs[0].ticks) && !season_task_start(&day,cocoa));
    CHECK(day_outfit_job_claim(&day,0,NULL) && !day_outfit_job_claim(&day,0,NULL));
    CHECK(season_task_start(&day,cocoa)); // The cooldown leaves him free.
    reload();
    FirstDay bad = day;
    bad.outfit_jobs[0] = (IndoorJob){WORK_READY,0};
    CHECK(!day_valid(&bad) && !day_encode(&bad,data));
    size = day_encode(&day,data);
    CHECK(size);
    size_t job = 12+get32(data+4)+8+8;
    CHECK(job+20 < size && !memcmp(data+job,"OJOB",4) && get32(data+job+8) == 12);
    put32(data+job+12,WORK_READY);
    put32(data+job+16,0);
    sign(data,size);
    CHECK(!day_decode(&day,data,size) && day.outfit_jobs[0].phase == WORK_IDLE);
    CHECK(work_step(&day,ACTIVITY_COOLDOWN_TICKS) && outfit_wear(&day,SPONGEBOB,OUTFIT_ABRASIVE));
    CHECK(!day_outfit_job_start(&day,0));
    CHECK(season_run(&day,HOUR) && !day_outfit_job_start(&day,0));
    CHECK(season_task_claim(&day,SPONGEBOB,NULL) && day_outfit_job_start(&day,0));
    reload();
}

static void damaged(void)
{
    static uint8_t data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES+8];
    FirstDay keep;
    memset(&keep,0,sizeof keep);
    strcpy(keep.name,"keep");
    start(G_FIRST);
    season_told(&day);
    CHECK(season_task_start(&day,task_named(SPONGEBOB,false)) && season_run(&day,MINUTE) == false);
    size_t size = day_encode(&day,data), part = 0;
    for (size_t i = 0; i+4 < size; ++i)
        if (!memcmp(data+i,"SEAS",4)) part = i+8;
    CHECK(part && get32(data+part-4) == 25*4 && part+25*4+4 == size);
    for (size_t i = part-8; i < size; ++i) {
        memcpy(bad,data,size);
        bad[i] ^= 1u << (i%8);
        CHECK(!day_decode(&keep,bad,size) && !strcmp(keep.name,"keep"));
    }
    // Signed again, every field still has to make sense.
    const struct { int field; uint32_t value; } wrong[] = {
        {0,0}, {0,SEASON_COUNT}, {0,UINT32_MAX}, {1,0}, {1,20261202}, {1,20260229}, {1,UINT32_MAX}, {2,1}, {2,2},
        {3,UINT32_MAX}, {3,SEASON_TOP+1}, {4,1}, {4,UINT32_MAX}, {5,G_LAUNCH}, {5,G_END+1}, {5,UINT32_MAX}, {5,0},
        {6,2}, {7,1}, {7,UINT32_MAX}, {8,0}, {8,2}, {9,16}, {9,100000}, {10,21}, {11,UINT32_MAX}, {11,9}, {11,8},
        {12,0}, {12,10*MINUTE+1}, {12,UINT32_MAX}, {13,0}, {13,1}, {13,UINT32_MAX}, {13,100},
        {14,WORK_IDLE}, {14,WORK_READY}, {14,WORK_OUTSIDE}, {14,WORK_GOING}, {15,0}, {15,HOUR+1}, {15,UINT32_MAX},
        {16,1}, {17,1}, {18,1}, {24,1}
    };
    for (size_t i = 0; i < sizeof wrong/sizeof *wrong; ++i) {
        memcpy(bad,data,size);
        uint8_t *at = bad+part+4*wrong[i].field;
        CHECK(get32(at) != wrong[i].value);
        put32(at,wrong[i].value);
        sign(bad,size);
        if (day_decode(&keep,bad,size)) fprintf(stderr,"field %d took %u\n",wrong[i].field,wrong[i].value);
        CHECK(!strcmp(keep.name,"keep"));
    }
    // A mask of owed rewards only exists if something is owed.
    memcpy(bad,data,size-4);
    put32(bad+part-4,26*4);
    put32(bad+part+25*4,0);
    sign(bad,size+4);
    CHECK(!day_decode(&keep,bad,size+4));
    put32(bad+part+25*4,4);
    sign(bad,size+4);
    CHECK(day_decode(&keep,bad,size+4) && keep.season.owed[SEASON_WINTER][2] == 1);
    CHECK(day_encode(&keep,data) == size+4 && !memcmp(data,bad,size+4)); // Legacy mask stays identical.
    put32(bad+part+25*4,1u<<REWARDS);
    sign(bad,size+4);
    strcpy(keep.name,"keep");
    CHECK(!day_decode(&keep,bad,size+4) && !strcmp(keep.name,"keep"));

    // Extended tails are ordered, bounded and only used for states the old tail can't express.
    day.season.owed[SEASON_WINTER][2] = 2;
    size = day_encode(&day,data);
    CHECK(size == part+27*4+4 && day_decode(&keep,data,size));
    const uint32_t rows[] = {0,0x00020002,0xff020002,0x01020000,0x01020001,0x01ff0002,0x0102ffff};
    for (size_t i = 0; i < sizeof rows/sizeof *rows; ++i) {
        memcpy(bad,data,size);
        put32(bad+part+26*4,rows[i]);
        sign(bad,size);
        CHECK(!day_decode(&keep,bad,size));
    }
    memcpy(bad,data,size);
    put32(bad+part-4,28*4);
    put32(bad+part+27*4,0x01020002);
    sign(bad,size+4);
    CHECK(!day_decode(&keep,bad,size+4));

    day.saved_at = INT64_C(1798372800)*SIM_HZ;
    day_elapsed(&day,day.saved_at-MINUTE);
    size = day_encode(&day,data);
    part = size-4-29*4;
    CHECK(size && get32(data+part-4) == 29*4 && day_decode(&keep,data,size));
    for (int i = 0; i < 4; ++i) {
        memcpy(bad,data,size);
        if (!i) put32(bad+part+25*4,0x80018001);
        else {
            uint64_t stamp = i == 1 ? 0 : i == 2 ? (uint64_t)day.saved_at : UINT64_MAX;
            put32(bad+part+26*4,(uint32_t)stamp);
            put32(bad+part+27*4,(uint32_t)(stamp >> 32));
        }
        sign(bad,size);
        CHECK(!day_decode(&keep,bad,size));
    }
}

static void currency_gates(void)
{
    static uint8_t bytes[DAY_SAVE_BYTES];
    FirstDay back;
    const struct { int goal, wrong; } cases[] = {
        {G_ATTIC,1080}, {G_PLACE,1}, {G_LAUNCH,1}, {G_FIRST,0}, {G_HIDE,0},
        {G_HIDE,59}, {G_WOOD,68}, {G_SUIT,87}, {G_ALL,101}, {G_END,1079}
    };
    for (size_t i = 0; i < sizeof cases/sizeof *cases; ++i) {
        start(cases[i].goal);
        size_t size = day_encode(&day,bytes);
        CHECK(size >= 112 && !memcmp(bytes+size-112,"SEAS",4));
        put32(bytes+size-104+3*4,cases[i].wrong);
        sign(bytes,size);
        CHECK(!day_decode(&back,bytes,size));
    }
    start(G_LAUNCH);
    season_run(&day,INT_MAX);
    CHECK(season_date(&day,20270107) == SEASON_ENDED && day_town(&day,&town));
    CHECK(day.season.count == winter->load_limit);
    reload();
    ++day.season.count;
    CHECK(!day_valid(&day));
    start(G_FIRST);
    season_told(&day);
    day.season.count = 60;
    CHECK(!season_valid(&day));
    CHECK(season_run(&day,1) && day.season.goal == G_HIDE);
    // The total is a gate, never a ceiling on subsequent jobs or launches.
    day.season.count = SEASON_TOP;
    reload();
}

/* ---- City towns and slots ------------------------------------------------- */

// Out on the new land the shooter needs a free cell, like any other building.
static Cell shore(void)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = -9; x < 0; ++x)
            if (city_check_story(city,&town,(Object){BOTTLE_SHOOTER,x,y},-1,0) == PLACE_OK) return (Cell){x,y};
    CHECK(!"no room on the shore");
    return (Cell){0};
}

static void place_outside(void)
{
    open_goal(G_PLACE);
    Cell at = shore(), inside = {12,13};
    CHECK(season_place(&day,&town,(Object){BOTTLE_SHOOTER,at.x,at.y}));
    CHECK(city_sync_story(city,&town) && city_at(city,at) && city_validate_layout(city,&town));
    // Nothing else fits there now.
    CHECK(city_check_story(city,&town,(Object){BENCH,at.x,at.y},-1,0) != PLACE_OK);
    int index = season_index(&day,&town);
    CHECK(day_move(&day,&town,index,inside) && city_sync_story(city,&town));
    CHECK(!city_at(city,at) && city_at(city,inside));
    CHECK(day_move(&day,&town,season_index(&day,&town),at) && city_sync_story(city,&town));
    CHECK(city_at(city,at) && !city_at(city,inside));
    reload();
}

static void city_town(void)
{
    static const char *const paths[SAVE_COUNT] = {"season-test.town1","season-test.town2","season-test.town3"};
    static const int goals[SAVE_COUNT] = {G_CHEER,G_FIRST,G_ALL};
    FirstDay kept[SAVE_COUNT];
    for (int i = 0; i < SAVE_COUNT; ++i) {
        slot = paths[i];
        remove(slot);
        settle(true,true);
        day.kitchen.coins = 100000;
        day.sectors = 0xffff;
        CHECK(day_town(&day,&town));
        city = city_import(&day,11+(uint64_t)i);
        CHECK(city && city_attach(city,&day) && day_town(&day,&town));
        CityQuote quote;
        CHECK(city_quote(city,(Cell){-1,1},&quote) && city_purchase(city,quote) && day_town(&day,&town));
        CHECK(season_date(&day,OPENING) == SEASON_STARTED);
        while (day.season.goal < goals[i]) {
            if (day.season.goal == G_PLACE) place_outside();
            else step_goal();
        }
        reload();
        kept[i] = day;
        city_free(city);
        city = NULL;
    }
    for (int i = 0; i < SAVE_COUNT; ++i) {
        FirstDay summary;
        slot = paths[i];
        CHECK(city_slot_summary(&summary,slot) && !memcmp(&summary.season,&kept[i].season,sizeof summary.season));
        CHECK(city_slot_load(&city,slot,99) && city_attach(city,&day) && day_town(&day,&town));
        CHECK(!memcmp(&day.season,&kept[i].season,sizeof day.season) && city_validate_layout(city,&town));
        Cell site = {day.season.x,day.season.y};
        bool placed = day.season.placed;
        CHECK(placed == (goals[i] > G_PLACE) && (!placed || (site.x < 0 && city_at(city,site))));
        // The end clears its place in the City as well, and the slot remembers it.
        CHECK(season_date(&day,20270107) == SEASON_ENDED && day_town(&day,&town) && city_sync_story(city,&town));
        CHECK(!placed || !city_at(city,site));
        reload();
        CHECK(city_slot_summary(&summary,slot) && summary.season.over && !summary.season.placed);
        city_free(city);
        city = NULL;
        CHECK(!remove(slot));
    }
}

/* ---- the balance ---------------------------------------------------------- */

typedef struct { int shooter, six_hundred, everything; } Pace;

// Someone opens the town at 9 and at 19 o'clock. They pick up what's ready, do the story
// first and then the job that pays best, and launch when they come and before they leave.
static Pace simulate(int minutes, bool squidward, bool fast)
{
    settle(true,squidward);
    Pace pace = {0};
    int64_t base = (int64_t)20000*24*HOUR;
    int date = OPENING;
    day.saved_at = base;
    day.saved_fast = fast;
    for (int number = 1; number <= 37; ++number, date += date == 20261231 ? 8870 : 1) {
        for (int visit = 0; visit < 2; ++visit) {
            int64_t open = base+(int64_t)(number-1)*24*HOUR+(visit ? 19 : 9)*(int64_t)HOUR;
            day_elapsed(&day,open);
            season_date(&day,date);
            for (int second = 0; second < 60*minutes; ++second) {
                CHECK(season_running(&day));
                if (season_untold(&day)) season_told(&day);
                for (int who = 0; who < RESIDENT_COUNT; ++who) {
                    day.visits[who] = 0; // Nobody walks here, so rent trips end at once.
                    season_task_claim(&day,who,NULL);
                }
                if (season_untold(&day)) season_told(&day);
                const int team[] = {SPONGEBOB,PATRICK,SQUIDWARD};
                for (int i = 0; i < 3; ++i) {
                    int best = task_named(team[i],true);
                    for (int t = 0; best < 0 && t < winter->task_count; ++t)
                        if (winter->tasks[t].who == team[i] && !winter->tasks[t].indoors && winter->tasks[t].opens &&
                            season_task_open(&day,t)) best = t;
                    if (best < 0) best = task_named(team[i],false);
                    if (best >= 0) season_task_start(&day,best);
                }
                const SeasonGoal *goal = season_goal(&day);
                if (goal && goal->type == GOAL_TREATS)
                    for (int slot = 0; slot < 3; ++slot) {
                        day_collect(&day,job_slot(OVEN,slot));
                        if (day.kitchen.stock[TOAST] >= 4) day.kitchen.stock[TOAST] = 0; // Served
                        day_start(&day,job_slot(OVEN,slot),TOAST);
                    }
                if (season_can_place(&day)) {
                    CHECK(season_place(&day,&town,(Object){BOTTLE_SHOOTER,12,13}));
                    pace.shooter = number;
                }
                if (day.finds.item[FIND_WOOD].tile) CHECK(day_find_claim(&day,FIND_WOOD,NULL));
                if (day.season.loaded && (second < 5 || second == 60*minutes-1 ||
                                          (goal && goal->type == GOAL_LAUNCH))) season_launch(&day,NULL);
                if (!pace.six_hundred && day.season.count >= 600) pace.six_hundred = number;
                if (!pace.everything && day.season.count >= 1080) pace.everything = number;
                day_advance(&day,SIM_HZ,fast);
                day_finds_step(&day,&town,SIM_HZ);
            }
            day.saved_at = open+minutes*(int64_t)MINUTE;
            CHECK(day_valid(&day));
        }
    }
    CHECK(season_date(&day,date) == SEASON_ENDED);
    return pace;
}

// Two visits a day should bring the ten gifts in about ten days and all fourteen in about twenty.
static void balance(void)
{
    const int visits[] = {15,20,30,45,60};
    for (size_t i = 0; i < sizeof visits/sizeof *visits; ++i) {
        Pace p = simulate(visits[i],true,false);
        printf("2 x %2d min: shooter on day %d, 600 on day %d, all on day %d\n",
               visits[i],p.shooter,p.six_hundred,p.everything);
        CHECK(p.shooter <= 2 && p.six_hundred >= 8 && p.six_hundred <= 13 && p.everything >= 16 && p.everything <= 21);
    }
    Pace slow = simulate(30,true,false), fast = simulate(30,true,true), alone = simulate(30,false,false);
    printf("without Squidward: 600 on day %d, all on day %d\n",alone.six_hundred,alone.everything);
    CHECK(slow.six_hundred == fast.six_hundred && slow.everything == fast.everything);
    CHECK(alone.six_hundred && alone.everything && alone.everything <= 28);
}

int main(void)
{
    calendar();
    without_patrick();
    story();
    alone();
    one_thing_at_a_time();
    shooter();
    real_time();
    track();
    midnight();
    local_midnight();
    second_winter();
    left_behind();
    late_outfits();
    clock_set_back();
    offline_rewind();
    full_storage();
    full_wallet();
    ended_treats();
    combined_jobs();
    outfit_and_season();
    prize_codes();
    damaged();
    currency_gates();
    city_town();
    balance();
    puts("Seasons passed.");
    return 0;
}
