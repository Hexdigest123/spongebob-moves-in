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
    // A solid marquee must never expand another shop's hit area.
    Color ink = WHITE;
    if (station != GRILL) art.marquee_mask = (Image){&ink,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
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
    art.marquee_mask = (Image){0};
}

static void overlays(Station station)
{
    shop.station = station;
    int kind = chain_kind(station);
    Color clear = BLANK;
    art.masks[kind] = (Image){&clear,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    shop.facing = 0;
    Footprint fp = footprints[kind];
    game.camera = (TownCamera){project(shop.at.x+(fp.w-1)*.5f,shop.at.y+(fp.h-1)*.5f),ZOOM_HOME};
    Vector2 barricade = {VIEW_W/2,VIEW_H/2+15};
    CHECK(!pick(barricade));
    shop.construction = branch_duration(station)/2;
    CHECK(shop.construction > 0);
    CHECK(pick(barricade) == shop.id);
    // The Krusty Krab keeps the separate marquee on its second address.
    Rectangle box = object_box(&game,&art,branch_object(&shop),0);
    CHECK(shop_badge(&game,kind,box,0,NULL,false).number == (station == GRILL ? 0 : 1));
    int other = station == JUICER ? ICE_CREAM : JUICE_BAR;
    CHECK(!shop_badge(&game,other,box,0,NULL,false).number);
    // With a transparent building only the construction sign is hittable.
    // Even at minimum zoom it must stop below the roof plate.
    if (station == JUICER || station == FREEZER) {
        game.camera.zoom = ZOOM_MIN;
        Rectangle small = object_box(&game,&art,branch_object(&shop),0);
        ShopBadge plate = shop_badge(&game,kind,small,0,&shop,false);
        CHECK(!pick((Vector2){VIEW_W/2,plate.center.y+17*plate.scale}));
        CHECK(pick((Vector2){VIEW_W/2,VIEW_H/2}) == shop.id);
        game.camera.zoom = ZOOM_HOME;
    }
    Shadows field;
    plan_shadows(&field,&game,&art);
    CHECK(!field.count);

    game.tool = PLACE;
    game.branch_preview = true;
    game.branch_station = station;
    game.branch_moving = shop.id;
    game.preview = (Object){kind,4,-3};
    CHECK(!pick(barricade));
    game.sky_ticks = 750*SIM_HZ;
    Vector2 foot;
    float range;
    for (int facing = 0; facing < 4; ++facing) {
        CHECK(!light_source(&game,&art,game.preview,-1,facing,&foot,&range));
        shop.construction = 0;
        CHECK(light_source(&game,&art,game.preview,-1,facing,&foot,&range) > 0 && range > 0);
        shop.construction = 1;
    }
    shop.construction = 0;
    game.sky_ticks = 300*SIM_HZ;
    game.branch_preview = false;
    game.branch_moving = 0;
    game.tool = BROWSE;
    if (station != GRILL) {
        art.masks[kind] = (Image){0};
        return;
    }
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

// Project even the widest plate onto the unmirrored artwork. The whole
// rectangle needs a solid backing clear of the illuminated windows.
static void check_surface(ShopBadge badge, Rectangle box, Image source, bool rear)
{
    Image glass = rear ? rear_light_mask(badge.kind,source) : light_mask(badge.kind,source);
    CHECK(glass.data);
    if (rear) CHECK(GetImageAlphaBorder(glass,.5f).width > 0);
    float x = badge.center.x-box.x, y = badge.center.y-box.y;
    int left = (int)((x-27*badge.scale)*source.width/box.width);
    int right = (int)((x+27*badge.scale)*source.width/box.width);
    int top = (int)((y-15*badge.scale)*source.height/box.height);
    int bottom = (int)((y+17*badge.scale)*source.height/box.height);
    for (int j = top; j <= bottom; ++j)
        for (int i = left; i <= right; ++i) {
            CHECK(GetImageColor(source,i,j).a >= 240);
            CHECK(!GetImageColor(glass,i,j).a);
        }
    UnloadImage(glass);
}

static void badges(Station station, int rear_cell, Image sheet)
{
    int kind = chain_kind(station);
    Image front = LoadImage(TextFormat("assets/moves-in/%s",catalog[kind].path));
    CHECK(front.data && front.height > front.width);
    Rectangle frame = {(rear_cell%6)*512,(rear_cell/6)*512,roundf(512.f*front.width/front.height),512};
    Image rear = ImageFromImage(sheet,frame);
    CHECK(rear.data);
    art.masks[kind] = front;
    art.rear_masks[kind] = rear;
    art.objects[kind] = (Texture2D){.id=1,.width=front.width,.height=front.height};
    shop.station = station;
    shop.at = (Cell){-1,-1};
    game.camera = (TownCamera){project(0,0),ZOOM_HOME};
    game.town = (Town){.count=1,.objects={{kind,-5,3}}};
    game.branch_station = station;
    for (int facing = 0; facing < 4; ++facing) {
        shop.facing = game.town.flipped[0] = facing;
        Object o = branch_object(&shop);
        Rectangle box = object_box(&game,&art,o,facing);
        Rectangle original = object_box(&game,&art,game.town.objects[0],facing);
        game.city->branch_count = 0;
        game.branch_preview = true;
        CHECK(!shop_badge(&game,kind,original,facing,NULL,false).number);
        ShopBadge preview = shop_badge(&game,kind,box,facing,NULL,true);
        CHECK(preview.number == 2 && !preview.branch);
        game.branch_preview = false;
        game.city->branch_count = 1;
        ShopBadge first = shop_badge(&game,kind,original,facing,NULL,false);
        ShopBadge second = shop_badge(&game,kind,box,facing,&shop,false);
        CHECK(first.number == 1 && !first.branch && pick_object(&game,&art,first.center) == 0);
        CHECK(second.number == 2 && second.branch == &shop && pick(second.center) == shop.id);
        CHECK(preview.center.x == second.center.x && preview.center.y == second.center.y);
        CHECK(preview.scale == second.scale && second.scale == first.scale && first.scale > 0);
        CHECK(shop_badge(&game,kind,original,facing,NULL,true).number == 1);
        ShopBadge flip = shop_badge(&game,kind,box,facing^1,&shop,true);
        CHECK(fabsf(flip.center.x+second.center.x-2*box.x-box.width) < .001f);
        CHECK(flip.center.y == second.center.y && flip.number == second.number);
        if (!(facing & 1)) check_surface(second,box,facing ? rear : front,facing != 0);
        for (int dx = -27; dx <= 27; dx += 54)
            for (int dy = -15; dy <= 17; dy += 32)
                CHECK(pick((Vector2){second.center.x+dx*second.scale,second.center.y+dy*second.scale}) == shop.id);
    }
    shop.number = 12;
    CHECK(shop_badge(&game,kind,frame,1,&shop,true).number == 12);
    shop.number = 2;
    shop.at = (Cell){-7,4};
    game.town.count = 0;
    art.masks[kind] = art.rear_masks[kind] = (Image){0};
    UnloadImage(front);
    UnloadImage(rear);
}

static void overlap(void)
{
    shop.station = GRILL;
    shop.facing = 0;
    game.camera = (TownCamera){project(-6,6),ZOOM_HOME};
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
    Image sheet = LoadImage("assets/desktop/rear-views.png");
    CHECK(sheet.data);
    badges(OVEN,10,sheet);
    badges(FRUIT,15,sheet);
    badges(JUICER,13,sheet);
    badges(FREEZER,14,sheet);
    UnloadImage(sheet);
    const Station shops[] = {OVEN,FRUIT,JUICER,FREEZER,SHAKE_BAR,GRILL};
    for (size_t i = 0; i < sizeof shops/sizeof *shops; ++i) {
        turns(shops[i]);
        overlays(shops[i]);
    }
    overlap();
    return 0;
}
