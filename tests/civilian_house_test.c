/* HEX-574: real front and rear masks, four orientations, Sandbox and BBC1. */
#include "core/city_route.h"
#include "editor.h"
#include "render/lighting.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void check_mask(int kind, Image image, bool rear)
{
    CHECK(IsImageValid(image));
    Image light = rear ? rear_light_mask(kind,image) : light_mask(kind,image);
    CHECK(IsImageValid(light) && light.width == image.width && light.height == image.height);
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

static void rotate_house(int index)
{
    Object o = game.town.objects[index];
    Vector2 center = {o.x+.5f,o.y+.5f}, front = building_door(o,0);
    float u = front.x-center.x, v = front.y-center.y;
    CHECK(u+v > 0); // Some sills are close to the middle of the front wall.
    if (o.kind == CIVILIAN_HOME) CHECK(u > .6f && fabsf(v) < .15f);
    for (int facing = 0; facing < 4; ++facing) {
        CHECK(game.selected == index && game.town.flipped[index] == facing);
        Footprint size = town_footprint(&game.town,footprints,index);
        CHECK(size.w == 2 && size.h == 2);
        Rectangle box = object_box(&game,&art,o,facing);
        Image mask = facing < 2 ? art.masks[o.kind] : art.rear_masks[o.kind];
        int x = mask.width/2, y = 0;
        while (y < mask.height && GetImageColor(mask,x,y).a < 128) ++y;
        CHECK(y < mask.height);
        if (facing & 1) x = mask.width-1-x;
        Vector2 roof = {box.x+box.width*(x+.5f)/mask.width,box.y+box.height*(y+.5f)/mask.height};
        CHECK(pick_object(&game,&art,roof) == index);

        Vector2 door = building_door(o,facing);
        int sign = facing < 2 ? 1 : -1;
        CHECK(fabsf(door.x-center.x-sign*(facing & 1 ? v : u)) < .001f);
        CHECK(fabsf(door.y-center.y-sign*(facing & 1 ? u : v)) < .001f);
        Vector2 foot;
        float range;
        CHECK(light_source(&game,&art,o,index,facing,&foot,&range) > 0 && range > 0);
        if (facing < 2) {
            Vector2 expected = cell_screen(game.camera,door.x,door.y);
            CHECK(CheckCollisionPointRec(expected,box));
            CHECK(hypotf(foot.x-expected.x,foot.y-expected.y) < 1);
        }
        editor_action(&game,(Action){ACT_FLIP,0});
        editor_action(&game,(Action){ACT_CONFIRM,0});
    }
    CHECK(game.town.flipped[index] == 0);
}

static void sandbox(void)
{
    game_init(&game);
    game.mode = SANDBOX;
    game.sky_ticks = DAYLIGHT_TICKS+90*SIM_HZ;
    // Only civilian houses should advance the Homes card.
    game.town = (Town){.count=1,.objects={{BENCH,1,30}}};
    for (int i = 0; i < 2*CIVILIAN_STYLES; ++i) {
        int style = i%CIVILIAN_STYLES, kind = CIVILIAN_HOME+style;
        int x = 10+5*style, y = i < CIVILIAN_STYLES ? 10 : 20;
        game.camera = (TownCamera){project(x+.5f,y+.5f),ZOOM_HOME};
        editor_action(&game,(Action){ACT_BUILD,0});
        game.pointer = (Vector2){1020,513};
        Action button = menus(&game,&art,false);
        CHECK(button.type == ACT_PICK && button.value == kind);
        editor_action(&game,button);
        CHECK(game.tool == PLACE && game.preview.kind == kind);
        editor_preview_at(&game,(Vector2){640,360});
        game.pinned = true;
        if (i >= CIVILIAN_STYLES) {
            editor_action(&game,(Action){ACT_TURN_BACK,0});
            if (!(style & 1)) editor_action(&game,(Action){ACT_TURN_BACK,0});
        }
        CHECK(preview_result(&game) == PLACE_OK);
        editor_action(&game,(Action){ACT_CONFIRM,0});
        int index = i+1;
        CHECK(game.selected == index && game.town.count == index+1);
        Object o = game.town.objects[index];
        CHECK(o.kind == kind && o.x == x && o.y == y);
        CHECK(!town_place(&game.town,footprints,(Object){kind,x+1,y+1},-1));
        CHECK(!town_path(&game.town,footprints,(Cell){x+1,y+1},true));
        if (i < CIVILIAN_STYLES) rotate_house(index);
        else {
            CHECK(game.town.flipped[index] == 2+(style & 1));
            editor_action(&game,(Action){ACT_REMOVE,0});
            CHECK(game.town.count == index && sandbox_house_kind(&game.town) == kind);
            editor_action(&game,(Action){ACT_UNDO,0});
            CHECK(game.town.count == index+1 && game.town.objects[index].kind == kind);
        }
    }
    Town saved;
    const char *path = "civilian-house.sandbox";
    CHECK(town_save(&game.town,path) && town_load(&saved,footprints,path));
    CHECK(saved.count == 1+2*CIVILIAN_STYLES && sandbox_house_kind(&saved) == CIVILIAN_HOME);
    for (int i = 1; i < saved.count; ++i) {
        int style = (i-1)%CIVILIAN_STYLES;
        CHECK(saved.objects[i].kind == CIVILIAN_HOME+style && saved.objects[i].x == 10+5*style);
        CHECK(saved.objects[i].y == (i <= CIVILIAN_STYLES ? 10 : 20));
        CHECK(saved.flipped[i] == (i <= CIVILIAN_STYLES ? 0 : 2+(style & 1)));
    }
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
    static const char *const styles[] = {"house","tower","bend","terrace","pier"};
    CHECK(CIVILIAN_STYLES <= sizeof styles/sizeof styles[0]);
    for (int k = CIVILIAN_HOME; k <= CIVILIAN_LAST; ++k) {
        const char *path = catalog[k].path;
        CHECK(path && *path);
        for (int j = CIVILIAN_HOME; j < k; ++j) CHECK(strcmp(path,catalog[j].path));
        const char *root = strncmp(path,"desktop/",8) ? "assets/moves-in" : "assets";
        Image front = LoadImage(TextFormat("%s/%s",root,path));
        Image rear = LoadImage(TextFormat("assets/desktop/civilian-%s-rear.png",styles[k-CIVILIAN_HOME]));
        if (k == CIVILIAN_HOME) CHECK(front.width == 245 && front.height == 401);
        check_mask(k,front,false);
        check_mask(k,rear,true);
        art.masks[k] = front;
        art.rear_masks[k] = rear;
        art.objects[k] = (Texture2D){.id=1,.width=front.width,.height=front.height};
        art.rear[k] = (Texture2D){.id=2,.width=rear.width,.height=rear.height};
    }
    sandbox();
    addresses();
    for (int k = CIVILIAN_HOME; k <= CIVILIAN_LAST; ++k) {
        UnloadImage(art.masks[k]);
        UnloadImage(art.rear_masks[k]);
    }
    return 0;
}
