#ifndef TOWN_CITY_STROKE_H
#define TOWN_CITY_STROKE_H

#include "core/city.h"

// Start with {.city=city, .clearing=...}. The gesture has exclusive editing
// access until finish or cancel. Only changed cells take space in the log.
typedef struct {
    City *city;
    Cell *cells;
    size_t count, capacity;
    bool clearing, paved;
} CityStroke;

// Inclusive segment between nearby samples. A click has from == to.
// Ineligible tiles are skipped; on allocation failure cancel the gesture.
bool city_stroke_line(CityStroke *stroke, Cell from, Cell to);
void city_stroke_cancel(CityStroke *stroke);

// Finish consumes the stroke, saving once or rolling back on failure. Keep
// one zero-initialized road undo per city; forget it on reload or teardown.
bool city_stroke_finish(CityStroke *stroke, const char *path, CityStroke *undo);
bool city_stroke_undo(CityStroke *undo, const char *path);
void city_stroke_forget(CityStroke *undo);

#endif
