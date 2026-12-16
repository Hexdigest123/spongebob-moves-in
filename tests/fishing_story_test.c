/* HEX-150: Story controls, placement and persistent jellyfishing trips. */
#include "editor.h"
#include "ui/widgets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void act(ActionType type, int value)
{
    // The popup is anchored to the person; simulate panning to them
    // before selecting them in this spread-out test town.
    if (type == ACT_RESIDENT && value >= 0) {
        Vector2 p = game.walkers[value].position;
        game.camera.center = project(p.x,p.y);
    }
    editor_action(&game,(Action){type,value});
}

static void click_control(ActionType type, int value)
{
    for (int y = 10; y < VIEW_H; y += 20)
        for (int x = 10; x < VIEW_W; x += 20) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type == type && hit.value == value) {
                editor_action(&game,hit);
                return;
            }
        }
    fprintf(stderr,"No enabled control for action %d, value %d\n",type,value);
    exit(EXIT_FAILURE);
}

static void close_panel(void)
{
    CHECK(game.panel == FISH_PANEL);
    click_control(ACT_CLOSE,0);
    CHECK(game.panel == NO_PANEL && game.tool == BROWSE);
}

static void confirm_store(Cell cell, int cost)
{
    CHECK(game.tool == PLACE && !game.pinned && game.preview.kind == NET_STORE);
    Footprint f = footprints[NET_STORE];
    game.camera.center = project(cell.x,cell.y);
    editor_preview_at(&game,cell_screen(game.camera,cell.x+(f.w-1)*.5f,cell.y+(f.h-1)*.5f));
    CHECK(preview_result(&game) == PLACE_OK);
    int coins = game.day.kitchen.coins;
    game.pinned = true;
    click_control(ACT_CONFIRM,0);
    CHECK(game.tool == BROWSE && game.day.kitchen.coins == coins-cost);
    int index = day_lot_index(&game.day,NET_LOT);
    CHECK(index >= 0 && index == town_at(&game.town,footprints,cell));
    CHECK(game.town.objects[index].kind == NET_STORE && !game.arrivals && day_valid(&game.day));
}

static void check_store(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 5000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&game.town,(Object){BAKERY,20,9}));
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&game.town,(Object){ROCK_HOME,15,1}));
    act(ACT_LOT,NET_LOT);
    act(ACT_FISH_PANEL,PATRICK);
    CHECK(game.tool == BROWSE && game.panel == NO_PANEL);
    CHECK(day_build(d,&game.town,(Object){MOAI,10,1}));
    story_neighbors(&game);
    d->kitchen.coins = NET_PRICE-1;
    act(ACT_LOT,NET_LOT);
    CHECK(game.tool == BROWSE && !day_built(d,NET_LOT));
    d->kitchen.coins = NET_PRICE;
    act(ACT_RESIDENT,SPONGEBOB);
    CHECK(game.focus_left > 0);
    game.hover_cell = (Cell){10,5};
    story_click(&game,-1);
    CHECK(!game.focus_left && game.panel == NO_PANEL);
    game.pointer = (Vector2){695,649};
    CHECK(menus(&game,&art,false).type != ACT_FISH_PANEL);
    act(ACT_RESIDENT,SPONGEBOB);
    click_control(ACT_FISH_PANEL,SPONGEBOB);
    CHECK(game.panel == FISH_PANEL);
    act(ACT_FISH_SOLO,SPONGEBOB);
    CHECK(day_trip(d,SPONGEBOB) == -1);
    close_panel();
    act(ACT_BUILD,0);
    click_control(ACT_LOT,NET_LOT);
    CHECK(game.moving == -1 && d->kitchen.coins == NET_PRICE);
    confirm_store((Cell){10,5},NET_PRICE);
    CHECK(!day_unlocked(d,NET_LOT) && day_tenant(NET_LOT) == -1);
    CHECK(!day_built(d,NET_LOT) && !d->fishing_seed && !day_slots(d,HOME_KITCHEN));
    // One tick above the 30-second boundary costs two jelly, not one.
    d->jelly = 1;
    story_build_step(&game,build_ticks(NET_LOT)-30*SIM_HZ-1);
    story_click(&game,day_lot_index(d,NET_LOT));
    CHECK(game.panel == CONSTRUCTION_PANEL && d->construction[NET_LOT] == 30*SIM_HZ+1);
    act(ACT_SKIP_BUILD,NET_LOT);
    CHECK(d->jelly == 1 && d->construction[NET_LOT] == 30*SIM_HZ+1);
    CHECK(game.panel == CONSTRUCTION_PANEL && !d->fishing_seed);
    story_build_step(&game,1);
    click_control(ACT_SKIP_BUILD,NET_LOT);
    CHECK(game.panel == NO_PANEL && !d->jelly && day_built(d,NET_LOT));
    CHECK(d->fishing_seed && day_slots(d,HOME_KITCHEN) == 1 && day_valid(d));
    d->jelly = 3;
    act(ACT_SKIP_BUILD,NET_LOT);
    CHECK(d->jelly == 3 && game.panel == NO_PANEL);
    story_click(&game,day_lot_index(d,NET_LOT));
    close_panel();
}

static void reload(void)
{
    const char *path = "fishing_story_test.v1";
    FirstDay before = game.day;
    CHECK(day_save(&before,path));
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    CHECK(day_load(&game.day,path));
    CHECK(remove(path) == 0);
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    CHECK(game.day.jelly == before.jelly && game.day.fishing_seed == before.fishing_seed);
    for (int i = 0; i < TRIP_COUNT; ++i) {
        FishingTrip a = before.trips[i], b = game.day.trips[i];
        CHECK(a.members == b.members && a.ticks == b.ticks);
        CHECK(a.color == b.color && a.caught == b.caught);
    }
}

static void claim_once(int who, int jars, int gain)
{
    int jelly = game.day.jelly, coins = game.day.kitchen.coins, xp = game.day.kitchen.xp;
    int bursts = game.pickups.count;
    game.dirty = false;
    Vector2 p = game.walkers[who].position;
    game.camera.center = project(p.x,p.y);
    click_control(ACT_FISH_CLAIM,who);
    CHECK(game.dirty && day_trip(&game.day,who) == -1);
    CHECK(game.day.jelly == jelly+jars && game.pickups.count == bursts+1);
    CHECK(game.pickups.bursts[bursts].jelly == jars);
    CHECK(game.pickups.bursts[bursts].xp == gain);
    CHECK(strstr(game.message,gain == 2 ? "+2 XP" : "+4 XP") && strstr(game.message,"jelly"));
    act(ACT_FISH_CLAIM,who);
    CHECK(game.day.jelly == jelly+jars && game.pickups.count == bursts+1);
    CHECK(game.day.kitchen.coins == coins && game.day.kitchen.xp == xp+gain);
}

static void check_solos(void)
{
    FirstDay *d = &game.day;
    // Consecutive deterministic rolls: a rare catch, then a rare miss.
    d->fishing_seed = 194;
    int jelly = d->jelly;
    act(ACT_FISH_SOLO,SPONGEBOB);
    act(ACT_RESIDENT,SPONGEBOB);
    click_control(ACT_FISH_PANEL,SPONGEBOB);
    CHECK(game.panel == FISH_PANEL && game.fisher == SPONGEBOB);
    act(ACT_FISH_SOLO,PATRICK);
    act(ACT_FISH_PAIR,PATRICK);
    CHECK(day_trip(d,SPONGEBOB) == -1 && day_trip(d,PATRICK) == -1 && d->fishing_seed == 194);
    game.dirty = false;
    click_control(ACT_FISH_SOLO,SPONGEBOB);
    int a = day_trip(d,SPONGEBOB);
    CHECK(game.dirty && game.panel == NO_PANEL && a >= 0);
    CHECK(d->trips[a].ticks == FISH_TICKS && day_trip(d,PATRICK) == -1);
    CHECK(d->trips[a].color != JELLY_PINK && d->trips[a].caught);
    day_step(d,SIM_HZ);
    act(ACT_RESIDENT,PATRICK);
    click_control(ACT_FISH_PANEL,PATRICK);
    act(ACT_FISH_PAIR,PATRICK);
    CHECK(day_trip(d,PATRICK) == -1);
    click_control(ACT_FISH_SOLO,PATRICK);
    int b = day_trip(d,PATRICK);
    CHECK(b >= 0 && b != a && d->trips[b].ticks == FISH_TICKS);
    CHECK(d->trips[b].color != JELLY_PINK && !d->trips[b].caught);

    // A meal still reaches a busy resident; its own bonus is separate.
    Wish wish = d->wishes[SPONGEBOB];
    CHECK(day_hungry(d,SPONGEBOB));
    d->kitchen.stock[wish.food] = 1;
    click_control(ACT_MEAL,wish.food);
    story_drop(&game,SPONGEBOB);
    CHECK(!d->kitchen.stock[wish.food] && d->wishes[SPONGEBOB].served == wish.served+1);
    CHECK(game.meals[SPONGEBOB].left == MEAL_TICKS);
    CHECK(d->jelly == jelly+game.meals[SPONGEBOB].paid.jelly);
    jelly = d->jelly;

    act(ACT_MOVE,-1);
    story_click(&game,day_lot_index(d,NET_LOT));
    confirm_store((Cell){14,5},0);
    CHECK(town_at(&game.town,footprints,(Cell){10,5}) == -1);
    CHECK(day_trip(d,SPONGEBOB) == a && day_trip(d,PATRICK) == b);
    CHECK(d->trips[a].ticks == FISH_TICKS-SIM_HZ && d->trips[b].ticks == FISH_TICKS);
    reload();
    day_step(d,FISH_TICKS-SIM_HZ-1);
    act(ACT_FISH_CLAIM,SPONGEBOB);
    CHECK(d->jelly == jelly && d->trips[a].ticks == 1);
    CHECK(day_step(d,1));
    CHECK(!d->trips[a].ticks && d->trips[b].ticks == SIM_HZ);
    reload();
    claim_once(SPONGEBOB,3,2);
    reload();
    act(ACT_FISH_CLAIM,SPONGEBOB);
    CHECK(d->jelly == jelly+3 && day_trip(d,PATRICK) == b);
    CHECK(day_step(d,SIM_HZ));
    claim_once(PATRICK,1,2);
    CHECK(day_valid(d));
}

static void check_team(int seed, bool caught)
{
    FirstDay *d = &game.day;
    d->fishing_seed = seed;
    int jelly = d->jelly;
    act(ACT_RESIDENT,PATRICK);
    click_control(ACT_FISH_PANEL,PATRICK);
    if (day_fish_cooldown(d,PATRICK,true,false)) {
        act(ACT_FISH_PAIR,PATRICK);
        CHECK(game.panel == FISH_PANEL && d->fishing_seed == seed && day_trip(d,PATRICK) < 0);
        close_panel();
        day_step(d,ACTIVITY_COOLDOWN_TICKS);
        // The Pineapple rent falls due during the break. Finish the visit.
        walk_step(&game,45*SIM_HZ);
        act(ACT_FISH_PANEL,PATRICK);
    }
    click_control(ACT_FISH_PAIR,PATRICK);
    int slot = day_trip(d,PATRICK);
    CHECK(slot >= 0 && slot == day_trip(d,SPONGEBOB));
    CHECK(d->trips[slot].color != JELLY_PINK && d->trips[slot].caught == caught);
    CHECK(d->trips[slot].ticks == FISH_TICKS && game.panel == NO_PANEL);
    if (caught) {
        d->rent = SIM_HZ;
        day_step(d,SIM_HZ);
        CHECK(!d->rent && d->visits[SPONGEBOB] < 0);
        int coins = d->kitchen.coins;
        story_click(&game,day_lot_index(d,PINEAPPLE_LOT));
        CHECK(game.panel == PRODUCTION_PANEL && game.station == HOME_KITCHEN);
        click_control(ACT_RENT,PINEAPPLE_LOT);
        act(ACT_CLOSE,0);
        CHECK(d->rent == RENT_TICKS && d->kitchen.coins == coins+10);
        CHECK(d->trips[slot].ticks == FISH_TICKS-SIM_HZ);
        reload();
    }
    CHECK(day_step(d,d->trips[slot].ticks));
    CHECK(d->jelly == jelly && day_trip(d,SPONGEBOB) == slot);
    reload();
    claim_once(PATRICK,caught ? 5 : 3,4);
    CHECK(day_trip(d,SPONGEBOB) == -1);
    reload();
    act(ACT_FISH_CLAIM,SPONGEBOB);
    CHECK(d->jelly == jelly+(caught ? 5 : 3) && day_valid(d));
}

int main(void)
{
    check_store();
    check_solos();
    check_team(44,false);
    check_team(49,true);
    return EXIT_SUCCESS;
}
