#ifndef SELLING_H
#define SELLING_H

#include "core/day.h"

/* Unit price ignores stock. Zero means unavailable or, for a quote, invalid. */
int sale_unit_price(int food);
int sale_price(const FirstDay *d, int food);
int sale_quote(const FirstDay *d, int food, int quantity);
bool day_sell(FirstDay *d, int food, int quantity);

#endif
