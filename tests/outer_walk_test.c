#include "game.h"
#include "core/boardwalk.h"
#include "core/city_route.h"
#include "core/elapsed.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;

static int distance(Cell a, Cell b)
{
    return abs(a.x-b.x)+abs(a.y-b.y);
}

static void check_open(Cell c)
{
    CHECK(city_owned(game.city,c) && !city_at(game.city,c) && !city_obstacle(game.city,c));
}

static void buy(int x, int y, bool clear)
{
    CityQuote q;
    CHECK(city_quote(game.city,(Cell){x,y},&q) && city_purchase(game.city,q));
    if (!clear) return;
    for (int j = 0; j < DAY_EDGE; ++j)
        for (int i = 0; i < DAY_EDGE; ++i) {
            Cell c = {x*DAY_EDGE+i,y*DAY_EDGE+j};
            if (city_obstacle(game.city,c)) {
                CHECK(city_clear(game.city,c,0));
                game.day.outer_cleared = true;
            }
        }
}

static void setup(void)
{
    game = (Game){.mode=STORY,.walk_seed=145,.drag_food=-1};
    day_init(&game.day);
    CHECK(day_build(&game.day,&game.town,(Object){PINEAPPLE,11,22}));
    game.day.kitchen.coins = 10000000;
    game.city = city_import(&game.day,42);
    CHECK(game.city && city_attach(game.city,&game.day));
    buy(0,1,false);
    game.neighbors[KRABS] = (Cell){26,26};
    game.neighbors[SPONGEBOB] = (Cell){10,24};
}

static void reset(int who, Cell start)
{
    CHECK(day_town(&game.day,&game.town) && city_sync_story(game.city,&game.town));
    check_open(start);
    game.neighbors[who] = start;
    walk_reset(&game);
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (i != who) game.walkers[i].rest = 100000;
}

static void move(int index, Cell to, int facing)
{
    CHECK(day_move_facing(&game.day,&game.town,index,to,facing));
    CHECK(city_sync_story(game.city,&game.town));
    walk_layout_changed(&game,game.town.objects[index].kind);
}

static void check_door(int who, int index)
{
    Vector2 door = building_door(game.town.objects[index],game.town.flipped[index]);
    Vector2 feet = game.walkers[who].position;
    CHECK(fabsf(feet.x-door.x) < .001f && fabsf(feet.y-door.y) < .001f);
}

static void front_entries(void)
{
    const Cell starts[] = {{10,19},{9,20},{14,19},{10,25},{16,25},{15,21},{10,22},{11,21}};
    setup();
    buy(-1,1,true);
    game.neighbors[KRABS] = (Cell){20,12};
    int home = day_lot_index(&game.day,PINEAPPLE_LOT);
    Walker *w = &game.walkers[SPONGEBOB];
    for (int facing = 0; facing < 2; ++facing) {
        CHECK(day_move_facing(&game.day,&game.town,home,(Cell){11,22},facing));
        Vector2 door = building_door(game.town.objects[home],facing);
        for (size_t i = 0; i < sizeof starts/sizeof *starts; ++i) {
            game.day.rent = 1;
            CHECK(day_rent_step(&game.day,1));
            reset(SPONGEBOB,starts[i]);
            for (int t = 0; t < TRIP_LIMIT && w->phase != ENTER_HOUSE; ++t) {
                walk_step(&game,1);
                check_open(w->cell);
                CHECK(!w->teleport);
            }
            CHECK(w->phase == ENTER_HOUSE && w->doorway == 1);
            CHECK((w->cell.x == 13 && w->cell.y >= 22 && w->cell.y <= 23) ||
                  (w->cell.y == 24 && w->cell.x >= 11 && w->cell.x <= 12));
            // Only the final part of the shrinking pose can be inside the wall.
            for (int t = 1; t < DOOR_TICKS; ++t) {
                Vector2 p = w->position;
                if (p.x > 10.65f && p.x < 12.35f && p.y > 21.65f && p.y < 23.35f)
                    CHECK(hypotf(p.x-door.x,p.y-door.y) <= .6f);
                walk_step(&game,1);
            }
            check_door(SPONGEBOB,home);
            CHECK(game.day.visits[SPONGEBOB] == VISIT_TICKS);
            walk_step(&game,VISIT_TICKS+DOOR_TICKS);
        }
    }

    // Both visible edges face unowned land. Use a puff even if the walker
    // starts on a perfectly reachable step beside the back wall.
    CHECK(day_move_facing(&game.day,&game.town,home,(Cell){25,25},0));
    game.day.rent = 1;
    CHECK(day_rent_step(&game.day,1));
    reset(SPONGEBOB,(Cell){24,25});
    walk_step(&game,1);
    CHECK(w->phase == ENTER_HOUSE && w->teleport && !distance(w->cell,(Cell){24,25}));
    Vector2 door = building_door(game.town.objects[home],0);
    CHECK(hypotf(w->position.x-door.x,w->position.y-door.y) < .5f);
    walk_step(&game,DOOR_TICKS-1);
    CHECK(game.day.visits[SPONGEBOB] == VISIT_TICKS);
    check_door(SPONGEBOB,home);
    city_free(game.city);
}

static void campus(void)
{
    setup();
    buy(-1,1,true);
    Cell school = {-7,10}, start = {-8,12};
    game.day.lots[SCHOOL_LOT] = school;
    reset(KRABS,start);
    CityId id = city_at(game.city,school);
    CHECK(id && city_at(game.city,(Cell){-2,15}) == id);
    CityRoute route = city_route(game.city,start,id);
    CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count);
    for (size_t i = 0; i < route.count; ++i) check_open(route.hops[i]);
    Cell end = route.hops[route.count-1];
    CHECK(end.x == school.x+CAMPUS_SIZE || end.y == school.y+CAMPUS_SIZE);
    city_route_free(&route);
    CHECK(day_work_start(&game.day,KRABS));
    Walker *w = &game.walkers[KRABS];
    for (int t = 0; t < 2*TRIP_LIMIT && !w->at_work; ++t) {
        walk_step(&game,1);
        check_open(w->cell);
    }
    CHECK(w->at_work && !w->teleport);
    city_free(game.city);
}

// The shortest legal walk exceeds both the old grid's cell count and the
// blocked-trip budget. The end of a stored prefix isn't a doorstep.
static void long_rent(void)
{
    setup();
    for (int x = -1; x >= -146; --x) buy(x,1,true);
    int home = day_lot_index(&game.day,PINEAPPLE_LOT);
    Cell origin = {-1310,12}, start = {7,13};
    CHECK(day_move_facing(&game.day,&game.town,home,origin,0));
    game.day.rent = 1;
    CHECK(day_rent_step(&game.day,1) && game.day.visits[SPONGEBOB] == -1);
    reset(SPONGEBOB,start);
    Walker *w = &game.walkers[SPONGEBOB];
    CityRoute route = city_route(game.city,start,city_at(game.city,origin));
    CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count > TOWN_SIZE*TOWN_SIZE);
    for (size_t step = 0; step < route.count; ++step) {
        walk_step(&game,1);
        CHECK(w->phase == RETURN_HOME && w->elapsed == 1 && !w->teleport);
        CHECK(w->remaining > 0 && w->remaining <= TOWN_SIZE*TOWN_SIZE);
        CHECK(distance(w->cell,route.hops[step]) == 1);
        walk_step(&game,w->duration-1);
        CHECK(!distance(w->cell,route.hops[step]) && game.day.visits[SPONGEBOB] == -1);
        check_open(w->cell);
    }
    city_route_free(&route);
    walk_step(&game,DOOR_TICKS);
    CHECK(game.day.visits[SPONGEBOB] == VISIT_TICKS);
    check_door(SPONGEBOB,home);
    CHECK(day_take_rent(&game.day,SPONGEBOB) && !day_take_rent(&game.day,SPONGEBOB));
    walk_step(&game,VISIT_TICKS+DOOR_TICKS);
    CHECK(w->phase == STROLL && distance(w->cell,origin) < 6);
    check_open(w->cell);
    city_free(game.city);
}

static void replan(void)
{
    setup();
    for (int x = -1; x >= -3; --x) buy(x,1,true);
    buy(3,1,false);
    buy(4,1,true);
    CHECK(day_move_facing(&game.day,&game.town,0,(Cell){-25,12},0));
    reset(KRABS,(Cell){-1,13});
    Walker *w = &game.walkers[KRABS];
    CHECK(day_work_start(&game.day,KRABS));
    walk_step(&game,4);
    CHECK(w->phase == RETURN_HOME && w->elapsed == 4 && w->position.x < -1);
    CHECK(w->route[0].y == 13);
    Vector2 before = w->position;
    for (int x = -2; x >= -22; --x) CHECK(city_pave(game.city,(Cell){x,14},true));
    CHECK(city_sync_story(game.city,&game.town));
    walk_layout_changed(&game,-1);
    CHECK(w->position.x == before.x && w->position.y == before.y && w->remaining == 1);
    walk_step(&game,w->duration-w->elapsed+1);
    CHECK(w->phase == RETURN_HOME && w->position.y > 13 && w->route[0].y == 14);

    // Keep the committed hop when the target moves. Its origin is now
    // inside the old map, but the restaurant extends onto the boardwalk.
    CHECK(city_ground(game.city,(Cell){36,11}) == GROUND_PLANKS);
    before = w->position;
    move(0,(Cell){35,11},2);
    CHECK(w->position.x == before.x && w->position.y == before.y && w->remaining == 1);
    int ticks = 0;
    while (w->cell.x < 1 && ticks++ < TRIP_LIMIT) walk_step(&game,1);
    CHECK(w->cell.x == 1 && w->phase == RETURN_HOME);
    move(0,(Cell){35,11},3);
    for (ticks = 0; ticks < 3*TRIP_LIMIT && w->phase != ENTER_HOUSE; ++ticks) {
        walk_step(&game,1);
        check_open(w->cell);
        CHECK(!w->teleport && game.day.work[KRABS].phase == WORK_GOING && !game.day.work[KRABS].ticks);
    }
    CHECK(w->phase == ENTER_HOUSE && w->cell.y == 10 && w->cell.x >= 35);
    walk_step(&game,DOOR_TICKS-1);
    CHECK(w->at_work && game.day.work[KRABS].ticks == COUNT_TICKS);
    check_door(KRABS,0);
    move(0,(Cell){-18,10},3);
    check_door(KRABS,0);
    CHECK(work_step(&game.day,COUNT_TICKS));
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && w->cell.y == 9 && w->cell.x < 0);
    check_open(w->cell);
    walk_step(&game,DOOR_TICKS);
    CHECK(w->phase == STROLL && day_work_claim(&game.day,KRABS,NULL));
    city_free(game.city);
}

static void wander(void)
{
    setup();
    buy(-1,1,false);
    buy(-2,1,false);
    for (int x = -18; x < 0; ++x) {
        Cell c = {x,13};
        if (city_obstacle(game.city,c)) CHECK(city_clear(game.city,c,0));
        CHECK(city_pave(game.city,c,true));
    }
    reset(SPONGEBOB,(Cell){-16,13});
    Walker *w = &game.walkers[SPONGEBOB];
    bool crossed = false, street = false;
    for (int t = 0; t < 180*SIM_HZ; ++t) {
        Cell previous = w->cell;
        walk_step(&game,1);
        check_open(w->cell);
        CHECK(w->phase == STROLL && !w->teleport && distance(previous,w->cell) <= 1);
        if (w->cell.x >= 0) crossed = true;
        if (w->cell.x < 0 && w->elapsed && city_paved(game.city,w->cell)) street = true;
        if (crossed && street) break;
    }
    CHECK(crossed && street);

    // A signed start also needs the city route to an original address.
    game.day.rent = 1;
    CHECK(day_rent_step(&game.day,1));
    reset(SPONGEBOB,(Cell){-16,13});
    for (int t = 0; t < 2*TRIP_LIMIT && game.day.visits[SPONGEBOB] < 0; ++t) {
        walk_step(&game,1);
        check_open(w->cell);
        CHECK(!w->teleport);
    }
    CHECK(game.day.visits[SPONGEBOB] == VISIT_TICKS);
    check_door(SPONGEBOB,day_lot_index(&game.day,PINEAPPLE_LOT));
    city_free(game.city);
}

static void seam(void)
{
    setup();
    buy(0,0,false);
    buy(-1,0,true);
    buy(-1,-1,true);
    buy(0,-1,true);
    int home = day_lot_index(&game.day,PINEAPPLE_LOT);
    CHECK(day_move_facing(&game.day,&game.town,home,(Cell){-1,-1},3));
    game.day.rent = 1;
    CHECK(day_rent_step(&game.day,1));
    reset(SPONGEBOB,(Cell){0,-2});
    walk_step(&game,DOOR_TICKS);
    Walker *w = &game.walkers[SPONGEBOB];
    CHECK(game.day.visits[SPONGEBOB] == VISIT_TICKS && !w->teleport);
    check_door(SPONGEBOB,home);
    move(home,(Cell){-8,-7},2);
    walk_step(&game,VISIT_TICKS+DOOR_TICKS);
    CHECK(w->phase == STROLL && w->cell.x == -9 && w->cell.y < 0);
    check_open(w->cell);
    city_free(game.city);
}

static void blocked_and_transfer(void)
{
    setup();
    buy(-1,1,true);
    // The two gardens and the edge of owned land seal a single sand cell.
    Cell start = {-9,9};
    CHECK(day_move(&game.day,&game.town,3,(Cell){-8,9}));
    CHECK(day_move(&game.day,&game.town,4,(Cell){-9,10}));
    reset(KRABS,start);
    CHECK(day_work_start(&game.day,KRABS));
    walk_step(&game,TRIP_LIMIT-1);
    CHECK(game.day.work[KRABS].ticks == TRIP_LIMIT-1);
    walk_step(&game,1);
    CHECK(game.day.work[KRABS].phase == WORK_IDLE && !game.day.cooldown[KRABS]);

    // The same spot can serve as a disconnected street end once paved.
    CHECK(city_pave(game.city,start,true));
    walk_layout_changed(&game,-1);
    CHECK(day_work_start(&game.day,KRABS));
    walk_step(&game,1);
    CHECK(game.walkers[KRABS].phase == ENTER_HOUSE && game.walkers[KRABS].teleport);
    walk_step(&game,DOOR_TICKS-1);
    CHECK(game.day.work[KRABS].phase == WORK_INSIDE);
    check_door(KRABS,0);
    city_free(game.city);
}

static void disconnected_corner(void)
{
    setup();
    buy(0,0,false);
    for (int x = 0; x <= 3; ++x) buy(x,-1,true);
    buy(3,0,false);
    CHECK(!day_owned(&game.day,(Cell){26,4}) && !day_owned(&game.day,(Cell){31,9}));
    int home = day_lot_index(&game.day,PINEAPPLE_LOT);
    CHECK(day_move_facing(&game.day,&game.town,home,(Cell){31,3},2));
    game.day.rent = 1;
    CHECK(day_rent_step(&game.day,1));
    reset(SPONGEBOB,(Cell){9,13});
    Walker *w = &game.walkers[SPONGEBOB];
    bool north = false;
    for (int i = 0; i < 2*TRIP_LIMIT && game.day.visits[SPONGEBOB] < 0; ++i) {
        walk_step(&game,1);
        check_open(w->cell);
        CHECK(!w->teleport);
        if (w->cell.y < 0 && w->cell.x == 26) north = true;
    }
    CHECK(north && game.day.visits[SPONGEBOB] == VISIT_TICKS);
    check_door(SPONGEBOB,home);
    city_free(game.city);
}

static void sparring(void)
{
    setup();
    buy(0,0,false);
    buy(-1,0,true);
    buy(-1,-1,true);
    buy(0,-1,true);
    Vector2 center;
    CHECK(!spar_position(&game,&center));
    game.day.lots[NET_LOT] = (Cell){20,22};
    game.day.lots[SANDY_LOT] = (Cell){1,0};
    game.day.lot_backs |= UINT64_C(1)<<SANDY_LOT;
    game.neighbors[SANDY] = (Cell){6,-4};
    reset(SPONGEBOB,(Cell){-7,5});
    CHECK(spar_position(&game,&center) && center.x == .5f && center.y == -.5f);
    CHECK(day_spar_start(&game.day));
    Walker *bob = &game.walkers[SPONGEBOB], *sandy = &game.walkers[SANDY];
    for (int i = 0; i < TRIP_LIMIT && game.day.work[SANDY].phase == WORK_SPAR_GOING; ++i) {
        walk_step(&game,1);
        CHECK(!bob->teleport && !sandy->teleport);
        check_open(bob->cell);
        check_open(sandy->cell);
    }
    CHECK(game.day.work[SANDY].phase == WORK_SPAR);
    CHECK(!distance(bob->cell,(Cell){0,0}) && !distance(sandy->cell,(Cell){1,-1}));
    walk_reset(&game);
    CHECK(spar_position(&game,&center) && center.x == .5f && center.y == -.5f);
    city_free(game.city);
}

static void outdoor_jobs(void)
{
    setup();
    for (int x = -1; x >= -6; --x) buy(x,1,true);
    game.day.lots[PATRICK_LOT] = (Cell){16,17};
    game.day.lots[BAKERY_LOT] = (Cell){-52,10};
    game.day.construction[BAKERY_LOT] = build_ticks(BAKERY_LOT);
    reset(PATRICK,(Cell){6,13});
    CHECK(day_send_builder(&game.day,BAKERY_LOT));
    Walker *pat = &game.walkers[PATRICK];
    for (int i = 0; i < 2*TRIP_LIMIT && game.day.builder < 0; ++i) {
        walk_step(&game,1);
        CHECK(!pat->teleport);
        check_open(pat->cell);
    }
    CHECK(game.day.builder == BAKERY_LOT+1 && pat->cell.x < -47);
    CHECK(day_build_step(&game.day,build_ticks(BAKERY_LOT)));

    game.day.lots[LAGOON_LOT] = (Cell){-52,15};
    game.day.lots[GYM_LOT] = (Cell){20,9};
    game.day.larry_met = 1;
    game.neighbors[PATRICK] = (Cell){24,24};
    reset(LARRY,(Cell){6,13});
    Walker *larry = &game.walkers[LARRY];
    CHECK(day_beach_start(&game.day,LIFEGUARD));
    walk_step(&game,4);
    CHECK(larry->elapsed == 4 && larry->remaining > 40);
    Vector2 before = larry->position;
    move(day_lot_index(&game.day,LAGOON_LOT),(Cell){-46,15},0);
    CHECK(larry->remaining == 1 && larry->position.x == before.x && larry->position.y == before.y);
    for (int i = 0; i < 2*TRIP_LIMIT && game.day.beach.travel == BEACH_APPROACH; ++i) {
        walk_step(&game,1);
        check_open(larry->cell);
    }
    CHECK(game.day.beach.travel == BEACH_TRAVEL && distance(larry->cell,game.day.lots[LAGOON_LOT]) == 1);
    move(day_lot_index(&game.day,LAGOON_LOT),(Cell){-26,15},0);
    CHECK(day_beach_step(&game.day,BEACH_TRAVEL+GUARD_TICKS,false));
    walk_step(&game,1);
    CHECK(!larry->offsite && distance(larry->cell,game.day.lots[LAGOON_LOT]) == 1);
    check_open(larry->cell);
    city_free(game.city);
}

static void fishing(void)
{
    setup();
    buy(-1,1,false);
    game.day.lots[PATRICK_LOT] = (Cell){16,17};
    game.day.lots[SQUIDWARD_LOT] = (Cell){24,17};
    game.day.lots[NET_LOT] = (Cell){20,22};
    game.day.fishing_seed = 15;
    game.neighbors[PATRICK] = (Cell){16,20};
    game.neighbors[SQUIDWARD] = (Cell){24,20};
    reset(SPONGEBOB,(Cell){-5,13});
    CHECK(day_fish_start(&game.day,SPONGEBOB,false));
    Walker *w = &game.walkers[SPONGEBOB];
    bool moved = false;
    for (int i = 0; i < 10*SIM_HZ; ++i) {
        walk_step(&game,1);
        CHECK(w->phase == FISHING && w->trail.ticks == i+1);
        check_open(w->cell);
        check_open(w->trail.to);
        if (w->cell.x != -5 || w->cell.y != 13) moved = true;
    }
    CHECK(moved);
    city_free(game.city);
}

static void entrances(void)
{
    setup();
    for (int x = -1; x >= -3; --x) buy(x,1,true);
    game.day.lots[CHUM_LOT] = (Cell){-24,11};
    game.day.lot_backs |= UINT64_C(1)<<CHUM_LOT;
    reset(PLANKTON,(Cell){6,15});
    CHECK(day_work_start(&game.day,PLANKTON));
    Walker *plankton = &game.walkers[PLANKTON];
    for (int i = 0; i < TRIP_LIMIT && game.day.work[PLANKTON].phase == WORK_GOING; ++i) {
        walk_step(&game,1);
        CHECK(!plankton->teleport);
        check_open(plankton->cell);
    }
    CHECK(game.day.work[PLANKTON].phase == WORK_OUTSIDE && plankton->cell.x == -25);
    for (int t = 0; t < 5*SIM_HZ; ++t) {
        walk_step(&game,1);
        CHECK(plankton->cell.x <= -22 && plankton->cell.x >= -26);
        check_open(plankton->cell);
    }
    city_free(game.city);

    // The nearest wall is behind the Jail. Man Ray must round it to reach
    // the illustrated sill before starting his assignment.
    setup();
    for (int x = -1; x >= -3; --x) buy(x,1,true);
    game.day.lots[JAIL_LOT] = (Cell){-12,11};
    reset(MAN_RAY,(Cell){-24,13});
    CHECK(day_work_start(&game.day,MAN_RAY));
    Walker *ray = &game.walkers[MAN_RAY];
    for (int t = 0; t < TRIP_LIMIT && ray->phase != ENTER_HOUSE; ++t) {
        walk_step(&game,1);
        CHECK(!ray->teleport);
        check_open(ray->cell);
    }
    CHECK(ray->phase == ENTER_HOUSE && !distance(ray->cell,(Cell){-8,12}));
    walk_step(&game,DOOR_TICKS-1);
    CHECK(ray->at_work);
    check_door(MAN_RAY,day_lot_index(&game.day,JAIL_LOT));
    city_free(game.city);
}

int main(void)
{
    front_entries();
    campus();
    long_rent();
    replan();
    wander();
    seam();
    blocked_and_transfer();
    sparring();
    outdoor_jobs();
    disconnected_corner();
    entrances();
    fishing();
    return 0;
}
