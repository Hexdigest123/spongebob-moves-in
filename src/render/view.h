#ifndef TOWN_VIEW_H
#define TOWN_VIEW_H

#include "core/town.h"
#include <raylib.h>

// The central design area stays fixed. The visible map extends on one axis.
enum { VIEW_W = 1280, VIEW_H = 720, ZOOM_MIN = 0, ZOOM_HOME = 2, ZOOM_MAX = 5 };
typedef struct { float x, y, scale; int width, height; } Viewport;
typedef struct { Vector2 center; int zoom; } TownCamera;
// Expanded maps keep the fractional center in world cells. Subtract the
// center before converting to the renderer's single-precision coordinates.
typedef struct { double x, y; int zoom; } CityCamera;

// Set the active window bounds for rendering and input, and return the
// transform from design units to window coordinates.
Viewport viewport_fit(int width, int height);
Rectangle view_bounds(void);
Vector2 viewport_pointer(Viewport viewport, Vector2 mouse);
bool in_view(Vector2 point);
float zoom_scale(int level);
Vector2 project(float x, float y);
Vector2 cell_screen(TownCamera camera, double x, double y);
// Project a footprint's depth (twice the sum of its center coordinates).
float depth_screen(TownCamera camera, double depth);
Vector2 screen_grid(TownCamera camera, Vector2 point);
// Also used for offscreen footprint corners. (-1,-1) is a real world cell.
Cell screen_cell(TownCamera camera, Vector2 point);
TownCamera destination_site_camera(TownCamera camera, int map, Cell origin);
// Pick a footprint by its centre. Ticki water and off-grid points return {-1,-1}.
Cell destination_cell(TownCamera camera, int map, Vector2 point, Footprint size);
void camera_home(TownCamera *camera);
void camera_pan(TownCamera *camera, Vector2 screen_delta);
void camera_zoom(TownCamera *camera, int steps, Vector2 screen_anchor);
// Extended Story clamps against ownership after input. The original camera
// helpers retain the fixed limits used in Sandbox and destination maps.
void story_pan(TownCamera *camera, Vector2 screen_delta);
void story_zoom(TownCamera *camera, int steps, Vector2 screen_anchor);
Vector2 city_screen(CityCamera camera, double x, double y);
bool city_pick(CityCamera camera, Vector2 point, Cell *out);
void city_pan(CityCamera *camera, Vector2 screen_delta);
void city_zoom(CityCamera *camera, int steps, Vector2 screen_anchor);

#endif
