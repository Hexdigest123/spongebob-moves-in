/* One-time dialogue in a live town, a town returning from time away and a
 * town saved before TALK existed. No display or audio needed. */
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "dialogue.h"
#include "editor.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static FirstDay *const day = &game.day;
static void reload(void);

// Exercise the optional prize part with one of the prizes_test fixtures.
const bool prize_kinds[MAX_KINDS] = {[BENCH]=true};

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

// Close without a dismissal, then deliberately dismiss the restored page.
// The original run continues independently through the entire conversation.
static void interrupt_page(int scene, int index)
{
    static Game live;
    live = game;
    reload();
    frame();
    CHECK(game.panel == TALK_PANEL && game.talk_scene == scene && game.talk_index == index);
    CHECK(game.talk_return == NO_PANEL && !game.dirty);
    CHECK(day->kitchen.coins == live.day.kitchen.coins && day->kitchen.xp == live.day.kitchen.xp &&
          day->work_done[PLANKTON] == live.day.work_done[PLANKTON]);
    act(index % 2 ? ACT_CLOSE : ACT_TALK_SKIP,0);
    CHECK(game.panel == NO_PANEL && game.dirty && game.talk_pause == TALK_PAUSE);
    reload();
    frame();
    CHECK(game.panel != TALK_PANEL || game.talk_scene != scene);
    game = live;
}

static void read_scene(int scene, int count)
{
    CHECK(game.panel == TALK_PANEL && game.talk_scene == scene);
    CHECK(story_saved_line(day,scene) == &day->talk_page && (day->talks & talk_bit(scene)));
    FirstDay before = *day;
    before.talk_page = before.talk_moment = 0;
    for (int i = 0; i < count; ++i) {
        CHECK(game.panel == TALK_PANEL && game.talk_scene == scene && game.talk_index == i);
        CHECK(talk_resume(day) == scene && day->talk_page == i+1);
        const StoryLine *line = story_line(scene,i);
        CHECK(line && line->who >= 0 && line->who < SPEAKER_COUNT && line->face < FACE_COUNT);
        CHECK(line->text[0] && !strstr(line->text,"!!"));
        interrupt_page(scene,i);
        game.dirty = false;
        act(ACT_TALK_NEXT,0);
        CHECK(game.dirty);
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
    CHECK(restored.talk_moment == day->talk_moment && restored.talk_page == day->talk_page);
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
    LotMask done = day_elapsed(day,day->saved_at+build_ticks(BAKERY_LOT));
    CHECK(done == lot_bit(BAKERY_LOT));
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
    interrupt_page(TALK_TOAST,0);
    act(ACT_TALK_NEXT,0);
    interrupt_page(TALK_TOAST,1);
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
    day->kitchen.xp = passport_xp(JAIL_LEVEL);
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

static void net_store(void)
{
    bakery();
    CHECK(day_expand(day,1) && day_start_clearing(day,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(day,&game.town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(day,&game.town,(Object){MOAI,10,1}));
    CHECK(day_build(day,&game.town,(Object){NET_STORE,10,5}));
    frame();
    CHECK(story_line(TALK_TUNA,5)->who == TUNA_SPEAKER);
    read_scene(TALK_TUNA,14);
}

static void rivalry(void)
{
    net_store();
    CHECK(day_begin_build(day,&game.town,(Object){CHUM_BUCKET,13,5},0));
    story_build_step(&game,build_ticks(CHUM_LOT));
    CHECK(game.arrivals && day->karen_line == 1 && game.panel == NO_PANEL);
    game.arrivals = day->pending_movies = 0;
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

static void place(int kind)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object site = {kind,x,y};
            if (day_check(day,&game.town,site,-1) != PLACE_OK) continue;
            CHECK(day_begin_build(day,&game.town,site,0));
            return;
        }
    CHECK(!"No space for the site");
}

static void home_offers(void)
{
    CHECK(talk_bit(TALK_JELLYSPOTTERS) == (1u<<12) && talk_bit(TALK_SPITOON) == (1u<<13));
    CHECK(story_line(TALK_JELLYSPOTTERS,0)->who == REALTOR_SPEAKER);
    CHECK(story_line(TALK_SPITOON,0)->who == REALTOR_SPEAKER);
    net_store();
    day->kitchen.coins = 500000;
    day->kitchen.xp = passport_xp(REG_LEVEL)-2;
    day->fishing_done = KEVIN_CATCHES-1;
    CHECK(!day_unlocked(day,KEVIN_LOT) && !day_unlocked(day,REG_LOT));
    wait();
    read_scene(TALK_POLICE,1);
    wait();
    read_scene(TALK_CINEMA,2);
    wait();
    read_scene(TALK_JAIL,1);
    wait();
    CHECK(game.panel == NO_PANEL);
    FirstDay before = *day;

    // Completing a trip alone earns nothing. Collecting it reaches both
    // thresholds. A pause and a reload must keep both announcements.
    CHECK(day_fish_start(day,SPONGEBOB,false));
    fishing_step(day,FISH_TICKS);
    frame();
    CHECK(game.panel == NO_PANEL && day->fishing_done == KEVIN_CATCHES-1);
    game.talk_pause = TALK_PAUSE;
    act(ACT_FISH_CLAIM,SPONGEBOB);
    CHECK(day_unlocked(day,KEVIN_LOT) && day_unlocked(day,REG_LOT));
    CHECK(game.panel == NO_PANEL && (day->talks & TALK_HOME_PENDING));
    FirstDay both = *day;
    reload();
    frame();
    read_scene(TALK_JELLYSPOTTERS,1);
    wait();
    read_scene(TALK_SPITOON,1);
    reload();
    frame();
    CHECK(game.panel == NO_PANEL && !(day->talks & TALK_HOME_PENDING));

    // A town saved before either home existed may already have TALK.
    // Ignore only the newly added offers, with no change to the save.
    both.talks = before.talks;
    load(both);
    frame();
    CHECK(game.panel == NO_PANEL && !game.dirty && day->talks == before.talks);
    both.talks &= ~talk_bit(TALK_JAIL);
    load(both);
    frame();
    read_scene(TALK_JAIL,1);
    wait();
    CHECK(game.panel == NO_PANEL);
    both.talks = 0;
    load(both);
    frame();
    CHECK(game.panel == NO_PANEL && !day->talks && !game.dirty);

    FirstDay angler = before;
    angler.fishing_done = KEVIN_CATCHES;
    load(angler);
    CHECK(day_credit(day,(Payout){0,2,0}));
    game.tool = PLACE;
    frame();
    CHECK(game.panel == NO_PANEL);
    reload();
    frame();
    read_scene(TALK_SPITOON,1);
    wait();
    CHECK(game.panel == NO_PANEL);

    // Both sites are placed while their offers wait. Carry the construction
    // timers, a running inspection, the wardrobe and a prize through BBF1.
    load(before);
    game.panel = BUILD_PANEL;
    ++day->fishing_done;
    CHECK(day_credit(day,(Payout){0,2,0}));
    frame();
    CHECK(game.panel == BUILD_PANEL);
    game.panel = NO_PANEL;
    CHECK(day_build_facing(day,&game.town,(Object){CINEMA,10,16},1));
    place(JELLY_STAND);
    place(SALTY_SPITOON);
    CHECK(day_welcome_gene(day) && day_critic_start(day) && day_critic_arrive(day));
    CHECK(day_tuxedo_start(day) && day_work_enter(day,SQUIDWARD));
    CHECK(outfit_earn(day,OUTFIT_TREE) && outfit_wear(day,PATRICK,OUTFIT_TREE) && prize_win(day,BENCH));
    reload();
    frame();
    CHECK(game.panel == NO_PANEL && day->construction[KEVIN_LOT] && day->construction[REG_LOT]);
    CHECK(day->critic.phase == CRITIC_LOOKING && day_tuxedo_running(day));
    CHECK(outfit_worn(day,PATRICK) == OUTFIT_TREE && prize_count(day,BENCH) == 1);
    CHECK(day_build_step(day,MAX_BUILD_TICKS) == (lot_bit(KEVIN_LOT) | lot_bit(REG_LOT)));
    reload();
    frame();
    CHECK(game.panel == NO_PANEL && day_present(day,KEVIN) && day_present(day,REG));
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
    act(ACT_TALK_NEXT,0); // Finish returns the part to the original mask alone.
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

static void page_saves(void)
{
    opening();
    for (int scene = 0; scene < TALK_COUNT; ++scene) {
        if (!talk_bit(scene)) continue;
        int n = 0;
        while (story_line(scene,n)) ++n;
        CHECK(n && n == talk_pages(day,scene));
    }
    CHECK(day_expand(day,1));
    story_build_step(&game,build_ticks(BAKERY_LOT));
    CHECK(game.panel == TALK_PANEL && talk_resume(day) == TALK_BAKERY);
    CHECK(talk_pages(day,TALK_BAKERY) == 3);
    for (int page = 1; page <= 3; ++page) {
        reload();
        frame();
        CHECK(game.talk_scene == TALK_BAKERY && game.talk_index == page-1 && game.pending_talk == TALK_LAND);
        if (page < 3) act(ACT_TALK_NEXT,0);
    }
    uint8_t bytes[DAY_SAVE_BYTES], copy[DAY_SAVE_BYTES];
    size_t n = day_encode(day,bytes);
    CHECK(n > 36 && !memcmp(bytes+n-24,"TALK",4) && bytes[n-20] == 12);
    CHECK(bytes[n-12] == 1 && bytes[n-8] == 3);
    FirstDay before = *day;
    const uint32_t bad[][2] = {
        {0,0}, {0,1}, {1,0}, {1,4}, {1,UINT32_MAX}, {2,1}, {3,1},
        {TALK_BUN_PENDING,1}, {TALK_HOME_PENDING,1}, {1u<<31,1}
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        memcpy(copy,bytes,n);
        put32(copy+n-12,bad[i][0]);
        put32(copy+n-8,bad[i][1]);
        uint32_t hash = 2166136261u;
        for (size_t j = 0; j < n-4; ++j) hash = (hash ^ copy[j])*16777619u;
        put32(copy+n-4,hash);
        CHECK(!day_decode(day,copy,n) && !memcmp(day,&before,sizeof before));
        FirstDay invalid = before;
        invalid.talk_moment = bad[i][0];
        invalid.talk_page = (int)bad[i][1];
        if (invalid.talk_moment || invalid.talk_page) CHECK(!day_encode(&invalid,copy));
    }
    act(ACT_TALK_NEXT,0);
    wait();
    read_scene(TALK_LAND,2);
    reload();
    frame();
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_BILL);
}

static void interrupted_welcome(void)
{
    net_store();
    place(CHUM_BUCKET);
    day->kitchen.xp = 475;
    wait();
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_POLICE);
    story_build_step(&game,MAX_BUILD_TICKS);
    CHECK(game.arrivals && day->karen_line == 1 && talk_resume(day) == TALK_POLICE);
    reload();
    CHECK(!game.arrivals && day->pending_movies == resident_bit(PLANKTON));
    story_talk(&game,TALK_KAREN);
    frame();
    CHECK(game.panel == NO_PANEL);
    day->pending_movies = 0;
    story_talk(&game,TALK_KAREN);
    act(ACT_TALK_NEXT,0);
    reload();
    story_talk(&game,TALK_KAREN);
    CHECK(game.talk_index == 1 && talk_resume(day) == TALK_POLICE);
    act(ACT_TALK_SKIP,0);
    FirstDay after_karen = *day;
    wait();
    read_scene(TALK_POLICE,1);
    wait();
    read_scene(TALK_CRICKET,9);

    // The map is usable during the pause after Karen. If the player builds
    // the station then, its suspended offer must no longer block a save.
    load(after_karen);
    game.talk_pause = TALK_PAUSE;
    place(WANTED_POSTER);
    CHECK(talk_resume(day) == TALK_POLICE && day->talk_page == 1);
    place(POLICE_STATION);
    frame();
    CHECK(day_valid(day) && !day->talk_moment && !day->talk_page);
    CHECK(day->talks & talk_bit(TALK_POLICE));
    reload();
    frame();
    read_scene(TALK_CRICKET,9);
    wait();
    CHECK(game.panel == NO_PANEL && day->construction[POLICE_LOT]);
}

// Plankton is already waiting when the player leaves. Sandy finishes while
// away. Both invitations must survive another save before either can play.
static void offline_arrival(void)
{
    net_store();
    CHECK(day_expand(day,2));
    place(TREEDOME);
    place(CHUM_BUCKET);
    day->construction[CHUM_LOT] = 1;
    day->construction[SANDY_LOT] = 2;
    day->kitchen.xp = 475;
    wait();
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_POLICE);
    story_build_step(&game,1);
    reload();
    CHECK(day->pending_movies == resident_bit(PLANKTON) && day->kitchen.xp == 485);

    LevelProgress before = level_progress(day);
    int stage = story_stage(day);
    LotMask opened = day_elapsed(day,day->saved_at+SIM_HZ);
    CHECK(opened == lot_bit(SANDY_LOT));
    story_build_feedback(&game,opened,before,stage);
    CHECK(game.arrivals == resident_bit(SANDY) && game.panel == NO_PANEL);
    reload();
    frame();
    CHECK(game.panel == NO_PANEL && day->kitchen.xp == 495);
    CHECK(day->pending_movies == (resident_bit(SANDY) | resident_bit(PLANKTON)));
    CHECK(day->karen_line == 1 && talk_resume(day) == TALK_POLICE && day->talk_page == 1);
    CHECK(!day_elapsed(day,day->saved_at+SIM_HZ) && day->kitchen.xp == 495);
}

static void film_saves(void)
{
    net_store();
    CHECK(day_expand(day,2));
    place(TREEDOME);
    place(CHUM_BUCKET);
    game.panel = TASK_PANEL;
    day->kitchen.xp = INT_MAX;
    story_build_step(&game,MAX_BUILD_TICKS);
    CHECK(!day->pending_movies && !day->karen_line && !game.arrivals);
    CHECK(day->construction[SANDY_LOT] == 1 && day->construction[CHUM_LOT] == 1);
    FirstDay sites = *day;
    day->kitchen.xp = 455;
    story_build_step(&game,1);
    CHECK(game.panel == TASK_PANEL && day->kitchen.xp == 475);
    CHECK(day->pending_movies == (resident_bit(SANDY) | resident_bit(PLANKTON)));
    story_talk_step(&game,TALK_PAUSE);
    CHECK(game.talk_pause == TALK_PAUSE);
    uint8_t bytes[DAY_SAVE_BYTES], old[DAY_SAVE_BYTES];
    FirstDay restored, complete = *day;
    complete.pending_movies = 0;
    // Both a bare image and a town already carrying TALK keep their bytes.
    for (int bare = 0; bare <= 1; ++bare) {
        if (bare) complete.talks = 0;
        size_t n = day_encode(&complete,old);
        CHECK(n && day_decode(&restored,old,n) && !restored.pending_movies);
        CHECK(day_encode(&restored,bytes) == n && !memcmp(old,bytes,n));
        for (unsigned mask = MOVE_IN_FILMS; mask; mask = (mask-1) & MOVE_IN_FILMS) {
            restored.pending_movies = mask;
            size_t len = day_encode(&restored,bytes);
            CHECK(len == n+(bare ? 28 : 12) && !memcmp(bytes+len-16,"FILM\4\0\0\0",8));
            CHECK(day_decode(&restored,bytes,len) && restored.pending_movies == mask);
            restored.pending_movies = 0;
            CHECK(day_encode(&restored,bytes) == n && !memcmp(old,bytes,n));
        }
    }

    // Correct the envelope checksum so invalid payloads reach the reader.
    size_t n = day_encode(day,bytes);
    CHECK(n > 16);
    for (int bit = -1; bit < 32; ++bit) {
        unsigned mask = bit < 0 ? 0 : 1u<<bit;
        if (mask & MOVE_IN_FILMS) continue;
        put32(bytes+n-8,mask);
        uint32_t hash = 2166136261u;
        for (size_t j = 0; j < n-4; ++j) hash = (hash ^ bytes[j])*16777619u;
        put32(bytes+n-4,hash);
        restored = complete;
        CHECK(!day_decode(&restored,bytes,n) && !memcmp(&restored,&complete,sizeof complete));
        restored.pending_movies = mask;
        if (mask) CHECK(!day_encode(&restored,bytes));
    }
    sites.kitchen.xp = 455;
    CHECK(day_valid(&sites));
    sites.pending_movies = resident_bit(SANDY);
    CHECK(!day_encode(&sites,bytes));
    for (int line = 0; line <= KAREN_LINES; ++line) {
        day->karen_line = line;
        CHECK(day_valid(day) == (line == 1));
    }
}

static void first_queue(void)
{
    opening();
    act(ACT_GUIDE,0);
    story_build_step(&game,build_ticks(BAKERY_LOT));
    CHECK(game.panel == TASK_PANEL && game.pending_talk == TALK_BAKERY);
    reload();
    frame();
    read_scene(TALK_BAKERY,9);
    wait();
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_BILL);

    // A mature save with no TALK must stay byte-identical until the
    // first fresh offer. A refused claim is still just a ready trip.
    net_store();
    day->kitchen.coins = 500000;
    day->kitchen.xp = passport_xp(REG_LEVEL)-2;
    day->fishing_done = KEVIN_CATCHES-1;
    place(FIELDS_SIGN);
    story_build_step(&game,MAX_BUILD_TICKS);
    day->talks = 0;
    reload();
    uint8_t bytes[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    size_t n = day_encode(day,bytes);
    frame();
    CHECK(!game.dirty && game.panel == NO_PANEL && !day->talks);
    CHECK(n && day_encode(day,again) == n && !memcmp(bytes,again,n));
    act(ACT_FIELDS,SPONGEBOB);
    CHECK(game.panel == DESTINATION_PANEL);
    CHECK(day_fields_start(day,SPONGEBOB,false) && fishing_step(day,FIELDS_TICKS));
    int jelly = day->jelly;
    day->jelly = INT_MAX;
    act(ACT_FISH_CLAIM,SPONGEBOB);
    CHECK(!day->talks && day->fishing_done == KEVIN_CATCHES-1);
    day->jelly = jelly;
    act(ACT_FISH_CLAIM,SPONGEBOB);
    CHECK(day->fishing_done == 25 && day->kitchen.xp == 52275 && game.panel == DESTINATION_PANEL);
    CHECK(day->talks & TALK_HOME_PENDING);
    FirstDay earned = *day;
    for (int placed = 0; placed < 4; ++placed) {
        load(earned);
        if (placed & 1) place(JELLY_STAND);
        if (placed & 2) place(SALTY_SPITOON);
        reload();
        frame();
        if (!(placed & 1)) { read_scene(TALK_JELLYSPOTTERS,1); wait(); }
        if (!(placed & 2)) { read_scene(TALK_SPITOON,1); wait(); }
        CHECK(game.panel == NO_PANEL && day->fishing_done == 25 && day->kitchen.xp == 52275);
    }

    // An ordinary offer also survives, with no home flag and no old lessons.
    bakery();
    day->talks = 0;
    reload();
    game.tool = PLACE;
    day->kitchen.xp = 475;
    frame();
    CHECK(game.dirty && game.panel == NO_PANEL && !(day->talks & TALK_HOME_PENDING));
    reload();
    frame();
    read_scene(TALK_POLICE,1);
    wait();
    CHECK(game.panel == NO_PANEL);
}

int main(void)
{
    CHECK(!story_saved_line(day,TALK_BILL-1) && !story_saved_line(day,TALK_BILL+NEWCOMERS));
    buns();
    offers();
    saves();
    home_offers();
    page_saves();
    interrupted_welcome();
    offline_arrival();
    film_saves();
    first_queue();
    return 0;
}
