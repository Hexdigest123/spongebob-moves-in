#include "game.h"
#include "core/elapsed.h"
#include "core/streets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static const int guests[] = {SPONGEBOB,PATRICK,DAVE,GENE};
enum { GUESTS = sizeof guests / sizeof guests[0] };

static void reset_walkers(void)
{
    game = (Game){.day=game.day,.mode=STORY,.panel=CINEMA_PANEL,.drag_food=-1,
                  .focus_who=KRABS,.focus_left=1,.walk_seed=145};
    camera_home(&game.camera);
    CHECK(day_valid(&game.day) && day_town(&game.day,&game.town));
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[SPONGEBOB] = (Cell){10,24};
    game.neighbors[PATRICK] = (Cell){15,24};
    game.neighbors[DAVE] = (Cell){24,12};
    game.neighbors[GENE] = (Cell){22,19};
    walk_reset(&game);
}

static void setup(bool joined)
{
    FirstDay *d = &game.day;
    day_init(d);
    d->kitchen.xp = 900;
    d->harvests = 63;
    d->lots[PINEAPPLE_LOT] = (Cell){11,21};
    d->lots[DAVE_LOT] = (Cell){16,13};
    d->wishes[DAVE].served = 1;
    d->lots[BAKERY_LOT] = (Cell){20,9};
    d->sectors |= 1<<1;
    CHECK(day_clear(d,(Cell){10,2},0));
    d->lots[PATRICK_LOT] = (Cell){15,21};
    d->lots[CINEMA_LOT] = (Cell){15,16};
    CHECK(day_home_lot(GENE) == CINEMA_LOT && day_tenant(CINEMA_LOT) == GENE);
    if (joined) CHECK(day_welcome_gene(d));
    reset_walkers();
}

static void reload(void)
{
    const char *path = "gene-walk-test.town";
    CHECK(day_save(&game.day,path));
    day_init(&game.day);
    CHECK(day_load(&game.day,path) && !remove(path));
    reset_walkers();
}

static void move_cinema(Cell origin, int facing)
{
    int index = day_lot_index(&game.day,CINEMA_LOT);
    CHECK(day_move_facing(&game.day,&game.town,index,origin,facing));
    walk_layout_changed(&game,CINEMA);
}

static void at_door(int who)
{
    int i = day_lot_index(&game.day,CINEMA_LOT);
    Vector2 door = building_door(game.town.objects[i],game.town.flipped[i]);
    Vector2 p = game.walkers[who].position;
    CHECK(p.x == door.x && p.y == door.y && !resident_available(&game,who));
}

static void welcome(void)
{
    setup(false);
    FirstDay *d = &game.day;
    Walker *gene = &game.walkers[GENE], *dave = &game.walkers[DAVE];
    CHECK(!gene->random && !day_present(d,GENE) && day_movie_start(d));
    for (int i = 0; i < TRIP_LIMIT && dave->phase != ENTER_HOUSE; ++i) walk_step(&game,1);
    CHECK(dave->phase == ENTER_HOUSE && dave->doorway == 1);
    CHECK(day_welcome_gene(d) && day_rent_left(d,GENE) == GENE_RENT_TICKS);
    walk_home_arrival(&game,GENE);
    CHECK(gene->phase == EXIT_HOUSE && gene->arriving && dave->doorway == 1);
    at_door(GENE);
    walk_step(&game,DOOR_TICKS);
    CHECK(dave->at_work && d->work[DAVE].ticks == MOVIE_TICKS);
    CHECK(!gene->arriving && game.celebration_left[GENE] == CELEBRATION_TICKS);
    CHECK(resident_available(&game,GENE) && resident_foreground(&game,GENE));
    Rectangle box = resident_box(&game,GENE);
    Vector2 foot = cell_screen(game.camera,gene->cell.x,gene->cell.y);
    CHECK(box.width > 0 && box.height > 0 && fabsf(box.x+box.width/2-foot.x) < .01f &&
          fabsf(box.y+box.height-foot.y) < .01f);
    walk_step(&game,CELEBRATION_TICKS);
    CHECK(!resident_foreground(&game,GENE));
    for (int i = 0; i < 5*SIM_HZ && !gene->elapsed; ++i) animate_steps(&game,1);
    CHECK(gene->phase == STROLL && gene->elapsed && gene->duration > 1);
    CHECK(game.gait[GENE].speed > 0 && game.gait[GENE].weight > 0);
    reload();
    CHECK(!gene->arriving && !game.celebration_left[GENE] && !day_welcome_gene(d));
}

static void concurrent(int facing)
{
    setup(true);
    FirstDay *d = &game.day;
    Walker *gene = &game.walkers[GENE];
    CHECK(day_work_start(d,GENE) && day_movie_start(d) && day_outing_start(d,MOVIE_NIGHT));
    reload();
    walk_step(&game,4);
    CHECK(gene->phase == RETURN_HOME && gene->elapsed && d->work[GENE].phase == WORK_GOING);
    Vector2 before = gene->position;
    move_cinema((Cell){23,21},facing);
    CHECK(gene->position.x == before.x && gene->position.y == before.y);
    int index = day_lot_index(d,CINEMA_LOT);
    Object theater = game.town.objects[index];
    int entering = 0;
    for (int t = 0; t < 2*TRIP_LIMIT; ++t) {
        walk_step(&game,1);
        for (int i = 0; i < GUESTS; ++i) {
            int who = guests[i];
            Walker *w = &game.walkers[who];
            if (w->phase != ENTER_HOUSE || w->at_work) continue;
            CHECK(!day_away(d,who) && !resident_available(&game,who));
            if (who == GENE || who == DAVE) CHECK(d->work[who].phase == WORK_GOING);
            CHECK(!w->teleport && street_at_entrance(w->cell,theater,facing));
            if (facing < 2) CHECK(w->cell.x >= theater.x && w->cell.y >= theater.y);
            entering |= 1<<i;
        }
        if (d->outing.inside == OUTING_PAIR && day_away(d,DAVE) && day_away(d,GENE)) break;
    }
    CHECK(entering == (1<<GUESTS)-1 && d->outing.inside == OUTING_PAIR);
    CHECK(d->work[GENE].phase == WORK_INSIDE && d->work[GENE].ticks == GENE_JOB_TICKS);
    CHECK(d->work[DAVE].ticks == MOVIE_TICKS && d->outing.ticks == MOVIE_TICKS);
    for (int i = 0; i < GUESTS; ++i) at_door(guests[i]);
    move_cinema((Cell){15,16},(facing+1)%4);
    for (int i = 0; i < GUESTS; ++i) at_door(guests[i]);
    CHECK(!day_production_step(d,MOVIE_TICKS-1,false));
    reload();
    for (int i = 0; i < GUESTS; ++i) at_door(guests[i]);
    CHECK(day_production_step(d,1,false) && !day_work_claim(d,GENE,NULL));
    CHECK(day_work_claim(d,DAVE,NULL) && day_outing_claim(d,MOVIE_NIGHT,NULL));
    CHECK(d->work[GENE].ticks == GENE_JOB_TICKS-MOVIE_TICKS && !d->cooldown[GENE]);
    CHECK(day_production_step(d,d->work[GENE].ticks,false) && day_work_claim(d,GENE,NULL));
    CHECK(!day_work_claim(d,GENE,NULL) && d->movie_done == 1 && d->outing.done[0] == 1);

    // All three results were collected between walking ticks. The four
    // exits must still use the moved theater and pick separate landings.
    walk_step(&game,1);
    for (int i = 0; i < GUESTS; ++i) {
        Walker *w = &game.walkers[guests[i]];
        at_door(guests[i]);
        CHECK(w->phase == EXIT_HOUSE && town_at(&game.town,footprints,w->cell) < 0);
        for (int j = 0; j < i; ++j) {
            Cell other = game.walkers[guests[j]].cell;
            CHECK(w->cell.x != other.x || w->cell.y != other.y);
        }
    }
    walk_step(&game,DOOR_TICKS);
    for (int i = 0; i < GUESTS; ++i) CHECK(resident_available(&game,guests[i]));
    CHECK(day_valid(d));
}

static void due_visit(void)
{
    setup(true);
    FirstDay *d = &game.day;
    Walker *gene = &game.walkers[GENE];
    CHECK(day_work_start(d,GENE));
    walk_step(&game,TRIP_LIMIT);
    CHECK(gene->at_work && !day_production_step(d,GENE_JOB_TICKS-1,false));
    d->gene_rent = 1;
    CHECK(day_rent_step(d,1) && d->visits[GENE] == -1);
    CHECK(day_movie_start(d) && day_outing_start(d,MOVIE_NIGHT));
    reload();
    walk_step(&game,2*TRIP_LIMIT);
    CHECK(day_away(d,DAVE) && d->outing.inside == OUTING_PAIR && d->visits[GENE] == -1);
    CHECK(day_production_step(d,1,false));
    walk_step(&game,1);
    CHECK(gene->phase == EXIT_HOUSE && !gene->at_work);
    at_door(GENE);
    CHECK(day_take_rent(d,GENE) && !day_take_rent(d,GENE));
    walk_step(&game,DOOR_TICKS);
    for (int t = 0; t < TRIP_LIMIT && d->visits[GENE] < 0; ++t) walk_step(&game,1);
    CHECK(d->visits[GENE] == VISIT_TICKS && d->work[GENE].phase == WORK_READY);
    at_door(GENE);
    walk_step(&game,17);
    reload();
    CHECK(d->visits[GENE] == VISIT_TICKS-17 && !gene->at_work);
    at_door(GENE);
    move_cinema((Cell){23,21},3);
    at_door(GENE);
    walk_step(&game,d->visits[GENE]);
    CHECK(gene->phase == EXIT_HOUSE && !d->visits[GENE]);
    at_door(GENE);
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,GENE) && day_work_claim(d,GENE,NULL));
    CHECK(d->movie && day_away(d,DAVE) && d->outing.inside == OUTING_PAIR && day_valid(d));
}

static void one_stair(int inside)
{
    setup(true);
    FirstDay *d = &game.day;
    move_cinema((Cell){23,21},2);
    // Close one rear step and put the indoor guest's reserved exit on
    // the other. The next guest can walk right up to that same stair.
    CHECK(day_move(d,&game.town,3,(Cell){22,22}));
    CHECK(day_movie_start(d));
    if (inside == GENE) {
        d->gene_rent = 0;
        d->visits[GENE] = VISIT_TICKS;
    } else CHECK(day_work_enter(d,DAVE) && day_work_start(d,GENE));
    int next = inside == GENE ? DAVE : GENE;
    game.neighbors[inside] = (Cell){22,21};
    game.neighbors[next] = (Cell){19,21};
    walk_reset(&game);
    Walker *w = &game.walkers[next];
    for (int i = 0; i < TRIP_LIMIT && w->phase != ENTER_HOUSE; ++i) walk_step(&game,1);
    CHECK(w->phase == ENTER_HOUSE && !w->teleport && w->cell.x == 22 && w->cell.y == 21);
    walk_step(&game,DOOR_TICKS);
    CHECK(w->at_work && day_valid(d));
    at_door(next);
    at_door(inside);
}

static void blocked(void)
{
    setup(true);
    FirstDay *d = &game.day;
    CHECK(day_move(d,&game.town,3,(Cell){25,26}) && day_move(d,&game.town,4,(Cell){26,25}));
    game.neighbors[GENE] = (Cell){26,26};
    CHECK(day_work_start(d,GENE) && day_movie_start(d) && day_work_enter(d,DAVE));
    walk_reset(&game);
    d->gene_rent = 1;
    CHECK(day_rent_step(d,1));
    walk_step(&game,TRIP_LIMIT-1);
    CHECK(d->work[GENE].ticks == TRIP_LIMIT-1);
    walk_step(&game,1);
    CHECK(d->work[GENE].phase == WORK_IDLE && !d->cooldown[GENE] && !d->work_done[GENE]);
    CHECK(d->visits[GENE] == -1 && day_away(d,DAVE) && day_valid(d));
}

int main(void)
{
    welcome();
    for (int facing = 0; facing < 4; ++facing) concurrent(facing);
    due_visit();
    one_stair(GENE);
    one_stair(DAVE);
    blocked();
    return 0;
}
