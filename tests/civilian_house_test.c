/* HEX-574: real front and rear masks, four orientations, Sandbox and BBC1. */
#include "core/city_route.h"
#include "editor.h"
#include "render/lighting.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void check_mask(Image image, bool rear)
{
    CHECK(IsImageValid(image));
    Image light = rear ? rear_light_mask(CIVILIAN_HOME,image) : light_mask(CIVILIAN_HOME,image);
    CHECK(IsImageValid(light));
    int glowing = 0;
    for (int y = 0; y < image.height; ++y)
        for (int x = 0; x < image.width; ++x) {
            if (GetImageColor(light,x,y).a < 64) continue;
            CHECK(GetImageColor(image,x,y).a >= 64);
            ++glowing;
        }
    CHECK(glowing > image.width*image.height/1000 && glowing < image.width*image.height/10);
    UnloadImage(light);
}

static void sandbox(void)
{
    game_init(&game);
    game.mode = SANDBOX;
    game.town = (Town){0};
    game.camera = (TownCamera){project(10.5f,10.5f),ZOOM_HOME};
    editor_action(&game,(Action){ACT_BUILD,0});
    game.pointer = (Vector2){1020,513};
    Action button = menus(&game,&art,false);
    CHECK(button.type == ACT_PICK && button.value == CIVILIAN_HOME);
    editor_action(&game,button);
    CHECK(game.tool == PLACE);
    editor_preview_at(&game,(Vector2){640,360});
    game.pinned = true;
    CHECK(preview_result(&game) == PLACE_OK);
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.selected == 0 && game.town.count == 1);
    Object o = game.town.objects[0];
    CHECK(o.kind == CIVILIAN_HOME && o.x == 10 && o.y == 10);
    CHECK(town_place_facing(&game.town,footprints,(Object){CIVILIAN_HOME,12,12},-1,2));
    CHECK(!town_place(&game.town,footprints,(Object){CIVILIAN_HOME,11,11},-1));
    CHECK(!town_path(&game.town,footprints,(Cell){11,11},true));
    for (int facing = 0; facing < 4; ++facing) {
        CHECK(game.town.flipped[0] == facing);
        Footprint size = town_footprint(&game.town,footprints,0);
        CHECK(size.w == 2 && size.h == 2);
        Rectangle box = object_box(&game,&art,o,facing);
        Vector2 roof = {box.x+box.width*.5f,box.y+box.height*.22f};
        CHECK(pick_object(&game,&art,roof) == 0);
        Vector2 door = building_door(o,facing);
        float u = (facing & 1 ? door.y : door.x) - 10.5f;
        float v = (facing & 1 ? door.x : door.y) - 10.5f;
        CHECK((facing & 2 ? -u : u) > .6f && fabsf(v) < .15f);
        game.sky_ticks = DAYLIGHT_TICKS+90*SIM_HZ;
        Vector2 foot;
        float range;
        CHECK(light_source(&game,&art,o,0,facing,&foot,&range) > 0 && range > 0);
        if (facing < 2) {
            Vector2 expected = cell_screen(game.camera,door.x,door.y);
            CHECK(hypotf(foot.x-expected.x,foot.y-expected.y) < 1);
        }
        editor_action(&game,(Action){ACT_FLIP,0});
        editor_action(&game,(Action){ACT_CONFIRM,0});
    }
    CHECK(game.town.flipped[0] == 0 && game.town.flipped[1] == 2);
    Town saved;
    const char *path = "civilian-house.sandbox";
    CHECK(town_save(&game.town,path) && town_load(&saved,footprints,path));
    CHECK(saved.count == 2 && saved.flipped[1] == 2 && saved.objects[1].kind == CIVILIAN_HOME);
    CHECK(!remove(path));
}

static void addresses(void)
{
    FirstDay d;
    day_init(&d);
    City *city = city_import(&d,42);
    CityQuote q;
    CHECK(city && city_quote(city,(Cell){0,1},&q) && city_purchase(city,q));
    CityRecord house = {.type=CITY_BUILDING,.building={.object={CIVILIAN_HOME,1,11},.placement=CITY_PLACED}};
    CityId a = city_add(city,house);
    house.building.object.x = 5;
    house.building.facing = 3;
    CityId b = city_add(city,house);
    CHECK(a && b && a != b);
    CityRecord neighbor = {.type=CITY_NEIGHBOR,.neighbor={a,BURGER,0,0}};
    CityId first = city_add(city,neighbor);
    CHECK(first && !city_add(city,neighbor));
    neighbor.neighbor.home = b;
    CityId second = city_add(city,neighbor);
    CHECK(second && second != first);
    CHECK(city_move(city,a,(Cell){1,14},2) && !city_remove(city,b));
    const char *path = "civilian-house.bbc1";
    CHECK(city_save(city,path) && city_load(&city,path,0));
    CHECK(city_get(city,first,&neighbor) && neighbor.neighbor.home == a);
    CHECK(city_get(city,second,&neighbor) && neighbor.neighbor.home == b);
    CHECK(city_at(city,(Cell){1,14}) == a && city_at(city,(Cell){5,11}) == b);
    CityRoute route = city_route(city,(Cell){3,13},a);
    CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count && route.hops[route.count-1].x == 0);
    city_route_free(&route);
    city_free(city);
    CHECK(!remove(path));
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    viewport_fit(VIEW_W,VIEW_H);
    const char *front = TextFormat("assets/moves-in/%s",catalog[CIVILIAN_HOME].path);
    Image image = LoadImage(front);
    CHECK(image.width == 245 && image.height == 401);
    Image rear = LoadImage("assets/desktop/civilian-house-rear.png");
    check_mask(image,false);
    check_mask(rear,true);
    art.masks[CIVILIAN_HOME] = image;
    art.rear_masks[CIVILIAN_HOME] = rear;
    art.objects[CIVILIAN_HOME] = (Texture2D){.id=1,.width=image.width,.height=image.height};
    art.rear[CIVILIAN_HOME] = (Texture2D){.id=2,.width=rear.width,.height=rear.height};
    sandbox();
    addresses();
    UnloadImage(image);
    UnloadImage(rear);
    return 0;
}
