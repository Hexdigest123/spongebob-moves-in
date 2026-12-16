/* HEX-29 headless picking: the frontmost opaque pixel wins, transparent pixels
 * click through, results follow pan and zoom, and foliage is never picked
 * as a building. HEX-97 tests Story scenery separately with synthetic masks.
 *
 * Expected results come from pick_object itself, applied to one object at a
 * time, so the test does not restate the sprite layout math. Sample points are
 * fixed in cell space and mapped with cell_screen, so they stay attached to
 * the same sprite pixels under any camera. */
#include "render/scenery.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

// Insertion order differs from depth order on purpose.
enum { FRONT, REEF_INDEX, BACK, OBJECTS };
static const Object objects[OBJECTS] = {
    [FRONT] = { MOAI, 12, 11 },      // 2x2, depth 24: in front of BACK.
    [REEF_INDEX] = { REEF, 14, 11 }, // Foliage, depth 25: drawn over FRONT.
    [BACK] = { PINEAPPLE, 10, 10 },  // 2x2, depth 21.
};

enum { SAMPLES = 91 }; // Cell-space grid from 6 to 15 in steps of 0.1.
static Game world, alone;
static Art art, bare;  // bare has no masks, so it picks whole sprite rectangles.
static int baseline[SAMPLES][SAMPLES];

static Image mask(unsigned char *pixels, int w, int h, const char *rows)
{
    for (int i = 0; i < w * h; i++) {
        memset(pixels + i * 4, 255, 3);
        pixels[i * 4 + 3] = rows[i] == '#' ? 255 : 0;
    }
    return (Image){ pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
}

static Vector2 sample(TownCamera camera, int ix, int iy)
{
    // Odd offsets keep samples off mask cell boundaries.
    return cell_screen(camera, 6.0137f + 0.1f * (float)ix, 6.0291f + 0.1f * (float)iy);
}

/* Whether obj alone in the town would be picked at point. */
static bool hits(const Art *a, TownCamera camera, Object obj, Vector2 point)
{
    alone.camera = camera;
    alone.town.objects[0] = obj;
    alone.town.count = 1;
    return pick_object(&alone, a, point) == 0;
}

static void setup(void)
{
    static unsigned char front_px[16 * 4], back_px[16 * 4], solid_px[4];
    // FRONT's upper left overlaps BACK's lower right.
    art.masks[MOAI] = mask(front_px, 4, 4, "#..#" "#..#" "####" "####");
    art.masks[PINEAPPLE] = mask(back_px, 4, 4, "####" "####" "###." "##..");
    art.masks[REEF] = mask(solid_px, 1, 1, "#"); // Fully opaque, still not pickable.

    camera_home(&world.camera);
    for (int i = 0; i < OBJECTS; i++) CHECK(town_place(&world.town, footprints, objects[i], -1));
    CHECK(world.town.count == OBJECTS);
}

static void test_overlap(void)
{
    const TownCamera camera = world.camera;
    Rectangle box = object_box(&world,&art,objects[BACK],false);
    Vector2 corner = {box.x+box.width*.1f,box.y+box.height*.9f};
    CHECK(hits(&art,camera,objects[BACK],corner));
    alone.town.flipped[0] = true;
    CHECK(pick_object(&alone,&art,corner) == -1);
    corner.x += .8f*box.width;
    CHECK(pick_object(&alone,&art,corner) == 0);
    // Rear art has its own silhouette, mirrored only on the fourth turn.
    unsigned char rear[8];
    art.rear_masks[PINEAPPLE] = mask(rear,2,1,".#");
    alone.town.flipped[0] = 2;
    CHECK(pick_object(&alone,&art,corner) == 0);
    alone.town.flipped[0] = 3;
    CHECK(pick_object(&alone,&art,corner) == -1);
    corner.x -= .8f*box.width;
    CHECK(pick_object(&alone,&art,corner) == 0);
    art.rear_masks[PINEAPPLE] = (Image){0};
    alone.town.flipped[0] = false;
    int over_back = 0, through = 0, empty = 0;
    for (int iy = 0; iy < SAMPLES; iy++)
        for (int ix = 0; ix < SAMPLES; ix++) {
            const Vector2 p = sample(camera, ix, iy);
            const bool front = hits(&art, camera, objects[FRONT], p);
            const bool back = hits(&art, camera, objects[BACK], p);
            const bool front_box = hits(&bare, camera, objects[FRONT], p);
            const bool back_box = hits(&bare, camera, objects[BACK], p);
            CHECK(!hits(&art, camera, objects[REEF_INDEX], p));

            const int got = pick_object(&world, &art, p);
            CHECK(got == (front ? FRONT : back ? BACK : -1));
            baseline[iy][ix] = got;

            over_back += front && back;                        // Both opaque: front wins.
            through += front_box && !front && back;            // Clear front pixel: click through.
            empty += front_box && back_box && !front && !back; // Both clear: nothing.
        }
    CHECK(over_back > 0 && through > 0 && empty > 0);
}

static void test_foliage(void)
{
    const TownCamera camera = world.camera;
    // A ground point lies inside its own sprite, so these clicks land on the reef.
    const Vector2 reef = cell_screen(camera, 14.0f, 11.0f);
    CHECK(!hits(&art, camera, objects[REEF_INDEX], reef));
    CHECK(!hits(&bare, camera, objects[REEF_INDEX], reef));
    // FRONT's ground point is under the reef and on an opaque FRONT pixel.
    CHECK(pick_object(&world, &art, cell_screen(camera, 12.5f, 11.5f)) == FRONT);

    // Removing the reef changes nothing anywhere.
    static Game without;
    without = world;
    CHECK(town_remove(&without.town, REEF_INDEX));
    for (int iy = 0; iy < SAMPLES; iy++)
        for (int ix = 0; ix < SAMPLES; ix++) {
            const int got = pick_object(&without, &art, sample(camera, ix, iy));
            const int expected = baseline[iy][ix];
            CHECK(got == (expected == BACK ? BACK - 1 : expected)); // BACK shifted down one index.
        }
}

static void check_camera(TownCamera camera, TownCamera before)
{
    static Game moved;
    moved = world;
    moved.camera = camera;
    int stale = 0;
    for (int iy = 0; iy < SAMPLES; iy++)
        for (int ix = 0; ix < SAMPLES; ix++) {
            CHECK(pick_object(&moved, &art, sample(camera, ix, iy)) == baseline[iy][ix]);
            stale += pick_object(&moved, &art, sample(before, ix, iy)) != baseline[iy][ix];
        }
    CHECK(stale > 0); // The old screen positions now pick different results.
}

static void test_camera(void)
{
    const TownCamera home = world.camera;
    TownCamera camera = home;
    camera_pan(&camera, (Vector2){ -83.25f, 41.5f });
    check_camera(camera, home);

    TownCamera before = camera;
    camera_zoom(&camera, 2, (Vector2){ 500.0f, 300.0f });
    CHECK(camera.zoom == ZOOM_HOME + 2);
    check_camera(camera, before);

    before = camera;
    camera_zoom(&camera, ZOOM_MIN - ZOOM_MAX, cell_screen(camera, 12.5f, 11.5f));
    CHECK(camera.zoom == ZOOM_MIN);
    check_camera(camera, before);

    before = camera;
    camera_zoom(&camera, ZOOM_MAX, (Vector2){ 900.0f, 200.0f });
    camera_pan(&camera, (Vector2){ 120.0f, -64.0f });
    CHECK(camera.zoom == ZOOM_MAX);
    check_camera(camera, before);
}

static Vector2 pixel(Rectangle box, float u, float v)
{
    return (Vector2){box.x + u * box.width, box.y + v * box.height};
}

static void check_plots(const Game *g, const Art *a)
{
    CHECK(g->town.objects[2].kind == SEED_SHOP);
    CHECK(pick_object(g, a, cell_screen(g->camera, 21, 15)) == 2);
    for (int i = 3; i < DAY_OPENING; ++i) {
        Object plot = g->town.objects[i];
        CHECK(plot.kind == GARDEN);
        CHECK(pick_object(g, a, cell_screen(g->camera, plot.x, plot.y)) == i);
    }
}

static void check_grill(Game *g, const Art *a, Cell origin, bool flipped)
{
    Object o = g->town.objects[0];
    CHECK(o.kind == KRUSTY_KRAB && o.x == origin.x && o.y == origin.y);
    CHECK(g->town.flipped[0] == flipped);
    int w = flipped ? 5 : 3, h = flipped ? 3 : 5;
    for (int y = -1; y <= h; ++y)
        for (int x = -1; x <= w; ++x) {
            Cell c = {origin.x + x, origin.y + y};
            bool inside = x >= 0 && x < w && y >= 0 && y < h;
            CHECK((town_at(&g->town, footprints, c) == 0) == inside);
            if (inside)
                CHECK(day_check(&g->day, &g->town, (Object){GARDEN,c.x,c.y}, -1) == PLACE_OCCUPIED);
        }

    Rectangle box = object_box(g, a, o, flipped);
    Vector2 center = cell_screen(g->camera, o.x + w/2, o.y + h/2);
    Vector2 anchor = pixel(box, .5f, .72f);
    CHECK(fabsf(anchor.x-center.x) < .01f && fabsf(anchor.y-center.y) < .01f);
    // The sign is opaque; the corresponding sky on the other side is clear.
    CHECK(pick_object(g, a, pixel(box, flipped ? .9f : .1f, .15f)) == 0);
    CHECK(pick_object(g, a, pixel(box, flipped ? .1f : .9f, .15f)) != 0);

    // Restore an indoor worker at the live door and compare to the source frame.
    walk_reset(g);
    Vector2 pos = g->walkers[KRABS].position;
    Vector2 door = cell_screen(g->camera, pos.x, pos.y);
    Vector2 expected = pixel(box, (flipped ? 231 : 451)/682.f, 434/546.f);
    CHECK(fabsf(door.x-expected.x) < .01f && fabsf(door.y-expected.y) < .01f);
    CHECK(pick_object(g, a, door) == 0);
}

static void test_stations(void)
{
    static Game g;
    static Art a;
    // Use staged CPU masks and actual frame proportions without a GPU context.
    const int kinds[] = {KRUSTY_KRAB, SEED_SHOP, GARDEN};
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; ++i) {
        int k = kinds[i];
        Image image = LoadImage(TextFormat("assets/moves-in/%s", catalog[k].path));
        CHECK(image.data);
        a.masks[k] = image;
        a.objects[k] = (Texture2D){.id=1, .width=image.width, .height=image.height};
    }
    g.mode = STORY;
    g.moving = -1;
    camera_home(&g.camera);
    day_init(&g.day);
    CHECK(day_town(&g.day, &g.town));
    CHECK(!day_built(&g.day, PINEAPPLE_LOT));
    check_plots(&g, &a);
    CHECK(day_build(&g.day, &g.town, (Object){PINEAPPLE,13,21}));
    CHECK(day_built(&g.day, PINEAPPLE_LOT));
    check_plots(&g, &a);
    for (int i = 0; i < START_PLOTS; ++i)
        CHECK(day_start(&g.day, job_slot(FARM,i), LETTUCE));
    check_plots(&g, &a);
    CHECK(day_step(&g.day, recipes[LETTUCE].seconds * SIM_HZ));
    check_plots(&g, &a);
    for (int i = 0; i < START_PLOTS; ++i) {
        CHECK(day_collect(&g.day, job_slot(FARM,i)));
        check_plots(&g, &a);
    }

    CHECK(day_work_start(&g.day, KRABS));
    CHECK(day_work_enter(&g.day, KRABS));
    Cell opening = g.day.opening[0], moved = {9,14};
    for (int expanded = 0; expanded < 2; ++expanded) {
        if (expanded) {
            g.day.lots[PATRICK_LOT] = (Cell){20,21};
            g.day.lots[SQUIDWARD_LOT] = (Cell){23,21};
            g.day.growth_orders = 150;
            CHECK(day_town(&g.day, &g.town));
            CHECK(day_slots(&g.day, GRILL) == GRILL_COUNT);
        }
        int slot = job_slot(GRILL, expanded ? GRILL_COUNT-1 : 0);
        for (int facing = 0; facing < 2; ++facing) {
            CHECK(day_move_facing(&g.day, &g.town, 0, opening, facing));
            check_grill(&g, &a, opening, facing);
            CHECK(day_start(&g.day, slot, PATTY));
            check_grill(&g, &a, opening, facing);
            CHECK(day_move(&g.day, &g.town, 0, moved));
            CHECK(g.day.kitchen.jobs[slot].ticks > 0);
            check_grill(&g, &a, moved, facing);
            CHECK(day_step(&g.day, recipes[PATTY].seconds * SIM_HZ));
            CHECK(g.day.kitchen.jobs[slot].ticks == 0);
            check_grill(&g, &a, moved, facing);
            CHECK(day_collect(&g.day, slot));
            check_grill(&g, &a, moved, facing);
        }
    }
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; ++i)
        UnloadImage(a.masks[kinds[i]]);
}

static void test_paved_clearing(const Art *a, Cell root, int part)
{
    static Game g;
    g.mode = STORY;
    g.camera = (TownCamera){project(root.x, root.y), ZOOM_HOME};
    day_init(&g.day);
    g.day.lots[PINEAPPLE_LOT] = (Cell){13,21};
    g.day.lots[BAKERY_LOT] = (Cell){21,21};
    g.day.kitchen.coins = 500;
    CHECK(day_expand(&g.day, 2));
    CHECK(day_town(&g.day, &g.town));
    CHECK(day_clear(&g.day, (Cell){10,24}, 0));
    SceneryHit original, hit;
    CHECK(scenery_piece(&g, a, root, part, &original));
    CHECK(day_start_clearing(&g.day, root, part, original.kind, NULL));
    CHECK(!day_road(&g.day, &g.town, root, true));
    Cell behind = {root.x-1, root.y-1};
    CHECK(day_road(&g.day, &g.town, behind, true));
    CHECK(day_town(&g.day, &g.town)); // Rebuild from persisted jobs and paving.
    CHECK(scenery_piece(&g, a, root, part, &hit));
    CHECK(hit.kind == original.kind && hit.mirror == original.mirror);
    CHECK(hit.box.x == original.box.x && hit.box.y == original.box.y);
    CHECK(!scenery_piece(&g, a, root, 1-part, NULL));
    Vector2 point = pixel(original.box, part ? .25f : .75f, .4f);
    CHECK(pick_scenery(&g, a, point, &hit) && hit.kind == original.kind);
    int job = day_clearing(&g.day, root, part);
    CHECK(job >= 0 && g.day.clearing[job].ticks > 0);
    CHECK(day_step(&g.day, g.day.clearing[job].ticks));
    CHECK(!day_road(&g.day, &g.town, root, true));
    CHECK(scenery_piece(&g, a, root, part, NULL));
    CHECK(day_collect_clearing(&g.day, job, NULL));
    CHECK(!scenery_piece(&g, a, root, part, NULL));
    CHECK(day_road(&g.day, &g.town, behind, false));
    CHECK(scenery_piece(&g, a, root, 1-part, NULL));
    CHECK(!scenery_piece(&g, a, root, part, NULL));
    CHECK(day_road(&g.day, &g.town, root, true));
}

static void test_scenery(void)
{
    // At the eastern end of the opening parcels a mirrored clam overlaps
    // its unmirrored sprout. Give each only a solid left half in source space.
    static Game g;
    static Art a;
    static unsigned char pixels[8], weed[8];
    Cell root = {26, 9};
    g.mode = STORY;
    day_init(&g.day);
    g.camera = (TownCamera){project(root.x, root.y), ZOOM_HOME};
    a.objects[CLAM] = a.objects[SPROUT] = (Texture2D){.id=1, .width=2, .height=2};
    a.masks[CLAM] = a.masks[SPROUT] = mask(pixels, 2, 1, "#.");
    test_paved_clearing(&a, root, 0);
    test_paved_clearing(&a, root, 1);
    SceneryHit main, sprout, hit;
    Vector2 overlap = {0};
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; zoom++) {
        g.camera.zoom = zoom;
        camera_pan(&g.camera, (Vector2){-7.5f, 4.25f});
        CHECK(scenery_piece(&g, &a, root, 0, &main));
        CHECK(scenery_piece(&g, &a, root, 1, &sprout));
        CHECK(main.kind == CLAM && main.mirror);
        CHECK(sprout.kind == SPROUT && !sprout.mirror);
        CHECK(!pick_scenery(&g, &a, pixel(main.box, .25f, .4f), &hit));
        CHECK(pick_scenery(&g, &a, pixel(main.box, .75f, .4f), &hit));
        CHECK(hit.cell.x == root.x && hit.cell.y == root.y && hit.part == 0);
        overlap = pixel(sprout.box, .25f, .5f);
        CHECK(pick_scenery(&g, &a, overlap, &hit));
        CHECK(hit.cell.x == root.x && hit.cell.y == root.y && hit.part == 1);
        CHECK(!pick_scenery(&g, &a, pixel(sprout.box, .85f, .5f), &hit));
    }

    CHECK(day_clear(&g.day, root, 1));
    CHECK(!scenery_piece(&g, &a, root, 1, &hit));
    CHECK(pick_scenery(&g, &a, overlap, &hit) && hit.kind == CLAM);
    day_init(&g.day);
    CHECK(day_clear(&g.day, root, 0));
    CHECK(!scenery_piece(&g, &a, root, 0, &hit));
    CHECK(scenery_piece(&g, &a, root, 1, &hit));
    CHECK(hit.box.x == sprout.box.x && hit.box.y == sprout.box.y);
    CHECK(pick_scenery(&g, &a, overlap, &hit) && hit.part == 1);
    CHECK(day_clear(&g.day, root, 1));
    CHECK(!pick_scenery(&g, &a, overlap, &hit));
    day_init(&g.day);

    // A tall unowned weed at (28,10) reaches across the parcel boundary.
    a.objects[AQUA_WEED] = (Texture2D){.id=1, .width=1, .height=3};
    a.masks[AQUA_WEED] = mask(weed, 2, 1, "##");
    Vector2 edge = pixel(main.box, .95f, .7f);
    CHECK(!scenery_piece(&g, &a, (Cell){28,10}, 0, &hit));
    CHECK(!pick_scenery(&g, &a, edge, &hit));
    mask(weed, 2, 1, "#."); // Transparent side of the mirrored weed.
    CHECK(pick_scenery(&g, &a, edge, &hit) && hit.kind == CLAM);

    CHECK(!scenery_piece(&g, &a, root, -1, &hit));
    CHECK(!scenery_piece(&g, &a, root, 2, &hit));
    CHECK(!scenery_piece(&g, &a, (Cell){-1,9}, 0, &hit));
    CHECK(!scenery_piece(&g, &a, (Cell){10,24}, 1, &hit)); // Solitary clam.
    CHECK(town_path(&g.town, footprints, root, true));
    CHECK(!scenery_piece(&g, &a, root, 1, &hit));
    CHECK(!pick_scenery(&g, &a, overlap, &hit));
    CHECK(town_path(&g.town, footprints, root, false));
    g.town.paths[root.y-1][root.x-1] = true; // Main would cover this road.
    CHECK(!scenery_piece(&g, &a, root, 0, &hit));
    CHECK(!scenery_piece(&g, &a, root, 1, &hit));
    g.town.paths[root.y-1][root.x-1] = false;
    CHECK(town_place(&g.town, footprints, (Object){PINEAPPLE,25,9}, -1));
    CHECK(!scenery_piece(&g, &a, root, 0, &hit));
    CHECK(!pick_scenery(&g, &a, overlap, &hit));
    CHECK(town_remove(&g.town, 0));
    CHECK(pick_scenery(&g, &a, overlap, &hit));
    g.mode = SANDBOX;
    CHECK(!scenery_piece(&g, &a, root, 0, &hit));
    CHECK(!pick_scenery(&g, &a, overlap, &hit));
}

int main(void)
{
    setup();
    test_overlap();
    test_foliage();
    test_camera();
    test_stations();
    test_scenery();
    puts("picking_test: ok");
    return EXIT_SUCCESS;
}
