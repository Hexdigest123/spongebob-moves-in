#include "render/view.h"
#include "core/day.h"

#include <limits.h>
#include <math.h>

enum { HALF_TILE_W = 32, HALF_TILE_H = 16 };
static const Vector2 view_center = {VIEW_W * 0.5f, VIEW_H * 0.5f};
static Rectangle visible = {0, 0, VIEW_W, VIEW_H};

Rectangle view_bounds(void)
{
    return visible;
}

Viewport viewport_fit(int width, int height)
{
    if (width <= 0 || height <= 0) {
        visible = (Rectangle){0};
        return (Viewport){0};
    }
    float scale = fminf((float)width / VIEW_W, (float)height / VIEW_H);
    float x = fmaxf(0, (width - VIEW_W * scale) * .5f);
    float y = fmaxf(0, (height - VIEW_H * scale) * .5f);
    // Keep the camera and dialog centers stationary. Up to 32:9 or down
    // to 4:3 use all available space. More extreme windows keep margins.
    float side = fminf(VIEW_W * .5f, x / scale);
    float end = fminf(VIEW_H / 6.f, y / scale);
    visible = (Rectangle){-side, -end, VIEW_W + 2 * side, VIEW_H + 2 * end};
    return (Viewport){x, y, scale, width, height};
}

Vector2 viewport_pointer(Viewport viewport, Vector2 mouse)
{
    // Test the physical edges before division. A fractional scale can
    // round a release just outside the client area back into the map.
    if (viewport.scale <= 0 || mouse.x < 0 || mouse.x >= viewport.width ||
        mouse.y < 0 || mouse.y >= viewport.height) return (Vector2){-1, -1};
    return (Vector2){(mouse.x - viewport.x) / viewport.scale,
                     (mouse.y - viewport.y) / viewport.scale};
}

bool in_view(Vector2 point)
{
    return point.x >= visible.x && point.x < visible.x + visible.width &&
           point.y >= visible.y && point.y < visible.y + visible.height;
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

// Invert the projected camera before subtracting it from a signed origin.
// Terrain, shop footprints and the pointer must agree even on a half step.
static CityCamera world_camera(TownCamera camera)
{
    double a = .5 * camera.center.x / HALF_TILE_W;
    double b = .5 * camera.center.y / HALF_TILE_H;
    return (CityCamera){b+a,b-a,camera.zoom};
}

Vector2 cell_screen(TownCamera camera, double x, double y)
{
    return city_screen(world_camera(camera),x,y);
}

float depth_screen(TownCamera camera, double depth)
{
    return view_center.y + (depth*(HALF_TILE_H*.5)-camera.center.y)*zoom_scale(camera.zoom);
}

Vector2 screen_grid(TownCamera camera, Vector2 point)
{
    float scale = zoom_scale(camera.zoom);
    Vector2 world = {camera.center.x + (point.x - view_center.x) / scale,
                     camera.center.y + (point.y - view_center.y) / scale};
    return unproject(world);
}

static bool projected_cell(CityCamera camera, Vector2 point, Cell *out)
{
    double z = zoom_scale(camera.zoom);
    double a = ((double)point.x-view_center.x)/(2*HALF_TILE_W*z);
    double b = ((double)point.y-view_center.y)/(2*HALF_TILE_H*z);
    // Shared edges belong to the higher coordinate. A fractional pan can
    // put an exact tie a few millionths of a tile below the half step.
    // This tolerance is under 0.001 screen pixels even at maximum zoom.
    double x = floor(camera.x + b + a + .500005);
    double y = floor(camera.y + b - a + .500005);
    if (!(x >= INT_MIN && x <= INT_MAX && y >= INT_MIN && y <= INT_MAX)) return false;
    *out = (Cell){(int)x,(int)y};
    return true;
}

Cell screen_cell(TownCamera camera, Vector2 point)
{
    Cell cell;
    if (!projected_cell(world_camera(camera),point,&cell)) return (Cell){INT_MIN,INT_MIN};
    return cell;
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

void story_pan(TownCamera *camera, Vector2 screen_delta)
{
    float scale = zoom_scale(camera->zoom);
    camera->center.x -= screen_delta.x / scale;
    camera->center.y -= screen_delta.y / scale;
}

void camera_pan(TownCamera *camera, Vector2 screen_delta)
{
    story_pan(camera,screen_delta);
    clamp_center(camera);
}

void story_zoom(TownCamera *camera, int steps, Vector2 screen_anchor)
{
    int next = zoom_level((long long)camera->zoom + steps);
    if (next == camera->zoom) return;

    // Preserve the world point at the anchor by compensating for its new offset.
    float shift = 1.0f / zoom_scale(camera->zoom) - 1.0f / zoom_scale(next);
    camera->center.x += (screen_anchor.x - view_center.x) * shift;
    camera->center.y += (screen_anchor.y - view_center.y) * shift;
    camera->zoom = next;
}

void camera_zoom(TownCamera *camera, int steps, Vector2 screen_anchor)
{
    story_zoom(camera,steps,screen_anchor);
    clamp_center(camera);
}

Vector2 city_screen(CityCamera camera, double x, double y)
{
    double dx = x-camera.x, dy = y-camera.y, z = zoom_scale(camera.zoom);
    return (Vector2){view_center.x + z*HALF_TILE_W*(dx-dy),
                     view_center.y + z*HALF_TILE_H*(dx+dy)};
}

bool city_pick(CityCamera camera, Vector2 point, Cell *out)
{
    return out && in_view(point) && projected_cell(camera,point,out);
}

static void city_shift(CityCamera *camera, double dx, double dy)
{
    double a = dx/(2*HALF_TILE_W), b = dy/(2*HALF_TILE_H);
    camera->x = fmax(INT_MIN,fmin(INT_MAX,camera->x+b+a));
    camera->y = fmax(INT_MIN,fmin(INT_MAX,camera->y+b-a));
}

void city_pan(CityCamera *camera, Vector2 delta)
{
    double z = zoom_scale(camera->zoom);
    city_shift(camera,-delta.x/z,-delta.y/z);
}

void city_zoom(CityCamera *camera, int steps, Vector2 anchor)
{
    int next = zoom_level((long long)camera->zoom + steps);
    double shift = 1.0/zoom_scale(camera->zoom)-1.0/zoom_scale(next);
    city_shift(camera,(anchor.x-view_center.x)*shift,(anchor.y-view_center.y)*shift);
    camera->zoom = next;
}
