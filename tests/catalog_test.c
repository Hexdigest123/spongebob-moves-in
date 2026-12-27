/* Headless integration check for the HEX-60 starter town package: catalog entries,
 * footprints, asset paths and the starter layout. C11, no raylib. Run from the
 * repository root so asset paths resolve. Uses its own CHECK so it runs with NDEBUG. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "core/prizes.h"

static int checks, failures;

#define CHECK(cond, ...)                                                            \
    do {                                                                            \
        checks++;                                                                   \
        if (!(cond)) {                                                              \
            failures++;                                                             \
            fprintf(stderr, "%s:%d: CHECK failed: %s: ", __FILE__, __LINE__, #cond); \
            fprintf(stderr, __VA_ARGS__);                                           \
            fputc('\n', stderr);                                                    \
        }                                                                           \
    } while (0)

#define ASSET_ROOT "assets/moves-in/"

static const char *kind_name(int k)
{
    return k >= 0 && k < KIND_COUNT && catalog[k].name ? catalog[k].name : "?";
}

static const char *place_name(PlaceResult r)
{
    static const char *const names[] = {"OK", "OUTSIDE", "OCCUPIED", "PATH", "FULL", "INVALID"};
    return (unsigned)r < sizeof names / sizeof names[0] ? names[r] : "UNKNOWN";
}

static void check_catalog(void)
{
    CHECK(KIND_COUNT <= MAX_KINDS, "KIND_COUNT=%d MAX_KINDS=%d", KIND_COUNT, MAX_KINDS);
    CHECK((int)BUILDABLE_COUNT <= (int)KIND_COUNT, "BUILDABLE_COUNT=%d KIND_COUNT=%d",
          (int)BUILDABLE_COUNT, (int)KIND_COUNT);
    CHECK(SUNSET_LIGHT == 74 && WISHING_WELL == 75 && JUKEBOX == 87, "layout IDs changed");
    bool listed[KIND_COUNT] = {false};
    for (int i = 0; i < TAB_COUNT; i++) {
        CHECK(tab_names[i] && tab_names[i][0], "tab %d has no name", i);
        for (int j = 0; j < TAB_SIZE; j++) {
            int kind = catalog_item(i,j);
            if (kind == -1) continue;
            CHECK(kind >= 0 && kind < KIND_COUNT && !listed[kind], "invalid or repeated kind %d", kind);
            if (kind >= 0 && kind < KIND_COUNT) listed[kind] = true;
        }
    }
    int sheets = 0;
    for (int i = 0; i < season_count; i++) {
        const SeasonPage page = season_pages[i];
        CHECK(page.name && page.name[0] && page.count > 0, "season %d is empty", i);
        CHECK(season_first(i) == sheets && season_sheets(i) == (page.count+7)/8, "sheets of season %d", i);
        sheets += season_sheets(i);
        for (int j = 0; j < page.count; j++) {
            int kind = page.kinds[j];
            CHECK(kind >= 0 && kind < KIND_COUNT && !listed[kind], "invalid or repeated kind %d", kind);
            if (kind >= 0 && kind < KIND_COUNT) listed[kind] = true;
        }
    }
    CHECK(season_first(season_count) == sheets, "sheets of all seasons");
    for (int k = WINTER_PLANT_2; k <= BOTTLE_SHOOTER; k++)
        CHECK(listed[k] == (k != BOTTLE_SHOOTER), "winter page and kind %d", k);
    CHECK(!catalog_placeable(-1) && !catalog_placeable(KIND_COUNT), "invalid kind is placeable");
    CHECK(!catalog_flippable(-1) && !catalog_flippable(KIND_COUNT), "invalid kind can flip");
    for (int lot = 0; lot < LOT_COUNT; ++lot)
        CHECK(catalog_flippable(lot_kinds[lot]), "Story lot %d cannot flip", lot);
    for (int light = 0; light < LIGHT_COUNT; ++light)
        CHECK(catalog_flippable(light_kinds[light]), "light %d cannot flip", light);

    for (int k = 0; k < KIND_COUNT; k++) {
        // The last Homes card cycles its architectural styles as houses are placed.
        bool selectable = listed[k] || (civilian_house_kind(k) && listed[CIVILIAN_HOME]);
        CHECK(selectable == catalog_placeable(k), "catalog and placement disagree for %d", k);
        if (listed[k]) CHECK(catalog_flippable(k) == (k != GARDEN), "Sandbox facing for %d", k);
        if ((k >= KELP && k <= SPROUT) || (k >= BLUE_WEED && k <= DRIFTWOOD))
            CHECK(!catalog_flippable(k), "scenery %d can flip", k);
        if (k >= WISHING_WELL && k <= JUKEBOX)
            CHECK(listed[k], "missing decor kind %d", k);
        const Definition *d = &catalog[k];
        const Footprint f = footprints[k];
        CHECK(d->name && d->name[0], "kind %d has no name", k);
        for (int j = 0; j < k; j++)
            CHECK(!d->name || !catalog[j].name || strcmp(d->name, catalog[j].name) != 0,
                  "kinds %d and %d share name '%s'", j, k, d->name);
        CHECK(f.w >= 1 && f.h >= 1 && f.w <= TOWN_SIZE && f.h <= TOWN_SIZE,
              "kind %d (%s) footprint %dx%d", k, kind_name(k), f.w, f.h);
        CHECK(isfinite(d->width) && d->width > 0.0f && d->width <= 1280.0f,
              "kind %d (%s) width %g", k, kind_name(k), (double)d->width);
        CHECK(isfinite(d->anchor) && d->anchor > 0.0f && d->anchor <= 3.0f,
              "kind %d (%s) anchor %g", k, kind_name(k), (double)d->anchor);
        CHECK(isfinite(d->shadow) && d->shadow >= 0.0f && d->shadow < 1.0f,
              "kind %d (%s) shadow %g", k, kind_name(k), (double)d->shadow);
        CHECK(isfinite(d->foot) && fabsf(d->foot) < .5f, "kind %d (%s) foot %g", k, kind_name(k), (double)d->foot);
        CHECK(fabsf(foot_across(k,0)+foot_across(k,1)-1) < 1e-6f, "kind %d (%s) turns on its foot", k, kind_name(k));

        const char *p = d->path;
        CHECK(p && p[0], "kind %d (%s) has no asset path", k, kind_name(k));
        if (!p || !p[0])
            continue;
        CHECK(p[0] != '/' && !strstr(p, ".."), "kind %d (%s) path escapes asset root: %s",
              k, kind_name(k), p);
        char full[512];
        snprintf(full, sizeof full, "%s%s", strncmp(p, "desktop/", 8) ? ASSET_ROOT : "assets/", p);
        FILE *fp = fopen(full, "rb");
        CHECK(fp != NULL, "kind %d (%s) asset missing: %s (run from repo root)",
              k, kind_name(k), full);
        if (fp)
            fclose(fp);
    }
    for (int k = KIND_COUNT; k < MAX_KINDS; k++)
        CHECK(footprints[k].w <= 0 || footprints[k].h <= 0,
              "unused kind %d has footprint %dx%d", k, footprints[k].w, footprints[k].h);
}

// The Story goes by the kind to tell what it sells, so a prize can't be any of that.
static void check_prizes(void)
{
    for (int k = 0; k < MAX_KINDS; k++) {
        if (!prize_kinds[k]) continue;
        CHECK(prize_kind(k) && k < KIND_COUNT, "prize %d isn't in the catalog", k);
        bool sold = k == KRUSTY_KRAB || k == CONE_HOME || k == SEED_SHOP || k == GARDEN || k == FLOWER_POT ||
                    k == FESTIVAL_PENNANTS || light_type(k) >= 0 || orchard_kind(k) || civilian_house_kind(k);
        for (int lot = 0; lot < LOT_COUNT; ++lot) sold |= lot_kinds[lot] == k;
        CHECK(!sold, "the Story already has prize %d (%s)", k, kind_name(k));
    }
}

// Height and width of 20401 through 20409 in the supplied Decorations.csv, then of the
// shop 20400 in Shops.csv and the torch 20410.
static void check_games(void)
{
    static const struct { const char *name; int height, width; } supplied[] = {
        {"Climbing Wall",40,40}, {"Karate Dojo",60,60}, {"Coliseum",140,100}, {"Tetherball",60,60},
        {"Volleyball Court",80,100}, {"Spin Class",60,80}, {"Half-Pipe",60,40}, {"Dance Studio",60,60},
        {"Swimming Pool",60,80}, {"Full of Health",60,60}, {"Gilded Torch",20,20}
    };
    const int count = GILDED_TORCH-CLIMBING_WALL+1;
    CHECK(count == (int)(sizeof supplied/sizeof *supplied), "%d kinds of the Games", count);
    for (int i = 0; i < count; i++) {
        const int k = CLIMBING_WALL+i;
        CHECK(sports_kind(k) && catalog_placeable(k) && catalog_flippable(k) && !catalog_rotatable(k),
              "%s can't be placed and flipped", kind_name(k));
        CHECK(!strcmp(kind_name(k), supplied[i].name), "%s instead of %s", kind_name(k), supplied[i].name);
        CHECK(footprints[k].w*20 == supplied[i].width && footprints[k].h*20 == supplied[i].height,
              "%s stands on %dx%d", kind_name(k), footprints[k].w, footprints[k].h);
    }
    CHECK(!sports_kind(CLIMBING_WALL-1) && !sports_kind(GILDED_TORCH+1), "other kinds belong to the Games");
}

static void check_starter(void)
{
    static Town t, again;
    memset(&t, 0, sizeof t);
    memset(&again, 0, sizeof again);
    starter_town(&t);
    starter_town(&again);

    CHECK(t.count > 0 && t.count <= MAX_OBJECTS, "starter count %d", t.count);
    if (t.count <= 0 || t.count > MAX_OBJECTS)
        return;
    CHECK(t.count == again.count
              && memcmp(t.objects, again.objects, (size_t)t.count * sizeof t.objects[0]) == 0
              && memcmp(t.paths, again.paths, sizeof t.paths) == 0,
          "starter_town is not deterministic");

    int buildables = 0;
    for (int i = 0; i < t.count; i++) {
        Object o = t.objects[i];
        CHECK(o.kind >= 0 && o.kind < KIND_COUNT, "object %d has kind %d", i, o.kind);
        if (catalog_placeable(o.kind))
            buildables++;
        PlaceResult r = town_check(&t, footprints, o, i);
        CHECK(r == PLACE_OK, "object %d (%s) at %d,%d: %s", i, kind_name(o.kind), o.x, o.y,
              place_name(r));
    }
    CHECK(buildables > 0, "starter town has no buildables (%d objects)", t.count);

    int path_cells = 0;
    for (int y = 0; y < TOWN_SIZE; y++)
        for (int x = 0; x < TOWN_SIZE; x++)
            if (t.paths[y][x]) {
                path_cells++;
                int at = town_at(&t, footprints, (Cell){x, y});
                CHECK(at < 0, "path %d,%d under object %d (%s)", x, y, at,
                      at >= 0 ? kind_name(t.objects[at].kind) : "");
            }

    for (int k = 0; k < KIND_COUNT; k++) {
        if (!catalog_placeable(k)) continue;
        bool room = false;
        for (int y = 0; y < TOWN_SIZE && !room; y++)
            for (int x = 0; x < TOWN_SIZE && !room; x++)
                room = town_check(&t, footprints, (Object){k, x, y}, -1) == PLACE_OK;
        CHECK(room, "no room for one %s (%dx%d)", kind_name(k), footprints[k].w,
              footprints[k].h);
    }
    printf("starter: %d objects (%d buildable), %d path cells\n", t.count, buildables,
           path_cells);
}

int main(void)
{
    check_catalog();
    check_prizes();
    check_games();
    check_starter();
    printf("catalog_test: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
