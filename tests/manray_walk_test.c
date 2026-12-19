#include "game.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/streets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;

static void reset_walkers(void)
{
    game = (Game){.day=game.day,.mode=STORY,.panel=JAIL_PANEL,.drag_food=-1,.walk_seed=145};
    camera_home(&game.camera);
    CHECK(day_valid(&game.day) && day_town(&game.day,&game.town));
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[SPONGEBOB] = (Cell){10,14};
    game.neighbors[DAVE] = (Cell){10,19};
    game.neighbors[MAN_RAY] = (Cell){12,19};
    walk_reset(&game);
    for (int i = KRABS; i <= DAVE; ++i) game.walkers[i].rest = 3*TRIP_LIMIT;
}

static void reload(void)
{
    const char *path = "manray-walk-test.town";
    CHECK(day_save(&game.day,path));
    day_init(&game.day);
    CHECK(day_load(&game.day,path) && !remove(path));
    reset_walkers();
}

static void move_jail(Cell origin, int facing)
{
    int index = day_lot_index(&game.day,JAIL_LOT);
    CHECK(day_move_facing(&game.day,&game.town,index,origin,facing));
    walk_layout_changed(&game,JAIL);
}

static Vector2 entrance(int facing)
{
    // Double-door sill (580,532) in the 654x574 frame, turned about the 4x4 lot.
    static const Vector2 offset[] = {{4.063f,1.355f},{1.355f,4.063f},
                                     {-1.063f,1.645f},{1.645f,-1.063f}};
    int index = day_lot_index(&game.day,JAIL_LOT);
    Object jail = game.town.objects[index];
    CHECK(jail.kind == JAIL && game.town.flipped[index] == facing);
    Vector2 door = building_door(jail,facing);
    CHECK(fabsf(door.x-jail.x-offset[facing].x) < .01f);
    CHECK(fabsf(door.y-jail.y-offset[facing].y) < .01f);
    return door;
}

static void at_door(int facing)
{
    Vector2 door = entrance(facing), p = game.walkers[MAN_RAY].position;
    CHECK(p.x == door.x && p.y == door.y && !resident_available(&game,MAN_RAY));
}

static void step_out(int facing)
{
    Walker *w = &game.walkers[MAN_RAY];
    CHECK(w->phase == EXIT_HOUSE && !w->doorway && !w->at_work);
    at_door(facing);
    Object jail = game.town.objects[day_lot_index(&game.day,JAIL_LOT)];
    CHECK(street_at_entrance(w->cell,jail,facing) && town_at(&game.town,footprints,w->cell) < 0);
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,MAN_RAY) && w->phase == STROLL);
    CHECK(w->position.x == w->cell.x && w->position.y == w->cell.y);
}

static void open_jail(int facing)
{
    FirstDay *d = &game.day;
    day_init(d);
    d->kitchen.xp = passport_xp(JAIL_LEVEL);
    d->kitchen.coins = JAIL_PRICE;
    d->harvests = 63;
    d->lots[PINEAPPLE_LOT] = (Cell){10,12};
    d->lots[DAVE_LOT] = (Cell){16,13};
    d->wishes[DAVE].served = 1;
    d->lots[BAKERY_LOT] = (Cell){20,9};
    CHECK(day_home_lot(MAN_RAY) == JAIL_LOT && day_tenant(JAIL_LOT) == MAN_RAY);
    CHECK(day_town(d,&game.town) && day_begin_build(d,&game.town,(Object){JAIL,20,21},facing));
    reset_walkers();
    CHECK(!day_present(d,MAN_RAY) && !game.walkers[MAN_RAY].random && !day_work_start(d,MAN_RAY));
    CHECK(day_build_step(d,build_ticks(JAIL_LOT)) == (UINT64_C(1)<<JAIL_LOT));
    CHECK(day_present(d,MAN_RAY) && day_rent_left(d,MAN_RAY) == MAN_RAY_RENT_TICKS);
    walk_layout_changed(&game,JAIL);
    walk_home_arrival(&game,MAN_RAY);
    CHECK(game.walkers[MAN_RAY].arriving);
    step_out(facing);
    CHECK(!game.walkers[MAN_RAY].arriving && game.celebration_left[MAN_RAY] == CELEBRATION_TICKS);
    CHECK(resident_foreground(&game,MAN_RAY));
    walk_step(&game,CELEBRATION_TICKS);
}

static void stroll(void)
{
    open_jail(0);
    Walker *w = &game.walkers[MAN_RAY];
    Rectangle box = resident_box(&game,MAN_RAY);
    Vector2 foot = cell_screen(game.camera,w->cell.x,w->cell.y);
    CHECK(box.width == 82 && box.height == 94);
    CHECK(fabsf(box.x+box.width/2-foot.x) < .01f && fabsf(box.y+box.height-foot.y) < .01f);
    game.panel = NO_PANEL;
    animate_steps(&game,w->rest+1);
    CHECK(w->phase == STROLL && w->elapsed == 1 && w->duration > 1);
    CHECK(game.gait[MAN_RAY].speed > 0 && game.gait[MAN_RAY].weight > 0);
    reload();
    CHECK(resident_available(&game,MAN_RAY) && !w->arriving && !game.celebration_left[MAN_RAY]);

    // Freeze a stride on the main street for the handoff. A new job should
    // release both participants and finish that same stride before turning.
    game.panel = NO_PANEL;
    w->route[0] = (Cell){13,19};
    w->remaining = 1;
    w->duration = 20;
    walk_step(&game,w->rest+1);
    game.encounters = (Encounters){.kind=GOOD_DEED,.lead=MAN_RAY,.audience=1u<<DAVE,.left=GOOD_DEED_TICKS};
    CHECK(encounter_holds(&game,MAN_RAY) && resident_foreground(&game,MAN_RAY));
    walk_step(&game,10);
    CHECK(w->elapsed == 1);
    CHECK(day_work_start(&game.day,MAN_RAY));
    CHECK(!encounter_holds(&game,MAN_RAY) && !encounter_holds(&game,DAVE));
    walk_step(&game,1);
    CHECK(w->elapsed == 2);
}

static void commute(int facing)
{
    open_jail(facing);
    FirstDay *d = &game.day;
    Walker *w = &game.walkers[MAN_RAY];
    IndoorJob *job = &d->work[MAN_RAY];
    CHECK(day_work_start(d,MAN_RAY));
    reload();
    walk_step(&game,4);
    CHECK(job->phase == WORK_GOING && w->phase == RETURN_HOME && w->elapsed == 4);
    Vector2 before = w->position;
    move_jail((Cell){13,21},facing);
    CHECK(w->position.x == before.x && w->position.y == before.y);
    Vector2 door = entrance(facing);
    for (int i = 0; i < TRIP_LIMIT && w->phase != ENTER_HOUSE; ++i) {
        CHECK(job->phase == WORK_GOING && !job->ticks && !day_away(d,MAN_RAY));
        CHECK(town_at(&game.town,footprints,w->cell) < 0);
        walk_step(&game,1);
    }
    CHECK(w->phase == ENTER_HOUSE && !w->teleport && w->doorway == 1);
    CHECK(hypotf(w->cell.x-door.x,w->cell.y-door.y) < .75f);
    walk_step(&game,DOOR_TICKS-2);
    CHECK(job->phase == WORK_GOING && game.speech == SPEECH_NONE);
    game.cue = CUE_GRILL;
    walk_step(&game,1);
    CHECK(w->at_work && day_away(d,MAN_RAY) && job->phase == WORK_INSIDE);
    CHECK(game.speech == SPEECH_RAY_ENTER && game.cue == CUE_GRILL);
    game.speech = SPEECH_NONE;
    walk_step(&game,1);
    CHECK(game.speech == SPEECH_NONE);
    CHECK(job->ticks == MAN_RAY_JOB_TICKS && !day_work_claim(d,MAN_RAY,NULL));
    at_door(facing);
    CHECK(!day_production_step(d,MAN_RAY_JOB_TICKS/20-1,true));
    reload();
    walk_step(&game,1);
    CHECK(w->at_work && job->ticks == 20 && game.speech == SPEECH_NONE);
    at_door(facing);
    int turn = (facing+1)%4;
    move_jail((Cell){20,21},turn);
    at_door(turn);
    CHECK(day_production_step(d,1,true) && job->phase == WORK_READY);
    CHECK(day_work_claim(d,MAN_RAY,NULL) && !day_work_claim(d,MAN_RAY,NULL));
    walk_step(&game,1);
    step_out(turn);
    CHECK(d->work_done[MAN_RAY] == 1 && d->cooldown[MAN_RAY] == ACTIVITY_COOLDOWN_TICKS);
}

static void queued_rent(void)
{
    open_jail(2);
    FirstDay *d = &game.day;
    Walker *w = &game.walkers[MAN_RAY];
    CHECK(day_work_start(d,MAN_RAY));
    walk_step(&game,TRIP_LIMIT);
    CHECK(w->at_work);
    d->man_ray_rent = 1;
    CHECK(day_rent_step(d,1));
    reload();
    walk_step(&game,VISIT_TICKS);
    CHECK(d->visits[MAN_RAY] == -1 && w->at_work);
    CHECK(day_production_step(d,MAN_RAY_JOB_TICKS,false));
    walk_step(&game,1);
    step_out(2);
    move_jail((Cell){13,21},3);
    for (int t = 0; t < TRIP_LIMIT && d->visits[MAN_RAY] < 0; ++t) walk_step(&game,1);
    CHECK(d->visits[MAN_RAY] == VISIT_TICKS && !w->at_work && !w->teleport);
    CHECK(game.speech == SPEECH_NONE);
    at_door(3);
    CHECK(day_take_rent(d,MAN_RAY) && !day_take_rent(d,MAN_RAY));
    walk_step(&game,17);
    reload();
    CHECK(d->visits[MAN_RAY] == VISIT_TICKS-17 && d->man_ray_rent == MAN_RAY_RENT_TICKS);
    CHECK(d->work[MAN_RAY].phase == WORK_READY && !w->at_work);
    at_door(3);
    move_jail((Cell){20,21},0);
    walk_step(&game,d->visits[MAN_RAY]);
    step_out(0);
    CHECK(day_work_claim(d,MAN_RAY,NULL) && day_valid(d));
}

static void blocked(void)
{
    open_jail(0);
    FirstDay *d = &game.day;
    CHECK(day_move(d,&game.town,3,(Cell){25,26}) && day_move(d,&game.town,4,(Cell){26,25}));
    CHECK(day_work_start(d,MAN_RAY));
    game.neighbors[MAN_RAY] = (Cell){26,26};
    walk_reset(&game);
    walk_step(&game,TRIP_LIMIT-1);
    CHECK(d->work[MAN_RAY].ticks == TRIP_LIMIT-1);
    walk_step(&game,1);
    CHECK(d->work[MAN_RAY].phase == WORK_IDLE && !d->cooldown[MAN_RAY] && !d->work_done[MAN_RAY]);
    CHECK(day_valid(d) && game.speech == SPEECH_NONE);
}

static void edge_transfer(void)
{
    open_jail(0);
    FirstDay *d = &game.day;
    Walker *w = &game.walkers[MAN_RAY];
    // The entire door edge faces unowned land. Start by the adjoining wall.
    move_jail((Cell){23,21},0);
    game.neighbors[MAN_RAY] = (Cell){24,25};
    walk_reset(&game);
    CHECK(day_work_start(d,MAN_RAY));
    walk_step(&game,1);
    Vector2 door = entrance(0);
    CHECK(w->phase == ENTER_HOUSE && w->teleport);
    CHECK(hypotf(w->position.x-door.x,w->position.y-door.y) < .5f);
    game.speech = SPEECH_RAY_FED;
    walk_step(&game,DOOR_TICKS-1);
    CHECK(game.speech == (SPEECH_RAY_ENTER | SPEECH_RAY_FED));
    CHECK(w->at_work && day_production_step(d,MAN_RAY_JOB_TICKS,false));
    walk_step(&game,1);
    CHECK(day_owned(d,w->cell));
    step_out(0);
}

int main(void)
{
    stroll();
    for (int facing = 0; facing < 4; ++facing) commute(facing);
    queued_rent();
    blocked();
    edge_transfer();
    return 0;
}
