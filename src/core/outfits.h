#ifndef TOWN_OUTFITS_H
#define TOWN_OUTFITS_H

#include "core/day.h"

// Saves keep these as bit numbers. Append new outfits at the end.
typedef enum {
    OUTFIT_ABRASIVE, OUTFIT_TUXEDO, OUTFIT_SANTA, OUTFIT_SQUIDWARD_SANTA, OUTFIT_TREE,
    OUTFIT_SKELETON, OUTFIT_MUMMY, OUTFIT_CUPID, OUTFIT_ANCHOR, OUTFIT_MARTIAN, OUTFIT_NAVY,
    OUTFIT_COUNT
} Outfit;

enum { ABRASIVE_LEVEL = 8 };

typedef struct {
    int did;          // Costumes.csv
    int who;          // Resident who can wear it
    const char *name;
} OutfitDef;
extern const OutfitDef outfit_defs[OUTFIT_COUNT];

bool outfits_valid(const FirstDay *day);
bool outfit_owned(const FirstDay *day, int outfit);
int outfit_worn(const FirstDay *day, int who);        // -1 in their usual clothes
bool outfit_earn(FirstDay *day, int outfit);          // false when it's owned already
bool outfit_wear(FirstDay *day, int who, int outfit); // -1 changes back
// Grants what the town has reached. The tuxedo comes from day_tuxedo_claim().
bool outfits_step(FirstDay *day);
// Fills list with what the wardrobe shows: owned outfits and the locked ones with a requirement.
int outfits_shown(const FirstDay *day, int who, int list[OUTFIT_COUNT]);

#endif
