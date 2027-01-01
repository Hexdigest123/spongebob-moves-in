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

enum { OUTFITS_BYTES = 8, SPECIAL_BYTES = 4, OUTFIT_JOB_BYTES = 12, TUXEDO_BYTES = 8, CRITIC_BYTES = 16,
       PRIZE_BYTES = 20, PRIZES_BYTES = 4 + PRIZE_LIMIT * PRIZE_BYTES };

// OUTF: two LE32 masks, owned and worn. Bits are Outfit numbers. A third one follows while
// somebody has a special wish, with bits at outfit owners' resident IDs. The image keeps his usual wish.
static size_t write_outfits(const FirstDay *day, uint8_t *data, size_t room)
{
    if (!day->outfits) return 0;
    uint32_t special = 0;
    for (int who = 0; who < RESIDENT_COUNT && who < 32; ++who)
        if (day->usual_wish[who]) special |= UINT32_C(1) << who;
    size_t size = OUTFITS_BYTES + (special ? SPECIAL_BYTES : 0);
    if (room < size) return SIZE_MAX;
    put32(data, day->outfits);
    put32(data + 4, day->outfits_worn);
    if (special) put32(data + OUTFITS_BYTES, special);
    return size;
}

static bool read_outfits(FirstDay *day, const uint8_t *data, size_t size)
{
    bool asking = size == OUTFITS_BYTES + SPECIAL_BYTES;
    if (size != OUTFITS_BYTES && !asking) return false;
    day->outfits = get32(data);
    day->outfits_worn = get32(data + 4);
    uint32_t special = asking ? get32(data + OUTFITS_BYTES) : 0;
    if (!day->outfits || !outfits_valid(day) || (asking && !special) || (special & ~outfit_owner_mask())) return false;
    // Even a later image lets us check the masks against the worn outfits.
    // Defer the meal and recipe checks until we know the image was decoded.
    for (int who = 0; who < RESIDENT_COUNT && who < 32; ++who) {
        if (!(special & (UINT32_C(1) << who))) continue;
        if (!outfit_wish(outfit_worn(day,who))) return false;
        day->usual_wish[who] = day->wishes[who].food + 1;
    }
    return true;
}

// OJOB: LE32 task number, phase and ticks for each job of an outfit that's under way or resting.
static size_t write_outfit_jobs(const FirstDay *day, uint8_t *data, size_t room)
{
    int rows[OUTFIT_JOB_COUNT], count = 0;
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) {
        IndoorJob job = day->outfit_jobs[i];
        if (job.phase != WORK_IDLE || job.ticks) rows[count++] = i;
    }
    size_t size = (size_t)count * OUTFIT_JOB_BYTES;
    if (room < size) return SIZE_MAX;
    for (int row = 0; row < count; ++row) {
        int i = rows[row];
        IndoorJob job = day->outfit_jobs[i];
        uint8_t *p = data + row * OUTFIT_JOB_BYTES;
        put32(p, (uint32_t)outfit_job_defs[i].did);
        put32(p + 4, (uint32_t)job.phase);
        put32(p + 8, (uint32_t)job.ticks);
    }
    return size;
}

static bool read_outfit_jobs(FirstDay *day, const uint8_t *data, size_t size)
{
    if (size % OUTFIT_JOB_BYTES) return false;
    int row = 0;
    for (const uint8_t *p = data; p < data + size; p += OUTFIT_JOB_BYTES, ++row) {
        while (row < OUTFIT_JOB_COUNT && (uint32_t)outfit_job_defs[row].did != get32(p)) ++row;
        if (row == OUTFIT_JOB_COUNT || get32(p + 4) > INT_MAX || get32(p + 8) > INT_MAX) return false;
        IndoorJob job = {(int)get32(p + 4), (int)get32(p + 8)};
        if (job.phase == WORK_IDLE && !job.ticks) return false;
        day->outfit_jobs[row] = job;
    }
    return true;
}

// TUXE: LE32 phase and ticks of Squidward's search.
static size_t write_tuxedo(const FirstDay *day, uint8_t *data, size_t room)
{
    if (day->tuxedo.phase == WORK_IDLE) return 0;
    if (room < TUXEDO_BYTES) return SIZE_MAX;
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
static size_t write_critic(const FirstDay *day, uint8_t *data, size_t room)
{
    const CriticVisit *v = &day->critic;
    if (!v->phase && !v->done) return 0;
    if (room < CRITIC_BYTES) return SIZE_MAX;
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

// PRIZ: LE32 count, then code, x, y, facing and placed for each prize in the order
// they were won. These are signed, since a prize can stand west or north of the old map.
static size_t write_prizes(const FirstDay *day, uint8_t *data, size_t room)
{
    int count = prize_count(day, -1);
    if (!count) return 0;
    if ((unsigned)count > PRIZE_LIMIT || room < 4 + PRIZE_BYTES * (size_t)count) return SIZE_MAX;
    put32(data, (uint32_t)count);
    for (int i = 0; i < count; ++i) {
        const Prize *prize = &day->prizes[i];
        uint8_t *p = data + 4 + PRIZE_BYTES * i;
        int code = prize_code(prize->kind);
        if (!code) return SIZE_MAX;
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
    return true;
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

static size_t write_season(const FirstDay *day, uint8_t *data, size_t room)
{
    if (day->season.id == NO_SEASON) return 0;
    Season s = day->season;
    uint32_t masks[SEASON_KINDS] = {0};
    uint32_t flags = s.credited_until ? HAS_CHECKPOINT : 0;
    if (s.closed) flags |= CLOSED;
    bool extended = flags != 0;
    size_t tail = 1 + (s.credited_until ? 2 : 0);
    int last = 0;
    for (int id = 1; id < SEASON_COUNT; ++id)
        for (int i = 0; i < SEASON_DUES; ++i) {
            if (!s.owed[id][i]) continue;
            if (s.owed[id][i] > UINT16_MAX && i != SEASON_LOAD) return SIZE_MAX;
            tail += s.owed[id][i] > UINT16_MAX ? 2 : 1;
            extended |= i >= SEASON_REWARDS || s.owed[id][i] > 1;
            if (i < SEASON_REWARDS) masks[id] |= UINT32_C(1) << i;
            last = id;
        }
    if (!extended) tail = (size_t)last;
    if (SEASON_FIELDS + tail > room / 4) return SIZE_MAX;
    int *fields[SEASON_FIELDS];
    season_fields(&s, fields);
    for (int i = 0; i < SEASON_FIELDS; ++i) put32(data + 4 * i, (uint32_t)*fields[i]);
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

static size_t write_snow(const FirstDay *day, uint8_t *data, size_t room)
{
    if (!day->snow.step) return 0;
    if (room < 4 * SNOW_FIELDS) return SIZE_MAX;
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
    size_t maximum;
    // Check room before writing. Zero omits a part; SIZE_MAX fails the save.
    size_t (*write)(const FirstDay *day, uint8_t *data, size_t room);
    bool (*read)(FirstDay *day, const uint8_t *data, size_t size); // day_valid follows
} DayPart;

// Append in wire order. One list supplies both the dispatch table and its bound.
#define STORY_PARTS(X) \
    X("OUTF", outfits, OUTFITS_BYTES + SPECIAL_BYTES) \
    X("OJOB", outfit_jobs, OUTFIT_JOB_COUNT * OUTFIT_JOB_BYTES) \
    X("TUXE", tuxedo, TUXEDO_BYTES) \
    X("CRIT", critic, CRITIC_BYTES) \
    X("PRIZ", prizes, PRIZES_BYTES) \
    X("SEAS", season, 4 * SEASON_WORDS) \
    X("SNOW", snow, 4 * SNOW_FIELDS)
#ifndef DAY_PARTS // save_capacity_test substitutes one part that fills the entire budget.
#define DAY_PARTS STORY_PARTS
#endif
#define PART_ROW(tag, name, maximum) {tag, maximum, write_##name, read_##name},
#define PART_BYTES(tag, name, maximum) + PART_HEADER + (maximum)
static const DayPart parts[] = { DAY_PARTS(PART_ROW) };
enum { PART_COUNT = (int)(sizeof parts / sizeof *parts) };
_Static_assert(IMAGE_AT + 4 + 4 DAY_PARTS(PART_BYTES) <= DAY_PART_BYTES,
               "Make room for every part");

/* ---- the wrapper ---------------------------------------------------------- */

// The image refuses a dish that its resident never orders on his own, so it gets the usual wishes.
static size_t encode_image(const FirstDay *day, uint8_t *data)
{
    int who = 0;
    while (who < RESIDENT_COUNT && !day->usual_wish[who]) ++who;
    if (who == RESIDENT_COUNT) return day_encode_image(day, data);
    if (!day_valid(day)) return 0;
    FirstDay plain = *day;
    for (; who < RESIDENT_COUNT; ++who) {
        if (!plain.usual_wish[who]) continue;
        plain.wishes[who].food = plain.usual_wish[who] - 1;
        plain.usual_wish[who] = 0;
    }
    return day_encode_image(&plain, data);
}

size_t day_encode(const FirstDay *day, uint8_t data[DAY_SAVE_BYTES])
{
    if (!day || !data) return 0;
    size_t image = encode_image(day, data);
    if (!image || image > DAY_IMAGE_BYTES) return 0;
    uint8_t *start = data + IMAGE_AT + image + 4, *p = start;
    size_t left = DAY_PART_BYTES - IMAGE_AT - 4 - 4; // count and final checksum
    uint32_t count = 0;
    for (int i = 0; i < PART_COUNT; ++i) {
        size_t room = parts[i].maximum;
        if (left < PART_HEADER || room > left - PART_HEADER) return 0;
        size_t size = parts[i].write(day, p + PART_HEADER, room);
        if (size > room) return 0;
        if (!size) continue;
        memcpy(p, parts[i].tag, 4);
        put32(p + 4, (uint32_t)size);
        p += PART_HEADER + size;
        left -= PART_HEADER + size;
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

bool day_intact(const uint8_t *data, size_t size)
{
    return data && size > 8 && get32(data + size - 4) == checksum(data, size - 4);
}

// For diagnostics only, keep checking the wrapper after an unknown tag.
// The loader must reject it even if every other part is valid.
static bool read_parts(FirstDay *day, const uint8_t *data, size_t at, size_t end, bool *unknown)
{
    uint32_t count = get32(data + at - 4);
    if (!count || count > (end - at) / (PART_HEADER + 1) || count > DAY_PART_BYTES / PART_HEADER)
        return false;
    size_t start = at;
    int first = 0;
    for (uint32_t n = 0; n < count; ++n) {
        if (end - at < PART_HEADER) return false;
        const uint8_t *tag = data + at;
        size_t bytes = get32(tag + 4);
        at += PART_HEADER;
        if (!bytes || bytes > end - at) return false;
        int row = 0;
        while (row < PART_COUNT && memcmp(tag, parts[row].tag, 4)) ++row;
        if (row == PART_COUNT) {
            if (!unknown) return false;
            for (int i = 0; i < 4; ++i)
                if (tag[i] < 'A' || tag[i] > 'Z') return false;
            // Only scan already checked records. Repeated tags are damage.
            for (size_t prev = start; prev < at - PART_HEADER; prev += PART_HEADER + get32(data + prev + 4))
                if (!memcmp(data + prev, tag, 4)) return false;
            *unknown = true;
        } else {
            if (row < first || bytes > parts[row].maximum ||
                !parts[row].read(day, data + at, bytes)) return false;
            first = row + 1;
        }
        at += bytes;
    }
    return at == end;
}

static bool finish_parts(FirstDay *day)
{
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (!day->usual_wish[who]) continue;
        day->usual_wish[who] = 0;
        if (!day_restore_special_wish(day,who)) return false;
    }
    return day_valid(day);
}

bool day_decode_city(FirstDay *day, const uint8_t *data, size_t size, int outer_parcels,
                     bool outer_cleared, const DayLayout *layout)
{
    if (!day || !data || size < 4 || size > DAY_SAVE_BYTES) return false;
    if (memcmp(data, "BBF1", 4))
        return day_decode_image(day, data, size, outer_parcels, outer_cleared, layout);
    if (size < IMAGE_AT + 4 + 4) return false;
    size_t end = size - 4, image = get32(data + 4);
    if (image > end - IMAGE_AT - 4 || size - image > DAY_PART_BYTES ||
        !day_intact(data, size)) return false;
    FirstDay next;
    if (!day_decode_image(&next, data + IMAGE_AT, image, outer_parcels, outer_cleared, layout)) return false;
    if (!read_parts(&next, data, IMAGE_AT + image + 4, end, NULL) || !finish_parts(&next)) return false;
    *day = next;
    return true;
}

static bool later_image(const uint8_t *data)
{
    return !memcmp(data, "BBE", 3) && data[3] > 'F' && data[3] <= 'Z';
}

bool day_newer(const uint8_t *data, size_t size)
{
    return day_newer_city(data, size, 0, false, NULL);
}

bool day_newer_city(const uint8_t *data, size_t size, int outer_parcels,
                    bool outer_cleared, const DayLayout *layout)
{
    // Only extrapolate the two established version sequences. An arbitrary
    // magic that sorts after BBEF isn't evidence of a newer save.
    if (size < IMAGE_AT + 4 + 4 || !day_intact(data, size)) return false;
    if (memcmp(data, "BBF", 3)) return later_image(data);
    if (data[3] != '1') return (data[3] >= '2' && data[3] <= '9') ||
                               (data[3] >= 'A' && data[3] <= 'Z');

    size_t end = size - 4, image = get32(data + 4);
    if (image < 4 || image > end - IMAGE_AT - 4) return false;
    const uint8_t *base = data + IMAGE_AT;
    bool later = later_image(base);
    // Known parts can depend on the restored town (e.g. the winter checkpoint
    // must lead saved_at). Only a genuinely later image lacks that context.
    FirstDay scratch = {0};
    if (later ? !day_intact(base, image) :
        !day_decode_image(&scratch, base, image, outer_parcels, outer_cleared, layout)) return false;
    bool unknown = false;
    if (!read_parts(&scratch, data, IMAGE_AT + image + 4, end, &unknown)) return false;
    return later || (unknown && finish_parts(&scratch));
}
