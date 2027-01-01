#include "core/city_stroke.h"
#include "core/city_internal.h"

#include <stdlib.h>

static bool touch(CityStroke *s, Cell c)
{
    City *city = s->city;
    if (!city_owned(city,c) || day_owned(city_story(city),c) || city_at(city,c) ||
        s->clearing != city_obstacle(city,c)) return true;
    // Lock the direction on the first change. Crossing old pavement or
    // retracing the stroke must never switch the brush to the other mode.
    if (!s->clearing) {
        bool paved = city_paved(city,c);
        if (!s->count) s->paved = !paved;
        if (paved == s->paved) return true;
    }
    if (s->count == s->capacity) {
        if (s->capacity > SIZE_MAX/sizeof(Cell)/2) return false;
        size_t cap = s->capacity ? 2*s->capacity : 16;
        Cell *cells = realloc(s->cells,cap*sizeof *cells);
        if (!cells) return false;
        s->cells = cells;
        s->capacity = cap;
    }
    if (s->clearing ? city_clear(city,c,0) : city_pave(city,c,s->paved))
        s->cells[s->count++] = c;
    return true;
}

bool city_stroke_line(CityStroke *s, Cell at, Cell end)
{
    int sx = end.x > at.x ? 1 : -1, sy = end.y > at.y ? 1 : -1;
    int64_t dx = llabs((int64_t)end.x-at.x), dy = llabs((int64_t)end.y-at.y);
    // Cross one grid edge at a time. At a corner take the same intermediate
    // cell in either direction, so a return trip follows the original road.
    int64_t error = dy-dx;
    for (;;) {
        if (!touch(s,at)) return false;
        if (at.x == end.x && at.y == end.y) return true;
        if (at.y == end.y || (at.x != end.x && (error < 0 || (!error && sx > 0)))) {
            at.x += sx;
            error += 2*dy;
        } else {
            at.y += sy;
            error -= 2*dx;
        }
    }
}

void city_stroke_forget(CityStroke *s)
{
    free(s->cells);
    *s = (CityStroke){0};
}

// Only an interrupted clear needs to put generated roots back. The log
// contains newly cleared part-zero roots; preserve all other edit bits.
static void restore_root(City *city, Cell c)
{
    Cell p = city_parcel(c);
    for (size_t i = city->count; i > 0; --i) {
        CityParcel *parcel = &city->parcels[i-1];
        if (parcel->at.x != p.x || parcel->at.y != p.y) continue;
        int x = c.x-p.x*DAY_EDGE, y = c.y-p.y*DAY_EDGE;
        parcel->edits[y*DAY_EDGE+x] &= ~CITY_CLEAR_0;
        city->counter_resume = false;
        return;
    }
}

void city_stroke_cancel(CityStroke *s)
{
    for (size_t i = 0; i < s->count; ++i) {
        if (s->clearing) restore_root(s->city,s->cells[i]);
        else city_pave(s->city,s->cells[i],!s->paved);
    }
    city_stroke_forget(s);
}

bool city_stroke_finish(CityStroke *s, const char *path, CityStroke *undo)
{
    if (s->count && !city_save(s->city,path)) {
        city_stroke_cancel(s);
        return false;
    }
    if (s->count && !s->clearing) {
        city_stroke_forget(undo);
        *undo = *s;
        *s = (CityStroke){0};
    } else city_stroke_forget(s);
    return true;
}

bool city_stroke_undo(CityStroke *s, const char *path)
{
    if (!s->count || s->clearing) return false;
    size_t i = 0;
    while (i < s->count && city_pave(s->city,s->cells[i],!s->paved)) ++i;
    // A shop may have since been placed on an erased road. Roll back the
    // entire attempt on conflict or write failure and retain the undo.
    if (i < s->count || !city_save(s->city,path)) {
        while (i) city_pave(s->city,s->cells[--i],s->paved);
        return false;
    }
    city_stroke_forget(s);
    return true;
}
