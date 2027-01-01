/* HEX-786: a live frame covers one through five 30 Hz ticks. Every way of
 * grouping them must agree with the same saved street run one tick at a time. */
#include "dish_town.h"
#include "core/dishes.h"
#include "editor.h"
#include <string.h>

static Game game;
static const char path[] = "hunger-frames-test.town";
enum Case { HUNGER, VISIT, EARLY, EQUAL, LATE, RESERVE, STILL_FULL, LUNCH, AT_MOVIE, SOLD, ORDINARY };

static void save_case(bool expanded, bool fast, enum Case which)
{
    FirstDay d;
    City *city = NULL;
    Town town;
    remove(path);
    if (expanded) city = dish_city(&d,&town,path);
    else {
        d = dish_town();
        d.saved_at = 1800000000LL*SIM_HZ;
    }
    d.saved_fast = fast;
    d.kelp_furry = d.kelp_recovered = 0;
    d.shakes_served = 1;
    for (int food = FIRST_DISH; food < SAILORS_SURPRISE; ++food) CHECK(dish_learn(&d,food));
    d.kitchen.stock[KELP_SHAKE] = 1;
    d.kitchen.stock[SALAD] = d.kitchen.stock[TOAST] = d.kitchen.stock[BURGER] = 4;
    d.random = which <= LATE ? 10 : 3;
    d.shake_window[DAVE] = 3;
    Wish *w = &d.wishes[DAVE];
    if (which <= LATE) {
        w->food = KELP_SHAKE;
        if (which == HUNGER) {
            w->wait = 1;
            d.shake_window[DAVE] = 18542;
        } else {
            if (which == VISIT) {
                d.dave_rent = 0;
                d.visits[DAVE] = 2;
            }
            d.wish_age[DAVE] = WISH_TICKS-3;
            d.shake_window[DAVE] = 9544-(which == VISIT ? 0 : which-EARLY);
        }
    } else {
        d.wishes[PATRICK].food = BURGER;
        d.wish_age[PATRICK] = WISH_TICKS-3;
        if (which == RESERVE || which == STILL_FULL) {
            w->food = TOAST;
            w->wait = which == RESERVE ? 2 : production_ticks(3,fast);
        } else if (which == LUNCH) {
            uint64_t pair = resident_bit(KRABS) | resident_bit(DAVE);
            CHECK(day_request_accept(&d,pair,request_preview(&d,pair,NULL)));
        } else if (which == AT_MOVIE) {
            CHECK(day_movie_start(&d) && day_work_enter(&d,DAVE));
        } else if (which == SOLD) {
            d.kitchen.stock[KELP_SHAKE] = 0;
        } else {
            d.shake_window[DAVE] = 0;
            d.kelp_furry = d.kelp_recovered = 1;
            d.shakes_served = 2;
            ++d.shakes_made;
            d.wish_age[KRABS] = WISH_TICKS-1;
            d.wish_age[JUDY] = WISH_TICKS-3;
            d.wishes[DAVE].wait = production_ticks(2,fast)+1;
        }
    }
    CHECK(day_start(&d,job_slot(OVEN,0),BUN));
    if (expanded) {
        CHECK(branch_start(city,city_second(city,GRILL)->id,0,PATTY));
        city->homes[0].wish.age = WISH_TICKS-2;
    }
    CHECK(day_valid(&d));
    CHECK(city ? city_slot_update(city,path) : day_save_slot(&d,path,true));
    city_free(city);
}

static void offline(void)
{
    City *city = NULL;
    FirstDay d;
    CHECK(city_slot_load(&city,path,160) && city_attach(city,&d));
    FirstDay before = d;
    int ticks = 7200*SIM_HZ;
    city_houses_away(city,ticks,d.saved_fast);
    day_elapsed(&d,d.saved_at+ticks);
    CHECK(!d.kitchen.jobs[job_slot(OVEN,0)].ticks);
    const CityBranch *grill = city_second(city,GRILL);
    if (grill) CHECK(!grill->jobs[0].ticks && city_home(city,0)->wish.age == WISH_TICKS-2);
    CHECK(!memcmp(before.wishes,d.wishes,sizeof d.wishes));
    CHECK(!memcmp(before.wish_age,d.wish_age,sizeof d.wish_age));
    CHECK(!memcmp(before.shake_window,d.shake_window,sizeof d.shake_window));
    CHECK(d.random == before.random && day_valid(&d));
    city_free(city);
}

static StreetFrame frame(int n, bool paused)
{
    int ticks = sim_advance(&game.clock,(double)n/SIM_HZ,paused);
    CHECK(ticks == (paused ? 0 : n));
    return story_street_step(&game,ticks);
}

static uint64_t play(enum Case which, int total, int cuts)
{
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 10;
    game.panel = which == HUNGER ? TASK_PANEL : NO_PANEL;
    FirstDay *d = &game.day;
    CHECK(city_slot_load(&game.city,path,160) && city_attach(game.city,d));
    game.fast = d->saved_fast;
    CHECK(day_town(d,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
    int window = d->shake_window[DAVE], rate = production_ticks(1,game.fast);
    int slot = job_slot(OVEN,0), oven = d->kitchen.jobs[slot].ticks;
    const CityBranch *grill = city_second(game.city,GRILL);
    int patty = grill ? grill->jobs[0].ticks : 0;
    uint64_t changed = 0;
    int from = 0;
    for (int t = 1; t <= total; ++t) {
        if (t != total && !(cuts & (1<<(t-1)))) continue;
        FirstDay before = *d;
        StreetFrame pause = frame(60*SIM_HZ,true);
        CHECK(!pause.refreshed && !pause.ready && !pause.street_ready && !memcmp(&before,d,sizeof before));
        StreetFrame step = frame(t-from,false);
        changed |= step.refreshed;
        CHECK(game.clock.ticks == (unsigned)t && d->kitchen.jobs[slot].ticks == oven-rate*t);
        CHECK(d->shake_window[DAVE] == (window > t ? window-t : 0));
        if (grill) {
            CHECK(grill->jobs[0].ticks == patty-rate*t);
            CHECK(city_home(game.city,0)->wish.age == (WISH_TICKS-2+t)%WISH_TICKS);
        }
        if (which == HUNGER) {
            CHECK(day_hungry(d,DAVE) && d->wish_age[DAVE] == t-1);
        } else if (which <= LATE) {
            // 719/720/721 leave 9541/9540/9539 ticks respectively.
            // At equality Salad plus its maximum delay would be too late.
            int expiry = which == VISIT ? 4 : 3;
            int replacement = which == EARLY ? SALAD : TOAST;
            CHECK(d->wish_age[DAVE] == (WISH_TICKS+t-expiry)%WISH_TICKS);
            CHECK(d->wishes[DAVE].food == (t < expiry ? KELP_SHAKE : replacement));
            CHECK(!!(step.refreshed & resident_bit(DAVE)) == (from < expiry && t >= expiry));
        } else {
            CHECK(!!(step.refreshed & resident_bit(PATRICK)) == (from < 3 && t >= 3));
            if (t >= 3 && which != ORDINARY)
                CHECK(d->wishes[PATRICK].food == (which == RESERVE ? TOAST : ORANGE_JUICE));
            if (which == AT_MOVIE || which == LUNCH) CHECK(!d->wish_age[DAVE]);
            if (which == ORDINARY) CHECK(d->wish_age[DAVE] == (t > 3 ? t-3 : 0));
        }
        from = t;
    }
    if (which == RESERVE && total >= 3) {
        int served = d->wishes[DAVE].served;
        CHECK(d->wish_age[DAVE] == total-(game.fast ? 1 : 2));
        CHECK(city_story_deliver(game.city,d,DAVE,served,NULL));
        CHECK(!city_story_deliver(game.city,d,DAVE,served,NULL));
        CHECK(d->wishes[DAVE].food == KELP_SHAKE && d->kitchen.stock[KELP_SHAKE] == 1);
    }
    CHECK(day_valid(d));
    city_free(game.city);
    game.city = NULL;
    return changed;
}

int main(void)
{
    viewport_fit(VIEW_W,VIEW_H);
    for (int expanded = 0; expanded <= 1; ++expanded)
        for (int fast = 0; fast <= 1; ++fast)
            for (int which = HUNGER; which <= ORDINARY; ++which) {
                save_case(expanded,fast,which);
                if (which == HUNGER || which == VISIT || which == RESERVE) offline();
                for (int n = 1; n <= 5; ++n) {
                    // Set a bit at each tick followed by a frame boundary.
                    int singles = (1<<(n-1))-1;
                    uint64_t changed = play(which,n,singles);
                    FirstDay expected = game.day;
                    for (int cuts = 0; cuts < singles; ++cuts) {
                        CHECK(play(which,n,cuts) == changed);
                        CHECK(!memcmp(&expected,&game.day,sizeof expected));
                    }
                }
            }
    CHECK(!remove(path));
    puts("All 31 live frame partitions agree at both speeds in town and signed City.");
}
