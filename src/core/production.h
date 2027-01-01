#ifndef PRODUCTION_H
#define PRODUCTION_H

#include "core/town.h"

/* Saved food indices: append new entries before FOOD_COUNT. */
typedef enum { LETTUCE, TOMATO, ONION, PATTY, KETCHUP, BURGER, SALAD, BUN,
               TOAST, JELLIED_TOAST, JELLY_PATTY, APPLE, FOOD_ORANGE,
               APPLE_JUICE, ORANGE_JUICE, CROUTONS, SEA_SIR_SALAD,
               CHUM_CHUNKS, CHUM_PATTY, CHUM_BURGER, LEMON, FOOD_LIME,
               LEMONADE, LIMEADE, ORANGE_NUT, CITRUS_SLURVEY, FOOD_KELP, KELP_SHAKE,
               SEA_SALT, BANANA, BANANA_ICE, SALTY_BANANA,
               POTATO, KELP_FRIES, SPONGE_CAKE, BANANA_BREAD,
               SEA_FLOWER, CUP_CORAL, BOUQUET, CAPSIZE,
               TOMATO_BISQUE, DUTCHMANS_DOUBLE, SEAWEED_SALAD, CRYING_JOHNNY, BRUSCHETTA,
               VEGGIE_PATTY, KETCHUP_KABOBS, KRABBY_KLONE, WANNANANA, LEMON_GELATO,
               SAILORS_SURPRISE, PAPRIKA, CHUM_SLURRY, CHUM_GREASE, CHUM_SHAKE, CHUM_FRIES,
               FOOD_COUNT } Food;
static inline bool chum_product(int food) { return food >= PAPRIKA && food <= CHUM_FRIES; }
static inline bool chum_meal(int food)
{
    return food == CHUM_BURGER || food == KRABBY_KLONE || food == CHUM_SHAKE || food == CHUM_FRIES;
}
static inline bool orchard_only(int food) { return food == LEMON || food == FOOD_LIME; }
static inline bool gift_item(int food) { return food == BOUQUET || food == CAPSIZE; }
typedef enum { FARM, GRILL, OVEN, HOME_KITCHEN, FRUIT, JUICER, CHUM_MILL, CHUM_GRILL, SHAKE_BAR,
               FREEZER, POTS, FLORIST, PERFUMERY, STATION_COUNT } Station;
// Saved slot IDs stay fixed; later grower steps append a plot run then a pot run.
enum { START_PLOTS = 3, START_JOBS = 8, PLOT_COUNT = 12,
       GRILL_COUNT = 6, OVEN_COUNT = 6, FRUIT_COUNT = 2, JUICER_COUNT = 2,
       HOME_COUNT = 6, HOME_WISHES = 55,
       MILL_COUNT = 2, CHUM_GRILL_COUNT = 2, LEVEL_JOB_COUNT = 5, SHAKE_COUNT = 2, FREEZER_COUNT = 7,
       POT_COUNT = 6, GIFT_SLOTS = 7,
       STORY_JOBS = PLOT_COUNT + GRILL_COUNT + OVEN_COUNT + HOME_COUNT + FRUIT_COUNT + JUICER_COUNT +
                    MILL_COUNT + CHUM_GRILL_COUNT + LEVEL_JOB_COUNT + SHAKE_COUNT + FREEZER_COUNT +
                    POT_COUNT + 2 * GIFT_SLOTS,
       CITY_GROWER_STEPS = 11,
       CITY_PLOT_STEP = 12, CITY_PLOTS = CITY_GROWER_STEPS * CITY_PLOT_STEP,
       CITY_POT_STEP = 6, CITY_POTS = CITY_GROWER_STEPS * CITY_POT_STEP, POT_LIMIT = POT_COUNT + CITY_POTS,
       JOB_COUNT = STORY_JOBS + CITY_PLOTS + CITY_POTS,
       CHUM_JOB_LIMIT = 8 }; // Story market, mill and Bucket runs; checked in production.c.

typedef struct {
    const char *name;
    int did;
    Station station;
    int seconds, yield, price, xp;
    int needs[FOOD_COUNT];
} Recipe;

extern const Recipe recipes[FOOD_COUNT];
int recipe_jelly(int food);
bool recipe_drink(int food);
bool wish_food(int food);
int stock_limit(int food, int slots); // all usable slots; zero uses the starter capacity

/* Empty is {-1, 0}; occupied jobs with zero remaining ticks await collection. */
typedef struct { int food; int ticks; } Job;
typedef struct {
    int coins, xp, stock[FOOD_COUNT];
    Job jobs[JOB_COUNT];
} Kitchen;

void kitchen_init(Kitchen *k);
bool batch_fits(const Kitchen *k, int food, int slots);
bool batch_fits_limit(const Kitchen *k, int food, int limit);
/* Returns STATION_COUNT for an invalid slot. */
Station job_station(int slot);
/* Also return the zero-based slot within the station, or -1 on failure. */
Station job_address(int slot, int *ordinal);
int job_slot(Station station, int ordinal); // zero-based, -1 if out of range
bool kitchen_valid(const Kitchen *k);
/* Jobs can live at another address while drawing from the same pantry. */
bool kitchen_can_start_at(const Kitchen *k, Station station, const Job *job, int food);
bool kitchen_start_at(Kitchen *k, Station station, Job *job, int food);
bool kitchen_can_start(const Kitchen *k, int slot, int food);
bool kitchen_start(Kitchen *k, int slot, int food);
bool kitchen_collect(Kitchen *k, int slot);
bool kitchen_collect_with_slots(Kitchen *k, int slot, int slots);
bool kitchen_collect_with_limit(Kitchen *k, int slot, int limit);
/* Advances all occupied slots; true only if a job became ready this step. */
bool kitchen_step(Kitchen *k, int ticks);

#endif
