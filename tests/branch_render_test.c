/* Headless street checks. Opposite half-masks distinguish all four turns
 * without opening a window, loading any textures or touching a save. */
#include "core/city_internal.h"
#include "render/homes.h"
#include "render/lighting.h"
#include "render/signage.h"
#include "ui/widgets.h"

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

static int facings(int kind)
{
    CHECK(catalog_flippable(kind));
    return catalog_rotatable(kind) ? 4 : 2;
}

static void turns(Station station)
{
    shop.station = station;
    int kind = chain_kind(station);
    // A solid marquee must never expand another shop's hit area.
    Color ink = WHITE;
    if (!grill_marquee(&shop)) art.marquee_mask = (Image){&ink,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    Color front[] = {WHITE,BLANK}, rear[] = {BLANK,WHITE};
    art.masks[kind] = (Image){front,2,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    art.rear_masks[kind] = (Image){rear,2,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    for (int facing = 0; facing < facings(kind); ++facing) {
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
        // The two-facing Perfume Shop uses only its contact shadow.
        if (station == PERFUMERY) CHECK(!field.count);
        else CHECK(field.count == 1 && field.casts[0].kind == kind && field.casts[0].facing == facing);
    }
    art.masks[kind] = art.rear_masks[kind] = (Image){0};
    art.marquee_mask = (Image){0};
}

static void overlays(Station station)
{
    shop.station = station;
    int kind = chain_kind(station);
    Color clear = BLANK;
    art.masks[kind] = art.rear_masks[kind] = (Image){&clear,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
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
    // At every zoom it must stop below the plate, including on a rotated lot.
    if (shop.number == 3 || station == JUICER || station == FREEZER ||
        station == FLORIST || station == PERFUMERY) {
        TownCamera saved = game.camera;
        for (int facing = 0; facing < facings(kind); ++facing) {
            shop.facing = facing;
            Footprint size = oriented(fp,facing);
            game.camera.center = project(shop.at.x+(size.w-1)*.5f,shop.at.y+(size.h-1)*.5f);
            for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
                game.camera.zoom = zoom;
                HomeView view = scene_homes(&game,&art);
                CHECK(view.count == 1);
                Rectangle site = view.items[0].box;
                ShopBadge plate = shop_badge(&game,kind,site,facing,&shop,false);
                CHECK(plate.number == shop.number);
                Rectangle sign = home_barricade(&game,view.items[0],plate);
                CHECK(sign.y > plate.center.y+17*plate.scale && sign.width >= 48);
                if (station == PERFUMERY) CHECK(sign.y >= site.y+site.height*.78f);
                CHECK(!pick((Vector2){VIEW_W/2,plate.center.y+17*plate.scale}));
                CHECK(pick((Vector2){sign.x+sign.width/2,sign.y+sign.height/2}) == shop.id);
                if (station != GRILL) CHECK(pick((Vector2){VIEW_W/2,VIEW_H/2}) == shop.id);
                free_home_view(view);
            }
        }
        game.camera = saved;
        shop.facing = 0;
    }
    Shadows field;
    plan_shadows(&field,&game,&art);
    CHECK(!field.count);

    game.tool = PLACE;
    game.branch_preview = true;
    game.branch_station = station;
    game.branch_number = shop.number;
    game.branch_moving = shop.id;
    game.preview = (Object){kind,4,-3};
    CHECK(!pick(barricade));
    game.sky_ticks = 750*SIM_HZ;
    Vector2 foot;
    float range;
    for (int facing = 0; facing < facings(kind); ++facing) {
        Rectangle ghost = object_box(&game,&art,game.preview,facing);
        ShopBadge moved = shop_badge(&game,kind,ghost,facing,&shop,true);
        CHECK(moved.number == (grill_marquee(&shop) ? 0 : shop.number));
        CHECK(!light_source(&game,&art,game.preview,-1,facing,&foot,&range));
        shop.construction = 0;
        CHECK(light_source(&game,&art,game.preview,-1,facing,&foot,&range) > 0 && range > 0);
        shop.construction = 1;
    }
    shop.construction = 0;
    game.sky_ticks = 300*SIM_HZ;
    game.branch_preview = false;
    game.branch_number = 0;
    game.branch_moving = 0;
    game.tool = BROWSE;
    art.rear_masks[kind] = (Image){0};
    if (station != GRILL) {
        art.masks[kind] = (Image){0};
        return;
    }
    Vector2 band = {VIEW_W/2+34,VIEW_H/2-67};
    CHECK(!pick(band));
    shop.opening = true;
    Color overlay[] = {BLANK,BLANK,WHITE,WHITE};
    art.marquee_mask = (Image){overlay,2,2,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    CHECK(pick(band) == (shop.number == 2 ? shop.id : 0));
    shop.opening = false;
    CHECK(!pick(band));
    overlay[0] = WHITE;
    CHECK(pick(band) == (shop.number == 2 ? shop.id : 0));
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
    float half = badge.max_width*badge.scale*.5f;
    // The round porthole extends to the outside of its two brass studs.
    if (badge.kind == KELPSHAKE) half = box.width*.131f*1.16f;
    int left = (int)((x-half)*source.width/box.width);
    int right = (int)((x+half)*source.width/box.width);
    int top = (int)((y-15*badge.scale)*source.height/box.height);
    int bottom = (int)((y+17*badge.scale)*source.height/box.height);
    // The four cooking frames animate the windows from source row 277 down.
    if (badge.kind == KRUSTY_KRAB && !rear) CHECK(left > 417 && bottom < 277);
    // Keep the Flower Shop sign and the bottle's jewels and pendant exposed,
    // including the restored, forward-reading labels in the flipped frames.
    if (badge.kind == FLOWER_SHOP) CHECK(top > source.height*.36f && bottom < source.height*.55f);
    if (badge.kind == PERFUME_SHOP) CHECK(top > 214);
    if (!rear && (badge.kind == FLOWER_SHOP || badge.kind == PERFUME_SHOP)) {
        Image reverse = facing_image(badge.kind,source);
        CHECK(reverse.data);
        // Undo the mirror to isolate the repaired ink in source coordinates.
        ImageFlipHorizontal(&reverse);
        int changed = 0;
        for (int j = 0; j < source.height; ++j)
            for (int i = 0; i < source.width; ++i)
                if (!ColorIsEqual(GetImageColor(source,i,j),GetImageColor(reverse,i,j))) {
                    CHECK(j < top || j > bottom);
                    ++changed;
                }
        CHECK(changed > 0);
        UnloadImage(reverse);
    }
    for (int j = top; j <= bottom; ++j)
        for (int i = left; i <= right; ++i) {
            Color c = GetImageColor(source,i,j);
            CHECK(c.a >= 240);
            if (badge.kind == PERFUME_SHOP) CHECK(c.g <= c.b); // No gold chain or pendant.
            CHECK(!GetImageColor(glass,i,j).a);
        }
    UnloadImage(glass);
}

static void badges(Station station, int rear_cell, Image sheet)
{
    int kind = chain_kind(station);
    const char *base = station == SHAKE_BAR ? "assets" : "assets/moves-in";
    Image front = LoadImage(TextFormat("%s/%s",base,catalog[kind].path));
    CHECK(front.data);
    Image rear = {0};
    if (rear_cell >= 0) {
        float scale = 512.f/fmaxf(front.width,front.height);
        Rectangle frame = {(rear_cell%6)*512,(rear_cell/6)*512,roundf(scale*front.width),roundf(scale*front.height)};
        rear = ImageFromImage(sheet,frame);
    } else if (station == SHAKE_BAR) rear = LoadImage("assets/desktop/kelpshake-rear.png");
    CHECK(catalog_rotatable(kind) == (rear.data != NULL));
    art.masks[kind] = front;
    art.rear_masks[kind] = rear;
    art.objects[kind] = (Texture2D){.id=1,.width=front.width,.height=front.height};
    shop.station = station;
    shop.at = (Cell){-1,-1};
    game.camera = (TownCamera){project(0,0),ZOOM_HOME};
    game.town = (Town){.count=1,.objects={{kind,-5,3}}};
    game.branch_station = station;
    int number = shop.number;
    game.branch_number = number == 2 ? 0 : number; // Legacy preview fixtures omit the 2.
    for (int facing = 0; facing < facings(kind); ++facing) {
        shop.facing = game.town.flipped[0] = facing;
        Object o = branch_object(&shop);
        Rectangle box = object_box(&game,&art,o,facing);
        Rectangle original = object_box(&game,&art,game.town.objects[0],facing);
        game.city->branch_count = 0;
        game.branch_preview = true;
        CHECK(!shop_badge(&game,kind,original,facing,NULL,false).number);
        ShopBadge preview = shop_badge(&game,kind,box,facing,NULL,true);
        CHECK(preview.number == number && !preview.branch);
        game.branch_preview = false;
        game.city->branch_count = 1;
        ShopBadge first = shop_badge(&game,kind,original,facing,NULL,false);
        ShopBadge plate = shop_badge(&game,kind,box,facing,&shop,false);
        CHECK(first.number == (station == GRILL ? 0 : 1) && !first.branch);
        if (first.number) {
            CHECK(pick_object(&game,&art,first.center) == 0);
            CHECK(first.max_width == plate.max_width && first.scale == plate.scale);
        }
        CHECK(plate.number == number && plate.branch == &shop && pick(plate.center) == shop.id);
        CHECK(preview.center.x == plate.center.x && preview.center.y == plate.center.y);
        CHECK(preview.scale == plate.scale && plate.scale > 0 && preview.max_width == plate.max_width);
        CHECK(plate.max_width >= 36 && plate.max_width <= 54);
        CHECK(shop_badge(&game,kind,original,facing,NULL,true).number == first.number);
        ShopBadge flip = shop_badge(&game,kind,box,facing^1,&shop,true);
        CHECK(fabsf(flip.center.x+plate.center.x-2*box.x-box.width) < .001f);
        CHECK(flip.center.y == plate.center.y && flip.number == plate.number);
        if (!(facing & 1)) check_surface(plate,box,facing ? rear : front,facing != 0);
        for (int side = -1; side <= 1; side += 2)
            for (int dy = -15; dy <= 17; dy += 32)
                CHECK(pick((Vector2){plate.center.x+side*plate.max_width*.5f*plate.scale,
                                     plate.center.y+dy*plate.scale}) == shop.id);
        shop.number = 12;
        ShopBadge wide = shop_badge(&game,kind,box,facing,&shop,true);
        CHECK(wide.number == 12 && wide.scale == plate.scale && wide.max_width == plate.max_width);
        shop.number = number;
    }
    game.branch_number = 0;
    shop.at = (Cell){-7,4};
    game.town.count = 0;
    art.masks[kind] = art.rear_masks[kind] = (Image){0};
    UnloadImage(front);
    if (rear.data) UnloadImage(rear);
}

// Locate centers the address 52 world units above its footprint. Keep the
// plate clear of every ready bubble, even at the HUD edge.
static void shop_pickups(Station station, int food)
{
    CityBranch saved = shop;
    shop.station = station;
    shop.slots = gift_item(food) ? GIFT_SLOTS : station == FREEZER ? FREEZER_COUNT : branch_slots(station);
    for (int i = 0; i < shop.slots; ++i) shop.jobs[i] = (Job){food,0};
    Ui ui = {.game=&game,.art=&art,.live=true};
    Object o = branch_object(&shop);
    for (int facing = 0; facing < facings(o.kind); ++facing) {
        shop.facing = facing;
        Footprint size = oriented(footprints[o.kind],facing);
        Vector2 center = project(o.x+(size.w-1)*.5f,o.y+(size.h-1)*.5f);
        center.y -= 52;
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
            // Repeat near the right edge, where the group must fit on the left.
            for (int offset = 0; offset <= 400; offset += 400) {
                game.camera = (TownCamera){center,zoom};
                game.camera.center.x -= offset/zoom_scale(zoom);
                Rectangle box = object_box(&game,&art,o,facing);
                ShopBadge b = shop_badge(&game,o.kind,box,facing,&shop,false);
                CHECK(b.number == shop.number && pick(b.center) == shop.id);
                float w = b.max_width*b.scale;
                Rectangle plate = {b.center.x-w*.5f,b.center.y-15*b.scale,w,32*b.scale};
                Rectangle bubbles[PICKUP_CAPACITY];
                game.pointer = b.center;
                ui.act = (Action){0};
                CHECK(pickup_targets(&ui,bubbles) == shop.slots);
                CHECK(ui.act.type == ACT_NONE);
                for (int i = 0; i < shop.slots; ++i) {
                    CHECK(!CheckCollisionRecs(plate,bubbles[i]));
                    CHECK(!CheckCollisionRecs(box,bubbles[i]));
                    CHECK(bubbles[i].y == bubbles[i < 4 ? 0 : 4].y);
                    game.pointer = (Vector2){bubbles[i].x+bubbles[i].width/2,bubbles[i].y+bubbles[i].height/2};
                    pickup_bubbles(&ui);
                    CHECK(ui.act.type == ACT_BRANCH_PICKUP && ui.act.value == i);
                }
                if (shop.slots == 7) CHECK(bubbles[4].y < bubbles[0].y);
                game.branch_moving = shop.id;
                CHECK(!pickup_targets(&ui,NULL));
                game.branch_moving = 0;
            }
        }
    }
    shop = saved;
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

// Two sites in the same chain, on opposite sides of the original map edge.
// Both the signed walk and the on-site pose must resolve the third address.
static void builder(void)
{
    game = (Game){.mode=STORY,.walk_seed=145,.drag_food=-1,.moving=-1};
    day_init(&game.day);
    game.day.kitchen.coins = 10000;
    City *city = game.city = city_import(&game.day,42);
    CHECK(city && city_attach(city,&game.day));
    CityQuote q;
    for (int x = 0; x >= -1; --x)
        CHECK(city_quote(city,(Cell){x,1},&q) && city_purchase(city,q));
    for (int y = 9; y < 18; ++y)
        for (int x = -9; x < 0; ++x)
            if (city_obstacle(city,(Cell){x,y})) CHECK(city_clear(city,(Cell){x,y},0));
    game.day.lots[PATRICK_LOT] = (Cell){1,10};
    CHECK(day_town(&game.day,&game.town) && city_sync_story(city,&game.town));
    CityBranch grills[] = {
        {.id=CITY_DYNAMIC,.station=GRILL,.number=2,.at={4,10},.construction=500},
        {.id=CITY_DYNAMIC+1,.station=GRILL,.number=3,.at={-7,10},.construction=500,.facing=2}
    };
    city->branches = grills;
    city->branch_count = city->branch_capacity = 2;
    for (int i = 0; i < 2; ++i) {
        city_occupy(city,branch_object(&grills[i]),footprints[KRUSTY_KRAB],grills[i].id);
        game.day.branch_sites |= branch_site_bit(GRILL,grills[i].number);
    }
    game.neighbors[KRABS] = (Cell){26,26};
    game.neighbors[PATRICK] = (Cell){1,15};
    int target = branch_target(GRILL,3);
    game.day.builder = -target;
    walk_reset(&game);
    Walker *w = &game.walkers[PATRICK];
    walk_step(&game,1);
    CHECK(w->build_site == -target && w->build_mark.x < 0);
    for (int i = 0; i < TRIP_LIMIT && game.day.builder < 0; ++i) walk_step(&game,1);
    CHECK(game.day.builder == target && w->build_site == target && w->cell.x < 0);
    walk_reset(&game);
    CHECK(w->build_site == target && w->cell.x < 0 && !city_at(city,w->cell));
    // Replan after the third site turns and moves east within the same parcel.
    Cell old = w->cell;
    city_occupy(city,branch_object(&grills[1]),footprints[KRUSTY_KRAB],0);
    grills[1].at = (Cell){-6,13};
    grills[1].facing = 1;
    city_occupy(city,branch_object(&grills[1]),oriented(footprints[KRUSTY_KRAB],1),grills[1].id);
    game.day.builder = -target;
    walk_layout_changed(&game,KRUSTY_KRAB);
    for (int i = 0; i < TRIP_LIMIT && game.day.builder < 0; ++i) walk_step(&game,1);
    CHECK(w->build_site == target && w->cell.x < 0 && w->cell.x > old.x && !city_at(city,w->cell));
    CHECK(!city_branches_step(city,10,false));
    CHECK(grills[0].construction == 490 && grills[1].construction == 480);
    CHECK(city_branches_step(city,240,false));
    CHECK(grills[0].construction == 250 && !grills[1].construction && !grills[1].opening && !game.day.builder);
    city->branches = NULL;
    city_free(city);
    game.city = NULL;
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
    Image sheet = LoadImage("assets/desktop/rear-views.png");
    CHECK(sheet.data);
    const struct { Station station; int rear, food; } shops[] = {
        {OVEN,10,BUN},{FRUIT,15,APPLE},{JUICER,13,APPLE_JUICE},{FREEZER,14,SEA_SALT},
        {FLORIST,12,BOUQUET},{PERFUMERY,-1,CAPSIZE},{SHAKE_BAR,-1,KELP_SHAKE},{GRILL,8,PATTY}
    };
    for (int number = 2; number <= BRANCH_LIMIT; ++number) {
        shop.number = number;
        for (size_t i = 0; i < sizeof shops/sizeof *shops; ++i) {
            Station station = shops[i].station;
            if (station != GRILL || number == 3) badges(station,shops[i].rear,sheet);
            if (number == 3 || gift_item(shops[i].food)) shop_pickups(station,shops[i].food);
            turns(station);
            overlays(station);
        }
        overlap();
    }
    UnloadImage(sheet);
    builder();
    return 0;
}
