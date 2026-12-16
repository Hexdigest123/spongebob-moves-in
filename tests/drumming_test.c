/* HEX-336: Plankton commutes to the Chum Bucket, then performs outside. */
#include "editor.h"
#include "core/streets.h"
#include "ui/widgets.h"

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
    story_camera(&game.camera);
}

static void reload(const char *version)
{
    const char *path = "drumming-test.town";
    FirstDay before = game.day, *d = &game.day;
    CHECK(work_valid(d) && day_valid(d) && day_save(d,path));
    FILE *file = fopen(path,"rb");
    char magic[4];
    CHECK(file && fread(magic,1,sizeof magic,file) == sizeof magic && !fclose(file));
    CHECK(!memcmp(magic,version,sizeof magic));
    reset();
    CHECK(day_load(d,path) && !remove(path));
    CHECK(day_valid(d) && day_town(d,&game.town));
    CHECK(d->lot_flips == before.lot_flips && d->karen_line == before.karen_line);
    CHECK(d->kitchen.coins == before.kitchen.coins && d->kitchen.xp == before.kitchen.xp);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        CHECK(d->work[i].phase == before.work[i].phase && d->work[i].ticks == before.work[i].ticks);
        CHECK(d->work_done[i] == before.work_done[i] && d->cooldown[i] == before.cooldown[i]);
    }
    story_neighbors(&game);
}

static void setup(bool flipped)
{
    reset();
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t));
    CHECK(day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->kitchen.coins = 5000;
    d->harvests = 63;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,t,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}));
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(d,t,(Object){MOAI,10,1}));
    CHECK(day_build(d,t,(Object){NET_STORE,10,5}));
    CHECK(day_unlocked(d,CHUM_LOT) && !day_work_unlocked(d,PLANKTON));
    editor_action(&game,(Action){ACT_WORK_PANEL,PLANKTON});
    CHECK(game.panel == NO_PANEL && !day_work_start(d,PLANKTON));
    FirstDay invalid = *d;
    invalid.work[PLANKTON].phase = WORK_GOING;
    CHECK(!work_valid(&invalid));

    CHECK(day_build_facing(d,t,(Object){CHUM_BUCKET,13,5},flipped));
    CHECK(day_work_unlocked(d,PLANKTON));
    d->karen_line = 1; // Pending move-in conversation, normally set by the editor.
    reload("BBDH");
    d->karen_line = 0;
    d->kitchen.xp = 800; // Keep level rewards separate from the two payouts.
    reload("BBDG");
}

static Action hit(void (*panel)(Ui *), float x, float y)
{
    game.pointer = (Vector2){x,y};
    Ui ui = {.game=&game,.art=&art,.live=true};
    panel(&ui);
    return ui.act;
}

static void commute(void)
{
    FirstDay *d = &game.day;
    IndoorJob *job = &d->work[PLANKTON];
    Walker *w = &game.walkers[PLANKTON];
    game.neighbors[PLANKTON] = (Cell){18,16};
    walk_reset(&game);
    game.camera.center = project(w->position.x,w->position.y);
    Rectangle b = resident_box(&game,PLANKTON);
    Action click = hit(wish_markers,b.x+b.width/2,b.y+b.height/2);
    CHECK(click.type == ACT_RESIDENT && click.value == PLANKTON);
    editor_action(&game,click);
    CHECK(game.activity_open && game.focus_who == PLANKTON);
    b = game.activity_box;
    Action work = hit(activity_hud,b.x+b.width/2,b.y+57);
    Action chat = hit(activity_hud,b.x+b.width/2,b.y+111);
    CHECK(work.type == ACT_WORK_PANEL && work.value == PLANKTON);
    CHECK(chat.type == ACT_KAREN && chat.value == PLANKTON);
    editor_action(&game,work);
    CHECK(game.panel == WORK_PANEL && game.worker == PLANKTON);
    Action start = hit(work_panel,640,537);
    CHECK(start.type == ACT_WORK_START && start.value == PLANKTON);
    editor_action(&game,start);
    CHECK(game.panel == NO_PANEL && job->phase == WORK_GOING && !job->ticks);
    CHECK(!day_work_start(d,PLANKTON) && !day_work_claim(d,PLANKTON,NULL));
    walk_step(&game,5);
    CHECK(w->position.x != 18 || w->position.y != 16);
    day_step(d,120*SIM_HZ);
    CHECK(job->phase == WORK_GOING && !job->ticks);
    reload("BBDI");
    for (int i = 0; i < TRIP_LIMIT && job->phase == WORK_GOING; ++i)
        walk_step(&game,1);
    CHECK(job->phase == WORK_OUTSIDE && job->ticks == DRUM_TICKS);
    int index = day_lot_index(d,CHUM_LOT);
    CHECK(index >= 0 && street_at_door_facing(w->cell,game.town.objects[index],game.town.flipped[index]));
    CHECK(work_duration(PLANKTON) == DRUM_TICKS && DRUM_TICKS == 14400*SIM_HZ);
    CHECK(!day_work_start(d,PLANKTON) && !day_work_enter(d,PLANKTON));
    FirstDay invalid = *d;
    invalid.work[PLANKTON].phase = WORK_INSIDE;
    CHECK(!work_valid(&invalid));
    invalid.work[PLANKTON] = (IndoorJob){WORK_OUTSIDE,DRUM_TICKS+1};
    CHECK(!work_valid(&invalid));
}

static void march(void)
{
    FirstDay *d = &game.day;
    Cell shop = d->lots[CHUM_LOT];
    Walker *w = &game.walkers[PLANKTON];
    int ticks = d->work[PLANKTON].ticks;
    float distance = 0;
    for (int i = 0; i < 10*SIM_HZ; ++i) {
        Vector2 p = w->position;
        animate_steps(&game,1);
        distance += hypotf(w->position.x-p.x,w->position.y-p.y);
        CHECK(w->position.x >= shop.x-1 && w->position.x <= shop.x+3);
        CHECK(w->position.y >= shop.y-1 && w->position.y <= shop.y+3);
        CHECK(town_at(&game.town,footprints,w->cell) < 0);
        CHECK(resident_available(&game,PLANKTON) && !day_away(d,PLANKTON));
    }
    CHECK(distance > 1 && d->work[PLANKTON].ticks == ticks);
}

static void duet(bool flipped)
{
    FirstDay *d = &game.day;
    IndoorJob *job = &d->work[PLANKTON];
    CHECK(day_work_start(d,SQUIDWARD));
    CHECK(d->work[SQUIDWARD].phase == WORK_OUTSIDE && work_valid(d));
    march();
    day_step(d,37*SIM_HZ);
    CHECK(job->ticks == DRUM_TICKS-37*SIM_HZ && d->work[SQUIDWARD].ticks == 263*SIM_HZ);
    int index = day_lot_index(d,CHUM_LOT);
    CHECK(index >= 0 && game.town.flipped[index] == flipped);
    CHECK(day_move_facing(d,&game.town,index,(Cell){16,17},!flipped));
    story_layout_changed(&game,CHUM_BUCKET);
    CHECK(job->phase == WORK_OUTSIDE && job->ticks == DRUM_TICKS-37*SIM_HZ);
    march();
    reload("BBDI");
    march();
    CHECK(day_step(d,d->work[SQUIDWARD].ticks));
    Payout paid;
    CHECK(day_work_claim(d,SQUIDWARD,&paid) && paid.coins == 11 && paid.xp == 5);
    CHECK(job->phase == WORK_OUTSIDE && job->ticks == DRUM_TICKS-300*SIM_HZ);
    CHECK(!d->cooldown[PLANKTON] && !d->work_done[PLANKTON]);
    day_step(d,job->ticks-1);
    CHECK(job->ticks == 1 && !day_work_claim(d,PLANKTON,NULL));
    CHECK(day_step(d,1) && job->phase == WORK_READY && !job->ticks);
    CHECK(!day_work_start(d,PLANKTON));
    reload("BBDI");
}

static void collect(void)
{
    FirstDay *d = &game.day;
    int coins = d->kitchen.coins, xp = d->kitchen.xp, jelly = d->jelly;
    editor_action(&game,(Action){ACT_WORK_CLAIM,PLANKTON});
    CHECK(d->kitchen.coins == coins+65 && d->kitchen.xp == xp+14 && d->jelly == jelly);
    CHECK(d->work[PLANKTON].phase == WORK_IDLE && d->work_done[PLANKTON] == 1);
    CHECK(day_work_cooldown(d,PLANKTON,false) == 120*SIM_HZ && !d->cooldown[SQUIDWARD]);
    day_step(d,17*SIM_HZ);
    reload("BBDI");
    CHECK(!day_work_claim(d,PLANKTON,NULL) && !day_work_start(d,PLANKTON));
    CHECK(d->kitchen.coins == coins+65 && d->kitchen.xp == xp+14);
    day_step(d,103*SIM_HZ-1);
    CHECK(d->cooldown[PLANKTON] == 1 && !day_work_start(d,PLANKTON));
    day_step(d,1);
    CHECK(day_work_start(d,PLANKTON) && d->work[PLANKTON].phase == WORK_GOING);
}

static void rear_march(void)
{
    setup(false);
    FirstDay *d = &game.day;
    int index = day_lot_index(d,CHUM_LOT);
    CHECK(day_work_start(d,PLANKTON));
    for (int facing = 2; facing <= 3; ++facing) {
        CHECK(day_move_facing(d,&game.town,index,(Cell){14,6},facing));
        if (facing == 2) {
            // A road touching the wrong side must not start the parade.
            game.neighbors[PLANKTON] = (Cell){16,6};
            game.town.paths[6][16] = true;
            walk_reset(&game);
            walk_step(&game,1);
            CHECK(d->work[PLANKTON].phase == WORK_GOING);
            for (int i = 0; i < TRIP_LIMIT && d->work[PLANKTON].phase == WORK_GOING; ++i)
                walk_step(&game,1);
            CHECK(d->work[PLANKTON].phase == WORK_OUTSIDE);
        } else walk_layout_changed(&game,CHUM_BUCKET);
        Walker *w = &game.walkers[PLANKTON];
        CHECK(street_at_entrance(w->cell,game.town.objects[index],facing));
        Cell start = w->cell;
        bool moved = false;
        for (int tick = 0; tick < 5*SIM_HZ; ++tick) {
            walk_step(&game,1);
            CHECK(facing == 2 ? w->cell.x == 13 : w->cell.y == 5);
            if (w->cell.x != start.x || w->cell.y != start.y) moved = true;
        }
        CHECK(moved);
    }
}

int main(void)
{
    for (int flip = 0; flip < 2; ++flip) {
        setup(flip);
        commute();
        duet(flip);
        collect();
    }
    rear_march();
    return 0;
}
