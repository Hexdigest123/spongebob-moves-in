#include "core/city_route.h"
#include "editor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static const char *path = "outer-story-test.town1";

static void act(ActionType type, int value)
{
    editor_action(&game,(Action){type,value});
}

static void buy(int x, int y)
{
    CityQuote q;
    CHECK(city_quote(game.city,(Cell){x,y},&q) && city_purchase(game.city,q));
}

static void clear_site(int x, int y, int w, int h)
{
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            Cell c = {x+i,y+j};
            if (!city_obstacle(game.city,c)) continue;
            CHECK(city_clear(game.city,c,0));
            game.day.outer_cleared = true;
        }
}

static void pin(int x, int y)
{
    CHECK(game.tool == PLACE);
    game.preview.x = x;
    game.preview.y = y;
    game.pinned = true;
}

static void move(int index, int x, int y)
{
    act(ACT_MOVE,index);
    pin(x,y);
    CHECK(preview_result(&game) == PLACE_OK);
    act(ACT_CONFIRM,0);
    CHECK(game.tool == BROWSE && game.town.objects[index].x == x && game.town.objects[index].y == y);
}

static void reload(void)
{
    CHECK(city_slot_save(game.city,path));
    City *loaded = NULL;
    CHECK(city_slot_load(&loaded,path,0));
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    game.city = loaded;
    CHECK(city_attach(loaded,&game.day) && day_town(&game.day,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
}

static void paint(Cell c, bool erase)
{
    game.hover_cell = c;
    game.over_world = true;
    game.pointer = cell_screen(game.camera,c.x,c.y);
    editor_paint(&game,erase);
    game.painting = game.stroke_cell = false;
}

static void streets(void)
{
    act(ACT_ROADS,0);
    Cell old = {2,13}, west = {-4,13};
    paint(old,false);
    CHECK(city_paved(game.city,old) && game.town.paths[old.y][old.x]);
    paint(west,false);
    CHECK(city_paved(game.city,west));
    act(ACT_ROADS,0);
    act(ACT_MOVE,0);
    pin(-4,12);
    CHECK(preview_result(&game) == PLACE_PATH);
    act(ACT_CONFIRM,0);
    CHECK(game.tool == PLACE);
    act(ACT_CLOSE,0);
    act(ACT_ROADS,0);
    act(ACT_UNDO,0);
    CHECK(!city_paved(game.city,west));
    act(ACT_UNDO,0);
    CHECK(!city_paved(game.city,old) && !game.town.paths[old.y][old.x]);
    act(ACT_ROADS,0);
    CityRoute route = city_route_cell(game.city,old,west);
    CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count == 6);
    CHECK(route.hops[5].x == west.x && route.hops[5].y == west.y);
    city_route_free(&route);
}

static void shop(void)
{
    CityId shop = city_at(game.city,game.day.opening[0]);
    CHECK(shop && day_start(&game.day,job_slot(GRILL,0),PATTY));
    int coins = game.day.kitchen.coins;
    Cell original = game.day.opening[0];
    move(0,-1,11);
    CHECK(!city_at(game.city,original));
    for (int turn = 0; turn < 4; ++turn) {
        game.hovered = 0;
        act(ACT_FLIP,0);
        CHECK(game.pinned && preview_result(&game) == PLACE_OK);
        act(ACT_CONFIRM,0);
        CHECK(game.town.flipped[0] == (turn+1)%4);
        Object o = game.town.objects[0];
        Footprint f = town_footprint(&game.town,footprints,0);
        CHECK(o.x < 0 && o.x+f.w > 0);
        for (int y = o.y; y < o.y+f.h; ++y)
            for (int x = o.x; x < o.x+f.w; ++x)
                CHECK(city_at(game.city,(Cell){x,y}) == shop);
    }
    CHECK(game.day.kitchen.coins == coins);
    act(ACT_MOVE,0);
    pin(-10,11);
    CHECK(preview_result(&game) == PLACE_OUTSIDE);
    act(ACT_CONFIRM,0);
    CHECK(game.tool == PLACE && game.day.opening[0].x == -1);
    pin(-7,11);
    CHECK(preview_result(&game) == PLACE_OK);
    // Revalidate the confirmation after another edit reaches a pinned site.
    CHECK(city_pave(game.city,(Cell){-5,15},true));
    act(ACT_CONFIRM,0);
    CHECK(game.tool == PLACE && game.day.opening[0].x == -1);
    CHECK(city_pave(game.city,(Cell){-5,15},false));
    act(ACT_CONFIRM,0);
    CHECK(game.tool == BROWSE && city_at(game.city,(Cell){-5,15}) == shop);
    CHECK(!city_pave(game.city,(Cell){-5,15},true));
    reload();
    CHECK(city_at(game.city,(Cell){-5,15}) == shop && !city_at(game.city,original));
    act(ACT_LIST,0);
    game.pointer = (Vector2){350,274};
    Action locate = menus(&game,&art,false);
    CHECK(locate.type == ACT_FIND_ADDRESS && (CityId)locate.value == shop);
    editor_action(&game,locate);
    CHECK(game.find_index == 0 && game.find_left && in_view(cell_screen(game.camera,-6,13)));
    act(ACT_HOME,0);
    game.panel = TASK_PANEL;
    act(ACT_FIND,KRUSTY_KRAB);
    CHECK(game.panel == NO_PANEL && game.find_index == 0 && game.find_left);
    CHECK(in_view(cell_screen(game.camera,-6,13)));
    story_click(&game,0);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == GRILL);
    act(ACT_CLOSE,0);
    int slot = job_slot(GRILL,0);
    CHECK(game.day.kitchen.jobs[slot].food == PATTY && game.day.kitchen.jobs[slot].ticks > 0);
    CHECK(day_step(&game.day,60*SIM_HZ));
    CHECK(day_collect(&game.day,slot) && !day_collect(&game.day,slot));
    story_camera(&game.camera);
    game.panel = TASK_PANEL;
    act(ACT_RESIDENT,KRABS);
    CHECK(game.focus_who == KRABS && game.focus_left > 0);
    CHECK(in_view(cell_screen(game.camera,game.walkers[KRABS].cell.x,game.walkers[KRABS].cell.y)));
}

static void build(void)
{
    int coins = game.day.kitchen.coins;
    act(ACT_LOT,DAVE_LOT);
    pin(-1,-1);
    CHECK(preview_result(&game) == PLACE_OUTSIDE); // Missing just the northwest corner.
    act(ACT_CONFIRM,0);
    CHECK(game.day.kitchen.coins == coins && !day_placed(&game.day,DAVE_LOT));
    buy(-1,-1);
    clear_site(-1,-1,3,3);
    coins = game.day.kitchen.coins;
    CHECK(preview_result(&game) == PLACE_OK);
    act(ACT_CONFIRM,0);
    CHECK(game.tool == BROWSE && day_placed(&game.day,DAVE_LOT));
    CHECK(game.day.construction[DAVE_LOT] && game.day.kitchen.coins == coins-DAVE_PRICE);
    CityId house = city_at(game.city,(Cell){-1,-1});
    CHECK(house && house == city_at(game.city,(Cell){0,-1}));
    reload();
    CHECK(city_at(game.city,(Cell){-1,-1}) == house && game.day.construction[DAVE_LOT]);
    clear_site(-8,2,4,4);
    move(day_lot_index(&game.day,DAVE_LOT),-8,2);
    CHECK(!city_at(game.city,(Cell){0,-1}) && !game.day.seam_lots);
    story_build_step(&game,build_ticks(DAVE_LOT));
    CHECK(day_built(&game.day,DAVE_LOT) && day_present(&game.day,DAVE));
    CHECK(game.panel == TALK_PANEL);
    act(ACT_TALK_SKIP,0);
    CityRecord rec;
    CHECK(city_get(game.city,house,&rec) && !rec.building.construction);
    CHECK(rec.building.object.x == -8 && rec.building.object.y == 2);
    // The Pineapple spans the same four parcels on either side of zero.
    CityId home = city_at(game.city,game.day.lots[PINEAPPLE_LOT]);
    move(day_lot_index(&game.day,PINEAPPLE_LOT),-1,-1);
    reload();
    for (int y = -1; y <= 0; ++y)
        for (int x = -1; x <= 0; ++x)
            CHECK(city_at(game.city,(Cell){x,y}) == home);
    CHECK(day_built(&game.day,DAVE_LOT) && game.neighbors[DAVE].x < 0);
}

static void follow(void)
{
    act(ACT_LEVEL,0);
    CHECK(game.panel == LEVEL_PANEL);
    game.pointer = (Vector2){316,279};
    Action track = menus(&game,&art,false);
    CHECK(track.type == ACT_FOLLOW && track.value == DAVE);
    editor_action(&game,track);
    CHECK(game.following == DAVE+1 && game.panel == NO_PANEL && !game.focus_left);
    for (int i = 0; i < 10*SIM_HZ; ++i) {
        walk_step(&game,1);
        story_follow_camera(&game);
        Walker *w = game.walkers+DAVE;
        Vector2 p = cell_screen(game.camera,w->position.x,w->position.y);
        CHECK(p.x > 639 && p.x < 641 && in_view(p));
    }
    game.pointer = (Vector2){640,129};
    Action stop = menus(&game,&art,false);
    CHECK(stop.type == ACT_CLOSE);
    editor_action(&game,stop);
    CHECK(!game.following && game.panel == NO_PANEL);
    act(ACT_LEVEL,0);
    editor_action(&game,track);
    CHECK(game.following == DAVE+1);
    act(ACT_HOME,0);
    CHECK(!game.following && !in_view(cell_screen(game.camera,-8,2)));
}

int main(void)
{
    viewport_fit(VIEW_W,VIEW_H);
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    CHECK(day_build(&game.day,&game.town,(Object){PINEAPPLE,11,22}));
    game.day.kitchen.coins = 50000;
    game.day.harvests = 63;
    game.day.kitchen.stock[BURGER] = 1;
    game.city = city_import(&game.day,42);
    CHECK(game.city && city_attach(game.city,&game.day));
    buy(0,1);
    buy(-1,1);
    buy(0,0);
    buy(-1,0);
    buy(0,-1);
    story_neighbors(&game);
    // A single uncleared root blocks placement, even on purchased sand.
    int blocked = 0;
    for (int y = 9; y <= 17; ++y)
        for (int x = -9; x < 0; ++x) {
            if (!city_obstacle(game.city,(Cell){x,y})) continue;
            CHECK(city_check_story(game.city,&game.town,(Object){GARDEN,x,y},-1,0) == PLACE_OCCUPIED);
            ++blocked;
        }
    CHECK(blocked);
    clear_site(-9,9,9,9);
    streets();
    shop();
    build();
    follow();
    city_free(game.city);
    CHECK(remove(path) == 0);
    return 0;
}
