#include <limits.h>
#include <string.h>

#include "town.h"

static bool kind_valid(const Footprint *sizes, int kind)
{
    return kind >= 0 && kind < MAX_KINDS && sizes[kind].w > 0 && sizes[kind].h > 0;
}

static bool overlaps(Object a, Footprint fa, Object b, Footprint fb)
{
    return a.x < b.x + fb.w && b.x < a.x + fa.w && a.y < b.y + fb.h && b.y < a.y + fa.h;
}

bool town_inside(Cell cell)
{
    return cell.x >= 0 && cell.x < TOWN_SIZE && cell.y >= 0 && cell.y < TOWN_SIZE;
}

static Footprint object_size(const Town *t, const Footprint *sizes, int index)
{
    return t->expanded_index_plus1 == index + 1 ? t->expanded_size : sizes[t->objects[index].kind];
}

Footprint town_footprint(const Town *t, const Footprint *sizes, int index)
{
    if (index < 0 || index >= t->count || !kind_valid(sizes, t->objects[index].kind))
        return (Footprint){0};
    return oriented(object_size(t, sizes, index), t->flipped[index]);
}

int town_at(const Town *t, const Footprint *sizes, Cell cell)
{
    for (int i = 0; i < t->count; i++) {
        Object o = t->objects[i];
        if (cell.x < o.x || cell.y < o.y) continue;
        Footprint f = town_footprint(t, sizes, i);
        if (cell.x < o.x + f.w && cell.y < o.y + f.h) return i;
    }
    return -1;
}

PlaceResult town_check(const Town *t, const Footprint *sizes, Object obj, int moving)
{
    int flipped = moving >= 0 && moving < t->count ? t->flipped[moving] : 0;
    return town_check_facing(t, sizes, obj, moving, flipped);
}

PlaceResult town_check_facing(const Town *t, const Footprint *sizes, Object obj, int moving, int flipped)
{
    if ((unsigned)flipped > 3 || !kind_valid(sizes, obj.kind)) return PLACE_INVALID;
    Footprint size = moving >= 0 && moving < t->count && t->objects[moving].kind == obj.kind ?
                     object_size(t, sizes, moving) : sizes[obj.kind];
    return town_check_footprint(t, sizes, obj, moving, oriented(size, flipped));
}

// Always record the entire footprint, even when its first cell needs a check.
static bool mark_cells(TownCoverage *coverage, Object obj, Footprint f)
{
    bool hit = false;
    for (int y = 0; y < f.h && y < COVERAGE_SIZE; ++y)
        for (int x = 0; x < f.w && x < COVERAGE_SIZE; ++x)
            hit |= town_mark_cell(coverage,(Cell){obj.x+x,obj.y+y});
    return hit;
}

static PlaceResult check(const Town *t, const Footprint *sizes, Object obj, int moving,
                         Footprint f, int margin, int limit, TownCoverage *coverage)
{
    if (moving < -1 || moving >= t->count || !kind_valid(sizes, obj.kind) || f.w <= 0 || f.h <= 0 ||
        margin < 0 || margin > INT_MAX - TOWN_SIZE)
        return PLACE_INVALID;
    if (moving == -1 && t->count >= limit)
        return PLACE_FULL;

    int end = TOWN_SIZE + margin;
    if (obj.x < -margin || obj.y < -margin || obj.x > end - f.w || obj.y > end - f.h)
        return PLACE_OUTSIDE;

    if (!coverage || mark_cells(coverage,obj,f)) {
        for (int i = 0; i < t->count; i++) {
            if (i == moving) continue;
            Footprint other = town_footprint(t, sizes, i);
            if (other.w && overlaps(obj, f, t->objects[i], other)) return PLACE_OCCUPIED;
        }
    }
    for (int y = obj.y < 0 ? 0 : obj.y; y < TOWN_SIZE && y < obj.y + f.h; y++)
        for (int x = obj.x < 0 ? 0 : obj.x; x < TOWN_SIZE && x < obj.x + f.w; x++)
            if (t->paths[y][x])
                return PLACE_PATH;
    return PLACE_OK;
}

PlaceResult town_check_footprint(const Town *t, const Footprint *sizes, Object obj, int moving, Footprint f)
{
    return check(t,sizes,obj,moving,f,0,SANDBOX_LIMIT,NULL);
}

PlaceResult town_check_extended(const Town *t, const Footprint *sizes, Object obj, int moving,
                                Footprint f, int margin)
{
    return check(t,sizes,obj,moving,f,margin,MAX_OBJECTS,NULL);
}

PlaceResult town_check_append(const Town *t, const Footprint *sizes, Object obj, Footprint f,
                             int margin, TownCoverage *coverage)
{
    return check(t,sizes,obj,-1,f,margin,MAX_OBJECTS,coverage);
}

bool town_place(Town *t, const Footprint *sizes, Object obj, int moving)
{
    int flipped = moving >= 0 && moving < t->count ? t->flipped[moving] : 0;
    return town_place_facing(t, sizes, obj, moving, flipped);
}

bool town_place_facing(Town *t, const Footprint *sizes, Object obj, int moving, int flipped)
{
    if (town_check_facing(t, sizes, obj, moving, flipped) != PLACE_OK)
        return false;
    if (moving == -1) {
        moving = t->count++;
        t->light_mode[moving] = 0;
    } else if (t->expanded_index_plus1 == moving + 1 && obj.kind != t->objects[moving].kind) {
        t->expanded_index_plus1 = 0;
        t->expanded_size = (Footprint){0};
    }
    t->objects[moving] = obj;
    t->flipped[moving] = (unsigned char)flipped;
    return true;
}

bool town_remove(Town *t, int index)
{
    if (index < 0 || index >= t->count)
        return false;
    size_t later = (size_t)(t->count - index - 1);
    memmove(&t->objects[index], &t->objects[index + 1], later * sizeof t->objects[0]);
    memmove(&t->light_mode[index], &t->light_mode[index + 1], later * sizeof t->light_mode[0]);
    memmove(&t->flipped[index], &t->flipped[index + 1], later * sizeof t->flipped[0]);
    if (t->expanded_index_plus1 == index + 1) {
        t->expanded_index_plus1 = 0;
        t->expanded_size = (Footprint){0};
    } else if (t->expanded_index_plus1 > index + 1) {
        --t->expanded_index_plus1;
    }
    t->count--;
    t->light_mode[t->count] = 0;
    t->flipped[t->count] = 0;
    return true;
}

bool town_path(Town *t, const Footprint *sizes, Cell cell, bool enabled)
{
    if (!town_inside(cell) || town_at(t, sizes, cell) >= 0 || t->paths[cell.y][cell.x] == enabled)
        return false;
    t->paths[cell.y][cell.x] = enabled;
    return true;
}

static bool path_at(const Town *t, int x, int y)
{
    return town_inside((Cell){x, y}) && t->paths[y][x];
}

int town_path_mask(const Town *t, Cell cell)
{
    if (!town_inside(cell))
        return 0;
    return (path_at(t, cell.x - 1, cell.y) ? 1 : 0)
         | (path_at(t, cell.x, cell.y + 1) ? 2 : 0)
         | (path_at(t, cell.x + 1, cell.y) ? 4 : 0)
         | (path_at(t, cell.x, cell.y - 1) ? 8 : 0);
}
