/* HEX-304: exercise the event through its public actions, without a panel. */
#include "core/city.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/halloween.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "dialogue.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FirstDay day;
static Town town;
static City *city;
static const char *path;
static void no_visits(void);
static int pickups_checked;
enum { START = 20261001, LAST = 20261101, NEXT = 20271001, MINUTE = 60*SIM_HZ, HOUR = 60*MINUTE };
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s (goal %d, done %d, order %d, count %d)\n", \
            __FILE__,__LINE__,#expr,day.season.goal,day.season.done,day.halloween.order,day.season.count); \
    exit(EXIT_FAILURE); } } while (0)

static void reload(void)
{
    static uint8_t bytes[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    FirstDay before = day;
    CHECK(day_valid(&day));
    if (city) {
        CHECK(city_sync_story(city,&town) && city_slot_save(city,path));
        CHECK(city_slot_load(&city,path,99) && city_attach(city,&day));
    } else {
        size_t size = day_encode(&day,bytes);
        CHECK(size && day_decode(&day,bytes,size));
        CHECK(day_encode(&day,again) == size && !memcmp(bytes,again,size));
    }
    CHECK(!memcmp(&before.season,&day.season,sizeof day.season));
    CHECK(!memcmp(&before.halloween,&day.halloween,sizeof day.halloween));
    CHECK(!memcmp(before.prizes,day.prizes,sizeof day.prizes) && before.outfits == day.outfits);
    CHECK(day_town(&day,&town) && (!city || city_validate_layout(city,&town)));
}

static void build_market(void)
{
    day.harvests = 63;
    day.kitchen.coins = 50000;
    day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}) && day_expand(&day,1));
    CHECK(day_start_clearing(&day,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&day,&town,(Object){MOAI,10,1}));
    CHECK(day_build(&day,&town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&day,&town,(Object){NET_STORE,12,5}));
    CHECK(day_build(&day,&town,(Object){MARKET,15,5}));
    day.sectors = 0xffff;
    CHECK(day_valid(&day) && day_town(&day,&town));
}

static void settle(bool market)
{
    day_init(&day);
    CHECK(day_town(&day,&town) && season_date(&day,START) == SEASON_SAME);
    CHECK(day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    if (market) build_market();
}

static Object room(int kind)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = city ? -9 : 0; x < (city ? 0 : TOWN_SIZE); ++x) {
            Object o = {kind,x,y};
            if ((city ? city_check_story(city,&town,o,-1,0) :
                        day_check_facing(&day,&town,o,-1,0)) == PLACE_OK) return o;
        }
    CHECK(false);
    return (Object){0};
}

static void open_goal(int goal)
{
    CHECK(day.season.goal == goal && season_untold(&day));
    reload();
    season_told(&day);
    CHECK(day.season.goal > goal || !halloween_scene(&day,0));
}

// Fork one real order of each kind with a tick to go. Only finished
// pickups can cross midnight, even with no visit on the last day.
static void pickup_cutoff(int item)
{
    FirstDay before = day;
    int pieces = day_driftwood(&day), wood = item == H_WOOD ? 3 : 0;
    int xp = halloween_menu[item].xp;
    CHECK(day.halloween.ticks == 1 && season_date(&day,LAST) == SEASON_SAME);
    CHECK(!day.halloween.order && !halloween_collect(&day));
    no_visits();
    reload();
    for (int fast = 0; fast < 2; ++fast) {
        day = before;
        day_production_step(&day,1,fast);
        CHECK(!day.halloween.ticks && day.halloween.order == item);
        day.kitchen.xp = INT_MAX-xp+1;
        CHECK(!halloween_collect(&day));
        reload();
        if (!fast) {
            CHECK(season_date(&day,LAST) == SEASON_SAME && !halloween_collect(&day));
            reload();
            no_visits();
            CHECK(season_date(&day,START) == SEASON_SAME && day.halloween.order == item);
            day.kitchen.xp = 800000;
            CHECK(halloween_collect(&day) && !halloween_collect(&day));
            CHECK(day.halloween.rye == (item == H_RYE));
            CHECK(day.halloween.shellac == 3*(item == H_SHELLAC));
            CHECK(day.halloween.spackle == 2*(item == H_SPACKLE));
            CHECK(season_date(&day,LAST) == SEASON_SAME);
            reload();
            no_visits();
            CHECK(season_date(&day,LAST+1) == SEASON_ENDED);
        } else {
            CHECK(season_date(&day,NEXT) == SEASON_ENDED);
            CHECK(day.halloween.owed[item] == 1 && day_driftwood(&day) == pieces);
            reload();
            CHECK(season_date(&day,NEXT) == SEASON_STARTED && !day.halloween.order);
            reload();
            day.kitchen.xp = 800000;
            CHECK(season_date(&day,NEXT) == SEASON_SAME && !day.halloween.owed[item]);
            CHECK(season_date(&day,NEXT) == SEASON_SAME && !day.season.count);
        }
        CHECK(day_driftwood(&day) == pieces+wood && day.kitchen.xp == 800000+xp);
        CHECK(!day.halloween.rye && !day.halloween.shellac && !day.halloween.spackle);
        CHECK(day.kitchen.coins == before.kitchen.coins && !halloween_collect(&day));
        reload();
    }
    pickups_checked |= 1<<item;
    day = before;
    CHECK(day_town(&day,&town));
}

static void order(int item)
{
    int ticks = halloween_menu[item].seconds*SIM_HZ, coins = day.kitchen.coins;
    CHECK(halloween_start(&day,item) && !halloween_start(&day,item));
    CHECK(day.kitchen.coins == coins-halloween_menu[item].coins);
    CHECK(!halloween_collect(&day));
    day_production_step(&day,ticks-1,true);
    CHECK(day.halloween.ticks == 1 && !halloween_collect(&day));
    reload();
    if (!city && !(pickups_checked & (1<<item))) pickup_cutoff(item);
    CHECK(halloween_run(&day,1) && !halloween_run(&day,INT_MAX));
    reload();
    if (item != H_KEBOB) {
        CHECK(halloween_collect(&day) && !halloween_collect(&day));
        reload();
    }
}

static void summon(void)
{
    open_goal(H_SEANCE);
    day.visits[SPONGEBOB] = 0;
    CHECK(season_task_start(&day,H_SUMMON));
    CHECK(!season_run(&day,2*MINUTE-1) && !season_task_claim(&day,SPONGEBOB,NULL));
    reload();
    CHECK(season_run(&day,1) && season_task_claim(&day,SPONGEBOB,NULL));
    CHECK(!season_task_claim(&day,SPONGEBOB,NULL));
}

static void place(void)
{
    open_goal(H_SITE);
    CHECK(season_can_place(&day) && !season_place(&day,&town,(Object){BOTTLE_SHOOTER,0,0}));
    Object o = room(RIB_EYE);
    int coins = day.kitchen.coins;
    CHECK(season_place(&day,&town,o) && !season_place(&day,&town,o));
    CHECK(day.kitchen.coins == coins && season_index(&day,&town) >= 0);
    CHECK(!season_launch(&day,NULL) && halloween_recipe(&day));
    reload();
}

static void begin(void)
{
    CHECK(season_date(&day,20260930) == SEASON_SAME && !day.season.id);
    CHECK(season_date(&day,START) == SEASON_STARTED && season_days_left(&day,START) == 32);
    CHECK(day.season.id == 2 && !halloween_recipe(&day) && halloween_poltergeist(&day));
    CHECK(halloween_guest(&day,H_JENKINS_GUEST) && !halloween_guest(&day,HAUNT_RUSTY));
    CHECK(!halloween_start(&day,H_CART) && !halloween_start(&day,H_ORDERS));
    CHECK(halloween_scene(&day,0)->who == KRABS && halloween_scene(&day,1)->who == JENKINS_SPEAKER);
    CHECK(halloween_scene(&day,6)->who == FORTUNE_TENT_SPEAKER && !halloween_scene(&day,12));
    open_goal(H_SHOP);
    int coins = day.kitchen.coins;
    day.kitchen.coins = 49;
    CHECK(!halloween_start(&day,H_CART) && day.kitchen.coins == 49);
    day.kitchen.coins = coins;
    order(H_CART);
    open_goal(H_MUSTARD);
    order(H_YELLOW_MUSTARD);
    summon();
    place();
    for (int i = HAUNT_RUSTY; i <= HAUNT_GOOBER; ++i) CHECK(halloween_guest(&day,i));
    CHECK(!halloween_guest(&day,H_GUESTS) && !halloween_guest(&day,-1));
    CHECK(outfit_owned(&day,OUTFIT_SKELETON) && !outfit_owned(&day,OUTFIT_MUMMY));
}

static void first(void)
{
    open_goal(H_SUPPLIES);
    CHECK(!halloween_start(&day,H_RYE) && !halloween_start(&day,H_SHELLAC));
    CHECK(city_finds_step(city,&day,&town,20*SIM_HZ) & (1<<FIND_WOOD));
    CHECK(day_find_claim(&day,FIND_WOOD,NULL) && day_driftwood(&day) == 4);
    CHECK(!halloween_start(&day,H_SPACKLE));
    order(H_SHELLAC);
    CHECK(day.halloween.shellac == 3 && !halloween_start(&day,H_RYE));
    order(H_SPACKLE);
    CHECK(day.halloween.spackle == 2);
    open_goal(H_COOK);
    CHECK(halloween_start(&day,H_RYE) && day_driftwood(&day) == 1);
    CHECK(!day.halloween.shellac && !day.halloween.spackle && day.halloween.ticks == MINUTE);
    day.saved_at = 100000;
    day.saved_fast = 1;
    day_elapsed(&day,100000+MINUTE-1);
    CHECK(day.halloween.ticks == 1 && !halloween_collect(&day));
    reload();
    day_elapsed(&day,100000+MINUTE);
    CHECK(halloween_collect(&day) && !halloween_collect(&day) && day.halloween.rye == 1);
    CHECK(!halloween_serve(&day,H_JENKINS_GUEST));
    open_goal(H_FIRST);
    CHECK(!halloween_serve(&day,HAUNT_CASPER));
    int coins = day.kitchen.coins;
    day.kitchen.coins = INT_MAX;
    CHECK(!halloween_serve(&day,H_JENKINS_GUEST) && day.halloween.rye && !day.season.count);
    day.kitchen.coins = coins;
    CHECK(halloween_serve(&day,H_JENKINS_GUEST) && !halloween_serve(&day,H_JENKINS_GUEST));
    CHECK(day.season.count == 10 && !day.halloween.tables && !day.halloween.rye);
    CHECK(prize_count(&day,FORTUNE_TABLE) == 1);
    CHECK(halloween_scene(&day,0)->who == JENKINS_SPEAKER && halloween_scene(&day,1)->who == CASPER_SPEAKER);
    reload();
}

static void sandwich(int guest)
{
    if (day_driftwood(&day) < 3) order(H_WOOD);
    order(H_SHELLAC);
    if (day.halloween.spackle < 2) order(H_SPACKLE);
    int wood = day_driftwood(&day);
    order(H_RYE);
    CHECK(day_driftwood(&day) == wood-3 && !halloween_serve(&day,HAUNT_RUSTY));
    CHECK(!halloween_serve(&day,H_ANGLER_GUEST));
    if (day.season.goal == H_CASPER) CHECK(!halloween_serve(&day,HAUNT_GOOBER));
    if (day.season.goal == H_ROUND && guest != HAUNT_CASPER) CHECK(!halloween_serve(&day,HAUNT_CASPER));
    CHECK(halloween_serve(&day,guest) && !halloween_serve(&day,guest));
    reload();
}

static void show(int number)
{
    CHECK(day.season.goal == number);
    int position = halloween_goals[number].prize-1;
    const SeasonReward *reward = halloween_rewards+position;
    season_earn(&day,reward->count-day.season.count);
    open_goal(number);
    CHECK(season_claimed(&day,position) && !season_claim(&day,position));
    int slot = prize_count(&day,-1)-1;
    CHECK(prize_place(&day,&town,slot,room(reward->kind),0));
    if (number == H_PATCH) CHECK(outfit_owned(&day,OUTFIT_MUMMY));
    else CHECK(season_run(&day,1));
    CHECK(day.season.goal > number);
    reload();
}

static void make(int food)
{
    int slot = job_slot(GRILL,0);
    for (int i = 0; i < FOOD_COUNT; ++i)
        if (recipes[food].needs[i]) day.kitchen.stock[i] = recipes[food].needs[i];
    CHECK(day_start(&day,slot,food));
    day_advance(&day,recipes[food].seconds*SIM_HZ,false);
    CHECK(day_collect(&day,slot));
}

static void no_visits(void)
{
    CHECK(!halloween_poltergeist(&day));
    FirstDay before = day;
    for (int i = 0; i < H_GUESTS; ++i)
        CHECK(!halloween_guest(&day,i) && !halloween_serve(&day,i));
    for (int i = 1; i < H_ORDERS; ++i) CHECK(!halloween_start(&day,i));
    for (int i = 0; i < H_TASKS; ++i) CHECK(!season_task_start(&day,i));
    CHECK(!halloween_run(&day,INT_MAX) && !memcmp(&before,&day,sizeof day));
}

// Use the same old 1/1 state as the pre-fix save. A confirmation today
// and a saved confirmation yesterday must both work without a clock tick.
static void patch_cutoff(void)
{
    FirstDay before = day;
    season_earn(&day,30);
    open_goal(H_PATCH);
    day.visits[SPONGEBOB] = 0;
    CHECK(season_task_start(&day,H_CREEP));
    CHECK(prize_place(&day,&town,prize_count(&day,-1)-1,room(PUMPKIN_PATCH),1));
    CHECK(day.season.goal == H_TREE1 && outfit_owned(&day,OUTFIT_MUMMY));
    CHECK(season_errand(&day,SPONGEBOB)->ticks == HOUR);
    day.season.goal = H_PATCH;
    day.season.told = 1;
    day.outfits &= ~(1u<<OUTFIT_MUMMY);
    reload();
    CHECK(season_progress(&day,NULL) == 1 && season_date(&day,LAST) == SEASON_SAME);
    CHECK(outfit_owned(&day,OUTFIT_MUMMY) && season_errand(&day,SPONGEBOB)->ticks == HOUR);
    no_visits();
    reload();
    day = before;
    CHECK(day_town(&day,&town));
}

static void episode_cutoff(void)
{
    FirstDay before = day;
    CHECK(day.season.count == 420 && day.season.told);
    season_earn(&day,24);
    day.kitchen.xp = 1149;
    day.kitchen.coins = INT_MAX;
    int jelly = day.jelly;
    CHECK(!halloween_claim_episode(&day));
    FirstDay blocked = day;
    CHECK(season_date(&day,LAST) == SEASON_SAME && day.season.goal == H_GOALS);
    CHECK(!halloween_claim_episode(&day) && day.season.count == 444 && day.halloween.pesky);
    no_visits();
    reload();
    CHECK(season_date(&day,START) == SEASON_SAME);
    day.kitchen.coins = 100;
    CHECK(halloween_claim_episode(&day) && !halloween_claim_episode(&day));
    CHECK(day.kitchen.xp == 1249 && day.kitchen.coins == 350 && day.jelly == jelly+5);
    CHECK(day.season.count == 594 && prize_count(&day,HAUNTED_FISH_HOUSE) == 1);
    CHECK(season_claim(&day,HP_GRAVE2) && season_claim(&day,HP_GRAVE3));
    reload();
    CHECK(season_date(&day,LAST+1) == SEASON_ENDED);
    CHECK(!halloween_claim_episode(&day) && day.season.count == 594 && day.kitchen.xp == 1249);
    CHECK(prize_count(&day,GRAVESTONE_2) == 1 && prize_count(&day,GRAVESTONE_3) == 1);

    // Skip November entirely, with no free slots and a blocked level bonus.
    day = blocked;
    while (prize_count(&day,-1) < PRIZE_LIMIT) CHECK(prize_win(&day,WITCH_CAULDRON));
    CHECK(season_date(&day,NEXT) == SEASON_ENDED && day.season.count == 594);
    CHECK(day.halloween.houses == 1 && day.halloween.owed[0] == 1 && day.kitchen.xp == 1149);
    unsigned graves = (1u<<HP_GRAVE2)|(1u<<HP_GRAVE3);
    CHECK((day.season.owed[SEASON_HALLOWEEN] & graves) == graves);
    reload();
    CHECK(season_date(&day,NEXT) == SEASON_STARTED && !day.season.count && !day.season.claimed);
    CHECK(day.season.goal == H_SITE && !halloween_claim_episode(&day));
    reload();
    day.kitchen.coins = 100;
    day.jelly = INT_MAX-4;
    CHECK(season_date(&day,NEXT) == SEASON_SAME && day.kitchen.xp == 1149);
    day.jelly = jelly;
    for (int i = PRIZE_LIMIT-10; i < PRIZE_LIMIT; ++i) day.prizes[i] = (Prize){0};
    for (int i = 0; i < 3; ++i) {
        CHECK(season_date(&day,NEXT) == SEASON_SAME && !day.season.count && !day.season.claimed);
        CHECK(day.kitchen.xp == 1249 && day.kitchen.coins == 350 && day.jelly == jelly+5);
        CHECK(!day.halloween.owed[0] && !day.halloween.houses && !day.season.owed[SEASON_HALLOWEEN]);
        CHECK(prize_count(&day,HAUNTED_FISH_HOUSE) == 1 && prize_count(&day,GRAVESTONE_2) == 1 &&
              prize_count(&day,GRAVESTONE_3) == 1);
        reload();
    }
    day = before;
    CHECK(day_town(&day,&town));
}

// A simultaneous ready purchase must not share the episode's retry flag.
// Let just the cheaper payout fit, then the level bonus in a later season.
static void two_payments(void)
{
    FirstDay before = day;
    int pieces = day_driftwood(&day);
    CHECK(halloween_start(&day,H_WOOD) && halloween_run(&day,90*SIM_HZ));
    FirstDay ready = day;
    day.kitchen.xp = INT_MAX;
    CHECK(season_date(&day,LAST) == SEASON_SAME);
    CHECK(!halloween_collect(&day) && !halloween_claim_episode(&day));
    reload();
    CHECK(season_date(&day,NEXT) == SEASON_ENDED);
    CHECK(day.halloween.owed[0] == 1 && day.halloween.owed[H_WOOD] == 1);
    reload();
    CHECK(season_date(&day,NEXT) == SEASON_STARTED);
    day.kitchen.xp = INT_MAX-103;
    day.finds.driftwood = INT_MAX-2;
    CHECK(season_date(&day,NEXT) == SEASON_SAME && day.kitchen.xp == INT_MAX-3);
    CHECK(!day.halloween.owed[0] && day.halloween.owed[H_WOOD] == 1);
    reload();
    day.finds.driftwood = INT_MAX-3;
    CHECK(season_date(&day,NEXT) == SEASON_SAME && day.kitchen.xp == INT_MAX);
    CHECK(!day.halloween.owed[H_WOOD] && day.finds.driftwood == INT_MAX);
    reload();
    day = ready;
    day.kitchen.xp = 1146;
    day.kitchen.coins = INT_MAX;
    int jelly = day.jelly;
    CHECK(season_date(&day,20261201) == SEASON_ENDED);
    CHECK(day.kitchen.xp == 1149 && day_driftwood(&day) == pieces+3);
    CHECK(day.halloween.owed[0] == 1 && !day.halloween.owed[H_WOOD]);
    CHECK(day.season.count == before.season.count+150 && prize_count(&day,HAUNTED_FISH_HOUSE) == 1);
    reload();
    CHECK(season_date(&day,20261201) == SEASON_STARTED && day.season.id == SEASON_WINTER);
    CHECK(!halloween_collect(&day) && !halloween_claim_episode(&day));
    day.kitchen.coins -= 250;
    for (int i = 0; i < 2; ++i) {
        CHECK(season_date(&day,20261201) == SEASON_SAME && !day.season.count);
        CHECK(day.kitchen.xp == 1249 && day.kitchen.coins == INT_MAX && day.jelly == jelly+5);
        CHECK(day_driftwood(&day) == pieces+3 && !day.halloween.owed[0]);
        reload();
    }
    day = before;
    CHECK(day_town(&day,&town));
}

static void serve_paid(int who, int coins, int xp)
{
    FirstDay original = day;
    // Neither inventory nor progress changes if the meal OR its bonus cannot fit.
    for (int i = 0; i < 4; ++i) {
        day = original;
        day.kitchen.xp = i == 0 ? INT_MAX-xp+1 : 1149;
        if (i == 1) day.kitchen.coins = INT_MAX-coins+1;
        if (i == 2) day.kitchen.coins = INT_MAX-coins-249;
        if (i == 3) day.jelly = INT_MAX-4;
        FirstDay blocked = day;
        CHECK(!halloween_serve(&day,who) && !memcmp(&blocked,&day,sizeof day));
        reload();
    }
    day = original;
    Payout bonus = level_rewards(day.kitchen.xp,day.kitchen.xp+xp);
    CHECK(halloween_serve(&day,who));
    if (who != H_SLASHER_GUEST) CHECK(!halloween_serve(&day,who));
    CHECK(day.kitchen.coins == original.kitchen.coins+coins+bonus.coins);
    CHECK(day.kitchen.xp == original.kitchen.xp+xp && day.jelly == original.jelly+bonus.jelly);
    reload();
}

static void requests(void)
{
    open_goal(H_CASPER);
    sandwich(HAUNT_CASPER);
    CHECK(day.season.count == 40);
    open_goal(H_SAUCE);
    CHECK(!halloween_start(&day,H_SPICY_SAUCE));
    order(H_SPACKLE);
    order(H_SPICY_SAUCE);
    CHECK(halloween_scene(&day,0) == halloween_line(2017,0));
    patch_cutoff();
    show(H_PATCH);
    CHECK(outfit_owned(&day,OUTFIT_MUMMY));
    show(H_TREE1);
    show(H_TREE2);
    show(H_HOUSE);
    open_goal(H_BURGERS);
    CHECK(halloween_guest(&day,H_SLASHER_GUEST));
    for (int i = 0; i < 5; ++i) {
        make(BURGER);
        CHECK(!halloween_serve(&day,H_SLASHER_GUEST));
        reload();
    }
    open_goal(H_SLASHER);
    for (int i = 0; i < 5; ++i) {
        serve_paid(H_SLASHER_GUEST,47,1);
        CHECK(day.kitchen.stock[BURGER] == 4-i);
        reload();
    }
    CHECK(!halloween_serve(&day,H_SLASHER_GUEST));
    CHECK(halloween_scene(&day,0)->who == SLASHER_SPEAKER);
    show(H_CLOCK);
    open_goal(H_ROUND);
    int count = day.season.count;
    for (int i = 0; i < 5; ++i) {
        int total = 0;
        CHECK(season_progress(&day,&total) == i && total == 5);
        sandwich(HAUNT_CASPER+i);
        CHECK(day.season.count == count+30*(i+1));
    }
    CHECK(halloween_scene(&day,0)->who == FORTUNE_TENT_SPEAKER);
    show(H_TENT);
    CHECK(!halloween_claim_episode(&day));
    FirstDay untold = day;
    CHECK(season_date(&day,LAST) == SEASON_SAME && !halloween_claim_episode(&day));
    CHECK(!day.halloween.pesky);
    day = untold;
    open_goal(H_PESKY);
    episode_cutoff();
    two_payments();
    FirstDay before = day;
    while (prize_count(&day,-1) < PRIZE_LIMIT) CHECK(prize_win(&day,WITCH_CAULDRON));
    CHECK(halloween_claim_episode(&day) && !halloween_claim_episode(&day));
    CHECK(day.halloween.houses == 1 && !prize_count(&day,HAUNTED_FISH_HOUSE));
    reload();
    day.prizes[PRIZE_LIMIT-1] = (Prize){0}; // Simulate storage gaining a slot.
    CHECK(season_date(&day,START) == SEASON_SAME && !day.halloween.houses);
    CHECK(season_date(&day,START) == SEASON_SAME && prize_count(&day,HAUNTED_FISH_HOUSE) == 1);
    reload();
    day = before;
    CHECK(day_town(&day,&town));
    CHECK(halloween_claim_episode(&day) && !halloween_claim_episode(&day));
    CHECK(day.season.count == count+300 && prize_count(&day,HAUNTED_FISH_HOUSE) == 1);
    open_goal(H_FIVE);
    for (int i = 0; i < 5; ++i) {
        CHECK(day.season.done == i);
        sandwich(H_JENKINS_GUEST);
    }
    CHECK(prize_count(&day,FORTUNE_TABLE) == 1 && day.season.count == count+300);
    CHECK(halloween_scene(&day,0)->who == JENKINS_SPEAKER);
    show(H_SCARECROW);
    show(H_BOAT);
    CHECK(halloween_guest(&day,H_ANGLER_GUEST));
    show(H_GRAVE1);
    show(H_GRAVE2);
    show(H_SHIP);
    show(H_CAULDRON);
    open_goal(H_KEBOBS);
    for (int i = 0; i < 5; ++i) {
        CHECK(!halloween_start(&day,H_KEBOB));
        for (int j = 0; j < 4; ++j) make(KETCHUP);
        order(H_KEBOB);
        CHECK(!day.kitchen.stock[KETCHUP] && !halloween_collect(&day));
        if (!i) {
            FirstDay ready = day;
            CHECK(season_date(&day,LAST) == SEASON_SAME && !halloween_serve(&day,HAUNT_CASPER));
            no_visits();
            CHECK(halloween_collect(&day) && !halloween_collect(&day));
            CHECK(day.kitchen.xp == ready.kitchen.xp+18 && day.kitchen.coins == ready.kitchen.coins);
            day = ready;
        }
        serve_paid(HAUNT_CASPER+i,50,19);
        reload();
    }
    CHECK(strstr(halloween_scene(&day,1)->text,"November 1st"));
    open_goal(H_EXPIRY);
    season_earn(&day,SEASON_TOP);
    for (int i = 0; i < H_REWARDS; ++i) {
        if (!season_claimed(&day,i)) CHECK(season_claim(&day,i));
        CHECK(!season_claim(&day,i) && prize_count(&day,halloween_rewards[i].kind) == 1);
    }
    reload();
}

static void calendar(void)
{
    CHECK(season_date(&day,20261031) == SEASON_SAME && season_days_left(&day,20261031) == 2);
    CHECK(halloween_guest(&day,HAUNT_CASPER) && halloween_poltergeist(&day));
    CHECK(season_date(&day,20261101) == SEASON_SAME && day.season.goal == H_GOALS);
    CHECK(!halloween_guest(&day,HAUNT_CASPER) && !halloween_poltergeist(&day));
    CHECK(!halloween_start(&day,H_WOOD) && !season_task_open(&day,H_CREEP));
    CHECK(!day.halloween.shellac && !day.halloween.spackle && !day.halloween.rye && !day.halloween.order);
    reload();
    CHECK(season_date(&day,START) == SEASON_SAME && !halloween_poltergeist(&day));
    CHECK(season_date(&day,20261102) == SEASON_ENDED && day_town(&day,&town));
    CHECK(!day.season.placed && halloween_recipe(&day));
    CHECK(season_date(&day,20261031) == SEASON_SAME && !season_running(&day));
    int pieces = day_driftwood(&day);
    CHECK(season_date(&day,20261201) == SEASON_STARTED && day.season.id == SEASON_WINTER);
    reload();
    CHECK(halloween_recipe(&day) && !halloween_poltergeist(&day));
    CHECK(season_date(&day,20270107) == SEASON_ENDED);
    CHECK(season_date(&day,20271001) == SEASON_STARTED && day.season.goal == H_SITE);
    CHECK(!day.season.count && !day.season.claimed && halloween_recipe(&day));
    CHECK(outfit_owned(&day,OUTFIT_MUMMY) && day_driftwood(&day) == pieces);
    place();
    CHECK(day.season.goal == H_SUPPLIES && prize_count(&day,-1) == H_REWARDS+2);
    open_goal(H_SUPPLIES);
    CHECK(day_driftwood(&day) < 3);
    order(H_WOOD);
    CHECK(!day.season.done && day_driftwood(&day) == pieces+3);
    order(H_SHELLAC);
    order(H_SPACKLE);
    open_goal(H_COOK);
    order(H_RYE);
    open_goal(H_FIRST);
    CHECK(halloween_serve(&day,H_JENKINS_GUEST) && prize_count(&day,FORTUNE_TABLE) == 2);
    CHECK(season_date(&day,20261001) == SEASON_SAME && !halloween_serve(&day,H_JENKINS_GUEST));
    reload();
}

static void late_market(void)
{
    settle(false);
    CHECK(season_date(&day,START) == SEASON_STARTED);
    CHECK(halloween_scene(&day,5) == halloween_line(2000,5));
    build_market();
    reload();
    CHECK(halloween_scene(&day,0) == halloween_line(2000,0) && !halloween_scene(&day,6));
    summon();
    place();
    CHECK(day.season.goal == H_SUPPLIES);

    settle(false);
    CHECK(season_date(&day,START) == SEASON_STARTED);
    summon();
    place();
    CHECK(halloween_scene(&day,0) == halloween_line(2020,0));
    build_market();
    reload();
    CHECK(halloween_scene(&day,0) == halloween_line(2020,0) && !halloween_scene(&day,2));
    open_goal(H_PATCH);
    CHECK(!halloween_start(&day,H_SHELLAC) && !halloween_start(&day,H_WOOD));
    CHECK(day_finds_step(&day,&town,20*SIM_HZ) & (1<<FIND_WOOD));
    CHECK(day_find_claim(&day,FIND_WOOD,NULL) && !halloween_start(&day,H_SPACKLE));
    order(H_SHELLAC);
    day.halloween.shellac = 0;
    day.halloween.spackle = 2;
    CHECK(!day_valid(&day));
    day.halloween.shellac = 3;
    day.halloween.spackle = 0;
    order(H_SPACKLE);
    order(H_RYE);
    CHECK(!halloween_serve(&day,HAUNT_CASPER) && halloween_serve(&day,H_JENKINS_GUEST));
    CHECK(day.season.goal == H_PATCH && day.season.count == 10 && day.halloween.first);
    sandwich(HAUNT_GOOBER);
    CHECK(day.season.count == 40 && prize_count(&day,FORTUNE_TABLE) == 1);
    order(H_WOOD);
    CHECK(halloween_start(&day,H_SHELLAC));
    CHECK(season_date(&day,20261101) == SEASON_SAME && !day.halloween.order && !day.halloween.first);
    CHECK(!halloween_run(&day,INT_MAX) && !halloween_collect(&day));
    reload();
}

static void omissions(void)
{
    settle(false);
    CHECK(season_date(&day,START) == SEASON_STARTED);
    summon();
    place();
    while (prize_count(&day,-1) < PRIZE_LIMIT) CHECK(prize_win(&day,HOLIDAY_TREE));
    for (int g = H_PATCH; g <= H_HOUSE; ++g) open_goal(g);
    CHECK(day.season.goal == H_CLOCK && halloween_scene(&day,0) == halloween_line(2026,0));
    CHECK(halloween_scene(&day,3) == halloween_line(2046,0) && !halloween_scene(&day,7));
    FirstDay before = day;
    build_market();
    reload();
    CHECK(halloween_scene(&day,0) == halloween_line(2026,0));
    day = before;
    CHECK(day_town(&day,&town));
    open_goal(H_CLOCK);
    for (int g = H_SCARECROW; g <= H_CAULDRON; ++g) open_goal(g);
    CHECK(day.season.goal == H_EXPIRY && !halloween_scene(&day,0));
    build_market();
    reload();
    CHECK(!halloween_scene(&day,0));
    open_goal(H_EXPIRY);
    CHECK(season_date(&day,LAST) == SEASON_SAME && !halloween_claim_episode(&day));
    no_visits();
}

// Spending the last piece must leave the one-time tutorial completed, even
// after saving with an empty Pantry and buying another batch at the market.
static void empty_pantry(void)
{
    settle(true);
    begin();
    first();
    CHECK(day_finds_step(&day,&town,2*HOUR) & (1<<FIND_WOOD));
    day.finds.item[FIND_WOOD].amount = 2;
    CHECK(day_find_claim(&day,FIND_WOOD,NULL) && day_driftwood(&day) == 3);
    open_goal(H_CASPER);
    sandwich(HAUNT_CASPER);
    CHECK(day_driftwood(&day) == 0 && day.finds.driftwood == 6);
    CHECK(!(day_finds_step(&day,&town,20*SIM_HZ) & (1<<FIND_WOOD)));
    open_goal(H_SAUCE);
    order(H_WOOD);
    CHECK(day_driftwood(&day) == 3 && day.finds.driftwood == 9);
}

static void missing_and_full(void)
{
    settle(false);
    CHECK(season_date(&day,START) == SEASON_STARTED && halloween_scene(&day,0));
    summon();
    place();
    open_goal(H_PATCH);
    CHECK(!season_task_open(&day,H_EGYPTIAN) && !halloween_start(&day,H_CART));
    day.visits[SPONGEBOB] = 0;
    CHECK(season_task_start(&day,H_CREEP) && season_run(&day,HOUR));
    CHECK(season_task_claim(&day,SPONGEBOB,NULL) && day.season.count == 7);
    CHECK(season_date(&day,20261101) == SEASON_SAME && day.season.goal == H_GOALS);
    reload();
    settle(true);
    begin();
    first();
    while (prize_count(&day,-1) < PRIZE_LIMIT) CHECK(prize_win(&day,WITCH_CAULDRON));
    season_earn(&day,SEASON_TOP);
    CHECK(!season_claim(&day,HP_PATCH) && !season_claimed(&day,HP_PATCH));
    CHECK(season_date(&day,20261102) == SEASON_ENDED && day_town(&day,&town));
    CHECK(day.season.owed[SEASON_HALLOWEEN] == (1u<<H_REWARDS)-1);
    reload();
    CHECK(season_date(&day,20261201) == SEASON_STARTED);
    CHECK(day.season.owed[SEASON_HALLOWEEN] == (1u<<H_REWARDS)-1);
    reload();
    day.prizes[PRIZE_LIMIT-1] = (Prize){0};
    CHECK(season_date(&day,20261201) == SEASON_SAME && prize_count(&day,PUMPKIN_PATCH) == 1);
    CHECK(day.season.owed[SEASON_HALLOWEEN] == (1u<<H_REWARDS)-2);
    reload();
    settle(true);
    CHECK(season_date(&day,20261101) == SEASON_STARTED && day.season.goal == H_SITE);
    CHECK(!halloween_poltergeist(&day));
    place();
    CHECK(season_date(&day,START) == SEASON_SAME && !halloween_poltergeist(&day));
    reload();
}

static void table_debt(void)
{
    settle(true);
    begin();
    while (prize_count(&day,-1) < PRIZE_LIMIT) CHECK(prize_win(&day,WITCH_CAULDRON));
    for (int year = 0; year < 2; ++year) {
        if (!year) {
            open_goal(H_SUPPLIES);
            CHECK(day_finds_step(&day,&town,20*SIM_HZ) & (1<<FIND_WOOD));
            CHECK(day_find_claim(&day,FIND_WOOD,NULL));
        } else {
            CHECK(season_date(&day,20271001) == SEASON_STARTED);
            place();
            open_goal(H_SUPPLIES);
            order(H_WOOD);
        }
        order(H_SHELLAC);
        order(H_SPACKLE);
        open_goal(H_COOK);
        order(H_RYE);
        open_goal(H_FIRST);
        CHECK(halloween_serve(&day,H_JENKINS_GUEST) && !halloween_serve(&day,H_JENKINS_GUEST));
        CHECK(!prize_count(&day,FORTUNE_TABLE) && day.halloween.tables == year+1);
        reload();
        CHECK(season_date(&day,20261102+year*10000) == SEASON_ENDED && day_town(&day,&town));
        reload();
    }
    CHECK(season_date(&day,20271201) == SEASON_STARTED && day.season.id == SEASON_WINTER);
    for (int i = 1; i <= 2; ++i) {
        // Simulate removing one cauldron while keeping any delivered table.
        day.prizes[PRIZE_LIMIT-i] = day.prizes[PRIZE_LIMIT-1];
        day.prizes[PRIZE_LIMIT-1] = (Prize){0};
        CHECK(season_date(&day,20271201) == SEASON_SAME);
        CHECK(prize_count(&day,FORTUNE_TABLE) == i && day.halloween.tables == 2-i);
        reload();
    }
}

// Largest legal BBF1 on this branch: the last live track is number two.
static void save_bound(void)
{
    settle(true);
    day.kitchen.xp = 900;
    day.lots[CINEMA_LOT] = (Cell){15,16};
    CHECK(day_welcome_gene(&day));
    day.critic.done = 1;
    CHECK(day_town(&day,&town));
    CHECK(day_build(&day,&town,room(BILL_HOME))); // Force the full BBEF image.
    begin();
    first();
    open_goal(H_CASPER);
    sandwich(HAUNT_CASPER);
    open_goal(H_SAUCE);
    for (int i = 0; i < 5; ++i) sandwich(HAUNT_GOOBER);
    while (prize_count(&day,-1) < PRIZE_LIMIT) CHECK(prize_win(&day,WITCH_CAULDRON));
    day.season_kept.rides = 1;
    day.season.owed[SEASON_WINTER] = 1;
    season_earn(&day,SEASON_TOP);
    CHECK(season_date(&day,20261102) == SEASON_ENDED && day_town(&day,&town));
    reload();
    // Include all nine payment counters in the maximum as well.
    for (int i = 0; i < HALLOWEEN_PAYMENTS; ++i) day.halloween.owed[i] = 1;
    reload();
    uint8_t bytes[DAY_SAVE_BYTES];
    size_t size = day_encode(&day,bytes);
    CHECK(!memcmp(bytes+8,"BBEF",4));
    CHECK(!memcmp(bytes+size-60,"HALL",4) && bytes[size-56] == 48 && bytes[size-49] == 0x48);
    CHECK(size == DAY_IMAGE_BYTES+16+6*8+8+16+4+20*PRIZE_LIMIT+100+8+12+48);
    printf("Maximum Story image: %zu bytes (%zu optional, %d capacity), HALL 48+8\n",
           size,size-DAY_IMAGE_BYTES,DAY_PART_BYTES);
}

static void slots(void)
{
    static const char *const paths[SAVE_COUNT] = {"halloween-test.town1","halloween-test.town2","halloween-test.town3"};
    for (int i = 0; i < SAVE_COUNT; ++i) {
        path = paths[i];
        remove(path);
        settle(true);
        city = city_import(&day,11+i);
        CHECK(city && city_attach(city,&day) && day_town(&day,&town));
        CityQuote quote;
        CHECK(city_quote(city,(Cell){-1,i ? 1 : 0},&quote) && city_purchase(city,quote) && day_town(&day,&town));
        begin();
        CHECK(day.season.x < 0);
        int index = season_index(&day,&town);
        CHECK(index >= 0);
        Object rib = town.objects[index];
        for (int facing = 1; facing <= 3; ++facing) {
            FirstDay before = day;
            CHECK(city_check_story(city,&town,rib,index,facing) == PLACE_INVALID);
            CHECK(!day_move_facing(&day,&town,index,(Cell){rib.x,rib.y},facing));
            CHECK(!memcmp(&before,&day,sizeof day) && !town.flipped[index]);
            reload();
        }
        // On this edge the rotated footprint would fit, but the current
        // Story rebuild would put the third row outside the owned parcel.
        if (!i) {
            Object edge = {RIB_EYE,-5,7};
            for (int y = edge.y; y < edge.y+2; ++y)
                for (int x = edge.x; x < edge.x+3; ++x) {
                    Cell at = {x,y};
                    if (city_obstacle(city,at)) {
                        CHECK(city_clear(city,at,0));
                        day.outer_cleared = true;
                    }
                }
            CHECK(city_check_story(city,&town,edge,index,0) == PLACE_OUTSIDE);
            CHECK(city_check_story(city,&town,edge,index,1) == PLACE_INVALID);
            CHECK(!day_move_facing(&day,&town,index,(Cell){edge.x,edge.y},1));
            CHECK(day.season.x == rib.x && day.season.y == rib.y && city_validate_layout(city,&town));
            reload();
        }
        if (i) first();
        if (i == 2) {
            open_goal(H_CASPER);
            sandwich(HAUNT_CASPER);
        }
        Cell site = {day.season.x,day.season.y};
        CHECK(city_at(city,site) && season_date(&day,20261102) == SEASON_ENDED && day_town(&day,&town));
        reload();
        CHECK(!city_at(city,site));
        FirstDay summary;
        CHECK(city_slot_summary(&summary,path) && summary.season.over && halloween_recipe(&summary));
        city_free(city);
        city = NULL;
        CHECK(!remove(path));
    }
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static void refuse(uint8_t *data, size_t size)
{
    FirstDay keep = day;
    uint32_t hash = 2166136261u;
    for (size_t j = 0; j < size-4; ++j) hash = (hash ^ data[j])*16777619u;
    put32(data+size-4,hash);
    CHECK(!day_decode(&keep,data,size) && !memcmp(&keep,&day,sizeof day));
}

static void check_pesky(int spent, int count)
{
    uint8_t data[DAY_SAVE_BYTES];
    CHECK(day.halloween.spent == spent && day.season.count == count);
    reload();
    size_t size = day_encode(&day,data);
    CHECK(size >= 60 && !memcmp(data+size-60,"HALL",4) && data[size-56] == 48);
    // Recompute the checksum so only the gameplay checks can refuse it.
    put32(data+size-52+4,3);
    refuse(data,size);
    put32(data+size-52+4,spent-3);
    refuse(data,size);
    day.season.count = 159;
    CHECK(!day_valid(&day) && !day_encode(&day,data));
    day.season.count = count;
}

// At full Storage the short route can reach Pesky on exactly six Ryes.
// The untagged October save must still load before and after reading 2031.
static void pesky_balance(void)
{
    open_goal(H_TENT);
    CHECK(day.season.goal == H_PESKY && !day.season.told);
    CHECK(season_date(&day,20261031) == SEASON_SAME);
    check_pesky(18,160);
    open_goal(H_PESKY);
    check_pesky(18,160);
    uint8_t data[DAY_SAVE_BYTES];
    size_t size = day_encode(&day,data);
    CHECK(size >= 60 && !data[size-49]);
    CHECK(season_date(&day,LAST) == SEASON_SAME && day.halloween.pesky);
    check_pesky(18,160);
    CHECK(day_decode(&day,data,size) && day.season.told && day.season.goal == H_PESKY);

    // Two earlier Octobers: the house and XP can refer to the same
    // episode. Neither the old nor the new pickup fed one of the ghosts.
    Halloween *h = &day.halloween;
    h->recipe = 1;
    h->spent = 39;
    day.finds.driftwood = 40;
    h->owed[H_RYE] = 1;
    h->owed[0] = 1;
    check_pesky(39,160);
    h->owed[0] = 0;
    h->houses = 1;
    check_pesky(39,160);
    h->owed[0] = h->owed[H_WOOD] = 1;
    day.kitchen.xp = INT_MAX;
    CHECK(season_date(&day,20261031) == SEASON_SAME && !halloween_claim_episode(&day));
    check_pesky(39,160);
    day.kitchen.xp = 800000;
    order(H_WOOD);
    order(H_SHELLAC);
    order(H_SPACKLE);
    CHECK(halloween_start(&day,H_RYE) && halloween_run(&day,MINUTE));
    day.kitchen.xp = INT_MAX;
    check_pesky(42,160);
    CHECK(season_date(&day,LAST) == SEASON_SAME && h->pesky && h->order == H_RYE);
    check_pesky(42,160);
    CHECK(season_date(&day,LAST+1) == SEASON_ENDED && day.season.count == 310);
    CHECK(h->houses == 2 && h->owed[0] == 2 && h->owed[H_RYE] == 2 && h->owed[H_WOOD] == 1);
    reload();
    CHECK(season_date(&day,NEXT) == SEASON_STARTED && !day.season.count);
    reload();
    day.kitchen.xp = 800000;
    for (int i = 0; i < 2; ++i) {
        CHECK(season_date(&day,NEXT) == SEASON_SAME && !day.season.count);
        CHECK(day.kitchen.xp == 800251 && day_driftwood(&day) == 4);
        CHECK(!h->owed[0] && !h->owed[H_RYE] && !h->owed[H_WOOD] && h->houses == 2);
        reload();
    }
}

static void short_order(void)
{
    // No market when placing the site, but one by the time the ghosts
    // order. Simulate a full shelf so this route can skip the decorations.
    settle(false);
    CHECK(season_date(&day,START) == SEASON_STARTED);
    summon();
    place();
    while (prize_count(&day,-1) < PRIZE_LIMIT) CHECK(prize_win(&day,HOLIDAY_TREE));
    for (int g = H_PATCH; g <= H_HOUSE; ++g) open_goal(g);
    build_market();
    open_goal(H_CLOCK);
    open_goal(H_ROUND);
    CHECK(day_finds_step(&day,&town,20*SIM_HZ) & (1<<FIND_WOOD));
    CHECK(day_find_claim(&day,FIND_WOOD,NULL));
    order(H_SHELLAC);
    uint8_t data[DAY_SAVE_BYTES];
    size_t size = day_encode(&day,data);
    CHECK(size >= 60 && !memcmp(data+size-60,"HALL",4) && data[size-56] == 48);
    // Pre-fix untagged wire layout. Replace Shellac with Spackle.
    CHECK(!data[size-49]);
    put32(data+size-52+24,0);
    put32(data+size-52+28,2);
    refuse(data,size);
    order(H_SPACKLE);
    order(H_RYE);
    CHECK(!halloween_serve(&day,HAUNT_CASPER) && halloween_serve(&day,H_JENKINS_GUEST));
    CHECK(day.halloween.tables == 1 && !day.season.done);
    for (int i = HAUNT_CASPER; i <= HAUNT_GOOBER; ++i) sandwich(i);
    CHECK(day.season.goal == H_TENT);
    pesky_balance();
}

static void annual_limits(void)
{
    settle(true);
    begin();
    first();
    CHECK(season_date(&day,20261102) == SEASON_ENDED);
    // Exercise both halves of a tagged word at the outer calendar bound.
    enum { YEARS = 9999-1970+1 };
    day.season.opened = 99991001;
    day.halloween.spent = YEARS*6*3;
    day.finds.driftwood = day.halloween.spent;
    day.halloween.houses = day.halloween.owed[0] = day.halloween.owed[H_WOOD] = YEARS;
    reload();
    ++day.halloween.owed[0];
    CHECK(!day_valid(&day));
    --day.halloween.owed[0];
    day.halloween.owed[H_RYE] = 1;
    CHECK(!day_valid(&day));
    day.halloween.owed[H_RYE] = 0;
    day.kitchen.xp = 800000;
    for (int i = 0; i < 2; ++i) {
        CHECK(season_date(&day,99991102) == SEASON_SAME);
        CHECK(day.kitchen.xp == 800000+103*YEARS && day_driftwood(&day) == 3*YEARS);
        CHECK(!day.halloween.owed[0] && !day.halloween.owed[H_WOOD]);
        CHECK(day.halloween.houses+prize_count(&day,HAUNTED_FISH_HOUSE) == YEARS);
        reload();
    }
}

static void damaged(void)
{
    uint8_t data[DAY_SAVE_BYTES], image[DAY_IMAGE_BYTES], bad[DAY_SAVE_BYTES];
    settle(true);
    size_t size = day_encode(&day,data);
    CHECK(size && size == day_encode_image(&day,image) && !memcmp(data,image,size));
    begin();
    first();
    size = day_encode(&day,data);
    CHECK(size > 60 && !memcmp(data+size-60,"HALL",4));
    FirstDay keep;
    day_init(&keep);
    strcpy(keep.name,"keep");
    for (int i = -2; i < 12; ++i) {
        memcpy(bad,data,size);
        put32(bad+size-52+i*4,UINT32_MAX);
        refuse(bad,size);
    }
    CHECK(!day_decode(&keep,data,size-1));
    day.halloween.first = 0;
    CHECK(!day_valid(&day));
    day.halloween.first = 1;
    day.halloween.served = 1;
    CHECK(!day_valid(&day));
    day.halloween.served = 0;
    day.halloween.ticks = 1;
    CHECK(!day_valid(&day));
    day.halloween.ticks = 0;
    day.halloween.tables = 2;
    CHECK(!day_valid(&day));
    day.halloween.tables = 0;
    day.halloween.spent += 3;
    CHECK(!day_valid(&day));

    settle(false);
    CHECK(season_date(&day,19701001) == SEASON_STARTED);
    size = day_encode(&day,data);
    CHECK(size >= 60 && data[size-49] == 0x48);
    for (int i = 0; i < HALLOWEEN_PAYMENTS; ++i) {
        memcpy(bad,data,size);
        bad[size-52+(3+i)*4+2] = 1; // No earlier October could owe this.
        refuse(bad,size);
    }
    data[size-50] |= 4; // Unknown flag.
    refuse(data,size);
}

// Two visits a day. Make one sandwich per day, with Jenkins's second
// request taking priority. Restart the costume jobs on each visit.
// No direct currency grants. The time away pays only jobs actually started.
static void pace(void)
{
    settle(true);
    begin();
    first();
    int tenth = 0, last = 0;
    for (int visit = 0; visit < 62 && !last; ++visit) {
        int date = START+visit/2;
        int64_t now = (int64_t)(500000+visit/2*24+(visit%2 ? 19 : 9))*HOUR;
        day_elapsed(&day,now);
        CHECK(season_date(&day,date) == SEASON_SAME);
        for (int i = H_CREEP; i <= H_EGYPTIAN; ++i)
            season_task_claim(&day,halloween_tasks[i].who,NULL);
        bool meal = visit%2 == 0;
        for (int steps = 0; steps < H_GOALS; ++steps) {
            int goal = day.season.goal;
            if (season_untold(&day)) season_told(&day);
            if (goal != day.season.goal) continue;
            if (halloween_goals[goal].type == GOAL_PRIZE) {
                int prize = halloween_goals[goal].prize-1;
                if (!season_claimed(&day,prize) && !season_claim(&day,prize)) break;
                int kind = halloween_rewards[prize].kind;
                CHECK(prize_place(&day,&town,prize_count(&day,-1)-1,room(kind),0));
                if (goal != H_PATCH) CHECK(season_run(&day,1));
                CHECK(day.season.goal > goal);
            } else if (goal == H_SAUCE) {
                order(H_SPACKLE);
                order(H_SPICY_SAUCE);
            } else if (goal == H_BURGERS) {
                for (int j = 0; j < 5; ++j) make(BURGER);
            } else if (goal == H_SLASHER) {
                for (int j = 0; j < 5; ++j) CHECK(halloween_serve(&day,H_SLASHER_GUEST));
            } else if (goal == H_PESKY) {
                CHECK(halloween_claim_episode(&day));
            } else if (goal == H_KEBOBS) {
                for (int j = 0; j < 5; ++j) {
                    for (int k = 0; k < 4; ++k) make(KETCHUP);
                    order(H_KEBOB);
                    CHECK(halloween_serve(&day,HAUNT_CASPER+j));
                }
            } else if (meal && (goal == H_CASPER || goal == H_ROUND || goal == H_FIVE)) {
                sandwich(goal == H_FIVE ? H_JENKINS_GUEST : HAUNT_CASPER+day.season.done);
                meal = false;
            } else break;
        }
        if (meal && day.season.goal != H_ROUND && day.season.goal != H_FIVE)
            sandwich(HAUNT_CASPER);
        for (int i = H_CREEP; i <= H_EGYPTIAN; ++i) {
            day.visits[halloween_tasks[i].who] = 0;
            if (season_task_open(&day,i)) CHECK(season_task_start(&day,i));
        }
        if (!tenth && day.season.count >= halloween_rewards[halloween_track[9]].count) tenth = visit/2+1;
        if (day.season.count >= halloween_rewards[halloween_track[H_REWARDS-1]].count) last = visit/2+1;
        day.saved_at = now+10*MINUTE;
    }
    printf("Two visits per day: tenth on day %d, last on day %d\n",tenth,last);
    CHECK(tenth >= 8 && tenth <= 13 && last >= 17 && last <= 24);
}

// Every supplied line belongs to exactly one scene on the full route. The
// source order puts Jenkins's first serving after the ghost who mentions it.
static void scenes(void)
{
    const StoryLine *seen[77];
    int count = 0;
    settle(true);
    CHECK(season_date(&day,START) == SEASON_STARTED);
    for (int goal = 0; goal < H_GOALS; ++goal) {
        FirstDay at = day;
        at.season.goal = goal;
        at.season.placed = goal > H_SITE;
        at.halloween.first = goal > H_FIRST;
        const StoryLine *line;
        for (int i = 0; (line = halloween_scene(&at,i)); ++i) {
            CHECK(count < 77);
            for (int j = 0; j < count; ++j) CHECK(seen[j] != line);
            seen[count++] = line;
        }
    }
    CHECK(count == 77);
}

int main(void)
{
    int previous = 0;
    for (int i = 0; i < H_REWARDS; ++i) {
        int key = halloween_track[i];
        CHECK(key >= 0 && key < H_REWARDS && halloween_rewards[key].count > previous);
        previous = halloween_rewards[key].count;
    }
    // Dialogs.csv: DID and zero-based line within that conversation.
    static const int sacred[11][2] = {
        {2002,1}, {2004,0}, {2004,2}, {2005,0}, {2006,1}, {2008,0},
        {2008,1}, {2010,0}, {2010,2}, {2010,4}, {2012,0}
    };
    static const int moneygrubbing[3][2] = {{2000,4}, {2016,1}, {2022,1}};
    int lines = 0, books = 0, claws = 0;
    for (int did = 2000; did <= 2063; ++did) {
        const StoryLine *line;
        for (int i = 0; (line = halloween_line(did,i)); ++i) {
            if (line->portrait == PORTRAIT_SACRED_TEXT) {
                CHECK(books < 11 && did == sacred[books][0] && i == sacred[books][1]);
                CHECK(line->who == SPONGEBOB && line->face == FACE_NORMAL);
                ++books;
            } else if (line->portrait == PORTRAIT_KRABS_MONEYGRUBBING) {
                CHECK(claws < 3 && did == moneygrubbing[claws][0] && i == moneygrubbing[claws][1]);
                CHECK(line->who == KRABS && line->face == FACE_HAPPY);
                ++claws;
            } else CHECK(line->portrait == PORTRAIT_DEFAULT);
            ++lines;
        }
    }
    CHECK(lines == 77 && books == 11 && claws == 3 && !halloween_line(1999,0) && !halloween_line(2064,0));
    for (int scene = 0; scene < TALK_COUNT; ++scene) {
        const StoryLine *line;
        for (int i = 0; (line = story_line(scene,i)); ++i)
            CHECK(line->portrait == PORTRAIT_DEFAULT);
    }
    CHECK(strstr(halloween_line(2000,0)->text,"clean shaven") && halloween_line(2014,0));
    CHECK(halloween_line(2044,0)->who == SLASHER_SPEAKER && halloween_line(2058,0)->who == ANGLER_SPEAKER);
    CHECK(!halloween_poltergeist(NULL) && !halloween_start(NULL,H_CART));
    scenes();
    settle(true);
    begin();
    first();
    requests();
    CHECK(pickups_checked == (1<<H_ORDERS)-2);
    calendar();
    late_market();
    omissions();
    empty_pantry();
    missing_and_full();
    table_debt();
    save_bound();
    annual_limits();
    damaged();
    short_order();
    slots();
    pace();
    printf("Halloween: %d tasks, %d goals, %d rewards; %d kinds and %d residents\n",
           H_TASKS,H_GOALS,H_REWARDS,KIND_COUNT,RESIDENT_COUNT);
    return 0;
}
