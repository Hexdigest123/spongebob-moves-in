/* Headless street checks. Opposite half-masks distinguish all four turns
 * without opening a window, loading any textures or touching a save. */
#include "core/city_internal.h"
#include "editor.h"
#include "render/homes.h"
#include "render/lighting.h"
#include "render/signage.h"
#include "ui/widgets.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// Follow the street shop by shop up to this step, then go on to the town's
// limit. Even the widest window shows only twelve shops in one row.
enum { LAST_STEP = 13, LONGEST_ROW = 12 };

static Game game;
static Art art;
static CityBranch shop = {.id=UINT64_C(0x100000008),.station=GRILL,.number=2,.at={-7,4},.slots=2};

// Keep real type measurements for the plate and construction sign without
// a graphics context.
static ShopBadge drawing;
static int digits, timers, green_timers;

static void record_digit(Font font, const char *text, Vector2 p, float size, float spacing, Color tint)
{
    int minutes, seconds;
    if (drawing.branch && drawing.branch->construction && sscanf(text,"%d:%d",&minutes,&seconds) == 2) {
        const CityBranch *b = drawing.branch;
        int rate = game.fast ? 20 : 1;
        if (game.day.builder == branch_target(b->station,b->number)) rate *= 2;
        CHECK(minutes*60+seconds == 1+(b->construction-1)/(rate*SIM_HZ));
        CHECK(tint.a);
        if (tint.g > tint.r && tint.g > tint.b) ++green_timers;
        else CHECK(tint.r == 255 && tint.g == 255 && tint.b == 255);
        ++timers;
        return;
    }
    char expected[16];
    snprintf(expected,sizeof expected,"%d",drawing.number);
    CHECK(tint.a && !strcmp(text,expected));
    Vector2 m = MeasureTextEx(font,text,size,spacing);
    CHECK(m.x > 0 && m.x <= drawing.max_width*drawing.scale);
    if (drawing.number >= 10) {
        CHECK(shop_plate_limit(drawing) == drawing.max_width);
    } else if (drawing.kind != KELPSHAKE) {
        CHECK(shop_plate_limit(drawing) == SINGLE_PLATE_WIDTH);
        CHECK(size == 25*drawing.scale && m.x+20*drawing.scale <= SINGLE_PLATE_WIDTH*drawing.scale);
    }
    CHECK(fabsf(p.x+m.x*.5f-drawing.center.x) < .001f);
    CHECK(m.y > 0 && p.y >= drawing.center.y-15*drawing.scale);
    CHECK(p.y+m.y <= drawing.center.y+17*drawing.scale);
    ++digits;
}

static void skip_circle(Vector2 p, ...) { (void)p; }
static void skip_rect(Rectangle r, ...) { (void)r; }
#define DrawTextEx record_digit
#define DrawCircleV skip_circle
#define DrawRectangleRounded skip_rect
#define rlPushMatrix() ((void)0)
#define rlPopMatrix() ((void)0)
#define rlTranslatef(x,y,z) ((void)(x),(void)(y),(void)(z))
#define rlScalef rlTranslatef
#include "render/town.c"
#undef rlScalef
#undef rlTranslatef
#undef rlPopMatrix
#undef rlPushMatrix
#undef DrawRectangleRounded
#undef DrawCircleV
#undef DrawTextEx

// No GPU glass textures: the night pass draws only the visible inscriptions.
#include "render/lighting.c"

static void check_digit(ShopBadge badge)
{
    drawing = badge;
    for (int night = 0; night <= 1; ++night) {
        digits = 0;
        draw_shop_badge(&game,&art,badge,WHITE,night);
        CHECK(digits == (badge.number != 0));
    }
}

static void load_digits(void)
{
    int bytes, codes[] = {'0','1','2','3','4','5','6','7','8','9',':'};
    unsigned char *data = LoadFileData("assets/fonts/lilita-one.ttf",&bytes);
    CHECK(data);
    Font *font = &art.title;
    font->baseSize = 108;
    font->glyphs = LoadFontData(data,bytes,font->baseSize,codes,11,FONT_DEFAULT,&font->glyphCount);
    UnloadFileData(data);
    CHECK(font->glyphs && font->glyphCount == 11);
    Image atlas = GenImageFontAtlas(font->glyphs,&font->recs,font->glyphCount,font->baseSize,2,0);
    CHECK(atlas.data && font->recs);
    font->texture = (Texture2D){.id=1,.width=atlas.width,.height=atlas.height};
    UnloadImage(atlas);
}

static CityId pick(Vector2 point)
{
    bool fish = true;
    CityId id = pick_house(&game,&art,point,&fish);
    CHECK(!fish);
    return id;
}

// A real mouse may land almost two design units from the intended center.
static Vector2 mouse_pixel(Viewport window, Vector2 p)
{
    return viewport_pointer(window,(Vector2){floorf(window.x+p.x*window.scale),
                                             floorf(window.y+p.y*window.scale)});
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
    if (shop.number > 2 || station == JUICER || station == FREEZER ||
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
    int count = facings(kind);
    for (int back = 0; back <= 1; ++back) {
        for (int i = 0; i < count; ++i) {
            int facing = game.preview_flipped;
            CHECK(facing == (back ? (count-i)%count : i) && branch_preview_current(&game));
            Rectangle ghost = object_box(&game,&art,game.preview,facing);
            ShopBadge moved = shop_badge(&game,kind,ghost,facing,&shop,true);
            CHECK(moved.number == (grill_marquee(&shop) ? 0 : shop.number));
            check_digit(moved);
            CHECK(!light_source(&game,&art,game.preview,-1,facing,&foot,&range));
            shop.construction = 0;
            CHECK(light_source(&game,&art,game.preview,-1,facing,&foot,&range) > 0 && range > 0);
            shop.construction = 1;
            editor_action(&game,(Action){back ? ACT_TURN_BACK : ACT_FLIP,0});
        }
        CHECK(!game.preview_flipped && game.preview.x == 4 && game.preview.y == -3);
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
    float half = badge.max_width*badge.scale*.5f, above = 15*badge.scale, below = 17*badge.scale;
    // Include the porthole's brass studs and the shadow under its lower rim.
    if (badge.kind == KELPSHAKE) {
        above = box.width*.131f;
        half = above*1.16f;
        below = above*1.12f;
    }
    int left = (int)((x-half)*source.width/box.width);
    int right = (int)((x+half)*source.width/box.width);
    int top = (int)((y-above)*source.height/box.height);
    int bottom = (int)((y+below)*source.height/box.height);
    // The four cooking frames animate the windows from source row 277 down.
    if (badge.kind == KRUSTY_KRAB && !rear) CHECK(left > 417 && bottom < 277);
    // Keep the Flower Shop sign and the bottle's jewels and pendant exposed.
    if (badge.kind == FLOWER_SHOP) CHECK(top > source.height*.36f && bottom < source.height*.55f);
    if (badge.kind == PERFUME_SHOP) CHECK(top > 214);
    if (!rear) {
        Image reverse = facing_image(badge.kind,source);
        CHECK(reverse.data);
        // All eight flipped shop signs must keep their restored lettering
        // clear of the plate. Undo the mirror to compare in source coordinates.
        ImageFlipHorizontal(&reverse);
        int changed = 0;
        for (int j = 0; j < source.height; ++j)
            for (int i = 0; i < source.width; ++i) {
                Color a = GetImageColor(source,i,j), b = GetImageColor(reverse,i,j);
                CHECK(a.a == b.a);
                if (ColorIsEqual(a,b)) continue;
                if (badge.kind == FLOWER_SHOP || badge.kind == PERFUME_SHOP) CHECK(j < top || j > bottom);
                else CHECK(i < left || i > right || j < top || j > bottom);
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

static void shop_pickups(CityBranch *ready, int food);

// Place the older shop one footprint closer to the camera. The lots are
// disjoint but the sprites overlap, so Find must lift just the requested shop.
static void located_shop(CityBranch *row, int index, Viewport window)
{
    CityBranch *b = &row[index], *nearer = &row[index-1];
    Cell saved = nearer->at;
    TownCamera camera = game.camera;
    int sky = game.sky_ticks, kind = chain_kind(b->station);
    Footprint fp = footprints[kind];
    int step = fp.w < fp.h ? fp.w : fp.h;
    nearer->at = (Cell){b->at.x+step,b->at.y+step};
    int target = branch_target(b->station,b->number);
    CHECK(branch_builder_station(-target) == b->station && branch_builder_number(target) == b->number);
    for (int night = 0; night <= 1; ++night) {
        game.sky_ticks = (night ? 750 : 300)*SIM_HZ;
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
            game.camera.zoom = zoom;
            b->construction = branch_duration(b->station)/2;
            game.day.builder = target;
            editor_action(&game,(Action){ACT_BRANCH_FIND,index}); // Find work site.
            CHECK(game.panel == NO_PANEL && game.house_highlight > 0 && game.house_selected == b->id);
            HomeView view = scene_homes(&game,&art);
            CHECK(view.count >= 2 && view.items[view.count-2].branch == nearer);
            HomeSprite s = view.items[view.count-1];
            CHECK(s.foreground && s.branch == b && !view.items[view.count-2].foreground);
            ShopBadge plate = branch_badge(&game,s);
            CHECK(plate.number == b->number && plate.branch == b);
            CHECK(pick(plate.center) == b->id && pick_object(&game,&art,plate.center) == -1);
            LightScene scene = {.homes=view};
            Sprite source;
            CHECK(source_sprite(&scene,view.count-1,&source) && source.address.site && source.address.id == b->id);
            Rectangle sign = home_barricade(&game,s,plate);
            Vector2 timer = {sign.x+sign.width/2,sign.y+sign.height/2};
            CHECK(pick(timer) == b->id && pick(mouse_pixel(window,timer)) == b->id);
            drawing = plate;
            float darkness = night_amount(game.sky_ticks);
            if (night) {
                // Only an on-site helper at this address turns its timer green.
                nearer->construction = b->construction;
                int assignments[] = {branch_target(nearer->station,nearer->number),-target,target};
                for (int i = 0; i < 3; ++i) {
                    game.day.builder = assignments[i];
                    for (int fast = 0; fast <= 1; ++fast) {
                        game.fast = fast;
                        digits = timers = green_timers = 0;
                        site_ink(&game,&art,&scene,source,s,darkness);
                        CHECK(digits == 1 && timers == 1 && green_timers == (i == 2));
                    }
                }
                game.fast = false;
                nearer->construction = 0;
            }

            // Finish while highlighted. Only the open shop lights its glass.
            b->construction = game.day.builder = 0;
            CHECK(source_sprite(&scene,view.count-1,&source) && !source.address.site && source.address.id == b->id);
            digits = 0;
            draw_shop_badge(&game,&art,plate,WHITE,false);
            illuminate(&game,&art,&scene,source,darkness,zoom_scale(zoom),0,LIT_GLASS);
            CHECK(digits == 1+night);

            // Both real masks are opaque at the footprint center, or one
            // tile lower for the grill where the closer roof has a gap.
            Vector2 shared = home_placement(&game,s).ground;
            if (kind == KRUSTY_KRAB) shared.y += 32*zoom_scale(zoom);
            CHECK(!covered(&game,&scene,source,&art,shared));
            CHECK(pick(shared) == b->id && pick(mouse_pixel(window,shared)) == b->id);
            free_home_view(view);
            CityId hit = pick(plate.center);
            CHECK(hit == b->id && pick(mouse_pixel(window,plate.center)) == hit);
            restaurant_select(&game,hit);
            CHECK(game.panel == PRODUCTION_PANEL && game.station == b->station && game.branch_selected == b->id);
            CHECK(!game.house_highlight);
            scene.homes = scene_homes(&game,&art);
            CHECK(covered(&game,&scene,source,&art,shared));
            CHECK(pick(shared) == nearer->id && pick(mouse_pixel(window,shared)) == nearer->id);
            free_home_view(scene.homes);
            editor_action(&game,(Action){ACT_CLOSE,0});
        }
    }
    game.sky_ticks = sky;
    game.camera = camera;
    nearer->at = saved;
}

// Fill every extra shop at once. The last pickup in each queue must still
// select that address, even when the neighboring queue spills into its column.
static void chain_pickups(CityBranch *row, int locations, int food, Viewport window)
{
    Station station = row->station;
    int slots = gift_item(food) ? GIFT_SLOTS : station == FREEZER ? FREEZER_COUNT : branch_slots(station);
    for (int i = 0; i < locations-1; ++i) {
        row[i].slots = slots;
        for (int j = 0; j < slots; ++j) row[i].jobs[j] = (Job){food,0};
    }
    Ui ui = {.game=&game,.art=&art,.live=true};
    Rectangle bubbles[PICKUP_CAPACITY];
    int total = pickup_targets(&ui,bubbles);
    CHECK(total == (locations-1)*slots);
    int facing = row->facing;
    for (int n = 1; n <= locations; ++n) {
        const CityBranch *b = n == 1 ? NULL : &row[n-2];
        Object o = b ? branch_object(b) : game.town.objects[0];
        Rectangle box = object_box(&game,&art,o,facing);
        Rectangle plate = shop_number_box(&game,o.kind,box,facing,b,NULL);
        if (!b && station == GRILL) {
            CHECK(!plate.width);
            continue;
        }
        CHECK(plate.width > 0 && plate.height > 0);
        for (int i = 0; i < total; ++i) {
            Rectangle r = bubbles[i];
            Vector2 center = {r.x+r.width/2,r.y+r.height/2};
            CHECK(!CheckCollisionCircleRec(center,r.width/2,plate));
        }
        if (!b) continue;
        Rectangle last = bubbles[(n-1)*slots-1];
        game.pointer = mouse_pixel(window,(Vector2){last.x+last.width/2,last.y+last.height/2});
        ui.act = (Action){0};
        pickup_bubbles(&ui);
        int index = (int)(b-city_branch(game.city,0));
        CHECK(ui.act.type == ACT_BRANCH_PICKUP && ui.act.value == index*BRANCH_JOB_COUNT+slots-1);
    }

    // Move from the actual plate hit. Only this shop and its pickups leave
    // the row. Its preview retains the same light source until cancellation.
    CityBranch *last = &row[locations-2];
    TownCamera camera = game.camera;
    Object o = branch_object(last);
    Rectangle box = object_box(&game,&art,o,facing);
    ShopBadge plate = shop_badge(&game,o.kind,box,facing,last,false);
    Vector2 hit = mouse_pixel(window,plate.center);
    restaurant_select(&game,pick(hit));
    CHECK(game.panel == PRODUCTION_PANEL && game.branch_selected == last->id);
    editor_action(&game,(Action){ACT_BRANCH_MOVE,branch_target(station,last->number-1)});
    CHECK(game.tool == BROWSE && game.panel == PRODUCTION_PANEL && !game.branch_moving);
    editor_action(&game,(Action){ACT_BRANCH_MOVE,branch_target(station,last->number)});
    CHECK(game.tool == PLACE && game.pinned && branch_preview_current(&game) && game.branch_moving == last->id);
    game.camera = camera;
    CHECK(!pick(hit) && pickup_targets(&ui,NULL) == total-slots);
    --game.preview.x;
    LightScene scene = {.homes=scene_homes(&game,&art)};
    scene.count = visible_sprites(&game,&art,scene.lots,0);
    CHECK(scene.count == 2 && scene.homes.count == (size_t)locations-2);
    Sprite ghost;
    CHECK(source_sprite(&scene,1,&ghost) && ghost.preview && ghost.facing == facing);
    CHECK(ghost.address.id == last->id && !ghost.address.site);
    for (size_t i = 0; i < scene.homes.count; ++i) CHECK(scene.homes.items[i].branch == &row[i]);
    free_home_view(scene.homes);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == PRODUCTION_PANEL && game.branch_selected == last->id);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(pick(hit) == last->id && pickup_targets(&ui,NULL) == total);
    for (int i = 0; i < locations-1; ++i)
        for (int j = 0; j < slots; ++j) row[i].jobs[j] = (Job){-1,0};
}

// Put the visible chain last. In a full town, Find and the last pickup must
// use the highest purchase index even though only one chain is in view.
static int offscreen_chains(CityBranch *branches, Station visible, int locations)
{
    int count = 0;
    for (Station s = 0; s < STATION_COUNT; ++s) {
        if (s == visible || !branch_slots(s)) continue;
        int y = 100+6*s;
        game.town.objects[game.town.count++] = (Object){chain_kind(s),0,y};
        for (int n = 2; n <= locations; ++n) {
            CHECK(count < BRANCH_SITE_COUNT);
            CityBranch *b = &branches[count];
            *b = (CityBranch){.id=CITY_DYNAMIC+count,.station=s,.number=n,
                              .at={6*(n-1),y},.slots=branch_slots(s)};
            for (int j = 0; j < BRANCH_JOB_COUNT; ++j) b->jobs[j].food = -1;
            ++count;
        }
    }
    CHECK(count == 7*(locations-1) && count+locations-1 <= BRANCH_SITE_COUNT);
    return count;
}

static void badges(Station station, int rear_cell, Image sheet, int food)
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
    if (station == GRILL) {
        art.marquee_mask = LoadImage("assets/desktop/grill-marquee.png");
        CHECK(art.marquee_mask.data);
    }
    // Keep the chain in one row. The same point on the artwork must pick a
    // different permanent address at each shop. Of a longer chain, show the
    // original and the newest ones.
    int number = shop.number, hidden = number > LONGEST_ROW ? number-LONGEST_ROW : 0, shown = number-hidden;
    Object origin = {kind,-8,7};
    int step = 5; // Tiles between shops along each axis.
    game.town = (Town){.count=1,.objects={origin}};
    CityBranch branches[BRANCH_SITE_COUNT];
    bool full = number >= LAST_STEP; // Every other chain is as long.
    int first_index = full ? offscreen_chains(branches,station,number) : 0;
    CityBranch *row = branches+first_index+hidden;
    for (int i = -hidden; i < shown-1; ++i) {
        // The visible IDs share their low word so comparisons need all 64 bits.
        Cell at = i < 0 ? (Cell){-6*i,90} : (Cell){origin.x+step*(i+1),origin.y-step*(i+1)};
        row[i] = (CityBranch){.station=station,.id=shop.id+((uint64_t)(i+hidden)<<32),.number=hidden+i+2,
                             .at=at,.slots=branch_slots(station)};
        for (int j = 0; j < BRANCH_JOB_COUNT; ++j) row[i].jobs[j].food = -1;
    }
    first_index += hidden;
    CityBranch *newest = &row[shown-2];
    City *saved = game.city;
    City chain = {.story=&game.day,.branches=branches,.branch_capacity=BRANCH_SITE_COUNT};
    game.city = &chain;
    // Keep half a spacing beyond both end plates. Long chains need a
    // wider window even at minimum zoom. Keep the half-size mouse test.
    float mid = step*(shown-1)*.5f, span = shown*project(step,-step).x;
    int width = (int)ceilf(fmaxf(VIEW_W,span*zoom_scale(ZOOM_MIN))*.5f);
    Viewport window = viewport_fit(width,VIEW_H/2);
    game.camera = (TownCamera){project(origin.x+mid,origin.y-mid),ZOOM_HOME};
    while (game.camera.zoom > ZOOM_MIN && span*zoom_scale(game.camera.zoom) > view_bounds().width)
        --game.camera.zoom;
    CHECK(span*zoom_scale(game.camera.zoom) <= view_bounds().width);
    game.branch_station = station;
    for (int facing = 0; facing < facings(kind); ++facing) {
        game.branch_number = number == 2 ? 0 : number; // Legacy preview fixtures omit the 2.
        game.town.flipped[0] = facing;
        for (int i = 0; i < shown-1; ++i) row[i].facing = facing;
        Object o = branch_object(newest);
        Rectangle box = object_box(&game,&art,o,facing);
        Rectangle original = object_box(&game,&art,game.town.objects[0],facing);
        chain.branch_count = first_index+shown-2;
        game.branch_preview = true;
        int original_number = station == GRILL || number == 2 ? 0 : 1;
        CHECK(shop_badge(&game,kind,original,facing,NULL,false).number == original_number);
        ShopBadge preview = shop_badge(&game,kind,box,facing,NULL,true);
        CHECK(preview.number == number && !preview.branch && !pick(preview.center));
        check_digit(preview);
        game.branch_preview = false;
        ++chain.branch_count;
        CHECK(city_numbered(&chain,station,number) == newest && city_location(&chain,newest->id) == newest);
        ShopBadge first = shop_badge(&game,kind,original,facing,NULL,false);
        ShopBadge plate = shop_badge(&game,kind,box,facing,newest,false);
        CHECK(first.number == (station == GRILL ? 0 : 1) && !first.branch);
        check_digit(first);
        Vector2 point = {plate.center.x+original.x-box.x,plate.center.y};
        CHECK(in_view(point) && pick_object(&game,&art,point) == 0 && !pick(point));
        CHECK(pick_object(&game,&art,mouse_pixel(window,point)) == 0);
        if (first.number) {
            CHECK(pick_object(&game,&art,first.center) == 0);
            CHECK(first.max_width == plate.max_width && first.scale == plate.scale);
        }
        for (int i = 0; i < shown-1; ++i) {
            CityBranch *b = &row[i];
            Rectangle site = object_box(&game,&art,branch_object(b),facing);
            ShopBadge label = shop_badge(&game,kind,site,facing,b,false);
            CHECK(label.number == (station == GRILL && hidden+i == 0 ? 0 : hidden+i+2));
            check_digit(label);
            point.x = plate.center.x+site.x-box.x;
            CHECK(in_view(point) && pick(point) == b->id);
            Vector2 digit = label.center;
            if (label.number) {
                CHECK(label.branch == b && label.scale == plate.scale && label.max_width == plate.max_width);
                CHECK(fabsf(label.center.x-point.x) < .001f && label.center.y == point.y);
            } else {
                CHECK(grill_marquee(b));
                float u = facing & 1 ? 198 : 484;
                digit = (Vector2){site.x+site.width*u/682,site.y+site.height*96/546};
            }
            CHECK(in_view(digit) && pick(digit) == b->id && pick(mouse_pixel(window,digit)) == b->id);
        }
        CHECK(preview.center.x == plate.center.x && preview.center.y == plate.center.y);
        CHECK(preview.scale == plate.scale && plate.scale > 0 && preview.max_width == plate.max_width);
        CHECK(plate.max_width >= 36 && plate.max_width <= 54);
        CHECK(shop_badge(&game,kind,original,facing,NULL,true).number == first.number);
        ShopBadge flip = shop_badge(&game,kind,box,facing^1,newest,true);
        CHECK(fabsf(flip.center.x+plate.center.x-2*box.x-box.width) < .001f);
        CHECK(flip.center.y == plate.center.y && flip.number == plate.number);
        if (!(facing & 1)) check_surface(plate,box,facing ? rear : front,facing != 0);
        for (int side = -1; side <= 1; side += 2)
            for (int dy = -15; dy <= 17; dy += 32)
                CHECK(pick((Vector2){plate.center.x+side*plate.max_width*.5f*plate.scale,
                                     plate.center.y+dy*plate.scale}) == newest->id);
        CityBranch longer = *newest;
        // Every number the town can reach fits this side of the building.
        for (longer.number = 10; longer.number <= BRANCH_LIMIT; ++longer.number) {
            ShopBadge wide = shop_badge(&game,kind,box,facing,&longer,true);
            check_digit(wide);
            CHECK(wide.number == longer.number && wide.scale == plate.scale && wide.max_width == plate.max_width);
            CHECK(shop_plate_limit(wide) == wide.max_width);
        }
        if (number > 2) located_shop(branches,first_index+shown-2,window);
        if (full) {
            CHECK(game.town.count == 8 && chain.branch_count == 8*(size_t)(number-1));
            chain_pickups(row,shown,food,window);
        }
    }
    game.branch_number = 0;
    if (number > 2 || gift_item(food)) shop_pickups(newest,food);
    game.city = saved;
    game.town.count = 0;
    art.masks[kind] = art.rear_masks[kind] = (Image){0};
    if (station == GRILL) {
        UnloadImage(art.marquee_mask);
        art.marquee_mask = (Image){0};
    }
    UnloadImage(front);
    if (rear.data) UnloadImage(rear);
}

// Locate centers the address 52 world units above its footprint. Keep the
// plate clear of every ready bubble, even at the HUD edge.
static void shop_pickups(CityBranch *ready, int food)
{
    Viewport window = viewport_fit(VIEW_W/2,VIEW_H/2);
    if (gift_item(food)) ready->slots = GIFT_SLOTS;
    if (ready->station == FREEZER) ready->slots = FREEZER_COUNT;
    for (int i = 0; i < ready->slots; ++i) ready->jobs[i] = (Job){food,0};
    int first = (int)(ready-city_branch(game.city,0))*BRANCH_JOB_COUNT;
    Ui ui = {.game=&game,.art=&art,.live=true};
    Object o = branch_object(ready);
    for (int facing = 0; facing < facings(o.kind); ++facing) {
        ready->facing = facing;
        Footprint size = oriented(footprints[o.kind],facing);
        Vector2 center = project(o.x+(size.w-1)*.5f,o.y+(size.h-1)*.5f);
        center.y -= 52;
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
            // Repeat near the right edge, where the group must fit on the left.
            for (int offset = 0; offset <= 400; offset += 400) {
                game.camera = (TownCamera){center,zoom};
                game.camera.center.x -= offset/zoom_scale(zoom);
                Rectangle box = object_box(&game,&art,o,facing);
                ShopBadge b = shop_badge(&game,o.kind,box,facing,ready,false);
                CHECK(b.number == ready->number && in_view(b.center) && pick(b.center) == ready->id);
                float w = b.max_width*b.scale;
                Rectangle plate = {b.center.x-w*.5f,b.center.y-15*b.scale,w,32*b.scale};
                CHECK(plate.height >= 15 && in_view((Vector2){plate.x,plate.y}));
                CHECK(in_view((Vector2){plate.x+plate.width,plate.y+plate.height}));
                Rectangle bubbles[PICKUP_CAPACITY];
                game.pointer = b.center;
                ui.act = (Action){0};
                CHECK(pickup_targets(&ui,bubbles) == ready->slots);
                CHECK(ui.act.type == ACT_NONE);
                for (int i = 0; i < ready->slots; ++i) {
                    CHECK(!CheckCollisionRecs(plate,bubbles[i]));
                    CHECK(!CheckCollisionRecs(box,bubbles[i]));
                    CHECK(bubbles[i].y == bubbles[i < 4 ? 0 : 4].y);
                    game.pointer = (Vector2){bubbles[i].x+bubbles[i].width/2,bubbles[i].y+bubbles[i].height/2};
                    pickup_bubbles(&ui);
                    CHECK(ui.act.type == ACT_BRANCH_PICKUP && ui.act.value == first+i);
                    game.pointer = mouse_pixel(window,game.pointer);
                    ui.act = (Action){0};
                    pickup_bubbles(&ui);
                    CHECK(ui.act.type == ACT_BRANCH_PICKUP && ui.act.value == first+i);
                }
                if (ready->slots == 7) CHECK(bubbles[4].y < bubbles[0].y);
                game.branch_moving = ready->id;
                CHECK(!pickup_targets(&ui,NULL));
                game.branch_moving = 0;
            }
        }
    }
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

// A number on the bakery behind this block pushes a blue house's coin
// toward the Purple Terrace. Repeat the same layout with the last bakery.
static void neighboring_rents(void)
{
    CityHome houses[] = {
        {.id=CITY_DYNAMIC+94,.at={22,36},.facing=1,.phase=HOUSE_INSIDE},
        {.id=CITY_DYNAMIC+106,.at={25,40},.facing=1,.phase=HOUSE_INSIDE}
    };
    CityBranch bakery = {.id=CITY_DYNAMIC+120,.station=OVEN,.at={18,32},.facing=1};
    City block = {.story=&game.day,.homes=houses,.home_count=2,.branches=&bakery,.branch_count=1};
    City *saved = game.city;
    game.city = &block;
    int kinds[] = {CIVILIAN_HOME,CIVILIAN_TERRACE};
    for (int i = 0; i < 2; ++i) {
        CHECK(home_object(&houses[i]).kind == kinds[i]);
        Image img = LoadImage(TextFormat("assets/moves-in/%s",catalog[kinds[i]].path));
        CHECK(IsImageValid(img));
        art.objects[kinds[i]] = (Texture2D){.id=1,.width=img.width,.height=img.height};
        UnloadImage(img);
    }
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        float r = fminf(28,27*zoom_scale(z));
        Vector2 offsets[2];
        for (int pass = 0; pass < 4; ++pass) {
            bakery.number = pass ? BRANCH_LIMIT : 4;
            houses[0].rent = pass == 2 ? HOUSE_RENT : 0;
            game.camera = (TownCamera){project(20.25f+pass*.713f,34.07f-pass*.241f),z};
            Rectangle box = object_box(&game,&art,branch_object(&bakery),bakery.facing);
            Rectangle plate = shop_number_box(&game,BAKERY,box,bakery.facing,&bakery,NULL);
            CHECK(plate.width > 0);
            HomeView view = scene_homes(&game,&art);
            CHECK(view.count == 3 && view.items[0].branch == &bakery);
            Vector2 p[2];
            for (int i = 0; i < 2; ++i) {
                HomeSprite s = view.items[i+1];
                CHECK(s.home == &houses[i]);
                Vector2 d = s.rent_offset;
                if (!pass) offsets[i] = d;
                if (pass == 2) CHECK(!d.x && !d.y);
                else CHECK(d.x == offsets[i].x && d.y == offsets[i].y);
                if (s.home->rent) continue;
                p[i] = (Vector2){s.box.x+s.box.width*.5f+d.x,s.box.y-r-8+d.y};
                CHECK(!CheckCollisionCircleRec(p[i],r+6,plate));
                CHECK(rent_hit(&game,view,s,p[i]) && pick(p[i]) == s.home->id);
                CHECK(pick((Vector2){p[i].x,p[i].y+r+2}) == s.home->id);
            }
            if (!houses[0].rent) {
                CHECK(hypotf(p[0].x-p[1].x,p[0].y-p[1].y) >= 2*r+4);
                float rim = (r+2)*.7071f;
                CHECK(pick((Vector2){p[0].x-rim,p[0].y+rim}) == houses[0].id);
            }
            // A query touching only the nearer house still needs the far
            // coin and the bakery number to choose the same offset.
            HomeSprite front = view.items[2];
            Rectangle corner = {front.box.x+1,front.box.y+front.box.height-1,1,1};
            HomeView near = visible_homes(&game,&art,corner);
            CHECK(near.count == 1 && near.items[0].home == front.home);
            CHECK(near.items[0].rent_offset.x == front.rent_offset.x &&
                  near.items[0].rent_offset.y == front.rent_offset.y);
            free_home_view(near);
            free_home_view(view);
        }
    }
    game.city = saved;
}

// Seven legal lots share a street with the second Juice Bar. Coins make
// room for each other over several passes: none may settle on the number,
// and a one-pixel query must still see every neighbor that affects a coin.
static void crowded_rents(void)
{
    enum { HOMES = 7 };
    CityHome houses[HOMES] = {
        {.id=CITY_DYNAMIC+38,.at={4,5},.facing=3}, {.id=CITY_DYNAMIC+46,.at={0,7},.facing=1},
        {.id=CITY_DYNAMIC+80,.at={0,2},.facing=1}, {.id=CITY_DYNAMIC+89,.at={0,5},.facing=3},
        {.id=CITY_DYNAMIC+101,.at={-2,5},.facing=3}, {.id=CITY_DYNAMIC+107,.at={2,5},.facing=3},
        {.id=CITY_DYNAMIC+111,.at={2,7},.facing=1}
    };
    for (int i = 0; i < HOMES; ++i) houses[i].phase = HOUSE_INSIDE;
    CityBranch bar = {.id=CITY_DYNAMIC+120,.station=JUICER,.number=2,.at={-4,2},.facing=3};
    City block = {.story=&game.day,.homes=houses,.home_count=HOMES,.branches=&bar,.branch_count=1};
    City *saved = game.city;
    game.city = &block;
    for (int kind = CIVILIAN_HOME; kind <= CIVILIAN_LAST; ++kind) {
        Image img = LoadImage(TextFormat("assets/moves-in/%s",catalog[kind].path));
        CHECK(IsImageValid(img));
        art.objects[kind] = (Texture2D){.id=1,.width=img.width,.height=img.height};
        UnloadImage(img);
    }
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        game.camera = (TownCamera){project(.5f,4.5f),z};
        float r = fminf(28,27*zoom_scale(z));
        Rectangle box = object_box(&game,&art,branch_object(&bar),bar.facing);
        Rectangle plate = shop_number_box(&game,JUICE_BAR,box,bar.facing,&bar,NULL);
        CHECK(plate.width > 0);
        HomeView view = scene_homes(&game,&art);
        CHECK(view.count == HOMES+1);
        for (size_t i = 0; i < view.count; ++i) {
            HomeSprite s = view.items[i];
            if (!s.home) continue;
            Vector2 d = s.rent_offset, p = {s.box.x+s.box.width*.5f+d.x,s.box.y-r-8+d.y};
            CHECK(!CheckCollisionCircleRec(p,r+4,plate)); // Rim and bob.
            for (int c = 0; c < 4; ++c) {
                Rectangle corner = {c & 1 ? s.box.x+s.box.width-1.5f : s.box.x+.5f,
                                    c & 2 ? s.box.y+s.box.height-1.5f : s.box.y+.5f,1,1};
                HomeView near = visible_homes(&game,&art,corner);
                size_t j = 0;
                while (j < near.count && near.items[j].home != s.home) ++j;
                CHECK(j < near.count);
                CHECK(near.items[j].rent_offset.x == d.x && near.items[j].rent_offset.y == d.y);
                free_home_view(near);
            }
        }
        free_home_view(view);
    }
    game.city = saved;
}

static void pennants(void)
{
    int kind = FESTIVAL_PENNANTS;
    Image mask = LoadImage(TextFormat("assets/%s",catalog[kind].path));
    CHECK(IsImageValid(mask));
    art.masks[kind] = mask;
    art.objects[kind] = (Texture2D){.id=1,.width=mask.width,.height=mask.height};
    // The nearer length has the older ID. Center the camera on the first post.
    CityPennant pair[] = {{.id=CITY_DYNAMIC},{.id=CITY_DYNAMIC+1,.at={-1,-1},.placed=true}};
    CityPennant *next = pair, *first = pair+1;
    City city = {.story=&game.day,.pennants=pair,.pennant_count=2};
    City *saved = game.city;
    game.city = &city;
    game.camera = (TownCamera){project(-1.5f,-1.5f),ZOOM_HOME};
    for (int facing = 0; facing < 2; ++facing) {
        first->facing = facing;
        int dx = facing ? -32 : 32;
        Vector2 flag = {VIEW_W/2+dx/2,VIEW_H/2-12}, gap = {flag.x,VIEW_H/2};
        // A solid garden behind the flags, then a solid building in front.
        game.town = (Town){.count=1,.objects={{GARDEN,-2,-2}}};
        CHECK(pick(flag) == first->id && pick_object(&game,&art,flag) == -1);
        CHECK(!pick(gap) && pick_object(&game,&art,gap) == 0);
        game.town.objects[0] = (Object){PINEAPPLE,0,0};
        CHECK(!pick(flag) && pick_object(&game,&art,flag) == 0);
        game.town.count = 0;

        Vector2 joint = {VIEW_W/2+dx,VIEW_H/2+16}, corner = {VIEW_W/2,VIEW_H/2+32};
        CHECK(pick((Vector2){VIEW_W/2,VIEW_H/2}) == first->id && pick(joint) == first->id);
        next->at = facing ? (Cell){-1,0} : (Cell){0,-1};
        next->placed = true;
        for (int turn = 0; turn < 2; ++turn) {
            next->facing = facing^turn;
            HomeView view = scene_homes(&game,&art);
            CHECK(view.count == 2 && view.items[0].pennant == first);
            Rectangle a = view.items[0].box, b = view.items[1].box;
            CHECK(b.x-a.x == (turn ? 0 : dx) && b.y-a.y == 16);
            free_home_view(view);
            Vector2 end = turn ? corner : (Vector2){joint.x+dx,joint.y+16};
            CHECK(pick(joint) == next->id && pick(end) == next->id);
        }
        game.tool = PLACE;
        game.pennant_moving = next->id;
        CHECK(pick(joint) == first->id && !pick(corner));
        game.tool = BROWSE;
        game.pennant_moving = 0;
        next->placed = false;
        next->at = (Cell){0};
        CHECK(pick(joint) == first->id && !pick(corner));
    }
    // Both corners of a 3x5 grill tie its center depth. The front length
    // should cover the shop, the rear one should disappear behind its sign.
    for (int facing = 0; facing < 2; ++facing) {
        City *block = game.city = city_import(&game.day,42);
        CHECK(block);
        CityBranch grill = {.at={12,12},.station=GRILL,.number=3,.facing=facing};
        block->branches = &grill;
        block->branch_count = 1;
        block->pennants = pair;
        block->pennant_count = 2;
        game.camera.center = project(13,14);
        next->placed = true;
        first->at = facing ? (Cell){12,15} : (Cell){15,12};
        next->at = facing ? (Cell){16,11} : (Cell){11,16};
        for (int later = 0; later < 2; ++later) {
            grill.id = later ? CITY_DYNAMIC+3 : CITY_DYNAMIC;
            next->id = CITY_DYNAMIC+1;
            first->id = CITY_DYNAMIC+2;
            city_occupy(block,branch_object(&grill),oriented(footprints[KRUSTY_KRAB],facing),grill.id);
            HomeView tied = scene_homes(&game,&art);
            CHECK(tied.count == 3 && tied.items[1].branch == &grill);
            CHECK(tied.items[0].depth == tied.items[1].depth && tied.items[1].depth == tied.items[2].depth);
            CHECK(tied.items[0].pennant == next && before_lot(tied.items[0],tied.items[1].depth));
            CHECK(tied.items[2].pennant == first && !before_lot(tied.items[2],tied.items[1].depth));
            free_home_view(tied);
        }
        block->branches = NULL;
        block->pennants = NULL;
        city_free(block);
    }
    game.city = saved;
    art.masks[kind] = (Image){0};
    art.objects[kind] = (Texture2D){0};
    UnloadImage(mask);
}

// Place the older grills on owned lots clear of the north-south road.
static Cell grill_lot(const City *city)
{
    for (int y = 20; y < TOWN_SIZE; ++y)
        for (int x = DAY_EDGE; x < TOWN_SIZE; ++x) {
            Cell at = {x,y};
            if (city_dynamic_site(city,&game.town,at,footprints[KRUSTY_KRAB],0,false) == PLACE_OK) return at;
        }
    CHECK(false);
    return (Cell){0};
}

// This synthetic fixture bypasses purchases. Check the entire footprint
// before writing into the parcel index, including after a turn or move.
static void occupy_grill(City *city, const CityBranch *b)
{
    Footprint fp = oriented(footprints[KRUSTY_KRAB],b->facing);
    CHECK(city_dynamic_site(city,&game.town,b->at,fp,0,false) == PLACE_OK);
    city_occupy(city,branch_object(b),fp,b->id);
}

static Action helper_button(const CityBranch *b, int command)
{
    restaurant_select(&game,b->id);
    CHECK(game.panel == RESTAURANT_PANEL && game.branch_selected == b->id);
    game.pointer = (Vector2){650,520};
    Action button = menus(&game,&art,false);
    CHECK(button.type == ACT_BRANCH_BUILDER && button.value == command);
    return button;
}

// With the panel open the other resident stands still. A blocked street
// must not keep Patrick pacing, even if a single sidestep is always possible.
static void builder_detours(int target)
{
    const Cell starts[] = {{7,9},{8,9},{8,9},{8,10},{-1,9}};
    const Cell neighbors[] = {{8,12},{8,11},{8,12},{8,12},{0,12}};
    game.panel = RESTAURANT_PANEL;
    for (int i = 0; i < 5; ++i) {
        game.neighbors[KRABS] = neighbors[i];
        game.neighbors[PATRICK] = starts[i];
        game.day.builder = -target;
        walk_reset(&game);
        Walker *w = &game.walkers[PATRICK];
        bool transfer = false;
        int ticks = 0;
        while (game.day.builder < 0 && ticks < 2*TRIP_LIMIT) {
            walk_step(&game,1);
            transfer |= w->teleport;
            ++ticks;
        }
        CHECK(game.day.builder == target && w->build_site == target && w->cell.x < 0);
        if (i < 4) CHECK(transfer);
        else CHECK(!transfer && ticks > TRIP_LIMIT); // Long, walkable route.
    }
    game.day.builder = 0;
    game.panel = NO_PANEL;
}

// Two sites in the same chain, on opposite sides of the original map edge.
// Both the signed walk and the on-site pose must resolve the newest address.
static void builder(int number)
{
    game = (Game){.mode=STORY,.walk_seed=145,.drag_food=-1,.moving=-1};
    day_init(&game.day);
    game.day.kitchen.coins = 10000;
    City *city = game.city = city_import(&game.day,42);
    CHECK(city && city_attach(city,&game.day));
    CityQuote q;
    for (int x = 0; x >= -1; --x)
        CHECK(city_quote(city,(Cell){x,1},&q) && city_purchase(city,q));
    // Leave room for the older grills behind the two sites.
    if (number >= 9) CHECK(city_quote(city,(Cell){3,2},&q) && city_purchase(city,q));
    if (number >= 12) CHECK(city_quote(city,(Cell){3,3},&q) && city_purchase(city,q));
    if (number >= 13) CHECK(city_quote(city,(Cell){3,4},&q) && city_purchase(city,q));
    for (int y = 9; y < 18; ++y)
        for (int x = -9; x < 0; ++x)
            if (city_obstacle(city,(Cell){x,y})) CHECK(city_clear(city,(Cell){x,y},0));
    game.day.lots[PATRICK_LOT] = (Cell){1,10};
    CHECK(day_town(&game.day,&game.town) && city_sync_story(city,&game.town));
    CityBranch grills[BRANCH_LIMIT-1];
    for (int i = 0; i < number-1; ++i) {
        grills[i] = (CityBranch){.id=CITY_DYNAMIC+i,.station=GRILL,.number=i+2,.slots=branch_slots(GRILL)};
        for (int j = 0; j < BRANCH_JOB_COUNT; ++j) grills[i].jobs[j].food = -1;
    }
    CityBranch *other = &grills[number-3], *site = &grills[number-2];
    other->at = (Cell){4,10};
    site->at = (Cell){-7,10};
    site->facing = 2;
    other->construction = site->construction = 500;
    city->branches = grills;
    city->branch_count = city->branch_capacity = number-1;
    for (int i = 0; i < number-1; ++i) {
        if (!grills[i].construction) grills[i].at = grill_lot(city);
        occupy_grill(city,&grills[i]);
        if (grills[i].construction) branch_site_set(&game.day.branch_sites,GRILL,grills[i].number,true);
    }
    if (number == 3) builder_detours(branch_target(GRILL,number));
    game.neighbors[KRABS] = (Cell){26,26};
    game.neighbors[PATRICK] = (Cell){1,15};
    int target = branch_target(GRILL,number);
    CHECK(target && branch_builder_number(-target) == number && branch_builder_station(target) == GRILL);
    walk_reset(&game);
    Walker *w = &game.walkers[PATRICK];
    // Keep both commands from the previous address. Neither should apply
    // after switching sites, even when the button shows the same operation.
    int prior = branch_target(GRILL,other->number);
    Action old_send = helper_button(other,prior);
    editor_action(&game,old_send);
    CHECK(game.day.builder == -prior);
    Action old_recall = helper_button(other,-prior);
    editor_action(&game,old_recall);
    CHECK(!game.day.builder);
    Action send = helper_button(site,target);
    editor_action(&game,old_send);
    CHECK(!game.day.builder && game.panel == RESTAURANT_PANEL);
    editor_action(&game,send);
    CHECK(game.day.builder == -target && game.panel == NO_PANEL);
    walk_step(&game,1);
    CHECK(w->build_site == -target && w->build_mark.x < 0);
    Action recall = helper_button(site,-target);
    editor_action(&game,old_recall);
    CHECK(game.day.builder == -target && game.panel == RESTAURANT_PANEL);
    editor_action(&game,recall);
    walk_step(&game,1);
    CHECK(!game.day.builder && !w->build_site && game.panel == NO_PANEL);
    editor_action(&game,helper_button(site,target));
    for (int i = 0; i < TRIP_LIMIT && game.day.builder < 0; ++i) walk_step(&game,1);
    CHECK(game.day.builder == target && w->build_site == target && w->cell.x < 0);
    walk_reset(&game);
    CHECK(w->build_site == target && w->cell.x < 0 && !city_at(city,w->cell));
    // Replan after the assigned site turns and moves east within the same parcel.
    Cell old = w->cell;
    city_occupy(city,branch_object(site),footprints[KRUSTY_KRAB],0);
    site->at = (Cell){-6,13};
    site->facing = 1;
    occupy_grill(city,site);
    game.day.builder = -target;
    walk_layout_changed(&game,KRUSTY_KRAB);
    for (int i = 0; i < TRIP_LIMIT && game.day.builder < 0; ++i) walk_step(&game,1);
    CHECK(w->build_site == target && w->cell.x < 0 && w->cell.x > old.x && !city_at(city,w->cell));
    CHECK(site_eta(&game,site->construction,target) == 250);
    game.fast = true;
    CHECK(site_eta(&game,site->construction,target) == 13);
    CHECK(site_eta(&game,other->construction,branch_target(GRILL,other->number)) == 25);
    CHECK(branch_skip_cost(site) == 1 && branch_skip_cost(other) == 1);
    game.fast = false;
    CHECK(!city_branches_step(city,10,false));
    CHECK(other->construction == 490 && site->construction == 480);
    CHECK(city_branches_step(city,240,false));
    CHECK(other->construction == 250 && !site->construction && !site->opening && !game.day.builder);
    CHECK(branch_sites_equal(game.day.branch_sites,branch_site_bit(GRILL,other->number)));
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
    load_digits();
    Image sheet = LoadImage("assets/desktop/rear-views.png");
    CHECK(sheet.data);
    const struct { Station station; int rear, food; } shops[] = {
        {OVEN,10,BUN},{FRUIT,15,APPLE},{JUICER,13,APPLE_JUICE},{FREEZER,14,SEA_SALT},
        {FLORIST,12,BOUQUET},{PERFUMERY,-1,CAPSIZE},{SHAKE_BAR,-1,KELP_SHAKE},{GRILL,8,PATTY}
    };
    CHECK((int)BRANCH_LIMIT > LAST_STEP && sizeof shops/sizeof *shops == 8);
    for (int number = 2; number <= BRANCH_LIMIT; number = number == LAST_STEP ? BRANCH_LIMIT : number+1) {
        shop.number = number;
        for (size_t i = 0; i < sizeof shops/sizeof *shops; ++i) {
            Station station = shops[i].station;
            if (station != GRILL || number > 2) badges(station,shops[i].rear,sheet,shops[i].food);
            turns(station);
            overlays(station);
        }
        overlap();
    }
    neighboring_rents();
    crowded_rents();
    UnloadImage(sheet);
    UnloadFontData(art.title.glyphs,art.title.glyphCount);
    MemFree(art.title.recs);
    art.title = (Font){0};
    pennants();
    for (int number = 3; number <= LAST_STEP; ++number) builder(number);
    return 0;
}
