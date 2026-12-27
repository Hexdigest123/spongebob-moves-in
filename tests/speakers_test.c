/* One-time dialogue in a live town, a town returning from time away and a
 * town saved before TALK existed. No display or audio needed. */
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "dialogue.h"
#include "editor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static FirstDay *const day = &game.day;

static void frame(void)
{
    story_milestone(&game,story_stage(day));
}

static void act(ActionType type, int value)
{
    int before = story_stage(day);
    editor_action(&game,(Action){type,value});
    story_milestone(&game,before);
}

static void wait(void)
{
    CHECK(game.panel == NO_PANEL && game.talk_pause == TALK_PAUSE);
    story_talk_step(&game,TALK_PAUSE-1);
    frame();
    CHECK(game.panel == NO_PANEL && game.talk_pause == 1);
    story_talk_step(&game,1);
    frame();
}

static void read_scene(int scene, int count)
{
    CHECK(game.panel == TALK_PANEL && game.talk_scene == scene);
    CHECK(!story_saved_line(day,scene) && (day->talks & talk_bit(scene)));
    FirstDay before = *day;
    for (int i = 0; i < count; ++i) {
        CHECK(game.panel == TALK_PANEL && game.talk_scene == scene && game.talk_index == i);
        const StoryLine *line = story_line(scene,i);
        CHECK(line && line->who >= 0 && line->who < SPEAKER_COUNT && line->face < FACE_COUNT);
        CHECK(line->text[0] && !strstr(line->text,"!!"));
        act(ACT_TALK_NEXT,0);
    }
    CHECK(!story_line(scene,count) && game.panel == NO_PANEL && game.talk_pause == TALK_PAUSE);
    CHECK(!memcmp(&before,day,sizeof before) && day_valid(day));
}

static void opening(void)
{
    game_init(&game);
    game.mode = STORY;
    day_init(day);
    CHECK(day_town(day,&game.town));
    CHECK(day_build(day,&game.town,(Object){PINEAPPLE,11,22}));
    day->kitchen.coins = 40000;
    day->harvests = 63;
    day->kitchen.stock[BURGER] = 1;
    CHECK(day_build(day,&game.town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(day,DAVE,0,NULL));
    CHECK(day_begin_build(day,&game.town,(Object){BAKERY,20,9},0));
    CHECK(day_valid(day) && !day->talks);
}

static void load(FirstDay saved)
{
    game_init(&game);
    game.mode = STORY;
    *day = saved;
    game.talk_past = talk_past(day);
    CHECK(day_valid(day) && day_town(day,&game.town));
    story_neighbors(&game);
}

static void reload(void)
{
    uint8_t bytes[DAY_SAVE_BYTES];
    size_t size = day_encode(day,bytes);
    FirstDay restored;
    CHECK(size && day_decode(&restored,bytes,size) && restored.talks == day->talks);
    load(restored);
}

static void bakery(void)
{
    opening();
    day->saved_at = 100;
    reload();
    story_talk(&game,TALK_BAKERY);
    story_talk(&game,TALK_TOAST);
    CHECK(game.panel == NO_PANEL && !day->talks && !game.dirty);
    int before = story_stage(day);
    LevelProgress level = level_progress(day);
    uint64_t done = day_elapsed(day,day->saved_at+build_ticks(BAKERY_LOT));
    CHECK(done == (UINT64_C(1)<<BAKERY_LOT));
    story_build_feedback(&game,done,level,before);
    CHECK(day->talks == talk_bit(TALK_BAKERY));
    read_scene(TALK_BAKERY,9);
    wait();
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_BILL);
    act(ACT_TALK_SKIP,0);
    wait();
    CHECK(game.panel == NO_PANEL);
}

static void buns(void)
{
    bakery();
    int bun = job_slot(OVEN,0), toast = job_slot(OVEN,1);
    CHECK(day_start(day,bun,BUN) && day_start(day,toast,TOAST));
    act(ACT_COLLECT,bun);
    CHECK(game.panel == NO_PANEL && !(day->talks & TALK_BUN_PENDING));
    day_step(day,recipes[BUN].seconds*SIM_HZ);
    story_click(&game,day_lot_index(day,BAKERY_LOT));
    CHECK(game.panel == PRODUCTION_PANEL);
    act(ACT_COLLECT_ALL,toast);
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_TOAST && game.talk_index == 0);
    CHECK(story_line(TALK_TOAST,1)->who == COOK_SPEAKER && !story_line(TALK_TOAST,2));
    act(ACT_CLOSE,0);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == OVEN);
    story_talk_step(&game,TALK_PAUSE);
    CHECK(game.talk_pause == TALK_PAUSE);
    act(ACT_CLOSE,0);
    wait();
    reload();
    CHECK(day_start(day,bun,BUN));
    day_step(day,recipes[BUN].seconds*SIM_HZ);
    act(ACT_COLLECT,bun);
    CHECK(game.panel == NO_PANEL && !(day->talks & TALK_BUN_PENDING));

    // The first bun is collected during the pause. The pickup outlives
    // both the food in the pantry and the session that earned it.
    bakery();
    CHECK(day_start(day,bun,BUN));
    day_step(day,recipes[BUN].seconds*SIM_HZ);
    game.talk_pause = TALK_PAUSE;
    act(ACT_COLLECT,bun);
    CHECK(game.panel == NO_PANEL && (day->talks & TALK_BUN_PENDING));
    day->kitchen.stock[BUN] = 0;
    reload();
    frame();
    read_scene(TALK_TOAST,2);
}

static void offers(void)
{
    bakery();
    day->kitchen.xp = 800;
    game.tool = PLACE;
    frame();
    CHECK(game.panel == NO_PANEL);
    game.tool = BROWSE;
    game.pressed = true;
    frame();
    CHECK(game.panel == NO_PANEL);
    game.pressed = false;
    game.panel = PRODUCTION_PANEL;
    frame();
    CHECK(game.panel == PRODUCTION_PANEL);
    game.panel = NO_PANEL;
    frame();
    read_scene(TALK_POLICE,1);
    game.tool = PLACE;
    story_talk_step(&game,100*TALK_PAUSE);
    CHECK(game.talk_pause == TALK_PAUSE);
    game.tool = BROWSE;
    wait();
    CHECK(strstr(story_line(TALK_CINEMA,0)->text,"The critic wants"));
    read_scene(TALK_CINEMA,2);
    day->kitchen.xp = 100000;
    wait();
    read_scene(TALK_JAIL,1);
    reload();
    frame();
    CHECK(game.panel == NO_PANEL);

    // Place a site before the offer can speak. Even an unfinished site counts.
    bakery();
    day->kitchen.xp = 800;
    frame();
    act(ACT_TALK_SKIP,0);
    CHECK(day_begin_build(day,&game.town,(Object){CINEMA,10,16},1));
    wait();
    story_talk(&game,TALK_CINEMA);
    CHECK(game.panel == NO_PANEL && !(day->talks & talk_bit(TALK_CINEMA)));
    reload();
    frame();
    CHECK(game.panel == NO_PANEL);
}

static void rivalry(void)
{
    bakery();
    CHECK(day_expand(day,1) && day_start_clearing(day,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(day,&game.town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(day,&game.town,(Object){MOAI,10,1}));
    CHECK(day_build(day,&game.town,(Object){NET_STORE,10,5}));
    frame();
    CHECK(story_line(TALK_TUNA,5)->who == TUNA_SPEAKER);
    read_scene(TALK_TUNA,14);
    CHECK(day_begin_build(day,&game.town,(Object){CHUM_BUCKET,13,5},0));
    story_build_step(&game,build_ticks(CHUM_LOT));
    CHECK(game.arrivals && day->karen_line == 1 && game.panel == NO_PANEL);
    game.arrivals = 0;
    frame();
    CHECK(game.panel == NO_PANEL);
    story_talk(&game,TALK_KAREN); // Film just ended, still inside the live pause.
    CHECK(game.karen_pending && game.panel == NO_PANEL);
    wait();
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_KAREN);
    act(ACT_TALK_NEXT,0);
    reload();
    story_talk(&game,TALK_KAREN);
    CHECK(game.talk_index == 1 && !game.karen_pending);
    act(ACT_TALK_SKIP,0);
    FirstDay after_karen = *day;
    CHECK(day_expand(day,2));
    CHECK(day_begin_build(day,&game.town,(Object){CHUMINATOR,18,1},0));
    wait();
    CHECK(game.panel == NO_PANEL);
    load(after_karen);
    game.talk_pause = TALK_PAUSE;
    wait();
    CHECK(story_line(TALK_CRICKET,2)->who == CRICKET_SPEAKER);
    read_scene(TALK_CRICKET,9);
    wait();
    CHECK(game.panel == NO_PANEL);
    for (int n = 1; n <= 3; ++n) {
        CHECK(day_work_start(day,PLANKTON) && day_work_enter(day,PLANKTON));
        day_step(day,DRUM_TICKS);
        act(ACT_WORK_CLAIM,PLANKTON);
        CHECK(day->work_done[PLANKTON] == n);
        if (n == 1) {
            CHECK(story_line(TALK_CUSTOMER,4)->who == CUSTOMER_SPEAKER);
            read_scene(TALK_CUSTOMER,10);
        } else if (n == 2) {
            CHECK(story_line(TALK_CAUGHT,4)->face == FACE_ANNOYED);
            read_scene(TALK_CAUGHT,9);
        } else CHECK(game.panel == NO_PANEL);
        reload();
        frame();
        CHECK(game.panel == NO_PANEL);
        day_step(day,ACTIVITY_COOLDOWN_TICKS);
    }
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static void saves(void)
{
    rivalry();
    uint8_t bytes[DAY_SAVE_BYTES], copy[DAY_SAVE_BYTES];
    size_t size = day_encode(day,bytes);
    CHECK(size > 28 && !memcmp(bytes,"BBF1",4) && !memcmp(bytes+size-16,"TALK",4));
    FirstDay old = *day;
    old.talks = 0;
    old.work_done[PLANKTON] = 1;
    size_t length = day_encode(&old,copy);
    CHECK(size == length+28);
    load(old);
    frame();
    CHECK(game.panel == NO_PANEL && !day->talks && !game.dirty);
    CHECK(day_encode(day,bytes) == length && !memcmp(bytes,copy,length));
    day->work_done[PLANKTON] = 2;
    frame();
    CHECK(game.panel == NO_PANEL && !day->talks); // No second visit without the first.
    day->kitchen.xp = 800;
    frame();
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_POLICE && day->talks);
    CHECK(day->talks == (talk_past(&old) | talk_bit(TALK_POLICE)));
    size = day_encode(day,bytes);
    CHECK(size == length+28);
    uint32_t bad[] = {0,UINT32_MAX,day->talks | (1u<<29),day->talks | TALK_BUN_PENDING,
                      day->talks | talk_bit(TALK_JAIL),day->talks & ~talk_bit(TALK_CUSTOMER)};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        put32(bytes+size-8,bad[i]);
        uint32_t hash = 2166136261u;
        for (size_t j = 0; j < size-4; ++j) hash = (hash ^ bytes[j])*16777619u;
        put32(bytes+size-4,hash);
        FirstDay unchanged = *day;
        CHECK(!day_decode(day,bytes,size) && !memcmp(day,&unchanged,sizeof unchanged));
    }
}

int main(void)
{
    CHECK(!story_saved_line(day,TALK_BILL-1) && !story_saved_line(day,TALK_BILL+NEWCOMERS));
    buns();
    offers();
    saves();
    return 0;
}
