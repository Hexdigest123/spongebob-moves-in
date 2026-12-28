/* HEX-95: rewards use the town's real recipe gates, capacity and save path. */
#include "core/day_codec.h"
#include "core/drops.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/quests.h"
#include "core/selling.h"
#include "editor.h"
#include "render/flyby.h"
#include "ui/widgets.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static FirstDay *const d = &game.day;
static const char path[] = "drops-test.town1";
static uint32_t samples[FOOD_COUNT-DROP_PART];

static void place(int kind)
{
    for (int y = 1; y < TOWN_SIZE; ++y)
        for (int x = 1; x < TOWN_SIZE; ++x) {
            Object object = {kind,x,y};
            if (day_check(d,&game.town,object,-1) != PLACE_OK) continue;
            CHECK(day_build(d,&game.town,object));
            return;
        }
    CHECK(false);
}

static void fixture(bool full, bool milestones)
{
    game_init(&game);
    game.mode = STORY;
    day_init(d);
    CHECK(day_town(d,&game.town) && day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 2000000;
    d->kitchen.stock[BURGER] = 4;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&game.town,(Object){BAKERY,20,9}));
    d->sectors = 0xffff;
    CHECK(day_clear(d,(Cell){26,9},0));
    CHECK(day_build(d,&game.town,(Object){MOAI,10,16}));
    if (full) {
        CHECK(day_build(d,&game.town,(Object){ROCK_HOME,15,21}));
        CHECK(day_build(d,&game.town,(Object){NET_STORE,12,6}));
        d->kitchen.xp = passport_xp(PASSPORT_LAST);
        const int sites[] = {BOATING_SCHOOL,PUFF_HOME,MUSEUM,MARKET,JUICE_BAR,APPLE_TREE,
                             LEMON_TREE,LIME_TREE,ORANGE_TREE,ICE_CREAM,FLOWER_SHOP,FLOWER_POT,
                             PERFUME_SHOP,JUDY_HOME,HARRY_HOME,TREEDOME,POLICE_STATION,
                             CHUM_BUCKET,CHUMINATOR};
        for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) place(sites[i]);
        if (milestones) {
            d->kelp_harvests = d->shakes_made = 2;
            d->lab_done = d->jelly_toast_made = d->chum_made = 1;
            place(KELPSHAKE);
        }
        d->croutons_made = 1;
        d->wishes[KRABS].served = d->wishes[SPONGEBOB].served = 1;
        d->learned[0] = recipes[CROUTONS].did;
        d->learned[1] = recipes[SEA_SIR_SALAD].did;
        CHECK(day_finds_step(d,&game.town,21*SIM_HZ) == 1<<FIND_WOOD);
        CHECK(day_find_claim(d,FIND_WOOD,NULL));
    }
    CHECK(day_valid(d));
    story_neighbors(&game);
}

static void setup(bool full) { fixture(full,true); }

static void million(const char *label, bool full)
{
    const int expected[] = {500000,320000,100000,70000,10000};
    DropTable table = drop_table(d);
    int totals[DROP_GROUPS] = {0}, seen[FOOD_COUNT-DROP_PART] = {0};
    uint32_t seed = 794163;
    for (int i = 0; i < 1000000; ++i) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        int item = drop_roll(&table,seed);
        CHECK(item >= DROP_PART && item < FOOD_COUNT);
        ++totals[drop_group(item)];
        ++seen[item-DROP_PART];
        samples[item-DROP_PART] = seed;
    }
    printf("%s: ",label);
    for (int k = 0; k < DROP_GROUPS; ++k) {
        printf(" %d",totals[k]);
        CHECK(abs(totals[k]-expected[k]) < 5*sqrt(expected[k]));
    }
    printf(" (tomatoes %d, Krabby Patties %d)\n",seen[TOMATO-DROP_PART],seen[BURGER-DROP_PART]);
    CHECK(seen[TOMATO-DROP_PART] > 5*seen[BURGER-DROP_PART]);
    for (int item = DROP_PART; item < FOOD_COUNT; ++item) {
        int n = seen[item-DROP_PART];
        // Future recipes with separate unlocks may not be learned in this fixture.
        bool expected_here = full ? item <= CAPSIZE || day_recipe(d,item) :
                                    item == DROP_COINS || (item >= LETTUCE && item <= TOAST);
        if (expected_here && !n) fprintf(stderr,"Missing %s\n",drop_name(item));
        CHECK((n != 0) == expected_here);
        if (!n) continue;
        int k = drop_group(item);
        double mean = (double)expected[k]/table.count[k];
        CHECK(fabs(n-mean) < 6*sqrt(mean));
    }
    if (full && !game.city) {
        for (int k = 0; k < DROP_GROUPS; ++k) {
            for (int i = 0; i < table.count[k]; ++i) {
                int item = table.items[k][i];
                printf("%s%s (%d)",i ? ", " : "",drop_name(item),
                       item == DROP_PART ? 10 : sale_unit_price(item));
            }
            puts("");
        }
    }
}

static int balance(int item)
{
    return item == DROP_COINS ? d->kitchen.coins : item == DROP_PART ? d->robot_parts :
           item == DROP_WOOD ? d->finds.driftwood : d->kitchen.stock[item];
}

static void reload(void)
{
    if (game.city) {
        CHECK(city_slot_update(game.city,path));
        city_free(game.city);
        game.city = NULL;
        CHECK(city_slot_load(&game.city,path,7) && city_attach(game.city,d));
    } else {
        uint8_t bytes[DAY_SAVE_BYTES];
        size_t n = day_encode(d,bytes);
        CHECK(n && day_decode(d,bytes,n));
    }
    CHECK(day_valid(d) && day_town(d,&game.town));
}

static void each_item(void)
{
    for (int item = DROP_PART; item < FOOD_COUNT; ++item) {
        if (item >= 0 && !day_recipe(d,item)) continue;
        int before = balance(item), id = item-DROP_PART+1;
        unsigned random = d->random;
        int xp = d->kitchen.xp, jelly = d->jelly;
        FirstDay old = *d;
        CHECK(drop_offer(d,&game.town,game.city,(Cell){17,18},id,samples[item-DROP_PART]));
        CHECK(!drop_offer(d,&game.town,game.city,(Cell){15,18},id,0));
        reload();
        CHECK(drop_count(d) == 1 && d->drops[0].id == id && d->drops[0].item == item);
        int paid;
        CHECK(drop_claim(d,game.city,id,&paid) && item == paid);
        reload();
        CHECK(!drop_count(d) && !drop_claim(d,game.city,id,NULL));
        CHECK(balance(item) == before+(item == DROP_COINS ? DROP_VALUE : 1));
        CHECK(xp == d->kitchen.xp && jelly == d->jelly && random == d->random);
        CHECK(d->harvests == old.harvests && d->lab_done == old.lab_done &&
              d->kelp_harvests == old.kelp_harvests && d->shakes_made == old.shakes_made &&
              d->croutons_made == old.croutons_made && d->salads_made == old.salads_made &&
              d->chum_made == old.chum_made && d->jelly_toast_made == old.jelly_toast_made);
    }
}

static void put(uint8_t *p, uint32_t value)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(value>>(8*i));
}

static void damaged(void)
{
    setup(false);
    uint8_t bytes[DAY_SAVE_BYTES], copy[DAY_SAVE_BYTES];
    size_t before = day_encode(d,bytes);
    CHECK(before && day_encode_image(d,copy) == before && !memcmp(copy,bytes,before));
    CHECK(drop_offer(d,&game.town,NULL,(Cell){10,15},31,0));
    CHECK(drop_offer(d,&game.town,NULL,(Cell){10,15},32,0));
    size_t size = day_encode(d,bytes);
    CHECK(size == before+84 && !memcmp(bytes,"BBF1",4) && !memcmp(bytes+before+12,"DROP",4));
    FirstDay old = *d;
    for (size_t i = before+12; i < size; ++i) {
        memcpy(copy,bytes,size);
        copy[i] ^= 1;
        CHECK(!day_decode(d,copy,size) && !memcmp(&old,d,sizeof old));
    }
    const int damage[][2] = {{0,-1},{4,-8},{4,FOOD_COUNT},{4,SEA_FLOWER},{8,INT_MAX},
                             {12,INT_MIN},{16,2},{20,31},{40,0},{44,1}};
    for (size_t i = 0; i < sizeof damage/sizeof *damage; ++i) {
        memcpy(copy,bytes,size);
        uint8_t *slots = copy+before+20;
        if (damage[i][0] == 40) memcpy(slots+28,slots+8,8); // coincident tiles
        else put(slots+damage[i][0],damage[i][1]);
        uint32_t hash = 2166136261u;
        for (size_t j = 0; j < size-4; ++j) hash = (hash^copy[j])*16777619u;
        put(copy+size-4,hash);
        CHECK(!day_decode(d,copy,size) && !memcmp(&old,d,sizeof old));
    }
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(copy,1,size,f) == size && !fclose(f));
    CHECK(day_read_file(d,path) == STORY_UNREADABLE && !day_save_slot(d,path,true));
    CHECK(!city_slot_load(&game.city,path,1) && !game.city);
    f = fopen(path,"rb");
    CHECK(f && fread(bytes,1,sizeof bytes,f) == size && !fclose(f) && !memcmp(bytes,copy,size));
    CHECK(!remove(path));
    CHECK(drop_claim(d,NULL,31,NULL) && drop_claim(d,NULL,32,NULL));
    d->kitchen.coins -= 2*DROP_VALUE;
    CHECK(day_encode(d,bytes) == before && day_encode_image(d,copy) == before && !memcmp(copy,bytes,before));
}

static void other_parts(void)
{
    setup(true);
    place(CINEMA);
    CHECK(day_welcome_gene(d) && day_critic_start(d) && day_critic_arrive(d));
    CHECK(outfit_earn(d,OUTFIT_TUXEDO) && outfit_wear(d,SQUIDWARD,OUTFIT_TUXEDO));
    uint8_t before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    size_t size = day_encode(d,before);
    CHECK(size >= 44 && !memcmp(before+size-44,"OUTF",4) && !memcmp(before+size-28,"CRIT",4));
    CHECK(drop_offer(d,&game.town,NULL,(Cell){22,18},40,0));
    CHECK(day_encode(d,after) == size+68 && !memcmp(after+size-4,"DROP",4));
    reload();
    CHECK(outfit_worn(d,SQUIDWARD) == OUTFIT_TUXEDO && d->critic.phase == CRITIC_LOOKING);
    CHECK(drop_claim(d,NULL,40,NULL));
    d->kitchen.coins -= DROP_VALUE;
    CHECK(day_encode(d,after) == size && !memcmp(before,after,size));
}

static void limits(void)
{
    setup(true);
    int paid;
    Cell at = {19,18};
    int limit = day_stock_limit(d,TOMATO);
    d->kitchen.stock[TOMATO] = limit;
    CHECK(drop_offer(d,&game.town,NULL,at,1,samples[TOMATO-DROP_PART]) && d->drops[0].item == DROP_COINS);
    --d->kitchen.stock[TOMATO];
    CHECK(drop_offer(d,&game.town,NULL,at,2,samples[TOMATO-DROP_PART]) && d->drops[1].item == TOMATO);
    d->lab_done = d->robot_parts = PARTS_LIMIT-1;
    d->lab_ticks = -1;
    CHECK(drop_offer(d,&game.town,NULL,at,3,samples[DROP_PART-DROP_PART]) && d->drops[2].item == DROP_COINS);
    CHECK(!drop_offer(d,&game.town,NULL,at,4,0));
    CHECK(drop_claim(d,NULL,1,&paid) && paid == DROP_COINS);
    ++d->kitchen.stock[TOMATO];
    d->kitchen.coins = INT_MAX;
    CHECK(!drop_claim(d,NULL,2,NULL) && drop_count(d) == 2);
    d->kitchen.coins -= DROP_VALUE;
    CHECK(drop_claim(d,NULL,2,&paid) && paid == DROP_COINS && d->kitchen.coins == INT_MAX);
    CHECK(d->kitchen.stock[TOMATO] == limit);
    DropTable empty = {0};
    for (int i = 0; i < 100; ++i)
        CHECK(drop_roll(&empty,(uint32_t)(UINT32_MAX/100*i)) == DROP_COINS);

    setup(true);
    CHECK(d->kelp_harvests == 2 && !d->kitchen.stock[FOOD_KELP]);
    for (int i = 1; i <= 3; ++i) {
        CHECK(drop_offer(d,&game.town,NULL,at,i,samples[FOOD_KELP-DROP_PART]));
        CHECK(drop_claim(d,NULL,i,&paid) && paid == FOOD_KELP);
        reload();
        CHECK(d->kelp_harvests == 2 && d->supply.kelp == i);
    }
    CHECK(day_start(d,job_slot(SHAKE_BAR,0),KELP_SHAKE));
    CHECK(drop_offer(d,&game.town,NULL,at,4,samples[KELP_FRIES-DROP_PART]));
    CHECK(drop_claim(d,NULL,4,&paid) && paid == KELP_FRIES);
    reload();
    CHECK(d->kelp_harvests == 2 && d->shakes_made == 2 && d->supply.fries == 1);
    CHECK(drop_offer(d,&game.town,NULL,at,5,samples[KELP_SHAKE-DROP_PART]));
    CHECK(drop_claim(d,NULL,5,&paid) && paid == KELP_SHAKE);
    reload();
    CHECK(d->kelp_harvests == 2 && d->shakes_made == 2 && day_sell(d,KELP_SHAKE,1));
    CHECK(drop_offer(d,&game.town,NULL,at,6,samples[KELP_SHAKE-DROP_PART]));
    CHECK(drop_claim(d,NULL,6,&paid) && paid == KELP_SHAKE);
    reload();
    CHECK(d->kelp_harvests == 2 && d->shakes_made == 2 && d->supply.shakes == 2);
}

static bool offered(int item)
{
    DropTable t = drop_table(d);
    int k = drop_group(item);
    for (int i = 0; i < t.count[k]; ++i)
        if (t.items[k][i] == item) return true;
    return false;
}

// Simulate the old writer's already rolled item. Neither a change in the
// table nor a missing first collection should change what the player sees.
static void waiting(int item)
{
    CHECK(drop_offer(d,&game.town,NULL,(Cell){15,18},16,0));
    d->drops[0].item = item;
    reload();
    int paid, before = balance(item), xp = d->kitchen.xp;
    CHECK(drop_claim(d,NULL,16,&paid) && paid == item);
    reload();
    CHECK(balance(item) == before+1 && xp == d->kitchen.xp && !drop_claim(d,NULL,16,NULL));
}

static void make(int item)
{
    int slot = job_slot(recipes[item].station,0);
    CHECK(day_start(d,slot,item));
    day_step(d,day_recipe_ticks(d,item));
    CHECK(day_collect(d,slot));
    reload();
}

// Choose a real roll in this town's current table, then collect through
// Town finds. The complete save must match one extra unit of stock.
static void pickup(int food)
{
    CHECK(offered(food) && !drop_count(d));
    DropTable table = drop_table(d);
    uint32_t roll = 0;
    for (unsigned i = 1; i < 20000 && drop_roll(&table,roll) != food; ++i)
        roll = i*(UINT32_MAX/20000);
    CHECK(drop_roll(&table,roll) == food);
    FirstDay expected = *d;
    ++expected.kitchen.stock[food];
    if (food == KELP_SHAKE) ++expected.supply.shakes;
    CHECK(drop_offer(d,&game.town,NULL,(Cell){17,18},2000007,roll));
    reload();
    CHECK(d->drops[0].item == food);
    editor_action(&game,(Action){ACT_FINDS,0});
    CHECK(game.panel == FINDS_PANEL);
    editor_action(&game,(Action){ACT_CLAIM_FIND,-2000007});
    reload();
    CHECK(!drop_count(d) && !drop_claim(d,NULL,2000007,NULL));
    uint8_t before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    size_t n = day_encode(&expected,before);
    CHECK(n && day_encode(d,after) == n && !memcmp(before,after,n));
}

static void toast_lesson(void)
{
    setup(false);
    CHECK(day_quest_claim(d,BAKERY_FIRST,NULL));
    CHECK(d->wishes[KRABS].food == BURGER && day_deliver(d,KRABS,0,NULL));
    day_step(d,d->wishes[KRABS].wait);
    CHECK(d->wishes[KRABS].food == TOAST && !balance(TOAST));
    int xp = d->kitchen.xp, served = day_fulfilled(d);
    pickup(TOAST);
    CHECK(balance(TOAST) == 1 && d->kitchen.xp == xp && day_fulfilled(d) == served);
    CHECK(!game.discovery_ticks && !day_recipe(d,CROUTONS) && !offered(CROUTONS));
    CHECK(!bakery_goal_met(d,1) && !day_quest_claim(d,BAKERY_FIRST+1,NULL));

    editor_action(&game,(Action){ACT_MEAL,TOAST});
    CHECK(game.drag_food == TOAST);
    story_drop(&game,KRABS);
    CHECK(game.discovery_ticks && game.discovery == CROUTONS);
    reload();
    CHECK(!balance(TOAST) && day_fulfilled(d) == served+1 && d->wishes[KRABS].served == 2);
    CHECK(day_recipe(d,CROUTONS) && offered(CROUTONS) && bakery_ready(d,1));
    Payout paid;
    CHECK(!day_deliver(d,KRABS,1,NULL) && day_quest_claim(d,BAKERY_FIRST+1,&paid));
    CHECK(paid.coins == 25 && paid.xp == 15 && !paid.jelly);
    reload();
    CHECK(!day_quest_claim(d,BAKERY_FIRST+1,NULL));
    pickup(CROUTONS);
    CHECK(!d->croutons_made && !bakery_goal_met(d,2));
    pickup(TOAST);
    make(CROUTONS);
    CHECK(d->croutons_made == 1 && balance(CROUTONS) == 9 && bakery_ready(d,2));
    pickup(SALAD);
    CHECK(day_deliver(d,SPONGEBOB,0,NULL));
    day_step(d,d->wishes[SPONGEBOB].wait);
    pickup(TOAST);
    CHECK(!day_recipe(d,SEA_SIR_SALAD) && d->wishes[SPONGEBOB].food == TOAST);
    CHECK(day_deliver(d,SPONGEBOB,1,NULL));
    reload();
    CHECK(day_recipe(d,SEA_SIR_SALAD) && bakery_goal_met(d,3) && !d->salads_made);
}

// Sell the only unit before replenishing, or sell one from mixed stock.
// In either case both orders leave the very same save and lesson.
static void toast_sale(bool mixed)
{
    uint8_t first[DAY_SAVE_BYTES], second[DAY_SAVE_BYTES];
    size_t n = 0;
    for (int street = 0; street <= 1; ++street) {
        setup(false);
        CHECK(day_deliver(d,KRABS,0,NULL));
        day_step(d,d->wishes[KRABS].wait);
        CHECK(d->wishes[KRABS].food == TOAST && !balance(TOAST));
        for (int i = 0; i < 2; ++i) {
            if (i == street) pickup(TOAST);
            else make(TOAST);
            CHECK(balance(TOAST) == 1+(mixed && i) && !day_recipe(d,CROUTONS));
            if (i == mixed) {
                CHECK(day_sell(d,TOAST,1));
                reload();
                if (!mixed) CHECK(!balance(TOAST) && !day_deliver(d,KRABS,1,NULL));
            }
        }
        CHECK(balance(TOAST) == 1 && !day_recipe(d,CROUTONS));
        if (!street) n = day_encode(d,first);
        else CHECK(n && day_encode(d,second) == n && !memcmp(first,second,n));
        CHECK(day_deliver(d,KRABS,1,NULL));
        reload();
        CHECK(day_recipe(d,CROUTONS) && !balance(TOAST) && !d->croutons_made);
    }
}

static void two_wishes(void)
{
    setup(false);
    place(ROCK_HOME);
    place(HAMMOCK);
    CHECK(day_quest_claim(d,6,NULL) && day_quest_claim(d,7,NULL));
    int served = day_fulfilled(d);
    for (int i = 0; i < 2; ++i) {
        day_step(d,d->wishes[SQUIDWARD].wait);
        int meal = d->wishes[SQUIDWARD].food;
        CHECK(!balance(meal));
        pickup(meal);
        CHECK(quest_progress(d,8) == i && !day_quest_claim(d,8,NULL));
        CHECK(day_deliver(d,SQUIDWARD,i,NULL));
        reload();
        CHECK(!balance(meal) && quest_progress(d,8) == i+1 && day_fulfilled(d) == served+i+1);
        CHECK(!day_deliver(d,SQUIDWARD,i,NULL));
    }
    CHECK(day_quest_claim(d,8,NULL));
    reload();
    CHECK(day_unlocked(d,SQUILLIAM_LOT) && !day_quest_claim(d,8,NULL));
}

static void tastings(void)
{
    fixture(true,false);
    make(FOOD_KELP);
    place(KELPSHAKE);
    make(KELP_SHAKE);
    make(FOOD_KELP);
    make(KELP_SHAKE);
    CHECK(day_sell(d,KELP_SHAKE,2));
    reload();
    pickup(KELP_SHAKE);
    pickup(KELP_SHAKE);
    CHECK(d->shakes_made == 2 && d->kelp_harvests == 2 && !d->shakes_served);
    for (int i = 0; i < 2; ++i) {
        day_step(d,d->wishes[DAVE].wait);
        d->wishes[DAVE].food = KELP_SHAKE;
        CHECK(day_deliver(d,DAVE,d->wishes[DAVE].served,NULL));
        reload();
        CHECK(d->shakes_served == i+1 && !day_kelp_ready(d));
    }
    day_step(d,FUR_TICKS);
    Payout paid;
    CHECK(day_kelp_claim(d,&paid) && !day_kelp_claim(d,NULL));
    CHECK(paid.coins == 100 && paid.xp == 25 && paid.jelly == 1);

    CHECK(day_lab_start(d) && day_step(d,LAB_TICKS) && day_lab_claim(d,NULL));
    CHECK(day_lab_sell(d) && day_work_start(d,PLANKTON) && day_work_enter(d,PLANKTON));
    CHECK(day_step(d,DRUM_TICKS) && day_work_claim(d,PLANKTON,NULL));
    pickup(CHUM_PATTY);
    pickup(BUN);
    make(CHUM_BURGER);
    CHECK(day_sell(d,CHUM_BURGER,1));
    reload();
    pickup(CHUM_BURGER);
    CHECK(d->lab_done == 1 && d->chum_made && !d->chum_served && !day_unlocked(d,WORKSHOP_LOT));
    d->wishes[PLANKTON].food = CHUM_BURGER;
    CHECK(day_deliver(d,PLANKTON,0,NULL));
    reload();
    CHECK(d->chum_served && day_unlocked(d,WORKSHOP_LOT) && !balance(CHUM_BURGER));
}

static void milestones(void)
{
    setup(false);
    place(ROCK_HOME);
    place(NET_STORE);
    place(BUBBLE_STAND);
    d->kitchen.xp = passport_xp(13);
    CHECK(day_quest_claim(d,12,NULL));
    int slots = day_slots(d,HOME_KITCHEN);
    CHECK(!offered(JELLIED_TOAST));
    waiting(JELLIED_TOAST);
    CHECK(!offered(JELLIED_TOAST) && !offered(JELLY_PATTY) && !day_recipe(d,JELLY_PATTY));
    CHECK(!day_quest_claim(d,13,NULL) && !passport_claim(d,13,NULL) && day_slots(d,HOME_KITCHEN) == slots);
    uint8_t bytes[DAY_SAVE_BYTES];
    size_t n = day_encode(d,bytes);
    CHECK(n > 40 && !memcmp(bytes+n-28,"SUPL",4));
    CHECK(!day_decode(d,bytes+8,n-40)); // the bare image cannot justify the inventory
    bytes[n-5] = 1;
    uint32_t hash = 2166136261u;
    for (size_t j = 0; j < n-4; ++j) hash = (hash^bytes[j])*16777619u;
    put(bytes+n-4,hash);
    CHECK(!day_decode(d,bytes,n));
    CHECK(day_sell(d,JELLIED_TOAST,1));
    waiting(JELLIED_TOAST);
    d->wishes[SPONGEBOB].food = JELLIED_TOAST;
    CHECK(day_deliver(d,SPONGEBOB,0,NULL));
    reload();
    CHECK(d->wishes[SPONGEBOB].served == 1 && !d->jelly_toast_made && !day_recipe(d,JELLY_PATTY));
    CHECK(!day_quest_claim(d,13,NULL) && !passport_claim(d,13,NULL));
    ++d->jelly;
    pickup(TOAST);
    make(JELLIED_TOAST);
    CHECK(day_slots(d,HOME_KITCHEN) == slots+1 && offered(JELLY_PATTY) && offered(JELLIED_TOAST));
    CHECK(!d->supply.toast && day_quest_claim(d,13,NULL) && passport_claim(d,13,NULL));
    reload();

    fixture(true,false);
    CHECK(!offered(FOOD_KELP) && !offered(KELP_FRIES) && !offered(CHUM_BURGER) && !offered(DROP_PART));
    waiting(FOOD_KELP);
    waiting(KELP_FRIES);
    CHECK(!d->kelp_harvests && !day_unlocked(d,KELPSHAKE_LOT));
    CHECK(day_sell(d,KELP_FRIES,1));
    make(FOOD_KELP);
    CHECK(d->kelp_harvests == 1 && offered(FOOD_KELP) && offered(KELP_FRIES));
    place(KELPSHAKE);
    waiting(KELP_SHAKE);
    waiting(KELP_SHAKE);
    CHECK(!d->shakes_made && !offered(KELP_SHAKE));
    for (int i = 0; i < 2; ++i) {
        day_advance(d,d->wishes[DAVE].wait,false);
        d->wishes[DAVE].food = KELP_SHAKE;
        CHECK(day_deliver(d,DAVE,d->wishes[DAVE].served,NULL));
        reload();
    }
    day_advance(d,FUR_TICKS,false);
    CHECK(!day_kelp_ready(d) && !d->shakes_made && d->shakes_served == 2);
    make(KELP_SHAKE);
    CHECK(!offered(KELP_SHAKE) && !day_kelp_ready(d));
    make(FOOD_KELP);
    make(KELP_SHAKE);
    CHECK(offered(KELP_SHAKE) && day_kelp_ready(d));

    waiting(DROP_PART);
    CHECK(!d->lab_done && !offered(DROP_PART) && day_lab_sell(d));
    reload();
    CHECK(!d->supply.parts && day_lab_start(d));
    day_step(d,LAB_TICKS);
    CHECK(day_lab_claim(d,NULL) && d->lab_done == 1 && offered(DROP_PART));
    waiting(CHUM_BURGER);
    CHECK(!d->chum_made && !offered(CHUM_BURGER));
    d->wishes[PLANKTON].food = CHUM_BURGER;
    CHECK(day_deliver(d,PLANKTON,0,NULL));
    reload();
    CHECK(!d->chum_made && !d->chum_served && !day_unlocked(d,WORKSHOP_LOT));
    ++d->kitchen.stock[CHUM_PATTY];
    ++d->kitchen.stock[BUN];
    make(CHUM_BURGER);
    CHECK(offered(CHUM_BURGER) && d->chum_made && !d->supply.chum);
    waiting(APPLE_JUICE);
    CHECK(passport_claim(d,15,NULL) && day_sell(d,APPLE_JUICE,1));
    reload();
}

static Action hit(float x, float y)
{
    game.pointer = (Vector2){x,y};
    return menus(&game,&art,false);
}

static void slots(void)
{
    setup(true);
    CHECK(day_save_slot(d,path,true) && city_slot_load(&game.city,path,7) && city_attach(game.city,d));
    CityQuote q;
    CHECK(city_quote(game.city,(Cell){-1,1},&q) && city_purchase(game.city,q));
    million("City",true);
    each_item();
    Cell at = {-5,12};
    for (int i = 0; i < DROP_LIMIT; ++i) {
        CHECK(drop_offer(d,&game.town,game.city,at,100+i,0));
        reload();
        CHECK(drop_count(d) == i+1 && d->drops[i].at.x < 0);
    }
    FirstDay other = *d;
    CHECK(!drop_claim(&other,game.city,102,NULL));
    int coins = d->kitchen.coins;
    game.sky_ticks = DAYLIGHT_TICKS;
    game.day.saved_at = DAYLIGHT_TICKS;
    flyby_tick(&game);
    CHECK(!game.flyby.ticks);
    editor_action(&game,(Action){ACT_FINDS,0});
    CHECK(game.panel == FINDS_PANEL);
    Action button = hit(590,611);
    CHECK(button.type == ACT_LOCATE_FIND && button.value == -101);
    editor_action(&game,button);
    CHECK(game.panel == NO_PANEL);
    Rectangle box = drop_box(&game,1);
    Action click = hit(box.x+box.width/2,box.y+box.height/2);
    CHECK(click.type == ACT_CLAIM_FIND && click.value == -101);
    editor_action(&game,click);
    CHECK(d->kitchen.coins == coins+10 && drop_slot(d,102) == 2);
    reload();
    CHECK(drop_offer(d,&game.town,game.city,at,103,0));
    editor_action(&game,click);
    CHECK(d->kitchen.coins == coins+10 && drop_slot(d,103) == 1);
    editor_action(&game,(Action){ACT_FINDS,0});
    button = hit(950,611);
    CHECK(button.type == ACT_CLAIM_FIND && button.value == -102);
    editor_action(&game,button);
    CHECK(d->kitchen.coins == coins+20 && drop_count(d) == 2);
    reload();
    CHECK(drop_slot(d,100) == 0 && drop_slot(d,103) == 1);
    // Cover a pickup west of the original map. The building now requires a
    // signed layout too. Reindex before looking for the closest free cell.
    Cell under = d->drops[1].at;
    Object sign = {SIGN,under.x,under.y};
    CHECK(under.x < 0 && city_check_story(game.city,&game.town,sign,-1,0) == PLACE_OK);
    CHECK(city_begin_build(game.city,d,&game.town,sign,0) && story_layout_changed(&game,SIGN));
    CHECK(city_at(game.city,under) && !city_at(game.city,d->drops[1].at));
    Cell moved = d->drops[1].at;
    CHECK(moved.x != under.x || moved.y != under.y);
    reload();
    CHECK(d->drops[1].at.x == moved.x && d->drops[1].at.y == moved.y && d->drops[1].id == 103);
    CHECK(drop_claim(d,game.city,103,NULL) && drop_claim(d,game.city,100,NULL));
    reload();
    CHECK(!drop_count(d));
    city_free(game.city);
    game.city = NULL;
    CHECK(!remove(path));
}

static void relocation(void)
{
    setup(false);
    Cell at = {29,28};
    CHECK(drop_offer(d,&game.town,NULL,at,641,0));
    at = d->drops[0].at;
    CHECK(day_build(d,&game.town,(Object){SIGN,at.x,at.y}));
    CHECK(story_layout_changed(&game,SIGN));
    StreetDrop a = d->drops[0];
    CHECK(a.id == 641 && abs(at.x-a.at.x)+abs(at.y-a.at.y) == 1);
    reload();
    int sectors = d->sectors;
    d->sectors = 0;
    CHECK(!drop_offer(d,&game.town,NULL,at,642,0));
    CHECK(drops_resettle(d,&game.town,NULL) && d->drops[0].stored && !drop_box(&game,0).width);
    d->sectors = sectors;
    CHECK(drops_resettle(d,&game.town,NULL) && !d->drops[0].stored);
    CHECK(drop_claim(d,NULL,641,NULL) && day_valid(d));
}

int main(void)
{
    remove(path);
    CHECK(drop_group(DROP_COINS) == DROP_MONEY && drop_group(TOMATO) == DROP_RAW);
    CHECK(drop_group(KETCHUP) == DROP_INGREDIENT && drop_group(SALAD) == DROP_SIMPLE);
    CHECK(drop_group(BURGER) == DROP_SPECIAL && drop_group(JELLIED_TOAST) == DROP_SPECIAL);
    CHECK(drop_group(APPLE_JUICE) == DROP_INGREDIENT && drop_group(SPONGE_CAKE) == DROP_INGREDIENT);
    CHECK(drop_group(SEA_SALT) == DROP_SIMPLE);
    CHECK(drop_group(BANANA_ICE) == (wish_food(BANANA_ICE) ? DROP_SPECIAL : DROP_INGREDIENT));
    setup(false);
    million("Young",false);
    setup(true);
    million("Full",true);
    each_item();
    damaged();
    other_parts();
    limits();
    milestones();
    toast_lesson();
    toast_sale(false);
    toast_sale(true);
    two_wishes();
    tastings();
    slots();
    relocation();
    puts("Street pickups passed.");
    return 0;
}
