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
static size_t write_outfits(const FirstDay *day, uint8_t *data, size_t room)
{
    if (!day->outfits) return 0;
    if (room < OUTFITS_BYTES) return SIZE_MAX;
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

// PRIZ: LE32 count, then kind, x, y, facing and placed for each prize in the order
// they were won. These are signed, since a prize can stand west or north of the old map.
// The original winter saves used PRIZ codes 118..131. Bill now owns layout ID 118,
// but a home is never a prize. Keep those existing PRIZ codes independent of the layout.
enum { FIRST_WINTER_CODE = 118, LAST_WINTER_CODE = 131 };
_Static_assert(WINTER_PLANT_2 == FIRST_WINTER_CODE+1 && NUTCRACKER_PLANKTON == LAST_WINTER_CODE+1,
               "Keep the original winter prize order");

// Only PRIZ uses these supplied DIDs. The Sandbox and City still use the
// catalog and permanent slots. Never accept the catalog number as an alias.
static const struct { int kind, code; } prize_codes[] = {
    {CLIMBING_WALL,20401}, {KARATE_DOJO,20402}, {COLISEUM,20403}, {TETHERBALL,20404},
    {VOLLEYBALL_COURT,20405}, {SPIN_CLASS,20406}, {HALF_PIPE,20407}, {DANCE_STUDIO,20408},
    {SWIMMING_POOL,20409}, {GILDED_TORCH,20410}
};

static int prize_code(int kind)
{
    if (kind >= WINTER_PLANT_2 && kind <= NUTCRACKER_PLANKTON) return kind-1;
    for (size_t i = 0; i < sizeof prize_codes / sizeof *prize_codes; ++i)
        if (prize_codes[i].kind == kind) return prize_codes[i].code;
    return kind; // The small test-only table uses its original numbers.
}

static int prize_from_code(int code)
{
    if (code >= FIRST_WINTER_CODE && code <= LAST_WINTER_CODE) return code+1;
    if (code == LAST_WINTER_CODE+1) return 0;
    for (size_t i = 0; i < sizeof prize_codes / sizeof *prize_codes; ++i) {
        if (prize_codes[i].code == code) return prize_codes[i].kind;
        if (prize_codes[i].kind == code) return 0;
    }
    return code;
}

static size_t write_prizes(const FirstDay *day, uint8_t *data, size_t room)
{
    int count = prize_count(day, -1);
    if (!count) return 0;
    if ((unsigned)count > PRIZE_LIMIT || room < 4 + PRIZE_BYTES * (size_t)count) return SIZE_MAX;
    put32(data, (uint32_t)count);
    for (int i = 0; i < count; ++i) {
        const Prize *prize = &day->prizes[i];
        uint8_t *p = data + 4 + PRIZE_BYTES * i;
        put32(p, (uint32_t)prize_code(prize->kind));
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
        if (!prize_kind(kind)) return false;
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

// GAME: signed LE32 fields. Cans on the shelves by kind, ticks to the next one, its kind, the round
// of the Games, the first one here, news and story flags, cans eaten, Torch earned. Resident rows
// follow in Eater order (omit trailing empty rows). Only an open report adds the five result rows.
enum { GAMES_FIELDS = CAN_COUNT + 7, EATER_FIELDS = 9,
       REPORT_BYTES = 12 * GAMES_PLACES, GAMES_INTRO = 1<<16, GAMES_ANNOUNCED = 1<<17,
       GAMES_BYTES = 4 * (GAMES_FIELDS + EATER_FIELDS * RESIDENT_COUNT) + REPORT_BYTES };

static void games_fields(Games *g, int *fields[GAMES_FIELDS])
{
    int *own[] = {&g->filling, &g->next, &g->round, &g->first, &g->shown, &g->eaten, &g->torch};
    _Static_assert(sizeof own / sizeof *own + CAN_COUNT == GAMES_FIELDS, "List every field");
    for (int i = 0; i < GAMES_FIELDS; ++i) fields[i] = i < CAN_COUNT ? &g->cans[i] : own[i - CAN_COUNT];
}

static void eater_fields(Eater *e, int *fields[EATER_FIELDS])
{
    int *own[] = {&e->total, &e->today, &e->before, &e->place, &e->last, &e->full, &e->rounds,
                  &e->prior_total, &e->prior_last};
    _Static_assert(sizeof own / sizeof *own == EATER_FIELDS && sizeof(Eater) == sizeof(int) * EATER_FIELDS, "List every field");
    memcpy(fields, own, sizeof own);
}

static size_t write_games(const FirstDay *day, uint8_t *data, size_t room)
{
    static const Games none;
    static const Eater nobody;
    if (!memcmp(&day->games, &none, sizeof none)) return 0;
    Games g = day->games;
    int *fields[GAMES_FIELDS], *row[EATER_FIELDS], rows = RESIDENT_COUNT;
    while (rows && !memcmp(&g.eaters[rows - 1], &nobody, sizeof nobody)) --rows;
    if (room < 4 * (size_t)(GAMES_FIELDS + rows * EATER_FIELDS) + (g.reading.round ? REPORT_BYTES : 0))
        return SIZE_MAX;
    g.shown |= (g.reading.round << 8) | (g.intro ? GAMES_INTRO : 0) | (g.announced ? GAMES_ANNOUNCED : 0);
    uint8_t *p = data;
    games_fields(&g, fields);
    for (int i = 0; i < GAMES_FIELDS; ++i, p += 4) put32(p, (uint32_t)*fields[i]);
    for (int who = 0; who < rows; ++who) {
        eater_fields(&g.eaters[who], row);
        for (int i = 0; i < EATER_FIELDS; ++i, p += 4) put32(p, (uint32_t)*row[i]);
    }
    if (g.reading.round) {
        for (int i = 0; i < GAMES_PLACES; ++i, p += 12) {
            GamesResult r = g.reading.rows[i];
            put32(p,(uint32_t)r.resident);
            put32(p+4,(uint32_t)r.score);
            put32(p+8,(uint32_t)r.total);
        }
    }
    return (size_t)(p - data);
}

static bool read_games(FirstDay *day, const uint8_t *data, size_t size)
{
    static const Games none;
    static const Eater nobody;
    if (size % 4 || size < 4 * GAMES_FIELDS || size > GAMES_BYTES) return false;
    Games *g = &day->games;
    int *fields[GAMES_FIELDS], *row[EATER_FIELDS];
    games_fields(g, fields);
    for (int i = 0; i < GAMES_FIELDS; ++i, data += 4) *fields[i] = get_int(data);
    if ((unsigned)g->shown > 0x3ffffu) return false;
    g->intro = !!(g->shown & GAMES_INTRO);
    g->announced = !!(g->shown & GAMES_ANNOUNCED);
    g->reading.round = (g->shown >> 8) & 255;
    g->shown &= 255;
    size_t fixed = 4 * GAMES_FIELDS + (g->reading.round ? REPORT_BYTES : 0);
    if (size < fixed || (size-fixed) % (4*EATER_FIELDS)) return false;
    int rows = (int)((size-fixed) / (4*EATER_FIELDS));
    if (rows > RESIDENT_COUNT) return false;
    for (int who = 0; who < rows; ++who) {
        eater_fields(&g->eaters[who], row);
        for (int i = 0; i < EATER_FIELDS; ++i, data += 4) *row[i] = get_int(data);
    }
    if (g->reading.round)
        for (int i = 0; i < GAMES_PLACES; ++i, data += 12)
            g->reading.rows[i] = (GamesResult){get_int(data),get_int(data+4),get_int(data+8)};
    // One town has one image: no empty part, and no empty row at the end.
    return rows ? memcmp(&g->eaters[rows - 1], &nobody, sizeof nobody) != 0 : memcmp(g, &none, sizeof none) != 0;
}

// CARN: three LE32 words, what events keep besides SEAS. A bit per event that takes turns for
// the last one of each two, a bit per ride that is won but not built, ticks until a gift pays again.
enum { KEPT_BYTES = 12 };

static size_t write_kept(const FirstDay *day, uint8_t *data, size_t room)
{
    const SeasonKept *kept = &day->season_kept;
    if (!kept->held && !kept->rides && !kept->rest) return 0;
    if (room < KEPT_BYTES) return SIZE_MAX;
    put32(data, kept->held);
    put32(data + 4, kept->rides);
    put32(data + 8, (uint32_t)kept->rest);
    return KEPT_BYTES;
}

static bool read_kept(FirstDay *day, const uint8_t *data, size_t size)
{
    if (size != KEPT_BYTES) return false;
    SeasonKept kept = {get32(data), get32(data + 4), get_int(data + 8)};
    day->season_kept = kept;
    return kept.held || kept.rides || kept.rest;
}

// SFAC: a turned event site. Absence is the only encoding of facing zero.
enum { FACING_BYTES = 4 };

static size_t write_facing(const FirstDay *day, uint8_t *data, size_t room)
{
    if (!day->season.facing) return 0;
    if (room < FACING_BYTES) return SIZE_MAX;
    put32(data, (uint32_t)day->season.facing);
    return FACING_BYTES;
}

static bool read_facing(FirstDay *day, const uint8_t *data, size_t size)
{
    if (size != FACING_BYTES) return false;
    day->season.facing = get_int(data);
    return day->season.facing != 0; // season_valid checks placement and the actual kind.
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
    X("OUTF", outfits, OUTFITS_BYTES) \
    X("TUXE", tuxedo, TUXEDO_BYTES) \
    X("CRIT", critic, CRITIC_BYTES) \
    X("PRIZ", prizes, PRIZES_BYTES) \
    X("SEAS", season, 4 * SEASON_WORDS) \
    X("CARN", kept, KEPT_BYTES) \
    X("SFAC", facing, FACING_BYTES) \
    X("GAME", games, GAMES_BYTES)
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

size_t day_encode(const FirstDay *day, uint8_t data[DAY_SAVE_BYTES])
{
    if (!day || !data) return 0;
    size_t image = day_encode_image(day, data);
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

bool day_decode_city(FirstDay *day, const uint8_t *data, size_t size, int outer_parcels,
                     bool outer_cleared, const DayLayout *layout)
{
    if (!day || !data || size < 4 || size > DAY_SAVE_BYTES) return false;
    if (memcmp(data, "BBF1", 4))
        return day_decode_image(day, data, size, outer_parcels, outer_cleared, layout);
    if (size < IMAGE_AT + 4 + 4) return false;
    size_t end = size - 4, image = get32(data + 4);
    if (image > end - IMAGE_AT - 4 || size - image > DAY_PART_BYTES ||
        get32(data + end) != checksum(data, end)) return false;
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
        if (row == PART_COUNT || !bytes || bytes > end - at || bytes > parts[row].maximum ||
            !parts[row].read(&next, data + at, bytes)) return false;
        at += bytes;
    }
    if (at != end || !day_valid(&next)) return false;
    *day = next;
    return true;
}
