#include "editor.h"
#include "core/streets.h"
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

static Game game;
static Art art;

static void reset(void)
{
    game_init(&game);
    game.mode = STORY;
    game.fast = true;
    story_camera(&game.camera);
}

static void walkers(void)
{
    game.neighbors[DAVE] = (Cell){22,19};
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[SPONGEBOB] = (Cell){25,10};
    game.meals[KRABS].left = game.meals[SPONGEBOB].left = 3*TRIP_LIMIT;
    walk_reset(&game);
}

static int cinema(void)
{
    int i = day_lot_index(&game.day,CINEMA_LOT);
    CHECK(i >= 0 && i < game.town.count && game.town.objects[i].kind == CINEMA);
    return i;
}

static void reload(void)
{
    const char *path = "cinema-test.town";
    FirstDay before = game.day, *d = &game.day;
    int facing = game.town.flipped[cinema()];
    CHECK(day_valid(d) && day_save(d,path));
    reset();
    CHECK(day_load(d,path) && !remove(path));
    CHECK(day_town(d,&game.town) && game.town.flipped[cinema()] == facing);
    CHECK(d->movie == before.movie && d->movie_done == before.movie_done);
    CHECK(d->movie_cooldown == before.movie_cooldown && d->cooldown[DAVE] == before.cooldown[DAVE]);
    CHECK(d->work[DAVE].phase == before.work[DAVE].phase && d->work[DAVE].ticks == before.work[DAVE].ticks);
    CHECK(d->work_done[DAVE] == before.work_done[DAVE] && d->visits[DAVE] == before.visits[DAVE]);
    CHECK(d->kitchen.coins == before.kitchen.coins && d->kitchen.xp == before.kitchen.xp);
    CHECK(d->jelly == before.jelly && d->dave_rent == before.dave_rent);
    walkers();
}

static void setup(void)
{
    reset();
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t));
    CHECK(day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 5000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,t,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));

    Object o = {CINEMA,10,16};
    CHECK(lot_kinds[CINEMA_LOT] == CINEMA && lot_prices[CINEMA_LOT] == CINEMA_PRICE);
    d->kitchen.xp = 800;
    CHECK(!day_unlocked(d,CINEMA_LOT) && !day_build_facing(d,t,o,true));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}));
    d->kitchen.xp = 799;
    CHECK(!day_unlocked(d,CINEMA_LOT) && !day_build_facing(d,t,o,true));
    d->kitchen.xp = 800;
    CHECK(day_unlocked(d,CINEMA_LOT) && !day_movie_start(d));
    d->kitchen.coins = CINEMA_PRICE-1;
    CHECK(!day_build_facing(d,t,o,true) && d->kitchen.coins == CINEMA_PRICE-1);
    d->kitchen.coins = 2*CINEMA_PRICE;
    // The unturned footprint would overlap the Krusty Krab.
    CHECK(!day_build(d,t,o));
    CHECK(day_build_facing(d,t,o,true) && t->flipped[cinema()]);
    CHECK(town_at(t,footprints,(Cell){11,18}) == cinema());
    CHECK(!day_unlocked(d,CINEMA_LOT) && !day_build(d,t,(Object){CINEMA,23,17}));
    CHECK(d->kitchen.coins == CINEMA_PRICE && day_valid(d));
    walkers();
}

static Action work_button(void)
{
    game.pointer = (Vector2){640,537};
    Ui ui = {.game=&game,.art=&art,.live=true};
    work_panel(&ui);
    return ui.act;
}

static void press(int x, int y, ActionType type)
{
    game.pointer = (Vector2){x,y};
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == type);
    editor_action(&game,hit);
}

static void invitation(void)
{
    setup();
    FirstDay *d = &game.day;
    int residents = day_population(d), xp = d->kitchen.xp;
    editor_action(&game,(Action){ACT_WELCOME_GENE,0});
    CHECK(!day_present(d,GENE));
    story_click(&game,cinema());
    CHECK(game.panel == CINEMA_PANEL);
    press(930,554,ACT_BLOCK); // Patrick has yet to move in.
    press(1122,117,ACT_CLOSE);
    reload();
    CHECK(!day_present(d,GENE) && d->kitchen.xp == xp);
    story_click(&game,cinema());
    d->kitchen.xp = INT_MAX;
    press(390,550,ACT_BLOCK);
    editor_action(&game,(Action){ACT_WELCOME_GENE,0});
    CHECK(day_population(d) == residents && game.panel == CINEMA_PANEL);
    d->kitchen.xp = xp;
    game.dirty = false;
    press(390,550,ACT_WELCOME_GENE);
    CHECK(game.dirty && game.panel == NO_PANEL && !game.arrivals && game.focus_who == GENE);
    CHECK(d->kitchen.xp == xp+10 && day_population(d) == residents+1 && day_valid(d));
    CHECK(game.walkers[GENE].phase == EXIT_HOUSE && !resident_available(&game,GENE));
    walk_step(&game,DOOR_TICKS+CELEBRATION_TICKS);
    CHECK(resident_available(&game,GENE) && day_hungry(d,GENE) && d->wishes[GENE].food == TOAST);
    d->kitchen.stock[TOAST] = 2;
    Vector2 toast = meal_center(&game,TOAST);
    press((int)toast.x,(int)toast.y,ACT_MEAL);
    story_drop(&game,GENE);
    CHECK(game.meals[GENE].left && d->wishes[GENE].served == 1 && d->kitchen.stock[TOAST] == 1);
    story_click(&game,cinema());
    editor_action(&game,(Action){ACT_WELCOME_GENE,0});
    CHECK(game.panel == CINEMA_PANEL && day_population(d) == residents+1);
    press(470,551,ACT_WORK_PANEL);
    CHECK(game.worker == GENE && game.work_return == CINEMA_PANEL);
    CHECK(work_button().type == ACT_BLOCK); // Still eating.
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == CINEMA_PANEL);
    editor_action(&game,(Action){ACT_CLOSE,0});
    walk_step(&game,MEAL_TICKS+CELEBRATION_TICKS);
    story_click(&game,cinema());
    press(260,550,ACT_RESIDENT);
    CHECK(game.panel == NO_PANEL && game.focus_who == GENE);
    editor_action(&game,(Action){ACT_RESIDENT,GENE});
    CHECK(game.activity_open);
    press(game.activity_box.x+100,game.activity_box.y+55,ACT_WORK_PANEL);
    CHECK(game.worker == GENE && game.work_return == NO_PANEL);
    editor_action(&game,(Action){ACT_CLOSE,0});
    story_click(&game,cinema());
    press(470,551,ACT_WORK_PANEL);
    press(640,537,ACT_WORK_START);
    CHECK(game.panel == NO_PANEL && d->work[GENE].phase == WORK_GOING);
    CHECK(day_work_enter(d,GENE));
    CHECK(day_move_facing(d,&game.town,cinema(),(Cell){16,16},3));
    int coins = d->kitchen.coins;
    xp = d->kitchen.xp;
    reload();
    story_neighbors(&game);
    CHECK(day_population(d) == residents+1 && d->kitchen.coins == coins && d->kitchen.xp == xp);
    CHECK(game.town.flipped[cinema()] == 3 && d->wishes[GENE].served == 1 && d->work[GENE].ticks == GENE_JOB_TICKS);
    d->gene_rent = SIM_HZ;
    CHECK(day_step(d,GENE_JOB_TICKS) && d->work[GENE].phase == WORK_READY && !d->gene_rent);
    story_click(&game,cinema());
    press(260,550,ACT_RENT);
    CHECK(d->kitchen.coins == coins+60 && d->kitchen.xp == xp+5 && d->gene_rent == GENE_RENT_TICKS);
    CHECK(d->work[GENE].phase == WORK_READY && game.panel == CINEMA_PANEL);
    press(470,551,ACT_WORK_PANEL);
    press(640,537,ACT_WORK_CLAIM);
    CHECK(game.panel == NO_PANEL && d->work_done[GENE] == 1 && d->cooldown[GENE] == ACTIVITY_COOLDOWN_TICKS);
    CHECK(d->kitchen.coins == coins+125 && d->kitchen.xp == xp+19 && strstr(game.message,gene_review(1)));
    CHECK(strcmp(gene_review(1),gene_review(2)) != 0);
    reload();
    CHECK(!day_welcome_gene(d) && !day_take_rent(d,GENE) && !day_work_claim(d,GENE,NULL));
    CHECK(day_valid(d) && day_population(d) == residents+1 && d->kitchen.coins == coins+125);
}

static void travel(void)
{
    FirstDay *d = &game.day;
    Walker *w = &game.walkers[DAVE];
    IndoorJob *job = &d->work[DAVE];
    story_click(&game,cinema());
    CHECK(game.panel == CINEMA_PANEL && !day_present(d,GENE));
    press(927,321,ACT_MOVIE_PANEL);
    CHECK(game.panel == WORK_PANEL && game.worker == DAVE && game.movie_preview);
    game.meals[DAVE].left = 1;
    CHECK(work_button().type == ACT_BLOCK);
    editor_action(&game,(Action){ACT_MOVIE_START,DAVE});
    CHECK(!d->movie && job->phase == WORK_IDLE);
    game.meals[DAVE].left = 0;
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == CINEMA_PANEL);
    editor_action(&game,(Action){ACT_CLOSE,0});
    editor_action(&game,(Action){ACT_MOVIE_PANEL,DAVE});
    CHECK(game.panel == WORK_PANEL && game.worker == DAVE && game.movie_preview);
    Action start = work_button();
    CHECK(start.type == ACT_MOVIE_START && start.value == DAVE);
    editor_action(&game,start);
    CHECK(game.panel == NO_PANEL && d->movie == 1 && job->phase == WORK_GOING);
    CHECK(!day_movie_start(d) && !day_work_start(d,DAVE) && !day_work_claim(d,DAVE,NULL));
    reload();
    walk_step(&game,4);
    CHECK(w->elapsed && w->position.x < 22 && w->position.y == 19);
    Vector2 p = w->position;
    CHECK(day_move_facing(d,&game.town,cinema(),(Cell){16,16},true));
    walk_layout_changed(&game,CINEMA);
    CHECK(w->position.x == p.x && w->position.y == p.y);
    int entering = 0;
    for (int i = 0; i < TRIP_LIMIT && job->phase == WORK_GOING; ++i) {
        day_step(d,20);
        CHECK(job->phase == WORK_GOING && !job->ticks && !day_away(d,DAVE));
        walk_step(&game,1);
        if (w->phase == ENTER_HOUSE) {
            ++entering;
            if (job->phase == WORK_GOING)
                CHECK(street_at_door_facing(w->cell,game.town.objects[cinema()],true));
        }
    }
    CHECK(entering == DOOR_TICKS && job->phase == WORK_INSIDE && d->movie == 1);
    CHECK(job->ticks == MOVIE_TICKS && MOVIE_TICKS == 45*60*SIM_HZ);
    CHECK(w->at_work && day_away(d,DAVE) && !resident_available(&game,DAVE));
    CHECK(!day_movie_start(d) && !day_work_start(d,DAVE));
    CHECK(w->position.x >= 16 && w->position.x < 18 && w->position.y >= 16 && w->position.y < 19);
}

static void screening(void)
{
    FirstDay *d = &game.day;
    Walker *w = &game.walkers[DAVE];
    IndoorJob *job = &d->work[DAVE];
    int rent = day_rent_left(d,DAVE);
    CHECK(rent > 0 && day_step(d,rent));
    walk_step(&game,SIM_HZ);
    CHECK(!day_rent_left(d,DAVE) && d->visits[DAVE] == -1 && w->at_work);
    CHECK(day_take_rent(d,DAVE) && !day_take_rent(d,DAVE));
    Vector2 turned = w->position;
    CHECK(day_move_facing(d,&game.town,cinema(),(Cell){23,17},false));
    walk_layout_changed(&game,CINEMA);
    CHECK(fabsf(w->position.x-23-(turned.y-16)) < .01f);
    CHECK(fabsf(w->position.y-17-(turned.x-16)) < .01f);
    Vector2 door = w->position;
    reload();
    CHECK(w->at_work && w->position.x == door.x && w->position.y == door.y);
    CHECK(job->phase == WORK_INSIDE && job->ticks == MOVIE_TICKS-rent);
    day_step(d,job->ticks-1);
    CHECK(job->ticks == 1 && !day_work_claim(d,DAVE,NULL));
    CHECK(day_step(d,1) && job->phase == WORK_READY && !job->ticks && d->movie == 1);
    CHECK(!d->movie_done && !d->movie_cooldown && d->visits[DAVE] == -1);
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && w->position.x == door.x && w->position.y == door.y);
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,DAVE) && town_at(&game.town,footprints,w->cell) < 0);
    for (int i = 0; i < TRIP_LIMIT && d->visits[DAVE] < 0; ++i) walk_step(&game,1);
    CHECK(d->visits[DAVE] == VISIT_TICKS && job->phase == WORK_READY);
    CHECK(fabsf(w->position.x-20.8f) < .01f && fabsf(w->position.y-21.04f) < .01f);
    walk_step(&game,VISIT_TICKS+DOOR_TICKS);
    reload();
}

static void collect(void)
{
    FirstDay *d = &game.day;
    CHECK(!day_work_start(d,DAVE) && !day_movie_start(d));
    Payout reward = movie_reward();
    CHECK(reward.coins == 50 && reward.xp == 11 && !reward.jelly);
    FirstDay ready = *d;
    d->kitchen.coins = INT_MAX-49;
    FirstDay full = *d;
    CHECK(!day_work_claim(d,DAVE,NULL) && !memcmp(&full,d,sizeof full));
    *d = ready;
    d->kitchen.xp = INT_MAX-10;
    full = *d;
    CHECK(!day_work_claim(d,DAVE,NULL) && !memcmp(&full,d,sizeof full));
    *d = ready;
    editor_action(&game,(Action){ACT_WORK_CLAIM,DAVE});
    CHECK(d->kitchen.coins == ready.kitchen.coins+50 && d->kitchen.xp == ready.kitchen.xp+11);
    CHECK(d->jelly == ready.jelly && !d->movie && d->movie_done == 1 && !d->work_done[DAVE]);
    CHECK(d->work[DAVE].phase == WORK_IDLE && d->movie_cooldown == ACTIVITY_COOLDOWN_TICKS);
    CHECK(!d->cooldown[DAVE]);
    reload();
    FirstDay claimed = *d;
    editor_action(&game,(Action){ACT_WORK_CLAIM,DAVE});
    CHECK(!day_work_claim(d,DAVE,NULL) && !memcmp(&claimed,d,sizeof claimed));
    day_step(d,ACTIVITY_COOLDOWN_TICKS-1);
    CHECK(d->movie_cooldown == 1 && !day_movie_start(d));
    CHECK(day_work_start(d,DAVE) && d->work[DAVE].phase == WORK_OUTSIDE);
    reload();
    day_step(d,1);
    CHECK(!d->movie_cooldown && !day_movie_start(d));
    CHECK(day_step(d,d->work[DAVE].ticks) && !day_movie_start(d));
    Payout paid;
    CHECK(day_work_claim(d,DAVE,&paid) && !paid.coins && paid.xp == 5 && !paid.jelly);
    CHECK(d->work_done[DAVE] == 1 && d->movie_done == 1 && d->cooldown[DAVE] == ACTIVITY_COOLDOWN_TICKS);
    CHECK(day_movie_start(d) && work_valid(d));
    reload();
}

static void blocked(void)
{
    setup();
    FirstDay *d = &game.day;
    // Two starter plots close both exits from the corner of the owned land.
    CHECK(day_move(d,&game.town,3,(Cell){25,26}));
    CHECK(day_move(d,&game.town,4,(Cell){26,25}));
    game.neighbors[DAVE] = (Cell){26,26};
    CHECK(day_movie_start(d));
    walk_reset(&game);
    d->dave_rent = 1;
    CHECK(day_step(d,1));
    walk_step(&game,TRIP_LIMIT-1);
    CHECK(d->movie && d->work[DAVE].phase == WORK_GOING && d->work[DAVE].ticks == TRIP_LIMIT-1);
    game.dirty = false;
    walk_step(&game,1);
    CHECK(game.dirty && !d->movie && d->work[DAVE].phase == WORK_IDLE);
    CHECK(!d->movie_done && !d->movie_cooldown && !day_work_claim(d,DAVE,NULL));
    CHECK(d->visits[DAVE] == -1 && !day_movie_start(d) && day_valid(d));
}

int main(void)
{
    setup();
    travel();
    screening();
    collect();
    blocked();
    invitation();
    return 0;
}
