#ifndef TOWN_PLOT_MASK_H
#define TOWN_PLOT_MASK_H

#include <stdbool.h>
#include <stdint.h>

// Keep the original low word addressable by existing callers. Seam ordinals
// start after the three opening plots; planting ordinals include those plots.
enum { PLOT_MASK_BITS = 128 };

static inline bool plot_mask_has(uint64_t low, uint64_t high, unsigned index)
{
    return index < PLOT_MASK_BITS && ((index < 64 ? low : high) & (UINT64_C(1) << (index % 64)));
}

static inline void plot_mask_set(uint64_t *low, uint64_t *high, unsigned index, bool value)
{
    if (index >= PLOT_MASK_BITS) return;
    uint64_t *word = index < 64 ? low : high;
    uint64_t bit = UINT64_C(1) << (index % 64);
    if (value) *word |= bit;
    else *word &= ~bit;
}

// Reject every bit at or above count, including at a word boundary.
static inline bool plot_mask_fits(uint64_t low, uint64_t high, unsigned count)
{
    if (count < 64) return !high && !(low >> count);
    if (count < PLOT_MASK_BITS) return !(high >> (count - 64));
    return count == PLOT_MASK_BITS;
}

#endif
