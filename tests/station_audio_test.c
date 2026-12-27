/* Headless station interactions. LoadWave only decodes; never open a device. */
#include "editor.h"
#include "core/city_internal.h"
#include "core/elapsed.h"
#include "platform/mixer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static AudioCue act(ActionType type, int value)
{
    game.cue = CUE_NONE;
    game.speech = SPEECH_NONE;
    editor_action(&game,(Action){type,value});
    return game.cue;
}

static AudioCue select_building(int index)
{
    game.cue = CUE_NONE;
    story_click(&game,index);
    return game.cue;
}

static AudioCue button(int x, int y, ActionType type, int value)
{
    game.pointer = (Vector2){x,y};
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == type && hit.value == value);
    return act(hit.type,hit.value);
}

static void town(void)
{
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    CHECK(day_town(&game.day,&game.town));
    story_camera(&game.camera);
    CHECK(select_building(0) == CUE_NONE && game.panel == NO_PANEL);
    CHECK(day_build(&game.day,&game.town,(Object){PINEAPPLE,11,22}));
    story_neighbors(&game);
    CHECK(select_building(day_lot_index(&game.day,PINEAPPLE_LOT)) == CUE_NONE); // Rent only
}

static void grill(void)
{
    town();
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    int first = job_slot(GRILL,0), second = job_slot(GRILL,1);
    CHECK(act(ACT_FIND,KRUSTY_KRAB) == CUE_TAP && game.find_index == 0);
    CHECK(act(ACT_RESIDENT,SPONGEBOB) == CUE_TAP && game.speech == SPEECH_SELECT);
    CHECK(select_building(0) == CUE_KK_SELECT && game.speech == SPEECH_SELECT);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == GRILL);
    CHECK(select_building(0) == CUE_NONE);
    CHECK(act(ACT_UPGRADE_PANEL,GRILL) == CUE_OPEN);
    CHECK(act(ACT_CLOSE,0) == CUE_CLOSE && game.panel == PRODUCTION_PANEL);

    // Missing ingredients, a stale action and an occupied grill stay quiet.
    CHECK(button(1060,530,ACT_BLOCK,0) == CUE_NONE);
    CHECK(act(ACT_START_JOB,BURGER) == CUE_NONE);
    CHECK(act(ACT_START_JOB,LETTUCE) == CUE_NONE);
    CHECK(button(1060,345,ACT_START_JOB,PATTY) == CUE_GRILL);
    CHECK(button(1060,437,ACT_START_JOB,KETCHUP) == CUE_GRILL_PREP);
    CHECK(k->jobs[first].food == PATTY && k->jobs[second].food == KETCHUP);
    CHECK(button(1060,345,ACT_BLOCK,0) == CUE_NONE);
    CHECK(act(ACT_START_ALL,PATTY) == CUE_NONE && act(ACT_COLLECT,second) == CUE_NONE);
    CHECK(day_production_step(d,4*SIM_HZ,false));
    CHECK(button(950,200,ACT_COLLECT,second) == CUE_INGREDIENT);
    CHECK(act(ACT_COLLECT,second) == CUE_NONE && k->jobs[first].ticks > 0);

    // Work on a second station; a pickup on the map follows its own slot.
    act(ACT_CLOSE,0);
    CHECK(select_building(2) == CUE_OPEN && game.station == FARM);
    CHECK(act(ACT_START_ALL,LETTUCE) == CUE_PLANT);
    CHECK(day_production_step(d,26*SIM_HZ,false));
    CHECK(act(ACT_COLLECT,first) == CUE_NONE);
    CHECK(act(ACT_COLLECT_ALL,job_slot(FARM,0)) == CUE_HARVEST);
    act(ACT_CLOSE,0);
    game.encounters.cue = CUE_CHASE;
    CHECK(act(ACT_COLLECT,first) == CUE_COLLECT && game.encounters.cue == CUE_CHASE);
    CHECK(k->stock[PATTY] == 1 && k->stock[KETCHUP] == 1);
    CHECK(select_building(0) == CUE_KK_SELECT);
    CHECK(button(1060,530,ACT_START_JOB,BURGER) == CUE_GRILL);
    CHECK(day_production_step(d,120*SIM_HZ,false));
    CHECK(act(ACT_COLLECT,first) == CUE_COLLECT && k->stock[BURGER] == 1);
}

static void mixed_batches(void)
{
    town();
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    int first = job_slot(GRILL,0), second = job_slot(GRILL,1);
    k->stock[TOMATO] = 8;
    select_building(0);
    for (int blocked = 0; blocked < 2; ++blocked) {
        CHECK(act(ACT_START_JOB,PATTY) == CUE_GRILL);
        CHECK(act(ACT_START_JOB,KETCHUP) == CUE_GRILL_PREP);
        CHECK(day_production_step(d,30*SIM_HZ,false));
        if (blocked) k->stock[KETCHUP] = day_stock_limit(d,KETCHUP);
        CHECK(act(ACT_COLLECT_ALL,second) == (blocked ? CUE_COLLECT : CUE_INGREDIENT));
        CHECK(k->jobs[first].food == -1 && k->jobs[second].food == (blocked ? KETCHUP : -1));
    }
    CHECK(act(ACT_COLLECT,second) == CUE_OPEN && game.panel == FULL_PANEL);
    CHECK(act(ACT_COLLECT,second) == CUE_NONE);
    --k->stock[KETCHUP];
    CHECK(act(ACT_COLLECT,second) == CUE_INGREDIENT);
    // VeggieItemStarted has no staged voice. Use the existing grill fallback.
    CHECK(act(ACT_START_JOB,SALAD) == CUE_GRILL && game.speech == SPEECH_NONE);
}

static void simultaneous_opening(void)
{
    town();
    FirstDay *d = &game.day;
    d->harvests = 63;
    d->kitchen.coins = 500;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,20,21}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_begin_build(d,&game.town,(Object){BAKERY,20,9},0));
    select_building(0);
    CHECK(act(ACT_START_ALL,PATTY) == CUE_GRILL && available_slot(&game) == -1);
    story_build_step(&game,build_ticks(BAKERY_LOT));
    CHECK(day_built(d,BAKERY_LOT) && game.cue == CUE_GRILL);
    act(ACT_TALK_SKIP,0);
    act(ACT_CLOSE,0);
    CHECK(select_building(day_lot_index(d,BAKERY_LOT)) == CUE_OPEN);
    CHECK(act(ACT_START_JOB,BUN) == CUE_PREP);
    act(ACT_CLOSE,0);

    d->kitchen.coins = 5000;
    CHECK(day_expand(d,1) && day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&game.town,(Object){MOAI,10,1}));
    CHECK(day_build(d,&game.town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(d,&game.town,(Object){NET_STORE,12,5}));
    CHECK(select_building(day_lot_index(d,PINEAPPLE_LOT)) == CUE_HOME_SELECT);
    CHECK(game.station == HOME_KITCHEN && day_valid(d));
}

static void second_locations(void)
{
    town();
    CityBranch shops[] = {
        {.station=SHAKE_BAR,.number=2,.slots=2,.construction=1},
        {.station=GRILL,.number=2,.slots=2},
        {.station=OVEN,.number=2,.slots=3},
        {.station=FRUIT,.number=2,.slots=2},
        {.station=JUICER,.number=2,.slots=2},
        {.station=FREEZER,.number=2,.slots=1},
        {.station=FLORIST,.number=2,.slots=1},
        {.station=PERFUMERY,.number=2,.slots=1}
    };
    size_t count = sizeof shops/sizeof *shops;
    for (size_t i = 0; i < count; ++i)
        for (int j = 0; j < BRANCH_JOB_COUNT; ++j) shops[i].jobs[j].food = -1;
    City city = {.story=&game.day,.attached=true,.branches=shops,.branch_count=count,.branch_capacity=count};
    game.city = &city;
    game.day.branch_sites = branch_site_bit(SHAKE_BAR,2);
    game.cue = CUE_NONE;
    shops[1].jobs[0] = (Job){PATTY,1};
    BranchSites sites = game.day.branch_sites;
    city_houses_away(&city,1,false);
    CHECK(!branch_sites_any(game.day.branch_sites) && !shops[0].construction && restaurant_ready_count(&city) == 1);
    restaurant_queue_openings(&game,sites);
    editor_message(&game,"Another building opened.");
    restaurant_open_notice(&game);
    CHECK(branch_sites_any(game.pending_branch_open) && !strcmp(game.message,"Another building opened."));
    game.message_time = 0;
    restaurant_open_notice(&game);
    CHECK(!branch_sites_any(game.pending_branch_open) && game.message_time > 0 &&
          !strcmp(game.message,"KelpShake 2 is open with 2 blenders!"));

    // Both workers can finish on the same tick, during play or while away.
    // Preserve each opening behind the earlier notice, with no repeat on resume.
    const char *const notices[STATION_COUNT] = {
        [OVEN]="Bakery 2 is open with 3 ovens!", [FRUIT]="Barg'N-Mart 2 is open with 2 fruit slots!",
        [JUICER]="Juice Bar 2 is open with 2 presses!", [FREEZER]="Ice Cream Shop 2 is open with 1 freezer!",
        [FLORIST]="Flower Shop 2 is open with 1 slot!", [PERFUMERY]="Perfume Shop 2 is open with 1 slot!"
    };
    for (size_t i = 2; i < count; i += 2) {
        for (int away = 0; away < 2; ++away) {
            sites = branch_site_bit(shops[i].station,2);
            branch_site_set(&sites,shops[i+1].station,2,true);
            game.day.branch_sites = sites;
            shops[i].construction = shops[i+1].construction = 20;
            if (away) city_houses_away(&city,1,true);
            else CHECK(city_street_step(&city,1,true));
            restaurant_queue_openings(&game,sites);
            CHECK(branch_sites_equal(game.pending_branch_open,sites));
            restaurant_open_notice(&game);
            CHECK(branch_sites_equal(game.pending_branch_open,sites));
            for (size_t j = i; j <= i+1; ++j) {
                game.message_time = 0;
                restaurant_open_notice(&game);
                CHECK(game.message_time > 0 && !strcmp(game.message,notices[shops[j].station]));
                branch_site_set(&sites,shops[j].station,2,false);
                CHECK(branch_sites_equal(game.pending_branch_open,sites));
            }
            CHECK(!branch_sites_any(game.day.branch_sites));
        }
    }
    game.message_time = 0;
    restaurant_open_notice(&game);
    CHECK(!game.message_time && game.cue == CUE_NONE);

    // The offline pickup stays put. A new order at either address can finish
    // alone or together, and a higher-priority action wins for that frame.
    shops[0].jobs[0] = (Job){KELP_SHAKE,1};
    shops[1].jobs[1] = (Job){KETCHUP,2};
    for (int i = 0; i < 3; ++i) {
        int before = restaurant_ready_count(&city);
        game.cue = CUE_NONE;
        city_street_step(&city,1,false);
        restaurant_ready_cue(&game,before);
        CHECK(game.cue == (i < 2 ? CUE_READY : CUE_NONE));
    }
    shops[0].jobs[1] = (Job){KELP_SHAKE,20};
    shops[1].jobs[0] = (Job){PATTY,20};
    shops[4].jobs[1] = (Job){APPLE_JUICE,20};
    shops[5].slots = FREEZER_COUNT;
    shops[5].jobs[FREEZER_COUNT-1] = (Job){SEA_SALT,20};
    shops[6].slots = shops[7].slots = GIFT_SLOTS;
    shops[6].jobs[GIFT_SLOTS-1] = (Job){BOUQUET,20};
    shops[7].jobs[GIFT_SLOTS-1] = (Job){CAPSIZE,20};
    int before = restaurant_ready_count(&city);
    CHECK(city_street_step(&city,1,true) && restaurant_ready_count(&city) == before+6);
    restaurant_ready_cue(&game,before);
    CHECK(game.cue == CUE_READY);
    game.cue = CUE_COLLECT;
    restaurant_ready_cue(&game,before);
    CHECK(game.cue == CUE_COLLECT);
    game.city = NULL;
}

static void simultaneous_openings(int first)
{
    town();
    CityBranch shops[2] = {0};
    City city = {.story=&game.day,.attached=true,.branches=shops,.branch_count=2,.branch_capacity=2};
    game.city = &city;
    for (int s = 0; s < STATION_COUNT; ++s) {
        int slots = branch_slots(s);
        if (!slots) continue;
        // Same chain, same deadline. Only the second grill waits for a ribbon.
        for (int i = 0; i < 2; ++i) {
            shops[i] = (CityBranch){.station=s,.number=i+first,.slots=slots,.construction=1};
            for (int j = 0; j < BRANCH_JOB_COUNT; ++j) shops[i].jobs[j].food = -1;
            branch_site_set(&game.day.branch_sites,s,i+first,true);
        }
        BranchSites sites = game.day.branch_sites;
        bool ribbon = first == 2 && s == GRILL;
        city_houses_away(&city,1,false);
        CHECK(!branch_sites_any(game.day.branch_sites) && shops[0].opening == ribbon && !shops[1].opening);
        restaurant_queue_openings(&game,sites);
        CHECK(branch_site_has(game.pending_branch_open,s,first+1));
        CHECK(branch_site_has(game.pending_branch_open,s,first) == !ribbon);
        if (ribbon) branch_site_set(&sites,GRILL,2,false);
        for (int n = first+ribbon; n <= first+1; ++n) {
            game.message_time = 0;
            restaurant_open_notice(&game);
            CHECK(game.message_time > 0 && !strcmp(game.message,
                  TextFormat("%s %d is open with %s!",chain_name(s),n,branch_capacity_label(s))));
            branch_site_set(&sites,s,n,false);
            CHECK(branch_sites_equal(game.pending_branch_open,sites));
        }
        CHECK(!branch_sites_any(game.pending_branch_open));
    }
    shops[1].jobs[0] = (Job){CAPSIZE,1};
    int before = restaurant_ready_count(&city);
    game.cue = CUE_NONE;
    CHECK(city_street_step(&city,1,false));
    restaurant_ready_cue(&game,before);
    CHECK(game.cue == CUE_READY && restaurant_ready_count(&city) == before+1);
    game.city = NULL;
}

// A second batch can open before the first notice is shown. Mix the first
// and last targets of each location number across all available mask words.
static void queued_openings(void)
{
    town();
    BranchSites before = {0};
    for (int n = 2; n <= BRANCH_LIMIT; ++n) {
        branch_site_set(&before,PERFUMERY,n,true);
        branch_site_set(&before,GRILL,n,true);
        branch_site_set(&game.day.branch_sites,GRILL,n,true);
    }
    restaurant_queue_openings(&game,before);
    for (int n = 2; n <= BRANCH_LIMIT; ++n) {
        CHECK(branch_site_has(game.pending_branch_open,PERFUMERY,n));
        CHECK(!branch_site_has(game.pending_branch_open,GRILL,n));
    }
    before = game.day.branch_sites;
    game.day.branch_sites = (BranchSites){0};
    restaurant_queue_openings(&game,before);
    for (int n = 2; n <= BRANCH_LIMIT; ++n) {
        if (n > 2) {
            game.message_time = 0;
            restaurant_open_notice(&game);
            CHECK(game.message_time > 0 && strstr(game.message,TextFormat("Krusty Krab %d is open",n)));
        }
        game.message_time = 0;
        restaurant_open_notice(&game);
        CHECK(game.message_time > 0 && strstr(game.message,TextFormat("Perfume Shop %d is open",n)));
    }
    CHECK(!branch_sites_any(game.pending_branch_open));
}

// One order finishing on every step is worse than any real town.
static int order_calls_in(int seconds, int ticks)
{
    int calls = 0;
    for (int t = 0; t < seconds*SIM_HZ; t += ticks) {
        game.cue = CUE_READY;
        restaurant_order_call(&game,ticks,false);
        calls += game.cue == CUE_READY;
    }
    return calls;
}

static void order_calls(void)
{
    // Every order rings until the City adds more slots than a Story town can have.
    town();
    CHECK(!restaurant_order_pause(&game) && order_calls_in(10,1) == 10*SIM_HZ && !game.order_quiet);

    CityBranch shops[(BRANCH_LIMIT-1)*STATION_COUNT] = {0};
    City city = {.story=&game.day,.attached=true,.branches=shops,.branch_capacity=sizeof shops/sizeof *shops};
    game.city = &city;
    int slots = 0, last = 0;
    for (int s = 0; s < STATION_COUNT; ++s) slots += day_slots(&game.day,s);
    for (int n = 2; n <= BRANCH_LIMIT; ++n)
        for (int s = 0; s < STATION_COUNT; ++s) {
            if (!branch_slots(s)) continue;
            int full = s == FREEZER ? FREEZER_COUNT : s == FLORIST || s == PERFUMERY ? GIFT_SLOTS : branch_slots(s);
            shops[city.branch_count++] = (CityBranch){.station=s,.number=n,.slots=full};
            slots += full;
            int pause = restaurant_order_pause(&game);
            CHECK(pause >= last && pause <= 60*SIM_HZ && (pause > 0) == (slots > STORY_JOBS));
            CHECK(pause == 60*SIM_HZ || slots <= STORY_JOBS || pause == (slots-STORY_JOBS)*3*SIM_HZ/10);
            last = pause;
        }
    CHECK(last == 60*SIM_HZ);
    shops[0].construction = 1; // A site has no orders yet.
    CHECK(restaurant_order_pause(&game) == 60*SIM_HZ);

    // The largest towns hear one call a minute at any frame rate.
    CHECK(order_calls_in(600,1) == 10);
    game.order_quiet = 0;
    CHECK(order_calls_in(600,2) == 10 && game.order_quiet > 0);

    // Other sounds pass and leave the pause alone. An opening rings in the middle of it.
    game.order_quiet = 30*SIM_HZ;
    game.cue = CUE_COLLECT;
    restaurant_order_call(&game,1,false);
    CHECK(game.cue == CUE_COLLECT && game.order_quiet == 30*SIM_HZ-1);
    game.cue = CUE_READY;
    restaurant_order_call(&game,1,true);
    CHECK(game.cue == CUE_READY && game.order_quiet == 60*SIM_HZ);
    game.cue = CUE_READY;
    restaurant_order_call(&game,1,false);
    CHECK(game.cue == CUE_NONE && game.order_quiet == 60*SIM_HZ-1);

    // The next town starts without a pause.
    town();
    CHECK(!game.order_quiet && !game.city);
}

static void mix(void)
{
    Wave theme = LoadWave("assets/moves-in/audio/effects/PirateTheme.wav");
    CHECK(IsWaveValid(theme) && theme.channels == 2 && theme.sampleRate == 44100 && theme.frameCount == 106264);
    UnloadWave(theme);
    Wave laugh = LoadWave("assets/moves-in/characters/mr-krabs/voice/en/Krabs_Laugh.wav");
    CHECK(IsWaveValid(laugh) && laugh.channels == 2 && laugh.frameCount == 48384);
    UnloadWave(laugh);
    Wave hey = LoadWave("assets/moves-in/characters/pearl/voice/en/PK_43_EN.wav");
    CHECK(IsWaveValid(hey) && hey.channels == 1 && hey.frameCount == 36326);
    UnloadWave(hey);

    const struct { AudioCue event, sound, fallback; } routes[] = {
        {CUE_KK_SELECT,CUE_KK_SELECT,CUE_OPEN}, {CUE_HOME_SELECT,CUE_MEOW,CUE_OPEN},
        {CUE_KRABS_LAUGH,CUE_KRABS_LAUGH,CUE_TAP},
        {CUE_PEARL_HEY,CUE_PEARL_HEY,CUE_TAP},
        {CUE_GRILL_PREP,CUE_PLANT,CUE_GRILL}, {CUE_PREP,CUE_PLANT,CUE_BAKE},
        {CUE_INGREDIENT,CUE_HARVEST,CUE_COLLECT},
    };
    for (size_t i = 0; i < sizeof routes / sizeof *routes; ++i) {
        CHECK(mixer_action_sound(routes[i].event,true) == routes[i].sound);
        CHECK(mixer_action_sound(routes[i].event,false) == routes[i].fallback);
    }
    AudioSettings *s = &game.sound;
    s->level[MIX_EFFECTS] = 50;
    const AudioCue sounds[] = {CUE_KK_SELECT,CUE_MEOW,CUE_GRILL,CUE_PLANT,CUE_HARVEST,CUE_COLLECT,CUE_READY};
    for (size_t i = 0; i < sizeof sounds / sizeof *sounds; ++i) {
        CHECK(mixer_effect_level(s,sounds[i],false) == .5f);
        float quiet = mixer_effect_level(s,sounds[i],true);
        CHECK(quiet > 0 && quiet < .25f);
    }
    CHECK(mixer_effect_level(s,CUE_CHASE,true) == .5f);
    CHECK(mixer_effect_level(s,CUE_CAKE_BOOM,true) == .15f);
    CHECK(mixer_effect_level(s,CUE_CAKE_BOOM,false) == .5f);
    CHECK(mixer_effect_level(s,CUE_POP,true) == .5f);
    CHECK(mixer_effect_level(s,CUE_SWOOP,false) == .5f && mixer_effect_level(s,CUE_DROP,false) == .5f);
    act(ACT_MUTE,0);
    CHECK(s->muted && mixer_effect_level(s,CUE_KK_SELECT,false) == 0);
    CHECK(!mixer_effect_level(s,CUE_CAKE_BOOM,false));
    CHECK(!mixer_effect_level(s,CUE_SWOOP,false) && !mixer_effect_level(s,CUE_DROP,false));
    act(ACT_MUTE,0);
    s->level[MIX_EFFECTS] = 0;
    CHECK(!s->muted && mixer_effect_level(s,CUE_GRILL,false) == 0);
}

int main(void)
{
    grill();
    mixed_batches();
    simultaneous_opening();
    second_locations();
    for (int first = 2; first < BRANCH_LIMIT; ++first) simultaneous_openings(first);
    queued_openings();
    order_calls();
    mix();
    return 0;
}
