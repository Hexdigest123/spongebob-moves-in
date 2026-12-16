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
    CHECK(!in_view(viewport_pointer(wide, (Vector2){199, 100})));
    CHECK(in_view(viewport_pointer(wide, (Vector2){200, 0})));
    CHECK(!in_view(viewport_pointer(wide, (Vector2){1800, 100})));

    Viewport tall = viewport_fit(960, 701);
    CHECK(tall.scale == 0.75f && tall.x == 0 && tall.y == 80.5f);
    CHECK(!in_view(viewport_pointer(tall, (Vector2){480, 80})));
    CHECK(in_view(viewport_pointer(tall, (Vector2){959, 620})));
    CHECK(!in_view(viewport_pointer(tall, (Vector2){480, 620.5f})));
    CHECK(!in_view(viewport_pointer(viewport_fit(0, 0), (Vector2){0, 0})));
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

int main(void)
{
    test_viewport();
    test_projection();
    test_camera();
    return EXIT_SUCCESS;
}
