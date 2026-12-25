#ifndef TOWN_CITY_MENU_H
#define TOWN_CITY_MENU_H

#include "game.h"
#include "core/demand.h"
#include "core/expansion.h"

typedef struct {
    size_t page, pages;
    int count, items[CITY_ROWS]; // Stations or dishes, in stable display order.
    Diner diners[CITY_ROWS];
    CityDemand demand;
} CityPage;

// Build and Gifts reserve one range of station IDs per extra address, starting at shop 2.
static inline int branch_offer_key(Station station, int number)
{
    return (number-2)*STATION_COUNT+(int)station;
}

int city_menu_offer(const Game *g, Station station, CityProgress progress);
void city_menu_page(const Game *g, CityPage *view);
void city_menu_action(Game *g, Action action);

#endif
