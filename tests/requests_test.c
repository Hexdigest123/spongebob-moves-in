#include "editor.h"
#include "core/elapsed.h"
#include "core/preferences.h"
#include "core/quests.h"
#include "core/selling.h"
#include "ui/widgets.h"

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

static void neighborhood(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    game.walk_seed = 12345;
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t) && day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 18000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,t,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}) && day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,t,(Object){MOAI,10,1}));
    CHECK(!requests_open(d));
    CHECK(day_build(d,t,(Object){ROCK_HOME,15,1}) && requests_open(d));
    CHECK(day_build(d,t,(Object){NET_STORE,12,5}) && day_build(d,t,(Object){MARKET,15,5}));
    CHECK(day_expand(d,2) && day_build(d,t,(Object){TREEDOME,20,2}));
    CHECK(day_valid(d));
    story_neighbors(&game);
}

static void reload(void)
{
    FirstDay before = game.day;
    const char *path = "requests-test.town";
    CHECK(day_save(&before,path));
    FILE *f = fopen(path,"rb");
    char magic[4];
    CHECK(f && fread(magic,1,4,f) == 4 && !memcmp(magic,"BBE6",4) && !fclose(f));
    FirstDay loaded;
    CHECK(day_load(&loaded,path) && !remove(path));
    CHECK(!memcmp(&before.kitchen,&loaded.kitchen,sizeof before.kitchen));
    CHECK(!memcmp(&before.request,&loaded.request,sizeof before.request));
    CHECK(!memcmp(before.wishes,loaded.wishes,sizeof before.wishes));
    CHECK(before.random == loaded.random && before.stored_decor == loaded.stored_decor);
    game.day = loaded;
}

static void specials(void)
{
    neighborhood();
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    k->xp = 1874;
    CHECK(!day_recipe(d,BANANA) && !day_recipe(d,SPONGE_CAKE) && !day_recipe(d,POTATO));
    ++k->xp;
    CHECK(day_start(d,25,BANANA) && !day_recipe(d,BANANA_ICE));
    reload(); // A banana in the market queue, no freezer or new stock.
    CHECK(day_start(d,26,BANANA) && day_start(d,5,SPONGE_CAKE));
    CHECK(day_production_step(d,900*SIM_HZ,false));
    CHECK(day_collect(d,25) && day_collect(d,26) && day_collect(d,5));
    CHECK(k->stock[BANANA] == 4 && k->stock[SPONGE_CAKE] == 1);
    CHECK(!day_start(d,5,BANANA_BREAD)); // Still needs the Toast lesson.
    d->wishes[KRABS] = (Wish){TOAST,0,1};
    k->stock[TOAST] = 1;
    CHECK(day_deliver(d,KRABS,1,NULL) && day_start(d,5,BANANA_BREAD));
    CHECK(!k->stock[BANANA] && !k->stock[SPONGE_CAKE] && !day_recipe(d,KELP_FRIES));
    k->xp = 2324;
    CHECK(!day_start(d,0,POTATO));
    ++k->xp;
    CHECK(day_start(d,0,FOOD_KELP) && day_start(d,1,FOOD_KELP));
    CHECK(day_production_step(d,600*SIM_HZ,false) && day_collect(d,0) && day_collect(d,1));
    for (int i = 0; i < 3; ++i) CHECK(day_start(d,i,POTATO));
    CHECK(day_production_step(d,1200*SIM_HZ,false) && day_collect(d,0) && day_collect(d,1));
    CHECK(!day_start(d,3,KELP_FRIES) && day_collect(d,2) && day_start(d,3,KELP_FRIES));
    CHECK(k->stock[POTATO] == 1 && k->stock[FOOD_KELP] == 1 && !day_collect(d,3));
    CHECK(!day_production_step(d,3599*SIM_HZ,false));
    reload();
    CHECK(k->jobs[3].ticks == SIM_HZ && day_production_step(d,SIM_HZ,false));
    CHECK(!k->stock[KELP_FRIES] && !k->stock[BANANA_BREAD]);
    FirstDay uncollected = *d;
    CHECK(day_collect(d,3) && day_collect(d,5));
    CHECK(sale_price(d,BANANA_BREAD) == 23 && sale_price(d,KELP_FRIES) == 26);
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        bool bread = who == SPONGEBOB || who == DAVE || who == LARRY || who == GENE;
        CHECK(!!preference_weight(who,BANANA_BREAD) == bread);
        CHECK(unit_accepts_food(resident_unit(who),BANANA_BREAD) == bread);
        bool accepts_fries = who == SANDY || who == PEARL;
        CHECK(!!preference_weight(who,KELP_FRIES) == accepts_fries);
        CHECK(unit_accepts_food(resident_unit(who),KELP_FRIES) == accepts_fries);
    }
    // A single collected loaf cannot be promised to both diners.
    int loaves = 0, fries = 0;
    for (int stocked = 0; stocked < 2; ++stocked)
        for (int seed = 1; seed <= 256; ++seed) {
            FirstDay roll = stocked ? *d : uncollected;
            roll.random = seed;
            roll.wishes[SPONGEBOB] = roll.wishes[DAVE] = roll.wishes[SANDY] = (Wish){SALAD,0,2};
            day_wish_step(&roll,WISH_TICKS);
            int count = (roll.wishes[DAVE].food == BANANA_BREAD)+(roll.wishes[SPONGEBOB].food == BANANA_BREAD);
            CHECK(count <= stocked && (stocked || roll.wishes[SANDY].food != KELP_FRIES));
            loaves += count;
            fries += roll.wishes[SANDY].food == KELP_FRIES;
        }
    CHECK(loaves && fries);
}

static void lunch(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    d->wishes[SANDY] = (Wish){KELP_FRIES,0,2};
    d->wishes[SPONGEBOB] = (Wish){BANANA_BREAD,0,3};
    d->wish_age[SPONGEBOB] = WISH_TICKS-1;
    int coins = k->coins;
    unsigned seed = d->random;
    editor_action(&game,(Action){ACT_GUIDE,0});
    press(965,77,ACT_QUEST_PAGE);
    CHECK(game.quest_page == REQUEST_PAGE && request_progress(d) < 0);
    CHECK(game.request_offer.line[0].who == SPONGEBOB && game.request_offer.line[1].who == SANDY);
    press(975,611,ACT_REQUEST_ACCEPT);
    CHECK(request_progress(d) == 0 && k->stock[BANANA_BREAD] == 1 && k->stock[KELP_FRIES] == 1);
    CHECK(d->random == seed && k->coins == coins && !day_request_claim(d,NULL));
    FirstDay bad = *d;
    ++bad.request.line[0].target;
    CHECK(!day_valid(&bad));
    bad = *d;
    bad.request.line[1].who = SPONGEBOB;
    CHECK(!day_valid(&bad));
    bad = *d;
    bad.request.line[0].food = SALAD;
    CHECK(!day_valid(&bad));
    bad = *d;
    CHECK(day_request_cancel(&bad) && day_timed_wish(&bad,SPONGEBOB));
    CHECK(day_wish_step(&bad,1) & (1u<<SPONGEBOB));
    CHECK(!(day_wish_step(d,WISH_TICKS) & ((1u<<SPONGEBOB)|(1u<<SANDY))));
    CHECK(d->wish_age[SPONGEBOB] == WISH_TICKS-1);
    press(970,452,ACT_RESIDENT);
    CHECK(game.panel == NO_PANEL && k->stock[KELP_FRIES] == 1);
    editor_action(&game,(Action){ACT_MEAL,BANANA_BREAD});
    story_drop(&game,SANDY);
    CHECK(k->stock[BANANA_BREAD] && request_progress(d) == 0);
    editor_action(&game,(Action){ACT_MEAL,KELP_FRIES});
    story_drop(&game,SANDY);
    CHECK(!k->stock[KELP_FRIES] && k->coins == coins+132 && d->wishes[SANDY].wait > 5400*SIM_HZ);
    CHECK(request_progress(d) == 1 && !day_request_claim(d,NULL));
    reload();
    CHECK(request_pending(d,SPONGEBOB) && !request_pending(d,SANDY));
    editor_action(&game,(Action){ACT_GUIDE,0});
    CHECK(game.quest_page == REQUEST_PAGE);
    press(460,455,ACT_RESIDENT);
    game.pointer = meal_center(&game,BANANA_BREAD);
    CHECK(game.pointer.x > 0);
    press((int)game.pointer.x,(int)game.pointer.y,ACT_MEAL);
    story_drop(&game,SPONGEBOB);
    CHECK(!k->stock[BANANA_BREAD] && k->coins == coins+250 && request_progress(d) == 2);
    reload();
    bad = *d;
    bad.kitchen.coins = INT_MAX;
    CHECK(!day_request_cancel(&bad) && !day_request_claim(&bad,NULL) && request_progress(&bad) == 2);
    int xp = k->xp;
    editor_action(&game,(Action){ACT_GUIDE,0});
    press(640,611,ACT_REQUEST_CLAIM);
    CHECK(menus(&game,&art,false).type != ACT_REQUEST_ACCEPT);
    editor_action(&game,(Action){ACT_REQUEST_CLAIM,0});
    CHECK(k->coins == coins+275 && k->xp == xp+10 && request_progress(d) == -1);
    CHECK(day_valid(d) && !day_request_claim(d,NULL));
    k->stock[POTATO] = 0;
    reload(); // Only Sandy's remaining fullness now exceeds the previous format.
    CHECK(!day_request_claim(d,NULL));
}

static void matching(void)
{
    neighborhood();
    FirstDay *d = &game.day;
    unsigned outside = (1u<<DAVE)|(1u<<PATRICK)|(1u<<JUDY);
    d->wishes[DAVE] = d->wishes[PATRICK] = (Wish){BURGER,0,2};
    d->kitchen.stock[BURGER] = 1;
    d->kitchen.stock[SALAD] = 2; // Judy isn't here.
    CHECK(!request_preview(d,outside,NULL).line[0].target);
    ++d->kitchen.stock[BURGER];
    TownRequest offer = request_preview(d,outside,NULL);
    CHECK(offer.line[0].who == DAVE && offer.line[1].who == PATRICK);
    d->visits[DAVE] = 1;
    CHECK(!day_request_accept(d,outside,offer));
    d->visits[DAVE] = 0;
    d->wishes[DAVE].food = SALAD;
    CHECK(!day_request_accept(d,outside,offer));
    d->wishes[DAVE].food = BURGER;
    outside |= 1u<<SQUIDWARD;
    TownRequest other = request_preview(d,outside,&offer);
    CHECK(other.line[1].who == SQUIDWARD);
    CHECK(day_request_accept(d,outside,offer) && !day_request_accept(d,outside,other));
    CHECK(day_sell(d,BURGER,2) && day_valid(d) && !day_deliver(d,DAVE,2,NULL));
    reload(); // No new stock left, only the request requires the new format.
    CHECK(day_request_cancel(d) && !day_request_cancel(d));
    outside |= 1u<<SPONGEBOB;
    CHECK(day_request_accept(d,outside,request_preview(d,outside,NULL)));
}

int main(void)
{
    specials();
    lunch();
    matching();
    return 0;
}
