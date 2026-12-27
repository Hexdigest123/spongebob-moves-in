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
#include "core/dishes.h"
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
       JOBS_AND_WISHES = 1 + 3 * STORY_JOBS + 1 + 3 * RESIDENT_COUNT,
       DISH_BYTES = 4 * (1 + DISH_COUNT + JOBS_AND_WISHES + 2),
       CHUM_STOCKS = CHUM_FRIES - PAPRIKA + 1, CHUM_BYTES = 4 * (CHUM_STOCKS + JOBS_AND_WISHES) };
_Static_assert(FIRST_DISH == 40 && DISH_COUNT == 11 && PAPRIKA == 51 && CHUM_STOCKS == 5,
               "Keep the DISH and CHUM food numbers and lengths");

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

// DISH: everything about the foods the image has no room for, in LE32 words.
// The mask of learned dishes and one stock for each of them, lowest first.
// A count of jobs with slot, food and ticks. A count of wishes with resident,
// food and wait. Then the food of both Lunch for Two lines, zero where the
// image has it. The image itself is the one of dishes_hidden().
static uint8_t *add32(uint8_t *p, int value)
{
    put32(p, (uint32_t)value);
    return p + 4;
}

// Remove CHUM before computing DISH. A Fries wait may exceed the old menu
// even after the diner has moved on to Toast. A longer DISH wait stays in DISH.
static bool hide_chum(FirstDay *day)
{
    bool used = false;
    for (int food = PAPRIKA; food <= CHUM_FRIES; ++food) {
        used |= day->kitchen.stock[food] != 0;
        day->kitchen.stock[food] = 0;
    }
    for (int i = 0; i < STORY_JOBS; ++i) {
        Job *job = &day->kitchen.jobs[i];
        if (chum_product(job->food)) {
            *job = (Job){-1,0};
            used = true;
        }
    }
    int limit = day_wish_wait_limit(day,PAPRIKA);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        Wish *wish = &day->wishes[i];
        if (chum_product(wish->food)) {
            wish->food = first_meal(i);
            used = true;
        }
        if (wish->wait > limit) {
            wish->wait = limit;
            used = true;
        }
    }
    return used;
}

static uint8_t *write_orders(const FirstDay *day, const FirstDay *image, uint8_t *p)
{
    int jobs = 0, wishes = 0;
    uint8_t *count = p;
    p += 4;
    for (int i = 0; i < STORY_JOBS; ++i) {
        Job job = day->kitchen.jobs[i];
        if (job.food == image->kitchen.jobs[i].food) continue;
        p = add32(add32(add32(p, i), job.food), job.ticks);
        ++jobs;
    }
    add32(count, jobs);
    count = p;
    p += 4;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        Wish wish = day->wishes[i];
        if (wish.food == image->wishes[i].food && wish.wait == image->wishes[i].wait) continue;
        p = add32(add32(add32(p, i), wish.food), wish.wait);
        ++wishes;
    }
    add32(count, wishes);
    return p;
}

static size_t write_dishes(const FirstDay *day, uint8_t *data)
{
    if (!day->dishes) return 0;
    FirstDay image = dishes_hidden(day);
    put32(data, day->dishes);
    uint8_t *p = data + 4;
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food)
        if (dish_learned(day, food)) p = add32(p, day->kitchen.stock[food]);
    p = write_orders(day, &image, p);
    for (int i = 0; i < 2; ++i) {
        int food = day->request.line[i].food;
        p = add32(p, late_dish(food) ? food : 0);
    }
    return (size_t)(p - data);
}

typedef struct { const uint8_t *at, *end; bool bad; } Words;

// The next word, if there is one up to this limit. Otherwise the part is bad.
static int take(Words *words, int limit)
{
    if (words->bad || words->end - words->at < 4 || get32(words->at) > (uint32_t)limit) {
        words->bad = true;
        return 0;
    }
    words->at += 4;
    return (int)get32(words->at - 4);
}

static void read_orders(FirstDay *day, Words *words, int last)
{
    for (int n = take(words, STORY_JOBS); n > 0; --n) {
        Job *job = &day->kitchen.jobs[take(words, STORY_JOBS - 1)];
        job->food = take(words, last);
        job->ticks = take(words, INT32_MAX);
    }
    for (int n = take(words, RESIDENT_COUNT); n > 0; --n) {
        Wish *wish = &day->wishes[take(words, RESIDENT_COUNT - 1)];
        wish->food = take(words, last);
        wish->wait = take(words, INT32_MAX);
    }
}

static bool read_dishes(FirstDay *day, const uint8_t *data, size_t size)
{
    FirstDay next = *day;
    Words words = {data, data + size, false};
    next.dishes = (uint32_t)take(&words, INT32_MAX);
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food)
        if (dish_learned(&next, food)) next.kitchen.stock[food] = take(&words, INT32_MAX);
    read_orders(&next, &words, SAILORS_SURPRISE);
    for (int i = 0; i < 2; ++i) {
        int food = take(&words, SAILORS_SURPRISE);
        if (food) next.request.line[i].food = food;
    }
    if (words.bad || words.at != words.end || hide_chum(&next)) return false;
    // A town has one encoding: it has to give these bytes and this image again.
    uint8_t again[DISH_BYTES];
    if (write_dishes(&next, again) != size || memcmp(again, data, size)) return false;
    FirstDay image = dishes_hidden(&next);
    if (memcmp(&image.kitchen, &day->kitchen, sizeof image.kitchen) ||
        memcmp(image.wishes, day->wishes, sizeof image.wishes) ||
        memcmp(&image.request, &day->request, sizeof image.request)) return false;
    *day = next;
    return true;
}

// CHUM: five LE32 stock counts in food order, then the same two lists of
// triples as DISH. No lessons or Lunch for Two lines belong to this chain.
static size_t write_chum(const FirstDay *day, uint8_t *data)
{
    FirstDay image = *day;
    if (!hide_chum(&image)) return 0;
    uint8_t *p = data;
    for (int food = PAPRIKA; food <= CHUM_FRIES; ++food) p = add32(p, day->kitchen.stock[food]);
    return (size_t)(write_orders(day, &image, p) - data);
}

static bool read_chum(FirstDay *day, const uint8_t *data, size_t size)
{
    FirstDay next = *day;
    Words words = {data, data + size, false};
    for (int food = PAPRIKA; food <= CHUM_FRIES; ++food)
        next.kitchen.stock[food] = take(&words, INT32_MAX);
    read_orders(&next, &words, CHUM_FRIES);
    if (words.bad || words.at != words.end) return false;
    uint8_t again[CHUM_BYTES];
    if (write_chum(&next, again) != size || memcmp(again, data, size)) return false;
    FirstDay image = next;
    hide_chum(&image);
    if (memcmp(&image.kitchen, &day->kitchen, sizeof image.kitchen) ||
        memcmp(image.wishes, day->wishes, sizeof image.wishes)) return false;
    *day = next;
    return true;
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
    {"DISH", write_dishes, read_dishes},
    {"CHUM", write_chum, read_chum}
};
enum { PART_COUNT = (int)(sizeof parts / sizeof *parts) };
_Static_assert(IMAGE_AT + 4 + PART_COUNT * PART_HEADER + OUTFITS_BYTES + TUXEDO_BYTES + CRITIC_BYTES +
               PRIZES_BYTES + DISH_BYTES + CHUM_BYTES + 4 <= DAY_PART_BYTES, "Make room for every part");

/* ---- the wrapper ---------------------------------------------------------- */

size_t day_encode(const FirstDay *day, uint8_t data[DAY_SAVE_BYTES])
{
    if (!day || !data) return 0;
    FirstDay prior = *day;
    bool chum = hide_chum(&prior);
    if ((chum || day->dishes) && !day_valid(day)) return 0;
    FirstDay hidden;
    if (day->dishes) hidden = dishes_hidden(&prior);
    size_t image = day_encode_image(day->dishes ? &hidden : &prior, data);
    if (!image) return 0;
    uint8_t *start = data + IMAGE_AT + image + 4, *p = start;
    uint32_t count = 0;
    for (int i = 0; i < PART_COUNT; ++i) {
        // DISH describes the menu before CHUM, just as on its first release.
        size_t size = parts[i].write(parts[i].write == write_dishes ? &prior : day, p + PART_HEADER);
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
