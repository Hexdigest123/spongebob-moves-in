/* HEX-600: the critic's walk to the Krusty Krab, his notes, the menus around them and a nervous Mr. Krabs. */
#include "core/city_internal.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/streets.h"
#include "editor.h"
#include "render/art.h"
#include "ui/widgets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { FAST = 20, PATIENCE = CRITIC_TICKS/FAST+2*TRIP_LIMIT };
static Game game;
static Art art;
static FirstDay *const d = &game.day;
static Walker *const critic = &game.walkers[GENE];
static CriticVisit *const visit = &game.day.critic;

static void enter(void)
{
    FirstDay day = *d;
    City *city = game.city;
    game_init(&game);
    *d = day;
    game.city = city;
    game.mode = STORY;
    game.walk_seed = 145;
    CHECK(day_valid(d) && day_town(d,&game.town));
    camera_home(&game.camera);
    story_neighbors(&game);
}

static void setup(int facing)
{
    city_free(game.city);
    game = (Game){0};
    day_init(d);
    d->kitchen.xp = 900;
    d->harvests = 63;
    d->lots[PINEAPPLE_LOT] = (Cell){11,21};
    d->lots[DAVE_LOT] = (Cell){9,11};
    d->wishes[DAVE].served = 1;
    d->lots[BAKERY_LOT] = (Cell){20,9};
    d->sectors |= 1<<1;
    CHECK(day_clear(d,(Cell){10,2},0));
    d->lots[PATRICK_LOT] = (Cell){15,21};
    d->lots[CINEMA_LOT] = (Cell){20,20};
    CHECK(day_welcome_gene(d) && day_town(d,&game.town));
    if (facing) CHECK(day_move_facing(d,&game.town,0,d->opening[0],facing));
    enter();
}

static void reload(void)
{
    const char *path = "critic-walk-test.town";
    CHECK(day_save(d,path));
    day_init(d);
    CHECK(day_load(d,path) && !remove(path));
    enter();
}

// One frame per tick, in the order of the running game.
static void play(int ticks)
{
    while (ticks-- > 0) {
        ++game.clock.ticks;
        mood_step(&game,1);
        animate_steps(&game,1);
        day_advance(d,1,game.fast);
        if (game.following) story_follow_camera(&game);
        CHECK(day_valid(d));
    }
}

static void until(int phase)
{
    for (int t = 0; visit->phase != phase; ++t) {
        CHECK(t < PATIENCE && visit->phase && visit->phase < phase);
        play(1);
    }
}

static Vector2 entrance(void)
{
    return building_door(game.town.objects[0],game.town.flipped[0]);
}

static bool at_door(void)
{
    Vector2 door = entrance();
    return critic->position.x == door.x && critic->position.y == door.y;
}

// Beside the original restaurant and below its middle, with his face to it.
static void in_front(void)
{
    Footprint f = oriented(footprints[KRUSTY_KRAB],game.town.flipped[0]);
    Cell at = d->opening[0], c = critic->cell;
    CHECK(critic->phase == STROLL && !critic->teleport && !critic->at_work);
    CHECK(critic->position.x == c.x && critic->position.y == c.y);
    Vector2 p = project(c.x-at.x-(f.w-1)*.5f,c.y-at.y-(f.h-1)*.5f);
    CHECK(fabsf(p.x) >= 80 && fabsf(p.x) <= 240 && p.y >= 32 && p.y <= 144);
    CHECK(critic->left == (p.x > 0) && !critic->uphill);
    CHECK(town_at(&game.town,footprints,c) < 0 && resident_available(&game,GENE));
}

static void claim_once(void)
{
    int coins = d->kitchen.coins, xp = d->kitchen.xp, done = visit->done;
    CHECK(critic_returned(&game));
    editor_action(&game,(Action){ACT_CRITIC_CLAIM,GENE});
    CHECK(d->kitchen.coins == coins+40 && d->kitchen.xp == xp+10 && visit->done == done+1 && !visit->phase);
    editor_action(&game,(Action){ACT_CRITIC_CLAIM,GENE});
    CHECK(d->kitchen.coins == coins+40 && visit->done == done+1 && day_valid(d));
}

// Walk, look, notes, door, inside, out again, verdict. Every step is there to
// see, in this order and in every direction the restaurant can face.
static void steps(int facing)
{
    setup(facing);
    game.fast = true;
    CHECK(day_critic_start(d));
    int began[CRITIC_READY+1] = {0}, phase = CRITIC_GOING;
    bool notes_outside = false;
    for (int t = 1; phase < CRITIC_READY; ++t) {
        CHECK(t < 4*PATIENCE && !critic_returned(&game));
        play(1);
        if (visit->phase != phase) {
            CHECK(visit->phase == phase+1);
            began[phase = visit->phase] = t;
        }
        CHECK(!critic->teleport);
        if (phase == CRITIC_LOOKING) {
            in_front();
            CHECK(critic->left == !(facing & 1)); // On the side of the Enter sign.
        } else if (phase == CRITIC_INSIDE) CHECK(critic->at_work && at_door() && !resident_available(&game,GENE));
        else if (phase == CRITIC_LEAVING) notes_outside |= resident_available(&game,GENE);
        else if (critic->phase == ENTER_HOUSE)
            CHECK(phase == CRITIC_ENTERING && street_at_entrance(critic->cell,game.town.objects[0],facing));
        else CHECK(resident_available(&game,GENE) && town_at(&game.town,footprints,critic->cell) < 0);
    }
    CHECK(abs(began[CRITIC_ENTERING]-began[CRITIC_LOOKING]-CRITIC_LOOK_TICKS) <= 1);
    CHECK(abs(began[CRITIC_LEAVING]-began[CRITIC_INSIDE]-CRITIC_TICKS/FAST) <= 1);
    CHECK(abs(began[CRITIC_READY]-began[CRITIC_LEAVING]-CRITIC_LEAVE_TICKS) <= 1);
    CHECK(notes_outside && critic->phase == STROLL && !visit->done);
    claim_once();
    play(5*SIM_HZ);
    CHECK(critic->phase == STROLL && !critic->at_work && !critic->venue);
}

// Closing the game in the middle of a step leads back to that step.
static void reopened(int facing)
{
    for (int phase = CRITIC_GOING; phase <= CRITIC_READY; ++phase) {
        setup(facing);
        d->work_done[GENE] = 4;
        d->cooldown[GENE] = 900;
        CHECK(day_critic_start(d));
        game.fast = true;
        until(phase);
        play(phase == CRITIC_LOOKING ? 100 : phase == CRITIC_INSIDE ? 500 : 20);
        CHECK(visit->phase == phase);
        CriticVisit before = *visit;
        int food = d->wishes[GENE].food, rent = d->gene_rent, reviews = d->cooldown[GENE];
        for (int again = 0; again < 2; ++again) {
            reload();
            CHECK(!memcmp(visit,&before,sizeof before));
            if (phase == CRITIC_LOOKING || phase == CRITIC_ENTERING) in_front();
            if (phase == CRITIC_INSIDE) CHECK(critic->at_work && at_door());
            if (phase == CRITIC_LEAVING) CHECK(at_door() && !resident_available(&game,GENE));
            if (phase == CRITIC_READY) CHECK(resident_available(&game,GENE) && critic_returned(&game));
        }
        CHECK(d->work_done[GENE] == 4 && d->cooldown[GENE] == reviews && d->gene_rent == rent && d->wishes[GENE].food == food);
        game.fast = true;
        until(CRITIC_READY);
        claim_once();
        CHECK(d->work_done[GENE] == 4 && visit->done == 1);
        reload();
        CHECK(!visit->phase && visit->done == 1 && visit->cooldown == ACTIVITY_COOLDOWN_TICKS);
        CHECK(!day_critic_claim(d,NULL) && !day_critic_start(d));
    }
}

// The window lost the focus or the computer slept. The day moves on, while his
// figure still stands where it was.
static void woken(void)
{
    static const int away[] = {1,CRITIC_LOOK_TICKS,CRITIC_LOOK_TICKS+CRITIC_TICKS-90,
                               CRITIC_LOOK_TICKS+CRITIC_TICKS+30,3*CRITIC_TICKS};
    for (int phase = CRITIC_GOING; phase <= CRITIC_READY; ++phase)
        for (size_t i = 0; i < sizeof away/sizeof *away; ++i) {
            setup(0);
            CHECK(day_critic_start(d));
            game.fast = true;
            until(phase);
            play(5);
            game.fast = false;
            CHECK(visit->phase == phase);
            d->saved_at = 1000;
            day_elapsed(d,1000+away[i]);
            CHECK(day_valid(d) && (phase == CRITIC_GOING) == (visit->phase == CRITIC_GOING));
            game.fast = true;
            if (visit->phase < CRITIC_READY) until(CRITIC_READY);
            for (int t = 0; !critic_returned(&game); ++t) {
                CHECK(t < SIM_HZ);
                play(1);
            }
            play(2*SIM_HZ);
            CHECK(critic->phase == STROLL && !critic->at_work && resident_available(&game,GENE));
            claim_once();
            play(3*SIM_HZ);
            CHECK(resident_available(&game,GENE));
        }
}

// Put the restaurant on the free site nearest to this one.
static void move_to(Cell wanted, int facing)
{
    Cell best = {-1,-1};
    for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i) {
        Cell c = {i%TOWN_SIZE,i/TOWN_SIZE};
        FirstDay day = *d;
        Town town = game.town;
        if (!day_move_facing(&day,&town,0,c,facing)) continue;
        if (best.x < 0 || abs(c.x-wanted.x)+abs(c.y-wanted.y) < abs(best.x-wanted.x)+abs(best.y-wanted.y)) best = c;
    }
    CHECK(best.x >= 0 && day_move_facing(d,&game.town,0,best,facing));
    walk_layout_changed(&game,KRUSTY_KRAB);
}

static void moved(void)
{
    // He was on the way, or still looking: both start again at the new address.
    for (int phase = CRITIC_GOING; phase <= CRITIC_LOOKING; ++phase) {
        setup(0);
        CHECK(day_critic_start(d));
        until(phase);
        play(60);
        CHECK(visit->phase == phase);
        Vector2 stood = critic->position;
        Cell old = d->opening[0];
        move_to((Cell){12,3},1); // The empty parcel in the north.
        CHECK(old.y-d->opening[0].y > 8 && visit->phase == CRITIC_GOING);
        CHECK(critic->position.x == stood.x && critic->position.y == stood.y); // No jump.
        until(CRITIC_LOOKING);
        in_front();
        CHECK(visit->ticks >= CRITIC_LOOK_TICKS-1);
        game.fast = true;
        until(CRITIC_INSIDE);
        CHECK(at_door());
    }

    // Turned on the spot, he goes on where he was if he can still see it well.
    setup(0);
    CHECK(day_critic_start(d));
    until(CRITIC_LOOKING);
    play(100);
    int left = visit->ticks;
    CHECK(day_move_facing(d,&game.town,0,d->opening[0],2));
    walk_layout_changed(&game,KRUSTY_KRAB);
    CHECK(visit->phase == CRITIC_LOOKING && visit->ticks == left);
    in_front();

    // With his notes done, only the door matters. Inside and out he keeps the building.
    game.fast = true;
    until(CRITIC_ENTERING);
    play(5);
    move_to((Cell){12,3},0);
    CHECK(visit->phase == CRITIC_ENTERING);
    until(CRITIC_INSIDE);
    CHECK(at_door());
    play(100);
    left = visit->ticks;
    Vector2 door = entrance();
    move_to((Cell){12,14},3);
    CHECK(visit->ticks == left && at_door() && (door.x != entrance().x || door.y != entrance().y));
    play(1);
    CHECK(critic->at_work && at_door());
    until(CRITIC_LEAVING);
    play(1);
    CHECK(at_door());
    move_to((Cell){12,3},0);
    until(CRITIC_READY);
    CHECK(resident_available(&game,GENE) && town_at(&game.town,footprints,critic->cell) < 0);
    claim_once();
}

// The nearer restaurant is a branch. He still inspects the original.
static void several(void)
{
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t) && day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->sectors = 0xffff;
    d->kitchen.coins = 1000000000;
    d->kitchen.xp = passport_xp(PASSPORT_LAST);
    d->harvests = 63;
    d->kitchen.stock[BURGER] = 1;
    game.city = city_import(d,11);
    CHECK(game.city && city_attach(game.city,d) && day_town(d,t));
    CHECK(day_build(d,t,(Object){DAVE_HOME,20,21}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}) && day_clear(d,(Cell){26,9},0));
    const Object sites[] = {
        {JAIL,9,9}, {MOAI,10,1}, {ROCK_HOME,15,1}, {NET_STORE,12,5}, {GOO_SIGN,16,4}, {CINEMA,23,17},
        {JUDY_HOME,0,0}, {HARRY_HOME,2,0}, {TREEDOME,18,0}, {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0},
        {BOATING_SCHOOL,0,9}, {PUFF_HOME,0,16}, {MUSEUM,0,20}, {CHUM_BUCKET,0,29}, {MARKET,31,0}
    };
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(d,t,sites[i]));
    d->larry_met = 1;
    CHECK(day_build(d,t,(Object){GYM,0,25}));
    CHECK(day_welcome_gene(d) && day_welcome_neptune(d) && passport_claim(d,PASSPORT_LAST,NULL));
    CHECK(city_sync_story(game.city,t));
    for (int i = 0; i < 5; ++i) {
        CHECK(city_house_buy(game.city,t,(Cell){3+3*i,33},0));
        city_houses_away(game.city,HOUSE_BUILD,false);
    }
    city_street_step(game.city,HOUSE_DOOR,false);
    CivilianWish *wish = &game.city->homes[0].wish;
    wish->served = 20;
    wish->offer = 21;
    wish->previous = wish->food;
    CHECK(city_occupied_homes(game.city) == 5 && city_served(game.city) == 20);
    CityId branch = 0;
    Cell at = {0};
    for (int y = 14; y < 32 && !branch; ++y)
        for (int x = 27; x < 33 && !branch; ++x)
            branch = city_branch_buy(game.city,t,GRILL,2,at = (Cell){x,y},0);
    CHECK(branch);
    city_houses_away(game.city,branch_duration(GRILL),false);
    CHECK(city_branch_welcome(game.city,branch));
    camera_home(&game.camera);
    story_neighbors(&game);
    Cell from = critic->cell, first = d->opening[0];
    CHECK(abs(from.x-at.x)+abs(from.y-at.y) < abs(from.x-first.x)+abs(from.y-first.y));
    CHECK(day_critic_start(d));
    game.fast = true;
    until(CRITIC_LOOKING);
    in_front();
    until(CRITIC_INSIDE);
    CHECK(at_door());
    until(CRITIC_READY);
    claim_once();
}

static void blocked(void)
{
    // Shut in by two garden plots, he gives up after half a minute.
    setup(0);
    CHECK(day_move(d,&game.town,3,(Cell){25,26}) && day_move(d,&game.town,4,(Cell){26,25}));
    game.neighbors[GENE] = (Cell){26,26};
    walk_reset(&game);
    CHECK(critic->cell.x == 26 && critic->cell.y == 26 && day_critic_start(d));
    play(TRIP_LIMIT-1);
    CHECK(visit->phase == CRITIC_GOING && visit->ticks == TRIP_LIMIT-1);
    reload(); // The time he has been held up is saved, too.
    game.neighbors[GENE] = (Cell){26,26};
    walk_reset(&game);
    CHECK(visit->ticks == TRIP_LIMIT-1);
    game.dirty = false;
    play(1);
    CHECK(game.dirty && !visit->phase && !visit->done && !visit->cooldown && critic->phase == STROLL);
    CHECK(day_critic_start(d)); // No pause for an attempt.

    // In the southern corner there's no room to stand back. He goes straight in.
    setup(0);
    move_to((Cell){24,22},2);
    CHECK(d->opening[0].x == 24 && d->opening[0].y == 22 && day_critic_start(d));
    game.fast = true;
    int seen = 0;
    for (int t = 0; visit->phase != CRITIC_INSIDE; ++t) {
        CHECK(t < PATIENCE && visit->phase);
        seen |= 1<<visit->phase;
        play(1);
    }
    CHECK(seen == 1<<CRITIC_GOING && at_door());
    until(CRITIC_READY);
    claim_once();

    // The same if he was taking notes when the game closed. The time away counts.
    for (int away = 0; away < 2; ++away) {
        setup(0);
        move_to((Cell){24,22},2);
        CHECK(day_critic_start(d) && day_critic_arrive(d));
        play(1);
        *visit = (CriticVisit){.phase=CRITIC_LOOKING,.ticks=100};
        reload();
        CHECK(visit->phase == CRITIC_ENTERING && day_valid(d));
        if (away) {
            d->saved_at = 1000;
            day_elapsed(d,1000+2*CRITIC_TICKS);
            CHECK(visit->phase == CRITIC_READY);
        }
        game.fast = true;
        if (!away) {
            until(CRITIC_INSIDE);
            CHECK(at_door());
            until(CRITIC_READY);
        }
        for (int t = 0; !critic_returned(&game); ++t) {
            CHECK(t < SIM_HZ);
            play(1);
        }
        claim_once();
    }
}

// Somebody stands on the best spot when he sets off. Most people move on, so he
// heads there anyway. He makes do with another one if they stay.
static void crowded(void)
{
    setup(0);
    CHECK(day_critic_start(d));
    until(CRITIC_LOOKING);
    Cell spot = critic->cell;
    for (int stays = 0; stays < 2; ++stays) {
        setup(0);
        Walker *w = &game.walkers[SPONGEBOB];
        w->cell = spot;
        w->position = (Vector2){spot.x,spot.y};
        w->rest = stays ? TRIP_LIMIT*2 : 4*SIM_HZ;
        CHECK(day_critic_start(d));
        until(CRITIC_LOOKING);
        in_front();
        CHECK((critic->cell.x == spot.x && critic->cell.y == spot.y) == !stays);
        until(CRITIC_INSIDE);
        CHECK(at_door());
    }
}

// Neither the camera nor the length of a frame may change what he does.
static void unwatched(void)
{
    static Game watched;
    setup(1);
    CHECK(day_critic_start(d));
    Game start = game;
    game.camera.zoom = ZOOM_MAX;
    game.following = GENE+1;
    game.fast = true;
    until(CRITIC_READY);
    watched = game;
    game = start;
    game.camera = (TownCamera){project(-40,60),0};
    game.fast = true;
    until(CRITIC_READY);
    CHECK(!memcmp(critic,&watched.walkers[GENE],sizeof *critic) && !memcmp(visit,&watched.day.critic,sizeof *visit));
    CHECK(game.clock.ticks == watched.clock.ticks);

    for (int frame = 2; frame <= 8; frame += 3) {
        game = start;
        game.fast = true;
        int ticks = 0, seen = 0;
        for (; visit->phase != CRITIC_READY; ticks += frame) {
            CHECK(ticks < 4*PATIENCE);
            animate_steps(&game,frame);
            day_advance(d,frame,true);
            seen |= 1<<visit->phase;
        }
        CHECK(seen == ((1<<(CRITIC_READY+1))-1-1) && abs(ticks-(int)watched.clock.ticks) < 3*frame);
    }
}

static bool find(ActionType type, Vector2 *at)
{
    Rectangle v = view_bounds();
    for (float y = v.y+4; y < v.y+v.height; y += 8)
        for (float x = v.x+4; x < v.x+v.width; x += 8) {
            game.pointer = *at = (Vector2){x,y};
            if (menus(&game,&art,false).type == type) return true;
        }
    return false;
}

static bool offered(ActionType type) { return find(type,&(Vector2){0}); }

static void choose(ActionType type)
{
    Vector2 at;
    if (!find(type,&at)) fprintf(stderr,"No control for action %d\n",type);
    CHECK(find(type,&at));
    game.pointer = at;
    editor_action(&game,menus(&game,&art,false));
}

static void tasks(void)
{
    editor_action(&game,(Action){ACT_RESIDENT,GENE});
    CHECK(game.activity_open && game.focus_who == GENE);
}

static void close_panels(void)
{
    for (int i = 0; i < 4 && (game.panel != NO_PANEL || game.activity_open); ++i) {
        editor_action(&game,(Action){ACT_CLOSE,0});
        if (game.panel == NO_PANEL) game.activity_open = false;
    }
    CHECK(game.panel == NO_PANEL);
}

static void controls(void)
{
    // From his menu to the walk, with the camera on him.
    setup(0);
    tasks();
    CHECK(offered(ACT_WORK_PANEL));
    choose(ACT_CRITIC_PANEL);
    CHECK(game.panel == WORK_PANEL && game.worker == GENE && game.critic_preview && !visit->phase);
    CHECK(!offered(ACT_WORK_START) && !offered(ACT_CRITIC_CLAIM));
    editor_action(&game,(Action){ACT_WORK_START,GENE}); // This panel is for the other task.
    CHECK(d->work[GENE].phase == WORK_IDLE);
    close_panels();
    editor_action(&game,(Action){ACT_CRITIC_START,GENE}); // Only from the panel.
    CHECK(!visit->phase);
    tasks();
    choose(ACT_CRITIC_PANEL);
    game.meals[GENE].left = 9;
    CHECK(!offered(ACT_CRITIC_START));
    editor_action(&game,(Action){ACT_CRITIC_START,GENE});
    CHECK(!visit->phase);
    game.meals[GENE].left = 0;
    game.dirty = false;
    choose(ACT_CRITIC_START);
    CHECK(visit->phase == CRITIC_GOING && game.dirty && game.panel == NO_PANEL && game.following == GENE+1);
    CHECK(strstr(game.message,"The critic"));
    play(30);
    CHECK(critic->elapsed || critic->remaining);
    Vector2 seen = project(critic->position.x,critic->position.y);
    CHECK(game.following == GENE+1 && fabsf(game.camera.center.x-seen.x) < .01f);

    // Busy: no review meanwhile, and nothing to collect until he's back outside.
    game.fast = true;
    for (int phase = CRITIC_GOING; phase < CRITIC_READY; ++phase) {
        if (visit->phase != phase) until(phase);
        CHECK(offered(ACT_CRITIC_PANEL) && !offered(ACT_CRITIC_CLAIM)); // The timer at the restaurant.
        if (phase != CRITIC_INSIDE && phase != CRITIC_LEAVING) {
            tasks();
            CHECK(offered(ACT_CRITIC_PANEL) && !offered(ACT_WORK_PANEL));
        }
        close_panels();
        editor_action(&game,(Action){ACT_CRITIC_PANEL,GENE});
        CHECK(game.panel == WORK_PANEL && !offered(ACT_CRITIC_START) && !offered(ACT_CRITIC_CLAIM));
        close_panels();
        editor_action(&game,(Action){ACT_WORK_PANEL,GENE});
        CHECK(game.panel == WORK_PANEL && !game.critic_preview && !offered(ACT_WORK_START));
        editor_action(&game,(Action){ACT_WORK_START,GENE});
        editor_action(&game,(Action){ACT_CRITIC_CLAIM,GENE});
        CHECK(d->work[GENE].phase == WORK_IDLE && visit->phase == phase && !visit->done);
        close_panels();
        story_click(&game,day_lot_index(d,CINEMA_LOT));
        CHECK(game.panel == CINEMA_PANEL && offered(ACT_CRITIC_PANEL) && !offered(ACT_WORK_PANEL));
        close_panels();
    }
    CHECK(!game.following); // He went inside. The camera rests at the restaurant.

    // One verdict, from his bubble.
    until(CRITIC_READY);
    int coins = d->kitchen.coins, xp = d->kitchen.xp;
    choose(ACT_CRITIC_CLAIM);
    CHECK(visit->done == 1 && d->kitchen.coins == coins+40 && d->kitchen.xp == xp+10);
    CHECK(strstr(game.message,critic_verdict(1)) && strstr(game.message,"+40 coins") && strstr(game.message,"+10 XP"));
    CHECK(!offered(ACT_CRITIC_CLAIM) && !visit->phase && visit->cooldown);

    // Resting from the inspection, he can still write, and the other way round.
    tasks();
    choose(ACT_CRITIC_PANEL);
    CHECK(!offered(ACT_CRITIC_START));
    close_panels();
    tasks();
    choose(ACT_WORK_PANEL);
    CHECK(!game.critic_preview);
    choose(ACT_WORK_START);
    CHECK(d->work[GENE].phase == WORK_GOING && !visit->phase);
    visit->cooldown = 0;
    editor_action(&game,(Action){ACT_CRITIC_PANEL,GENE});
    CHECK(game.panel == WORK_PANEL && !offered(ACT_CRITIC_START));
    editor_action(&game,(Action){ACT_CRITIC_START,GENE});
    CHECK(!visit->phase);
    close_panels();

    // The next verdict from the panel. Before he's out, there's none.
    d->work[GENE] = (IndoorJob){0};
    walk_reset(&game);
    CHECK(day_critic_start(d));
    until(CRITIC_INSIDE);
    d->saved_at = 1000;
    day_elapsed(d,1000+2*CRITIC_TICKS);
    CHECK(visit->phase == CRITIC_READY && critic->at_work && !critic_returned(&game));
    editor_action(&game,(Action){ACT_CRITIC_PANEL,GENE});
    editor_action(&game,(Action){ACT_CRITIC_CLAIM,GENE});
    CHECK(visit->done == 1 && !offered(ACT_CRITIC_CLAIM));
    close_panels();
    play(SIM_HZ);
    editor_action(&game,(Action){ACT_CRITIC_PANEL,GENE});
    d->kitchen.coins = 2147483647;
    CHECK(!offered(ACT_CRITIC_CLAIM)); // No room in the wallet.
    d->kitchen.coins = coins;
    choose(ACT_CRITIC_CLAIM);
    CHECK(visit->done == 2 && strstr(game.message,critic_verdict(2)) && game.panel == NO_PANEL);
    for (int i = 1; i <= 4; ++i)
        for (int k = 1; k < i; ++k) CHECK(strcmp(critic_verdict(i),critic_verdict(k)));
    CHECK(critic_verdict(5) == critic_verdict(1) && critic_verdict(0) == critic_verdict(1));
}

// Rent and lunch come up while he works. Neither breaks the inspection.
static void interruptions(void)
{
    for (int phase = CRITIC_GOING; phase <= CRITIC_LEAVING; ++phase) {
        setup(0);
        CHECK(day_critic_start(d));
        game.fast = true;
        until(phase);
        d->gene_rent = 1;
        play(1);
        CHECK(!d->gene_rent && d->visits[GENE] == -1);
        until(CRITIC_READY);
        CHECK(day_take_rent(d,GENE) && critic_returned(&game));
        for (int t = 0; d->visits[GENE] < 0; ++t) { CHECK(t < PATIENCE); play(1); }
        CHECK(d->visits[GENE] > 0 && visit->phase == CRITIC_READY && !resident_available(&game,GENE));
        reload();
        CHECK(!critic->at_work && !resident_available(&game,GENE));
        play(VISIT_TICKS+SIM_HZ);
        claim_once();
    }
    setup(0);
    CHECK(day_critic_start(d));
    until(CRITIC_LOOKING);
    play(120);
    d->kitchen.stock[TOAST] = 1;
    CHECK(day_hungry(d,GENE) && meal_target(&game,GENE));
    story_drop(&game,GENE); // Nothing in hand.
    CHECK(!game.meals[GENE].left);
    game.drag_food = TOAST;
    story_drop(&game,GENE);
    CHECK(game.meals[GENE].left && d->wishes[GENE].served == 1 && visit->phase == CRITIC_LOOKING);
    in_front();
    game.fast = true;
    until(CRITIC_READY);
    claim_once();
}

static void nervous(void)
{
    setup(0);
    d->wishes[KRABS].wait = day_wish_wait_limit(d,FOOD_COUNT);
    d->wishes[KRABS].served = 1;
    int faces[FACE_COUNT] = {0};
    for (int t = 0; t < 60*SIM_HZ; ++t) { mood_step(&game,1); ++faces[game.moods[KRABS].face]; }
    CHECK(faces[FACE_NORMAL] && faces[FACE_HAPPY] && !faces[FACE_ANNOYED]);
    CHECK(day_critic_start(d) && day_critic_arrive(d));
    memset(faces,0,sizeof faces);
    int changes = 0, hold = 0;
    for (int t = 0; t < 60*SIM_HZ; ++t) {
        Face before = game.moods[KRABS].face;
        mood_step(&game,1);
        Face now = game.moods[KRABS].face;
        if (t < SIM_HZ) continue; // His last smile fades.
        ++faces[now];
        changes += now != before;
        hold = now == before ? hold+1 : 0;
        CHECK(hold < 2*SIM_HZ);
    }
    CHECK(!faces[FACE_NORMAL] && !faces[FACE_HAPPY] && faces[FACE_CURIOUS] && faces[FACE_ANNOYED] && changes > 30);
    // Only a meal helps, and only for a moment. With the critic gone he calms down.
    game.moods[KRABS].face = FACE_HAPPY;
    game.moods[KRABS].left = 3*SIM_HZ;
    mood_step(&game,SIM_HZ/3);
    CHECK(game.moods[KRABS].face == FACE_HAPPY);
    mood_step(&game,SIM_HZ);
    CHECK(game.moods[KRABS].face == FACE_CURIOUS || game.moods[KRABS].face == FACE_ANNOYED);
    *visit = (CriticVisit){.done=1};
    mood_step(&game,3*SIM_HZ);
    memset(faces,0,sizeof faces);
    for (int t = 0; t < 60*SIM_HZ; ++t) { mood_step(&game,1); ++faces[game.moods[KRABS].face]; }
    CHECK(faces[FACE_NORMAL] && faces[FACE_HAPPY] && !faces[FACE_ANNOYED]);
}

// Leaning back or over his notes, he stays on his feet and the pencil on the paper.
static void poses(void)
{
    RigData r;
    CHECK(rig_load(&r,"assets/desktop/rigs/gene.rig"));
    int feet[] = {rig_joint(&r,"BN_FOOT_L"),rig_joint(&r,"BN_FOOT_R")};
    int head = rig_joint(&r,"BN_HEAD");
    CHECK(feet[0] >= 0 && feet[1] >= 0 && head >= 0);
    RigMatrix rest[48], pose[48];
    rig_sample(&r,0,30,rest);
    for (int i = 0; i < 4; ++i) {
        CriticPose p = {.up=i == 0,.down=i == 1,.notes=i >= 2,.lines=i,.active=true};
        if (i == 3) p.up = .8f;
        memcpy(pose,rest,sizeof pose);
        rig_critic(&r,pose,p);
        for (int k = 0; k < 2; ++k) CHECK(!memcmp(&pose[feet[k]],&rest[feet[k]],sizeof *pose));
        CHECK(memcmp(&pose[head],&rest[head],sizeof *pose));
        float moved = hypotf(pose[head].m[0][3]-rest[head].m[0][3],pose[head].m[1][3]-rest[head].m[1][3]);
        CHECK(moved > 0 && moved < 1);
    }
    memcpy(pose,rest,sizeof pose);
    rig_critic(&r,pose,(CriticPose){0});
    for (int i = 0; i < r.bones; ++i)
        for (int k = 0; k < 12; ++k) CHECK(fabsf(pose[i].m[k/4][k%4]-rest[i].m[k/4][k%4]) < .0001f);
    rig_free(&r);
    Vector2 last = pencil_tip((CriticPose){.notes=1});
    for (int t = 1; t < 5*24; ++t) {
        Vector2 tip = pencil_tip((CriticPose){.notes=1,.lines=t/24.f});
        CHECK(fabsf(tip.x+3) < 9 && fabsf(tip.y-1) < 11 && hypotf(tip.x-last.x,tip.y-last.y) < 5);
        last = tip;
    }
}

int main(void)
{
    poses();
    for (int facing = 0; facing < 4; ++facing) {
        steps(facing);
        reopened(facing);
    }
    woken();
    moved();
    several();
    blocked();
    crowded();
    unwatched();
    controls();
    interruptions();
    nervous();
    puts("The critic's walk passed.");
    return 0;
}
