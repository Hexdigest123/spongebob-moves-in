/* Headless installer fixtures. Only write inside a newly created directory. */
#include "core/daily.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(path) _mkdir(path)
#define enter_dir _chdir
#else
#include <sys/stat.h>
#include <unistd.h>
#define make_dir(path) mkdir(path, 0700)
#define enter_dir chdir
#endif

#define BASE "layout.v1"
#define CHECK(test) do { if (!(test)) { fprintf(stderr, "Profile failed: %s\n", #test); return 1; } } while (0)

/* Original BBD1 capture from tests/day_save_test.c (17 ticks into a crop). */
static const unsigned char legacy[] =
    "BBD1\x6b\x00\x00\x00\x0a\x00\x00\x00\x01\x00\x00\x00"
    "\x03\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x00\x00\x07\x00\x00\x00\x00\x00\x00\x00"
    "\x47\x02\x00\x00\xff\xff\xff\xff\x00\x00\x00\x00\xff\xff\xff\xff"
    "\x00\x00\x00\x00\xff\xff\xff\xff\x00\x00\x00\x00\xff\xff\xff\xff"
    "\x00\x00\x00\x00\xff\xff\xff\xff\x00\x00\x00\x00\xff\xff\xff\xff"
    "\x00\x00\x00\x00\xff\xff\xff\xff\x00\x00\x00\x00\x0d\x00\x00\x00"
    "\x15\x00\x00\x00\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff\xff"
    "\xff\xff\xff\xff\x05\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x06\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x05\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x00\x00\x17\x23\x00\x00\x0a\x00\x00\x00"
    "\x00\x00\x00\x00\x4d\x10\x00\x00" "Coral Cove\0om"
    "\0\0\0\0\0\0\0\0\0\0\0\0\xb7\x41\x35\x83";
static const unsigned char mix[] = {'M','I','X','1', 35, 60, 85, 25, 1};

static bool write_bytes(const char *path, const unsigned char *data, size_t size)
{
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

int main(int argc, char **argv)
{
    if (argc != 3 || (strcmp(argv[1], "create") && strcmp(argv[1], "verify"))) {
        fprintf(stderr, "Usage: package-profile create|verify DIRECTORY\n");
        return 2;
    }
    bool create = !strcmp(argv[1], "create");
    if (create) CHECK(make_dir(argv[2]) == 0);
    CHECK(enter_dir(argv[2]) == 0);
    FirstDay day;
    Town town = {0};
    if (create) {
        CHECK(write_bytes(BASE ".town1", legacy, sizeof legacy - 1));
        day_init(&day);
        strcpy(day.name, "Pearl Bay");
        day.kitchen.coins = 321;
        CHECK(day_save(&day, BASE ".town2"));
        strcpy(day.name, "Sunset Reef");
        day.saved_at = 51000000000LL;
        day.saved_fast = true;
        CHECK(day_daily_claim(&day, 20260101, NULL));
        CHECK(day_save(&day, BASE ".town3"));
        CHECK(town_place(&town, footprints, (Object){PINEAPPLE, 8, 9}, -1));
        CHECK(town_path(&town, footprints, (Cell){7, 9}, true));
        CHECK(town_save(&town, BASE));
        CHECK(write_bytes(BASE ".audio", mix, sizeof mix));
    }
    CHECK(day_load(&day, BASE ".town1") && !strcmp(day.name, "Coral Cove"));
    CHECK(day.kitchen.jobs[0].food == LETTUCE && day.kitchen.jobs[0].ticks == 583);
    CHECK(day_load(&day, BASE ".town2") && !strcmp(day.name, "Pearl Bay") && day.kitchen.coins == 321);
    CHECK(day_load(&day, BASE ".town3") && !strcmp(day.name, "Sunset Reef"));
    CHECK(day.saved_at == 51000000000LL && day.saved_fast && day.daily.date == 20260101);
    CHECK(town_load(&town, footprints, BASE) && town.count == 1 && town.paths[9][7]);
    CHECK(town.objects[0].kind == PINEAPPLE && town.objects[0].x == 8 && town.objects[0].y == 9);
    FILE *f = fopen(BASE ".audio", "rb");
    unsigned char data[sizeof mix + 1];
    CHECK(f && fread(data, 1, sizeof data, f) == sizeof mix && !ferror(f));
    CHECK(fclose(f) == 0 && !memcmp(data, mix, sizeof mix));
    return 0;
}
