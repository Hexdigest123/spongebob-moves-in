#include "core/toy_progress.h"

#include <string.h>

// Version 1 fixes the phase codes, site bits, station slots and recipe order.
enum { VERSION = 1, KITCHEN = 27 };
_Static_assert(TOY_NEW == 0 && TOY_ACTIVE == 1 && TOY_TIMEOUT == 2 &&
               TOY_PAUSED == 3 && TOY_CAPTURED == 4 && TOY_RETIRED == 5, "phase codes");
_Static_assert(TOY_SITES == 11 && TOY_EPISODES == 3 && TOY_DISCOVERIES == 11 &&
               TOY_STATIONS == 8 && TOY_PRODUCTS == 31 &&
               KITCHEN + 85 == TOY_PROGRESS_BYTES, "Toy Factory payload layout");

static void put16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void put32(uint8_t *p, uint32_t value)
{
    put16(p,(uint16_t)value);
    put16(p+2,(uint16_t)(value >> 16));
}

static uint16_t get16(const uint8_t *p)
{
    return p[0] | (uint16_t)p[1] << 8;
}

static uint32_t get32(const uint8_t *p)
{
    return get16(p) | (uint32_t)get16(p+2) << 16;
}

static void write_kitchen(const ToyKitchen *k, uint8_t *p)
{
    put32(p,k->random);
    put32(p+4,k->serial);
    for (int i = 0; i < TOY_STATIONS; ++i) {
        put16(p+8+4*i,k->batch[i].did);
        put16(p+10+4*i,k->batch[i].ticks);
    }
    put16(p+40,k->learned);
    put16(p+42,k->owed_dish);
    put16(p+44,k->owed_unit);
    put16(p+46,k->owed_recipe);
    p[48] = k->owed_bonus;
    memcpy(p+49,k->stock,TOY_PRODUCTS);
    p[80] = k->fruit[0];
    p[81] = k->fruit[1];
    p[82] = k->misses;
    p[83] = k->wave;
    p[84] = k->irritable;
}

static void read_kitchen(ToyKitchen *k, const uint8_t *p)
{
    k->random = get32(p);
    k->serial = get32(p+4);
    for (int i = 0; i < TOY_STATIONS; ++i) {
        k->batch[i].did = get16(p+8+4*i);
        k->batch[i].ticks = get16(p+10+4*i);
    }
    k->learned = get16(p+40);
    k->owed_dish = get16(p+42);
    k->owed_unit = get16(p+44);
    k->owed_recipe = get16(p+46);
    k->owed_bonus = p[48];
    memcpy(k->stock,p+49,TOY_PRODUCTS);
    k->fruit[0] = p[80];
    k->fruit[1] = p[81];
    k->misses = p[82];
    k->wave = p[83];
    k->irritable = p[84];
}

size_t toy_progress_write(const ToyQuests *q, uint8_t *data, size_t room)
{
    if (!toy_quests_valid(q)) return SIZE_MAX;
    if (q->phase == TOY_NEW) return 0;
    if (!data || room < TOY_PROGRESS_BYTES) return SIZE_MAX;
    data[0] = VERSION;
    put32(data+1,q->opened);
    put32(data+5,q->goal);
    put16(data+9,q->line);
    put16(data+11,q->reading);
    put16(data+13,q->owned);
    put16(data+15,q->placed);
    put16(data+17,q->built);
    put16(data+19,q->build_ticks);
    data[21] = q->phase;
    data[22] = q->quiet;
    data[23] = q->count;
    data[24] = q->earned;
    data[25] = q->paid;
    data[26] = q->given;
    write_kitchen(&q->kitchen,data+KITCHEN);
    return TOY_PROGRESS_BYTES;
}

bool toy_progress_read(ToyQuests *q, const uint8_t *data, size_t size)
{
    if (!q || !data || size != TOY_PROGRESS_BYTES || data[0] != VERSION) return false;
    uint32_t opened = get32(data+1), goal = get32(data+5);
    if (opened > INT32_MAX || goal > INT32_MAX) return false;
    ToyQuests next = {
        .opened=(int32_t)opened, .goal=(int32_t)goal,
        .line=get16(data+9), .reading=get16(data+11),
        .owned=get16(data+13), .placed=get16(data+15), .built=get16(data+17),
        .build_ticks=get16(data+19), .phase=data[21], .quiet=data[22], .count=data[23],
        .earned=data[24], .paid=data[25], .given=data[26]
    };
    read_kitchen(&next.kitchen,data+KITCHEN);

    // The writer uses the controller's full validation and omits TOY_NEW.
    uint8_t canonical[TOY_PROGRESS_BYTES];
    if (toy_progress_write(&next,canonical,sizeof canonical) != size ||
        memcmp(canonical,data,size)) return false;
    next.revision = q->revision;
    toy_interrupt(&next);
    *q = next;
    return true;
}
