/* Optional parts of a Story save, for features that most towns never use.
 *
 * BBF1 wraps a complete older Story image: the four letters, LE32 image size,
 * the image with its own checksum, LE32 part count, then for each part a
 * four-letter tag, LE32 size and that many bytes. FNV-1a over all of it follows.
 * Parts come in table order, at most once each and never empty. An unknown tag
 * belongs to a newer build, so the file is refused and stays as it is.
 *
 * To save something new, add a row here. Don't add fields to the old image.
 * A town without any part keeps the older format byte for byte. */
#include "core/day_codec.h"
#include "core/drops.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include <limits.h>
#include <string.h>

enum { IMAGE_AT = 8, PART_HEADER = 8 };

static void put32(uint8_t *p, uint32_t value)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (8 * i));
}

static uint32_t get32(const uint8_t *p)
{
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) value |= (uint32_t)p[i] << (8 * i);
    return value;
}

static int get_int(const uint8_t *p)
{
    uint32_t v = get32(p);
    return v > INT_MAX ? -1 - (int)(UINT32_MAX - v) : (int)v;
}

static uint32_t checksum(const uint8_t *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; ++i) hash = (hash ^ data[i]) * 16777619u;
    return hash;
}

/* ---- the parts ------------------------------------------------------------ */

enum { OUTFITS_BYTES = 8, TUXEDO_BYTES = 8, CRITIC_BYTES = 16,
       PRIZE_BYTES = 20, PRIZES_BYTES = 4 + PRIZE_LIMIT * PRIZE_BYTES,
       DROP_BYTES = 20*DROP_LIMIT, SUPPLY_BYTES = 16, SHIP_BYTES = 16 };

// OUTF: two LE32 masks, owned and worn. Bits are Outfit numbers.
static size_t write_outfits(const FirstDay *day, uint8_t *data)
{
    if (!day->outfits) return 0;
    put32(data, day->outfits);
    put32(data + 4, day->outfits_worn);
    return OUTFITS_BYTES;
}

static bool read_outfits(FirstDay *day, const uint8_t *data, size_t size)
{
    if (size != OUTFITS_BYTES) return false;
    day->outfits = get32(data);
    day->outfits_worn = get32(data + 4);
    return day->outfits != 0;
}

// TUXE: LE32 phase and ticks of Squidward's search.
static size_t write_tuxedo(const FirstDay *day, uint8_t *data)
{
    if (day->tuxedo.phase == WORK_IDLE) return 0;
    put32(data, (uint32_t)day->tuxedo.phase);
    put32(data + 4, (uint32_t)day->tuxedo.ticks);
    return TUXEDO_BYTES;
}

static bool read_tuxedo(FirstDay *day, const uint8_t *data, size_t size)
{
    if (size != TUXEDO_BYTES || get32(data) > INT_MAX || get32(data + 4) > INT_MAX) return false;
    day->tuxedo = (IndoorJob){(int)get32(data), (int)get32(data + 4)};
    return day->tuxedo.phase != WORK_IDLE;
}

// CRIT: four LE32 numbers for the critic's visits, in the order of CriticVisit.
static size_t write_critic(const FirstDay *day, uint8_t *data)
{
    const CriticVisit *v = &day->critic;
    if (!v->phase && !v->done) return 0;
    const int fields[] = {v->phase, v->ticks, v->done, v->cooldown};
    for (int i = 0; i < 4; ++i) put32(data + 4 * i, (uint32_t)fields[i]);
    return CRITIC_BYTES;
}

static bool read_critic(FirstDay *day, const uint8_t *data, size_t size)
{
    if (size != CRITIC_BYTES) return false;
    CriticVisit *v = &day->critic;
    int *fields[] = {&v->phase, &v->ticks, &v->done, &v->cooldown};
    for (int i = 0; i < 4; ++i) {
        uint32_t value = get32(data + 4 * i);
        if (value > INT_MAX) return false;
        *fields[i] = (int)value;
    }
    return v->phase || v->done;
}

// DROP: fixed slots of id, item, signed cell x/y and list-only flag.
static size_t write_drops(const FirstDay *d, uint8_t *p)
{
    if (!drop_count(d)) return 0;
    for (int i = 0; i < DROP_LIMIT; ++i, p += 20) {
        StreetDrop a = d->drops[i];
        put32(p,a.id);
        put32(p+4,a.item);
        put32(p+8,a.at.x);
        put32(p+12,a.at.y);
        put32(p+16,a.stored);
    }
    return DROP_BYTES;
}

static bool read_drops(FirstDay *d, const uint8_t *p, size_t size)
{
    if (size != DROP_BYTES) return false;
    for (int i = 0; i < DROP_LIMIT; ++i, p += 20) {
        if (get32(p) > INT_MAX || get32(p+16) > 1) return false;
        d->drops[i] = (StreetDrop){(int)get32(p),get_int(p+4),
                                  {get_int(p+8),get_int(p+12)},get32(p+16)};
    }
    return drop_count(d) > 0;
}

static bool layout_valid(const FirstDay *d)
{
    Town town;
    return !drop_count(d) || (day_town(d,&town) && drops_valid(d,&town,NULL));
}

// SUPL: three lifetime supplies, unsold parts and the two small counts
// for legacy pickups. The last byte is reserved.
static size_t write_supply(const FirstDay *d, uint8_t *p)
{
    StreetSupply s = d->supply;
    if (!(s.kelp || s.fries || s.shakes || s.parts || s.toast || s.chum)) return 0;
    put32(p,s.kelp);
    put32(p+4,s.fries);
    put32(p+8,s.shakes);
    p[12] = (uint8_t)s.parts;
    p[13] = (uint8_t)s.toast;
    p[14] = (uint8_t)s.chum;
    p[15] = 0;
    return SUPPLY_BYTES;
}

static bool read_supply(FirstDay *d, const uint8_t *p, size_t size)
{
    if (size != SUPPLY_BYTES || p[15] || get32(p) > INT_MAX ||
        get32(p+4) > INT_MAX || get32(p+8) > INT_MAX) return false;
    d->supply = (StreetSupply){(int)get32(p),(int)get32(p+4),(int)get32(p+8),p[12],p[13],p[14]};
    return get32(p) || get32(p+4) || get32(p+8) || get32(p+12);
}

static size_t write_ship(const FirstDay *d, uint8_t *p)
{
    if (!d->ship_start) return 0;
    put32(p,(uint32_t)d->ship_start);
    put32(p+4,(uint32_t)(d->ship_start >> 32));
    put32(p+8,(uint32_t)d->ship_ms);
    put32(p+12,(uint32_t)(d->ship_ms >> 32));
    return SHIP_BYTES;
}

static bool read_ship(FirstDay *d, const uint8_t *p, size_t size)
{
    if (size != SHIP_BYTES || get32(p+4) > INT32_MAX || get32(p+12) > INT32_MAX) return false;
    d->ship_start = (int64_t)get32(p+4) << 32 | get32(p);
    d->ship_ms = (int64_t)get32(p+12) << 32 | get32(p+8);
    return d->ship_start > 0;
}

// PRIZ: LE32 count, then kind, x, y, facing and placed for each prize in the order
// they were won. These are signed, since a prize can stand west or north of the old map.
static size_t write_prizes(const FirstDay *day, uint8_t *data)
{
    int count = prize_count(day, -1);
    if (!count) return 0;
    put32(data, (uint32_t)count);
    for (int i = 0; i < count; ++i) {
        const Prize *prize = &day->prizes[i];
        uint8_t *p = data + 4 + PRIZE_BYTES * i;
        put32(p, (uint32_t)prize->kind);
        put32(p + 4, (uint32_t)prize->x);
        put32(p + 8, (uint32_t)prize->y);
        put32(p + 12, (uint32_t)prize->facing);
        put32(p + 16, (uint32_t)prize->placed);
    }
    return 4 + PRIZE_BYTES * (size_t)count;
}

static bool read_prizes(FirstDay *day, const uint8_t *data, size_t size)
{
    if (size < 4) return false;
    uint32_t count = get32(data);
    if (!count || count > PRIZE_LIMIT || size != 4 + PRIZE_BYTES * (size_t)count) return false;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *p = data + 4 + PRIZE_BYTES * (size_t)i;
        day->prizes[i] = (Prize){get_int(p), get_int(p + 4), get_int(p + 8), get_int(p + 12), get_int(p + 16)};
    }
    // A gap would drop the prizes behind it. day_valid checks everything else.
    return prize_count(day, -1) == (int)count;
}

typedef struct {
    char tag[5];
    // Returns the number of bytes, or zero when there's nothing to keep.
    size_t (*write)(const FirstDay *day, uint8_t *data);
    bool (*read)(FirstDay *day, const uint8_t *data, size_t size); // day_valid follows
} DayPart;

// Append new parts. Raise DAY_PART_BYTES in day_codec.h if they need more room.
static const DayPart parts[] = {
    {"OUTF", write_outfits, read_outfits},
    {"TUXE", write_tuxedo, read_tuxedo},
    {"CRIT", write_critic, read_critic},
    {"PRIZ", write_prizes, read_prizes},
    {"DROP", write_drops, read_drops},
    {"SUPL", write_supply, read_supply},
    {"SHIP", write_ship, read_ship}
};
enum { PART_COUNT = (int)(sizeof parts / sizeof *parts) };
_Static_assert(IMAGE_AT + 4 + PART_COUNT * PART_HEADER + OUTFITS_BYTES + TUXEDO_BYTES + CRITIC_BYTES +
               PRIZES_BYTES + DROP_BYTES + SUPPLY_BYTES + SHIP_BYTES + 4 <= DAY_PART_BYTES,
               "Make room for every part");

/* ---- the wrapper ---------------------------------------------------------- */

size_t day_encode(const FirstDay *day, uint8_t data[DAY_SAVE_BYTES])
{
    if (!day || !data) return 0;
    size_t image = day_encode_image(day, data);
    if (!image || !layout_valid(day)) return 0;
    uint8_t *start = data + IMAGE_AT + image + 4, *p = start;
    uint32_t count = 0;
    for (int i = 0; i < PART_COUNT; ++i) {
        size_t size = parts[i].write(day, p + PART_HEADER);
        if (!size) continue;
        memcpy(p, parts[i].tag, 4);
        put32(p + 4, (uint32_t)size);
        p += PART_HEADER + size;
        ++count;
    }
    if (!count) return image;
    memmove(data + IMAGE_AT, data, image);
    memcpy(data, "BBF1", 4);
    put32(data + 4, (uint32_t)image);
    put32(start - 4, count);
    size_t size = (size_t)(p - data);
    put32(p, checksum(data, size));
    return size + 4;
}

bool day_decode(FirstDay *day, const uint8_t *data, size_t size)
{
    return day_decode_city(day, data, size, 0, false, NULL);
}

bool day_decode_city(FirstDay *day, const uint8_t *data, size_t size, int outer_parcels,
                     bool outer_cleared, const DayLayout *layout)
{
    if (!day || !data || size < 4 || size > DAY_SAVE_BYTES) return false;
    if (memcmp(data, "BBF1", 4))
        return day_decode_image(day, data, size, outer_parcels, outer_cleared, layout);
    if (size < IMAGE_AT + 4 + 4) return false;
    size_t end = size - 4, image = get32(data + 4);
    if (image > end - IMAGE_AT - 4 || get32(data + end) != checksum(data, end)) return false;
    // Validate the directory before parsing the image. External supplies
    // must be known when checking the original inventory, also in a City.
    FirstDay next = {0};
    const uint8_t *body[PART_COUNT] = {0};
    size_t at = IMAGE_AT + image + 4;
    uint32_t count = get32(data + at - 4);
    if (!count || count > PART_COUNT) return false;
    int row = 0;
    for (uint32_t n = 0; n < count; ++n, ++row) {
        if (end - at < PART_HEADER) return false;
        while (row < PART_COUNT && memcmp(data + at, parts[row].tag, 4)) ++row;
        size_t bytes = get32(data + at + 4);
        at += PART_HEADER;
        if (row == PART_COUNT || !bytes || bytes > end - at) return false;
        if (parts[row].read == read_supply) {
            if (!read_supply(&next,data+at,bytes)) return false;
        } else body[row] = data + at;
        at += bytes;
    }
    if (at != end || !day_restore_image(&next,data+IMAGE_AT,image,outer_parcels,outer_cleared,
                                        layout,&next.supply)) return false;
    for (int i = 0; i < PART_COUNT; ++i)
        if (body[i] && !parts[i].read(&next,body[i],get32(body[i]-4))) return false;
    if (!day_valid(&next) || !layout_valid(&next)) return false;
    *day = next;
    return true;
}
