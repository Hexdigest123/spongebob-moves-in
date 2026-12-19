#include "render/view.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static bool near_point(Vector2 point, float x, float y)
{
    return fabsf(point.x - x) < 0.001f && fabsf(point.y - y) < 0.001f;
}

static bool is_cell(Cell cell, int x, int y)
{
    return cell.x == x && cell.y == y;
}

static void test_viewport(void)
{
    Viewport wide = viewport_fit(2000, 900);
    CHECK(wide.scale == 1.25f && wide.x == 200 && wide.y == 0);
    CHECK(near_point(viewport_pointer(wide, (Vector2){1000, 450}), 640, 360));
    CHECK(in_view(viewport_pointer(wide, (Vector2){199, 100})));
    CHECK(in_view(viewport_pointer(wide, (Vector2){200, 0})));
    CHECK(in_view(viewport_pointer(wide, (Vector2){1800, 100})));
    CHECK(in_view(viewport_pointer(wide, (Vector2){0, 100})));
    CHECK(!in_view(viewport_pointer(wide, (Vector2){-1, 100})));
    CHECK(!in_view(viewport_pointer(wide, (Vector2){2000, 100})));

    Viewport tall = viewport_fit(960, 701);
    CHECK(tall.scale == 0.75f && tall.x == 0 && tall.y == 80.5f);
    CHECK(in_view(viewport_pointer(tall, (Vector2){480, 80})));
    CHECK(in_view(viewport_pointer(tall, (Vector2){959, 620})));
    CHECK(in_view(viewport_pointer(tall, (Vector2){480, 620.5f})));
    CHECK(in_view(viewport_pointer(tall, (Vector2){480, 0})));
    CHECK(!in_view(viewport_pointer(tall, (Vector2){480, -1})));
    CHECK(in_view(viewport_pointer(tall, (Vector2){480, 700})));
    // At 0.75x the exact lower edge is a repeating fraction in design units.
    Rectangle bounds = view_bounds();
    CHECK(!in_view((Vector2){640,bounds.y+bounds.height}));
    CHECK(!in_view(viewport_pointer(tall, (Vector2){480, 701})));

    // Outside the 32:9 and 4:3 limits, margins are still non-interactive.
    wide = viewport_fit(3000,720);
    CHECK(!in_view(viewport_pointer(wide,(Vector2){219,100})));
    CHECK(in_view(viewport_pointer(wide,(Vector2){220,100})));
    CHECK(in_view(viewport_pointer(wide,(Vector2){2779,100})));
    CHECK(!in_view(viewport_pointer(wide,(Vector2){2780,100})));
    tall = viewport_fit(1280,1200);
    CHECK(!in_view(viewport_pointer(tall,(Vector2){640,119})));
    CHECK(in_view(viewport_pointer(tall,(Vector2){640,120})));
    CHECK(in_view(viewport_pointer(tall,(Vector2){640,1079})));
    CHECK(!in_view(viewport_pointer(tall,(Vector2){640,1080})));
    CHECK(!in_view(viewport_pointer(viewport_fit(0, 0), (Vector2){0, 0})));
    TownCamera camera;
    camera_home(&camera);
    const int sizes[][2] = {{2560,1440}, {3840,2160}, {3440,1440}, {5120,1440},
                             {1920,1200}, {1024,768}, {1366,768}, {1280,720}};
    for (unsigned i = 0; i < sizeof sizes/sizeof *sizes; ++i) {
        int w = sizes[i][0], h = sizes[i][1];
        Viewport v = viewport_fit(w,h);
        if (i < 2) CHECK(v.scale == i+2 && v.x == 0 && v.y == 0);
        CHECK(near_point(viewport_pointer(v,(Vector2){w*.5f,h*.5f}),640,360));
        CHECK(in_view(viewport_pointer(v,(Vector2){w-1,h-1})));
        CHECK(in_view(viewport_pointer(v,(Vector2){0,0})));
        CHECK(!in_view(viewport_pointer(v,(Vector2){w,h-1})));
        CHECK(!in_view(viewport_pointer(v,(Vector2){w-1,h})));
        CHECK(!in_view((Vector2){-1,-1})); // sentinel for a UI gesture
        for (int x = 5; x <= 15; x += 10) {
            Vector2 cell = cell_screen(camera,x,28);
            Vector2 mouse = {v.x + cell.x*v.scale, v.y + cell.y*v.scale};
            Vector2 point = viewport_pointer(v,mouse);
            CHECK(in_view(point) == (x == 15 || w == 3440 || w == 5120));
            if (in_view(point)) CHECK(is_cell(screen_cell(camera,point),x,28));
        }
    }
}

static void test_projection(void)
{
    TownCamera camera;
    camera_home(&camera);
    CHECK(camera.zoom == 2 && near_point(camera.center, 0, 560));
    CHECK(near_point(project(1, 0), 32, 16));
    CHECK(near_point(project(0, 1), -32, 16));
    CHECK(near_point(cell_screen(camera, 17.5f, 17.5f), 640, 360));
    CHECK(near_point(cell_screen(camera, 18, 17), 672, 360));

    // Two sloping edges of (17,17), then the vertex shared by four cells.
    CHECK(is_cell(screen_cell(camera, (Vector2){655, 352}), 17, 17));
    CHECK(is_cell(screen_cell(camera, (Vector2){656, 352}), 18, 17));
    CHECK(is_cell(screen_cell(camera, (Vector2){624, 352}), 17, 18));
    CHECK(is_cell(screen_cell(camera, (Vector2){640, 360}), 18, 18));
    CHECK(is_cell(screen_cell(camera, cell_screen(camera, -0.5f, 3)), 0, 3));
    CHECK(is_cell(screen_cell(camera, cell_screen(camera, -0.51f, 3)), -1, 3));

    const float scales[] = {0.625f, 0.8f, 1, 1.25f, 1.5f, 2};
    camera_pan(&camera, (Vector2){53.5f, -39});
    for (int level = ZOOM_MIN; level <= ZOOM_MAX; ++level) {
        CHECK(zoom_scale(level) == scales[level]);
        camera_zoom(&camera, level - camera.zoom, (Vector2){640, 360});
        for (int y = 0; y < TOWN_SIZE; ++y) {
            for (int x = 0; x < TOWN_SIZE; ++x) {
                Vector2 point = cell_screen(camera, x, y);
                CHECK(is_cell(screen_cell(camera, point), x, y));
            }
        }
    }
}

static void shared_edges(void)
{
    // The untrimmed 128px sand crop covers one diamond at every zoom.
    // Check an entire 3x3 patch at fractional pan, including four-way tips.
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        TownCamera c = {{.35f,544.2f},z};
        for (int y = 16; y <= 18; ++y)
            for (int x = 16; x <= 18; ++x) {
                for (int n = -4; n <= 4; ++n) {
                    float u = n*.125f;
                    int next = n == 4;
                    Vector2 right = cell_screen(c,x+.5f,y+u);
                    Vector2 left = cell_screen(c,x+u,y+.5f);
                    CHECK(is_cell(screen_cell(c,right),x+1,y+next));
                    CHECK(is_cell(screen_cell(c,left),x+next,y+1));
                    if (n == -4 || n == 4) continue;
                    right.x -= .1f;
                    left.x += .1f;
                    CHECK(is_cell(screen_cell(c,right),x,y));
                    CHECK(is_cell(screen_cell(c,left),x,y));
                    right.x += .2f;
                    left.x -= .2f;
                    CHECK(is_cell(screen_cell(c,right),x+1,y));
                    CHECK(is_cell(screen_cell(c,left),x,y+1));
                }
            }
    }
}

static void test_camera(void)
{
    TownCamera camera;
    camera_home(&camera);
    Vector2 anchor = cell_screen(camera, 20.25f, 12.75f);
    camera_zoom(&camera, INT_MAX, anchor);
    CHECK(camera.zoom == ZOOM_MAX);
    CHECK(near_point(cell_screen(camera, 20.25f, 12.75f), anchor.x, anchor.y));
    camera_zoom(&camera, 1, (Vector2){0, 0});
    CHECK(near_point(cell_screen(camera, 20.25f, 12.75f), anchor.x, anchor.y));
    camera_zoom(&camera, INT_MIN, anchor);
    CHECK(camera.zoom == ZOOM_MIN);
    CHECK(near_point(cell_screen(camera, 20.25f, 12.75f), anchor.x, anchor.y));
    camera_pan(&camera, (Vector2){37, -24});
    CHECK(near_point(cell_screen(camera, 20.25f, 12.75f), anchor.x + 37, anchor.y - 24));

    camera_home(&camera);
    camera_pan(&camera, project(-100, 0));
    CHECK(near_point(cell_screen(camera, 34, 17.5f), 640, 360));
    camera_pan(&camera, (Vector2){10000, 0});
    CHECK(near_point(cell_screen(camera, 1, 34), 640, 360));
    camera_pan(&camera, (Vector2){-10000, 0});
    CHECK(near_point(cell_screen(camera, 34, 1), 640, 360));
    camera_pan(&camera, (Vector2){0, -10000});
    CHECK(near_point(cell_screen(camera, 34, 34), 640, 360));
    camera_pan(&camera, (Vector2){0, 10000});
    CHECK(near_point(cell_screen(camera, 1, 1), 640, 360));
    camera_zoom(&camera, 1, (Vector2){640, 0});
    CHECK(near_point(cell_screen(camera, 1, 1), 640, 360));
}

static void test_city_camera(void)
{
    viewport_fit(2400,900);
    const Cell origins[] = {{-1,-1},{0,0},{35,36},{-18000000,18000001},
                            {INT_MAX-128,INT_MIN+128},{INT_MIN+128,INT_MAX-128}};
    for (size_t i = 0; i < sizeof origins/sizeof *origins; ++i) {
        int x = origins[i].x, y = origins[i].y;
        CityCamera camera = {x+.125,y-.25,ZOOM_HOME};
        Cell picked;
        Vector2 anchor = city_screen(camera,x-2,y+5);
        for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
            city_zoom(&camera,z-camera.zoom,anchor);
            CHECK(near_point(city_screen(camera,x-2,y+5),anchor.x,anchor.y));
            for (int j = -4; j <= 4; ++j) {
                CHECK(city_pick(camera,city_screen(camera,x+j,y-j),&picked));
                CHECK(is_cell(picked,x+j,y-j));
            }
            CHECK(city_pick(camera,city_screen(camera,x+.5,y+.5),&picked));
            CHECK(is_cell(picked,x+1,y+1));
        }
        city_pan(&camera,(Vector2){-49,70});
        CHECK(near_point(city_screen(camera,x-2,y+5),anchor.x-49,anchor.y+70));
        city_zoom(&camera,INT_MIN,(Vector2){-119,107});
        CHECK(camera.zoom == ZOOM_MIN);
        CHECK(city_pick(camera,city_screen(camera,x,y),&picked) && is_cell(picked,x,y));
    }
    Cell picked = {7,8};
    CityCamera edge = {INT_MIN,INT_MAX,ZOOM_HOME};
    CHECK(!city_pick(edge,(Vector2){100,360},&picked) && is_cell(picked,7,8));
    CHECK(!city_pick(edge,(Vector2){NAN,0},&picked));
    CHECK(city_pick(edge,(Vector2){640,360},&picked) && is_cell(picked,INT_MIN,INT_MAX));
    viewport_fit(VIEW_W,VIEW_H);
}

int main(void)
{
    test_viewport();
    test_projection();
    shared_edges();
    test_camera();
    test_city_camera();
    return EXIT_SUCCESS;
}
