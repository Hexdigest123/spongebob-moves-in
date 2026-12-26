#include "editor.h"
#include "core/elapsed.h"
#include "ui/widgets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void setup(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    FirstDay *d = &game.day;
    day_init(d);
    d->kitchen.coins = 5000;
    d->kitchen.stock[BURGER] = 2;
    d->harvests = 63;
    d->lots[PINEAPPLE_LOT] = (Cell){11,21};
    d->lots[DAVE_LOT] = (Cell){16,13};
    CHECK(day_valid(d) && day_town(d,&game.town));
    CHECK(!day_finds_step(d,&game.town,INT_MAX) && !d->finds.seed);
    editor_action(&game,(Action){ACT_FINDS,0});
    CHECK(game.panel == NO_PANEL);
    CHECK(day_deliver(d,DAVE,0,NULL));
    story_neighbors(&game);
}

static void clocks(void)
{
    setup();
    FirstDay *d = &game.day;
    unsigned random = d->random;
    CHECK(!day_finds_step(d,&game.town,1));
    GroundFind *chest = &d->finds.item[FIND_CHEST], *wood = &d->finds.item[FIND_WOOD];
    CHECK(chest->ticks+1 == 30*SIM_HZ);
    CHECK(wood->ticks+1 >= 10*SIM_HZ && wood->ticks+1 <= 20*SIM_HZ);
    TownFinds before = d->finds;
    d->saved_at = 1;
    d->saved_fast = true;
    day_elapsed(d,1000000000);
    CHECK(!memcmp(&before,&d->finds,sizeof before));
    CHECK(!day_finds_step(d,&game.town,wood->ticks-1) && wood->ticks == 1);
    CHECK(day_finds_step(d,&game.town,1) == 1<<FIND_WOOD);
    CHECK(wood->tile && wood->amount == 4 && chest->ticks > 0);
    GroundFind first = *wood;
    CHECK(day_finds_step(d,&game.town,chest->ticks) == 1<<FIND_CHEST);
    CHECK(!memcmp(wood,&first,sizeof first) && chest->tile && chest->tile != wood->tile);
    CHECK(d->random == random && day_valid(d));
    before = d->finds;
    CHECK(!day_finds_step(d,&game.town,INT_MAX) && !memcmp(&before,&d->finds,sizeof before));
    int jelly = d->jelly, coins = d->kitchen.coins;
    d->kitchen.xp = INT_MAX;
    CHECK(!day_find_claim(d,FIND_CHEST,NULL) && !memcmp(&before,&d->finds,sizeof before));
    d->kitchen.xp = 154;
    GroundFind paid;
    CHECK(day_find_claim(d,FIND_CHEST,&paid));
    CHECK(chest->ticks >= 57600*SIM_HZ && chest->ticks <= 129600*SIM_HZ);
    CHECK(d->kitchen.xp == 154+paid.xp && d->kitchen.coins == coins+115 &&
          d->jelly == jelly+10+paid.amount && !day_find_claim(d,FIND_CHEST,NULL));
    CHECK(day_find_claim(d,FIND_WOOD,&paid) && paid.amount == 4 && d->finds.driftwood == 4);
    CHECK(!day_find_claim(d,FIND_WOOD,NULL) && day_valid(d));
    for (int i = 0; i < 10; ++i) {
        int stock = d->finds.driftwood;
        CHECK(wood->ticks >= 300*SIM_HZ && wood->ticks <= 7200*SIM_HZ);
        CHECK(day_finds_step(d,&game.town,wood->ticks) & (1<<FIND_WOOD));
        CHECK(day_find_claim(d,FIND_WOOD,&paid) && paid.amount >= 1 && paid.amount <= 5);
        CHECK(d->finds.driftwood == stock+paid.amount && day_valid(d));
    }
}

static void full_map(void)
{
    setup();
    FirstDay *d = &game.day;
    Town *t = &game.town;
    d->lots[BAKERY_LOT] = (Cell){20,9};
    d->sectors |= 1<<1;
    CHECK(day_clear(d,(Cell){10,2},0) && day_town(d,t));
    Cell buried = {11,2};
    CHECK(day_start_clearing(d,buried,0,DRIFTWOOD,NULL));
    ClearingJob job = d->clearing[0];
    CHECK(job.ticks > 0);
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            day_road(d,t,(Cell){x,y},true);
    CHECK(day_valid(d) && !finds_room(d,t) && !day_finds_step(d,t,INT_MAX));
    CHECK(d->finds.item[FIND_CHEST].ticks && d->finds.item[FIND_WOOD].ticks);
    unsigned char paved[ROAD_BYTES];
    memcpy(paved,d->paving,sizeof paved);
    int appeared = 0;
    for (int x = 9; x < 18 && !appeared; ++x) {
        CHECK(day_road(d,t,(Cell){x,1},false));
        appeared = day_finds_step(d,t,5*SIM_HZ);
    }
    CHECK(appeared == 1 || appeared == 2);
    int kind = appeared == 1 ? FIND_CHEST : FIND_WOOD;
    Cell tile = find_cell(&d->finds.item[kind]);
    CHECK(day_find_at(d,tile) == kind && day_owned(d,tile));
    CHECK(!day_road(d,t,tile,true) && !day_roads_restore(d,t,paved));
    CHECK(!day_build(d,t,(Object){SIGN,tile.x,tile.y}));
    CHECK(!day_move(d,t,3,tile) && !day_start_clearing(d,tile,0,DRIFTWOOD,NULL));
    CHECK(!day_finds_step(d,t,INT_MAX) && day_valid(d));
    CHECK(!memcmp(&job,&d->clearing[0],sizeof job));
    CHECK(day_find_claim(d,kind,NULL) && finds_room(d,t) && day_road(d,t,tile,true));
    CHECK(day_step(d,job.ticks) && day_collect_clearing(d,0,NULL) && day_valid(d));
}

static void beside_house(void)
{
    setup();
    FirstDay *d = &game.day;
    // Both side tiles of the Pineapple are clear. A third tile is behind
    // the roof and the fourth is open sand well away from the house.
    Town t = {.count=1,.objects={{PINEAPPLE,17,17}}};
    Cell left = {16,19}, right = {19,16}, behind = {16,16}, open = {22,22};
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) t.paths[y][x] = true;
    t.paths[behind.y][behind.x] = t.paths[open.y][open.x] = false;
    t.paths[left.y][left.x] = t.paths[right.y][right.x] = false;
    int sides = 0;
    for (int i = 1; i <= 32; ++i) {
        d->finds = (TownFinds){.seed=i,.item={{.ticks=1},{.ticks=10*SIM_HZ}}};
        CHECK(day_finds_step(d,&t,1) == 1<<FIND_CHEST);
        if (day_find_at(d,left) == FIND_CHEST) sides |= 1;
        else if (day_find_at(d,right) == FIND_CHEST) sides |= 2;
        else CHECK(0);
    }
    CHECK(sides == 3);
    // A second building down-screen blocks the left side, even though
    // its footprint doesn't touch the pickup tile.
    t.objects[t.count++] = (Object){MOAI,18,21};
    d->finds.item[FIND_CHEST] = (GroundFind){.ticks=1};
    CHECK(day_finds_step(d,&t,1) && day_find_at(d,right) == FIND_CHEST);
    t.paths[right.y][right.x] = true;
    d->finds.item[FIND_CHEST] = (GroundFind){.ticks=1};
    CHECK(day_finds_step(d,&t,1) && day_find_at(d,open) == FIND_CHEST);
}

static Action hit(float x, float y)
{
    game.pointer = (Vector2){x,y};
    return menus(&game,&art,false);
}

static void notices(void)
{
    setup();
    game.panel = TALK_PANEL;
    game.message_time = 0;
    story_finds_step(&game,30*SIM_HZ);
    CHECK(game.pending_finds == 3 && !game.message_time && game.dirty);
    game.panel = NO_PANEL;
    editor_message(&game,"Lunch complete!");
    story_finds_step(&game,1);
    CHECK(game.pending_finds == 3 && !strcmp(game.message,"Lunch complete!"));
    game.message_time = 0;
    story_finds_step(&game,1);
    CHECK(!game.pending_finds && strstr(game.message,"Treasure and driftwood"));
    game.message_time = 0;
    story_finds_step(&game,1);
    CHECK(!game.message_time);
}

static void controls(void)
{
    setup();
    FirstDay *d = &game.day;
    CHECK(day_finds_step(d,&game.town,INT_MAX) == 3);
    Action button = hit(809,635);
    CHECK(button.type == ACT_FINDS);
    editor_action(&game,button);
    CHECK(game.panel == FINDS_PANEL);
    Action locate = hit(861,409);
    CHECK(locate.type == ACT_LOCATE_FIND && locate.value == FIND_WOOD);
    editor_action(&game,locate);
    CHECK(game.panel == NO_PANEL && d->finds.driftwood == 0);
    Action pickup = hit(640,360);
    CHECK(pickup.type == ACT_CLAIM_FIND && pickup.value == FIND_WOOD);
    game.drag_food = BURGER;
    editor_action(&game,pickup);
    CHECK(!d->finds.driftwood);
    game.drag_food = -1;
    editor_action(&game,pickup);
    editor_action(&game,pickup);
    CHECK(game.dirty && d->finds.driftwood == 4 && game.pickups.count == 1);
    editor_action(&game,(Action){ACT_PANTRY,0});
    int items[PANTRY_ITEMS], n = pantry_items(d,items);
    CHECK(items[n-1] == PANTRY_WOOD && game.panel == PANTRY_PANEL);
    Action wood = {0};
    for (int y = 180; y < 548 && !wood.type; y += 24)
        for (int x = 160; x < 1140; x += 40)
            if (hit(x,y).type == ACT_FINDS) { wood = hit(x,y); break; }
    CHECK(wood.type == ACT_FINDS);
    editor_action(&game,wood);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == PANTRY_PANEL);
    editor_action(&game,wood);
    Action collect = hit(860,295);
    CHECK(collect.type == ACT_CLAIM_FIND && collect.value == FIND_CHEST);
    editor_action(&game,collect);
    CHECK(!d->finds.item[FIND_CHEST].tile && game.panel == NO_PANEL && day_valid(d));
}

int main(void)
{
    clocks();
    full_map();
    beside_house();
    notices();
    controls();
    return 0;
}
