/* HEX-329: the crew, catch and town team timer belong to the whole trip. */
#include "editor.h"
#include "core/city_route.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "ui/widgets.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { BOB = 1 << SPONGEBOB, PAT = 1 << PATRICK, GUIDE = 1 << KEVIN, BOTH = BOB | PAT };
static Game game;
static Art art;

static FirstDay opening(void)
{
    Town t;
    FirstDay d;
    day_init(&d);
    d.sectors = 0xffff;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.coins = 200000;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&t,(Object){BAKERY,20,9}) && day_clear(&d,(Cell){26,9},0));
    CHECK(day_build(&d,&t,(Object){MOAI,10,1}) && day_build(&d,&t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&d,&t,(Object){NET_STORE,12,5}));
    d.fishing_done = KEVIN_CATCHES;
    d.fishing_seed = 49;
    d.newcomer_line[0] = LINES_DONE;
    return d;
}

static FirstDay town(void)
{
    FirstDay d = opening();
    Town t;
    CHECK(day_town(&d,&t));
    CHECK(day_build(&d,&t,(Object){FIELDS_SIGN,16,4}) && day_valid(&d));
    CHECK(!day_expedition_start(&d,BOTH) && d.fishing_seed == 49);
    uint8_t bytes[DAY_SAVE_BYTES];
    CHECK(day_encode(&d,bytes) == DAY_IMAGE_BYTES && !memcmp(bytes,"BBEF",4));
    CHECK(day_build(&d,&t,(Object){JELLY_STAND,13,28}) && day_valid(&d));
    return d;
}

static void membership(FirstDay d)
{
    int seed = d.fishing_seed;
    CHECK(!day_expedition_start(NULL,PAT));
    int invalid[] = {0,GUIDE,GUIDE | BOB,BOTH | (1 << DAVE),INT_MIN,INT_MAX};
    for (size_t i = 0; i < sizeof invalid/sizeof *invalid; ++i)
        CHECK(!day_expedition_start(&d,invalid[i]));
    CHECK(!day_fields_start(&d,KEVIN,true) && !day_fish_start(&d,KEVIN,false));
    FirstDay bad = d;
    bad.construction[KEVIN_LOT] = 1;
    CHECK(!day_expedition_start(&bad,PAT));
    bad = d;
    bad.lots[PATRICK_LOT] = (Cell){-1,-1};
    CHECK(!day_expedition_start(&bad,BOTH));
    bad = d;
    bad.visits[SPONGEBOB] = -1;
    CHECK(!day_expedition_start(&bad,BOB) && day_expedition_start(&bad,PAT));
    bad = d;
    CHECK(day_work_start(&bad,KEVIN) && !day_expedition_start(&bad,BOTH));
    CHECK(day_work_start(&d,PATRICK) && !day_expedition_start(&d,BOTH));
    CHECK(d.fishing_seed == seed && day_expedition_start(&d,BOB));
    CHECK(day_working(&d,PATRICK) && day_valid(&d));
    CHECK(!day_work_start(&d,KEVIN) && !day_leash_start(&d,LEASH_JELLY));
    CHECK(!day_fish_start(&d,SPONGEBOB,false) && !day_fields_start(&d,SPONGEBOB,false));
    CHECK(!day_expedition_start(&d,BOB) && d.fishing_seed == seed+2);
}

static void concurrent(FirstDay d, bool away)
{
    CHECK(away ? day_fields_target(&d,SPONGEBOB,false,3) : day_fish_start(&d,SPONGEBOB,false));
    CHECK(!day_expedition_start(&d,BOTH) && day_expedition_start(&d,PAT));
    CHECK(day_trip(&d,SPONGEBOB) == 0 && day_trip(&d,KEVIN) == KEVIN_TRIP &&
          day_trip(&d,PATRICK) == KEVIN_TRIP && day_away(&d,SPONGEBOB) == away && day_valid(&d));
    d.household_rent[KEVIN-FRANK] = 1;
    CHECK(day_step(&d,1) && d.visits[KEVIN] == -1 && day_valid(&d));
    CHECK(day_step(&d,FISH_TICKS-1) && day_valid(&d));
    CHECK(!day_work_start(&d,PATRICK) && !day_work_start(&d,KEVIN));
    CHECK(day_fish_claim(&d,PATRICK,NULL) && !day_fish_claim(&d,KEVIN,NULL));
    CHECK(d.fishing_done == KEVIN_CATCHES+1 && day_trip(&d,SPONGEBOB) == 0);
    if (away) {
        CHECK(d.field_target[0] == 4 && d.trips[0].ticks == FIELDS_TICKS-FISH_TICKS);
        CHECK(fishing_step(&d,FIELDS_TICKS));
    }
    CHECK(day_fish_claim(&d,SPONGEBOB,NULL) && d.fishing_done == KEVIN_CATCHES+2 && day_valid(&d));
}

static void payment(FirstDay d, int guests, int seed, bool rare, bool caught, int who)
{
    d.fishing_seed = seed;
    FirstDay ordinary = d;
    CHECK(day_fish_start(&ordinary,PATRICK,true));
    CHECK(day_expedition_start(&d,guests));
    FishingTrip *t = &d.trips[KEVIN_TRIP];
    CHECK(t->members == (GUIDE | guests) && t->ticks == FISH_TICKS && !t->fields);
    CHECK(t->color == ordinary.trips[1].color && t->caught == ordinary.trips[1].caught &&
          d.fishing_seed == ordinary.fishing_seed && (t->color != JELLY_PINK) == rare && t->caught == caught);
    int jars = (guests == BOTH ? 5 : 4) + (caught ? 2 : 0), xp = guests == BOTH ? 6 : 4;
    CHECK(fish_base(t->members,false).jelly == jars-2*caught && !day_fish_yield(t));
    CHECK(!day_fish_claim(&d,who,NULL));
    day_advance(&d,6*SIM_HZ-1,true);
    CHECK(t->ticks == 20 && !day_fish_claim(&d,KEVIN,NULL));
    CHECK(day_advance(&d,1,true) && day_fish_yield(t) == jars && day_valid(&d));
    for (int i = 0; i < FOOD_COUNT; ++i)
        d.kitchen.stock[i] = day_stock_limit(&d,i);
    d.jelly = INT_MAX-jars+1;
    Payout paid = {11,12,13};
    CHECK(!day_fish_claim(&d,who,&paid) && paid.coins == 11 && d.fishing_done == KEVIN_CATCHES);
    --d.jelly;
    d.kitchen.xp = INT_MAX-xp+1;
    CHECK(!day_fish_claim(&d,who,&paid) && paid.xp == 12 && day_trip(&d,KEVIN) == KEVIN_TRIP);
    --d.kitchen.xp;
    CHECK(day_fish_claim(&d,who,&paid) && paid.xp == xp && paid.jelly == jars && !paid.coins);
    CHECK(d.jelly == INT_MAX && d.kitchen.xp == INT_MAX && d.fishing_done == KEVIN_CATCHES+1);
    CHECK(!day_fish_claim(&d,KEVIN,NULL) && !day_fish_claim(&d,who,NULL));
    for (int i = 0; i < FISHING_SLOTS; ++i) {
        int member = fish_leaders[i];
        CHECK(day_trip(&d,member) < 0 && day_fish_cooldown(&d,member,true,false) == ACTIVITY_COOLDOWN_TICKS);
    }
    CHECK(!day_fish_cooldown(&d,SPONGEBOB,false,false) && !day_fish_cooldown(&d,PATRICK,true,true));
    CHECK(!day_fish_start(&d,SPONGEBOB,true) && !day_expedition_start(&d,BOTH));
    CHECK(day_fields_start(&d,PATRICK,true));
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static void codec(FirstDay d)
{
    uint8_t bytes[DAY_SAVE_BYTES], idle[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    size_t before = day_encode(&d,idle);
    CHECK(before && !memcmp(idle,"BBF1",4) && !memcmp(idle+8,"BBEF",4));
    CHECK(day_expedition_start(&d,BOTH));
    FirstDay back;
    size_t size = day_encode(&d,bytes);
    CHECK(size == before+28 && !memcmp(bytes+size-32,"EXPD",4) && day_decode(&back,bytes,size));
    CHECK(day_encode(&back,after) == size && !memcmp(bytes,after,size));
    CHECK(!day_decode(&back,bytes,size-1));
    const struct { int offset; uint32_t value; } invalid[] = {
        {-8,0}, {-4,15}, {0,0}, {0,GUIDE}, {0,BOTH}, {0,GUIDE|PAT|(1 << REG)},
        {0,UINT32_MAX}, {4,FISH_TICKS+1}, {4,UINT32_MAX}, {8,JELLY_COUNT}, {8,JELLY_PINK}, {12,2},
        {16,1}, {16,SIM_HZ+2}, {16,UINT32_MAX}
    };
    const char *path = "expedition-bad.town1";
    for (size_t i = 0; i < sizeof invalid/sizeof *invalid; ++i) {
        uint8_t bad[DAY_SAVE_BYTES];
        memcpy(bad,bytes,size);
        put32(bad+size-24+invalid[i].offset,invalid[i].value);
        uint32_t hash = 2166136261u;
        for (size_t j = 0; j < size-4; ++j) hash = (hash ^ bad[j])*16777619u;
        put32(bad+size-4,hash);
        back.fishing_seed = 345;
        CHECK(!day_decode(&back,bad,size) && back.fishing_seed == 345);
        FILE *f = fopen(path,"wb");
        CHECK(f && fwrite(bad,1,size,f) == size && !fclose(f));
        City *city = NULL;
        CHECK(!city_slot_load(&city,path,0) && !city && !day_save_slot(&d,path,true));
        f = fopen(path,"rb");
        CHECK(f && fread(after,1,sizeof after,f) == size && !fclose(f) && !memcmp(bad,after,size));
        CHECK(!remove(path));
    }
    FirstDay bad = d;
    bad.trips[0].members = BOB;
    CHECK(!day_valid(&bad));
    bad = d;
    bad.trips[KEVIN_TRIP].fields = 1;
    CHECK(!day_encode(&bad,after));
    bad = d;
    bad.work[KEVIN] = (IndoorJob){WORK_OUTSIDE,1};
    CHECK(!day_valid(&bad));
    bad = d;
    bad.cooldown[COOLDOWN_FISH_PAIR] = 1;
    CHECK(!day_valid(&bad));
    CHECK(fishing_step(&d,FISH_TICKS) && day_fish_claim(&d,SPONGEBOB,NULL));
    CHECK(day_encode(&d,after) == before && day_decode(&back,after,before));
    CHECK(!day_expedition_start(&back,PAT));
    day_advance(&back,6*SIM_HZ-1,true);
    CHECK(!day_fish_start(&back,PATRICK,true));
    CHECK(day_advance(&back,1,true) && day_fish_start(&back,PATRICK,true));
    CHECK(fishing_step(&back,FISH_TICKS) && day_fish_claim(&back,SPONGEBOB,NULL));
    CHECK(!day_expedition_start(&back,BOB) && day_fish_start(&back,SPONGEBOB,false));
}

static void act(ActionType type, int who)
{
    editor_action(&game,(Action){type,who});
}

static void click(ActionType type, int who)
{
    for (int y = 10; y < VIEW_H; y += 14)
        for (int x = 10; x < VIEW_W; x += 14) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type == type && hit.value == who) {
                editor_action(&game,hit);
                return;
            }
        }
    fprintf(stderr,"Missing click %d for %d\n",type,who);
    exit(EXIT_FAILURE);
}

static void load_slot(int slot, const char *path, unsigned seed, unsigned walk)
{
    game_init(&game);
    game.mode = STORY;
    game.town_slot = slot;
    game.walk_seed = walk;
    CHECK(city_slot_load(&game.city,path,seed) && city_attach(game.city,&game.day));
    CHECK(day_town(&game.day,&game.town));
    game.fast = game.day.saved_fast;
    story_camera(&game.camera);
    story_neighbors(&game);
}

static void open_slot(int slot, const char *path)
{
    load_slot(slot,path,123,0);
}

static void resume(const char *path, bool quit)
{
    int slot = game.town_slot;
    game.day.saved_fast = game.fast;
    FirstDay before = game.day;
    act(quit ? ACT_QUIT : ACT_TITLE,0);
    CHECK((quit ? game.quit : game.leave) && city_slot_update(game.city,path));
    city_free(game.city);
    open_slot(slot,path);
    CHECK(!memcmp(before.trips,game.day.trips,sizeof before.trips));
    CHECK(game.day.fishing_done == before.fishing_done && game.day.fishing_seed == before.fishing_seed &&
          game.fast == before.saved_fast && game.day.jelly == before.jelly);
}

static void play(FirstDay d, int slot)
{
    char path[40];
    snprintf(path,sizeof path,"expedition-test.town%d",slot+1);
    remove(path);
    d.saved_at = 1000;
    CHECK(day_save_slot(&d,path,true));
    open_slot(slot,path);
    FirstDay *day = &game.day;
    int seed = day->fishing_seed;
    story_click(&game,day_lot_index(day,NET_LOT));
    click(ACT_FISH_PANEL,KEVIN);
    CHECK(game.fish_guests == BOTH);
    click(ACT_EXPEDITION_GUEST,PATRICK);
    CHECK(game.fish_guests == BOB);
    click(ACT_EXPEDITION_GUEST,SPONGEBOB);
    act(ACT_EXPEDITION_START,KEVIN);
    CHECK(!game.fish_guests && day->fishing_seed == seed);
    resume(path,slot == 0); // No reservation or roll until Start.
    CHECK(game.panel == NO_PANEL && day_trip(day,KEVIN) < 0 && day->fishing_seed == seed);
    Vector2 p = game.walkers[KEVIN].position;
    game.camera.center = project(p.x,p.y);
    act(ACT_RESIDENT,KEVIN);
    click(ACT_FISH_PANEL,KEVIN);
    CHECK(game.fish_guests == BOTH);
    game.meals[PATRICK].left = MEAL_TICKS;
    act(ACT_EXPEDITION_START,KEVIN);
    CHECK(day_trip(day,KEVIN) < 0 && day->fishing_seed == seed);
    click(ACT_EXPEDITION_GUEST,PATRICK);
    act(ACT_EXPEDITION_GUEST,PATRICK);
    CHECK(game.fish_guests == BOB);
    game.meals[PATRICK].left = 0;
    click(ACT_EXPEDITION_GUEST,PATRICK);
    if (slot != 2) click(ACT_EXPEDITION_GUEST,slot ? SPONGEBOB : PATRICK);
    int guests = slot == 0 ? BOB : slot == 1 ? PAT : BOTH;
    CHECK(game.fish_guests == guests);
    act(ACT_SPEED,0);
    CHECK(game.fast && ui_job_eta(&game,FISH_TICKS) == 6*SIM_HZ);
    click(ACT_EXPEDITION_START,KEVIN);
    FishingTrip *t = &day->trips[KEVIN_TRIP];
    CHECK(game.panel == NO_PANEL && game.dirty && t->members == (GUIDE|guests));
    CHECK(t->ticks == FISH_TICKS && t->caught && day->fishing_seed == seed+2);
    resume(path,slot != 0);
    for (int i = 0; i < 2*SIM_HZ; ++i) {
        animate_steps(&game,1);
        day_advance(day,1,game.fast);
    }
    CHECK(game.walkers[KEVIN].trail.ticks == 2*SIM_HZ && ambient_jelly_limit(&game) == TOWN_JELLIES-1);
    for (int i = 0; i < FISHING_SLOTS; ++i) {
        int who = fish_leaders[i];
        if (!(t->members & (1 << who))) continue;
        CHECK(game.walkers[who].phase == FISHING && !ui_activity_available(&game,who));
        Vector2 a = game.walkers[who].position, b = fishing_target(&game,KEVIN_TRIP);
        CHECK(hypotf(a.x-b.x,a.y-b.y) < 8);
    }
    p = game.walkers[KEVIN].position;
    game.camera.center = project(p.x,p.y);
    viewport_fit(640,360);
    click(ACT_FISH_PANEL,KEVIN);
    CHECK(game.panel == FISH_PANEL && game.fisher == KEVIN);
    act(ACT_EXPEDITION_GUEST,SPONGEBOB);
    CHECK(t->members == (GUIDE|guests));
    click(ACT_CLOSE,0);
    int food = day->wishes[KEVIN].food;
    day->kitchen.stock[food] = 1;
    act(ACT_MEAL,food);
    CHECK(game.drag_food == food);
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
        game.camera.zoom = zoom;
        game.camera.center.y = project(p.x,p.y).y-70;
        Rectangle box = meal_cloud_box(&game,KEVIN);
        game.pointer = (Vector2){box.x+box.width/2,box.y+box.height/2};
        Action drop = menus(&game,&art,false);
        CHECK(drop.type == ACT_RESIDENT && drop.value == KEVIN);
    }
    story_drop(&game,menus(&game,&art,false).value);
    CHECK(game.meals[KEVIN].left == MEAL_TICKS && !day->kitchen.stock[food]);
    int jelly = day->jelly, xp = day->kitchen.xp;
    resume(path,slot == 1);
    CHECK(t->ticks == FISH_TICKS-40*SIM_HZ);
    day_elapsed(day,day->saved_at+4*SIM_HZ);
    CHECK(!t->ticks && t->members && day->fishing_done == KEVIN_CATCHES);
    resume(path,slot != 1);
    viewport_fit(1920,1080);
    if (slot == 2) {
        p = game.walkers[KEVIN].position;
        game.camera.center = project(p.x,p.y);
    } else {
        act(ACT_FISH_PANEL,KEVIN);
        viewport_fit(640,360);
    }
    click(ACT_FISH_CLAIM,KEVIN);
    CHECK(!t->members && day->jelly == jelly+(slot == 2 ? 7 : 6) &&
          day->kitchen.xp == xp+(slot == 2 ? 6 : 4) && strstr(game.message,"Kevin"));
    resume(path,slot == 2);
    act(ACT_FISH_CLAIM,KEVIN);
    CHECK(day->fishing_done == KEVIN_CATCHES+1 && day->fishing_seed == seed+2 &&
          day_fish_cooldown(day,KEVIN,true,false) == ACTIVITY_COOLDOWN_TICKS);
    city_free(game.city);
    CHECK(!remove(path));
}

// Leave a rare miss running in one town. Start an ordinary pair in
// another. Returning and claiming via a friend's Fields panel must
// leave the other slot and the uninvited friend's own target alone.
static void switch_towns(FirstDay d)
{
    const char *one = "expedition-switch.town1", *two = "expedition-switch.town2";
    remove(one);
    remove(two);
    d.saved_at = 100;
    d.fishing_seed = 44;
    d.kitchen.stock[BURGER] = day_stock_limit(&d,BURGER);
    CHECK(!day_batch_fits(&d,BURGER) && day_save_slot(&d,one,true));
    d.fishing_seed = 49;
    CHECK(day_save_slot(&d,two,true));
    open_slot(0,one);
    FirstDay *day = &game.day;
    CHECK(day_expedition_start(day,PAT) && day_fields_target(day,SPONGEBOB,false,3));
    CHECK(day->trips[KEVIN_TRIP].color != JELLY_PINK && !day->trips[KEVIN_TRIP].caught);
    act(ACT_SPEED,0);
    day_advance(day,5*SIM_HZ+SIM_HZ/2,game.fast);
    act(ACT_SPEED,0);
    CHECK(!game.fast && day->trips[KEVIN_TRIP].ticks == 10*SIM_HZ);
    CHECK(day->field_finish[KEVIN_TRIP] == SIM_HZ/2+1);
    act(ACT_TITLE,0);
    CHECK(game.leave && city_slot_update(game.city,one));
    city_free(game.city);

    open_slot(1,two);
    CHECK(!game.fish_guests && day->fishing_seed == 49 && day_trip(day,KEVIN) < 0);
    act(ACT_FISH_PANEL,PATRICK);
    click(ACT_FISH_PAIR,PATRICK);
    CHECK(day->trips[1].members == BOTH && day->trips[1].caught);
    act(ACT_TITLE,0);
    CHECK(game.leave && city_slot_update(game.city,two));
    city_free(game.city);

    open_slot(0,one);
    CHECK(!game.fast && day->fishing_seed == 48 && day->field_target[0] == 4);
    CHECK(day->field_finish[KEVIN_TRIP] == SIM_HZ/2+1);
    day_elapsed(day,day->saved_at+10*SIM_HZ-1);
    CHECK(day->field_finish[KEVIN_TRIP] == 1);
    CHECK(day->trips[KEVIN_TRIP].ticks == 1 && !day_fish_claim(day,PATRICK,NULL));
    day_advance(day,1,false);
    CHECK(!day->field_finish[KEVIN_TRIP]);
    CHECK(day->trips[0].ticks == FIELDS_TICKS-FISH_TICKS && day->trips[KEVIN_TRIP].members == (GUIDE|PAT));
    act(ACT_FIELDS,PATRICK);
    CHECK(game.panel == DESTINATION_PANEL && game.fisher == PATRICK);
    click(ACT_FISH_CLAIM,PATRICK);
    act(ACT_FISH_CLAIM,PATRICK);
    CHECK(day_trip(day,KEVIN) < 0 && day_trip(day,PATRICK) < 0 && day_trip(day,SPONGEBOB) == 0);
    CHECK(day->jelly == d.jelly+4 && day->fishing_done == KEVIN_CATCHES+1);
    CHECK(day->field_target[0] == 4 && !day_batch_fits(day,BURGER) && city_slot_update(game.city,one));
    city_free(game.city);

    open_slot(1,two);
    CHECK(day->trips[1].members == BOTH && day->trips[1].ticks == FISH_TICKS && !day->trips[KEVIN_TRIP].members);
    CHECK(day->jelly == d.jelly && day->fishing_done == KEVIN_CATCHES && day->fishing_seed == 51);
    city_free(game.city);
    CHECK(!remove(one) && !remove(two));
}

static bool same_cell(Cell a, Cell b)
{
    return a.x == b.x && a.y == b.y;
}

static void move_site(int index, Cell at)
{
    act(ACT_MOVE,-1);
    story_click(&game,index);
    CHECK(game.tool == PLACE && game.moving == index);
    game.preview.x = at.x;
    game.preview.y = at.y;
    game.preview_flipped = 0;
    game.pinned = true;
    CHECK(preview_result(&game) == PLACE_OK);
    act(ACT_CONFIRM,0);
    Object o = game.town.objects[index];
    CHECK(game.tool == BROWSE && o.x == at.x && o.y == at.y && city_validate_layout(game.city,&game.town));
}

// Legal signed City layout from the expedition review. The western flank
// is empty either way; the third garden closes its only exit to the south.
static const char pocket_path[] = "expedition-pocket.town3";
static void pocket(bool gap)
{
    FirstDay d = opening();
    Town t;
    d.kitchen.xp = passport_xp(REG_LEVEL);
    d.kitchen.coins = 500000;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){JELLY_STAND,0,0}));
    CHECK(day_build(&d,&t,(Object){SALTY_SPITOON,4,0}));
    d.kitchen.coins = 5000000;
    d.saved_at = 20000;
    remove(pocket_path);
    CHECK(day_save_slot(&d,pocket_path,true));
    load_slot(2,pocket_path,85,19);
    for (int y = -1; y >= -2; --y)
        for (int x = 0; x >= -3; --x) {
            CityQuote q;
            CHECK(city_quote(game.city,(Cell){x,y},&q) && city_purchase(game.city,q));
        }
    for (int x = -27; x < 0; ++x)
        for (int y = -18; y < 0; ++y)
            if (city_obstacle(game.city,(Cell){x,y})) {
                CHECK(city_clear(game.city,(Cell){x,y},0));
                game.day.outer_cleared = true;
            }
    move_site(day_lot_index(&game.day,KEVIN_LOT),(Cell){-24,-15});
    move_site(3,(Cell){-22,-10});
    move_site(4,(Cell){-21,-11});
    if (!gap) move_site(5,(Cell){-21,-9});
    move_site(day_lot_index(&game.day,NET_LOT),(Cell){-20,-10});
    CHECK(city_slot_update(game.city,pocket_path));
    city_free(game.city);
}

static void run_ticks(int ticks, int group)
{
    while (ticks) {
        int n = ticks < group ? ticks : group;
        game.clock.ticks += n;
        animate_steps(&game,n);
        day_advance(&game.day,n,game.fast);
        encounter_step(&game,n);
        ticks -= n;
    }
}

typedef struct { Cell landing, finish, after, solo; Vector2 target; } Chase;

static Chase chase(bool gap, int group)
{
    load_slot(2,pocket_path,85,19);
    CHECK(city_validate_layout(game.city,&game.town));
    FirstDay *d = &game.day;
    Walker *guest = &game.walkers[SPONGEBOB];
    Cell leader = game.walkers[KEVIN].cell, flank = {-21,-10};
    CHECK(same_cell(leader,(Cell){-19,-12}) && same_cell(guest->cell,(Cell){14,23}));
    int jelly = d->jelly, xp = d->kitchen.xp;
    story_click(&game,day_lot_index(d,NET_LOT));
    act(ACT_FISH_PANEL,KEVIN);
    act(ACT_EXPEDITION_GUEST,PATRICK);
    act(ACT_SPEED,0);
    act(ACT_EXPEDITION_START,KEVIN);
    CHECK(game.fast && d->trips[KEVIN_TRIP].members == (GUIDE|BOB));
    run_ticks(1,group);
    Chase trace = {.landing=guest->cell};
    CHECK(guest->teleport && same_cell(trace.landing,gap ? flank : (Cell){-22,-11}));
    CityRoute route = city_route_cell(game.city,trace.landing,leader);
    CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count);
    city_route_free(&route);
    run_ticks(6*SIM_HZ-1,group);
    trace.finish = guest->cell;
    CHECK(!same_cell(trace.finish,trace.landing));
    act(ACT_FISH_CLAIM,KEVIN);
    CHECK(d->fishing_done == KEVIN_CATCHES+1 && d->jelly == jelly+6 && d->kitchen.xp == xp+4);
    act(ACT_SPEED,0);
    CHECK(!game.fast);
    // A walker can circle back. Require an excursion too long to fit in
    // a two- or three-cell enclosure at some point during this minute.
    bool escaped = false;
    for (int i = 0; i < 60; ++i) {
        run_ticks(SIM_HZ,group);
        trace.after = guest->cell;
        if (abs(trace.after.x-trace.finish.x)+abs(trace.after.y-trace.finish.y) > 4) escaped = true;
    }
    CHECK(escaped);
    act(ACT_SPEED,0);
    act(ACT_FISH_PANEL,SPONGEBOB);
    act(ACT_FISH_SOLO,SPONGEBOB);
    CHECK(game.fast && d->trips[0].ticks == FISH_TICKS);
    Vector2 start = fishing_target(&game,0);
    run_ticks(4*SIM_HZ,group);
    trace.target = fishing_target(&game,0);
    CHECK(hypotf(trace.target.x-start.x,trace.target.y-start.y) > 1);
    trace.solo = guest->cell;
    CHECK(!same_cell(trace.solo,trace.after));
    run_ticks(2*SIM_HZ,group);
    act(ACT_FISH_CLAIM,SPONGEBOB);
    CHECK(d->fishing_done == KEVIN_CATCHES+2 && d->jelly == jelly+7 && d->kitchen.xp == xp+6);
    city_free(game.city);
    return trace;
}

static void bench(int x, int y)
{
    CHECK(city_add(game.city,(CityRecord){.type=CITY_BUILDING,
        .building={.object={BENCH,x,y},.placement=CITY_PLACED}}));
}

static void enclosures(void)
{
    Walker *guest = &game.walkers[SPONGEBOB];
    for (int length = 2; length <= 3; ++length) {
        load_slot(2,pocket_path,85,19);
        // Extend the empty flank south along the store, then seal the end.
        bench(-22,-9);
        if (length == 3) {
            bench(-22,-8);
            bench(-20,-8);
        }
        bench(-21,-10+length);
        CHECK(day_expedition_start(&game.day,BOTH));
        walk_step(&game,1);
        CHECK(guest->teleport && same_cell(guest->cell,(Cell){-22,-11}));
        CHECK(game.walkers[PATRICK].teleport && same_cell(game.walkers[PATRICK].cell,(Cell){-17,-14}));
        city_free(game.city);
    }

    // Close the only exit during the first stride. The layout change
    // reverses the stride back into the pocket before the next join.
    load_slot(2,pocket_path,85,19);
    CHECK(day_expedition_start(&game.day,BOB));
    walk_step(&game,4);
    CHECK(guest->elapsed && same_cell(guest->route[0],(Cell){-21,-9}));
    move_site(5,(Cell){-21,-9});
    CHECK(guest->elapsed && same_cell(guest->route[0],(Cell){-21,-10}));
    walk_step(&game,1);
    CHECK(guest->teleport && same_cell(guest->cell,(Cell){-22,-11}));
    city_free(game.city);

    // Nothing qualifies when Kevin has only his own occupied cell.
    // Preserve the guest's ordinary stride instead of forcing a transfer.
    load_slot(2,pocket_path,85,19);
    bench(-19,-13);
    bench(-20,-12);
    bench(-19,-11);
    bench(-18,-12);
    walk_step(&game,9);
    Cell before = guest->cell;
    int elapsed = guest->elapsed;
    CHECK(elapsed && day_expedition_start(&game.day,BOB));
    walk_step(&game,1);
    CHECK(!guest->teleport && same_cell(guest->cell,before) && guest->elapsed == elapsed+1);
    city_free(game.city);
}

static void long_detour(void)
{
    load_slot(2,pocket_path,85,19);
    // The first gap is at x=-1, beyond the right edge of Kevin's window.
    for (int x = -27; x < -1; ++x) bench(x,-5);
    game.neighbors[KEVIN] = (Cell){-20,-6};
    walk_reset(&game);
    CHECK(day_expedition_start(&game.day,BOB));
    walk_step(&game,1);
    CHECK(game.walkers[SPONGEBOB].teleport && same_cell(game.walkers[SPONGEBOB].cell,(Cell){-22,-4}));
    city_free(game.city);
}

static void landings(void)
{
    for (int gap = 0; gap <= 1; ++gap) {
        pocket(gap);
        Chase a = chase(gap,1), b = chase(gap,7);
        CHECK(same_cell(a.landing,b.landing) && same_cell(a.finish,b.finish) &&
              same_cell(a.after,b.after) && same_cell(a.solo,b.solo));
        CHECK(a.target.x == b.target.x && a.target.y == b.target.y);
        if (gap) {
            enclosures();
            long_detour();
        }
        CHECK(!remove(pocket_path));
    }
}

int main(void)
{
    FirstDay d = town();
    membership(d);
    concurrent(d,false);
    concurrent(d,true);
    payment(d,BOB,1,false,false,SPONGEBOB);
    payment(d,PAT,44,true,false,KEVIN);
    payment(d,BOTH,49,true,true,PATRICK);
    codec(d);
    for (int slot = 0; slot < SAVE_COUNT; ++slot) play(d,slot);
    switch_towns(d);
    landings();
    return EXIT_SUCCESS;
}
