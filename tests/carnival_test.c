/* HEX-307: play the real February tables, including the town while the cast is incomplete. */
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "core/rides.h"
#include "core/season.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s (event %d, goal %d, %d Hearts)\n",__FILE__,__LINE__,#expr, \
            day.season.id,day.season.goal,day.season.count); exit(EXIT_FAILURE); \
} } while (0)
#define LIST(a) (int)(sizeof (a)/sizeof *(a))

enum { MINUTE=60*SIM_HZ, HOUR=60*MINUTE, FEB=20270201, MARCH=20270301, WHEEL=1<<FERRIS_WHEEL };
enum { NEXT_FEB=20280201, NEXT_MARCH=20280301, FIST=1<<ROLLERCOASTER };
enum { PLACE, TRY, BOOTH, FIRST, UPGRADE, BOTS, KNOTS, GIRDERS, WATCH, STAKE, BETTER, STAR_TV, EXTRA, KLONE, ALL, END };
static FirstDay day;
static Town town;

static Object room(int kind)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object o = {kind,x,y};
            if (day_check_facing(&day,&town,o,-1,0) == PLACE_OK) return o;
        }
    CHECK(!"no room");
    return (Object){0};
}

static void add(int kind)
{
    bool built = day_build(&day,&town,room(kind));
    if (!built) fprintf(stderr,"Cannot build kind %d\n",kind);
    CHECK(built);
}

static void small(void)
{
    day_init(&day);
    day.sectors = 0xffff;
    day.kitchen.coins = 200000;
    day.kitchen.xp = 200000;
    CHECK(day_town(&day,&town));
    add(PINEAPPLE);
    day.harvests = 63;
    day.kitchen.stock[BURGER] = 1;
    add(DAVE_HOME);
    CHECK(day_deliver(&day,DAVE,0,NULL) && day_clear(&day,(Cell){26,9},0));
    add(BAKERY);
    CHECK(season_date(&day,FEB) == SEASON_SAME);
    add(ROCK_HOME);
    CHECK(day_valid(&day));
}

static void grow(int missing)
{
    add(MOAI); // The Net Store already requires Squidward.
    add(NET_STORE);
    if (missing != TREEDOME) add(TREEDOME);
    if (missing != CHUM_BUCKET) {
        add(CHUM_BUCKET);
        add(CHUMINATOR);
        day.chum_made = day.chum_served = day.wishes[PLANKTON].served = 1;
        day.lab_done = day.work_done[PLANKTON] = 1;
        if (missing != WORKSHOP) add(WORKSHOP);
    }
    CHECK(day_valid(&day));
}

static void reload(void)
{
    static uint8_t data[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    FirstDay back;
    size_t size = day_encode(&day,data);
    CHECK(size && day_decode(&back,data,size));
    CHECK(!memcmp(&day.season,&back.season,sizeof day.season));
    CHECK(!memcmp(&day.season_kept,&back.season_kept,sizeof day.season_kept));
    CHECK(!memcmp(day.prizes,back.prizes,sizeof day.prizes) && back.outfits == day.outfits);
    CHECK(size == day_encode(&back,again) && !memcmp(data,again,size));
    CHECK(!back.rides_built);
    back.rides_built = day.rides_built; // Future City input
    day = back;
    CHECK(day_town(&day,&town));
}

// Mutate an otherwise playable BBF1 and repair the checksum. The last part in
// these fixtures is CARN; removing it models the missing first February turn.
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

enum { DROP_TURN = -1, HEARTS = 3, GOAL = 5, TOLD = 6, JOB = 13 };

static void reject_change(int field, int value)
{
    static uint8_t bytes[DAY_SAVE_BYTES];
    size_t n = day_encode(&day,bytes);
    CHECK(n && !memcmp(bytes,"BBF1",4));
    size_t count = 8+get32(bytes+4);
    if (field == DROP_TURN) {
        CHECK(n > 24 && !memcmp(bytes+n-24,"CARN",4));
        put32(bytes+count,get32(bytes+count)-1);
        n -= 20;
    } else {
        size_t at = count+4;
        while (at+8 < n && memcmp(bytes+at,"SEAS",4))
            at += 8+get32(bytes+at+4);
        CHECK(at+8+4*(field+(field == JOB ? 3 : 1)) <= n-4);
        uint8_t *p = bytes+at+8+4*field;
        put32(p,value);
        if (field == JOB) {
            const SeasonTask *t = &season_def(&day)->tasks[value-1];
            put32(p+4,WORK_INSIDE);
            put32(p+8,t->seconds*SIM_HZ);
        }
    }
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < n-4; ++i) hash = (hash^bytes[i])*16777619u;
    put32(bytes+n-4,hash);
    FirstDay before = day;
    CHECK(!day_decode(&day,bytes,n) && !memcmp(&day,&before,sizeof day));
}

static void start(int date, int id)
{
    CHECK(season_date(&day,date) == SEASON_STARTED && day.season.id == id);
    CHECK(day.season.opened == date/10000*10000+201 && !day.season.count && !day.season.claimed);
    CHECK(!season_can_place(&day) && !season_free_places(&day) && season_untold(&day));
    for (int i = 0; i < season_def(&day)->task_count; ++i) CHECK(!season_task_open(&day,i));
    reload();
    season_told(&day);
    int coins = day.kitchen.coins;
    CHECK(!season_place(&day,&town,room(TICKET_BOOTH)));
    CHECK(season_place(&day,&town,room(FUN_FACTORY)) && day.kitchen.coins == coins);
    CHECK(season_index(&day,&town) >= 0 && !season_can_place(&day) && !season_launch(&day,NULL));
    CHECK(day.season.loading == 75*MINUTE && season_free_places(&day) == season_def(&day)->places);
    CHECK(day.season_kept.held == (1u<<id));
    reload();
}

static void next_february(void)
{
    start(FEB,3);
    CHECK(season_days_left(&day,FEB) == 28 && season_days_left(&day,FEB+27) == 1);
    CHECK(season_date(&day,FEB+27) == SEASON_SAME && season_date(&day,MARCH) == SEASON_ENDED);
    reload();
    CHECK(!outfit_owned(&day,OUTFIT_CUPID));
    start(NEXT_FEB,4);
    CHECK(outfit_owned(&day,OUTFIT_CUPID) && !outfit_earn(&day,OUTFIT_CUPID));
}

static void scene(int goal)
{
    CHECK(day.season.goal == goal && season_goal(&day) && season_untold(&day));
    season_told(&day);
    reload();
}

static int task(int who, int minutes, bool shift)
{
    const SeasonDef *def = season_def(&day);
    for (int i = 0; i < def->task_count; ++i) {
        const SeasonTask *t = &def->tasks[i];
        if (t->who == who && t->seconds == minutes*60 && !!t->opens == shift && season_task_open(&day,i)) return i;
    }
    return -1;
}

static void work(int who, int minutes, int place, int hearts, int coins, int xp)
{
    int i = task(who,minutes,false), before = day.season.count;
    day.visits[who] = 0;
    CHECK(i >= 0 && season_task_start(&day,i) && !season_task_start(&day,i));
    const SeasonTask *job = season_task(&day,who);
    CHECK(job && job->place == place && job->indoors == !is_bot(who));
    CHECK(!day_work_start(&day,who) && day_away(&day,who) == job->indoors);
    // Inside a live town at 20x, only a real minute counts as a minute.
    day_advance(&day,minutes*MINUTE-1,true);
    CHECK(day_job(&day,who).ticks == 1 && !season_task_claim(&day,who,NULL));
    reload();
    day_advance(&day,1,true);
    CHECK(day_job(&day,who).phase == WORK_READY && !day_idle(&day,who));
    reload();
    SeasonPay paid;
    CHECK(season_task_claim(&day,who,&paid) && !season_task_claim(&day,who,NULL));
    CHECK(paid.count == hearts && paid.pay.coins == coins && paid.pay.xp == xp && day.season.count == before+hearts);
    reload();
}

static void show_booth(void)
{
    int slot = 0;
    while (slot < PRIZE_LIMIT && day.prizes[slot].kind != TICKET_BOOTH) ++slot;
    CHECK(slot < PRIZE_LIMIT && prize_place(&day,&town,slot,room(TICKET_BOOTH),0));
    CHECK(season_run(&day,1));
}

static void opening(void)
{
    start(FEB,3);
    CHECK(!outfit_owned(&day,OUTFIT_CUPID) && task(PATRICK,4,false) < 0);
    scene(TRY);
    work(PATRICK,4,AT_EVENT,65,0,14);
    reject_change(HEARTS,64);
    CHECK(!outfit_owned(&day,OUTFIT_CUPID) && !season_can_claim(&day,0));
    work(SPONGEBOB,4,AT_EVENT,65,0,14);
    reject_change(HEARTS,129);
    CHECK(outfit_owned(&day,OUTFIT_CUPID) && outfit_worn(&day,SPONGEBOB) == -1 && day.season.count == 130);
    scene(BOOTH);
    if (day.season.goal == BOOTH) {
        CHECK(prizes_stored(&day,TICKET_BOOTH) == 1 && !season_claim(&day,0));
        CHECK(!season_run(&day,1) && day.season.goal == BOOTH);
        show_booth();
    }
    CHECK(task(KRABS,75,true) < 0);
    scene(FIRST);
    CHECK(task(KRABS,75,true) >= 0 && season_free_places(&day) == 2);
}

static void total(int goal, int hearts)
{
    int target;
    CHECK(day.season.goal == goal && season_progress(&day,&target) == day.season.count && target == hearts);
    season_earn(&day,hearts-1-day.season.count);
    CHECK(day.season.goal == goal);
    season_earn(&day,1);
    CHECK(day.season.goal == goal+1);
    reload();
}

static int dish(void)
{
    // Use the recipe selected in the table so the integration test follows the dishes join.
    for (int i = 0; i < FOOD_COUNT; ++i)
        if (season_def(&day)->treats[i]) return i;
    CHECK(!"no recipe for 3134");
    return -1;
}

static int cook(void)
{
    int food = dish(), slot = job_slot(recipes[food].station,0);
    for (int i = 0; i < FOOD_COUNT; ++i) day.kitchen.stock[i] += recipes[food].needs[i];
    CHECK(day_start(&day,slot,food));
    return slot;
}

static void story(void)
{
    small();
    grow(-1);
    opening();
    reject_change(HEARTS,600); // Already told, no payment can hold this gate open.
    total(FIRST,600);
    scene(UPGRADE);
    work(PLANKTON,2,WORKSHOP_LOT+1,0,50,11);
    reject_change(HEARTS,599);
    reject_change(GOAL,END);
    scene(BOTS);
    day.visits[KRABS] = day.visits[DAVE] = 0; // Finish rent trips.
    CHECK(season_task_start(&day,task(KRABS,75,true)) && season_task_start(&day,task(DAVE,75,true)));
    CHECK(!season_free_places(&day) && !season_task_start(&day,task(SPONGEBOB,60,true)));
    CHECK(season_task_start(&day,task(BOT_BLUE,2,false)) && season_task_start(&day,task(BOT_RED,2,false)));
    CHECK(!season_task_start(&day,task(BOT_GREEN,2,false))); // Four hands in use.
    reload();
    CHECK(season_run(&day,2*MINUTE) && season_task_claim(&day,BOT_RED,NULL) && season_task_claim(&day,BOT_BLUE,NULL));
    int target;
    CHECK(season_progress(&day,&target) == 2 && target == 3 && task(BOT_RED,2,false) < 0);
    work(BOT_GREEN,2,0,0,50,11);
    scene(KNOTS);
    work(PATRICK,24,AT_EVENT,120,0,30);
    reject_change(HEARTS,719);
    scene(GIRDERS);
    work(SPONGEBOB,24,AT_EVENT,120,0,30);
    reject_change(HEARTS,839);
    scene(WATCH);
    work(SPONGEBOB,24,0,0,120,30);
    CHECK(!season_free_places(&day) && season_task_claim(&day,DAVE,NULL) && season_task_claim(&day,KRABS,NULL));
    scene(STAKE);
    work(PATRICK,6,CHUM_LOT+1,0,70,18);
    scene(BETTER);
    total(BETTER,1500);
    reject_change(HEARTS,1499);
    scene(STAR_TV);
    work(PATRICK,24,0,0,120,30);
    scene(EXTRA);
    total(EXTRA,2700);
    reject_change(HEARTS,2699);
    scene(KLONE);
    CHECK(season_goal(&day)->building == CHUM_LOT+1 && !season_goal(&day)->tasks[0]);
    season_treat(&day,BURGER);
    CHECK(day.season.goal == KLONE && recipes[dish()].station == CHUM_GRILL);
    int slot = cook();
    day_advance(&day,day_recipe_ticks(&day,dish()),false);
    reload();
    CHECK(day_collect(&day,slot) && !day_collect(&day,slot));
    scene(ALL);
    total(ALL,5000);
    reject_change(HEARTS,4999);
    CHECK(day.season.goal == END && !season_goal(&day) && outfit_owned(&day,OUTFIT_CUPID));
    CHECK(season_date(&day,MARCH) == SEASON_ENDED && season_untold(&day));
    season_told(&day);
    CHECK(!season_untold(&day) && prize_count(&day,-1) == 12 && day.season_kept.rides == WHEEL);
    reload();
}

static void waiting(void)
{
    const int absent[] = {WORKSHOP,TREEDOME,CHUM_BUCKET};
    for (int i = UPGRADE; i <= KLONE; ++i) {
        const SeasonGoal *goal = &season_defs[SEASON_CARNIVAL].goals[i];
        CHECK(goal->cast == (CAST(PLANKTON)|CAST(BOT_RED)|CAST(BOT_GREEN)|CAST(BOT_BLUE)|CAST(SANDY)|CAST(SQUIDWARD)));
        CHECK(goal->waits && goal->building == CHUM_LOT+1);
    }
    for (int i = 0; i < LIST(absent); ++i) {
        small();
        grow(absent[i]);
        opening();
        total(FIRST,600);
        CHECK(season_waiting(&day) && !season_goal(&day) && !season_untold(&day));
        reject_change(TOLD,1);
        reject_change(GOAL,BOTS);
        day.season.told = 1;
        int upgrade = season_def(&day)->goals[UPGRADE].tasks[0]-1;
        CHECK(!season_task_open(&day,upgrade) && !season_task_start(&day,upgrade));
        day.season.told = 0;
        CHECK(!strcmp(season_def(&day)->aim,season_def(&day)->goals[ALL].name));
        day.visits[KRABS] = 0;
        CHECK(season_task_start(&day,task(KRABS,75,true)));
        season_earn(&day,4400);
        CHECK(season_claim(&day,12) && prize_count(&day,HEART_COASTER) == 1);
        reload();
        reject_change(GOAL,END); // Enough Hearts, but the cast never arrived.
        FirstDay farewell = day;
        CHECK(season_date(&farewell,MARCH) == SEASON_ENDED);
        season_told(&farewell);
        CHECK(farewell.season.told && day_valid(&farewell));
        CHECK(season_task_claim(&farewell,KRABS,NULL) && day_valid(&farewell));
        if (absent[i] == CHUM_BUCKET) continue;
        add(absent[i]);
        scene(UPGRADE);
        CHECK(season_task_open(&day,task(PLANKTON,2,false)));
    }
    small();
    CHECK(prize_win(&day,TICKET_BOOTH) && prize_place(&day,&town,0,room(TICKET_BOOTH),0));
    opening();
    CHECK(prize_count(&day,TICKET_BOOTH) == 2 && prizes_stored(&day,TICKET_BOOTH) == 1);
    small();
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(&day,HOLIDAY_TREE));
    opening();
    CHECK(!season_claimed(&day,0) && !season_claim(&day,0));
    CHECK(season_date(&day,MARCH) == SEASON_ENDED && day.season.owed[3] == 1);
    reload();
    day.prizes[PRIZE_LIMIT-1] = (Prize){0}; // Simulate room being made.
    CHECK(season_date(&day,FEB) == SEASON_SAME && !day.season.owed[3] && prize_count(&day,TICKET_BOOTH) == 1);
    reload();
}

static void bouquet(void)
{
    int who = gift_recipient(&day,BOUQUET), count = day.season.count, bonus = season_gift(&day,BOUQUET);
    CHECK(who >= 0 && !season_gift(&day,CAPSIZE));
    int n = day.gifts[0].delivered;
    day.visits[who] = 0;
    day.kitchen.stock[BOUQUET] = 1;
    Payout paid;
    CHECK(day_give(&day,who,BOUQUET,n,&paid) && !day_give(&day,who,BOUQUET,n,NULL));
    int expected = count+bonus < SEASON_TOP ? count+bonus : SEASON_TOP;
    CHECK(paid.coins == 180 && paid.xp == 1 && day.season.count == expected);
}

static void flowers(void)
{
    small();
    add(FLOWER_SHOP);
    add(FLOWER_POT);
    start(FEB,3);
    bouquet();
    CHECK(day.season.count == 15 && day.season_kept.rest == 8*HOUR);
    day_advance(&day,75*MINUTE-1,true);
    CHECK(!season_launch(&day,NULL));
    bouquet();
    reload();
    day_advance(&day,1,true);
    SeasonPay rent;
    CHECK(season_launch(&day,&rent) && rent.pay.coins == 75 && rent.pay.xp == 4 && !rent.count);
    CHECK(day.season.count == 15 && !season_launch(&day,NULL));
    day_advance(&day,8*HOUR-75*MINUTE-1,false);
    CHECK(!season_gift(&day,BOUQUET));
    day_advance(&day,1,false);
    bouquet();
    CHECK(day.season.count == 30 && season_date(&day,MARCH) == SEASON_ENDED && !day.season_kept.rest);
}

static void calendar(void)
{
    small();
    CHECK(season_date(&day,20270131) == SEASON_SAME && season_date(&day,20270229) == SEASON_SAME);
    start(20280229,3);
    CHECK(season_days_left(&day,20280201) == 29 && season_days_left(&day,20280229) == 1);
    scene(TRY);
    CHECK(season_task_start(&day,task(PATRICK,4,false)) && season_task_start(&day,task(SPONGEBOB,4,false)));
    CHECK(season_date(&day,20270228) == SEASON_SAME && season_date(&day,20280301) == SEASON_ENDED);
    CHECK(day_job(&day,PATRICK).phase == WORK_READY && season_index(&day,&town) < 0);
    reload();
    CHECK(season_task_claim(&day,SPONGEBOB,NULL) && season_task_claim(&day,PATRICK,NULL));
    CHECK(outfit_owned(&day,OUTFIT_CUPID) && prize_count(&day,TICKET_BOOTH) == 1);
    reload();
    FirstDay closed = day;
    const int dates[] = {20280229,20280201,20271224,20270228,20280301};
    for (int i = 0; i < LIST(dates); ++i) {
        CHECK(season_date(&day,dates[i]) == SEASON_SAME && !season_claim(&day,0));
        CHECK(!season_task_claim(&day,PATRICK,NULL) && !memcmp(&day,&closed,sizeof day));
    }
}

// Neither actor, or just one, collected before winter. The last pickup
// completes the goal even if the player never opens February's farewell.
static void left_behind(void)
{
    for (int picked = 0; picked <= 1; ++picked) {
        small();
        start(FEB,3);
        scene(TRY);
        int xp = day.kitchen.xp;
        CHECK(season_task_start(&day,task(PATRICK,4,false)));
        CHECK(season_task_start(&day,task(SPONGEBOB,4,false)));
        CHECK(season_date(&day,MARCH) == SEASON_ENDED);
        if (picked) CHECK(season_task_claim(&day,SPONGEBOB,NULL));
        CHECK(!outfit_owned(&day,OUTFIT_CUPID));
        reload();
        CHECK(season_date(&day,20271201) == SEASON_STARTED && day.season.id == SEASON_WINTER);
        CHECK(!day.season.count && !day.season.done && !day.season.claimed);
        CHECK(season_date(&day,FEB) == SEASON_SAME && season_date(&day,20271201) == SEASON_SAME);
        CHECK(!season_task_claim(&day,PATRICK,NULL) && !season_task_claim(&day,SPONGEBOB,NULL));
        CHECK(day.kitchen.xp == xp+28 && outfit_owned(&day,OUTFIT_CUPID) && prizes_stored(&day,TICKET_BOOTH) == 1);
        reload();
    }
}

static const int costs[] = {130,300,600,900,1200,1500,1800,2100,2400,2700,3000,4000,5000};
static const int kinds[] = {TICKET_BOOTH,BALLOON_CART,CARNIVAL_TENT_1,KISSING_BOOTH,TOSS_A_CLAM,THE_MITTEN,
                            FUN_HOUSE,BUDDY_BOUNCE,SAUCER_RIDE,MERRY_GO_ROUND,0,HEART_A_WHIRL,HEART_COASTER};

static void track(const int *price, const int *kind, int rewards)
{
    const SeasonDef *def = season_def(&day);
    CHECK(def->reward_count == rewards && !prize_kind(FUN_FACTORY));
    int coins = day.kitchen.coins;
    for (int i = 0; i < rewards; ++i) {
        CHECK(def->rewards[i].count == price[i] && def->rewards[i].kind == kind[i]);
        if (day.season.count < price[i]) {
            season_earn(&day,price[i]-1-day.season.count);
            CHECK(!season_can_claim(&day,i) && !season_claim(&day,i));
            season_earn(&day,1);
        }
        CHECK(season_can_claim(&day,i) && season_claim(&day,i));
        if (kind[i]) CHECK(prizes_stored(&day,kind[i]) == 1);
        else CHECK(def->rewards[i].ride && day.season_kept.rides & (1u << (def->rewards[i].ride-1)));
        reload();
        CHECK(season_claimed(&day,i) && !season_claim(&day,i) && day.kitchen.coins == coins);
    }
    CHECK(day.season.claimed == (1<<rewards)-1);
}

static void prizes(void)
{
    small();
    start(FEB,3);
    track(costs,kinds,LIST(costs));
    CHECK(day.season_kept.rides == WHEEL && prize_count(&day,-1) == 12);
    CHECK(season_date(&day,MARCH) == SEASON_ENDED && prize_count(&day,-1) == 12);
    small();
    start(FEB,3);
    day.rides_built = WHEEL;
    int coins = day.kitchen.coins;
    season_earn(&day,3000);
    CHECK(season_coins(&day,10) == 3600 && season_claim(&day,10) && !season_claim(&day,10));
    CHECK(!day.season_kept.rides && day.kitchen.coins == coins+3600);
}

static void turns(void)
{
    small();
    CHECK(season_date(&day,FEB) == SEASON_STARTED && day.season.id == 3);
    CHECK(!day.season.placed && !day.season_kept.held);
    reload();
    CHECK(season_date(&day,MARCH) == SEASON_ENDED && !day.season_kept.held);
    reload();
    CHECK(season_date(&day,FEB+10) == SEASON_SAME);
    start(NEXT_FEB,3); // Just looking didn't cost the town the story.
    CHECK(season_date(&day,NEXT_MARCH) == SEASON_ENDED);
    CHECK(season_date(&day,20291201) == SEASON_STARTED && day.season.id == SEASON_WINTER);
    reload();
    CHECK(season_date(&day,20300107) == SEASON_ENDED);
    CHECK(season_date(&day,20300228) == SEASON_STARTED && day.season.id == 4);
    reload();
    reject_change(DROP_TURN,0);
    CHECK(season_date(&day,20300301) == SEASON_ENDED && day.season_kept.held == 1u<<3);
    reload();
    reject_change(DROP_TURN,0);
    start(20310201,4);
    CHECK(season_days_left(&day,20310228) == 1 && season_date(&day,20310228) == SEASON_SAME);
    CHECK(season_date(&day,20310301) == SEASON_ENDED && season_date(&day,20310201) == SEASON_SAME);
    start(20320229,3);
    CHECK(season_date(&day,20320301) == SEASON_ENDED);
    start(20360229,4);
    CHECK(season_days_left(&day,20360229) == 1);

    // Missing CARN must not change 2029 to the first story, even when
    // 2014 never placed its factory and the save is already past February.
    small();
    start(FEB,3);
    reject_change(DROP_TURN,0);
    CHECK(season_date(&day,MARCH) == SEASON_ENDED);
    reload();
    CHECK(season_date(&day,NEXT_FEB) == SEASON_STARTED && day.season.id == 4);
    CHECK(!day.season.placed && day.season_kept.held == 1u<<3);
    reload();
    reject_change(DROP_TURN,0);
    CHECK(season_date(&day,NEXT_MARCH) == SEASON_ENDED);
    reload();
    reject_change(DROP_TURN,0);
    start(20290201,4);
    reject_change(DROP_TURN,0);
}

static void sweethearts(void)
{
    static const int price[] = {60,150,150,150,270,390,600,1200,1800,2400,3300,3600,4500,7200,8000};
    static const int kind[] = {THE_MITTEN,BALLOON_CART,CARNIVAL_TENT_2,CARNIVAL_TENT_3,LOVE_APPLES,KISSING_BOOTH,
                               TOSS_A_CLAM,GLOVEY_GLOVE,FUN_HOUSE,BUDDY_BOUNCE,SAUCER_RIDE,0,MERRY_GO_ROUND,HEART_A_WHIRL,0};
    small();
    next_february();
    CHECK(season_def(&day)->goal_count == 2 && season_def(&day)->task_count == 63 && season_free_places(&day) == 3);
    CHECK(season_days_left(&day,NEXT_FEB) == 29 && task(KRABS,75,true) < 0);
    scene(1);
    reject_change(GOAL,2);
    track(price,kind,LIST(price));
    CHECK(day.season.goal == 2 && !season_goal(&day) && prize_count(&day,-1) == 13);
    CHECK(day.season_kept.rides == (WHEEL|FIST) && season_date(&day,20280229) == SEASON_SAME);
    CHECK(season_date(&day,NEXT_MARCH) == SEASON_ENDED && season_untold(&day));
    season_told(&day);
    reload();
    FirstDay closed = day;
    for (int i = 0; i < 10; ++i) {
        CHECK(season_date(&day,i%2 ? 20280229 : NEXT_MARCH) == SEASON_SAME);
        CHECK(!season_claim(&day,14) && !memcmp(&day,&closed,sizeof day));
    }
    // Nothing built yet. A second wheel pays once, even on automatic handover.
    start(20290201,3);
    int coins = day.kitchen.coins;
    season_earn(&day,3000);
    CHECK(season_coins(&day,10) == 3600 && season_date(&day,20290301) == SEASON_ENDED);
    CHECK(day.kitchen.coins == coins+3600 && season_date(&day,20290228) == SEASON_SAME);
    start(20300201,4);
    CHECK(day.season_kept.rides == (WHEEL|FIST) && day.kitchen.coins == coins+3600);
    season_earn(&day,8000);
    CHECK(season_coins(&day,14) == 4000 && season_claim(&day,14) && !season_claim(&day,14));
    CHECK(day.kitchen.coins == coins+7600 && !season_coins(&day,14));
    reload();
    CHECK(season_date(&day,20300301) == SEASON_ENDED && day.kitchen.coins == coins+11200);
}

static void three_places(void)
{
    small();
    next_february();
    scene(1);
    CHECK(season_task_start(&day,task(KRABS,75,true)));
    CHECK(season_task_start(&day,task(PATRICK,60,true)));
    CHECK(season_task_start(&day,task(SPONGEBOB,45,true)));
    CHECK(!season_free_places(&day) && !season_task_start(&day,task(DAVE,75,true)));
    day_advance(&day,45*MINUTE,true);
    reload();
    CHECK(!season_free_places(&day) && season_task_claim(&day,SPONGEBOB,NULL));
    CHECK(day.season.count == 50 && season_free_places(&day) == 1);
    day.visits[DAVE] = 0;
    CHECK(season_task_start(&day,task(DAVE,75,true)));
    CHECK(season_date(&day,NEXT_MARCH) == SEASON_ENDED && !season_free_places(&day));
    reload();
    CHECK(season_task_claim(&day,PATRICK,NULL) && !season_task_claim(&day,PATRICK,NULL));
    CHECK(prize_count(&day,THE_MITTEN) == 1 && !prize_count(&day,BALLOON_CART));
    CHECK(season_task_claim(&day,KRABS,NULL) && season_task_claim(&day,DAVE,NULL));
    CHECK(day.season.count == 255 && !day.season_kept.rides && prize_count(&day,-1) == 4);
    reload();
    start(20290201,3);
    CHECK(prize_count(&day,-1) == 4 && outfit_owned(&day,OUTFIT_CUPID));
}

static void no_room(void)
{
    small();
    next_february();
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(&day,HOLIDAY_TREE));
    day.rides_built = WHEEL|FIST;
    day.kitchen.coins = INT_MAX;
    season_earn(&day,8000);
    CHECK(season_coins(&day,11) == 3600 && season_coins(&day,14) == 4000);
    CHECK(!season_claim(&day,0) && !season_claim(&day,11) && !season_claim(&day,14));
    CHECK(season_date(&day,NEXT_MARCH) == SEASON_ENDED && day.season.owed[4] == 0x7fff);
    reload();
    day.kitchen.coins = 0;
    CHECK(season_date(&day,NEXT_FEB) == SEASON_SAME && day.kitchen.coins == 7600 && !day.season_kept.rides);
    CHECK(day.season.owed[4] == (0x7fff ^ (1<<11) ^ (1<<14)));
    reload();
    for (int i = PRIZE_LIMIT-4; i < PRIZE_LIMIT; ++i) day.prizes[i] = (Prize){0};
    CHECK(season_date(&day,NEXT_MARCH) == SEASON_SAME && day.kitchen.coins == 7600);
    CHECK(prizes_stored(&day,CARNIVAL_TENT_2) == 1 && prizes_stored(&day,CARNIVAL_TENT_3) == 1);
    start(20290201,3);
    CHECK(day.season.owed[4] && !(day.season.owed[4] & 15u));
}

static void shifts(void)
{
    const SeasonDef *def = season_def(&day);
    int count[RESIDENT_COUNT] = {0};
    for (int i = 0; i < def->task_count; ++i) {
        const SeasonTask *t = &def->tasks[i];
        if (!t->opens) continue;
        CHECK(t->indoors && t->place == AT_EVENT && !t->reward.coins && !t->reward.jelly);
        CHECK(t->seconds == 60*(t->count == 50 ? 45 : t->count == 65 ? 60 : t->count == 70 ? 75 : 1200));
        CHECK(t->count == 50 || t->count == 65 || t->count == 70 || t->count == 120);
        CHECK(t->reward.xp == (t->count == 50 ? 11 : t->count == 65 ? (t->who == MAN_RAY ? 11 : 14) :
                               t->count == 70 ? 18 : 30));
        ++count[t->who];
    }
    for (int i = 0; i < RESIDENT_COUNT; ++i) CHECK(count[i] == (i == PLANKTON || is_bot(i) ? 0 : 3));
}

// Two half-hour visits, at 9 and 19. Do the story first. Take the best short
// shifts, or use the long ones for a single visit each evening.
static void visit(bool big, bool once)
{
    const SeasonDef *def = season_def(&day);
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        day.visits[who] = 0; // No street walks here
        season_task_claim(&day,who,NULL);
    }
    if (big && season_gift(&day,BOUQUET)) bouquet();
    season_launch(&day,NULL);
    while (season_untold(&day)) season_told(&day);
    const SeasonGoal *goal = season_goal(&day);
    if (goal && goal->type == GOAL_PRIZE) {
        show_booth();
        season_told(&day);
        goal = season_goal(&day);
    }
    if (goal && goal->type == GOAL_TREATS) {
        int slot = job_slot(recipes[dish()].station,0);
        if (day.kitchen.jobs[slot].food < 0) cook();
        day_collect(&day,slot);
    }
    if (goal && goal->type == GOAL_TASKS)
        for (int i = 0; i < GOAL_JOBS && goal->tasks[i]; ++i) season_task_start(&day,goal->tasks[i]-1);
    while (season_free_places(&day)) {
        int best = -1;
        for (int i = 0; i < def->task_count; ++i) {
            const SeasonTask *t = &def->tasks[i];
            if (!t->opens || (!big && t->who != SPONGEBOB && t->who != PATRICK && t->who != KRABS) ||
                (!once && t->seconds > 75*60) || !day_idle(&day,t->who) || !season_task_open(&day,i)) continue;
            if (best < 0 || t->count > def->tasks[best].count) best = i;
        }
        if (best < 0 || !season_task_start(&day,best)) break;
    }
}

static void simulate(bool big, bool once, int target)
{
    small();
    if (big) {
        grow(-1);
        add(JUDY_HOME);
        add(ANCHOR_HOME);
        add(HARRY_HOME);
        add(FLOWER_SHOP);
        add(FLOWER_POT);
    }
    if (target == 5000) start(FEB,3);
    else next_february();
    shifts();
    int date = day.season.opened;
    int last = 0, tenth = 0;
    const SeasonDef *def = season_def(&day);
    for (int d = 1; d <= 28; ++d) {
        for (int v = once; v < 2; ++v) {
            int64_t now = ((int64_t)d*24+(v ? 19 : 9))*HOUR;
            day_elapsed(&day,now);
            CHECK(season_date(&day,date+d-1) == SEASON_SAME);
            for (int m = 0; m <= 30; ++m) {
                if (m) day_advance(&day,MINUTE,false);
                visit(big,once);
            }
            day.saved_at = now+30*MINUTE;
            if (!tenth && day.season.count >= def->rewards[9].count) tenth = d;
            if (!last && day.season.count >= target) last = d;
            CHECK(day_valid(&day));
        }
        if (d == 14) reload();
    }
    printf("Event %d, %s, %d visit(s): tenth day %d, last day %d (%d Hearts)\n",
           day.season.id,big ? "big" : "small",once ? 1 : 2,tenth,last,day.season.count);
    CHECK(tenth && last && last <= 28 && (once || (tenth >= 5 && tenth <= 12 && last >= 15 && last <= 22)));
    CHECK(big || target == 8000 ? day.season.goal == def->goal_count : season_waiting(&day));
    CHECK(season_date(&day,date+100) == SEASON_ENDED && day.season.claimed == (1<<def->reward_count)-1);
    reload();
}

static void slots(bool second)
{
    const char *paths[SAVE_COUNT] = {"carnival-test.town1","carnival-test.town2","carnival-test.town3"};
    FirstDay saved[SAVE_COUNT];
    for (int i = 0; i < SAVE_COUNT; ++i) {
        small();
        if (second) {
            next_february();
            scene(1);
        } else opening();
        season_earn(&day,i*1500);
        if (i == 2) {
            if (second) season_earn(&day,600);
            CHECK(season_claim(&day,second ? 11 : 10));
        }
        CHECK(season_task_start(&day,task(SPONGEBOB,60,true)));
        day_advance(&day,(i+1)*MINUTE,false);
        City *city = city_import(&day,101+i);
        CHECK(city && city_attach(city,&day) && day_town(&day,&town));
        CHECK(city_validate_layout(city,&town) && city_slot_save(city,paths[i]));
        saved[i] = day;
        city_free(city);
    }
    for (int i = SAVE_COUNT-1; i >= 0; --i) {
        City *city = NULL;
        CHECK(city_slot_summary(&day,paths[i]) && day.season.count == saved[i].season.count);
        CHECK(city_slot_load(&city,paths[i],0) && city_attach(city,&day) && day_town(&day,&town));
        CHECK(!memcmp(&day.season,&saved[i].season,sizeof day.season));
        CHECK(!memcmp(&day.season_kept,&saved[i].season_kept,sizeof day.season_kept));
        Cell factory = {day.season.x,day.season.y};
        CHECK(city_at(city,factory) && city_validate_layout(city,&town));
        day_advance(&day,HOUR,false);
        CHECK(season_task_claim(&day,SPONGEBOB,NULL) && !season_task_claim(&day,SPONGEBOB,NULL));
        CHECK(day.season.count == saved[i].season.count+65);
        CHECK(season_date(&day,second ? NEXT_MARCH : MARCH) == SEASON_ENDED && day_town(&day,&town));
        CHECK(city_sync_story(city,&town) && !city_at(city,factory) && city_slot_save(city,paths[i]));
        CHECK(city_slot_summary(&day,paths[i]) && day.season.over && outfit_owned(&day,OUTFIT_CUPID));
        city_free(city);
        CHECK(!remove(paths[i]));
    }
}

static void damaged(bool second)
{
    static uint8_t bytes[DAY_SAVE_BYTES];
    FirstDay keep;
    small();
    if (second) {
        next_february();
        scene(1);
        CHECK(season_task_start(&day,task(DAVE,45,true)));
    } else opening();
    CHECK(season_task_start(&day,task(SPONGEBOB,45,true)));
    CHECK(season_task_start(&day,task(PATRICK,45,true)));
    size_t size = day_encode(&day,bytes);
    CHECK(size > 112);
    strcpy(keep.name,"unchanged");
    for (size_t i = size-112; i < size; ++i) {
        bytes[i] ^= 0x80;
        CHECK(!day_decode(&keep,bytes,size) && !strcmp(keep.name,"unchanged"));
        bytes[i] ^= 0x80;
    }
    // Even with a correct checksum these states can't be produced by play.
    FirstDay bad = day;
    bad.season.jobs[2+second] = (SeasonJob){task(KRABS,45,true)+1,{WORK_INSIDE,45*MINUTE}};
    CHECK(!season_valid(&bad) && !day_encode(&bad,bytes));
    bad = day;
    bad.season.told = 0;
    CHECK(!season_valid(&bad));
    bad = day;
    bad.season.jobs[1] = bad.season.jobs[0];
    CHECK(!season_valid(&bad));
    bad = day;
    bad.season.claimed |= 1<<12;
    CHECK(!season_valid(&bad));
    bad = day;
    bad.season.loading = 75*MINUTE+1;
    CHECK(!season_valid(&bad));
    bad = day;
    bad.season_kept.held = (1u<<3)|(1u<<4);
    CHECK(!season_valid(&bad));
    bad.season_kept.held = 1u<<(second ? 3 : 4);
    CHECK(!season_valid(&bad));
    bad.season_kept.held = 0;
    CHECK(!season_valid(&bad));
    bad = day;
    bad.season_kept.rides = 1u<<RIDE_KINDS;
    CHECK(!season_valid(&bad));
}

static void inspecting(int phase, int shift)
{
    CHECK(day.critic.phase == phase && !season_task_start(&day,shift));
    reload();
    reject_change(JOB,shift+1);
    FirstDay both = day;
    both.season.jobs[0] = (SeasonJob){shift+1,{WORK_READY,0}};
    CHECK(!season_valid(&both) && !day_valid(&both));
}

static void assignments(void)
{
    small();
    grow(-1);
    add(CINEMA);
    CHECK(day_welcome_gene(&day));
    opening();
    int shift = task(GENE,45,true);
    CHECK(shift >= 0);
    day.visits[GENE] = 0;
    FirstDay idle = day;
    CHECK(season_task_start(&day,shift) && !day_critic_start(&day));
    CHECK(season_run(&day,45*MINUTE) && !day_critic_start(&day));
    reload();
    day = idle;
    CHECK(day_critic_start(&day));
    inspecting(CRITIC_GOING,shift);
    CHECK(day_critic_arrive(&day));
    inspecting(CRITIC_LOOKING,shift);
    CHECK(day_critic_step(&day,CRITIC_LOOK_TICKS,false,false));
    inspecting(CRITIC_ENTERING,shift);
    CHECK(day_work_enter(&day,GENE));
    inspecting(CRITIC_INSIDE,shift);
    CHECK(day_critic_step(&day,CRITIC_TICKS,false,false));
    inspecting(CRITIC_LEAVING,shift);
    CHECK(day_critic_step(&day,CRITIC_LEAVE_TICKS,false,false));
    inspecting(CRITIC_READY,shift);
    day.visits[SPONGEBOB] = day.visits[PATRICK] = 0;
    CHECK(day_leash_start(&day,LEASH_GARY) && season_task_start(&day,task(PATRICK,45,true)));
    reload(); // Three different residents can be occupied.
    CHECK(day_critic_claim(&day,NULL) && season_task_start(&day,shift));
    reload();
    day_advance(&day,1,false);
    CHECK(day.leash.ticks == LEASH_TICKS-1 && day_job(&day,PATRICK).ticks == 45*MINUTE-1 &&
          day_job(&day,GENE).ticks == 45*MINUTE-1);
    CHECK(season_run(&day,45*MINUTE-1) && season_task_claim(&day,GENE,NULL));
    CHECK(season_task_claim(&day,PATRICK,NULL));

    total(FIRST,600);
    scene(UPGRADE);
    int upgrade = task(PLANKTON,2,false);
    day.visits[PLANKTON] = 0;
    CHECK(upgrade >= 0 && day_lab_start(&day) && !season_task_start(&day,upgrade));
    reload();
    reject_change(JOB,upgrade+1);
    day_advance(&day,LAB_TICKS,false);
    day.visits[PLANKTON] = 0;
    CHECK(day.lab_ticks == -1 && season_task_start(&day,upgrade));
    reload();
    CHECK(day_lab_claim(&day,NULL) && !day_lab_claim(&day,NULL));
    CHECK(season_date(&day,MARCH) == SEASON_ENDED);
    reload();
    CHECK(season_task_claim(&day,PLANKTON,NULL) && !season_task_claim(&day,PLANKTON,NULL));
    CHECK(day.season.goal == BOTS);
    reload();
}

static unsigned seed = 307;
static int pick(int n)
{
    seed = seed*1664525u+1013904223u;
    return (int)((seed>>8)%(unsigned)n);
}

static void random_play(void)
{
    const SeasonDef *def = season_def(&day);
    int paid = 0, date = day.season.opened;
    for (int i = 0; i < 600; ++i) {
        int t = pick(def->task_count), who = def->tasks[t].who, reward = pick(def->reward_count);
        switch (pick(10)) {
        case 0: CHECK(season_date(&day,date+pick(28)-10000*pick(3)) == SEASON_SAME); break;
        case 1: case 2: season_task_start(&day,t); break;
        case 3: case 4: season_task_claim(&day,who,NULL); break;
        case 5: season_earn(&day,pick(150)); break;
        case 6: season_run(&day,1+pick(24*HOUR)); break;
        case 7: season_launch(&day,NULL); break;
        case 8: season_told(&day); break;
        case 9:
            if (season_claim(&day,reward)) {
                CHECK(!(paid & (1<<reward)));
                paid |= 1<<reward;
                CHECK(!season_claim(&day,reward));
            }
            break;
        }
        CHECK(day_valid(&day) && (day.season.claimed & paid) == paid && day.season.opened == date);
        if (!pick(15)) reload();
    }
    CHECK(season_date(&day,date+100) == SEASON_ENDED);
    reload();
    CHECK(season_date(&day,date) == SEASON_SAME && !season_running(&day));
}

int main(void)
{
    story();
    waiting();
    flowers();
    calendar();
    left_behind();
    prizes();
    simulate(false,false,5000);
    simulate(true,false,5000);
    simulate(false,true,5000);
    turns();
    sweethearts();
    three_places();
    no_room();
    simulate(false,false,8000);
    simulate(true,false,8000);
    simulate(false,true,8000);
    slots(false);
    slots(true);
    damaged(false);
    damaged(true);
    assignments();
    for (int i = 0; i < 5; ++i) {
        small();
        if (i & 1) grow(-1);
        opening();
        random_play();
        start(NEXT_FEB,4);
        scene(1);
        random_play();
    }
    return 0;
}
