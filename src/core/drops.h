#ifndef TOWN_DROPS_H
#define TOWN_DROPS_H

#include "core/city.h"

typedef enum {
    DROP_MONEY, DROP_RAW, DROP_INGREDIENT, DROP_SIMPLE, DROP_SPECIAL, DROP_GROUPS
} DropGroup;
typedef struct {
    int count[DROP_GROUPS];
    int items[DROP_GROUPS][FOOD_COUNT+2];
} DropTable;

DropGroup drop_group(int item);
DropTable drop_table(const FirstDay *day);
int drop_roll(const DropTable *table, uint32_t roll);
int drop_count(const FirstDay *day);
int drop_slot(const FirstDay *day, int id);
bool drops_valid(const FirstDay *day, const Town *town, const City *city);
bool drops_resettle(FirstDay *day, const Town *town, const City *city);
// Call at the successful reaction beat, with a unique, positive encounter id.
bool drop_offer(FirstDay *day, const Town *town, const City *city, Cell at, int id, uint32_t roll);
bool drop_claim(FirstDay *day, const City *city, int id, int *paid);
const char *drop_name(int item);

#endif
