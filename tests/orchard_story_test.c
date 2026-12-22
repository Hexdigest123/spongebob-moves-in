/* HEX-261: plant, move, locate and harvest through the Story controls. */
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

static bool click(ActionType type, int value)
{
    for (int y = 10; y < VIEW_H; y += 20)
        for (int x = 10; x < VIEW_W; x += 20) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type != type || hit.value != value) continue;
            editor_action(&game,hit);
            return true;
        }
    return false;
}

static void orchard(void)
{
    CHECK(click(ACT_BUILD,0));
    CHECK(click(ACT_BUILD_PAGE,7));
    CHECK(game.panel == BUILD_PANEL && game.build_page == 7);
}

static int confirm(Cell cell, int cost)
{
    CHECK(game.tool == PLACE && !game.pinned && game.preview.kind == LEMON_TREE);
    editor_action(&game,(Action){ACT_FLIP,0});
    CHECK(!game.preview_flipped && !click(ACT_FLIP,0));
    game.camera.center = project(cell.x,cell.y);
    editor_preview_at(&game,cell_screen(game.camera,cell.x,cell.y));
    CHECK(preview_result(&game) == PLACE_OK);
    game.pinned = true;
    int coins = game.day.kitchen.coins;
    CHECK(click(ACT_CONFIRM,0));
    CHECK(game.tool == BROWSE && game.day.kitchen.coins == coins-cost);
    int index = town_at(&game.town,footprints,cell);
    CHECK(index >= 0 && game.town.objects[index].kind == LEMON_TREE);
    return index;
}

int main(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    day_init(d);
    CHECK(day_town(d,&game.town));
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    k->coins = 50000;
    k->stock[BURGER] = 1;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&game.town,(Object){BAKERY,20,9}));
    CHECK(day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&game.town,(Object){MOAI,10,1}));
    CHECK(day_build(d,&game.town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(d,&game.town,(Object){NET_STORE,12,5}));
    story_neighbors(&game);
    int offer = TREE_OFFER+(LEMON_TREE-APPLE_TREE);
    k->xp = 40000;
    orchard();
    CHECK(!click(ACT_LOT,offer));
    CHECK(day_build(d,&game.town,(Object){MARKET,15,5}));
    k->xp = 1150;
    CHECK(!click(ACT_LOT,offer));
    k->xp = 40000;
    k->coins = 2499;
    CHECK(!click(ACT_LOT,offer));
    k->coins = 5000;
    CHECK(click(ACT_LOT,offer));
    int index = confirm((Cell){9,5},2500);
    FruitTree first = d->trees[0];
    story_click(&game,index);
    CHECK(strstr(game.message,"6:00:00") && strstr(game.message,recipes[LEMON].name));
    game.fast = true;
    story_click(&game,index);
    CHECK(strstr(game.message,"18:00 at 20x"));
    game.fast = false;
    CHECK(!day_start_clearing(d,(Cell){9,5},0,CLAM,NULL));
    CHECK(!k->stock[LEMON] && !game.pickups.count);

    CHECK(click(ACT_MOVE,-1));
    CHECK(click(ACT_LIST,0));
    CHECK(click(ACT_MOVE_PAGE,index/9));
    CHECK(click(ACT_MOVE,index));
    CHECK(confirm((Cell){10,5},0) == index);
    CHECK(day_tree_at(d,(Cell){9,5}) == -1 && day_tree_at(d,(Cell){10,5}) == 0);
    CHECK(d->trees[0].ticks == first.ticks && d->trees[0].yield == first.yield);
    orchard();
    CHECK(click(ACT_LOT,offer));
    int other = confirm((Cell){11,5},2500);
    CHECK(day_tree_at(d,(Cell){11,5}) == 1 && orchard_step(d,first.ticks));

    int xp = k->xp, stock = day_stock_limit(d,LEMON)-first.yield+1;
    k->stock[LEMON] = stock;
    story_click(&game,index);
    CHECK(strstr(game.message,"Pantry full") && k->stock[LEMON] == stock && k->xp == xp);
    CHECK(!d->trees[0].ticks && d->trees[0].yield == first.yield && !game.pickups.count);
    k->stock[LEMON] = 0;
    game.dirty = false;
    story_click(&game,index);
    CHECK(game.dirty && game.cue == CUE_HARVEST && k->stock[LEMON] == first.yield && k->xp == xp+1);
    CHECK(game.pickups.count == 1 && game.pickups.bursts[0].xp == 1);
    CHECK(strstr(game.message,TextFormat("+%d %s",first.yield,recipes[LEMON].name)));

    orchard();
    editor_action(&game,(Action){ACT_HARVEST_TREE,1});
    CHECK(click(ACT_FIND,LEMON_TREE));
    CHECK(game.panel == NO_PANEL && game.find_index == other && game.find_left > 0);
    CHECK(click(ACT_PANTRY,0));
    CHECK(click(ACT_FIND,LEMON_TREE));
    CHECK(game.panel == NO_PANEL && game.find_index == other);
    CHECK(!d->trees[1].ticks && k->stock[LEMON] == first.yield);
    int yield = d->trees[1].yield;
    k->stock[LEMON] = 0;
    CHECK(click(ACT_HARVEST_TREE,1));
    CHECK(k->stock[LEMON] == yield && k->xp == xp+2 && d->trees[1].ticks == first.ticks);
    CHECK(!click(ACT_HARVEST_TREE,1));

    // At level 19 the second lemon is the last one. The next still opens at 21.
    k->coins = 2500;
    orchard();
    CHECK(!click(ACT_LOT,offer));
    editor_action(&game,(Action){ACT_LOT,offer});
    CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
    k->xp = 52275;
    CHECK(click(ACT_LOT,offer) && game.preview.kind == LEMON_TREE);
    return 0;
}
