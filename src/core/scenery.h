#ifndef TOWN_SCENERY_SEED_H
#define TOWN_SCENERY_SEED_H

#include <stdint.h>

// Keep the generated town's original root distribution in sync with open
// sand searches. Only the middle bands survive buying a parcel.
enum { REEF_END = 36, RARE_END = 44, CLUMP_END = 112, OWNED_END = 192,
       SMALL_END = 248, WILD_END = 300 };

static inline uint32_t cell_hash(int x, int y)
{
    uint32_t h = (uint32_t)x * 0x8da6b343u ^ (uint32_t)y * 0xd8163841u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    h *= 0x297a2d39u;
    h ^= h >> 15;
    return h;
}

static inline uint32_t root_hash(int x, int y) { return cell_hash(x + 97, y + 149); }

#endif
