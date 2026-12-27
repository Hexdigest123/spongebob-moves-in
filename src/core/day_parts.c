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
#include "core/outfits.h"
#include "core/prizes.h"
#include "core/season.h"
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

enum { OUTFITS_BYTES = 8, TUXEDO_BYTES = 8, CRITIC_BYTES = 16, PRIZE_BYTES = 20, PRIZES_BYTES = 4 + PRIZE_LIMIT * PRIZE_BYTES };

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

// PRIZ: LE32 count, then kind, x, y, facing and placed for each prize in the order
// they were won. These are signed, since a prize can stand west or north of the old map.
// The original winter saves used PRIZ codes 118..131. Bill now owns layout ID 118,
// but a home is never a prize. Keep those existing PRIZ codes independent of the layout.
enum { FIRST_WINTER_CODE = 118, LAST_WINTER_CODE = 131 };
_Static_assert(WINTER_PLANT_2 == FIRST_WINTER_CODE+1 && NUTCRACKER_PLANKTON == LAST_WINTER_CODE+1,
               "Keep the original winter prize order");
_Static_assert(BILL_HOME == 118 && BOTTLE_SHOOTER == 133, "Keep the shipped layout IDs");

// New awards use their Decorations.csv DID. Add one pair here per new prize.
// The standalone prize tests register small fixture kinds below the winter range.
static const struct { int kind, did; } prize_dids[] = {
    {PINK_CORAL_TREE, 20112},
    {SILVER_TREE, 20101}
};

static int prize_code(int kind)
{
    if (kind >= WINTER_PLANT_2 && kind <= NUTCRACKER_PLANKTON) return kind-1;
    for (size_t i = 0; i < sizeof prize_dids / sizeof *prize_dids; ++i)
        if (prize_dids[i].kind == kind) return prize_dids[i].did;
    return kind < FIRST_WINTER_CODE && prize_kind(kind) ? kind : 0;
}

static int prize_from_code(int code)
{
    if (code >= FIRST_WINTER_CODE && code <= LAST_WINTER_CODE) return code+1;
    for (size_t i = 0; i < sizeof prize_dids / sizeof *prize_dids; ++i)
        if (prize_dids[i].did == code) return prize_dids[i].kind;
    return code < FIRST_WINTER_CODE && prize_kind(code) ? code : 0;
}

static size_t write_prizes(const FirstDay *day, uint8_t *data)
{
    int count = prize_count(day, -1);
    if (!count) return 0;
    put32(data, (uint32_t)count);
    for (int i = 0; i < count; ++i) {
        const Prize *prize = &day->prizes[i];
        uint8_t *p = data + 4 + PRIZE_BYTES * i;
        int code = prize_code(prize->kind);
        if (!code || prize_from_code(code) != prize->kind) return SIZE_MAX;
        put32(p, (uint32_t)code);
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
        int kind = prize_from_code(get_int(p));
        if (!kind) return false;
        day->prizes[i] = (Prize){kind, get_int(p + 4), get_int(p + 8), get_int(p + 12), get_int(p + 16)};
    }
    // A gap would drop the prizes behind it. day_valid checks everything else.
    return prize_count(day, -1) == (int)count;
}

// SEAS: signed LE32 fields. The event, the date its window opened, over, currency, claimed
// rewards, goal, told, progress, the building's placed, x, y, loaded and loading, then task,
// phase and ticks of every job. Keep the original tail of masks whenever it suffices.
// Bit 31 is never a reward. It distinguishes an extended tail from every old mask.
#define SEASON_EXT UINT32_C(0x80010000)
enum {
    SEASON_FIELDS = 13 + 3 * SEASON_HANDS,
    HAS_CHECKPOINT = 1, CLOSED = 2,
    // At most one extra word for the building's cumulative count per event.
    SEASON_WORDS = SEASON_FIELDS + 1 + 2 + (SEASON_KINDS-1)*(SEASON_DUES+1)
};
_Static_assert(SEASON_KINDS <= 256 && SEASON_DUES <= 256 && SEASON_REWARDS <= 31, "SEAS reward keys and masks");

static void season_fields(Season *s, int *fields[SEASON_FIELDS])
{
    int *own[] = {&s->id, &s->opened, &s->over, &s->count, &s->claimed, &s->goal, &s->told, &s->done,
                  &s->placed, &s->x, &s->y, &s->loaded, &s->loading};
    _Static_assert(sizeof own / sizeof *own + 3 * SEASON_HANDS == SEASON_FIELDS, "List every field");
    int n = 0;
    for (; n < SEASON_FIELDS - 3 * SEASON_HANDS; ++n) fields[n] = own[n];
    for (int i = 0; i < SEASON_HANDS; ++i) {
        fields[n++] = &s->jobs[i].task;
        fields[n++] = &s->jobs[i].job.phase;
        fields[n++] = &s->jobs[i].job.ticks;
    }
}

static size_t write_season(const FirstDay *day, uint8_t *data)
{
    if (day->season.id == NO_SEASON) return 0;
    Season s = day->season;
    int *fields[SEASON_FIELDS];
    season_fields(&s, fields);
    for (int i = 0; i < SEASON_FIELDS; ++i) put32(data + 4 * i, (uint32_t)*fields[i]);
    uint32_t masks[SEASON_KINDS] = {0};
    uint32_t flags = s.credited_until ? HAS_CHECKPOINT : 0;
    if (s.closed) flags |= CLOSED;
    bool extended = flags != 0;
    int last = 0;
    for (int id = 1; id < SEASON_COUNT; ++id)
        for (int i = 0; i < SEASON_DUES; ++i) {
            if (!s.owed[id][i]) continue;
            extended |= i >= SEASON_REWARDS || s.owed[id][i] > 1;
            if (i < SEASON_REWARDS) masks[id] |= UINT32_C(1) << i;
            last = id;
        }
    size_t n = SEASON_FIELDS;
    if (!extended) {
        for (int id = 1; id <= last; ++id) put32(data + 4*n++, masks[id]);
    } else {
        put32(data + 4*n++, SEASON_EXT | flags);
        if (flags & HAS_CHECKPOINT) {
            put32(data + 4*n++, (uint32_t)s.credited_until);
            put32(data + 4*n++, (uint32_t)(s.credited_until >> 32));
        }
        for (int id = 1; id <= last; ++id)
            for (int i = 0; i < SEASON_DUES; ++i) {
                uint32_t copies = s.owed[id][i];
                if (!copies) continue;
                uint32_t key = (uint32_t)id << 24 | (uint32_t)i << 16;
                put32(data + 4*n++, key | (copies <= UINT16_MAX ? copies : 0));
                if (copies > UINT16_MAX) put32(data + 4*n++, copies);
            }
    }
    return 4*n;
}

static bool read_season(FirstDay *day, const uint8_t *data, size_t size)
{
    size_t words = size / 4;
    if (size % 4 || words < SEASON_FIELDS || words > SEASON_WORDS) return false;
    Season *s = &day->season;
    int *fields[SEASON_FIELDS];
    season_fields(&day->season, fields);
    for (int i = 0; i < SEASON_FIELDS; ++i) *fields[i] = get_int(data + 4 * i);
    if (s->id == NO_SEASON) return false;
    size_t n = SEASON_FIELDS;
    if (n == words) return true;
    uint32_t header = get32(data + 4*n);
    if (!(header & UINT32_C(0x80000000))) {
        if (words-n >= SEASON_COUNT || !get32(data + size-4)) return false;
        for (int id = 1; n < words; ++id) {
            uint32_t mask = get32(data + 4*n++);
            if (mask >> SEASON_REWARDS) return false;
            // season_valid checks each nonzero key against its source table.
            for (int i = 0; mask; ++i, mask >>= 1) s->owed[id][i] = mask & 1u;
        }
        return true;
    }
    ++n;
    if ((header & ~(uint32_t)(HAS_CHECKPOINT|CLOSED)) != SEASON_EXT) return false;
    s->closed = (header & CLOSED) != 0;
    if (header & HAS_CHECKPOINT) {
        if (words-n < 2) return false;
        uint64_t stamp = get32(data+4*n) | ((uint64_t)get32(data+4*(n+1)) << 32);
        if (!stamp || stamp > INT64_MAX) return false;
        s->credited_until = (int64_t)stamp;
        n += 2;
    }
    unsigned previous = 0;
    bool needed = header != SEASON_EXT;
    while (n < words) {
        uint32_t row = get32(data + 4*n++);
        int id = (int)(row >> 24), i = (row >> 16) & 255;
        uint32_t copies = row & UINT16_MAX;
        if (!id || id >= SEASON_COUNT || i >= SEASON_DUES ||
            (row >> 16) <= previous) return false;
        if (!copies) {
            if (i != SEASON_LOAD || n == words) return false;
            copies = get32(data + 4*n++);
            if (copies <= UINT16_MAX) return false;
        }
        s->owed[id][i] = copies;
        previous = row >> 16;
        needed |= i >= SEASON_REWARDS || copies > 1;
    }
    return needed;
}

// SNOW: signed LE32, from the end of the opening conversation. The Fort's
// coordinates can be outside the original square. A job keeps both clocks.
enum { SNOW_FIELDS = 14 + 3 * SNOW_HANDS };

static void snow_fields(SnowWars *s, int *fields[SNOW_FIELDS])
{
    int *own[] = {&s->step, &s->told, &s->done, &s->eureka, &s->farewell, &s->owed,
                  &s->fighters, &s->fight_ticks, &s->fight_pause,
                  &s->fort, &s->x, &s->y, &s->facing, &s->rent};
    _Static_assert(sizeof own / sizeof *own + 3 * SNOW_HANDS == SNOW_FIELDS, "List every field");
    int n = 0;
    for (; n < SNOW_FIELDS - 3 * SNOW_HANDS; ++n) fields[n] = own[n];
    for (int i = 0; i < SNOW_HANDS; ++i) {
        fields[n++] = &s->hands[i].task;
        fields[n++] = &s->hands[i].ticks;
        fields[n++] = &s->hands[i].travel;
    }
}

static size_t write_snow(const FirstDay *day, uint8_t *data)
{
    if (!day->snow.step) return 0;
    SnowWars s = day->snow;
    int *fields[SNOW_FIELDS];
    snow_fields(&s, fields);
    for (int i = 0; i < SNOW_FIELDS; ++i) put32(data + 4 * i, (uint32_t)*fields[i]);
    return 4 * SNOW_FIELDS;
}

static bool read_snow(FirstDay *day, const uint8_t *data, size_t size)
{
    if (size != 4 * SNOW_FIELDS) return false;
    int *fields[SNOW_FIELDS];
    snow_fields(&day->snow, fields);
    for (int i = 0; i < SNOW_FIELDS; ++i) *fields[i] = get_int(data + 4 * i);
    return day->snow.step != 0;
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
    {"SEAS", write_season, read_season},
    {"SNOW", write_snow, read_snow}
};
enum { PART_COUNT = (int)(sizeof parts / sizeof *parts) };
_Static_assert(IMAGE_AT + 4 + PART_COUNT * PART_HEADER + OUTFITS_BYTES + TUXEDO_BYTES + CRITIC_BYTES +
               PRIZES_BYTES + 4 * (SEASON_WORDS + SNOW_FIELDS) + 4 <= DAY_PART_BYTES,
               "Make room for every part");

/* ---- the wrapper ---------------------------------------------------------- */

size_t day_encode(const FirstDay *day, uint8_t data[DAY_SAVE_BYTES])
{
    if (!day || !data) return 0;
    size_t image = day_encode_image(day, data);
    if (!image) return 0;
    uint8_t *start = data + IMAGE_AT + image + 4, *p = start;
    uint32_t count = 0;
    for (int i = 0; i < PART_COUNT; ++i) {
        size_t size = parts[i].write(day, p + PART_HEADER);
        if (size == SIZE_MAX) return 0;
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
    FirstDay next;
    if (!day_decode_image(&next, data + IMAGE_AT, image, outer_parcels, outer_cleared, layout)) return false;
    size_t at = IMAGE_AT + image + 4;
    uint32_t count = get32(data + at - 4);
    if (!count || count > PART_COUNT) return false;
    int row = 0;
    for (uint32_t n = 0; n < count; ++n, ++row) {
        if (end - at < PART_HEADER) return false;
        while (row < PART_COUNT && memcmp(data + at, parts[row].tag, 4)) ++row;
        size_t bytes = get32(data + at + 4);
        at += PART_HEADER;
        if (row == PART_COUNT || !bytes || bytes > end - at || !parts[row].read(&next, data + at, bytes)) return false;
        at += bytes;
    }
    if (at != end || !day_valid(&next)) return false;
    *day = next;
    return true;
}
