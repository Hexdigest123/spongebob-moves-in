/* Headless street checks. Opposite half-masks distinguish all four turns
 * without opening a window, loading any textures or touching a save. */
#include "core/city_internal.h"
#include "render/homes.h"
#include "render/lighting.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static CityBranch shop = {.id=UINT64_C(0x100000008),.station=GRILL,.number=2,.at={-7,4},.slots=2};

static CityId pick(Vector2 point)
{
    bool fish = true;
    CityId id = pick_house(&game,&art,point,&fish);
    CHECK(!fish);
    return id;
}

static void turns(Station station)
{
    shop.station = station;
    int kind = chain_kind(station);
    Color front[] = {WHITE,BLANK}, rear[] = {BLANK,WHITE};
    art.masks[kind] = (Image){front,2,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    art.rear_masks[kind] = (Image){rear,2,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    for (int facing = 0; facing < 4; ++facing) {
        shop.facing = facing;
        Footprint fp = oriented(footprints[kind],facing);
        float x = shop.at.x+(fp.w-1)*.5f, y = shop.at.y+(fp.h-1)*.5f;
        game.camera.center = project(x,y);
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
            game.camera.zoom = zoom;
            HomeView view = scene_homes(&game,&art);
            CHECK(view.count == 1 && !game.town.count);
            HomeSprite s = view.items[0];
            CHECK(s.branch == &shop && !s.home && !s.fish && !s.foreground);
            CHECK(s.depth == 2*(x+y) && home_sprite_timer(s) == &shop.construction);
            Rectangle box = s.box;
            CHECK(fabsf(box.x+box.width*.5f-VIEW_W*.5f) < .001f);
            CHECK(fabsf(box.y+box.height*catalog[kind].anchor-VIEW_H*.5f) < .001f);
            Vector2 left = {box.x+box.width*.2f,box.y+box.height*.1f};
            Vector2 right = {box.x+box.width*.8f,left.y};
            bool solid_left = facing == 0 || facing == 3;
            CHECK(pick(left) == (solid_left ? shop.id : 0));
            CHECK(pick(right) == (solid_left ? 0 : shop.id));
            CHECK(!civilian_hit(&game,&art,s,left));
            CHECK(!rent_hit(&game,view,s,(Vector2){VIEW_W/2,box.y-32}));
            free_home_view(view);
        }
        Shadows field;
        plan_shadows(&field,&game,&art);
        CHECK(field.count == 1 && field.casts[0].kind == kind && field.casts[0].facing == facing);
    }
    art.masks[kind] = art.rear_masks[kind] = (Image){0};
}

static void overlays(void)
{
    Color clear = BLANK;
    art.masks[KRUSTY_KRAB] = (Image){&clear,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    shop.facing = 0;
    game.camera = (TownCamera){project(-6,6),ZOOM_HOME};
    Vector2 barricade = {VIEW_W/2,VIEW_H/2+15};
    CHECK(!pick(barricade));
    shop.construction = SECOND_GRILL_BUILD/2;
    CHECK(pick(barricade) == shop.id);
    Shadows field;
    plan_shadows(&field,&game,&art);
    CHECK(!field.count);

    game.tool = PLACE;
    game.branch_moving = shop.id;
    game.preview = (Object){KRUSTY_KRAB,10,10};
    CHECK(!pick(barricade));
    game.sky_ticks = 750*SIM_HZ;
    Vector2 foot;
    float range;
    CHECK(!light_source(&game,&art,game.preview,-1,0,&foot,&range));
    shop.construction = 0;
    CHECK(light_source(&game,&art,game.preview,-1,0,&foot,&range) > 0 && range > 0);
    game.branch_moving = 0;
    game.tool = BROWSE;
    Vector2 band = {VIEW_W/2+34,VIEW_H/2-67};
    CHECK(!pick(band));
    shop.opening = true;
    Color overlay[] = {BLANK,BLANK,WHITE,WHITE};
    art.marquee_mask = (Image){overlay,2,2,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    CHECK(pick(band) == shop.id);
    shop.opening = false;
    CHECK(!pick(band));
    overlay[0] = WHITE;
    CHECK(pick(band) == shop.id);
    art.marquee_mask = (Image){0};
    art.masks[KRUSTY_KRAB] = (Image){0};
}

static void overlap(void)
{
    // Same template in a closer Town slot. Find lifts the branch in front.
    game.town = (Town){.count=1,.objects={{KRUSTY_KRAB,-4,7}}};
    Vector2 p = {VIEW_W/2,VIEW_H/2-20};
    CHECK(!pick(p) && pick_object(&game,&art,p) == 0);
    game.house_selected = shop.id;
    game.house_highlight = 2;
    CHECK(pick(p) == shop.id && pick_object(&game,&art,p) == -1);
    game.house_highlight = 0;
    game.town.count = 0;

    // Equal depth, with the household purchased later. Exercise both ID orders.
    CityHome h = {.id=shop.id+1,.phase=HOUSE_INSIDE,.at={-6,5},.rent=HOUSE_RENT};
    game.city->homes = &h;
    game.city->home_count = 1;
    CHECK(pick(p) == h.id);
    h.id = shop.id-2;
    CHECK(pick(p) == shop.id);
    game.city->home_count = 0;
    game.city->homes = NULL;
}

int main(void)
{
    viewport_fit(VIEW_W,VIEW_H);
    day_init(&game.day);
    City city = {.story=&game.day,.branches=&shop,.branch_count=1,.branch_capacity=1};
    game.city = &city;
    game.mode = STORY;
    game.sky_ticks = 300*SIM_HZ;
    game.moving = game.drag_food = -1;
    game.walkers[KRABS].position = (Vector2){100,100};
    art.objects[KRUSTY_KRAB] = (Texture2D){.id=1,.width=682,.height=546};
    art.objects[KELPSHAKE] = (Texture2D){.id=2,.width=600,.height=800};
    turns(SHAKE_BAR);
    turns(GRILL);
    overlays();
    overlap();
    return 0;
}
