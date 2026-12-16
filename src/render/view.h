#ifndef TOWN_VIEW_H
#define TOWN_VIEW_H

#include "core/town.h"
#include <raylib.h>

// Desktop design units: 2 per logical pixel on a 640x360 screen.
enum { VIEW_W = 1280, VIEW_H = 720, ZOOM_MIN = 0, ZOOM_HOME = 2, ZOOM_MAX = 5 };
typedef struct { float x, y, scale; } Viewport;
typedef struct { Vector2 center; int zoom; } TownCamera;

Viewport viewport_fit(int width, int height);
Vector2 viewport_pointer(Viewport viewport, Vector2 mouse);
bool in_view(Vector2 point);
float zoom_scale(int level);
Vector2 project(float x, float y);
Vector2 cell_screen(TownCamera camera, float x, float y);
Vector2 screen_grid(TownCamera camera, Vector2 point);
Cell screen_cell(TownCamera camera, Vector2 point);
TownCamera destination_site_camera(TownCamera camera, int map, Cell origin);
// Pick a footprint by its centre. Ticki water and off-grid points return {-1,-1}.
Cell destination_cell(TownCamera camera, int map, Vector2 point, Footprint size);
void camera_home(TownCamera *camera);
void camera_pan(TownCamera *camera, Vector2 screen_delta);
void camera_zoom(TownCamera *camera, int steps, Vector2 screen_anchor);

#endif
