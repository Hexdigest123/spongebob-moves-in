#include "editor.h"
#include "core/streets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
enum { TIMEOUT = 30 * SIM_HZ };

static float distance(Vector2 a, Vector2 b)
{
    return hypotf(a.x-b.x,a.y-b.y);
}

static void reset(void)
{
    game = (Game){.mode = STORY, .drag_food = -1};
    day_init(&game.day);
}

static void check_wandering(void)
{
    reset();
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    CHECK(day_rent_left(&game.day,KRABS) == -1);
    Vector2 start = game.walkers[KRABS].position;
    bool moved = false;
    for (int i = 0; i < 10*SIM_HZ; ++i) {
        day_step(&game.day,20);
        walk_step(&game,1);
        CHECK(resident_available(&game,KRABS));
        CHECK(game.day.visits[KRABS] == 0);
        if (distance(start,game.walkers[KRABS].position) >= 1) moved = true;
    }
    CHECK(moved);
}

static void street(bool blocked)
{
    reset();
    game.day.lots[PINEAPPLE_LOT] = (Cell){24,17};
    CHECK(town_place(&game.town,footprints,(Object){PINEAPPLE,24,17},-1));
    for (int x = 10; x <= 25; ++x) game.town.paths[19][x] = true;
    game.neighbors[SPONGEBOB] = (Cell){11,19};
    game.neighbors[KRABS] = blocked ? (Cell){17,19} : (Cell){10,10};
    game.focus_who = KRABS;
    game.focus_left = 1000;
    walk_reset(&game);
    day_step(&game.day,RENT_TICKS-1);
    CHECK(!day_take_rent(&game.day,SPONGEBOB));
    CHECK(game.day.visits[SPONGEBOB] == 0);
    CHECK(day_step(&game.day,1));
    CHECK(game.day.visits[SPONGEBOB] == -1);
}

static void check_inside(int who)
{
    CHECK(VISIT_TICKS == 5*SIM_HZ);
    game.fast = true;
    for (int left = VISIT_TICKS; left > 0; --left) {
        day_step(&game.day,20);
        CHECK(game.day.visits[who] == left);
        CHECK(!resident_available(&game,who));
        walk_step(&game,1);
    }
    CHECK(game.day.visits[who] == 0);
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,who));
    CHECK(game.walkers[who].phase == STROLL);
    CHECK(town_at(&game.town,footprints,game.walkers[who].cell) == -1);
    Cell home = game.day.lots[day_home_lot(who)];
    CHECK(distance(game.walkers[who].position,(Vector2){home.x+.5f,home.y+.5f}) < 3);
    for (int i = 0; i < 5*SIM_HZ; ++i) {
        day_step(&game.day,1);
        walk_step(&game,1);
        CHECK(game.day.visits[who] == 0);
    }
}

static void check_dave(void)
{
    reset();
    game.day.lots[PINEAPPLE_LOT] = (Cell){11,22};
    game.day.lots[DAVE_LOT] = (Cell){20,21};
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    game.day.dave_rent = 1;
    CHECK(day_step(&game.day,1));
    CHECK(game.day.visits[DAVE] == -1);
    CHECK(game.day.visits[SPONGEBOB] == 0);
    for (int i = 0; i < TIMEOUT && game.day.visits[DAVE] < 0; ++i)
        walk_step(&game,1);
    CHECK(game.day.visits[DAVE] == VISIT_TICKS);
    CHECK(day_take_rent(&game.day,DAVE));
    CHECK(!day_take_rent(&game.day,DAVE));
    check_inside(DAVE);
}

static void check_dave_transfer(Cell home, Cell pineapple, int endpoint, int facing)
{
    reset();
    // The road ends by the Pineapple, or the Pineapple obscures the approach.
    game.day.lots[PINEAPPLE_LOT] = pineapple;
    game.day.lots[DAVE_LOT] = home;
    CHECK(day_town(&game.day,&game.town));
    int index = day_lot_index(&game.day,DAVE_LOT);
    if (facing) CHECK(day_move_facing(&game.day,&game.town,index,home,facing));
    for (int x = 18; x <= 25; ++x) game.town.paths[19][x] = false;
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[SPONGEBOB] = (Cell){24,24};
    game.neighbors[DAVE] = (Cell){15,19};
    walk_reset(&game);
    game.day.dave_rent = 1;
    CHECK(day_step(&game.day,1));
    Walker *w = &game.walkers[DAVE];
    const Vector2 offsets[] = {{.8f,.04f},{.04f,.8f},{.2f,-.04f},{-.04f,.2f}};
    Vector2 threshold = {home.x+offsets[facing].x,home.y+offsets[facing].y};
    int visible = 0;
    for (int i = 0; i < TIMEOUT && game.day.visits[DAVE] < 0; ++i) {
        walk_step(&game,1);
        if (game.day.visits[DAVE] > 0) break;
        if (w->phase == ENTER_HOUSE) {
            CHECK(w->teleport && w->cell.y == 19 && w->cell.x == endpoint);
            CHECK(distance(w->position,threshold) < .5f);
            if (!visible) {
                float dx = w->position.x-threshold.x, dy = w->position.y-threshold.y;
                CHECK((facing & 2) ? dx < 0 && dy < 0 : dx > 0 && dy > 0);
                CHECK((facing & 1) ? fabsf(dx) < fabsf(dy) : fabsf(dx) > fabsf(dy));
            }
            ++visible;
        } else {
            CHECK(w->phase == RETURN_HOME && w->position.y == 19);
        }
    }
    CHECK(visible == DOOR_TICKS-1 && game.day.visits[DAVE] == VISIT_TICKS);
    walk_step(&game,VISIT_TICKS);
    CHECK(w->phase == EXIT_HOUSE && distance(w->position,threshold) < .01f);
    if (facing & 2) {
        if (facing == 3 && home.x == 24) {
            // The starter garden covers the only rear step.
            CHECK(w->cell.x == 23 && w->cell.y == 17);
        } else CHECK(street_at_entrance(w->cell,game.town.objects[index],facing));
    }
}

static void neighborhood(void)
{
    reset();
    game.day.lots[PINEAPPLE_LOT] = (Cell){13,23};
    game.day.lots[DAVE_LOT] = (Cell){20,21};
    game.day.lots[BAKERY_LOT] = (Cell){20,9};
    game.day.harvests = 3;
    game.day.wishes[DAVE].served = 1;
    game.day.kitchen.coins = PATRICK_PRICE + SQUIDWARD_PRICE;
    CHECK(day_expand(&game.day,1));
    CHECK(day_clear(&game.day,(Cell){10,2},0));
    CHECK(day_town(&game.day,&game.town));
}

static void check_relocation(int who, int kind)
{
    neighborhood();
    story_neighbors(&game);
    CHECK(day_build(&game.day,&game.town,(Object){kind,24,17}));
    walk_layout_changed(&game,kind);
    Walker *w = &game.walkers[who];
    CHECK(w->random && distance(w->position,(Vector2){24.5f,17.5f}) < 3);
    // The Moai can be the fourth placed lot with the earlier Rock slot empty.
    int index = day_lot_index(&game.day,day_home_lot(who));
    CHECK(index == DAY_OPENING+3 && game.town.objects[index].kind == kind);
    game.neighbors[who] = (Cell){18,19};
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[SPONGEBOB] = (Cell){10,24};
    game.neighbors[DAVE] = (Cell){25,24};
    walk_reset(&game);
    if (who == PATRICK) game.day.patrick_rent = 1;
    else game.day.squidward_rent = 1;
    CHECK(day_step(&game.day,1));
    walk_step(&game,5);
    CHECK(w->phase == RETURN_HOME && w->position.x > 18 && w->position.x < 19);
    Vector2 before = w->position;
    CHECK(day_move(&game.day,&game.town,index,(Cell){16,17}));
    walk_layout_changed(&game,kind);
    CHECK(distance(before,w->position) == 0);
    for (int i = 0; i < TIMEOUT && game.day.visits[who] < 0; ++i) {
        walk_step(&game,1);
        if (w->phase == ENTER_HOUSE && game.day.visits[who] < 0)
            CHECK(street_at_door(w->cell,game.town.objects[index]));
    }
    CHECK(game.day.visits[who] == VISIT_TICKS);
    CHECK(distance(w->position,(Vector2){16.5f,17.5f}) < 1.5f);
    CHECK(day_move(&game.day,&game.town,index,(Cell){12,3}));
    walk_layout_changed(&game,kind);
    CHECK(!resident_available(&game,who));
    CHECK(distance(w->position,(Vector2){12.5f,3.5f}) < 3);
    CHECK(day_take_rent(&game.day,who));
    check_inside(who);
}

static void check_street(bool blocked, bool disconnected)
{
    street(blocked);
    if (disconnected) {
        // The last two street tiles touch the house but belong to another component.
        for (int x = 20; x < 24; ++x) game.town.paths[19][x] = false;
    } else if (!blocked) {
        // A longer, connected alternative must lose to the straight road.
        for (int x = 13; x <= 22; ++x) game.town.paths[20][x] = true;
        CHECK(day_take_rent(&game.day,SPONGEBOB));
    }

    Walker *w = &game.walkers[SPONGEBOB];
    bool shoulder = false, arrived = false;
    int last = 11;
    for (int i = 0; i < TIMEOUT; ++i) {
        Vector2 before = w->position;
        walk_step(&game,1);
        if (!disconnected || w->phase != ENTER_HOUSE || w->doorway != 1)
            CHECK(distance(before,w->position) < .5f);
        Vector2 other = game.walkers[KRABS].position;
        Vector2 gap = project(w->position.x-other.x,w->position.y-other.y);
        CHECK(fabsf(gap.x) >= 48 || fabsf(gap.y) >= 40);
        if (game.day.visits[SPONGEBOB] > 0) break;
        CHECK(game.day.visits[SPONGEBOB] < 0);
        Cell c = w->cell;
        CHECK(day_owned(&game.day,c));
        CHECK(town_at(&game.town,footprints,c) == -1);
        if (!blocked) {
            CHECK(c.y == 19 && (c.x == last || c.x == last+1));
            last = c.x;
        }
        if (c.x == 17 && c.y != 19) shoulder = true;
        if (c.y == 19 && c.x == (disconnected ? 19 : 24)) arrived = true;
    }
    CHECK(arrived);
    CHECK(!blocked || shoulder);
    CHECK(game.day.visits[SPONGEBOB] == VISIT_TICKS);
    CHECK(w->teleport == disconnected);
    CHECK(distance(w->position,(Vector2){24.5f,17.5f}) < 1.5f);
    check_inside(SPONGEBOB);
    if (blocked || disconnected) CHECK(day_take_rent(&game.day,SPONGEBOB));
}

static void check_timeout(bool road)
{
    street(road);
    if (!road) {
        for (int x = 10; x <= 25; ++x) game.town.paths[19][x] = false;
    }
    // Seal the parcel completely on sand; on asphalt Krabs occupies the only gap.
    for (int y = 9; y <= 26; ++y)
        if (!road || y != 19) CHECK(town_place(&game.town,footprints,(Object){GARDEN,17,y},-1));
    Walker *w = &game.walkers[SPONGEBOB];
    int waiting = 0;
    for (int i = 0; i < TIMEOUT+5*SIM_HZ && game.day.visits[SPONGEBOB] < 0; ++i) {
        Vector2 before = w->position;
        walk_step(&game,1);
        CHECK(distance(before,w->position) < .5f);
        if (distance(before,w->position) == 0) ++waiting;
        CHECK(resident_available(&game,SPONGEBOB));
        if (road) CHECK(w->position.x <= 16);
        if (waiting < TIMEOUT) CHECK(game.day.visits[SPONGEBOB] < 0);
    }
    CHECK(waiting == TIMEOUT && game.day.visits[SPONGEBOB] == 0);
    Vector2 start = w->position;
    bool moved = false;
    for (int i = 0; i < 10*SIM_HZ; ++i) {
        day_step(&game.day,1);
        walk_step(&game,1);
        CHECK(game.day.visits[SPONGEBOB] == 0 && w->phase == STROLL);
        if (distance(start,w->position) >= 1) moved = true;
    }
    CHECK(moved);
}

static void check_timeout_mid_step(void)
{
    street(true);
    // Reach a passing maneuver with only part of one stride left on the clock.
    Walker *w = &game.walkers[SPONGEBOB];
    for (int i = 0; !w->passing && i < SIM_HZ*8; ++i) walk_step(&game,1);
    CHECK(w->passing && w->remaining > 1);
    game.day.visits[SPONGEBOB] = -TIMEOUT+5;
    for (int tick = 0; tick < SIM_HZ; ++tick) {
        Vector2 before = w->position;
        walk_step(&game,1);
        CHECK(distance(w->position,before) < .1f);
        CHECK(game.day.visits[SPONGEBOB] <= 0);
    }
    CHECK(w->phase == STROLL && game.day.visits[SPONGEBOB] == 0);
}

static void check_meal_on_return_trip(void)
{
    street(false);
    game.day.wishes[DAVE].served = 1;
    game.day.kitchen.stock[SALAD] = 1;
    game.day.wishes[SPONGEBOB] = (Wish){.food=SALAD};
    walk_step(&game,8);
    Walker *w = &game.walkers[SPONGEBOB];
    CHECK(w->phase == RETURN_HOME && w->elapsed > 0);
    Vector2 pos = w->position;
    game.drag_food = SALAD;
    story_drop(&game,SPONGEBOB);
    CHECK(game.meals[SPONGEBOB].left == MEAL_TICKS);
    int coins = game.day.kitchen.coins;
    // A second drag and a click on the diner cannot spend the trip timeout,
    // restart the meal, or hold the resident in place after the reaction.
    story_action(&game,(Action){ACT_RESIDENT,SPONGEBOB});
    game.drag_food = BURGER;
    walk_step(&game,MEAL_TICKS);
    CHECK(game.day.visits[SPONGEBOB] == -1 && distance(pos,w->position) == 0);
    CHECK(!game.meals[SPONGEBOB].left && game.day.kitchen.coins == coins);
    CHECK(game.celebration_left[SPONGEBOB] == CELEBRATION_TICKS);
    story_action(&game,(Action){ACT_RESIDENT,SPONGEBOB});
    walk_step(&game,CELEBRATION_TICKS-1);
    CHECK(resident_foreground(&game,SPONGEBOB) && !game.focus_left);
    walk_step(&game,1);
    CHECK(!enjoying_meal(&game,SPONGEBOB) && game.day.kitchen.coins == coins);
    CHECK(game.day.visits[SPONGEBOB] == -1 && distance(pos,w->position) == 0);
    walk_step(&game,1);
    CHECK(w->phase == RETURN_HOME && distance(pos,w->position) > 0);
    game.drag_food = -1;
    for (int i = 0; i < TIMEOUT && game.day.visits[SPONGEBOB] < 0; ++i)
        walk_step(&game,1);
    CHECK(game.day.visits[SPONGEBOB] == VISIT_TICKS);
    CHECK(day_take_rent(&game.day,SPONGEBOB) && game.day.kitchen.coins == coins+10);
}

static void check_new_home(int who)
{
    reset();
    int lot = day_home_lot(who);
    CHECK(lot >= 0);
    Object house = {lot_kinds[lot],17,12};
    game.day.lots[PINEAPPLE_LOT] = (Cell){24,24};
    game.neighbors[SPONGEBOB] = (Cell){25,23};
    game.day.lots[lot] = (Cell){house.x,house.y};
    CHECK(town_place(&game.town,footprints,house,-1));
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[who] = (Cell){11,19};
    for (int x = 11; x <= 17; ++x) game.town.paths[19][x] = true;
    walk_reset(&game);
    game.focus_who = KRABS;
    game.focus_left = 100;
    game.day.new_rent[who-SANDY] = 1;
    CHECK(day_step(&game.day,1));
    CHECK(game.day.visits[who] == -1);
    Walker *w = &game.walkers[who];
    walk_step(&game,1);
    CHECK(w->elapsed && w->duration > 0 && w->position.x > 11);
    for (int t = 0; t < TIMEOUT && game.day.visits[who] < 0; ++t) walk_step(&game,1);
    CHECK(game.day.visits[who] == VISIT_TICKS && w->teleport);
    Vector2 step = w->position;
    Vector2 offset = {step.x-house.x,step.y-house.y};
    if (who == JUDY) CHECK(distance(offset,(Vector2){.8f,.04f}) < .05f);
    if (who == HARRY) CHECK(distance(offset,(Vector2){.8f,.72f}) < .05f);
    if (who == SANDY) CHECK(distance(offset,(Vector2){5.85f,1.82f}) < .05f);
    walk_step(&game,VISIT_TICKS);
    CHECK(w->phase == EXIT_HOUSE && distance(step,w->position) < .01f);
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,who) && town_at(&game.town,footprints,w->cell) < 0);
}

static void check_workshop(int facing)
{
    reset();
    game.day.lots[PINEAPPLE_LOT] = (Cell){11,22};
    game.day.lots[WORKSHOP_LOT] = (Cell){16,17};
    CHECK(day_town(&game.day,&game.town));
    int index = day_lot_index(&game.day,WORKSHOP_LOT);
    story_neighbors(&game);
    CHECK(day_work_start(&game.day,BOT_RED));
    game.day.workshop_rent = 1;
    game.day.work[BOT_RED].ticks = SIM_HZ;
    CHECK(day_step(&game.day,1));
    walk_step(&game,SIM_HZ);
    Walker *red = &game.walkers[BOT_RED];
    CHECK(red->phase == STROLL && game.day.visits[BOT_RED] == -1);
    CHECK(day_rent_left(&game.day,BOT_GREEN) == -1 && day_rent_left(&game.day,BOT_BLUE) == -1);
    CHECK(day_step(&game.day,SIM_HZ-1));
    Cell home = {24,17};
    CHECK(day_move_facing(&game.day,&game.town,index,home,facing));
    story_layout_changed(&game,WORKSHOP);
    for (int t = 0; t < TIMEOUT && game.day.visits[BOT_RED] < 0; ++t) {
        walk_step(&game,1);
        CHECK(!game.day.visits[BOT_GREEN] && !game.day.visits[BOT_BLUE]);
    }
    CHECK(game.day.visits[BOT_RED] == VISIT_TICKS);
    // Project the garage relative to the workshop's center, in world pixels.
    Vector2 offset = project(red->position.x-home.x-.5f,red->position.y-home.y-.5f);
    float side = facing & 2 ? -1 : 1;
    CHECK(fabsf(offset.x-side*(facing & 1 ? -36.32f : 36.32f)) < .02f);
    CHECK(fabsf(offset.y-side*6.59f) < .02f);
    CHECK(day_take_rent(&game.day,BOT_RED));
    CHECK(!day_take_rent(&game.day,BOT_GREEN) && !day_take_rent(&game.day,BOT_BLUE));
    Vector2 door = red->position;
    story_neighbors(&game);
    CHECK(!resident_available(&game,BOT_RED));
    CHECK(resident_available(&game,BOT_GREEN) && resident_available(&game,BOT_BLUE));
    walk_step(&game,VISIT_TICKS);
    CHECK(red->phase == EXIT_HOUSE && distance(red->position,door) < .01f);
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,BOT_RED) && town_at(&game.town,footprints,red->cell) < 0);
}

static void check_station(int facing)
{
    reset();
    Cell home = {15,20};
    game.day.lots[PINEAPPLE_LOT] = (Cell){11,22};
    game.day.lots[POLICE_LOT] = home;
    CHECK(day_town(&game.day,&game.town));
    int index = day_lot_index(&game.day,POLICE_LOT);
    CHECK(day_move_facing(&game.day,&game.town,index,home,facing));
    story_neighbors(&game);
    Walker *a = &game.walkers[OFFICER_TALL], *b = &game.walkers[OFFICER_SHORT];
    CHECK(distance(a->position,b->position) > 1);
    game.panel = POLICE_PANEL;
    CHECK(day_work_start(&game.day,OFFICER_TALL));
    CHECK(day_work_start(&game.day,OFFICER_SHORT));
    walk_step(&game,1);
    CHECK(a->duration && b->duration && a->duration != b->duration);
    // Both can start on the far side of a rear-facing station. Unblocked
    // travel across the neighborhood doesn't count against the wait limit.
    for (int t = 0; t < 60*SIM_HZ && !(a->at_work && b->at_work); ++t) walk_step(&game,1);
    CHECK(a->at_work && b->at_work);
    CHECK(!a->teleport && !b->teleport);
    for (int who = OFFICER_TALL; who <= OFFICER_SHORT; ++who) {
        Walker *w = &game.walkers[who];
        CHECK(game.day.work[who].phase == WORK_INSIDE && !resident_available(&game,who));
        CHECK(game.day.work[who].ticks == POLICE_JOB_TICKS);
        Vector2 offset = project(w->position.x-home.x-1,w->position.y-home.y-1);
        float side = facing & 2 ? -1 : 1;
        CHECK(fabsf(offset.x-side*(facing & 1 ? -50.52f : 50.52f)) < .02f);
        CHECK(fabsf(offset.y-side*19.24f) < .02f);
    }
    Vector2 step = a->position;
    CHECK(day_step(&game.day,POLICE_JOB_TICKS));
    walk_step(&game,1);
    CHECK(a->phase == EXIT_HOUSE && b->phase == EXIT_HOUSE);
    walk_step(&game,DOOR_TICKS);
    CHECK(distance(a->position,b->position) > 1);
    for (int who = OFFICER_TALL; who <= OFFICER_SHORT; ++who) {
        int other = who == OFFICER_TALL ? OFFICER_SHORT : OFFICER_TALL;
        CHECK(day_work_claim(&game.day,who,NULL));
        game.day.police_rent[who-OFFICER_TALL] = 1;
        CHECK(day_step(&game.day,1));
        CHECK(game.day.visits[who] == -1 && !game.day.visits[other]);
        for (int t = 0; t < TIMEOUT && game.day.visits[who] < 0; ++t) walk_step(&game,1);
        CHECK(game.day.visits[who] == VISIT_TICKS && resident_available(&game,other));
        CHECK(distance(game.walkers[who].position,step) < .01f);
        CHECK(day_take_rent(&game.day,who));
        walk_step(&game,VISIT_TICKS+DOOR_TICKS);
        CHECK(resident_available(&game,who));
    }
}

static void check_crossing_traffic(void)
{
    // Mix overlapping returns and ordinary street traffic in both layouts.
    for (int seed = 0; seed < 80; ++seed) {
        neighborhood();
        game.walk_seed = 1u+399177u*seed;
        if (seed % 2) {
            CHECK(day_build(&game.day,&game.town,(Object){MOAI,24,17}));
            CHECK(day_build(&game.day,&game.town,(Object){ROCK_HOME,16,17}));
            game.day.patrick_rent = game.day.squidward_rent = 5*SIM_HZ;
        }
        game.day.rent = 5*SIM_HZ;
        game.day.dave_rent = (seed%10+2)*SIM_HZ;
        story_neighbors(&game);
        // The last rent starts at 11 seconds. Allow for unobstructed
        // street travel as well as a full blocked interval and a visit.
        for (int i = 0; i < 60*SIM_HZ; ++i) {
            Vector2 previous[RESIDENT_COUNT];
            for (int j = 0; j < RESIDENT_COUNT; ++j) previous[j] = game.walkers[j].position;
            walk_step(&game,1);
            day_step(&game.day,1);
            for (int j = 0; j < RESIDENT_COUNT; ++j) {
                if (!resident_available(&game,j)) continue;
                Vector2 pos = game.walkers[j].position;
                CHECK(distance(pos,previous[j]) < .5f);
                for (int k = 0; k < j; ++k) {
                    if (!resident_available(&game,k)) continue;
                    Vector2 other = game.walkers[k].position;
                    Vector2 gap = project(pos.x-other.x,pos.y-other.y);
                    CHECK(fabsf(gap.x) >= 52 || fabsf(gap.y) >= 45);
                }
            }
        }
        for (int i = 0; i < RESIDENT_COUNT; ++i) CHECK(!game.day.visits[i]);
    }
}

int main(void)
{
    check_wandering();
    check_dave();
    for (int facing = 0; facing < 4; ++facing)
        check_dave_transfer((Cell){24,17},(Cell){16,17},17,facing); // disconnected
    check_dave_transfer((Cell){25,17},(Cell){16,17},17,3);
    check_dave_transfer((Cell){16,20},(Cell){16,17},16,0); // rear
    check_dave_transfer((Cell){16,18},(Cell){19,21},16,0); // obscured
    check_relocation(PATRICK,ROCK_HOME);
    check_relocation(SQUIDWARD,MOAI);
    check_new_home(SANDY);
    check_new_home(JUDY);
    check_new_home(HARRY);
    for (int facing = 0; facing < 4; ++facing) check_workshop(facing);
    for (int facing = 0; facing < 4; ++facing) check_station(facing);
    check_street(false,false);
    check_street(false,true);
    check_street(true,false);
    check_timeout(true);
    check_timeout(false);
    check_timeout_mid_step();
    check_meal_on_return_trip();
    check_crossing_traffic();
    return 0;
}
