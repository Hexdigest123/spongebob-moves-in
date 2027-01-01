/* Headless tests for src/core. Uses its own CHECK so it also runs with NDEBUG.
 * Save files are written to the current working directory and removed afterwards. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "catalog.h"

static int checks, failures;

#define CHECK(cond)                                                                \
    do {                                                                           \
        checks++;                                                                  \
        if (!(cond)) {                                                             \
            failures++;                                                            \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                          \
    } while (0)

enum { HOUSE, SHOP, LAMP, UNUSED };

static const Footprint sizes[MAX_KINDS] = {
    [HOUSE] = {2, 2},
    [SHOP] = {3, 2},
    [LAMP] = {1, 1},
    [UNUSED] = {0, 0},
};

#define SAVE_FILE "core_test_town.sav"
#define DOTS35 "..................................."
#define DOTS "." DOTS35

static bool town_equal(const Town *a, const Town *b)
{
    return a->count == b->count
        && memcmp(a->objects, b->objects, (size_t)a->count * sizeof a->objects[0]) == 0
        && memcmp(a->light_mode, b->light_mode, (size_t)a->count) == 0
        && memcmp(a->flipped, b->flipped, (size_t)a->count * sizeof a->flipped[0]) == 0
        && memcmp(a->paths, b->paths, sizeof a->paths) == 0;
}

static bool file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f)
        fclose(f);
    return f != NULL;
}

static void test_clock(void)
{
    static const int rates[] = {7, 10, 20, 24, 30, 50, 60, 75, 120, 144, 165, 240};
    Town reference = {0};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        SimClock clock = {0};
        Town replay = {0};
        int frames = rates[i] * 10, max_steps = 0;
        unsigned long long sum = 0;
        for (int f = 0; f < frames; f++) {
            int steps = sim_advance(&clock, 1.0 / rates[i], false);
            // Replay on tick boundaries, including frames crossing several
            // boundaries at once. Moves depend on every preceding edit.
            for (int j = 0; j < steps; j++) {
                int tick = (int)sum + j + 1;
                if (tick == 1) CHECK(town_place(&replay, sizes, (Object){HOUSE, 0, 0}, -1));
                if (tick % 10 == 0) {
                    Object house = replay.objects[0];
                    house.x++;
                    CHECK(town_place(&replay, sizes, house, 0));
                    CHECK(town_path(&replay, sizes, (Cell){house.x - 1, 0}, true));
                }
            }
            sum += (unsigned long long)steps;
            if (steps > max_steps)
                max_steps = steps;
        }
        if (clock.ticks != 300)
            fprintf(stderr, "  %d Hz render produced %llu ticks\n", rates[i], clock.ticks);
        CHECK(clock.ticks == 300);
        CHECK(sum == clock.ticks);
        CHECK(max_steps <= 5);
        CHECK(clock.remainder >= 0.0 && clock.remainder < 1e-6);
        CHECK(replay.objects[0].x == 30 && replay.paths[0][29]);
        if (i == 0) reference = replay;
        else CHECK(town_equal(&reference, &replay));
    }

    SimClock clock = {0};
    CHECK(sim_advance(&clock, 2.0, false) == 5); /* hitch: capped */
    CHECK(clock.ticks == 5 && clock.remainder == 0.0);
    CHECK(sim_advance(&clock, 1.0 / 60, false) == 0); /* backlog was dropped */
    CHECK(sim_advance(&clock, 1.0 / 60, false) == 1);

    clock = (SimClock){0};
    sim_advance(&clock, 0.02, false); /* 0.6 tick pending */
    CHECK(sim_advance(&clock, 10.0, true) == 0);
    CHECK(clock.ticks == 0 && clock.remainder == 0.0); /* pause discards time */
    CHECK(sim_advance(&clock, 0.02, false) == 0);
    CHECK(sim_advance(&clock, 1.0 / 30, false) == 1);
    CHECK(sim_advance(&clock, -1.0, false) == 0);
    CHECK(sim_advance(&clock, NAN, false) == 0);
    CHECK(sim_advance(&clock, INFINITY, false) == 0);
    CHECK(clock.ticks == 1);
}

static void test_bounds(void)
{
    Town t = {0};
    CHECK(town_inside((Cell){0, 0}) && town_inside((Cell){35, 35}));
    CHECK(!town_inside((Cell){-1, 0}) && !town_inside((Cell){0, -1}));
    CHECK(!town_inside((Cell){36, 0}) && !town_inside((Cell){0, 36}));

    bool all = true;
    for (int y = 0; y < TOWN_SIZE; y++)
        for (int x = 0; x < TOWN_SIZE; x++)
            all = all && town_check(&t, sizes, (Object){LAMP, x, y}, -1) == PLACE_OK;
    CHECK(all); /* every cell is editable */

    CHECK(town_check(&t, sizes, (Object){HOUSE, 34, 34}, -1) == PLACE_OK);
    CHECK(town_check(&t, sizes, (Object){HOUSE, 35, 34}, -1) == PLACE_OUTSIDE);
    CHECK(town_check(&t, sizes, (Object){HOUSE, 34, 35}, -1) == PLACE_OUTSIDE);
    CHECK(town_check(&t, sizes, (Object){SHOP, 34, 0}, -1) == PLACE_OUTSIDE);
    CHECK(town_check(&t, sizes, (Object){LAMP, -1, 3}, -1) == PLACE_OUTSIDE);
    CHECK(town_check(&t, sizes, (Object){LAMP, 2147483647, 3}, -1) == PLACE_OUTSIDE);

    CHECK(town_check(&t, sizes, (Object){UNUSED, 1, 1}, -1) == PLACE_INVALID);
    CHECK(town_check(&t, sizes, (Object){-1, 1, 1}, -1) == PLACE_INVALID);
    CHECK(town_check(&t, sizes, (Object){MAX_KINDS, 1, 1}, -1) == PLACE_INVALID);
    CHECK(town_check(&t, sizes, (Object){LAMP, 1, 1}, 0) == PLACE_INVALID); /* no object 0 */
    CHECK(town_check(&t, sizes, (Object){LAMP, 1, 1}, -2) == PLACE_INVALID);
    CHECK(!town_place(&t, sizes, (Object){HOUSE, 35, 35}, -1) && t.count == 0);
}

static void test_collisions(void)
{
    Town t = {0};
    CHECK(town_place(&t, sizes, (Object){HOUSE, 5, 5}, -1));
    CHECK(town_at(&t, sizes, (Cell){5, 5}) == 0 && town_at(&t, sizes, (Cell){6, 6}) == 0);
    CHECK(town_at(&t, sizes, (Cell){7, 5}) == -1 && town_at(&t, sizes, (Cell){4, 5}) == -1);
    CHECK(town_at(&t, sizes, (Cell){5, 7}) == -1 && town_at(&t, sizes, (Cell){-1, -1}) == -1);

    CHECK(town_check(&t, sizes, (Object){SHOP, 6, 6}, -1) == PLACE_OCCUPIED);
    CHECK(town_check(&t, sizes, (Object){SHOP, 3, 4}, -1) == PLACE_OCCUPIED);
    CHECK(town_check(&t, sizes, (Object){LAMP, 6, 5}, -1) == PLACE_OCCUPIED);
    CHECK(town_place(&t, sizes, (Object){SHOP, 7, 5}, -1)); /* touching edges is fine */
    CHECK(town_place(&t, sizes, (Object){SHOP, 2, 5}, -1));
    CHECK(town_at(&t, sizes, (Cell){9, 6}) == 1 && town_at(&t, sizes, (Cell){4, 6}) == 2);

    CHECK(town_path(&t, sizes, (Cell){20, 20}, true));
    CHECK(town_check(&t, sizes, (Object){LAMP, 20, 20}, -1) == PLACE_PATH);
    CHECK(town_check(&t, sizes, (Object){HOUSE, 19, 19}, -1) == PLACE_PATH);
    CHECK(town_check(&t, sizes, (Object){HOUSE, 21, 20}, -1) == PLACE_OK);

    Town full = {0};
    for (int i = 0; i < SANDBOX_LIMIT; i++)
        town_place(&full, sizes, (Object){LAMP, i % TOWN_SIZE, i / TOWN_SIZE}, -1);
    CHECK(full.count == 512 && SANDBOX_LIMIT == 512);
    CHECK(town_check(&full, sizes, (Object){LAMP, 0, 30}, -1) == PLACE_FULL);
    CHECK(!town_place(&full, sizes, (Object){LAMP, 0, 30}, -1) && full.count == SANDBOX_LIMIT);
    CHECK(town_check_extended(&full,sizes,(Object){LAMP,0,30},-1,sizes[LAMP],0) == PLACE_OK);
    CHECK(town_place(&full, sizes, (Object){LAMP, 0, 30}, 0)); /* moving still works */
}

static void test_move_and_remove(void)
{
    Town t = {0};
    town_place(&t, sizes, (Object){HOUSE, 5, 5}, -1);
    town_place(&t, sizes, (Object){SHOP, 10, 5}, -1);
    town_path(&t, sizes, (Cell){5, 10}, true);

    /* Overlapping its own old cells is allowed. */
    CHECK(town_place(&t, sizes, (Object){HOUSE, 6, 5}, 0));
    CHECK(t.objects[0].x == 6 && t.count == 2);
    CHECK(town_at(&t, sizes, (Cell){5, 5}) == -1 && town_at(&t, sizes, (Cell){7, 6}) == 0);

    Town before = t;
    CHECK(town_check(&t, sizes, (Object){HOUSE, 9, 5}, 0) == PLACE_OCCUPIED);
    CHECK(!town_place(&t, sizes, (Object){HOUSE, 9, 5}, 0) && town_equal(&t, &before));
    CHECK(!town_place(&t, sizes, (Object){HOUSE, 35, 0}, 0) && town_equal(&t, &before));
    CHECK(!town_place(&t, sizes, (Object){HOUSE, 4, 9}, 0) && town_equal(&t, &before));
    CHECK(!town_place(&t, sizes, (Object){UNUSED, 0, 0}, 0) && town_equal(&t, &before));
    CHECK(!town_place(&t, sizes, (Object){HOUSE, 0, 0}, 2) && town_equal(&t, &before));
    CHECK(town_at(&t, sizes, (Cell){6, 5}) == 0); /* object still at its old place */

    /* A replacement may change kind. */
    CHECK(town_place(&t, sizes, (Object){LAMP, 0, 0}, 0) && t.objects[0].kind == LAMP);

    town_place(&t, sizes, (Object){HOUSE, 20, 20}, -1);
    before = t;
    CHECK(!town_remove(&t, -1) && !town_remove(&t, 3) && town_equal(&t, &before));
    CHECK(town_remove(&t, 0));
    CHECK(t.count == 2 && t.objects[0].kind == SHOP && t.objects[1].kind == HOUSE);
    CHECK(town_at(&t, sizes, (Cell){0, 0}) == -1 && town_at(&t, sizes, (Cell){21, 21}) == 1);
    CHECK(town_remove(&t, 1) && town_remove(&t, 0) && t.count == 0);
    CHECK(!town_remove(&t, 0));
}

static void test_paths(void)
{
    Town t = {0};
    CHECK(town_path(&t, sizes, (Cell){3, 3}, true) && t.paths[3][3]);
    CHECK(!town_path(&t, sizes, (Cell){3, 3}, true)); /* no change */
    CHECK(town_path(&t, sizes, (Cell){3, 3}, false) && !t.paths[3][3]);
    CHECK(!town_path(&t, sizes, (Cell){3, 3}, false));
    CHECK(!town_path(&t, sizes, (Cell){-1, 0}, true) && !town_path(&t, sizes, (Cell){0, 36}, true));
    CHECK(town_path(&t, sizes, (Cell){0, 0}, true) && town_path(&t, sizes, (Cell){35, 35}, true));

    town_place(&t, sizes, (Object){HOUSE, 20, 20}, -1);
    CHECK(!town_path(&t, sizes, (Cell){21, 21}, true) && !t.paths[21][21]);
    CHECK(!town_path(&t, sizes, (Cell){21, 21}, false));

    Town p = {0};
    town_path(&p, sizes, (Cell){10, 10}, true);
    CHECK(town_path_mask(&p, (Cell){10, 10}) == 0);
    town_path(&p, sizes, (Cell){9, 10}, true);
    CHECK(town_path_mask(&p, (Cell){10, 10}) == 1);
    town_path(&p, sizes, (Cell){10, 11}, true);
    CHECK(town_path_mask(&p, (Cell){10, 10}) == 3);
    town_path(&p, sizes, (Cell){11, 10}, true);
    CHECK(town_path_mask(&p, (Cell){10, 10}) == 7);
    town_path(&p, sizes, (Cell){10, 9}, true);
    CHECK(town_path_mask(&p, (Cell){10, 10}) == 15);
    CHECK(town_path_mask(&p, (Cell){9, 10}) == 4);
    CHECK(town_path_mask(&p, (Cell){10, 11}) == 8);
    CHECK(town_path_mask(&p, (Cell){11, 10}) == 1);
    CHECK(town_path_mask(&p, (Cell){10, 9}) == 2);
    CHECK(town_path_mask(&p, (Cell){11, 11}) == 1 + 8); /* diagonals ignored */

    Town edge = {0};
    town_path(&edge, sizes, (Cell){1, 0}, true);
    town_path(&edge, sizes, (Cell){0, 1}, true);
    CHECK(town_path_mask(&edge, (Cell){0, 0}) == 2 + 4);
    CHECK(town_path_mask(&edge, (Cell){-1, 0}) == 0);
    CHECK(town_path_mask(&edge, (Cell){0, -1}) == 0);
}

static bool write_text(const char *head, const char *row0, const char *tail)
{
    FILE *f = fopen(SAVE_FILE, "wb");
    if (!f)
        return false;
    fputs(head, f);
    fputs(row0, f);
    for (int y = 1; y < TOWN_SIZE; y++)
        fputs(DOTS "\n", f);
    fputs(tail, f);
    return fclose(f) == 0;
}

static bool load_text(Town *t, const char *head, const char *row0, const char *tail)
{
    return write_text(head,row0,tail) && town_load(t, sizes, SAVE_FILE);
}

static void test_light_modes(void)
{
    Town t = {0}, loaded = {0};
    for (int i = 0; i < 3; i++)
        CHECK(town_place(&t, sizes, (Object){LAMP, i, 0}, -1));
    t.light_mode[1] = 4;
    t.light_mode[2] = 10;
    CHECK(town_place(&t, sizes, (Object){LAMP, 8, 8}, 1));
    CHECK(town_remove(&t, 0));
    CHECK(t.objects[0].x == 8 && t.light_mode[0] == 4);
    CHECK(t.objects[1].x == 2 && t.light_mode[1] == 10);
    CHECK(town_place(&t, sizes, (Object){LAMP, 0, 0}, -1) && t.light_mode[2] == 0);

    CHECK(town_save(&t, SAVE_FILE));
    t.light_mode[2] = 11;
    CHECK(!town_save(&t, SAVE_FILE));
    t.light_mode[2] = 0;
    CHECK(town_load(&loaded, sizes, SAVE_FILE) && town_equal(&loaded, &t));

    t.light_mode[0] = t.light_mode[1] = 0;
    CHECK(town_save(&t, SAVE_FILE));
    FILE *f = fopen(SAVE_FILE, "rb");
    char header[32];
    CHECK(f && fgets(header, sizeof header, f) && strcmp(header, "BBTOWN 1\n") == 0);
    if (f)
        fclose(f);
    CHECK(town_load(&loaded, sizes, SAVE_FILE) && town_equal(&loaded, &t));
    remove(SAVE_FILE);
}

static void test_facing(void)
{
    Town t = {0}, loaded = {0};
    CHECK(town_place(&t, sizes, (Object){HOUSE, 0, 0}, -1));
    CHECK(town_place_facing(&t, sizes, (Object){SHOP, 34, 33}, -1, true));
    CHECK(town_remove(&t, 0) && t.flipped[0] && !t.flipped[1]);
    CHECK(town_check(&t, sizes, t.objects[0], 0) == PLACE_OK);
    CHECK(!town_place_facing(&t, sizes, t.objects[0], 0, false) && t.flipped[0]);
    CHECK(town_place(&t, sizes, (Object){SHOP, 10, 10}, 0) && t.flipped[0]);
    CHECK(town_at(&t, sizes, (Cell){11, 12}) == 0);
    CHECK(!town_path(&t, sizes, (Cell){11, 12}, true));
    CHECK(town_check(&t, sizes, (Object){LAMP, 11, 12}, -1) == PLACE_OCCUPIED);
    CHECK(town_path(&t, sizes, (Cell){12, 10}, true));
    CHECK(town_check_facing(&t, sizes, t.objects[0], 0, false) == PLACE_PATH);
    CHECK(town_check_facing(&t, sizes, t.objects[0], 0, 2) == PLACE_PATH);
    CHECK(town_place(&t, sizes, (Object){LAMP, 12, 11}, -1));
    t.light_mode[1] = 4;
    CHECK(town_save(&t, SAVE_FILE));
    CHECK(town_load(&loaded, sizes, SAVE_FILE) && town_equal(&loaded, &t));

    CHECK(town_check_facing(&t, sizes, t.objects[0], 0, -1) == PLACE_INVALID);
    CHECK(!town_place_facing(&t, sizes, t.objects[0], 0, 4) && t.flipped[0] == 1);
    CHECK(town_place_facing(&t, sizes, t.objects[0], 0, 3));
    CHECK(town_place_facing(&t, sizes, (Object){SHOP, 33, 34}, -1, 2));
    CHECK(town_place_facing(&t, sizes, (Object){HOUSE, 0, 0}, -1, 1));
    CHECK(town_save(&t, SAVE_FILE));
    CHECK(town_load(&loaded, sizes, SAVE_FILE) && town_equal(&loaded, &t));
    CHECK(town_check(&loaded, sizes, loaded.objects[2], 2) == PLACE_OK);
    CHECK(town_place(&loaded, sizes, (Object){SHOP, 34, 20}, 0) && loaded.flipped[0] == 3);
    CHECK(town_remove(&loaded, 0) && loaded.flipped[1] == 2);
    CHECK(town_place(&loaded, sizes, (Object){SHOP, 20, 20}, 1) && loaded.flipped[1] == 2);
    CHECK(town_at(&loaded, sizes, (Cell){22, 21}) == 1);

    Town decor = {0};
    CHECK(town_place_facing(&decor, footprints, (Object){SIGN,2,2}, -1, true));
    CHECK(town_place_facing(&decor, footprints, (Object){HAMMOCK,3,2}, -1, true));
    CHECK(town_at(&decor, footprints, (Cell){4,2}) == 1);
    CHECK(town_place_facing(&decor, footprints, (Object){GAS_LAMP,5,2}, -1, true));
    decor.light_mode[2] = 8;
    CHECK(town_save(&decor, SAVE_FILE));
    CHECK(town_load(&loaded, footprints, SAVE_FILE) && town_equal(&loaded, &decor));
    decor.flipped[2] = 2;
    CHECK(!town_save(&decor, SAVE_FILE));
    decor.flipped[2] = 1;
    decor.objects[0].kind = GARDEN;
    CHECK(!town_save(&decor, SAVE_FILE));
    // A review build must not give an unassigned Sandbox number a new meaning.
    decor.objects[0].kind = SIGN;
    CHECK(town_load(&loaded, footprints, SAVE_FILE) && town_equal(&loaded, &decor));
    const int reviews[] = {ELF_APARTMENTS, TOY_FACTORY, MILK_COOKIE_CAFE, TOY_FACTORY_DOCK, NORTH_POLE, POINSETTIA};
    for (size_t i = 0; i < sizeof reviews/sizeof *reviews; ++i) {
        Town stage = {0};
        CHECK(town_place(&stage, footprints, (Object){reviews[i],2,2}, -1));
        CHECK(town_save(&decor, SAVE_FILE));
        for (int face = 0; face < 4; ++face) {
            stage.flipped[0] = face;
            CHECK(!town_save(&stage, SAVE_FILE));
        }
        CHECK(town_load(&loaded, footprints, SAVE_FILE) && town_equal(&loaded, &decor));
        for (int face = 0; face < 4; ++face) {
            char head[80];
            snprintf(head, sizeof head, "BBTOWN %d\nobjects 1\n%d 2 2 0 %d\n",
                     face < 2 ? 3 : 4, reviews[i], face);
            CHECK(write_text(head, DOTS "\n", "end\n"));
            CHECK(!town_load(&loaded, footprints, SAVE_FILE) && town_equal(&loaded, &decor));
        }
    }
    remove(SAVE_FILE);
}

static void test_save_load(void)
{
    Town t = {0};
    town_place(&t, sizes, (Object){HOUSE, 0, 0}, -1);
    town_place(&t, sizes, (Object){SHOP, 33, 34}, -1);
    // The test lamp's numeric ID is a 2x2 home in a real Sandbox save.
    town_place(&t, sizes, (Object){LAMP, 12, 6}, -1);
    for (int x = 2; x < 30; x++)
        town_path(&t, sizes, (Cell){x, 8}, true);
    town_path(&t, sizes, (Cell){35, 0}, true);

    CHECK(town_save(&t, SAVE_FILE));
    CHECK(!file_exists(SAVE_FILE ".tmp"));

    Town loaded = {0};
    CHECK(town_load(&loaded, footprints, SAVE_FILE) && town_equal(&loaded, &t));
    loaded = (Town){0};
    town_place(&loaded, sizes, (Object){LAMP, 30, 30}, -1);
    CHECK(town_load(&loaded, sizes, SAVE_FILE));
    CHECK(town_equal(&loaded, &t));

    Town empty = {0}, empty_loaded = t;
    CHECK(town_save(&empty, SAVE_FILE) && town_load(&empty_loaded, sizes, SAVE_FILE));
    CHECK(town_equal(&empty_loaded, &empty)); /* overwriting an existing save */

    CHECK(!town_save(&t, "core_test_missing_dir/town.sav"));
    CHECK(!town_load(&loaded, sizes, "core_test_missing.sav") && town_equal(&loaded, &t));

    /* Truncated copy of a valid save. */
    CHECK(town_save(&t, SAVE_FILE));
    char buf[8192];
    FILE *f = fopen(SAVE_FILE, "rb");
    size_t len = f ? fread(buf, 1, sizeof buf, f) : 0;
    if (f)
        fclose(f);
    CHECK(len > 100);
    f = fopen(SAVE_FILE, "wb");
    if (f) {
        fwrite(buf, 1, len / 2, f);
        fclose(f);
    }
    CHECK(!town_load(&loaded, sizes, SAVE_FILE) && town_equal(&loaded, &t));
    f = fopen(SAVE_FILE, "wb");
    if (f)
        fclose(f);
    CHECK(!town_load(&loaded, sizes, SAVE_FILE) && town_equal(&loaded, &t));

    /* Baseline for the hand-written variants below. */
    Town base = {0};
    CHECK(load_text(&base, "BBTOWN 1\nobjects 1\n0 5 5\n", DOTS "\n", "end\n"));
    CHECK(base.count == 1 && base.objects[0].x == 5);
    CHECK(load_text(&base, "BBTOWN 1\r\nobjects 0\r\n", "#" DOTS35 "\r\n", "end\r\n"));
    CHECK(base.count == 0 && base.paths[0][0]);
    CHECK(base.count == 0);
    CHECK(load_text(&base, "BBTOWN 2\nobjects 1\n0 5 5 10\n", DOTS "\n", "end\n"));
    CHECK(base.count == 1 && base.light_mode[0] == 10);
    CHECK(load_text(&base, "BBTOWN 3\nobjects 1\n1 34 33 0 1\n", DOTS "\n", "end\n"));
    CHECK(base.flipped[0] == 1);
    CHECK(load_text(&base, "BBTOWN 4\nobjects 1\n1 33 34 0 2\n", DOTS "\n", "end\n"));
    CHECK(base.flipped[0] == 2);

    static const struct { const char *head, *row0, *tail; } bad[] = {
        {"XXTOWN 1\nobjects 0\n", DOTS "\n", "end\n"},           /* magic */
        {"BBTOWN 5\nobjects 0\n", DOTS "\n", "end\n"},           /* version */
        {"BBTOWN 4\nobjects 1\n1 5 5 0 1\n", DOTS "\n", "end\n"}, /* no rear view */
        {"BBTOWN 4\nobjects 1\n1 5 5 0 4\n", DOTS "\n", "end\n"},
        {"BBTOWN 4\nobjects 1\n1 5 5 0 -1\n", DOTS "\n", "end\n"},
        {"BBTOWN 4\nobjects 1\n1 5 5 0 3 0\n", DOTS "\n", "end\n"},
        {"BBTOWN 4\nobjects 2\n1 5 5 0 2\n2 7 5 0 0\n", DOTS "\n", "end\n"},
        {"BBTOWN 3\nobjects 1\n1 5 5 0\n", DOTS "\n", "end\n"},
        {"BBTOWN 3\nobjects 1\n1 5 5 0 -1\n", DOTS "\n", "end\n"},
        {"BBTOWN 3\nobjects 1\n1 5 5 0 2\n", DOTS "\n", "end\n"},
        {"BBTOWN 3\nobjects 2\n1 5 5 0 1\n2 5 7 0 0\n", DOTS "\n", "end\n"},
        {"BBTOWN 2\nobjects 1\n2 5 5\n", DOTS "\n", "end\n"},    /* missing mode */
        {"BBTOWN 2\nobjects 1\n2 5 5 -1\n", DOTS "\n", "end\n"},
        {"BBTOWN 2\nobjects 1\n2 5 5 11\n", DOTS "\n", "end\n"},
        {"BBTOWN 2\nobjects 1\n2 5 5 256\n", DOTS "\n", "end\n"},
        {"BBTOWN 2\nobjects 1\n2 5 5 1 0\n", DOTS "\n", "end\n"},
        {"BBTOWN 1\nobjects 513\n", DOTS "\n", "end\n"},         /* count */
        {"BBTOWN 1\nobjects -1\n", DOTS "\n", "end\n"},
        {"BBTOWN 1\nobjects 2\n0 5 5\n", DOTS "\n", "end\n"},    /* missing record */
        {"BBTOWN 1\nobjects 1\n3 5 5\n", DOTS "\n", "end\n"},    /* invalid kind */
        {"BBTOWN 1\nobjects 1\n0 35 5\n", DOTS "\n", "end\n"},   /* outside */
        {"BBTOWN 1\nobjects 2\n0 5 5\n1 6 6\n", DOTS "\n", "end\n"}, /* overlap */
        {"BBTOWN 1\nobjects 1\n0 0 0\n", "#" DOTS35 "\n", "end\n"}, /* path under building */
        {"BBTOWN 1\nobjects 1\n0 5 5 7\n", DOTS "\n", "end\n"},  /* extra field */
        {"BBTOWN 1\nobjects 1\n0+5+5\n", DOTS "\n", "end\n"},   /* missing separators */
        {"BBTOWN 1\nobjects 1\n0 99999999999999999999 5\n", DOTS "\n", "end\n"},
        {"BBTOWN 1\nobjects 0\n", "." DOTS "\n", "end\n"},       /* long row */
        {"BBTOWN 1\nobjects 0\n", DOTS35 "\n", "end\n"},         /* short row */
        {"BBTOWN 1\nobjects 0\n", "x" DOTS35 "\n", "end\n"},     /* bad tile */
        {"BBTOWN 1\nobjects 0\n", DOTS "\n", ""},                /* missing end */
        {"BBTOWN 1\nobjects 0\n", DOTS "\n", "end"},             /* unterminated */
        {"BBTOWN 1\nobjects 0\n", DOTS "\n", "end\nextra\n"},    /* trailing data */
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        bool ok = load_text(&loaded, bad[i].head, bad[i].row0, bad[i].tail);
        if (ok)
            fprintf(stderr, "  corrupt case %zu was accepted\n", i);
        CHECK(!ok && town_equal(&loaded, &t));
    }

    remove(SAVE_FILE);
    remove(SAVE_FILE ".tmp");
}

int main(void)
{
    test_clock();
    test_bounds();
    test_collisions();
    test_move_and_remove();
    test_paths();
    test_light_modes();
    test_facing();
    test_save_load();
    printf("core_test: %d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
