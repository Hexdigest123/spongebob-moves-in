#include "editor.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void click(int x, int y, ActionType type, int value)
{
    game.pointer = (Vector2){x,y};
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == type && hit.value == value);
    editor_action(&game,hit);
}

static void blocked(const char *reason)
{
    const char *why = tiki_visit_blocker(&game);
    CHECK(why && strstr(why,reason));
    click(1000,580,ACT_BLOCK,0);
    editor_action(&game,(Action){ACT_TIKI_VISIT,0});
    CHECK(game.day.tiki.phase == TIKI_HOME);
}

static Vector2 sand(TownCamera camera, Cell tile)
{
    Vector2 p = cell_screen(camera,tile.x,tile.y);
    int dy = tile.x+tile.y <= 5 ? -32 : tile.x+tile.y >= 19 ? 56 : -80;
    p.y += dy*zoom_scale(camera.zoom);
    return p;
}

static void island_editor(void)
{
    DestinationEditor *e = &game.destination;
    FirstDay *d = &game.day;
    int coins = d->kitchen.coins;
    d->kitchen.coins = 500;
    TownCamera home = e->views[TICKI];
    for (int zoom = 1; zoom <= ZOOM_MAX; ++zoom) {
        TownCamera camera = {{37,221},zoom};
        for (int x = 0; x < DEST_SIZE; ++x)
            for (int y = 0; y < DEST_SIZE; ++y) {
                Cell tile = {x,y};
                if (ticki_reserved(tile)) continue;
                Vector2 p = sand(camera,tile);
                Vector2 drawn = cell_screen(destination_site_camera(camera,TICKI,tile),x,y);
                CHECK(drawn.x == p.x && fabsf(drawn.y-p.y) < .001f);
                Cell hit = destination_cell(camera,TICKI,p,(Footprint){1,1});
                CHECK(hit.x == x && hit.y == y);
                hit = destination_cell(camera,LAGOON,cell_screen(camera,x,y),(Footprint){1,1});
                CHECK(hit.x == x && hit.y == y);
            }
    }

    const Cell origins[] = {{12,2},{2,12},{1,1},{10,10}};
    for (int facing = 0; facing < 4; ++facing) {
        Cell a = origins[facing];
        Footprint size = site_size(SITE_BUBBLES,facing);
        Cell b = {a.x+size.w-1,a.y+size.h-1};
        Vector2 first = sand(home,a), last = sand(home,b);
        editor_action(&game,(Action){ACT_BUILD,0});
        editor_action(&game,(Action){ACT_PICK,SITE_BUBBLES});
        for (int i = 0; i < facing; ++i) editor_action(&game,(Action){ACT_FLIP,0});
        // The unshifted (10,10) would be legal, but is now in the gap.
        Vector2 gap = cell_screen(home,10,10);
        click(gap.x,gap.y,ACT_DEST_TILE,0);
        CHECK(!e->pinned && e->pin.x < 0 && strstr(game.message,"green sand"));
        editor_action(&game,(Action){ACT_CONFIRM,0});
        CHECK(!site_count(d,TICKI,SITE_BUBBLES));
        Cell edge = facing & 1 ? (Cell){5,13} : (Cell){13,5};
        Vector2 side = sand(home,edge);
        click(side.x,side.y,ACT_DEST_TILE,0);
        CHECK(!e->pinned && e->pin.x < 0);
        editor_action(&game,(Action){ACT_CONFIRM,0});
        CHECK(!site_count(d,TICKI,SITE_BUBBLES));
        Vector2 pin = {(first.x+last.x)/2,(first.y+last.y)/2};
        click(pin.x,pin.y,ACT_DEST_TILE,0);
        CHECK(e->pinned && e->pin.x == a.x && e->pin.y == a.y);
        editor_action(&game,(Action){ACT_CONFIRM,0});
        CHECK(site_flipped(d,TICKI,0) == facing);
        click(first.x,first.y,ACT_SITE_SELECT,0);
        editor_action(&game,(Action){ACT_CLOSE,0});
        click(last.x,last.y,ACT_SITE_SELECT,0);
        editor_action(&game,(Action){ACT_CLOSE,0});

        // The second cell of a legacy stand is occupied but not a remote click target.
        d->sites[TICKI][0].x = edge.x;
        d->sites[TICKI][0].y = edge.y;
        game.pointer = sand(home,(Cell){edge.x+size.w-1,edge.y+size.h-1});
        CHECK(menus(&game,&art,false).type != ACT_SITE_SELECT);
        click(side.x,side.y,ACT_SITE_SELECT,0);
        editor_action(&game,(Action){ACT_REMOVE,0});
        CHECK(!site_count(d,TICKI,SITE_BUBBLES));
    }
    d->kitchen.coins = coins;
}

int main(void)
{
    game_init(&game);
    game.mode = STORY;
    game.panel = NO_PANEL;
    FirstDay *d = &game.day;
    day_init(d);
    d->lots[PINEAPPLE_LOT] = (Cell){13,21};
    d->harvests = 3;
    d->lots[DAVE_LOT] = (Cell){20,21};
    d->wishes[DAVE].served = 1;
    d->lots[BAKERY_LOT] = (Cell){20,9};
    d->sectors |= 1 << 1;
    CHECK(day_clear(d,(Cell){10,2},0));
    d->lots[PATRICK_LOT] = (Cell){10,4};
    d->lots[SQUIDWARD_LOT] = (Cell){13,4};
    d->fishing_done = 1;
    d->lots[NET_LOT] = (Cell){10,9};
    d->lots[FIELDS_LOT] = (Cell){16,5};
    d->lots[TICKI_LOT] = (Cell){16,7};
    CHECK(day_town(d,&game.town));
    destination_open(&game,TICKI);
    island_editor();
    click(170,635,ACT_TIKI_PANEL,0);
    CHECK(game.tiki_guest == SPONGEBOB && !tiki_visit_blocker(&game));
    game.meals[SPONGEBOB].left = 10;
    blocked("meal");
    game.meals[SPONGEBOB].left = 0;
    CHECK(day_leash_start(d,LEASH_GARY));
    blocked("Gary");
    click(390,590,ACT_TIKI_CHOOSE,SQUIDWARD);
    CHECK(game.tiki_guest == SQUIDWARD && !tiki_visit_blocker(&game));
    game.clarinet_left = 5;
    blocked("clarinet");
    game.clarinet_left = 0;
    d->visits[SQUIDWARD] = -1;
    blocked("home");
    d->visits[SQUIDWARD] = 0;
    editor_action(&game,(Action){ACT_TIKI_CHOOSE,PATRICK});
    click(1000,580,ACT_TIKI_VISIT,0);
    CHECK(tiki_busy(d,SQUIDWARD) && !tiki_busy(d,SPONGEBOB) && d->leash.ticks);
    editor_action(&game,(Action){ACT_TIKI_MEET,3});
    CHECK(strstr(game.message,"Squidward"));
    click(90,55,ACT_DEST_RETURN,0);
    editor_action(&game,(Action){ACT_RESIDENT,SQUIDWARD});
    CHECK(game.find_index == day_lot_index(d,TICKI_LOT) && strstr(game.message,"Squidward"));
    CHECK(day_step(d,TIKI_TRAVEL));
    story_click(&game,game.find_index);
    editor_action(&game,(Action){ACT_TIKI_MEET,3});
    CHECK(d->tiki.met == (1<<3) && strstr(game.message,"canoe"));
    click(170,635,ACT_TIKI_PANEL,0);
    editor_action(&game,(Action){ACT_TIKI_CHOOSE,SPONGEBOB});
    CHECK(game.tiki_guest == SQUIDWARD && d->tiki.visitor == SQUIDWARD);
    click(1000,645,ACT_TIKI_RETURN,0);
    CHECK(day_step(d,TIKI_TRAVEL) && d->tiki.phase == TIKI_HOME);
    CHECK(work_step(d,LEASH_TICKS));
    click(170,635,ACT_TIKI_PANEL,0);
    click(170,590,ACT_TIKI_CHOOSE,SPONGEBOB);
    click(1000,580,ACT_TIKI_VISIT,0);
    CHECK(tiki_busy(d,SPONGEBOB) && d->tiki.met == (1<<3));
    CHECK(day_step(d,TIKI_TRAVEL));
    click(170,635,ACT_TIKI_PANEL,0);
    click(1000,580,ACT_TIKI_START,0);
    CHECK(d->tiki.phase == TIKI_SING);
    return 0;
}
