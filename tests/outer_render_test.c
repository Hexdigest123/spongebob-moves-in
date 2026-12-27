/* Signed Story rendering and picking. Synthetic CPU masks, no window or audio. */
#include "editor.h"
#include "core/boardwalk.h"
#include "render/lighting.h"
#include "render/scenery.h"
#include "render/shadows.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static Viewport wide;
static Color opaque = {255,255,255,255}, clear;

static Image mask(Color *pixels, int width)
{
    return (Image){pixels,width,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
}

static void setup(void)
{
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    game.day.kitchen.coins = 100000;
    game.day.sectors = 0xffff;
    game.city = city_import(&game.day,11);
    CHECK(game.city && city_attach(game.city,&game.day));
    const Cell parcels[] = {{-1,0},{0,-1},{-1,-1},{4,0},{0,4}};
    for (size_t i = 0; i < sizeof parcels / sizeof *parcels; ++i) {
        CityQuote q;
        CHECK(city_quote(game.city,parcels[i],&q) && city_purchase(game.city,q));
        for (int n = 0; n < DAY_EDGE*DAY_EDGE; ++n) {
            Cell c = {parcels[i].x*DAY_EDGE+n%DAY_EDGE,parcels[i].y*DAY_EDGE+n/DAY_EDGE};
            if (!city_obstacle(game.city,c)) continue;
            CHECK(city_clear(game.city,c,0));
            game.day.outer_cleared = true;
        }
    }
    // The shop at (34,2) stands half on sand and half on the boardwalk.
    CHECK(city_ground(game.city,(Cell){36,2}) == GROUND_PLANKS);
    CHECK(game.day.signed_layout && day_town(&game.day,&game.town));
    for (int k = 0; k < KIND_COUNT; ++k) {
        art.objects[k] = (Texture2D){.id=k+1,.width=100,.height=100};
        art.masks[k] = art.rear_masks[k] = mask(&opaque,1);
    }
    wide = viewport_fit(5120,1440);
}

static void move(int i, Cell c, int facing)
{
    CHECK(day_move_facing(&game.day,&game.town,i,c,facing));
    CHECK(city_sync_story(game.city,&game.town));
}

// A negative origin still covers the part of its footprint on classic sand.
// Check the fast occupancy pass used for drawing and the direct root lookup.
static void buried_root(void)
{
    for (int y = 0; y < 7; ++y)
        for (int x = 0; x < 4; ++x) {
            Cell c = {x,y};
            game.camera = (TownCamera){project(x,y),ZOOM_MAX};
            SceneryHit h;
            if (!scenery_piece(&game,&art,c,0,&h)) continue;
            Vector2 point = {h.box.x+h.box.width*.5f,h.box.y+h.box.height*.5f};
            if (!pick_scenery(&game,&art,point,&h) || h.cell.x != x || h.cell.y != y) continue;
            Cell start = game.day.opening[0];
            move(0,(Cell){-1,y},1);
            CHECK(town_at(&game.town,footprints,c) == 0);
            CHECK(!scenery_piece(&game,&art,c,h.part,NULL));
            CHECK(!pick_scenery(&game,&art,point,NULL));
            move(0,start,0);
            CHECK(pick_scenery(&game,&art,point,&h) && h.cell.x == x && h.cell.y == y);
            return;
        }
    CHECK(0 && "Expected a classic root within reach of the west edge");
}

static void shops(void)
{
    const Cell origins[] = {{-8,-7},{-1,2},{2,-1},{-1,-1},{34,2},{2,34}};
    Color front[] = {opaque,clear}, rear[] = {clear,opaque};
    art.masks[KRUSTY_KRAB] = mask(front,2);
    art.rear_masks[KRUSTY_KRAB] = mask(rear,2);
    for (size_t i = 0; i < sizeof origins / sizeof *origins; ++i) {
        Cell c = origins[i];
        for (int facing = 0; facing < 4; ++facing) {
            Footprint f = oriented(footprints[KRUSTY_KRAB],facing);
            int x = c.x+f.w/2, y = c.y+f.h/2;
            for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
                game.camera = (TownCamera){project(x,y),z};
                story_pan(&game.camera,(Vector2){i%2 ? 905.25f : -905.25f,42.5f});
                Vector2 center = cell_screen(game.camera,x,y);
                CHECK(in_view(center) && (center.x < 0 || center.x > VIEW_W));
                Vector2 mouse = {center.x*wide.scale+wide.x,center.y*wide.scale+wide.y};
                game.tool = PLACE;
                game.moving = 0;
                game.preview.kind = KRUSTY_KRAB;
                game.preview_flipped = facing;
                editor_preview_at(&game,viewport_pointer(wide,mouse));
                CHECK(game.preview.x == c.x && game.preview.y == c.y && preview_result(&game) == PLACE_OK);
                Rectangle ghost = object_box(&game,&art,game.preview,facing);
                move(0,c,facing);
                game.moving = -1;
                game.tool = BROWSE;
                Object shop = game.town.objects[0];
                Rectangle box = object_box(&game,&art,shop,facing);
                CHECK(ghost.x == box.x && ghost.y == box.y && ghost.width == box.width);
                CHECK(fabsf(box.x+box.width*.5f-center.x) < .001f);
                CHECK(fabsf(box.y+box.height*catalog[shop.kind].anchor-center.y) < .001f);
                Vector2 hit = center, miss = center;
                float side = facing == 0 || facing == 3 ? -1 : 1;
                hit.x += side*.25f*box.width;
                miss.x -= side*.25f*box.width;
                CHECK(pick_object(&game,&art,hit) == 0 && pick_object(&game,&art,miss) != 0);
                Cell edge = screen_cell(game.camera,cell_screen(game.camera,c.x-.5,c.y-.5));
                CHECK(edge.x == c.x && edge.y == c.y);
            }
        }
    }
    art.masks[KRUSTY_KRAB] = art.rear_masks[KRUSTY_KRAB] = mask(&opaque,1);
}

static void order(void)
{
    // The earlier Town index is in front; the two centers share a column.
    move(0,(Cell){0,0},0);
    move(2,(Cell){-3,-3},0);
    CHECK(object_depth(&game.town,2) < 0 && object_depth(&game.town,0) > 0);
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        game.camera = (TownCamera){project(-1.25f,.125f),z};
        Vector2 p = cell_screen(game.camera,-2,-1);
        CHECK(pick_object(&game,&art,p) == 0);
        art.masks[KRUSTY_KRAB] = mask(&clear,1);
        CHECK(pick_object(&game,&art,p) == 2);
        art.masks[KRUSTY_KRAB] = mask(&opaque,1);
    }
    move(0,(Cell){12,14},0);
    move(2,(Cell){20,13},0);
}

static void lighting(void)
{
    CHECK(day_build(&game.day,&game.town,(Object){PINEAPPLE,-1,-1}));
    CHECK(city_sync_story(game.city,&game.town));
    CHECK(day_lot_index(&game.day,PINEAPPLE_LOT) == DAY_OPENING);
    CHECK(day_lot_index(&game.day,DAVE_LOT) < 0);
    CHECK(!ground_find_box(&game,FIND_CHEST).width);
    game.camera = (TownCamera){project(-.5f,-.5f),ZOOM_HOME};
    story_pan(&game.camera,(Vector2){-641,0});
    CHECK(pick_object(&game,&art,(Vector2){-1,360}) == DAY_OPENING);
    story_pan(&game.camera,(Vector2){0,-361});
    CHECK(pick_object(&game,&art,(Vector2){-1,-1}) < 0);
    game.sky_ticks = 750*SIM_HZ;
    game.tool = PLACE;
    game.pinned = true;
    game.preview_flipped = 0;
    Shadows field;
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        game.camera = (TownCamera){project(-.5f,-.5f),z};
        game.preview = (Object){TWIN_LIGHT,-2,1};
        CHECK(preview_result(&game) == PLACE_OK);
        plan_shadows(&field,&game,&art);
        CHECK(field.count == 1 && field.casts[0].kind == PINEAPPLE);
        CHECK(field.casts[0].direction.x > .95f);
        game.preview = (Object){TWIN_LIGHT,-1,-1};
        CHECK(preview_result(&game) == PLACE_OCCUPIED);
        plan_shadows(&field,&game,&art);
        CHECK(field.count == 0);
    }
    game.tool = BROWSE;
    game.pinned = false;
    CHECK(day_build(&game.day,&game.town,(Object){TWIN_LIGHT,1,-2}));
    CHECK(city_sync_story(game.city,&game.town));
    plan_shadows(&field,&game,&art);
    CHECK(field.count == 1 && field.casts[0].direction.x < -.95f);
    CHECK(day_set_light(&game.day,&game.town,game.town.count-1,5));
    plan_shadows(&field,&game,&art);
    CHECK(field.count == 0);

    // The doorway and first local outing can both be off the old grid.
    move(DAY_OPENING,(Cell){-7,-7},0);
    game.walkers[SPONGEBOB].position = (Vector2){-5,-6};
    game.camera.center = project(-5,-6);
    Rectangle body = resident_box(&game,SPONGEBOB);
    CHECK(body.x+body.width/2 == VIEW_W/2 && body.y+body.height == VIEW_H/2);
    gary_reset(&game);
    CHECK(game.gary.visible && !town_inside(game.gary.target));
    gary_step(&game);
    CHECK(game.gary.visible && city_owned(game.city,game.gary.target));
}

static void campus(void)
{
    // With a transparent building the remaining hit must come from the
    // full course, including the classic half of a signed footprint.
    game.day.lots[SCHOOL_LOT] = (Cell){-2,1};
    CHECK(day_town(&game.day,&game.town) && city_sync_story(game.city,&game.town));
    int i = day_lot_index(&game.day,SCHOOL_LOT);
    CHECK(i >= 0 && town_footprint(&game.town,footprints,i).w == CAMPUS_SIZE);
    art.masks[BOATING_SCHOOL] = art.rear_masks[BOATING_SCHOOL] = mask(&clear,1);
    for (int facing = 0; facing < 4; ++facing) {
        move(i,(Cell){-2,1},facing);
        game.camera = (TownCamera){project(.5f,3.5f),facing % 2 ? ZOOM_MIN : ZOOM_MAX};
        CHECK(depth_screen(game.camera,object_depth(&game.town,i)) == VIEW_H/2);
        CHECK(pick_object(&game,&art,cell_screen(game.camera,-2,3)) == i);
        CHECK(pick_object(&game,&art,cell_screen(game.camera,3,3)) == i);
        CHECK(pick_object(&game,&art,cell_screen(game.camera,4,3)) != i);
    }
}

static void distant(void)
{
    // Synthetic camera stress: preserve the half-cell anchor and the low
    // bits of the draw key even when the absolute origin cannot fit a float.
    const int far = -1073741824;
    game.town = (Town){.count=2,.objects={{PINEAPPLE,far,far},{PINEAPPLE,far-2,far-2}}};
    game.camera = (TownCamera){project(far,far),ZOOM_MAX};
    CHECK(object_depth(&game.town,0) == object_depth(&game.town,1)+8);
    Rectangle b = object_box(&game,&art,game.town.objects[0],0);
    CHECK(fabsf(b.y+b.height*catalog[PINEAPPLE].anchor-(VIEW_H/2+32)) < .001f);
    CHECK(pick_object(&game,&art,(Vector2){VIEW_W/2,VIEW_H/2-96}) == 0);
    Cell picked = screen_cell(game.camera,cell_screen(game.camera,far+1,far-3));
    CHECK(picked.x == far+1 && picked.y == far-3);
    game.camera.center.x = INFINITY;
    CHECK(!landscape_center(game.camera,&picked));
    CHECK(screen_cell(game.camera,(Vector2){0}).x == INT_MIN);
}

int main(void)
{
    setup();
    buried_root();
    shops();
    order();
    lighting();
    campus();
    distant();
    city_free(game.city);
    return 0;
}
