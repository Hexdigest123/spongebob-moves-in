/* HEX-790. The town in the film goes through the same job starts, routes
 * and clocks as the tests. No scripted positions, throw frames or hits. */
#include "editor.h"
#include "core/city_internal.h"
#include "core/city_route.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/prizes.h"
#include "core/season.h"
#include "core/snow.h"
#include "render/boardwalk.h"
#include "render/lighting.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr,"%s:%d: step %d, tick %llu: %s\n",__FILE__,__LINE__,d->snow.step, \
            (unsigned long long)g.clock.ticks,#x); exit(EXIT_FAILURE); \
} } while (0)

enum { DAY = 300*SIM_HZ, NIGHT = 605*SIM_HZ };
static Game g;
static FirstDay *const d = &g.day;
static FirstDay stages[SNOW_STEPS+1];
static Art art;
static const int cast[] = {SPONGEBOB,PATRICK,SQUIDWARD,PLANKTON,KRABS,SANDY};

static void decoration(int kind, int x, int y)
{
    int slot = prize_count(d,-1);
    CHECK(prize_win(d,kind));
    if (!prize_place(d,&g.town,slot,(Object){kind,x,y},0)) {
        fprintf(stderr,"%s at %d,%d\n",catalog[kind].name,x,y);
        CHECK(false);
    }
}

static void neighborhood(void)
{
    game_init(&g);
    day_init(d);
    d->kitchen.coins = d->kitchen.xp = 100000;
    d->harvests = 63;
    d->sectors = 0xffff;
    d->opening[2] = (Cell){24,10};
    d->lots[PINEAPPLE_LOT] = (Cell){11,22};
    d->lots[DAVE_LOT] = (Cell){20,21};
    d->wishes[DAVE].served = 1;
    d->lots[BAKERY_LOT] = (Cell){20,9};
    d->lots[PATRICK_LOT] = (Cell){11,29};
    d->lots[SQUIDWARD_LOT] = (Cell){14,26};
    d->lots[NET_LOT] = (Cell){10,5};
    d->fishing_seed = 10;
    CHECK(day_town(d,&g.town));
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            if (x+y >= 35 && x+y <= 50 && x-y > -28 && x-y < 11)
                for (int part = 0; part < 2; ++part) day_clear(d,(Cell){x,y},part);
            if (g.town.paths[y][x] && x+y >= 39) CHECK(day_road(d,&g.town,(Cell){x,y},false));
        }
    d->lots[PINEAPPLE_LOT] = (Cell){18,22};
    d->lots[CHUM_LOT] = (Cell){21,19};
    d->lots[DAVE_LOT] = (Cell){12,21};
    CHECK(day_valid(d) && day_town(d,&g.town));
    CHECK(day_build(d,&g.town,(Object){TREEDOME,5,21}));
    CHECK(day_present(d,SANDY));
    for (int x = 10; x <= 26; ++x) {
        CHECK(day_road(d,&g.town,(Cell){x,44-x},true));
        CHECK(day_road(d,&g.town,(Cell){x,45-x},true));
    }
    CHECK(day_build(d,&g.town,(Object){TWIN_LIGHT,14,29}));
    CHECK(day_build(d,&g.town,(Object){SUNSET_LIGHT,19,20}));
    CHECK(day_build(d,&g.town,(Object){TWIN_LIGHT,9,33}));
    CHECK(day_build(d,&g.town,(Object){TWIN_LIGHT,25,17}));
    CHECK(day_build(d,&g.town,(Object){TWIN_LIGHT,21,28}));
    CHECK(day_build(d,&g.town,(Object){SUNSET_LIGHT,24,24}));
    CHECK(day_build(d,&g.town,(Object){TWIN_LIGHT,19,32}));
    for (int x = 13; x <= 17; ++x) CHECK(day_road(d,&g.town,(Cell){x,23},true));
    decoration(HOLIDAY_TREE,16,24);
    decoration(GIFT_STACK_3,21,30);
    decoration(SNOW_GLOBE,23,26);
    decoration(GARLAND_POLE,15,32);
    decoration(CANDY_ARCH,22,15);
    decoration(LAWN_REINDEER,17,33);
    decoration(NUTCRACKER_PLANKTON,27,21);
    decoration(GIFT_STACK_2,8,30);
    decoration(GARLAND_POLE,25,24);
    decoration(NUTCRACKER_1,14,34);
    decoration(SNOW_SNORKELER,26,25);
    decoration(SANTA_TRAP,16,20);
    decoration(HOLIDAY_TREE,25,27);
    decoration(HOLIDAY_TREE,18,33);
    decoration(NUTCRACKER_2,9,35);
    decoration(NUTCRACKER_1,27,17);
    decoration(GIFT_STACK_3,27,18);
    decoration(GARLAND_POLE,11,35);
    CHECK(day_valid(d) && season_date(d,20261201) == SEASON_STARTED);
    stages[0] = *d;
    // Earn both trees and unlock 3818 via the supplied opening objectives.
    for (int step = 1; step <= SNOW_STEPS; ++step) {
        CHECK(snow_told(d,snow_dialogue(d)) && d->snow.step == step);
        const SnowGoal *goal = snow_goal(d);
        CHECK(goal && day_valid(d));
        stages[step] = *d;
        if (goal->gift == FORT_SQUIDWARD) {
            CHECK(snow_fort_place(d,&g.town,(Object){FORT_SQUIDWARD,14,21},0));
        } else if (goal->gift) {
            Object tree = goal->gift == SILVER_TREE ? (Object){SILVER_TREE,20,18} :
                                                    (Object){PINK_CORAL_TREE,12,28};
            CHECK(prize_place(d,&g.town,prize_count(d,-1)-1,tree,0));
        } else {
            for (int i = 0; i < SNOW_ROWS && goal->tasks[i]; ++i) {
                int id = goal->tasks[i], who = snow_tasks[id].who;
                if (!snow_hand(d,who)) CHECK(snow_task_start(d,id));
                if (step == 13) break;
                CHECK(snow_run(d,snow_tasks[id].seconds*SIM_HZ+2*SNOW_TRAVEL) || snow_job(d,who).phase == WORK_READY);
                CHECK(snow_claim(d,who,NULL));
                if (snow_dialogue(d) == SNOW_EUREKA) CHECK(snow_told(d,SNOW_EUREKA));
            }
        }
        CHECK(d->snow.step == step+1);
    }
}

static void load(FirstDay day)
{
    if (g.city) city_free(g.city);
    game_init(&g);
    g.mode = STORY;
    g.bubbles = false;
    g.walk_seed = 1357;
    g.sky_ticks = DAY;
    g.camera = (TownCamera){project(16.5f,24.5f),ZOOM_HOME};
    g.camera.center.y -= 30;
    *d = day;
    CHECK(day_valid(d) && day_town(d,&g.town));
    g.city = city_import(d,11);
    CHECK(g.city && city_attach(g.city,d));
    story_neighbors(&g);
}

static void reload(void)
{
    static unsigned char before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    FirstDay day;
    size_t n = day_encode(d,before);
    CHECK(n && day_decode(&day,before,n));
    load(day);
    CHECK(day_encode(d,after) == n && !memcmp(before,after,n));
}

static void start(int row)
{
    const SnowGoal *goal = snow_goal(d);
    CHECK(goal && snow_task_start(d,goal->tasks[row]));
}

static void advance(int ticks)
{
    SnowWars before = d->snow;
    g.clock.ticks += ticks;
    mood_step(&g,ticks);
    animate_steps(&g,ticks);
    CHECK(!memcmp(&before,&d->snow,sizeof before));
    city_street_step(g.city,ticks,g.fast);
    day_advance(d,ticks,g.fast);
}

static void play(int ticks)
{
    for (int i = 0; i < ticks; ++i) advance(1);
}

static void battle(bool second)
{
    load(stages[second ? 14 : 10]);
    CHECK(snow_goal(d)->quest == (second ? 3830 : 3818));
    start(1);
    start(2);
    start(5);
    if (!second) start(6);
    CHECK(day_valid(d));
}

static void active(int count)
{
    for (int i = 0; i < count; ++i) {
        int who = cast[i];
        const Walker *w = &g.walkers[who];
        const Thrower *t = &g.snowballs.throwers[who];
        CHECK(snow_busy(&g,who) && resident_available(&g,who));
        CHECK(w->snow.reserved && !w->elapsed && !w->remaining && city_step_cost(g.city,w->cell));
        CHECK(snow_job(d,who).phase == WORK_OUTSIDE && snow_task(d,who));
        CHECK(t->throwing == AT_HOUSE && t->target == snow_task(d,who)->target);
        CHECK(isfinite(snow_spot_cost(&g,t->target,w->cell)));
        CHECK(!meal_target(&g,who) && !resident_foreground(&g,who));
        for (int j = 0; j < i; ++j) {
            Cell b = g.walkers[cast[j]].cell;
            Vector2 v = project(w->cell.x-b.x,w->cell.y-b.y);
            CHECK(fabsf(v.x) >= 64 || fabsf(v.y) >= 64);
        }
    }
}

static void wars(void)
{
    battle(false);
    CHECK(snow_fight_start(d,KRABS,SANDY));
    play(20);
    CHECK(snow_hand(d,SPONGEBOB)->travel == SNOW_TRAVEL-20);
    CHECK(g.gait[SPONGEBOB].distance > 0);
    for (int i = 0; i < 4; ++i) CHECK(!snow_busy(&g,cast[i]));
    play(250);
    active(4);
    for (int i = 0; i < 4; ++i) {
        int who = cast[i];
        CHECK(g.snowballs.throwers[who].throws >= 2);
        CHECK(g.snowballs.houses[snow_house(snow_task(d,who)->target)].depth > 0);
        CHECK(!d->work[who].phase && !d->work[who].ticks);
    }
    CHECK(snow_busy(&g,KRABS) && snow_busy(&g,SANDY));
    CHECK(d->snow.fight_ticks == SNOW_FIGHT_TICKS-270);
    reload();
    play(1);
    active(4);
    CHECK(snow_busy(&g,KRABS) && snow_busy(&g,SANDY));
    int until = snow_hand(d,SPONGEBOB)->ticks;
    season_run(d,until-1);
    advance(4);
    CHECK(snow_hand(d,SPONGEBOB)->travel == SNOW_TRAVEL-3);
    for (int i = 0; i < 4; ++i) CHECK(!snow_busy(&g,cast[i]));
    play(SNOW_TRAVEL-4);
    advance(5); // Cross the last return tick inside a batch.
    for (int i = 0; i < 4; ++i) {
        int who = cast[i];
        CHECK(!g.walkers[who].snow.leg && resident_available(&g,who));
        CHECK(!d->work[who].phase && !d->work[who].ticks && !g.walkers[who].at_work);
        Cell c = g.walkers[who].cell, home = d->lots[day_home_lot(who)];
        CHECK(abs(c.x-home.x)+abs(c.y-home.y) <= 6);
        CHECK(snow_job(d,who).phase == WORK_READY && snow_claim(d,who,NULL));
    }
    CHECK(day_valid(d));
    battle(true);
    g.fast = true;
    play(270);
    active(3);
    CHECK(!snow_busy(&g,PLANKTON) && g.walkers[PLANKTON].snow.inside && !resident_available(&g,PLANKTON));
    CHECK(snow_hand(d,PLANKTON)->ticks == 24*60*SIM_HZ-180);
    CHECK(snow_hand(d,SQUIDWARD)->ticks == 120*SIM_HZ-180);
    CHECK(!snow_task_start(d,snow_goal(d)->tasks[6]));
    CHECK(day_valid(d));
}

static void pairs(void)
{
    for (int a = 0; a < 6; ++a)
        for (int b = a+1; b < 6; ++b) {
            int one = cast[a], two = cast[b];
            load(stages[10]);
            CHECK(snow_fight_start(d,one,two));
            bool hit = false, duck = false;
            for (int i = 0; i < 1100; ++i) {
                advance(1);
                CHECK(snow_busy(&g,one) == snow_busy(&g,two));
                if (!snow_busy(&g,one)) continue;
                CHECK(isfinite(snow_fight_cost(g.walkers[one].cell,g.walkers[two].cell)));
                CHECK(g.snowballs.throwers[one].target == two && g.snowballs.throwers[two].target == one);
                hit |= g.snowballs.throwers[one].struck || g.snowballs.throwers[two].struck;
                duck |= snow_duck(&g,one) > 0 || snow_duck(&g,two) > 0;
            }
            CHECK(hit && duck && g.snowballs.throwers[one].throws && g.snowballs.throwers[two].throws);
            CHECK(season_date(d,20270107) == SEASON_ENDED);
            advance(1);
            CHECK(!snow_busy(&g,one) && !snow_busy(&g,two) && !g.winter.snow);
            CHECK(!g.snowballs.throwers[one].ball.ticks && !g.snowballs.throwers[two].ball.ticks);
            CHECK(snow_claim(d,one,NULL) && snow_claim(d,two,NULL) && day_valid(d));
        }
}

static void moved(void)
{
    battle(false);
    play(200);
    active(4);
    int who = SPONGEBOB;
    const SnowHand *h = snow_hand(d,who);
    int index = snow_target(d,&g.town,who);
    for (int i = 0; i < 100 && !snow_thrown(&g.snowballs.throwers[who]); ++i) advance(1);
    CHECK(snow_thrown(&g.snowballs.throwers[who]));
    int work = h->ticks;
    CHECK(day_move_facing(d,&g.town,index,(Cell){6,7},3));
    CHECK(story_layout_changed(&g,ROCK_HOME));
    advance(1);
    CHECK(!snow_busy(&g,who) && g.snowballs.throwers[who].ball.miss);
    CHECK(h->ticks == work && h->travel == SNOW_TRAVEL-1);
    bool walking = false, puff = false;
    for (int i = 1; i < SNOW_TRAVEL; ++i) {
        advance(1);
        walking |= g.walkers[who].elapsed != 0;
        puff |= g.walkers[who].snow.transfer != 0;
        CHECK(!snow_busy(&g,who));
    }
    CHECK(walking && puff && work == h->ticks);
    play(120);
    active(4);
    CHECK(g.snowballs.houses[snow_house(ROCK_HOME)].depth > 0);
    // Cover a standing thrower's mark. A brand new route must not use it.
    Cell old = g.walkers[who].cell;
    if (g.town.paths[old.y][old.x]) CHECK(day_road(d,&g.town,old,false));
    decoration(HOLIDAY_TREE,old.x,old.y);
    CHECK(story_layout_changed(&g,HOLIDAY_TREE));
    play(180);
    active(4);
    CHECK(g.walkers[who].cell.x != old.x || g.walkers[who].cell.y != old.y);
    CHECK(day_valid(d));
}

static void interrupted_transfer(void)
{
    load(stages[2]);
    int index = day_lot_index(d,PATRICK_LOT);
    Cell old = d->lots[PATRICK_LOT];
    Walker *w = &g.walkers[SPONGEBOB];
    start(0);
    for (int pass = 0; pass < 2; ++pass) {
        CHECK(day_move(d,&g.town,index,(Cell){6,7}) && story_layout_changed(&g,ROCK_HOME));
        for (int t = 0; t < SNOW_TRAVEL && !w->snow.transfer; ++t) advance(1);
        CHECK(w->snow.transfer && w->teleport && !snow_busy(&g,SPONGEBOB));
        if (pass) break;
        CHECK(day_move(d,&g.town,index,old) && story_layout_changed(&g,ROCK_HOME));
        CHECK(!w->teleport && !w->snow.transfer && !w->doorway);
        play(180);
        active(1);
        CHECK(w->snow.site.x == old.x && w->snow.site.y == old.y);
    }
    CHECK(season_date(d,20270107) == SEASON_ENDED);
    advance(1);
    CHECK(!w->snow.leg && !w->teleport && !w->at_work && !w->doorway && w->phase == STROLL);
    CHECK(snow_claim(d,SPONGEBOB,NULL) && meal_target(&g,SPONGEBOB));
    bool strolling = false;
    for (int i = 0; i < 180; ++i) {
        advance(1);
        strolling |= w->elapsed > 0;
    }
    CHECK(strolling && !d->work[SPONGEBOB].phase && !d->work[SPONGEBOB].ticks && day_valid(d));
}

static int wall(int x)
{
    // Close the street with a continuous line of real placed objects.
    int opening = -1;
    for (int y = 0; y < TOWN_SIZE; ++y) {
        Cell c = {x,y};
        if (town_at(&g.town,footprints,c) >= 0) continue;
        if (g.town.paths[y][c.x]) CHECK(day_road(d,&g.town,c,false));
        for (int part = 0; part < 2; ++part) day_clear(d,c,part);
        if (y == 12) opening = prize_count(d,-1);
        decoration(HOLIDAY_TREE,c.x,c.y);
    }
    CHECK(story_layout_changed(&g,HOLIDAY_TREE));
    return opening;
}

static void blocked(void)
{
    load(stages[2]);
    int index = day_lot_index(d,PATRICK_LOT);
    CHECK(day_move(d,&g.town,index,(Cell){6,7}));
    int opening = wall(16);
    CHECK(opening >= 0);
    CHECK(g.walkers[SPONGEBOB].cell.x > 16);
    start(0);
    play(180);
    CHECK(!snow_busy(&g,SPONGEBOB) && !g.walkers[SPONGEBOB].snow.reserved);
    CHECK(snow_hand(d,SPONGEBOB)->ticks == 120*SIM_HZ-90);
    CHECK(prize_store(d,&g.town,opening) && story_layout_changed(&g,HOLIDAY_TREE));
    Cell from = g.walkers[SPONGEBOB].cell;
    play(120);
    active(1);
    CityRoute route = city_route_cell(g.city,from,g.walkers[SPONGEBOB].cell);
    CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count);
    city_route_free(&route);
    CHECK(day_valid(d));
}

static void shared(void)
{
    load(stages[10]);
    // Three hands on the same house (kind zero), with unrelated traffic.
    start(0);
    start(2);
    start(4);
    start(6);
    play(200);
    active(4);
    const SnowyHouse *pine = &g.snowballs.houses[snow_house(PINEAPPLE)];
    unsigned hits = 0;
    bool passed = false;
    for (int i = 0; i < 300; ++i) {
        advance(1);
        const Walker *other = &g.walkers[DAVE];
        passed |= other->elapsed != 0;
        for (int j = 0; j < 4; ++j) {
            const Walker *w = &g.walkers[cast[j]];
            CHECK(w->cell.x != other->cell.x || w->cell.y != other->cell.y);
            if (j) {
                CHECK(snow_task(d,cast[j])->target == PINEAPPLE);
                if (snow_landed(&g.snowballs.throwers[cast[j]])) ++hits;
            }
        }
    }
    CHECK(passed && hits >= 9 && pine->depth == 1 && pine->splats[8].ticks);
    CHECK(season_date(d,20270107) == SEASON_ENDED);
    advance(1);
    CHECK(!pine->depth && !pine->splats[0].ticks);
    for (int i = 0; i < 4; ++i) {
        int who = cast[i];
        CHECK(!snow_busy(&g,who) && !g.snowballs.throwers[who].ball.ticks);
        CHECK(meal_target(&g,who) && snow_claim(d,who,NULL));
    }
    CHECK(day_valid(d));
}

static void interrupted_pair(void)
{
    load(stages[10]);
    g.meals[PATRICK].left = 12;
    g.receiving[SPONGEBOB].left = 8;
    CHECK(snow_fight_start(d,SPONGEBOB,PATRICK));
    CHECK(!meal_target(&g,PATRICK));
    walk_step(&g,12);
    CHECK(!g.meals[PATRICK].left && !g.receiving[SPONGEBOB].left);
    CHECK(!snow_busy(&g,SPONGEBOB) && !snow_busy(&g,PATRICK));
    CHECK(d->snow.fight_ticks == SNOW_FIGHT_TICKS);
    for (int i = 0; i < 300 && !snow_thrown(&g.snowballs.throwers[SPONGEBOB]); ++i) advance(1);
    CHECK(snow_thrown(&g.snowballs.throwers[SPONGEBOB]));
    Cell old = g.walkers[PATRICK].cell;
    if (g.town.paths[old.y][old.x]) CHECK(day_road(d,&g.town,old,false));
    for (int part = 0; part < 2; ++part) day_clear(d,old,part);
    decoration(HOLIDAY_TREE,old.x,old.y);
    CHECK(story_layout_changed(&g,HOLIDAY_TREE));
    advance(1);
    CHECK(!snow_busy(&g,SPONGEBOB) && !snow_busy(&g,PATRICK));
    CHECK(!g.snowballs.throwers[SPONGEBOB].ball.ticks);
    play(180);
    CHECK(snow_busy(&g,SPONGEBOB) && snow_busy(&g,PATRICK));
    CHECK(g.walkers[PATRICK].cell.x != old.x || g.walkers[PATRICK].cell.y != old.y);
    season_run(d,d->snow.fight_ticks-1);
    advance(3);
    CHECK(!snow_busy(&g,PATRICK) && !snow_busy(&g,SPONGEBOB));
    CHECK(snow_claim(d,PATRICK,NULL) && !snow_claim(d,PATRICK,NULL));
    CHECK(snow_claim(d,SPONGEBOB,NULL) && day_valid(d));
}

static void indoor(void)
{
    load(stages[16]);
    start(0);
    start(1);
    play(SNOW_TRAVEL);
    int index = snow_fort_index(d,&g.town);
    CHECK(index > 0);
    Vector2 door = building_door(g.town.objects[index],0);
    for (int i = 2; i < 4; ++i) {
        Walker *w = &g.walkers[cast[i]];
        CHECK(w->snow.inside && w->at_work && !resident_available(&g,cast[i]));
        CHECK(w->position.x == door.x && w->position.y == door.y);
    }
    reload();
    CHECK(g.walkers[SQUIDWARD].snow.inside);
    g.following = SQUIDWARD+1;
    story_follow_camera(&g);
    Object fort = g.town.objects[index];
    Vector2 center = project(fort.x+.5f,fort.y+.5f);
    CHECK(!g.following && g.camera.center.x == center.x && g.camera.center.y == center.y-52);
    CHECK(day_move(d,&g.town,index,(Cell){6,7}) && story_layout_changed(&g,FORT_SQUIDWARD));
    play(20);
    CHECK(!g.walkers[SQUIDWARD].snow.inside && resident_available(&g,SQUIDWARD));
    play(80);
    door = building_door(g.town.objects[index],0);
    CHECK(g.walkers[SQUIDWARD].position.x == door.x && g.walkers[SQUIDWARD].position.y == door.y);
    CHECK(snow_fort_store(d,&g.town) && story_layout_changed(&g,FORT_SQUIDWARD));
    play(1);
    CHECK(!snow_hand(d,SQUIDWARD) && g.walkers[SQUIDWARD].phase == EXIT_HOUSE);
    play(100);
    CHECK(resident_available(&g,PLANKTON) && day_idle(d,PLANKTON) && !g.walkers[SQUIDWARD].snow.leg);
    CHECK(day_valid(d));
    // An absence can finish a visit or leave just the return in the save.
    load(stages[17]);
    start(0);
    play(SNOW_TRAVEL+45);
    d->saved_at = 1000;
    day_elapsed(d,1000+60*SIM_HZ-45);
    CHECK(snow_job(d,SPONGEBOB).phase == WORK_GOING && !snow_hand(d,SPONGEBOB)->ticks);
    reload();
    CHECK(g.walkers[SPONGEBOB].phase == EXIT_HOUSE);
    play(18);
    CHECK(resident_available(&g,SPONGEBOB) && !g.walkers[SPONGEBOB].at_work);
    CHECK(snow_fort_store(d,&g.town) && story_layout_changed(&g,FORT_SQUIDWARD));
    play(SNOW_TRAVEL-19);
    CHECK(snow_hand(d,SPONGEBOB)->travel == 1);
    reload();
    Cell home = d->lots[PINEAPPLE_LOT], at = g.walkers[SPONGEBOB].cell;
    CHECK(abs(home.x-at.x)+abs(home.y-at.y) <= 6);
    advance(2);
    CHECK(snow_claim(d,SPONGEBOB,NULL) && day_valid(d));
    // Visits to the two recipe shops also work in a classic Story town.
    for (int step = 11; step <= 12; ++step) {
        load(stages[step]);
        city_free(g.city);
        g.city = NULL;
        story_neighbors(&g);
        start(0);
        int who = step == 11 ? SPONGEBOB : PATRICK;
        play(SNOW_TRAVEL+1);
        int to = snow_target(d,&g.town,who);
        CHECK(to >= 0 && g.town.objects[to].kind == (step == 11 ? KRUSTY_KRAB : BAKERY));
        Vector2 p = building_door(g.town.objects[to],g.town.flipped[to]);
        CHECK(g.walkers[who].snow.inside && g.walkers[who].position.x == p.x &&
              g.walkers[who].position.y == p.y && !resident_available(&g,who));
        CHECK(season_date(d,20270107) == SEASON_ENDED);
        advance(1);
        CHECK(resident_available(&g,who) && snow_claim(d,who,NULL) && day_valid(d));
    }
}

static void unseen(void)
{
    static Walker walked[4];
    static Snowballs shots;
    for (int pass = 0; pass <= ZOOM_MAX-ZOOM_MIN+1; ++pass) {
        battle(false);
        g.fast = pass%2;
        if (pass) g.camera = (TownCamera){{-40000,50000},ZOOM_MIN+pass-1};
        for (int i = 0; i < 80; ++i) {
            if (pass) advance(4);
            else play(4);
        }
        for (int i = 0; i < 4; ++i) {
            int who = cast[i];
            Walker w = g.walkers[who];
            CHECK(snow_hand(d,who)->ticks == 120*SIM_HZ-320+SNOW_TRAVEL);
            if (!pass) walked[i] = w;
            else CHECK(w.position.x == walked[i].position.x && w.position.y == walked[i].position.y &&
                       w.left == walked[i].left && w.phase == walked[i].phase);
        }
        if (!pass) shots = g.snowballs;
        else CHECK(!memcmp(&shots,&g.snowballs,sizeof shots));
    }
}

static void move_out(int index)
{
    CityQuote quote;
    CHECK(city_quote(g.city,(Cell){4,1},&quote) && city_purchase(g.city,quote));
    Cell at = {38,12};
    for (int i = 0; i < 4; ++i) {
        Cell c = {at.x+i%2,at.y+i/2};
        if (city_obstacle(g.city,c)) {
            CHECK(city_clear(g.city,c,0));
            d->outer_cleared = true;
        }
    }
    int kind = g.town.objects[index].kind;
    CHECK(city_check_story(g.city,&g.town,(Object){kind,at.x,at.y},index,0) == PLACE_OK);
    CHECK(day_move(d,&g.town,index,at) && story_layout_changed(&g,kind));
}

static void outer(void)
{
    // The highest-scoring position is across the wall, but a less direct
    // angle on our side is also legal. Both lie outside the local search.
    load(stages[2]);
    CHECK(day_move(d,&g.town,day_lot_index(d,PATRICK_LOT),(Cell){6,7}));
    wall(11);
    move_out(day_lot_index(d,PINEAPPLE_LOT));
    story_neighbors(&g);
    Cell from = g.walkers[SPONGEBOB].cell;
    CHECK(from.x >= TOWN_SIZE);
    CityRoute route = city_route_cell(g.city,from,(Cell){12,7});
    CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count);
    city_route_free(&route);
    start(0);
    play(180);
    active(1);
    CHECK(g.walkers[SPONGEBOB].cell.x > 11);

    load(stages[18]);
    move_out(snow_fort_index(d,&g.town));
    start(0);
    g.fast = true;
    play(240);
    active(1);
    CHECK(g.walkers[SPONGEBOB].cell.x >= TOWN_SIZE);
    CHECK(d->snow.rent == FORT_RENT_TICKS-240*20);
    CHECK(snow_fort_store(d,&g.town) && story_layout_changed(&g,FORT_SQUIDWARD));
    advance(1);
    CHECK(!snow_busy(&g,SPONGEBOB) && !g.snowballs.houses[snow_house(FORT_SQUIDWARD)].depth);
    play(120);
    CHECK(g.walkers[SPONGEBOB].cell.x < TOWN_SIZE && !d->work[SPONGEBOB].phase);
    CHECK(day_valid(d));
}

static void shot(const char *dir, const char *name)
{
    char file[1024];
    snprintf(file,sizeof file,"%s/%s.png",dir,name);
    pose_actors(&g,&art);
    BeginDrawing();
    ClearBackground(BLACK);
    draw_landscape(&g,&art);
    draw_boardwalk(&g,boardwalk_state(&g),&art);
    draw_scenery(&g,&art);
    draw_town(&g,&art);
    rlDrawRenderBatchActive();
    Image img = LoadImageFromScreen();
    EndDrawing();
    CHECK(img.width == VIEW_W && img.height == VIEW_H && ExportImage(img,file));
    UnloadImage(img);
}

static void review(const char *dir, bool film)
{
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Snow Wars in the street");
    CHECK(IsWindowReady());
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    load(stages[10]);
    g.camera.zoom = ZOOM_HOME+1;
    g.camera.center.x -= 16;
    play(210);
    start(1);
    start(2);
    start(5);
    start(6);
    CHECK(day_valid(d));
    play(540);
    for (int i = 0; i < 600; ++i) {
        g.sky_ticks = i < 300 ? DAY+i : NIGHT+i+2*(i-300);
        advance(1);
        active(4);
        if (film) shot(dir,TextFormat("%04d",i));
        if (i == 245 || i == 258 || i == 310) {
            for (int j = 0; j < 4; ++j) {
                const Thrower *t = &g.snowballs.throwers[cast[j]];
                CHECK(t->frame && (i != 258 || (t->ball.ticks && t->ball.ticks <= t->ball.flight)));
            }
            if (!film) shot(dir,i == 245 ? "windup" : i == 258 ? "day" : "night");
        }
    }
    CHECK(day_valid(d));
    art_unload(&art);
    CloseWindow();
}

int snow_play(const FirstDay *stages, const char *folder, bool film);

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    neighborhood();
    if ((argc == 2 && !strcmp(argv[1],"--play")) ||
        (argc == 3 && (!strcmp(argv[1],"--story-pictures") || !strcmp(argv[1],"--story-clip"))))
        return snow_play(stages,argc == 3 ? argv[2] : NULL,!strcmp(argv[1],"--story-clip"));
    if (argc == 3 && (!strcmp(argv[1],"--pictures") || !strcmp(argv[1],"--clip")))
        review(argv[2],!strcmp(argv[1],"--clip"));
    else {
        CHECK(argc == 1);
        wars();
        pairs();
        moved();
        interrupted_transfer();
        blocked();
        shared();
        interrupted_pair();
        indoor();
        unseen();
        outer();
    }
    city_free(g.city);
    return 0;
}
