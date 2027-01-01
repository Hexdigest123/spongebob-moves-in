/* Exercise the real writers and loaders in a private directory under CTest's cwd. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "core/city.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "core/save_file.h"
#include "core/season.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define enter_dir(path) _chdir(path)
#define make_dir(path) _mkdir(path)
#define remove_dir(path) _rmdir(path)
#else
#include <sys/stat.h>
#include <unistd.h>
#define enter_dir(path) chdir(path)
#define make_dir(path) mkdir(path, 0700)
#define remove_dir(path) rmdir(path)
#ifdef __linux__
#include <fcntl.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#endif
#endif

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while (0)

// Exercise the original test decorations as well as a real winter gift.
const int prize_kinds[MAX_KINDS] = {[BENCH]=BENCH, [MAILBOX]=MAILBOX, [WINTER_PLANT_2]=118};

typedef struct {
    unsigned char bytes[DAY_SAVE_BYTES + 1024]; // Also fits the first City parcel.
    size_t size;
} Image;

typedef struct {
    const char *path, *tmp, *lck;
    Image committed;
} Slot;

#define SLOT(name) { .path = name, .tmp = name ".tmp", .lck = name ".lck" }
static Slot layout = SLOT("layout.v1");
static Slot story = SLOT("layout.v1.town1");
static Slot legacy = SLOT("layout.v1.town2");
static Slot other = SLOT("layout.v1.town3");
static Slot *const slots[] = {&layout, &story, &legacy, &other};
enum { SLOT_COUNT = sizeof slots / sizeof slots[0] };
static char directory[40];
static bool owned, inside;

static void cleanup(void)
{
    if (!owned) return;
    if (inside) {
        remove(".tmp");
        remove(".lck");
        for (int i = 0; i < SLOT_COUNT; ++i) {
            Slot *s = slots[i];
            if (remove(s->tmp) != 0) remove_dir(s->tmp);
            if (remove(s->lck) != 0) remove_dir(s->lck);
            if (remove(s->path) != 0) remove_dir(s->path);
        }
        if (enter_dir("..") != 0) return;
        inside = false;
    }
    if (remove_dir(directory) == 0) owned = false;
}

static void setup(void)
{
    CHECK(atexit(cleanup) == 0);
    for (int i = 0; i < 1000; ++i) {
        snprintf(directory, sizeof directory, "save_recovery_test-%d", i);
        if (make_dir(directory) == 0) {
            owned = true;
            break;
        }
        CHECK(errno == EEXIST);
    }
    CHECK(owned);
    // Confine even a broken empty-path writer's ".tmp" and ".lck" here.
    CHECK(enter_dir(directory) == 0);
    inside = true;
}

static void read_file(const char *path, Image *image)
{
    FILE *f = fopen(path, "rb");
    CHECK(f);
    image->size = fread(image->bytes, 1, sizeof image->bytes, f);
    bool ok = feof(f) && !ferror(f);
    CHECK(fclose(f) == 0 && ok);
}

static void write_file(const char *path, const Image *image, size_t size)
{
    CHECK(size <= image->size);
    FILE *f = fopen(path, "wb");
    CHECK(f);
    bool ok = fwrite(image->bytes, 1, size, f) == size;
    CHECK(fclose(f) == 0 && ok);
}

static bool missing(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return errno == ENOENT;
    fclose(f);
    return false;
}

static void remember(Slot *slot, const char *header)
{
    CHECK(missing(slot->tmp));
    read_file(slot->path, &slot->committed);
    CHECK(slot->committed.size > strlen(header));
    CHECK(!memcmp(slot->committed.bytes, header, strlen(header)));
}

static void unchanged(const char *path, const Image *expected)
{
    Image actual;
    read_file(path, &actual);
    CHECK(actual.size == expected->size && !memcmp(actual.bytes, expected->bytes, actual.size));
}

// Keep a valid FNV-1a checksum so that only the changed bytes count.
static void sign(Image *image)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < image->size - 4; ++i) hash = (hash ^ image->bytes[i]) * 16777619u;
    for (int i = 0; i < 4; ++i) image->bytes[image->size - 4 + i] = (unsigned char)(hash >> (8 * i));
}

static void check_committed(const FirstDay *day, const Town *town)
{
    for (int i = 0; i < SLOT_COUNT; ++i)
        unchanged(slots[i]->path, &slots[i]->committed);

    FirstDay loaded;
    Town saved;
    CHECK(day_load(&loaded, story.path));
    CHECK(!strcmp(loaded.name, day->name) && loaded.kitchen.coins == day->kitchen.coins);
    CHECK(loaded.saved_at == day->saved_at && loaded.saved_fast == day->saved_fast);
    CHECK(loaded.construction[JAIL_LOT] == day->construction[JAIL_LOT]);
    CHECK(town_load(&saved, footprints, layout.path));
    CHECK(saved.count == town->count);
    CHECK(!memcmp(saved.objects, town->objects, (size_t)town->count * sizeof(Object)));
    CHECK(!memcmp(saved.flipped, town->flipped, (size_t)town->count));
    CHECK(!memcmp(saved.light_mode, town->light_mode, (size_t)town->count));
    CHECK(!memcmp(saved.paths, town->paths, sizeof saved.paths));
}

static void empty_path(void)
{
    Town starter, loaded;
    starter_town(&starter);
    SaveLock lock;
    CHECK(save_lock(&lock, layout.path) == SAVE_LOCKED);
    CHECK(!town_save(&starter, "./layout.v1") && missing(layout.tmp));
    save_unlock(&lock);
    CHECK(town_save(&starter, "./layout.v1"));
    remember(&layout, "BBTOWN 1\n");
    CHECK(town_load(&loaded, footprints, layout.path) && loaded.count == starter.count);

    CHECK(inside && missing(".tmp"));
    write_file(".tmp", &legacy.committed, legacy.committed.size);
    CHECK(!town_save(&starter, "") && missing(".lck"));
    unchanged(".tmp", &legacy.committed);
    unchanged(layout.path, &layout.committed);
    CHECK(remove(".tmp") == 0);
}

static void invalid_layouts(const Town *town)
{
    // Validation must finish before the writer even opens the staging file.
    write_file(layout.tmp, &legacy.committed, legacy.committed.size);
#define REJECT_LAYOUT(field, value) do { \
    Town bad = *town; \
    bad.field = (value); \
    CHECK(!town_save(&bad, layout.path)); \
    unchanged(layout.path, &layout.committed); \
    unchanged(layout.tmp, &legacy.committed); \
} while (0)
    // Use the unflipped object so facing checks cannot mask an invalid kind.
    REJECT_LAYOUT(objects[1].kind, -1);
    REJECT_LAYOUT(objects[1].kind, KIND_COUNT);
    REJECT_LAYOUT(objects[1].kind, MAX_KINDS);
    REJECT_LAYOUT(objects[0].x, TOWN_SIZE);
    REJECT_LAYOUT(objects[0].y, -1);
    REJECT_LAYOUT(flipped[0], 4);
    REJECT_LAYOUT(flipped[1], 2); // Streetlights have no rear facing.
    REJECT_LAYOUT(light_mode[1], 11);

    // The rotated 5x3 restaurant fits exactly in the bottom right corner.
    REJECT_LAYOUT(objects[2].x, TOWN_SIZE - 4);
    REJECT_LAYOUT(flipped[2], 2);
    REJECT_LAYOUT(objects[1], ((Object){STREET_LIGHT, TOWN_SIZE - 1, TOWN_SIZE - 1}));
    REJECT_LAYOUT(paths[TOWN_SIZE - 1][TOWN_SIZE - 1], true);
#undef REJECT_LAYOUT
    CHECK(remove(layout.tmp) == 0);
}

// Directories reliably block creation of the temporary files, even as root.
static void block_staging(const FirstDay *day, const Town *town)
{
    CHECK(make_dir(story.tmp) == 0 && make_dir(layout.tmp) == 0);
    CHECK(!day_save(day, story.path));
    CHECK(!town_save(town, layout.path));
    CHECK(remove_dir(story.tmp) == 0 && remove_dir(layout.tmp) == 0);
}

#ifdef __linux__
// Limit only this process so a real partial write fails during fwrite or flush.
static void short_write(const FirstDay *day, const Town *town)
{
    struct rlimit saved;
    CHECK(getrlimit(RLIMIT_FSIZE, &saved) == 0);
    struct rlimit limit = saved;
    limit.rlim_cur = 64;
    void (*handler)(int) = signal(SIGXFSZ, SIG_IGN);
    CHECK(handler != SIG_ERR);
    CHECK(setrlimit(RLIMIT_FSIZE, &limit) == 0);
    bool wrote_story = day_save(day, story.path);
    bool wrote_layout = town_save(town, layout.path);
    CHECK(setrlimit(RLIMIT_FSIZE, &saved) == 0);
    CHECK(signal(SIGXFSZ, handler) != SIG_ERR);
    CHECK(!wrote_story && !wrote_layout);
    CHECK(missing(story.tmp) && missing(layout.tmp));
}

// A private pipe accepts the whole layout but rejects fsync. Its read end
// also proves the buffered data reached the file descriptor before failure.
static void sync_failure(const Town *town)
{
    CHECK(mkfifo(layout.tmp, 0600) == 0);
    int reader = open(layout.tmp, O_RDONLY | O_NONBLOCK);
    CHECK(reader >= 0);
    bool saved = town_save(town, layout.path);
    char bytes[4096];
    ssize_t size = read(reader, bytes, sizeof bytes);
    CHECK(close(reader) == 0);
    CHECK(!saved && size >= 4 && !memcmp(bytes + size - 4, "end\n", 4));
    CHECK(access(layout.tmp, F_OK) == -1 && errno == ENOENT);
    unchanged(layout.path, &layout.committed);
}
#endif

static void retry(const FirstDay *day, const Town *town, const char *version, const char *header)
{
    CHECK(day_save(day, story.path));
    unchanged(layout.path, &layout.committed);
    remember(&story, version);
    CHECK(town_save(town, layout.path));
    remember(&layout, header);
    check_committed(day, town);
}

static void reject(FirstDay *day, Town *town, const Image *binary, const Image *text)
{
    write_file(story.path, binary, binary->size);
    write_file(layout.path, text, text->size);
    unsigned char before_day[sizeof *day], before_town[sizeof *town];
    memcpy(before_day, day, sizeof *day);
    memcpy(before_town, town, sizeof *town);
    errno = ENOENT; // A prior missing slot must not turn a bad slot into an empty one.
    CHECK(day_read_file(day,story.path) == STORY_UNREADABLE);
    uint64_t revision = 1;
    CHECK(city_slot_inspect(day, story.path, &revision) == STORY_UNREADABLE && !revision);
    CHECK(!day_save_slot(day,story.path,true) && !day_save_slot(day,story.path,false));
    CHECK(!day_load(day, story.path));
    CHECK(!memcmp(before_day, day, sizeof *day));
    CHECK(!town_load(town, footprints, layout.path));
    CHECK(!memcmp(before_town, town, sizeof *town));
    // The old window is still open. Neither autosave nor a retry on quit
    // may replace the newer or damaged layout, even its staging file.
    write_file(layout.tmp, &layout.committed, layout.committed.size);
    CHECK(!town_save(town, layout.path) && !town_save(town, layout.path));
    unchanged(layout.tmp, &layout.committed);
    CHECK(remove(layout.tmp) == 0);
    unchanged(story.path, binary);
    unchanged(layout.path, text);
}

static void damaged_files(FirstDay *day, Town *town)
{
    Image binary = story.committed, text = layout.committed;
    --binary.size;
    --text.size;
    reject(day, town, &binary, &text);

    ++binary.size;
    ++text.size;
    memcpy(binary.bytes, "BBEZ", 4);
    sign(&binary);
    text.bytes[strlen("BBTOWN ")] = '9';
    reject(day, town, &binary, &text);
    // Future objects may appear under a version we still recognize.
    text = layout.committed;
    size_t at = strlen("BBTOWN 1\nobjects 2\n");
    CHECK(text.bytes[at+1] == ' ' && text.size + 2 < sizeof text.bytes);
    memmove(text.bytes + at + 3, text.bytes + at + 1, text.size - at - 1);
    memcpy(text.bytes + at, "999", 3);
    text.size += 2;
    reject(day, town, &binary, &text);
    write_file(story.path, &story.committed, story.committed.size);
    write_file(layout.path, &layout.committed, layout.committed.size);
}

static void lock_contention(void)
{
    FirstDay day, live;
    SaveLock lock, probe;
    day_init(&day);
    strcpy(day.name, "Old Wharf");
    CHECK(day_read_file(&day, legacy.path) == STORY_ABSENT);
    CHECK(make_dir(legacy.lck) == 0);
    CHECK(save_lock(&lock, legacy.path) == SAVE_LOCK_ERROR);
    CHECK(!day_save_slot(&day, legacy.path, true) && remove_dir(legacy.lck) == 0);

    City *city = city_import(&day, 1);
    CHECK(save_lock(&lock, legacy.path) == SAVE_LOCKED);
    CHECK(!day_save_slot(&day, legacy.path, true));
    CHECK(city && !city_save(city, legacy.path));
    CHECK(missing(legacy.path) && missing(legacy.tmp));
    save_unlock(&lock);
    CHECK(!missing(legacy.lck));
    CHECK(day_save_slot(&day, legacy.path, true));
    remember(&legacy, "BBD3");
    strcpy(day.name, "Other Harbor");
    CHECK(!day_save_slot(&day, legacy.path, true));
    unchanged(legacy.path, &legacy.committed);

    CHECK(city_slot_load(&city, legacy.path, 1) && city_attach(city, &live));
    int coins = ++live.kitchen.coins;
    CHECK(save_lock(&lock, legacy.path) == SAVE_LOCKED);
    // A different slot can still be created while this one is busy.
    day.saved_at = INT64_C(0x123456789);
    CHECK(day_save_slot(&day, other.path, true));
    remember(&other, "BBDT");
    write_file(legacy.tmp, &other.committed, other.committed.size);
    CHECK(!day_save(&day, legacy.path) && !day_save_slot(&day, legacy.path, false));
    CHECK(!city_slot_save(city, legacy.path) && city_slot_busy(city) && !city_slot_conflict(city));
    CHECK(save_lock(&probe, legacy.path) == SAVE_BUSY);
    unchanged(legacy.path, &legacy.committed);
    unchanged(legacy.tmp, &other.committed);
    save_unlock(&lock);

    // A real staging failure clears the busy indication and releases the lock.
    CHECK(remove(legacy.tmp) == 0 && make_dir(legacy.tmp) == 0);
    CHECK(!city_slot_save(city, legacy.path) && !city_slot_busy(city) && !city_slot_conflict(city));
    unchanged(legacy.path, &legacy.committed);
    CHECK(remove_dir(legacy.tmp) == 0 && city_slot_save(city, legacy.path));
    CHECK(!city_slot_busy(city) && !city_slot_conflict(city));
    CHECK(day_load(&day, legacy.path) && day.kitchen.coins == coins);
    remember(&legacy, "BBD3");

    // A nonempty sidecar is a lock error, even with no competing writer.
    ++live.kitchen.coins;
    write_file(legacy.lck, &other.committed, other.committed.size);
    CHECK(!city_slot_update(city, legacy.path) && city_slot_lock_error(city));
    CHECK(!city_slot_busy(city) && !city_slot_conflict(city) && missing(legacy.tmp));
    unchanged(legacy.lck, &other.committed);
    unchanged(legacy.path, &legacy.committed);
    write_file(legacy.lck, &other.committed, 0);
    CHECK(city_slot_update(city, legacy.path) && !city_slot_lock_error(city));
    CHECK(day_load(&day, legacy.path) && day.kitchen.coins == live.kitchen.coins);
    remember(&legacy, "BBD3");
    city_free(city);
}

static void retry_deleted(City *city, const Slot *slot)
{
    for (int attempt = 0; attempt < 2; ++attempt) {
        CHECK(!city_slot_update(city, slot->path) && city_slot_conflict(city) && !city_slot_busy(city));
        CHECK(missing(slot->path) && missing(slot->tmp));
    }
}

static uint64_t delete_while_open(City *city, const Slot *slot)
{
    FirstDay card;
    uint64_t stale, current;
    CHECK(city_slot_inspect(&card, slot->path, &stale) == STORY_SAVED && stale);
    CHECK(city_slot_update(city, slot->path));
    Image saved;
    read_file(slot->path, &saved);
    CHECK(!city_slot_delete(slot->path, stale));
    CHECK(city_slot_inspect(&card, slot->path, &current) == STORY_SAVED && current);
    CHECK(current != stale && card.kitchen.coins == city_story(city)->kitchen.coins);

    SaveLock lock;
    CHECK(save_lock(&lock, slot->path) == SAVE_LOCKED);
    CHECK(!city_slot_delete(slot->path, current));
    CHECK(!city_slot_update(city, slot->path) && city_slot_busy(city));
    CHECK(!city_slot_lock_error(city) && !city_slot_conflict(city));
    save_unlock(&lock);
    unchanged(slot->path, &saved);
    CHECK(city_slot_delete(slot->path, current) && missing(slot->path) && !missing(slot->lck));
    retry_deleted(city, slot);
    return current;
}

static void concurrent_delete(void)
{
    City *city = NULL;
    FirstDay live, replacement;
    CHECK(city_slot_load(&city, legacy.path, 1) && city_attach(city, &live));
    ++live.kitchen.coins;
    uint64_t deleted = delete_while_open(city, &legacy);

    // The first City save must also respect deletion of its plain Story source.
    CityQuote quote;
    CHECK(city_quote(city, (Cell){0,1}, &quote) && city_purchase(city, quote));
    CHECK(city_quote(city, (Cell){-1,1}, &quote) && city_purchase(city, quote));
    retry_deleted(city, &legacy);

    uint64_t empty = deleted;
    CHECK(city_slot_inspect(&replacement, legacy.path, &empty) == STORY_ABSENT && !empty);
    day_init(&replacement);
    strcpy(replacement.name, "New Wharf");
    CHECK(day_save_slot(&replacement, legacy.path, true));
    remember(&legacy, "BBD3");
    CHECK(!city_slot_delete(legacy.path, empty) && !city_slot_delete(legacy.path, deleted));
    CHECK(!city_slot_update(city, legacy.path) && city_slot_conflict(city));
    unchanged(legacy.path, &legacy.committed);

    // Saving a copy still works. An outer road changes only the City extension.
    CHECK(city_slot_save(city, story.path));
    CHECK(city_slot_load(&city, story.path, 1) && city_attach(city, &live));
    CHECK(city_pave(city, (Cell){-1,13}, true));
    delete_while_open(city, &story);
    city_free(city);
}

// A newer build saves the town that is still open here. Retrying can't help,
// so both writers have to report the change like one from this build.
static void newer_while_open(void)
{
    City *city = NULL;
    FirstDay live;
    CHECK(city_slot_load(&city, legacy.path, 1) && city_attach(city, &live));
    Image newer = legacy.committed;
    memcpy(newer.bytes, "BBEZ", 4);
    sign(&newer);
    for (int land = 0; land < 2; ++land) {
        write_file(legacy.path, &newer, newer.size);
        ++live.kitchen.coins;
        CityQuote quote;
        if (land) CHECK(city_quote(city, (Cell){0,1}, &quote) && city_purchase(city, quote));
        for (int attempt = 0; attempt < 2; ++attempt) {
            CHECK(!city_slot_update(city, legacy.path) && city_slot_conflict(city));
            CHECK(!city_slot_busy(city) && !city_slot_lock_error(city) && missing(legacy.tmp));
            unchanged(legacy.path, &newer);
        }
        // A bad checksum and an unreadable path both fail safely, without
        // telling the player that another window saved a different version.
        write_file(legacy.path, &newer, newer.size - 1);
        CHECK(!city_slot_update(city, legacy.path) && !city_slot_conflict(city));
        CHECK(remove(legacy.path) == 0 && make_dir(legacy.path) == 0);
        CHECK(!city_slot_update(city, legacy.path) && !city_slot_conflict(city));
        CHECK(remove_dir(legacy.path) == 0);
        // The version this session knows is back, so saving goes on.
        write_file(legacy.path, &legacy.committed, legacy.committed.size);
        CHECK(city_slot_update(city, legacy.path) && !city_slot_conflict(city));
        read_file(legacy.path, &legacy.committed);
        FirstDay saved;
        CHECK(city_slot_summary(&saved, legacy.path) && saved.kitchen.coins == live.kitchen.coins);
    }
    city_free(city);
}

static void put32(unsigned char *p, size_t value)
{
    for (int i = 0; i < 4; ++i) p[i] = (unsigned char)(value >> (8 * i));
}

static Image titled(const Image *image, const char *magic)
{
    Image copy = *image;
    memcpy(copy.bytes, magic, 4);
    sign(&copy);
    return copy;
}

// BBF1 around a Story image, with one optional part.
static Image wrapped(const Image *image, const char *tag)
{
    Image out = {.size = 8 + image->size + 4 + 8 + 8 + 4};
    CHECK(out.size <= sizeof out.bytes);
    unsigned char *p = out.bytes + 8 + image->size;
    memcpy(out.bytes, "BBF1", 4);
    put32(out.bytes + 4, image->size);
    memcpy(out.bytes + 8, image->bytes, image->size);
    put32(p, 1);
    memcpy(p + 4, tag, 4);
    put32(p + 8, 8);
    put32(p + 12, 1); // For OUTF: one outfit, owned but not worn.
    sign(&out);
    return out;
}

// The same City with another Story image inside.
static Image city_with(const Image *city, const Image *image)
{
    enum { HEADER = 44 };
    size_t old = city->bytes[4] | (size_t)city->bytes[5] << 8;
    Image out = {.size = city->size - old + image->size};
    CHECK(out.size <= sizeof out.bytes);
    memcpy(out.bytes, city->bytes, HEADER);
    put32(out.bytes + 4, image->size);
    memcpy(out.bytes + HEADER, image->bytes, image->size);
    memcpy(out.bytes + HEADER + image->size, city->bytes + HEADER + old, city->size - HEADER - old);
    sign(&out);
    return out;
}

static void classify(const Image *image, StoryFileState state, bool newer)
{
    FirstDay day;
    bool later = !newer;
    uint64_t revision = 1;
    write_file(legacy.path, image, image->size);
    CHECK(city_slot_preview(&day, legacy.path, &revision, &later) == state);
    CHECK(later == newer && (revision != 0) == (state == STORY_SAVED));
    unchanged(legacy.path, image);
}

// "Saved by a newer version" has to be true. Damage never looks like it.
static void newer_files(void)
{
    City *city = NULL;
    FirstDay live;
    CHECK(city_slot_load(&city, legacy.path, 1) && city_attach(city, &live) && city_purchases(city));
    Image expanded, plain = other.committed;
    read_file(legacy.path, &expanded);
    CHECK(!memcmp(expanded.bytes, "BBC2", 4));

    Image next = titled(&plain, "BBEG"), known = wrapped(&plain, "OUTF"), part = wrapped(&plain, "NEXT");
    classify(&plain, STORY_SAVED, false);
    classify(&expanded, STORY_SAVED, false);
    classify(&known, STORY_SAVED, false);
    const Image later[] = {
        next, titled(&plain, "BBEZ"), titled(&plain, "BBF2"),
        part, wrapped(&next, "OUTF"), titled(&expanded, "BBCh"), titled(&expanded, "BBCz"),
        city_with(&expanded, &next), city_with(&expanded, &part)
    };
    for (size_t i = 0; i < sizeof later / sizeof *later; ++i) {
        classify(&later[i], STORY_UNREADABLE, true);
        CHECK(!city_slot_update(city, legacy.path) && city_slot_conflict(city));
        CHECK(missing(legacy.tmp));
        unchanged(legacy.path, &later[i]);
        // One changed bit anywhere, or a missing end, is damage.
        for (size_t at = 0; at < later[i].size; at += at < 64 ? 1 : 97) {
            Image damaged = later[i];
            damaged.bytes[at] ^= 1;
            classify(&damaged, STORY_UNREADABLE, false);
        }
        Image cut = later[i];
        --cut.size;
        classify(&cut, STORY_UNREADABLE, false);
    }
    city_free(city);

    // Formats this build knows, with a valid checksum but the wrong content.
    const char *const old[] = {"BBE3", "BBD7", "BBEF", "BBC1", "BBC4", "BBCg", "BBXX",
                               "BBG1", "BBE[", "BBF0", "BBF:", "BBC{", "BBC\xff"};
    for (size_t i = 0; i < sizeof old / sizeof *old; ++i) {
        Image wrong = titled(&plain, old[i]);
        classify(&wrong, STORY_UNREADABLE, false);
    }
    Image empty = {.size = 0}, none = wrapped(&plain, "OUTF");
    classify(&empty, STORY_UNREADABLE, false);
    put32(none.bytes + 8 + plain.size, 0);
    sign(&none);
    classify(&none, STORY_UNREADABLE, false);

    // Unknown tags only count in a complete wrapper with an intact image.
    const size_t count = 8 + plain.size;
    const struct { size_t at; uint32_t value; } bad[] = {
        {4, UINT32_MAX}, {8, 0}, {count, 0}, {count, 2}, {count+4, 0},
        {count+8, 0}, {count+8, 7}, {count+8, UINT32_MAX}
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        Image wrong = part;
        put32(wrong.bytes + bad[i].at, bad[i].value);
        sign(&wrong);
        classify(&wrong, STORY_UNREADABLE, false);
    }
    Image nested = wrapped(&part, "NEXT");
    classify(&nested, STORY_UNREADABLE, false);
    Image both = known;
    memcpy(both.bytes + both.size - 4, part.bytes + count + 4, 16);
    both.size += 16;
    put32(both.bytes + count, 2);
    sign(&both);
    classify(&both, STORY_UNREADABLE, true);
    memcpy(both.bytes + count + 4, "NEXT", 4);
    sign(&both);
    classify(&both, STORY_UNREADABLE, false);
    Image inner = city_with(&expanded, &part);
    inner.bytes[44+12] ^= 1;
    sign(&inner);
    classify(&inner, STORY_UNREADABLE, false);

    bool newer = true;
    CHECK(remove(legacy.path) == 0);
    CHECK(city_slot_preview(&live, legacy.path, NULL, &newer) == STORY_ABSENT && !newer);
    newer = true;
    CHECK(make_dir(legacy.path) == 0);
    CHECK(city_slot_preview(&live, legacy.path, NULL, &newer) == STORY_UNREADABLE && !newer);
    CHECK(remove_dir(legacy.path) == 0);
    write_file(legacy.path, &legacy.committed, legacy.committed.size);
}

// An unknown part cannot hide damage in a known one.
static void damaged_part(City *city, const Image *outer, const Image *wrapper, size_t at, size_t value)
{
    CHECK(at + 4 <= wrapper->size - 4);
    Image bad = *wrapper;
    put32(bad.bytes + at, value);
    sign(&bad);
    if (outer) bad = city_with(outer, &bad);
    classify(&bad, STORY_UNREADABLE, false);
    CHECK(!city_slot_update(city, legacy.path) && !city_slot_conflict(city));
    unchanged(legacy.path, &bad);
}

// Keep the pre-wardrobe cases alongside a winter with a special wish and outfit job.
static void full_slot(bool winter, bool job)
{
    FirstDay d;
    day_init(&d);
    d.kitchen.xp = 900;
    d.kitchen.coins = 100000;
    d.harvests = 63;
    d.sectors = 0xffff;
    d.lots[PINEAPPLE_LOT] = (Cell){11,21};
    d.lots[DAVE_LOT] = (Cell){16,13};
    d.wishes[DAVE].served = 1;
    d.lots[BAKERY_LOT] = (Cell){20,9};
    CHECK(day_clear(&d, (Cell){10,2}, 0));
    d.lots[PATRICK_LOT] = (Cell){15,21};
    d.lots[SQUIDWARD_LOT] = (Cell){13,4};
    d.lots[CINEMA_LOT] = (Cell){15,16};
    CHECK(day_welcome_gene(&d) && day_critic_start(&d));
    CHECK(outfit_earn(&d, OUTFIT_ABRASIVE) && outfit_wear(&d, SPONGEBOB, OUTFIT_ABRASIVE));
    CHECK(day_tuxedo_start(&d) && day_work_enter(&d, SQUIDWARD));
    if (job) {
        d.wishes[KRABS].served = d.wishes[SPONGEBOB].served = 1;
        d.croutons_made = 1;
        d.learned[0] = recipes[CROUTONS].did;
        d.learned[1] = recipes[SEA_SIR_SALAD].did;
        d.wishes[SPONGEBOB].food = SALAD;
        CHECK(day_special_wish(&d, SPONGEBOB) && day_outfit_job_start(&d, 0));
    }
    for (int i = 0; i < PRIZE_LIMIT; ++i)
        CHECK(prize_win(&d, winter ? WINTER_PLANT_2 : i%2 ? BENCH : MAILBOX));
    d.saved_at = 100;
    if (winter) {
        CHECK(season_date(&d, 20270106) == SEASON_STARTED);
        d.season.credited_until = d.saved_at + 1;
    }
    CHECK(remove(legacy.path) == 0 && day_save_slot(&d, legacy.path, true));

    City *city = NULL;
    CHECK(city_slot_load(&city, legacy.path, 7) && city_attach(city, &d));
    const char *const formats[] = {"BBF1","BBC2","BBC3","BBCg"};
    Cell placed = {0};
    for (int land = 0; land < (winter ? 4 : 2); ++land) {
        CityQuote quote;
        if (land == 1) CHECK(city_quote(city, (Cell){-1,1}, &quote) && city_purchase(city, quote));
        if (land == 2) {
            Town town;
            CHECK(day_town(&d, &town));
            for (int x = -9; x < 0 && !prizes_placed(&d); ++x)
                for (int y = 9; y < 18 && !prizes_placed(&d); ++y) {
                    Object gift = {WINTER_PLANT_2,x,y};
                    if (city_check_story(city, &town, gift, -1, 1) == PLACE_OK) {
                        CHECK(prize_place(&d, &town, PRIZE_LIMIT-1, gift, 1));
                        placed = (Cell){x,y};
                    }
                }
            CHECK(prizes_placed(&d) == 1 && city_sync_story(city, &town));
        }
        if (land == 3) CHECK(city_quote(city, (Cell){4,0}, &quote) && city_purchase(city, quote));
        CHECK(city_slot_update(city, legacy.path));
        Image saved, wrapper;
        read_file(legacy.path, &saved);
        CHECK(!memcmp(saved.bytes, formats[land], 4));
        classify(&saved, STORY_SAVED, false);
        wrapper.size = day_encode(&d, wrapper.bytes);
        CHECK(wrapper.size > 8192 && !memcmp(wrapper.bytes, "BBF1", 4));
        size_t count = 8 + (wrapper.bytes[4] | (size_t)wrapper.bytes[5] << 8);
        CHECK(count + 4 < wrapper.size && wrapper.bytes[count] == 4 + winter + job);
        put32(wrapper.bytes + count, 5 + winter + job);
        memcpy(wrapper.bytes + wrapper.size - 4, "NEXT\1\0\0\0x", 9);
        wrapper.size += 9;
        sign(&wrapper);
        Image future = land ? city_with(&saved, &wrapper) : wrapper;
        classify(&future, STORY_UNREADABLE, true);
        CHECK(!city_slot_update(city, legacy.path) && city_slot_conflict(city));
        unchanged(legacy.path, &future);

        const Image *outer = land ? &saved : NULL;
        size_t after_outfits = count + 4 + 16;
        if (job) {
            size_t ojob = after_outfits + 4;
            CHECK(!memcmp(wrapper.bytes + ojob, "OJOB", 4));
            // A later fixed image has no available diner data. It still has
            // an intact wrapper whose outfit masks and job IDs we can check.
            Image later = wrapper, base = {.size = count - 8};
            memcpy(base.bytes, later.bytes + 8, base.size);
            memcpy(base.bytes, "BBEG", 4);
            sign(&base);
            memcpy(later.bytes + 8, base.bytes, base.size);
            sign(&later);
            Image unknown = land ? city_with(&saved, &later) : later;
            classify(&unknown, STORY_UNREADABLE, true);
            damaged_part(city, outer, &later, after_outfits, 1u << PATRICK);
            damaged_part(city, outer, &later, ojob + 8, 999);
            damaged_part(city, outer, &wrapper, after_outfits, 1u << PATRICK);
            damaged_part(city, outer, &wrapper, ojob + 8, 999);
            damaged_part(city, outer, &wrapper, ojob + 16, outfit_job_defs[0].ticks + 1);
            after_outfits = ojob + 20;
        }
        if (winter) {
            // The very same checkpoint is invalid if it doesn't lead saved_at.
            size_t seas = wrapper.size - 9 - 4 - 112 - 8;
            CHECK(!memcmp(wrapper.bytes + seas, "SEAS", 4));
            damaged_part(city, outer, &wrapper, seas + 8 + 104, d.saved_at);
        }

        // A bad count and a reserved code in the last slot are both damage.
        size_t prizes = after_outfits + 16 + 24;
        CHECK(prizes + 12 < wrapper.size && !memcmp(wrapper.bytes + prizes, "PRIZ", 4));
        damaged_part(city, outer, &wrapper, prizes + 8, PRIZE_LIMIT + 1);
        damaged_part(city, outer, &wrapper, prizes + 12 + 20*(PRIZE_LIMIT-1), 132);
        write_file(legacy.path, &saved, saved.size);
    }

    // The restored checkpoint matures the search once. Only collection pays.
    int coins = d.kitchen.coins, xp = d.kitchen.xp;
    int64_t now = d.saved_at + TUXEDO_TICKS;
    CHECK(!day_elapsed(&d, now) && d.tuxedo.phase == WORK_READY);
    CHECK(city_slot_update(city, legacy.path) && city_slot_load(&city, legacy.path, 7) && city_attach(city, &d));
    CHECK(!day_elapsed(&d, now) && d.kitchen.coins == coins && d.kitchen.xp == xp);
    Image unpaid;
    read_file(legacy.path, &unpaid);
    CHECK(day_tuxedo_claim(&d, NULL) && make_dir(legacy.tmp) == 0);
    CHECK(!city_slot_update(city, legacy.path) && !city_slot_conflict(city));
    unchanged(legacy.path, &unpaid);
    CHECK(remove_dir(legacy.tmp) == 0 && city_slot_update(city, legacy.path));
    CHECK(city_slot_load(&city, legacy.path, 7) && city_attach(city, &d));
    CHECK(!day_elapsed(&d, now) && !day_tuxedo_claim(&d, NULL));
    CHECK(d.kitchen.coins == coins + 65 && d.kitchen.xp == xp + 14);
    CHECK(outfit_owned(&d, OUTFIT_TUXEDO) && outfit_worn(&d, SPONGEBOB) == OUTFIT_ABRASIVE);
    if (job) {
        CHECK(d.wishes[SPONGEBOB].food == SEA_SIR_SALAD && d.usual_wish[SPONGEBOB] == SALAD+1);
        CHECK(outfit_wear(&d, SPONGEBOB, -1) && d.wishes[SPONGEBOB].food == SALAD);
        CHECK(day_outfit_job_claim(&d, 0, NULL) && city_slot_update(city, legacy.path));
        CHECK(city_slot_load(&city, legacy.path, 7) && city_attach(city, &d));
        CHECK(!day_outfit_job_claim(&d, 0, NULL) && !day_tuxedo_claim(&d, NULL));
        CHECK(d.kitchen.coins == coins + 76 && d.kitchen.xp == xp + 19);
    }
    CHECK(prize_count(&d, -1) == PRIZE_LIMIT);
    CHECK(d.prizes[PRIZE_LIMIT-1].kind == (winter ? WINTER_PLANT_2 : BENCH));
    CHECK(prizes_placed(&d) == winter);
    if (winter) {
        Prize gift = d.prizes[PRIZE_LIMIT-1];
        CHECK(gift.placed && gift.x == placed.x && gift.y == placed.y && gift.facing == 1);
        CHECK(city_at(city, placed) == 4095 && prize_count(&d, WINTER_PLANT_2) == PRIZE_LIMIT);
    }
    city_free(city);
    write_file(legacy.path, &legacy.committed, legacy.committed.size);
}

static void interrupted_story(void)
{
    Image partial = other.committed;
    partial.size /= 2;
#ifdef __linux__
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
        owned = false; // Only the parent may clean up, even on a failed CHECK.
        SaveLock lock;
        CHECK(save_lock(&lock, story.path) == SAVE_LOCKED);
        write_file(story.tmp, &partial, partial.size);
        _exit(EXIT_SUCCESS); // No save_unlock or atexit handlers.
    }
    int status;
    CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
#else
    write_file(story.tmp, &partial, partial.size);
#endif
    CHECK(!missing(story.lck));
    unchanged(story.tmp, &partial);
}

int main(void)
{
    setup();
    lock_contention();
    concurrent_delete();
    newer_while_open();
    newer_files();
    full_slot(false, false);
    full_slot(true, false);
    full_slot(true, true);
    FirstDay day;
    day_init(&day);
    strcpy(day.name, "North Shore");
    Town map, town = {0};
    CHECK(day_town(&day, &map) && day_build(&day, &map, (Object){PINEAPPLE,11,22}));
    day.harvests = 63;
    day.kitchen.coins = 20000;
    day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&day, &map, (Object){DAVE_HOME,20,21}) && day_deliver(&day, DAVE, 0, NULL));
    CHECK(day_build(&day, &map, (Object){BAKERY,20,9}));
    day.kitchen.xp = passport_xp(JAIL_LEVEL);
    CHECK(town_place(&town, footprints, (Object){PINEAPPLE,1,1}, -1));
    CHECK(town_place(&town, footprints, (Object){STREET_LIGHT,5,5}, -1));
    CHECK(town_path(&town, footprints, (Cell){4,5}, true));

    // A directory at the destination blocks Story replacement and Sandbox validation.
    CHECK(make_dir(story.path) == 0 && make_dir(layout.path) == 0);
    CHECK(!day_save(&day, story.path));
    CHECK(!town_save(&town, layout.path));
    CHECK(missing(story.tmp) && missing(layout.tmp));
    CHECK(remove_dir(story.path) == 0 && remove_dir(layout.path) == 0);
    empty_path();
    retry(&day, &town, "BBD3", "BBTOWN 1\n");

    FirstDay next = day;
    Town edited = town;
    CHECK(day_begin_build(&next, &map, (Object){JAIL,9,9}, 0));
    next.saved_at = INT64_C(0x234567890);
    next.saved_fast = true;
    CHECK(town_place_facing(&edited, footprints, edited.objects[0], 0, 3));
    edited.light_mode[1] = 7;
    CHECK(town_place_facing(&edited, footprints,
                            (Object){KRUSTY_KRAB, TOWN_SIZE - 5, TOWN_SIZE - 3}, -1, 3));
    CHECK(town_path(&edited, footprints, (Cell){3,5}, true));

    block_staging(&next, &edited);
    check_committed(&day, &town);
    damaged_files(&next, &edited);

    // Simulate an interrupted write by leaving just a prefix in each .tmp.
    Image old_day = story.committed, old_layout = layout.committed;
    interrupted_story();
    write_file(layout.tmp, &old_layout, old_layout.size / 2);
    check_committed(&day, &town);
    retry(&next, &edited, "BBED", "BBTOWN 4\n");

    invalid_layouts(&edited);
    day = next;
    day.kitchen.coins = -1;
    CHECK(!day_save(&day, story.path));
    check_committed(&next, &edited);
    day = next;
    town = edited;
    CHECK(!day_build_step(&day, 17));
    CHECK(day.construction[JAIL_LOT] == next.construction[JAIL_LOT] - 17);
    CHECK(town_path(&town, footprints, (Cell){2,5}, true));
    block_staging(&day, &town);
    check_committed(&next, &edited);
#ifdef __linux__
    short_write(&day, &town);
    check_committed(&next, &edited);
    sync_failure(&town);
    check_committed(&next, &edited);
#endif

    // A previous full save left in .tmp must never supersede the primary file.
    write_file(story.tmp, &old_day, old_day.size);
    write_file(layout.tmp, &old_layout, old_layout.size);
    check_committed(&next, &edited);
    damaged_files(&day, &town);
    retry(&day, &town, "BBED", "BBTOWN 4\n");
    CHECK(missing(legacy.tmp) && missing(other.tmp));
    cleanup();
    CHECK(!owned);
    return 0;
}
