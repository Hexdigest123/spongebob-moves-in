/* HEX-324: the clarinet duel in a Story town, through the player's own controls. */
#include "editor.h"
#include "ui/widgets.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "core/quests.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Exercise the road tool's press, hold and release without a window.
static enum { UP, PRESS, HOLD, RELEASE } mouse;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mouse == PRESS)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (mouse == PRESS || mouse == HOLD))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && mouse == RELEASE)
#define IsKeyPressed(k) false
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) false
#define GetMouseWheelMove() 0
#include "platform/input.c"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static FirstDay *const day = &game.day;
static Walker *const host = &game.walkers[SQUIDWARD], *const rival = &game.walkers[SQUILLIAM];

// A second registered prize lets us fill a valid town before its first win.
// duel_rules_test and the preview use the game's own prize table.
const bool prize_kinds[MAX_KINDS] = {[RECORD_PLAYER]=true, [BENCH]=true};

static FirstDay neighbors(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    d.sectors = 0xffff;
    d.kitchen.coins = 100000;
    CHECK(day_town(&d,&t) && day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&t,(Object){DAVE_HOME,20,21}) && day_deliver(&d,DAVE,0,NULL));
    CHECK(day_build(&d,&t,(Object){BAKERY,20,9}) && day_clear(&d,(Cell){26,9},0));
    CHECK(day_build(&d,&t,(Object){MOAI,10,1}) && day_build(&d,&t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&d,&t,(Object){HAMMOCK,8,2}));
    while (d.wishes[SQUIDWARD].served < 2) {
        Wish *w = &d.wishes[SQUIDWARD];
        w->wait = 0;
        ++d.kitchen.stock[w->food];
        CHECK(day_deliver(&d,SQUIDWARD,w->served,NULL));
    }
    for (int step = 0; step < QUEST_STEPS; ++step) CHECK(day_quest_claim(&d,QUEST_STEPS*PEACE_AT_LAST+step,NULL));
    d.newcomer_line[0] = d.newcomer_line[1] = LINES_DONE;
    CHECK(day_build(&d,&t,(Object){TOWER_HOME,14,20}) && day_valid(&d));
    memset(d.visits,0,sizeof d.visits);
    return d;
}

static void open_town(void)
{
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 324;
    game.day = neighbors();
    game.city = city_import(day,11);
    CHECK(game.city && city_attach(game.city,day) && day_town(day,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
    game.lagoon_delay = INT_MAX/2; // Nobody wanders off to the beach.
}

static void act(ActionType type, int value) { editor_action(&game,(Action){type,value}); }

// A control the way the pointer would find it.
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

static void press(ActionType type)
{
    Vector2 at;
    CHECK(find(type,&at));
    game.pointer = at;
    editor_action(&game,menus(&game,&art,false));
}

static void run(int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        ++game.clock.ticks;
        walk_step(&game,1);
        encounter_step(&game,1);
    }
}

static void send(void)
{
    act(ACT_DUEL_PANEL,SQUILLIAM);
    act(ACT_DUEL_START,SQUIDWARD);
    CHECK(day->duel.phase == WORK_GOING && game.panel == NO_PANEL && game.dirty);
}

static void check_marks(void)
{
    CHECK(host->spar_reserved && rival->spar_reserved && !host->left && rival->left);
    CHECK(!host->elapsed && !rival->elapsed && host->phase == STROLL && rival->phase == STROLL);
    Vector2 a = project(host->position.x,host->position.y), b = project(rival->position.x,rival->position.y);
    CHECK(b.x-a.x == 128 && b.y == a.y);
    for (int i = 0; i < 3; ++i) { // Nobody and nothing stands on either mark or where the notes rise.
        Cell c = {host->cell.x+i,host->cell.y-i};
        CHECK(town_at(&game.town,footprints,c) < 0);
        for (int who = 0; who < RESIDENT_COUNT; ++who) {
            if (who == SQUIDWARD || who == SQUILLIAM || !resident_available(&game,who)) continue;
            Vector2 p = project(game.walkers[who].position.x,game.walkers[who].position.y), q = project(c.x,c.y);
            CHECK(fabsf(p.x-q.x) >= 63 || fabsf(p.y-q.y) >= 95);
        }
    }
}

static void meet(void)
{
    for (int i = 0; i < 40*SIM_HZ && day->duel.phase == WORK_GOING; ++i) {
        CHECK(!game.duel.plan);
        run(1);
    }
    CHECK(day->duel.phase == WORK_OUTSIDE && game.duel.plan == &duel_show && !game.duel.tick);
    check_marks();
}

static void start(void)
{
    open_town();
    send();
    meet();
}

/* ---- panels ----------------------------------------------------------------------- */

static void panels(void)
{
    open_town();
    CHECK(DUEL_TICKS == duel_length(&duel_show));
    // From Squilliam's menu straight to the pair tab.
    act(ACT_RESIDENT,SQUILLIAM);
    CHECK(game.activity_open && offered(ACT_DUEL_PANEL));
    press(ACT_DUEL_PANEL);
    CHECK(game.panel == WORK_PANEL && game.worker == SQUIDWARD && game.spar_preview);
    CHECK(offered(ACT_DUEL_START) && !offered(ACT_WORK_START) && offered(ACT_SPAR_PREVIEW));
    // Solo is still the parade. From there and back again.
    act(ACT_SPAR_PREVIEW,0);
    CHECK(!game.spar_preview && offered(ACT_WORK_START) && !offered(ACT_DUEL_START));
    act(ACT_DUEL_START,SQUIDWARD); // Only from its own tab.
    CHECK(!day->duel.phase && game.panel == WORK_PANEL);
    act(ACT_SPAR_PREVIEW,1);
    act(ACT_WORK_START,SQUIDWARD);
    CHECK(game.spar_preview && !day->work[SQUIDWARD].phase && game.panel == WORK_PANEL);
    // Whoever is busy puts it off, and the other jobs' previews are left alone.
    int *const busy[] = {&game.meals[SQUIDWARD].left,&game.meals[SQUILLIAM].left,&game.receiving[SQUILLIAM].left,
                         &day->visits[SQUIDWARD],&day->visits[SQUILLIAM]};
    for (size_t i = 0; i < sizeof busy/sizeof *busy; ++i) {
        *busy[i] = 5;
        CHECK(!offered(ACT_DUEL_START));
        act(ACT_DUEL_START,SQUIDWARD);
        CHECK(!day->duel.phase);
        *busy[i] = 0;
    }
    day->duel.cooldown = 1;
    CHECK(!offered(ACT_DUEL_START));
    day->duel.cooldown = 0;
    press(ACT_DUEL_START);
    CHECK(day->duel.phase == WORK_GOING && game.panel == NO_PANEL && strstr(game.message,"clarinet duel"));
    Vector2 stage;
    CHECK(duel_position(&game,&stage) && fabsf(project(stage.x,stage.y).x-game.camera.center.x) < 1);

    // While it's on there's one panel for both, without tabs, and a timer that leads there.
    meet();
    CHECK(offered(ACT_DUEL_PANEL) && !offered(ACT_WORK_CLAIM));
    act(ACT_WORK_PANEL,SQUIDWARD);
    CHECK(game.panel == WORK_PANEL && game.spar_preview && !offered(ACT_SPAR_PREVIEW) && !offered(ACT_WORK_START));
    act(ACT_SPAR_PREVIEW,0);
    CHECK(game.spar_preview);
    act(ACT_CLOSE,0);
    act(ACT_WORK_PANEL,SQUILLIAM);
    press(ACT_DUEL_PANEL);
    CHECK(game.worker == SQUIDWARD && game.spar_preview);
    // An open panel doesn't stop the music.
    int tick = game.duel.tick;
    run(20);
    CHECK(game.duel.tick == tick+20);
    act(ACT_CLOSE,0);
    // The timer keeps clear of the whole stage at every zoom.
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
        game.camera = (TownCamera){project(stage.x,stage.y),zoom};
        Vector2 p;
        CHECK(find(ACT_DUEL_PANEL,&p));
        CHECK(!CheckCollisionPointRec(p,resident_box(&game,SQUIDWARD)) && !CheckCollisionPointRec(p,resident_box(&game,SQUILLIAM)));
    }

    // The result waits on Squidward and doesn't keep either of them from working.
    run(DUEL_TICKS-game.duel.tick);
    CHECK(day->duel.phase == WORK_READY && !game.duel.plan);
    run(1);
    CHECK(!host->spar_reserved && !rival->spar_reserved);
    story_watch_duel(&game);
    CHECK(offered(ACT_DUEL_CLAIM));
    act(ACT_WORK_PANEL,SQUIDWARD);
    CHECK(!game.spar_preview && offered(ACT_WORK_START) && !offered(ACT_DUEL_CLAIM));
    act(ACT_SPAR_PREVIEW,1);
    CHECK(offered(ACT_DUEL_CLAIM) && !offered(ACT_DUEL_START));
    act(ACT_CLOSE,0);
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    CHECK(!storage_cards(&game));
    act(ACT_DUEL_CLAIM,SQUIDWARD); // The bubble on the map
    CHECK(day->kitchen.coins == coins+12 && day->kitchen.xp == xp+6 && game.cue == CUE_COLLECT);
    CHECK(strstr(game.message,"Record Player") && storage_cards(&game) == 1 && prizes_stored(day,RECORD_PLAYER) == 1);
    act(ACT_DUEL_CLAIM,SQUIDWARD);
    CHECK(day->kitchen.coins == coins+12 && !offered(ACT_DUEL_CLAIM));

    // Next time there's the usual pay, and the message doesn't promise more.
    day->duel = (DuelJob){.phase=WORK_READY};
    act(ACT_DUEL_PANEL,SQUILLIAM);
    press(ACT_DUEL_CLAIM);
    CHECK(day->kitchen.coins == coins+24 && !strstr(game.message,"Record Player") && storage_cards(&game) == 1);
}

static void tuxedo(void)
{
    open_town();
    act(ACT_TUXEDO_PANEL,SQUIDWARD);
    CHECK(game.tuxedo_preview && !offered(ACT_SPAR_PREVIEW) && !offered(ACT_DUEL_START));
    act(ACT_SPAR_PREVIEW,1);
    CHECK(!game.spar_preview);
    press(ACT_TUXEDO_START);
    act(ACT_DUEL_PANEL,SQUILLIAM);
    CHECK(!game.tuxedo_preview && game.spar_preview && !offered(ACT_DUEL_START));
    act(ACT_DUEL_START,SQUIDWARD);
    CHECK(!day->duel.phase && day_tuxedo_running(day));
    act(ACT_CLOSE,0);
    CHECK(day_work_enter(day,SQUIDWARD));
    day_production_step(day,TUXEDO_TICKS,false);
    act(ACT_DUEL_PANEL,SQUILLIAM);
    CHECK(!offered(ACT_DUEL_START) && !offered(ACT_TUXEDO_CLAIM));
    act(ACT_CLOSE,0);
    act(ACT_TUXEDO_PANEL,SQUIDWARD);
    press(ACT_TUXEDO_CLAIM);
    CHECK(outfit_wear(day,SQUIDWARD,OUTFIT_TUXEDO));
    send();
    meet();
    run(DUEL_TICKS);
    // Pan past the edge while Squidward moves on to his parade. Collect on the HUD.
    CHECK(day->duel.phase == WORK_READY && day_work_start(day,SQUIDWARD));
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; zoom += ZOOM_MAX-ZOOM_MIN) {
        for (int side = -1; side <= 1; side += 2) {
            game.camera = (TownCamera){project(host->position.x,host->position.y),zoom};
            game.camera.center.x += side*VIEW_W/(2*zoom_scale(zoom));
            CHECK(CheckCollisionRecs(resident_box(&game,SQUIDWARD),view_bounds()) && offered(ACT_DUEL_CLAIM));
        }
    }
    game.camera = (TownCamera){project(0,0),ZOOM_MAX};
    CHECK(!CheckCollisionRecs(resident_box(&game,SQUIDWARD),view_bounds()));
    Vector2 at;
    CHECK(find(ACT_DUEL_CLAIM,&at) && at.y > 572 && at.x > 520 && at.x < 753);
    press(ACT_DUEL_CLAIM);
    CHECK(day->duel.cooldown && day_working(day,SQUIDWARD) && outfit_worn(day,SQUIDWARD) == OUTFIT_TUXEDO);
}

static void full_storage(void)
{
    start();
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(day,BENCH));
    run(DUEL_TICKS);
    CHECK(day_valid(day) && !day_duel_prize(day) && day->duel.phase == WORK_READY);
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    act(ACT_DUEL_PANEL,SQUILLIAM);
    press(ACT_DUEL_CLAIM);
    CHECK(day->duel.phase == WORK_IDLE && day->duel.cooldown == DUEL_PAUSE);
    CHECK(day->kitchen.coins == coins+12 && day->kitchen.xp == xp+6);
    CHECK(strstr(game.message,"No room for the Record Player"));
    CHECK(prize_count(day,BENCH) == PRIZE_LIMIT && !prize_count(day,RECORD_PLAYER));
    CHECK(!day_duel_claim(day,NULL,NULL));

    uint8_t bytes[DAY_SAVE_BYTES];
    size_t size = day_encode(day,bytes);
    CHECK(size && day_decode(day,bytes,size) && day_valid(day));
    CHECK(day->duel.phase == WORK_IDLE && day->duel.cooldown == DUEL_PAUSE && !day_duel_claim(day,NULL,NULL));
    CHECK(prize_count(day,BENCH) == PRIZE_LIMIT && !prize_count(day,RECORD_PLAYER));
    CHECK(day->kitchen.coins == coins+12 && day->kitchen.xp == xp+6 && !day_duel_prize(day));
    // Only the fixture can make room. Placing or storing never removes a prize.
    day->prizes[PRIZE_LIMIT-1] = (Prize){0};
    CHECK(day_valid(day) && day_duel_prize(day));
    day_production_step(day,DUEL_PAUSE,false);
    send();
    meet();
    run(DUEL_TICKS);
    press(ACT_DUEL_CLAIM);
    CHECK(strstr(game.message,"You won") && day->kitchen.coins == coins+24 && day->kitchen.xp == xp+12);
    CHECK(prizes_stored(day,RECORD_PLAYER) == 1 && prize_count(day,-1) == PRIZE_LIMIT);
    CHECK(!day_duel_prize(day) && day_valid(day));
}

/* ---- the show on the street ------------------------------------------------------- */

static void clock_and_meals(void)
{
    // Same ticks, same show, however many of them fall into one frame.
    const int steps[] = {1,2,7,60};
    for (int s = 0; s < 4; ++s) {
        start();
        game.fast = s == 1;
        for (int left = 420; left > 0; left -= steps[s]) walk_step(&game,steps[s]);
        CHECK(game.duel.tick == 420 && day->duel.ticks == DUEL_TICKS-420);
        check_marks();
    }

    // Either of them eating holds up both. The notes in the air get their time.
    for (int i = 0; i < 2; ++i) {
        int who = i ? SQUILLIAM : SQUIDWARD;
        start();
        run(200);
        game.meals[who] = (Meal){.left=MEAL_TICKS};
        for (int t = 1; t < MEAL_TICKS; ++t) {
            run(1);
            CHECK(game.duel.tick == 200 && game.duel.halt == 200 && game.duel.rest == (t < DUEL_FADE ? t : DUEL_FADE));
            CHECK(duel_note_age(&game.duel,190,200,0) == 10+game.duel.rest);
        }
        CHECK(!duel_note_left(&game.duel,190,0) && duel_note_left(&game.duel,201,0) == 1);
        run(1);
        CHECK(game.duel.tick == 201 && !game.clarinet_left); // No tune after a meal, he's playing one already.
        CHECK(!duel_note_left(&game.duel,190,0));
        run(50);
        // A second stop doesn't bring back what had faded in the first.
        game.receiving[who].left = GIFT_TICKS;
        run(10);
        CHECK(game.duel.tick == 251 && game.duel.halt == 251 && game.duel.gone == 200 && game.duel.rest == 10);
        CHECK(!duel_note_left(&game.duel,190,0) && duel_note_left(&game.duel,240,0) == 1);
        run(GIFT_TICKS);
        CHECK(game.duel.tick > 251 && day->duel.phase == WORK_OUTSIDE);
        check_marks();
    }

    // The tune he plays after a meal comes to its end before they begin.
    open_town();
    game.clarinet_left = CLARINET_TICKS;
    send();
    run(CLARINET_TICKS-1);
    CHECK(day->duel.phase == WORK_GOING && game.clarinet_left == 1);
    meet();
}

static void moved(void)
{
    start();
    run(300);
    // Pick up the Tower and put it down elsewhere. They play on in front of it.
    int tower = day_lot_index(day,SQUILLIAM_LOT);
    const Cell sites[] = {{26,28},{4,26},{14,20}};
    for (int i = 0; i < 3; ++i)
        for (int facing = 0; facing < 4; ++facing) {
            CHECK(day_move_facing(day,&game.town,tower,sites[i],facing) && story_layout_changed(&game,TOWER_HOME));
            check_marks();
            CHECK(hypotf(host->position.x-sites[i].x-1,host->position.y-sites[i].y-3) <= 6);
            CHECK(day->duel.phase == WORK_OUTSIDE && game.duel.tick == 300);
        }
    // Something put on a mark moves them on as well.
    Cell a = host->cell;
    CHECK(day_build(day,&game.town,(Object){SIGN,a.x,a.y}) && story_layout_changed(&game,SIGN));
    check_marks();
    CHECK(a.x != host->cell.x || a.y != host->cell.y);
    run(DUEL_TICKS-300);
    CHECK(day->duel.phase == WORK_READY);

    // Not a single free place in town: nothing starts, and the way there is given up in the end.
    open_town();
    // The three places lie in a row, so every second row of plots around both homes blocks them all.
    for (int home = 0; home < 2; ++home) {
        Cell at = day->lots[home ? SQUIDWARD_LOT : SQUILLIAM_LOT];
        for (int y = at.y-6; y <= at.y+10; ++y)
            for (int x = at.x-6; x <= at.x+10; ++x) {
                if (y%2 || !town_inside((Cell){x,y})) continue;
                game.town.paths[y][x] = false;
                town_place(&game.town,footprints,(Object){GARDEN,x,y},-1);
            }
    }
    Vector2 p;
    CHECK(!duel_position(&game,&p));
    act(ACT_DUEL_PANEL,SQUILLIAM);
    act(ACT_DUEL_START,SQUIDWARD);
    CHECK(!day->duel.phase && strstr(game.message,"room"));
    CHECK(day_duel_start(day));
    walk_step(&game,TRIP_LIMIT-1);
    CHECK(day->duel.phase == WORK_GOING && day->duel.ticks == TRIP_LIMIT-1);
    walk_step(&game,1);
    CHECK(!day->duel.phase && !day->duel.ticks && !day->duel.cooldown && !day_working(day,SQUIDWARD));
    CHECK(!day_duel_claim(day,NULL,NULL));
}

static void resumed(void)
{
    // Closed on the way there or in the middle of the show: it goes on where it was.
    open_town();
    send();
    run(3);
    walk_reset(&game);
    meet();
    run(500);
    walk_reset(&game);
    check_marks();
    CHECK(game.duel.plan && game.duel.tick == 500 && !game.duel.rest);
    // The time in between counts, and more than enough of it leaves the result.
    day->saved_at = 1000;
    day_elapsed(day,1100);
    duel_sync(&game);
    CHECK(game.duel.tick == 600);
    day_elapsed(day,1000+3600*SIM_HZ);
    duel_sync(&game);
    CHECK(!game.duel.plan && day->duel.phase == WORK_READY);
    run(3*SIM_HZ);
    CHECK(!host->spar_reserved && !rival->spar_reserved && day->duel.phase == WORK_READY);
    CHECK(host->remaining || rival->remaining || host->elapsed || rival->elapsed); // Back to their strolls.
}

/* ---- the audience ----------------------------------------------------------------- */

static int crowd(void)
{
    int n = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) n += (game.encounters.crowd >> i) & 1;
    return n;
}

// Put somebody on a free cell so many cells from the notes.
static bool stand(int who, float near, float far)
{
    Vector2 stage = {host->position.x+1,host->position.y-1};
    Walker *w = &game.walkers[who];
    for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i) {
        Cell c = {(i*7+who*131)%TOWN_SIZE,((i*7+who*131)/TOWN_SIZE*5+who)%TOWN_SIZE};
        float d = hypotf(c.x-stage.x,c.y-stage.y);
        if (d < near || d > far || town_at(&game.town,footprints,c) >= 0 || walk_obscured(&game.town,project(c.x,c.y))) continue;
        bool free_cell = true;
        for (int other = 0; other < RESIDENT_COUNT; ++other)
            if (other != who && resident_available(&game,other) &&
                hypotf(game.walkers[other].position.x-c.x,game.walkers[other].position.y-c.y) < 2) free_cell = false;
        if (!free_cell) continue;
        *w = (Walker){.phase=STROLL,.cell=c,.position={c.x,c.y},.duration=15};
        return true;
    }
    return false;
}

static void watchers(void)
{
    static const int cast[] = {SPONGEBOB,PATRICK,DAVE,KRABS};
    start();
    for (int i = 0; i < 4; ++i) CHECK(stand(cast[i],4.1f,4.9f));
    // Nobody freezes in mid-stride. Each of them finishes the step first.
    run(1);
    CHECK(!crowd());
    run(2*SIM_HZ);
    CHECK(crowd() == 4 && !(game.encounters.crowd & (1u << SQUIDWARD | 1u << SQUILLIAM)));
    // They stand still, look at the players and don't get in their way.
    Vector2 at[4];
    for (int i = 0; i < 4; ++i) at[i] = game.walkers[cast[i]].position;
    run(100);
    check_marks();
    Vector2 stage = {host->position.x+1,host->position.y-1};
    for (int i = 0; i < 4; ++i) {
        Vector2 p = game.walkers[cast[i]].position;
        CHECK(p.x == at[i].x && p.y == at[i].y && encounter_holds(&game,cast[i]));
        if (p.x-p.y != stage.x-stage.y) CHECK(encounter_left(&game,cast[i]) == (p.x-p.y > stage.x-stage.y));
        CHECK(!day_working(day,cast[i]) && ui_activity_available(&game,cast[i]));
    }
    // Work, a meal or a click comes first, at once. Only work costs them their place.
    CHECK(day_work_start(day,DAVE) && !encounter_holds(&game,DAVE));
    run(2);
    CHECK(crowd() == 3 && !(game.encounters.crowd & (1u << DAVE)));
    game.meals[PATRICK].left = 5;
    game.focus_who = KRABS;
    game.focus_left = 100;
    CHECK(!encounter_holds(&game,PATRICK) && !encounter_holds(&game,KRABS));
    run(10);
    CHECK(crowd() == 3 && encounter_holds(&game,PATRICK) && !encounter_holds(&game,KRABS)); // Done eating
    CHECK(day_work_start(day,KRABS));
    run(1);
    CHECK(crowd() == 2 && !(game.encounters.crowd & (1u << KRABS))); // Sent to work from his menu
    game.focus_left = 0;
    // Recheck the distance even for a listener who already has a place.
    CHECK(stand(PATRICK,2,2.9f));
    duel_watch(&game);
    CHECK(!(game.encounters.crowd & (1u << PATRICK)));
    CHECK(stand(PATRICK,6.5f,9));
    run(1);
    CHECK(!(game.encounters.crowd & (1u << PATRICK)));
    // After the last note everybody walks on by themselves.
    run(DUEL_TICKS-game.duel.tick);
    CHECK(day->duel.phase == WORK_READY);
    run(1);
    CHECK(!crowd() && !encounter_holds(&game,SPONGEBOB));
    Vector2 from = game.walkers[SPONGEBOB].position;
    run(10*SIM_HZ);
    Vector2 to = game.walkers[SPONGEBOB].position;
    CHECK(from.x != to.x || from.y != to.y);
}

// Nobody on the way to work waits behind a listener or walks around one. They step aside.
static void overtaken(void)
{
    start();
    Walker *krabs = &game.walkers[KRABS], *patrick = &game.walkers[PATRICK];
    CHECK(stand(KRABS,5,9) && day_work_start(day,KRABS));
    Cell step = {0}, ahead = {0};
    for (int t = 0; !step.x && !step.y; ++t) {
        CHECK(t < 20*SIM_HZ && day->work[KRABS].phase == WORK_GOING);
        run(1);
        if (krabs->phase != RETURN_HOME || krabs->elapsed || krabs->remaining < 5) continue;
        Cell at[4] = {krabs->cell};
        for (int i = 1; i < 4; ++i) at[i] = krabs->route[krabs->remaining-i];
        Cell d = {at[1].x-at[0].x,at[1].y-at[0].y};
        if (at[2].x-at[1].x != d.x || at[2].y-at[1].y != d.y || at[3].x-at[2].x != d.x || at[3].y-at[2].y != d.y ||
            walk_obscured(&game.town,project(at[2].x,at[2].y))) continue;
        step = d;
        ahead = at[2];
    }
    *patrick = (Walker){.phase=STROLL,.cell=ahead,.position={ahead.x,ahead.y},.duration=15,.remaining=1,
                        .route={{ahead.x+step.x,ahead.y+step.y}}};
    game.encounters.crowd = 1u << PATRICK;
    CHECK(encounter_holds(&game,PATRICK));
    int steps = krabs->remaining;
    run(1);
    CHECK((game.encounters.aside & (1u << PATRICK)) && !encounter_holds(&game,PATRICK));
    for (int t = 1; day->work[KRABS].phase == WORK_GOING; ++t) {
        CHECK(t < 15*SIM_HZ && krabs->remaining <= steps);
        run(1);
    }
    CHECK(day->work[KRABS].phase == WORK_INSIDE && game.duel.plan);
    CHECK((patrick->cell.x != ahead.x || patrick->cell.y != ahead.y) && encounter_holds(&game,PATRICK)); // He listens on.
}

static void other_jobs(void)
{
    open_town();
    day->kitchen.xp = 1900;
    CHECK(day_build(day,&game.town,(Object){CINEMA,23,17}) && day_welcome_gene(day));
    CHECK(day_build(day,&game.town,(Object){NET_STORE,12,5}) && day_build(day,&game.town,(Object){TREEDOME,18,0}));
    CHECK(story_layout_changed(&game,TREEDOME));
    story_neighbors(&game);
    send();
    meet();
    game.encounters.crowd = 0;
    CHECK(stand(GENE,4,5) && stand(SPONGEBOB,4,5) && stand(PATRICK,4,5));
    duel_watch(&game);
    CHECK(encounter_holds(&game,GENE) && encounter_holds(&game,SPONGEBOB) && encounter_holds(&game,PATRICK));
    CHECK(day_critic_start(day) && day_critic_arrive(day));
    CHECK(day_fish_start(day,PATRICK,false) && day_spar_start(day));
    for (int i = 0; i < 30*SIM_HZ; ++i) {
        run(1);
        CHECK(!(game.encounters.crowd & ((1u<<GENE)|(1u<<SPONGEBOB)|(1u<<PATRICK)|(1u<<SANDY))));
        CHECK(!encounter_holds(&game,GENE) && game.duel.plan);
    }
    CHECK(day->work[SANDY].phase == WORK_SPAR && game.walkers[PATRICK].phase == FISHING);
    day_production_step(day,work_duration(SANDY),false);
    int trip = day_trip(day,PATRICK);
    CHECK(day->work[SANDY].phase == WORK_SPAR_READY && trip >= 0 && !day->trips[trip].ticks);
}

// Keep production, visits and moods in step with the walk, including at 20x.
static void live(int ticks)
{
    while (ticks-- > 0) {
        ++game.clock.ticks;
        int shore = shore_reaction(&game);
        mood_step(&game,1);
        animate_steps(&game,1);
        day_wish_step(day,1);
        story_finds_step(&game,1);
        city_street_step(game.city,1,game.fast);
        day_advance_meal(day,1,game.fast,shore);
        companion_step(&game,1);
        encounter_step(&game,1);
        story_outfits(&game);
    }
}

static void crowded_tower(bool fast)
{
    open_town();
    game.fast = fast;
    game.walk_seed = 2936*7919;
    story_neighbors(&game);
    live(1120);
    send();
    for (int t = 0; t < 40*SIM_HZ && day->duel.phase == WORK_GOING; ++t) live(1);
    live(160);
    CHECK(game.duel.tick == 160 && crowd() && day_valid(day));
}

// The street route goes straight through Squidward's mark. A local pass
// can't rejoin it, but there's a clear way to the Rock around the Tower.
static void past_stage(bool fast)
{
    crowded_tower(fast);
    Cell a = host->cell, b = rival->cell;
    if (!fast) CHECK(a.x == 17 && a.y == 24);
    act(ACT_WORK_PANEL,PATRICK);
    press(ACT_WORK_START);
    CHECK(day->work[PATRICK].phase == WORK_GOING);
    Walker *p = &game.walkers[PATRICK];
    bool rerouted = false;
    while (day->work[PATRICK].phase == WORK_GOING) {
        CHECK(game.duel.plan && host->spar_reserved && rival->spar_reserved);
        CHECK(host->cell.x == a.x && host->cell.y == a.y && rival->cell.x == b.x && rival->cell.y == b.y);
        bool blocked = !p->elapsed && !p->rest && p->cell.x == 16 && p->cell.y == 25 && p->remaining &&
                       p->route[p->remaining-1].x == 17 && p->route[p->remaining-1].y == 25;
        live(1);
        if (blocked) {
            CHECK(!p->passing && p->remaining && (p->route[p->remaining-1].x != 17 || p->route[p->remaining-1].y != 25));
            rerouted = true;
        }
    }
    CHECK(fast || rerouted);
    CHECK(p->lifting && day->work[PATRICK].phase == WORK_OUTSIDE && game.duel.plan && day_valid(day));
}

// Match the traffic sweep's Net Store layout and launch times. The live
// clock also advances visits, so use the Story controls when it's running.
static void store_commute(int seed, int who, bool fast, void (*step)(int))
{
    open_town();
    day->kitchen.xp = 1900;
    CHECK(day_build(day,&game.town,(Object){NET_STORE,12,5}) && story_layout_changed(&game,NET_STORE));
    game.fast = fast;
    game.walk_seed = seed*7919;
    story_neighbors(&game);
    step(20*(seed%90));
    if (step == live) send();
    else {
        memset(day->visits,0,sizeof day->visits);
        CHECK(day_duel_start(day));
    }
    for (int t = 0; t < 40*SIM_HZ && day->duel.phase == WORK_GOING; ++t) step(1);
    CHECK(day->duel.phase == WORK_OUTSIDE);
    step(100+20*(seed%7));
    if (step == live) {
        // At 20x SpongeBob must finish his visit before the job is offered.
        if (seed == 3706 && fast) {
            CHECK(day->visits[who] == -1);
            for (int t = 0; day->visits[who] || game.walkers[who].phase == EXIT_HOUSE; ++t) {
                CHECK(t < DUEL_TICKS);
                live(1);
            }
        }
        act(ACT_WORK_PANEL,who);
        press(ACT_WORK_START);
    } else {
        memset(day->visits,0,sizeof day->visits);
        CHECK(day_work_start(day,who));
    }
    CHECK(day->work[who].phase == WORK_GOING && TRIP_LIMIT == 900);
}

// Seed 3729: Mr. Krabs and a listening Dave leave SpongeBob no way out.
static void count_money_start(bool fast, bool story)
{
    store_commute(3729,KRABS,fast,story ? live : run);
}

static void past_queue(bool fast, bool story)
{
    count_money_start(fast,story);
    void (*step)(int) = story ? live : run;
    Walker *k = &game.walkers[KRABS], *bob = &game.walkers[SPONGEBOB], *dave = &game.walkers[DAVE];
    IndoorJob *job = &day->work[KRABS];
    bool queued = !story || !fast, moved = false;
    for (int t = 0; job->phase == WORK_GOING; ++t) {
        CHECK(game.duel.plan && host->spar_reserved && rival->spar_reserved && job->ticks < TRIP_LIMIT);
        if (queued && t == 82) {
            CHECK(k->cell.x == 8 && k->cell.y == 20 && !k->elapsed && k->remaining);
            CHECK(k->route[k->remaining-1].x == 9 && k->route[k->remaining-1].y == 20);
            CHECK(bob->cell.x == 9 && bob->cell.y == 19 && !bob->elapsed && !encounter_holds(&game,SPONGEBOB));
            CHECK(dave->cell.x == 11 && dave->cell.y == 19 && encounter_holds(&game,DAVE));
        }
        if (queued && t >= 82 && !moved) {
            CHECK(encounter_holds(&game,DAVE) && !dave->elapsed && !bob->elapsed);
            if (k->elapsed) {
                CHECK(job->ticks >= SIM_HZ && !k->passing && k->remaining);
                CHECK(k->route[k->remaining-1].x == 7 && k->route[k->remaining-1].y == 20);
                moved = true;
            }
        }
        step(1);
    }
    CHECK(job->phase == WORK_INSIDE && k->at_work && day_valid(day));
    CHECK(!queued || moved);
}

// A click pauses Dave but keeps his place in the crowd. The audience bit
// alone mustn't make Mr. Krabs take the long route.
static void paused_listener(void)
{
    count_money_start(false,false);
    run(82);
    Walker *k = &game.walkers[KRABS];
    CHECK(encounter_holds(&game,DAVE) && k->remaining);
    game.focus_who = DAVE;
    game.focus_left = 3*SIM_HZ;
    run(2*SIM_HZ);
    CHECK((game.encounters.crowd & (1u<<DAVE)) && !encounter_holds(&game,DAVE));
    CHECK(day->work[KRABS].ticks == 2*SIM_HZ && !k->elapsed && k->remaining);
    CHECK(k->route[k->remaining-1].x == 9 && k->route[k->remaining-1].y == 20);
}

static void without_audience(int ticks)
{
    for (int t = 0; t < ticks; ++t) {
        run(1);
        game.encounters.crowd = game.encounters.aside = 0;
    }
}

// Squidward traps SpongeBob in front of Mr. Krabs (2673). Squilliam
// traps Dave in front of SpongeBob (3706, 3745). Neither musician moves.
static void past_musician(int seed, bool fast, void (*step)(int))
{
    int who = seed == 2673 ? KRABS : SPONGEBOB;
    store_commute(seed,who,fast,step);
    const Walker *w = &game.walkers[who], *ahead = &game.walkers[who == KRABS ? SPONGEBOB : DAVE];
    const IndoorJob *job = &day->work[who];
    Cell a = host->cell, b = rival->cell;
    Cell trap = who == KRABS ? (Cell){19,25} : (Cell){17,19};
    bool detoured = false;
    while (job->phase == WORK_GOING) {
        CHECK(game.duel.plan && host->spar_reserved && rival->spar_reserved && job->ticks < TRIP_LIMIT);
        CHECK(host->cell.x == a.x && host->cell.y == a.y && rival->cell.x == b.x && rival->cell.y == b.y);
        if (step == without_audience) CHECK(!game.encounters.crowd && !game.encounters.aside);
        int hops = w->remaining;
        bool stopped = w->phase == RETURN_HOME && hops && !w->elapsed && !w->rest;
        bool boxed = !ahead->elapsed && !ahead->remaining && ahead->cell.x == trap.x && ahead->cell.y == trap.y;
        int blocked = job->ticks;
        step(1);
        if (stopped && !w->elapsed && !w->passing && w->remaining > hops) {
            CHECK(boxed && blocked >= SIM_HZ && job->ticks == blocked+1);
            check_marks();
            detoured = true;
        }
    }
    CHECK(job->phase == WORK_INSIDE && w->at_work && day_valid(day));
    CHECK(detoured == (step != live || !fast)); // Only live 20x avoids the queue.
}

static void reload_town(const uint8_t *bytes, size_t size, bool fast, int seed)
{
    city_free(game.city);
    game_init(&game);
    CHECK(size && day_decode(day,bytes,size));
    game.city = city_import(day,11);
    CHECK(game.city && city_attach(game.city,day) && day_town(day,&game.town));
    game.mode = STORY;
    game.fast = fast;
    game.walk_seed = seed*7919;
    story_neighbors(&game);
    story_camera(&game.camera);
    city_wishes_init(game.city);
}

// In 2254 Patrick's other exits are blocked by Mr. Krabs, away from
// the stage. Keep the two remaining steps through this ordinary queue.
static void ordinary_queue(bool fast)
{
    store_commute(2254,SPONGEBOB,fast,live);
    live(1056);
    const Walker *w = &game.walkers[SPONGEBOB], *p = &game.walkers[PATRICK];
    CHECK(game.duel.plan && !encounter_holds(&game,KRABS) && day->work[SPONGEBOB].ticks >= SIM_HZ);
    CHECK(p->cell.x == 9 && p->cell.y == 18 && !p->elapsed && !p->remaining);
    CHECK(w->remaining == 2 && !w->elapsed && !w->rest);
    Cell route[] = {w->route[0],w->route[1]};
    live(SIM_HZ);
    CHECK(w->remaining == 2 && !w->elapsed && !memcmp(route,w->route,sizeof route));
    live(1157-1056-SIM_HZ);
    uint8_t bytes[DAY_SAVE_BYTES];
    size_t size = day_encode(day,bytes);
    for (int reload = 0; reload < 2; ++reload) {
        if (reload) reload_town(bytes,size,fast,777);
        CHECK(day->work[SPONGEBOB].phase == WORK_GOING && day->work[SPONGEBOB].ticks == 899);
        live(1);
        CHECK(day->work[SPONGEBOB].phase == WORK_IDLE && !day->cooldown[SPONGEBOB]);
        CHECK(!day_work_claim(day,SPONGEBOB,NULL) && day_valid(day));
    }
}

// Seed 2230: leave two rewards unclaimed so Dave strolls past the show.
// Reload the same Story image before each pair of job starts.
static size_t pending_rewards(uint8_t *bytes)
{
    open_town();
    day->kitchen.xp = 1900;
    CHECK(day_build(day,&game.town,(Object){NET_STORE,12,5}) && story_layout_changed(&game,NET_STORE));
    CHECK(day_work_start(day,KRABS) && day_work_start(day,DAVE));
    for (int t = 0; day->work[KRABS].phase != WORK_READY || day->work[DAVE].phase != WORK_READY; ++t) {
        CHECK(t < 13000);
        live(1);
    }
    for (int t = 0; day->visits[SPONGEBOB]; ++t) {
        CHECK(t < 3000);
        live(1);
    }
    live(SIM_HZ);
    return day_encode(day,bytes);
}

static void finish_jobs(void)
{
    bool danced = false, lifted = false;
    for (int t = 0; !danced || !lifted || game.duel.plan; ++t) {
        CHECK(t < 3000);
        live(1);
        CHECK(day->work[SPONGEBOB].phase != WORK_IDLE);
        CHECK(day->work[PATRICK].phase != WORK_IDLE);
        if (day->work[SPONGEBOB].phase == WORK_INSIDE && game.walkers[SPONGEBOB].at_work) danced = true;
        if (day->work[PATRICK].phase == WORK_OUTSIDE && game.walkers[PATRICK].lifting) lifted = true;
    }
    CHECK(day->duel.phase == WORK_READY && day_valid(day));
    CHECK(day->work[DAVE].phase == WORK_READY);
}

// At 527 the long detour cost SpongeBob his job. At 528 Patrick lost his.
static void overlapping_jobs(const uint8_t *bytes, size_t size, bool fast, int delay)
{
    reload_town(bytes,size,fast,2230);
    live(1400);
    send();
    for (int t = 0; t < 40*SIM_HZ && day->duel.phase == WORK_GOING; ++t) live(1);
    CHECK(day->duel.phase == WORK_OUTSIDE);
    live(180);
    act(ACT_WORK_PANEL,SPONGEBOB);
    press(ACT_WORK_START);
    live(delay);
    CHECK(day->work[SPONGEBOB].phase == WORK_GOING && !crowd());
    act(ACT_WORK_PANEL,PATRICK);
    press(ACT_WORK_START);
    CHECK(day->work[PATRICK].phase == WORK_GOING);

    finish_jobs();
    CHECK(day->work[KRABS].phase == WORK_READY);
}

// Selecting a walker pauses him until his panel opens. These eight ticks
// put Dave in the crossing just as SpongeBob is about to rejoin the street.
static void select_job(int who)
{
    act(ACT_RESIDENT,who);
    CHECK(game.activity_open && game.focus_who == who);
    live(8);
    story_deselect(&game);
    act(who == SQUILLIAM ? ACT_DUEL_PANEL : ACT_WORK_PANEL,who);
    live(10);
    press(who == SQUILLIAM ? ACT_DUEL_START : ACT_WORK_START);
    CHECK(game.panel == NO_PANEL && day_working(day,who));
}

typedef enum { PAVE, ERASE, ERASE_SAND, TURN_HAMMOCK, MOVE_TOWER } Edit;

// Erasing the second tile changes the route even though its first step
// is still (15,19). Paving in the distance leaves all six.
static void road_stroke(Edit edit)
{
    bool pave = edit == PAVE;
    Cell c = edit == ERASE ? (Cell){14,19} : (Cell){4,26};
    live(483-460);
    act(ACT_ROADS,0);
    if (!pave) act(ACT_ERASER,0);
    live(497-483);
    game.camera.center = project(c.x,c.y);
    game.pointer = cell_screen(game.camera,c.x,c.y);
    for (int t = 497; t < 500; ++t) {
        mouse = t == 497 ? PRESS : HOLD;
        editor_update(&game,&art,1.f/SIM_HZ);
        CHECK(game.painting == (edit != ERASE_SAND) && game.town.paths[c.y][c.x] == pave);
        live(1);
    }
    const Walker *w = &game.walkers[SPONGEBOB];
    CHECK(!w->elapsed && w->passing == 1 && w->remaining == 6 && w->rest == 5);
    CHECK(day->work[SPONGEBOB].ticks == 184);
    mouse = RELEASE;
    editor_update(&game,&art,1.f/SIM_HZ);
    mouse = UP;
    CHECK(!game.painting && !game.pressed && city_paved(game.city,c) == pave);
    CHECK(day->work[SPONGEBOB].ticks == 184);
}

static void edited_pass(const uint8_t *bytes, size_t size, bool fast, bool collect, Edit edit)
{
    reload_town(bytes,size,fast,2230);
    live(1400-18);
    select_job(SQUILLIAM);
    live(155+180-18);
    select_job(SPONGEBOB);
    CHECK(game.duel.tick == 180);
    live(315);
    if (collect) act(ACT_WORK_CLAIM,KRABS);
    live(460-315-18);
    select_job(PATRICK);
    const Walker *w = &game.walkers[SPONGEBOB];
    if (edit == MOVE_TOWER) {
        live(500-460);
        Cell mark = host->spar_mark;
        int tower = day_lot_index(day,SQUILLIAM_LOT);
        CHECK(w->passing == 1 && !w->elapsed && host->spar_reserved);
        CHECK(day_move_facing(day,&game.town,tower,(Cell){26,28},2) && story_layout_changed(&game,TOWER_HOME));
        CHECK(host->spar_reserved && (host->spar_mark.x != mark.x || host->spar_mark.y != mark.y));
        CHECK(!w->passing && !w->rest && day->work[SPONGEBOB].ticks == 184);
    } else if (edit == TURN_HAMMOCK) {
        live(503-460);
        int index = day_lot_index(day,HAMMOCK_LOT);
        CHECK(index >= 0 && !game.town.flipped[index]);
        game.hovered = index;
        act(ACT_FLIP,0);
        CHECK(game.tool == PLACE && game.pinned);
        live(10);
        act(ACT_CONFIRM,0);
        CHECK(game.tool == BROWSE && game.town.flipped[index] == 1);
    } else {
        road_stroke(edit);
    }
    live(1);
    if (edit == ERASE) CHECK(!w->passing && w->remaining != 6);
    else if (edit != MOVE_TOWER) {
        CHECK(!w->elapsed && w->cell.x == 15 && w->cell.y == 18);
        CHECK(w->passing == 1 && w->remaining == 6 && w->route[5].x == 15 && w->route[5].y == 19);
        if (edit != TURN_HAMMOCK) CHECK(w->rest == 4 && day->work[SPONGEBOB].ticks == 185);
    }
    if (game.tool == ROADS) {
        live(14);
        act(ACT_ROADS,0);
    }
    finish_jobs();
    CHECK(day->work[KRABS].phase == (collect ? WORK_IDLE : WORK_READY));
}

// With two passing steps left Mr. Krabs still needs the detour.
// Waiting here can cost Patrick his job when the Tower moves.
static void earlier_pass(void)
{
    open_town();
    game.walk_seed = 525*7919;
    story_neighbors(&game);
    live(1500);
    send();
    for (int t = 0; t < 40*SIM_HZ && day->duel.phase == WORK_GOING; ++t) live(1);
    live(100);
    CHECK(game.duel.tick == 100);
    act(ACT_WORK_PANEL,KRABS);
    press(ACT_WORK_START);
    live(408);
    CHECK(game.walkers[KRABS].passing == 2);
    live(21);
    act(ACT_WORK_PANEL,PATRICK);
    press(ACT_WORK_START);
    live(5);
    act(ACT_WORK_PANEL,DAVE);
    press(ACT_WORK_START);
    live(5);
    int tower = day_lot_index(day,SQUILLIAM_LOT);
    CHECK(day_move_facing(day,&game.town,tower,(Cell){26,28},1) && story_layout_changed(&game,TOWER_HOME));
    for (int t = 0; day->work[KRABS].phase == WORK_GOING || day->work[PATRICK].phase == WORK_GOING; ++t) {
        CHECK(t < 3000);
        live(1);
    }
    CHECK(day->work[KRABS].phase == WORK_INSIDE && game.walkers[KRABS].at_work);
    CHECK(day->work[PATRICK].phase == WORK_OUTSIDE && game.walkers[PATRICK].lifting);
    CHECK(day_working(day,DAVE) && day_valid(day));
}

static void moved_audience(bool fast)
{
    crowded_tower(fast);
    unsigned old = game.encounters.crowd;
    CHECK(crowd() == (fast ? 1 : 3));
    int tower = day_lot_index(day,SQUILLIAM_LOT);
    CHECK(day_move_facing(day,&game.town,tower,(Cell){26,28},0) && story_layout_changed(&game,TOWER_HOME));
    CHECK(game.duel.tick == 160 && !(game.encounters.crowd & old));
    for (int t = 160; t < DUEL_TICKS; ++t) {
        CHECK(game.duel.tick == t && host->spar_reserved && rival->spar_reserved);
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            if (!(game.encounters.crowd & (1u<<i))) continue;
            Vector2 p = game.walkers[i].position;
            float distance = hypotf(p.x-host->position.x-1,p.y-host->position.y+1);
            CHECK(distance >= 3 && distance <= 6);
        }
        live(1);
    }
    CHECK(!crowd() && !game.encounters.aside && day->duel.phase == WORK_READY && day_valid(day));

    // A layout edit can temporarily leave the active show without any marks.
    crowded_tower(fast);
    game.encounters.aside = 1u<<KRABS;
    host->spar_reserved = rival->spar_reserved = false;
    duel_watch(&game);
    CHECK(!crowd() && !game.encounters.aside && !encounter_holds(&game,PATRICK));
}

// Many towns, no matter where people happen to be. Never more than four, and it always ends.
static void busy_streets(void)
{
    int seen = 0;
    for (unsigned seed = 1; seed <= 25; ++seed) {
        open_town();
        game.walk_seed = seed*7919;
        story_neighbors(&game);
        run((int)(seed*37));
        send();
        meet();
        CHECK(day_work_start(day,DAVE) || day_working(day,DAVE) || day->visits[DAVE]);
        for (int i = 0; i < DUEL_TICKS; ++i) {
            run(1);
            if (game.duel.plan) check_marks();
            CHECK(crowd() <= 4);
            seen += crowd() > 0;
        }
        CHECK(day->duel.phase == WORK_READY && day->work[DAVE].phase != WORK_GOING);
    }
    CHECK(seen > 0);
}

int main(void)
{
    panels();
    tuxedo();
    clock_and_meals();
    moved();
    resumed();
    watchers();
    overtaken();
    paused_listener();
    other_jobs();
    earlier_pass();
    uint8_t bytes[DAY_SAVE_BYTES];
    size_t size = pending_rewards(bytes);
    for (int fast = 0; fast < 2; ++fast) {
        for (int delay = 527; delay <= 531; ++delay) overlapping_jobs(bytes,size,fast,delay);
        edited_pass(bytes,size,fast,false,PAVE);
        edited_pass(bytes,size,fast,true,PAVE);
        edited_pass(bytes,size,fast,false,ERASE_SAND);
        edited_pass(bytes,size,fast,false,ERASE);
        edited_pass(bytes,size,fast,true,TURN_HAMMOCK);
        edited_pass(bytes,size,fast,false,MOVE_TOWER);
        past_stage(fast);
        past_queue(fast,true);
        past_queue(fast,false);
        past_musician(2673,fast,without_audience);
        const int seeds[] = {2673,3706,3745};
        for (int i = 0; i < 3; ++i) {
            past_musician(seeds[i],fast,live);
            past_musician(seeds[i],fast,run);
        }
        ordinary_queue(fast);
        moved_audience(fast);
    }
    full_storage();
    busy_streets();
    city_free(game.city);
    puts("duel play: ok");
    return EXIT_SUCCESS;
}
