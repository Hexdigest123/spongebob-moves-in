/* Exercise the Story land controls and the real release action without a display. */
#include "editor.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static Action hit(float x, float y)
{
    game.pointer = (Vector2){x,y};
    Action a = menus(&game,&art,false);
    CHECK(a.value == 0);
    return a;
}

static void pick(int x, int y)
{
    Vector2 center = cell_screen(game.camera,x*DAY_EDGE+4,y*DAY_EDGE+4);
    CHECK(in_view(center));
    Action a = hit(center.x,center.y);
    CHECK(a.type == ACT_CITY_PICK);
    editor_action(&game,a);
    CHECK(game.land_selected && game.land_plot.x == x && game.land_plot.y == y);
    CHECK(hit(center.x,center.y).type == ACT_CITY_PICK);
}

static void controls(int width, int height)
{
    viewport_fit(width,height);
    Rectangle v = view_bounds();
    float right = v.x+v.width, bottom = v.y+v.height;
    editor_action(&game,(Action){ACT_LAND,0});
    CHECK(game.panel == LAND_PANEL && !game.land_selected);
    CHECK(hit(v.x+80,v.y+60).type == ACT_BLOCK);
    CHECK(hit(640,v.y+60).type == ACT_BLOCK);
    CHECK(hit(640,bottom-45).type == ACT_BLOCK);
    CHECK(hit(v.x+12,360).type == ACT_CITY_PICK);
    CHECK(hit(right-12,360).type == ACT_CITY_PICK);
    CHECK(hit(right-142,v.y+60).type == ACT_HOME);
    CHECK(hit(right-55,v.y+60).type == ACT_CLOSE);

    // Both sides of the map stay accessible with a confirmation open.
    pick(0,1);
    CHECK(game.land_quote.first_bonus && game.land_quote.balance == game.day.kitchen.coins);
    CHECK(hit(right-190,bottom-55).type == ACT_EXPAND);
    CHECK(hit(right-190,bottom-120).type == ACT_BLOCK);
    pick(1,0);
    CHECK(hit(v.x+190,bottom-55).type == ACT_EXPAND);
    CHECK(hit(right-190,bottom-55).type == ACT_CITY_PICK);
    pick(1,2);
    CHECK(hit(right-190,bottom-55).type == ACT_VISIT);
    pick(0,0); // Diagonal only.
    CHECK(!game.land_quote.cost && hit(right-190,bottom-55).type == ACT_BLOCK);
    editor_action(&game,hit(right-142,v.y+60));
    CHECK(!game.land_selected && game.panel == LAND_PANEL);
    editor_action(&game,hit(right-55,v.y+60));
    CHECK(game.panel == NO_PANEL && !city_purchases(game.city));
}

static void buy(Cell plot)
{
    CityQuote q;
    CHECK(city_quote(game.city,plot,&q) && city_purchase(game.city,q));
}

int main(void)
{
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    CHECK(day_town(&game.day,&game.town));
    game.city = city_import(&game.day,123);
    CHECK(game.city && city_attach(game.city,&game.day));
    story_camera(&game.camera);
    controls(1024,768);
    controls(5120,1440);
    controls(1280,720);

    editor_action(&game,(Action){ACT_LAND,0});
    game.day.kitchen.coins = 9;
    pick(0,1);
    CHECK(game.land_quote.balance == -1 && hit(1090,665).type == ACT_BLOCK);
    game.day.kitchen.coins = 10;
    pick(0,1);
    Action a = hit(1090,665);
    CHECK(a.type == ACT_EXPAND);
    editor_action(&game,a);
    CHECK(city_purchases(game.city) == 1 && game.day.kitchen.coins == 10);
    CHECK(game.day.kitchen.xp == 25 && game.panel == NO_PANEL);

    // Reach sixteen owned parcels, leaving (-1,-1) available across the edge.
    game.day.kitchen.coins = 100000;
    for (int x = -1; x >= -10; --x) buy((Cell){x,1});
    buy((Cell){-1,0});
    CHECK(city_purchases(game.city) == 12);
    editor_action(&game,(Action){ACT_LAND,0});
    game.camera.center = project(-4.75f,-5.125f);
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        game.camera.zoom = z;
        pick(-1,-1);
        CHECK(game.land_quote.cost == 7200 && !game.land_quote.first_bonus);
        CHECK(hit(1090,665).type == ACT_EXPAND);
    }
    editor_action(&game,hit(1090,665));
    CHECK(city_owned(game.city,(Cell){-1,-1}));
    editor_action(&game,(Action){ACT_LAND,0});
    pick(-1,-1);
    CHECK(hit(1090,665).type == ACT_VISIT);
    editor_action(&game,hit(1090,665));
    CHECK(game.panel == NO_PANEL && city_purchases(game.city) == 13);
    CHECK(day_build(&game.day,&game.town,(Object){PINEAPPLE,11,22}));
    CHECK(day_clear(&game.day,(Cell){4,13},0));
    editor_action(&game,(Action){ACT_LAND,0});
    CHECK(hit(342,59).type == ACT_ROADS);
    CHECK(hit(484,59).type == ACT_BRUSH);
    city_free(game.city);
    return 0;
}
