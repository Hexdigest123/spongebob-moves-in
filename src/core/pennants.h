#ifndef TOWN_PENNANTS_H
#define TOWN_PENNANTS_H

#include "core/city.h"

typedef struct {
    CityId id;
    Cell at;
    int facing;
    bool placed;
} CityPennant;

size_t city_pennant_count(const City *city);
const CityPennant *city_pennant(const City *city, size_t index);
const CityPennant *city_pennant_by_id(const City *city, CityId id);
PlaceResult city_pennant_check(const City *city, const Town *town, CityId id, Cell at, int facing);
bool city_pennant_place(City *city, const Town *town, CityId id, Cell at, int facing);
bool city_pennant_store(City *city, CityId id);

#endif
