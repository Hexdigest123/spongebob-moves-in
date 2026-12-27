#ifndef TOWN_PLOT_MASK_H
#define TOWN_PLOT_MASK_H

#include "core/production.h"

#include <stdbool.h>
#include <stdint.h>

// Seam ordinals start after the three opening plots. Planting ordinals
// include those plots. Neither is a production job number.
enum { PLOT_MASK_WORDS = (PLOT_COUNT+CITY_PLOTS+63)/64, PLOT_MASK_BITS = 64*PLOT_MASK_WORDS };
typedef struct { uint64_t words[PLOT_MASK_WORDS]; } PlotMask;

static inline bool plot_mask_equal(PlotMask a, PlotMask b)
{
    for (unsigned i = 0; i < PLOT_MASK_WORDS; ++i)
        if (a.words[i] != b.words[i]) return false;
    return true;
}

static inline bool plot_mask_any(PlotMask mask)
{
    return !plot_mask_equal(mask,(PlotMask){0});
}

static inline bool plot_mask_has(PlotMask mask, unsigned index)
{
    return index < PLOT_MASK_BITS && (mask.words[index/64] & (UINT64_C(1) << (index % 64)));
}

static inline void plot_mask_set(PlotMask *mask, unsigned index, bool value)
{
    if (index >= PLOT_MASK_BITS) return;
    uint64_t *word = &mask->words[index/64];
    uint64_t bit = UINT64_C(1) << (index % 64);
    if (value) *word |= bit;
    else *word &= ~bit;
}

// Reject every bit at or above count, including at a word boundary.
static inline bool plot_mask_fits(PlotMask mask, unsigned count)
{
    if (count > PLOT_MASK_BITS) return false;
    for (unsigned i = count/64; i < PLOT_MASK_WORDS; ++i)
        if (mask.words[i] >> (i == count/64 ? count%64 : 0)) return false;
    return true;
}

#endif
