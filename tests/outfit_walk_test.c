/* HEX-302: SpongeBob and Squidward on foot to the jobs that come with an outfit. Two of them
 * are behind doors they don't use otherwise, the Jail's and the Krusty Krab's. Covers every
 * direction, moved buildings, dead ends, reloads and rent. No window, sound or save folder. */
#include "game.h"
#include "core/city.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/streets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static FirstDay *const day = &game.day;

static int job_row(int did)
{
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) if (outfit_job_defs[i].did == did) return i;
    CHECK(!"known job");
    return -1;
}

static int job_worker(int row) { return outfit_defs[outfit_job_defs[row].outfit].who; }

/* ---- the town ------------------------------------------------------------------------ */

// The others stand in a far corner, so only the way itself matters. The town runs on behind
// the open wardrobe, but nobody starts a scene or a trip to the beach.
static void stand(Cell sponge, Cell squid)
{
    City *city = game.city;
    game = (Game){.day=game.day,.city=city,.mode=STORY,.panel=WARDROBE_PANEL,.drag_food=-1,.walk_seed=145};
    camera_home(&game.camera);
    CHECK(day_valid(day) && day_town(day,&game.town) && (!city || city_sync_story(city,&game.town)));
    const Cell at[] = {[KRABS]={24,6},[SPONGEBOB]=sponge,[DAVE]={26,6},[PATRICK]={24,3},[SQUIDWARD]=squid};
    for (int i = KRABS; i <= SQUIDWARD; ++i) game.neighbors[i] = at[i];
    game.neighbors[MAN_RAY] = (Cell){26,3};
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (day_present(day,i)) CHECK(town_at(&game.town,footprints,game.neighbors[i]) < 0);
    walk_reset(&game);
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (i != SPONGEBOB && i != SQUIDWARD) game.walkers[i].rest = 100000;
}

static void home_start(void) { stand((Cell){10,16},(Cell){14,8}); }

// Through the bytes of a save. Everybody starts next to their home again.
static void reload(void)
{
    static uint8_t data[DAY_SAVE_BYTES];
    static FirstDay loaded;
    CHECK(day_decode(&loaded,data,day_encode(day,data)));
    *day = loaded;
    home_start();
}

static void open_town(int facing)
{
    game = (Game){0};
    day_init(day);
    day->kitchen.xp = passport_xp(JAIL_LEVEL);
    day->kitchen.coins = JAIL_PRICE+500;
    day->harvests = 63;
    day->lots[PINEAPPLE_LOT] = (Cell){10,12};
    day->lots[DAVE_LOT] = (Cell){16,13};
    day->wishes[DAVE].served = 1;
    day->lots[BAKERY_LOT] = (Cell){20,9};
    day->sectors |= (1<<1) | (1<<2);
    CHECK(day_clear(day,(Cell){10,2},0));
    day->lots[PATRICK_LOT] = (Cell){10,4};
    day->lots[SQUIDWARD_LOT] = (Cell){13,4};
    CHECK(day_town(day,&game.town) && day_begin_build(day,&game.town,(Object){JAIL,20,21},facing));
    CHECK(day_build_step(day,build_ticks(JAIL_LOT)) == (UINT64_C(1)<<JAIL_LOT));
    CHECK(outfit_earn(day,OUTFIT_ABRASIVE) && outfit_wear(day,SPONGEBOB,OUTFIT_ABRASIVE));
    CHECK(outfit_earn(day,OUTFIT_TUXEDO) && outfit_wear(day,SQUIDWARD,OUTFIT_TUXEDO));
    home_start();
}

static int building(int lot)
{
    int index = lot == JOB_KRUSTY_KRAB ? 0 : day_lot_index(day,lot);
    CHECK(game.town.objects[index].kind == (lot == JOB_KRUSTY_KRAB ? KRUSTY_KRAB : lot_kinds[lot]));
    return index;
}

static void move(int lot, Cell origin, int facing)
{
    CHECK(day_move_facing(day,&game.town,building(lot),origin,facing));
    CHECK(!game.city || city_sync_story(game.city,&game.town));
    walk_layout_changed(&game,lot == JOB_KRUSTY_KRAB ? KRUSTY_KRAB : lot_kinds[lot]);
}

static void at_door(int who, int lot)
{
    const int index = building(lot);
    const Vector2 door = building_door(game.town.objects[index],game.town.flipped[index]), p = game.walkers[who].position;
    CHECK(p.x == door.x && p.y == door.y && !resident_available(&game,who));
}

// He comes out where he went in, onto the step in front of that door.
static void step_out(int who, int lot)
{
    const Walker *w = &game.walkers[who];
    const int index = building(lot);
    CHECK(w->phase == EXIT_HOUSE && !w->doorway && !w->at_work);
    at_door(who,lot);
    CHECK(street_at_entrance(w->cell,game.town.objects[index],game.town.flipped[index]));
    CHECK(day_owned(day,w->cell) && town_at(&game.town,footprints,w->cell) < 0);
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,who) && w->phase == STROLL && !w->venue);
    CHECK(w->position.x == w->cell.x && w->position.y == w->cell.y);
}

// Up to the doorstep, on open ground and without a transfer.
static void walk_there(int who, int lot)
{
    const Walker *w = &game.walkers[who];
    const IndoorJob *job = day_errand(day,who);
    for (int i = 0; i < 2*TRIP_LIMIT && w->phase != ENTER_HOUSE; ++i) {
        CHECK(job->phase == WORK_GOING && !job->ticks && !day_away(day,who) && resident_available(&game,who));
        CHECK(town_at(&game.town,footprints,w->cell) < 0);
        walk_step(&game,1);
    }
    CHECK(w->phase == ENTER_HOUSE && !w->teleport && w->doorway == 1);
    const int index = building(lot);
    const Vector2 door = building_door(game.town.objects[index],game.town.flipped[index]);
    CHECK(street_at_entrance(w->cell,game.town.objects[index],game.town.flipped[index]));
    CHECK(hypotf(w->cell.x-door.x,w->cell.y-door.y) < 1.5f);
}

static void go_in(int who, int lot, int row)
{
    const Walker *w = &game.walkers[who];
    walk_step(&game,DOOR_TICKS-2);
    CHECK(day->outfit_jobs[row].phase == WORK_GOING);
    game.dirty = false;
    walk_step(&game,1);
    CHECK(w->at_work && day_away(day,who) && day->outfit_jobs[row].phase == WORK_INSIDE && game.dirty);
    CHECK(day->outfit_jobs[row].ticks == outfit_job_defs[row].ticks && game.speech == SPEECH_NONE);
    at_door(who,lot);
}

static void collect(int row)
{
    const int coins = day->kitchen.coins;
    Payout paid;
    CHECK(day_outfit_job_claim(day,row,&paid) && !day_outfit_job_claim(day,row,&paid));
    CHECK(day->kitchen.coins == coins+outfit_job_defs[row].reward.coins && day_valid(day));
}

/* ---- to the Jail --------------------------------------------------------------------- */

static void jail(int facing)
{
    const int row = job_row(13);
    const Walker *w = &game.walkers[SPONGEBOB];
    IndoorJob *job = &day->outfit_jobs[row];
    open_town(facing);
    CHECK(day_outfit_job_start(day,row));
    // Loaded on the way, he sets out again.
    walk_step(&game,40);
    CHECK(job->phase == WORK_GOING && w->phase == RETURN_HOME);
    reload();
    walk_step(&game,4);
    CHECK(job->phase == WORK_GOING && w->phase == RETURN_HOME && w->elapsed == 4);
    // The Jail moves in the middle of a step, and he's changed by then.
    const Vector2 before = w->position;
    CHECK(outfit_wear(day,SPONGEBOB,-1));
    move(JAIL_LOT,(Cell){13,21},facing);
    CHECK(w->position.x == before.x && w->position.y == before.y);
    walk_there(SPONGEBOB,JAIL_LOT);
    go_in(SPONGEBOB,JAIL_LOT,row);
    CHECK(w->venue == JAIL_LOT+1);

    // Loaded inside, he's still in there, not at home. The Jail takes him along when it moves.
    work_step(day,100);
    reload();
    walk_step(&game,1);
    CHECK(w->at_work && w->venue == JAIL_LOT+1 && job->ticks == outfit_job_defs[row].ticks-100);
    CHECK(outfit_worn(day,SPONGEBOB) == -1);
    at_door(SPONGEBOB,JAIL_LOT);
    const int turn = (facing+1)%4;
    move(JAIL_LOT,(Cell){20,21},turn);
    at_door(SPONGEBOB,JAIL_LOT);
    CHECK(work_step(day,job->ticks) && job->phase == WORK_READY);
    // Paid while he's still on the threshold, he doesn't jump home.
    collect(row);
    walk_step(&game,1);
    step_out(SPONGEBOB,JAIL_LOT);
}

// Man Ray lives there and works behind the same door. Both come out at once, side by side.
static void jail_with_man_ray(int facing)
{
    const int row = job_row(13);
    const Walker *a = &game.walkers[SPONGEBOB], *b = &game.walkers[MAN_RAY];
    open_town(facing);
    CHECK(day_work_start(day,MAN_RAY) && day_work_enter(day,MAN_RAY) && day_outfit_job_start(day,row));
    home_start();
    walk_there(SPONGEBOB,JAIL_LOT);
    go_in(SPONGEBOB,JAIL_LOT,row);
    CHECK(b->at_work && day->work[MAN_RAY].phase == WORK_INSIDE);
    CHECK(work_step(day,outfit_job_defs[row].ticks) && day->work[MAN_RAY].phase == WORK_READY);
    walk_step(&game,1);
    CHECK(a->phase == EXIT_HOUSE && b->phase == EXIT_HOUSE && (a->cell.x != b->cell.x || a->cell.y != b->cell.y));
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,SPONGEBOB) && resident_available(&game,MAN_RAY));
    collect(row);
    CHECK(day_work_claim(day,MAN_RAY,NULL) && day_valid(day));
}

// Past the old border, routes come from the whole city.
static void jail_in_city(int facing)
{
    const int row = job_row(13);
    const Walker *w = &game.walkers[SPONGEBOB];
    open_town(facing);
    day->kitchen.coins = 1000000;
    game.city = city_import(day,42);
    CityQuote land;
    CHECK(game.city && city_attach(game.city,day));
    CHECK(city_quote(game.city,(Cell){1,-1},&land) && city_purchase(game.city,land));
    home_start();
    CHECK(day_outfit_job_start(day,row));
    walk_there(SPONGEBOB,JAIL_LOT);
    go_in(SPONGEBOB,JAIL_LOT,row);
    walk_reset(&game);
    CHECK(w->at_work && w->venue == JAIL_LOT+1);
    at_door(SPONGEBOB,JAIL_LOT);
    CHECK(work_step(day,outfit_job_defs[row].ticks));
    walk_step(&game,1);
    step_out(SPONGEBOB,JAIL_LOT);
    collect(row);
    city_free(game.city);
    game.city = NULL;
}

// Its whole front faces land that isn't ours. He pops to the door instead of walking around it.
static void jail_at_edge(void)
{
    const int row = job_row(13);
    const Walker *w = &game.walkers[SPONGEBOB];
    open_town(0);
    move(JAIL_LOT,(Cell){23,21},0);
    stand((Cell){24,25},(Cell){14,8});
    CHECK(day_outfit_job_start(day,row));
    walk_step(&game,1);
    const Vector2 door = building_door(game.town.objects[building(JAIL_LOT)],0);
    CHECK(w->phase == ENTER_HOUSE && w->teleport && hypotf(w->position.x-door.x,w->position.y-door.y) < .5f);
    walk_step(&game,DOOR_TICKS-1);
    CHECK(w->at_work && day->outfit_jobs[row].phase == WORK_INSIDE);
    at_door(SPONGEBOB,JAIL_LOT);
    CHECK(work_step(day,outfit_job_defs[row].ticks));
    walk_step(&game,1);
    CHECK(day_owned(day,w->cell) && town_at(&game.town,footprints,w->cell) < 0);
    walk_step(&game,DOOR_TICKS);
    CHECK(resident_available(&game,SPONGEBOB) && w->phase == STROLL);
    collect(row);
}

// Boxed in, he gives up after a while: unpaid, but free for anything.
static void no_way(void)
{
    const int row = job_row(13);
    const Cell corner = {26,26};
    const IndoorJob *job = &day->outfit_jobs[row];
    for (int worn = 0; worn < 2; ++worn) {
        open_town(0);
        CHECK(day_move(day,&game.town,3,(Cell){25,26}) && day_move(day,&game.town,4,(Cell){26,25}));
        stand(corner,(Cell){14,8});
        CHECK(day_outfit_job_start(day,row));
        if (!worn) CHECK(outfit_wear(day,SPONGEBOB,-1));
        const int coins = day->kitchen.coins, xp = day->kitchen.xp;
        walk_step(&game,TRIP_LIMIT/2-SIM_HZ);
        // He looks for a way again after a pause, not on every tick.
        int pause = SIM_HZ;
        for (int i = 0; i < SIM_HZ; ++i) {
            walk_step(&game,1);
            if (game.walkers[SPONGEBOB].rest < pause) pause = game.walkers[SPONGEBOB].rest;
        }
        CHECK(!pause && job->phase == WORK_GOING && job->ticks == TRIP_LIMIT/2);
        // A reload doesn't start the count over.
        static uint8_t data[DAY_SAVE_BYTES];
        static FirstDay loaded;
        CHECK(day_decode(&loaded,data,day_encode(day,data)));
        *day = loaded;
        stand(corner,(Cell){14,8});
        CHECK(job->ticks == TRIP_LIMIT/2);
        walk_step(&game,TRIP_LIMIT-TRIP_LIMIT/2-1);
        CHECK(job->phase == WORK_GOING && job->ticks == TRIP_LIMIT-1);
        game.dirty = false;
        walk_step(&game,1);
        CHECK(job->phase == WORK_IDLE && !job->ticks && game.dirty && day_valid(day));
        CHECK(day->kitchen.coins == coins && day->kitchen.xp == xp && resident_available(&game,SPONGEBOB));
        CHECK(day_outfit_job(day,SPONGEBOB) == -1 && !day_working(day,SPONGEBOB));
        CHECK(worn ? day_outfit_job_start(day,row) : !day_outfit_job_start(day,row) && day_leash_start(day,LEASH_GARY));
    }
}

/* ---- Squidward at the Krusty Krab ------------------------------------------------------ */

static void krusty_krab(void)
{
    const int row = job_row(226);
    const Walker *w = &game.walkers[SQUIDWARD];
    IndoorJob *job = &day->outfit_jobs[row];
    open_town(0);
    CHECK(day_outfit_job_start(day,row));
    walk_step(&game,40);
    reload();
    walk_there(SQUIDWARD,JOB_KRUSTY_KRAB);
    go_in(SQUIDWARD,JOB_KRUSTY_KRAB,row);
    CHECK(w->venue == -1);
    // Loaded inside and back in his usual clothes, he leaves through the same door.
    CHECK(outfit_wear(day,SQUIDWARD,-1));
    reload();
    walk_step(&game,1);
    CHECK(w->at_work && w->venue == -1 && job->phase == WORK_INSIDE);
    at_door(SQUIDWARD,JOB_KRUSTY_KRAB);
    // Moving his own house doesn't pull him out.
    move(SQUIDWARD_LOT,(Cell){15,4},0);
    at_door(SQUIDWARD,JOB_KRUSTY_KRAB);
    CHECK(work_step(day,job->ticks));
    walk_step(&game,1);
    step_out(SQUIDWARD,JOB_KRUSTY_KRAB);
    collect(row);

    // Loaded with the pickup waiting, he's back in the street.
    open_town(0);
    CHECK(day_outfit_job_start(day,row) && day_work_enter(day,SQUIDWARD) && work_step(day,outfit_job_defs[row].ticks));
    reload();
    CHECK(resident_available(&game,SQUIDWARD) && !w->at_work && !w->venue && job->phase == WORK_READY);
    walk_step(&game,SIM_HZ);
    collect(row);
}

/* ---- at home and around town ----------------------------------------------------------- */

// The way to his own door is the ordinary one, so this only checks where he works.
static void at_home(int did)
{
    const int row = job_row(did), who = job_worker(row), lot = outfit_job_defs[row].place;
    const Walker *w = &game.walkers[who];
    CHECK(lot == day_home_lot(who));
    open_town(0);
    CHECK(day_outfit_job_start(day,row));
    for (int i = 0; i < 2*TRIP_LIMIT && w->phase != ENTER_HOUSE; ++i) walk_step(&game,1);
    go_in(who,lot,row);
    CHECK(!w->venue && outfit_wear(day,who,-1));
    reload();
    walk_step(&game,1);
    CHECK(w->at_work && !w->venue);
    at_door(who,lot);
    CHECK(work_step(day,day->outfit_jobs[row].ticks));
    walk_step(&game,1);
    step_out(who,lot);
    collect(row);
}

// He keeps going without a break, in sight and on open ground.
static void around_town(int did)
{
    const int row = job_row(did), who = job_worker(row);
    const Walker *w = &game.walkers[who];
    const IndoorJob *job = &day->outfit_jobs[row];
    open_town(0);
    CHECK(day_outfit_job_start(day,row) && job->phase == WORK_OUTSIDE);
    for (int part = 0; part < 2; ++part) {
        int steps = 0, still = 0;
        Cell last = w->cell;
        for (int i = 0; i < 60*SIM_HZ; ++i) {
            const Vector2 before = w->position;
            walk_step(&game,1);
            CHECK(resident_available(&game,who) && w->phase == STROLL && !w->at_work && !day_away(day,who));
            CHECK(town_at(&game.town,footprints,w->cell) < 0);
            still += w->position.x == before.x && w->position.y == before.y;
            steps += w->cell.x != last.x || w->cell.y != last.y;
            last = w->cell;
        }
        CHECK(steps > 30 && still < 5*SIM_HZ && job->phase == WORK_OUTSIDE);
        // It isn't Squidward's parade, so nobody hears a clarinet.
        CHECK(day->work[who].phase == WORK_IDLE && !game.clarinet_left);
        CHECK(outfit_wear(day,who,-1));
        reload();
    }
    CHECK(work_step(day,job->ticks) && job->phase == WORK_READY);
    walk_step(&game,SIM_HZ);
    CHECK(resident_available(&game,who));
    collect(row);
}

/* ---- rent ------------------------------------------------------------------------------ */

static int *rent(int who) { return who == SPONGEBOB ? &day->rent : &day->squidward_rent; }

// The job comes first, wherever he is. Then he goes home for the rent, and the pickup waits.
static void rent_due(int did, bool on_the_way)
{
    const int row = job_row(did), who = job_worker(row), place = outfit_job_defs[row].place, home = day_home_lot(who);
    const Walker *w = &game.walkers[who];
    const IndoorJob *job = &day->outfit_jobs[row];
    open_town(0);
    CHECK(day_outfit_job_start(day,row));
    if (on_the_way) walk_step(&game,20);
    else if (place != JOB_WANDER) {
        walk_there(who,place);
        go_in(who,place,row);
    }
    *rent(who) = 1;
    CHECK(day_rent_step(day,1) && day->visits[who] == -1 && day_valid(day));
    reload();
    if (on_the_way) {
        walk_there(who,place);
        go_in(who,place,row);
    }
    walk_step(&game,VISIT_TICKS);
    CHECK(day->visits[who] == -1 && job->phase == (place == JOB_WANDER ? WORK_OUTSIDE : WORK_INSIDE));
    CHECK(work_step(day,job->ticks) && job->phase == WORK_READY);
    walk_step(&game,1);
    if (place != JOB_WANDER) step_out(who,place);
    for (int i = 0; i < 3*TRIP_LIMIT && day->visits[who] < 0; ++i) {
        CHECK(day->visits[who] > -TRIP_LIMIT);
        walk_step(&game,1);
    }
    CHECK(day->visits[who] == VISIT_TICKS && !w->at_work && !w->venue);
    at_door(who,home);
    CHECK(day_take_rent(day,who) && !day_take_rent(day,who) && job->phase == WORK_READY);
    walk_step(&game,17);
    reload();
    CHECK(day->visits[who] == VISIT_TICKS-17 && job->phase == WORK_READY);
    at_door(who,home);
    walk_step(&game,day->visits[who]);
    step_out(who,home);
    collect(row);
}

int main(void)
{
    for (int facing = 0; facing < 4; ++facing) jail(facing);
    for (int facing = 0; facing < 4; ++facing) jail_with_man_ray(facing);
    for (int facing = 0; facing < 4; ++facing) jail_in_city(facing);
    jail_at_edge();
    no_way();
    krusty_krab();
    static const int home[] = {14,224,227}, wander[] = {12,225}, away[] = {13,226};
    for (int i = 0; i < 3; ++i) at_home(home[i]);
    for (int i = 0; i < 2; ++i) around_town(wander[i]);
    for (int i = 0; i < 2; ++i) rent_due(wander[i],false);
    for (int i = 0; i < 2; ++i) for (int way = 0; way < 2; ++way) rent_due(away[i],way);
    puts("Outfit walks passed.");
    return 0;
}
