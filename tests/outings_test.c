#include "editor.h"
#include "core/daily.h"
#include "core/elapsed.h"
#include "ui/widgets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void setup(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    day_init(d);
    d->kitchen.coins = 5000;
    d->kitchen.xp = 900;
    d->harvests = 63;
    d->lots[PINEAPPLE_LOT] = (Cell){11,21};
    d->lots[DAVE_LOT] = (Cell){16,13};
    d->wishes[DAVE].served = 1;
    d->lots[BAKERY_LOT] = (Cell){20,9};
    d->sectors |= 1<<1;
    CHECK(day_clear(d,(Cell){10,2},0));
    d->lots[CINEMA_LOT] = (Cell){15,16};
    CHECK(!day_outing_start(d,MOVIE_NIGHT));
    d->lots[PATRICK_LOT] = (Cell){15,21};
    CHECK(!day_outing_start(d,MARS_TRIP));
    d->lots[ROCKET_LOT] = (Cell){20,20};
    CHECK(day_valid(d) && day_town(d,&game.town));
    story_neighbors(&game);
}

static void reload(void)
{
    const char *path = "outings-test.town";
    FirstDay *d = &game.day, before = *d;
    CHECK(day_save(d,path));
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    CHECK(day_load(d,path) && !remove(path));
    CHECK(!memcmp(&d->outing,&before.outing,sizeof d->outing));
    CHECK(d->daily.date == before.daily.date && d->movie == before.movie);
    CHECK(d->kitchen.coins == before.kitchen.coins && d->kitchen.xp == before.kitchen.xp);
    CHECK(d->jelly == before.jelly && day_town(d,&game.town));
    story_neighbors(&game);
}

static Action hit(float x, float y)
{
    game.pointer = (Vector2){x,y};
    return menus(&game,&art,false);
}

static Action map_action(ActionType type)
{
    for (int y = 130; y < 548; y += 16) {
        for (int x = 160; x < VIEW_W; x += 16) {
            game.pointer = (Vector2){x,y};
            Ui ui = {.game=&game,.art=&art,.live=true};
            activity_hud(&ui);
            if (ui.act.type == type) return ui.act;
        }
    }
    CHECK(0);
    return (Action){0};
}

static void preview(int who)
{
    editor_action(&game,(Action){ACT_RESIDENT,who});
    CHECK(game.activity_open);
    Rectangle box = game.activity_box;
    for (int y = box.y; y < box.y+box.height; y += 6) {
        Action button = hit(box.x+box.width/2,y);
        if (button.type != ACT_OUTING_PANEL) continue;
        editor_action(&game,button);
        CHECK(game.panel == OUTING_PANEL && !game.day.outing.kind);
        return;
    }
    CHECK(0);
}

static void travel(int kind)
{
    setup();
    FirstDay *d = &game.day;
    int lot = outing_defs[kind].lot;
    int duration = (kind == MOVIE_NIGHT ? 45 : 30)*60*SIM_HZ;
    int x = kind == MOVIE_NIGHT ? 436 : 844;
    preview(kind == MOVIE_NIGHT ? PATRICK : SPONGEBOB);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(!day_working(d,SPONGEBOB) && !day_working(d,PATRICK));
    editor_action(&game,(Action){ACT_OUTING_START,kind});
    CHECK(!d->outing.kind);
    preview(kind == MOVIE_NIGHT ? SPONGEBOB : PATRICK);
    game.meals[PATRICK].left = 10;
    CHECK(hit(x,555).type == ACT_BLOCK);
    editor_action(&game,(Action){ACT_OUTING_START,kind});
    CHECK(!d->outing.kind);
    game.meals[PATRICK].left = 0;
    Action button = hit(x,555);
    CHECK(button.type == ACT_OUTING_START && button.value == kind);
    editor_action(&game,button);
    CHECK(game.panel == NO_PANEL && game.dirty && d->outing.ticks == duration);
    CHECK(day_working(d,SPONGEBOB) && day_working(d,PATRICK));
    CHECK(!day_leash_start(d,LEASH_GARY) && !day_work_start(d,PATRICK));
    CHECK(!day_outing_claim(d,kind,NULL));
    reload();
    walk_step(&game,8);
    int index = day_lot_index(d,lot);
    CHECK(day_move_facing(d,&game.town,index,(Cell){23,21},1));
    story_layout_changed(&game,lot_kinds[lot]);
    for (int i = 0; i < TRIP_LIMIT*2 && !d->outing.inside; ++i) {
        walk_step(&game,1);
        for (int who = 0; who < RESIDENT_COUNT; ++who) {
            Walker *w = &game.walkers[who];
            if ((OUTING_PAIR & resident_bit(who)) && w->phase == ENTER_HOUSE && !w->teleport && !w->at_work)
                CHECK(w->cell.x >= 23 && w->cell.y >= 21);
        }
    }
    CHECK(d->outing.inside == (1<<SPONGEBOB) || d->outing.inside == (1<<PATRICK));
    reload();
    CHECK(day_away(d,SPONGEBOB) != day_away(d,PATRICK));
    editor_action(&game,map_action(ACT_OUTING_PANEL));
    CHECK(game.panel == OUTING_PANEL && hit(x,555).type == ACT_FIND);
    editor_action(&game,hit(x,555));
    CHECK(game.panel == NO_PANEL && game.find_index == index);
    d->saved_at = 100;
    d->saved_fast = true;
    day_elapsed(d,100+duration);
    CHECK(d->outing.ticks == duration && d->visits[SPONGEBOB] < 0);
    for (int i = 0; i < TRIP_LIMIT*2 && d->outing.inside != OUTING_PAIR; ++i) walk_step(&game,1);
    CHECK(d->outing.inside == OUTING_PAIR && d->outing.ticks == duration);
    if (kind == MARS_TRIP) CHECK(!day_store_decor(d,&game.town,ROCKET_LOT));
    CHECK(!resident_available(&game,PATRICK) && !resident_available(&game,SPONGEBOB));
    Cell back = kind == MOVIE_NIGHT ? (Cell){15,16} : (Cell){20,20};
    CHECK(day_move_facing(d,&game.town,index,back,0));
    story_layout_changed(&game,lot_kinds[lot]);
    Vector2 door = building_door(game.town.objects[index],game.town.flipped[index]);
    CHECK(door.x >= back.x && door.y >= back.y);
    day_advance(d,5,true);
    CHECK(d->outing.ticks == duration-100);
    reload();
    day_elapsed(d,d->saved_at+d->outing.ticks/20-1);
    CHECK(d->outing.ticks == 20 && !day_outing_claim(d,kind,NULL));
    day_step(d,19);
    CHECK(d->outing.ticks == 1 && day_step(d,1));
    CHECK(!d->outing.ticks && !day_working(d,PATRICK) && !day_working(d,SPONGEBOB));
    if (kind == MARS_TRIP) CHECK(!day_can_store(d,ROCKET_LOT));
    int coins = d->kitchen.coins, xp = d->kitchen.xp, jelly = d->jelly;
    CHECK(!day_outing_claim(d,kind == MOVIE_NIGHT ? MARS_TRIP : MOVIE_NIGHT,NULL));
    d->kitchen.coins = INT_MAX;
    CHECK(!day_outing_claim(d,kind,NULL) && d->outing.kind == kind);
    d->kitchen.coins = coins;
    // Collect before the next walking tick: both still exit by the moved venue.
    Action reward = map_action(ACT_OUTING_CLAIM);
    CHECK(reward.value == kind);
    editor_action(&game,reward);
    if (kind == MARS_TRIP) CHECK(!can_store_decor(&game,ROCKET_LOT));
    walk_step(&game,1);
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (!(OUTING_PAIR & resident_bit(who))) continue;
        Walker *w = &game.walkers[who];
        CHECK(w->phase == EXIT_HOUSE && w->position.x == door.x && w->position.y == door.y);
    }
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,PATRICK) && resident_available(&game,SPONGEBOB));
    CHECK(!d->outing.kind && d->outing.done[kind-1] == 1 && !d->movie_done);
    CHECK(d->outing.cooldown[kind-1] == ACTIVITY_COOLDOWN_TICKS);
    CHECK(d->kitchen.coins == coins+(kind == MOVIE_NIGHT ? 120 : 100));
    CHECK(d->kitchen.xp == xp+(kind == MOVIE_NIGHT ? 27 : 25) && d->jelly == jelly+1);
    if (kind == MARS_TRIP) {
        CHECK(can_store_decor(&game,ROCKET_LOT) && day_store_decor(d,&game.town,ROCKET_LOT));
        CHECK(day_valid(d) && !day_built(d,ROCKET_LOT));
    }
    reload();
    CHECK(!day_outing_claim(d,kind,NULL));
    day_advance(d,6*SIM_HZ-1,true);
    CHECK(d->outing.cooldown[kind-1] == 20);
    day_advance(d,1,true);
    CHECK(!d->outing.cooldown[kind-1]);
    if (kind == MARS_TRIP) {
        CHECK(!day_outing_start(d,MARS_TRIP));
        editor_action(&game,(Action){ACT_OUTING_PANEL,0});
        CHECK(hit(844,555).type == ACT_RESTORE_DECOR);
        editor_action(&game,hit(844,555));
        CHECK(game.restore_lot == ROCKET_LOT);
        game.preview = (Object){ROCKET,back.x,back.y};
        game.pinned = true;
        editor_action(&game,(Action){ACT_CONFIRM,0});
        CHECK(day_built(d,ROCKET_LOT) && d->kitchen.coins == coins+100 && d->outing.done[1] == 1);
    }
}

static void concurrent(void)
{
    setup();
    FirstDay *d = &game.day;
    CHECK(day_daily_claim(d,20261216,NULL));
    reload(); // An older BBE1 town can start either activity.
    CHECK(day_movie_start(d) && day_outing_start(d,MOVIE_NIGHT));
    CHECK(day_work_enter(d,DAVE) && day_outing_enter(d,PATRICK));
    CHECK(!day_outing_enter(d,PATRICK) && !day_outing_enter(d,DAVE));
    FirstDay broken = *d;
    broken.outing.ticks--;
    CHECK(!day_valid(&broken));
    broken = *d;
    broken.outing.inside |= 1<<DAVE;
    CHECK(!day_valid(&broken));
    broken = *d;
    broken.leash = (LeashJob){.kind=LEASH_GARY,.ticks=1};
    CHECK(!day_valid(&broken));
    CHECK(day_outing_enter(d,SPONGEBOB));
    d->outing.ticks = 1;
    CHECK(day_step(d,1));
    reload();
    CHECK(!day_outing_start(d,MARS_TRIP));
    editor_action(&game,(Action){ACT_OUTING_PANEL,0});
    Action claim = hit(436,555);
    CHECK(claim.type == ACT_OUTING_CLAIM && claim.value == MOVIE_NIGHT);
    editor_action(&game,claim);
    editor_action(&game,claim);
    CHECK(d->outing.done[0] == 1 && d->movie && d->work[DAVE].ticks == MOVIE_TICKS-1);
    CHECK(!day_outing_start(d,MOVIE_NIGHT) && day_outing_start(d,MARS_TRIP));
    reload();
    CHECK(d->outing.cooldown[0] && !d->outing.cooldown[1] && !d->movie_cooldown);
}

static void shared_entrance(void)
{
    setup();
    FirstDay *d = &game.day;
    story_click(&game,day_lot_index(d,ROCKET_LOT));
    CHECK(game.panel == DECOR_PANEL && hit(800,410).type == ACT_OUTING_PANEL);
    editor_action(&game,hit(800,410));
    CHECK(game.panel == OUTING_PANEL && hit(844,555).type == ACT_OUTING_START);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == DECOR_PANEL);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(day_movie_start(d) && day_work_enter(d,DAVE));
    story_click(&game,day_lot_index(d,CINEMA_LOT));
    CHECK(game.panel == CINEMA_PANEL && hit(800,540).type == ACT_OUTING_PANEL);
    editor_action(&game,hit(800,540));
    CHECK(game.panel == OUTING_PANEL);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == CINEMA_PANEL);
    editor_action(&game,hit(920,320));
    CHECK(game.panel == WORK_PANEL && hit(800,540).type == ACT_OUTING_PANEL);
    editor_action(&game,hit(800,540));
    editor_action(&game,hit(436,555));
    CHECK(d->outing.kind == MOVIE_NIGHT);
    game.neighbors[DAVE] = (Cell){17,18}; // Dave's reserved spot near the marquee.
    walk_reset(&game);
    for (int i = 0; i < TRIP_LIMIT*2 && d->outing.inside != OUTING_PAIR; ++i) walk_step(&game,1);
    CHECK(d->outing.inside == OUTING_PAIR && day_away(d,DAVE));
    CHECK(day_valid(d));
}

static void conflicts(void)
{
    setup();
    FirstDay d = game.day;
    Town town;
    d.sectors |= 1<<2;
    d.lots[SQUIDWARD_LOT] = (Cell){13,4};
    CHECK(day_build(&d,&town,(Object){NET_STORE,10,9}));
    d.fishing_done = 1;
    d.lots[FIELDS_LOT] = (Cell){16,5};
    d.lots[TICKI_LOT] = (Cell){16,6};
    d.lots[LAGOON_LOT] = (Cell){16,7};
    d.lots[SANDY_LOT] = (Cell){17,4};
    d.lots[SCHOOL_LOT] = (Cell){20,1};
    d.lots[PUFF_LOT] = (Cell){24,1};
    CHECK(day_valid(&d));
    FirstDay b = d;
    CHECK(day_leash_start(&b,LEASH_GARY) && !day_outing_start(&b,MARS_TRIP));
    b = d;
    CHECK(day_spar_start(&b) && !day_outing_start(&b,MOVIE_NIGHT));
    b = d;
    CHECK(day_fish_start(&b,PATRICK,false) && !day_outing_start(&b,MARS_TRIP));
    b = d;
    CHECK(day_school_start(&b,DRIVING,0) && !day_outing_start(&b,MARS_TRIP));
    b = d;
    CHECK(day_lagoon_visit(&b,PATRICK) && !day_outing_start(&b,MARS_TRIP));
    b = d;
    CHECK(day_tiki_visit(&b) && !day_outing_start(&b,MOVIE_NIGHT));
    b = d;
    b.visits[SPONGEBOB] = -1;
    CHECK(!day_outing_start(&b,MOVIE_NIGHT));
    CHECK(day_outing_start(&d,MOVIE_NIGHT));
    CHECK(!day_spar_start(&d) && !day_fish_start(&d,PATRICK,false));
    CHECK(!day_tiki_visit(&d) && !day_school_start(&d,DRIVING,0));
    CHECK(!day_lagoon_visit(&d,PATRICK) && !day_fields_start(&d,SPONGEBOB,true));
    CHECK(day_valid(&d));
}

static void gates(void)
{
    setup();
    FirstDay *d = &game.day;
    d->lots[ROCKET_LOT] = (Cell){-1,-1};
    d->construction[CINEMA_LOT] = 5;
    CHECK(day_town(d,&game.town));
    preview(PATRICK);
    CHECK(hit(436,555).type == ACT_FIND && hit(844,555).type == ACT_LOT);
    editor_action(&game,(Action){ACT_OUTING_START,MOVIE_NIGHT});
    CHECK(!d->outing.kind && !day_outing_start(d,MARS_TRIP));
    editor_action(&game,hit(844,555));
    CHECK(game.tool == PLACE && game.preview.kind == ROCKET && game.moving == -1);
    CHECK(day_send_builder(d,CINEMA_LOT));
    CHECK(day_build(d,&game.town,(Object){ROCKET,20,20}));
    CHECK(!day_outing_start(d,MARS_TRIP));
    CHECK(day_build_step(d,5) && day_work_start(d,PATRICK));
    CHECK(!day_outing_start(d,MOVIE_NIGHT));
    CHECK(day_work_enter(d,PATRICK) && day_step(d,work_duration(PATRICK)));
    CHECK(!day_outing_start(d,MARS_TRIP) && day_work_claim(d,PATRICK,NULL));
    CHECK(day_outing_start(d,MARS_TRIP)); // Solo cooldown only.
    d->kitchen.stock[BURGER] = 2;
    CHECK(day_deliver(d,PATRICK,0,NULL));
    CHECK(day_outing_enter(d,SPONGEBOB));
    d->kitchen.stock[SALAD] = 1;
    CHECK(!day_deliver(d,SPONGEBOB,0,NULL) && !day_moment_ready(d,SPONGEBOB,0));
    CHECK(day_valid(d));
}

static void blocked(void)
{
    setup();
    FirstDay *d = &game.day;
    CHECK(day_move(d,&game.town,3,(Cell){25,26}));
    CHECK(day_move(d,&game.town,4,(Cell){26,25}));
    game.neighbors[PATRICK] = (Cell){26,26};
    CHECK(day_outing_start(d,MARS_TRIP) && day_outing_enter(d,SPONGEBOB));
    walk_reset(&game);
    walk_step(&game,TRIP_LIMIT+DOOR_TICKS+1);
    CHECK(!d->outing.kind && !d->outing.inside && !d->outing.cooldown[1]);
    CHECK(day_valid(d) && !day_outing_claim(d,MARS_TRIP,NULL));
    CHECK(resident_available(&game,PATRICK) && resident_available(&game,SPONGEBOB));
}

int main(void)
{
    travel(MOVIE_NIGHT);
    travel(MARS_TRIP);
    concurrent();
    shared_entrance();
    conflicts();
    gates();
    blocked();
    return 0;
}
