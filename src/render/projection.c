#include "render/view.h"
#include "core/day.h"

#include <math.h>

enum { HALF_TILE_W = 32, HALF_TILE_H = 16 };
static const Vector2 view_center = {VIEW_W * 0.5f, VIEW_H * 0.5f};

Viewport viewport_fit(int width, int height)
{
    if (width <= 0 || height <= 0) return (Viewport){0};
    float scale = fminf((float)width / VIEW_W, (float)height / VIEW_H);
    return (Viewport){(width - VIEW_W * scale) * 0.5f,
                      (height - VIEW_H * scale) * 0.5f, scale};
}

Vector2 viewport_pointer(Viewport viewport, Vector2 mouse)
{
    if (viewport.scale <= 0) return (Vector2){-1, -1};
    return (Vector2){(mouse.x - viewport.x) / viewport.scale,
                     (mouse.y - viewport.y) / viewport.scale};
}

bool in_view(Vector2 point)
{
    return point.x >= 0 && point.x < VIEW_W && point.y >= 0 && point.y < VIEW_H;
}

static int zoom_level(long long level)
{
    if (level < ZOOM_MIN) return ZOOM_MIN;
    if (level > ZOOM_MAX) return ZOOM_MAX;
    return (int)level;
}

float zoom_scale(int level)
{
    static const float scales[] = {0.625f, 0.8f, 1.0f, 1.25f, 1.5f, 2.0f};
    return scales[zoom_level(level)];
}

Vector2 project(float x, float y)
{
    return (Vector2){(x - y) * HALF_TILE_W, (x + y) * HALF_TILE_H};
}

static Vector2 unproject(Vector2 world)
{
    float sum = world.y / HALF_TILE_H;
    float difference = world.x / HALF_TILE_W;
    return (Vector2){(sum + difference) * 0.5f, (sum - difference) * 0.5f};
}

Vector2 cell_screen(TownCamera camera, float x, float y)
{
    Vector2 world = project(x, y);
    float scale = zoom_scale(camera.zoom);
    return (Vector2){view_center.x + (world.x - camera.center.x) * scale,
                     view_center.y + (world.y - camera.center.y) * scale};
}

Vector2 screen_grid(TownCamera camera, Vector2 point)
{
    float scale = zoom_scale(camera.zoom);
    Vector2 world = {camera.center.x + (point.x - view_center.x) / scale,
                     camera.center.y + (point.y - view_center.y) / scale};
    return unproject(world);
}

Cell screen_cell(TownCamera camera, Vector2 point)
{
    Vector2 cell = screen_grid(camera, point);
    // Shared edges belong to the higher coordinate, even outside the map.
    return (Cell){(int)floorf(cell.x + 0.5f), (int)floorf(cell.y + 0.5f)};
}

enum { SIDE = -80, NORTH = -32, SOUTH = 56 };

static int island_shift(Cell p)
{
    switch (ticki_bank(p)) {
    case TICKI_BANK_LEFT:
    case TICKI_BANK_RIGHT: return SIDE;
    case TICKI_BANK_NORTH: return NORTH;
    case TICKI_BANK_SOUTH: return SOUTH;
    default: return 0;
    }
}

TownCamera destination_site_camera(TownCamera camera, int map, Cell origin)
{
    if (map == TICKI) camera.center.y -= island_shift(origin);
    return camera;
}

static Cell footprint_origin(Vector2 p, Footprint size)
{
    return (Cell){(int)floorf(p.x+1-size.w*.5f),(int)floorf(p.y+1-size.h*.5f)};
}

Cell destination_cell(TownCamera camera, int map, Vector2 point, Footprint size)
{
    if (map != TICKI) return footprint_origin(screen_grid(camera,point),size);
    // Undo each translation, accepting only diamonds belonging to that patch.
    // Check the pointer before centering so a wide preview cannot bridge water.
    const int shifts[] = {SIDE,NORTH,SOUTH};
    for (int i = 0; i < 3; ++i) {
        TownCamera patch = camera;
        patch.center.y -= shifts[i];
        Vector2 p = screen_grid(patch,point);
        Cell tile = footprint_origin(p,(Footprint){1,1});
        if (island_shift(tile) != shifts[i]) continue;
        Cell origin = footprint_origin(p,size);
        return ticki_bank(origin) == ticki_bank(tile) ? origin : tile;
    }
    return (Cell){-1,-1};
}

void camera_home(TownCamera *camera)
{
    float middle = (TOWN_SIZE - 1) * 0.5f;
    *camera = (TownCamera){project(middle, middle), ZOOM_HOME};
}

static void clamp_center(TownCamera *camera)
{
    // The projected map is a diamond; enforce the inset in grid coordinates.
    Vector2 cell = unproject(camera->center);
    const float last = TOWN_SIZE - 2;
    if (cell.x >= 1 && cell.x <= last && cell.y >= 1 && cell.y <= last) return;
    camera->center = project(fminf(last, fmaxf(1, cell.x)),
                             fminf(last, fmaxf(1, cell.y)));
}

void camera_pan(TownCamera *camera, Vector2 screen_delta)
{
    float scale = zoom_scale(camera->zoom);
    camera->center.x -= screen_delta.x / scale;
    camera->center.y -= screen_delta.y / scale;
    clamp_center(camera);
}

void camera_zoom(TownCamera *camera, int steps, Vector2 screen_anchor)
{
    int next = zoom_level((long long)camera->zoom + steps);
    if (next == camera->zoom) return;

    // Preserve the world point at the anchor by compensating for its new offset.
    float shift = 1.0f / zoom_scale(camera->zoom) - 1.0f / zoom_scale(next);
    camera->center.x += (screen_anchor.x - view_center.x) * shift;
    camera->center.y += (screen_anchor.y - view_center.y) * shift;
    camera->zoom = next;
    clamp_center(camera);
}
