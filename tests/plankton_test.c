/* HEX-144: a move-in at a business, without a home rent cycle. */
#include "core/level.h"
#include "core/preferences.h"
#include "editor.h"
#include "dialogue.h"
#include "ui/widgets.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void act(ActionType type, int value)
{
    editor_action(&game,(Action){type,value});
}

static void no_rent(void)
{
    FirstDay *d = &game.day;
    CHECK(day_rent_left(d,KRABS) == -1 && day_rent_left(d,PLANKTON) == -1);
    CHECK(!day_take_rent(d,PLANKTON) && !d->visits[PLANKTON]);
    int coins = d->kitchen.coins, xp = d->kitchen.xp;
    act(ACT_RENT,CHUM_LOT);
    CHECK(d->kitchen.coins == coins && d->kitchen.xp == xp);
}

static void reload(void)
{
    const char *path = "plankton-test.town";
    FirstDay before = game.day;
    CHECK(day_save(&before,path));
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    CHECK(day_load(d,path) && !remove(path));
    CHECK(day_valid(d) && day_town(d,&game.town));
    story_neighbors(&game);
    CHECK(!game.arrivals && !game.meals[PLANKTON].left);
    CHECK(day_present(d,PLANKTON) == day_built(&before,CHUM_LOT));
    CHECK(d->kitchen.coins == before.kitchen.coins && d->kitchen.xp == before.kitchen.xp);
    CHECK(d->kitchen.stock[TOAST] == before.kitchen.stock[TOAST]);
    CHECK(d->random == before.random && d->growth_orders == before.growth_orders);
    CHECK(d->rent == before.rent && d->dave_rent == before.dave_rent);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        Wish a = before.wishes[i], b = d->wishes[i];
        CHECK(a.food == b.food && a.wait == b.wait && a.served == b.served);
    }
    no_rent();
}

static void unlock(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->kitchen.coins = 5000;
    d->harvests = 15;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&game.town,(Object){BAKERY,20,9}));
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&game.town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(d,&game.town,(Object){MOAI,10,1}));

    // Isolate each prerequisite. Dave's meal alone isn't a collection.
    d->harvests = 63;
    CHECK(!day_unlocked(d,CHUM_LOT));
    CHECK(!day_build(d,&game.town,(Object){CHUM_BUCKET,13,5}));
    d->harvests = 15;
    CHECK(day_build(d,&game.town,(Object){NET_STORE,10,5}));
    int slot = job_slot(GRILL,0);
    for (int i = 0; i < FOOD_COUNT; ++i)
        d->kitchen.stock[i] += recipes[BURGER].needs[i];
    CHECK(day_start(d,slot,BURGER));
    CHECK((d->harvests & FIRST_BURGER) && !day_unlocked(d,CHUM_LOT));
    day_step(d,d->kitchen.jobs[slot].ticks);
    CHECK(!(d->harvests & 32) && !day_unlocked(d,CHUM_LOT));
    CHECK(!day_build(d,&game.town,(Object){CHUM_BUCKET,13,5}));
    CHECK(day_collect(d,slot) && (d->harvests & 32));
    d->kitchen.stock[BURGER] = 0;
    d->kitchen.stock[TOAST] = 2;
    CHECK(day_unlocked(d,CHUM_LOT));
    reload();
    CHECK(!day_present(d,PLANKTON) && !day_hungry(d,PLANKTON));
    CHECK(!resident_available(&game,PLANKTON) && !d->wishes[PLANKTON].served);
    CHECK(!day_deliver(d,PLANKTON,0,NULL));
    d->kitchen.coins = CHUM_PRICE-1;
    act(ACT_LOT,CHUM_LOT);
    CHECK(game.tool == BROWSE && !game.arrivals);
    CHECK(!day_build(d,&game.town,(Object){CHUM_BUCKET,13,5}));
    d->kitchen.coins = CHUM_PRICE;
}

static void place(int x, int facing, bool buying)
{
    FirstDay *d = &game.day;
    int coins = d->kitchen.coins, xp = d->kitchen.xp, population = day_population(d);
    int index = day_lot_index(d,CHUM_LOT);
    if (buying) act(ACT_LOT,CHUM_LOT);
    else {
        act(ACT_MOVE,-1);
        story_click(&game,index);
    }
    CHECK(game.tool == PLACE && game.preview.kind == CHUM_BUCKET && game.moving == index);
    int turns = (facing + 4 - game.preview_flipped) % 4;
    for (int i = 0; i < turns; ++i) act(ACT_FLIP,0);
    game.camera.center = project(x,5);
    editor_preview_at(&game,cell_screen(game.camera,x+.5f,5.5f));
    CHECK(preview_result(&game) == PLACE_OK && !game.arrivals);
    game.pinned = true;
    act(ACT_CONFIRM,0);
    CHECK(game.tool == BROWSE && !game.arrivals);
    if (buying) {
        CHECK(!day_present(d,PLANKTON) && !d->karen_line && !day_unlocked(d,CHUM_LOT));
        CHECK(d->kitchen.coins == coins-CHUM_PRICE && d->kitchen.xp == xp);
        story_build_step(&game,build_ticks(CHUM_LOT)-1);
        CHECK(!game.arrivals && !d->karen_line && day_population(d) == population);
        reload();
        CHECK(d->construction[CHUM_LOT] == 1 && !d->karen_line);
        story_build_step(&game,1);
        CHECK(game.arrivals == (1u<<PLANKTON) && d->karen_line == 1 && d->kitchen.xp == xp+10);
        CHECK(d->pending_movies == game.arrivals);
        d->pending_movies = game.arrivals = 0; // The desktop loop finished the short.
        story_build_step(&game,1);
        CHECK(!game.arrivals && d->kitchen.xp == xp+10);
    }
    CHECK(d->kitchen.coins == coins-(buying ? CHUM_PRICE : 0)+level_rewards(xp,d->kitchen.xp).coins);
    CHECK(day_population(d) == population+buying && day_valid(d));
    CHECK(day_present(d,PLANKTON) && !day_unlocked(d,CHUM_LOT));
    act(ACT_LOT,CHUM_LOT);
    CHECK(game.tool == BROWSE && !game.arrivals);
    index = day_lot_index(d,CHUM_LOT);
    CHECK(index >= 0 && town_at(&game.town,footprints,(Cell){x,5}) == index);
    story_click(&game,index);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == CHUM_GRILL);
    CHECK(game.production_index == index && !game.activity_open && !game.arrivals);
    act(ACT_CLOSE,0);
    CHECK(!game.meals[PLANKTON].left && game.panel == NO_PANEL);
    if (!buying) {
        reload();
        CHECK(day_lot_index(d,CHUM_LOT) == index && town_at(&game.town,footprints,(Cell){x,5}) == index);
    }
    CHECK(game.town.objects[index].kind == CHUM_BUCKET && game.town.flipped[index] == facing);
}

static Action hit(Rectangle box)
{
    CHECK(box.width > 0 && box.height > 0);
    game.pointer = (Vector2){box.x+box.width/2,box.y+box.height/2};
    Ui ui = {.game = &game, .art = &art, .live = true};
    wish_markers(&ui);
    CHECK(ui.act.type == ACT_RESIDENT && ui.act.value == PLANKTON);
    return ui.act;
}

static void feed(void)
{
    FirstDay *d = &game.day;
    Wish *w = &d->wishes[PLANKTON];
    CHECK(day_work_unlocked(d,PLANKTON) && !day_working(d,PLANKTON));
    CHECK(day_hungry(d,PLANKTON) && w->food == TOAST && !w->served);
    Walker *walker = &game.walkers[PLANKTON];
    Vector2 start = walker->position;
    for (int i = 0; i < 30*SIM_HZ; ++i) {
        walk_step(&game,1);
        if (walker->position.x != start.x || walker->position.y != start.y) break;
    }
    CHECK(walker->position.x != start.x || walker->position.y != start.y);
    game.camera.center = project(walker->position.x,walker->position.y);
    editor_action(&game,hit(wish_box(&game,PLANKTON)));
    CHECK(game.focus_left > 0 && game.focus_who == PLANKTON);
    d->jelly_toast_made = 1;
    for (int i = 0; i < 2; ++i) {
        int food = i ? JELLY_PATTY : BURGER;
        d->kitchen.stock[food] = 1;
        act(ACT_MEAL,food);
        CHECK(game.drag_food == food);
        story_drop(&game,PLANKTON);
        CHECK(!w->served && d->kitchen.stock[food] == 1 && !game.meals[PLANKTON].left);
    }
    CHECK(d->kitchen.stock[TOAST] == 2);
    act(ACT_MEAL,TOAST);
    story_drop(&game,hit(resident_box(&game,PLANKTON)).value);
    CHECK(w->served == 1 && w->wait > 0 && d->kitchen.stock[TOAST] == 1);
    CHECK(game.meals[PLANKTON].left == MEAL_TICKS && game.meals[PLANKTON].food == TOAST);
    CHECK(!game.arrivals);
    reload();
    CHECK(!day_hungry(d,PLANKTON));
}

static void conversation(void)
{
    CHECK(game.day.karen_line == 1 && !game.arrivals);
    story_talk(&game,TALK_KAREN); // After the move-in movie
    CHECK(game.panel == TALK_PANEL && !game.talk_index);
    act(ACT_TALK_NEXT,0);
    act(ACT_TALK_NEXT,0);
    CHECK(game.day.karen_line == 3 && story_line(TALK_KAREN,game.talk_index)->who == KAREN_SPEAKER);
    FirstDay invalid = game.day;
    invalid.karen_line = KAREN_LINES+1;
    CHECK(!day_valid(&invalid));
    reload();
    CHECK(game.day.karen_line == 3);
    story_talk(&game,TALK_KAREN);
    CHECK(game.talk_index == 2);
    act(ACT_TALK_SKIP,0);
    CHECK(game.panel == NO_PANEL && !game.day.karen_line);
    reload();
    CHECK(!game.day.karen_line);
    int coins = game.day.kitchen.coins, xp = game.day.kitchen.xp;
    act(ACT_RESIDENT,PLANKTON);
    CHECK(game.focus_left > 0 && game.focus_who == PLANKTON && game.activity_open);
    act(ACT_KAREN,PLANKTON);
    for (int i = 0; i < KAREN_LINES; ++i) {
        CHECK(game.panel == TALK_PANEL && game.talk_index == i);
        act(ACT_TALK_NEXT,0);
    }
    CHECK(game.panel == NO_PANEL && !game.day.karen_line);
    CHECK(game.day.kitchen.coins == coins && game.day.kitchen.xp == xp);
}

int main(void)
{
    CHECK(PLANKTON == 8 && resident_unit(PLANKTON) == 3052);
    CHECK(lot_kinds[CHUM_LOT] == CHUM_BUCKET && lot_prices[CHUM_LOT] == CHUM_PRICE && CHUM_PRICE == 500);
    for (int facing = 0; facing < 4; ++facing) {
        unlock();
        place(13,facing,true);
        conversation();
        feed();
        FirstDay *d = &game.day;
        Wish before = d->wishes[PLANKTON];
        place(16,(facing+1)%4,false);
        Wish *w = &d->wishes[PLANKTON];
        CHECK(w->food == before.food && w->wait == before.wait && w->served == before.served);
        for (int i = 0; i < 128; ++i) {
            day_step(d,w->wait);
            CHECK(day_hungry(d,PLANKTON) && w->food != BURGER && w->food != JELLY_PATTY);
            ++d->kitchen.stock[w->food];
            CHECK(day_deliver(d,PLANKTON,w->served,NULL));
        }
        no_rent();
        reload();
    }
    return 0;
}
