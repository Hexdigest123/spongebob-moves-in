#include "core/day.h"
#include "core/daily.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/quests.h"
#include "core/selling.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PATH_NAME "day_save_test.v1"
#define OTHER_PATH "day_save_test.other"
// Job fields retain their original durations on disk.
enum { HOUR_TICKS = 3600 * SIM_HZ };
enum { SQUID_FOOD = 757, GROWTH_OFFSET = 985, BBD5_SIZE = 993, BBD5_JOBS = 24,
       NET_OFFSET = 989, SEED_OFFSET = 997, FIRST_TRIP = 1001, SECOND_TRIP = 1017,
       TOAST_STOCK = 1033, HOME_JOB = 1045, TOAST_FLAG = 1053, BBD6_SIZE = 1061,
       FIELDS_ORIGIN = 1057, SANDY_FOOD = 1137, APPLE_STOCK = 1197, FRUIT_JOB = 1213,
       DESTINATIONS = 1245, FISHING_DONE = 1253, COUNT_JOB = 1257, DANCE_JOB = 1269,
       QUEST_BITS = 1281, LIGHTS = 1285, BBD7_SIZE = 1673,
       DECOR_ORIGIN = 1669, JUKEBOX_ORIGIN = 1765, MOMENTS_OFFSET = 1773, BBD8_SIZE = 1781,
       OPENING_FLIPS = 1777, LOT_FLIPS = 1781, BBD9_SIZE = 1789,
       ROADS_OFFSET = 1785, BBDA_SIZE = 1951, DAVE_JOB = 1947, PATRICK_JOB = 1959,
       JUDY_JOB = 1995, BBDB_SIZE = 2023,
       COOLDOWN_OFFSET = 2019, BBDD_SIZE = 2083, LAGOON_ORIGIN = 2079,
       EXTRA_HOME = 2087, MEADOW_SITES = 2127, LAGOON_SITES = 2767,
       SITE_BYTES = 20, BBDE_SIZE = 3411,
       EXTRA_QUEST_BITS = 3407, FIRST_LESSON = 3411, SECOND_LESSON = 3415,
       CROUTON_COUNT = 3419, SALAD_COUNT = 3423, CROUTON_STOCK = 3427,
       SALAD_STOCK = 3431, BBDF_SIZE = 3439, KRABS_FOOD = 132, OVEN_JOB = 84,
       CINEMA_ORIGIN = 3435, CHUM_ORIGIN = 3443, PLANKTON_FOOD = 3451,
       MOVIE_FLAG = 3463, MOVIE_DONE = 3467, MOVIE_COOLDOWN = 3471, BBDG_SIZE = 3479,
       KAREN_LINE = 3475, BBDH_SIZE = 3483, DRUM_JOB = 3479, BBDI_SIZE = 3499,
       WISH_AGES = 3495, CONSTRUCTION = 3531, UPGRADES = 3659, BUILDER = 3683,
       BBDJ_SIZE = 3691, BOOSTS = 3687, BBDK_SIZE = 3715,
       LARRY_MET = 3711, LARRY_REWARD = 3715, LARRY_RENT = 3719,
       GYM_ORIGIN = 3723, GYM_FLIP = 3731, GYM_BUILD = 3735,
       LARRY_FOOD = 3739, LARRY_AGE = 3751, LARRY_VISIT = 3755, LARRY_JOB = 3759,
       BEACH_JOB = 3775, BEACH_DONE = 3787, BEACH_COOLDOWN = 3795, BBDL_SIZE = 3807,
       SCHOOL_ORIGIN = 3803, PUFF_ORIGIN = 3819, MUSEUM_ORIGIN = 3835,
       PUFF_RENT = 3851, PUFF_FOOD = 3855, PUFF_AGE = 3867, PUFF_VISIT = 3871,
       PUFF_JOB = 3875, PUFF_REWARD = 3891, CLASS_JOB = 3895, CLASS_DONE = 3911,
       CLASS_COOLDOWN = 3923, BBDM_SIZE = 3939,
       MILL_ORIGIN = 3935, MILL_FLIP = 3943, MILL_BUILD = 3947, CHUM_STOCK = 3951,
       MILL_JOBS = 3963, CHUM_TIERS = 3995, CHUM_BOOSTS = 4003, LAB_JOB = 4011,
       LAB_DONE = 4015, LAB_COOLDOWN = 4019, ROBOT_PARTS = 4023,
       CHUM_MADE = 4027, CHUM_SERVED = 4031, BBDN_SIZE = 4039,
       LIGHT_FLIPS = 4035, BBDO_SIZE = 4043,
       MEADOW_FLIPS = 4039, LAGOON_FLIPS = 4043, BBDP_SIZE = 4051,
       OPENING_BACKS = 4047, LOT_BACKS = 4051, MEADOW_BACKS = 4059, LAGOON_BACKS = 4063,
       BBDQ_SIZE = 4071, WORKSHOP_RENT = 4067, WORKSHOP_ORIGIN = 4071,
       WORKSHOP_FLIP = 4079, WORKSHOP_BUILD = 4083,
       RED_FOOD = 4087, GREEN_FOOD = 4123, BLUE_FOOD = 4159, BOT_WELCOME = 4195, BBDR_SIZE = 4203,
       MARKET_ROUND = 4199, MARKET_ELAPSED = 4203, MARKET_SOLD = 4207,
       BONUS_JOBS = 4219, BBDS_SIZE = 4263,
       LEMON_STOCK = 4259, TREES = 4283, TREE_BYTES = 20, TREE_SEED = 4763,
       SAVED_AT = 4767, SAVED_FAST = 4775, BBDT_SIZE = 4783,
       POLICE_ORIGIN = 4779, POLICE_FLIP = 4787, POLICE_BUILD = 4791,
       TALL_RENT = 4795, TALL_FOOD = 4799, TALL_JOB = 4819,
       SHORT_RENT = 4835, SHORT_FOOD = 4839, SHORT_JOB = 4859,
       POLICE_WELCOME = 4875, POLICE_REWARD = 4879, BBDU_SIZE = 4887,
       SHAKE_ORIGIN = 4883, SHAKE_FLIP = 4891, SHAKE_BUILD = 4895,
       KELP_STOCK = 4899, SHAKE_STOCK = 4903, SHAKE_JOBS = 4907,
       SHAKE_TIER = 4923, SHAKE_BOOST = 4927, KELP_HARVESTS = 4931,
       SHAKES_MADE = 4935, SHAKES_SERVED = 4939, KELP_FURRY = 4943,
       KELP_RECOVERED = 4947, KELP_REWARD = 4951, WINDOWS = 4955,
       FUR_TIMERS = 5019, BBDV_SIZE = 5087,
       TICKI_ORIGIN = 5083, TICKI_FLIP = 5091, TRIP_PHASE = 5095, TRIP_TICKS = 5099,
       TRIP_COOLDOWN = 5103, TRIP_MET = 5107, TRIP_DONE = 5111, TICKI_SITES = 5115,
       TICKI_FLIPS = 5755, TICKI_BACKS = 5759, BBDW_SIZE = 5767,
       WALK_KIND = 5763, WALK_TICKS = 5767, GARY_DONE = 5771, JELLY_DONE = 5775,
       GARY_COOLDOWN = 5779, JELLY_COOLDOWN = 5783, BBDX_SIZE = 5791,
       TRIP_VISITOR = 5787, BBDY_SIZE = 5795,
       LAGOON_PHASE = 5791, LAGOON_TIMER = 5795, LAGOON_VISITOR = 5799, LAGOON_DEPARTURE = 5803, BBDZ_SIZE = 5811,
       FIRST_TARGET = 5807, SECOND_TARGET = 5811, FIRST_FINISH = 5815, SECOND_FINISH = 5819,
       BBE0_SIZE = 5827, DAILY_DATE = 5823, DAILY_STEP = 5827, DAILY_LEVEL = 5831,
       BBE1_SIZE = 5839, OUTING_KIND = 5835, OUTING_INSIDE = 5839, OUTING_TICKS = 5843,
       MOVIE_NIGHT_DONE = 5847, MOVIE_NIGHT_COOLDOWN = 5855, BBE2_SIZE = 5867,
       FIND_SEED = 5863, WOOD_STOCK = 5867, CHEST_TIMER = 5871, CHEST_TILE = 5875,
       CHEST_JELLY = 5879, CHEST_XP = 5883, WOOD_TIMER = 5887, WOOD_TILE = 5891,
       WOOD_AMOUNT = 5895, BBE3_SIZE = 5907, SECOND_REQUEST = 6047,
       KING_JOINED = 6395, KING_RENT = 6399, KING_FOOD = 6403, KING_AGE = 6415,
       KING_VISIT = 6419, KING_JOB = 6423, JUDY_TOUR = 6439, BBE8_SIZE = 6455,
       STAMPS = 6451, BBE9_SIZE = 6459,
       ANCHOR_ORIGIN = 6455, ANCHOR_FLIP = 6463, ANCHOR_BUILD = 6467,
       PEARL_RENT = 6471, PEARL_FOOD = 6475, PEARL_AGE = 6487, PEARL_VISIT = 6491,
       PEARL_JOB = 6495, PEARL_LINE = 6511, BBEA_SIZE = 6519,
       GENE_JOINED = 6515, GENE_RENT = 6519, GENE_FOOD = 6523, GENE_AGE = 6535,
       GENE_VISIT = 6539, GENE_JOB = 6543, BBEC_SIZE = 6563,
       JAIL_ORIGIN = 6559, JAIL_FLIP = 6567, JAIL_BUILD = 6571, MAN_RAY_RENT = 6575,
       MAN_RAY_FOOD = 6579, MAN_RAY_AGE = 6591, MAN_RAY_VISIT = 6595,
       MAN_RAY_JOB = 6599, BBED_SIZE = 6619 };
#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void cleanup(void)
{
    remove(PATH_NAME);
    remove(PATH_NAME ".tmp");
    remove(OTHER_PATH);
    remove(OTHER_PATH ".tmp");
}

static void check_same(const FirstDay *a, const FirstDay *b)
{
    CHECK(strcmp(a->name, b->name) == 0);
    CHECK(a->daily.date == b->daily.date && a->daily.step == b->daily.step);
    CHECK(a->daily.level == b->daily.level);
    CHECK(!memcmp(&a->outing, &b->outing, sizeof a->outing));
    CHECK(!memcmp(&a->finds, &b->finds, sizeof a->finds));
    CHECK(!memcmp(&a->request, &b->request, sizeof a->request));
    CHECK(a->neptune_joined == b->neptune_joined && a->neptune_rent == b->neptune_rent);
    CHECK(a->pearl_rent == b->pearl_rent && a->pearl_line == b->pearl_line);
    CHECK(a->gene_joined == b->gene_joined && a->gene_rent == b->gene_rent);
    CHECK(a->man_ray_rent == b->man_ray_rent);
    CHECK(a->stamps == b->stamps);
    CHECK(a->museum_visit == b->museum_visit && a->museum_done == b->museum_done &&
          a->museum_cooldown == b->museum_cooldown);
    CHECK(a->sectors == b->sectors && a->outer_parcels == b->outer_parcels);
    CHECK(a->growth_orders == b->growth_orders);
    CHECK(a->jelly_toast_made == b->jelly_toast_made);
    CHECK(a->fishing_seed == b->fishing_seed);
    CHECK(a->fishing_done == b->fishing_done && a->quests == b->quests);
    CHECK(a->extra_quests == b->extra_quests);
    CHECK(!memcmp(a->learned, b->learned, sizeof a->learned));
    CHECK(a->croutons_made == b->croutons_made && a->salads_made == b->salads_made);
    CHECK(a->moments == b->moments);
    CHECK(a->movie == b->movie && a->movie_done == b->movie_done);
    CHECK(a->movie_cooldown == b->movie_cooldown);
    CHECK(a->stash == b->stash && a->stash_done == b->stash_done && a->stash_cooldown == b->stash_cooldown);
    CHECK(a->karen_line == b->karen_line);
    CHECK(a->builder == b->builder);
    CHECK(a->lab_ticks == b->lab_ticks && a->lab_done == b->lab_done);
    CHECK(a->lab_cooldown == b->lab_cooldown && a->robot_parts == b->robot_parts);
    CHECK(a->chum_made == b->chum_made && a->chum_served == b->chum_served);
    CHECK(a->workshop_rent == b->workshop_rent);
    CHECK(a->workshop_welcome == b->workshop_welcome);
    CHECK(a->police_rent[0] == b->police_rent[0] && a->police_rent[1] == b->police_rent[1]);
    CHECK(a->police_welcome == b->police_welcome && a->police_reward == b->police_reward);
    CHECK(a->kelp_harvests == b->kelp_harvests && a->shakes_made == b->shakes_made);
    CHECK(a->shakes_served == b->shakes_served && a->kelp_furry == b->kelp_furry);
    CHECK(a->kelp_recovered == b->kelp_recovered && a->kelp_reward == b->kelp_reward);
    CHECK(a->tiki.phase == b->tiki.phase && a->tiki.ticks == b->tiki.ticks);
    CHECK(a->tiki.cooldown == b->tiki.cooldown && a->tiki.met == b->tiki.met);
    CHECK(a->tiki.done == b->tiki.done && a->tiki.visitor == b->tiki.visitor);
    CHECK(a->lagoon.phase == b->lagoon.phase && a->lagoon.ticks == b->lagoon.ticks);
    CHECK(a->lagoon.visitor == b->lagoon.visitor);
    CHECK(a->lagoon.departure == b->lagoon.departure);
    CHECK(a->leash.kind == b->leash.kind && a->leash.ticks == b->leash.ticks);
    for (int i = 0; i < LEASH_COUNT - 1; ++i) {
        CHECK(a->leash.done[i] == b->leash.done[i]);
        CHECK(a->leash.cooldown[i] == b->leash.cooldown[i]);
    }
    CHECK(a->market.round == b->market.round && a->market.elapsed == b->market.elapsed);
    for (int i = 0; i < MARKET_OFFERS; ++i)
        CHECK(a->market.sold[i] == b->market.sold[i]);
    CHECK(a->tree_seed == b->tree_seed);
    CHECK(a->saved_at == b->saved_at && a->saved_fast == b->saved_fast);
    for (int i = 0; i < TREE_LIMIT; ++i) {
        const FruitTree *x = &a->trees[i], *y = &b->trees[i];
        CHECK(x->kind == y->kind && x->x == y->x && x->y == y->y);
        CHECK(x->ticks == y->ticks && x->yield == y->yield);
    }
    CHECK(a->larry_met == b->larry_met && a->larry_reward == b->larry_reward);
    CHECK(a->larry_rent == b->larry_rent);
    CHECK(a->puff_rent == b->puff_rent && a->puff_reward == b->puff_reward);
    CHECK(a->school.kind == b->school.kind && a->school.members == b->school.members);
    CHECK(a->school.travel == b->school.travel && a->school.ticks == b->school.ticks);
    for (int i = 0; i < CLASS_COUNT - 1; ++i) {
        CHECK(a->school.done[i] == b->school.done[i]);
        CHECK(a->school.cooldown[i] == b->school.cooldown[i]);
    }
    CHECK(a->beach.kind == b->beach.kind && a->beach.travel == b->beach.travel);
    CHECK(a->beach.ticks == b->beach.ticks);
    for (int i = 0; i < 2; ++i) {
        CHECK(a->beach.done[i] == b->beach.done[i]);
        CHECK(a->beach.cooldown[i] == b->beach.cooldown[i]);
    }
    CHECK(a->opening_flips == b->opening_flips && a->lot_flips == b->lot_flips);
    CHECK(a->opening_backs == b->opening_backs && a->lot_backs == b->lot_backs);
    CHECK(plot_mask_equal(a->pot_seams,b->pot_seams) && plot_mask_equal(a->pot_flips,b->pot_flips));
    CHECK(a->light_flips == b->light_flips);
    CHECK(!memcmp(a->paving, b->paving, ROAD_BYTES));
    for (int i = 0; i < COOLDOWN_COUNT; ++i)
        CHECK(a->cooldown[i] == b->cooldown[i]);
    for (int map = 0; map < DESTINATION_COUNT; ++map) {
        CHECK(a->site_flips[map] == b->site_flips[map]);
        CHECK(a->site_backs[map] == b->site_backs[map]);
        for (int i = 0; i < DEST_LIMIT; ++i) {
            const Site *x = &a->sites[map][i], *y = &b->sites[map][i];
            CHECK(x->kind == y->kind && x->x == y->x && x->y == y->y);
            CHECK(x->ticks == y->ticks && x->cooldown == y->cooldown);
        }
    }
    for (int i = 0; i < LIGHT_LIMIT; ++i) {
        const Object *x = &a->lights[i], *y = &b->lights[i];
        CHECK(x->kind == y->kind && x->x == y->x && x->y == y->y);
        CHECK(a->light_modes[i] == b->light_modes[i]);
    }
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        CHECK(a->work[i].phase == b->work[i].phase && a->work[i].ticks == b->work[i].ticks);
        CHECK(a->work_done[i] == b->work_done[i]);
    }
    for (int i = 0; i < TRIP_COUNT; ++i) {
        const FishingTrip *x = &a->trips[i], *y = &b->trips[i];
        CHECK(x->members == y->members && x->ticks == y->ticks);
        CHECK(x->color == y->color && x->caught == y->caught);
        CHECK(x->fields == y->fields);
        CHECK(a->field_target[i] == b->field_target[i]);
        CHECK(a->field_finish[i] == b->field_finish[i]);
    }
    CHECK(!memcmp(a->cleared, b->cleared, sizeof a->cleared));
    for (int i = 0; i < CLEAR_JOB_COUNT; i++) {
        const ClearingJob *x = &a->clearing[i], *y = &b->clearing[i];
        CHECK(x->cell.x == y->cell.x && x->cell.y == y->cell.y);
        CHECK(x->part == y->part && x->kind == y->kind && x->ticks == y->ticks);
    }
    for (int i = 0; i < DAY_OPENING; i++)
        CHECK(a->opening[i].x == b->opening[i].x && a->opening[i].y == b->opening[i].y);
    CHECK(a->kitchen.coins == b->kitchen.coins && a->kitchen.xp == b->kitchen.xp);
    for (int i = 0; i < STATION_COUNT; ++i) {
        CHECK(a->upgrades[i] == b->upgrades[i]);
        CHECK(a->boost[i] == b->boost[i]);
    }
    for (int i = 0; i < FOOD_COUNT; i++)
        CHECK(a->kitchen.stock[i] == b->kitchen.stock[i]);
    for (int i = 0; i < JOB_COUNT; i++) {
        CHECK(a->kitchen.jobs[i].food == b->kitchen.jobs[i].food);
        CHECK(a->kitchen.jobs[i].ticks == b->kitchen.jobs[i].ticks);
    }
    for (int i = 0; i < LOT_COUNT; i++) {
        CHECK(a->lots[i].x == b->lots[i].x && a->lots[i].y == b->lots[i].y);
        CHECK(a->construction[i] == b->construction[i]);
    }
    CHECK(a->city_plots == b->city_plots && plot_mask_equal(a->seam_plots,b->seam_plots));
    for (int i = 0; i < EXTRA_PLOTS; i++)
        CHECK(a->extra_plots[i].x == b->extra_plots[i].x &&
              a->extra_plots[i].y == b->extra_plots[i].y);
    for (int i = 0; i < RESIDENT_COUNT; i++) {
        CHECK(a->visits[i] == b->visits[i]);
        CHECK(a->wishes[i].food == b->wishes[i].food);
        CHECK(a->wishes[i].wait == b->wishes[i].wait);
        CHECK(a->wishes[i].served == b->wishes[i].served);
        CHECK(a->wish_age[i] == b->wish_age[i]);
        CHECK(a->shake_window[i] == b->shake_window[i] && a->fur_ticks[i] == b->fur_ticks[i]);
    }
    CHECK(a->rent == b->rent && a->jelly == b->jelly);
    CHECK(a->dave_rent == b->dave_rent);
    CHECK(a->patrick_rent == b->patrick_rent && a->squidward_rent == b->squidward_rent);
    for (int i = SANDY; i <= HARRY; ++i)
        CHECK(a->new_rent[i - SANDY] == b->new_rent[i - SANDY]);
    CHECK(a->harvests == b->harvests && a->random == b->random);
}

static void write_bytes(const unsigned char *data, size_t size)
{
    FILE *f = fopen(PATH_NAME, "wb");
    CHECK(f && fwrite(data, 1, size, f) == size);
    CHECK(fclose(f) == 0);
}

static void reject(const unsigned char *data, size_t size)
{
    write_bytes(data, size);
    FirstDay day;
    day_init(&day);
    CHECK(day_clear(&day, (Cell){9,9}, 1));
    FirstDay before = day;
    CHECK(!day_load(&day, PATH_NAME));
    check_same(&before, &day);
}

static void sign_save(unsigned char *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size - 4; ++i) hash = (hash ^ data[i]) * 16777619u;
    for (int i = 0; i < 4; ++i) data[size - 4 + i] = (unsigned char)(hash >> (8 * i));
}

static void check_due_legacy(unsigned char *data, size_t size, FirstDay expected)
{
    memset(data + 168, 0, 4); // Pineapple timer in both legacy layouts
    sign_save(data, size);
    write_bytes(data, size);
    FirstDay loaded;
    CHECK(day_load(&loaded, PATH_NAME));
    expected.rent = 0;
    expected.visits[SPONGEBOB] = -1;
    check_same(&expected, &loaded);

    // Completing a trip without collecting should not requeue it on BBD3 load.
    loaded.visits[SPONGEBOB] = 0;
    CHECK(day_save(&loaded, PATH_NAME) && day_load(&loaded, PATH_NAME));
    day_step(&loaded, 1);
    CHECK(loaded.rent == 0 && loaded.visits[SPONGEBOB] == 0);
}

static void check_legacy(const FirstDay *expected)
{
    // Captured from the BBD1 writer with a planted garden and 17 elapsed ticks.
    unsigned char legacy[] =
        "\x42\x42\x44\x31\x6b\x00\x00\x00\x0a\x00\x00\x00\x01\x00\x00\x00"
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
        "\x00\x00\x00\x00\x4d\x10\x00\x00\x43\x6f\x72\x61\x6c\x20\x43\x6f"
        "\x76\x65\x00\x6f\x6d\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
        "\x00\xb7\x41\x35\x83";
    reject(legacy, sizeof legacy - 2);
    reject(legacy, sizeof legacy);
    write_bytes(legacy, sizeof legacy - 1);
    FirstDay migrated = {.outer_parcels = 1};
    CHECK(day_load(&migrated, PATH_NAME));
    CHECK(!migrated.outer_parcels && !day_expansions(&migrated));
    check_same(expected, &migrated);
    CHECK(day_save(&migrated, PATH_NAME));
    CHECK(day_load(&migrated, PATH_NAME));
    check_same(expected, &migrated);
    check_due_legacy(legacy, sizeof legacy - 1, *expected);
}

static uint32_t saved_field(const unsigned char *data, int offset)
{
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) value |= (uint32_t)data[offset + i] << (8 * i);
    return value;
}

static void set_field(unsigned char *data, int offset, uint32_t value)
{
    for (int i = 0; i < 4; ++i) data[offset + i] = (unsigned char)(value >> (8 * i));
}

static void reject_field(const unsigned char *original, size_t size, int offset, uint32_t value)
{
    // Recompute the checksum so the loader reaches semantic validation.
    unsigned char data[BBED_SIZE];
    CHECK(size <= sizeof data && offset >= 0 && (size_t)offset + 8 <= size);
    memcpy(data, original, size);
    set_field(data, offset, value);
    sign_save(data, size);
    reject(data, size);
}

static void check_clearing_jobs(FirstDay day)
{
    // Start from the mask-only save. Leave a ready piece and a running timer
    // separated by empty slots so packing or discarding either is observable.
    FirstDay masks = day;
    Payout paid;
    day.kitchen.coins = 10000;
    CHECK(day_start_clearing(&day, (Cell){12,1}, 1, KELP, &paid));
    CHECK(day.clearing[0].ticks > 0);
    day_step(&day, day.clearing[0].ticks);
    CHECK(day.clearing[0].kind == KELP && day.clearing[0].ticks == 0);
    CHECK(day_start_clearing(&day, (Cell){13,1}, 0, BLUE_ROCK, &paid));
    const int last = CLEAR_JOB_COUNT - 1;
    day.clearing[last] = day.clearing[1];
    day.clearing[1] = (ClearingJob){0};
    day_step(&day, 1);
    CHECK(day.clearing[last].ticks > 0);
    CHECK(day_save(&day, PATH_NAME));
    FirstDay invalid = day;
    invalid.clearing[last].ticks = -1;
    CHECK(!day_save(&invalid, PATH_NAME));
    FirstDay loaded;
    CHECK(day_load(&loaded, PATH_NAME));
    check_same(&day, &loaded); // includes already-paid balances
    CHECK(day_load(&loaded, OTHER_PATH));
    check_same(&masks, &loaded);
    CHECK(day_load(&loaded, PATH_NAME));
    CHECK(!day_collect_clearing(&loaded, last, &paid));
    CHECK(day_collect_clearing(&loaded, 0, &paid));
    CHECK(!day_collect_clearing(&loaded, 0, &paid));
    day_step(&loaded, day.clearing[last].ticks);
    CHECK(day_collect_clearing(&loaded, last, &paid));
    CHECK(day_cleared(&loaded, (Cell){12,1}, 1));
    CHECK(day_cleared(&loaded, (Cell){13,1}, 0));

    unsigned char data[734] = {0};
    FILE *f = fopen(PATH_NAME, "rb");
    CHECK(f);
    size_t size = fread(data, 1, sizeof data, f);
    CHECK(size == 733 && !memcmp(data, "BBD4", 4) && feof(f));
    CHECK(fclose(f) == 0);
    CHECK(data[601] == 12 && data[602] == 1 && data[603] == 1 && data[604] == KELP);
    CHECK(data[724] == BLUE_ROCK && data[725] == (unsigned char)day.clearing[last].ticks);
    reject(data, size - 1);
    reject(data, size + 1);
    reject_field(data, size, 725, UINT32_MAX);
    reject_field(data, size, 725, INT32_MAX);
    data[725] ^= 1;
    reject(data, size);
    data[725] ^= 1;
    memcpy(data + 609, data + 601, 8); // duplicate ready piece, valid checksum
    sign_save(data, size);
    reject(data, size);
    memset(data + 609, 0, 8);
    memset(data + 277, 0, DAY_CLEAR_BYTES); // missing prerequisite clear
    sign_save(data, size);
    reject(data, size);
}

static void roundtrip(FirstDay *day)
{
    CHECK(day_save(day, PATH_NAME));
    FirstDay loaded;
    CHECK(day_load(&loaded, PATH_NAME));
    check_same(day, &loaded);
    *day = loaded;
}

static void roundtrip_arrivals(FirstDay *day)
{
    // Keep historical layout fixtures at their original version after day_step.
    day->market = (MarketStock){0};
    roundtrip(day);
}

static void read_save(unsigned char *data, size_t size, const char *magic)
{
    FILE *f = fopen(PATH_NAME, "rb");
    CHECK(f);
    CHECK(fread(data, 1, size, f) == size && fgetc(f) == EOF && feof(f));
    CHECK(!memcmp(data, magic, 4));
    CHECK(fclose(f) == 0);
}

static void check_daily_save(void)
{
    unsigned char data[BBE1_SIZE + 1] = {0};
    FirstDay day;
    day_init(&day);
    roundtrip(&day);
    read_save(data, 281, "BBD3");
    CHECK(!day.daily.date && !day.daily.step && !day.daily.level);
    strcpy(day.name, "Second town");
    CHECK(day_save(&day, OTHER_PATH));
    CHECK(day_load(&day, PATH_NAME));
    CHECK(day_daily_claim(&day, 20261216, NULL));
    FirstDay paid = day;
    roundtrip(&day);
    read_save(data, BBE1_SIZE, "BBE1");
    CHECK(day.daily.date == 20261216 && day.daily.step == 1 && day.daily.level == 1);
    CHECK(!day_daily_claim(&day, 20261216, NULL));
    CHECK(!day_daily_claim(&day, 20261215, NULL));
    check_same(&paid, &day);

    CHECK(day_load(&day, OTHER_PATH));
    CHECK(!day.daily.date && !day.daily.step && !day.daily.level);
    CHECK(day_daily_claim(&day, 20261216, NULL));
    CHECK(day_daily_claim(&day, 20261217, NULL));
    CHECK(day_save(&day, OTHER_PATH) && day_load(&day, OTHER_PATH));
    CHECK(day.daily.step == 2 && day.daily.date == 20261217);
    CHECK(day_load(&day, PATH_NAME));
    check_same(&paid, &day);
    day.daily.date = 0;
    CHECK(!day_save(&day, PATH_NAME));
    CHECK(day_load(&day, PATH_NAME));
    check_same(&paid, &day);
    CHECK(day_daily_claim(&day, 20261217, NULL));
    roundtrip(&day);
    read_save(data, BBE1_SIZE, "BBE1");
    CHECK(data[DAILY_STEP] == 2 && data[DAILY_LEVEL] == 1);
    for (int i = 0; i < 4; ++i)
        CHECK(data[DAILY_DATE + i] == (unsigned char)(20261217u >> (8 * i)));

    reject(data, BBE1_SIZE - 1);
    reject(data, BBE1_SIZE + 1);
    reject_field(data, BBE1_SIZE, DAILY_DATE, 0);
    reject_field(data, BBE1_SIZE, DAILY_DATE, 19691231);
    reject_field(data, BBE1_SIZE, DAILY_DATE, 20260229);
    reject_field(data, BBE1_SIZE, DAILY_DATE, 100000101);
    reject_field(data, BBE1_SIZE, DAILY_STEP, 0);
    reject_field(data, BBE1_SIZE, DAILY_STEP, 8);
    reject_field(data, BBE1_SIZE, DAILY_LEVEL, 0);
    reject_field(data, BBE1_SIZE, DAILY_LEVEL, 2); // Above the town's level.
    reject_field(data, BBE1_SIZE, DAILY_LEVEL, 36);
    reject_field(data, BBE1_SIZE, FIRST_FINISH, 1);
    data[DAILY_DATE] ^= 1; // Another valid date, stale checksum.
    reject(data, BBE1_SIZE);
    memset(data + DAILY_DATE, 0, 12);
    sign_save(data, BBE1_SIZE);
    reject(data, BBE1_SIZE);
}

static void check_lights(FirstDay day)
{
    unsigned char data[BBD7_SIZE];
    day.lights[0] = (Object){light_kinds[0],9,9};
    day.light_modes[0] = 10;
    roundtrip_arrivals(&day);
    read_save(data, sizeof data, "BBD7");
    CHECK(data[LIGHTS] == day.lights[0].kind && data[LIGHTS + 4] == 9 && data[LIGHTS + 12] == 10);
    reject_field(data, sizeof data, LIGHTS, BAKERY);
    reject_field(data, sizeof data, LIGHTS + 4, TOWN_SIZE);
    reject_field(data, sizeof data, LIGHTS + 12, 11);
    reject_field(data, sizeof data, LIGHTS + 20, 1); // nonzero empty slot
    reject_field(data, sizeof data, LIGHTS + 28, 1); // mode without a lamp
}

static void check_boosts(FirstDay day)
{
    unsigned char data[BBDK_SIZE + 1] = {0};
    // Starter town: one running crop, an idle grill, no BBDJ progress.
    day.boost[FARM] = 258;
    day.boost[GRILL] = 1;
    roundtrip_arrivals(&day);
    read_save(data, BBDK_SIZE, "BBDK");
    CHECK(data[BOOSTS] == 2 && data[BOOSTS + 1] == 1 && data[BOOSTS + 4] == 1);
    reject(data, BBDK_SIZE - 1);
    reject(data, BBDK_SIZE + 1);
    reject_field(data, BBDK_SIZE, BOOSTS, UINT32_MAX);
    reject_field(data, BBDK_SIZE, BOOSTS + 4 * GRILL, BOOST_MAX_TICKS + 1);
    reject_field(data, BBDK_SIZE, BOOSTS + 4 * OVEN, 1); // no Bakery
    data[BOOSTS] ^= 1;
    reject(data, BBDK_SIZE); // otherwise valid duration, stale checksum

    day_advance(&day, 1, true);
    CHECK(day.boost[FARM] == 257 && !day.boost[GRILL]);
    roundtrip_arrivals(&day);
    read_save(data, BBDK_SIZE, "BBDK");
    reject_field(data, BBDK_SIZE, BOOSTS, 0); // redundant extension
    day_advance(&day, 257, false);
    CHECK(!day.boost[FARM]);
    roundtrip_arrivals(&day);
    read_save(data, 281, "BBD3");
}

static void check_early_work(FirstDay day)
{
    CHECK(!day_has_cleared(&day) && !day_built(&day, NET_LOT));
    CHECK(day_work_start(&day, KRABS));
    day.work[KRABS].ticks = TRIP_LIMIT - 1;
    roundtrip_arrivals(&day);
    CHECK(day_work_enter(&day, KRABS));
    day_step(&day, 19);
    roundtrip_arrivals(&day);
    unsigned char data[BBDD_SIZE + 1] = {0};
    read_save(data, BBD7_SIZE, "BBD7");
    // Absent homes, plots, store and empty jobs need their -1 sentinels.
    CHECK(data[729] == 255 && data[785] == 255 && data[857] == 255);
    CHECK(data[NET_OFFSET] == 255 && data[HOME_JOB] == 255 && data[FRUIT_JOB] == 255);
    CHECK(data[COUNT_JOB] == WORK_INSIDE);
    FirstDay invalid = day;
    invalid.work[KRABS].ticks = 0;
    CHECK(!day_save(&invalid, PATH_NAME));
    CHECK(day_load(&invalid, PATH_NAME));
    check_same(&day, &invalid);
    reject(data, BBD7_SIZE - 1);
    reject(data, BBD7_SIZE + 1);
    data[COUNT_JOB + 4] ^= 1;
    reject(data, BBD7_SIZE);
    data[COUNT_JOB + 4] ^= 1;
    reject_field(data, BBD7_SIZE, COUNT_JOB, WORK_READY + 1);
    reject_field(data, BBD7_SIZE, COUNT_JOB + 4, COUNT_TICKS + 1);
    reject_field(data, BBD7_SIZE, COUNT_JOB + 8, UINT32_MAX);
    reject_field(data, BBD7_SIZE, DANCE_JOB, WORK_GOING);
    reject_field(data, BBD7_SIZE, FISHING_DONE, 1);
    reject_field(data, BBD7_SIZE, NET_OFFSET, 9);
    reject_field(data, BBD7_SIZE, QUEST_BITS, INT_MAX);
    day_step(&day, day.work[KRABS].ticks);
    roundtrip_arrivals(&day);
    CHECK(day_work_claim(&day, KRABS, NULL));
    roundtrip_arrivals(&day);
    read_save(data, BBDD_SIZE, "BBDD");
    CHECK(day.cooldown[KRABS] == ACTIVITY_COOLDOWN_TICKS);
    CHECK(data[COOLDOWN_OFFSET] == (ACTIVITY_COOLDOWN_TICKS & 255));
    CHECK(data[COOLDOWN_OFFSET + 1] == (ACTIVITY_COOLDOWN_TICKS >> 8));
    CHECK(day.work_done[KRABS] == 1 && !day_work_claim(&day, KRABS, NULL));
    invalid = day;
    invalid.cooldown[KRABS] = -1;
    CHECK(!day_save(&invalid, PATH_NAME));
    CHECK(day_load(&invalid, PATH_NAME));
    check_same(&day, &invalid);
    reject(data, BBDD_SIZE - 1);
    reject(data, BBDD_SIZE + 1);
    reject_field(data, BBDD_SIZE, COOLDOWN_OFFSET, UINT32_MAX);
    reject_field(data, BBDD_SIZE, COOLDOWN_OFFSET, ACTIVITY_COOLDOWN_TICKS + 1);
    reject_field(data, BBDD_SIZE, COOLDOWN_OFFSET, 0); // redundant extension
    reject_field(data, BBDD_SIZE, COUNT_JOB + 8, 0); // missing completion
    reject_field(data, BBDD_SIZE, COUNT_JOB, WORK_GOING);
    reject_field(data, BBDD_SIZE, COUNT_JOB, WORK_READY);
    data[COOLDOWN_OFFSET] ^= 1;
    reject(data, BBDD_SIZE);

    day_step(&day, ACTIVITY_COOLDOWN_TICKS - 1);
    roundtrip_arrivals(&day);
    CHECK(day.cooldown[KRABS] == 1 && !day_work_start(&day, KRABS));
    FirstDay cooling = day;
    day_step(&day, 1);
    roundtrip_arrivals(&day); // only the completion counter needs BBD7
    read_save(data, BBD7_SIZE, "BBD7");
    CHECK(day_load(&cooling, PATH_NAME));
    CHECK(!cooling.cooldown[KRABS] && day_work_start(&cooling, KRABS));
}

static void check_squid_migration(FirstDay day)
{
    unsigned char data[BBD5_SIZE];
    day.wishes[SQUIDWARD].food = SALAD;
    CHECK(day_save(&day, PATH_NAME));
    read_save(data, sizeof data, "BBD5");
    CHECK(data[SQUID_FOOD] == SALAD);
    data[SQUID_FOOD] = BURGER;
    reject(data, sizeof data); // checksum must be checked before migration
    sign_save(data, sizeof data);
    write_bytes(data, sizeof data);
    FirstDay loaded;
    CHECK(day_load(&loaded, PATH_NAME));
    check_same(&day, &loaded);
    roundtrip_arrivals(&loaded);
    read_save(data, sizeof data, "BBD5");
    CHECK(data[SQUID_FOOD] == SALAD);
}

static void check_early_toast(FirstDay day)
{
    unsigned char data[BBDF_SIZE + 1] = {0};
    CHECK(day_built(&day, BAKERY_LOT) && !day_built(&day, NET_LOT));
    day.kitchen.coins = 1000;
    int oven = job_slot(OVEN, 0);
    CHECK(day_start(&day, oven, TOAST));
    day_step(&day, 1);
    roundtrip_arrivals(&day);
    read_save(data, BBDF_SIZE, "BBDF");
    CHECK(data[OVEN_JOB] == TOAST && !data[TOAST_STOCK]);
    day_step(&day, day.kitchen.jobs[oven].ticks);
    roundtrip_arrivals(&day);
    CHECK(day_collect(&day, oven));
    roundtrip_arrivals(&day);
    read_save(data, BBDF_SIZE, "BBDF");
    CHECK(data[TOAST_STOCK] == 1 && data[NET_OFFSET] == 255);
    reject_field(data, BBDF_SIZE, TOAST_STOCK, 0); // redundant extension
    reject_field(data, BBDF_SIZE, FIRST_LESSON, 93); // teacher has never eaten
    reject_field(data, BBDF_SIZE, CROUTON_STOCK, 1);
    reject_field(data, BBDF_SIZE, OVEN_JOB, CROUTONS);

    day.kitchen.stock[TOAST] = 0;
    ++day.kitchen.stock[day.wishes[KRABS].food];
    CHECK(day_deliver(&day, KRABS, 0, NULL));
    CHECK(day.wishes[KRABS].food == TOAST);
    roundtrip_arrivals(&day);
    read_save(data, BBDF_SIZE, "BBDF");
    CHECK(data[KRABS_FOOD] == TOAST && !data[FIRST_LESSON]);
    // Earlier extended saves had a Toast stock field but required the store.
    data[3] = '7';
    sign_save(data, BBD7_SIZE);
    reject(data, BBD7_SIZE);
    data[KRABS_FOOD] = BURGER;
    reject_field(data, BBD7_SIZE, TOAST_STOCK, 1);
    reject_field(data, BBD7_SIZE, OVEN_JOB, TOAST);
    FirstDay lesson = day;
    day_step(&lesson, lesson.wishes[KRABS].wait);
    lesson.kitchen.stock[TOAST] = 1;
    CHECK(day_deliver(&lesson, KRABS, 1, NULL));
    roundtrip_arrivals(&lesson);
    read_save(data, BBDF_SIZE, "BBDF"); // discovery alone, no stock or claims
    CHECK(data[FIRST_LESSON] == 93 && !data[TOAST_STOCK] && !data[EXTRA_QUEST_BITS]);

    day.wishes[KRABS].food = BURGER;
    roundtrip_arrivals(&day);
    read_save(data, 281, "BBD3");
}

static void check_cooking(FirstDay day)
{
    int home = job_slot(HOME_KITCHEN, 0);
    CHECK(home == 24 && !day.jelly_toast_made);
    day.kitchen.stock[TOAST] = 4;
    CHECK(day_start(&day, home, JELLIED_TOAST));
    day_step(&day, 1);
    CHECK(day.kitchen.jobs[home].ticks > 0);
    roundtrip_arrivals(&day);
    day_step(&day, day.kitchen.jobs[home].ticks);
    roundtrip_arrivals(&day);
    CHECK(day_collect(&day, home) && day.jelly_toast_made == 1);
    day.kitchen.stock[JELLY_PATTY] = 7;
    roundtrip_arrivals(&day);
    CHECK(!day_collect(&day, home));
    unsigned char data[BBD6_SIZE];
    read_save(data, sizeof data, "BBD6");
    CHECK(data[TOAST_STOCK] == day.kitchen.stock[TOAST]);
    CHECK(data[TOAST_STOCK + 4] == day.kitchen.stock[JELLIED_TOAST]);
    CHECK(data[TOAST_STOCK + 8] == 7 && data[TOAST_FLAG] == 1);
    reject_field(data, sizeof data, TOAST_STOCK, UINT32_MAX);
    reject_field(data, sizeof data, HOME_JOB, TOAST);
    reject_field(data, sizeof data, HOME_JOB + 4, 1);
    reject_field(data, sizeof data, TOAST_FLAG, 2);
    reject_field(data, sizeof data, SQUID_FOOD, BURGER);
    reject_field(data, sizeof data, KRABS_FOOD, TOAST);
    int oven = job_slot(OVEN, 0);
    day_step(&day, day.kitchen.jobs[oven].ticks);
    CHECK(day_collect(&day, oven));
    CHECK(day_start(&day, oven, TOAST));
    roundtrip_arrivals(&day);
    read_save(data, sizeof data, "BBD6"); // plain Toast jobs already supported with a store
}

static void check_roads(void)
{
    FirstDay day;
    Town town;
    day_init(&day);
    CHECK(day_town(&day, &town));
    CHECK(day_build(&day, &town, (Object){PINEAPPLE,13,21}));
    CHECK(day_road(&day, &town, (Cell){9,9}, true));
    CHECK(day_road(&day, &town, (Cell){18,19}, false));
    roundtrip_arrivals(&day);
    unsigned char data[BBDA_SIZE + 1] = {0};
    read_save(data, BBDA_SIZE, "BBDA");
    CHECK(data[ROADS_OFFSET + 41] == 32 && data[ROADS_OFFSET + 87] == 64);
    CHECK(day_town(&day, &town) && town.paths[9][9] && !town.paths[19][18]);
    reject(data, BBDA_SIZE - 1);
    reject(data, BBDA_SIZE + 1);
    data[ROADS_OFFSET + 41] ^= 1;
    reject(data, BBDA_SIZE); // stale checksum
    memset(data + ROADS_OFFSET, 0, ROAD_BYTES);
    sign_save(data, BBDA_SIZE);
    reject(data, BBDA_SIZE); // unchanged layout must use an earlier version

    CHECK(day_move_facing(&day, &town, 0, day.opening[0], true));
    CHECK(day_road(&day, &town, (Cell){12,18}, true)); // freed by flip
    roundtrip_arrivals(&day);
    CHECK(day_town(&day, &town) && town.flipped[0] && town.paths[18][12]);
    const Cell invalid[] = {{0,0}, {23,15}, {16,14}}; // unowned, plot, flipped footprint
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        int bit = invalid[i].y * TOWN_SIZE + invalid[i].x;
        read_save(data, BBDA_SIZE, "BBDA");
        data[ROADS_OFFSET + bit / 8] |= (unsigned char)(1u << (bit % 8));
        sign_save(data, BBDA_SIZE);
        reject(data, BBDA_SIZE);
        CHECK(day_save(&day, PATH_NAME));
    }
    CHECK(day_road(&day, &town, (Cell){12,18}, false));
    CHECK(day_road(&day, &town, (Cell){9,9}, false));
    CHECK(day_road(&day, &town, (Cell){18,19}, true));
    roundtrip_arrivals(&day);
    read_save(data, BBD9_SIZE, "BBD9");
}

static void check_facing(void)
{
    FirstDay day;
    Town town;
    day_init(&day);
    CHECK(day_town(&day, &town));
    CHECK(!day_move_facing(&day, &town, 3, day.opening[3], true));
    CHECK(!day_move_facing(&day, &town, 2, day.opening[2], true)); // hits a plot
    CHECK(day_move_facing(&day, &town, 0, day.opening[0], true));
    CHECK(town_at(&town, footprints, (Cell){16,14}) == 0);
    CHECK(town_at(&town, footprints, (Cell){12,18}) == -1);
    CHECK(day_move(&day, &town, 0, (Cell){11,14}) && town.flipped[0]);
    roundtrip_arrivals(&day);
    unsigned char data[BBD9_SIZE];
    read_save(data, sizeof data, "BBD9");
    reject_field(data, sizeof data, OPENING_FLIPS, 0);
    reject_field(data, sizeof data, OPENING_FLIPS, 1 << 3);
    reject_field(data, sizeof data, OPENING_FLIPS, 1 << DAY_OPENING);
    reject_field(data, sizeof data, LOT_FLIPS, 1u << CHUM_LOT);
    reject_field(data, sizeof data, LOT_FLIPS, 1 << PINEAPPLE_LOT);

    day.kitchen.coins = 1000;
    CHECK(day_build(&day, &town, (Object){PINEAPPLE,13,21}));
    CHECK(!day_build_facing(&day, &town, (Object){GARDEN,9,9}, true));
    CHECK(day_build_facing(&day, &town, (Object){BUBBLE_STAND,9,26}, true));
    int stand = day_lot_index(&day, STAND_LOT);
    CHECK(day_build_facing(&day, &town, (Object){WANTED_POSTER,9,9}, true));
    CHECK(day_lot_index(&day, STAND_LOT) == stand + 1);
    ++stand;
    CHECK(day_check(&day, &town, town.objects[stand], stand) == PLACE_OK);
    CHECK(!day_move_facing(&day, &town, stand, day.lots[STAND_LOT], false));
    roundtrip_arrivals(&day);
    CHECK(day_town(&day, &town) && town.flipped[stand] && town.flipped[stand - 1]);
    read_save(data, sizeof data, "BBD9");
    reject_field(data, sizeof data, LOT_FLIPS, (1 << SIGN_LOT) | (1 << STAND_LOT));
    CHECK(day_move_facing(&day, &town, stand, day.lots[STAND_LOT], 3));
    roundtrip_arrivals(&day);
    unsigned char rear[BBDQ_SIZE + 1] = {0};
    read_save(rear, BBDQ_SIZE, "BBDQ");
    CHECK(day_town(&day,&town) && town.flipped[stand] == 3);
    CHECK(day_move(&day,&town,stand,(Cell){9,25}) && day_lot_facing(&day,STAND_LOT) == 3);
    reject(rear, BBDQ_SIZE - 1);
    reject(rear, BBDQ_SIZE + 1);
    reject_field(rear, BBDQ_SIZE, LOT_BACKS, 0);
    reject_field(rear, BBDQ_SIZE, LOT_BACKS, 1u << DAVE_LOT); // absent
    reject_field(rear, BBDQ_SIZE, LOT_BACKS, 1u << POSTER_LOT); // flip only
    reject_field(rear, BBDQ_SIZE, LOT_BACKS + 4, UINT32_MAX);
    reject_field(rear, BBDQ_SIZE, OPENING_BACKS, 1u << 3); // garden
    reject_field(rear, BBDQ_SIZE, OPENING_BACKS, 1u << DAY_OPENING);
    CHECK(day_move_facing(&day, &town, 0, day.opening[0], 2));
    roundtrip_arrivals(&day);
    read_save(rear, BBDQ_SIZE, "BBDQ");
    CHECK(rear[OPENING_BACKS] == 1 && !rear[OPENING_FLIPS]);
    CHECK(day_town(&day,&town) && town.flipped[0] == 2);
    CHECK(day_move(&day,&town,0,(Cell){12,14}) && town.flipped[0] == 2);
    CHECK(day_move_facing(&day, &town, stand - 1, day.lots[POSTER_LOT], false));
    CHECK(day_move_facing(&day, &town, stand, (Cell){9,24}, false));
    CHECK(day_move_facing(&day, &town, 0, day.opening[0], false));
    roundtrip_arrivals(&day);
    read_save(data, BBD7_SIZE, "BBD7");

    CHECK(day_build_facing(&day, &town, (Object){STREET_LIGHT,10,9}, true));
    CHECK(day_build(&day, &town, (Object){LANTERN,11,9}));
    CHECK(day_build_facing(&day, &town, (Object){LANTERN,12,9}, true));
    int last = town.count - 1;
    CHECK(day_set_light(&day, &town, last, 7));
    CHECK(day_move(&day, &town, last, (Cell){13,9}));
    roundtrip_arrivals(&day);
    unsigned char lights[BBDO_SIZE + 1] = {0};
    read_save(lights, BBDO_SIZE, "BBDO");
    CHECK(lights[LIGHT_FLIPS] == 5 && day_town(&day, &town));
    CHECK(town.flipped[last-2] && !town.flipped[last-1] && town.flipped[last]);
    reject(lights, BBDO_SIZE - 1);
    reject(lights, BBDO_SIZE + 1);
    reject_field(lights, BBDO_SIZE, LIGHT_FLIPS, 0);
    reject_field(lights, BBDO_SIZE, LIGHT_FLIPS, 8);
    reject_field(lights, BBDO_SIZE, LIGHT_FLIPS, 1u << 31);
    reject_field(lights, BBDO_SIZE, MILL_FLIP, 1);
    CHECK(day_remove_light(&day, &town, last-1));
    CHECK(day.light_flips == 3 && town.light_mode[last-1] == 7 && town.objects[last-1].x == 13);
    CHECK(day_move_facing(&day, &town, last-1, (Cell){13,9}, false));
    CHECK(day_remove_light(&day, &town, last-2));
    roundtrip_arrivals(&day);
    read_save(data, BBD7_SIZE, "BBD7");
    CHECK(!day.light_flips && day.light_modes[0] == 7);
}

static void check_early_decor(void)
{
    FirstDay day;
    Town town;
    day_init(&day);
    CHECK(day_town(&day, &town));
    Object jukebox = {JUKEBOX, 9, 9};
    for (int lot = WISHING_LOT; lot <= JUKEBOX_LOT; ++lot) {
        CHECK(!day_unlocked(&day, lot) && day_tenant(lot) == -1);
        CHECK(lot_prices[lot] >= 15 && lot_prices[lot] <= 120);
    }
    CHECK(!day_build(&day, &town, jukebox));
    CHECK(day_build(&day, &town, (Object){PINEAPPLE,13,21}));
    for (int lot = WISHING_LOT; lot <= JUKEBOX_LOT; ++lot) CHECK(day_unlocked(&day, lot));
    CHECK(!day_unlocked(&day, LAGOON_LOT));
    CHECK(day_build(&day, &town, jukebox));
    roundtrip_arrivals(&day);
    unsigned char data[BBD8_SIZE + 1] = {0};
    read_save(data, BBD8_SIZE, "BBD8");
    CHECK(data[JUKEBOX_ORIGIN] == 9 && data[JUKEBOX_ORIGIN + 4] == 9);
    reject(data, BBD8_SIZE - 1);
    reject(data, BBD8_SIZE + 1);
    reject_field(data, BBD8_SIZE, DECOR_ORIGIN, 10); // half-present first lot
    reject_field(data, BBD8_SIZE, JUKEBOX_ORIGIN + 4, UINT32_MAX);
    reject_field(data, BBD8_SIZE, JUKEBOX_ORIGIN, TOWN_SIZE);
    reject_field(data, BBD8_SIZE, JUKEBOX_ORIGIN, 0); // unowned
    data[JUKEBOX_ORIGIN] ^= 1;
    reject(data, BBD8_SIZE); // stale checksum
    memset(data + JUKEBOX_ORIGIN, 0xff, 8);
    sign_save(data, BBD8_SIZE);
    reject(data, BBD8_SIZE); // no new lot or pending reward
}

static void check_moments(FirstDay day)
{
    enum { sponge = 1 << SPONGEBOB, patrick = 1 << PATRICK,
           sponge_jelly = sponge << MOMENT_BONUS_SHIFT, patrick_jelly = patrick << MOMENT_BONUS_SHIFT };
    CHECK(day.moments == 0); // migrated BBD7
    day.moments = sponge;
    roundtrip_arrivals(&day);
    day.moments = patrick | patrick_jelly;
    roundtrip_arrivals(&day);
    day.moments = sponge | patrick | sponge_jelly;
    roundtrip_arrivals(&day);
    unsigned char data[BBD8_SIZE];
    read_save(data, sizeof data, "BBD8");
    CHECK(data[MOMENTS_OFFSET] == (sponge | patrick) && data[MOMENTS_OFFSET + 1] == sponge);
    reject_field(data, sizeof data, MOMENTS_OFFSET, sponge | patrick_jelly);
    reject_field(data, sizeof data, MOMENTS_OFFSET, patrick | sponge_jelly);
    reject_field(data, sizeof data, MOMENTS_OFFSET, 1 << KRABS);
    day.opening_flips = 1 << 1;
    roundtrip_arrivals(&day);
    day.opening_flips = 0;
    day.moments = 0;
    roundtrip_arrivals(&day);
    read_save(data, BBD7_SIZE, "BBD7");
}

static void check_full_decor(FirstDay day)
{
    Town town;
    CHECK(day_town(&day, &town));
    int first_plot = town.count - LIGHT_LIMIT - STORY_EXTRA_PLOTS;
    CHECK(first_plot == DAY_OPENING + WISHING_LOT);
    for (int lot = JUKEBOX_LOT; lot >= WISHING_LOT; --lot) {
        CHECK(day.lots[lot].x == -1 && day.lots[lot].y == -1); // loaded from BBD7
        int i = lot - WISHING_LOT;
        Object decor = {lot_kinds[lot], 27 + 4 * (i % 2), 5 + 4 * (i / 2)};
        int coins = day.kitchen.coins;
        CHECK(day_build(&day, &town, decor));
        CHECK(day.kitchen.coins == coins - lot_prices[lot] && !day_unlocked(&day, lot));
        CHECK(day_lot_index(&day, lot) == first_plot);
    }
    roundtrip_arrivals(&day);
    CHECK(day_town(&day, &town));
    first_plot += 13;
    CHECK(town.count == first_plot + STORY_EXTRA_PLOTS + LIGHT_LIMIT);
    for (int i = 0; i < STORY_EXTRA_PLOTS; ++i)
        CHECK(town_at(&town, footprints, day.extra_plots[i]) == first_plot + i);
    for (int i = 0; i < LIGHT_LIMIT; ++i) {
        int index = first_plot + STORY_EXTRA_PLOTS + i;
        CHECK(town.objects[index].kind == day.lights[i].kind);
        CHECK(town.light_mode[index] == i % 11);
    }
    unsigned char data[BBD8_SIZE];
    read_save(data, sizeof data, "BBD8");
    CHECK(data[DECOR_ORIGIN] == 27 && data[JUKEBOX_ORIGIN + 4] == 29);
    reject_field(data, sizeof data, DECOR_ORIGIN, 31); // overlaps the balloon
    reject_field(data, sizeof data, DECOR_ORIGIN - 4, 11); // last light mode
    CHECK(day_move(&day, &town, first_plot, (Cell){28,34}));
    CHECK(day.extra_plots[0].x == 28 && day.extra_plots[0].y == 34);
    CHECK(day_set_light(&day, &town, town.count - 1, 10));
    CHECK(day.light_modes[LIGHT_LIMIT - 1] == 10);
    const int lots[] = {SIGN_LOT, FIELDS_LOT, HAMMOCK_LOT, MUSSEL_LOT};
    for (size_t i = 0; i < sizeof lots / sizeof lots[0]; ++i) {
        int lot = lots[i];
        CHECK(day_move_facing(&day, &town, day_lot_index(&day, lot), day.lots[lot], true));
    }
    CHECK(day_move_facing(&day, &town, town.count-1, (Cell){22,33}, true));
    roundtrip_arrivals(&day);
    CHECK(day_town(&day, &town) && town.flipped[town.count-1]);
    for (size_t i = 0; i < sizeof lots / sizeof lots[0]; ++i)
        CHECK(town.flipped[day_lot_index(&day, lots[i])]);
}

static void check_outdoor_work(FirstDay day)
{
    unsigned char data[BBDB_SIZE + 1] = {0};
    for (int i = DAVE; i <= HARRY; ++i) {
        day.visits[i] = 0;
        CHECK(day_work_start(&day, i));
    }
    day.work[PATRICK].ticks = TRIP_LIMIT - 1;
    day.visits[DAVE] = -1;
    roundtrip_arrivals(&day);
    read_save(data, BBDB_SIZE, "BBDB");
    CHECK(data[DAVE_JOB] == WORK_OUTSIDE && data[DAVE_JOB + 12] == WORK_GOING);
    CHECK(saved_field(data, DAVE_JOB + 4) == (uint32_t)work_duration(DAVE));
    CHECK(saved_field(data, JUDY_JOB + 4) == (uint32_t)work_duration(JUDY));
    reject(data, BBDB_SIZE - 1);
    reject(data, BBDB_SIZE + 1);
    reject_field(data, BBDB_SIZE, DAVE_JOB, WORK_INSIDE);
    reject_field(data, BBDB_SIZE, DAVE_JOB + 4, 180 * SIM_HZ + 1);
    reject_field(data, BBDB_SIZE, DAVE_JOB + 16, TRIP_LIMIT);
    reject_field(data, BBDB_SIZE, BBDB_SIZE - 8, UINT32_MAX);
    CHECK(day_work_enter(&day, PATRICK));
    roundtrip_arrivals(&day);
    read_save(data, BBDB_SIZE, "BBDB");
    CHECK(saved_field(data, PATRICK_JOB + 4) == (uint32_t)work_duration(PATRICK));
    CHECK(work_step(&day, 120 * SIM_HZ));
    roundtrip_arrivals(&day);
    CHECK(day_work_claim(&day, PATRICK, NULL));
    CHECK(work_step(&day, INT_MAX));
    for (int i = DAVE; i <= HARRY; ++i)
        if (i != PATRICK) CHECK(day_work_claim(&day, i, NULL));
    roundtrip_arrivals(&day);
    day_step(&day, ACTIVITY_COOLDOWN_TICKS);
    roundtrip_arrivals(&day);
    read_save(data, BBDB_SIZE, "BBDB"); // completion counts alone
    CHECK(data[BBDB_SIZE - 8] == 1 && !day_work_claim(&day, HARRY, NULL));
    memset(data + DAVE_JOB, 0, BBDB_SIZE - 4 - DAVE_JOB);
    sign_save(data, BBDB_SIZE);
    reject(data, BBDB_SIZE);
    for (int i = DAVE; i <= HARRY; ++i) day.work_done[i] = 0;
    roundtrip_arrivals(&day);
    read_save(data, BBD7_SIZE, "BBD7");
}

static void check_spar(FirstDay day)
{
    enum { SANDY_JOB = DAVE_JOB + 12 * (SANDY - DAVE) };
    unsigned char data[BBDD_SIZE];
    day.visits[SANDY] = day.visits[SPONGEBOB] = 0;
    CHECK(day_spar_start(&day));
    roundtrip_arrivals(&day);
    read_save(data, BBDD_SIZE, "BBDD"); // dance and Fields cooldowns during team karate
    CHECK(day.cooldown[SPONGEBOB] && day.cooldown[COOLDOWN_FIELDS_PATRICK]);
    day_step(&day, ACTIVITY_COOLDOWN_TICKS);
    roundtrip_arrivals(&day);
    read_save(data, BBDB_SIZE, "BBDC");
    CHECK(data[SANDY_JOB] == WORK_SPAR_GOING && data[DANCE_JOB] == WORK_IDLE);
    data[3] = 'B';
    sign_save(data, BBDB_SIZE);
    reject(data, BBDB_SIZE); // team phases require BBDC or later
    data[3] = 'C';
    reject_field(data, BBDB_SIZE, SANDY_JOB + 4, TRIP_LIMIT);
    reject_field(data, BBDB_SIZE, SANDY_JOB, WORK_SPAR);
    reject_field(data, BBDB_SIZE, DAVE_JOB, WORK_SPAR_READY);
    reject_field(data, BBDB_SIZE, DANCE_JOB, WORK_READY);
    reject_field(data, BBDB_SIZE, FIRST_TRIP, 1 << SPONGEBOB);
    CHECK(day_spar_begin(&day) && !work_step(&day, 17));
    day.visits[SPONGEBOB] = day.visits[SANDY] = -1;
    for (int i = 0; i < 2; ++i) {
        int who = i ? SANDY : SPONGEBOB;
        day.wishes[who].wait = 0;
        ++day.kitchen.stock[day.wishes[who].food];
        CHECK(day_deliver(&day, who, day.wishes[who].served, NULL));
        if (day.wishes[who].food == TOAST) day.wishes[who].food = SALAD; // BBDC fixture
    }
    roundtrip_arrivals(&day);
    read_save(data, BBDB_SIZE, "BBDC");
    reject_field(data, BBDB_SIZE, SANDY_JOB + 4, work_duration(SANDY) + 1);
    reject_field(data, BBDB_SIZE, SANDY_JOB, WORK_SPAR_READY);
    reject_field(data, BBDB_SIZE, SANDY_FOOD + 16, 1);
    CHECK(work_step(&day, work_duration(SANDY) - 17));
    roundtrip_arrivals(&day);
    CHECK(day_work_claim(&day, SANDY, NULL));
    roundtrip_arrivals(&day);
    read_save(data, BBDD_SIZE, "BBDD");
    CHECK(day.cooldown[COOLDOWN_SPAR] == ACTIVITY_COOLDOWN_TICKS && !day.cooldown[SANDY]);
    CHECK(data[COOLDOWN_OFFSET + 4 * 8] == (ACTIVITY_COOLDOWN_TICKS & 255));
    reject_field(data, BBDD_SIZE, SANDY_JOB, WORK_SPAR_READY);
    day_step(&day, ACTIVITY_COOLDOWN_TICKS);
    roundtrip_arrivals(&day);
    read_save(data, BBDB_SIZE, "BBDB");
    CHECK(!day_work_claim(&day, SANDY, NULL) && day.work_done[SANDY] == 1);
    CHECK(day.work_done[SPONGEBOB] == 1); // earlier dance only
}

static void check_home_jobs(FirstDay day)
{
    unsigned char data[BBDE_SIZE + 1] = {0};
    CHECK(day_slots(&day, HOME_KITCHEN) == 5 && !day.jelly_toast_made);
    CHECK(day.lots[LAGOON_LOT].x == -1 && day.lots[LAGOON_LOT].y == -1);
    day.kitchen.stock[TOAST] = day.jelly = 10;
    CHECK(day_start(&day, 24, JELLIED_TOAST));
    day_step(&day, day.kitchen.jobs[24].ticks);
    CHECK(day_collect(&day, 24) && day_slots(&day, HOME_KITCHEN) == HOME_COUNT);
    roundtrip_arrivals(&day);
    read_save(data, BBD7_SIZE, "BBD7"); // unlocked but unused extra slots
    for (int i = 0; i < HOME_COUNT; ++i) {
        int slot = job_slot(HOME_KITCHEN, i);
        CHECK(slot == (i ? 28 + i : 24));
        CHECK(day.kitchen.jobs[slot].food == -1 && !day.kitchen.jobs[slot].ticks);
        CHECK(day_start(&day, slot, JELLIED_TOAST));
        day_step(&day, 1);
    }
    day_step(&day, day.kitchen.jobs[29].ticks);
    roundtrip_arrivals(&day);
    read_save(data, BBDE_SIZE, "BBDE");
    CHECK(data[HOME_JOB] == JELLIED_TOAST && data[FRUIT_JOB] == APPLE);
    CHECK(data[LAGOON_ORIGIN] == 255 && data[LAGOON_ORIGIN + 4] == 255);
    for (int i = 0; i < 5; ++i) {
        CHECK(data[EXTRA_HOME + 8 * i] == JELLIED_TOAST);
        CHECK(data[EXTRA_HOME + 8 * i + 4] == i);
    }
    reject(data, BBDE_SIZE - 1);
    reject(data, BBDE_SIZE + 1);
    reject_field(data, BBDE_SIZE, EXTRA_HOME, TOAST);
    reject_field(data, BBDE_SIZE, EXTRA_HOME + 4, INT_MAX);
    reject_field(data, BBDE_SIZE, TOAST_FLAG, 0); // last kitchen slot locked
    reject_field(data, BBDE_SIZE, LAGOON_ORIGIN, 27); // missing y
    data[EXTRA_HOME + 36] ^= 1;
    reject(data, BBDE_SIZE); // stale checksum
    day_step(&day, 4);
    for (int i = 0; i < HOME_COUNT; ++i)
        CHECK(day_collect(&day, job_slot(HOME_KITCHEN, i)));
    roundtrip_arrivals(&day);
    read_save(data, BBD7_SIZE, "BBD7");
}

static void check_destinations(FirstDay day)
{
    enum { TRAP = MEADOW_SITES + 7 * SITE_BYTES,
           STADIUM = LAGOON_SITES + (DEST_LIMIT - 1) * SITE_BYTES };
    unsigned char data[BBDE_SIZE];
    day.sites[MEADOW][7] = (Site){SITE_TRAP, 4, 5, -1, 0};
    roundtrip_arrivals(&day);
    read_save(data, sizeof data, "BBDE"); // Meadow alone requires the extension
    CHECK(data[TRAP] == SITE_TRAP && data[TRAP + 4] == 4 && data[TRAP + 8] == 5);
    CHECK(data[TRAP + 12] == 255 && data[TRAP + 15] == 255);
    reject_field(data, sizeof data, TRAP, SITE_COUNT);
    reject_field(data, sizeof data, TRAP + 4, MEADOW_SIZE);
    reject_field(data, sizeof data, TRAP + 12, UINT32_MAX - 1);
    reject_field(data, sizeof data, TRAP + 16, 1); // unclaimed and cooling
    reject_field(data, sizeof data, MEADOW_SITES + 4, 1); // nonzero empty slot
    memset(data + TRAP, 0, SITE_BYTES);
    sign_save(data, sizeof data);
    reject(data, sizeof data); // redundant extension

    day.sites[MEADOW][7] = (Site){0};
    Town town;
    CHECK(day_town(&day, &town));
    CHECK(day_move_facing(&day, &town, day_lot_index(&day, STAND_LOT), day.lots[STAND_LOT], true));
    int coins = day.kitchen.coins;
    CHECK(day_build_facing(&day, &town, (Object){GOO_SIGN, 27, 5}, true));
    CHECK(day.kitchen.coins == coins - 200);
    roundtrip_arrivals(&day);
    read_save(data, sizeof data, "BBDE"); // sign alone
    CHECK(data[LAGOON_ORIGIN] == 27 && data[LAGOON_ORIGIN + 4] == 5);
    CHECK(day_town(&day, &town) && town.flipped[day_lot_index(&day, STAND_LOT)]);
    int sign = day_lot_index(&day, LAGOON_LOT);
    CHECK(town.flipped[sign]);
    CHECK(town_at(&town, footprints, (Cell){27,5}) == sign);
    CHECK(town_at(&town, footprints, day.extra_plots[0]) == sign + 1);
    reject_field(data, sizeof data, LAGOON_ORIGIN, 0); // overlaps the market

    day.sites[MEADOW][7] = (Site){SITE_TRAP, 4, 5, 37, 0};
    day.sites[LAGOON][DEST_LIMIT - 1] = (Site){SITE_STADIUM, 4, 5, 0, 17};
    roundtrip_arrivals(&day);
    read_save(data, sizeof data, "BBDE");
    CHECK(data[TRAP + 12] == 37 && data[STADIUM] == SITE_STADIUM && data[STADIUM + 16] == 17);
    reject_field(data, sizeof data, STADIUM, SITE_TRAP);
    reject_field(data, sizeof data, STADIUM + 16, INT_MAX);
    reject_field(data, sizeof data, TRAP + 12, INT_MAX);
    memset(data + LAGOON_ORIGIN, 255, 8);
    sign_save(data, sizeof data);
    reject(data, sizeof data); // occupied map without its travel sign

    unsigned char flipped[BBDP_SIZE + 1] = {0};
    CHECK(day_site_place_facing(&day,LAGOON,SITE_MUSSEL,(Cell){0,0},-1,true));
    roundtrip_arrivals(&day);
    read_save(flipped, BBDP_SIZE, "BBDP");
    CHECK(flipped[LAGOON_FLIPS] == 1 && !day.light_flips);
    reject(flipped, BBDP_SIZE-1);
    reject(flipped, BBDP_SIZE+1);
    reject_field(flipped, BBDP_SIZE, LAGOON_FLIPS, 0); // redundant extension
    reject_field(flipped, BBDP_SIZE, MEADOW_FLIPS, 1); // empty slot
    reject_field(flipped, BBDP_SIZE, LAGOON_FLIPS, 3);
    CHECK(day_site_place_facing(&day,MEADOW,SITE_ARCH,(Cell){13,12},-1,true));
    CHECK(day_site_place_facing(&day,LAGOON,SITE_HAMMOCK,(Cell){12,13},-1,true));
    coins = day.kitchen.coins;
    CHECK(day_site_place_facing(&day,LAGOON,SITE_STADIUM,(Cell){4,5},DEST_LIMIT-1,true));
    CHECK(day_site_place_facing(&day,MEADOW,SITE_TRAP,(Cell){4,5},7,true));
    CHECK(day_move_facing(&day,&town,town.count-1,(Cell){22,33},true));
    roundtrip_arrivals(&day);
    read_save(flipped, BBDP_SIZE, "BBDP");
    CHECK(flipped[MEADOW_FLIPS] == 129 && flipped[LAGOON_FLIPS+3] == 128);
    CHECK(day.light_flips && day.kitchen.coins == coins && site_flipped(&day,LAGOON,0));
    CHECK(day.sites[MEADOW][7].ticks == 37 && day.sites[LAGOON][DEST_LIMIT-1].cooldown == 17);
    CHECK(day_site_at(&day,MEADOW,(Cell){13,13}) == 0);
    CHECK(day_site_at(&day,LAGOON,(Cell){13,13}) == 1);
    CHECK(day_site_check_facing(&day,MEADOW,SITE_ARCH,(Cell){13,12},0,0) == PLACE_OK);
    reject_field(flipped, BBDP_SIZE, LAGOON_FLIPS, 1); // unturned hammock outside
    reject_field(flipped, BBDP_SIZE, LIGHT_FLIPS, UINT32_MAX);
    CHECK(day_site_place_facing(&day,LAGOON,SITE_STADIUM,(Cell){4,5},DEST_LIMIT-1,2));
    CHECK(day_site_place_facing(&day,MEADOW,SITE_TRAP,(Cell){4,5},7,3));
    roundtrip_arrivals(&day);
    unsigned char rear[BBDQ_SIZE];
    read_save(rear, sizeof rear, "BBDQ");
    CHECK(rear[MEADOW_BACKS] == 128 && rear[LAGOON_BACKS+3] == 128);
    CHECK(site_flipped(&day,MEADOW,7) == 3 && site_flipped(&day,LAGOON,DEST_LIMIT-1) == 2);
    CHECK(day.sites[MEADOW][7].ticks == 37 && day.sites[LAGOON][DEST_LIMIT-1].cooldown == 17);
    reject_field(rear, sizeof rear, MEADOW_BACKS, 2); // empty slot
    reject_field(rear, sizeof rear, LAGOON_BACKS, 1); // sign

    // Keep the old arch in place while expanding into the far corner.
    CHECK(day_site_place_facing(&day,MEADOW,SITE_ARCH,(Cell){25,24},-1,1));
    CHECK(day_site_place(&day,MEADOW,SITE_TRAP,(Cell){24,25},7));
    roundtrip(&day);
    read_save(rear, sizeof rear, "BBDQ");
    CHECK(rear[TRAP+4] == 24 && rear[TRAP+8] == 25);
    CHECK(day_site_at(&day,MEADOW,(Cell){13,13}) == 0);
    CHECK(day_site_at(&day,MEADOW,(Cell){25,25}) == 1);
    CHECK(day_site_at(&day,MEADOW,(Cell){24,25}) == 7 && site_flipped(&day,MEADOW,7) == 3);
    CHECK(day.sites[MEADOW][7].ticks == 37 && day.sites[LAGOON][DEST_LIMIT-1].cooldown == 17);
    CHECK(day_site_at(&day,LAGOON,(Cell){13,13}) == 1);
    reject_field(rear, sizeof rear, MEADOW_FLIPS, 129); // far arch overhangs when horizontal
    reject_field(rear, sizeof rear, TRAP + 4, 25); // overlaps far arch
    reject_field(rear, sizeof rear, TRAP + 8, MEADOW_SIZE);
}

static void claim_bakery(FirstDay *day, int step)
{
    int id = BAKERY_FIRST + step;
    roundtrip_arrivals(day);
    CHECK(day_quest_claim(day, id, NULL));
    roundtrip_arrivals(day);
    CHECK(!day_quest_claim(day, id, NULL));
    CHECK(day->extra_quests == (1 << (step + 1)) - 1);
}

static void check_discoveries(FirstDay day)
{
    unsigned char data[BBDF_SIZE + 1] = {0};
    // Mature BBDE town: every legacy reward, an active destination timer
    // and ordinary wishes for the two teachers.
    day.sites[MEADOW][7] = (Site){SITE_TRAP, 4, 5, 37, 0};
    day.jelly_toast_made = 1;
    day.fishing_done = 5;
    day.work_done[KRABS] = 3;
    day.wishes[SQUIDWARD].served = day.wishes[JUDY].served = day.wishes[HARRY].served = 2;
    day.wishes[SANDY].served = 3;
    day.quests = (1 << 27) - 1;
    roundtrip_arrivals(&day);
    read_save(data, BBDE_SIZE, "BBDE");
    CHECK(!day.extra_quests && !day.learned[0] && !day.learned[1]);
    CHECK(!day.croutons_made && !day.salads_made);
    CHECK(!day.kitchen.stock[CROUTONS] && !day.kitchen.stock[SEA_SIR_SALAD]);
    claim_bakery(&day, 0);
    read_save(data, BBDF_SIZE, "BBDF");
    CHECK(data[EXTRA_QUEST_BITS] == 1 && data[QUEST_BITS + 3] == 7);
    reject_field(data, BBDF_SIZE, EXTRA_QUEST_BITS, 3); // unearned discovery
    reject_field(data, BBDF_SIZE, SECOND_LESSON, 31);

    int oven = job_slot(OVEN, 0), grill = job_slot(GRILL, 0);
    CHECK(day_collect(&day, oven) && day_collect(&day, grill));
    day.kitchen.stock[TOAST] = 4;
    day.wishes[KRABS].food = TOAST;
    CHECK(day_deliver(&day, KRABS, 0, NULL));
    claim_bakery(&day, 1);
    for (int batch = 0; batch < 2; ++batch) {
        CHECK(day_start(&day, oven, CROUTONS));
        day_step(&day, 11);
        roundtrip_arrivals(&day);
        day_step(&day, day.kitchen.jobs[oven].ticks);
        roundtrip_arrivals(&day);
        CHECK(day_collect(&day, oven));
    }
    claim_bakery(&day, 2);
    day.wishes[SPONGEBOB].food = TOAST;
    CHECK(day_deliver(&day, SPONGEBOB, 0, NULL));
    claim_bakery(&day, 3);
    day.kitchen.stock[LETTUCE] = 12;
    CHECK(day_start(&day, grill, SEA_SIR_SALAD));
    day_step(&day, 17);
    roundtrip_arrivals(&day);
    day_step(&day, day.kitchen.jobs[grill].ticks);
    roundtrip_arrivals(&day);
    CHECK(day_collect(&day, grill));
    day.wishes[SANDY].food = SEA_SIR_SALAD;
    claim_bakery(&day, 4);
    CHECK(day.quests == (1 << 27) - 1 && day.extra_quests == 31);
    read_save(data, BBDF_SIZE, "BBDF");
    CHECK(data[FIRST_LESSON] == 93 && data[SECOND_LESSON] == 31);
    CHECK(data[CROUTON_COUNT] == 2 && data[SALAD_COUNT] == 1);
    CHECK(data[CROUTON_STOCK] == 4 && data[SALAD_STOCK] == 1);
    reject(data, BBDF_SIZE - 1);
    reject(data, BBDF_SIZE + 1);
    reject_field(data, BBDF_SIZE, EXTRA_QUEST_BITS, 32);
    reject_field(data, BBDF_SIZE, EXTRA_QUEST_BITS, 29);
    reject_field(data, BBDF_SIZE, FIRST_LESSON, 31);
    reject_field(data, BBDF_SIZE, SECOND_LESSON, 93);
    reject_field(data, BBDF_SIZE, CROUTON_COUNT, UINT32_MAX);
    reject_field(data, BBDF_SIZE, SALAD_COUNT, 0);
    reject_field(data, BBDF_SIZE, CROUTON_STOCK, UINT32_MAX);
    reject_field(data, BBDF_SIZE, SALAD_STOCK, UINT32_MAX);
    data[SALAD_STOCK] ^= 1;
    reject(data, BBDF_SIZE); // stale checksum
}

static void check_finds_save(FirstDay day)
{
    unsigned char data[BBE3_SIZE + 1] = {0};
    Town town;
    CHECK(day_town(&day,&town));
    CHECK(!day_finds_step(&day,&town,1));
    roundtrip(&day);
    read_save(data,BBE3_SIZE,"BBE3");
    reject_field(data,BBE3_SIZE,FIND_SEED,0);
    reject_field(data,BBE3_SIZE,CHEST_TIMER,129600*SIM_HZ+1);
    reject_field(data,BBE3_SIZE,WOOD_TIMER,20*SIM_HZ+1);
    reject_field(data,BBE3_SIZE,WOOD_AMOUNT,4);
    CHECK(day_finds_step(&day,&town,INT_MAX) == 3);
    roundtrip(&day);
    read_save(data,BBE3_SIZE,"BBE3");
    reject(data,BBE3_SIZE-1);
    reject(data,BBE3_SIZE+1);
    reject_field(data,BBE3_SIZE,WOOD_STOCK,3);
    reject_field(data,BBE3_SIZE,CHEST_TIMER,1);
    reject_field(data,BBE3_SIZE,CHEST_TILE,0);
    reject_field(data,BBE3_SIZE,CHEST_TILE,day.finds.item[FIND_WOOD].tile);
    reject_field(data,BBE3_SIZE,CHEST_TILE,1+day.opening[0].x+TOWN_SIZE*day.opening[0].y);
    reject_field(data,BBE3_SIZE,CHEST_XP,12);
    reject_field(data,BBE3_SIZE,CHEST_JELLY,7);
    reject_field(data,BBE3_SIZE,WOOD_TILE,TOWN_SIZE*TOWN_SIZE+1);
    reject_field(data,BBE3_SIZE,WOOD_AMOUNT,1);
    CHECK(day_find_claim(&day,FIND_CHEST,NULL) && day_find_claim(&day,FIND_WOOD,NULL));
    roundtrip(&day);
    CHECK(day.finds.driftwood == 4 && !day_find_claim(&day,FIND_WOOD,NULL));
    read_save(data,BBE3_SIZE,"BBE3");
    reject_field(data,BBE3_SIZE,WOOD_TIMER,7200*SIM_HZ+1);
    reject_field(data,BBE3_SIZE,WOOD_STOCK,UINT32_MAX);
}

static void check_outing_save(FirstDay day)
{
    unsigned char data[BBE2_SIZE + 1] = {0};
    day.visits[PATRICK] = day.visits[SPONGEBOB] = 0;
    CHECK(day_outing_start(&day, MOVIE_NIGHT));
    CHECK(day_outing_enter(&day, SPONGEBOB));
    roundtrip(&day);
    read_save(data, BBE2_SIZE, "BBE2");
    CHECK(data[OUTING_INSIDE] == 1 << SPONGEBOB && !day.daily.date);
    reject(data, BBE2_SIZE - 1);
    reject(data, BBE2_SIZE + 1);
    reject_field(data, BBE2_SIZE, OUTING_KIND, OUTING_COUNT);
    reject_field(data, BBE2_SIZE, OUTING_INSIDE, 1 << DAVE);
    CHECK(saved_field(data, OUTING_TICKS) == 2 * HOUR_TICKS);
    reject_field(data, BBE2_SIZE, OUTING_TICKS, 2 * HOUR_TICKS - 1); // Still waiting for Patrick.
    reject_field(data, BBE2_SIZE, OUTING_TICKS, 0);
    reject_field(data, BBE2_SIZE, OUTING_TICKS, 2 * HOUR_TICKS + 1);
    reject_field(data, BBE2_SIZE, MOVIE_NIGHT_COOLDOWN, 1);
    reject_field(data, BBE2_SIZE, DAILY_STEP, 1);
    CHECK(day_outing_enter(&day, PATRICK));
    CHECK(!work_step(&day, 1));
    roundtrip(&day);
    read_save(data, BBE2_SIZE, "BBE2");
    CHECK(saved_field(data, OUTING_TICKS) == 2 * HOUR_TICKS - 3);
    day_step(&day, MOVIE_TICKS);
    CHECK(day_outing_claim(&day, MOVIE_NIGHT, NULL));
    roundtrip(&day);
    read_save(data, BBE2_SIZE, "BBE2");
    reject_field(data, BBE2_SIZE, MOVIE_NIGHT_DONE, 0);
    reject_field(data, BBE2_SIZE, MOVIE_NIGHT_COOLDOWN, ACTIVITY_COOLDOWN_TICKS + 1);
    memset(data + OUTING_KIND, 0, BBE2_SIZE - OUTING_KIND - 4);
    sign_save(data, BBE2_SIZE);
    reject(data, BBE2_SIZE); // Empty extension.

    Town town;
    CHECK(day_town(&day, &town) && day_build(&day, &town, (Object){ROCKET,31,5}));
    day.visits[PATRICK] = day.visits[SPONGEBOB] = 0;
    CHECK(day_outing_start(&day, MARS_TRIP));
    roundtrip(&day);
    read_save(data, BBE2_SIZE, "BBE2");
    CHECK(saved_field(data, OUTING_TICKS) == HOUR_TICKS);
    reject_field(data, BBE2_SIZE, OUTING_TICKS, HOUR_TICKS - 1); // Both still walking.
    CHECK(day_outing_enter(&day, PATRICK) && day_outing_enter(&day, SPONGEBOB));
    roundtrip(&day);
    read_save(data, BBE2_SIZE, "BBE2");
    reject_field(data, BBE2_SIZE, OUTING_TICKS, HOUR_TICKS + 1);
    set_field(data, OUTING_TICKS, HOUR_TICKS / 2 + 1);
    sign_save(data, BBE2_SIZE);
    write_bytes(data, BBE2_SIZE);
    CHECK(day_load(&day, PATH_NAME) && day.outing.ticks == MARS_TICKS / 2 + 1);
    roundtrip(&day);
}

// An earlier format must never silently discard progress for an absent resident.
static void check_absent_resident(FirstDay *day, int who, int *rent)
{
    int *defaults[] = {rent, &day->wishes[who].food, &day->wishes[who].wait,
                       &day->wishes[who].served, &day->wish_age[who], &day->visits[who],
                       &day->work[who].phase, &day->work[who].ticks, &day->work_done[who],
                       &day->cooldown[who], &day->shake_window[who], &day->fur_ticks[who]};
    for (size_t i = 0; i < sizeof defaults / sizeof defaults[0]; ++i) {
        int saved = *defaults[i];
        *defaults[i] = 1;
        CHECK(!day_save(day, PATH_NAME));
        *defaults[i] = saved;
    }
}

static void check_gene(FirstDay day)
{
    unsigned char data[BBEC_SIZE + 1] = {0};
    CHECK(day_built(&day, CINEMA_LOT) && !day_present(&day, GENE));
    CHECK(!day.gene_joined && day.gene_rent == GENE_RENT_TICKS && day.wishes[GENE].food == TOAST);
    check_absent_resident(&day, GENE, &day.gene_rent);
    read_save(data, BBDG_SIZE, "BBDG");
    CHECK(day_load(&day, PATH_NAME) && day_welcome_gene(&day));
    roundtrip(&day);
    read_save(data, BBEC_SIZE, "BBEC");
    CHECK(day_present(&day, GENE) && !day_welcome_gene(&day));
    CHECK(data[GENE_JOINED] == 1 && saved_field(data, GENE_RENT) == 8 * HOUR_TICKS);
    CHECK(data[GENE_FOOD] == TOAST && !data[GENE_JOB] && data[ANCHOR_ORIGIN] == 255);
    reject(data, BBEC_SIZE - 1);
    reject(data, BBEC_SIZE + 1);
    reject_field(data, BBEC_SIZE, GENE_JOINED, 0); // Otherwise valid empty extension.
    reject_field(data, BBEC_SIZE, GENE_JOINED, 2);
    reject_field(data, BBEC_SIZE, CONSTRUCTION + 4 * CINEMA_LOT, 1);
    reject_field(data, BBEC_SIZE, GENE_RENT, UINT32_MAX);
    reject_field(data, BBEC_SIZE, GENE_RENT, GENE_RENT_TICKS + 1);
    reject_field(data, BBEC_SIZE, GENE_FOOD, BURGER);
    reject_field(data, BBEC_SIZE, GENE_FOOD + 4, 1);
    reject_field(data, BBEC_SIZE, GENE_FOOD + 8, UINT32_MAX);
    reject_field(data, BBEC_SIZE, GENE_AGE, WISH_TICKS);
    reject_field(data, BBEC_SIZE, GENE_VISIT, VISIT_TICKS + 1);
    reject_field(data, BBEC_SIZE, GENE_VISIT, UINT32_MAX - TRIP_LIMIT);
    reject_field(data, BBEC_SIZE, GENE_JOB + 4, 1);
    reject_field(data, BBEC_SIZE, GENE_JOB + 8, UINT32_MAX);
    reject_field(data, BBEC_SIZE, GENE_JOB + 12, 1);
    data[GENE_AGE] = 1;
    reject(data, BBEC_SIZE); // Valid age, stale checksum.
    data[GENE_AGE] = 0;
    memset(data + CINEMA_ORIGIN, 255, 8);
    sign_save(data, BBEC_SIZE);
    reject(data, BBEC_SIZE); // No cinema.

    day.wish_age[GENE] = WISH_TICKS - 1;
    CHECK(day_work_start(&day, GENE));
    day.work[GENE].ticks = TRIP_LIMIT - 1;
    day.saved_at = 10000;
    roundtrip(&day);
    read_save(data, BBEC_SIZE, "BBEC");
    CHECK(data[GENE_JOB] == WORK_GOING && saved_field(data, GENE_JOB + 4) == TRIP_LIMIT - 1);
    CHECK(saved_field(data, GENE_AGE) == WISH_TICKS - 1);
    reject_field(data, BBEC_SIZE, GENE_JOB + 4, TRIP_LIMIT);
    CHECK(day_work_enter(&day, GENE));
    roundtrip(&day);
    read_save(data, BBEC_SIZE, "BBEC");
    CHECK(data[GENE_JOB] == WORK_INSIDE && saved_field(data, GENE_JOB + 4) == HOUR_TICKS);
    reject_field(data, BBEC_SIZE, GENE_JOB, WORK_OUTSIDE);
    reject_field(data, BBEC_SIZE, GENE_JOB + 4, 0);
    reject_field(data, BBEC_SIZE, GENE_JOB + 4, GENE_JOB_TICKS + 1);
    reject_field(data, BBEC_SIZE, GENE_VISIT, 1);
    CHECK(!day_elapsed(&day, day.saved_at + GENE_JOB_TICKS - 1));
    roundtrip(&day);
    read_save(data, BBEC_SIZE, "BBEC");
    CHECK(saved_field(data, GENE_JOB + 4) == 1 && day.work[GENE].ticks == 1);
    CHECK(!day_elapsed(&day, day.saved_at + 1));
    roundtrip(&day);
    CHECK(day.work[GENE].phase == WORK_READY && day_work_claim(&day, GENE, NULL));
    ++day.kitchen.stock[TOAST];
    CHECK(day_deliver(&day, GENE, 0, NULL));
    roundtrip(&day);
    read_save(data, BBEC_SIZE, "BBEC");
    CHECK(!day_work_claim(&day, GENE, NULL) && day.gene_rent == 7 * HOUR_TICKS);
    CHECK(saved_field(data, GENE_FOOD + 4) > 0 && data[GENE_FOOD + 8] == 1);
    CHECK(data[GENE_JOB + 8] == 1 && saved_field(data, GENE_JOB + 12) == ACTIVITY_COOLDOWN_TICKS);
    reject_field(data, BBEC_SIZE, GENE_JOB, WORK_READY);
    reject_field(data, BBEC_SIZE, GENE_JOB + 8, 0);
    reject_field(data, BBEC_SIZE, GENE_JOB + 12, ACTIVITY_COOLDOWN_TICKS + 1);
    FirstDay invalid = day;
    invalid.shake_window[GENE] = 1;
    CHECK(!day_save(&invalid, PATH_NAME));
    invalid = day;
    invalid.fur_ticks[GENE] = 1;
    CHECK(!day_save(&invalid, PATH_NAME));

    CHECK(!day_elapsed(&day, day.saved_at + day.gene_rent));
    CHECK(!day.gene_rent && day.visits[GENE] == -1 && !day.cooldown[GENE]);
    day.visits[GENE] = -TRIP_LIMIT;
    roundtrip(&day);
    day.visits[GENE] = VISIT_TICKS;
    CHECK(day_take_rent(&day, GENE));
    roundtrip(&day);
    CHECK(day.gene_rent == GENE_RENT_TICKS && !day_take_rent(&day, GENE));
}

static void check_man_ray(FirstDay day)
{
    unsigned char data[BBED_SIZE + 1] = {0};
    Town town;
    int population = day_population(&day);
    int xp = passport_xp(18);
    day.kitchen.xp = xp;
    day.kitchen.coins = 12000;
    day.saved_at = INT64_C(0x123456789);
    roundtrip(&day);
    CHECK(!day_placed(&day, JAIL_LOT) && !day_present(&day, MAN_RAY));
    CHECK(day.man_ray_rent == 24 * HOUR_TICKS && day.wishes[MAN_RAY].food == BURGER);
    check_absent_resident(&day, MAN_RAY, &day.man_ray_rent);
    read_save(data, BBDT_SIZE, "BBDT"); // Eligibility alone adds no fields.

    CHECK(day_town(&day, &town) && day_begin_build(&day, &town, (Object){JAIL,9,9}, 0));
    CHECK(!day.kitchen.coins && day.construction[JAIL_LOT] == 600 * SIM_HZ);
    CHECK(!day_build_step(&day, 17));
    roundtrip(&day);
    read_save(data, BBED_SIZE, "BBED");
    CHECK(data[ANCHOR_ORIGIN] == 255 && !data[GENE_JOINED]);
    CHECK(data[JAIL_ORIGIN] == 9 && data[JAIL_ORIGIN + 4] == 9 && !data[JAIL_FLIP]);
    CHECK(saved_field(data, JAIL_BUILD) == 600 * SIM_HZ - 17);
    CHECK(saved_field(data, MAN_RAY_RENT) == 24 * HOUR_TICKS && data[MAN_RAY_FOOD] == BURGER);
    CHECK(day_population(&day) == population && day_rent_left(&day, MAN_RAY) == -1);
    reject(data, BBED_SIZE - 1);
    reject(data, BBED_SIZE + 1);
    reject_field(data, BBED_SIZE, 8, xp - 1);
    reject_field(data, BBED_SIZE, CONSTRUCTION + 4 * BAKERY_LOT, 1);
    reject_field(data, BBED_SIZE, JAIL_ORIGIN, TOWN_SIZE);
    reject_field(data, BBED_SIZE, JAIL_ORIGIN + 4, UINT32_MAX);
    reject_field(data, BBED_SIZE, JAIL_FLIP, 2);
    reject_field(data, BBED_SIZE, JAIL_FLIP, UINT32_MAX);
    reject_field(data, BBED_SIZE, JAIL_BUILD, 600 * SIM_HZ + 1);
    reject_field(data, BBED_SIZE, MAN_RAY_RENT, 0);
    reject_field(data, BBED_SIZE, MAN_RAY_FOOD, TOAST);
    reject_field(data, BBED_SIZE, MAN_RAY_AGE, 1);
    reject_field(data, BBED_SIZE, MAN_RAY_VISIT, UINT32_MAX);
    reject_field(data, BBED_SIZE, MAN_RAY_JOB, WORK_READY);
    reject_field(data, BBED_SIZE, MAN_RAY_JOB + 8, 1);
    memset(data + JAIL_ORIGIN, 255, 8);
    set_field(data, JAIL_BUILD, 0);
    sign_save(data, BBED_SIZE);
    reject(data, BBED_SIZE); // Otherwise valid town without the Jail.

    int jail = day_lot_index(&day, JAIL_LOT);
    for (int facing = 1; facing <= 3; ++facing) {
        CHECK(day_move_facing(&day, &town, jail, (Cell){23,21}, facing));
        roundtrip(&day);
        read_save(data, BBED_SIZE, "BBED");
        CHECK(data[JAIL_ORIGIN] == 23 && data[JAIL_ORIGIN + 4] == 21);
        CHECK(data[JAIL_FLIP] == (facing & 1) && data[LOT_BACKS + 6] == ((facing & 2) ? 8 : 0));
        CHECK(day_town(&day, &town) && town.flipped[jail] == facing);
        CHECK(day.construction[JAIL_LOT] == 600 * SIM_HZ - 17);
    }
    int64_t now = day.saved_at + day.construction[JAIL_LOT] + 23;
    CHECK(day_elapsed(&day, now) == (UINT64_C(1) << JAIL_LOT));
    roundtrip(&day);
    CHECK(!day_elapsed(&day, now) && day.kitchen.xp == xp + 10 && day_population(&day) == population + 1);
    CHECK(day_hungry(&day, MAN_RAY) && day.wishes[MAN_RAY].food == BURGER);
    CHECK(day.man_ray_rent == MAN_RAY_RENT_TICKS - 23);
    read_save(data, BBED_SIZE, "BBED");
    reject_field(data, BBED_SIZE, MAN_RAY_RENT, MAN_RAY_RENT_TICKS + 1);
    reject_field(data, BBED_SIZE, MAN_RAY_RENT, UINT32_MAX);
    reject_field(data, BBED_SIZE, MAN_RAY_FOOD, SALAD);
    reject_field(data, BBED_SIZE, MAN_RAY_FOOD + 4, 1);
    reject_field(data, BBED_SIZE, MAN_RAY_FOOD + 8, UINT32_MAX);
    reject_field(data, BBED_SIZE, MAN_RAY_AGE, WISH_TICKS);
    reject_field(data, BBED_SIZE, MAN_RAY_VISIT, VISIT_TICKS + 1);
    reject_field(data, BBED_SIZE, MAN_RAY_VISIT, UINT32_MAX - TRIP_LIMIT);
    reject_field(data, BBED_SIZE, MAN_RAY_JOB + 4, 1);
    reject_field(data, BBED_SIZE, MAN_RAY_JOB + 8, UINT32_MAX);
    reject_field(data, BBED_SIZE, MAN_RAY_JOB + 12, 1);
    data[MAN_RAY_AGE] = 1;
    reject(data, BBED_SIZE); // Valid age, stale checksum.

    day_wish_step(&day, 37);
    CHECK(day_work_start(&day, MAN_RAY));
    day.work[MAN_RAY].ticks = TRIP_LIMIT - 1;
    roundtrip(&day);
    read_save(data, BBED_SIZE, "BBED");
    CHECK(data[MAN_RAY_AGE] == 37 && data[MAN_RAY_JOB] == WORK_GOING);
    CHECK(saved_field(data, MAN_RAY_JOB + 4) == TRIP_LIMIT - 1);
    reject_field(data, BBED_SIZE, MAN_RAY_JOB + 4, TRIP_LIMIT);
    CHECK(day_work_enter(&day, MAN_RAY));
    roundtrip(&day);
    read_save(data, BBED_SIZE, "BBED");
    CHECK(data[MAN_RAY_JOB] == WORK_INSIDE && saved_field(data, MAN_RAY_JOB + 4) == HOUR_TICKS);
    reject_field(data, BBED_SIZE, MAN_RAY_JOB, WORK_OUTSIDE);
    reject_field(data, BBED_SIZE, MAN_RAY_JOB + 4, 0);
    reject_field(data, BBED_SIZE, MAN_RAY_JOB + 4, MAN_RAY_JOB_TICKS + 1);
    reject_field(data, BBED_SIZE, MAN_RAY_VISIT, 1);
    CHECK(!day_elapsed(&day, day.saved_at + MAN_RAY_JOB_TICKS - 1));
    roundtrip(&day);
    read_save(data, BBED_SIZE, "BBED");
    CHECK(saved_field(data, MAN_RAY_JOB + 4) == 1 && day.work[MAN_RAY].ticks == 1);
    CHECK(!day_elapsed(&day, day.saved_at + 1));
    roundtrip(&day);
    CHECK(day.work[MAN_RAY].phase == WORK_READY && day_work_claim(&day, MAN_RAY, NULL));
    ++day.kitchen.stock[BURGER];
    CHECK(day_deliver(&day, MAN_RAY, 0, NULL));
    roundtrip(&day);
    read_save(data, BBED_SIZE, "BBED");
    CHECK(!day_work_claim(&day, MAN_RAY, NULL) && day.man_ray_rent == 23 * HOUR_TICKS - 23);
    CHECK(saved_field(data, MAN_RAY_FOOD + 4) > 0 && data[MAN_RAY_FOOD + 8] == 1);
    CHECK(data[MAN_RAY_JOB + 8] == 1 && saved_field(data, MAN_RAY_JOB + 12) == ACTIVITY_COOLDOWN_TICKS);
    reject_field(data, BBED_SIZE, MAN_RAY_JOB, WORK_READY);
    reject_field(data, BBED_SIZE, MAN_RAY_JOB + 8, 0);
    reject_field(data, BBED_SIZE, MAN_RAY_JOB + 12, ACTIVITY_COOLDOWN_TICKS + 1);
    CHECK(!day_elapsed(&day, day.saved_at + ACTIVITY_COOLDOWN_TICKS - 1));
    roundtrip(&day);
    CHECK(day.cooldown[MAN_RAY] == 1 && !day_work_start(&day, MAN_RAY));
    CHECK(!day_elapsed(&day, day.saved_at + day.man_ray_rent));
    CHECK(!day.man_ray_rent && day.visits[MAN_RAY] == -1 && !day.cooldown[MAN_RAY]);
    day.visits[MAN_RAY] = -TRIP_LIMIT;
    roundtrip(&day);
    day.visits[MAN_RAY] = VISIT_TICKS;
    CHECK(day_take_rent(&day, MAN_RAY));
    roundtrip(&day);
    CHECK(day.man_ray_rent == MAN_RAY_RENT_TICKS && !day_take_rent(&day, MAN_RAY));
}

static void check_jail_legacy(FirstDay day)
{
    unsigned char legacy[BBEC_SIZE], data[BBED_SIZE];
    size_t size = day.gene_joined ? BBEC_SIZE : BBEA_SIZE;
    const char *magic = day.gene_joined ? "BBEC" : "BBEB";
    Town town;
    day.saved_at = INT64_C(0x123456789);
    day.saved_fast = true;
    CHECK(passport_claim(&day, 11, NULL));
    roundtrip(&day);
    read_save(legacy, size, magic);
    reject_field(legacy, size, LOT_BACKS + 4, saved_field(legacy, LOT_BACKS + 4) | (1u << (JAIL_LOT - 32)));
    reject_field(legacy, size, BUILDER, JAIL_LOT + 1);
    reject_field(legacy, size, BUILDER, UINT32_MAX - JAIL_LOT);
    reject_field(legacy, size, MOMENTS_OFFSET, 1u << MAN_RAY);
    FirstDay old = day;
    CHECK(day_town(&day, &town) && day_begin_build(&day, &town, (Object){JAIL,31,5}, 1));
    roundtrip(&day);
    read_save(data, sizeof data, "BBED");
    // Only the header and purchase price change in the earlier payload.
    CHECK(!memcmp(data + 8, legacy + 8, size - 12));
    CHECK(!day.cooldown[MAN_RAY] && data[ANCHOR_FLIP] == 1 && data[JAIL_FLIP] == 1);
    CHECK(day_send_builder(&day, JAIL_LOT));
    roundtrip(&day);
    CHECK(day.builder == -52);
    day.builder = 52;
    CHECK(!day_build_step(&day, 7));
    roundtrip(&day);
    CHECK(day.builder == 52 && day.construction[JAIL_LOT] == 600 * SIM_HZ - 14);
    CHECK(day_build_step(&day, MAX_BUILD_TICKS) == (UINT64_C(1) << JAIL_LOT));
    CHECK(day_work_start(&day, MAN_RAY) && day_work_enter(&day, MAN_RAY));
    CHECK(day_move_facing(&day, &town, day_lot_index(&day, JAIL_LOT), day.lots[JAIL_LOT], 2));
    roundtrip(&day);
    read_save(data, sizeof data, "BBED");
    CHECK(data[LOT_BACKS + 6] == 12 && data[ANCHOR_FLIP] && !data[JAIL_FLIP]); // Rear bits 50 and 51.
    CHECK(saved_field(data, MAN_RAY_JOB + 4) == HOUR_TICKS);
    for (int i = 0; i < 7; ++i) CHECK(data[COOLDOWN_OFFSET + 4 * (8+i)] == 31 + i);
    write_bytes(legacy, size);
    CHECK(day_load(&day, PATH_NAME));
    check_same(&old, &day);
    CHECK(!day_placed(&day, JAIL_LOT) && !day_present(&day, MAN_RAY));
    CHECK(day.man_ray_rent == MAN_RAY_RENT_TICKS && day.work[MAN_RAY].phase == WORK_IDLE);
    roundtrip(&day);
    read_save(data, size, magic);
    CHECK(!memcmp(data, legacy, size));
}

static void check_gene_legacy(FirstDay day)
{
    unsigned char legacy[BBEA_SIZE], data[BBEC_SIZE];
    Town town;
    CHECK(day_town(&day, &town) && day_build_facing(&day, &town, (Object){ANCHOR_HOME,29,10}, 3));
    day.pearl_line = 0;
    day.visits[DAVE] = 0;
    CHECK(day_movie_start(&day) && day_work_enter(&day, DAVE));
    CHECK(day_allowance_start(&day) && day_work_enter(&day, PEARL) && day_work_enter(&day, KRABS));
    CHECK(!work_step(&day, 17));
    day.work_done[SANDY] = 1;
    day.fishing_done = 6;
    for (int i = 0; i < 7; ++i) day.cooldown[COOLDOWN_SPAR + i] = 31 + i;
    day.moments = (1 << PATRICK) | (1 << (PATRICK + MOMENT_BONUS_SHIFT));
    roundtrip(&day);
    read_save(legacy, sizeof legacy, "BBEB");
    CHECK(!day.gene_joined && day.gene_rent == GENE_RENT_TICKS && !day.cooldown[GENE]);
    reject_field(legacy, sizeof legacy, MOMENTS_OFFSET, 1u << GENE);
    check_jail_legacy(day);
    FirstDay old = day;
    CHECK(day_welcome_gene(&day) && day_work_start(&day, GENE) && day_work_enter(&day, GENE));
    roundtrip(&day);
    read_save(data, sizeof data, "BBEC");
    // The welcome grants XP. All earlier fields after the balances stay byte-identical.
    CHECK(!memcmp(data + 12, legacy + 12, GENE_JOINED - 12));
    CHECK(saved_field(data, DAVE_JOB + 4) == 2 * HOUR_TICKS - 46);
    CHECK(saved_field(data, PEARL_JOB + 4) == 4 * HOUR_TICKS - 68);
    CHECK(saved_field(data, GENE_JOB + 4) == HOUR_TICKS && !day.cooldown[GENE]);
    for (int i = 0; i < 7; ++i) CHECK(data[COOLDOWN_OFFSET + 4 * (8+i)] == 31 + i);
    check_jail_legacy(day);
    write_bytes(legacy, sizeof legacy);
    CHECK(day_load(&day, PATH_NAME));
    check_same(&old, &day);
    roundtrip(&day);
    read_save(data, sizeof legacy, "BBEB");
    CHECK(!memcmp(data, legacy, sizeof legacy));
}

static void check_cinema(FirstDay day)
{
    unsigned char data[BBDG_SIZE + 1] = {0};
    Town town;
    CHECK(day_town(&day, &town));
    int coins = day.kitchen.coins;
    CHECK(day_build(&day, &town, (Object){CINEMA,27,5}));
    CHECK(day.kitchen.coins == coins - 1600);
    roundtrip_arrivals(&day);
    read_save(data, BBDG_SIZE, "BBDG");
    CHECK(data[CINEMA_ORIGIN] == 27 && data[CINEMA_ORIGIN + 4] == 5);
    CHECK(data[CHUM_ORIGIN] == 255 && data[PLANKTON_FOOD] == TOAST);
    check_gene(day);
    check_gene_legacy(day);
    reject(data, BBDG_SIZE - 1);
    reject(data, BBDG_SIZE + 1);
    reject_field(data, BBDG_SIZE, CINEMA_ORIGIN, TOWN_SIZE);
    reject_field(data, BBDG_SIZE, PLANKTON_FOOD + 8, 1);
    reject_field(data, BBDG_SIZE, MOVIE_FLAG, 1); // idle Dave
    memset(data + CINEMA_ORIGIN, 255, 8);
    sign_save(data, BBDG_SIZE);
    reject(data, BBDG_SIZE); // redundant extension

    check_outing_save(day);
    check_finds_save(day);
    day.visits[DAVE] = 0;
    CHECK(day_movie_start(&day));
    roundtrip_arrivals(&day);
    CHECK(day.movie && day.work[DAVE].phase == WORK_GOING);
    CHECK(day_work_enter(&day, DAVE));
    day_step(&day, 17);
    roundtrip_arrivals(&day);
    CHECK(day.work[DAVE].ticks == MOVIE_TICKS - 17);
    read_save(data, BBDG_SIZE, "BBDG");
    CHECK(data[DAVE_JOB] == WORK_INSIDE && data[MOVIE_FLAG] == 1);
    reject_field(data, BBDG_SIZE, MOVIE_FLAG, 0);
    reject_field(data, BBDG_SIZE, MOVIE_FLAG, 2);
    CHECK(saved_field(data, DAVE_JOB + 4) == 2 * HOUR_TICKS - 46);
    reject_field(data, BBDG_SIZE, DAVE_JOB + 4, 2 * HOUR_TICKS + 1);
    day_step(&day, day.work[DAVE].ticks);
    roundtrip_arrivals(&day);
    CHECK(day.movie && day.work[DAVE].phase == WORK_READY);
    CHECK(day_work_claim(&day, DAVE, NULL));
    roundtrip_arrivals(&day);
    CHECK(!day.movie && day.movie_done == 1 && day.movie_cooldown == ACTIVITY_COOLDOWN_TICKS);
    CHECK(!day.work_done[DAVE] && !day.cooldown[DAVE] && !day_work_claim(&day, DAVE, NULL));
    read_save(data, BBDG_SIZE, "BBDG");
    CHECK(data[MOVIE_DONE] == 1 && data[MOVIE_COOLDOWN] == (ACTIVITY_COOLDOWN_TICKS & 255));
    reject_field(data, BBDG_SIZE, MOVIE_DONE, 0);
    reject_field(data, BBDG_SIZE, MOVIE_COOLDOWN, ACTIVITY_COOLDOWN_TICKS + 1);
    day_step(&day, ACTIVITY_COOLDOWN_TICKS);
    roundtrip_arrivals(&day);
    CHECK(!day.movie_cooldown && day.movie_done == 1);
}

static void check_lab(FirstDay day)
{
    unsigned char data[BBDN_SIZE + 1] = {0};
    CHECK(day_lab_start(&day));
    work_step(&day, 17);
    roundtrip_arrivals(&day);
    read_save(data, BBDN_SIZE, "BBDN");
    CHECK(day.lab_ticks == LAB_TICKS - 17 && data[MILL_ORIGIN] == 255);
    CHECK(!day.larry_met && !day_placed(&day, SCHOOL_LOT));
    reject(data, BBDN_SIZE - 1);
    reject(data, BBDN_SIZE + 1);
    reject_field(data, BBDN_SIZE, LAB_JOB, 0); // redundant extension
    reject_field(data, BBDN_SIZE, LAB_JOB, UINT32_MAX - 1);
    CHECK(saved_field(data, LAB_JOB) == HOUR_TICKS / 2 - 34);
    reject_field(data, BBDN_SIZE, LAB_JOB, HOUR_TICKS / 2 + 1);
    reject_field(data, BBDN_SIZE, ROBOT_PARTS, 1);
    reject_field(data, BBDN_SIZE, MILL_FLIP, 1);
    reject_field(data, BBDN_SIZE, CHUM_STOCK, 1);
    reject_field(data, BBDN_SIZE, CHUM_TIERS, 1);
    reject_field(data, BBDN_SIZE, CHUM_BOOSTS + 4, 1);
    data[LAB_JOB] ^= 1;
    reject(data, BBDN_SIZE);

    CHECK(work_step(&day, day.lab_ticks));
    roundtrip_arrivals(&day);
    read_save(data, BBDN_SIZE, "BBDN");
    CHECK(day.lab_ticks == -1 && data[LAB_JOB] == 255 && data[LAB_JOB + 3] == 255);
    CHECK(day_lab_claim(&day, NULL));
    roundtrip_arrivals(&day);
    CHECK(!day_lab_claim(&day, NULL) && day.robot_parts == 1 && day.lab_done == 1);
    read_save(data, BBDN_SIZE, "BBDN");
    reject_field(data, BBDN_SIZE, LAB_DONE, 0);
    reject_field(data, BBDN_SIZE, LAB_COOLDOWN, ACTIVITY_COOLDOWN_TICKS + 1);
    reject_field(data, BBDN_SIZE, ROBOT_PARTS, PARTS_LIMIT + 1);
    CHECK(day_lab_sell(&day));
    day_step(&day, ACTIVITY_COOLDOWN_TICKS);
    roundtrip_arrivals(&day);
    read_save(data, BBDN_SIZE, "BBDN"); // history alone
    CHECK(!day.lab_cooldown && !day.robot_parts && !day_lab_sell(&day));
    Town town;
    CHECK(day_town(&day, &town));
    CHECK(day_move_facing(&day, &town, town.count-1, (Cell){22,33}, true));
    roundtrip_arrivals(&day);
    unsigned char lights[BBDO_SIZE];
    read_save(lights, sizeof lights, "BBDO");
    CHECK(day.lab_done == 1 && day.light_flips == (1u << (LIGHT_LIMIT-1)));
    reject_field(lights, sizeof lights, LIGHT_FLIPS, 1u << LIGHT_LIMIT);
}

static void check_bonus_jobs(FirstDay day)
{
    unsigned char data[BBDS_SIZE], legacy[BBDR_SIZE];
    read_save(legacy, sizeof legacy, "BBDR");
    const int foods[] = {BUN, APPLE, APPLE_JUICE, CHUM_PATTY, PATTY};
    FirstDay old = day;
    for (int i = 0; i < LEVEL_JOB_COUNT; ++i)
        day.kitchen.jobs[38+i] = (Job){foods[i], i};
    roundtrip(&day);
    read_save(data, sizeof data, "BBDS");
    CHECK(!memcmp(data + 4, legacy + 4, MARKET_ROUND - 4));
    for (int i = 0; i < LEVEL_JOB_COUNT; ++i) {
        CHECK(data[BONUS_JOBS + 8*i] == foods[i]);
        CHECK(data[BONUS_JOBS + 8*i + 4] == i);
    }
    reject_field(data, sizeof data, BONUS_JOBS, APPLE);
    reject_field(data, sizeof data, BONUS_JOBS + 4, UINT32_MAX);
    reject_field(data, sizeof data, BONUS_JOBS + 36, INT_MAX);

    // Loading a legacy save over an active town clears every appended field.
    day.market.elapsed = 12;
    write_bytes(legacy, sizeof legacy);
    CHECK(day_load(&day, PATH_NAME));
    check_same(&old, &day);
    for (int i = 38; i < JOB_COUNT; ++i)
        CHECK(day.kitchen.jobs[i].food == -1 && !day.kitchen.jobs[i].ticks);
    day.kitchen.jobs[38] = (Job){BUN, 0}; // Ready alone still needs BBDS.
    roundtrip(&day);
    read_save(data, sizeof data, "BBDS");
    reject_field(data, sizeof data, BONUS_JOBS, UINT32_MAX); // redundant extension
}

static void check_workshop(FirstDay day)
{
    unsigned char data[BBDR_SIZE + 1] = {0};
    if (day.lab_ticks > 0) CHECK(work_step(&day, day.lab_ticks));
    CHECK(day_lab_claim(&day, NULL));
    CHECK(day_work_start(&day, PLANKTON) && day_work_enter(&day, PLANKTON));
    CHECK(work_step(&day, DRUM_TICKS) && day_work_claim(&day, PLANKTON, NULL));
    roundtrip_arrivals(&day);
    read_save(data, BBDN_SIZE, "BBDN"); // unlocked but absent
    CHECK(day.workshop_rent == WORKSHOP_RENT_TICKS && !day_placed(&day, WORKSHOP_LOT));

    Town town;
    CHECK(day_town(&day, &town));
    CHECK(day_begin_build(&day, &town, (Object){WORKSHOP,23,5}, 1));
    day_build_step(&day, 7);
    roundtrip_arrivals(&day);
    read_save(data, BBDR_SIZE, "BBDR");
    check_bonus_jobs(day);
    CHECK(day.construction[WORKSHOP_LOT] == build_ticks(WORKSHOP_LOT) - 7);
    CHECK(data[WORKSHOP_ORIGIN] == 23 && data[WORKSHOP_ORIGIN + 4] == 5);
    CHECK(data[WORKSHOP_FLIP] == 1 && !day.lot_backs);
    reject(data, BBDR_SIZE - 1);
    reject(data, BBDR_SIZE + 1);
    reject_field(data, BBDR_SIZE, WORKSHOP_ORIGIN, TOWN_SIZE);
    reject_field(data, BBDR_SIZE, WORKSHOP_FLIP, 2);
    reject_field(data, BBDR_SIZE, WORKSHOP_BUILD, build_ticks(WORKSHOP_LOT) + 1);
    reject_field(data, BBDR_SIZE, WORKSHOP_RENT, WORKSHOP_RENT_TICKS + 1);
    reject_field(data, BBDR_SIZE, BOT_WELCOME, 1); // Still under construction.
    reject_field(data, BBDR_SIZE, CHUM_SERVED, 0);
    memset(data + WORKSHOP_ORIGIN, 255, 8);
    memset(data + WORKSHOP_FLIP, 0, 8);
    sign_save(data, BBDR_SIZE);
    reject(data, BBDR_SIZE); // redundant extension

    int workshop = day_lot_index(&day, WORKSHOP_LOT);
    CHECK(day_move_facing(&day, &town, workshop, day.lots[WORKSHOP_LOT], 3));
    CHECK(day_build_step(&day, MAX_BUILD_TICKS) == (UINT64_C(1) << WORKSHOP_LOT));
    ++day.kitchen.stock[day.wishes[BOT_GREEN].food];
    CHECK(day_deliver(&day, BOT_GREEN, 0, NULL));
    day_step(&day, 17);
    day_wish_step(&day, 17);
    CHECK(day.workshop_rent == WORKSHOP_RENT_TICKS - 17);
    day.visits[BOT_RED] = -TRIP_LIMIT;
    roundtrip_arrivals(&day);
    read_save(data, BBDR_SIZE, "BBDR");
    CHECK(data[WORKSHOP_FLIP] == 1 && data[LOT_BACKS + 4] == 32);
    CHECK(data[GREEN_FOOD + 8] == 1 && data[BLUE_FOOD + 12] == 17);
    CHECK(data[BOT_WELCOME] == 1 && day.workshop_welcome);
    reject_field(data, BBDR_SIZE, BOT_WELCOME, 2);
    reject_field(data, BBDR_SIZE, RED_FOOD, FOOD_COUNT);
    reject_field(data, BBDR_SIZE, GREEN_FOOD + 4, INT_MAX);
    reject_field(data, BBDR_SIZE, BLUE_FOOD + 12, WISH_TICKS);
    reject_field(data, BBDR_SIZE, GREEN_FOOD + 16, 1);
    reject_field(data, BBDR_SIZE, BLUE_FOOD + 16, UINT32_MAX);

    day.visits[BOT_RED] = 0;
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
        CHECK(day_work_start(&day, i));
        work_step(&day, 3);
    }
    roundtrip_arrivals(&day);
    CHECK(day.work[BOT_RED].ticks == BOT_JOB_TICKS - 9);
    read_save(data, BBDR_SIZE, "BBDR");
    CHECK(saved_field(data, RED_FOOD + 24) == 4 * HOUR_TICKS - 36);
    CHECK(saved_field(data, GREEN_FOOD + 24) == 4 * HOUR_TICKS - 24);
    CHECK(saved_field(data, BLUE_FOOD + 24) == 4 * HOUR_TICKS - 12);
    CHECK(work_step(&day, BOT_JOB_TICKS - 6));
    CHECK(day_work_claim(&day, BOT_RED, NULL));
    roundtrip_arrivals(&day);
    read_save(data, BBDR_SIZE, "BBDR");
    CHECK(data[RED_FOOD + 28] == 1 && data[RED_FOOD + 32] == (ACTIVITY_COOLDOWN_TICKS & 255));
    CHECK(data[GREEN_FOOD + 20] == WORK_READY && saved_field(data, BLUE_FOOD + 24) == 12);
    CHECK(!day_work_claim(&day, BOT_RED, NULL));
    reject_field(data, BBDR_SIZE, RED_FOOD + 28, 0);
    reject_field(data, BBDR_SIZE, GREEN_FOOD + 20, WORK_SPAR);
    reject_field(data, BBDR_SIZE, BLUE_FOOD + 24, 4 * HOUR_TICKS + 1);
    reject_field(data, BBDR_SIZE, BLUE_FOOD + 32, 1);
    data[BLUE_FOOD + 24] ^= 1;
    reject(data, BBDR_SIZE);
}

static void check_chuminator(FirstDay day)
{
    unsigned char data[BBDN_SIZE];
    Town town;
    CHECK(day_town(&day, &town));
    CHECK(day_begin_build(&day, &town, (Object){CHUMINATOR,27,5}, true));
    day_build_step(&day, 19);
    roundtrip_arrivals(&day);
    read_save(data, sizeof data, "BBDN");
    CHECK(data[MILL_ORIGIN] == 27 && data[MILL_ORIGIN + 4] == 5 && data[MILL_FLIP] == 1);
    CHECK(day.construction[CHUMINATOR_LOT] == build_ticks(CHUMINATOR_LOT) - 19);
    CHECK(day_town(&day, &town) && town.flipped[day_lot_index(&day, CHUMINATOR_LOT)]);
    CHECK(town.flipped[day_lot_index(&day, CHUM_LOT)]);
    reject_field(data, sizeof data, MILL_ORIGIN, TOWN_SIZE);
    reject_field(data, sizeof data, MILL_FLIP, 2);
    reject_field(data, sizeof data, MILL_BUILD, build_ticks(CHUMINATOR_LOT) + 1);
    reject_field(data, sizeof data, MILL_JOBS, CHUM_CHUNKS);
    CHECK(day_build_step(&day, MAX_BUILD_TICKS) == (UINT64_C(1) << CHUMINATOR_LOT));
    day.upgrades[CHUM_MILL] = 1;
    day.upgrades[CHUM_GRILL] = 2;
    day.boost[CHUM_MILL] = 258;
    day.boost[CHUM_GRILL] = 37;
    day.kitchen.stock[CHUM_CHUNKS] = 3;
    day.kitchen.stock[CHUM_PATTY] = 2;
    ++day.kitchen.stock[BUN];
    CHECK(day_start(&day, 34, CHUM_CHUNKS));
    CHECK(day_start(&day, 35, CHUM_CHUNKS));
    CHECK(day_start(&day, 36, CHUM_PATTY));
    CHECK(day_start(&day, 37, CHUM_BURGER));
    CHECK(day_lab_start(&day));
    day_advance(&day, 1, true);
    day.market = (MarketStock){0};
    FirstDay uninterrupted = day;
    roundtrip_arrivals(&day);
    read_save(data, sizeof data, "BBDN");
    CHECK(data[CHUM_STOCK] == 2 && data[CHUM_STOCK + 4] == 1);
    CHECK(data[MILL_JOBS] == CHUM_CHUNKS && data[MILL_JOBS + 24] == CHUM_BURGER);
    CHECK(data[CHUM_TIERS] == 1 && data[CHUM_TIERS + 4] == 2);
    CHECK(data[CHUM_BOOSTS + 1] == 1 && data[CHUM_BOOSTS + 4] == 36);
    reject_field(data, sizeof data, CHUM_STOCK, UINT32_MAX);
    reject_field(data, sizeof data, MILL_JOBS, CHUM_PATTY);
    reject_field(data, sizeof data, MILL_JOBS + 28, INT_MAX);
    reject_field(data, sizeof data, CHUM_TIERS + 4, UPGRADE_LIMIT + 1);
    reject_field(data, sizeof data, CHUM_BOOSTS, BOOST_MAX_TICKS + 1);
    reject_field(data, sizeof data, CHUM_SERVED, 1);
    int ticks = day.kitchen.jobs[37].ticks;
    day_step(&day, ticks);
    day_step(&uninterrupted, ticks);
    check_same(&day, &uninterrupted);
    CHECK(day_collect(&day, 37) && day.chum_made);
    day.wishes[PLANKTON].food = CHUM_BURGER;
    roundtrip_arrivals(&day);
    read_save(data, sizeof data, "BBDN");
    CHECK(data[CHUM_STOCK + 8] == 1 && data[PLANKTON_FOOD] == CHUM_BURGER);
    reject_field(data, sizeof data, CHUM_MADE, 0);
    CHECK(day_deliver(&day, PLANKTON, 0, NULL));
    roundtrip_arrivals(&day);
    read_save(data, sizeof data, "BBDN");
    CHECK(data[CHUM_MADE] == 1 && data[CHUM_SERVED] == 1);
    reject_field(data, sizeof data, CHUM_MADE, 2);
    reject_field(data, sizeof data, CHUM_SERVED, 2);
    check_workshop(day);
}

static void check_chum(FirstDay day)
{
    unsigned char data[BBDG_SIZE];
    Town town;
    CHECK(day_town(&day, &town));
    CHECK(!day_unlocked(&day, CHUM_LOT));
    day.harvests |= 32;
    int coins = day.kitchen.coins;
    CHECK(day_build_facing(&day, &town, (Object){CHUM_BUCKET,31,5}, true));
    CHECK(day.kitchen.coins == coins - 500);
    roundtrip_arrivals(&day);
    read_save(data, sizeof data, "BBDG");
    CHECK(data[LOT_FLIPS + 3] == 128 && data[CINEMA_ORIGIN] == 255);
    CHECK(data[CHUM_ORIGIN] == 31 && data[CHUM_ORIGIN + 4] == 5);
    CHECK(day_town(&day, &town) && town.flipped[day_lot_index(&day, CHUM_LOT)]);
    CHECK(day.wishes[PLANKTON].food == TOAST && !day.wishes[PLANKTON].served);
    reject_field(data, sizeof data, 176, day.harvests & ~32u);
    reject_field(data, sizeof data, CHUM_ORIGIN, UINT32_MAX);
    reject_field(data, sizeof data, MOVIE_DONE, 1); // no cinema
    reject_field(data, sizeof data, PLANKTON_FOOD, CHUM_BURGER);
    reject_field(data, sizeof data, OVEN_JOB, CHUM_CHUNKS);
    check_lab(day);
    check_chuminator(day);
    ++day.kitchen.stock[TOAST];
    CHECK(day_deliver(&day, PLANKTON, 0, NULL));
    CHECK(day_build_facing(&day, &town, (Object){CINEMA,27,5}, true));
    roundtrip_arrivals(&day);
    read_save(data, sizeof data, "BBDG");
    CHECK(data[LOT_FLIPS + 3] == 192 && data[PLANKTON_FOOD + 8] == 1);
    CHECK(day.wishes[PLANKTON].wait > 0);
    reject_field(data, sizeof data, PLANKTON_FOOD, BURGER);
    reject_field(data, sizeof data, PLANKTON_FOOD, JELLY_PATTY);
    reject_field(data, sizeof data, PLANKTON_FOOD + 4, INT_MAX);
    data[PLANKTON_FOOD + 4] ^= 1;
    reject(data, sizeof data);
    unsigned char latest[BBDK_SIZE];
    day.karen_line = 3;
    roundtrip_arrivals(&day);
    read_save(latest, BBDH_SIZE, "BBDH");
    reject_field(latest, BBDH_SIZE, KAREN_LINE, 0);
    reject_field(latest, BBDH_SIZE, KAREN_LINE, KAREN_LINES+1);
    CHECK(day_work_start(&day,PLANKTON) && day_work_enter(&day,PLANKTON));
    roundtrip_arrivals(&day);
    read_save(latest, BBDI_SIZE, "BBDI");
    reject_field(latest, BBDI_SIZE, KAREN_LINE, UINT32_MAX);
    reject_field(latest, BBDI_SIZE, DRUM_JOB, WORK_INSIDE);
    CHECK(saved_field(latest, DRUM_JOB + 4) == 4 * HOUR_TICKS);
    reject_field(latest, BBDI_SIZE, DRUM_JOB + 4, 4 * HOUR_TICKS + 1);
    reject_field(latest, BBDI_SIZE, DRUM_JOB+12, 1);
    FirstDay timed = day;
    timed.wish_age[KRABS] = 17;
    timed.upgrades[JUICER] = 2;
    roundtrip_arrivals(&timed);
    read_save(latest, BBDJ_SIZE, "BBDJ");
    CHECK(latest[KAREN_LINE] == 3 && latest[DRUM_JOB] == day.work[PLANKTON].phase);
    CHECK(latest[UPGRADES + 4 * JUICER] == 2);
    reject_field(latest, BBDJ_SIZE, DRUM_JOB + 4, 4 * HOUR_TICKS + 1);
    reject_field(latest, BBDJ_SIZE, WISH_AGES + 4 * PLANKTON, 1); // waiting after delivery
    timed.boost[JUICER] = BOOST_MAX_TICKS;
    roundtrip_arrivals(&timed);
    read_save(latest, BBDK_SIZE, "BBDK");
    CHECK(latest[BBDK_SIZE - 8] == (BOOST_MAX_TICKS & 255));
    reject_field(latest, BBDK_SIZE, BOOSTS + 4 * JUICER, 0); // BBDJ still required
    day.karen_line = 0;
    CHECK(work_step(&day,DRUM_TICKS) && day_work_claim(&day,PLANKTON,NULL));
    roundtrip_arrivals(&day);
    read_save(latest, BBDI_SIZE, "BBDI");
    reject_field(latest, BBDI_SIZE, DRUM_JOB+8, 0);
    reject_field(latest, BBDI_SIZE, DRUM_JOB+12, ACTIVITY_COOLDOWN_TICKS+1);
}

static void check_larry(FirstDay day)
{
    unsigned char data[BBDL_SIZE + 1] = {0};
    Town town;
    CHECK(day_town(&day, &town));
    CHECK(day_build(&day, &town, (Object){GOO_SIGN,27,5}));
    roundtrip_arrivals(&day);
    read_save(data, BBDE_SIZE, "BBDE"); // visiting the Lagoon is a separate milestone
    CHECK(!day.larry_met && !day.larry_reward && day.larry_rent == GYM_RENT_TICKS);
    CHECK(day.wishes[LARRY].food == SALAD && !day_placed(&day, GYM_LOT));

    day.larry_met = 1;
    roundtrip_arrivals(&day);
    read_save(data, BBDL_SIZE, "BBDL"); // meeting alone, no Gym or boosts
    CHECK(data[LARRY_MET] == 1 && data[GYM_ORIGIN] == 255 && data[LARRY_FOOD] == SALAD);
    reject(data, BBDL_SIZE - 1);
    reject(data, BBDL_SIZE + 1);
    reject_field(data, BBDL_SIZE, LARRY_MET, 0); // redundant extension
    reject_field(data, BBDL_SIZE, LARRY_MET, 2);
    reject_field(data, BBDL_SIZE, LARRY_REWARD, 1);
    reject_field(data, BBDL_SIZE, GYM_FLIP, 1); // absent lot
    reject_field(data, BBDL_SIZE, LARRY_JOB, WORK_GOING);
    memset(data + LAGOON_ORIGIN, 255, 8);
    sign_save(data, BBDL_SIZE);
    reject(data, BBDL_SIZE); // meeting without a sign

    day.harvests |= 32;
    CHECK(day_build_facing(&day, &town, (Object){CHUM_BUCKET,31,5}, true));
    CHECK(day_begin_build(&day, &town, (Object){GYM,27,10}, true));
    day.boost[JUICER] = 37;
    day.builder = -(GYM_LOT + 1);
    roundtrip_arrivals(&day);
    read_save(data, BBDL_SIZE, "BBDL");
    CHECK(data[LOT_FLIPS + 3] == 128 && data[GYM_FLIP] == 1 && data[GYM_ORIGIN] == 27);
    CHECK(day_town(&day, &town) && town.flipped[day_lot_index(&day, GYM_LOT)]);
    CHECK(town.flipped[day_lot_index(&day, CHUM_LOT)] && !day_present(&day, LARRY));
    reject_field(data, BBDL_SIZE, GYM_FLIP, 2);
    reject_field(data, BBDL_SIZE, GYM_ORIGIN + 4, TOWN_SIZE);
    reject_field(data, BBDL_SIZE, GYM_BUILD, build_ticks(GYM_LOT) + 1);
    reject_field(data, BBDL_SIZE, LARRY_AGE, 1); // pending tenant
    data[3] = 'K';
    sign_save(data, BBDK_SIZE);
    reject(data, BBDK_SIZE); // legacy builder cannot target a missing 33rd lot

    CHECK(day_build_step(&day, MAX_BUILD_TICKS) == (UINT64_C(1) << GYM_LOT));
    day.larry_rent = 0;
    day.visits[LARRY] = -TRIP_LIMIT;
    day.wish_age[LARRY] = WISH_TICKS - 1;
    roundtrip_arrivals(&day);
    read_save(data, BBDL_SIZE, "BBDL");
    reject_field(data, BBDL_SIZE, LARRY_RENT, GYM_RENT_TICKS + 1);
    reject_field(data, BBDL_SIZE, LARRY_VISIT, VISIT_TICKS + 1);
    reject_field(data, BBDL_SIZE, LARRY_AGE, WISH_TICKS);
    reject_field(data, BBDL_SIZE, LARRY_FOOD, FOOD_COUNT);
    day.visits[LARRY] = 0;
    CHECK(day_take_rent(&day, LARRY));
    ++day.kitchen.stock[SALAD];
    CHECK(day_deliver(&day, LARRY, 0, NULL));
    CHECK(day_work_start(&day, LARRY) && day_work_enter(&day, LARRY));
    work_step(&day, 17);
    roundtrip_arrivals(&day);
    read_save(data, BBDL_SIZE, "BBDL");
    CHECK(data[LARRY_JOB] == WORK_INSIDE && day.work[LARRY].ticks == GYM_TICKS - 17);
    CHECK(saved_field(data, LARRY_JOB + 4) == 4 * HOUR_TICKS - 68);
    reject_field(data, BBDL_SIZE, LARRY_JOB + 4, 4 * HOUR_TICKS + 1);
    CHECK(work_step(&day, GYM_TICKS) && day_work_claim(&day, LARRY, NULL));
    CHECK(day_larry_claim(&day, NULL));
    CHECK(day_beach_start(&day, LIFEGUARD));
    CHECK(day.beach.travel == BEACH_APPROACH);
    day.beach.travel = BEACH_TRAVEL; // Reached the sign.
    day_beach_step(&day, 1, true);
    roundtrip_arrivals(&day);
    CHECK(!day_larry_claim(&day, NULL) && day.beach.travel == BEACH_TRAVEL - 1);
    read_save(data, BBDL_SIZE, "BBDL");
    CHECK(data[LARRY_REWARD] == 1 && data[BEACH_JOB] == LIFEGUARD);
    CHECK(data[LARRY_JOB + 12] == (ACTIVITY_COOLDOWN_TICKS & 255));
    reject_field(data, BBDL_SIZE, LARRY_JOB + 8, 0);
    reject_field(data, BBDL_SIZE, BEACH_JOB, CONTEST + 1);
    reject_field(data, BBDL_SIZE, BEACH_JOB + 4, BEACH_TRAVEL + 1);
    CHECK(saved_field(data, BEACH_JOB + 8) == 2 * HOUR_TICKS);
    reject_field(data, BBDL_SIZE, BEACH_JOB + 8, 2 * HOUR_TICKS - 1); // still traveling
    CHECK(day_beach_step(&day, BEACH_TRAVEL + GUARD_TICKS, false));
    roundtrip_arrivals(&day);
    CHECK(day_beach_claim(&day, LIFEGUARD, NULL));
    day.visits[SANDY] = 0;
    CHECK(day_beach_start(&day, CONTEST));
    roundtrip_arrivals(&day);
    CHECK(day.beach.travel == BEACH_APPROACH && day.beach.ticks == CONTEST_TICKS);
    CHECK(beach_busy(&day, SANDY) && !day_away(&day, SANDY));
    read_save(data, BBDL_SIZE, "BBDL");
    reject_field(data, BBDL_SIZE, BEACH_JOB + 4, (uint32_t)(BEACH_APPROACH - 1));
    CHECK(saved_field(data, BEACH_JOB + 8) == HOUR_TICKS);
    reject_field(data, BBDL_SIZE, BEACH_JOB + 8, HOUR_TICKS - 1);
    FirstDay offline = day;
    offline.saved_at = 1;
    offline.saved_fast = true;
    day_elapsed(&offline, 1 + ACTIVITY_COOLDOWN_TICKS / 20);
    CHECK(!offline.beach.cooldown[0] && offline.beach.travel == BEACH_APPROACH);
    CHECK(offline.beach.ticks == CONTEST_TICKS && !day_away(&offline, LARRY));
    day.beach.travel = BEACH_TRAVEL;
    day_beach_step(&day, BEACH_TRAVEL + 1, false);
    roundtrip_arrivals(&day);
    CHECK(day.beach.ticks == CONTEST_TICKS - 1 && day.beach.cooldown[0] > 0);
    read_save(data, BBDL_SIZE, "BBDL");
    CHECK(saved_field(data, BEACH_JOB + 8) == HOUR_TICKS - 2);
    reject_field(data, BBDL_SIZE, BEACH_JOB + 8, HOUR_TICKS + 1);
    CHECK(day_beach_step(&day, CONTEST_TICKS, false));
    CHECK(day_beach_claim(&day, CONTEST, NULL));
    roundtrip_arrivals(&day);
    read_save(data, BBDL_SIZE, "BBDL");
    CHECK(data[BEACH_DONE] == 1 && data[BEACH_DONE + 4] == 1);
    reject_field(data, BBDL_SIZE, BEACH_DONE + 4, 0);
    reject_field(data, BBDL_SIZE, BEACH_COOLDOWN + 4, ACTIVITY_COOLDOWN_TICKS + 1);
    data[BEACH_COOLDOWN + 4] ^= 1;
    reject(data, BBDL_SIZE);
}

static void check_legacy_job_timers(FirstDay day)
{
    // Both chefs are inside. Start three alternate jobs and a class alongside them.
    unsigned char data[BBE8_SIZE];
    Town town;
    CHECK(day_town(&day, &town) && day_build(&day, &town, (Object){CINEMA,19,5}));
    CHECK(day_build(&day, &town, (Object){ICE_CREAM,23,5}));
    day.saved_at = 10000;
    day.saved_fast = true;
    day.visits[DAVE] = day.visits[PATRICK] = day.visits[JUDY] = day.visits[SQUIDWARD] = 0;
    CHECK(day_movie_start(&day) && day_stash_start(&day) && day_museum_start(&day));
    CHECK(day_school_start(&day, COMPLAINT, 0));
    day.work[DAVE].ticks = 37;
    day.work[PATRICK].ticks = 83;
    day.work[JUDY].ticks = TRIP_LIMIT - 1;
    roundtrip(&day);
    read_save(data, sizeof data, "BBE8");
    CHECK(saved_field(data, DAVE_JOB + 4) == 37 && saved_field(data, PATRICK_JOB + 4) == 83);
    CHECK(saved_field(data, JUDY_JOB + 4) == TRIP_LIMIT - 1);
    CHECK(saved_field(data, CLASS_JOB + 12) == 4 * HOUR_TICKS);
    reject_field(data, sizeof data, JUDY_JOB + 4, TRIP_LIMIT);
    reject_field(data, sizeof data, CLASS_JOB + 12, 4 * HOUR_TICKS - 1);
    CHECK(!day_elapsed(&day, day.saved_at + CLASS_TRAVEL + 1));
    CHECK(!day.school.travel && day.school.ticks == COMPLAINT_TICKS - 20);
    CHECK(day.work[DAVE].ticks == 37 && day.work[PATRICK].ticks == 83 && day.work[JUDY].ticks == TRIP_LIMIT - 1);

    CHECK(day_work_enter(&day, DAVE) && day_work_enter(&day, PATRICK) && day_work_enter(&day, JUDY));
    roundtrip(&day);
    FirstDay invalid = day;
    ++invalid.work[JUDY].ticks;
    CHECK(!day_save(&invalid, PATH_NAME)); // The larger disk bound never applies to a live job.
    read_save(data, sizeof data, "BBE8");
    CHECK(saved_field(data, JUDY_JOB + 4) == 10 * HOUR_TICKS);
    CHECK(saved_field(data, PATRICK_JOB + 4) == HOUR_TICKS);
    reject_field(data, sizeof data, JUDY_JOB + 4, 10 * HOUR_TICKS + 1);
    reject_field(data, sizeof data, JUDY_JOB + 4, UINT32_MAX);
    reject_field(data, sizeof data, PATRICK_JOB + 4, HOUR_TICKS + 1);
    reject_field(data, sizeof data, CLASS_JOB + 12, 4 * HOUR_TICKS + 1);
    set_field(data, KING_JOB + 4, 4 * HOUR_TICKS + 1);
    reject_field(data, sizeof data, DANCE_JOB + 4, 4 * HOUR_TICKS + 1);

    // Old saves can contain any remaining tick, including one past halfway
    // and the very last tick. Only the production timers should change.
    set_field(data, DAVE_JOB + 4, HOUR_TICKS + 1);
    set_field(data, PATRICK_JOB + 4, 1);
    set_field(data, JUDY_JOB + 4, 5 * HOUR_TICKS + 1);
    set_field(data, CLASS_JOB + 12, 2 * HOUR_TICKS + 1);
    set_field(data, KING_JOB + 4, 77);
    set_field(data, DANCE_JOB + 4, 77);
    sign_save(data, sizeof data);
    write_bytes(data, sizeof data);
    FirstDay expected = day;
    expected.work[DAVE].ticks = MOVIE_TICKS / 2 + 1;
    expected.work[PATRICK].ticks = 1;
    expected.work[JUDY].ticks = MUSEUM_TICKS / 2 + 1;
    expected.school.ticks = COMPLAINT_TICKS / 2 + 1;
    expected.work[NEPTUNE].ticks = expected.work[SPONGEBOB].ticks = 20;
    CHECK(day_load(&day, PATH_NAME));
    check_same(&expected, &day);
    for (int i = 0; i < 3; ++i) roundtrip(&day);
    read_save(data, sizeof data, "BBE8");
    CHECK(saved_field(data, DAVE_JOB + 4) == HOUR_TICKS + 2);
    CHECK(saved_field(data, PATRICK_JOB + 4) == 2);
    CHECK(saved_field(data, JUDY_JOB + 4) == 5 * HOUR_TICKS + 6);
    CHECK(saved_field(data, CLASS_JOB + 12) == 2 * HOUR_TICKS + 8);
    CHECK(saved_field(data, KING_JOB + 4) == 80 && saved_field(data, DANCE_JOB + 4) == 80);

    CHECK(!day_elapsed(&day, day.saved_at + 1));
    CHECK(day.work[NEPTUNE].phase == WORK_READY && day.work[SPONGEBOB].phase == WORK_IDLE);
    CHECK(day.work[PATRICK].phase == WORK_READY && day.stash);
    CHECK(day.work[DAVE].ticks == MOVIE_TICKS / 2 - 19 && day.work[JUDY].ticks == MUSEUM_TICKS / 2 - 19);
    CHECK(day.school.ticks == COMPLAINT_TICKS / 2 - 19);
    roundtrip(&day);
}

static void check_museum(FirstDay day)
{
    unsigned char data[BBE8_SIZE + 1] = {0};
    CHECK(!day.neptune_joined && day.neptune_rent == NEPTUNE_RENT_TICKS);
    day.harvests |= 32; // first collected Krabby Patty
    roundtrip(&day);
    CHECK(day_neptune_ready(&day) && day_welcome_neptune(&day));
    roundtrip(&day);
    read_save(data, BBE8_SIZE, "BBE8");
    reject(data, BBE8_SIZE - 1);
    reject(data, BBE8_SIZE + 1);
    reject_field(data, BBE8_SIZE, KING_JOINED, 0); // redundant extension
    reject_field(data, BBE8_SIZE, KING_JOINED, 2);
    reject_field(data, BBE8_SIZE, KING_RENT, NEPTUNE_RENT_TICKS + 1);
    reject_field(data, BBE8_SIZE, KING_FOOD, SALAD);
    reject_field(data, BBE8_SIZE, KING_FOOD + 4, 1);
    reject_field(data, BBE8_SIZE, KING_FOOD + 8, UINT32_MAX);
    reject_field(data, BBE8_SIZE, KING_AGE, WISH_TICKS);
    reject_field(data, BBE8_SIZE, KING_VISIT, VISIT_TICKS + 1);
    reject_field(data, BBE8_SIZE, KING_JOB, WORK_GOING); // missing second chef
    reject_field(data, BBE8_SIZE, KING_JOB + 4, 1);
    reject_field(data, BBE8_SIZE, KING_JOB + 8, UINT32_MAX);
    reject_field(data, BBE8_SIZE, KING_JOB + 12, 1);
    reject_field(data, BBE8_SIZE, JUDY_TOUR, 1); // no visit in Judy's work slot
    reject_field(data, BBE8_SIZE, JUDY_TOUR + 4, UINT32_MAX);
    reject_field(data, BBE8_SIZE, JUDY_TOUR + 8, 1);
    CHECK(day_contest_start(&day) && day_work_enter(&day, NEPTUNE));
    CHECK(!work_step(&day, GRILL_CONTEST_TICKS));
    roundtrip(&day);
    read_save(data, BBE8_SIZE, "BBE8");
    CHECK(saved_field(data, KING_JOB + 4) == 4 * HOUR_TICKS);
    reject_field(data, BBE8_SIZE, KING_JOB + 4, 4 * HOUR_TICKS - 1);
    CHECK(day_work_enter(&day, SPONGEBOB) && !work_step(&day, 1));
    roundtrip(&day);
    read_save(data, BBE8_SIZE, "BBE8");
    CHECK(saved_field(data, KING_JOB + 4) == 4 * HOUR_TICKS - 4);
    CHECK(saved_field(data, DANCE_JOB + 4) == 4 * HOUR_TICKS - 4);
    reject_field(data, BBE8_SIZE, KING_JOB + 4, 4 * HOUR_TICKS);
    reject_field(data, BBE8_SIZE, DANCE_JOB + 4, 4 * HOUR_TICKS - 5); // Rounds to the same tick.
    check_legacy_job_timers(day);
    day.kitchen.xp = 84175; // already met Mrs. Puff, below the cap
    CHECK(passport_claim(&day,21,NULL));
    roundtrip(&day);
    unsigned char stamped[BBE9_SIZE+1] = {0};
    read_save(stamped,BBE9_SIZE,"BBE9");
    reject(stamped,BBE9_SIZE-1);
    reject(stamped,BBE9_SIZE+1);
    reject_field(stamped,BBE9_SIZE,STAMPS,0);
    reject_field(stamped,BBE9_SIZE,STAMPS,1u<<25);
    reject_field(stamped,BBE9_SIZE,STAMPS,1u<<24); // wrong level and population
    reject_field(stamped,BBE9_SIZE,STAMPS,1u<<12); // Ice Cream Shop is not open
}

static void check_allowance(FirstDay day)
{
    unsigned char legacy[BBEA_SIZE], data[BBEA_SIZE + 1] = {0};
    day.saved_fast = true;
    CHECK(day_work_start(&day, KRABS) && day_work_enter(&day, KRABS));
    CHECK(work_step(&day, COUNT_TICKS) && day_work_claim(&day, KRABS, NULL));
    roundtrip(&day);
    read_save(legacy, BBEA_SIZE, "BBEA");
    // The welcome is over, but even a valid pickup or history needs BBEB.
    reject_field(legacy, BBEA_SIZE, PEARL_JOB, WORK_READY);
    reject_field(legacy, BBEA_SIZE, PEARL_JOB + 8, 1);
    memcpy(data, legacy, BBEA_SIZE);
    data[3] = 'B';
    sign_save(data, BBEA_SIZE);
    reject(data, BBEA_SIZE); // No allowance state.

    CHECK(day_allowance_start(&day));
    roundtrip(&day);
    read_save(data, BBEA_SIZE, "BBEB");
    CHECK(data[COUNT_JOB] == WORK_GOING && data[PEARL_JOB] == WORK_GOING);
    CHECK(day.cooldown[KRABS] == ACTIVITY_COOLDOWN_TICKS && !day.cooldown[PEARL]);
    reject(data, BBEA_SIZE - 1);
    reject(data, BBEA_SIZE + 1);
    reject_field(data, BBEA_SIZE, PEARL_LINE, 1);
    reject_field(data, BBEA_SIZE, ANCHOR_BUILD, 1);
    reject_field(data, BBEA_SIZE, PEARL_VISIT, 1);
    reject_field(data, BBEA_SIZE, PEARL_JOB, WORK_OUTSIDE);
    reject_field(data, BBEA_SIZE, COUNT_JOB, WORK_IDLE);
    reject_field(data, BBEA_SIZE, COUNT_JOB, WORK_READY);
    reject_field(data, BBEA_SIZE, PEARL_JOB + 4, TRIP_LIMIT);
    reject_field(data, BBEA_SIZE, COUNT_JOB + 4, TRIP_LIMIT);
    reject_field(data, BBEA_SIZE, PEARL_JOB + 8, UINT32_MAX);
    reject_field(data, BBEA_SIZE, PEARL_JOB + 12, 1);
    data[3] = 'A';
    sign_save(data, BBEA_SIZE);
    reject(data, BBEA_SIZE);

    day.work[PEARL].ticks = TRIP_LIMIT - 1;
    CHECK(day_work_enter(&day, KRABS));
    roundtrip(&day);
    read_save(data, BBEA_SIZE, "BBEB");
    CHECK(saved_field(data, COUNT_JOB + 4) == 4 * HOUR_TICKS);
    CHECK(saved_field(data, PEARL_JOB + 4) == TRIP_LIMIT - 1);
    reject_field(data, BBEA_SIZE, COUNT_JOB + 4, 4 * HOUR_TICKS - 1);
    FirstDay blocked = day;
    day_work_abandon(&blocked, PEARL);
    roundtrip(&blocked);
    read_save(data, BBEA_SIZE, "BBEA");
    CHECK(!memcmp(data, legacy, BBEA_SIZE));

    CHECK(!day_elapsed(&day, day.saved_at + 7));
    CHECK(day.work[KRABS].ticks == ALLOWANCE_TICKS && day.work[PEARL].ticks == TRIP_LIMIT - 1);
    CHECK(day.cooldown[KRABS] == ACTIVITY_COOLDOWN_TICKS - 140);
    CHECK(day_work_enter(&day, PEARL));
    roundtrip(&day);
    CHECK(!day_elapsed(&day, day.saved_at + ALLOWANCE_TICKS / 20 - 1));
    CHECK(day.work[KRABS].ticks == 20 && day.work[PEARL].ticks == 20);
    CHECK(!day.cooldown[KRABS] && day.visits[PEARL] == -1);
    roundtrip(&day);
    read_save(data, BBEA_SIZE, "BBEB");
    CHECK(saved_field(data, PEARL_JOB + 4) == 80 && saved_field(data, COUNT_JOB + 4) == 80);
    reject_field(data, BBEA_SIZE, PEARL_JOB + 4, 79); // Unequal even though both round to 20.
    reject_field(data, BBEA_SIZE, COUNT_JOB + 4, 81);
    reject_field(data, BBEA_SIZE, COUNT_JOB, WORK_GOING); // First arrival must have the full timer.
    data[PEARL_JOB + 4] = data[COUNT_JOB + 4] = 0;
    sign_save(data, BBEA_SIZE);
    reject(data, BBEA_SIZE);

    CHECK(!day_elapsed(&day, day.saved_at + 1));
    CHECK(day.work[PEARL].phase == WORK_READY && day.work[KRABS].phase == WORK_IDLE);
    roundtrip(&day);
    read_save(data, BBEA_SIZE, "BBEB");
    reject_field(data, BBEA_SIZE, PEARL_JOB + 4, 1);
    CHECK(day_work_start(&day, KRABS) && day_work_enter(&day, KRABS));
    roundtrip(&day);
    read_save(data, BBEA_SIZE, "BBEB");
    reject_field(data, BBEA_SIZE, COUNT_JOB + 4, COUNT_TICKS + 1);
    CHECK(day_allowance_claim(&day, NULL) && day.work[KRABS].ticks == COUNT_TICKS);
    roundtrip(&day);
    read_save(data, BBEA_SIZE, "BBEB");
    CHECK(data[PEARL_JOB + 8] == 1 && day.cooldown[PEARL] == ACTIVITY_COOLDOWN_TICKS);
    reject_field(data, BBEA_SIZE, PEARL_JOB, WORK_READY);
    reject_field(data, BBEA_SIZE, PEARL_JOB + 8, 0);
    reject_field(data, BBEA_SIZE, PEARL_JOB + 12, ACTIVITY_COOLDOWN_TICKS + 1);
    reject_field(data, BBEA_SIZE, PEARL_JOB + 12, UINT32_MAX);
    CHECK(!day_elapsed(&day, INT64_MAX) && !day.cooldown[PEARL]);
    roundtrip(&day);
    read_save(data, BBEA_SIZE, "BBEB"); // The claim count alone keeps the new version.
    CHECK(!day_allowance_claim(&day, NULL) && day.work[KRABS].phase == WORK_READY);
    write_bytes(legacy, BBEA_SIZE);
    CHECK(day_load(&day, PATH_NAME) && !day.work_done[PEARL] && !day.cooldown[PEARL]);
    CHECK(day.cooldown[KRABS] == ACTIVITY_COOLDOWN_TICKS && day_allowance_start(&day));
}

static void check_pearl(FirstDay day)
{
    unsigned char data[BBEA_SIZE + 1] = {0};
    Town town;
    CHECK(day_town(&day, &town));
    int population = day_population(&day);
    day.kitchen.xp = 800; // Level 5, Bakery open, no Passport stamps.
    day.kitchen.coins = 720;
    CHECK(day_begin_build(&day, &town, (Object){ANCHOR_HOME,9,9}, 1));
    CHECK(!day.kitchen.coins && day.construction[ANCHOR_LOT] == 300 * SIM_HZ);
    CHECK(!day_build_step(&day, 17));
    day.saved_at = 10000;
    roundtrip(&day);
    FirstDay invalid = day;
    invalid.pearl_line = 1;
    CHECK(!day_save(&invalid, PATH_NAME));
    read_save(data, BBEA_SIZE, "BBEA");
    CHECK(!data[STAMPS] && data[ANCHOR_ORIGIN] == 9 && data[ANCHOR_ORIGIN + 4] == 9);
    CHECK(data[ANCHOR_FLIP] == 1 && day.construction[ANCHOR_LOT] == 300 * SIM_HZ - 17);
    CHECK(day_population(&day) == population && !day_present(&day, PEARL));
    CHECK(!day.pearl_line && day_rent_left(&day, PEARL) == -1);
    reject(data, BBEA_SIZE - 1);
    reject(data, BBEA_SIZE + 1);
    reject_field(data, BBEA_SIZE, 8, 799);
    reject_field(data, BBEA_SIZE, CONSTRUCTION + 4 * BAKERY_LOT, 1);
    reject_field(data, BBEA_SIZE, ANCHOR_ORIGIN, UINT32_C(0x80000000));
    reject_field(data, BBEA_SIZE, ANCHOR_ORIGIN + 4, UINT32_MAX);
    reject_field(data, BBEA_SIZE, ANCHOR_ORIGIN, INT_MAX);
    reject_field(data, BBEA_SIZE, ANCHOR_FLIP, 2);
    reject_field(data, BBEA_SIZE, ANCHOR_BUILD, 300 * SIM_HZ + 1);
    reject_field(data, BBEA_SIZE, PEARL_RENT, 0);
    reject_field(data, BBEA_SIZE, PEARL_FOOD, TOAST);
    reject_field(data, BBEA_SIZE, PEARL_AGE, 1);
    reject_field(data, BBEA_SIZE, PEARL_VISIT, UINT32_MAX);
    reject_field(data, BBEA_SIZE, PEARL_LINE, 1);
    memset(data + ANCHOR_ORIGIN, 255, 8);
    memset(data + ANCHOR_FLIP, 0, 8);
    sign_save(data, BBEA_SIZE);
    reject(data, BBEA_SIZE); // Otherwise valid town without the house.

    int house = day_lot_index(&day, ANCHOR_LOT);
    CHECK(day_move_facing(&day, &town, house, (Cell){23,21}, 2));
    roundtrip(&day);
    read_save(data, BBEA_SIZE, "BBEA");
    CHECK(!data[ANCHOR_FLIP] && data[LOT_BACKS + 6] == 4); // BBDQ bit 50
    CHECK(day_town(&day, &town) && town.flipped[house] == 2);
    CHECK(day.construction[ANCHOR_LOT] == 300 * SIM_HZ - 17);
    int64_t now = day.saved_at + day.construction[ANCHOR_LOT] + 23;
    CHECK(day_elapsed(&day, now) == (UINT64_C(1) << ANCHOR_LOT));
    roundtrip(&day);
    CHECK(day.kitchen.xp == 810 && day_population(&day) == population + 1);
    CHECK(day_hungry(&day, PEARL) && day.wishes[PEARL].food == BURGER && day.pearl_line == 1);
    CHECK(day.pearl_rent == PEARL_RENT_TICKS - 23 && day_rent_left(&day, KRABS) == -1);
    CHECK(!day_work_start(&day, PEARL) && !day_elapsed(&day, now));
    read_save(data, BBEA_SIZE, "BBEA");
    CHECK(data[PEARL_LINE] == 1 && data[PEARL_FOOD] == BURGER && !data[ANCHOR_BUILD]);
    reject_field(data, BBEA_SIZE, PEARL_RENT, PEARL_RENT_TICKS + 1);
    reject_field(data, BBEA_SIZE, PEARL_FOOD, INT_MAX);
    reject_field(data, BBEA_SIZE, PEARL_FOOD + 4, 1); // No delivery yet.
    reject_field(data, BBEA_SIZE, PEARL_FOOD + 8, UINT32_MAX);
    reject_field(data, BBEA_SIZE, PEARL_AGE, WISH_TICKS);
    reject_field(data, BBEA_SIZE, PEARL_VISIT, VISIT_TICKS + 1);
    reject_field(data, BBEA_SIZE, PEARL_JOB, WORK_READY);
    reject_field(data, BBEA_SIZE, PEARL_JOB + 4, 1);
    reject_field(data, BBEA_SIZE, PEARL_JOB + 8, 1);
    reject_field(data, BBEA_SIZE, PEARL_JOB + 12, 1);
    reject_field(data, BBEA_SIZE, PEARL_LINE, PEARL_LINES + 1);
    reject_field(data, BBEA_SIZE, PEARL_LINE, UINT32_MAX);
    data[PEARL_LINE] = 2;
    reject(data, BBEA_SIZE); // Valid next line, stale checksum.

    day.pearl_line = PEARL_LINES;
    day_wish_step(&day, 37);
    roundtrip(&day);
    CHECK(day.pearl_line == 4 && day.wish_age[PEARL] == 37);
    day.pearl_line = 0;
    check_allowance(day);
    ++day.kitchen.stock[BURGER];
    CHECK(day_deliver(&day, PEARL, 0, NULL));
    CHECK(day_move(&day, &town, house, (Cell){9,20}));
    roundtrip(&day);
    CHECK(!day.pearl_line && day.wishes[PEARL].served == 1 && day.wishes[PEARL].wait > 0);
    CHECK(day.pearl_rent == PEARL_RENT_TICKS - 23 && day_lot_facing(&day, ANCHOR_LOT) == 2);
    CHECK(!day_elapsed(&day, now + day.pearl_rent));
    roundtrip(&day);
    CHECK(!day.pearl_line && !day.pearl_rent && day.visits[PEARL] == -1);
    day.visits[PEARL] = VISIT_TICKS;
    CHECK(day_take_rent(&day, PEARL));
    roundtrip(&day);
    CHECK(day.pearl_rent == PEARL_RENT_TICKS && day.visits[PEARL] == VISIT_TICKS);
    CHECK(!day_take_rent(&day, PEARL));
}

static void check_pearl_legacy(FirstDay day)
{
    unsigned char legacy[BBE9_SIZE], data[BBEA_SIZE];
    Town town;
    CHECK(passport_claim(&day, 11, NULL)); // Judy's stamp
    day.work_done[SANDY] = 1;
    day.fishing_done = 6;
    for (int i = 0; i < 7; ++i) day.cooldown[COOLDOWN_SPAR + i] = 31 + i;
    unsigned guests = (1u << KRABS) | (1u << JUDY);
    day.kitchen.stock[BURGER] = 2;
    CHECK(day_request_accept(&day, guests, request_preview(&day, guests, NULL)));
    roundtrip(&day);
    read_save(legacy, sizeof legacy, "BBE9");
    CHECK(legacy[STAMPS] == 1 && legacy[SECOND_REQUEST] == JUDY);
    for (int i = 0; i < 7; ++i) CHECK(legacy[COOLDOWN_OFFSET + 4 * (8+i)] == 31 + i);
    reject_field(legacy, sizeof legacy, LOT_BACKS + 4, 1u << (ANCHOR_LOT - 32));
    reject_field(legacy, sizeof legacy, BUILDER, ANCHOR_LOT + 1);
    reject_field(legacy, sizeof legacy, BUILDER, UINT32_MAX - ANCHOR_LOT);
    reject_field(legacy, sizeof legacy, MOMENTS_OFFSET, 1u << PEARL);
    reject_field(legacy, sizeof legacy, SECOND_REQUEST, PEARL);

    FirstDay old = day;
    CHECK(day_town(&day, &town));
    CHECK(day_begin_build(&day, &town, (Object){ANCHOR_HOME,27,5}, 1));
    roundtrip(&day);
    read_save(data, sizeof data, "BBEA");
    // Apart from the magic and purchase price, the BBE9 payload stays byte-identical.
    CHECK(!memcmp(data + 8, legacy + 8, ANCHOR_ORIGIN - 8));
    CHECK(!day.cooldown[PEARL] && !data[PEARL_JOB + 12]);
    CHECK(day_send_builder(&day, ANCHOR_LOT));
    roundtrip(&day);
    CHECK(day.builder == -51);
    day.builder = 51;
    CHECK(!day_build_step(&day, 7));
    roundtrip(&day);
    int house = day_lot_index(&day, ANCHOR_LOT);
    CHECK(day_move_facing(&day, &town, house, (Cell){29,10}, 3));
    roundtrip(&day);
    CHECK(day.builder == -51 && day.construction[ANCHOR_LOT] == 300 * SIM_HZ - 14);
    CHECK(day_town(&day, &town) && town.flipped[house] == 3);
    CHECK(day_build_step(&day, MAX_BUILD_TICKS) == (UINT64_C(1) << ANCHOR_LOT));
    roundtrip(&day);
    CHECK(day.pearl_line == 1 && day.stamps == old.stamps);
    CHECK(day_request_cancel(&day));
    guests = (1u << KRABS) | (1u << PEARL);
    CHECK(day_request_accept(&day, guests, request_preview(&day, guests, NULL)));
    CHECK(day_build(&day, &town, (Object){GOO_SIGN,27,5}));
    CHECK(day_lagoon_visit(&day, PEARL));
    roundtrip(&day);
    read_save(data, sizeof data, "BBEA");
    CHECK(data[SECOND_REQUEST] == PEARL && data[LAGOON_VISITOR] == PEARL);
    reject_field(data, sizeof data, SECOND_REQUEST, INT_MAX);
    reject_field(data, sizeof data, LAGOON_VISITOR, INT_MAX);

    // Switching back to a BBE9 slot clears the new household and preserves every cooldown.
    write_bytes(legacy, sizeof legacy);
    CHECK(day_load(&day, PATH_NAME));
    check_same(&day, &old);
    CHECK(!day_placed(&day, ANCHOR_LOT) && !day_present(&day, PEARL) && !day.pearl_line);
    CHECK(day.pearl_rent == PEARL_RENT_TICKS && !day.cooldown[PEARL]);
    roundtrip(&day);
    read_save(data, sizeof legacy, "BBE9");
    CHECK(!memcmp(data, legacy, sizeof legacy));
}

static void check_school(FirstDay day)
{
    unsigned char data[BBDM_SIZE + 1] = {0};
    Town town;
    CHECK(!day.larry_met && day.puff_rent == PUFF_RENT_TICKS);
    CHECK(day.wishes[PUFF].food == SALAD && !day_placed(&day, SCHOOL_LOT));
    CHECK(day_town(&day, &town));
    CHECK(day_begin_build(&day, &town, (Object){BOATING_SCHOOL,27,4}, true));
    roundtrip_arrivals(&day);
    read_save(data, BBDM_SIZE, "BBDM");
    CHECK(!data[LARRY_MET] && data[SCHOOL_ORIGIN] == 27 && data[SCHOOL_ORIGIN + 8] == 1);
    CHECK(!day_built(&day, SCHOOL_LOT) && day.construction[SCHOOL_LOT] == build_ticks(SCHOOL_LOT));
    reject(data, BBDM_SIZE - 1);
    reject(data, BBDM_SIZE + 1);
    reject_field(data, BBDM_SIZE, SCHOOL_ORIGIN + 8, 2);
    reject_field(data, BBDM_SIZE, SCHOOL_ORIGIN + 12, build_ticks(SCHOOL_LOT) + 1);
    reject_field(data, BBDM_SIZE, PUFF_ORIGIN + 8, 1);
    reject_field(data, BBDM_SIZE, PUFF_REWARD, 1);
    memset(data + SCHOOL_ORIGIN, 255, 8);
    memset(data + SCHOOL_ORIGIN + 8, 0, 8);
    sign_save(data, BBDM_SIZE);
    reject(data, BBDM_SIZE); // redundant extension without a school

    int school = day_lot_index(&day, SCHOOL_LOT);
    CHECK(day_move_facing(&day, &town, school, day.lots[SCHOOL_LOT], 2));
    roundtrip_arrivals(&day);
    unsigned char rear[BBDQ_SIZE];
    read_save(rear, sizeof rear, "BBDQ");
    CHECK(rear[LOT_BACKS+4] == 2 && !rear[SCHOOL_ORIGIN+8]);
    CHECK(day_town(&day, &town) && town.flipped[school] == 2);
    CHECK(town.expanded_index_plus1 == school+1 && day.construction[SCHOOL_LOT] == build_ticks(SCHOOL_LOT));
    CHECK(day_move_facing(&day, &town, school, day.lots[SCHOOL_LOT], 1));
    CHECK(day_build_step(&day, MAX_BUILD_TICKS) == (UINT64_C(1) << SCHOOL_LOT));
    CHECK(day_begin_build(&day, &town, (Object){PUFF_HOME,33,5}, true));
    roundtrip_arrivals(&day);
    CHECK(!day_present(&day, PUFF));
    CHECK(day_build_step(&day, MAX_BUILD_TICKS) == (UINT64_C(1) << PUFF_LOT));
    CHECK(day_begin_build(&day, &town, (Object){MUSEUM,27,10}, true));
    day.puff_rent = 0;
    day.visits[PUFF] = -TRIP_LIMIT;
    day.wish_age[PUFF] = WISH_TICKS - 1;
    roundtrip_arrivals(&day);
    read_save(data, BBDM_SIZE, "BBDM");
    CHECK(day_town(&day, &town));
    for (int lot = SCHOOL_LOT; lot <= MUSEUM_LOT; ++lot)
        CHECK(town.flipped[day_lot_index(&day, lot)]);
    CHECK(data[PUFF_ORIGIN + 8] == 1 && data[MUSEUM_ORIGIN + 8] == 1);
    reject_field(data, BBDM_SIZE, MUSEUM_ORIGIN, TOWN_SIZE);
    reject_field(data, BBDM_SIZE, PUFF_RENT, PUFF_RENT_TICKS + 1);
    reject_field(data, BBDM_SIZE, PUFF_FOOD, FOOD_COUNT);
    reject_field(data, BBDM_SIZE, PUFF_AGE, WISH_TICKS);
    reject_field(data, BBDM_SIZE, PUFF_VISIT, VISIT_TICKS + 1);
    CHECK(day_build_step(&day, MAX_BUILD_TICKS) == (UINT64_C(1) << MUSEUM_LOT));
    day.visits[PUFF] = day.visits[SPONGEBOB] = 0;
    CHECK(day_take_rent(&day, PUFF));
    ++day.kitchen.stock[SALAD];
    CHECK(day_deliver(&day, PUFF, 0, NULL));
    CHECK(day_school_start(&day, DRIVING, 0));
    day_school_step(&day, 1, true);
    roundtrip_arrivals(&day);
    read_save(data, BBDM_SIZE, "BBDM");
    CHECK(day.school.members == (resident_bit(PUFF) | resident_bit(SPONGEBOB)));
    CHECK(day.school.travel == CLASS_TRAVEL - 1);
    reject_field(data, BBDM_SIZE, CLASS_JOB, CLASS_COUNT);
    reject_field(data, BBDM_SIZE, CLASS_JOB + 4, 0);
    reject_field(data, BBDM_SIZE, CLASS_JOB + 4, 1 << 30);
    reject_field(data, BBDM_SIZE, CLASS_JOB + 8, CLASS_TRAVEL + 1);
    CHECK(saved_field(data, CLASS_JOB + 12) == HOUR_TICKS);
    reject_field(data, BBDM_SIZE, CLASS_JOB + 12, HOUR_TICKS - 1);
    reject_field(data, BBDM_SIZE, CLASS_JOB + 12, HOUR_TICKS + 1);
    day_school_step(&day, CLASS_TRAVEL, false);
    roundtrip_arrivals(&day);
    CHECK(day.school.ticks == DRIVING_TICKS - 1);
    CHECK(day_school_step(&day, DRIVING_TICKS, false));
    roundtrip_arrivals(&day);
    CHECK(day_school_claim(&day, DRIVING, NULL) && day_puff_claim(&day, NULL));
    roundtrip_arrivals(&day);
    CHECK(!day_school_claim(&day, DRIVING, NULL) && !day_puff_claim(&day, NULL));
    read_save(data, BBDM_SIZE, "BBDM");
    CHECK(data[PUFF_REWARD] == 1 && data[CLASS_DONE] == 1);
    reject_field(data, BBDM_SIZE, CLASS_DONE, 0);
    reject_field(data, BBDM_SIZE, CLASS_COOLDOWN, ACTIVITY_COOLDOWN_TICKS + 1);
    reject_field(data, BBDM_SIZE, CLASS_COOLDOWN + 8, 1);
    reject_field(data, BBDM_SIZE, PUFF_JOB + 12, 1);
    data[CLASS_COOLDOWN] ^= 1;
    reject(data, BBDM_SIZE);

    CHECK(day_work_start(&day, PUFF) && day_work_enter(&day, PUFF));
    work_step(&day, 7);
    roundtrip_arrivals(&day);
    CHECK(day.work[PUFF].ticks == work_duration(PUFF) - 7);
    CHECK(work_step(&day, work_duration(PUFF)) && day_work_claim(&day, PUFF, NULL));
    day.visits[PATRICK] = day.visits[JUDY] = 0;
    int guests = (1 << PATRICK) | (1 << JUDY);
    CHECK(day_school_start(&day, FIELD_TRIP, guests));
    day_school_step(&day, 13, false);
    roundtrip_arrivals(&day);
    CHECK(day.school.members == ((uint64_t)guests | resident_bit(PUFF)));
    CHECK(day.cooldown[PUFF] == ACTIVITY_COOLDOWN_TICKS);
    CHECK(day.school.cooldown[DRIVING - 1] == ACTIVITY_COOLDOWN_TICKS - 13);
    read_save(data, BBDM_SIZE, "BBDM");
    CHECK(data[PUFF_JOB + 8] == 1 && data[PUFF_JOB + 12] == (ACTIVITY_COOLDOWN_TICKS & 255));
    CHECK(saved_field(data, CLASS_JOB + 12) == HOUR_TICKS);
    reject_field(data, BBDM_SIZE, CLASS_JOB + 12, HOUR_TICKS - 1);
    reject_field(data, BBDM_SIZE, CLASS_JOB + 4, guests); // missing teacher
    reject_field(data, BBDM_SIZE, CLASS_JOB + 4, (1 << PUFF) | (1 << PEARL));
    CHECK(day_school_step(&day, CLASS_TRAVEL + FIELD_TRIP_TICKS, false));
    CHECK(day_school_claim(&day, FIELD_TRIP, NULL));
    roundtrip_arrivals(&day);
    read_save(data, BBDM_SIZE, "BBDM");
    CHECK(data[CLASS_DONE + 8] == 1 && data[CLASS_COOLDOWN + 8] == (ACTIVITY_COOLDOWN_TICKS & 255));
    check_museum(day);
}

static void check_market(FirstDay day)
{
    unsigned char data[BBDS_SIZE + 1] = {0};
    CHECK(day_market_buy(&day, 1));
    CHECK(day.market.sold[1] == 1 && !day.market.round && !day.market.elapsed);
    roundtrip(&day);
    read_save(data, BBDS_SIZE, "BBDS");
    CHECK(data[MARKET_SOLD + 4] == 1);
    reject(data, BBDS_SIZE - 1);
    reject(data, BBDS_SIZE + 1);
    reject_field(data, BBDS_SIZE, MARKET_ROUND, UINT32_MAX);
    reject_field(data, BBDS_SIZE, MARKET_ROUND, INT_MAX);
    reject_field(data, BBDS_SIZE, MARKET_ELAPSED, UINT32_MAX);
    reject_field(data, BBDS_SIZE, MARKET_ELAPSED, MARKET_TICKS);
    reject_field(data, BBDS_SIZE, MARKET_SOLD, UINT32_MAX);
    reject_field(data, BBDS_SIZE, MARKET_SOLD + 8, INT_MAX);
    reject_field(data, BBDS_SIZE, MARKET_SOLD + 4, 0); // redundant extension
    reject_field(data, BBDS_SIZE, BONUS_JOBS + 24, CHUM_PATTY); // no Chum Bucket
    reject_field(data, BBDS_SIZE, BONUS_JOBS + 4, 1); // empty job with ticks
    data[MARKET_ELAPSED] ^= 1;
    reject(data, BBDS_SIZE); // valid elapsed time, stale checksum

    market_step(&day, MARKET_TICKS);
    CHECK(day.market.round == 1 && !day.market.sold[1]);
    roundtrip(&day);
    read_save(data, BBDS_SIZE, "BBDS");
    CHECK(data[MARKET_ROUND] == 1);
    day.market = (MarketStock){.elapsed = 257};
    roundtrip(&day);
    read_save(data, BBDS_SIZE, "BBDS");
    CHECK(data[MARKET_ELAPSED] == 1 && data[MARKET_ELAPSED + 1] == 1);

    // The grill is open, but saved slot 42 requires level 10.
    day.kitchen.xp = 2924;
    roundtrip(&day);
    read_save(data, BBDS_SIZE, "BBDS");
    reject_field(data, BBDS_SIZE, BONUS_JOBS + 32, PATTY);
}

static void check_timestamp(void)
{
    unsigned char data[BBDT_SIZE];
    FirstDay day;
    day_init(&day);
    CHECK(!day.saved_at && !day.saved_fast);
    CHECK(day_save(&day, OTHER_PATH));
    day.saved_at = -1;
    CHECK(!day_save(&day, PATH_NAME));
    day.saved_at = 0;
    day.saved_fast = true;
    CHECK(!day_save(&day, PATH_NAME));
    day.saved_fast = false;
    day.saved_at = INT64_C(0x0123456789abcdef);
    roundtrip(&day);
    read_save(data, sizeof data, "BBDT");
    const unsigned char stamp[] = {0xef, 0xcd, 0xab, 0x89, 0x67, 0x45, 0x23, 0x01};
    CHECK(!memcmp(data + SAVED_AT, stamp, sizeof stamp) && !data[SAVED_FAST]);
    reject_field(data, sizeof data, SAVED_AT + 4, UINT32_C(0x80000000));
    reject_field(data, sizeof data, SAVED_FAST, 2);
    reject_field(data, sizeof data, SAVED_FAST, 257);
    day.saved_at = INT64_MAX;
    day.saved_fast = true;
    roundtrip(&day);
    read_save(data, sizeof data, "BBDT");
    CHECK(data[SAVED_FAST] == 1);
    data[SAVED_FAST] = 0;
    reject(data, sizeof data); // Speed is covered by the checksum.
    CHECK(day_load(&day, OTHER_PATH));
    CHECK(!day.saved_at && !day.saved_fast);
}

static void check_orchard(FirstDay day)
{
    unsigned char data[BBDT_SIZE + 1] = {0}, legacy[BBDS_SIZE];
    Town town;
    CHECK(day_town(&day, &town));
    CHECK(!day.tree_seed && !day_trees(&day, -1));
    FirstDay cold = day;
    cold.market.elapsed = 1;
    roundtrip(&cold);
    read_save(legacy, sizeof legacy, "BBDS");
    reject_field(legacy, sizeof legacy, FRUIT_JOB + 16, LEMONADE);
    reject_field(legacy, sizeof legacy, BONUS_JOBS + 16, LIMEADE);
    reject_field(legacy, sizeof legacy, SANDY_FOOD, LEMONADE);

    // A tree alone needs BBDT even with no market activity or new foods.
    CHECK(day_build(&day, &town, (Object){APPLE_TREE, 0, 30}));
    CHECK(day.tree_seed && day.trees[0].ticks > 0);
    roundtrip(&day);
    read_save(data, BBDT_SIZE, "BBDT");
    CHECK(data[TREES] == APPLE_TREE && data[TREES + 8] == 30);
    reject_field(data, BBDT_SIZE, LEMON_STOCK, 1); // No lemon tree.
    reject_field(data, BBDT_SIZE, TREE_SEED, 0);
    reject_field(data, BBDT_SIZE, SAVED_FAST, 1); // Unstamped orchard.
    reject_field(data, BBDT_SIZE, TREES, KIND_COUNT);
    reject_field(data, BBDT_SIZE, TREES + 4, UINT32_MAX);
    reject_field(data, BBDT_SIZE, TREES + 8, TOWN_SIZE);
    reject_field(data, BBDT_SIZE, TREES + 12, UINT32_MAX);
    reject_field(data, BBDT_SIZE, TREES + 12, day.trees[0].ticks + 1);
    reject_field(data, BBDT_SIZE, TREES + 16, 1);
    reject_field(data, BBDT_SIZE, TREES + 16, 7);
    reject_field(data, BBDT_SIZE, TREE_SEED - 4, 2); // Yield in last empty slot.
    memset(data + LEMON_STOCK, 0, BBDT_SIZE - LEMON_STOCK);
    sign_save(data, BBDT_SIZE);
    reject(data, BBDT_SIZE); // Redundant extension.

    for (int i = 1; i < STORY_TREES; ++i) {
        Object tree = {APPLE_TREE + i % TREE_TYPES, 2 * (i % 12), 30 + 3 * (i / 12)};
        CHECK(day_build(&day, &town, tree));
    }
    day.market.elapsed = 1;
    for (int i = LEMON; i <= CITRUS_SLURVEY; ++i) day.kitchen.stock[i] = i - LEMON + 1;
    day.kitchen.jobs[27] = (Job){LEMONADE, 1};
    day.kitchen.jobs[40] = (Job){LIMEADE, 0};
    day.wishes[SANDY].food = LEMONADE;
    day.tree_seed = UINT32_C(0x79abcdef);
    day.trees[2].ticks = 1;
    roundtrip(&day);
    read_save(data, BBDT_SIZE, "BBDT");
    CHECK(data[TREE_SEED] == 0xef && data[TREE_SEED + 3] == 0x79);
    CHECK(data[TREE_SEED - TREE_BYTES] == LIME_TREE && data[SANDY_FOOD] == LEMONADE);
    CHECK(data[TREES + 2 * TREE_BYTES + 12] == 1);
    for (int i = 0; i < 6; ++i) CHECK(data[LEMON_STOCK + 4*i] == i + 1);
    reject(data, BBDT_SIZE - 1);
    reject(data, BBDT_SIZE + 1);
    reject_field(data, BBDT_SIZE, LEMON_STOCK + 20, UINT32_MAX);
    reject_field(data, BBDT_SIZE, TREES + TREE_BYTES + 4, 0); // Overlapping trees.
    data[TREE_SEED] ^= 1;
    reject(data, BBDT_SIZE); // Stale checksum on a valid unsigned seed.

    day_step(&day, 1);
    CHECK(!day.trees[2].ticks);
    int yield = day.trees[2].yield;
    FirstDay uninterrupted = day;
    roundtrip(&day);
    CHECK(day_harvest_tree(&day, 2) && day_harvest_tree(&uninterrupted, 2));
    CHECK(day.trees[2].ticks > 0 && day.kitchen.stock[LEMON] == 1 + yield);
    check_same(&day, &uninterrupted);
    roundtrip(&day);
    write_bytes(legacy, sizeof legacy);
    CHECK(day_load(&day, PATH_NAME));
    check_same(&day, &cold);
}

static void check_police(FirstDay day)
{
    unsigned char data[BBDU_SIZE + 1] = {0}, legacy[BBDT_SIZE];
    Town town;
    CHECK(day_town(&day, &town));
    FirstDay old = day;
    CHECK(day_build(&old, &town, (Object){APPLE_TREE,0,30}));
    old.saved_at = INT64_C(0x0123456789abcdef);
    old.saved_fast = true;
    old.cooldown[COOLDOWN_FIELDS_PAIR] = 37;
    roundtrip(&old);
    read_save(legacy, sizeof legacy, "BBDT");
    CHECK(legacy[COOLDOWN_OFFSET + 14 * 4] == 37);
    reject_field(legacy, sizeof legacy, LOT_BACKS + 4, 64);

    // A placed station alone requires BBDU, even while the builder is walking.
    CHECK(day_town(&day, &town));
    CHECK(day_begin_build(&day, &town, (Object){POLICE_STATION,23,5}, 1));
    day_build_step(&day, 7);
    day.visits[PATRICK] = 0;
    CHECK(day_send_builder(&day, POLICE_LOT));
    roundtrip(&day);
    read_save(data, BBDU_SIZE, "BBDU");
    CHECK(data[BUILDER] == (unsigned char)-39 && data[POLICE_ORIGIN] == 23);
    CHECK(data[POLICE_ORIGIN + 4] == 5 && data[POLICE_FLIP] == 1);
    CHECK(day.construction[POLICE_LOT] == build_ticks(POLICE_LOT) - 7);
    reject(data, BBDU_SIZE - 1);
    reject(data, BBDU_SIZE + 1);
    reject_field(data, BBDU_SIZE, POLICE_ORIGIN, TOWN_SIZE);
    reject_field(data, BBDU_SIZE, POLICE_FLIP, 2);
    reject_field(data, BBDU_SIZE, POLICE_BUILD, build_ticks(POLICE_LOT) + 1);
    reject_field(data, BBDU_SIZE, POLICE_WELCOME, 1);
    reject_field(data, BBDU_SIZE, POLICE_REWARD, 1);
    reject_field(data, BBDU_SIZE, TALL_RENT, 0);
    reject_field(data, BBDU_SIZE, SHORT_FOOD + 16, 1);
    memset(data + POLICE_ORIGIN, 255, 8);
    memset(data + POLICE_FLIP, 0, 8);
    memset(data + BUILDER, 0, 4);
    sign_save(data, BBDU_SIZE);
    reject(data, BBDU_SIZE); // Redundant extension without a station.

    CHECK(day_build_step(&day, MAX_BUILD_TICKS) == (UINT64_C(1) << POLICE_LOT));
    int station = day_lot_index(&day, POLICE_LOT);
    CHECK(day_move_facing(&day, &town, station, day.lots[POLICE_LOT], 3));
    ++day.kitchen.stock[day.wishes[OFFICER_TALL].food];
    CHECK(day_deliver(&day, OFFICER_TALL, 0, NULL));
    day_wish_step(&day, 17);
    day.police_rent[0] = 0;
    day.police_rent[1] = 123;
    day.visits[OFFICER_TALL] = -TRIP_LIMIT;
    day.visits[OFFICER_SHORT] = VISIT_TICKS;
    roundtrip(&day);
    read_save(data, BBDU_SIZE, "BBDU");
    CHECK(data[POLICE_FLIP] == 1 && data[LOT_BACKS + 4] == 64);
    CHECK(data[POLICE_WELCOME] == 1 && !data[POLICE_REWARD]);
    CHECK(!data[TALL_RENT] && data[SHORT_RENT] == 123);
    CHECK(data[TALL_FOOD + 8] == 1 && data[SHORT_FOOD + 12] == 17);
    reject_field(data, BBDU_SIZE, POLICE_WELCOME, 2);
    reject_field(data, BBDU_SIZE, POLICE_REWARD, 2);
    reject_field(data, BBDU_SIZE, TALL_RENT, UINT32_MAX);
    reject_field(data, BBDU_SIZE, SHORT_RENT, POLICE_RENT_TICKS + 1);
    reject_field(data, BBDU_SIZE, TALL_FOOD, FOOD_COUNT);
    reject_field(data, BBDU_SIZE, SHORT_FOOD + 4, INT_MAX);
    reject_field(data, BBDU_SIZE, SHORT_FOOD + 12, WISH_TICKS);
    reject_field(data, BBDU_SIZE, TALL_FOOD + 16, VISIT_TICKS + 1);

    day.police_welcome = 0;
    day.visits[OFFICER_TALL] = day.visits[OFFICER_SHORT] = 0;
    ++day.kitchen.stock[day.wishes[OFFICER_SHORT].food];
    CHECK(day_deliver(&day, OFFICER_SHORT, 0, NULL));
    CHECK(day_work_start(&day, OFFICER_TALL));
    CHECK(day_work_enter(&day, OFFICER_TALL));
    work_step(&day, 7);
    CHECK(day_work_start(&day, OFFICER_SHORT));
    roundtrip(&day);
    CHECK(day_work_enter(&day, OFFICER_SHORT));
    CHECK(work_step(&day, POLICE_JOB_TICKS - 7));
    roundtrip(&day);
    CHECK(day_work_claim(&day, OFFICER_TALL, NULL));
    roundtrip(&day);
    CHECK(day_police_claim(&day, NULL));
    roundtrip(&day);
    CHECK(!day_police_claim(&day, NULL));
    read_save(data, BBDU_SIZE, "BBDU");
    CHECK(!data[POLICE_WELCOME] && data[POLICE_REWARD] == 1);
    CHECK(data[TALL_JOB + 8] == 1 && data[TALL_JOB + 12] == (ACTIVITY_COOLDOWN_TICKS & 255));
    CHECK(data[SHORT_JOB + 4] == 7 && !data[SHORT_JOB + 12]);
    reject_field(data, BBDU_SIZE, TALL_JOB + 8, 0);
    reject_field(data, BBDU_SIZE, TALL_JOB + 12, ACTIVITY_COOLDOWN_TICKS + 1);
    reject_field(data, BBDU_SIZE, SHORT_JOB, WORK_SPAR);
    reject_field(data, BBDU_SIZE, SHORT_JOB + 4, POLICE_JOB_TICKS + 1);
    reject_field(data, BBDU_SIZE, SHORT_JOB + 12, 1);
    data[SHORT_JOB + 4] ^= 1;
    reject(data, BBDU_SIZE);

    // A legacy load must clear the entire officer state, even over a live station.
    write_bytes(legacy, sizeof legacy);
    CHECK(day_load(&day, PATH_NAME));
    check_same(&day, &old);
    CHECK(!day_placed(&day, POLICE_LOT) && !day.police_reward && !day.police_welcome);
    CHECK(day.police_rent[0] == POLICE_RENT_TICKS && day.police_rent[1] == POLICE_RENT_TICKS);
    CHECK(day_town(&day, &town));
    CHECK(day_build(&day, &town, (Object){POLICE_STATION,23,5}));
    roundtrip(&day);
    read_save(data, BBDU_SIZE, "BBDU");
    CHECK(!memcmp(data + TREES, legacy + TREES, POLICE_ORIGIN - TREES));
    CHECK(data[COOLDOWN_OFFSET + 14 * 4] == 37);
    reject_field(data, BBDU_SIZE, SAVED_FAST, 2);
    reject_field(data, BBDU_SIZE, TREE_SEED, 0);
}

static void check_kelp(FirstDay day)
{
    unsigned char data[BBDV_SIZE + 1] = {0}, legacy[BBDU_SIZE];
    Town town;
    CHECK(day_town(&day, &town));
    FirstDay old = day;
    CHECK(day_build(&old, &town, (Object){POLICE_STATION,23,5}));
    old.saved_at = INT64_C(0x0123456789abcdef);
    old.saved_fast = true;
    roundtrip(&old);
    read_save(legacy, sizeof legacy, "BBDU");
    reject_field(legacy, sizeof legacy, 44, FOOD_KELP); // Ready crop in old job 0.
    reject_field(legacy, sizeof legacy, SHORT_FOOD, KELP_SHAKE);

    // A crop alone must select V, without police, a stamp or a shake bar.
    CHECK(day_collect(&day, 0));
    CHECK(day_start(&day, 0, FOOD_KELP));
    roundtrip(&day);
    read_save(data, BBDV_SIZE, "BBDV");
    CHECK(data[44] == FOOD_KELP && data[SHAKE_ORIGIN] == 255);
    reject(data, BBDV_SIZE - 1);
    reject(data, BBDV_SIZE + 1);
    reject_field(data, BBDV_SIZE, KELP_STOCK, 1);
    day.kitchen.jobs[0].ticks = 0;
    roundtrip(&day);
    read_save(data, BBDV_SIZE, "BBDV");
    reject_field(data, BBDV_SIZE, 44, UINT32_MAX); // Redundant V.
    CHECK(day_collect(&day, 0));
    CHECK(day_sell(&day, FOOD_KELP, day.kitchen.stock[FOOD_KELP]));
    roundtrip(&day);
    read_save(data, BBDV_SIZE, "BBDV");
    CHECK(data[KELP_HARVESTS] == 1 && !data[KELP_STOCK]);

    day = old;
    day.harvests |= 32;
    CHECK(day_town(&day, &town));
    CHECK(day_build(&day, &town, (Object){CHUM_BUCKET,31,5}));
    day.kelp_harvests = 7;
    day.kitchen.stock[FOOD_KELP] = 14;
    CHECK(day_begin_build(&day, &town, (Object){KELPSHAKE,0,30}, 3));
    day.visits[PATRICK] = 0;
    CHECK(day_send_builder(&day, KELPSHAKE_LOT));
    roundtrip(&day);
    read_save(data, BBDV_SIZE, "BBDV");
    CHECK(!memcmp(data + SAVED_AT, legacy + SAVED_AT, SHAKE_ORIGIN - SAVED_AT));
    CHECK(data[BUILDER] == (unsigned char)-40 && data[SHAKE_ORIGIN + 4] == 30);
    CHECK(data[SHAKE_FLIP] == 1 && data[LOT_BACKS + 4] == 128);
    reject_field(data, BBDV_SIZE, SHAKE_ORIGIN, TOWN_SIZE);
    reject_field(data, BBDV_SIZE, SHAKE_FLIP, 2);
    reject_field(data, BBDV_SIZE, SHAKE_BUILD, build_ticks(KELPSHAKE_LOT) + 1);
    reject_field(data, BBDV_SIZE, SAVED_FAST, 2);
    CHECK(day_build_step(&day, MAX_BUILD_TICKS) == (UINT64_C(1) << KELPSHAKE_LOT));
    day.upgrades[SHAKE_BAR] = 2;
    day.boost[SHAKE_BAR] = 37;
    CHECK(day_start(&day, 43, KELP_SHAKE) && day_start(&day, 44, KELP_SHAKE));
    day.kitchen.jobs[43].ticks = 0;
    day.kitchen.stock[FOOD_KELP] -= 8;
    day.kitchen.stock[KELP_SHAKE] = day.shakes_made = 4;
    day.wishes[DAVE].food = KELP_SHAKE;
    day.wishes[DAVE].wait = 0;
    roundtrip(&day);
    read_save(data, BBDV_SIZE, "BBDV");
    CHECK(data[SHAKE_JOBS] == KELP_SHAKE && data[SHAKE_JOBS + 8] == KELP_SHAKE);
    CHECK(data[SHAKE_TIER] == 2 && data[SHAKE_BOOST] == 37);
    CHECK(data[KELP_STOCK] == 2 && data[SHAKE_STOCK] == 4 && data[SHAKES_MADE] == 4);
    reject_field(data, BBDV_SIZE, SHAKE_JOBS, FOOD_KELP);
    reject_field(data, BBDV_SIZE, SHAKE_JOBS + 12, INT_MAX);
    reject_field(data, BBDV_SIZE, SHAKE_TIER, 4);
    reject_field(data, BBDV_SIZE, SHAKE_BOOST, BOOST_MAX_TICKS + 1);
    reject_field(data, BBDV_SIZE, KELP_HARVESTS, 0);
    reject_field(data, BBDV_SIZE, SHAKES_MADE, 3);
    reject_field(data, BBDV_SIZE, SHAKE_STOCK, UINT32_MAX);

    CHECK(day_deliver(&day, DAVE, day.wishes[DAVE].served, NULL));
    roundtrip(&day);
    CHECK(day.shake_window[DAVE] == SHAKE_WINDOW);
    day.wishes[DAVE].food = KELP_SHAKE;
    day.wishes[DAVE].wait = 0;
    CHECK(day_deliver(&day, DAVE, day.wishes[DAVE].served, NULL));
    day.wishes[PATRICK].food = KELP_SHAKE;
    day.wishes[PATRICK].wait = 0;
    CHECK(day_deliver(&day, PATRICK, day.wishes[PATRICK].served, NULL));
    day_step(&day, 13);
    roundtrip(&day);
    read_save(data, BBDV_SIZE, "BBDV");
    CHECK(data[SHAKES_SERVED] == 3 && data[KELP_FURRY] == 1);
    CHECK(data[WINDOWS + 4 * PATRICK] == ((SHAKE_WINDOW - 13) & 255));
    CHECK(data[FUR_TIMERS + 4 * DAVE] == ((FUR_TICKS - 13) & 255));
    reject_field(data, BBDV_SIZE, SHAKES_SERVED, 2);
    reject_field(data, BBDV_SIZE, KELP_FURRY, 2);
    reject_field(data, BBDV_SIZE, KELP_RECOVERED, 2);
    reject_field(data, BBDV_SIZE, KELP_REWARD, 1);
    reject_field(data, BBDV_SIZE, WINDOWS + 4 * PATRICK, SHAKE_WINDOW + 1);
    reject_field(data, BBDV_SIZE, WINDOWS + 4 * DAVE, 1);
    reject_field(data, BBDV_SIZE, FUR_TIMERS + 4 * DAVE, FUR_TICKS + 1);
    reject_field(data, BBDV_SIZE, FUR_TIMERS + 4 * OFFICER_SHORT, 1);
    data[FUR_TIMERS + 4 * DAVE] ^= 1;
    reject(data, BBDV_SIZE);
    FirstDay active = day;
    day_step(&day, day.fur_ticks[DAVE]);
    roundtrip(&day);
    CHECK(day_kelp_claim(&day, NULL));
    roundtrip(&day);
    CHECK(!day_kelp_claim(&day, NULL));
    read_save(data, BBDV_SIZE, "BBDV");
    CHECK(data[KELP_RECOVERED] == 1 && data[KELP_REWARD] == 1);
    reject_field(data, BBDV_SIZE, KELP_REWARD, 2);

    write_bytes(legacy, sizeof legacy);
    CHECK(day_load(&active, PATH_NAME) && day_load(&day, PATH_NAME));
    check_same(&old, &active);
    check_same(&old, &day);
    roundtrip(&day);
    read_save(data, BBDU_SIZE, "BBDU");
    CHECK(!memcmp(data, legacy, BBDU_SIZE));
}

static void check_early_walk(FirstDay day)
{
    unsigned char data[BBDX_SIZE + 1] = {0};
    CHECK(!day_built(&day, NET_LOT) && !day_placed(&day, TICKI_LOT));
    CHECK(day_leash_start(&day, LEASH_GARY));
    day_step(&day, 17);
    roundtrip(&day);
    read_save(data, BBDX_SIZE, "BBDX");
    CHECK(data[TICKI_ORIGIN] == 255 && data[WALK_KIND] == LEASH_GARY);
    CHECK(day.leash.ticks == LEASH_TICKS - 17);
    reject(data, BBDX_SIZE - 1);
    reject(data, BBDX_SIZE + 1);
    reject_field(data, BBDX_SIZE, WALK_KIND, LEASH_NONE);
    reject_field(data, BBDX_SIZE, WALK_KIND, LEASH_COUNT);
    reject_field(data, BBDX_SIZE, WALK_KIND, UINT32_MAX);
    reject_field(data, BBDX_SIZE, WALK_KIND, LEASH_JELLY); // No store
    reject_field(data, BBDX_SIZE, WALK_TICKS, LEASH_TICKS + 1);
    reject_field(data, BBDX_SIZE, WALK_TICKS, UINT32_MAX);
    reject_field(data, BBDX_SIZE, GARY_DONE, UINT32_MAX);
    reject_field(data, BBDX_SIZE, JELLY_DONE, 1);
    reject_field(data, BBDX_SIZE, TICKI_FLIP, 1);
    reject_field(data, BBDX_SIZE, TRIP_MET, 1);
    data[WALK_TICKS] ^= 1;
    reject(data, BBDX_SIZE);
    data[3] = 'Y';
    sign_save(data, BBDX_SIZE);
    reject(data, BBDX_SIZE);

    day_step(&day, day.leash.ticks);
    roundtrip(&day);
    read_save(data, BBDX_SIZE, "BBDX");
    CHECK(data[WALK_KIND] == LEASH_GARY && !day.leash.ticks);
    reject_field(data, BBDX_SIZE, WALK_KIND, LEASH_NONE); // Redundant X
    CHECK(day_save(&day, OTHER_PATH));
    FirstDay pending = day;
    CHECK(day_leash_claim(&day, LEASH_GARY, NULL));
    roundtrip(&day);
    CHECK(!day_leash_claim(&day, LEASH_GARY, NULL));
    read_save(data, BBDX_SIZE, "BBDX");
    CHECK(!data[WALK_KIND] && data[GARY_DONE] == 1 && !data[JELLY_DONE]);
    CHECK(day.leash.cooldown[0] == ACTIVITY_COOLDOWN_TICKS);
    reject_field(data, BBDX_SIZE, GARY_COOLDOWN, ACTIVITY_COOLDOWN_TICKS + 1);
    reject_field(data, BBDX_SIZE, WALK_KIND, LEASH_GARY); // Same walk cooling down
    day_step(&day, ACTIVITY_COOLDOWN_TICKS);
    roundtrip(&day);
    read_save(data, BBDX_SIZE, "BBDX"); // Only Gary's history remains.
    CHECK(!day.leash.cooldown[0] && day.leash.done[0] == 1);
    FirstDay loaded;
    CHECK(day_load(&loaded, OTHER_PATH));
    check_same(&pending, &loaded);
    CHECK(day_load(&loaded, PATH_NAME));
    check_same(&day, &loaded);
}

static void check_island_walk(FirstDay day)
{
    unsigned char legacy[BBDW_SIZE], data[BBDX_SIZE];
    roundtrip(&day);
    read_save(legacy, sizeof legacy, "BBDW");
    FirstDay before = day;
    CHECK(day_leash_start(&day, LEASH_JELLY));
    roundtrip(&day);
    read_save(data, sizeof data, "BBDX");
    CHECK(!memcmp(data + 4, legacy + 4, BBDW_SIZE - 8));
    CHECK(data[WALK_KIND] == LEASH_JELLY && day.leash.ticks == LEASH_TICKS);
    reject_field(data, sizeof data, TRIP_PHASE, TIKI_EXPLORE);
    reject_field(data, sizeof data, JELLY_DONE, UINT32_MAX);
    reject_field(data, sizeof data, GARY_COOLDOWN, 1); // No Gary claim
    data[3] = 'W';
    sign_save(data, sizeof data);
    reject(data, sizeof data); // Older version with appended walk fields
    day_step(&day, LEASH_TICKS);
    roundtrip(&day);
    CHECK(day_leash_claim(&day, LEASH_JELLY, NULL));
    roundtrip(&day);
    read_save(data, sizeof data, "BBDX");
    CHECK(!data[GARY_DONE] && data[JELLY_DONE] == 1);
    CHECK(!day.leash.cooldown[0] && day.leash.cooldown[1] == ACTIVITY_COOLDOWN_TICKS);
    reject_field(data, sizeof data, JELLY_COOLDOWN, UINT32_MAX);
    reject_field(data, sizeof data, JELLY_COOLDOWN, ACTIVITY_COOLDOWN_TICKS + 1);
    FirstDay history = day;
    day_step(&history, ACTIVITY_COOLDOWN_TICKS);
    roundtrip(&history);
    read_save(data, sizeof data, "BBDX"); // Jellyfish history alone selects X over W.
    CHECK(day_leash_start(&day, LEASH_GARY));
    day_step(&day, 5);
    roundtrip(&day);
    CHECK(day.leash.cooldown[1] == ACTIVITY_COOLDOWN_TICKS - 5);

    write_bytes(legacy, sizeof legacy);
    CHECK(day_load(&day, PATH_NAME));
    check_same(&before, &day);
    roundtrip(&day);
    read_save(data, sizeof legacy, "BBDW");
    CHECK(!memcmp(data, legacy, sizeof legacy));
}

static void check_ticki_visitors(FirstDay day)
{
    unsigned char data[BBDY_SIZE + 1] = {0}, legacy[BBDX_SIZE];
    for (int walk = 0; walk <= 1; ++walk) {
        FirstDay bob = day;
        if (walk) bob.leash.done[0] = 1;
        CHECK(day_tiki_visit(&bob));
        size_t size = walk ? BBDX_SIZE : BBDW_SIZE;
        const char *tag = walk ? "BBDX" : "BBDW";
        roundtrip(&bob);
        CHECK(bob.tiki.visitor == SPONGEBOB);
        read_save(legacy, size, tag);
        roundtrip(&bob);
        read_save(data, size, tag);
        CHECK(!memcmp(data, legacy, size));
    }

    day.visits[SQUIDWARD] = 0;
    day.squidward_rent = 1;
    day.wishes[SQUIDWARD] = (Wish){.food=TOAST};
    day.wish_age[SQUIDWARD] = WISH_TICKS - 1;
    CHECK(day_tiki_visit_for(&day, SQUIDWARD));
    roundtrip(&day);
    read_save(data, BBDY_SIZE, "BBDY");
    CHECK(data[TRIP_VISITOR] == SQUIDWARD && !data[WALK_KIND]);
    reject(data, BBDY_SIZE - 1);
    reject(data, BBDY_SIZE + 1);
    reject_field(data, BBDY_SIZE, TRIP_VISITOR, 0);
    reject_field(data, BBDY_SIZE, TRIP_VISITOR, SPONGEBOB); // Redundant Y
    reject_field(data, BBDY_SIZE, TRIP_VISITOR, PATRICK);
    reject_field(data, BBDY_SIZE, TRIP_VISITOR, UINT32_MAX);
    CHECK(day_leash_start(&day, LEASH_GARY));
    day_step(&day, TIKI_TRAVEL);
    CHECK(day_tiki_meet(&day, TIKI_COUNT - 1));
    roundtrip(&day);
    CHECK(day.visits[SQUIDWARD] == -1 && day.wish_age[SQUIDWARD] == WISH_TICKS - 1);
    read_save(data, BBDY_SIZE, "BBDY");
    CHECK(data[WALK_KIND] == LEASH_GARY && data[TRIP_MET+1] == 32);
    reject_field(data, BBDY_SIZE, TRIP_PHASE, TIKI_HOME);
    reject_field(data, BBDY_SIZE, TRIP_MET, 1u << TIKI_COUNT);
    reject_field(data, BBDY_SIZE, WALK_TICKS, LEASH_TICKS + 1);
    CHECK(day_tiki_start(&day));
    roundtrip(&day);
    CHECK(day.tiki.ticks == 300*SIM_HZ);
    read_save(data, BBDY_SIZE, "BBDY");
    reject_field(data, BBDY_SIZE, TRIP_TICKS, 300*SIM_HZ + 1);
    // Older BBDY trips with at most three minutes left still resume as saved.
    day_step(&day, 120*SIM_HZ);
    roundtrip(&day);
    CHECK(day.tiki.ticks == TIKI_TICKS);
    day_step(&day, TIKI_TICKS - 1);
    roundtrip(&day);
    CHECK(day.tiki.ticks == 1 && day_step(&day, 1));
    roundtrip(&day);
    CHECK(day_tiki_claim(&day, NULL) && !day.leash.ticks && day.leash.kind == LEASH_GARY);
    roundtrip(&day);
    CHECK(!day_tiki_claim(&day, NULL) && tiki_busy(&day, SQUIDWARD));
    day_step(&day, TIKI_TRAVEL);
    roundtrip(&day);
    read_save(data, BBDX_SIZE, "BBDX");
    CHECK(!day.tiki.visitor && day.tiki.done == 1 && day_hungry(&day, SQUIDWARD));
    CHECK(day.tiki.cooldown == ACTIVITY_COOLDOWN_TICKS - TIKI_TRAVEL);
}

static void check_lagoon_save(FirstDay day)
{
    unsigned char data[BBDZ_SIZE + 1] = {0}, legacy[BBDV_SIZE];
    roundtrip(&day);
    read_save(legacy, sizeof legacy, "BBDV");
    CHECK(day_lagoon_visit(&day, SPONGEBOB));
    roundtrip(&day);
    read_save(data, BBDZ_SIZE, "BBDZ");
    CHECK(!data[TRIP_VISITOR] && data[LAGOON_PHASE] == LAGOON_ARRIVING);
    CHECK(data[LAGOON_VISITOR] == SPONGEBOB && day.lagoon.ticks == LAGOON_TRAVEL);
    reject(data, BBDZ_SIZE - 1);
    reject(data, BBDZ_SIZE + 1);
    reject_field(data, BBDZ_SIZE, TRIP_VISITOR, SQUIDWARD);
    reject_field(data, BBDZ_SIZE, LAGOON_PHASE, LAGOON_RETURN + 1);
    reject_field(data, BBDZ_SIZE, LAGOON_PHASE, UINT32_MAX);
    reject_field(data, BBDZ_SIZE, LAGOON_TIMER, 0);
    reject_field(data, BBDZ_SIZE, LAGOON_TIMER, LAGOON_TRAVEL + 1);
    reject_field(data, BBDZ_SIZE, LAGOON_TIMER, UINT32_MAX);
    reject_field(data, BBDZ_SIZE, LAGOON_VISITOR, RESIDENT_COUNT);
    reject_field(data, BBDZ_SIZE, LAGOON_VISITOR, PEARL);
    reject_field(data, BBDZ_SIZE, LAGOON_VISITOR, UINT32_MAX);
    reject_field(data, BBDZ_SIZE, LAGOON_VISITOR, PLANKTON); // Not moved in
    reject_field(data, BBDZ_SIZE, DANCE_JOB, WORK_READY);
    memset(data + LAGOON_PHASE, 0, 12);
    sign_save(data, BBDZ_SIZE);
    reject(data, BBDZ_SIZE); // Redundant Z
    day.lagoon = (LagoonTrip){0};
    roundtrip(&day);
    read_save(data, sizeof legacy, "BBDV");
    CHECK(!memcmp(data, legacy, sizeof legacy));

    CHECK(day_lagoon_visit(&day, KRABS)); // Resident zero is a valid guest.
    day_step(&day, LAGOON_TRAVEL);
    roundtrip(&day);
    CHECK(day.lagoon.phase == LAGOON_STROLL && day.lagoon.ticks == LAGOON_TICKS);
    read_save(data, BBDZ_SIZE, "BBDZ");
    reject_field(data, BBDZ_SIZE, LAGOON_TIMER, LAGOON_TICKS + 1);
    reject_field(data, BBDZ_SIZE, LAGOON_DEPARTURE, 1);
    day_step(&day, 7*SIM_HZ);
    CHECK(day_lagoon_return(&day));
    CHECK(day.lagoon.departure == LAGOON_TICKS-7*SIM_HZ);
    day_step(&day, LAGOON_TRAVEL - 1);
    roundtrip(&day);
    CHECK(day.lagoon.phase == LAGOON_RETURN && day.lagoon.ticks == 1);
    read_save(data, BBDZ_SIZE, "BBDZ");
    reject_field(data, BBDZ_SIZE, LAGOON_DEPARTURE, LAGOON_TICKS + 1);
    reject_field(data, BBDZ_SIZE, LAGOON_TIMER, LAGOON_TRAVEL + 1);
    day_step(&day, 1);
    roundtrip(&day);
    read_save(data, sizeof legacy, "BBDV");
}

static void check_lagoon_island(FirstDay day)
{
    unsigned char data[BBDZ_SIZE];
    CHECK(day_lagoon_visit(&day, PATRICK));
    FirstDay bob = day;
    CHECK(day_tiki_visit(&bob));
    roundtrip(&bob);
    read_save(data, sizeof data, "BBDZ");
    CHECK(data[TRIP_VISITOR] == SPONGEBOB && data[LAGOON_VISITOR] == PATRICK);
    reject_field(data, sizeof data, TRIP_VISITOR, 0);
    reject_field(data, sizeof data, TRIP_VISITOR, UINT32_MAX);
    reject_field(data, sizeof data, LAGOON_VISITOR, SPONGEBOB);

    day.visits[SQUIDWARD] = 0;
    day.squidward_rent = 1;
    CHECK(day_tiki_visit_for(&day, SQUIDWARD));
    CHECK(day_leash_start(&day, LEASH_GARY));
    day_step(&day, TIKI_TRAVEL);
    CHECK(day_tiki_start(&day));
    roundtrip(&day);
    read_save(data, sizeof data, "BBDZ");
    CHECK(data[TRIP_VISITOR] == SQUIDWARD && data[WALK_KIND] == LEASH_GARY);
    CHECK(day.tiki.ticks == 300*SIM_HZ && day.lagoon.ticks == LAGOON_TICKS);
    reject_field(data, sizeof data, LAGOON_VISITOR, SQUIDWARD);
    reject_field(data, sizeof data, LAGOON_VISITOR, SPONGEBOB);
    reject_field(data, sizeof data, TRIP_VISITOR, PATRICK);
    reject_field(data, sizeof data, WALK_TICKS, LEASH_TICKS + 1);
    day_step(&day, LAGOON_TICKS + LAGOON_TRAVEL);
    roundtrip(&day);
    read_save(data, BBDY_SIZE, "BBDY");
    CHECK(day.lagoon.phase == LAGOON_HOME && day.tiki.visitor == SQUIDWARD);
}

static void check_field_targets(FirstDay day)
{
    unsigned char data[BBE0_SIZE + 1] = {0}, legacy[BBDZ_SIZE];
    CHECK(day_fields_target(&day, SPONGEBOB, false, 0));
    roundtrip(&day);
    read_save(data, BBE0_SIZE, "BBE0");
    CHECK(data[FIRST_TARGET] == 1 && !data[SECOND_TARGET] && !data[LAGOON_PHASE]);
    reject(data, BBE0_SIZE - 1);
    reject(data, BBE0_SIZE + 1);
    reject_field(data, BBE0_SIZE, FIRST_TARGET, 0); // redundant extension
    reject_field(data, BBE0_SIZE, FIRST_TARGET, UINT32_MAX);
    reject_field(data, BBE0_SIZE, FIRST_TARGET, FIELD_SWIMMERS + 1);
    reject_field(data, BBE0_SIZE, FIRST_TARGET, 3); // blue ID on a pink trip
    reject_field(data, BBE0_SIZE, SECOND_TARGET, 2); // empty slot
    reject_field(data, BBE0_SIZE, FIRST_FINISH, 1); // too early to lock the sweep
    reject_field(data, BBE0_SIZE, SECOND_FINISH, 1); // no target
    reject_field(data, BBE0_SIZE, FIRST_TRIP + 4, 0); // finished trip
    data[FIRST_TARGET] = 2;
    reject(data, BBE0_SIZE); // valid pink ID, stale checksum

    CHECK(!fishing_step(&day, 1));
    CHECK(day_fields_target(&day, PATRICK, false, 9));
    day.visits[SQUIDWARD] = 0;
    day.squidward_rent = 1;
    CHECK(day_tiki_visit_for(&day, SQUIDWARD));
    CHECK(day_lagoon_visit(&day, KRABS));
    day.saved_at = 100;
    roundtrip(&day);
    read_save(data, BBE0_SIZE, "BBE0");
    CHECK(data[FIRST_TARGET] == 1 && data[SECOND_TARGET] == 10);
    CHECK(data[TRIP_VISITOR] == SQUIDWARD && data[LAGOON_PHASE] != LAGOON_HOME);
    reject_field(data, BBE0_SIZE, SECOND_TARGET, 1); // same pink swimmer twice

    // The identical BBDZ payload without target IDs remains untargeted on reload.
    memcpy(data, "BBDZ", 4);
    sign_save(data, BBDZ_SIZE);
    write_bytes(data, BBDZ_SIZE);
    FirstDay old = day;
    CHECK(day_load(&old, PATH_NAME) && !old.field_target[0] && !old.field_target[1]);
    CHECK(old.trips[0].fields && old.trips[1].fields);
    roundtrip(&old);
    read_save(legacy, BBDZ_SIZE, "BBDZ");
    CHECK(!memcmp(data, legacy, BBDZ_SIZE));

    day_elapsed(&day, 100 + FIELDS_TICKS - 3 * SIM_HZ * 20);
    day.field_finish[0] = 1;
    day.field_finish[1] = 3 * SIM_HZ + 1;
    roundtrip(&day);
    read_save(data, BBE0_SIZE, "BBE0");
    CHECK(data[FIRST_FINISH] == 1 && data[SECOND_FINISH] == 3 * SIM_HZ + 1);
    reject_field(data, BBE0_SIZE, FIRST_FINISH, UINT32_MAX);
    reject_field(data, BBE0_SIZE, SECOND_FINISH, 3 * SIM_HZ + 2);
    reject_field(data, BBE0_SIZE, SECOND_TRIP + 4, 3 * SIM_HZ * 20 + 1);
    reject_field(data, BBE0_SIZE, FIRST_TARGET, 0); // locked untargeted trip
    // Migrate a reopened BBE0 with two locked sweeps and a Lagoon visitor.
    FirstDay claimed = day;
    CHECK(claimed.lagoon.phase != LAGOON_HOME);
    CHECK(day_daily_claim(&claimed, 20261216, NULL));
    roundtrip(&claimed);
    unsigned char daily[BBE1_SIZE];
    read_save(daily, sizeof daily, "BBE1");
    CHECK(!memcmp(daily + LAGOON_PHASE, data + LAGOON_PHASE, DAILY_DATE - LAGOON_PHASE));
    reject_field(daily, sizeof daily, FIRST_TARGET, 0);
    day_elapsed(&claimed, 100 + FIELDS_TICKS);
    CHECK(!claimed.field_target[0] && !claimed.field_target[1]);
    roundtrip(&claimed);
    read_save(daily, sizeof daily, "BBE1");
    CHECK(!day_daily_claim(&claimed, 20261216, NULL));
    day_elapsed(&day, day.saved_at + SIM_HZ);
    CHECK(day.field_finish[0] == 1 && day.field_finish[1] == 2 * SIM_HZ + 1);
    day_elapsed(&day, day.saved_at + 3 * SIM_HZ);
    roundtrip(&day);
    CHECK(day.field_finish[0] == 1 && day.field_finish[1] == 1);
    day_elapsed(&day, 100 + FIELDS_TICKS - 1);
    CHECK(!day.field_target[0] && day.field_target[1] == 10);
    CHECK(!day.field_finish[0] && day.field_finish[1] == 1);
    roundtrip(&day);
    read_save(data, BBE0_SIZE, "BBE0");
    day_elapsed(&day, 100 + FIELDS_TICKS);
    CHECK(!day.field_target[1] && !day.field_finish[1] && day_fish_yield(&day.trips[1]) == 3);
    roundtrip(&day);
    read_save(data, BBDZ_SIZE, "BBDZ");
}

static void check_ticki(FirstDay day)
{
    unsigned char data[BBDW_SIZE + 1] = {0}, legacy[BBDV_SIZE];
    Town town;
    CHECK(day_town(&day, &town));
    CHECK(day_build(&day, &town, (Object){TICKI_SIGN,27,5}));
    roundtrip(&day); // The sign alone requires W, even without kelp.
    read_save(data, BBDW_SIZE, "BBDW");
    CHECK(data[TICKI_ORIGIN] == 27 && data[TICKI_ORIGIN + 4] == 5 && !data[TICKI_FLIP]);
    reject(data, BBDW_SIZE - 1);
    reject(data, BBDW_SIZE + 1);
    reject_field(data, BBDW_SIZE, TICKI_ORIGIN, TOWN_SIZE);
    reject_field(data, BBDW_SIZE, TICKI_ORIGIN, 0); // Market
    reject_field(data, BBDW_SIZE, TICKI_FLIP, 2);
    reject_field(data, BBDW_SIZE, LOT_BACKS + 4, 1u << (TICKI_LOT - 32));
    reject_field(data, BBDW_SIZE, TRIP_PHASE, TIKI_RETURN + 1);
    reject_field(data, BBDW_SIZE, TRIP_PHASE, UINT32_MAX);
    reject_field(data, BBDW_SIZE, TRIP_TICKS, 1);
    reject_field(data, BBDW_SIZE, TRIP_COOLDOWN, 1);
    reject_field(data, BBDW_SIZE, TRIP_DONE, UINT32_MAX);
    reject_field(data, BBDW_SIZE, TICKI_FLIPS, UINT32_C(1) << 31);
    reject_field(data, BBDW_SIZE, TICKI_BACKS, 1);
    memset(data + FIELDS_ORIGIN, 255, 8);
    sign_save(data, BBDW_SIZE);
    reject(data, BBDW_SIZE); // Missing prerequisite
    memset(data + FIELDS_ORIGIN, 0, 8);
    memset(data + TICKI_ORIGIN, 255, 8);
    sign_save(data, BBDW_SIZE);
    reject(data, BBDW_SIZE); // Redundant W

    // Keep all three sets of site masks independent, including unsigned bit 31.
    day.lot_flips |= UINT64_C(1) << TICKI_LOT;
    CHECK(day_collect(&day, 0) && day_start(&day, 0, FOOD_KELP));
    CHECK(day_build(&day, &town, (Object){GOO_SIGN,31,5}));
    CHECK(day_site_place_facing(&day, MEADOW, SITE_TRAP, (Cell){4,5}, -1, 2));
    CHECK(day_site_place_facing(&day, LAGOON, SITE_TOWER, (Cell){4,5}, -1, 3));
    FirstDay old = day;
    old.lots[TICKI_LOT] = (Cell){-1,-1};
    old.lot_flips &= ~(UINT64_C(1) << TICKI_LOT);
    roundtrip(&old);
    read_save(legacy, sizeof legacy, "BBDV");
    reject_field(legacy, sizeof legacy, LOT_BACKS + 4, 1u << (TICKI_LOT - 32));
    reject_field(legacy, sizeof legacy, LAGOON_SITES, SITE_BUBBLES);
    check_lagoon_save(old);
    CHECK(day_site_place_facing(&day, TICKI, SITE_TORCH, (Cell){0,0}, -1, 1));
    day.sites[TICKI][31] = (Site){SITE_BUBBLES, 12, 13, 0, 0};
    day.site_flips[TICKI] |= UINT32_C(1) << 31;
    day.site_backs[TICKI] = UINT32_C(1) << 31;
    check_island_walk(day);
    check_ticki_visitors(day);
    check_lagoon_island(day);
    check_field_targets(day);
    roundtrip(&day);
    read_save(data, BBDW_SIZE, "BBDW");
    CHECK(data[TICKI_FLIP] == 1 && data[TICKI_SITES] == SITE_TORCH);
    CHECK(data[TICKI_FLIPS] == 1 && data[TICKI_FLIPS+3] == 128 && data[TICKI_BACKS+3] == 128);
    CHECK(data[MEADOW_BACKS] == 1 && !data[MEADOW_FLIPS] && data[LAGOON_FLIPS] == 1);
    enum { STAND = TICKI_SITES + 31 * SITE_BYTES };
    CHECK(data[STAND] == SITE_BUBBLES && data[STAND+4] == 12 && data[STAND+8] == 13);
    reject_field(data, BBDW_SIZE, STAND, SITE_COUNT);
    reject_field(data, BBDW_SIZE, TICKI_SITES, SITE_HIVE);
    reject_field(data, BBDW_SIZE, TICKI_SITES + 12, 1);
    reject_field(data, BBDW_SIZE, STAND + 16, 1);
    reject_field(data, BBDW_SIZE, TICKI_FLIPS, 1); // Unturned stand overhangs.
    reject_field(data, BBDW_SIZE, TICKI_BACKS, 1); // Torch has no rear view.
    reject_field(data, BBDW_SIZE, STAND + 4, 13);
    data[STAND + 8] = 2;
    reject_field(data, BBDW_SIZE, STAND + 4, 3); // Second cell enters reserved center.
    data[STAND + 8] = 13;
    data[TICKI_BACKS+3] ^= 128;
    reject(data, BBDW_SIZE); // Bad checksum on otherwise legal facing
    data[3] = 'X';
    sign_save(data, BBDW_SIZE);
    reject(data, BBDW_SIZE);

    CHECK(day_tiki_visit(&day));
    day_step(&day, 1);
    roundtrip(&day);
    read_save(data, BBDW_SIZE, "BBDW");
    CHECK(data[TRIP_PHASE] == TIKI_ARRIVING && data[TRIP_TICKS] == TIKI_TRAVEL - 1);
    reject_field(data, BBDW_SIZE, TRIP_TICKS, 0);
    reject_field(data, BBDW_SIZE, TRIP_TICKS, TIKI_TRAVEL + 1);
    day_step(&day, TIKI_TRAVEL - 1);
    CHECK(day.tiki.phase == TIKI_EXPLORE);
    CHECK(day_tiki_meet(&day, 0) && day_tiki_meet(&day, TIKI_COUNT - 1));
    roundtrip(&day);
    CHECK(!day_tiki_meet(&day, 0));
    read_save(data, BBDW_SIZE, "BBDW");
    CHECK(data[TRIP_MET] == 1 && data[TRIP_MET + 1] == 32);
    reject_field(data, BBDW_SIZE, TRIP_MET, 1u << TIKI_COUNT);
    reject_field(data, BBDW_SIZE, TRIP_MET, UINT32_MAX);
    CHECK(day_tiki_start(&day));
    day_step(&day, 1);
    roundtrip(&day);
    read_save(data, BBDW_SIZE, "BBDW");
    CHECK(data[TRIP_PHASE] == TIKI_SING && day.tiki.ticks == TIKI_TICKS - 1);
    reject_field(data, BBDW_SIZE, TRIP_TICKS, TIKI_TICKS + 1);
    reject_field(data, BBDW_SIZE, TRIP_TICKS, 0);
    day_step(&day, TIKI_TICKS - 1);
    roundtrip(&day);
    CHECK(day.tiki.phase == TIKI_READY && day_tiki_claim(&day, NULL));
    roundtrip(&day);
    CHECK(!day_tiki_claim(&day, NULL));
    read_save(data, BBDW_SIZE, "BBDW");
    CHECK(data[TRIP_DONE] == 1 && day.tiki.cooldown == ACTIVITY_COOLDOWN_TICKS);
    reject_field(data, BBDW_SIZE, TRIP_COOLDOWN, ACTIVITY_COOLDOWN_TICKS + 1);
    reject_field(data, BBDW_SIZE, TRIP_DONE, 0);
    CHECK(day.tiki.phase == TIKI_RETURN);
    day_step(&day, TIKI_TRAVEL - 1);
    roundtrip(&day);
    CHECK(day.tiki.phase == TIKI_RETURN && day.tiki.ticks == 1);
    day_step(&day, 1);
    roundtrip(&day);
    CHECK(day.tiki.phase == TIKI_HOME && day.tiki.done == 1);

    write_bytes(legacy, sizeof legacy);
    CHECK(day_load(&day, PATH_NAME));
    check_same(&old, &day);
    roundtrip(&day);
    read_save(data, sizeof legacy, "BBDV");
    CHECK(!memcmp(data, legacy, sizeof legacy));
}

static void check_expanded_town(FirstDay day)
{
    unsigned char data[BBD7_SIZE];
    read_save(data, sizeof data, "BBD7"); // catch history after cooldown expiry
    CHECK(data[FISHING_DONE] == day.fishing_done && day.fishing_done > 0);
    CHECK(data[NET_OFFSET] == 9 && data[GROWTH_OFFSET] == 150);
    reject_field(data, sizeof data, DESTINATIONS + 4, 1); // no Fields sign yet

    day.sectors = 0xffff;
    day.kitchen.xp = day.kitchen.coins = 1000000;
    day.lots[FIELDS_LOT] = (Cell){0,0};
    day.lots[SANDY_LOT] = (Cell){18,0};
    day.lots[JUDY_LOT] = (Cell){25,0};
    day.lots[HARRY_LOT] = (Cell){30,0};
    day.lots[MARKET_LOT] = (Cell){0,5};
    day.lots[JUICE_LOT] = (Cell){4,5};
    day.lots[POSTER_LOT] = (Cell){0,11};
    day.lots[STAND_LOT] = (Cell){3,11};
    day.lots[SIGN_LOT] = (Cell){6,11};
    day.lots[HAMMOCK_LOT] = (Cell){0,15};
    check_market(day);
    check_orchard(day);
    check_pearl_legacy(day);
    check_police(day);
    check_kelp(day);
    check_ticki(day);
    for (int i = 0; i < LIGHT_LIMIT; ++i) {
        day.lights[i] = (Object){light_kinds[i % LIGHT_COUNT], 2 * (i % 12), 30 + 3 * (i / 12)};
        day.light_modes[i] = i % 11;
    }
    for (int i = SANDY; i <= HARRY; ++i) {
        ++day.kitchen.stock[day.wishes[i].food];
        CHECK(day_deliver(&day, i, 0, NULL));
        if (day.wishes[i].food == TOAST) day.wishes[i].food = SALAD; // Pre-BBDF menu
        day_step(&day, i);
    }
    day.visits[SANDY] = -TRIP_LIMIT;
    day.visits[HARRY] = VISIT_TICKS - 1;
    for (int food = APPLE; food <= ORANGE_JUICE; ++food) day.kitchen.stock[food] = food;
    CHECK(day_start(&day, 25, APPLE));
    CHECK(day_start(&day, 26, FOOD_ORANGE));
    CHECK(day_start(&day, 27, APPLE_JUICE));
    CHECK(day_start(&day, 28, ORANGE_JUICE));
    CHECK(day_fields_start(&day, PATRICK, false));
    CHECK(day_work_start(&day, SPONGEBOB) && day_work_enter(&day, SPONGEBOB));
    day_step(&day, 13);
    CHECK(day_quest_claim(&day, 0, NULL));
    roundtrip_arrivals(&day);
    read_save(data, sizeof data, "BBD7");
    CHECK(data[FIELDS_ORIGIN] == 0 && data[FIELDS_ORIGIN + 8] == 18);
    CHECK(data[SANDY_FOOD] == day.wishes[SANDY].food);
    CHECK(data[APPLE_STOCK] == day.kitchen.stock[APPLE]);
    CHECK(data[FRUIT_JOB] == APPLE && data[FRUIT_JOB + 24] == ORANGE_JUICE);
    CHECK(data[DESTINATIONS] == 0 && data[DESTINATIONS + 4] == 1);
    CHECK(data[DANCE_JOB] == WORK_INSIDE && data[QUEST_BITS] == 1);
    check_full_decor(day);
    check_home_jobs(day);
    check_destinations(day);
    reject_field(data, sizeof data, FIELDS_ORIGIN, 18); // overlaps the Treedome
    reject_field(data, sizeof data, SANDY_FOOD, FOOD_COUNT);
    reject_field(data, sizeof data, SANDY_FOOD, SEA_SIR_SALAD);
    reject_field(data, sizeof data, OVEN_JOB, CROUTONS);
    reject_field(data, sizeof data, SANDY_FOOD + 12, UINT32_MAX);
    reject_field(data, sizeof data, SANDY_FOOD + 16, VISIT_TICKS + 1);
    reject_field(data, sizeof data, APPLE_STOCK, UINT32_MAX);
    reject_field(data, sizeof data, FRUIT_JOB, APPLE_JUICE);
    reject_field(data, sizeof data, FRUIT_JOB + 28, INT_MAX);
    reject_field(data, sizeof data, DESTINATIONS + 4, 2);
    reject_field(data, sizeof data, FISHING_DONE, 0);
    reject_field(data, sizeof data, DANCE_JOB + 4, DANCE_TICKS + 1);
    reject_field(data, sizeof data, QUEST_BITS, 2); // skipped a step
    reject_field(data, sizeof data, LIGHTS + 16 * (LIGHT_LIMIT - 1) + 8, TOWN_SIZE);
    reject_field(data, sizeof data, BBD7_SIZE - 8, UINT32_MAX); // final lamp mode
    CHECK(!day_quest_claim(&day, 0, NULL));
    day_step(&day, FIELDS_TICKS);
    roundtrip_arrivals(&day);
    CHECK(day_work_claim(&day, SPONGEBOB, NULL));
    CHECK(day_fish_claim(&day, PATRICK, NULL));
    // Even with the level bonus, older towns may have excess drinks.
    // Pending bottles survive reload until a sale leaves room for their yield.
    for (int food = APPLE_JUICE; food <= ORANGE_JUICE; ++food)
        day.kitchen.stock[food] = day_stock_limit(&day, food) + 1;
    roundtrip_arrivals(&day);
    for (int slot = 27; slot <= 28; ++slot) {
        int food = day.kitchen.jobs[slot].food;
        CHECK(!day_collect(&day,slot) && day.kitchen.stock[food] == day_stock_limit(&day,food)+1);
        CHECK(day_sell(&day,food,day.kitchen.stock[food]-day_stock_limit(&day,food)+1));
    }
    for (int slot = 25; slot <= 28; ++slot) CHECK(day_collect(&day, slot));
    roundtrip_arrivals(&day);
    CHECK(!day_work_claim(&day, SPONGEBOB, NULL) && !day_fish_claim(&day, PATRICK, NULL));
    check_spar(day);
    FirstDay pair = day;
    pair.visits[SPONGEBOB] = pair.visits[PATRICK] = 0;
    CHECK(day_fields_start(&pair, PATRICK, true));
    roundtrip_arrivals(&pair);
    day_step(&pair, FIELDS_TICKS);
    CHECK(day_fish_claim(&pair, SPONGEBOB, NULL));
    roundtrip_arrivals(&pair);
    unsigned char timers[BBDD_SIZE];
    read_save(timers, sizeof timers, "BBDD");
    CHECK(pair.cooldown[COOLDOWN_FIELDS_PAIR] == ACTIVITY_COOLDOWN_TICKS);
    reject_field(timers, sizeof timers, BBDD_SIZE - 8, ACTIVITY_COOLDOWN_TICKS + 1);
    day_step(&day, ACTIVITY_COOLDOWN_TICKS);
    check_moments(day);
    check_outdoor_work(day);
    check_discoveries(day);
    check_cinema(day);
    check_chum(day);
    check_larry(day);
    check_school(day);
}

static void check_fishing(FirstDay day)
{
    enum { sponge = 1 << SPONGEBOB, patrick = 1 << PATRICK };
    CHECK(day.lots[NET_LOT].x == -1 && day.lots[NET_LOT].y == -1 && !day.fishing_seed);
    day.visits[SPONGEBOB] = day.visits[PATRICK] = 0;
    Town town;
    CHECK(day_town(&day, &town));
    CHECK(day_build(&day, &town, (Object){NET_STORE,9,10}));
    CHECK(day.fishing_seed > 0);
    FirstDay uninterrupted = day;
    roundtrip_arrivals(&day);
    unsigned char data[BBDD_SIZE + 1] = {0};
    read_save(data, BBD6_SIZE, "BBD6");
    CHECK(data[NET_OFFSET] == 9 && data[NET_OFFSET + 4] == 10);
    reject_field(data, BBD6_SIZE, FIRST_TRIP + 4, 1); // idle slot with a timer
    memset(data + NET_OFFSET, 0xff, 8);
    memset(data + SEED_OFFSET, 0, 4);
    sign_save(data, BBD6_SIZE);
    reject(data, BBD6_SIZE); // otherwise valid town without a store

    CHECK(day_fish_start(&uninterrupted, SPONGEBOB, false));
    CHECK(day_fish_start(&day, SPONGEBOB, false));
    check_same(&day, &uninterrupted); // same roll after reload
    day.fishing_seed = INT_MAX;
    day.visits[SPONGEBOB] = -1; // home trip queued as fishing finishes
    day.trips[0] = (FishingTrip){sponge, 0, JELLY_GOLD, 1, 0};
    day.trips[1] = (FishingTrip){patrick, FISH_TICKS - 13, JELLY_LILAC, 0, 0};
    roundtrip_arrivals(&day);
    check_cooking(day);
    CHECK(day_save(&day, PATH_NAME));
    FirstDay duplicate = day;
    duplicate.trips[0].members |= patrick;
    CHECK(!day_save(&duplicate, PATH_NAME));
    FirstDay loaded;
    CHECK(day_load(&loaded, PATH_NAME));
    check_same(&day, &loaded);
    read_save(data, BBD6_SIZE, "BBD6");
    reject(data, BBD6_SIZE - 1);
    reject(data, BBD6_SIZE + 1);
    data[SECOND_TRIP + 12] ^= 1; // valid outcome but stale checksum
    reject(data, BBD6_SIZE);
    data[SECOND_TRIP + 12] ^= 1;
    reject_field(data, BBD6_SIZE, NET_OFFSET, UINT32_MAX);
    reject_field(data, BBD6_SIZE, NET_OFFSET + 4, 24); // overlaps Patrick's home
    reject_field(data, BBD6_SIZE, SEED_OFFSET, 0);
    reject_field(data, BBD6_SIZE, SEED_OFFSET, UINT32_C(0x80000000));
    reject_field(data, BBD6_SIZE, SEED_OFFSET, UINT32_MAX);
    reject_field(data, BBD6_SIZE, 777, 1); // Patrick is still fishing and cannot be indoors
    reject_field(data, BBD6_SIZE, FIRST_TRIP, sponge | patrick);
    reject_field(data, BBD6_SIZE, FIRST_TRIP, sponge | (1 << DAVE));
    reject_field(data, BBD6_SIZE, FIRST_TRIP + 4, UINT32_MAX);
    reject_field(data, BBD6_SIZE, FIRST_TRIP + 8, JELLY_PINK); // common catch flagged rare
    reject_field(data, BBD6_SIZE, SECOND_TRIP + 4, FISH_TICKS + 1);
    reject_field(data, BBD6_SIZE, SECOND_TRIP + 8, JELLY_COUNT);
    reject_field(data, BBD6_SIZE, SECOND_TRIP + 12, 2);
    reject_field(data, BBD6_SIZE, SQUID_FOOD, APPLE_JUICE);

    Payout paid;
    CHECK(!day_fish_claim(&day, PATRICK, &paid));
    day.visits[SPONGEBOB] = VISIT_TICKS; // catch remains claimable during a later visit
    roundtrip_arrivals(&day);
    CHECK(day_fish_claim(&day, SPONGEBOB, &paid) && paid.jelly > 1);
    CHECK(day.visits[SPONGEBOB] == VISIT_TICKS);
    day.visits[SPONGEBOB] = 0;
    roundtrip_arrivals(&day);
    CHECK(!day_fish_claim(&day, SPONGEBOB, &paid));
    day_step(&day, day.trips[1].ticks);
    roundtrip_arrivals(&day);
    CHECK(day_fish_claim(&day, PATRICK, &paid) && paid.jelly == 1);
    day.fishing_seed = 1;
    day.trips[1] = (FishingTrip){sponge | patrick, FISH_TICKS, JELLY_BLUE, 0, 0};
    roundtrip_arrivals(&day);
    read_save(data, BBDD_SIZE, "BBDD");
    CHECK(day.cooldown[COOLDOWN_FISH_SPONGEBOB] == 13);
    CHECK(day.cooldown[COOLDOWN_FISH_PATRICK] == ACTIVITY_COOLDOWN_TICKS);
    CHECK(data[COOLDOWN_OFFSET + 4 * 9] == 13); // SpongeBob solo
    reject_field(data, BBDD_SIZE, COOLDOWN_OFFSET + 4 * 11, 1); // fishing pair
    reject_field(data, BBDD_SIZE, FISHING_DONE, 0);
    day_step(&day, FISH_TICKS);
    roundtrip_arrivals(&day);
    CHECK(day_fish_claim(&day, PATRICK, &paid) && paid.jelly == 3);
    roundtrip_arrivals(&day);
    CHECK(!day_fish_claim(&day, SPONGEBOB, &paid));
    day.trips[1] = (FishingTrip){patrick, 1, JELLY_BLUE, 1, 0};
    roundtrip_arrivals(&day);
    day_step(&day, 1);
    roundtrip_arrivals(&day);
    read_save(data, BBDD_SIZE, "BBDD");
    reject_field(data, BBDD_SIZE, COOLDOWN_OFFSET + 4 * 10, 1); // Patrick solo
    CHECK(day_fish_claim(&day, PATRICK, &paid) && paid.jelly > 1);
    roundtrip_arrivals(&day);
    day_step(&day, ACTIVITY_COOLDOWN_TICKS);
    day.visits[SPONGEBOB] = day.visits[PATRICK] = 0;
    roundtrip_arrivals(&day);
    check_expanded_town(day);
}

static void check_clocks(FirstDay day)
{
    unsigned char data[BBDJ_SIZE + 1] = {0};
    Town town;
    day.kitchen.coins = 10000;
    day.visits[SPONGEBOB] = day.visits[DAVE] = 0;
    CHECK(day_town(&day, &town));
    CHECK(day_begin_build(&day, &town, (Object){ROCK_HOME,9,24}, false));
    CHECK(!day_build_step(&day, 1)); // Stagger the two five-minute house timers.
    CHECK(day_begin_build(&day, &town, (Object){MOAI,15,24}, false));
    roundtrip_arrivals(&day);
    read_save(data, BBDJ_SIZE, "BBDJ");
    CHECK(!day_present(&day, PATRICK) && !day_present(&day, SQUIDWARD));
    CHECK(day_town(&day, &town) && day_lot_index(&day, PATRICK_LOT) >= 0);
    reject(data, BBDJ_SIZE - 1);
    reject(data, BBDJ_SIZE + 1);
    reject_field(data, BBDJ_SIZE, CONSTRUCTION + 4 * PATRICK_LOT, build_ticks(PATRICK_LOT) + 1);
    reject_field(data, BBDJ_SIZE, CONSTRUCTION + 4 * SQUIDWARD_LOT, UINT32_MAX);
    reject_field(data, BBDJ_SIZE, CONSTRUCTION + 4 * CHUM_LOT, 1); // absent lot
    reject_field(data, BBDJ_SIZE, WISH_AGES + 4 * PATRICK, 1); // pending tenant

    int elapsed = build_ticks(PATRICK_LOT) - 2;
    CHECK(!day_build_step(&day, elapsed));
    day.wish_age[KRABS] = WISH_TICKS - 1;
    day.wish_age[SPONGEBOB] = 258;
    FirstDay uninterrupted = day;
    roundtrip_arrivals(&day);
    read_save(data, BBDJ_SIZE, "BBDJ");
    CHECK(data[WISH_AGES + 4] == 2 && data[WISH_AGES + 5] == 1);
    CHECK(data[CONSTRUCTION + 4 * PATRICK_LOT] == 1);
    reject_field(data, BBDJ_SIZE, WISH_AGES, WISH_TICKS);
    reject_field(data, BBDJ_SIZE, WISH_AGES, UINT32_MAX);
    data[WISH_AGES + 4] ^= 1;
    reject(data, BBDJ_SIZE); // otherwise valid age, stale checksum
    CHECK(day_wish_step(&day, 1) == (1u << KRABS));
    CHECK(!day.wish_age[KRABS] && day.wish_age[SPONGEBOB] == 259);
    CHECK(day.construction[PATRICK_LOT] == 1);
    CHECK(day_build_step(&day, 1) == (1u << PATRICK_LOT));
    CHECK(day_present(&day, PATRICK) && !day_present(&day, SQUIDWARD));
    CHECK(day.wish_age[SPONGEBOB] == 259);
    day_wish_step(&uninterrupted, 1);
    day_build_step(&uninterrupted, 1);
    check_same(&day, &uninterrupted);
    CHECK(day_build_step(&day, MAX_BUILD_TICKS) == (1u << SQUIDWARD_LOT));
    roundtrip_arrivals(&day); // ages alone
    read_save(data, BBDJ_SIZE, "BBDJ");

    memset(day.wish_age, 0, sizeof day.wish_age);
    day.wishes[KRABS].food = BURGER; // isolate Patrick's refresh from the Toast lesson
    day.wishes[PATRICK].food = TOAST; // refreshed first wish, exact tick boundary
    roundtrip_arrivals(&day);
    read_save(data, BBDJ_SIZE, "BBDJ");
    reject_field(data, BBDJ_SIZE, 745, BURGER); // redundant extension
    data[3] = 'F';
    sign_save(data, BBDF_SIZE);
    reject(data, BBDF_SIZE); // older versions require Patrick's initial meal
    day.wishes[PATRICK].food = BURGER;
    CHECK(day_town(&day, &town));
    CHECK(day_begin_build(&day, &town, (Object){NET_STORE,9,10}, false));
    CHECK(!day_build_step(&day, build_ticks(NET_LOT) - 1));
    roundtrip_arrivals(&day);
    read_save(data, BBDJ_SIZE, "BBDJ");
    CHECK(!day.fishing_seed && !day_built(&day, NET_LOT));
    reject_field(data, BBDJ_SIZE, SEED_OFFSET, 1);
    day.builder = -(NET_LOT + 1);
    roundtrip_arrivals(&day);
    read_save(data, BBDJ_SIZE, "BBDJ");
    CHECK(data[BUILDER] == (unsigned char)day.builder && data[BUILDER + 3] == 255);
    reject_field(data, BBDJ_SIZE, BUILDER, LOT_COUNT + 1);
    reject_field(data, BBDJ_SIZE, BUILDER, UINT32_MAX - LOT_COUNT);
    reject_field(data, BBDJ_SIZE, BUILDER, PATRICK_LOT + 1); // finished house
    day.builder = NET_LOT + 1;
    roundtrip_arrivals(&day);
    CHECK(day_build_step(&day, 1) == (1u << NET_LOT));
    CHECK(day.fishing_seed && day_built(&day, NET_LOT));
    roundtrip_arrivals(&day);
    read_save(data, BBD6_SIZE, "BBD6");
    day.upgrades[FARM] = 1;
    day.upgrades[GRILL] = 2;
    day.upgrades[OVEN] = UPGRADE_LIMIT;
    roundtrip_arrivals(&day); // permanent tiers alone
    read_save(data, BBDJ_SIZE, "BBDJ");
    CHECK(data[UPGRADES] == 1 && data[UPGRADES + 4] == 2 && data[UPGRADES + 8] == 3);
    reject_field(data, BBDJ_SIZE, UPGRADES, UINT32_MAX);
    reject_field(data, BBDJ_SIZE, UPGRADES + 4 * OVEN, UPGRADE_LIMIT + 1);
    reject_field(data, BBDJ_SIZE, UPGRADES + 4 * JUICER, 1); // no Juice Bar
    data[UPGRADES] ^= 1;
    reject(data, BBDJ_SIZE);
}

static void check_arrivals(FirstDay day, int first)
{
    Town town;
    unsigned char data[BBD5_SIZE + 1] = {0};
    day.kitchen.coins = 10000;
    if (first == PATRICK) day.wishes[DAVE].served = 150; // mature BBD4 town
    for (int i = 0; i < 2; ++i) {
        int who = i == 0 ? first : (first == PATRICK ? SQUIDWARD : PATRICK);
        CHECK(day_town(&day, &town));
        Object home = who == PATRICK ? (Object){ROCK_HOME,9,24} : (Object){MOAI,15,24};
        CHECK(day_build(&day, &town, home));
        CHECK(day.growth_orders == 0 && day_plot_limit(&day) == 4 + i);
        if (who == SQUIDWARD) check_squid_migration(day);
        ++day.kitchen.stock[day.wishes[who].food];
        Payout paid;
        CHECK(day_deliver(&day, who, 0, &paid));
        // Plain Toast requires BBDF. Keep this migration fixture on BBD5's menu.
        day.wishes[who].food = who == PATRICK ? BURGER : SALAD;
        day_step(&day, 37);
        if (who == SQUIDWARD) {
            CHECK(day.wishes[who].served && day.wishes[who].wait > 0);
            check_squid_migration(day);
        }
        day.visits[who] = i == 0 ? -TRIP_LIMIT : VISIT_TICKS - 1;
        roundtrip_arrivals(&day);
        CHECK(day.growth_orders == i);
        read_save(data, BBD5_SIZE, "BBD5");
        if (!i) reject_field(data, BBD5_SIZE, GROWTH_OFFSET, 1); // only one home
        else {
            if (first == SQUIDWARD)
                reject_field(data, BBD5_SIZE, GROWTH_OFFSET, 4); // only three lifetime wishes
            data[GROWTH_OFFSET] = 0; // otherwise valid, stale checksum
            reject(data, BBD5_SIZE);
        }
        CHECK(day_build(&day, &town, (Object){GARDEN,9+i,8}));
        CHECK(day_start(&day, job_slot(FARM, START_PLOTS + i), TOMATO));
        roundtrip_arrivals(&day);
    }
    CHECK(day_slots(&day, FARM) == 5 && day_slots(&day, GRILL) == 4 && day_slots(&day, OVEN) == 4);

    day.wishes[DAVE].served += 149;
    day.growth_orders = 150;
    for (int i = 2; i < STORY_EXTRA_PLOTS; ++i)
        CHECK(day_build(&day, &town, (Object){GARDEN,9+i,8}));
    CHECK(day_start_clearing(&day, (Cell){12,1}, 1, KELP, NULL));
    for (int i = 0; i < BBD5_JOBS; ++i) {
        if (day.kitchen.jobs[i].food != -1) continue;
        Station station = job_station(i);
        CHECK(day_start(&day, i, station == FARM ? ONION : station == GRILL ? PATTY : BUN));
        day_step(&day, 1); // distinguish individual countdowns
    }
    roundtrip_arrivals(&day);
    FirstDay invalid = day;
    invalid.visits[first] = -TRIP_LIMIT - 1;
    CHECK(!day_save(&invalid, PATH_NAME));
    // The original twelve plots cannot authorize a job in either City run.
    for (int i = 0; i < CITY_PLOTS; ++i) {
        invalid = day;
        invalid.kitchen.jobs[job_slot(FARM,PLOT_COUNT+i)] = (Job){LETTUCE,1};
        CHECK(!day_save(&invalid, PATH_NAME));
    }
    for (int i = POT_COUNT; i < POT_LIMIT; ++i) {
        invalid = day;
        invalid.kitchen.jobs[job_slot(POTS,i)] = (Job){SEA_FLOWER,1};
        CHECK(!day_save(&invalid, PATH_NAME));
    }
    FirstDay loaded;
    CHECK(day_load(&loaded, PATH_NAME));
    check_same(&day, &loaded);
    day_step(&loaded, 180 * SIM_HZ);
    for (int i = 0; i < BBD5_JOBS; ++i) CHECK(day_collect(&loaded, i));
    CHECK(loaded.kitchen.jobs[BBD5_JOBS].food == -1);
    day_step(&loaded, loaded.clearing[0].ticks);
    CHECK(day_collect_clearing(&loaded, 0, NULL));

    read_save(data, BBD5_SIZE, "BBD5");
    size_t size = BBD5_SIZE;
    CHECK(data[GROWTH_OFFSET] == 150);
    CHECK(data[729] == 9 && data[737] == 15 && data[785] == 9 && data[857] == TOMATO);
    reject(data, size - 1);
    reject(data, size + 1);
    reject_field(data, size, 729, UINT32_MAX); // half-absent home
    reject_field(data, size, 737, 9); // overlapping homes
    reject_field(data, size, 745, BUN);
    reject_field(data, size, SQUID_FOOD, JELLIED_TOAST);
    reject_field(data, size, 4 + 4 * (10 + 2 * 5), TOAST); // original oven slot
    reject_field(data, size, 857 + 8 * (17 - 8), JELLY_PATTY); // expanded grill
    reject_field(data, size, 769, PATRICK_RENT_TICKS + 1);
    reject_field(data, size, 773, SQUIDWARD_RENT_TICKS + 1);
    reject_field(data, size, 777, UINT32_MAX - TRIP_LIMIT);
    reject_field(data, size, 781, VISIT_TICKS + 1);
    reject_field(data, size, 785, UINT32_MAX); // half-absent plot
    reject_field(data, size, 857, BUN); // oven recipe in a plot
    reject_field(data, size, 981, INT32_MAX); // last job
    reject_field(data, size, GROWTH_OFFSET, 149); // plot 12 still locked
    reject_field(data, size, GROWTH_OFFSET, 151);
    reject_field(data, size, GROWTH_OFFSET, UINT32_MAX);
    data[981] ^= 1;
    reject(data, size);
    data[981] ^= 1;
    memset(data + 277, 0, DAY_CLEAR_BYTES);
    sign_save(data, size);
    reject(data, size);
    if (first == PATRICK) check_fishing(day);
}

static void check_clears(FirstDay day)
{
    // PATH_NAME still holds this town in BBD3 format.
    FirstDay before = day;
    Cell root = {11,0}; // purchased sector 1, high pair in byte 2
    CHECK(!day_has_cleared(&day));
    CHECK(!day_clear(&day, (Cell){-1,1}, 0));
    CHECK(!day_clear(&day, (Cell){36,0}, 1));
    CHECK(!day_clear(&day, (Cell){8,0}, 0));
    CHECK(!day_clear(&day, root, -1) && !day_clear(&day, root, 2));
    CHECK(!day_cleared(&day, root, 2) && !day_cleared(&day, (Cell){0,36}, 0));
    check_same(&before, &day);

    CHECK(day_clear(&day, root, 1) && day_has_cleared(&day));
    CHECK(!day_clear(&day, root, 1) && !day_cleared(&day, root, 0));
    CHECK(day_clear(&day, (Cell){10,0}, 0));
    CHECK(day_clear(&day, (Cell){26,26}, 0));
    CHECK(day_clear(&day, (Cell){26,26}, 1));
    CHECK(day_save(&day, OTHER_PATH));
    FirstDay loaded;
    CHECK(day_load(&loaded, OTHER_PATH));
    check_same(&day, &loaded);
    CHECK(day_cleared(&loaded, root, 1) && !day_cleared(&loaded, root, 0));
    FirstDay masks = loaded;
    CHECK(day_load(&loaded, PATH_NAME) && !day_has_cleared(&loaded));
    check_same(&before, &loaded);
    check_clearing_jobs(masks);
    check_clocks(masks);
    check_arrivals(masks, PATRICK);
    check_arrivals(masks, SQUIDWARD);

    unsigned char data[606] = {0};
    FILE *f = fopen(OTHER_PATH, "rb");
    CHECK(f);
    size_t size = fread(data, 1, sizeof data, f);
    CHECK(size == 605 && !memcmp(data, "BBD4", 4) && feof(f));
    CHECK(fclose(f) == 0);
    CHECK(data[277 + 2] == 0x90);
    reject(data, size - 1);
    reject(data, size + 1);
    data[277 + 2] ^= 0x40; // owned root, stale checksum
    reject(data, size);
    data[277 + 2] |= 1; // same byte, but (8,0) belongs to sector 0
    sign_save(data, size);
    reject(data, size);
}

int main(void)
{
    CHECK(atexit(cleanup) == 0);
    check_daily_save();
    check_timestamp();
    check_early_decor();
    check_facing();
    check_roads();
    FirstDay day, loaded = {0};
    Town town;
    day_init(&day);
    strcpy(day.name, "Coral Cove");
    CHECK(day_town(&day, &town));
    CHECK(day_build(&day, &town, (Object){PINEAPPLE, 13, 21}));
    CHECK(kitchen_start(&day.kitchen, 0, LETTUCE));
    day_step(&day, 17);
    check_legacy(&day);
    check_boosts(day);
    check_lights(day);
    check_early_work(day);
    check_early_walk(day);
    CHECK(day_move(&day, &town, 3, (Cell){25,17}));
    CHECK(day_save(&day, PATH_NAME));
    CHECK(day_load(&loaded, PATH_NAME));
    check_same(&day, &loaded);

    day.lots[DAVE_LOT] = (Cell){19, 21};
    day.harvests = 3;
    day.wishes[DAVE].food = BURGER;
    day.kitchen.stock[BURGER] = 1;
    Payout paid;
    CHECK(day_deliver(&day, DAVE, 0, &paid));
    CHECK(day_town(&day, &town));
    CHECK(day_build(&day, &town, (Object){BAKERY,20,9}));
    check_early_toast(day);
    check_pearl(day);
    check_man_ray(day);
    CHECK(day_expand(&day, 1));
    CHECK(day_move(&day, &town, 0, (Cell){10,2}));
    CHECK(day_move(&day, &town, 8, (Cell){14,2}));
    CHECK(day_save(&day, PATH_NAME));
    FirstDay invalid = day;
    invalid.outer_parcels = 1; // A standalone save would lose this purchase.
    CHECK(day_valid(&invalid) && !day_save(&invalid, PATH_NAME));
    invalid = day;
    invalid.kitchen.coins = -1;
    CHECK(!day_save(&invalid, PATH_NAME));
    invalid = day;
    invalid.opening[3] = (Cell){18,17};
    CHECK(!day_save(&invalid, PATH_NAME));
    CHECK(day_load(&loaded, PATH_NAME));
    check_same(&day, &loaded);
    CHECK(!day_deliver(&loaded, DAVE, 0, &paid));
    CHECK(day_town(&loaded, &town) && town_at(&town, footprints, (Cell){25,17}) == 3);
    CHECK(day_price(&loaded) == 50 && day_expand(&loaded, 0));
    CHECK(loaded.kitchen.coins == day.kitchen.coins - 50 && loaded.kitchen.xp == day.kitchen.xp);

    unsigned char data[512] = {0};
    FILE *f = fopen(PATH_NAME, "rb");
    CHECK(f);
    size_t size = fread(data, 1, sizeof data, f);
    CHECK(size == 281 && !memcmp(data, "BBD3", 4) && feof(f));
    CHECK(fclose(f) == 0);
    reject(data, size - 1);
    reject(data, size + 1);
    data[4] ^= 1; // A plausible coin balance with a stale checksum.
    reject(data, size);
    data[4] ^= 1;
    reject_field(data, size, 228, 0x8662); // isolated southeast corner
    reject_field(data, size, 228, 0x10662); // out-of-range bit
    reject_field(data, size, 228, 0x0622); // missing a starting sector
    reject_field(data, size, 232, DAVE_RENT_TICKS + 1);
    reject_field(data, size, 232, UINT32_MAX);
    reject_field(data, size, 236, 1); // Krabs has no home
    reject_field(data, size, 240, VISIT_TICKS + 1);
    reject_field(data, size, 244, UINT32_MAX - TRIP_LIMIT);

    // Restore BBD2's PRNG/name position, retaining moved buildings and expansion.
    data[3] = '2';
    memmove(data + 232, data + 248, size - 248);
    check_due_legacy(data, size - 16, day);

    CHECK(day_step(&day, DAVE_RENT_TICKS));
    CHECK(day_take_rent(&day, DAVE));
    day.visits[DAVE] = VISIT_TICKS - 13;
    day_step(&day, 47);
    CHECK(day.visits[SPONGEBOB] == -1 && day.dave_rent == DAVE_RENT_TICKS - 47);
    day.visits[SPONGEBOB] = -TRIP_LIMIT + 10;
    CHECK(day_save(&day, PATH_NAME) && day_load(&loaded, PATH_NAME));
    check_same(&day, &loaded);
    check_clears(loaded);
    CHECK(!day_take_rent(&loaded, DAVE) && day_rent(&loaded) && !day_rent(&loaded));
    return 0;
}
