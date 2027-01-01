/* Optional parts of a Story save, for features that most towns never use.
 *
 * BBF1 wraps a Story image: the four letters, LE32 image size, the image with
 * its own checksum, LE32 part count, then for each part a four-letter tag,
 * LE32 size and that many bytes. FNV-1a over all of it follows. Parts come in
 * table order, at most once each and never empty. An unknown tag belongs to a
 * newer build, so the file is refused and stays as it is.
 *
 * The image inside isn't always a town of its own. It can name someone whose
 * home is in a part, as Patrick's building site, on the beach or in an order.
 * So neither the image nor a part is checked alone: day_loaded_valid runs once,
 * after the last part. A plain image without BBF1 takes the same way.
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
    uint32_t value = get32(p);
    return value > INT_MAX ? -1 - (int)(UINT32_MAX - value) : (int)value;
}

static uint32_t checksum(const uint8_t *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; ++i) hash = (hash ^ data[i]) * 16777619u;
    return hash;
}

/* ---- the parts ------------------------------------------------------------ */

enum { OUTFITS_BYTES = 8, OWNER_BYTES = 4, TUXEDO_BYTES = 8, CRITIC_BYTES = 16,
       PRIZE_BYTES = 20, PRIZES_BYTES = 4 + PRIZE_LIMIT * PRIZE_BYTES,
       COUNT_BYTES = 8, TRIPLE_BYTES = 12,
       ALL_ORDERS = COUNT_BYTES + TRIPLE_BYTES * (STORY_JOBS + RESIDENT_COUNT),
       DISH_BYTES = 4 * (1 + DISH_COUNT + 2) + ALL_ORDERS,
       CHUM_STOCKS = CHUM_FRIES - PAPRIKA + 1,
       CHUM_BYTES = 4 * CHUM_STOCKS + COUNT_BYTES + TRIPLE_BYTES * (CHUM_JOB_LIMIT + CHUM_DINERS) };
_Static_assert(FIRST_DISH == 40 && DISH_COUNT == 11 && PAPRIKA == 51 && CHUM_SLURRY == 52 &&
               CHUM_GREASE == 53 && CHUM_SHAKE == 54 && CHUM_FRIES == 55,
               "Keep the DISH and CHUM food numbers and lengths");
_Static_assert(CHUM_JOB_LIMIT == 8 && CHUM_DINERS == 4 && PLANKTON < BOT_RED && BOT_GREEN == BOT_RED+1 &&
               CHUM_BYTES == 172,
               "Revisit the CHUM job and diner bounds, including waits");

// OUTF: owned and worn use Outfit numbers. The optional third LE32 uses
// resident numbers. The image and meal parts carry the ordinary wish.
static size_t write_outfits(const FirstDay *day, uint8_t *data, size_t room)
{
    if (!day->outfits) return 0;
    size_t bytes = OUTFITS_BYTES + (day->outfit_wishes ? OWNER_BYTES : 0);
    if (room < bytes) return SIZE_MAX;
    put32(data, day->outfits);
    put32(data + 4, day->outfits_worn);
    if (day->outfit_wishes) put32(data + OUTFITS_BYTES, day->outfit_wishes);
    return bytes;
}

static bool read_outfits(FirstDay *day, const uint8_t *data, size_t size)
{
    bool extended = size == OUTFITS_BYTES + OWNER_BYTES;
    if (size != OUTFITS_BYTES && !extended) return false;
    day->outfits = get32(data);
    day->outfits_worn = get32(data + 4);
    day->outfit_wishes = extended ? get32(data + OUTFITS_BYTES) : 0;
    // outfits_valid checks the owners after the rest of the town is restored.
    return day->outfits && (!extended || day->outfit_wishes);
}

/* HOME: every home from Kevin's on that stands or is being built, in resident
 * order, 16 LE32 words each: resident number, x, y, facing (0-3), flags,
 * construction, rent, then the nine day_resident_fields. Everything is in live
 * ticks, and cells can be anywhere on signed land. Without a record the home
 * is absent and its resident as on the first day. A number this build doesn't
 * know belongs to a newer one.
 *
 * The next resident needs no change here, only a place at the end of both
 * enums in day.h, resident and lot. Their numbers are saved, so keep them. */
enum { HOME_BYTES = 4 * (7 + RESIDENT_FIELDS),
       HOMES_BYTES = (RESIDENT_COUNT - KEVIN) * HOME_BYTES,
       HOME_AT_SEAM = 1,  // It really stands at (-1,-1).
       HOME_IN_CLASS = 2, // The resident is out with Mrs. Puff's class.
       HOME_FLAGS = HOME_AT_SEAM | HOME_IN_CLASS };

static size_t write_homes(const FirstDay *day, uint8_t *data, size_t room)
{
    size_t bytes = 0;
    for (int who = KEVIN; who < RESIDENT_COUNT; ++who)
        if (day_placed(day, day_home_lot(who))) bytes += HOME_BYTES;
    if (!bytes) return 0;
    if (bytes > room) return SIZE_MAX;
    FirstDay copy = *day; // The field list hands out plain pointers.
    uint8_t *p = data;
    for (int who = KEVIN; who < RESIDENT_COUNT; ++who) {
        int lot = day_home_lot(who);
        if (!day_placed(day, lot)) continue;
        put32(p, (uint32_t)who);
        put32(p + 4, (uint32_t)day->lots[lot].x);
        put32(p + 8, (uint32_t)day->lots[lot].y);
        put32(p + 12, (uint32_t)day_lot_facing(day, lot));
        put32(p + 16, (day->seam_lots & lot_bit(lot) ? HOME_AT_SEAM : 0u) |
                      (day->school.members & resident_bit(who) ? HOME_IN_CLASS : 0u));
        put32(p + 20, (uint32_t)day->construction[lot]);
        put32(p + 24, (uint32_t)day->household_rent[who - FRANK]);
        int *fields[RESIDENT_FIELDS];
        day_resident_fields(&copy, who, fields);
        for (int i = 0; i < RESIDENT_FIELDS; ++i) put32(p + 28 + 4 * i, (uint32_t)*fields[i]);
        p += HOME_BYTES;
    }
    return (size_t)(p - data);
}

static bool read_homes(FirstDay *day, const uint8_t *data, size_t size)
{
    if (size % HOME_BYTES) return false;
    uint32_t last = KEVIN - 1;
    for (const uint8_t *p = data; p < data + size; p += HOME_BYTES) {
        uint32_t who = get32(p), facing = get32(p + 12), flags = get32(p + 16);
        if (who <= last || who >= RESIDENT_COUNT || facing > 3 || flags > HOME_FLAGS) return false;
        last = who;
        // Without signed land (-1,-1) always means that the home is absent.
        if ((flags & HOME_AT_SEAM) && !day->signed_layout) return false;
        int lot = day_home_lot((int)who);
        LotMask bit = lot_bit(lot);
        day->lots[lot] = (Cell){get_int(p + 4), get_int(p + 8)};
        if (flags & HOME_AT_SEAM) day->seam_lots |= bit;
        if (facing & 1) day->lot_flips |= bit;
        if (facing & 2) day->lot_backs |= bit;
        if (flags & HOME_IN_CLASS) day->school.members |= resident_bit((int)who);
        if (!day_placed(day, lot)) return false;
        day->construction[lot] = get_int(p + 20);
        day->household_rent[who - FRANK] = get_int(p + 24);
        int *fields[RESIDENT_FIELDS];
        day_resident_fields(day, (int)who, fields);
        for (int i = 0; i < RESIDENT_FIELDS; ++i) *fields[i] = get_int(p + 28 + 4 * i);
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

// Collect the indices first. The writer emits exactly the triples it measured,
// in saved order. DISH can use every index, including the last resident.
typedef struct {
    int jobs[STORY_JOBS], wishes[RESIDENT_COUNT];
    int job_count, wish_count;
} Orders;

static size_t order_bytes(const Orders *orders)
{
    return COUNT_BYTES + TRIPLE_BYTES * (orders->job_count + orders->wish_count);
}

static uint8_t *write_orders(const FirstDay *day, const Orders *orders, uint8_t *p)
{
    p = add32(p, orders->job_count);
    for (int n = 0; n < orders->job_count; ++n) {
        int i = orders->jobs[n];
        Job job = day->kitchen.jobs[i];
        p = add32(add32(add32(p, i), job.food), job.ticks);
    }
    p = add32(p, orders->wish_count);
    for (int n = 0; n < orders->wish_count; ++n) {
        int i = orders->wishes[n];
        Wish wish = day->wishes[i];
        p = add32(add32(add32(p, i), wish.food), wish.wait);
    }
    return p;
}

// Measure before writing even the older image. A Fries wait can outlast the
// previous menu's limit after the cloud has already changed to Toast.
static size_t plan_chum(const FirstDay *day, Orders *orders, FirstDay *prior)
{
    orders->job_count = orders->wish_count = 0;
    bool stock = false;
    for (int food = PAPRIKA; food <= CHUM_FRIES; ++food) stock |= day->kitchen.stock[food] != 0;
    for (int i = 0; i < JOB_COUNT; ++i) {
        int food = day->kitchen.jobs[i].food;
        if (!chum_product(food)) continue;
        if (i >= STORY_JOBS || orders->job_count == CHUM_JOB_LIMIT ||
            recipes[food].station != job_station(i)) return SIZE_MAX;
        orders->jobs[orders->job_count++] = i;
    }
    int limit = day_wish_wait_limit(day,PAPRIKA);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        Wish w = day->wishes[i];
        if (!chum_product(w.food) && w.wait <= limit) continue;
        if (orders->wish_count == CHUM_DINERS || !chum_diner(i) ||
            (chum_product(w.food) && !chum_meal(w.food))) return SIZE_MAX;
        orders->wishes[orders->wish_count++] = i;
    }
    if (prior) {
        *prior = *day;
        for (int food = PAPRIKA; food <= CHUM_FRIES; ++food) prior->kitchen.stock[food] = 0;
        for (int n = 0; n < orders->job_count; ++n)
            prior->kitchen.jobs[orders->jobs[n]] = (Job){-1,0};
        for (int n = 0; n < orders->wish_count; ++n) {
            int i = orders->wishes[n];
            Wish *w = &prior->wishes[i];
            if (chum_product(w->food)) w->food = first_meal(i);
            if (w->wait > limit) w->wait = limit;
        }
    }
    if (!stock && !orders->job_count && !orders->wish_count) return 0;
    return 4 * CHUM_STOCKS + order_bytes(orders);
}

static size_t write_dishes(const FirstDay *day, uint8_t *data, size_t room)
{
    if (!day->dishes) return 0;
    FirstDay image = dishes_hidden(day);
    Orders orders = {0};
    for (int i = 0; i < STORY_JOBS; ++i)
        if (day->kitchen.jobs[i].food != image.kitchen.jobs[i].food)
            orders.jobs[orders.job_count++] = i;
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (day->wishes[i].food != image.wishes[i].food || day->wishes[i].wait != image.wishes[i].wait)
            orders.wishes[orders.wish_count++] = i;
    size_t bytes = 4 * (1 + 2) + order_bytes(&orders);
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food)
        if (dish_learned(day, food)) bytes += 4;
    if (room < bytes) return SIZE_MAX;
    put32(data, day->dishes);
    uint8_t *p = data + 4;
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food)
        if (dish_learned(day, food)) p = add32(p, day->kitchen.stock[food]);
    p = write_orders(day, &orders, p);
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

static void read_orders(FirstDay *day, Words *words, int last, int jobs, int wishes)
{
    // The limits are on list lengths. Indices still span the whole town.
    for (int n = take(words, jobs); n > 0; --n) {
        Job *job = &day->kitchen.jobs[take(words, STORY_JOBS - 1)];
        job->food = take(words, last);
        job->ticks = take(words, INT32_MAX);
    }
    for (int n = take(words, wishes); n > 0; --n) {
        Wish *wish = &day->wishes[take(words, RESIDENT_COUNT - 1)];
        wish->food = take(words, last);
        wish->wait = take(words, INT32_MAX);
    }
}

static bool read_dishes(FirstDay *day, const uint8_t *data, size_t size)
{
    if (!size || size > DISH_BYTES) return false;
    FirstDay next = *day;
    Words words = {data, data + size, false};
    next.dishes = (uint32_t)take(&words, INT32_MAX);
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food)
        if (dish_learned(&next, food)) next.kitchen.stock[food] = take(&words, INT32_MAX);
    read_orders(&next, &words, SAILORS_SURPRISE, STORY_JOBS, RESIDENT_COUNT);
    for (int i = 0; i < 2; ++i) {
        int food = take(&words, SAILORS_SURPRISE);
        if (food) next.request.line[i].food = food;
    }
    Orders orders;
    if (words.bad || words.at != words.end || plan_chum(&next, &orders, NULL)) return false;
    // A town has one encoding: it has to give these bytes and this image again.
    uint8_t again[DISH_BYTES];
    if (write_dishes(&next, again, sizeof again) != size || memcmp(again, data, size)) return false;
    FirstDay image = dishes_hidden(&next);
    if (memcmp(&image.kitchen, &day->kitchen, sizeof image.kitchen) ||
        memcmp(image.wishes, day->wishes, sizeof image.wishes) ||
        memcmp(&image.request, &day->request, sizeof image.request)) return false;
    *day = next;
    return true;
}

// CHUM: five LE32 stock counts in food order, then the same two lists of
// triples as DISH. No lessons or Lunch for Two lines belong to this chain.
static size_t write_chum(const FirstDay *day, uint8_t *data, size_t room)
{
    Orders orders;
    size_t bytes = plan_chum(day, &orders, NULL);
    if (!bytes || bytes == SIZE_MAX) return bytes;
    if (room < bytes) return SIZE_MAX;
    uint8_t *p = data;
    for (int food = PAPRIKA; food <= CHUM_FRIES; ++food) p = add32(p, day->kitchen.stock[food]);
    return (size_t)(write_orders(day, &orders, p) - data);
}

static bool read_chum(FirstDay *day, const uint8_t *data, size_t size)
{
    if (!size || size > CHUM_BYTES) return false;
    FirstDay next = *day;
    Words words = {data, data + size, false};
    for (int food = PAPRIKA; food <= CHUM_FRIES; ++food)
        next.kitchen.stock[food] = take(&words, INT32_MAX);
    read_orders(&next, &words, CHUM_FRIES, CHUM_JOB_LIMIT, CHUM_DINERS);
    if (words.bad || words.at != words.end) return false;
    // Include any state already present in the projected image. Never assume
    // that the two incoming counts alone bound a canonical re-encoding.
    FirstDay image;
    Orders orders;
    if (plan_chum(&next, &orders, &image) != size) return false;
    uint8_t again[CHUM_BYTES];
    if (write_chum(&next, again, sizeof again) != size || memcmp(again, data, size)) return false;
    if (memcmp(&image.kitchen, &day->kitchen, sizeof image.kitchen) ||
        memcmp(image.wishes, day->wishes, sizeof image.wishes)) return false;
    *day = next;
    return true;
}

// PRIZ: LE32 count, then kind, x, y, facing and placed for each prize in the order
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
    size_t maximum;
    // Check room before writing. Zero omits a part; SIZE_MAX fails the save.
    size_t (*write)(const FirstDay *day, uint8_t *data, size_t room);
    bool (*read)(FirstDay *day, const uint8_t *data, size_t size); // day_loaded_valid follows
} DayPart;

// Append in wire order. One list supplies both the dispatch table and its bound.
#define STORY_PARTS(X) \
    X("OUTF", outfits, OUTFITS_BYTES + OWNER_BYTES) \
    X("TUXE", tuxedo, TUXEDO_BYTES) \
    X("CRIT", critic, CRITIC_BYTES) \
    X("PRIZ", prizes, PRIZES_BYTES) \
    X("HOME", homes, HOMES_BYTES) \
    X("DISH", dishes, DISH_BYTES) \
    X("CHUM", chum, CHUM_BYTES)
#define PART_ROW(tag, name, maximum) {tag, maximum, write_##name, read_##name},
#define PART_BYTES(tag, name, maximum) + PART_HEADER + (maximum)
static const DayPart parts[] = { STORY_PARTS(PART_ROW) };
enum { PART_COUNT = (int)(sizeof parts / sizeof *parts) };
_Static_assert(IMAGE_AT + 4 + 4 STORY_PARTS(PART_BYTES) <= DAY_PART_BYTES, "Make room for every part");

/* ---- the wrapper ---------------------------------------------------------- */

size_t day_encode(const FirstDay *day, uint8_t data[DAY_SAVE_BYTES])
{
    if (!day || !data) return 0;
    FirstDay prior;
    Orders orders;
    size_t chum = plan_chum(day, &orders, &prior);
    if (chum > CHUM_BYTES || ((chum || day->dishes) && !day_valid(day))) return 0;
    FirstDay hidden;
    if (day->dishes) hidden = dishes_hidden(&prior);
    const FirstDay *projected = day->dishes ? &hidden : &prior;
    size_t image = day_encode_image(projected, data);
    if (!image || image > DAY_IMAGE_BYTES) return 0;
    uint8_t *start = data + IMAGE_AT + image + 4, *p = start;
    size_t left = DAY_PART_BYTES - IMAGE_AT - 4 - 4;
    uint32_t count = 0;
    for (int i = 0; i < PART_COUNT; ++i) {
        // HOME extends the fixed image. DISH restores the menu before CHUM.
        const FirstDay *source = day;
        if (parts[i].write == write_homes) source = projected;
        if (parts[i].write == write_dishes) source = &prior;
        size_t room = parts[i].maximum;
        if (left < PART_HEADER || room > left - PART_HEADER) return 0;
        size_t size = parts[i].write(source, p + PART_HEADER, room);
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

static bool read_parts(FirstDay *day, const uint8_t *data, size_t size)
{
    uint32_t count = get32(data);
    size_t at = 4;
    if (!count || count > PART_COUNT) return false;
    int row = 0;
    for (uint32_t n = 0; n < count; ++n, ++row) {
        if (size - at < PART_HEADER) return false;
        while (row < PART_COUNT && memcmp(data + at, parts[row].tag, 4)) ++row;
        size_t bytes = get32(data + at + 4);
        at += PART_HEADER;
        if (row == PART_COUNT || !bytes || bytes > size - at || bytes > parts[row].maximum ||
            !parts[row].read(day, data + at, bytes)) return false;
        at += bytes;
    }
    return at == size;
}

bool day_decode_city(FirstDay *day, const uint8_t *data, size_t size, int outer_parcels,
                     bool outer_cleared, const DayLayout *layout)
{
    if (!day || !data || size < 4 || size > DAY_SAVE_BYTES) return false;
    bool wrapped = !memcmp(data, "BBF1", 4);
    size_t at = 0, image = size, rest = 0;
    if (wrapped) {
        if (size < IMAGE_AT + 4 + 4) return false;
        size_t end = size - 4;
        at = IMAGE_AT;
        image = get32(data + 4);
        if (image > end - IMAGE_AT - 4 || size - image > DAY_PART_BYTES ||
            get32(data + end) != checksum(data, end)) return false;
        rest = end - IMAGE_AT - image;
    }
    FirstDay next;
    int version;
    if (!day_read_image(&next, data + at, image, outer_parcels, outer_cleared, layout, &version) ||
        (wrapped && !read_parts(&next, data + at + image, rest)) ||
        !day_loaded_valid(&next, version, layout)) return false;
    *day = next;
    return true;
}
