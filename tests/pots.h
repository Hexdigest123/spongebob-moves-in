#ifndef TOWN_TEST_POTS_H
#define TOWN_TEST_POTS_H

#include "core/day.h"

// The save tests count pots 13 and up from bit zero, as the paid records
// did when BBCN added them. The live masks start six bits earlier, at pot 7.
static inline uint64_t late_pots(PlotMask mask)
{
    return mask.words[0] >> CITY_POT_STEP | mask.words[1] << (64-CITY_POT_STEP);
}

static inline void set_late_pots(PlotMask *mask, uint64_t bits)
{
    for (unsigned i = 0; i < 64; ++i) plot_mask_set(mask,CITY_POT_STEP+i,(bits >> i) & 1u);
}

#endif
