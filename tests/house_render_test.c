/* HEX-582: CPU picking, depth and lighting with the actual house silhouettes.
 * Stage addresses directly so even a very large neighborhood needs no save. */
#include "core/city_internal.h"
#include "render/homes.h"
#include "render/lighting.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
enum { ADDRESSES = MAX_OBJECTS+23 };

static CityHome address(size_t i, int x, int y)
{
    CityId id = UINT64_C(0x100000000)+2*i;
    return (CityHome){.id=id,.fish=id+1,.at={x,y},.phase=HOUSE_INSIDE,.rent=HOUSE_RENT,
                      .appearance=39,.cell={x,y},.next={x,y}};
}

// A large starting ID can fall in the middle of a group of house styles.
static CityHome sample(int kind, size_t start, int x, int y)
{
    for (size_t i = start; i < start+2*CIVILIAN_STYLES; ++i) {
        CityHome h = address(i,x,y);
        if (city_house_kind(h.id) == kind) return h;
    }
    fprintf(stderr,"No sample address for house kind %d\n",kind);
    exit(EXIT_FAILURE);
}

#define check_pick(...) expect_pick(__LINE__,__VA_ARGS__)
static void expect_pick(int line, Vector2 point, CityId id, bool person)
{
    bool fish = !person;
    CityId actual = pick_house(&game,&art,point,&fish);
    if (actual == id && fish == person) return;
    const CityHome *h = city_home(game.city,0);
    fprintf(stderr,"%s:%d: pick at (%g,%g), zoom %d, kind %d, facing %d: "
                   "expected %" PRIu64 " fish=%d, got %" PRIu64 " fish=%d\n",
            __FILE__,line,point.x,point.y,game.camera.zoom,city_house_kind(h->id),h->facing,
            id,person,actual,fish);
    exit(EXIT_FAILURE);
}

static Rectangle box(const CityHome *h)
{
    return object_box(&game,&art,home_object(h),h->facing);
}

static void silhouettes(CityHome *h, int kind)
{
    *h = sample(kind,0,-6,4);
    Object o = home_object(h);
    CHECK(o.kind == kind && o.x == -6 && o.y == 4);
    CHECK(footprints[kind].w == 2 && footprints[kind].h == 2);
    game.camera.center = project(-5.5f,4.5f);
    for (int facing = 0; facing < 4; ++facing) {
        h->facing = facing;
        Vector2 door = building_door(o,facing), inside = civilian_position(h);
        CHECK(door.x == inside.x && door.y == inside.y);
        Image mask = facing < 2 ? art.masks[kind] : art.rear_masks[kind];
        for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
            game.camera.zoom = z;
            Rectangle b = box(h);
            Rectangle roof = roof_rent_box(&game,h);
            float r = fminf(28,27*zoom_scale(z));
            CHECK(fabsf(roof.x+roof.width/2-(b.x+b.width/2)) < .001f);
            CHECK(fabsf(roof.y+roof.height/2-(b.y-r-8)) < .001f);
            CHECK(roof.width == 2*(r+6) && roof.height == roof.width);
            CHECK(fabsf(b.width-catalog[kind].width*zoom_scale(z)) < .001f);
            CHECK(fabsf(b.x+b.width*.5f-VIEW_W*.5f) < .001f);
            CHECK(fabsf(b.y+b.height*catalog[kind].anchor-VIEW_H*.5f) < .001f);
            int hit = 0, miss = 0;
            for (int y = 8; y < mask.height; y += 37) {
                for (int x = 4; x < mask.width; x += 23) {
                    Vector2 p = {b.x+b.width*(x+.5f)/mask.width,b.y+b.height*(y+.5f)/mask.height};
                    bool solid = GetImageColor(mask,facing & 1 ? mask.width-1-x : x,y).a >= 48;
                    check_pick(p,solid ? h->id : 0,false);
                    if (solid) ++hit;
                    else ++miss;
                }
            }
            CHECK(hit && miss);
        }
    }

    check_pick((Vector2){-1,-1},0,false);
    check_pick((Vector2){NAN,0},0,false);
    game.camera.zoom = ZOOM_MIN;
    Vector2 center = cell_screen(game.camera,-5.5,4.5);
    Vector2 sign = {center.x+47,center.y-11};
    check_pick(sign,0,false); // Beyond the right wall, inside the sawhorse.
    h->construction = HOUSE_BUILD/2;
    h->phase = HOUSE_SITE;
    check_pick(sign,h->id,false);
    HomeView view = scene_homes(&game,&art);
    CHECK(view.count == 1 && !view.items[0].fish);
    free_home_view(view);
    game.house_moving = h->id;
    game.tool = PLACE;
    check_pick(sign,0,false);
    check_pick(center,0,false);
    game.tool = BROWSE;
    check_pick(sign,h->id,false);
    game.house_moving = 0;
}

static void door_motion(CityHome *h, int kind)
{
    *h = sample(kind,0,-4,-4);
    game.camera = (TownCamera){project(-3.5f,-3.5f),ZOOM_HOME};
    for (int facing = 0; facing < 4; ++facing) {
        h->facing = facing;
        Vector2 door = building_door(home_object(h),facing);
        int side = facing < 2 ? 2 : -1;
        h->cell = (Cell){h->at.x+(facing & 1 ? 0 : side),h->at.y+(facing & 1 ? side : 0)};
        h->phase = HOUSE_ENTER;
        h->elapsed = HOUSE_DOOR/3;
        Vector2 p = civilian_position(h);
        CHECK(fabsf(p.x-(2*h->cell.x+door.x)/3) < .001f);
        CHECK(fabsf(p.y-(2*h->cell.y+door.y)/3) < .001f);
        h->phase = HOUSE_EXIT;
        h->elapsed = HOUSE_DOOR-HOUSE_DOOR/3;
        Vector2 q = civilian_position(h);
        CHECK(hypotf(q.x-p.x,q.y-p.y) < .001f);
        h->elapsed = 0;
        HomeView view = scene_homes(&game,&art);
        CHECK(view.count == 1 && !view.items[0].fish); // Fully faded at the sill.
        free_home_view(view);
    }
}

static void motion(CityHome *h)
{
    *h = sample(CIVILIAN_HOME,0,-4,-4);
    game.camera = (TownCamera){project(-3.5f,-3.5f),ZOOM_HOME};
    h->cell = (Cell){-2,-3};
    h->next = (Cell){-1,-3};
    h->elapsed = HOUSE_STEP/2;
    for (int phase = HOUSE_STROLL; phase <= HOUSE_RETURN; ++phase) {
        h->phase = (HousePhase)phase;
        Vector2 pos = civilian_position(h);
        CHECK(pos.x == -1.5f && pos.y == -3);
        Vector2 feet = cell_screen(game.camera,pos.x,pos.y);
        check_pick((Vector2){feet.x,feet.y-39},h->id,true);
        check_pick((Vector2){feet.x+25,feet.y-77},0,false);
    }
    h->phase = HOUSE_INSIDE;
    HomeView inside = scene_homes(&game,&art);
    CHECK(inside.count == 1 && !inside.items[0].fish);
    free_home_view(inside);
    h->phase = HOUSE_STROLL;
    h->cell = h->next = (Cell){-5,-5};
    Vector2 p = cell_screen(game.camera,-5,-5);
    p.y -= 39;
    check_pick(p,h->id,false); // The opaque house covers the person.
    game.house_follow = h->id;
    check_pick(p,h->id,true);
    h->phase = HOUSE_INSIDE;
    check_pick(p,h->id,false);
    game.house_follow = 0;
    h->phase = HOUSE_STROLL;
    h->cell = h->next = (Cell){-2,-3};
    p = cell_screen(game.camera,-2,-3);
    p.y -= 39;
    check_pick(p,h->id,true);
    game.walkers[KRABS].position = (Vector2){-1.5f,-2.5f};
    check_pick(p,0,false);
    game.walkers[KRABS].position = (Vector2){-6,-7};
    check_pick(p,h->id,true);
    game.walkers[KRABS].position = (Vector2){100,100};
}

static void occlusion(CityHome *h)
{
    *h = sample(CIVILIAN_HOME,0,-4,-4);
    game.camera = (TownCamera){project(-3.5f,-3.5f),ZOOM_HOME};
    game.town = (Town){.count=1,.objects={{PINEAPPLE,-2,-2}}};
    art.objects[PINEAPPLE] = (Texture2D){.id=2,.width=100,.height=260};
    Color pixel = WHITE;
    art.masks[PINEAPPLE] = (Image){&pixel,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    Vector2 p = {VIEW_W/2,VIEW_H/2-50};
    check_pick(p,0,false);
    CHECK(pick_object(&game,&art,p) == 0);
    game.house_selected = h->id;
    game.house_highlight = 4;
    check_pick(p,h->id,false);
    CHECK(pick_object(&game,&art,p) < 0);
    game.house_highlight = 0;
    check_pick(p,0,false);
    h->phase = HOUSE_STROLL;
    h->cell = h->next = (Cell){-5,-5};
    p = cell_screen(game.camera,-5,-5);
    p.y -= 37;
    check_pick(p,0,false);
    game.house_follow = h->id;
    check_pick(p,h->id,true);
    CHECK(pick_object(&game,&art,p) < 0);
    h->phase = HOUSE_INSIDE;
    check_pick(p,0,false);
    game.house_follow = game.house_selected = 0;
    p = (Vector2){VIEW_W/2,VIEW_H/2-50};
    pixel = BLANK;
    check_pick(p,h->id,false);
    CHECK(pick_object(&game,&art,p) < 0);
    pixel = WHITE;
    game.town.objects[0] = (Object){PINEAPPLE,-6,-6};
    check_pick(p,h->id,false);
    CHECK(pick_object(&game,&art,p) < 0);

    game.town.count = 0;
    game.city->home_count = 2;
    h[1] = sample(CIVILIAN_HOME,2*CIVILIAN_STYLES,-6,-6);
    p.y -= 28;
    check_pick(p,h->id,false); // Later ID, farther from camera.
    Vector2 coin = {VIEW_W/2,box(h).y-35};
    check_pick(coin,h[1].id,false);
    h->rent = 0;
    check_pick(coin,h->id,false);
    game.city->home_count = 1;
    game.mode = SANDBOX;
    check_pick(coin,0,false);
    check_pick(p,0,false);
    game.mode = STORY;
    art.masks[PINEAPPLE] = (Image){0};
}

// Red Pier in front of Bakery 4 in the five-location town. Repeat with
// the original in that spot and the extra address outside the view.
static void rent_and_number(CityHome *h)
{
    CityBranch bakery = {.id=CITY_DYNAMIC+100,.station=OVEN,.number=4,.at={18,32},.facing=1};
    game.city->branches = &bakery;
    game.city->branch_count = 1;
    Image img = LoadImage(TextFormat("assets/moves-in/%s",catalog[BAKERY].path));
    CHECK(IsImageValid(img));
    art.objects[BAKERY] = (Texture2D){.id=1,.width=img.width,.height=img.height};
    UnloadImage(img);
    Object shop = branch_object(&bakery);
    for (int original = 0; original <= 1; ++original) {
        *h = original ? sample(CIVILIAN_BEND,0,21,36) : sample(CIVILIAN_PIER,0,22,36);
        h->rent = 0;
        h->facing = 1;
        if (original) {
            game.town = (Town){.count=1,.objects={shop},.flipped={1}};
            bakery.at = (Cell){-60,80};
        }
        for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
            game.camera = (TownCamera){project(19,33),z};
            ShopBadge b = shop_badge(&game,BAKERY,object_box(&game,&art,shop,1),1,original ? NULL : &bakery,false);
            CHECK(b.number == (original ? 1 : 4));
            Rectangle plate = {b.center.x-27*b.scale,b.center.y-17*b.scale,54*b.scale,34*b.scale};
            HomeView v = scene_homes(&game,&art);
            CHECK(v.count == (original ? 1u : 2u));
            HomeSprite s = v.items[v.count-1];
            CHECK(s.home == h && !s.fish);
            float r = fminf(28,27*zoom_scale(z));
            Vector2 p = {s.box.x+s.box.width*.5f,s.box.y-r-8};
            CHECK(CheckCollisionCircleRec(p,r+2,plate));
            p.x += s.rent_offset.x;
            p.y += s.rent_offset.y;
            CHECK(!CheckCollisionCircleRec(p,r+6,plate));
            CHECK(!rent_hit(&game,v,s,b.center) && rent_hit(&game,v,s,p));
            check_pick(p,h->id,false);
            check_pick((Vector2){p.x,p.y-r-2},h->id,false);
            check_pick(b.center,original ? 0 : bakery.id,false);
            if (original) CHECK(pick_object(&game,&art,b.center) == 0);
            free_home_view(v);
        }
    }
    game.town.count = 0;
    game.city->branch_count = 0;
    game.city->branches = NULL;
}

static void lights(CityHome *h, int kind)
{
    *h = sample(kind,0,10,10);
    city_house_occupy(game.city,h->at,h->id);
    game.camera = (TownCamera){project(10.5f,10.5f),ZOOM_HOME};
    Shadows field;
    Vector2 foot;
    float range;
    game.sky_ticks = 750*SIM_HZ;
    h->construction = 1;
    CHECK(!light_source(&game,&art,home_object(h),-1,0,&foot,&range));
    game.tool = PLACE;
    game.house_moving = h->id;
    game.preview = (Object){kind,10,20};
    CHECK(!city_at(game.city,(Cell){game.preview.x,game.preview.y}));
    CHECK(!light_source(&game,&art,game.preview,-1,0,&foot,&range));
    h->construction = 0;
    game.sky_ticks = DAYLIGHT_TICKS;
    float power = light_source(&game,&art,home_object(h),-1,0,&foot,&range);
    CHECK(power > 0 && light_source(&game,&art,game.preview,-1,0,&foot,&range) == power);
    game.tool = BROWSE;
    game.house_moving = 0;
    game.sky_ticks = 750*SIM_HZ;
    game.town = (Town){.count=1,.objects={{TWIN_LIGHT,9,12}}};
    Vector2 ground = cell_screen(game.camera,h->at.x+.5,h->at.y+.5);
    float rear_x = 0;
    for (int i = 0; i < 4; ++i) {
        h->facing = i;
        CHECK(light_source(&game,&art,home_object(h),-1,i,&foot,&range) > 0 && range > 0);
        if (i < 2) {
            Vector2 door = civilian_position(h);
            Vector2 sill = cell_screen(game.camera,door.x,door.y);
            CHECK(hypotf(foot.x-sill.x,foot.y-sill.y) < 1);
        } else {
            // The rear windows light the ground under them, mirrored on the last turn.
            CHECK(fabsf(foot.y-ground.y) < .001f);
            if (i == 2) rear_x = foot.x;
            else CHECK(fabsf(foot.x+rear_x-2*ground.x) < .001f);
        }
        plan_shadows(&field,&game,&art);
        CHECK(field.count == 1 && field.casts[0].kind == kind && field.casts[0].facing == i);
    }
    game.town.objects[0] = (Object){ROCK_HOME,12,10};
    plan_shadows(&field,&game,&art);
    CHECK(field.count == 1 && field.casts[0].kind == ROCK_HOME);
    game.town.count = 0;
    game.sky_ticks = 300*SIM_HZ;
    plan_shadows(&field,&game,&art);
    CHECK(field.count == 1 && field.casts[0].kind == kind);
    city_house_occupy(game.city,h->at,0);
}

static void culling(CityHome *h)
{
    game.camera = (TownCamera){project(10.5f,10.5f),ZOOM_HOME};
    game.city->home_count = ADDRESSES;
    for (int i = 0; i < ADDRESSES; ++i) h[i] = address(i,3000+3*i,3000);
    h[0].phase = HOUSE_STROLL;
    h[0].cell = h[0].next = (Cell){10,10};
    CityHome *last = h+ADDRESSES-1;
    *last = sample(CIVILIAN_HOME,ADDRESSES-1,10,10);
    HomeView view = scene_homes(&game,&art);
    CHECK(view.count == 2 && view.items[0].fish && view.items[0].home == h);
    CHECK(!view.items[1].fish && view.items[1].home == last);
    free_home_view(view);
    check_pick((Vector2){640,299},last->id,false);
    view = visible_homes(&game,&art,(Rectangle){-1e6f,-1e6f,2e6f,2e6f});
    CHECK(view.count == ADDRESSES+1 && !game.town.count);
    for (size_t i = 1; i < view.count; ++i) CHECK(view.items[i-1].depth <= view.items[i].depth);
    free_home_view(view);
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    viewport_fit(VIEW_W,VIEW_H);
    day_init(&game.day);
    game.mode = STORY;
    game.drag_food = game.moving = -1;
    game.walkers[KRABS].position = (Vector2){100,100};
    game.city = city_import(&game.day,13);
    CHECK(game.city);
    game.city->homes = calloc(ADDRESSES,sizeof(CityHome));
    CHECK(game.city->homes);
    game.city->home_count = 1;
    game.city->home_capacity = ADDRESSES;
    static const char *const styles[] = {"house","tower","bend","terrace","pier"};
    CHECK(CIVILIAN_STYLES <= sizeof styles/sizeof styles[0]);
    for (int k = CIVILIAN_HOME; k <= CIVILIAN_LAST; ++k) {
        const char *path = catalog[k].path;
        CHECK(path && *path);
        const char *root = strncmp(path,"desktop/",8) ? "assets/moves-in" : "assets";
        Image front = LoadImage(TextFormat("%s/%s",root,path));
        Image rear = LoadImage(TextFormat("assets/desktop/civilian-%s-rear.png",styles[k-CIVILIAN_HOME]));
        CHECK(IsImageValid(front) && IsImageValid(rear));
        art.masks[k] = front;
        art.rear_masks[k] = rear;
        art.objects[k] = (Texture2D){.id=1,.width=front.width,.height=front.height};
        art.rear[k] = (Texture2D){.id=2,.width=rear.width,.height=rear.height};
    }
    for (int k = CIVILIAN_HOME; k <= CIVILIAN_LAST; ++k) {
        silhouettes(game.city->homes,k);
        door_motion(game.city->homes,k);
        lights(game.city->homes,k);
    }
    motion(game.city->homes);
    occlusion(game.city->homes);
    rent_and_number(game.city->homes);
    culling(game.city->homes);
    city_free(game.city);
    for (int k = CIVILIAN_HOME; k <= CIVILIAN_LAST; ++k) {
        UnloadImage(art.masks[k]);
        UnloadImage(art.rear_masks[k]);
    }
    return 0;
}
