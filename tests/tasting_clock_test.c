/* Best Frenemies: the five-minute wish can expire inside a live frame. */
#include "dish_town.h"
#include "core/dishes.h"
#include "core/elapsed.h"

static const char *path = "tasting-clock-test.town";

// Batch intervals with fixed availability. The live transitions use
// story_street_step in hunger_frames_test.c. Wishes alone never spend time.
static uint64_t advance(City *city, FirstDay *d, int ticks, bool fast)
{
    int before = d->shake_window[DAVE];
    uint64_t changed = city_story_wish_step(city,d,ticks);
    CHECK(d->shake_window[DAVE] == before);
    city_street_step(city,ticks,fast);
    day_advance_meal(d,ticks,fast,0);
    CHECK(d->shake_window[DAVE] == (before > ticks ? before-ticks : 0));
    return changed;
}

static void serve(City *city, FirstDay *d, int food)
{
    Wish w = d->wishes[DAVE];
    CHECK(w.food == food && day_hungry(d,DAVE));
    CHECK(city_story_deliver(city,d,DAVE,w.served,NULL));
}

static void hunger(City *city, FirstDay *d, bool fast)
{
    int wait = d->wishes[DAVE].wait;
    int ticks = fast ? (wait+19)/20 : wait;
    CHECK(ticks > 0 && !d->wish_age[DAVE]);
    advance(city,d,ticks-1,fast);
    CHECK(!day_hungry(d,DAVE));
    advance(city,d,1,fast);
    CHECK(day_hungry(d,DAVE) && !d->wish_age[DAVE]);
}

static void missed_shake(bool expanded, int seed, int delay, int left, int food)
{
    FirstDay d;
    City *city = NULL;
    Town town;
    remove(path);
    if (expanded) city = dish_city(&d,&town,path);
    else {
        d = dish_town();
        d.saved_at = 1800000000LL*SIM_HZ;
        CHECK(day_save_slot(&d,path,true) && city_slot_load(&city,path,160) && city_attach(city,&d));
    }
    d.kelp_furry = d.kelp_recovered = d.shakes_served = 0;
    CHECK(dish_learn(&d,KETCHUP_KABOBS) && dish_learn(&d,CRYING_JOHNNY));
    d.kitchen.stock[SALAD] = 4;
    d.kitchen.stock[KELP_SHAKE] = 2;
    d.kitchen.stock[KETCHUP_KABOBS] = 1;
    d.kitchen.stock[TOAST] = 3;
    d.random = seed;
    serve(city,&d,SALAD);
    hunger(city,&d,false);
    serve(city,&d,KELP_SHAKE);
    hunger(city,&d,false);
    advance(city,&d,delay,false);
    serve(city,&d,SALAD);
    hunger(city,&d,false);
    // Other residents' deadlines split this single update before Dave's.
    CHECK(city_slot_update(city,path));
    advance(city,&d,WISH_TICKS+2,false);
    CHECK(d.wishes[DAVE].food == food && d.shake_window[DAVE] == left-2);
    CHECK(d.wish_age[DAVE] == 2);
    unsigned random = d.random;
    CHECK(city_slot_load(&city,path,160) && city_attach(city,&d));
    advance(city,&d,WISH_TICKS-3,false);
    CHECK(d.wishes[DAVE].food == KELP_SHAKE && d.wish_age[DAVE] == WISH_TICKS-3);
    CHECK(d.shake_window[DAVE] == left+3 && city_slot_update(city,path));

    // Include a frame that continues past expiry. Its tail belongs to the
    // new offer and must not affect the choice, even with one tick to spare.
    const int frames[][3] = {{1,1,1},{2,1},{1,2},{3},{5}};
    for (size_t i = 0; i < sizeof frames/sizeof *frames; ++i) {
        CHECK(city_slot_load(&city,path,160) && city_attach(city,&d));
        SimClock clock = {0};
        CHECK(!sim_advance(&clock,1.0,true) && !advance(city,&d,0,false));
        CHECK(d.wish_age[DAVE] == WISH_TICKS-3);
        for (int j = 0; j < 3 && frames[i][j]; ++j) {
            int n = frames[i][j];
            CHECK(sim_advance(&clock,(double)n/SIM_HZ,false) == n);
            uint64_t changed = advance(city,&d,n,i%2);
            CHECK(!!(changed & resident_bit(DAVE)) == (clock.ticks >= 3));
        }
        int extra = (int)clock.ticks-3;
        CHECK(d.shake_window[DAVE] == left-extra && d.wish_age[DAVE] == extra);
        CHECK(d.wishes[DAVE].food == food && d.random == random);
        serve(city,&d,food);
        if (seed == 10) CHECK(d.wishes[DAVE].wait == (food == TOAST ? 7290 : 9540));
        bool fast = i%2;
        bool success = fast || left-extra > d.wishes[DAVE].wait;
        hunger(city,&d,fast);
        serve(city,&d,KELP_SHAKE);
        CHECK(d.fur_ticks[DAVE] == (success ? FUR_TICKS : 0));
        CHECK(d.shake_window[DAVE] == (success ? 0 : SHAKE_WINDOW) && day_valid(&d));
    }
    city_free(city);
    CHECK(!remove(path));
}

int main(void)
{
    for (int city = 0; city <= 1; ++city) {
        missed_shake(city,10,719,9541,SALAD);
        missed_shake(city,10,720,9540,TOAST);
        missed_shake(city,10,721,9539,TOAST);
        // Even Toast could take the last tick. Keep the ordinary fallback.
        missed_shake(city,1,2910,7290,SALAD);
    }
    puts("A missed shake uses the time left at wish expiry.");
}
