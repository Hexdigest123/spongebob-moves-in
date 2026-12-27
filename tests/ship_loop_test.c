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

static void reopen(int slot)
{
    city_free(paths.city);
    paths.city = NULL;
    game_init(&g);
    g.town_slot = slot;
    g.mode = STORY;
    g.uptime_ms = INT64_C(5300000000);
    CHECK(city_slot_load(&paths.city,paths.towns[slot],1) && city_attach(paths.city,&g.day));
    g.city = paths.city;
    g.fast = g.day.saved_fast;
    CHECK(day_town(&g.day,&g.town));
    story_neighbors(&g);
    flyby_resume(&g);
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

int main(void)
{
    CHECK(monotonic_ms() > 0);
    for (int fast = 0; fast <= 1; ++fast) {
        rollback(fast,false);
        rollback(fast,true);
        cooldown(fast);
        rent_boundary(fast,FLYBY_BOO-1);
        rent_boundary(fast,FLYBY_BOO);
    }
    city_free(paths.city);
    CHECK(!remove(paths.towns[0]));
    return 0;
}
