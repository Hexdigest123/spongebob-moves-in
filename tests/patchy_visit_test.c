/* HEX-280, HEX-303: the trip to Patchy's town, with the same menus and actions as
 * the main loop. It leads to the tests' own town, and no window is needed. */
#include "editor.h"
#include "patchy_visit.h"
#include "core/day_codec.h"
#include "core/level.h"
#include "core/patchy.h"
#include "core/patchy_map.h"
#include "render/patchy.h"
#include "tiny_town.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { TODAY = 20261227, CROSSING = SIM_HZ*3/2, QUIET = SIM_HZ*2, LID = SIM_HZ*2 };
static Game game;
static Art art;

static Action hit(Vector2 point)
{
    game.pointer = point;
    return menus(&game,&art,false);
}

static void click(float x, float y, ActionType type)
{
    Action action = hit((Vector2){x,y});
    CHECK(action.type == type);
    editor_action(&game,action);
}

static void start(bool parcel)
{
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    game.day.kitchen.coins = 500;
    if (parcel) CHECK(day_expand(&game.day,1));
    CHECK(day_valid(&game.day) && day_town(&game.day,&game.town));
    story_neighbors(&game);
    story_camera(&game.camera);
    game.local_date = TODAY;
}

static void invited(void)
{
    start(true);
    patchy_step(&game,QUIET);
    CHECK(game.panel == PATCHY_TALK_PANEL);
    editor_action(&game,(Action){ACT_TALK_SKIP,0});
    CHECK(game.panel == NO_PANEL && patchy_ready(&game));
}

static void arrive(void)
{
    click(1194,498,ACT_PATCHY);
    CHECK(game.panel == PATCHY_PANEL && away_from_town(&game));
    patchy_step(&game,CROSSING);
    CHECK(game.visit.phase == VISIT_THERE);
    if (game.visit.line) editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(!game.visit.line && game.panel == PATCHY_PANEL);
}

static void invitation(void)
{
    start(false);
    patchy_step(&game,60*SIM_HZ);
    CHECK(game.panel == NO_PANEL && !patchy_ready(&game) && hit((Vector2){1194,498}).type != ACT_PATCHY);
    editor_action(&game,(Action){ACT_PATCHY,0});
    CHECK(game.panel == NO_PANEL);

    // Anything else going on starts the wait over.
    start(true);
    CHECK(hit((Vector2){1194,498}).type != ACT_PATCHY);
    for (int i = 0; i < 4; ++i) {
        patchy_step(&game,QUIET-1);
        CHECK(game.panel == NO_PANEL);
        game.message_time = i == 0;
        game.level_ticks = i == 1;
        game.discovery_ticks = i == 2;
        game.following = i == 3 ? KRABS+1 : 0;
        patchy_step(&game,1);
    }
    game.following = 0;
    for (int i = 0; i < QUIET-1; ++i) patchy_step(&game,1);
    CHECK(game.panel == NO_PANEL && game.day.patchy.stage == PATCHY_UNKNOWN);
    patchy_step(&game,1);
    CHECK(game.panel == PATCHY_TALK_PANEL && !patchy_ready(&game));
    branch_site_set(&game.pending_branch_open,GRILL,3,true);
    restaurant_open_notice(&game);
    CHECK(game.message_time <= 0); // Not in the middle of the talk.
    for (int i = 0; i < patchy_town.invitation_count; ++i) {
        CHECK(game.panel == PATCHY_TALK_PANEL && patchy_line(&game,0) == &patchy_town.invitation[i]);
        CHECK(hit((Vector2){62,64}).type == ACT_BLOCK);
        click(1090,554,ACT_TALK_NEXT);
    }
    CHECK(game.panel == NO_PANEL && !patchy_line(&game,0) && game.dirty && patchy_ready(&game));
    restaurant_open_notice(&game);
    CHECK(game.message_time > 0);
    patchy_step(&game,600*SIM_HZ);
    CHECK(game.panel == NO_PANEL && hit((Vector2){1194,498}).type == ACT_PATCHY);
}

static void round_trip(void)
{
    invited();
    game.camera.center.x += 137;
    game.camera.center.y -= 41;
    game.camera.zoom = 4;
    const TownCamera camera = game.camera;
    static Town town;
    static FirstDay day;
    town = game.town;

    click(1194,498,ACT_PATCHY);
    CHECK(patchy_crossing(&game) == 0 && hit((Vector2){640,360}).type == ACT_BLOCK);
    for (int i = 0; i < CROSSING-1; ++i) patchy_step(&game,1);
    CHECK(game.visit.phase == VISIT_LEAVING);
    patchy_step(&game,1);
    CHECK(game.visit.phase == VISIT_THERE && game.visit.line == 1 && game.day.patchy.stage == PATCHY_VISITED);
    for (int i = 0; i < patchy_town.arrival_count; ++i) {
        CHECK(patchy_line(&game,0) == &patchy_town.arrival[i]);
        click(1090,554,ACT_TALK_NEXT);
    }
    CHECK(!game.visit.line && game.panel == PATCHY_PANEL);

    // Whatever arrives here, only chests can change the town.
    day = game.day;
    for (int type = ACT_NONE; type <= ACT_PATCHY_GROUND; ++type) {
        if (type == ACT_CLOSE || type == ACT_PATCHY_HOME || type == ACT_PATCHY_CHEST || type == ACT_TITLE) continue;
        for (int value = -1; value < 40; ++value) editor_action(&game,(Action){(ActionType)type,value});
        CHECK(game.panel == PATCHY_PANEL && game.visit.phase == VISIT_THERE && !game.leave);
        CHECK(!memcmp(&day,&game.day,sizeof day) && !memcmp(&town,&game.town,sizeof town));
    }
    // Look around: the view stays on the town over there, and the own camera stays put.
    for (int i = 0; i < 8; ++i) {
        Vector2 far = {i%2 ? 90000 : -90000,i%4 < 2 ? 90000 : -90000};
        patchy_camera(&game,far,i%3-1,(Vector2){100,600});
        Vector2 middle = screen_grid(game.visit.camera,(Vector2){VIEW_W/2,VIEW_H/2});
        CHECK(middle.x > 1.9f && middle.x < (float)patchy_town.width-2.9f);
        CHECK(middle.y > 1.9f && middle.y < (float)patchy_town.height-2.9f);
        CHECK(game.visit.camera.zoom >= ZOOM_MIN && game.visit.camera.zoom <= ZOOM_MAX);
    }
    const TownCamera there = game.visit.camera;
    CHECK(!memcmp(&camera,&game.camera,sizeof camera));
    click(100,58,ACT_PATCHY_HOME);
    CHECK(game.visit.phase == VISIT_RETURNING);
    patchy_step(&game,CROSSING);
    CHECK(game.panel == NO_PANEL && !away_from_town(&game) && !memcmp(&camera,&game.camera,sizeof camera));
    CHECK(!memcmp(&day,&game.day,sizeof day) && !memcmp(&town,&game.town,sizeof town));

    // The second trip starts where the first one ended, without the welcome. Escape leads home.
    click(1194,498,ACT_PATCHY);
    patchy_step(&game,CROSSING);
    CHECK(!game.visit.line && !memcmp(&there,&game.visit.camera,sizeof there));
    editor_action(&game,(Action){ACT_CLOSE,0});
    patchy_step(&game,CROSSING);
    CHECK(game.panel == NO_PANEL && !memcmp(&camera,&game.camera,sizeof camera));

    // Not over another panel, and not with a meal in hand.
    game.panel = PANTRY_PANEL;
    editor_action(&game,(Action){ACT_PATCHY,0});
    CHECK(game.panel == PANTRY_PANEL);
    game.panel = NO_PANEL;
    game.drag_food = BURGER;
    editor_action(&game,(Action){ACT_PATCHY,0});
    CHECK(game.panel == NO_PANEL);
    game.drag_food = -1;

    // Without its pictures the trip ends at once and says why.
    click(1194,498,ACT_PATCHY);
    patchy_missing(&game);
    CHECK(game.panel == NO_PANEL && game.message_time > 0 && patchy_crossing(&game) < 0 && patchy_ready(&game));
    CHECK(!memcmp(&camera,&game.camera,sizeof camera) && !memcmp(&day,&game.day,sizeof day));
}

static void names(void)
{
    invited();
    arrive();
    static FirstDay day;
    day = game.day;
    const PatchyThing *house = &patchy_town.things[TINY_HOUSE];
    const Vector2 foot = {house->x+(house->w-1)*.5f,house->y+(house->h-1)*.5f};
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
        game.visit.camera = (TownCamera){project(foot.x,foot.y),zoom};
        const Vector2 at = cell_screen(game.visit.camera,foot.x,foot.y);
        click(at.x,at.y,ACT_PATCHY_THING);
        CHECK(game.visit.thing == TINY_HOUSE+1 && !game.visit.walker);
        CHECK(fabsf(game.visit.tag.x-foot.x) < .05f && fabsf(game.visit.tag.y-foot.y) < .05f);
        game.visit.camera = (TownCamera){project(-20,-20),zoom}; // Open water
        click(VIEW_W/2,VIEW_H/2,ACT_PATCHY_GROUND);
        CHECK(!game.visit.thing && !game.visit.walker);
    }
    // Everybody can be pointed at now and then. Otherwise something is in front.
    int seen[TINY_COUNT(tiny_walkers)] = {0};
    for (int t = 0; t < 300*SIM_HZ; t += 2*SIM_HZ) {
        for (int i = 0; i < patchy_town.walker_count; ++i) {
            const int who = patchy_town.walkers[i].who;
            game.visit.camera = (TownCamera){project(6,6),ZOOM_HOME};
            const Rectangle body = resident_box(patchy_stage(&game,game.visit.camera),who);
            const Action action = hit((Vector2){body.x+body.width*.5f,body.y+body.height*.5f});
            CHECK(action.type == ACT_PATCHY_WALKER || action.type == ACT_PATCHY_THING || action.type == ACT_PATCHY_CHEST);
            if (action.type != ACT_PATCHY_WALKER || action.value != i) continue;
            ++seen[i];
            editor_action(&game,action);
            CHECK(game.visit.walker == i+1 && !game.visit.thing);
            // A moving name plank can cover another walker's face. Check it
            // first, then clear the selection before probing the next body.
            if (body.y >= 162 && body.y <= 640)
                CHECK(hit((Vector2){body.x+body.width*.5f,body.y-34}).type == ACT_BLOCK);
            editor_action(&game,(Action){ACT_PATCHY_GROUND,0});
        }
        for (int i = 0; i < 2*SIM_HZ; ++i) { // One tick at a time, as on screen.
            ++game.clock.ticks;
            patchy_stage(&game,game.visit.camera);
        }
    }
    for (int i = 0; i < patchy_town.walker_count; ++i) CHECK(seen[i] > 10);
    CHECK(!memcmp(&day,&game.day,sizeof day));
}

static int waiting(void)
{
    int count = 0;
    Cell cell;
    for (int i = 0; i < PATCHY_CHESTS; ++i) count += patchy_chest(&game,i,&cell);
    return count;
}

static Action chest_at(int date, int chest)
{
    const Cell c = patchy_chest_cell(&patchy_town,date,chest);
    game.visit.camera = (TownCamera){project((float)c.x,(float)c.y),ZOOM_HOME};
    const Vector2 p = cell_screen(game.visit.camera,c.x,c.y);
    return hit((Vector2){p.x,p.y-6});
}

static void chests(void)
{
    invited();
    arrive();
    for (int i = 0; i < PATCHY_CHESTS; ++i) {
        CHECK(waiting() == PATCHY_CHESTS-i);
        Action action = chest_at(TODAY,i);
        CHECK(action.type == ACT_PATCHY_CHEST && action.value == i);
        int coins = game.day.kitchen.coins;
        game.dirty = false;
        editor_action(&game,action);
        coins += patchy_reward(TODAY,i).coins;
        CHECK(game.dirty && game.day.kitchen.coins == coins && game.visit.opening == i+1);
        CHECK(chest_at(TODAY,i).type != ACT_PATCHY_CHEST && waiting() == PATCHY_CHESTS-i);
        editor_action(&game,action);
        CHECK(game.day.kitchen.coins == coins);
        patchy_step(&game,LID-1);
        CHECK(game.visit.opening == i+1);
        patchy_step(&game,1);
        CHECK(!game.visit.opening);
    }
    CHECK(!waiting());

    // A second visit on the same day finds nothing. Tomorrow there are three more.
    editor_action(&game,(Action){ACT_CLOSE,0});
    patchy_step(&game,CROSSING);
    arrive();
    for (int i = 0; i < PATCHY_CHESTS; ++i) CHECK(chest_at(TODAY,i).type != ACT_PATCHY_CHEST);
    game.local_date = TODAY+1;
    CHECK(waiting() == PATCHY_CHESTS);
    game.local_date = 0; // No calendar
    CHECK(!waiting());

    // A full wallet: the chest stays closed.
    game.local_date = TODAY+1;
    game.day.kitchen.coins = INT_MAX;
    game.message_time = 0;
    editor_action(&game,chest_at(TODAY+1,1));
    CHECK(game.message_time > 0 && waiting() == PATCHY_CHESTS && !game.visit.opening);

    // Opened just before midnight, it keeps its place until it's empty.
    game.day.kitchen.coins = 0;
    editor_action(&game,chest_at(TODAY+1,1));
    CHECK(game.visit.opening == 2 && game.day.kitchen.coins);
    game.local_date = TODAY+2;
    Cell at, then = patchy_chest_cell(&patchy_town,TODAY+1,1), now = patchy_chest_cell(&patchy_town,TODAY+2,1);
    CHECK(waiting() == PATCHY_CHESTS && patchy_chest(&game,1,&at) && !memcmp(&at,&then,sizeof at));
    patchy_step(&game,LID);
    CHECK(patchy_chest(&game,1,&at) && !memcmp(&at,&now,sizeof at) && chest_at(TODAY+2,1).type == ACT_PATCHY_CHEST);

    // Another town starts with its own three.
    invited();
    arrive();
    CHECK(waiting() == PATCHY_CHESTS);
}

/* ---- the first return ---------------------------------------------------------- */

static void leave(void)
{
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.visit.phase == VISIT_RETURNING);
    patchy_step(&game,CROSSING);
    CHECK(game.panel == NO_PANEL && game.visit.phase == VISIT_OFF);
}

// Nobody touches anything and every message runs out, for ten minutes.
static void idle(void)
{
    for (int i = 0; i < 600; ++i) {
        game.message_time = 0;
        game.level_ticks = 0;
        patchy_step(&game,SIM_HZ);
    }
}

// Closed and opened again: only the save is left.
static void reopen(void)
{
    static uint8_t data[DAY_SAVE_BYTES];
    static FirstDay day;
    const size_t size = day_encode(&game.day,data);
    CHECK(size && day_decode(&day,data,size));
    game_init(&game);
    game.mode = STORY;
    game.day = day;
    CHECK(day_valid(&game.day) && day_town(&game.day,&game.town));
    story_neighbors(&game);
    story_camera(&game.camera);
    game.local_date = TODAY;
}

static void thanks_begin(void)
{
    patchy_step(&game,QUIET-1);
    CHECK(game.panel == NO_PANEL);
    patchy_step(&game,1);
    CHECK(game.panel == PATCHY_TALK_PANEL && patchy_line(&game,0) == &patchy_town.homecoming[0]);
}

static struct { int coins, xp, jelly; } wallet;
static void count_wallet(void)
{
    wallet.coins = game.day.kitchen.coins;
    wallet.xp = game.day.kitchen.xp;
    wallet.jelly = game.day.jelly;
}

static bool wallet_grew(int jelly, int xp)
{
    return game.day.jelly == wallet.jelly+jelly && game.day.kitchen.xp == wallet.xp+xp &&
           game.day.kitchen.coins == wallet.coins;
}

// Whatever happens from now on, it was the only time.
static void never_again(void)
{
    CHECK(wallet_grew(10,25) && game.day.patchy.stage == PATCHY_REWARDED && day_valid(&game.day));
    for (int i = 0; i < 2; ++i) {
        idle();
        CHECK(game.panel == NO_PANEL && wallet_grew(10,25));
        game.message_time = 0;
        arrive();
        leave();
        idle();
        CHECK(game.panel == NO_PANEL && wallet_grew(10,25));
        reopen();
    }
}

static void homecoming(void)
{
    // Listen to all of it, skip it or press Escape: the reward follows on the next tick.
    static const ActionType ways[] = {ACT_TALK_NEXT, ACT_TALK_SKIP, ACT_CLOSE};
    for (size_t way = 0; way < sizeof ways/sizeof *ways; ++way) {
        invited();
        arrive();
        leave();
        count_wallet();
        thanks_begin();
        for (int i = 0; ways[way] == ACT_TALK_NEXT && i < patchy_town.homecoming_count-1; ++i) {
            CHECK(patchy_line(&game,0) == &patchy_town.homecoming[i]);
            click(1090,554,ACT_TALK_NEXT);
        }
        patchy_step(&game,60*SIM_HZ);
        CHECK(game.panel == PATCHY_TALK_PANEL && wallet_grew(0,0)); // Not before the talk is over.
        editor_action(&game,(Action){ways[way],0});
        CHECK(game.panel == NO_PANEL && wallet_grew(0,0));
        game.dirty = false;
        patchy_step(&game,1);
        CHECK(wallet_grew(10,25) && game.dirty && game.message_time > 0 && !game.level_ticks);
        never_again();
    }

    // Closed between arrival and payout, only unfinished steps come back.
    for (int when = 0; when < 5; ++when) {
        invited();
        arrive();
        if (when > 0) editor_action(&game,(Action){ACT_PATCHY_HOME,0});
        if (when > 1) patchy_step(&game,CROSSING);
        if (when > 2) thanks_begin();
        if (when > 3) editor_action(&game,(Action){ACT_TALK_SKIP,0});
        count_wallet();
        CHECK(game.day.patchy.stage == PATCHY_VISITED);
        reopen();
        if (when < 4) {
            thanks_begin();
            editor_action(&game,(Action){ACT_TALK_SKIP,0});
        }
        patchy_step(&game,1);
        never_again();
    }

    // Off again before the talk could start: it waits for the next return.
    invited();
    arrive();
    leave();
    patchy_step(&game,QUIET-1);
    arrive();
    count_wallet();
    leave();
    thanks_begin();
    editor_action(&game,(Action){ACT_CLOSE,0});
    patchy_step(&game,1);
    never_again();

    // It also waits for everything else that's going on.
    invited();
    arrive();
    leave();
    count_wallet();
    game.panel = PANTRY_PANEL;
    idle();
    CHECK(game.panel == PANTRY_PANEL && wallet_grew(0,0));
    game.panel = NO_PANEL;
    thanks_begin();
    editor_action(&game,(Action){ACT_TALK_SKIP,0});
    game.drag_food = BURGER;
    patchy_step(&game,60*SIM_HZ);
    CHECK(wallet_grew(0,0));
    game.drag_food = -1;
    patchy_step(&game,1);
    never_again();
}

static void full_wallet(void)
{
    invited();
    arrive();
    leave();
    game.day.jelly = INT_MAX-9;
    count_wallet();
    thanks_begin();
    editor_action(&game,(Action){ACT_TALK_SKIP,0});
    CHECK(game.message_time > 0 && game.panel == NO_PANEL);
    // One talk and one message are enough. After that it waits quietly.
    for (int trip = 0; trip < 2; ++trip) {
        for (int i = 0; i < 600; ++i) {
            game.message_time = 0;
            patchy_step(&game,SIM_HZ);
            CHECK(game.message_time <= 0 && game.panel == NO_PANEL && wallet_grew(0,0));
        }
        CHECK(game.day.patchy.stage == PATCHY_VISITED && day_valid(&game.day));
        arrive();
        leave();
    }
    for (int i = 0; i < 3; ++i) {
        reopen();
        idle();
        CHECK(game.panel == NO_PANEL && game.day.patchy.notice == PATCHY_THANKED && wallet_grew(0,0));
    }
    game.day.jelly = 40;
    count_wallet();
    patchy_step(&game,1);
    CHECK(game.message_time > 0);
    never_again();
}

// The 25 XP can bring the next level. The loop only notices levels from clicks.
static void next_level(void)
{
    invited();
    arrive();
    leave();
    game.day.kitchen.xp = 130;
    count_wallet();
    const Payout bonus = level_rewards(130,155);
    CHECK(bonus.coins && bonus.jelly);
    thanks_begin();
    editor_action(&game,(Action){ACT_TALK_SKIP,0});
    patchy_step(&game,1);
    CHECK(game.day.kitchen.coins == wallet.coins+bonus.coins && game.day.jelly == wallet.jelly+10+bonus.jelly);
    CHECK(game.level_ticks > 0 && game.level_first == 2);
    CHECK(game.level_bonus.coins == bonus.coins && game.level_bonus.jelly == bonus.jelly);
}

// Switching between the three towns in one session. Each has its own first visit.
static void three_towns(void)
{
    static FirstDay town[SAVE_COUNT];
    invited();
    arrive();
    town[0] = game.day;      // Left in the middle of the visit
    leave();
    thanks_begin();
    editor_action(&game,(Action){ACT_TALK_SKIP,0});
    patchy_step(&game,1);
    town[1] = game.day;      // Has it already
    start(true);
    town[2] = game.day;      // Not even invited
    CHECK(town[1].jelly == town[0].jelly+10 && town[2].jelly == town[0].jelly);
    for (int round = 0; round < 3; ++round)
        for (int i = 0; i < SAVE_COUNT; ++i) {
            game.day = town[i];
            reopen();
            count_wallet();
            patchy_step(&game,QUIET);
            const bool due = !round && i == 0, invitation = !round && i == 2;
            CHECK((game.panel == PATCHY_TALK_PANEL) == (due || invitation));
            if (due) CHECK(patchy_line(&game,0) == patchy_town.homecoming);
            if (invitation) CHECK(patchy_line(&game,0) == patchy_town.invitation);
            if (game.panel == PATCHY_TALK_PANEL) editor_action(&game,(Action){ACT_TALK_SKIP,0});
            idle();
            CHECK(wallet_grew(due ? 10 : 0,due ? 25 : 0));
            town[i] = game.day;
        }
    CHECK(town[0].jelly == town[1].jelly && town[2].jelly == town[0].jelly-10);
}

int main(void)
{
    invitation();
    round_trip();
    homecoming();
    full_wallet();
    next_level();
    three_towns();
    names();
    chests();
    puts("Trips to Patchy's town passed.");
    return 0;
}
