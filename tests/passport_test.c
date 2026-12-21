#include "editor.h"
#include "ui/widgets.h"
#include "core/level.h"
#include "core/selling.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void press(int x, int y, ActionType type)
{
    game.pointer = (Vector2){x,y};
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == type);
    editor_action(&game,hit);
}

static void place(int kind)
{
    for (int y = 1; y < TOWN_SIZE; ++y)
        for (int x = 1; x < TOWN_SIZE; ++x) {
            Object object = {kind,x,y};
            if (day_check(&game.day,&game.town,object,-1) != PLACE_OK) continue;
            CHECK(day_build(&game.day,&game.town,object));
            return;
        }
    CHECK(0);
}

static void starter(void)
{
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 1357;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 200000;
    d->kitchen.stock[BURGER] = 4;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&game.town,(Object){BAKERY,20,9}));
    d->sectors = 0xffff;
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&game.town,(Object){MOAI,10,16}));
    CHECK(day_build(d,&game.town,(Object){ROCK_HOME,15,21}));
    CHECK(day_build(d,&game.town,(Object){NET_STORE,12,6}));
    d->kitchen.xp = 3725;
    CHECK(day_valid(d));
}

static void reload(bool stamped)
{
    const char *path = "passport-test.town";
    FirstDay before = game.day;
    CHECK(day_save(&before,path));
    FILE *f = fopen(path,"rb");
    unsigned char data[6460];
    CHECK(f);
    size_t size = fread(data,1,sizeof data,f);
    CHECK(!fclose(f));
    if (stamped) CHECK(size == 6459 && !memcmp(data,"BBE9",4));
    else CHECK(size < 6459 && memcmp(data,"BBE9",4));
    day_init(&game.day);
    CHECK(day_load(&game.day,path) && !remove(path));
    CHECK(game.day.stamps == before.stamps && game.day.jelly == before.jelly);
    CHECK(!memcmp(&game.day.kitchen,&before.kitchen,sizeof before.kitchen));
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
}

static void middle(void)
{
    starter();
    FirstDay *d = &game.day;
    CHECK(!passport_goal(INT_MIN) && !passport_goal(10) && !passport_goal(36));
    CHECK(!passport_claim(d,INT_MAX,NULL) && !passport_claim(NULL,11,NULL));
    CHECK(passport_state(d,11) == STAMP_OPEN && !passport_claim(d,11,NULL));
    place(JUDY_HOME);
    place(MARKET);
    place(JUICE_BAR);
    d->jelly_toast_made = 1;
    d->kitchen.xp = 4774;
    reload(false);
    CHECK(!d->stamps && passport_count(d,STAMP_READY) == 1 && !day_tree_limit(d,APPLE_TREE));
    int jelly = d->jelly, coins = d->kitchen.coins;
    LevelProgress before = level_progress(d);
    CHECK(day_credit(d,(Payout){.xp=7975-4774}));
    level_feedback(&game,before);
    CHECK(game.level_first == 12 && game.level_bonus.coins == 1500 && game.level_bonus.jelly == 15);
    CHECK(d->jelly == jelly+15 && d->kitchen.coins == coins+1500);
    CHECK(flower_learned(d) && !day_recipe(d,SEA_FLOWER) && day_tree_limit(d,APPLE_TREE) == 1);
    CHECK(passport_state(d,13) == STAMP_READY && passport_state(d,14) == STAMP_OPEN);
    CHECK(passport_state(d,15) == STAMP_LOCKED && day_present(d,JUDY));
    editor_action(&game,(Action){ACT_LEVEL,0});
    press(900,600,ACT_PASSPORT);
    CHECK(game.panel == PASSPORT_PANEL && game.passport_level == 11);
    editor_action(&game,(Action){ACT_STAMP_CLAIM,12}); // stale claim from another card
    CHECK(!d->stamps);
    press(990,557,ACT_STAMP_CLAIM);
    CHECK(game.dirty && d->jelly == jelly+16 && passport_state(d,11) == STAMP_TAKEN);
    press(990,557,ACT_STAMP_SELECT);
    CHECK(game.passport_level == 12);
    press(845,312,ACT_STAMP_SELECT);
    press(990,557,ACT_BUILD);
    CHECK(game.panel == BUILD_PANEL && game.build_page == 7);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == PASSPORT_PANEL && game.passport_level == 14);
    editor_action(&game,(Action){ACT_CLOSE,0});
    place(APPLE_TREE);
    CHECK(passport_claim(d,14,NULL));
    reload(true);
    CHECK(!passport_claim(d,11,NULL) && !passport_claim(d,14,NULL));
    d->kitchen.xp = 10375;
    editor_action(&game,(Action){ACT_CLOSE,0});
    editor_action(&game,(Action){ACT_LEVEL,0});
    press(900,600,ACT_PASSPORT);
    press(1058,310,ACT_STAMP_SELECT);
    press(990,557,ACT_STAMP_RECIPE);
    CHECK(game.panel == RECIPES_PANEL && game.book_product == recipes[APPLE_JUICE].did);
    press(990,70,ACT_CLOSE);
    CHECK(game.panel == PASSPORT_PANEL && game.passport_level == 15);
    d->kitchen.stock[APPLE] = 4;
    int slot = job_slot(JUICER,0);
    CHECK(day_start(d,slot,APPLE_JUICE) && day_step(d,120*SIM_HZ));
    CHECK(!passport_claim(d,15,NULL) && day_collect(d,slot));
    press(990,557,ACT_STAMP_CLAIM);
    CHECK(d->kitchen.stock[APPLE_JUICE] == 1 && day_sell(d,APPLE_JUICE,1));
    reload(true);
    CHECK(!d->kitchen.stock[APPLE_JUICE] && !passport_claim(d,15,NULL));
    d->stamps |= 1u << STAMP_COUNT;
    CHECK(!day_valid(d));
    d->stamps = 1u << (17-PASSPORT_FIRST);
    CHECK(!day_valid(d));
}

static void shops(void)
{
    starter();
    FirstDay *d = &game.day;
    const int level[] = {23,27,30};
    const int lot[] = {ICE_CREAM_LOT,FLOWER_LOT,PERFUME_LOT};
    for (int i = 0; i < 3; ++i) {
        d->kitchen.xp = passport_xp(level[i])-1;
        CHECK(!day_unlocked(d,lot[i]) && passport_state(d,level[i]) == STAMP_LOCKED);
        CHECK(day_credit(d,(Payout){.xp=1}));
        CHECK(passport_state(d,level[i]) == STAMP_OPEN && !passport_claim(d,level[i],NULL));
        if (i == 2) {
            CHECK(!day_unlocked(d,PERFUME_LOT));
            place(FLOWER_POT);
            CHECK(!day_unlocked(d,PERFUME_LOT));
            place(JUDY_HOME);
        }
        CHECK(day_unlocked(d,lot[i]));
        place(lot_kinds[lot[i]]);
        CHECK(passport_state(d,level[i]) == STAMP_READY && passport_claim(d,level[i],NULL));
        reload(true);
        CHECK(!passport_claim(d,level[i],NULL));
    }
    CHECK(!day_recipe(d,SALTY_BANANA) && day_recipe(d,CAPSIZE));
    CHECK(passport_state(d,31) == STAMP_LOCKED);
    d->kitchen.xp = 754075;
    CHECK(!passport_claim(d,31,NULL) && !passport_claim(d,35,NULL));
    CHECK(day_valid(d));
}

static void full_town(void)
{
    starter();
    FirstDay *d = &game.day;
    d->kitchen.xp = 754075;
    const int sites[] = {BOATING_SCHOOL,PUFF_HOME,MUSEUM,MARKET,JUICE_BAR,APPLE_TREE,LEMON_TREE,
                         LIME_TREE,ICE_CREAM,FLOWER_SHOP,FLOWER_POT,PERFUME_SHOP,JUDY_HOME,
                         HARRY_HOME,TREEDOME,POLICE_STATION,CHUM_BUCKET,CHUMINATOR,GOO_SIGN};
    for (size_t i = 0; i < sizeof sites/sizeof sites[0]; ++i) place(sites[i]);
    d->chum_made = d->chum_served = d->wishes[PLANKTON].served = 1;
    d->lab_done = d->work_done[PLANKTON] = d->larry_met = 1;
    place(WORKSHOP);
    place(GYM);
    CHECK(day_population(d) == 16 && day_housing_status(d) == HOUSING_NEEDS_RESIDENTS);
    CHECK(!passport_claim(d,35,NULL));
    CHECK(day_welcome_neptune(d));
    d->jelly_toast_made = d->museum_done = d->stash_done = d->work_done[NEPTUNE] = 1;
    d->kitchen.stock[LEMONADE] = d->kitchen.stock[APPLE_JUICE] = d->kitchen.stock[SALTY_BANANA] = 1;
    d->gifts[0].delivered = d->gifts[1].delivered = 1;
    CHECK(day_population(d) == FULL_TOWN && day_valid(d));
}

static void finale(void)
{
    full_town();
    FirstDay *d = &game.day;
    d->kitchen.xp = 754074;
    CHECK(day_population(d) == 17 && town_level(d->kitchen.xp).number == 34);
    CHECK(day_housing_status(d) == HOUSING_NEEDS_XP && !passport_claim(d,35,NULL));
    CHECK(day_credit(d,(Payout){.xp=1}));
    reload(false);
    CHECK(!d->stamps && passport_count(d,STAMP_READY) == 25);
    CHECK(day_housing_status(d) == HOUSING_NEEDS_STAMP);
    FirstDay other = *d;
    CHECK(passport_claim(&other,34,NULL) && day_housing_status(&other) == HOUSING_NEEDS_STAMP);
    d->jelly = INT_MAX-4;
    CHECK(!passport_claim(d,35,NULL) && !d->stamps);
    CHECK(day_housing_status(d) == HOUSING_NEEDS_STAMP && d->jelly == INT_MAX-4);
    d->jelly = 10;
    Payout paid;
    CHECK(passport_claim(d,35,&paid) && paid.jelly == 5 && !paid.coins && !paid.xp);
    CHECK(day_housing_status(d) == HOUSING_READY && !passport_claim(d,35,NULL) && d->jelly == 15);
    reload(true); // BBE9 with only Full house stamped.
    CHECK(d->stamps == (1u<<24) && day_housing_status(d) == HOUSING_READY);
    CHECK(!passport_claim(d,35,NULL) && d->jelly == 15);
    for (int level = 34; level >= 11; --level) {
        CHECK(passport_claim(d,level,NULL) && !passport_claim(d,level,NULL));
        CHECK(day_valid(d));
    }
    CHECK(d->jelly == 39 && d->kitchen.xp == 754075);
    reload(true);
    CHECK(passport_count(d,STAMP_TAKEN) == 25 && !passport_count(d,STAMP_READY));
    CHECK(day_credit(d,(Payout){.xp=100}) && d->jelly == 39 && !passport_claim(d,35,NULL));
    CHECK(town_level(d->kitchen.xp).number == 35 && !town_level(d->kitchen.xp).next_xp);
    place(ANCHOR_HOME);
    CHECK(day_population(d) == 18 && day_housing_status(d) == HOUSING_READY);
}

static void housing_preview(void)
{
    full_town();
    game.panel = BUILD_PANEL;
    game.day.kitchen.xp = passport_xp(35)-1;
    press(344,74,ACT_HOUSE_PREVIEW);
    CHECK(game.panel == PASSPORT_PANEL && game.passport_level == 35 && game.tool == BROWSE);
    game.day.kitchen.xp++;
    int jelly = game.day.jelly;
    press(990,557,ACT_STAMP_CLAIM);
    CHECK(game.day.jelly == jelly+5);
    game.dirty = false;
    FirstDay before = game.day;
    Town town = game.town;
    press(990,557,ACT_HOUSE_PREVIEW);
    CHECK(game.tool == PLACE && game.panel == NO_PANEL && game.preview.kind == CIVILIAN_HOME);
    game.pinned = true;
    editor_action(&game,(Action){ACT_FLIP,0});
    CHECK(game.preview_flipped == 1);
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.panel == PASSPORT_PANEL && game.tool == BROWSE && !game.dirty);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == LEVEL_PANEL);
    press(991,77,ACT_HOUSE_PREVIEW);
    CHECK(game.tool == PLACE);
    press(996,633,ACT_CLOSE);
    CHECK(game.tool == BROWSE && game.panel == LEVEL_PANEL);
    editor_action(&game,(Action){ACT_BUILD,0});
    press(344,74,ACT_HOUSE_PREVIEW);
    CHECK(game.tool == PLACE);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.tool == BROWSE && game.panel == BUILD_PANEL && !game.dirty);
    CHECK(!memcmp(&game.day,&before,sizeof before) && !memcmp(&game.town,&town,sizeof town));
}

int main(void)
{
    middle();
    shops();
    finale();
    housing_preview();
    return 0;
}
