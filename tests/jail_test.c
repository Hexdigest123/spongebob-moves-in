#include "editor.h"
#include "core/elapsed.h"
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

static void press(int x, int y, ActionType type)
{
    game.pointer = (Vector2){x,y};
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == type);
    editor_action(&game,hit);
}

static void reopen(void)
{
    const char *path = "jail-ui-test.town";
    CHECK(day_save(&game.day,path));
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 3010;
    CHECK(day_load(&game.day,path) && !remove(path));
    CHECK(day_town(&game.day,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
    CHECK(game.speech == SPEECH_NONE);
}

static void build(void)
{
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 20000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL) && day_build(d,&game.town,(Object){BAKERY,20,9}));
    d->newcomer_line[0] = LINES_DONE; // Bill came by when the Bakery opened.
    story_neighbors(&game);
    d->kitchen.xp = passport_xp(JAIL_LEVEL)-1;
    editor_action(&game,(Action){ACT_BUILD,0});
    press(703,149,ACT_BUILD_PAGE);
    CHECK(game.build_page == 6);
    press(1020,270,ACT_BLOCK);
    ++d->kitchen.xp;
    d->kitchen.coins = JAIL_PRICE-1;
    press(1020,270,ACT_BLOCK);
    d->kitchen.coins = JAIL_PRICE+100;
    press(1020,270,ACT_LOT);
    CHECK(game.tool == PLACE && game.preview.kind == JAIL);
    game.preview = (Object){JAIL,9,9};
    game.pinned = true;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(d->construction[JAIL_LOT] == 600*SIM_HZ && d->kitchen.coins == 100);
    CHECK(day_population(d) == 3 && !day_present(d,MAN_RAY));
    reopen();
    story_click(&game,day_lot_index(d,JAIL_LOT));
    CHECK(game.panel == CONSTRUCTION_PANEL && game.speech == SPEECH_NONE);
    game.cue = CUE_NONE;
    story_build_step(&game,600*SIM_HZ);
    CHECK(game.panel == NO_PANEL && !game.arrivals && game.walkers[MAN_RAY].phase == EXIT_HOUSE);
    CHECK(game.speech == SPEECH_RAY_WELCOME && game.cue == CUE_READY);
    game.speech = SPEECH_NONE;
    story_build_step(&game,1);
    CHECK(day_population(d) == 4 && d->kitchen.xp == passport_xp(JAIL_LEVEL)+10);
    CHECK(day_present(d,MAN_RAY) && day_hungry(d,MAN_RAY) && d->wishes[MAN_RAY].food == BURGER);
    walk_step(&game,DOOR_TICKS+CELEBRATION_TICKS);
    CHECK(resident_available(&game,MAN_RAY) && day_valid(d) && game.speech == SPEECH_NONE);
}

static void lunch(int index)
{
    FirstDay *d = &game.day;
    story_click(&game,index);
    CHECK(game.panel == JAIL_PANEL);
    press(850,343,ACT_FIND);
    CHECK(game.panel == NO_PANEL && game.find_index == 0);
    d->kitchen.stock[BURGER] = 2;
    story_click(&game,index);
    press(850,343,ACT_RESIDENT);
    CHECK(game.focus_who == MAN_RAY && game.panel == NO_PANEL && game.speech == SPEECH_NONE);
    game.drag_food = TOAST;
    story_drop(&game,MAN_RAY);
    CHECK(!game.meals[MAN_RAY].left && game.speech == SPEECH_NONE);
    Vector2 patty = meal_center(&game,BURGER);
    press((int)patty.x,(int)patty.y,ACT_MEAL);
    story_drop(&game,MAN_RAY);
    CHECK(game.meals[MAN_RAY].left && d->wishes[MAN_RAY].served == 1 && d->kitchen.stock[BURGER] == 1);
    CHECK(game.cue == CUE_FEED && game.speech == SPEECH_NONE);
    editor_action(&game,(Action){ACT_RESIDENT,MAN_RAY});
    CHECK(game.speech == SPEECH_NONE);
    story_click(&game,index);
    press(850,514,ACT_WORK_PANEL);
    CHECK(game.worker == MAN_RAY && game.work_return == JAIL_PANEL);
    press(640,536,ACT_BLOCK);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == JAIL_PANEL);
    editor_action(&game,(Action){ACT_CLOSE,0});
    walk_step(&game,MEAL_TICKS-1);
    walk_step(&game,0);
    CHECK(game.meals[MAN_RAY].left == 1 && game.speech == SPEECH_NONE);
    walk_step(&game,1);
    CHECK(game.speech == SPEECH_RAY_FED && game.celebration_left[MAN_RAY] == CELEBRATION_TICKS);
    game.speech = SPEECH_NONE;
    walk_step(&game,CELEBRATION_TICKS);
    CHECK(game.speech == SPEECH_NONE);
    game.panning = true;
    editor_action(&game,(Action){ACT_RESIDENT,MAN_RAY});
    CHECK(game.speech == SPEECH_NONE);
    game.panning = false;
    story_deselect(&game);
    editor_action(&game,(Action){ACT_RESIDENT,MAN_RAY});
    CHECK(game.activity_open && game.speech == SPEECH_RAY_SELECT && game.cue == CUE_TAP);
    game.speech = SPEECH_NONE;
    press(game.activity_box.x+104,game.activity_box.y+107,ACT_FIND);
    CHECK(game.panel == NO_PANEL && game.find_index == index);
}

static void visit(int index)
{
    FirstDay *d = &game.day;
    story_click(&game,index);
    press(850,514,ACT_WORK_PANEL);
    press(640,536,ACT_WORK_START);
    CHECK(game.panel == NO_PANEL && d->work[MAN_RAY].phase == WORK_GOING);
    editor_action(&game,(Action){ACT_WORK_CLAIM,MAN_RAY});
    CHECK(game.speech == SPEECH_NONE);
    walk_step(&game,TRIP_LIMIT);
    CHECK(day_away(d,MAN_RAY) && d->work[MAN_RAY].ticks == MAN_RAY_JOB_TICKS);
    CHECK(game.speech == SPEECH_RAY_ENTER);
    game.speech = SPEECH_NONE;
    int coins = d->kitchen.coins, xp = d->kitchen.xp;
    editor_action(&game,(Action){ACT_LIST,0});
    editor_action(&game,(Action){ACT_MOVE,index});
    game.preview = (Object){JAIL,10,9};
    game.preview_flipped = 3;
    game.pinned = true;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.speech == SPEECH_NONE);
    reopen();
    CHECK(game.town.flipped[index] == 3 && d->lots[JAIL_LOT].x == 10 && d->kitchen.coins == coins);
    CHECK(d->kitchen.xp == xp && d->work[MAN_RAY].ticks == MAN_RAY_JOB_TICKS && day_population(d) == 4);
    CHECK(day_production_step(d,MAN_RAY_JOB_TICKS,false));
    story_click(&game,index);
    press(850,514,ACT_WORK_PANEL);
    CHECK(game.speech == SPEECH_NONE);
    press(640,536,ACT_WORK_CLAIM);
    CHECK(game.speech == SPEECH_RAY_FINISH && game.cue == CUE_COLLECT);
    game.speech = SPEECH_NONE;
    CHECK(game.panel == NO_PANEL && d->work_done[MAN_RAY] == 1 && d->cooldown[MAN_RAY]);
    CHECK(d->kitchen.coins == coins+70 && d->kitchen.xp == xp+18 && !day_work_claim(d,MAN_RAY,NULL));
    CHECK(strstr(game.message,"Visiting hours complete"));
    editor_action(&game,(Action){ACT_WORK_CLAIM,MAN_RAY});
    CHECK(game.speech == SPEECH_NONE);
    d->man_ray_rent = SIM_HZ;
    CHECK(day_rent_step(d,SIM_HZ));
    story_click(&game,index);
    d->kitchen.coins = INT_MAX;
    press(375,566,ACT_BLOCK);
    CHECK(!d->man_ray_rent);
    d->kitchen.coins = coins+70;
    press(375,566,ACT_RENT);
    press(375,566,ACT_BLOCK);
    CHECK(d->kitchen.coins == coins+190 && d->kitchen.xp == xp+28 && d->man_ray_rent == MAN_RAY_RENT_TICKS);
    CHECK(game.speech == SPEECH_NONE);
    reopen();
    CHECK(d->wishes[MAN_RAY].served == 1 && d->work_done[MAN_RAY] == 1 && !day_take_rent(d,MAN_RAY));
    CHECK(day_population(d) == 4 && day_valid(d));
}

static void map_claim(void)
{
    FirstDay *d = &game.day;
    walk_step(&game,TRIP_LIMIT+VISIT_TICKS+DOOR_TICKS);
    CHECK(game.speech == SPEECH_NONE && day_production_step(d,ACTIVITY_COOLDOWN_TICKS,false));
    CHECK(day_work_start(d,MAN_RAY) && day_work_enter(d,MAN_RAY));
    CHECK(day_production_step(d,MAN_RAY_JOB_TICKS,false));
    reopen();
    // Both the claim and the last bite can need a voice on the same frame.
    d->wishes[MAN_RAY] = (Wish){TOAST,0,1};
    d->kitchen.stock[TOAST] = 1;
    game.drag_food = TOAST;
    story_drop(&game,MAN_RAY);
    walk_step(&game,MEAL_TICKS-1);
    CHECK(game.meals[MAN_RAY].left == 1 && game.speech == SPEECH_NONE);
    editor_action(&game,(Action){ACT_WORK_CLAIM,MAN_RAY});
    walk_step(&game,1);
    CHECK(game.speech == (SPEECH_RAY_FINISH | SPEECH_RAY_FED));
    CHECK(game.cue == CUE_COLLECT && d->work_done[MAN_RAY] == 2);
    game.speech = SPEECH_NONE;
    walk_step(&game,CELEBRATION_TICKS);
    CHECK(game.speech == SPEECH_NONE);
}

static void lemonade(void)
{
    FirstDay *d = &game.day;
    d->kitchen.coins = 50000;
    CHECK(day_expand(d,1) && day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    const Object shops[] = {{MOAI,10,1},{ROCK_HOME,15,1},{NET_STORE,12,5},{MARKET,15,5},
                            {JUICE_BAR,9,5},{LEMON_TREE,13,4},{GOO_SIGN,16,4}};
    for (size_t i = 0; i < sizeof shops/sizeof *shops; ++i) CHECK(day_build(d,&game.town,shops[i]));
    story_neighbors(&game);
    d->wishes[MAN_RAY] = (Wish){LEMONADE,0,2};
    d->kitchen.stock[LEMONADE] = 1;
    CHECK(day_valid(d) && day_lagoon_visit(d,MAN_RAY));
    destination_open(&game,LAGOON);
    CHECK(day_step(d,LAGOON_TRAVEL));
    editor_action(&game,(Action){ACT_RESIDENT,MAN_RAY});
    CHECK(game.speech == SPEECH_RAY_SELECT);
    game.speech = SPEECH_NONE;
    game.drag_food = LEMONADE;
    story_drop(&game,MAN_RAY);
    CHECK(game.cue == CUE_DRINK && game.meals[MAN_RAY].left == MEAL_TICKS);
    walk_step(&game,SIP_TICK);
    CHECK(game.speech == SPEECH_NONE && game.meals[MAN_RAY].food == LEMONADE);
    walk_step(&game,MEAL_TICKS-SIP_TICK+1);
    CHECK(game.speech == SPEECH_RAY_FED && game.celebration_left[MAN_RAY] == CELEBRATION_TICKS-1);
    reopen();
    walk_step(&game,MEAL_TICKS);
    CHECK(game.speech == SPEECH_NONE && !enjoying_meal(&game,MAN_RAY));
}

int main(void)
{
    build();
    int index = day_lot_index(&game.day,JAIL_LOT);
    lunch(index);
    visit(index);
    map_claim();
    lemonade();
    return 0;
}
