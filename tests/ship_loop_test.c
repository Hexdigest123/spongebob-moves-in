/* Exercise the real slot writer, offline catch-up and frame order without
 * starting a window, mixer or movie. All files are private to this test. */
#include "platform/loop.c"
#include "core/drops.h"
#include "core/level.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game g;
static SavePaths paths = {.towns={"ship-loop-test.town1","ship-loop-test.town2","ship-loop-test.town3"}};
static const int64_t night = INT64_C(1900000)*SKY_TICKS+DAYLIGHT_TICKS;
static const int64_t uptime = INT64_C(5300000000);

static void fresh_profile(void)
{
    game_init(&g);
    for (int i = 0; i < SAVE_COUNT; ++i) remove(paths.towns[i]);
}

static void load_slot(int slot)
{
    city_free(paths.city);
    paths.city = NULL;
    reset_session(&g);
    g.town_slot = slot;
    g.mode = STORY;
    g.uptime_ms = uptime;
    CHECK(city_slot_load(&paths.city,paths.towns[slot],1) && city_attach(paths.city,&g.day));
    g.city = paths.city;
    g.fast = g.day.saved_fast;
    CHECK(day_town(&g.day,&g.town));
    story_neighbors(&g);
}

static void reopen(int slot)
{
    load_slot(slot);
    resume_ships(&g,&paths);
}

static void create(int slot, bool fast)
{
    FirstDay d;
    Town t;
    day_init(&d);
    d.kitchen.coins = 50000;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.stock[BURGER] = 4;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,24,13}) && day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&t,(Object){BAKERY,20,9}));
    d.sectors = 0xffff;
    CHECK(day_clear(&d,(Cell){26,9},0) && day_build(&d,&t,(Object){MOAI,10,16}));
    d.saved_at = night+30*SIM_HZ;
    d.saved_fast = fast;
    remove(paths.towns[slot]);
    CHECK(day_save_slot(&d,paths.towns[slot],true));
    reopen(slot);
}

static void rollback(bool fast, bool visited)
{
    fresh_profile();
    create(0,fast);
    g.panel = TASK_PANEL;
    g.sky_ticks = DAYLIGHT_TICKS+30*SIM_HZ;
    if (visited) g.panel = NO_PANEL;
    animate_steps(&g,60);
    CHECK(!!g.flyby.ticks == visited);
    int64_t saved = g.day.saved_at, start = visited ? saved : 0;
    CHECK(save_game(&g,&paths));
    reopen(0);
    CHECK(g.last_ship == start);
    int64_t earlier = saved-4000*SIM_HZ;
    catch_up(&g,earlier);
    CHECK(day_start(&g.day,0,ONION) && save_game(&g,&paths));
    reopen(0);
    CHECK(g.day.saved_at == earlier && g.last_ship == start && g.fast == fast);
    catch_up(&g,earlier+60*SIM_HZ);
    CHECK(g.day.kitchen.jobs[0].ticks == (fast ? 0 : 60*SIM_HZ));
    CHECK(g.day.ship_start == start);
    printf("%dx, visited %d: onion %d ticks\n",fast ? 20 : 1,visited,g.day.kitchen.jobs[0].ticks);
}

static void cooldown(bool fast)
{
    fresh_profile();
    create(0,fast);
    g.panel = TASK_PANEL;
    g.sky_ticks = DAYLIGHT_TICKS+2*SIM_HZ;
    g.day.saved_at = night+2*SIM_HZ;
    animate_steps(&g,60);
    CHECK(!g.flyby.ticks && save_game(&g,&paths));
    reopen(0);
    CHECK(!g.last_ship && !g.day.ship_ms);
    g.sky_ticks = DAYLIGHT_TICKS+10*SIM_HZ;
    catch_up(&g,night+10*SIM_HZ);
    animate_steps(&g,20*SIM_HZ);
    int64_t started = g.day.ship_ms;
    CHECK(g.day.ship_start == night+10*SIM_HZ && started == g.uptime_ms && !g.flyby.ticks);
    int rewards = drop_count(&g.day);
    g.uptime_ms += 20000;
    catch_up(&g,g.day.saved_at+SKY_TICKS);
    animate_steps(&g,60);
    CHECK(!g.flyby.ticks && drop_count(&g.day) == rewards && save_game(&g,&paths));
    reopen(0);
    g.sky_ticks = DAYLIGHT_TICKS+10*SIM_HZ;
    g.uptime_ms = started+479999;
    animate_steps(&g,60);
    CHECK(!g.flyby.ticks && g.day.ship_ms == started);
    ++g.uptime_ms;
    animate_steps(&g,60);
    CHECK(g.flyby.ticks && g.day.ship_ms == started+480000 && save_game(&g,&paths));
    reopen(0);
    g.sky_ticks = DAYLIGHT_TICKS+10*SIM_HZ;
    g.uptime_ms = 3000; // clock reset on reboot, even with wall time advanced
    catch_up(&g,g.day.saved_at+SKY_TICKS);
    animate_steps(&g,60);
    CHECK(!g.flyby.ticks && g.day.ship_ms == 3000);
    g.uptime_ms += 480000;
    g.day.saved_at -= SKY_TICKS;
    animate_steps(&g,60);
    CHECK(!g.flyby.ticks);
    g.day.saved_at += SKY_TICKS;
    animate_steps(&g,60);
    CHECK(g.flyby.ticks);
}

static void try_visit(int64_t utc, int64_t ms, bool starts)
{
    CHECK(!g.flyby.ticks);
    g.day.saved_at = utc;
    g.sky_ticks = utc%SKY_TICKS;
    g.uptime_ms = ms;
    flyby_tick(&g);
    CHECK(!!g.flyby.ticks == starts);
    if (starts)
        CHECK(g.day.ship_start == utc && g.day.ship_ms == ms && g.dirty);
}

static uint64_t revision(int slot)
{
    FirstDay d;
    uint64_t rev;
    CHECK(city_slot_inspect(&d,paths.towns[slot],&rev) == STORY_SAVED);
    return rev;
}

static void switch_towns(int first, int second, bool fast)
{
    int third = 3-first-second;
    int64_t start = night+12*SIM_HZ;
    fresh_profile();
    for (int i = 0; i < SAVE_COUNT; ++i) {
        create(i,fast);
        g.panel = TASK_PANEL;
        try_visit(night+2*SIM_HZ,uptime,false);
        CHECK(save_game(&g,&paths));
    }
    reopen(first);
    CityQuote q;
    CHECK(city_quote(g.city,(Cell){-1,1},&q) && city_purchase(g.city,q));
    try_visit(start,uptime,true);
    for (int i = 1; i < FLYBY_BOO-1; ++i) flyby_tick(&g);
    CHECK(flyby_holds(&g.flyby,g.flyby.who) && !drop_count(&g.day));
    CHECK(save_game(&g,&paths)); // Leave mid-flight. Its start still counts.
    uint64_t original = revision(first);

    reopen(second);
    try_visit(start+20*SIM_HZ,uptime+20000,false);
    CHECK(!g.day.ship_start && !g.day.ship_ms && !g.dirty);
    CHECK(day_start(&g.day,0,ONION) && save_game(&g,&paths));
    uint64_t planted = revision(second);
    game_init(&g); // Fresh process, launched into the third slot.
    reopen(third);
    uint8_t before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    size_t n = day_encode(&g.day,before);
    CHECK(n && n == day_encode_image(&g.day,after) && !memcmp(before,after,n));
    try_visit(start+40*SIM_HZ,uptime+40000,false);
    try_visit(start+SKY_TICKS,uptime+479999,false);
    try_visit(start-SKY_TICKS,uptime+480000,false);
    try_visit(start,uptime+480000,false);
    CHECK(!g.day.ship_start && !g.day.ship_ms && !g.dirty && save_game(&g,&paths));
    CHECK(revision(first) == original && revision(second) == planted);
    game_init(&g);
    reopen(third);
    CHECK(!g.day.ship_start && !g.day.ship_ms && !drop_count(&g.day));
    try_visit(start+SKY_TICKS,uptime+480000,true);
    for (int i = 1; i < FLYBY_BOO; ++i) flyby_tick(&g);
    CHECK(drop_count(&g.day) == 1 && save_game(&g,&paths));
    int id = g.flyby.drop;
    game_init(&g);
    reopen(second);
    CHECK(!g.day.ship_start && !g.day.ship_ms && !drop_count(&g.day));
    catch_up(&g,start+80*SIM_HZ);
    CHECK(g.day.kitchen.jobs[0].ticks == (fast ? 0 : 60*SIM_HZ));
    try_visit(start+2*SKY_TICKS,uptime+959999,false);
    CHECK(save_game(&g,&paths));
    reopen(first);
    CHECK(g.day.ship_start == start && g.day.ship_ms == uptime && !drop_count(&g.day));
    try_visit(start+SKY_TICKS,uptime+960000,false);
    CHECK(save_game(&g,&paths));
    reopen(first);
    CHECK(g.day.ship_start == start && g.day.ship_ms == uptime && !drop_count(&g.day));
    reopen(third);
    CHECK(g.day.ship_start == start+SKY_TICKS && g.day.ship_ms == uptime+480000);
    CHECK(drop_claim(&g.day,g.city,id,NULL) && save_game(&g,&paths));
    reopen(third);
    CHECK(!drop_count(&g.day) && !drop_claim(&g.day,g.city,id,NULL));
    try_visit(start+2*SKY_TICKS,uptime+960000,true);
}

static void unknown_uptime(bool missing)
{
    fresh_profile();
    create(0,false);
    create(1,false);
    create(2,false);
    try_visit(night,missing ? 0 : uptime,true);
    CHECK(save_game(&g,&paths));
    uint64_t original = revision(2);
    game_init(&g);
    reopen(0);
    try_visit(night+SKY_TICKS,0,false);
    try_visit(night+SKY_TICKS,3245,false);
    CHECK(!g.day.ship_start && !g.day.ship_ms && !g.dirty && save_game(&g,&paths));
    reopen(1);
    try_visit(night+SKY_TICKS,3245+479999,false);
    CHECK(save_game(&g,&paths) && revision(2) == original);
    reopen(2);
    try_visit(night+SKY_TICKS,3245+479999,false);
    CHECK(g.dirty && g.day.ship_ms == 3245 && save_game(&g,&paths));
    game_init(&g);
    reopen(0);
    try_visit(night+SKY_TICKS,0,false);
    try_visit(night+SKY_TICKS,3245+480000,true);
}

static void unrelated_slot(void)
{
    fresh_profile();
    create(0,true);
    create(1,true);
    try_visit(night,uptime,true);
    CHECK(save_game(&g,&paths));
    const char *path = paths.towns[2];
    const char *bad[] = {NULL,"BBF9","bad"};
    for (int i = 0; i < 3; ++i) {
        if (bad[i]) {
            FILE *f = fopen(path,"wb");
            CHECK(f && fputs(bad[i],f) >= 0 && !fclose(f));
        }
        game_init(&g);
        reopen(0);
        try_visit(night+SKY_TICKS,uptime+479999,false);
        CHECK(save_game(&g,&paths));
        try_visit(night+SKY_TICKS,uptime+480000,true);
        if (bad[i]) {
            char bytes[16] = {0};
            FILE *f = fopen(path,"rb");
            CHECK(f && fread(bytes,1,sizeof bytes,f) == strlen(bad[i]) && !fclose(f));
            CHECK(!strcmp(bytes,bad[i]));
        } else CHECK(!FileExists(path));
    }
    // Discarding an unsaved flight on conflict cannot reset the live wait.
    reopen(1);
    try_visit(night+2*SKY_TICKS,uptime+480001,false);
    CHECK(g.day.ship_start == night && g.day.ship_ms == uptime);
    // Discard another flight, this time in a slot with an older SHIP.
    try_visit(night+2*SKY_TICKS,uptime+960000,true);
    reopen(0);
    try_visit(night+3*SKY_TICKS,uptime+1439999,false);
    try_visit(night+3*SKY_TICKS,uptime+1440000,true);
}

static void old_visits(void)
{
    fresh_profile();
    // Independent slots from before the shared wait. One has a higher
    // pre-reboot uptime; two have the same UTC start.
    for (int i = 0; i < SAVE_COUNT; ++i) {
        create(i,false);
        g.day.ship_start = i ? night : night-SKY_TICKS;
        g.day.ship_ms = i ? 10000*i : uptime;
        g.day.saved_at = night+(3-i)*SKY_TICKS;
        CHECK(save_game(&g,&paths));
    }
    for (int i = 0; i < SAVE_COUNT; ++i) {
        game_init(&g);
        reopen(i);
        try_visit(night+SKY_TICKS,20000+479999,false);
        CHECK(g.day.ship_ms == (i ? 10000*i : uptime) && !g.dirty);
        try_visit(night+SKY_TICKS,20000+480000,true);
    }
}

// Earlier versions scheduled each town independently. Let the scheduler
// make both SHIP and DROP, using only this town's history for admission.
static int independent_visit(int slot, int64_t utc, int64_t ms)
{
    game_init(&g);
    load_slot(slot);
    flyby_resume(&g);
    try_visit(utc,ms,true);
    for (int i = 1; i <= FLYBY_TICKS; ++i) {
        ++g.day.saved_at;
        ++g.sky_ticks;
        if (ms) g.uptime_ms = ms+i*1000/SIM_HZ;
        flyby_tick(&g);
    }
    CHECK(!g.flyby.ticks && drop_count(&g.day) == 1 && save_game(&g,&paths));
    return g.day.drops[0].id;
}

static void upgrade(int a, int b, bool fast, int offset)
{
    int c = 3-a-b;
    int64_t first = night+SKY_TICKS+72*SIM_HZ;
    int64_t second = first+offset;
    int64_t latest = first > second ? first : second;
    int64_t recent = uptime+120000;
    fresh_profile();
    for (int i = 0; i < SAVE_COUNT; ++i) create(i,fast);
    int one = independent_visit(a,first,uptime);
    int two = independent_visit(b,second,recent);
    uint64_t ra = revision(a), rb = revision(b);

    game_init(&g);
    reopen(c);
    try_visit(latest+SKY_TICKS,recent+359999,false);
    try_visit(latest+SKY_TICKS,recent+360000,false); // Eight minutes after A only.
    CHECK(!g.day.ship_start && !g.day.ship_ms && !drop_count(&g.day) && !g.dirty);
    CHECK(g.last_ship == latest && g.last_ship_ms == recent);
    reopen(a);
    try_visit(latest+SKY_TICKS,recent+479999,false);
    CHECK(!g.dirty && g.day.ship_start == first && g.day.ship_ms == uptime);
    reopen(b);
    try_visit(latest-SKY_TICKS,recent+480000,false);
    try_visit(latest,recent+480000,false);
    CHECK(!g.dirty && g.day.ship_start == second && g.day.ship_ms == recent);

    game_init(&g);
    reopen(c);
    try_visit(latest+SKY_TICKS,recent+479999,false);
    try_visit(latest+SKY_TICKS,recent+480000,true);
    for (int i = 1; i < FLYBY_BOO; ++i) flyby_tick(&g);
    int id = g.flyby.drop;
    CHECK(id && drop_count(&g.day) == 1 && save_game(&g,&paths));
    game_init(&g);
    reopen(c);
    CHECK(drop_claim(&g.day,g.city,id,NULL) && save_game(&g,&paths));
    reopen(c);
    CHECK(!drop_count(&g.day) && !drop_claim(&g.day,g.city,id,NULL));
    CHECK(revision(a) == ra && revision(b) == rb);
    reopen(a);
    CHECK(drop_claim(&g.day,g.city,one,NULL) && save_game(&g,&paths));
    reopen(b);
    CHECK(drop_claim(&g.day,g.city,two,NULL) && save_game(&g,&paths));
    try_visit(latest+2*SKY_TICKS,recent+960001,true);
}

static void mixed_clocks(bool fast)
{
    fresh_profile();
    for (int i = 0; i < SAVE_COUNT; ++i) create(i,fast);
    independent_visit(0,night,400000); // Previous boot.
    independent_visit(1,night+2*SKY_TICKS,10000);
    independent_visit(2,night+SKY_TICKS,130000);
    uint64_t original = revision(0);
    int64_t next = night+3*SKY_TICKS;
    game_init(&g);
    reopen(2);
    try_visit(next,0,false);
    try_visit(next,170000,false);
    CHECK(g.last_ship == night+2*SKY_TICKS && g.last_ship_ms == 130000);
    // The clock has now passed the discarded timestamp. Switching back
    // must neither revive it nor write another town's wait into this one.
    reopen(0);
    try_visit(next,609999,false);
    CHECK(!g.dirty && g.day.ship_ms == 400000 && revision(0) == original);
    reopen(1);
    try_visit(next,610000,true);

    // A lower sample after a confirmed wait belongs to the real-time
    // owner, which here is different from the latest UTC owner.
    game_init(&g);
    reopen(1);
    try_visit(next,170000,false);
    try_visit(next,30000,false);
    CHECK(!g.dirty && g.day.ship_ms == 10000 && g.last_ship_ms == 30000);
    uint64_t other = revision(1);
    reopen(2);
    try_visit(next,509999,false);
    CHECK(g.dirty && g.day.ship_ms == 30000 && save_game(&g,&paths));
    CHECK(revision(0) == original && revision(1) == other);
    try_visit(next,510000,true);
}

static void legacy_pickup(void)
{
    fresh_profile();
    create(0,false);
    create(1,true);
    // Before SHIP, a waiting reward with this night's ID was the only
    // evidence of a visit. A different night's pickup proves nothing.
    int id = 1+(int)(night/SKY_TICKS);
    CHECK(drop_offer(&g.day,&g.town,g.city,(Cell){17,18},id-1,0) && save_game(&g,&paths));
    game_init(&g);
    reopen(0);
    CHECK(!g.last_ship);
    reopen(1);
    int64_t stamp = g.day.saved_at;
    CHECK(drop_offer(&g.day,&g.town,g.city,(Cell){17,18},id,0) && save_game(&g,&paths));
    uint64_t old = revision(1);
    game_init(&g);
    reopen(0);
    try_visit(night+SKY_TICKS,uptime,false);
    CHECK(g.last_ship == stamp && !g.day.ship_start && !g.dirty && revision(1) == old);
    reopen(1);
    CHECK(drop_claim(&g.day,g.city,id,NULL));
    try_visit(night+SKY_TICKS,uptime+479999,false);
    CHECK(g.day.ship_start == stamp && g.day.ship_ms == uptime && save_game(&g,&paths));
    game_init(&g);
    reopen(0);
    try_visit(night+SKY_TICKS,uptime+480000,true);
}

static void frame(int count)
{
    while (count) {
        int ticks = story_batch(&g,count);
        CHECK(ticks > 0 && ticks <= count);
        g.clock.ticks += ticks;
        mood_step(&g,ticks);
        animate_steps(&g,ticks);
        day_wish_step(&g.day,ticks);
        story_finds_step(&g,ticks);
        city_street_step(g.city,ticks,g.fast);
        day_advance_meal(&g.day,ticks,g.fast,0);
        story_build_step(&g,production_ticks(ticks,g.fast));
        encounter_step(&g,ticks);
        count -= ticks;
    }
}

static void rent_boundary(bool fast, int due)
{
    fresh_profile();
    create(0,fast);
    g.sky_ticks = DAYLIGHT_TICKS+30*SIM_HZ;
    g.walk_seed = 4;
    g.day.dave_rent = production_ticks(due,fast);
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (i != DAVE) g.startled[i] = 1000;
    g.walkers[DAVE] = (Walker){.position={17,18},.cell={17,18},.rest=400};
    frame(FLYBY_BOO-5);
    CHECK(g.flyby.who == DAVE && flyby_holds(&g.flyby,DAVE));
    static Game before;
    before = g;
    StreetDrop expected = {0};
    for (int batch = 1; batch <= 5; ++batch) {
        g = before;
        g.camera.zoom = batch%2 ? ZOOM_MAX : ZOOM_MIN;
        frame(5-batch);
        frame(batch);
        CHECK(!day_rent_left(&g.day,DAVE));
        CHECK(drop_count(&g.day) == (due == FLYBY_BOO));
        if (batch == 1) expected = g.day.drops[0];
        CHECK(!memcmp(&expected,&g.day.drops[0],sizeof expected));
        CHECK(day_take_rent(&g.day,DAVE) && !day_take_rent(&g.day,DAVE));
        CHECK(save_game(&g,&paths));
    }
    reopen(0);
    CHECK(drop_count(&g.day) == (due == FLYBY_BOO) && !day_take_rent(&g.day,DAVE));
    CHECK(!memcmp(&expected,&g.day.drops[0],sizeof expected));
    printf("%dx, rent tick %d: %d drop(s), batches 1..5\n",fast ? 20 : 1,due,drop_count(&g.day));
}

// The review's seed 4 layout. Keep the actual walker, sight lines, night
// and City seed: the two lots give different rolls at the same address.
static void construction(int lot, int remaining)
{
    fresh_profile();
    city_free(paths.city);
    g.mode = STORY;
    g.walk_seed = 1020562323;
    FirstDay *d = &g.day;
    day_init(d);
    strcpy(d->name,"Cove-a4319bd6");
    d->kitchen.coins = 2500000;
    d->jelly = 14;
    CHECK(day_town(d,&g.town) && day_build(d,&g.town,(Object){PINEAPPLE,9,10}));
    d->harvests = 63;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,&g.town,(Object){DAVE_HOME,9,20}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&g.town,(Object){BAKERY,11,20}));
    d->sectors = 0xffff;
    CHECK(day_clear(d,(Cell){0,0},0));
    CHECK(day_build(d,&g.town,(Object){MOAI,1,0}));
    CHECK(day_build(d,&g.town,(Object){ROCK_HOME,21,23}));
    CHECK(day_build(d,&g.town,(Object){NET_STORE,0,28}));
    if (lot == ICE_CREAM_LOT) d->kitchen.xp = passport_xp(23);
    CHECK(day_begin_build(d,&g.town,(Object){lot_kinds[lot],3,0},0));
    CHECK(d->construction[lot] >= remaining && !day_build_step(d,d->construction[lot]-remaining));
    g.sky_ticks = DAYLIGHT_TICKS+12*SIM_HZ;
    d->saved_at = INT64_C(2000000)*SKY_TICKS+g.sky_ticks;
    g.uptime_ms = uptime;
    g.city = paths.city = city_import(d,83);
    CHECK(g.city && city_attach(g.city,d));
    story_neighbors(&g);
    CHECK(city_slot_save(g.city,paths.towns[0]));
}

static void frames(int ticks, int batch)
{
    while (ticks > 0) {
        int n = ticks < batch ? ticks : batch;
        frame(n);
        ticks -= n;
    }
}

static void opening(int lot, bool fast, int due, int rent)
{
    uint8_t expected[DAY_SAVE_BYTES], actual[DAY_SAVE_BYTES];
    size_t size = 0;
    // At 20x Bill's whole build takes 225 ticks. For a later deadline,
    // spend the first 20 ticks at 1x before switching to fast production.
    int slow = production_ticks(due,fast) > build_ticks(lot) ? 20 : 0;
    int work = slow+production_ticks(due-slow,fast);
    for (int batch = 1; batch <= 5; ++batch) {
        construction(lot,work-(fast && rent ? 7 : 0));
        if (rent) g.day.rent = slow+production_ticks(rent-slow,fast)-(fast ? 19 : 0);
        g.camera = (TownCamera){batch%2 ? project(15,15) : project(-50,50),batch%2 ? ZOOM_MAX : ZOOM_MIN};
        frames(slow,1);
        g.fast = g.day.saved_fast = fast;
        // Keep the first sample identical. Compare 242 singles + 1+1 vs
        // 242 singles + 2, then end with a frame of exactly 3, 4 or 5.
        int split = FLYBY_BOO-(batch == 1 ? 2 : batch);
        if (split >= due) split = due-1;
        frame(1);
        frames(split-slow-1,batch <= 2 ? 1 : batch);
        CHECK(g.flyby.ticks == split && g.flyby.who == SPONGEBOB && !drop_count(&g.day));
        if (split >= FLYBY_HUSH) CHECK(flyby_holds(&g.flyby,SPONGEBOB));
        frames(FLYBY_BOO-split,batch);
        bool pays = due == FLYBY_BOO && (!rent || rent == FLYBY_BOO);
        CHECK(day_built(&g.day,lot) && drop_count(&g.day) == pays);
        if (pays) CHECK(g.day.drops[0].item == (lot == BILL_LOT ? ONION : POTATO));
        if (rent) CHECK(g.day.visits[SPONGEBOB] && !day_rent_left(&g.day,SPONGEBOB));
        CHECK(save_game(&g,&paths));
        reopen(0);
        CHECK(day_built(&g.day,lot) && drop_count(&g.day) == pays && g.day.ship_start);
        size_t n = day_encode(&g.day,actual);
        CHECK(n);
        if (batch == 1) {
            size = n;
            memcpy(expected,actual,size);
        }
        CHECK(n == size && !memcmp(expected,actual,n));
        if (rent) CHECK(day_rent(&g.day) && !day_rent(&g.day));
        if (pays) CHECK(drop_claim(&g.day,g.city,2000001,NULL));
        CHECK(save_game(&g,&paths));
        reopen(0);
        CHECK(!drop_count(&g.day) && !drop_claim(&g.day,g.city,2000001,NULL));
        if (rent) CHECK(!day_rent(&g.day));
    }
}

static void interrupted(bool fast, bool fishing)
{
    for (int batch = 1; batch <= 5; ++batch) {
        construction(ICE_CREAM_LOT,production_ticks(FLYBY_BOO+10,fast));
        g.fast = g.day.saved_fast = fast;
        frames(FLYBY_BOO-2,batch);
        CHECK(flyby_holds(&g.flyby,SPONGEBOB));
        int cost = day_skip_cost(&g.day,ICE_CREAM_LOT), jelly = g.day.jelly;
        if (fishing) {
            editor_action(&g,(Action){ACT_FISH_PANEL,SPONGEBOB});
            editor_action(&g,(Action){ACT_FISH_SOLO,SPONGEBOB});
            CHECK(day_trip(&g.day,SPONGEBOB) == 0);
        } else {
            g.panel = CONSTRUCTION_PANEL;
            g.construction_lot = ICE_CREAM_LOT;
            editor_action(&g,(Action){ACT_SKIP_BUILD,ICE_CREAM_LOT});
        }
        frames(5,batch);
        CHECK(g.flyby.returning && !drop_count(&g.day) && save_game(&g,&paths));
        reopen(0);
        CHECK(!drop_count(&g.day) && g.day.ship_start && !g.flyby.ticks);
        if (fishing) {
            CHECK(g.day.trips[0].ticks == FISH_TICKS-production_ticks(5,fast));
            day_step(&g.day,g.day.trips[0].ticks);
            CHECK(day_fish_claim(&g.day,SPONGEBOB,NULL) && !day_fish_claim(&g.day,SPONGEBOB,NULL));
        } else CHECK(day_built(&g.day,ICE_CREAM_LOT) && g.day.jelly == jelly-cost);
    }
}

static void builder(bool fast)
{
    construction(ICE_CREAM_LOT,production_ticks(6,fast)-1);
    g.fast = g.day.saved_fast = fast;
    CHECK(day_send_builder(&g.day,ICE_CREAM_LOT));
    CHECK(story_batch(&g,5) == 1); // Walking to the site.
    g.day.builder = ICE_CREAM_LOT+1;
    CHECK(story_batch(&g,5) == 3); // On site, twice as fast, odd amount left.
    g.day.rent = production_ticks(2,fast);
    CHECK(story_batch(&g,5) == 2);
}

static void stroke(bool erase)
{
    g.tool = ROADS;
    g.pressed = g.over_world = true;
    g.hover_cell = (Cell){5,0};
    editor_paint(&g,erase);
    CHECK(g.painting);
}

static void close_erase(void)
{
    fresh_profile();
    create(0,false);
    stroke(false);
    editor_cancel_pointer(&g);
    CHECK(drop_offer(&g.day,&g.town,g.city,(Cell){5,0},7,0));
    CHECK(g.day.drops[0].at.x == 5 && !g.day.drops[0].at.y);
    CHECK(save_game(&g,&paths));
    stroke(true);
    CHECK(g.day.drops[0].at.x == 5 && save_game(&g,&paths));
    CHECK(!g.painting && !g.pressed);
    reopen(0);
    CHECK(!city_paved(g.city,(Cell){5,0}) && g.day.drops[0].at.x == 4 && !g.day.drops[0].at.y);
    CHECK(drop_claim(&g.day,g.city,7,NULL));
    stroke(false);
    editor_cancel_pointer(&g);
    stroke(true);
    CHECK(save_game(&g,&paths));
    reopen(0);
    CHECK(!drop_count(&g.day) && !city_paved(g.city,(Cell){5,0}));
}

static void switch_retry(void)
{
    fresh_profile();
    for (int i = 0; i < SAVE_COUNT; ++i) {
        create(i,i == 1);
        g.day.saved_at += i*SKY_TICKS;
        g.sky_ticks = DAYLIGHT_TICKS+30*SIM_HZ;
        g.uptime_ms += i*480000;
        animate_steps(&g,1);
        CHECK(g.flyby.ticks && drop_offer(&g.day,&g.town,g.city,(Cell){16,18},50+i,0));
        CHECK(save_game(&g,&paths));
    }
    reopen(1);
    int coins = g.day.kitchen.coins;
    CHECK(drop_claim(&g.day,g.city,51,NULL));
    CHECK(drop_offer(&g.day,&g.town,g.city,(Cell){14,18},90,0));
    g.day.saved_at -= 4000*SIM_HZ;
    FirstDay unsaved = g.day;
    g.leave = true;
    SavePaths bad = paths;
    strcat(bad.towns[1],"/blocked"); // regular file cannot also be a directory
    CHECK(!save_game(&g,&bad));
    editor_save_failed(&g,true);
    CHECK(g.dirty && g.save_switch && !g.leave && !memcmp(&g.day,&unsaved,sizeof unsaved));
    FirstDay disk;
    CHECK(city_slot_summary(&disk,paths.towns[1]) && disk.kitchen.coins == coins && drop_slot(&disk,51) == 0);
    editor_action(&g,(Action){ACT_RETRY_SAVE,0});
    CHECK(g.leave && save_game(&g,&paths));
    for (int i = 0; i < SAVE_COUNT; ++i) {
        reopen(i);
        CHECK(g.day.ship_start == night+30*SIM_HZ+i*SKY_TICKS && g.day.ship_ms == uptime+i*480000);
        CHECK(g.day.saved_at == g.day.ship_start-(i == 1 ? 4000*SIM_HZ : 0));
        CHECK(drop_count(&g.day) == 1 && g.day.kitchen.coins == coins+(i == 1 ? DROP_VALUE : 0));
        CHECK(drop_slot(&g.day,i == 1 ? 90 : 50+i) == 0 && !drop_claim(&g.day,g.city,51,NULL));
    }
}

int main(void)
{
    CHECK(monotonic_ms() > 0);
    for (int fast = 0; fast <= 1; ++fast) {
        rollback(fast,false);
        rollback(fast,true);
        cooldown(fast);
        for (int a = 0; a < SAVE_COUNT; ++a)
            for (int b = 0; b < SAVE_COUNT; ++b)
                if (a != b) {
                    switch_towns(a,b,fast);
                    upgrade(a,b,fast,-60*SIM_HZ);
                    upgrade(a,b,fast,-SKY_TICKS);
                    upgrade(a,b,fast,0);
                    upgrade(a,b,fast,60*SIM_HZ);
                }
        unknown_uptime(fast);
        mixed_clocks(fast);
        rent_boundary(fast,FLYBY_BOO-1);
        rent_boundary(fast,FLYBY_BOO);
        interrupted(fast,false);
        interrupted(fast,true);
        builder(fast);
        for (int due = FLYBY_BOO-1; due <= FLYBY_BOO; ++due) {
            for (int i = 0; i < 2; ++i) {
                int lot = i ? BILL_LOT : ICE_CREAM_LOT;
                opening(lot,fast,due,0);
                opening(lot,fast,due,FLYBY_BOO-1);
                opening(lot,fast,due,FLYBY_BOO);
            }
        }
    }
    opening(BILL_LOT,true,225,0);
    unrelated_slot();
    old_visits();
    legacy_pickup();
    close_erase();
    switch_retry();
    city_free(paths.city);
    for (int i = 0; i < SAVE_COUNT; ++i) CHECK(!remove(paths.towns[i]));
    return 0;
}
