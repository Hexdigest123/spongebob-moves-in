#include "editor.h"
#include "ui/widgets.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/quests.h"
#include "core/selling.h"
#include "core/talk.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void press(int x, int y, ActionType type, int value)
{
    game.pointer = (Vector2){x,y};
    Action hit = menus(&game,&art,false);
    if (hit.type != type || hit.value != value)
        fprintf(stderr,"At %d,%d: got %d:%d, wanted %d:%d\n",x,y,hit.type,hit.value,type,value);
    CHECK(hit.type == type && hit.value == value);
    editor_action(&game,hit);
}

static void reload(void)
{
    const char *path = "gifts-test.town";
    FirstDay before = game.day, restored;
    CHECK(day_save(&before,path));
    FILE *f = fopen(path,"rb");
    unsigned char data[6400];
    CHECK(f && fread(data,1,sizeof data,f) == 6399 && !memcmp(data,"BBE7",4) && !fclose(f));
    CHECK(day_load(&restored,path) && day_valid(&restored));
    CHECK(!memcmp(&restored.kitchen,&before.kitchen,sizeof before.kitchen));
    CHECK(!memcmp(restored.lots,before.lots,sizeof before.lots));
    CHECK(!memcmp(restored.construction,before.construction,sizeof before.construction));
    CHECK(!memcmp(restored.gifts,before.gifts,sizeof before.gifts));
    CHECK(restored.lot_flips == before.lot_flips && restored.lot_backs == before.lot_backs);
    CHECK(!plot_mask_any(restored.pot_seams) && !plot_mask_any(restored.pot_flips));
    CHECK(!memcmp(restored.upgrades,before.upgrades,sizeof before.upgrades));
    CHECK(!memcmp(restored.boost,before.boost,sizeof before.boost));
    game.day = restored;
    game.talk_past = talk_past(&game.day);
    CHECK(day_town(&game.day,&game.town));
    data[6320] ^= 1;
    f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,6399,f) == 6399 && !fclose(f));
    CHECK(!day_load(&restored,path) && !remove(path));
}

static void town(void)
{
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 12345;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t) && day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 47000;
    d->kitchen.stock[BURGER] = 4;
    CHECK(day_build(d,t,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}) && day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,t,(Object){MOAI,10,1}) && day_build(d,t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(d,t,(Object){NET_STORE,12,5}));
    d->jelly = 500;
    d->kitchen.stock[SALAD] = 4;
    CHECK(day_valid(d));
    story_neighbors(&game);
}

static void unlock(void)
{
    town();
    FirstDay *d = &game.day;
    Town *t = &game.town;
    d->kitchen.xp = 6149;
    CHECK(!flower_learned(d) && day_credit(d,(Payout){0,1,0}) && flower_learned(d));
    CHECK(!day_recipe(d,SEA_FLOWER) && !day_unlocked(d,FLOWER_LOT));
    d->kitchen.xp = 189974;
    CHECK(!day_unlocked(d,FLOWER_LOT));
    ++d->kitchen.xp;
    CHECK(day_unlocked(d,FLOWER_LOT) && !day_unlocked(d,FIRST_POT));
    int coins = d->kitchen.coins;
    CHECK(day_begin_build(d,t,(Object){FLOWER_SHOP,15,16},3));
    CHECK(!day_recipe(d,SEA_FLOWER) && !day_slots(d,FLORIST) && !day_unlocked(d,FIRST_POT));
    reload();
    LevelProgress progress = level_progress(d);
    int stage = story_stage(d);
    uint64_t completed = day_build_step(d,300*SIM_HZ);
    CHECK(completed == (UINT64_C(1)<<FLOWER_LOT));
    game.talk_pause = TALK_PAUSE;
    // Paid pots never generate completion messages, even with a stray high bit.
    story_build_feedback(&game,completed | (UINT64_C(1)<<63),progress,stage);
    CHECK(strstr(game.message,"Flower Shop open!"));
    // Bill waits out the preceding scene's pause. Forget his visit after
    // skipping so reload() can continue checking the older gift format.
    CHECK(game.panel == NO_PANEL && !d->newcomer_line[0]);
    story_talk_step(&game,TALK_PAUSE);
    story_milestone(&game,stage);
    CHECK(game.panel == TALK_PANEL && d->newcomer_line[0] == 1);
    press(1090,635,ACT_TALK_SKIP,0);
    CHECK(game.panel == NO_PANEL && d->newcomer_line[0] == LINES_DONE);
    story_milestone(&game,stage);
    CHECK(game.talk_pause == TALK_PAUSE && game.panel == NO_PANEL && !d->talks);
    d->newcomer_line[0] = 0;
    CHECK(d->kitchen.coins == coins-7000 && day_slots(d,FLORIST) == 1 && day_unlocked(d,FIRST_POT));
    CHECK(!day_unlocked(d,FIRST_POT+1) && !day_start(d,52,SEA_FLOWER));
    CHECK(gift_recipient(d,BOUQUET) == SPONGEBOB && gift_recipient(d,CAPSIZE) == -1);
    story_click(&game,day_lot_index(d,FLOWER_LOT));
    press(956,490,ACT_LOT,FIRST_POT);
    CHECK(game.tool == PLACE && game.preview.kind == FLOWER_POT);
    game.preview = (Object){FLOWER_POT,19,17};
    game.pinned = true;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(day_slots(d,POTS) == 1 && d->kitchen.coins == coins-7000 && day_valid(d));
    for (int i = 1; i < POT_COUNT; ++i)
        CHECK(day_build(d,t,(Object){FLOWER_POT,19+i,18}));
    CHECK(!day_build(d,t,(Object){FLOWER_POT,24,20}) && day_slots(d,POTS) == 6);
    // On the original track, every route stops after the sixth free pot.
    editor_action(&game,(Action){ACT_BUILD,0});
    press(910,75,ACT_BUILD_PAGE,GIFT_PAGE);
    press(640,369,ACT_BLOCK,0);
    CHECK(d->kitchen.coins == coins-7000 && city_pot_limit(NULL,d) == POT_COUNT);
    for (int i = 0; i < POT_LIMIT; ++i) {
        int lot = pot_lot(i), slot = job_slot(POTS,i);
        CHECK(!build_ticks(lot) && lot_prices[lot] == (i < 6 ? 0 : 400));
        CHECK(job_station(slot) == POTS && (slot < 58 || slot >= 72));
        if (i < POT_COUNT) continue;
        CHECK(!city_pot_available(NULL,d,lot) && !day_start(d,slot,SEA_FLOWER));
        editor_action(&game,(Action){ACT_LOT,lot});
        CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
    }
    editor_action(&game,(Action){ACT_CLOSE,0});
    story_click(&game,day_lot_index(d,FLOWER_LOT));
    press(965,524,ACT_BLOCK,0);
    press(945,475,ACT_FLOWER_STATION,POTS);
    press(1040,614,ACT_BLOCK,0);
    editor_action(&game,(Action){ACT_LOT,LAST_CITY_POT});
    CHECK(game.panel == PRODUCTION_PANEL && game.station == POTS && game.tool == BROWSE);
    CHECK(day_slots(d,POTS) == POT_COUNT && d->kitchen.coins == coins-7000);
    editor_action(&game,(Action){ACT_CLOSE,0});
    d->kitchen.xp = 329075;
    CHECK(!day_unlocked(d,PERFUME_LOT));
    CHECK(day_build(d,t,(Object){JUDY_HOME,16,13}));
    d->kitchen.xp = 329074;
    CHECK(!day_unlocked(d,PERFUME_LOT));
    ++d->kitchen.xp;
    CHECK(day_begin_build(d,t,(Object){PERFUME_SHOP,20,20},1));
    CHECK(!day_start(d,65,CAPSIZE) && day_skip_build(d,PERFUME_LOT));
    CHECK(gift_recipient(d,CAPSIZE) == JUDY);
    story_neighbors(&game);
    CHECK(day_valid(d));
}

static void craft(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    int first = day_lot_index(d,FIRST_POT);
    story_click(&game,first+4);
    CHECK(game.station == POTS && available_slot(&game) == 56);
    press(1060,379,ACT_START_JOB,SEA_FLOWER);
    CHECK(!day_start(d,56,CUP_CORAL) && k->jobs[56].food == SEA_FLOWER);
    game.batch_shift = true;
    int coins = k->coins;
    press(1060,379,ACT_START_ALL,SEA_FLOWER);
    CHECK(game.panel == PRODUCTION_PANEL && k->coins == coins-5*20 && game.cue == CUE_PLANT);
    CHECK(day_move_facing(d,&game.town,first+4,(Cell){22,20},1));
    CHECK(d->lots[FIRST_POT+4].x == 22 && k->jobs[56].ticks == 300*SIM_HZ);
    CHECK(day_upgrade(d,POTS) && day_boost(d,POTS,5));
    reload();
    CHECK(day_production_step(d,135*SIM_HZ,false));
    press(724,202,ACT_COLLECT_ALL,56);
    CHECK(k->stock[SEA_FLOWER] == 6);
    game.batch_shift = false;
    press(820,611,ACT_FLOWER_STATION,FLORIST);
    press(941,474,ACT_FLOWER_STATION,POTS);
    CHECK(game.station == POTS && available_slot(&game) == 52 && game.slot == -1);
    press(1060,379,ACT_START_JOB,SEA_FLOWER);
    CHECK(day_production_step(d,135*SIM_HZ,false));
    press(305,203,ACT_COLLECT,52);
    CHECK(k->stock[SEA_FLOWER] == 7 && day_sell(d,SEA_FLOWER,1));
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(day_start(d,52,CUP_CORAL) && day_start(d,53,CUP_CORAL) && day_start(d,54,SEA_FLOWER));
    CHECK(day_start(d,58,BOUQUET) && !day_start(d,65,CAPSIZE));
    CHECK(k->stock[SEA_FLOWER] == 1);
    CHECK(day_production_step(d,900*SIM_HZ,false));
    CHECK(day_collect(d,52) && day_collect(d,53) && day_collect(d,54));
    CHECK(day_start(d,65,CAPSIZE) && !k->stock[CUP_CORAL] && !k->stock[SEA_FLOWER]);
    CHECK(!day_start(d,59,BOUQUET) && !day_start(d,66,CAPSIZE));
    CHECK(!day_add_gift_slot(d,POTS));
    int jars = d->jelly;
    story_click(&game,day_lot_index(d,FLOWER_LOT));
    game.pointer = (Vector2){965,601};
    Action flowers = menus(&game,&art,false);
    CHECK(flowers.type == ACT_GIFT_SLOT);
    editor_action(&game,(Action){ACT_CLOSE,0});
    story_click(&game,day_lot_index(d,PERFUME_LOT));
    Action perfume = menus(&game,&art,false);
    CHECK(perfume.type == ACT_GIFT_SLOT && perfume.value != flowers.value);
    editor_action(&game,flowers);
    CHECK(d->jelly == jars && day_slots(d,PERFUMERY) == 1);
    editor_action(&game,perfume);
    editor_action(&game,perfume); // Stale count.
    CHECK(d->jelly == jars-25 && day_slots(d,PERFUMERY) == 2 && day_slots(d,FLORIST) == 1);
    editor_action(&game,(Action){ACT_CLOSE,0});
    story_click(&game,day_lot_index(d,FLOWER_LOT));
    editor_action(&game,flowers);
    CHECK(d->jelly == jars-50 && day_slots(d,FLORIST) == 2);
    editor_action(&game,(Action){ACT_CLOSE,0});
    story_click(&game,day_lot_index(d,PERFUME_LOT));
    reload();
    CHECK(day_production_step(d,900*SIM_HZ,false) && day_collect(d,58));
    press(483,200,ACT_COLLECT,65);
    CHECK(k->stock[CAPSIZE] == 1 && k->stock[BOUQUET] == 1 && game.gift_tray);
    editor_action(&game,(Action){ACT_CLOSE,0});
    reload();
}

static void handoffs(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    CHECK(!wish_food(CAPSIZE) && !wish_food(BOUQUET));
    unsigned pair = (1u<<SPONGEBOB)|(1u<<JUDY);
    CHECK(day_request_accept(d,pair,request_preview(d,pair,NULL)));
    FirstDay before = *d;
    viewport_fit(2560,720);
    press(73-640,544,ACT_GIFT_TRAY,0);
    press(73-640,544,ACT_GIFT_TRAY,1);
    press(72-640,483,ACT_GIFT_FIND,CAPSIZE);
    CHECK(game.focus_who == JUDY && !memcmp(d,&before,sizeof before));
    Rectangle meal = meal_cloud_box(&game,JUDY), heart = wish_box(&game,JUDY);
    CHECK(!CheckCollisionRecs(meal,heart));
    game.pointer = (Vector2){meal.x+43,meal.y+30};
    Action cloud = menus(&game,&art,false);
    CHECK(cloud.type == ACT_RESIDENT && cloud.value == JUDY);
    press((int)heart.x+43,(int)heart.y+30,ACT_GIFT_FIND,CAPSIZE);
    press(60-640,400,ACT_GIFT_DRAG,CAPSIZE);
    story_drop(&game,SPONGEBOB);
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(!memcmp(d,&before,sizeof before));
    press(60,400,ACT_GIFT_DRAG,CAPSIZE);
    story_drop(&game,JUDY);
    CHECK(k->coins == before.kitchen.coins+215 && !k->stock[CAPSIZE] && !game.meals[JUDY].left);
    CHECK(game.receiving[JUDY].left && d->gifts[1].delivered == 1 && game.cue == CUE_SPRITZ);
    press(60,228,ACT_GIFT_DRAG,BOUQUET);
    story_drop(&game,SPONGEBOB);
    CHECK(!game.meals[SPONGEBOB].left && k->coins == before.kitchen.coins+395 && game.cue == CUE_FLOWERS);
    CHECK(!k->stock[BOUQUET] && k->xp == before.kitchen.xp+2 && d->random == before.random);
    CHECK(!memcmp(before.wishes,d->wishes,sizeof before.wishes) && request_progress(d) == 0);
    for (int i = 0; i < SEA_FLOWER; ++i) CHECK(k->stock[i] == before.kitchen.stock[i]);
    CHECK(gift_recipient(d,BOUQUET) == DAVE);
    // Each reaction owns a clock even when the second delivery follows
    // immediately. No hidden meal, extra serving or route change.
    CHECK(game.receiving[SPONGEBOB].food == BOUQUET && game.receiving[JUDY].food == CAPSIZE);
    CHECK(!ui_activity_available(&game,JUDY) && !ui_activity_available(&game,SPONGEBOB));
    CHECK(!(request_guests(&game) & pair));
    Vector2 bob = game.walkers[SPONGEBOB].position, judy = game.walkers[JUDY].position;
    game.fast = true;
    animate_steps(&game,GIFT_TICKS-1);
    CHECK(game.receiving[SPONGEBOB].left == 1 && game.receiving[JUDY].left == 1);
    CHECK(game.walkers[SPONGEBOB].position.x == bob.x && game.walkers[SPONGEBOB].position.y == bob.y);
    CHECK(game.walkers[JUDY].position.x == judy.x && game.walkers[JUDY].position.y == judy.y);
    press(73,544,ACT_GIFT_TRAY,0);
    editor_action(&game,(Action){ACT_MEAL,SALAD});
    story_drop(&game,JUDY);
    CHECK(k->stock[SALAD] == before.kitchen.stock[SALAD] && !game.meals[JUDY].left);
    animate_steps(&game,1);
    CHECK(!reacting(&game,SPONGEBOB) && !reacting(&game,JUDY));
    press(73,544,ACT_GIFT_TRAY,1);
    reload();
    CHECK(d->gifts[1].cooldown == ACTIVITY_COOLDOWN_TICKS);
    FirstDay elapsed = *d;
    elapsed.saved_at = 1;
    elapsed.saved_fast = true;
    day_elapsed(&elapsed,1+ACTIVITY_COOLDOWN_TICKS/20);
    CHECK(!elapsed.gifts[0].cooldown && !elapsed.gifts[1].cooldown && day_valid(&elapsed));
    k->stock[CAPSIZE] = 1;
    CHECK(!day_give(d,JUDY,CAPSIZE,1,NULL));
    CHECK(day_production_step(d,ACTIVITY_COOLDOWN_TICKS,false));
    CHECK(!day_give(d,JUDY,CAPSIZE,0,NULL)); // Stale drag on the same recipient.
    FirstDay bad = *d;
    bad.gifts[1].recipient = DAVE+1;
    CHECK(!day_valid(&bad));
    bad = *d;
    bad.gifts[1].extra_slots = GIFT_SLOTS;
    CHECK(!day_valid(&bad));
    bad = *d;
    bad.kitchen.coins = INT_MAX;
    CHECK(!day_give(&bad,JUDY,CAPSIZE,1,NULL) && bad.kitchen.stock[CAPSIZE] == 1);
    bad = *d;
    bad.visits[JUDY] = 1;
    CHECK(!day_give(&bad,JUDY,CAPSIZE,1,NULL));
    CHECK(day_give(d,JUDY,CAPSIZE,1,NULL));
    press(73,544,ACT_GIFT_TRAY,0);
    CHECK(!game.gift_tray && day_valid(d) && day_hungry(d,JUDY));
    CHECK(day_expand(d,2));
    CHECK(day_build(d,&game.town,(Object){BOATING_SCHOOL,19,1}));
    CHECK(day_build(d,&game.town,(Object){PUFF_HOME,9,5}));
    for (int i = 0; i < GIFT_SLOTS-2; ++i) {
        CHECK(day_add_gift_slot(d,FLORIST));
        CHECK(day_add_gift_slot(d,PERFUMERY));
    }
    CHECK(!day_add_gift_slot(d,FLORIST) && !day_add_gift_slot(d,PERFUMERY));
    CHECK(day_stock_limit(d,BOUQUET) == 40 && day_stock_limit(d,CAPSIZE) == 40);
    CHECK(day_stock_limit(d,SEA_FLOWER) == 90 && day_stock_limit(d,CUP_CORAL) == 90);
    CHECK(day_production_step(d,ACTIVITY_COOLDOWN_TICKS/20,true));
    k->stock[CAPSIZE] = k->stock[BOUQUET] = 1;
    CHECK(day_give(d,JUDY,CAPSIZE,2,NULL) && gift_recipient(d,CAPSIZE) == PUFF);
    CHECK(day_give(d,DAVE,BOUQUET,1,NULL) && gift_recipient(d,BOUQUET) == JUDY);
    reload();
    CHECK(gift_recipient(d,CAPSIZE) == PUFF && gift_recipient(d,BOUQUET) == JUDY);
}

int main(void)
{
    unlock();
    craft();
    handoffs();
    return 0;
}
