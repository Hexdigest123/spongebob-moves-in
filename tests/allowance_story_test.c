#include "editor.h"
#include "core/level.h"
#include "ui/widgets.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static Action at(float x, float y)
{
    game.pointer = (Vector2){x,y};
    return menus(&game,&art,false);
}

static void press(int x, int y, ActionType type)
{
    Action a = at(x,y);
    CHECK(a.type == type);
    editor_action(&game,a);
}

static void setup(void)
{
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 73;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 4000;
    d->kitchen.stock[BURGER] = 4;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,24,13}));
    CHECK(day_deliver(d,DAVE,0,NULL) && day_build(d,&game.town,(Object){BAKERY,20,9}));
    d->kitchen.xp = 800;
    editor_action(&game,(Action){ACT_ALLOWANCE,KRABS});
    CHECK(game.panel == NO_PANEL);
    CHECK(day_build(d,&game.town,(Object){ANCHOR_HOME,15,14}));
    d->pearl_line = 0;
    story_neighbors(&game);
    CHECK(day_valid(d));
}

static void invite(int who)
{
    editor_action(&game,(Action){ACT_RESIDENT,who});
    CHECK(game.activity_open && game.focus_who == who);
    Rectangle box = game.activity_box;
    // Mr. Krabs has his own job above the joint one.
    Action a = at(box.x+110,box.y+(who == KRABS ? 110 : 52));
    CHECK(a.type == ACT_ALLOWANCE && a.value == who);
    editor_action(&game,a);
    CHECK(game.panel == ALLOWANCE_PANEL && !game.activity_open);
}

static Action marker(ActionType type)
{
    for (int y = 110; y < 570; y += 14)
        for (int x = 145; x < 1280; x += 16) {
            Action a = at(x,y);
            if (a.type == type && a.value == PEARL) return a;
        }
    CHECK(0);
    return (Action){0};
}

static void paired(int who)
{
    setup();
    FirstDay *d = &game.day;
    FirstDay before = *d;
    game.clock.ticks = 735;
    invite(who);
    CHECK(allowance_frame(&game) == 0);
    for (int i = 1; i <= ALLOWANCE_LINES; ++i) {
        game.clock.ticks += 21;
        CHECK(allowance_frame(&game) == 21);
        press(640,366,ACT_ALLOWANCE_LINE);
        CHECK(game.allowance_line == i%ALLOWANCE_LINES);
        CHECK(allowance_frame(&game) == 0);
        CHECK(game.cue == (i == 1 ? CUE_KRABS_LAUGH : i == 2 ? CUE_PEARL_HEY : CUE_TAP));
    }
    CHECK(!memcmp(&before,d,sizeof before));
    press(630,589,ACT_SPEED);
    CHECK(game.fast);
    press(910,589,ACT_ALLOWANCE_START);
    CHECK(game.panel == NO_PANEL && game.dirty && day_valid(d));
    CHECK(d->work[KRABS].phase == WORK_GOING && d->work[PEARL].phase == WORK_GOING);
    CHECK(day_start(d,job_slot(GRILL,0),PATTY));
    for (int i = 0; i < 50*SIM_HZ; ++i) {
        if (d->work[KRABS].phase == WORK_INSIDE && d->work[PEARL].phase == WORK_INSIDE) break;
        walk_step(&game,1);
        CHECK(allowance_member(d,KRABS) && allowance_member(d,PEARL));
    }
    CHECK(d->work[KRABS].phase == WORK_INSIDE && d->work[PEARL].phase == WORK_INSIDE);
    CHECK(d->work[PEARL].ticks == ALLOWANCE_TICKS && day_valid(d));
    CHECK(game.walkers[PEARL].venue == -1 && game.walkers[KRABS].venue == -1);
    editor_action(&game,marker(ACT_ALLOWANCE));
    CHECK(game.panel == ALLOWANCE_PANEL);
    press(910,589,ACT_CLOSE);
    CHECK(day_step(d,ALLOWANCE_TICKS) && d->work[PEARL].phase == WORK_READY);
    CHECK(!d->kitchen.jobs[job_slot(GRILL,0)].ticks && d->work[KRABS].phase == WORK_IDLE);
    CHECK(!day_work_claim(d,KRABS,NULL) && !day_work_claim(d,PEARL,NULL));
    int coins = d->kitchen.coins, xp = d->kitchen.xp;
    game.dirty = false;
    Action claim = marker(ACT_ALLOWANCE_CLAIM);
    editor_action(&game,claim);
    CHECK(game.dirty && d->kitchen.coins == coins+140 && d->kitchen.xp == xp+30);
    CHECK(d->cooldown[PEARL] == ACTIVITY_COOLDOWN_TICKS && !d->cooldown[KRABS]);
    before = *d;
    editor_action(&game,claim);
    CHECK(!memcmp(d,&before,sizeof before) && day_valid(d));
}

static void restaurant(void)
{
    setup();
    FirstDay *d = &game.day;
    CHECK(day_work_start(d,KRABS));
    story_click(&game,0);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == GRILL);
    press(316,135,ACT_ALLOWANCE);
    CHECK(game.panel == ALLOWANCE_PANEL);
    CHECK(at(910,589).type == ACT_BLOCK);
    editor_action(&game,(Action){ACT_ALLOWANCE_START,PEARL});
    CHECK(d->work[PEARL].phase == WORK_IDLE && !game.dirty);
    press(1140,99,ACT_CLOSE);
    CHECK(game.panel == PRODUCTION_PANEL);

    setup();
    CHECK(day_allowance_start(d) && day_work_enter(d,KRABS) && day_work_enter(d,PEARL));
    CHECK(day_step(d,ALLOWANCE_TICKS));
    story_click(&game,0);
    press(320,135,ACT_ALLOWANCE);
    CHECK(game.allowance_line == ALLOWANCE_LINES-1);
    int coins = d->kitchen.coins;
    d->kitchen.coins = INT_MAX;
    CHECK(at(910,589).type == ACT_BLOCK);
    d->kitchen.coins = coins;
    press(910,589,ACT_ALLOWANCE_CLAIM);
    CHECK(at(910,589).type == ACT_BLOCK && d->kitchen.coins == coins+140);
    CHECK(day_valid(d));
}

static void blocked_commute(int who)
{
    setup();
    int other = who == KRABS ? PEARL : KRABS;
    FirstDay *d = &game.day;
    CHECK(day_move(d,&game.town,3,(Cell){25,26}));
    CHECK(day_move(d,&game.town,4,(Cell){26,25}));
    CHECK(day_allowance_start(d) && day_work_enter(d,other));
    story_neighbors(&game);
    game.neighbors[who] = (Cell){26,26};
    walk_reset(&game);
    walk_step(&game,TRIP_LIMIT-1);
    CHECK(d->work[who].ticks == TRIP_LIMIT-1 && day_away(d,other));
    walk_step(&game,1);
    CHECK(!allowance_member(d,who) && !d->work[other].phase && !d->work[who].phase);
    CHECK(!d->cooldown[PEARL] && !d->work_done[PEARL] && !day_allowance_claim(d,NULL));
    walk_step(&game,DOOR_TICKS+1);
    CHECK(resident_available(&game,other) && day_valid(d));
}

static void shared_grill(void)
{
    setup();
    FirstDay *d = &game.day;
    d->kitchen.coins = 20000;
    CHECK(day_expand(d,1) && day_expand(d,2));
    CHECK(day_build(d,&game.town,(Object){BOATING_SCHOOL,9,0}));
    CHECK(day_build(d,&game.town,(Object){PUFF_HOME,16,0}));
    CHECK(day_build(d,&game.town,(Object){MUSEUM,20,0}) && day_welcome_neptune(d));
    story_neighbors(&game);
    story_click(&game,0);
    CHECK(at(302,134).type == ACT_COOKOFF);
    press(450,134,ACT_ALLOWANCE);
    press(920,595,ACT_ALLOWANCE_START);
    CHECK(day_contest_start(d));
    for (int i = 0; i < 80*SIM_HZ; ++i) {
        walk_step(&game,1);
        if (day_away(d,KRABS) && day_away(d,PEARL) && day_away(d,NEPTUNE) && day_away(d,SPONGEBOB)) break;
    }
    CHECK(day_away(d,KRABS) && day_away(d,PEARL) && day_away(d,NEPTUNE) && day_away(d,SPONGEBOB));
    CHECK(day_valid(d) && day_step(d,ALLOWANCE_TICKS));
    CHECK(d->work[NEPTUNE].phase == WORK_READY && d->work[PEARL].phase == WORK_READY);
    editor_action(&game,marker(ACT_ALLOWANCE_CLAIM));
    CHECK(d->work[NEPTUNE].phase == WORK_READY && !d->work[PEARL].phase);
    CHECK(day_contest_claim(d,NULL) && day_valid(d));
}

int main(void)
{
    paired(KRABS);
    paired(PEARL);
    restaurant();
    blocked_commute(PEARL);
    blocked_commute(KRABS);
    shared_grill();
    return 0;
}
