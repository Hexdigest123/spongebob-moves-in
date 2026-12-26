#include "editor.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;

static Vector2 feet(int who)
{
    Rectangle b = resident_box(&game,who);
    return (Vector2){b.x + b.width/2,b.y + b.height};
}

static float distance(Vector2 a, Vector2 b)
{
    return hypotf(a.x-b.x,a.y-b.y);
}

static void check_interactions(void)
{
    Walker before[RESIDENT_COUNT];
    walk_step(&game,SIM_HZ/2);
    memcpy(before,game.walkers,sizeof before);
    walk_step(&game,0);
    game.tool = PLACE;
    walk_step(&game,SIM_HZ);
    game.tool = BROWSE;
    game.panel = PAUSE_PANEL;
    walk_step(&game,SIM_HZ);
    CHECK(!memcmp(before,game.walkers,sizeof before));
    game.panel = NO_PANEL;
    game.drag_food = 0;
    walk_step(&game,1);
    CHECK(distance(before[KRABS].position,game.walkers[KRABS].position) > 0);
    memcpy(before,game.walkers,sizeof before);
    game.drag_food = -1;
    game.pressed = true;
    game.panning = true;
    walk_step(&game,1);
    CHECK(distance(before[KRABS].position,game.walkers[KRABS].position) > 0);
    memcpy(before,game.walkers,sizeof before);
    game.pressed = game.panning = false;
    game.meals[SPONGEBOB].left = MEAL_TICKS;
    game.focus_left = 1;
    game.focus_who = DAVE;
    walk_step(&game,SIM_HZ);
    CHECK(!memcmp(&before[DAVE],&game.walkers[DAVE],sizeof(Walker)));
    CHECK(!memcmp(&before[SPONGEBOB],&game.walkers[SPONGEBOB],sizeof(Walker)));
    CHECK(distance(before[KRABS].position,game.walkers[KRABS].position) > .5f);
    CHECK(game.meals[SPONGEBOB].left == MEAL_TICKS-SIM_HZ);
    game.meals[SPONGEBOB].left = 0;
    game.focus_left = 0;
}

static int blocks(Cell a, Cell b)
{
    return abs(a.x-b.x)+abs(a.y-b.y);
}

static void check_routes(bool expanded)
{
    int moving[RESIDENT_COUNT] = {0}, roads = 0;
    bool far[RESIDENT_COUNT] = {0};
    unsigned random = game.day.random;
    const int ticks = SIM_HZ*120;
    for (int tick = 0; tick < ticks; ++tick) {
        Vector2 previous[RESIDENT_COUNT];
        for (int i = 0; i < RESIDENT_COUNT; ++i)
            if (day_present(&game.day,i)) previous[i] = feet(i);
        walk_step(&game,1);
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            if (!day_present(&game.day,i)) {
                CHECK(!game.walkers[i].random && !game.walkers[i].remaining);
                continue;
            }
            Vector2 p = feet(i);
            float delta = distance(previous[i],p);
            CHECK(delta < 3);
            moving[i] += delta > 0;
            Cell c = screen_cell(game.camera,p);
            CHECK(day_owned(&game.day,c));
            CHECK(town_at(&game.town,footprints,c) == -1);
            Cell home = game.neighbors[i];
            if (!expanded) CHECK(blocks(home,c) <= WALK_RANGE);
            if (blocks(home,c) >= 12) far[i] = true;
            roads += game.town.paths[c.y][c.x];
            for (int j = 0; j < i; ++j) {
                if (!day_present(&game.day,j)) continue;
                Vector2 q = feet(j);
                CHECK(fabsf(q.x-p.x) >= 60 || fabsf(q.y-p.y) >= 90);
            }
        }
    }
    CHECK(game.day.random == random);
    CHECK(roads > ticks/2);
    if (expanded) {
        int explorers = 0;
        for (int i = 0; i < RESIDENT_COUNT; ++i) explorers += far[i];
        CHECK(explorers >= 2);
    }
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (day_present(&game.day,i)) CHECK(moving[i] > ticks/3 && moving[i] < ticks);
}

static int check_coin_dash(bool fast)
{
    game = (Game){.mode=STORY,.drag_food=-1,.fast=fast,.walk_seed=1329};
    day_init(&game.day);
    game.day.lots[PINEAPPLE_LOT] = (Cell){11,22};
    CHECK(day_town(&game.day,&game.town));
    game.neighbors[KRABS] = (Cell){19,22};
    game.neighbors[SPONGEBOB] = (Cell){10,24};
    game.camera = (TownCamera){project(19,22),ZOOM_HOME};
    walk_reset(&game);
    Walker *w = &game.walkers[KRABS];
    FirstDay before;
    memcpy(&before,&game.day,sizeof before);
    CHECK(coin_start(&game,1));
    Cell target = game.coin.target;
    int hops = blocks(w->cell,target), ticks = game.coin.left;
    CHECK(hops >= 3 && hops <= 5 && ticks < 3*SIM_HZ);
    game.panel = PAUSE_PANEL;
    walk_step(&game,SIM_HZ);
    CHECK(game.coin.left == ticks);
    game.panel = NO_PANEL;
    int arrived = 0;
    for (int i = 0; i < ticks; ++i) {
        Vector2 p = w->position;
        animate_steps(&game,1);
        CHECK(game.coin.left == ticks-i-1 && !w->teleport);
        CHECK(distance(w->position,p) < .12f);
        CHECK(day_owned(&game.day,w->cell) && town_at(&game.town,footprints,w->cell) < 0);
        if (!blocks(w->cell,target)) ++arrived;
    }
    CHECK(arrived > SIM_HZ/2 && !w->remaining && !blocks(w->cell,target));
    CHECK(!game.dirty && !memcmp(&before,&game.day,sizeof before));

    // A real assignment takes over mid-run. Finish only the reserved hop.
    walk_reset(&game);
    CHECK(coin_start(&game,1));
    while (game.coin.left && !w->elapsed) walk_step(&game,1);
    CHECK(w->elapsed && day_work_start(&game.day,KRABS));
    Vector2 p = w->position;
    walk_step(&game,1);
    CHECK(!game.coin.left && !coin_start(&game,1) && distance(w->position,p) < .12f);
    for (int i = 0; i < 20*SIM_HZ && !w->at_work; ++i) walk_step(&game,1);
    CHECK(w->at_work && game.day.work[KRABS].phase == WORK_INSIDE);

    game.day = before;
    walk_reset(&game);
    CHECK(coin_start(&game,1));
    CHECK(town_place(&game.town,footprints,(Object){GARDEN,target.x,target.y},-1));
    walk_layout_changed(&game,GARDEN);
    CHECK(!game.coin.left && !w->remaining);
    game.town = (Town){0};
    CHECK(coin_start(&game,1));
    target = game.coin.target;
    game.day.clearing[0] = (ClearingJob){target,0,CLAM,100};
    for (int i = 0; i < ticks && game.coin.left; ++i) walk_step(&game,1);
    CHECK(!game.coin.left && !w->remaining && blocks(w->cell,target) == 1);
    game.day = before;
    walk_reset(&game);
    Cell walls[] = {{17,22},{21,22},{19,20},{19,24}};
    for (int i = 0; i < 4; ++i)
        CHECK(town_place(&game.town,footprints,(Object){GARDEN,walls[i].x,walls[i].y},-1));
    CHECK(!coin_start(&game,1) && !game.coin.left && !w->remaining);
    return ticks;
}

static void check_plant_panel(FirstDay day)
{
    game = (Game){.mode=STORY,.day=day,.drag_food=-1};
    game.day.lots[NET_LOT] = (Cell){10,9};
    game.day.fishing_seed = 47;
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    CHECK(day_fish_start(&game.day,SPONGEBOB,false));
    Vector2 start = game.walkers[KRABS].position;
    game.panel = PLANT_PANEL;
    walk_step(&game,SIM_HZ);
    CHECK(distance(start,game.walkers[KRABS].position) > 0);
    CHECK(game.walkers[SPONGEBOB].trail.ticks == SIM_HZ);
}

static int check_beach_outing(FirstDay day, bool fast)
{
    game = (Game){.mode=STORY,.day=day,.drag_food=-1,.fast=fast,.walk_seed=1329};
    game.day.lots[NET_LOT] = (Cell){10,9};
    game.day.lots[LAGOON_LOT] = (Cell){16,6};
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    CHECK(day_moment_ready(&game.day,SPONGEBOB,0));
    CHECK(day_work_start(&game.day,DAVE));
    game.encounters = (Encounters){.kind=STREET_NAP,.left=8};
    game.clarinet_left = 300*SIM_HZ;
    game.focus_who = KRABS;
    game.focus_left = 1;
    walk_step(&game,120*SIM_HZ);
    CHECK(!game.day.lagoon.phase && encounter_napping(&game,PATRICK));
    game.focus_left = 0;
    game.drag_food = 0;
    walk_step(&game,30*SIM_HZ);
    CHECK(!game.day.lagoon.phase);
    game.drag_food = -1;
    unsigned random = game.day.random;
    int fish = game.day.fishing_seed, moments = game.day.moments;
    game.dirty = false;
    int ticks = 0;
    Walker *w = &game.walkers[KRABS];
    while (!game.day.lagoon.phase && ticks < 120*SIM_HZ) {
        Vector2 before = w->position;
        walk_step(&game,1);
        CHECK(!w->teleport && distance(w->position,before) < .05f);
        ++ticks;
    }
    CHECK(game.dirty && lagoon_busy(&game.day,KRABS) && game.panel == NO_PANEL);
    CHECK(game.day.moments == moments && day_working(&game.day,DAVE));
    CHECK(game.day.random == random && game.day.fishing_seed == fish);
    CHECK(!game.walkers[KRABS].elapsed && !game.walkers[KRABS].remaining);
    CHECK(blocks(w->cell,game.day.lots[LAGOON_LOT]) == 1);
    Vector2 departure = w->position;
    int trip = LAGOON_TICKS+2*LAGOON_TRAVEL;
    walk_step(&game,trip);
    CHECK(distance(departure,w->position) == 0);
    CHECK(day_advance(&game.day,trip,fast) && !game.day.lagoon.phase);
    walk_step(&game,120*SIM_HZ);
    CHECK(!game.day.lagoon.phase && resident_available(&game,KRABS));
    return ticks;
}

static void check_sign_walk(void)
{
    game = (Game){.mode=STORY,.drag_food=-1,.focus_left=1,.focus_who=SPONGEBOB};
    day_init(&game.day);
    game.day.lots[PINEAPPLE_LOT] = (Cell){11,22};
    game.day.lots[LAGOON_LOT] = (Cell){20,15};
    CHECK(town_place(&game.town,footprints,(Object){GOO_SIGN,20,15},-1));
    game.neighbors[KRABS] = (Cell){12,15};
    game.neighbors[SPONGEBOB] = (Cell){10,24};
    Walker *w = &game.walkers[KRABS];
    for (int attempt = 0; attempt < 3; ++attempt) {
        walk_reset(&game);
        game.lagoon_delay = 0;
        game.lagoon_seed = 1; // First route choice proposes a beach walk.
        walk_step(&game,4);
        CHECK(game.lagoon_walker == KRABS+1 && w->elapsed == 4 && !game.day.lagoon.phase);
        if (!attempt) {
            CHECK(day_work_start(&game.day,KRABS));
            walk_step(&game,1);
            CHECK(!game.lagoon_walker && w->elapsed == 5 && !game.day.lagoon.phase);
            game.day.work[KRABS] = (IndoorJob){0};
        } else if (attempt == 1) {
            // Seal all approaches while the first step is underway.
            Cell walls[] = {{19,15},{21,15},{20,14},{20,16}};
            for (int i = 0; i < 4; ++i)
                CHECK(town_place(&game.town,footprints,(Object){GARDEN,walls[i].x,walls[i].y},-1));
            walk_layout_changed(&game,GARDEN);
            walk_step(&game,10*SIM_HZ);
            CHECK(!game.lagoon_walker && !game.day.lagoon.phase && !game.lagoon_delay);
            game.town.count = 1;
        }
    }
    game.day.lots[LAGOON_LOT] = (Cell){13,23};
    CHECK(town_place(&game.town,footprints,(Object){GOO_SIGN,13,23},0));
    Vector2 before = w->position;
    walk_layout_changed(&game,GOO_SIGN);
    for (int i = 0; i < 20*SIM_HZ && !game.day.lagoon.phase; ++i) {
        walk_step(&game,1);
        CHECK(!w->teleport && distance(before,w->position) < .05f);
        before = w->position;
    }
    CHECK(lagoon_busy(&game.day,KRABS) && blocks(w->cell,game.day.lots[LAGOON_LOT]) == 1);
    CHECK(day_step(&game.day,LAGOON_TRAVEL) && day_lagoon_return(&game.day));
    walk_reset(&game);
    CHECK(w->offsite && blocks(w->cell,game.day.lots[LAGOON_LOT]) == 1);
    Cell sign = {21,19};
    game.day.lots[LAGOON_LOT] = sign;
    CHECK(town_place(&game.town,footprints,(Object){GOO_SIGN,sign.x,sign.y},0));
    walk_layout_changed(&game,GOO_SIGN);
    CHECK(blocks(w->cell,sign) == 1);
    Walker *other = &game.walkers[SPONGEBOB];
    other->cell = w->cell;
    other->position = w->position;
    day_step(&game.day,LAGOON_TRAVEL-SIGN_STEP);
    CHECK(game.day.lagoon.ticks == SIGN_STEP);
    walk_step(&game,1);
    Cell landing = w->cell;
    CHECK(blocks(landing,sign) == 1 && blocks(other->cell,landing) == 2);
    CHECK(w->position.x == landing.x && w->position.y == landing.y);
    for (int i = 0; i < SIGN_STEP; ++i) {
        day_step(&game.day,1);
        walk_step(&game,1);
        CHECK(!blocks(w->cell,landing) && !w->elapsed && !w->teleport);
    }
    CHECK(!w->offsite && resident_available(&game,KRABS));
}

static void check_sand_outing(void)
{
    game = (Game){.mode=STORY,.drag_food=-1,.focus_who=KRABS,.focus_left=1};
    day_init(&game.day);
    game.day.sectors |= (1<<7) | (1<<11);
    game.day.lots[PINEAPPLE_LOT] = (Cell){10,10};
    CHECK(town_place(&game.town,footprints,(Object){PINEAPPLE,10,10},-1));
    // A row of obstacles with a clearing site in the middle. Only the
    // southern end is open; the east parcels have no streets at all.
    for (int y = 9; y <= 22; ++y) {
        if (y == 17) game.day.clearing[0] = (ClearingJob){{18,y},0,CLAM,100};
        else CHECK(town_place(&game.town,footprints,(Object){GARDEN,18,y},-1));
    }
    game.neighbors[KRABS] = (Cell){9,26};
    game.neighbors[SPONGEBOB] = (Cell){12,12};
    walk_reset(&game);
    Walker *w = &game.walkers[SPONGEBOB];
    bool local = false, long_walk = false, crossed = false;
    for (int t = 0; t < 180*SIM_HZ; ++t) {
        Vector2 p = w->position;
        bool starting = !w->remaining;
        walk_step(&game,1);
        CHECK(distance(w->position,p) < .1f && !w->teleport);
        CHECK(day_owned(&game.day,w->cell) && town_at(&game.town,footprints,w->cell) < 0);
        if (w->cell.x == 18) {
            CHECK(w->cell.y > 22);
            crossed = true;
        }
        if (starting && w->elapsed == 1) {
            if (w->remaining >= 12 && blocks(w->cell,w->route[0]) >= 12) long_walk = true;
            if (w->remaining <= WALK_RANGE) local = true;
        }
        if (local && long_walk && w->cell.x >= 27 && w->elapsed > 4 && w->remaining > 1) break;
    }
    CHECK(local && long_walk && crossed && w->cell.x >= 27 && w->elapsed > 4);
    // Edit the next tile mid-stride. Back out smoothly, then let a rent
    // visit interrupt the walk and bring him all the way home over sand.
    Vector2 p = w->position;
    Cell next = w->route[w->remaining-1], start = w->cell;
    CHECK(town_place(&game.town,footprints,(Object){GARDEN,next.x,next.y},-1));
    walk_layout_changed(&game,GARDEN);
    CHECK(distance(w->position,p) == 0);
    game.day.rent = 1;
    CHECK(day_step(&game.day,1) && game.day.visits[SPONGEBOB] == -1);
    for (int t = 0; w->elapsed && t < SIM_HZ; ++t) {
        p = w->position;
        walk_step(&game,1);
        CHECK(distance(w->position,p) < .1f);
    }
    CHECK(!w->elapsed && !blocks(start,w->cell));
    walk_step(&game,1);
    CHECK(w->phase == RETURN_HOME && w->remaining > WALK_RANGE);
    for (int t = 0; t < 60*SIM_HZ && game.day.visits[SPONGEBOB] < 0; ++t) {
        CHECK(!w->teleport && day_owned(&game.day,w->cell));
        CHECK(town_at(&game.town,footprints,w->cell) < 0);
        walk_step(&game,1);
    }
    CHECK(game.day.visits[SPONGEBOB] == VISIT_TICKS);
    walk_step(&game,VISIT_TICKS+DOOR_TICKS);
    CHECK(w->phase == STROLL && blocks(w->cell,game.neighbors[SPONGEBOB]) < 5);
}

static void check_bot_spots(void)
{
    Cell home = game.day.lots[WORKSHOP_LOT];
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
        Walker *w = &game.walkers[i];
        CHECK(resident_available(&game,i) && w->random);
        CHECK(day_owned(&game.day,w->cell) && town_at(&game.town,footprints,w->cell) < 0);
        CHECK(distance(w->position,(Vector2){home.x+.5f,home.y+.5f}) < 6);
        for (int j = 0; j < i; ++j) {
            if (!resident_available(&game,j)) continue;
            Vector2 p = game.walkers[j].position;
            Vector2 gap = project(p.x-w->position.x,p.y-w->position.y);
            CHECK(fabsf(gap.x) >= 64 || fabsf(gap.y) >= 96);
        }
    }
}

static void check_bot_walks(int facing)
{
    game = (Game){.mode=STORY, .drag_food=-1, .fast=true};
    day_init(&game.day);
    game.day.lots[PINEAPPLE_LOT] = (Cell){11,22};
    game.day.lots[WORKSHOP_LOT] = (Cell){16,17};
    game.day.construction[WORKSHOP_LOT] = 1;
    CHECK(day_town(&game.day,&game.town));
    int index = day_lot_index(&game.day,WORKSHOP_LOT);
    CHECK(day_move_facing(&game.day,&game.town,index,(Cell){16,17},facing));
    story_neighbors(&game);
    CHECK(day_build_step(&game.day,1) == (UINT64_C(1) << WORKSHOP_LOT));
    story_layout_changed(&game,WORKSHOP);
    check_bot_spots();
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) CHECK(day_work_start(&game.day,i));

    bool moved[RESIDENT_COUNT] = {0}, posed[RESIDENT_COUNT] = {0}, resumed[RESIDENT_COUNT] = {0};
    for (int t = 0; t < 16*SIM_HZ; ++t) {
        ++game.clock.ticks;
        day_advance(&game.day,1,game.fast);
        if (t == 4*SIM_HZ) {
            CHECK(day_move_facing(&game.day,&game.town,index,(Cell){24,17},facing));
            story_layout_changed(&game,WORKSHOP);
        }
        if (t == 5*SIM_HZ) {
            // Reload while Red is still in the stationary section of the routine.
            story_neighbors(&game);
            check_bot_spots();
        }
        Vector2 before[RESIDENT_COUNT];
        for (int i = BOT_RED; i <= BOT_BLUE; ++i) before[i] = game.walkers[i].position;
        walk_step(&game,1);
        for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
            Walker *w = &game.walkers[i];
            CHECK(w->phase == STROLL && game.day.work[i].phase == WORK_OUTSIDE);
            CHECK(game.day.work[i].ticks == BOT_JOB_TICKS-20*(t+1));
            float delta = distance(before[i],w->position);
            CHECK(delta < .1f);
            if (bot_performance_frame(&game,i) >= 0) {
                CHECK(delta == 0);
                posed[i] = true;
            } else if (delta > 0) {
                if (!posed[i]) moved[i] = true;
                if (posed[i] && t > 5*SIM_HZ) resumed[i] = true;
            }
        }
    }
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) CHECK(moved[i] && resumed[i]);

    // A move after the jobs finish must leave all three able to stroll again.
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) game.day.work[i].ticks = 1;
    CHECK(day_step(&game.day,1));
    CHECK(day_move_facing(&game.day,&game.town,index,(Cell){16,17},facing));
    story_layout_changed(&game,WORKSHOP);
    Vector2 start[RESIDENT_COUNT];
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) start[i] = game.walkers[i].position;
    memset(moved,0,sizeof moved);
    for (int t = 0; t < 10*SIM_HZ; ++t) {
        ++game.clock.ticks;
        walk_step(&game,1);
        for (int i = BOT_RED; i <= BOT_BLUE; ++i)
            if (distance(start[i],game.walkers[i].position) >= 1) moved[i] = true;
    }
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) CHECK(moved[i]);
}

int main(void)
{
    game.mode = STORY;
    game.drag_food = -1;
    day_init(&game.day);
    story_camera(&game.camera);
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    Vector2 start = feet(KRABS);
    game.fast = true;
    walk_step(&game,SIM_HZ);
    float travel = distance(start,feet(KRABS));
    CHECK(travel > 30 && travel < 65);

    game.day.lots[PINEAPPLE_LOT] = (Cell){11,22};
    game.day.lots[DAVE_LOT] = (Cell){20,21};
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    check_interactions();
    check_routes(false);

    game.day.lots[BAKERY_LOT] = (Cell){20,9};
    game.day.sectors |= 1 << 1;
    game.day.lots[PINEAPPLE_LOT] = (Cell){12,3};
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    Cell home = game.neighbors[SPONGEBOB];
    CHECK(home.y < DAY_EDGE);
    CHECK(distance(feet(SPONGEBOB),cell_screen(game.camera,home.x,home.y)) < .01f);
    check_routes(true);

    CHECK(day_clear(&game.day,(Cell){10,2},0));
    game.day.kitchen.coins = SQUIDWARD_PRICE + PATRICK_PRICE;
    CHECK(day_build(&game.day,&game.town,(Object){MOAI,24,17}));
    CHECK(day_build(&game.day,&game.town,(Object){ROCK_HOME,16,17}));
    story_neighbors(&game);
    for (int i = 0; i < RESIDENT_COUNT; ++i) CHECK(resident_available(&game,i) == (i <= SQUIDWARD));
    check_routes(true);
    FirstDay day = game.day;
    check_plant_panel(day);
    int normal = check_beach_outing(day,false);
    CHECK(check_beach_outing(day,true) == normal);
    check_sign_walk();
    int dash = check_coin_dash(false);
    CHECK(check_coin_dash(true) == dash);
    check_sand_outing();
    for (int facing = 0; facing < 4; ++facing) check_bot_walks(facing);
    return 0;
}
