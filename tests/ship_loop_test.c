/* Exercise the real slot writer, offline catch-up and frame order without
 * starting a window, mixer or movie. All files are private to this test. */
#include "platform/loop.c"
#include "core/drops.h"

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

static void reopen(int slot)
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
                if (a != b) switch_towns(a,b,fast);
        unknown_uptime(fast);
        rent_boundary(fast,FLYBY_BOO-1);
        rent_boundary(fast,FLYBY_BOO);
    }
    unrelated_slot();
    old_visits();
    legacy_pickup();
    close_erase();
    switch_retry();
    city_free(paths.city);
    for (int i = 0; i < SAVE_COUNT; ++i) CHECK(!remove(paths.towns[i]));
    return 0;
}
