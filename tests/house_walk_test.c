/* HEX-582: civilian clocks, independent walks and the live doorway. */
#include "core/city_internal.h"
#include "core/level.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay base;
static Town town;

static void place(int kind)
{
    // Keep the northern parcels open for the walks and road changes.
    for (int y = DAY_EDGE; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object o = {kind,x,y};
            if (day_check(&base,&town,o,-1) != PLACE_OK) continue;
            CHECK(day_build(&base,&town,o));
            return;
        }
    CHECK(0);
}

static void setup(void)
{
    day_init(&base);
    base.sectors = 0xffff;
    base.kitchen.coins = 200000;
    base.kitchen.xp = passport_xp(PASSPORT_LAST);
    CHECK(day_town(&base,&town));
    place(PINEAPPLE);
    base.harvests = 63;
    base.kitchen.stock[BURGER] = 1;
    place(DAVE_HOME);
    CHECK(day_deliver(&base,DAVE,0,NULL) && day_clear(&base,(Cell){26,9},0));
    const int sites[] = {BAKERY,MOAI,ROCK_HOME,NET_STORE,JUDY_HOME,HARRY_HOME,TREEDOME,
                         POLICE_STATION,CHUM_BUCKET,CHUMINATOR,ANCHOR_HOME,JAIL,CINEMA};
    for (size_t i = 0; i < sizeof sites/sizeof sites[0]; ++i) place(sites[i]);
    CHECK(day_welcome_gene(&base));
    base.chum_made = base.chum_served = base.wishes[PLANKTON].served = 1;
    base.lab_done = base.work_done[PLANKTON] = 1;
    place(WORKSHOP);
    CHECK(passport_claim(&base,PASSPORT_LAST,NULL) && day_valid(&base));
}

static City *start(FirstDay *day, int facing)
{
    City *city = city_import(&base,11);
    CHECK(city && city_attach(city,day));
    CHECK(city_house_buy(city,&town,(Cell){3,3},facing));
    return city;
}

static bool same(Cell a, Cell b)
{
    return a.x == b.x && a.y == b.y;
}

static void legal(const City *city, const CityHome *h)
{
    CHECK(h->elapsed >= 0 && h->rest >= 0 && h->rest <= 5*SIM_HZ);
    if (h->phase == HOUSE_SITE || h->phase == HOUSE_INSIDE) {
        CHECK(same(h->cell,h->at) && same(h->next,h->at) && !h->rest);
        if (h->phase == HOUSE_SITE) CHECK(h->construction && !h->elapsed && h->rent == HOUSE_RENT);
        else CHECK(!h->construction && h->elapsed < HOUSE_VISIT);
        return;
    }
    CHECK(!h->construction && city_step_cost(city,h->cell) && city_step_cost(city,h->next));
    if (h->phase == HOUSE_ENTER || h->phase == HOUSE_EXIT) {
        CHECK(same(h->cell,h->next) && !h->rest && h->elapsed < HOUSE_DOOR);
        int x = h->cell.x-h->at.x, y = h->cell.y-h->at.y;
        CHECK((h->facing & 1 ? y : x) == (h->facing < 2 ? 2 : -1));
        CHECK((unsigned)(h->facing & 1 ? x : y) < 2);
        bool outward_left = h->facing == 1 || h->facing == 2;
        CHECK(h->left == (h->phase == HOUSE_EXIT ? outward_left : !outward_left));
    } else {
        CHECK(h->phase == HOUSE_STROLL || h->phase == HOUSE_RETURN);
        int dx = h->next.x-h->cell.x, dy = h->next.y-h->cell.y;
        CHECK(abs(dx)+abs(dy) <= 1 && h->elapsed < HOUSE_STEP);
        if (dx || dy) CHECK(!h->rest && h->left == (dx < dy));
    }
}

static void equal_walk(const CityHome *a, const CityHome *b)
{
    CHECK(a->phase == b->phase && a->elapsed == b->elapsed && a->rest == b->rest);
    CHECK(same(a->cell,b->cell) && same(a->next,b->next));
    CHECK(a->random == b->random && a->left == b->left);
}

static void clocks(bool fast)
{
    FirstDay a, b;
    City *single = start(&a,0), *batch = start(&b,0);
    CHECK(city_house_buy(single,&town,(Cell){30,3},3));
    CHECK(!city_work_slots(single,&a) && city_work_slots(batch,&b) == 1);
    const CityHome *h = city_home(single,0), *other = city_home(single,1);
    const CityHome *alone = city_home(batch,0);
    CHECK(h->random != other->random && !city_occupied_homes(single));
    int rate = fast ? 20 : 1, build = HOUSE_BUILD/rate, due = build+HOUSE_RENT/rate;
    int coins = a.kitchen.coins;
    uint32_t first = h->random, second = other->random;
    for (int i = 1; i <= due; ++i) {
        CHECK(city_houses_step(single,1,fast) == (i == build || i == due));
        legal(single,h);
        legal(single,other);
        if (i < build) CHECK(h->construction == HOUSE_BUILD-i*rate);
        else CHECK(h->rent == (due-i)*rate);
        if (i == build) CHECK(city_occupied_homes(single) == 2 && h->phase == HOUSE_EXIT);
        if (i > build+HOUSE_DOOR && i < due) CHECK(h->phase == HOUSE_STROLL);
    }
    CHECK(h->random != first && other->random != second && a.random == base.random);
    CHECK(!h->rent && !other->rent && h->phase == HOUSE_RETURN);
    CHECK(city_houses_step(batch,due,fast));
    equal_walk(h,alone);

    // A due payment starts one trip. Keeping it banked cannot start another.
    int inside = 0;
    for (int i = 0; i < 2*HOUSE_RENT/rate; ++i) {
        CHECK(!city_houses_step(single,1,fast));
        legal(single,h);
        CHECK(!h->rent && a.kitchen.coins == coins);
        inside += h->phase == HOUSE_INSIDE;
    }
    CHECK(inside == HOUSE_VISIT && h->phase == HOUSE_STROLL);
    CHECK(!city_houses_step(batch,2*HOUSE_RENT/rate,fast));
    equal_walk(h,alone);
    CHECK(city_house_collect(single,h->id,NULL) && !city_house_collect(single,h->id,NULL));
    CHECK(h->rent == HOUSE_RENT && !other->rent && a.kitchen.coins == coins+HOUSE_COINS);
    CHECK(city_houses_valid(single,&town));
    city_free(single);
    city_free(batch);
}

static void offline(void)
{
    FirstDay a, b;
    City *city = start(&a,1), *live = start(&b,1);
    const CityHome *h = city_home(city,0), *other = city_home(live,0);
    uint32_t random = h->random;
    CHECK(!city_houses_step(city,-1,true) && !city_houses_step(city,0,false));
    city_houses_away(city,INT64_MIN,false);
    city_houses_away(city,HOUSE_BUILD-7,false);
    CHECK(h->construction == 7 && h->rent == HOUSE_RENT);
    city_houses_away(city,1,true);
    CHECK(!h->construction && h->rent == HOUSE_RENT-13 && h->phase == HOUSE_EXIT && !h->elapsed);
    CHECK(!city_houses_step(live,HOUSE_BUILD-7,false) && city_houses_step(live,1,true));
    CHECK(other->rent == h->rent);
    equal_walk(h,other);
    city_houses_away(city,INT64_MAX,true);
    CHECK(!h->rent && h->random == random && h->phase == HOUSE_INSIDE && !h->elapsed);
    city_houses_away(city,INT64_MAX,false);
    CHECK(!h->rent && !h->elapsed && h->random == random);
    CHECK(!city_houses_step(city,HOUSE_VISIT+HOUSE_DOOR+7,true));
    CHECK(!city_houses_step(live,HOUSE_DOOR+7,false));
    equal_walk(h,other);
    CHECK(h->phase == HOUSE_STROLL && h->elapsed == 7);
    CityHome before = *other;
    city_houses_away(live,other->rent-1,false);
    CHECK(other->rent == 1);
    equal_walk(&before,other);
    city_houses_away(live,1,true);
    before.phase = HOUSE_RETURN;
    CHECK(!other->rent && city_house_collect(live,other->id,NULL));
    equal_walk(&before,other);
    for (int i = 0; i < 10*HOUSE_STEP && other->phase != HOUSE_INSIDE; ++i)
        CHECK(!city_houses_step(live,1,true));
    CHECK(other->phase == HOUSE_INSIDE && other->rent > 0);
    city_free(city);
    city_free(live);
}

static void doors(void)
{
    FirstDay day;
    City *city = start(&day,0);
    const CityHome *h = city_home(city,0);
    CHECK(!city_houses_step(city,9,false));
    CHECK(city_house_move(city,&town,h->id,(Cell){4,4},0));
    legal(city,h);
    CHECK(city_houses_step(city,HOUSE_BUILD-9,false));
    for (int facing = 0; facing < 4; ++facing) {
        CHECK(h->phase == HOUSE_EXIT && !h->elapsed);
        legal(city,h);
        Cell outside = h->cell;
        CHECK(!city_houses_step(city,HOUSE_DOOR,false));
        CHECK(h->phase == HOUSE_STROLL && same(h->cell,outside));
        city_houses_away(city,h->rent,false);
        CHECK(h->phase == HOUSE_RETURN && city_house_collect(city,h->id,NULL));
        CHECK(!city_houses_step(city,HOUSE_DOOR-1,true));
        CHECK(h->phase == HOUSE_ENTER && h->elapsed == HOUSE_DOOR-1 && same(h->cell,outside));
        legal(city,h);
        CHECK(!city_houses_step(city,HOUSE_VISIT,false));
        CHECK(h->phase == HOUSE_INSIDE && h->elapsed == HOUSE_VISIT-1);
        CHECK(city_house_move(city,&town,h->id,(Cell){5+facing,4},(facing+1)%4));
        legal(city,h);
        CHECK(!city_houses_step(city,1,true));
    }
    // Clearing jobs can close first one step, then the whole entrance.
    CHECK(!city_houses_step(city,5,false));
    Cell shared = h->cell;
    CHECK(city_house_move(city,&town,h->id,(Cell){shared.x,shared.y-2},1));
    CHECK(same(h->cell,shared) && h->elapsed == 5);
    legal(city,h);
    day.clearing[0] = (ClearingJob){.kind=CLAM,.cell=h->cell};
    city_houses_replan(city);
    legal(city,h);
    CHECK(h->phase == HOUSE_EXIT && h->elapsed == 5);
    day.clearing[1] = (ClearingJob){.kind=CLAM,.cell=h->cell};
    city_houses_replan(city);
    CHECK(!city_houses_step(city,2*HOUSE_VISIT,true));
    CHECK(h->phase == HOUSE_INSIDE);
    legal(city,h);
    day.clearing[0] = (ClearingJob){0};
    city_houses_replan(city);
    CHECK(!city_houses_step(city,1,false) && h->phase == HOUSE_EXIT);
    legal(city,h);
    CHECK(!city_houses_step(city,4,false));
    Cell from = h->cell;
    city_houses_away(city,INT64_MAX,true);
    CHECK(same(h->cell,from) && h->phase == HOUSE_ENTER && h->elapsed == HOUSE_DOOR-4);
    legal(city,h);
    CHECK(!city_houses_step(city,4,false) && h->phase == HOUSE_INSIDE && !h->elapsed);
    city_free(city);
}

static void blocked_return(void)
{
    FirstDay day;
    City *city = start(&day,0);
    const CityHome *h = city_home(city,0);
    CHECK(city_houses_step(city,HOUSE_BUILD+HOUSE_DOOR,false));
    Cell c = h->cell;
    city_houses_away(city,h->rent,false);
    CHECK(city_house_move(city,&town,h->id,(Cell){22,4},2));
    const Cell walls[] = {{c.x+1,c.y},{c.x-1,c.y},{c.x,c.y+1},{c.x,c.y-1}};
    for (int i = 0; i < 4; ++i) day.clearing[i] = (ClearingJob){.kind=CLAM,.cell=walls[i]};
    city_houses_replan(city);
    CHECK(!city_houses_step(city,6*SIM_HZ,true));
    CHECK(h->phase == HOUSE_RETURN && h->rest && same(h->cell,c) && same(h->next,c));
    legal(city,h);
    day.clearing[0] = (ClearingJob){0};
    city_houses_replan(city);
    CHECK(!city_houses_step(city,HOUSE_STEP+4,false));
    CHECK(same(h->cell,walls[0]) && h->elapsed == 4);
    day.clearing[0] = (ClearingJob){.kind=CLAM,.cell=h->cell};
    day.clearing[4] = (ClearingJob){.kind=CLAM,.cell=h->next};
    city_houses_replan(city);
    CHECK(h->phase == HOUSE_RETURN && !h->elapsed && !h->rent);
    legal(city,h);
    city_free(city);
}

static void edits(void)
{
    FirstDay day;
    City *city = start(&day,0);
    const CityHome *h = city_home(city,0);
    CHECK(city_houses_step(city,HOUSE_BUILD+HOUSE_DOOR+7,false));
    Cell current = h->cell;
    day.clearing[0] = (ClearingJob){.kind=CLAM,.cell=h->next};
    city_houses_replan(city);
    legal(city,h);
    CHECK(same(h->cell,current) && !h->elapsed);
    CHECK(!city_houses_step(city,7,false));
    Cell next = h->next;
    day.clearing[0].cell = current;
    city_houses_replan(city);
    legal(city,h);
    CHECK(same(h->cell,next));
    day.clearing[0] = (ClearingJob){0};

    // A distant move sends the fish across both seams. Keep a generated
    // root just outside one of the two new door cells.
    const Cell parcels[] = {{-1,0},{-1,-1},{0,-1}};
    const Cell root = {-5,-3};
    for (int i = 0; i < 3; ++i) {
        CityQuote q;
        CHECK(city_quote(city,parcels[i],&q) && city_purchase(city,q));
        for (int y = 0; y < DAY_EDGE; ++y)
            for (int x = 0; x < DAY_EDGE; ++x) {
                Cell c = {parcels[i].x*DAY_EDGE+x,parcels[i].y*DAY_EDGE+y};
                if (!same(c,root) && city_obstacle(city,c)) CHECK(city_clear(city,c,0));
            }
    }
    CHECK(city_obstacle(city,root));
    CHECK(!city_houses_step(city,6,false));
    CityHome before = *h;
    CHECK(city_house_move(city,&town,h->id,(Cell){-8,-4},0));
    equal_walk(&before,h);
    city_houses_away(city,h->rent,false);
    for (int i = 0; i < 50*HOUSE_STEP && h->phase != HOUSE_ENTER; ++i) {
        CHECK(!city_houses_step(city,1,false));
        legal(city,h);
    }
    CHECK(h->phase == HOUSE_ENTER && h->cell.x == -6);
    CHECK(!city_houses_step(city,5,false));
    CHECK(city_house_move(city,&town,h->id,h->at,3));
    CHECK(h->phase == HOUSE_RETURN);
    for (int i = 0; i < 20*HOUSE_STEP && h->phase != HOUSE_ENTER; ++i)
        CHECK(!city_houses_step(city,1,false));
    CHECK(h->phase == HOUSE_ENTER && h->cell.y == -5);
    legal(city,h);
    city_free(city);
}

static void streets(void)
{
    FirstDay day;
    City *city = start(&day,0);
    const CityHome *h = city_home(city,0);
    Town paved = town;
    for (int x = 5; x <= 15; ++x) CHECK(day_road(&day,&paved,(Cell){x,2},true));
    CHECK(day_road(&day,&paved,(Cell){5,3},true) && day_road(&day,&paved,(Cell){15,3},true));
    city_sync_roads(city,&paved);
    CHECK(city_houses_step(city,HOUSE_BUILD+HOUSE_DOOR,false));
    CHECK(same(h->cell,(Cell){5,3}));
    city_houses_away(city,h->rent,false);
    CHECK(city_house_move(city,&paved,h->id,(Cell){16,3},2));
    // Twelve paved steps are cheaper than ten across bare sand.
    for (int i = 0; i < 12; ++i) {
        CHECK(!city_houses_step(city,HOUSE_STEP,false));
        CHECK(city_paved(city,h->cell));
    }
    CHECK(h->phase == HOUSE_ENTER && same(h->cell,(Cell){15,3}));
    city_free(city);
}

// At the edge of the usual walks, the only way on can lead out of them. Take it
// instead of standing there until the next rent.
static void edge(void)
{
    FirstDay day;
    City *city = start(&day,0);
    CityHome *h = city->homes;
    CHECK(city_houses_step(city,HOUSE_BUILD+HOUSE_DOOR,false));
    h->cell = h->next = (Cell){12,3};
    h->elapsed = h->rest = 0;
    day.clearing[0] = (ClearingJob){.kind=CLAM,.cell={11,3}};
    day.clearing[1] = (ClearingJob){.kind=CLAM,.cell={12,4}};
    city_houses_replan(city);
    CHECK(same(h->cell,(Cell){12,3}));
    for (int t = 0, still = 0; t < HOUSE_RENT/4; ++t) {
        Cell from = h->cell;
        CHECK(!city_houses_step(city,1,false) && h->phase == HOUSE_STROLL);
        legal(city,h);
        still = same(h->cell,from) ? still+1 : 0;
        CHECK(still <= 5*SIM_HZ+HOUSE_STEP);
    }

    // Shut in at its own door, it waits outside, where it can still be fed.
    const Cell walls[] = {{6,3},{5,4},{5,2}};
    h->cell = h->next = (Cell){5,3};
    h->elapsed = h->rest = 0;
    for (int i = 0; i < 3; ++i) day.clearing[i] = (ClearingJob){.kind=CLAM,.cell=walls[i]};
    city_houses_replan(city);
    for (int t = 0; t < 30*SIM_HZ; ++t) {
        CHECK(!city_houses_step(city,1,false) && h->phase == HOUSE_STROLL);
        CHECK(same(h->cell,(Cell){5,3}) && same(h->next,h->cell));
    }
    city_free(city);
}

int main(void)
{
    setup();
    clocks(false);
    clocks(true);
    offline();
    doors();
    blocked_return();
    edits();
    streets();
    edge();
    return 0;
}
