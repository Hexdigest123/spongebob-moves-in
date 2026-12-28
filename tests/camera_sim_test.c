/* HEX-581: fixed-seed Story simulation must agree across camera paths.
 * HEX-339: it must also agree with the same town without Old Man Jenkins.
 * --repro runs just the two-resident regression. --benchmark times three runs.
 * --city 64, 256 or 1024 replays ten minutes with all 96 shops and 60 stocked counters.
 * No window, devices, platform input, save files or wall-clock progression. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "editor.h"
#include "core/city_internal.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/quests.h"
#include "render/hunt.h"
#include "render/party.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOUSER
#define NOGDI
#include <windows.h>
#else
#include <time.h>
#endif

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { HOME, DISTANT, TOUR, ALONE, VIEWS, TICKS = 10*60*SIM_HZ, EDIT = 10*SIM_HZ, RUNS = 3 };
static const char *const views[VIEWS] = {"home","distant","tour","alone"};
static Game game[VIEWS];
static int jams, held_up; // Ticks with Old Man Jenkins, and with someone shown on a trail.

static void pineapple(Game *g)
{
    game_init(g);
    g->mode = STORY;
    g->walk_seed = 1357;
    day_init(&g->day);
    g->day.random = 4173;
    CHECK(day_town(&g->day,&g->town));
    CHECK(day_build(&g->day,&g->town,(Object){PINEAPPLE,11,22}));
    story_camera(&g->camera);
}

static void place(Game *g, int kind)
{
    for (int y = 1; y < TOWN_SIZE; ++y)
        for (int x = 1; x < TOWN_SIZE; ++x) {
            Object object = {kind,x,y};
            if (day_check(&g->day,&g->town,object,-1) != PLACE_OK) continue;
            CHECK(day_build(&g->day,&g->town,object));
            return;
        }
    CHECK(false);
}

// Extend passport_test's 17-resident town with Pearl, Gene, Man Ray, the three
// households that follow Harry's, Bill and Squilliam.
static void expand(Game *g)
{
    FirstDay *d = &g->day;
    d->sectors = 0xffff;
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&g->town,(Object){MOAI,10,16}));
    CHECK(day_build(d,&g->town,(Object){ROCK_HOME,15,21}));
    CHECK(day_build(d,&g->town,(Object){NET_STORE,12,6}));
    d->kitchen.xp = 754075;
    const int sites[] = {BOATING_SCHOOL,PUFF_HOME,MUSEUM,MARKET,JUICE_BAR,APPLE_TREE,LEMON_TREE,
                         LIME_TREE,ICE_CREAM,FLOWER_SHOP,FLOWER_POT,PERFUME_SHOP,JUDY_HOME,
                         HARRY_HOME,TREEDOME,POLICE_STATION,CHUM_BUCKET,CHUMINATOR,GOO_SIGN,
                         ANCHOR_HOME,CINEMA,JAIL,FRANK_HOME,MARTHA_HOME,TOMMY_HOME,
                         BILL_HOME,HAMMOCK};
    for (size_t i = 0; i < sizeof sites/sizeof sites[0]; ++i) place(g,sites[i]);
    d->wishes[SQUIDWARD].served = 2;
    for (int i = 0; i < QUEST_STEPS; ++i) CHECK(day_quest_claim(d,QUEST_STEPS*PEACE_AT_LAST+i,NULL));
    place(g,TOWER_HOME);
    d->chum_made = d->chum_served = d->wishes[PLANKTON].served = 1;
    d->lab_done = d->work_done[PLANKTON] = d->larry_met = 1;
    place(g,WORKSHOP);
    place(g,GYM);
    CHECK(day_welcome_neptune(d) && day_welcome_gene(d));
    d->police_welcome = d->workshop_welcome = d->pearl_line = 0;
    for (int i = 0; i < NEWCOMERS; ++i) d->newcomer_line[i] = LINES_DONE;
}

static void setup(bool full, bool fast)
{
    Game *g = &game[HOME];
    FirstDay *d = &g->day;
    pineapple(g);
    d->harvests = 63;
    d->kitchen.coins = 200000;
    d->kitchen.stock[BURGER] = 4;
    d->kitchen.stock[SALAD] = 1;
    CHECK(day_build(d,&g->town,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&g->town,(Object){BAKERY,20,9}));
    if (full) expand(g);
    CHECK(day_valid(d) && day_population(d) == (full ? RESIDENT_COUNT : 3));
    CHECK(day_expansions(d) == (full ? 12 : 0));
    story_neighbors(g);
    if (fast) editor_action(g,(Action){ACT_SPEED,0});
    CHECK(g->fast == fast);
    for (int i = 1; i < VIEWS; ++i) memcpy(&game[i],g,sizeof *g);
    game[DISTANT].camera = (TownCamera){full ? project(32,3) : project(26,9),ZOOM_MAX};
}

// Alternate keyboard pans with held map drags and zoom around a fixed anchor.
static void tour(Game *g, int t)
{
    static const Vector2 delta[] = {{2,1},{-2,1},{-2,-1},{2,-1}};
    int side = t/(10*SIM_HZ)%4, phase = t%(10*SIM_HZ);
    g->pressed = g->panning = phase > 6*SIM_HZ && phase < 9*SIM_HZ;
    if (g->city) {
        if (!phase) story_zoom(&g->camera,side < 2 ? -2 : 2,(Vector2){500,350});
        story_pan(&g->camera,delta[side]);
    } else {
        if (!phase) camera_zoom(&g->camera,side < 2 ? -2 : 2,(Vector2){500,350});
        camera_pan(&g->camera,delta[side]);
    }
}

// Replay logical targets at fixed times. Screen clicks at the same pixel
// would act on different buildings or residents in the other views.
static void inputs(Game *g, int t, bool full)
{
    FirstDay *d = &g->day;
    if (!t) {
        CHECK(day_start(d,0,LETTUCE) && day_start(d,2,ONION));
        CHECK(day_start(d,job_slot(OVEN,0),BUN));
        editor_action(g,(Action){ACT_MEAL,SALAD});
        story_drop(g,SPONGEBOB);
        CHECK(g->meals[SPONGEBOB].left == MEAL_TICKS);
        CHECK(day_work_start(d,DAVE) && day_work_start(d,KRABS));
        if (full) CHECK(day_fish_start(d,PATRICK,false));
    }
    if (t == EDIT) {
        CHECK(day_road(d,&g->town,(Cell){18,19},false));
        story_layout_changed(g,-1); // Same route invalidation as ending a road stroke.
    }
    if (t == 20*SIM_HZ) {
        int stock = d->kitchen.stock[LETTUCE];
        editor_action(g,(Action){ACT_COLLECT,0});
        CHECK(d->kitchen.stock[LETTUCE] == stock+recipes[LETTUCE].yield);
        CHECK(day_start(d,0,TOMATO));
    }
    if (full && t == (g->fast ? 6 : 120)*SIM_HZ) CHECK(day_fish_claim(d,PATRICK,NULL));
    if (t == (g->fast ? 9 : 180)*SIM_HZ) {
        editor_action(g,(Action){ACT_WORK_CLAIM,DAVE});
        CHECK(d->cooldown[DAVE] == ACTIVITY_COOLDOWN_TICKS);
    }
    if (t == (g->fast ? 60 : 360)*SIM_HZ) {
        editor_action(g,(Action){ACT_WORK_CLAIM,KRABS});
        CHECK(d->cooldown[KRABS] == ACTIVITY_COOLDOWN_TICKS);
        editor_action(g,(Action){ACT_RENT,PINEAPPLE_LOT});
        CHECK(d->rent == RENT_TICKS);
    }
}

// Independent single-tick control: keep the original sequence with no driver.
static uint64_t without_driver(Game *g)
{
    jelly_step(g,1);
    if (g->panel == NO_PANEL && g->tool == BROWSE && g->discovery_ticks > 0) --g->discovery_ticks;
    FirstDay before = g->day;
    int pause = shore_reaction(g);
    mood_step(g,1);
    season_street_step(g);
    animate_steps(g,1);
    uint64_t refreshed = day_wish_step(&g->day,1);
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (refreshed & resident_bit(i)) g->moods[i].hungry_ticks = 0;
    story_finds_step(g,1);
    city_street_step(g->city,1,g->fast);
    if (day_advance_meal(&g->day,1,g->fast,pause)) fields_end(g,&before);
    companion_step(g,1);
    story_build_step(g,production_ticks(1,g->fast));
    g->party_ticks = party_active(g) ? g->party_ticks+1 : 0;
    encounter_step(g,1);
    return refreshed;
}

static uint64_t frame(Game *g)
{
    CHECK(sim_advance(&g->clock,1.0/SIM_HZ,false) == 1);
    season_live(g,1,false);
    uint64_t refreshed;
    if (g == &game[ALONE]) refreshed = without_driver(g);
    else {
        // Old Man Jenkins drives through the other views as often as he fits in.
        if (g->jenkins.next > SIM_HZ) g->jenkins.next = SIM_HZ;
        refreshed = story_street_step(g,1).refreshed;
    }
    story_outfits(g);
    return refreshed;
}

static void equal(int view, const char *name, const void *a, const void *b, size_t n)
{
    if (!memcmp(a,b,n)) return;
    const unsigned char *x = a, *y = b;
    size_t i = 0;
    while (i < n && x[i] == y[i]) ++i;
    fprintf(stderr,"home vs %s, tick %llu: %s differs at byte %zu\n",
            views[view],game[view].clock.ticks,name,i);
    exit(EXIT_FAILURE);
}

static void compare(int view)
{
    const Game *a = &game[HOME], *b = &game[view];
#define SAME(field) equal(view,#field,&a->field,&b->field,sizeof a->field)
    SAME(clock); SAME(fast); SAME(town); SAME(neighbors); SAME(walk_seed);
    size_t homes = city_home_count(a->city);
    CHECK(city_home_count(b->city) == homes);
    for (size_t i = 0; i < homes; ++i) {
        const CityHome *x = city_home(a->city,i), *y = city_home(b->city,i);
        CHECK(x->id == y->id && x->fish == y->fish && x->at.x == y->at.x && x->at.y == y->at.y &&
              x->facing == y->facing && x->construction == y->construction && x->rent == y->rent &&
              x->appearance == y->appearance && x->random == y->random && x->name == y->name &&
              x->favorite == y->favorite && x->phase == y->phase && x->cell.x == y->cell.x &&
              x->cell.y == y->cell.y && x->next.x == y->next.x && x->next.y == y->next.y &&
              x->elapsed == y->elapsed && x->rest == y->rest && x->left == y->left && x->look == y->look);
        CHECK(x->wish.offer == y->wish.offer && x->wish.random == y->wish.random &&
              x->wish.food == y->wish.food && x->wish.excluded == y->wish.excluded &&
              x->wish.fallback == y->wish.fallback && x->wish.previous == y->wish.previous &&
              x->wish.age == y->wish.age && x->wish.wait == y->wish.wait &&
              x->wish.served == y->wish.served && x->wish.eating == y->wish.eating &&
              x->wish.shakes == y->wish.shakes && x->wish.shake_window == y->wish.shake_window &&
              x->wish.fur_ticks == y->wish.fur_ticks);
    }
    CHECK(city_branch_count(a->city) == city_branch_count(b->city));
    for (size_t i = 0; i < city_branch_count(a->city); ++i) {
        const CityBranch *x = city_branch(a->city,i), *y = city_branch(b->city,i);
        CHECK(x->id == y->id && x->station == y->station && x->number == y->number &&
              x->at.x == y->at.x && x->at.y == y->at.y && x->facing == y->facing &&
              x->construction == y->construction && x->boost == y->boost &&
              x->slots == y->slots && x->opening == y->opening);
        SAME(city->branches[i].jobs);
    }
    if (homes) {
        SAME(city->counter_retry);
        for (int i = 0; i < COUNTER_SHOPS; ++i)
            for (int j = 0; j < COUNTER_SIZE; ++j) {
                CounterPortion x = a->city->counters[i][j], y = b->city->counters[i][j];
                CHECK(x.food == y.food && x.fish == y.fish && x.offer == y.offer);
            }
    }
    SAME(day); // All saved fields, including wishes, visits, rewards, jobs, rent and cooldowns.
    SAME(outfits_seen); SAME(new_outfit); SAME(winter);
    SAME(jellies); SAME(meals); SAME(celebration_left); SAME(clarinet_left); SAME(receiving);
    SAME(coin); SAME(gary); SAME(gait); SAME(moods); SAME(party_ticks);
    SAME(lagoon_walker); SAME(lagoon_delay); SAME(lagoon_seed); SAME(beach_blocked);
    SAME(police_grin); SAME(police_near); SAME(police_cooldown);
    if (view == ALONE) {
        jams += a->jenkins.phase != JENKINS_AWAY;
        held_up += a->jenkins.count > 0;
    } else {
        SAME(jenkins.phase); SAME(jenkins.random); SAME(jenkins.from); SAME(jenkins.dir); SAME(jenkins.at);
        SAME(jenkins.next); SAME(jenkins.ticks); SAME(jenkins.count); SAME(jenkins.passing);
        for (int i = 0; i < a->jenkins.count; ++i) {
            SAME(jenkins.figures[i].who); SAME(jenkins.figures[i].fish); SAME(jenkins.figures[i].at);
            SAME(jenkins.figures[i].side); SAME(jenkins.figures[i].place); SAME(jenkins.figures[i].gait);
            SAME(jenkins.figures[i].wait); SAME(jenkins.figures[i].lane); SAME(jenkins.figures[i].errand);
        }
    }
#undef SAME

    // Audio visibility and lift height only affect presentation. Keep the
    // actual event, rider, audience, clocks, decisions and random stream.
    Encounters x = a->encounters, y = b->encounters;
    x.cue_offscreen = y.cue_offscreen = false;
    x.lift_scale = y.lift_scale = 0;
    equal(view,"encounters",&x,&y,sizeof x);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        const Walker *u = &a->walkers[i], *v = &b->walkers[i];
        // All planner state, including the live route. Its unused capacity
        // holds old search results and can dwarf the rest of the town.
        CHECK((unsigned)u->remaining <= TOWN_SIZE*TOWN_SIZE);
        size_t tail = offsetof(Walker,remaining);
        equal(view,resident_names[i],(const char *)u+tail,(const char *)v+tail,sizeof *u-tail);
        equal(view,resident_names[i],u,v,offsetof(Walker,route)+u->remaining*sizeof(Cell));
    }
}

// Before the fix a camera move alone skipped the bubble, freed SpongeBob on
// tick 2 and lost the saved pickup on tick 121. Only the sound should differ.
static void reproduce(void)
{
    Game *a = &game[HOME], *b = &game[DISTANT];
    pineapple(a);
    story_neighbors(a);
    a->encounters.random = 1; // An ambient roll is due immediately.
    memcpy(b,a,sizeof *a);
    b->camera.center = project(26,9);
    frame(a);
    frame(b);
    compare(DISTANT);
    CHECK(a->encounters.kind == GIANT_BUBBLE && encounter_holds(b,SPONGEBOB));
    CHECK(a->encounters.cue == CUE_INFLATE && !a->encounters.cue_offscreen && b->encounters.cue_offscreen);
    b->camera = a->camera;
    for (int i = 0; i < BUBBLE_TICKS; ++i) {
        frame(a);
        frame(b);
        compare(DISTANT);
        if (!i) CHECK(b->encounters.cue_offscreen); // No late replay of the missed beat.
        if (b->encounters.cue == CUE_POP) CHECK(!b->encounters.cue_offscreen);
    }
    CHECK(a->day.moments & (1<<SPONGEBOB));
    CHECK(day_moment_claim(&a->day,SPONGEBOB,NULL) && day_moment_claim(&b->day,SPONGEBOB,NULL));
    compare(DISTANT);
}

// The benchmark includes logical input, the edit and the live simulation.
// Keep comparison, fixture setup, sorting and logging outside the samples.
static double samples[VIEWS][RUNS*TICKS];

static double now_us(void)
{
#ifdef _WIN32
    static LARGE_INTEGER frequency, origin;
    LARGE_INTEGER now;
    if (!frequency.QuadPart) {
        CHECK(QueryPerformanceFrequency(&frequency));
        CHECK(QueryPerformanceCounter(&origin));
    }
    CHECK(QueryPerformanceCounter(&now));
    return (now.QuadPart-origin.QuadPart)*1e6/frequency.QuadPart;
#else
    struct timespec now;
    CHECK(clock_gettime(CLOCK_MONOTONIC,&now) == 0);
    static time_t origin;
    if (!origin) origin = now.tv_sec;
    return (now.tv_sec-origin)*1e6+now.tv_nsec/1e3;
#endif
}

static int order(const void *p, const void *q)
{
    double x = *(const double *)p, y = *(const double *)q;
    return (x > y)-(x < y);
}

static void timings(int view)
{
    double *s = samples[view], sum = 0, edit = 0;
    int n = RUNS*TICKS;
    for (int i = 0; i < n; ++i) sum += s[i];
    for (int i = 0; i < RUNS; ++i) edit += s[i*TICKS+EDIT];
    qsort(s,n,sizeof *s,order);
    printf("  %-7s %d ticks, %.3f s; us/tick p50 %.2f p95 %.2f p99 %.2f max %.2f; edit mean %.2f us\n",
           views[view],n,sum/1e6,s[n/2-1],s[95*n/100-1],s[99*n/100-1],s[n-1],edit/RUNS);
}

static void replay(bool full, bool fast, bool benchmark)
{
    printf("%s Story, %dx, %d ticks per view\n",
           full ? "16 parcels/25 residents" : "4 parcels/3 residents",fast ? 20 : 1,TICKS);
    for (int run = 0; run < (benchmark ? RUNS : 1); ++run) {
        setup(full,fast);
        uint64_t refreshed[VIEWS] = {0};
        jams = held_up = 0;
        for (int t = 0; t < TICKS; ++t) {
            for (int view = 0; view < VIEWS; ++view) {
                Game *g = &game[view];
                double start = benchmark ? now_us() : 0;
                if (view == TOUR) tour(g,t);
                inputs(g,t,full);
                refreshed[view] |= frame(g);
                if (benchmark) samples[view][run*TICKS+t] = now_us()-start;
            }
            for (int i = 1; i < VIEWS; ++i) compare(i);
        }
        for (int i = 0; i < VIEWS; ++i) {
            Game *g = &game[i];
            CHECK(g->clock.ticks == TICKS && day_valid(&g->day) && !g->town.paths[19][18]);
            CHECK(g->day.work_done[DAVE] && g->day.work_done[KRABS] && !g->day.cooldown[KRABS]);
            CHECK(g->day.kitchen.jobs[0].food == TOMATO && !g->day.kitchen.jobs[0].ticks);
            CHECK(refreshed[i] && refreshed[i] == refreshed[HOME]);
            CHECK(!full || (g->day.fishing_done && g->day.market.round == 2));
            int swimmers = 0;
            for (int j = 0; j < TOWN_JELLIES; ++j)
                if (g->jellies.swimmers[j].random) ++swimmers;
            CHECK(swimmers == 3);
        }
        // The opening trio never meets him, and the edit cuts every street long enough for him.
        CHECK(!jams && !held_up);
    }
    if (benchmark) for (int i = 0; i < VIEWS; ++i) timings(i);
}

// Exercise the live expansion with four independent parcel stores. Keep
// the same occupants, clocks and road intervention under different cameras.
static void west(bool fast, bool benchmark)
{
    printf("8 parcels/3 residents, west of zero, %dx, %d ticks per view\n",fast ? 20 : 1,TICKS);
    for (int run = 0; run < (benchmark ? RUNS : 1); ++run) {
        setup(false,fast);
        for (int i = 0; i < VIEWS; ++i) {
            Game *g = &game[i];
            g->city = city_import(&g->day,42);
            CHECK(g->city && city_attach(g->city,&g->day));
            for (int x = 0; x >= -3; --x) {
                CityQuote q;
                CHECK(city_quote(g->city,(Cell){x,1},&q) && city_purchase(g->city,q));
            }
            for (int x = -27; x < 0; ++x)
                for (int y = 9; y <= 17; ++y) {
                    if (!city_obstacle(g->city,(Cell){x,y})) continue;
                    CHECK(city_clear(g->city,(Cell){x,y},0));
                    g->day.outer_cleared = true;
                }
            CHECK(day_move(&g->day,&g->town,day_lot_index(&g->day,DAVE_LOT),(Cell){-24,12}));
            CHECK(day_move(&g->day,&g->town,day_lot_index(&g->day,BAKERY_LOT),(Cell){-2,10}));
            CHECK(day_move(&g->day,&g->town,0,(Cell){-14,9}));
            for (int x = -24; x < 0; ++x) CHECK(city_pave(g->city,(Cell){x,14},true));
            for (int x = 0; x <= 10; ++x) CHECK(day_road(&g->day,&g->town,(Cell){x,14},true));
            g->day.dave_rent = SIM_HZ;
            story_layout_changed(g,DAVE_HOME);
            if (i == DISTANT) {
                editor_action(g,(Action){ACT_LEVEL,0});
                editor_action(g,(Action){ACT_FOLLOW,DAVE});
                CHECK(g->following == DAVE+1);
            }
            if (i == TOUR) g->camera.center = project(-7,13);
            CHECK(day_start(&g->day,job_slot(OVEN,0),BUN));
        }
        bool crossed = false, arrived = false;
        for (int t = 0; t < TICKS; ++t) {
            for (int i = 0; i < VIEWS; ++i) {
                Game *g = &game[i];
                double start = benchmark ? now_us() : 0;
                if (i == TOUR) tour(g,t);
                if (t == EDIT || t == EDIT*2) {
                    CHECK(city_pave(g->city,(Cell){-8,14},t != EDIT));
                    story_layout_changed(g,-1);
                }
                frame(g);
                if (g->following) story_follow_camera(g);
                if (benchmark) samples[i][run*TICKS+t] = now_us()-start;
            }
            crossed |= game[HOME].walkers[DAVE].cell.x < 0;
            arrived |= game[HOME].day.visits[DAVE] > 0;
            for (int i = 1; i < VIEWS; ++i) compare(i);
        }
        CHECK(crossed && arrived);
        for (int i = 0; i < VIEWS; ++i) {
            Game *g = &game[i];
            CHECK(day_valid(&g->day) && city_validate_layout(g->city,&g->town));
            CHECK(!g->day.kitchen.jobs[job_slot(OVEN,0)].ticks);
            city_free(g->city);
            g->city = NULL;
        }
    }
    if (benchmark) for (int i = 0; i < VIEWS; ++i) timings(i);
}

static void neighborhood(bool fast)
{
    printf("%d Story residents and 36 civilian homes, %dx, %d ticks per view\n",RESIDENT_COUNT,fast ? 20 : 1,TICKS);
    setup(true,fast);
    for (int v = 0; v < VIEWS; ++v) {
        Game *g = &game[v];
        CHECK(passport_claim(&g->day,35,NULL));
        g->city = city_import(&g->day,9981);
        CHECK(g->city && city_attach(g->city,&g->day));
        for (int x = -1; x >= -4; --x) {
            CityQuote q;
            CHECK(city_quote(g->city,(Cell){x,1},&q) && city_purchase(g->city,q));
            for (int j = 0; j < DAY_EDGE*DAY_EDGE; ++j) {
                Cell c = {x*DAY_EDGE+j%DAY_EDGE,DAY_EDGE+j/DAY_EDGE};
                if (!city_obstacle(g->city,c)) continue;
                CHECK(city_clear(g->city,c,0));
                g->day.outer_cleared = true;
            }
            for (int j = 0; j < 9; ++j) {
                if (!city_work_slots(g->city,&g->day)) city_houses_away(g->city,HOUSE_BUILD,false);
                Cell at = {x*DAY_EDGE+3*(j%3),DAY_EDGE+3*(j/3)};
                CHECK(city_house_buy(g->city,&g->town,at,j%2));
            }
        }
        CHECK(city_home_count(g->city) == 36 && city_occupied_homes(g->city) == 34);
        city_houses_away(g->city,HOUSE_BUILD,false);
        // Synchronize all 36 rents after the staggered openings. The player
        // returns ten production seconds before every rent comes due.
        for (size_t i = 0; i < city_home_count(g->city); ++i) g->city->homes[i].rent = HOUSE_RENT;
        city_houses_away(g->city,HOUSE_RENT-10*SIM_HZ,false);
        CHECK(city_occupied_homes(g->city) == 36 && day_population(&g->day) == RESIDENT_COUNT);
        story_layout_changed(g,CIVILIAN_HOME);
        if (v == DISTANT) {
            g->house_follow = city_home(g->city,30)->id;
            story_follow_camera(g);
        }
        if (v == TOUR) g->camera.center = project(-12,13);
    }
    jams = held_up = 0;
    for (int t = 0; t < TICKS; ++t) {
        for (int v = 0; v < VIEWS; ++v) {
            Game *g = &game[v];
            if (v == TOUR) tour(g,t);
            if (t == EDIT || t == EDIT*2) {
                CHECK(city_pave(g->city,(Cell){-1,14},t == EDIT));
                story_layout_changed(g,-1);
            }
            if (t == EDIT*3) {
                CHECK(city_house_collect(g->city,city_home(g->city,30)->id,NULL));
                CHECK(!city_house_collect(g->city,city_home(g->city,30)->id,NULL));
            }
            if (t == EDIT*4) {
                const CityHome *h = city_home(g->city,30);
                CHECK(civilian_hungry(h));
                g->day.kitchen.stock[h->wish.food] = 2;
                CHECK(city_deliver(g->city,h->fish,h->wish.offer,h->wish.food,NULL));
            }
            // The critic keeps inspecting the restaurant, Old Man Jenkins or not.
            if (t > EDIT*5 && !(t%EDIT) && !day_critic_start(&g->day) && critic_returned(g))
                CHECK(day_critic_claim(&g->day,NULL));
            frame(g);
            if (g->house_follow) story_follow_camera(g);
        }
        for (int i = 1; i < VIEWS; ++i) compare(i);
    }
    CHECK(jams > 60*SIM_HZ && held_up > 60*SIM_HZ);
    for (int v = 0; v < VIEWS; ++v) {
        Game *g = &game[v];
        CHECK(day_population(&g->day) == RESIDENT_COUNT && city_occupied_homes(g->city) == 36 &&
              city_served(g->city) == 1);
        CHECK(day_valid(&g->day) && city_validate_layout(g->city,&g->town));
        city_free(g->city);
        g->city = NULL;
    }
}

static const struct { Station station; int job, menu; } shops[] = {
    {GRILL,KELP_FRIES,KELP_FRIES}, {OVEN,SPONGE_CAKE,BANANA_BREAD},
    {JUICER,LIMEADE,APPLE_JUICE}, {SHAKE_BAR,KELP_SHAKE,KELP_SHAKE}, {FREEZER,SEA_SALT,SEA_SALT},
    {FRUIT,APPLE,-1}, {FLORIST,BOUQUET,-1}, {PERFUMERY,CAPSIZE,-1}
};
enum { CHAINS = sizeof shops/sizeof *shops, LOCATIONS = BRANCH_LIMIT, EXTRAS = (LOCATIONS-1)*CHAINS,
       SHOP_BLOCKS = (EXTRAS+1)/2, CROPS = 10*(LOCATIONS-1),
       PORTIONS = COUNTER_SHOPS*COUNTER_SIZE, PREVIOUS = 1100, SYNC = EDIT+1 };

// Build rings around the original town. Each block has two through streets.
// They cross the boardwalk, so the town got its land from an older version.
static void block(City *c, int x, int y)
{
    CHECK(city_extend(c,(Cell){x,y}));
    ++c->story->outer_parcels;
    c->story->signed_layout = c->expanded_save = true;
    for (int j = 0; j < CITY_CELLS; ++j) {
        Cell p = {x*DAY_EDGE+j%DAY_EDGE,y*DAY_EDGE+j/DAY_EDGE};
        if (city_obstacle(c,p)) {
            CHECK(city_clear(c,p,0));
            c->story->outer_cleared = true;
        }
        if (!(j%DAY_EDGE) || j < DAY_EDGE) CHECK(city_pave(c,p,true));
    }
}

// Use the back and front rows of each shop block, leaving columns 4 and 8
// open from street to street. Even 64 parcels can fit all suppliers and 115 homes.
static void plant(Game *g, int i, int kind)
{
    const int columns[] = {1,2,3,5,6,7};
    Cell p;
    CHECK(i/12 < SHOP_BLOCKS && city_parcel_origin(g->city,16+i/12,&p));
    Object o = {kind,p.x+columns[i%6],p.y+(i%12 < 6 ? 1 : 8)};
    CHECK(city_begin_build(g->city,&g->day,&g->town,o,0) && city_sync_story(g->city,&g->town));
}

// Move the last stocked counter one row forward with its freezer running.
// Restore each camera after the placement tool centers the address.
static void move_counter(Game *g)
{
    City *c = g->city;
    TownCamera camera = g->camera;
    const CityBranch *b = city_numbered(c,FREEZER,LOCATIONS);
    CityId id = counter_location(c,COUNTER_SHOPS);
    CHECK(b && id == b->id && b->jobs[0].food == SEA_SALT && b->jobs[0].ticks > 0);
    Cell old = b->at;
    int ticks = b->jobs[0].ticks, coins = g->day.kitchen.coins;
    restaurant_select(g,id);
    CHECK(selected_counter(g) == 60);
    editor_action(g,(Action){ACT_BRANCH_MOVE,branch_target(FREEZER,LOCATIONS)});
    CHECK(g->pinned && g->branch_moving == id);
    ++g->preview.y;
    editor_action(g,(Action){ACT_CONFIRM,branch_confirm_value(g)});
    CHECK(g->tool == BROWSE && !g->branch_moving && g->day.kitchen.coins == coins);
    CHECK(!city_at(c,old) && city_at(c,(Cell){old.x,old.y+1}) == id);
    CHECK(counter_location(c,60) == id && counter_count(c,60,SEA_SALT) == COUNTER_SIZE);
    b = city_location(c,id);
    CHECK(b && b->jobs[0].food == SEA_SALT && b->jobs[0].ticks == ticks);
    g->camera = camera;
}

static void busy_streets(Game *g, int width, int homes)
{
    FirstDay *d = &g->day;
    CHECK(passport_claim(d,PASSPORT_LAST,NULL));
    d->kitchen.coins = 80000000;
    d->jelly = 10000;
    d->kelp_harvests = 200;
    place(g,KELPSHAKE);
    place(g,ORANGE_TREE);
    d->learned[0] = recipes[CROUTONS].did;
    d->learned[1] = recipes[SEA_SIR_SALAD].did;
    d->wishes[KRABS].served = d->growth_orders = 150;
    d->wishes[SPONGEBOB].served = 1;
    d->croutons_made = d->jelly_toast_made = 1;
    d->wishes[DAVE] = (Wish){SALAD,0,3};
    d->shakes_made = d->shakes_served = 2;
    d->kelp_furry = d->kelp_recovered = 1;
    City *c = g->city = city_import(d,9981);
    CHECK(c && city_attach(c,d));
    for (int r = 1; r <= (width-4)/2; ++r) {
        int lo = -r, hi = 3+r;
        for (int k = lo+1; k < hi; ++k) {
            block(c,lo,k); block(c,hi,k); block(c,k,lo); block(c,k,hi);
        }
        block(c,lo,lo); block(c,hi,lo); block(c,lo,hi); block(c,hi,hi);
    }
    CHECK(city_parcel_count(c) == (size_t)width*width);

    // Two shops per block leave a 2x2 site beside the second shop's aisle.
    // Spread IDs across the rest so a closer diner may be late in the address book.
    int blocks = width*width-16-SHOP_BLOCKS;
    // A prime stride must not divide the number of available blocks.
    int stride = blocks%43 ? 43 : 47;
    // On the smallest map use four rows and leave an aisle between columns.
    const Cell lots[] = {{1,1},{4,4},{1,4},{4,1},{7,4},{4,7},{7,1},{1,7},{7,7}};
    int residential = (width == 8 ? 12 : (int)(sizeof lots/sizeof *lots))*blocks;
    CHECK(blocks > 0 && blocks%stride && homes <= residential+SHOP_BLOCKS+3*(SHOP_BLOCKS/4));
    for (int i = 0; i < homes; ++i) {
        if (!city_work_slots(c,d)) {
            city_houses_away(c,HOUSE_BUILD,false);
            for (size_t j = 0; j < c->home_count; ++j) c->homes[j].rent = HOUSE_RENT;
        }
        Cell p, offset;
        if (i < residential) {
            int j = i/blocks;
            offset = width == 8 ? (Cell){1+3*(j%3),1+2*(j/3)} : lots[j];
            CHECK(city_parcel_origin(c,16+SHOP_BLOCKS+(stride*i)%blocks,&p));
        } else if (i < residential+SHOP_BLOCKS) {
            offset = (Cell){5,6};
            CHECK(city_parcel_origin(c,16+i-residential,&p));
        } else {
            // A second home fits behind the left shop except on grill blocks.
            int j = i-residential-SHOP_BLOCKS;
            offset = (Cell){1,6};
            CHECK(city_parcel_origin(c,16+4*(j/3)+1+j%3,&p));
        }
        int facing = width == 8 ? (offset.x >= 5 ? 2 : 0) : offset.x == 7 ? 2 : offset.y == 7 ? 3 : i%4;
        CHECK(city_house_buy(c,&g->town,(Cell){p.x+offset.x,p.y+offset.y},facing));
    }
    city_houses_away(c,HOUSE_BUILD,false);
    city_wishes_init(c);
    city_houses_step(c,HOUSE_DOOR,false);
    CHECK(city_occupied_homes(c) == (size_t)homes);
    CivilianWish *first = &c->homes[0].wish;
    first->served = PREVIOUS;
    first->previous = first->food;
    first->offer = PREVIOUS+1;
    for (int i = 0; i < homes; ++i) {
        CityHome *h = c->homes+i;
        CHECK(civilian_hungry(h) && h->wish.food == h->favorite);
        h->rent = production_ticks(SYNC,g->fast);
        h->wish.age = WISH_TICKS-SYNC;
    }

    CityProgress progress = city_progress(c);
    CHECK(progress.homes == (uint64_t)homes && progress.meals == PREVIOUS);
    int plots = city_plot_limit(c,d), trees = city_orchard_capacity(c,d), pots = city_pot_limit(c,d);
    CHECK(plots == 144 && trees == 288 && pots == 72);
    int site = 0;
    for (int i = day_slots(d,FARM); i < plots; ++i) plant(g,site++,GARDEN);
    for (int i = day_trees(d,-1); i < trees; ++i) plant(g,site++,APPLE_TREE+i%TREE_TYPES);
    for (int i = day_slots(d,POTS); i < pots; ++i) plant(g,site++,FLOWER_POT);
    CHECK(site == 496 && site <= 12*SHOP_BLOCKS);
    CHECK(day_slots(d,FARM) == plots && day_trees(d,-1) == trees && day_slots(d,POTS) == pots);

    for (int i = 0; i < EXTRAS; ++i) {
        Cell p;
        CHECK(city_parcel_origin(c,16+i/2,&p));
        Cell at = {p.x+1+4*(i%2),p.y+2}; // One clear aisle beside each entrance.
        CityId id = city_branch_buy(c,&g->town,shops[i%CHAINS].station,2+i/CHAINS,at,0);
        CHECK(id && city_branch_finish(c,id,branch_skip_cost(city_location(c,id))));
        CHECK(!city_location(c,id)->opening || city_branch_welcome(c,id));
    }
    for (int i = 0; i < FOOD_COUNT; ++i) {
        if (!wish_food(i) || !day_recipe(d,i)) continue;
        int limit = city_stock_limit(c,d,i);
        int stock = LOCATIONS*COUNTER_SIZE+4;
        d->kitchen.stock[i] = limit < stock ? limit : stock;
    }
    d->shakes_made = d->shakes_served+d->kitchen.stock[KELP_SHAKE];
    // Two fries and two shakes per extra address use ten of each crop.
    d->kitchen.stock[FOOD_KELP] = d->kitchen.stock[POTATO] = CROPS;
    d->kitchen.stock[FOOD_LIME] = 4*(LOCATIONS-1);
    d->kitchen.stock[SEA_FLOWER] = 7*(LOCATIONS-1);
    d->kitchen.stock[CUP_CORAL] = 2*(LOCATIONS-1);
    CHECK(city_branch_count(c)+CHAINS == 96);
    for (int i = 0; i < EXTRAS; ++i) {
        const CityBranch *b = city_branch(c,i);
        CHECK(b && b->station == shops[i%CHAINS].station && b->number == 2+i/CHAINS);
        for (int j = 0; j < b->slots; ++j) {
            int dish = b->station == JUICER && j == 1 ? CITRUS_SLURVEY : shops[i%CHAINS].job;
            CHECK(branch_start(c,b->id,j,dish));
        }
    }
    CHECK(!d->kitchen.stock[FOOD_KELP] && !d->kitchen.stock[POTATO]);
    CHECK(!d->kitchen.stock[SEA_FLOWER] && !d->kitchen.stock[CUP_CORAL]);
    for (int i = 0; i < CHAINS; ++i) {
        Station s = shops[i].station;
        CHECK(city_locations(c,s,false) == 12);
        for (int n = 1; n <= LOCATIONS; ++n) {
            int index = counter_index(s,n);
            if (shops[i].menu < 0) CHECK(!index);
            else {
                CHECK(counter_change(c,index,shops[i].menu,COUNTER_SIZE));
                CHECK(counter_count(c,index,shops[i].menu) == COUNTER_SIZE);
            }
        }
    }
    CHECK(COUNTER_SHOPS == 60 && PORTIONS == 240 && counter_held(c,-1) == PORTIONS);
    CHECK(day_start(d,0,LETTUCE) && day_start(d,2,ONION));
    CHECK(day_start(d,job_slot(FARM,plots-1),FOOD_KELP) && day_start(d,job_slot(POTS,pots-1),CUP_CORAL));
    CHECK(day_start(d,job_slot(OVEN,0),BUN));
    int *rent[] = {&d->rent,&d->dave_rent,&d->patrick_rent,&d->squidward_rent,
                   &d->new_rent[0],&d->new_rent[1],&d->new_rent[2],&d->larry_rent,&d->puff_rent,
                   &d->workshop_rent,&d->police_rent[0],&d->police_rent[1],&d->neptune_rent,
                   &d->pearl_rent,&d->gene_rent,&d->man_ray_rent,
                   &d->household_rent[0],&d->household_rent[1],&d->household_rent[2],
                   &d->household_rent[3],&d->household_rent[4]};
    for (size_t i = 0; i < sizeof rent/sizeof *rent; ++i) *rent[i] = production_ticks(SYNC,g->fast);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        CHECK(day_timed_wish(d,i));
        d->wish_age[i] = WISH_TICKS-SYNC;
    }
    CHECK(day_valid(d) && story_layout_changed(g,CIVILIAN_HOME));
    if (homes == 115) move_counter(g);
}

static void city_replay(int width, int homes, bool fast, int ticks)
{
    setup(true,fast);
    jams = held_up = 0;
    for (int v = 0; v < VIEWS; ++v) busy_streets(&game[v],width,homes);
    game[DISTANT].camera.center = project(-DAY_EDGE*(width-4)/2,1);
    int added[VIEWS] = {0};
    for (int t = 1; t <= ticks; ++t) {
        for (int v = 0; v < VIEWS; ++v) {
            Game *g = &game[v];
            City *c = g->city;
            double start = now_us();
            if (v == TOUR) tour(g,t);
            if (t == 2*EDIT) {
                for (int y = 2; y <= 8; ++y) CHECK(city_paint_road(c,(Cell){-9,y},false));
                CHECK(story_layout_changed(g,-1));
            }
            if (t >= 60*SIM_HZ && !(t%(15*SIM_HZ))) {
                int n = t/(15*SIM_HZ)-4, dish = n%2 ? TOAST : n%4 ? SALAD : BURGER;
                int index = counter_index(recipes[dish].station,1+(n/2)%LOCATIONS);
                if (counter_count(c,index,-1) < COUNTER_SIZE && counter_available(c,dish)) {
                    CHECK(counter_change(c,index,dish,1));
                    ++added[v];
                }
            }
            uint64_t refreshed = frame(g);
            samples[v][t-1] = now_us()-start;
            if (t == SYNC) {
                CHECK(refreshed == UINT64_MAX >> (64-RESIDENT_COUNT) && counter_held(c,-1) == PORTIONS);
                int claims = 0;
                for (int i = 1; i <= COUNTER_SHOPS; ++i) claims += counter_claimed(c,i,-1);
                CHECK(claims > 0);
                for (int i = 0; i < homes; ++i) {
                    const CityHome *h = city_home(c,i);
                    CHECK(!h->rent && h->wish.offer == (uint64_t)(i ? 2 : PREVIOUS+2));
                    CHECK(h->wish.food != h->favorite);
                }
            }
        }
        for (int v = 1; v < VIEWS; ++v) compare(v);
    }
    if (ticks == TICKS) {
        printf("  %d ticks with Old Man Jenkins, %d tracking pedestrians\n",jams,held_up);
        CHECK(jams && held_up);
    }
    for (int v = 0; v < VIEWS; ++v) {
        Game *g = &game[v];
        City *c = g->city;
        CHECK(g->clock.ticks == (unsigned)ticks && day_valid(&g->day) && city_validate_layout(c,&g->town));
        CHECK(city_houses_valid(c,&g->town) && city_branches_valid(c,&g->town) && counters_valid(c));
        CHECK(city_served(c)-PREVIOUS == (uint64_t)(PORTIONS+added[v]-counter_held(c,-1)));
        if (ticks == TICKS) CHECK(added[v] && city_served(c) > PREVIOUS);
        double *s = samples[v], expiry = s[SYNC-1], edit = s[2*EDIT-1];
        int late = 0;
        for (int i = 0; i < ticks; ++i) late += s[i] > 1e6/SIM_HZ;
        qsort(s,ticks,sizeof *s,order);
        printf("%d parcels, %d homes, %dx, %-7s %d ticks, %d over budget; us/tick "
               "p50 %.2f p95 %.2f p99 %.2f max %.2f; expiry %.2f edit %.2f\n",
               width*width,homes,fast ? 20 : 1,views[v],ticks,late,s[ticks/2-1],s[95*ticks/100-1],
               s[99*ticks/100-1],s[ticks-1],expiry,edit);
        city_free(c);
        g->city = NULL;
    }
}

int main(int argc, char **argv)
{
    bool benchmark = argc == 2 && !strcmp(argv[1],"--benchmark");
    bool repro = argc == 2 && !strcmp(argv[1],"--repro");
    bool city = argc == 3 && !strcmp(argv[1],"--city");
    int width = !city ? 0 : !strcmp(argv[2],"64") ? 8 : !strcmp(argv[2],"256") ? 16 :
                !strcmp(argv[2],"1024") ? 32 : 0;
    if (argc != 1 && !benchmark && !repro && !width) {
        fprintf(stderr,"usage: %s [--repro | --benchmark | --city 64|256|1024]\n",argv[0]);
        return EXIT_FAILURE;
    }
    viewport_fit(VIEW_W,VIEW_H);
    if (width) {
        for (int fast = 0; fast <= 1; ++fast)
            city_replay(width,width == 8 ? 115 : width == 16 ? 500 : 2000,fast,TICKS);
        return EXIT_SUCCESS;
    }
    reproduce();
    if (repro) return EXIT_SUCCESS;
    for (int full = 0; full <= 1; ++full)
        for (int fast = 0; fast <= 1; ++fast)
            replay(full,fast,benchmark);
    for (int fast = 0; fast <= 1; ++fast) west(fast,benchmark);
    for (int fast = 0; fast <= 1; ++fast) neighborhood(fast);
    city_replay(8,115,true,2*EDIT); // Exact gate for the twelfth address of every chain.
    city_replay(8,115,false,2*EDIT);
    puts("Story simulation matched at every tick across all three camera paths and without Old Man Jenkins.");
    return EXIT_SUCCESS;
}
