#include "editor.h"
#include "ui/widgets.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/preferences.h"
#include "core/selling.h"
#include "render/party.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void press(int x, int y, ActionType type)
{
    game.pointer = (Vector2){x,y};
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == type);
    editor_action(&game,hit);
}

static void open_museum(bool cooked)
{
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 12345;
    game.camera.zoom = 3;
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t) && day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->harvests = cooked ? 63 : 31;
    d->kitchen.coins = 47000;
    d->kitchen.stock[BURGER] = 4;
    CHECK(day_build(d,t,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}) && day_expand(d,1) && day_expand(d,2));
    d->kitchen.xp = 4000;
    CHECK(day_build(d,t,(Object){BOATING_SCHOOL,9,0}));
    CHECK(day_build(d,t,(Object){PUFF_HOME,16,0}));
    CHECK(!day_welcome_neptune(d) && !day_museum_start(d));
    CHECK(day_begin_build(d,t,(Object){MUSEUM,20,0},0));
    CHECK(!day_neptune_ready(d) && !day_contest_start(d));
    CHECK(day_build_step(d,MAX_BUILD_TICKS) == (UINT64_C(1)<<MUSEUM_LOT));
    CHECK(!day_present(d,NEPTUNE) && !day_museum_start(d));
    CHECK(day_neptune_ready(d) == cooked && day_rent_left(d,NEPTUNE) == -1);
}

static void town(bool cooked)
{
    open_museum(cooked);
    FirstDay *d = &game.day;
    Town *t = &game.town;
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,t,(Object){MOAI,10,16}) && day_build(d,t,(Object){ROCK_HOME,15,21}));
    CHECK(day_build(d,t,(Object){NET_STORE,12,6}) && day_build(d,t,(Object){JUDY_HOME,16,12}));
    CHECK(day_valid(d));
    story_camera(&game.camera);
    story_neighbors(&game);
}

static void reload(bool extended)
{
    FirstDay before = game.day;
    const char *path = "museum-test.town";
    CHECK(day_save(&before,path));
    FILE *f = fopen(path,"rb");
    unsigned char data[6456];
    CHECK(f);
    int n = (int)fread(data,1,sizeof data,f);
    CHECK(!fclose(f));
    if (extended) CHECK(n == 6455 && !memcmp(data,"BBE8",4));
    else CHECK(n < 6455 && memcmp(data,"BBE8",4));
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_load(d,path) && day_valid(d) && !remove(path));
    CHECK(!memcmp(d->wishes,before.wishes,sizeof d->wishes));
    CHECK(!memcmp(d->work,before.work,sizeof d->work));
    CHECK(!memcmp(d->cooldown,before.cooldown,sizeof d->cooldown));
    CHECK(!memcmp(&d->kitchen,&before.kitchen,sizeof d->kitchen));
    CHECK(d->neptune_joined == before.neptune_joined && d->neptune_rent == before.neptune_rent);
    CHECK(d->museum_visit == before.museum_visit && d->museum_done == before.museum_done &&
          d->museum_cooldown == before.museum_cooldown);
    CHECK(day_town(d,&game.town));
    story_neighbors(&game);
}

static void welcome(void)
{
    FirstDay *d = &game.day;
    town(false);
    CHECK(!day_welcome_neptune(d));
    d->kitchen.stock[KETCHUP] = d->kitchen.stock[PATTY] = 1;
    CHECK(day_start(d,3,BURGER) && day_production_step(d,120*SIM_HZ,false));
    CHECK(!day_neptune_ready(d) && day_collect(d,3) && day_neptune_ready(d));
    reload(false);
    int pop = day_population(d), xp = d->kitchen.xp;
    story_click(&game,day_lot_index(d,MUSEUM_LOT));
    CHECK(game.panel == MUSEUM_PANEL);
    press(370,557,ACT_WELCOME_NEPTUNE);
    CHECK(game.panel == NO_PANEL && day_population(d) == pop+1 && d->kitchen.xp == xp+10);
    CHECK(!day_welcome_neptune(d) && day_rent_left(d,NEPTUNE) == NEPTUNE_RENT_TICKS);
    CHECK(resident_unit(NEPTUNE) == 3001 && day_hungry(d,NEPTUNE) && d->wishes[NEPTUNE].food == BURGER);
    CHECK(!unit_accepts_food(3001,KELP_SHAKE) && !unit_accepts_food(3001,SALAD));
    CHECK(game.walkers[NEPTUNE].phase == EXIT_HOUSE && !resident_available(&game,NEPTUNE));
    walk_step(&game,DOOR_TICKS);
    CHECK(game.celebration_left[NEPTUNE] == CELEBRATION_TICKS);
    walk_step(&game,CELEBRATION_TICKS);
    int burgers = d->kitchen.stock[BURGER];
    editor_action(&game,(Action){ACT_MEAL,BURGER});
    story_drop(&game,NEPTUNE);
    CHECK(game.meals[NEPTUNE].left && d->kitchen.stock[BURGER] == burgers-1);
    CHECK(d->wishes[NEPTUNE].served == 1 && day_valid(d));
    walk_step(&game,MEAL_TICKS+CELEBRATION_TICKS);
    reload(true);
    CHECK(!day_welcome_neptune(d) && day_population(d) == pop+1);
    d->neptune_rent = SIM_HZ;
    int coins = d->kitchen.coins;
    xp = d->kitchen.xp;
    CHECK(day_rent_step(d,SIM_HZ) && d->visits[NEPTUNE] == -1);
    CHECK(day_take_rent(d,NEPTUNE) && !day_take_rent(d,NEPTUNE));
    CHECK(d->kitchen.coins == coins+80 && d->kitchen.xp == xp+12 && !d->visits[JUDY]);
    CHECK(day_valid(d));
    reload(true);
}

static void tour(void)
{
    for (int facing = 0; facing < 4; ++facing) {
        town(true);
        FirstDay *d = &game.day;
        FirstDay busy = *d;
        CHECK(day_work_start(&busy,JUDY) && !day_museum_start(&busy));
        CHECK(day_museum_start(d) && !day_work_start(d,JUDY));
        CHECK(!day_school_start(d,FIELD_TRIP,1<<JUDY));
        reload(true);
        int index = day_lot_index(d,MUSEUM_LOT);
        CHECK(day_move_facing(d,&game.town,index,(Cell){21,3},facing));
        story_layout_changed(&game,MUSEUM);
        walk_step(&game,60*SIM_HZ);
        CHECK(day_away(d,JUDY) && d->work[JUDY].ticks == MUSEUM_TICKS);
        CHECK(day_welcome_neptune(d) && day_valid(d));
        story_layout_changed(&game,MUSEUM);
        CHECK(day_move_facing(d,&game.town,index,(Cell){20,1},facing));
        story_layout_changed(&game,MUSEUM);
        reload(true);
        CHECK(day_production_step(d,MUSEUM_TICKS,false));
        CHECK(!judy_returned(&game));
        editor_action(&game,(Action){ACT_MUSEUM_CLAIM,JUDY});
        CHECK(!d->museum_done);
        walk_step(&game,1);
        Walker *w = &game.walkers[JUDY];
        CHECK(w->phase == EXIT_HOUSE);
        Footprint size = town_footprint(&game.town,footprints,index);
        Vector2 center = project(20+(size.w-1)*.5f,1+(size.h-1)*.5f);
        Vector2 foot = project(w->position.x,w->position.y);
        CHECK(fabsf(foot.x-center.x-(facing == 0 || facing == 3 ? 45 : -45)) < 1);
        CHECK(fabsf(foot.y-center.y-(facing & 2 ? -18 : 18)) < 1);
        walk_step(&game,DOOR_TICKS);
        CHECK(judy_returned(&game));
        reload(true);
        int coins = d->kitchen.coins, xp = d->kitchen.xp;
        story_click(&game,index);
        press(900,319,ACT_MUSEUM_CLAIM);
        CHECK(d->kitchen.coins == coins+85 && d->kitchen.xp == xp+26);
        CHECK(d->museum_done == 1 && !d->work_done[JUDY] && !day_museum_start(d));
        CHECK(!day_work_claim(d,JUDY,NULL) && day_work_start(d,JUDY));
        reload(true);
    }
}

static void competition(void)
{
    town(true);
    FirstDay *d = &game.day;
    CHECK(day_welcome_neptune(d));
    story_layout_changed(&game,MUSEUM);
    FirstDay busy = *d;
    CHECK(day_work_start(&busy,SPONGEBOB) && !day_contest_start(&busy));
    CHECK(!day_work_start(d,NEPTUNE));
    int slots = day_slots(d,GRILL);
    for (int i = 0; i < slots; ++i) CHECK(day_start(d,job_slot(GRILL,i),PATTY));
    CHECK(day_work_start(d,KRABS) && day_work_enter(d,KRABS));
    CHECK(day_contest_start(d) && !day_work_start(d,SPONGEBOB) && !day_spar_start(d));
    CHECK(day_museum_start(d) && day_valid(d));
    CHECK(day_work_enter(d,SPONGEBOB) && !party_active(&game));
    CHECK(day_production_step(d,COUNT_TICKS,false));
    CHECK(d->work[SPONGEBOB].ticks == GRILL_CONTEST_TICKS);
    reload(true);
    CHECK(day_move_facing(d,&game.town,0,d->opening[0],1));
    story_layout_changed(&game,KRUSTY_KRAB);
    walk_step(&game,60*SIM_HZ);
    CHECK(day_away(d,NEPTUNE) && day_away(d,SPONGEBOB) && day_away(d,JUDY));
    CHECK(!party_active(&game) && day_valid(d));
    for (int i = 0; i < slots; ++i) CHECK(day_collect(d,job_slot(GRILL,i)));
    CHECK(!day_production_step(d,GRILL_CONTEST_TICKS-1,false));
    CHECK(d->work[NEPTUNE].ticks == 1 && d->work[SPONGEBOB].ticks == 1);
    reload(true);
    CHECK(day_production_step(d,1,false) && d->work[SPONGEBOB].phase == WORK_IDLE);
    walk_step(&game,1);
    CHECK(game.walkers[SPONGEBOB].phase == EXIT_HOUSE && game.walkers[NEPTUNE].phase == EXIT_HOUSE);
    Vector2 door = building_door(game.town.objects[0],1);
    CHECK(fabsf(game.walkers[NEPTUNE].position.x-door.x) < .001f);
    CHECK(fabsf(game.walkers[SPONGEBOB].position.y-door.y) < .001f);
    d->kitchen.stock[BURGER] = day_stock_limit(d,BURGER)-2;
    reload(true);
    CHECK(!day_work_claim(d,NEPTUNE,NULL) && !day_work_claim(d,SPONGEBOB,NULL));
    CHECK(!day_contest_claim(d,NULL) && day_work_start(d,SPONGEBOB));
    CHECK(day_sell(d,BURGER,1));
    int xp = d->kitchen.xp;
    CHECK(day_contest_claim(d,NULL) && d->work[SPONGEBOB].phase == WORK_GOING);
    CHECK(!day_contest_claim(d,NULL) && d->work_done[NEPTUNE] == 1 && !d->work_done[SPONGEBOB]);
    CHECK(d->kitchen.xp == xp+33 && d->kitchen.stock[BURGER] == day_stock_limit(d,BURGER));
    CHECK(d->cooldown[NEPTUNE] == ACTIVITY_COOLDOWN_TICKS && !d->cooldown[SPONGEBOB]);
    reload(true);
}

static void shared_entrances(void)
{
    town(true);
    FirstDay *d = &game.day;
    game.walk_seed = 582;
    CHECK(day_move_facing(d,&game.town,day_lot_index(d,MUSEUM_LOT),(Cell){20,1},1));
    CHECK(day_welcome_neptune(d));
    story_neighbors(&game);
    CHECK(day_work_start(d,KRABS) && day_school_start(d,FIELD_TRIP,1<<PATRICK));
    CHECK(day_museum_start(d) && day_contest_start(d));
    game.panel = COOKOFF_PANEL;
    for (int tick = 0; tick < 120*SIM_HZ; ++tick) {
        walk_step(&game,1);
        day_advance(d,1,true);
        if (day_away(d,JUDY) && day_away(d,NEPTUNE) && day_away(d,SPONGEBOB)) break;
    }
    CHECK(day_away(d,JUDY) && day_away(d,NEPTUNE) && day_away(d,SPONGEBOB));
    CHECK(d->work[NEPTUNE].ticks == d->work[SPONGEBOB].ticks && !party_active(&game));
    CHECK(d->work[NEPTUNE].ticks < GRILL_CONTEST_TICKS && day_valid(d));
}

static void invitation_during_visit(void)
{
    town(true);
    FirstDay *d = &game.day;
    CHECK(day_museum_start(d));
    Walker *judy = &game.walkers[JUDY];
    for (int tick = 0; tick < 60*SIM_HZ && judy->phase != ENTER_HOUSE; ++tick) walk_step(&game,1);
    CHECK(judy->phase == ENTER_HOUSE && !judy->at_work);
    int step = judy->doorway;
    editor_action(&game,(Action){ACT_LEVEL,0});
    press(1000,77,ACT_MUSEUM);
    press(370,557,ACT_WELCOME_NEPTUNE);
    CHECK(judy->phase == ENTER_HOUSE && judy->doorway == step);
    walk_step(&game,DOOR_TICKS);
    CHECK(day_away(d,JUDY) && game.celebration_left[NEPTUNE] && day_valid(d));
}

static void blocked(void)
{
    // Close both ways out of the corner. A chef already indoors must
    // come back out if the other one cannot get to the restaurant.
    const int guests[] = {JUDY,NEPTUNE,SPONGEBOB};
    for (int i = 0; i < 3; ++i) {
        int who = guests[i], other = who == NEPTUNE ? SPONGEBOB : NEPTUNE;
        town(true);
        FirstDay *d = &game.day;
        CHECK(day_move(d,&game.town,3,(Cell){25,26}));
        CHECK(day_move(d,&game.town,4,(Cell){26,25}));
        CHECK(day_welcome_neptune(d));
        if (who == JUDY) CHECK(day_museum_start(d));
        else CHECK(day_contest_start(d) && day_work_enter(d,other));
        story_neighbors(&game);
        game.neighbors[who] = (Cell){26,26};
        walk_reset(&game);
        walk_step(&game,TRIP_LIMIT-1);
        CHECK(d->work[who].ticks == TRIP_LIMIT-1 && day_valid(d));
        walk_step(&game,1);
        CHECK(!d->museum_visit && !d->museum_cooldown && !d->museum_done);
        CHECK(!d->work[who].phase && !d->work[other].phase && !d->cooldown[NEPTUNE]);
        CHECK(!day_contest_claim(d,NULL) && !day_work_claim(d,JUDY,NULL));
        walk_step(&game,DOOR_TICKS+1);
        CHECK(resident_available(&game,other) && day_valid(d));
        reload(true);
    }
}

static void early_contest(void)
{
    // The Museum can open before the Net Store unlocks Jellyfish Dance.
    open_museum(true);
    FirstDay *d = &game.day;
    CHECK(!day_work_unlocked(d,SPONGEBOB) && day_welcome_neptune(d) && day_valid(d));
    CHECK(day_contest_start(d) && day_work_enter(d,NEPTUNE));
    reload(true);
    d->saved_at = 1;
    d->saved_fast = 1;
    day_elapsed(d,1+SIM_HZ);
    CHECK(d->work[NEPTUNE].ticks == GRILL_CONTEST_TICKS);
    CHECK(day_work_enter(d,SPONGEBOB));
    day_elapsed(d,d->saved_at+GRILL_CONTEST_TICKS/20);
    CHECK(d->work[SPONGEBOB].phase == WORK_IDLE && d->work[NEPTUNE].phase == WORK_READY);
    // The contest finishes well before the three-hour rent is due.
    int rent = NEPTUNE_RENT_TICKS-20*SIM_HZ-GRILL_CONTEST_TICKS;
    CHECK(!d->visits[NEPTUNE] && day_rent_left(d,NEPTUNE) == rent);
    day_elapsed(d,d->saved_at+rent/20);
    CHECK(d->visits[NEPTUNE] == -1 && day_valid(d));
    reload(true);
    CHECK(day_contest_claim(d,NULL) && !day_contest_claim(d,NULL));
    CHECK(day_take_rent(d,NEPTUNE) && !day_contest_start(d));
    d->visits[NEPTUNE] = d->visits[SPONGEBOB] = 0;
    day_production_step(d,ACTIVITY_COOLDOWN_TICKS/20-1,true);
    CHECK(d->cooldown[NEPTUNE] == 20 && !day_contest_start(d));
    day_production_step(d,1,true);
    CHECK(day_contest_start(d) && day_valid(d));
}

int main(void)
{
    welcome();
    tour();
    competition();
    shared_entrances();
    invitation_during_visit();
    blocked();
    early_contest();
    return 0;
}
