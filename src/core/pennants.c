#include "core/city_internal.h"

#include <stdlib.h>

size_t city_pennant_count(const City *city) { return city ? city->pennant_count : 0; }

const CityPennant *city_pennant(const City *city, size_t index)
{
    return index < city_pennant_count(city) ? city->pennants+index : NULL;
}

static CityPennant *lookup(const City *city, CityId id)
{
    if (id < CITY_DYNAMIC) return NULL;
    size_t lo = 0, hi = city_pennant_count(city);
    while (lo < hi) {
        size_t mid = lo+(hi-lo)/2;
        CityPennant *p = city->pennants+mid;
        if (p->id == id) return p;
        if (p->id < id) lo = mid+1;
        else hi = mid;
    }
    return NULL;
}

const CityPennant *city_pennant_by_id(const City *city, CityId id) { return lookup(city,id); }

static void occupy(City *city, Cell at, CityId id)
{
    city_occupy(city,(Object){FESTIVAL_PENNANTS,at.x,at.y},footprints[FESTIVAL_PENNANTS],id);
}

static bool append(City *city, CityPennant p)
{
    if (city->pennant_count == city->pennant_capacity) {
        if (city->pennant_capacity > SIZE_MAX / sizeof(CityPennant) / 2) return false;
        size_t cap = city->pennant_capacity ? 2*city->pennant_capacity : 4;
        CityPennant *items = realloc(city->pennants,cap*sizeof *items);
        if (!items) return false;
        city->pennants = items;
        city->pennant_capacity = cap;
    }
    city->pennants[city->pennant_count++] = p;
    // On load, later homes and shops may already have advanced the cursor.
    if (p.id >= city->next_id) city->next_id = p.id+1;
    city->expanded_save = true;
    if (p.placed) occupy(city,p.at,p.id);
    return true;
}

CityId city_pennant_award(City *city)
{
    if (!city || !city->attached || !city_cursor_valid(city) || city->next_id == UINT64_MAX) return 0;
    CityPennant p = {.id=city->next_id};
    return append(city,p) ? p.id : 0;
}

static PlaceResult site(const City *city, const Town *town, Cell at, CityId moving, bool indexed)
{
    Footprint size = footprints[FESTIVAL_PENNANTS];
    PlaceResult result = city_dynamic_site(city,town,at,size,moving,indexed);
    if (result != PLACE_OK) return result;
    return city_keeps_house_access(city,town,at,size,moving) ? PLACE_OK : PLACE_OCCUPIED;
}

PlaceResult city_pennant_check(const City *city, const Town *town, CityId id, Cell at, int facing)
{
    if (!city || !city->attached || !town || !city_cursor_valid(city) || (unsigned)facing > 1)
        return PLACE_INVALID;
    const CityPennant *p = lookup(city,id);
    if (!p || (p->placed && city_at(city,p->at) != id)) return PLACE_INVALID;
    return site(city,town,at,p->placed ? id : 0,false);
}

bool city_pennant_place(City *city, const Town *town, CityId id, Cell at, int facing)
{
    if (city_pennant_check(city,town,id,at,facing) != PLACE_OK) return false;
    CityPennant *p = lookup(city,id);
    if (p->placed && p->at.x == at.x && p->at.y == at.y) {
        p->facing = facing;
        return true;
    }
    if (p->placed) occupy(city,p->at,0);
    *p = (CityPennant){.id=id,.at=at,.facing=facing,.placed=true};
    occupy(city,at,id);
    city_houses_replan(city);
    return true;
}

bool city_pennant_store(City *city, CityId id)
{
    if (!city || !city->attached || !city_cursor_valid(city)) return false;
    CityPennant *p = lookup(city,id);
    if (!p || !p->placed || city_at(city,p->at) != id) return false;
    occupy(city,p->at,0);
    p->placed = false;
    p->at = (Cell){0};
    city_houses_replan(city);
    return true;
}

static bool valid(const City *city, const Town *town, const CityPennant *p, CityId last, bool indexed)
{
    if (p->id < CITY_DYNAMIC || p->id <= last || p->id == UINT64_MAX ||
        city_address(city,p->id) || city_location(city,p->id) || (unsigned)p->facing > 1) return false;
    // The save reader reserves all IDs through the household that unlocked festivals.
    if (city->home_count >= FESTIVAL_HOMES && p->id <= city->homes[FESTIVAL_HOMES-1].fish) return false;
    // Only the flag distinguishes storage from a placement at the origin.
    if (!p->placed) return !p->at.x && !p->at.y && city_at(city,p->at) != p->id;
    return site(city,town,p->at,indexed ? p->id : 0,indexed) == PLACE_OK;
}

bool city_pennant_restore(City *city, const Town *town, CityPennant p)
{
    if (!city || city->attached || !town || !city_cursor_valid(city)) return false;
    // Only the separately restored house and shop arrays can legitimately
    // leave room for a prize below the cursor. Deleted IDs stay retired.
    if (!city->home_count && !city->branch_count && p.id < city->next_id) return false;
    CityId last = city->pennant_count ? city->pennants[city->pennant_count-1].id :
                  city->used ? city->records[city->used-1].id : 0;
    return valid(city,town,&p,last,false) && append(city,p);
}

bool city_pennants_valid(const City *city, const Town *town)
{
    if (!town || !city_cursor_valid(city) || !city->story ||
        (city->pennant_count && !city->expanded_save)) return false;
    CityId last = city->used ? city->records[city->used-1].id : 0;
    for (size_t i = 0; i < city->pennant_count; ++i) {
        const CityPennant *p = city->pennants+i;
        if (!valid(city,town,p,last,true)) return false;
        last = p->id;
    }
    return true;
}
