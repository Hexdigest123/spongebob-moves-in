#include "editor.h"
#include "core/elapsed.h"
#include "core/preferences.h"
#include "ui/widgets.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void reset(void)
{
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 12345;
    story_camera(&game.camera);
}

static void reload(const char *version, int size)
{
    const char *path = "ice-cream-test.town";
    FirstDay before = game.day;
    CHECK(day_save(&before,path));
    FILE *f = fopen(path,"rb");
    char data[6020];
    CHECK(f && fread(data,1,sizeof data,f) == (size_t)size && !fclose(f));
    CHECK(!memcmp(data,version,4));
    reset();
    CHECK(day_load(&game.day,path) && day_valid(&game.day));
    CHECK(!memcmp(&game.day.kitchen,&before.kitchen,sizeof before.kitchen));
    CHECK(game.day.lot_flips == before.lot_flips && game.day.lot_backs == before.lot_backs);
    CHECK(game.day.extra_freezers == before.extra_freezers && game.day.stash == before.stash);
    CHECK(game.day.stash_done == before.stash_done && game.day.stash_cooldown == before.stash_cooldown);
    CHECK(game.day.work[PATRICK].phase == before.work[PATRICK].phase);
    CHECK(game.day.work[PATRICK].ticks == before.work[PATRICK].ticks);
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,size-1,f) == (size_t)size-1 && !fclose(f));
    CHECK(!day_load(&game.day,path) && !remove(path));
}

static void shop(void)
{
    reset();
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t) && day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 40000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,t,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}) && day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,t,(Object){MOAI,10,1}) && day_build(d,t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(d,t,(Object){NET_STORE,12,5}));
    d->kitchen.xp = 84174;
    d->finds = (TownFinds){.seed=48,.driftwood=4,.item={{.ticks=57600*SIM_HZ},{.ticks=600*SIM_HZ}}};
    reload("BBE3",5907);
    CHECK(d->finds.driftwood == 4 && !day_unlocked(d,ICE_CREAM_LOT) && !day_slots(d,FREEZER));
    CHECK(!day_stash_start(d) && !day_recipe(d,SEA_SALT));
    d->kitchen.stock[SEA_SALT] = 1;
    CHECK(!day_valid(d));
    d->kitchen.stock[SEA_SALT] = 0;
    d->finds = (TownFinds){0};
    ++d->kitchen.xp;
    CHECK(day_unlocked(d,ICE_CREAM_LOT));
    Object shop = {ICE_CREAM,15,17};
    int coins = d->kitchen.coins;
    CHECK(day_begin_build(d,t,shop,3) && d->kitchen.coins == coins-6500);
    reload("BBE4",6019);
    CHECK(!d->finds.seed && !day_recipe(d,SEA_SALT) && !day_stash_start(d));
    CHECK(day_build_step(d,300*SIM_HZ) == (UINT64_C(1)<<ICE_CREAM_LOT));
    CHECK(day_slots(d,FREEZER) == 1 && day_recipe(d,SEA_SALT) && !day_recipe(d,BANANA));
    CHECK(!day_recipe(d,SALTY_BANANA) && !day_recipe(d,BANANA_ICE));
    CHECK(day_build(d,t,(Object){MARKET,15,5}) && day_recipe(d,SALTY_BANANA));
    CHECK(day_valid(d));
}

static void counter(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    story_click(&game,day_lot_index(d,ICE_CREAM_LOT));
    CHECK(game.station == FREEZER && game.panel == PRODUCTION_PANEL);
    Action add = {ACT_ADD_FREEZER,1};
    d->jelly = 24;
    editor_action(&game,add);
    CHECK(d->jelly == 24 && day_slots(d,FREEZER) == 1);
    d->jelly = 300;
    editor_action(&game,add);
    editor_action(&game,add);
    CHECK(d->jelly == 275 && day_slots(d,FREEZER) == 2);
    int coins = k->coins;
    CHECK(day_start(d,25,BANANA) && day_start(d,26,BANANA));
    CHECK(day_production_step(d,10*SIM_HZ,false));
    CHECK(day_collect(d,25) && day_collect(d,26) && k->stock[BANANA] == 4);
    CHECK(day_start(d,45,SEA_SALT) && day_start(d,46,BANANA_ICE));
    CHECK(k->coins == coins-32 && !k->stock[BANANA] && !day_start(d,47,SEA_SALT));
    CHECK(day_upgrade(d,FREEZER) && day_boost(d,FREEZER,5));
    int shop = day_lot_index(d,ICE_CREAM_LOT);
    CHECK(day_move_facing(d,&game.town,shop,(Cell){10,16},1));
    reload("BBE4",6019);
    CHECK(d->boost[FREEZER] == 300*SIM_HZ && d->upgrades[FREEZER] == 1);
    CHECK(day_lot_facing(d,ICE_CREAM_LOT) == 1 && d->lots[ICE_CREAM_LOT].x == 10);
    CHECK(day_production_step(d,135*SIM_HZ,false));
    CHECK(day_collect(d,45) && !day_collect(d,46) && !day_start(d,45,SALTY_BANANA));
    CHECK(k->stock[SEA_SALT] == 1 && !k->stock[BANANA_ICE]);
    d->saved_at = 100;
    day_elapsed(d,100+135*SIM_HZ);
    reload("BBE4",6019);
    CHECK(day_collect(d,46) && day_start(d,45,SALTY_BANANA));
    CHECK(!k->stock[SEA_SALT] && !k->stock[BANANA_ICE]);
    CHECK(day_production_step(d,300*SIM_HZ,false) && day_collect(d,45));
    CHECK(k->stock[SALTY_BANANA] == 1 && !day_collect(d,45));
    while (day_slots(d,FREEZER) < 7) CHECK(day_add_freezer(d));
    CHECK(!day_add_freezer(d) && day_start(d,51,SEA_SALT));
    reload("BBE4",6019);
}

static void wishes(void)
{
    FirstDay *d = &game.day;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        bool accepts = i == DAVE || i == SPONGEBOB;
        bool shake = accepts || i == NEPTUNE || i == FRANK || i == MARTHA || i == KEVIN || i == REG ||
                     i == SOPHIE;
        CHECK(!!preference_weight(i,SEA_SALT) == (accepts || i == KEVIN));
        CHECK(!!preference_weight(i,SALTY_BANANA) == shake);
        CHECK(unit_accepts_food(resident_unit(i),SALTY_BANANA) == shake);
    }
    CHECK(!wish_food(BANANA_ICE) && !recipe_drink(SEA_SALT) && recipe_drink(SALTY_BANANA));
    // Both residents roll on the same tick. One spare scoop or shake may
    // generate a request, but cannot supply two current or queued wishes.
    for (int i = 0; i < 2; ++i) {
        int food = i ? SALTY_BANANA : SEA_SALT;
        int seen = 0;
        for (int seed = 1; seed <= 256; ++seed) {
            FirstDay roll = *d;
            roll.random = seed;
            roll.kitchen.stock[SEA_SALT] = roll.kitchen.stock[SALTY_BANANA] = 0;
            roll.kitchen.stock[food] = 1;
            roll.wishes[SPONGEBOB] = roll.wishes[DAVE] = (Wish){SALAD,0,3};
            roll.wish_age[SPONGEBOB] = roll.wish_age[DAVE] = WISH_TICKS-1;
            day_wish_step(&roll,1);
            int offers = (roll.wishes[DAVE].food == food)+(roll.wishes[SPONGEBOB].food == food);
            CHECK(offers <= 1);
            seen += offers;
            int missing = i ? SEA_SALT : SALTY_BANANA;
            CHECK(roll.wishes[DAVE].food != missing && roll.wishes[SPONGEBOB].food != missing);
        }
        CHECK(seen > 0);
    }
    for (int i = 0; i < 2; ++i) {
        int food = i ? SALTY_BANANA : SEA_SALT;
        int who = i ? DAVE : SPONGEBOB;
        d->kitchen.stock[food] = 1;
        d->wishes[who] = (Wish){food,0,3};
        tray_reveal(&game,food);
        game.pointer = meal_center(&game,food);
        Action pick = menus(&game,&art,false);
        CHECK(pick.type == ACT_MEAL && pick.value == food);
        int coins = d->kitchen.coins;
        editor_action(&game,pick);
        story_drop(&game,who);
        CHECK(game.cue == (i ? CUE_DRINK : CUE_FEED));
        CHECK(!d->kitchen.stock[food] && d->kitchen.coins == coins+(i ? 94 : 38));
        CHECK(d->wishes[who].wait > 600*SIM_HZ && d->wishes[who].wait <= 603*SIM_HZ);
    }
    CHECK(day_valid(d));
    reload("BBE4",6019);
}

static void search(void)
{
    FirstDay *d = &game.day;
    int rock = day_lot_index(d,PATRICK_LOT);
    CHECK(day_move_facing(d,&game.town,rock,(Cell){20,20},3));
    story_neighbors(&game);
    FirstDay before = *d;
    editor_action(&game,(Action){ACT_STASH_PANEL,PATRICK});
    CHECK(game.panel == WORK_PANEL && game.stash_preview);
    editor_action(&game,(Action){ACT_WORK_START,PATRICK});
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(!memcmp(&before,d,sizeof before));
    CHECK(day_work_start(d,PATRICK) && day_work_enter(d,PATRICK));
    CHECK(d->work[PATRICK].phase == WORK_OUTSIDE && !day_stash_start(d));
    CHECK(day_production_step(d,work_duration(PATRICK),false));
    CHECK(day_work_claim(d,PATRICK,NULL) && !d->kitchen.stock[SEA_SALT]);
    editor_action(&game,(Action){ACT_STASH_PANEL,PATRICK});
    editor_action(&game,(Action){ACT_STASH_START,PATRICK});
    CHECK(d->stash && d->work[PATRICK].phase == WORK_GOING && d->cooldown[PATRICK]);
    reload("BBE4",6019);
    for (int t = 0; t < 2*TRIP_LIMIT && d->work[PATRICK].phase == WORK_GOING; ++t)
        animate_steps(&game,1);
    CHECK(d->work[PATRICK].phase == WORK_INSIDE && d->work[PATRICK].ticks == STASH_TICKS);
    CHECK(!game.walkers[PATRICK].lifting && game.walkers[PATRICK].at_work);
    CHECK(day_production_step(d,STASH_TICKS-1,false));
    reload("BBE4",6019);
    CHECK(!resident_available(&game,PATRICK) && !day_work_claim(d,PATRICK,NULL));
    CHECK(day_production_step(d,1,false) && d->work[PATRICK].phase == WORK_READY);
    reload("BBE4",6019);
    d->kitchen.stock[SEA_SALT] = day_stock_limit(d,SEA_SALT);
    before = *d;
    CHECK(!day_work_claim(d,PATRICK,NULL) && !memcmp(&before,d,sizeof before));
    d->kitchen.stock[SEA_SALT] = 0;
    int coins = d->kitchen.coins, xp = d->kitchen.xp;
    d->kitchen.coins = INT_MAX;
    CHECK(!day_work_claim(d,PATRICK,NULL) && !d->kitchen.stock[SEA_SALT]);
    d->kitchen.coins = coins;
    editor_action(&game,(Action){ACT_WORK_CLAIM,PATRICK});
    CHECK(d->stash && d->kitchen.coins == coins);
    editor_action(&game,(Action){ACT_STASH_CLAIM,PATRICK});
    editor_action(&game,(Action){ACT_STASH_CLAIM,PATRICK});
    CHECK(!d->stash && d->stash_done == 1 && d->work_done[PATRICK] == 1);
    CHECK(d->kitchen.stock[SEA_SALT] == 1 && d->kitchen.coins == coins+40 && d->kitchen.xp == xp+10);
    reload("BBE4",6019);
    CHECK(!day_stash_start(d) && day_work_start(d,PATRICK));
    CHECK(day_production_step(d,ACTIVITY_COOLDOWN_TICKS/20,true) && !d->stash_cooldown && day_valid(d));
}

int main(void)
{
    shop();
    counter();
    wishes();
    search();
    return 0;
}
