/* HEX-285: temporary sites with four, two and one legal facings. */
#include "core/boardwalk.h"
#include "core/city_route.h"
#include "core/day_codec.h"
#include "core/season.h"
#include "editor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// Test-only tables. Use an existing 2x3 kind to exercise a change of footprint.
static const SeasonGoal place[] = {{.type=GOAL_PLACE}};
#define SITE(date,kind) .name="Site", .resident=KRABS, .opens=date, .closes=date, .prop=kind, \
                        .goals=place, .goal_count=1
const SeasonDef season_defs[SEASON_COUNT] = {
    [SEASON_WINTER] = {SITE(101,BOTTLE_SHOOTER)},
    [SEASON_CARNIVAL] = {SITE(201,HAMMOCK), .turns=SEASON_SWEETHEARTS},
    [SEASON_SWEETHEARTS] = {SITE(201,HAMMOCK), .turns=SEASON_CARNIVAL},
    [SEASON_GAMES] = {SITE(523,LIGHTHOUSE), .fixed_site=true},
    [SEASON_HALLOWEEN] = {SITE(1001,HOSPITAL)}
};

static Game game;
static const char path[] = "season-site-test.town1";

static void workshop(int facing)
{
    FirstDay *d = &game.day;
    Town *town = &game.town;
    CHECK(day_town(d,town) && day_build(d,town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,town,(Object){DAVE_HOME,20,21}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,town,(Object){BAKERY,20,9}) && day_clear(d,(Cell){26,9},0));
    CHECK(day_build(d,town,(Object){ROCK_HOME,15,1}) && day_build(d,town,(Object){MOAI,10,1}));
    CHECK(day_build(d,town,(Object){NET_STORE,10,5}) && day_build(d,town,(Object){CHUM_BUCKET,13,5}));
    CHECK(day_build(d,town,(Object){CHUMINATOR,18,1}));
    d->chum_made = d->chum_served = d->wishes[PLANKTON].served = d->lab_done = d->work_done[PLANKTON] = 1;
    CHECK(day_build_facing(d,town,(Object){WORKSHOP,22,1},facing) && day_valid(d));
}

static void open_site(int date, int shop)
{
    game_init(&game);
    game.mode = STORY;
    game.panel = NO_PANEL;
    game.local_date = date;
    day_init(&game.day);
    game.day.kitchen.coins = 200000;
    game.day.kitchen.xp = 200000;
    game.day.sectors = 0xffff;
    if (shop >= 0) workshop(shop);
    CHECK(season_date(&game.day,date) == SEASON_STARTED);
    season_told(&game.day);
    game.city = city_import(&game.day,307);
    CHECK(game.city && city_attach(game.city,&game.day) && day_town(&game.day,&game.town));
    story_neighbors(&game);
}

static void land(int x, int y)
{
    CityQuote q;
    CHECK(city_quote(game.city,(Cell){x,y},&q) && city_purchase(game.city,q));
    for (int j = 0; j < DAY_EDGE; ++j)
        for (int i = 0; i < DAY_EDGE; ++i) {
            Cell at = {x*DAY_EDGE+i,y*DAY_EDGE+j};
            if (!city_obstacle(game.city,at)) continue;
            CHECK(city_clear(game.city,at,0));
            game.day.outer_cleared = true;
        }
    CHECK(day_town(&game.day,&game.town));
}

static int site(void)
{
    int i = season_index(&game.day,&game.town);
    CHECK(i >= 0);
    return i;
}

static void reload(void)
{
    CHECK(city_slot_save(game.city,path));
    city_free(game.city);
    game.city = NULL;
    CHECK(city_slot_load(&game.city,path,0) && city_attach(game.city,&game.day));
    CHECK(day_town(&game.day,&game.town) && city_validate_layout(game.city,&game.town));
    story_neighbors(&game);
    CHECK(!remove(path));
}

static void check_site(Object o, int facing)
{
    CHECK(game.day.season.facing == facing && game.town.flipped[site()] == facing);
    CityId id = city_at(game.city,(Cell){o.x,o.y});
    CityRecord r;
    CHECK(id && city_get(game.city,id,&r) && r.type == CITY_BUILDING && r.building.facing == facing);
    CHECK(r.building.object.kind == o.kind && r.building.object.x == o.x && r.building.object.y == o.y);
    Footprint f = oriented(footprints[o.kind],facing);
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x) {
            Cell c = {o.x+x,o.y+y};
            CHECK(city_at(game.city,c) == id && town_at(&game.town,footprints,c) == site());
        }
}

static void turn(int facing)
{
    game.hovered = site();
    game.dirty = false;
    editor_action(&game,(Action){ACT_FLIP,0});
    CHECK(game.tool == PLACE && game.moving == site() && game.pinned && game.preview_flipped == facing);
}

static void confirm(void)
{
    CHECK(preview_result(&game) == PLACE_OK);
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.tool == BROWSE && game.dirty);
}

static void move(Object to, int facing)
{
    Object from = game.town.objects[site()];
    editor_action(&game,(Action){ACT_MOVE,site()});
    CHECK(game.tool == PLACE && !game.season_prop && game.preview_flipped == facing);
    game.preview = to;
    game.pinned = true;
    confirm();
    reload();
    check_site(to,facing);
    CHECK(!city_at(game.city,(Cell){from.x,from.y}));
}

static void rectangle(void)
{
    open_site(20271001,-1);
    land(-1,0);
    land(0,-1);
    land(-1,-1);
    Object edge = {HOSPITAL,-5,7}, at = {HOSPITAL,-5,-5};
    CHECK(footprints[at.kind].w == 2 && footprints[at.kind].h == 3);
    CHECK(city_check_story(game.city,&game.town,edge,-1,0) == PLACE_OUTSIDE);
    CHECK(city_check_story(game.city,&game.town,edge,-1,1) == PLACE_OK);
    CHECK(!season_place_facing(&game.day,&game.town,edge,4));
    story_place_season(&game);
    game.preview = edge;
    game.pinned = true;
    CHECK(game.season_prop && preview_result(&game) == PLACE_OUTSIDE);
    editor_action(&game,(Action){ACT_FLIP,0});
    CHECK(game.preview_flipped == 1);
    confirm();
    reload();
    check_site(edge,1);
    turn(2);
    CHECK(preview_result(&game) == PLACE_OUTSIDE);
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(!game.dirty && game.tool == PLACE);
    check_site(edge,1);
    editor_action(&game,(Action){ACT_CLOSE,0});
    move((Object){HOSPITAL,1,7},1);
    move((Object){HOSPITAL,1,-5},1);
    move(at,1);
    // The third row is outside the old footprint, inside the preview.
    Cell road = {at.x,at.y+2};
    CHECK(city_pave(game.city,road,true));
    turn(2);
    CHECK(preview_result(&game) == PLACE_PATH);
    CHECK(city_pave(game.city,road,false));
    const Cell entrances[] = {{-5,-2},{-2,-5},{-6,-5},{-5,-6}};
    for (int i = 2; i <= 5; ++i) {
        int facing = i%4;
        if (i != 2) turn(facing);
        confirm();
        check_site(at,facing);
        reload();
        check_site(at,facing);
        CityId id = city_at(game.city,(Cell){at.x,at.y});
        Cell freed = (facing & 1) ? (Cell){at.x,at.y+2} : (Cell){at.x+2,at.y};
        CHECK(!city_at(game.city,freed));
        CityRoute route = city_route(game.city,entrances[facing],id);
        CHECK(route.status == CITY_ROUTE_ENTRANCE && !route.count);
        city_route_free(&route);
    }
    land(BOARDWALK_COLUMN,0);
    Object deck = {HOSPITAL,42,1};
    CHECK(city_ground(game.city,(Cell){44,1}) == GROUND_PLANKS);
    CHECK(city_check_story(game.city,&game.town,deck,site(),1) == PLACE_OK);
    ++deck.x; // The extra column would be in the water.
    CHECK(city_check_story(game.city,&game.town,deck,site(),1) == PLACE_OUTSIDE);
    CHECK(city_check_story(game.city,&game.town,deck,site(),0) == PLACE_OK);
    CHECK(season_date(&game.day,20271002) == SEASON_ENDED && !game.day.season.facing);
    CHECK(day_town(&game.day,&game.town) && city_sync_story(game.city,&game.town));
    reload();
    CHECK(!city_at(game.city,(Cell){at.x+2,at.y}) && !game.day.season.placed);
    city_free(game.city);
}

static void refuse(uint8_t *bytes, size_t n)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < n-4; ++i) hash = (hash^bytes[i])*16777619u;
    for (int i = 0; i < 4; ++i) bytes[n-4+i] = (uint8_t)(hash >> (8*i));
    FirstDay before = game.day;
    CHECK(!day_decode(&game.day,bytes,n) && !memcmp(&before,&game.day,sizeof before));
}

static void factory(void)
{
    open_site(20270201,-1);
    Object o = {HAMMOCK,0,0};
    CHECK(!season_place_facing(&game.day,&game.town,o,2));
    CHECK(season_place(&game.day,&game.town,o) && city_sync_story(game.city,&game.town));
    uint8_t original[DAY_SAVE_BYTES], bytes[DAY_SAVE_BYTES];
    size_t n = day_encode(&game.day,original);
    CHECK(n >= 24 && n+13 <= sizeof bytes && !memcmp(original+n-24,"CARN",4));
    FirstDay plain = game.day;
    turn(1);
    confirm();
    check_site(o,1);
    CHECK(day_encode(&game.day,bytes) == n+12 && !memcmp(bytes+n-4,"SFAC\4\0\0\0\1\0\0\0",12));
    CHECK(!memcmp(bytes+n-24,"CARN",4));
    FirstDay loaded = game.day;
    CHECK(day_decode(&loaded,original,n) && !loaded.season.facing);
    CHECK(day_decode(&loaded,bytes,n+12) && loaded.season.facing == 1);
    // Both rows are valid on their own, but SFAC cannot precede CARN.
    memmove(bytes+n-24,bytes+n-4,12);
    memcpy(bytes+n-12,original+n-24,20);
    refuse(bytes,n+12);
    for (int length = 0; length <= 5; ++length) {
        if (length == 4) continue;
        CHECK(day_encode(&game.day,bytes) == n+12);
        bytes[n] = length;
        refuse(bytes,n+8+length);
    }
    CHECK(day_encode(&game.day,bytes) == n+12);
    const int invalid[] = {0,2,3,4,255};
    for (size_t i = 0; i < sizeof invalid/sizeof *invalid; ++i) {
        bytes[n+4] = invalid[i];
        refuse(bytes,n+12);
    }
    reload();
    check_site(o,1);
    turn(0);
    confirm();
    CHECK(day_encode(&game.day,bytes) == n && !memcmp(bytes,original,n));
    turn(1);
    confirm();
    CHECK(season_close(&game.day,20270202,0));
    reload();
    CHECK(game.day.season.closed && !game.day.season.over);
    check_site(o,1);
    // Rolling the clock back after a closed save cannot reopen the factory.
    CHECK(season_date(&game.day,20270201) == SEASON_ENDED && season_date(&plain,20270202) == SEASON_ENDED);
    n = day_encode(&plain,original);
    CHECK(n && day_encode(&game.day,bytes) == n && !memcmp(bytes,original,n));
    game.day.season.facing = 1;
    CHECK(!season_valid(&game.day) && !day_encode(&game.day,bytes));
    city_free(game.city);

    game_init(&game);
    game.mode = SANDBOX;
    game.panel = NO_PANEL;
    game.town = (Town){0};
    CHECK(town_place(&game.town,footprints,o,-1));
    game.selected = 0;
    editor_action(&game,(Action){ACT_FLIP,0});
    CHECK(game.preview_flipped == 1 && game.pinned);
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.town.flipped[0] == 1);
}

static void fixed(int date, int shop)
{
    open_site(date,shop);
    reload();
    CHECK(day_lot_facing(&game.day,WORKSHOP_LOT) == shop && editor_facings(&game,WORKSHOP) == 4);
    Object o = {season_def(&game.day)->prop,0,0};
    CHECK(editor_facings(&game,o.kind) == 1 && !season_place_facing(&game.day,&game.town,o,1));
    CHECK(season_place(&game.day,&game.town,o) && city_sync_story(game.city,&game.town));
    game.hovered = site();
    editor_action(&game,(Action){ACT_FLIP,0});
    CHECK(game.tool == BROWSE && !day_move_facing(&game.day,&game.town,site(),(Cell){0,0},1));
    game.day.season.facing = 1;
    CHECK(!season_valid(&game.day));
    game.day.season.facing = 0;
    reload();
    check_site(o,0);
    CHECK(season_date(&game.day,date+1) == SEASON_ENDED);
    CHECK(day_town(&game.day,&game.town) && city_sync_story(game.city,&game.town));
    reload();
    CHECK(day_lot_facing(&game.day,WORKSHOP_LOT) == shop && editor_facings(&game,WORKSHOP) == 4);
    game.mode = SANDBOX;
    CHECK(editor_facings(&game,o.kind) == (o.kind == BOTTLE_SHOOTER ? 1 : 4));
    city_free(game.city);
}

int main(void)
{
    factory();
    rectangle();
    for (int facing = 0; facing < 4; ++facing) {
        fixed(20270101,facing);
        fixed(20270523,facing);
    }
    return 0;
}
