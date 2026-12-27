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

enum { OUTFITS_BYTES = 8, CRITIC_BYTES = 16, PRIZE_BYTES = 20, PRIZES_BYTES = 4 + PRIZE_LIMIT * PRIZE_BYTES };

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

// SEAS: signed LE32 fields. The event, the date its window opened, over, currency, claimed
// rewards, goal, told, progress, the building's placed, x, y, loaded and loading, then task,
// phase and ticks of every job. After them one mask of owed rewards per event, up to the
// last that isn't zero. So a new event with a mask of its own needs no new layout.
enum { SEASON_FIELDS = 13 + 3 * SEASON_HANDS };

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
    int *fields[SEASON_FIELDS], masks = SEASON_COUNT;
    season_fields(&s, fields);
    for (int i = 0; i < SEASON_FIELDS; ++i) put32(data + 4 * i, (uint32_t)*fields[i]);
    while (masks > 1 && !s.owed[masks - 1]) --masks;
    for (int i = 1; i < masks; ++i) put32(data + 4 * (SEASON_FIELDS + i - 1), s.owed[i]);
    return 4 * (size_t)(SEASON_FIELDS + masks - 1);
}

static bool read_season(FirstDay *day, const uint8_t *data, size_t size)
{
    size_t words = size / 4;
    if (size % 4 || words < SEASON_FIELDS || words >= SEASON_FIELDS + SEASON_COUNT) return false;
    int *fields[SEASON_FIELDS];
    season_fields(&day->season, fields);
    for (int i = 0; i < SEASON_FIELDS; ++i) *fields[i] = get_int(data + 4 * i);
    for (size_t i = SEASON_FIELDS; i < words; ++i) day->season.owed[i - SEASON_FIELDS + 1] = get32(data + 4 * i);
    if (words > SEASON_FIELDS && !get32(data + size - 4)) return false;
    return day->season.id != NO_SEASON;
}

// GAME: signed LE32 fields. Cans on the shelves by kind, ticks to the next one, its kind, the round
// of the Games, the first one here, the last one whose news was seen, cans eaten, 1 once the Torch
// was handed over. Then a row for each resident, in the order of Eater. Empty rows at the end are
// left out, so residents who join the cast later need no new layout.
enum { GAMES_FIELDS = CAN_COUNT + 7, EATER_FIELDS = 9,
       GAMES_BYTES = 4 * (GAMES_FIELDS + EATER_FIELDS * RESIDENT_COUNT) };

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

static size_t write_games(const FirstDay *day, uint8_t *data)
{
    static const Games none;
    static const Eater nobody;
    if (!memcmp(&day->games, &none, sizeof none)) return 0;
    Games g = day->games;
    int *fields[GAMES_FIELDS], *row[EATER_FIELDS], rows = RESIDENT_COUNT;
    uint8_t *p = data;
    games_fields(&g, fields);
    for (int i = 0; i < GAMES_FIELDS; ++i, p += 4) put32(p, (uint32_t)*fields[i]);
    while (rows && !memcmp(&g.eaters[rows - 1], &nobody, sizeof nobody)) --rows;
    for (int who = 0; who < rows; ++who) {
        eater_fields(&g.eaters[who], row);
        for (int i = 0; i < EATER_FIELDS; ++i, p += 4) put32(p, (uint32_t)*row[i]);
    }
    return (size_t)(p - data);
}

static bool read_games(FirstDay *day, const uint8_t *data, size_t size)
{
    static const Games none;
    static const Eater nobody;
    if (size % 4 || size < 4 * GAMES_FIELDS || size > GAMES_BYTES || (size / 4 - GAMES_FIELDS) % EATER_FIELDS) return false;
    Games *g = &day->games;
    int *fields[GAMES_FIELDS], *row[EATER_FIELDS], rows = (int)(size / 4 - GAMES_FIELDS) / EATER_FIELDS;
    games_fields(g, fields);
    for (int i = 0; i < GAMES_FIELDS; ++i, data += 4) *fields[i] = get_int(data);
    for (int who = 0; who < rows; ++who) {
        eater_fields(&g->eaters[who], row);
        for (int i = 0; i < EATER_FIELDS; ++i, data += 4) *row[i] = get_int(data);
    }
    // One town has one image: no empty part, and no empty row at the end.
    return rows ? memcmp(&g->eaters[rows - 1], &nobody, sizeof nobody) != 0 : memcmp(g, &none, sizeof none) != 0;
}

// CARN: three LE32 words, what events keep besides SEAS. A bit per event that takes turns for
// the last one of each two, a bit per ride that is won but not built, ticks until a gift pays again.
enum { KEPT_BYTES = 12 };

static size_t write_kept(const FirstDay *day, uint8_t *data)
{
    const SeasonKept *kept = &day->season_kept;
    if (!kept->held && !kept->rides && !kept->rest) return 0;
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

typedef struct {
    char tag[5];
    // Returns the number of bytes, or zero when there's nothing to keep.
    size_t (*write)(const FirstDay *day, uint8_t *data);
    bool (*read)(FirstDay *day, const uint8_t *data, size_t size); // day_valid follows
} DayPart;

// Append new parts. Raise DAY_PART_BYTES in day_codec.h if they need more room.
static const DayPart parts[] = {
    {"OUTF", write_outfits, read_outfits},
    {"CRIT", write_critic, read_critic},
    {"PRIZ", write_prizes, read_prizes},
    {"SEAS", write_season, read_season},
    {"CARN", write_kept, read_kept},
    {"GAME", write_games, read_games}
};
enum { PART_COUNT = (int)(sizeof parts / sizeof *parts) };
_Static_assert(IMAGE_AT + 4 + PART_COUNT * PART_HEADER + OUTFITS_BYTES + CRITIC_BYTES + PRIZES_BYTES +
               4 * (SEASON_FIELDS + SEASON_KINDS) + KEPT_BYTES + GAMES_BYTES + 4 <= DAY_PART_BYTES, "Make room for every part");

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
