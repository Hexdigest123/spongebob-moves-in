/* HEX-594: counter IDs are stable across save versions and shop purchases. */
#include "core/city_internal.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

int main(void)
{
    static const struct {
        Station station;
        const char *name;
        int ids[4], food;
    } shops[] = {
        {GRILL,     "Krusty Krab",    {1,2,11,16}, BURGER},
        {SHAKE_BAR, "KelpShake",      {3,4,12,17}, KELP_SHAKE},
        {OVEN,      "Bakery",         {7,8,13,18}, TOAST},
        {JUICER,    "Juice Bar",      {5,9,14,19}, APPLE_JUICE},
        {FREEZER,   "Ice Cream Shop", {6,10,15,20}, SEA_SALT}
    };
    CHECK(BRANCH_LIMIT >= 4 && COUNTER_SHOPS == 5*BRANCH_LIMIT);
    City city = {0};
    const char *labels[COUNTER_SHOPS] = {0};
    for (int i = 0; i < 5; ++i) {
        Station s = shops[i].station;
        for (int n = 1; n <= BRANCH_LIMIT; ++n) {
            int id = n <= 4 ? shops[i].ids[n-1] : shops[i].ids[3]+5*(n-4);
            CHECK(counter_index(s,n) == id && counter_station(id) == s && counter_number(id) == n);
            CHECK(!labels[id-1] && !counter_location(NULL,id));
            labels[id-1] = counter_name(id);
            CHECK(!strcmp(counter_title(NULL,id),n == 1 ? shops[i].name : labels[id-1]));
            for (int j = 0; j < COUNTER_SIZE; ++j) city.counters[id-1][j].food = shops[i].food;
            CHECK(counter_count(&city,id,shops[i].food) == COUNTER_SIZE);
        }
        CHECK(counter_held(&city,shops[i].food) == BRANCH_LIMIT*COUNTER_SIZE);
    }
    CHECK(counter_held(&city,-1) == COUNTER_SHOPS*COUNTER_SIZE);
    for (int id = 1; id <= COUNTER_SHOPS; ++id) {
        char expected[64];
        snprintf(expected,sizeof expected,"%s %d",chain_name(counter_station(id)),counter_number(id));
        CHECK(labels[id-1] && !strcmp(labels[id-1],expected));
    }
    const int invalid[] = {INT_MIN,-1,0,COUNTER_SHOPS+1,INT_MAX};
    for (size_t i = 0; i < sizeof invalid/sizeof *invalid; ++i) {
        int id = invalid[i];
        CHECK(counter_station(id) == STATION_COUNT && !counter_number(id));
        CHECK(!*counter_name(id) && !*counter_title(NULL,id) && !counter_location(&city,id));
        CHECK(!counter_count(&city,id,-1) && !counter_claimed(&city,id,-1));
    }
    for (int s = -1; s <= STATION_COUNT; ++s) {
        CHECK(!counter_index((Station)s,INT_MIN) && !counter_index((Station)s,-1));
        CHECK(!counter_index((Station)s,0) && !counter_index((Station)s,BRANCH_LIMIT+1));
        CHECK(!counter_index((Station)s,INT_MAX));
        if (s == GRILL || s == SHAKE_BAR || s == OVEN || s == JUICER || s == FREEZER) continue;
        for (int n = 1; n <= BRANCH_LIMIT; ++n) CHECK(!counter_index((Station)s,n));
    }
    for (int n = 1; n <= BRANCH_LIMIT; ++n)
        CHECK(!counter_index((Station)INT_MIN,n) && !counter_index((Station)INT_MAX,n));
    CHECK(!counter_held(NULL,-1) && !counter_held(&city,INT_MIN) && !counter_held(&city,FOOD_COUNT));
    printf("Verified %d counter IDs, names, stock and guards.\n",COUNTER_SHOPS);
    return 0;
}
