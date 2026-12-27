#include "game.h"
#include "core/streets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;

static void setup(int who)
{
    game = (Game){.mode=STORY,.drag_food=-1,.panel=WORK_PANEL,.fast=true};
    day_init(&game.day);
    game.day.lots[PINEAPPLE_LOT] = (Cell){24,17};
    game.day.lots[NET_LOT] = (Cell){20,22};
    CHECK(day_town(&game.day,&game.town));
    game.neighbors[who] = (Cell){who == KRABS ? 22 : 11,19};
    game.neighbors[1-who] = (Cell){10,10};
    game.focus_left = 100;
    game.focus_who = 1-who;
    walk_reset(&game);
    CHECK(day_work_start(&game.day,who));
}

static void arrive(int who, int end)
{
    Walker *w = &game.walkers[who];
    IndoorJob *job = &game.day.work[who];
    int entering = 0;
    for (int i = 0; i < TRIP_LIMIT && job->phase == WORK_GOING; ++i) {
        CHECK(job->ticks == 0 && !day_away(&game.day,who));
        walk_step(&game,1);
        if (w->phase == ENTER_HOUSE) {
            ++entering;
            if (job->phase == WORK_GOING) CHECK(w->cell.x == end && w->cell.y == 19);
        } else {
            CHECK(w->position.y == 19);
            CHECK(w->phase == RETURN_HOME || (who == KRABS && w->phase == STROLL && w->position.x >= 21));
            day_step(&game.day,20);
        }
    }
    CHECK(entering == DOOR_TICKS && job->phase == WORK_INSIDE);
    CHECK(job->ticks == (who == KRABS ? COUNT_TICKS : DANCE_TICKS));
    CHECK(!resident_available(&game,who) && game.dirty);
}

static void restaurant(void)
{
    setup(KRABS);
    Walker *w = &game.walkers[KRABS];
    walk_step(&game,4);
    CHECK(w->elapsed == 4 && w->position.x < 22);
    Vector2 pos = w->position;
    CHECK(day_move(&game.day,&game.town,0,(Cell){9,14}));
    walk_layout_changed(&game,KRUSTY_KRAB);
    CHECK(w->position.x == pos.x && w->position.y == pos.y);
    game.panel = PRODUCTION_PANEL;
    arrive(KRABS,11);
    CHECK(fabsf(w->position.x-11.1f) < .1f && fabsf(w->position.y-15.85f) < .1f);
    CHECK(day_move(&game.day,&game.town,0,(Cell){12,14}));
    walk_layout_changed(&game,KRUSTY_KRAB);
    CHECK(!resident_available(&game,KRABS));
    day_step(&game.day,COUNT_TICKS-1);
    walk_reset(&game);
    CHECK(day_step(&game.day,1));
    CHECK(day_work_claim(&game.day,KRABS,NULL));
    walk_step(&game,0);
    CHECK(w->phase != EXIT_HOUSE);
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && fabsf(w->position.x-14.1f) < .1f);
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,KRABS) && w->phase == STROLL);
    CHECK(town_at(&game.town,footprints,w->cell) < 0);
}

static void party(void)
{
    setup(SPONGEBOB);
    game.day.rent = 1;
    CHECK(day_step(&game.day,1));
    game.encounters = (Encounters){.kind=GIANT_BUBBLE,.left=100};
    game.panel = DESTINATION_PANEL;
    walk_step(&game,3);
    CHECK(game.walkers[SPONGEBOB].elapsed == 3);
    walk_reset(&game);
    arrive(SPONGEBOB,24);
    walk_step(&game,TRIP_LIMIT);
    CHECK(game.day.visits[SPONGEBOB] == -1 && game.day.work[SPONGEBOB].ticks == DANCE_TICKS);
    CHECK(day_step(&game.day,DANCE_TICKS));
    walk_step(&game,1);
    Walker *w = &game.walkers[SPONGEBOB];
    CHECK(w->phase == EXIT_HOUSE && fabsf(w->position.x-25.47f) < .01f);
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,SPONGEBOB) && game.day.visits[SPONGEBOB] == -1);
    for (int i = 0; i < TRIP_LIMIT && game.day.visits[SPONGEBOB] < 0; ++i) walk_step(&game,1);
    CHECK(game.day.visits[SPONGEBOB] == VISIT_TICKS);
    CHECK(game.day.work[SPONGEBOB].phase == WORK_READY);
}

static void turn_restaurant(void)
{
    setup(KRABS);
    Walker *w = &game.walkers[KRABS];
    walk_step(&game,4);
    Vector2 before = w->position;
    CHECK(day_move_facing(&game.day,&game.town,0,(Cell){12,16},true));
    walk_layout_changed(&game,KRUSTY_KRAB);
    CHECK(w->position.x == before.x && w->position.y == before.y);
    arrive(KRABS,16);
    CHECK(fabsf(w->position.x-13.85f) < .1f && fabsf(w->position.y-18.1f) < .1f);
    walk_reset(&game);
    CHECK(w->at_work && fabsf(w->position.x-13.85f) < .1f);
    CHECK(day_step(&game.day,COUNT_TICKS));
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && fabsf(w->position.y-18.1f) < .1f);
}

static void turn_party(void)
{
    setup(SPONGEBOB);
    arrive(SPONGEBOB,24);
    int index = day_lot_index(&game.day,PINEAPPLE_LOT);
    CHECK(day_move_facing(&game.day,&game.town,index,(Cell){24,17},true));
    game.clarinet_left = CLARINET_TICKS;
    walk_layout_changed(&game,PINEAPPLE);
    Walker *w = &game.walkers[SPONGEBOB];
    CHECK(w->at_work && game.day.work[SPONGEBOB].ticks == DANCE_TICKS);
    CHECK(game.clarinet_left == CLARINET_TICKS);
    CHECK(fabsf(w->position.x-24.69f) < .01f && fabsf(w->position.y-18.47f) < .01f);
    CHECK(day_step(&game.day,DANCE_TICKS));
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && fabsf(w->position.x-24.69f) < .01f);
}

static void turn_dave(void)
{
    game = (Game){.mode=STORY,.drag_food=-1};
    day_init(&game.day);
    game.day.lots[DAVE_LOT] = (Cell){16,17};
    CHECK(day_town(&game.day,&game.town));
    int index = day_lot_index(&game.day,DAVE_LOT);
    CHECK(index == DAY_OPENING);
    CHECK(day_move_facing(&game.day,&game.town,index,(Cell){16,17},true));
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[DAVE] = (Cell){16,19};
    game.day.visits[DAVE] = -1;
    walk_reset(&game);
    walk_step(&game,DOOR_TICKS);
    Walker *w = &game.walkers[DAVE];
    CHECK(game.day.visits[DAVE] == VISIT_TICKS && !w->teleport);
    CHECK(fabsf(w->position.x-16.04f) < .01f && fabsf(w->position.y-17.8f) < .01f);
}

static void erase_roads(void)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (game.town.paths[y][x]) CHECK(day_road(&game.day,&game.town,(Cell){x,y},false));
}

static void puff_town(void)
{
    game = (Game){.mode=STORY,.drag_food=-1};
    day_init(&game.day);
    game.day.lots[PINEAPPLE_LOT] = (Cell){24,17};
    game.day.lots[PUFF_LOT] = (Cell){20,9};
    game.day.lots[SCHOOL_LOT] = (Cell){10,21};
    CHECK(day_town(&game.day,&game.town));
    erase_roads();
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[SPONGEBOB] = (Cell){25,22};
    game.neighbors[PUFF] = (Cell){25,10};
    game.meals[KRABS].left = 3*TRIP_LIMIT;
    walk_reset(&game);
}

static void lamp(void)
{
    puff_town();
    Walker *w = &game.walkers[PUFF];
    CHECK(day_work_start(&game.day,PUFF));
    walk_step(&game,4);
    CHECK(w->phase == RETURN_HOME && w->elapsed == 4 && w->position.x < 25);
    walk_step(&game,3*SIM_HZ);
    CHECK(w->at_work && !w->offsite && game.day.work[PUFF].ticks == work_duration(PUFF));
    CHECK(fabsf(w->position.x-21.078f) < .01f && fabsf(w->position.y-10.208f) < .01f);
    int index = day_lot_index(&game.day,PUFF_LOT);
    CHECK(day_move_facing(&game.day,&game.town,index,(Cell){20,9},true));
    walk_layout_changed(&game,PUFF_HOME);
    CHECK(fabsf(w->position.x-21.208f) < .01f && fabsf(w->position.y-10.078f) < .01f);
    Vector2 door = w->position;
    walk_reset(&game);
    CHECK(work_step(&game.day,work_duration(PUFF)));
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && w->position.x == door.x && w->position.y == door.y);
    walk_step(&game,DOOR_TICKS);
    CHECK(w->phase == STROLL && resident_available(&game,PUFF));
}

static void lesson(void)
{
    puff_town();
    Walker *puff = &game.walkers[PUFF], *bob = &game.walkers[SPONGEBOB];
    walk_step(&game,puff->rest+4);
    CHECK(puff->elapsed == 4 && day_school_start(&game.day,DRIVING,0));
    Vector2 start = puff->position;
    game.day.puff_rent = game.day.rent = 1;
    CHECK(day_step(&game.day,1));
    walk_step(&game,CLASS_TRAVEL);
    CHECK(puff->offsite && bob->offsite && !puff->at_work && !bob->at_work);
    CHECK(puff->position.x == start.x && puff->position.y == start.y);
    walk_reset(&game);
    CHECK(puff->offsite && bob->offsite);
    // A neighbor can take the old spot while class is away.
    Walker *krabs = &game.walkers[KRABS];
    krabs->cell = puff->cell;
    krabs->position = puff->position;
    walk_step(&game,TRIP_LIMIT);
    CHECK(game.day.visits[PUFF] == -1 && game.day.visits[SPONGEBOB] == -1);
    CHECK(day_school_step(&game.day,CLASS_TRAVEL+DRIVING_TICKS,false));
    walk_step(&game,1);
    CHECK(!puff->offsite && !bob->offsite);
    CHECK(puff->cell.x != krabs->cell.x || puff->cell.y != krabs->cell.y);
    bool house = false, pineapple = false;
    for (int i = 0; i < TRIP_LIMIT && !(house && pineapple); ++i) {
        walk_step(&game,1);
        house |= game.day.visits[PUFF] == VISIT_TICKS;
        pineapple |= game.day.visits[SPONGEBOB] == VISIT_TICKS;
    }
    CHECK(house && pineapple && game.day.school.kind == DRIVING);
}

static void gym_town(void)
{
    game = (Game){.mode=STORY,.drag_food=-1};
    day_init(&game.day);
    game.day.larry_met = 1;
    game.day.lots[PINEAPPLE_LOT] = (Cell){24,17};
    game.day.lots[GYM_LOT] = (Cell){20,9};
    game.day.lots[SANDY_LOT] = (Cell){10,21};
    CHECK(day_town(&game.day,&game.town));
    erase_roads();
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[SPONGEBOB] = (Cell){25,22};
    game.neighbors[LARRY] = (Cell){25,10};
    game.neighbors[SANDY] = (Cell){18,24};
    game.meals[KRABS].left = game.meals[SPONGEBOB].left = 3*TRIP_LIMIT;
    walk_reset(&game);
}

static void gym(void)
{
    gym_town();
    Walker *w = &game.walkers[LARRY];
    CHECK(day_work_start(&game.day,LARRY));
    walk_step(&game,4);
    CHECK(w->phase == RETURN_HOME && w->elapsed == 4 && w->position.x < 25);
    walk_step(&game,3*SIM_HZ);
    CHECK(w->at_work && !w->offsite && game.day.work[LARRY].ticks == GYM_TICKS);
    CHECK(fabsf(w->position.x-22.526f) < .01f && fabsf(w->position.y-10.419f) < .01f);
    int index = day_lot_index(&game.day,GYM_LOT);
    CHECK(day_move_facing(&game.day,&game.town,index,(Cell){20,9},true));
    walk_layout_changed(&game,GYM);
    CHECK(fabsf(w->position.x-21.419f) < .01f && fabsf(w->position.y-11.526f) < .01f);
    Vector2 door = w->position;
    walk_reset(&game);
    CHECK(w->at_work && !w->offsite && w->position.x == door.x && w->position.y == door.y);
    CHECK(work_step(&game.day,GYM_TICKS));
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && w->position.x == door.x && w->position.y == door.y);
    walk_step(&game,DOOR_TICKS);
    CHECK(w->phase == STROLL && resident_available(&game,LARRY));
}

static void beach(int kind)
{
    gym_town();
    Cell sign = {18,18};
    game.day.lots[LAGOON_LOT] = sign;
    CHECK(town_place(&game.town,footprints,(Object){GOO_SIGN,sign.x,sign.y},-1));
    Walker *larry = &game.walkers[LARRY], *sandy = &game.walkers[SANDY];
    walk_step(&game,larry->rest+4);
    CHECK(larry->elapsed == 4);
    Vector2 before = larry->position, other = sandy->position;
    CHECK(day_beach_start(&game.day,kind));
    game.day.larry_rent = 1;
    if (kind == CONTEST) game.day.new_rent[0] = 1;
    CHECK(day_step(&game.day,1));
    walk_step(&game,1);
    CHECK(!larry->offsite && larry->elapsed == 5);
    CHECK(hypotf(larry->position.x-before.x,larry->position.y-before.y) < .06f);
    if (kind == CONTEST)
        CHECK(!sandy->offsite && hypotf(sandy->position.x-other.x,sandy->position.y-other.y) < .06f);
    for (int i = 0; i < TRIP_LIMIT && game.day.beach.travel == BEACH_APPROACH; ++i)
        walk_step(&game,1);
    CHECK(game.day.beach.travel == BEACH_TRAVEL && larry->offsite);
    CHECK(abs(larry->cell.x-sign.x)+abs(larry->cell.y-sign.y) == 1);
    CHECK(game.day.visits[LARRY] == -1 && game.day.work[LARRY].phase == WORK_IDLE);
    CHECK(sandy->offsite == (kind == CONTEST));
    if (kind == CONTEST) {
        CHECK(abs(sandy->cell.x-sign.x)+abs(sandy->cell.y-sign.y) == 1);
        CHECK(larry->cell.x != sandy->cell.x || larry->cell.y != sandy->cell.y);
        CHECK(game.day.visits[SANDY] == -1);
        walk_reset(&game);
        CHECK(larry->offsite && sandy->offsite);
    }
    CHECK(day_beach_step(&game.day,BEACH_TRAVEL+game.day.beach.ticks,false));
    bool gym_visit = false, dome_visit = false;
    for (int i = 0; i < TRIP_LIMIT; ++i) {
        walk_step(&game,1);
        gym_visit |= game.day.visits[LARRY] == VISIT_TICKS;
        dome_visit |= game.day.visits[SANDY] == VISIT_TICKS;
    }
    CHECK(!larry->offsite && !sandy->offsite && gym_visit && dome_visit == (kind == CONTEST));
}

static void sealed_beach(void)
{
    gym_town();
    game.day.lots[LAGOON_LOT] = (Cell){18,18};
    CHECK(town_place(&game.town,footprints,(Object){GOO_SIGN,18,18},-1));
    CHECK(day_beach_start(&game.day,CONTEST));
    walk_step(&game,5);
    Cell walls[] = {{18,17},{18,19},{17,18},{19,18}};
    for (int i = 0; i < 4; ++i)
        CHECK(town_place(&game.town,footprints,(Object){GARDEN,walls[i].x,walls[i].y},-1));
    walk_layout_changed(&game,GARDEN);
    walk_step(&game,TRIP_LIMIT+SIM_HZ);
    CHECK(game.day.beach.kind == BEACH_NONE && !day_beach_claim(&game.day,CONTEST,NULL));
    CHECK(resident_available(&game,LARRY) && resident_available(&game,SANDY));
    CHECK(!game.day.beach.cooldown[CONTEST-1] && day_beach_start(&game.day,CONTEST));
    // Reopen just the last tile. The first contestant should walk behind
    // the board and yield that tile before the second steps onto it.
    --game.town.count;
    walk_layout_changed(&game,GARDEN);
    Walker *a = &game.walkers[LARRY], *b = &game.walkers[SANDY];
    bool queued = false;
    for (int i = 0; i < TRIP_LIMIT*2 && game.day.beach.travel == BEACH_APPROACH; ++i) {
        walk_step(&game,1);
        if (a->sign_wait == SIGN_STEP || b->sign_wait == SIGN_STEP) queued = true;
        if (a->cell.x == b->cell.x && a->cell.y == b->cell.y)
            CHECK(a->sign_wait == SIGN_STEP || b->sign_wait == SIGN_STEP);
    }
    CHECK(queued && game.day.beach.travel == BEACH_TRAVEL);
    CHECK(a->cell.x == 19 && a->cell.y == 18 && b->cell.x == 19 && b->cell.y == 18);
    CHECK(day_beach_step(&game.day,BEACH_TRAVEL+CONTEST_TICKS,false));
    walk_step(&game,1);
    CHECK(!a->sign_wait && !b->sign_wait && resident_available(&game,LARRY) && resident_available(&game,SANDY));
    CHECK(a->cell.x != b->cell.x || a->cell.y != b->cell.y);
}

static void wall(void)
{
    erase_roads();
    for (int y = 9; y <= 26; ++y)
        if (town_at(&game.town,footprints,(Cell){19,y}) < 0)
            CHECK(town_place(&game.town,footprints,(Object){GARDEN,19,y},-1));
}

static void blocked(void)
{
    setup(SPONGEBOB);
    wall();
    game.day.rent = 1;
    CHECK(day_step(&game.day,1));
    walk_step(&game,TRIP_LIMIT-1);
    CHECK(game.day.work[SPONGEBOB].ticks == TRIP_LIMIT-1 && work_valid(&game.day));
    walk_reset(&game);
    game.dirty = false;
    walk_step(&game,1);
    CHECK(game.day.work[SPONGEBOB].phase == WORK_IDLE && game.dirty);
    CHECK(game.day.visits[SPONGEBOB] == -1 && !day_work_claim(&game.day,SPONGEBOB,NULL));
}

static void closet(void)
{
    game = (Game){.mode=STORY,.drag_food=-1,.panel=WARDROBE_PANEL,.fast=true};
    day_init(&game.day);
    game.day.lots[PINEAPPLE_LOT] = (Cell){24,17};
    game.day.lots[SQUIDWARD_LOT] = (Cell){16,17};
    CHECK(day_town(&game.day,&game.town));
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[SPONGEBOB] = (Cell){25,10};
    game.neighbors[SQUIDWARD] = (Cell){22,19};
    game.meals[KRABS].left = game.meals[SPONGEBOB].left = 3*TRIP_LIMIT;
    walk_reset(&game);
    CHECK(day_tuxedo_start(&game.day));
}

// Squidward's search isn't in his work slot, but it takes the same way through his own door.
static void search(void)
{
    closet();
    Walker *w = &game.walkers[SQUIDWARD];
    IndoorJob *job = &game.day.tuxedo;
    game.day.visits[SQUIDWARD] = -1; // The rent has to wait.
    int steps = 0;
    for (int i = 0; i < TRIP_LIMIT && job->phase == WORK_GOING; ++i) {
        CHECK(!job->ticks && !day_away(&game.day,SQUIDWARD));
        Vector2 p = w->position;
        walk_step(&game,1);
        CHECK(!w->teleport && hypotf(w->position.x-p.x,w->position.y-p.y) < .5f);
        steps += w->phase == RETURN_HOME;
    }
    CHECK(steps > SIM_HZ && w->at_work && !w->venue && game.dirty);
    CHECK(job->phase == WORK_INSIDE && job->ticks == TUXEDO_TICKS && !resident_available(&game,SQUIDWARD));
    CHECK(game.day.work[SQUIDWARD].phase == WORK_IDLE);
    CHECK(street_at_door(w->cell,game.town.objects[day_lot_index(&game.day,SQUIDWARD_LOT)]));

    // Move and turn the house around him, then load the town again.
    int index = day_lot_index(&game.day,SQUIDWARD_LOT);
    Vector2 door = w->position;
    CHECK(day_move_facing(&game.day,&game.town,index,(Cell){10,17},true));
    walk_layout_changed(&game,MOAI);
    CHECK(w->at_work && w->position.x != door.x);
    door = w->position;
    walk_reset(&game);
    CHECK(w->at_work && w->position.x == door.x && w->position.y == door.y);
    walk_step(&game,TRIP_LIMIT);
    CHECK(w->at_work && job->ticks == TUXEDO_TICKS && game.day.visits[SQUIDWARD] == -1);

    CHECK(day_step(&game.day,TUXEDO_TICKS) && job->phase == WORK_READY);
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && w->position.x == door.x && w->position.y == door.y);
    walk_step(&game,DOOR_TICKS);
    CHECK(w->phase == STROLL && !w->at_work && resident_available(&game,SQUIDWARD));
    for (int i = 0; i < TRIP_LIMIT && game.day.visits[SQUIDWARD] < 0; ++i) walk_step(&game,1);
    CHECK(game.day.visits[SQUIDWARD] == VISIT_TICKS && job->phase == WORK_READY && day_tuxedo_claim(&game.day,NULL));

    // Without a way through he gives up, and can be sent again.
    closet();
    wall();
    walk_step(&game,TRIP_LIMIT-1);
    CHECK(job->ticks == TRIP_LIMIT-1 && work_valid(&game.day));
    walk_reset(&game);
    game.dirty = false;
    walk_step(&game,1);
    CHECK(job->phase == WORK_IDLE && !job->ticks && game.dirty && !game.day.outfits);
    CHECK(!day_tuxedo_claim(&game.day,NULL) && day_tuxedo_start(&game.day));
}

static void simultaneous(void)
{
    setup(KRABS);
    game.focus_left = 0;
    game.neighbors[KRABS] = (Cell){11,19};
    game.neighbors[SPONGEBOB] = (Cell){20,19};
    game.town.paths[19][22] = false;
    CHECK(day_work_start(&game.day,SPONGEBOB));
    walk_reset(&game);
    game.drag_food = SALAD;
    game.pressed = true;
    walk_step(&game,4*SIM_HZ);
    CHECK(game.day.work[KRABS].phase == WORK_INSIDE);
    CHECK(game.day.work[SPONGEBOB].phase == WORK_INSIDE);
    CHECK(game.walkers[SPONGEBOB].teleport && !game.walkers[KRABS].teleport);
    CHECK(!game.day.visits[SPONGEBOB]);
}

static void outdoor(int who)
{
    game = (Game){.mode=STORY,.drag_food=-1,.fast=true};
    day_init(&game.day);
    game.day.lots[day_home_lot(who)] = who == PATRICK ? (Cell){16,17} : (Cell){10,21};
    game.day.lots[PINEAPPLE_LOT] = (Cell){24,17};
    CHECK(day_town(&game.day,&game.town));
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[SPONGEBOB] = (Cell){25,10};
    game.neighbors[who] = (Cell){22,19};
    game.meals[KRABS].left = game.meals[SPONGEBOB].left = 3*TRIP_LIMIT;
    walk_reset(&game);
    CHECK(day_work_start(&game.day,who));
    game.day.visits[who] = -1;
}

static void lift(void)
{
    outdoor(PATRICK);
    Walker *w = &game.walkers[PATRICK];
    IndoorJob *job = &game.day.work[PATRICK];
    walk_step(&game,5);
    CHECK(w->phase == RETURN_HOME && w->position.x < 22 && job->ticks == 0);
    int index = day_lot_index(&game.day,PATRICK_LOT);
    CHECK(day_move_facing(&game.day,&game.town,index,(Cell){10,17},true));
    walk_layout_changed(&game,ROCK_HOME);
    for (int i = 0; i < TRIP_LIMIT && job->phase == WORK_GOING; ++i) {
        walk_step(&game,1);
        if (w->phase == ENTER_HOUSE) CHECK(w->cell.x == 11 && w->cell.y == 19);
    }
    CHECK(job->phase == WORK_OUTSIDE && job->ticks == work_duration(PATRICK));
    CHECK(w->phase == STROLL && resident_available(&game,PATRICK));
    CHECK(w->position.x == 10.5f && w->position.y == 17.5f);
    CHECK(day_move(&game.day,&game.town,index,(Cell){16,17}));
    walk_layout_changed(&game,ROCK_HOME);
    CHECK(w->position.x == 16.5f && w->position.y == 17.5f);
    walk_reset(&game);
    walk_step(&game,TRIP_LIMIT);
    CHECK(w->phase == STROLL && resident_available(&game,PATRICK));
    CHECK(w->position.x == 16.5f && w->position.y == 17.5f);
    CHECK(job->ticks == work_duration(PATRICK) && game.day.visits[PATRICK] == -1);
    CHECK(day_step(&game.day,job->ticks));
    CHECK(day_work_claim(&game.day,PATRICK,NULL));
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && w->position.x == 16.5f && w->position.y == 17.5f);
    walk_step(&game,DOOR_TICKS);
    CHECK(w->phase == STROLL && town_at(&game.town,footprints,w->cell) < 0);
    CHECK(w->position.x == w->cell.x && w->position.y == w->cell.y);
    for (int i = 0; i < TRIP_LIMIT && game.day.visits[PATRICK] < 0; ++i) walk_step(&game,1);
    CHECK(game.day.visits[PATRICK] == VISIT_TICKS);

    outdoor(PATRICK);
    erase_roads();
    for (int i = 0; i < TRIP_LIMIT && w->phase != ENTER_HOUSE; ++i) walk_step(&game,1);
    CHECK(w->phase == ENTER_HOUSE && !w->teleport);
    CHECK(street_at_door(w->cell,game.town.objects[day_lot_index(&game.day,PATRICK_LOT)]));
    walk_step(&game,DOOR_TICKS);
    CHECK(job->phase == WORK_OUTSIDE && w->lifting && game.day.visits[PATRICK] == -1);

    outdoor(PATRICK);
    wall();
    walk_step(&game,TRIP_LIMIT);
    CHECK(job->phase == WORK_IDLE && game.day.visits[PATRICK] == -1);
}

static void construction(Cell start)
{
    game = (Game){.mode=STORY,.drag_food=-1,.panel=WORK_PANEL};
    day_init(&game.day);
    game.day.lots[PINEAPPLE_LOT] = (Cell){24,17};
    game.day.lots[PATRICK_LOT] = (Cell){16,17};
    game.day.wishes[DAVE].served = 1;
    game.day.kitchen.coins = 1000;
    CHECK(day_begin_build(&game.day,&game.town,(Object){BAKERY,20,9},false));
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[SPONGEBOB] = (Cell){25,22};
    game.neighbors[PATRICK] = start;
    game.meals[KRABS].left = game.meals[SPONGEBOB].left = 3*TRIP_LIMIT;
    walk_reset(&game);
    CHECK(day_send_builder(&game.day,BAKERY_LOT));
}

static void builder(void)
{
    construction((Cell){23,14});
    Walker *w = &game.walkers[PATRICK];
    CHECK(lot_eta(&game,BAKERY_LOT) == 60*SIM_HZ && day_skip_cost(&game.day,BAKERY_LOT) == 2);
    game.fast = true;
    CHECK(lot_eta(&game,BAKERY_LOT) == 3*SIM_HZ); // Still en route.
    game.fast = false;
    walk_step(&game,4);
    CHECK(w->elapsed == 4 && w->position.y < 14 && w->position.y > 13);
    CHECK(game.day.builder == -(BAKERY_LOT+1) && !game.dirty);
    game.day.visits[PATRICK] = -1;
    for (int i = 0; i < 4*SIM_HZ && game.day.builder < 0; ++i) {
        walk_step(&game,1);
        CHECK(!w->teleport && w->phase == STROLL && !w->doorway);
    }
    CHECK(game.day.builder == BAKERY_LOT+1 && game.dirty);
    CHECK(lot_eta(&game,BAKERY_LOT) == 30*SIM_HZ);
    game.fast = true;
    CHECK(lot_eta(&game,BAKERY_LOT) == 45 && day_skip_cost(&game.day,BAKERY_LOT) == 2);
    CHECK(site_eta(&game,41,BAKERY_LOT+1) == 2 && site_eta(&game,41,0) == 3);
    CHECK(site_eta(&game,1,BAKERY_LOT+1) == 1 && !site_eta(&game,0,BAKERY_LOT+1));
    game.fast = false;
    CHECK(w->position.x == 23 && w->position.y == 11 && w->left && !w->uphill);
    walk_reset(&game);
    walk_step(&game,TRIP_LIMIT);
    CHECK(w->cell.x == 23 && w->cell.y == 11 && !w->remaining && !w->elapsed);
    CHECK(game.day.visits[PATRICK] == -1 && !game.day.work[PATRICK].ticks);

    int index = day_lot_index(&game.day,BAKERY_LOT);
    CHECK(day_move_facing(&game.day,&game.town,index,(Cell){10,21},true));
    walk_layout_changed(&game,BAKERY);
    CHECK(game.day.builder < 0);
    int bubbles = 0;
    for (int i = 0; i < 6*SIM_HZ && game.day.builder < 0; ++i) {
        walk_step(&game,1);
        CHECK(w->phase != ENTER_HOUSE && !w->lifting && !w->at_work);
        if (w->teleport) ++bubbles;
    }
    CHECK(bubbles >= DOOR_TICKS && game.day.builder == BAKERY_LOT+1);
    CHECK(w->position.x == 12 && w->position.y == 24 && !w->left && !w->uphill);
    CHECK(day_build_step(&game.day,build_ticks(BAKERY_LOT)/2) == (1u << BAKERY_LOT));
    for (int i = 0; i < TRIP_LIMIT && game.day.visits[PATRICK] < 0; ++i) walk_step(&game,1);
    CHECK(game.day.visits[PATRICK] == VISIT_TICKS && !w->build_site);

    construction((Cell){11,19});
    wall();
    for (int i = 0; i < 6*SIM_HZ && !w->teleport; ++i) walk_step(&game,1);
    CHECK(w->teleport && game.day.builder < 0);
    CHECK(day_skip_build(&game.day,BAKERY_LOT));
    walk_step(&game,1);
    CHECK(w->phase == STROLL && !w->teleport && !w->doorway && !w->approach);
    CHECK(!w->build_site && !game.day.builder && !game.day.visits[PATRICK]);

    construction((Cell){23,14});
    game.neighbors[KRABS] = (Cell){23,11};
    walk_reset(&game);
    game.panel = CONSTRUCTION_PANEL;
    walk_step(&game,6*SIM_HZ);
    CHECK(game.day.builder == BAKERY_LOT+1);
    Vector2 feet = project(w->position.x,w->position.y), other = project(23,11);
    CHECK(fabsf(feet.x-other.x) >= 64 || fabsf(feet.y-other.y) >= 96);
    game.panel = NO_PANEL;
    game.day.builder = 0;
    CHECK(day_work_start(&game.day,PATRICK));
    for (int i = 0; i < TRIP_LIMIT && !w->lifting; ++i) walk_step(&game,1);
    CHECK(!w->build_site && w->lifting);

    for (int facing = 2; facing <= 3; ++facing) {
        construction((Cell){11,19});
        index = day_lot_index(&game.day,BAKERY_LOT);
        CHECK(day_move_facing(&game.day,&game.town,index,(Cell){10,21},facing));
        walk_layout_changed(&game,BAKERY);
        walk_step(&game,6*SIM_HZ);
        CHECK(game.day.builder == BAKERY_LOT+1);
        CHECK(w->cell.x == (facing == 2 ? 9 : 10));
        CHECK(w->cell.y == (facing == 2 ? 21 : 20));
        CHECK(w->left == (facing == 3));
    }
}

static void parade(int who)
{
    outdoor(who);
    Walker *w = &game.walkers[who];
    game.focus_who = who;
    game.focus_left = SIM_HZ;
    int road = 0;
    for (int i = 0; i < TRIP_LIMIT; ++i) {
        Vector2 p = w->position;
        float distance = game.gait[who].distance;
        animate_steps(&game,1);
        float delta = hypotf(w->position.x-p.x,w->position.y-p.y);
        CHECK(delta > .03f && delta < .06f);
        CHECK(game.gait[who].distance != distance && game.gait[who].speed > 0);
        if (i > 6) CHECK(game.gait[who].weight == 1);
        CHECK(w->phase == STROLL && resident_available(&game,who));
        road += game.town.paths[w->cell.y][w->cell.x];
    }
    CHECK(road > TRIP_LIMIT/2 && game.day.visits[who] == -1);
    CHECK(game.day.work[who].ticks == work_duration(who));
    float stop = game.gait[who].distance;
    game.panel = BUILD_PANEL;
    animate_steps(&game,10);
    CHECK(game.gait[who].distance == stop && !game.gait[who].weight);
    game.panel = NO_PANEL;
    if (who == SQUIDWARD) {
        Vector2 p = w->position;
        game.meals[who].left = MEAL_TICKS;
        walk_step(&game,MEAL_TICKS);
        CHECK(game.clarinet_left == CLARINET_TICKS);
        walk_step(&game,CLARINET_TICKS);
        CHECK(w->position.x == p.x && w->position.y == p.y);
        walk_step(&game,1);
        CHECK(w->position.x != p.x || w->position.y != p.y);
    }
    game.focus_left = 0;
    CHECK(day_step(&game.day,work_duration(who)));
    for (int i = 0; i < TRIP_LIMIT && game.day.visits[who] < 0; ++i) walk_step(&game,1);
    CHECK(game.day.visits[who] == VISIT_TICKS);
}

static void team(bool blocked_route)
{
    game = (Game){.mode=STORY,.drag_food=-1,.panel=WORK_PANEL,.fast=true};
    day_init(&game.day);
    game.day.sectors |= 0x6000;
    game.day.lots[BAKERY_LOT] = (Cell){20,9};
    game.day.lots[PINEAPPLE_LOT] = (Cell){24,17};
    game.day.lots[NET_LOT] = (Cell){20,22};
    game.day.lots[SANDY_LOT] = (Cell){10,21};
    CHECK(day_town(&game.day,&game.town));
    game.neighbors[KRABS] = (Cell){10,10};
    game.neighbors[SPONGEBOB] = blocked_route ? (Cell){25,10} : (Cell){13,26};
    game.neighbors[SANDY] = (Cell){18,24};
    game.focus_who = SPONGEBOB;
    game.focus_left = TRIP_LIMIT;
    walk_reset(&game);
    if (blocked_route) {
        wall();
        for (int y = 27; y < TOWN_SIZE; ++y)
            CHECK(town_place(&game.town,footprints,(Object){GARDEN,19,y},-1));
    }
    CHECK(day_spar_start(&game.day));
    game.day.visits[SANDY] = game.day.visits[SPONGEBOB] = -1;
}

static void check_pair(void)
{
    Walker *a = &game.walkers[SPONGEBOB], *b = &game.walkers[SANDY];
    CHECK(game.day.work[SANDY].phase == WORK_SPAR);
    CHECK(a->phase == STROLL && b->phase == STROLL && !a->left && b->left);
    CHECK(!a->elapsed && !b->elapsed && !a->remaining && !b->remaining);
    Vector2 p = project(a->position.x,a->position.y), q = project(b->position.x,b->position.y);
    CHECK(q.x-p.x == 64 && q.y == p.y);
    Vector2 center = spar_center(&game);
    CHECK(center.x == a->position.x+.5f && center.y == a->position.y-.5f);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (i != SPONGEBOB && i != SANDY) continue;
        Walker *w = &game.walkers[i];
        CHECK(day_owned(&game.day,w->cell) && town_at(&game.town,footprints,w->cell) < 0);
        CHECK(w->cell.x == w->position.x && w->cell.y == w->position.y);
        CHECK(!w->teleport && !w->at_work && game.day.visits[i] == -1);
        Vector2 other = game.walkers[KRABS].position;
        Vector2 k = project(other.x,other.y), feet = i == SANDY ? q : p;
        CHECK(fabsf(feet.x-k.x) >= 64 || fabsf(feet.y-k.y) >= 96);
    }
}

static void sparring(void)
{
    team(false);
    Walker *bob = &game.walkers[SPONGEBOB];
    IndoorJob *job = &game.day.work[SANDY];
    Vector2 center = spar_center(&game);
    walk_step(&game,4);
    CHECK(bob->elapsed == 4 && bob->position.x > 13);
    Vector2 before = bob->position;
    game.meals[SPONGEBOB].left = MEAL_TICKS;
    walk_step(&game,MEAL_TICKS);
    CHECK(bob->position.x == before.x && bob->position.y == before.y);
    CHECK(job->phase == WORK_SPAR_GOING && !job->ticks);
    for (int i = 0; i < 3*SIM_HZ && job->phase == WORK_SPAR_GOING; ++i) {
        walk_step(&game,1);
        CHECK(bob->phase == STROLL && game.walkers[SANDY].phase == STROLL);
    }
    check_pair();
    CHECK(job->ticks == work_duration(SANDY) && game.dirty);
    CHECK(center.x == spar_center(&game).x && center.y == spar_center(&game).y);
    int dome = day_lot_index(&game.day,SANDY_LOT);
    CHECK(day_move_facing(&game.day,&game.town,dome,(Cell){20,27},true));
    walk_layout_changed(&game,TREEDOME);
    check_pair();
    CHECK(spar_center(&game).x > 20 && spar_center(&game).y > 27);
    for (int facing = 2; facing <= 3; ++facing) {
        CHECK(day_move_facing(&game.day,&game.town,dome,(Cell){20,27},facing));
        walk_layout_changed(&game,TREEDOME);
        check_pair();
        center = spar_center(&game);
        CHECK(center.x == 19.5f && center.y == 26.5f);
    }
    CHECK(day_move_facing(&game.day,&game.town,dome,(Cell){20,27},1));
    walk_layout_changed(&game,TREEDOME);
    game.meals[SANDY].left = MEAL_TICKS;
    for (int i = 0; i < TRIP_LIMIT; ++i) {
        walk_step(&game,1);
        check_pair();
    }
    walk_reset(&game);
    check_pair();
    game.focus_left = 0;
    CHECK(day_step(&game.day,job->ticks));
    CHECK(day_work_claim(&game.day,SANDY,NULL));
    walk_step(&game,1);
    CHECK(!bob->spar_mark.y && !game.walkers[SANDY].spar_mark.x);
    CHECK(bob->phase == RETURN_HOME || game.walkers[SANDY].phase == RETURN_HOME);

    team(true);
    walk_step(&game,3);
    walk_reset(&game);
    int bubbles = 0;
    for (int i = 0; i < 6*SIM_HZ && job->phase == WORK_SPAR_GOING; ++i) {
        CHECK(!job->ticks);
        walk_step(&game,1);
        CHECK(bob->phase != ENTER_HOUSE && bob->phase != RETURN_HOME);
        if (bob->teleport) ++bubbles;
    }
    CHECK(bubbles >= DOOR_TICKS);
    check_pair();

    team(false);
    // A town can lose its final free pair of marks during a layout edit.
    // Here a wall of gardens fills every second row of owned land.
    for (int y = 10; y < TOWN_SIZE; y += 2)
        for (int x = 9; x <= 26; ++x) {
            game.town.paths[y][x] = false;
            town_place(&game.town,footprints,(Object){GARDEN,x,y},-1);
        }
    walk_step(&game,TRIP_LIMIT-1);
    CHECK(job->phase == WORK_SPAR_GOING && job->ticks == TRIP_LIMIT-1);
    walk_step(&game,1);
    CHECK(job->phase == WORK_IDLE && !day_sparring(&game.day));
    CHECK(!day_work_claim(&game.day,SANDY,NULL));
}

int main(void)
{
    lamp();
    lesson();
    gym();
    beach(LIFEGUARD);
    beach(CONTEST);
    sealed_beach();
    builder();
    sparring();
    lift();
    for (int i = DAVE; i <= HARRY; ++i)
        if (i != PATRICK) parade(i);
    simultaneous();
    restaurant();
    party();
    turn_restaurant();
    turn_party();
    turn_dave();
    blocked();
    search();
    return 0;
}
