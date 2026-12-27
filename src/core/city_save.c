#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/level.h"
#include "core/save_file.h"

#include <errno.h>
#include <limits.h>
#include <string.h>

/* BBC1 review / BBC2–BBCZ, BBCa–BBCg and BBCi live: little-endian header, one Story image,
 * extra parcels in purchase order, dynamic records in ID order, then FNV-1a
 * over all of it. BBC3 uses signed origins in the image and inserts a 64-bit
 * lot mask, a 32-bit plot mask and a 32-bit outer campus flag immediately
 * before the BBC2 clearing data. BBC4 inserts a positive 64-bit home count
 * after those flags and appends the homes in ID order before the checksum.
 * BBC5 follows the complete home array with one wish per home in that order.
 * BBC6 keeps that wish array (even when all zero) and appends one look byte
 * per home, in the same order, if any look differs from the legacy mapping.
 * BBC7 adds a branch count after the home count and stores branches after
 * the complete look array, including all seven job pairs per address.
 * BBC7 holds only Krusty Krab 2. BBC8 uses the same records in ID order
 * for KelpShake 2, with or without Krusty Krab 2.
 * BBC9 allows zero branches. After both counts come the number of paid
 * City plots and the six plot origins and jobs beyond the Story image.
 * BBCA permits zero paid plots and adds three 32-bit values per household
 * after all branches: shakes served, tasting window and green fur timer.
 * BBCB retains those histories even when zero, then stores four portions
 * per grill in location order (original, second): food, fish ID, offer.
 * BBCC extends the same array with both shake bars, juice, ice cream and
 * bakery, in fixed counter ID order regardless of branch purchase order.
 * It also covers a stocked original grill unlocked by KelpShake 2 alone.
 * BBCD permits Bakery and market branches. The fixed counter section becomes
 * a 32-bit stocked-address count, then the permanent building ID and all
 * four portions at each stocked address, in increasing counter index order.
 * BBCE adds juice and ice cream branches in the same record layout.
 * A freezer branch's slot count includes its locally purchased freezers.
 * BBCF adds the two gift shops, also with local slot counts. Only the
 * Story image holds gift recipients, handoff totals and cooldowns.
 * BBCG starts at seven paid City plots. The paid count now determines
 * the number of garden records beyond the Story image. Unused positions
 * remain empty until any outstanding Story plots are bought.
 * BBCH starts at the seventh tree of any one kind. After the paid plot
 * count and that many garden records (possibly zero), store the total
 * tree count and trees 25 onward in purchase order, using BBDT fields.
 * BBCI starts at the first paid pot. It uses zero for the orchard count
 * unless a kind exceeds six, then adds a paid pot count and one record
 * per purchase (signed origin, facing, crop and remaining ticks).
 * BBCJ starts at the first third location, even during construction. It
 * allows zero paid pots. The branch number and the builder flag in each
 * existing address record identify a site independently of its siblings.
 * The five third counters follow all ten existing counter IDs.
 * BBCK uses the same layout for a town with any fourth site or shop.
 * Its five new counters follow the original fifteen in address order.
 * BBCL starts at thirteen paid City plots. Insert the high 32 bits of
 * the plot mask after the campus flag, before the home and branch counts.
 * Bits 0–44 identify physical plots 4–48 in purchase order.
 * BBCM starts at thirteen trees of any one kind. Keep the BBCL layout
 * even with no paid plots. Trees 1–24 stay in Story, 25–96 follow the
 * orchard count, with the same 20-byte records as BBCH.
 * BBCN starts at seven paid pots. Keep the BBCM layout, including zero
 * plot and orchard counts when unused. Pots 13–24 derive presence and
 * facing from their paid records; the original lot mask ends at pot 12.
 * Its bits 52–57 always mean pots 7–12. Homes added after the Jail keep
 * their own flags in the Story image from BBEE onward.
 * BBCO permits zero paid pots. After the counters come the 64-bit meal
 * total at acceptance and food mask, 32-bit featured food, dish goal and
 * log length, then a 64-bit pennant count. Idle rounds have five zero
 * fields. Only the used meals follow (fish ID, offer, food), in delivery
 * order, then all earned pennants (ID, x, y, facing, placed) in ID order.
 * BBCP starts at any fifth site or shop. It keeps the BBCO layout, with
 * a 36-byte zero header when the festival is idle and no prize was earned.
 * BBCQ keeps that layout for the 37th paid City plot, 25th tree of one
 * kind or 19th paid pot, even in towns without any branches. The high
 * plot word now covers up to bit 56. Paid pots still store their facings.
 * BBCR inserts the remaining 32-bit live retry delay after the counter
 * records, before the festival header. An unmatched portion can be waiting
 * as early as the second grill, before the festival unlocks.
 * BBCS uses the same layout for a sixth location in any chain. The retry
 * word is zero unless the counters are waiting to offer unclaimed food.
 * BBCT starts with the 49th paid City plot, tree 31 of one kind or paid
 * pot 25. A third plot word follows the BBCL word, before the home count.
 * Bits 64–68 belong to plots 68–72; the rest of this word must be zero.
 * BBCU uses this layout for any seventh shop or site. Retain the third
 * plot word even if no supplier has grown beyond the BBCS limits.
 * BBCV keeps the same layout for paid City plot 61, tree 37 of one
 * kind or paid pot 31. Plots 73–84 use bits 69–80 of the plot mask.
 * BBCW keeps the BBCV layout and grower limits for any eighth site
 * or shop. Counters 36–40 follow the same five-address order as BBCJ.
 * BBCX keeps that layout for paid City plot 73, tree 43 of one kind
 * or paid pot 37, with or without branches. Plots 85–96 use bits 81–92.
 * BBCY keeps the BBCX layout and grower limits for any ninth site
 * or shop. Counters 41–45 follow the same five-address order as BBCJ.
 * BBCZ adds an LE32 at layout offset 24 for plot bits 96–127, starting
 * at paid City plot 85, tree 49 of one kind or paid pot 43. Plots 97–108
 * use bits 93–104. Earlier versions end at offset 24 or sooner.
 * BBCa (lowercase) keeps the BBCZ layout for a tenth site or shop.
 * Counters 46–50 follow the same five-address order as BBCJ.
 * BBCb keeps the same layout for paid City plot 97, tree 55 of one
 * kind or paid pot 49. Plots 109–120 use bits 105–116.
 * BBCc keeps the BBCb layout and grower limits for an eleventh site
 * or shop. Counters 51–55 follow the same five-address order as BBCJ.
 * BBCd starts at paid City plot 109, tree 61 of one kind or paid pot 55.
 * It adds plot bits 128–159 at layout offset 28. Only bit 128 is in use.
 * BBCe keeps the BBCd layout and grower limits for a twelfth site
 * or shop. Counters 56–60 follow the same five-address order as BBCJ.
 * BBCf keeps the BBCd layout for paid City plot 121, tree 67 of one
 * kind or paid pot 61. Plots 133–144 use bits 129–140.
 * BBCg starts at the first boardwalk section, with or without homes. It
 * keeps the BBCf layout, writes every count from the homes on even when
 * zero, and adds the parcel column of the strip (LE32) at layout offset 32.
 * Sections are the parcels at rows -1 to 4 of that column. They take their
 * turn in purchase order, after any sand that older versions sold there.
 * BBCh is reserved for the Glove World rides. This build refuses it.
 * BBCi starts at the thirteenth site or shop, paid City plot 133, tree 73 of
 * one kind or paid pot 67. It is the last step: every section is a count and
 * a list, so a larger CITY_LOCATIONS needs no new version. Three LE32 values
 * replace the masks, the campus flag and the column. The first names the only
 * object that can stand at (-1,-1): a lot below 52 plus one, or minus one for
 * plot 4, minus two for plot 5 and so on, else zero. A paid pot there needs no
 * number. The campus flag follows, then the strip column, zero without a
 * section. The counts and lists keep the BBCg order. The rides close the file
 * as an LE32 count and their records, in the layout of BBCh. It is zero here.
 * Without outer land the flags are zero and the Story uses original bounds.
 * Each parcel is x, y and 81 edit bytes. Records start with ID and type;
 * homes start with home and fish IDs. Payloads follow city.h and housing.h.
 * Unless noted, IDs, offer serials, seed and record counts take 64 bits.
 * Other fields take 32 bits. */
enum {
    STORY_SIZE = 4, SEED = 8, GENERATION = 16, NEXT_ID = 20,
    PARCELS = 28, RECORDS = 36, HEADER_SIZE = 44,
    BUILDING_SIZE = 40, NEIGHBOR_SIZE = 32, ORDER_SIZE = 32, HOME_SIZE = 84, WISH_SIZE = 44,
    BRANCH_SIZE = 44 + 8*BRANCH_JOB_COUNT, BBC7_BRANCH_LIMIT = 1, BBC8_BRANCH_LIMIT = 2,
    BBC9_PLOTS = 6, BBCK_PLOTS = 12, BBCL_TREES_PER_KIND = 12, BBCS_PLOTS = 48,
    BBCB_COUNTERS = 2, BBCC_COUNTERS = 7, PORTION_SIZE = 20,
    FESTIVAL_SIZE = 36, MEAL_SIZE = 20, PENNANT_SIZE = 24
};
// Where the masks and tables end. Never raise these: BBCi has room for the rest.
enum { MASKED_LOCATIONS = 12, MASKED_PLOTS = 132, MASKED_TREES_PER_KIND = 72, MASKED_POTS = 66 };
_Static_assert(INT_MIN == INT32_MIN && INT_MAX == INT32_MAX, "Expected 32-bit coordinates");
_Static_assert(CITY_CELLS == 81 && CITY_ROAD == 1 && CITY_CLEAR_0 == 2 && CITY_CLEAR_1 == 4 &&
               CITY_DYNAMIC == 4096 && CITY_BUILDING == 1 && CITY_NEIGHBOR == 2 && CITY_ORDER == 3 &&
               CITY_STORED == 0 && CITY_PLACED == 1, "Preserve the BBC1 layout");
_Static_assert(HOUSE_SITE == 0 && HOUSE_STROLL == 1 && HOUSE_RETURN == 2 &&
               HOUSE_ENTER == 3 && HOUSE_INSIDE == 4 && HOUSE_EXIT == 5, "Preserve BBC4 phases");
_Static_assert(GRILL == 1 && SHAKE_BAR == 8 && OVEN == 2 && FRUIT == 4 &&
               JUICER == 5 && FREEZER == 9 && FLORIST == 11 && PERFUMERY == 12 && BRANCH_SIZE == 100,
               "Preserve branch records");
_Static_assert(STORY_EXTRA_PLOTS+BBCK_PLOTS <= 32 && STORY_EXTRA_PLOTS+BBCS_PLOTS <= 64 &&
               STORY_EXTRA_PLOTS+MASKED_PLOTS <= 160 && (int)MASKED_PLOTS <= CITY_PLOTS &&
               JOB_COUNT >= STORY_JOBS+CITY_PLOTS+CITY_POTS, "Preserve City plot and pot records");
_Static_assert(STORY_TREES == 24 && TREE_TYPES == 4 && (int)MASKED_TREES_PER_KIND <= TREES_PER_KIND,
               "Preserve the embedded Story orchard and BBCf tree counts");
_Static_assert(CITY_POT_STEP == 6 && (int)MASKED_POTS <= CITY_POTS && SEAM_LOTS == 52 && SEAM_POTS == 6,
               "Preserve the BBCf pot count and original lot mask boundary");
_Static_assert(COUNTER_GRILL == 1 && COUNTER_GRILL_2 == 2 && COUNTER_SIZE == 4 && LETTUCE == 0,
               "Preserve BBCB counters");
_Static_assert(COUNTER_SHAKE == 3 && COUNTER_SHAKE_2 == 4 && COUNTER_JUICE == 5 &&
               COUNTER_ICE == 6 && COUNTER_BAKERY == 7,
               "Preserve BBCC counters");
_Static_assert(COUNTER_BAKERY_2 == 8 && COUNTER_JUICE_2 == 9 && COUNTER_ICE_2 == 10,
               "Preserve BBCD/E counter order");
_Static_assert(COUNTER_GRILL_3 == 11 && COUNTER_SHAKE_3 == 12 && COUNTER_BAKERY_3 == 13 &&
               COUNTER_JUICE_3 == 14 && COUNTER_ICE_3 == 15, "Preserve BBCJ counter order");
_Static_assert(COUNTER_GRILL_4 == 16 && COUNTER_SHAKE_4 == 17 && COUNTER_BAKERY_4 == 18 &&
               COUNTER_JUICE_4 == 19 && COUNTER_ICE_4 == 20, "Preserve BBCK counter order");
_Static_assert(FOOD_COUNT <= 64 && FESTIVAL_LOG == 19, "Preserve BBCO food mask and log capacity");
_Static_assert(BOARDWALK_SECTIONS == 6 && BOARDWALK_TOP == -1 && BOARDWALK_COLUMN == 4,
               "Preserve the BBCg strip");

static const uint32_t fnv_basis = 2166136261u;

typedef struct {
    FILE *file;
    uint32_t hash;
} Stream;

static void hash_bytes(Stream *s, const uint8_t *data, size_t size)
{
    for (size_t i = 0; i < size; ++i)
        s->hash = (s->hash ^ data[i]) * 16777619u;
}

static bool write_bytes(Stream *s, const uint8_t *data, size_t size)
{
    if (fwrite(data, 1, size, s->file) != size) return false;
    hash_bytes(s, data, size);
    return true;
}

static bool read_bytes(Stream *s, uint8_t *data, size_t size)
{
    if (fread(data, 1, size, s->file) != size) return false;
    hash_bytes(s, data, size);
    return true;
}

static void put32(uint8_t *p, uint32_t value)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (8 * i));
}

static void put64(uint8_t *p, uint64_t value)
{
    put32(p, (uint32_t)value);
    put32(p + 4, (uint32_t)(value >> 32));
}

static uint32_t get32(const uint8_t *p)
{
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) value |= (uint32_t)p[i] << (8 * i);
    return value;
}

static uint64_t get64(const uint8_t *p)
{
    return get32(p) | ((uint64_t)get32(p + 4) << 32);
}

static int get_int(const uint8_t *p)
{
    uint32_t v = get32(p);
    return v > INT_MAX ? -1 - (int)(UINT32_MAX - v) : (int)v;
}

static bool write_record(Stream *s, const CityRecord *r)
{
    uint8_t data[BUILDING_SIZE];
    put64(data, r->id);
    put32(data + 8, r->type);
    switch (r->type) {
    case CITY_BUILDING: {
        const CityBuilding *b = &r->building;
        put32(data + 12, (uint32_t)b->object.kind);
        put32(data + 16, (uint32_t)b->object.x);
        put32(data + 20, (uint32_t)b->object.y);
        put32(data + 24, (uint32_t)b->facing);
        put32(data + 28, b->placement);
        put32(data + 32, (uint32_t)b->construction);
        put32(data + 36, (uint32_t)b->boost);
        return write_bytes(s, data, BUILDING_SIZE);
    }
    case CITY_NEIGHBOR:
        put64(data + 12, r->neighbor.home);
        put32(data + 20, (uint32_t)r->neighbor.food);
        put32(data + 24, (uint32_t)r->neighbor.wait);
        put32(data + 28, (uint32_t)r->neighbor.served);
        return write_bytes(s, data, NEIGHBOR_SIZE);
    case CITY_ORDER:
        put64(data + 12, r->order.kitchen);
        put32(data + 20, (uint32_t)r->order.slot);
        put32(data + 24, (uint32_t)r->order.job.food);
        put32(data + 28, (uint32_t)r->order.job.ticks);
        return write_bytes(s, data, ORDER_SIZE);
    default:
        return false;
    }
}

static bool read_record(Stream *s, City *city)
{
    uint8_t data[BUILDING_SIZE];
    if (!read_bytes(s, data, 12)) return false;
    CityRecord r = {.id = get64(data)};
    switch (get32(data + 8)) {
    case CITY_BUILDING:
        if (!read_bytes(s, data + 12, BUILDING_SIZE - 12) || get32(data + 28) > CITY_PLACED)
            return false;
        r.type = CITY_BUILDING;
        r.building = (CityBuilding){
            {get_int(data + 12), get_int(data + 16), get_int(data + 20)},
            get_int(data + 24), (CityPlacement)get32(data + 28),
            get_int(data + 32), get_int(data + 36)
        };
        break;
    case CITY_NEIGHBOR:
        if (!read_bytes(s, data + 12, NEIGHBOR_SIZE - 12)) return false;
        r.type = CITY_NEIGHBOR;
        r.neighbor = (CityNeighbor){get64(data + 12), get_int(data + 20),
                                    get_int(data + 24), get_int(data + 28)};
        break;
    case CITY_ORDER:
        if (!read_bytes(s, data + 12, ORDER_SIZE - 12)) return false;
        r.type = CITY_ORDER;
        r.order = (CityOrder){get64(data + 12), get_int(data + 20),
                              {get_int(data + 24), get_int(data + 28)}};
        break;
    default:
        return false;
    }
    return city_restore(city, r);
}

static bool write_home(Stream *s, const CityHome *h)
{
    uint8_t data[HOME_SIZE];
    put64(data, h->id);
    put64(data + 8, h->fish);
    put32(data + 16, (uint32_t)h->at.x);
    put32(data + 20, (uint32_t)h->at.y);
    put32(data + 24, (uint32_t)h->facing);
    put32(data + 28, (uint32_t)h->construction);
    put32(data + 32, (uint32_t)h->rent);
    put32(data + 36, h->appearance);
    put32(data + 40, h->random);
    put32(data + 44, (uint32_t)h->name);
    put32(data + 48, (uint32_t)h->favorite);
    put32(data + 52, h->phase);
    put32(data + 56, (uint32_t)h->cell.x);
    put32(data + 60, (uint32_t)h->cell.y);
    put32(data + 64, (uint32_t)h->next.x);
    put32(data + 68, (uint32_t)h->next.y);
    put32(data + 72, (uint32_t)h->elapsed);
    put32(data + 76, (uint32_t)h->rest);
    put32(data + 80, h->left);
    return write_bytes(s, data, sizeof data);
}

static bool read_home(Stream *s, City *city, const CityLayout *layout, CityId limit)
{
    uint8_t data[HOME_SIZE];
    if (!read_bytes(s, data, sizeof data) || get32(data + 52) > HOUSE_EXIT ||
        get32(data + 80) > 1) return false;
    CityHome home = {
        .id = get64(data), .fish = get64(data + 8),
        .at = {get_int(data + 16), get_int(data + 20)}, .facing = get_int(data + 24),
        .construction = get_int(data + 28), .rent = get_int(data + 32),
        .appearance = get32(data + 36), .random = get32(data + 40),
        .name = get_int(data + 44), .favorite = get_int(data + 48),
        .phase = (HousePhase)get32(data + 52),
        .cell = {get_int(data + 56), get_int(data + 60)},
        .next = {get_int(data + 64), get_int(data + 68)},
        .elapsed = get_int(data + 72), .rest = get_int(data + 76),
        .left = get32(data + 80) != 0,
        .look = (uint8_t)city_fish_look(get32(data + 36))
    };
    return home.id >= city->next_id && home.id < home.fish && home.fish < limit &&
           city_house_restore_in(city,layout,home);
}

static bool write_wish(Stream *s, const CivilianWish *w)
{
    uint8_t data[WISH_SIZE];
    put64(data, w->offer);
    put32(data + 8, w->random);
    put32(data + 12, (uint32_t)w->food);
    put32(data + 16, (uint32_t)w->fallback);
    put32(data + 20, (uint32_t)w->excluded);
    put32(data + 24, (uint32_t)w->previous);
    put32(data + 28, (uint32_t)w->age);
    put32(data + 32, (uint32_t)w->wait);
    put32(data + 36, (uint32_t)w->served);
    put32(data + 40, (uint32_t)w->eating);
    return write_bytes(s, data, sizeof data);
}

static bool read_wish(Stream *s, CivilianWish *w)
{
    uint8_t data[WISH_SIZE];
    if (!read_bytes(s, data, sizeof data)) return false;
    *w = (CivilianWish){
        .offer = get64(data), .random = get32(data + 8),
        .food = get_int(data + 12), .fallback = get_int(data + 16),
        .excluded = get_int(data + 20), .previous = get_int(data + 24),
        .age = get_int(data + 28), .wait = get_int(data + 32),
        .served = get_int(data + 36), .eating = get_int(data + 40)
    };
    return true;
}

static bool write_branch(Stream *s, const CityBranch *b, int builder)
{
    uint8_t data[BRANCH_SIZE];
    put64(data, b->id);
    put32(data + 8, b->station);
    put32(data + 12, (uint32_t)b->number);
    put32(data + 16, (uint32_t)b->at.x);
    put32(data + 20, (uint32_t)b->at.y);
    put32(data + 24, (uint32_t)b->facing);
    put32(data + 28, (uint32_t)b->construction);
    put32(data + 32, (uint32_t)b->boost);
    put32(data + 36, (uint32_t)b->slots);
    // Mutually exclusive states: normal, opening, walking, hammering.
    int target = branch_target(b->station,b->number);
    if (!target) return false;
    if (!b->construction) builder = 0;
    put32(data + 40, builder == -target ? 2 : builder == target ? 3 : b->opening);
    for (int i = 0; i < BRANCH_JOB_COUNT; ++i) {
        put32(data + 44 + 8*i, (uint32_t)b->jobs[i].food);
        put32(data + 48 + 8*i, (uint32_t)b->jobs[i].ticks);
    }
    return write_bytes(s, data, sizeof data);
}

// Every chain gained its third and later locations together. Use the same
// thresholds to select the writer and to bound the reader before restoring sites.
static const uint8_t location_versions[] = {
    [3] = 'J', [4] = 'K', [5] = 'P', [6] = 'S', [7] = 'U', [8] = 'W', [9] = 'Y',
    [10] = 'a', [11] = 'c', [12] = 'e'
};
_Static_assert(sizeof location_versions == MASKED_LOCATIONS+1 && (int)MASKED_LOCATIONS <= BRANCH_LIMIT,
               "Preserve the location versions through BBCe");

static int location_limit(uint8_t version)
{
    if (version >= 'i') return BRANCH_LIMIT;
    int number = MASKED_LOCATIONS;
    while (number > 2 && location_versions[number] > version) --number;
    return number;
}

static uint64_t branch_count_limit(uint8_t version)
{
    if (version == '7') return BBC7_BRANCH_LIMIT;
    if (version < 'D') return BBC8_BRANCH_LIMIT;
    if (version == 'D') return 4; // Grill, shake, bakery and market.
    if (version == 'E') return 6; // Plus juice and ice cream.
    return (location_limit(version)-1)*BRANCH_STRIDE;
}

static bool read_branch(Stream *s, City *city, const CityLayout *layout, CityProgress progress,
                        CityId limit, uint8_t version)
{
    uint8_t data[BRANCH_SIZE];
    if (!read_bytes(s, data, sizeof data) || get32(data + 8) >= STATION_COUNT ||
        get32(data + 12) > (uint32_t)location_limit(version) || get32(data + 40) > 3) return false;
    uint32_t state = get32(data + 40);
    CityBranch branch = {
        .id = get64(data), .station = (Station)get32(data + 8), .number = get_int(data + 12),
        .at = {get_int(data + 16), get_int(data + 20)}, .facing = get_int(data + 24),
        .construction = get_int(data + 28), .boost = get_int(data + 32),
        .slots = get_int(data + 36), .opening = state == 1
    };
    for (int i = 0; i < BRANCH_JOB_COUNT; ++i)
        branch.jobs[i] = (Job){get_int(data + 44 + 8*i), get_int(data + 48 + 8*i)};
    if (branch.id >= limit || !city_branch_restore_in(city,layout,progress,branch)) return false;
    if (state < 2) return true;
    int target = branch_target(branch.station,branch.number);
    if (!target || !branch.construction || city->story->builder) return false;
    city->story->builder = state == 2 ? -target : target;
    return day_valid(city->story);
}

// Since BBCQ each grower expansion extends all three record counts at once.
// The individual BBC9–BBCN introductions still have their own rules below.
typedef struct { uint8_t version; int plots, trees_per_kind, pots; } GrowerLimit;
static const GrowerLimit grower_limits[] = {
    // Earliest version, paid plots, total trees of one kind, paid pots.
    {0, 36, 24, 18}, {'Q', BBCS_PLOTS, 30, 24}, {'T', 60, 36, 30}, {'V', 72, 42, 36},
    {'X', 84, 48, 42}, {'Z', 96, 54, 48}, {'b', 108, 60, 54},
    {'d', 120, 66, 60}, {'f', MASKED_PLOTS, MASKED_TREES_PER_KIND, MASKED_POTS}
};

static GrowerLimit grower_limit(uint8_t version)
{
    if (version >= 'i') return (GrowerLimit){'i',CITY_PLOTS,TREES_PER_KIND,CITY_POTS};
    size_t i = sizeof grower_limits / sizeof *grower_limits - 1;
    while (i && version < grower_limits[i].version) --i;
    return grower_limits[i];
}

static bool write_garden(Stream *s, const FirstDay *day, uint8_t version)
{
    uint8_t count[4];
    put32(count,(uint32_t)day->city_plots);
    if (!write_bytes(s,count,sizeof count)) return false;
    int records = version >= 'G' ? day->city_plots : BBC9_PLOTS;
    for (int i = 0; i < records; ++i) {
        uint8_t p[16];
        Cell c = day->extra_plots[STORY_EXTRA_PLOTS+i];
        Job j = day->kitchen.jobs[job_slot(FARM,PLOT_COUNT+i)];
        put32(p,(uint32_t)c.x);
        put32(p+4,(uint32_t)c.y);
        put32(p+8,(uint32_t)j.food);
        put32(p+12,(uint32_t)j.ticks);
        if (!write_bytes(s,p,sizeof p)) return false;
    }
    return true;
}

static bool read_garden(Stream *s, DayLayout *layout, uint8_t version)
{
    uint8_t count[4];
    if (!read_bytes(s,count,sizeof count) || get32(count) > CITY_PLOTS) return false;
    layout->city_plots = get_int(count);
    if (version < 'G' && layout->city_plots > BBC9_PLOTS) return false;
    if (version == 'G' && layout->city_plots <= BBC9_PLOTS) return false;
    if (version < 'L' && layout->city_plots > BBCK_PLOTS) return false;
    if (version == 'L' && layout->city_plots <= BBCK_PLOTS) return false;
    if (layout->city_plots > grower_limit(version).plots) return false;
    int records = version >= 'G' ? layout->city_plots : BBC9_PLOTS;
    for (int i = 0; i < records; ++i) {
        uint8_t p[16];
        if (!read_bytes(s,p,sizeof p)) return false;
        Cell c = {get_int(p),get_int(p+4)};
        Job j = {get_int(p+8),get_int(p+12)};
        // BBC9–BBCF pad the array to six records, even with no paid plots.
        if (i >= layout->city_plots && (c.x != -1 || c.y != -1 || j.food != -1 || j.ticks)) return false;
        layout->tail_plots[i] = c;
        layout->tail_jobs[i] = j;
    }
    return true;
}

static bool write_orchard(Stream *s, const FirstDay *day)
{
    uint8_t count[4];
    int trees = city_orchard(day) ? day_trees(day,-1) : 0;
    put32(count,(uint32_t)trees);
    if (!write_bytes(s,count,sizeof count)) return false;
    for (int i = STORY_TREES; i < trees; ++i) {
        const FruitTree *t = &day->trees[i];
        uint8_t p[20];
        put32(p,(uint32_t)t->kind);
        put32(p+4,(uint32_t)t->x);
        put32(p+8,(uint32_t)t->y);
        put32(p+12,(uint32_t)t->ticks);
        put32(p+16,(uint32_t)t->yield);
        if (!write_bytes(s,p,sizeof p)) return false;
    }
    return true;
}

static bool read_orchard(Stream *s, DayLayout *layout, uint8_t version)
{
    uint8_t count[4];
    uint32_t limit = (version < 'M' ? BBCL_TREES_PER_KIND : grower_limit(version).trees_per_kind)*TREE_TYPES;
    if (!read_bytes(s,count,sizeof count) || get32(count) > limit) return false;
    layout->orchard_count = get_int(count);
    if (!layout->orchard_count) return version >= 'I' && version != 'M';
    if (layout->orchard_count <= (version == 'M' ? BBCL_TREES_PER_KIND : STORY_TREES_PER_KIND))
        return false;
    for (int i = STORY_TREES; i < layout->orchard_count; ++i) {
        uint8_t p[20];
        if (!read_bytes(s,p,sizeof p)) return false;
        layout->tail_trees[i-STORY_TREES] = (FruitTree){
            get_int(p),get_int(p+4),get_int(p+8),get_int(p+12),get_int(p+16)
        };
    }
    return true;
}

static bool write_pots(Stream *s, const FirstDay *day)
{
    int pots = day_slots(day,POTS);
    int paid = pots > POT_COUNT ? pots-POT_COUNT : 0;
    uint8_t count[4];
    put32(count,(uint32_t)paid);
    if (!write_bytes(s,count,sizeof count)) return false;
    for (int i = 0; i < paid; ++i) {
        int lot = FIRST_CITY_POT+i;
        Job job = day->kitchen.jobs[job_slot(POTS,POT_COUNT+i)];
        uint8_t p[20];
        put32(p,(uint32_t)day->lots[lot].x);
        put32(p+4,(uint32_t)day->lots[lot].y);
        put32(p+8,(uint32_t)day_lot_facing(day,lot));
        put32(p+12,(uint32_t)job.food);
        put32(p+16,(uint32_t)job.ticks);
        if (!write_bytes(s,p,sizeof p)) return false;
    }
    return true;
}

static bool read_pots(Stream *s, DayLayout *layout, uint8_t version)
{
    uint8_t count[4];
    if (!read_bytes(s,count,sizeof count) || get32(count) > CITY_POTS) return false;
    layout->city_pots = get_int(count);
    if (!layout->city_pots && version == 'I') return false;
    if (version < 'N' && layout->city_pots > CITY_POT_STEP) return false;
    if (version == 'N' && layout->city_pots <= CITY_POT_STEP) return false;
    if (layout->city_pots > grower_limit(version).pots) return false;
    for (int i = 0; i < layout->city_pots; ++i) {
        uint8_t p[20];
        if (!read_bytes(s,p,sizeof p)) return false;
        layout->pots[i].at = (Cell){get_int(p),get_int(p+4)};
        layout->pots[i].flipped = get_int(p+8);
        layout->pots[i].job = (Job){get_int(p+12),get_int(p+16)};
        // The first six have a bit in the lot mask. Without it BBCi goes by the record.
        if (version >= 'i' && i < SEAM_POTS && layout->pots[i].at.x == -1 && layout->pots[i].at.y == -1)
            layout->seam_lots |= UINT64_C(1) << (SEAM_LOTS+i);
    }
    return true;
}

static int fixed_counters(uint8_t version)
{
    return version == 'C' ? BBCC_COUNTERS : version == 'B' ? BBCB_COUNTERS : 0;
}

// A dormant retry with every portion claimed has no effect: restocking
// or releasing a claim always resets it before the next assignment.
static int pending_retry(const City *city)
{
    if (!city->counter_retry) return 0;
    for (int i = 0; i < COUNTER_SHOPS; ++i)
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            const CounterPortion *p = &city->counters[i][j];
            if (p->food && !p->fish) return city->counter_retry;
        }
    return 0;
}

static bool write_counters(Stream *s, const City *city, uint8_t version)
{
    int count = fixed_counters(version);
    if (version >= 'D') {
        count = COUNTER_SHOPS;
        uint32_t stocked = 0;
        for (int i = 1; i <= count; ++i) stocked += counter_count(city,i,-1) != 0;
        uint8_t bytes[4];
        put32(bytes,stocked);
        if (!write_bytes(s,bytes,sizeof bytes)) return false;
    }
    for (int i = 1; i <= count; ++i) {
        if (version >= 'D') {
            if (!counter_count(city,i,-1)) continue;
            uint8_t address[8];
            put64(address,counter_location(city,i));
            if (!write_bytes(s,address,sizeof address)) return false;
        }
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            const CounterPortion *p = &city->counters[i-1][j];
            uint8_t bytes[PORTION_SIZE];
            put32(bytes,(uint32_t)p->food);
            put64(bytes+4,p->fish);
            put64(bytes+12,p->offer);
            if (!write_bytes(s,bytes,sizeof bytes)) return false;
        }
    }
    return true;
}

static bool read_counters(Stream *s, City *city, uint8_t version)
{
    int count = fixed_counters(version), limit = count;
    if (version >= 'D') {
        // BBCD ends at Bakery 2. From BBCE on, ice cream closes each block.
        limit = version == 'D' ? COUNTER_BAKERY_2 : counter_index(FREEZER,location_limit(version));
        uint8_t bytes[4];
        if (!read_bytes(s,bytes,sizeof bytes) || get32(bytes) > (uint32_t)limit) return false;
        count = (int)get32(bytes);
    }
    int index = 0;
    for (int i = 0; i < count; ++i) {
        ++index;
        if (version >= 'D') {
            uint8_t address[8];
            if (!read_bytes(s,address,sizeof address)) return false;
            CityId id = get64(address);
            if (!id) return false;
            // Only scan forward: unknown, duplicate and reordered addresses fail.
            while (index <= limit && counter_location(city,index) != id) ++index;
            if (index > limit) return false;
        }
        for (int j = 0; j < COUNTER_SIZE; ++j) {
            uint8_t bytes[PORTION_SIZE];
            if (!read_bytes(s,bytes,sizeof bytes)) return false;
            city->counters[index-1][j] = (CounterPortion){get_int(bytes),get64(bytes+4),get64(bytes+12)};
        }
        if (version >= 'D' && !counter_count(city,index,-1)) return false;
    }
    return true;
}

static bool write_festival(Stream *s, const City *city)
{
    const Festival *f = &city->festival;
    uint8_t header[FESTIVAL_SIZE];
    put64(header,f->started);
    put64(header+8,f->eligible);
    put32(header+16,(uint32_t)f->featured);
    put32(header+20,(uint32_t)f->dish_goal);
    put32(header+24,(uint32_t)f->count);
    put64(header+28,city->pennant_count);
    if (!write_bytes(s,header,sizeof header)) return false;
    for (int i = 0; i < f->count; ++i) {
        uint8_t data[MEAL_SIZE];
        put64(data,f->log[i].fish);
        put64(data+8,f->log[i].offer);
        put32(data+16,(uint32_t)f->log[i].food);
        if (!write_bytes(s,data,sizeof data)) return false;
    }
    for (size_t i = 0; i < city->pennant_count; ++i) {
        const CityPennant *p = city->pennants+i;
        uint8_t data[PENNANT_SIZE];
        put64(data,p->id);
        put32(data+8,(uint32_t)p->at.x);
        put32(data+12,(uint32_t)p->at.y);
        put32(data+16,(uint32_t)p->facing);
        put32(data+20,p->placed);
        if (!write_bytes(s,data,sizeof data)) return false;
    }
    return true;
}

static bool read_festival(Stream *s, City *city, const Town *town, CityId next, uint8_t version)
{
    uint8_t header[FESTIVAL_SIZE];
    if (!read_bytes(s,header,sizeof header) || get32(header+24) > FESTIVAL_LOG) return false;
    Festival *f = &city->festival;
    *f = (Festival){
        .started = get64(header), .eligible = get64(header+8), .featured = get_int(header+16),
        .dish_goal = get_int(header+20), .count = get_int(header+24)
    };
    uint64_t pennants = get64(header+28);
    if (!f->started) {
        if (f->eligible || f->featured || f->dish_goal || f->count) return false;
        if (!pennants) return version >= 'P';
    }

    // Bound the permanent array before restoring even one prize. Earlier
    // prizes had to be earned before the current round could be accepted.
    CityProgress progress = city_progress(city);
    uint64_t prior = f->started ? f->started : progress.meals;
    if (progress.homes < FESTIVAL_HOMES || prior < FESTIVAL_SERVED || prior > progress.meals ||
        (uint64_t)f->count > progress.meals-prior || pennants > (prior-FESTIVAL_SERVED)/FESTIVAL_MEALS ||
        pennants > SIZE_MAX/sizeof *city->pennants || pennants > next-city->homes[FESTIVAL_HOMES-1].fish-1)
        return false;
    for (int i = 0; i < f->count; ++i) {
        uint8_t data[MEAL_SIZE];
        if (!read_bytes(s,data,sizeof data)) return false;
        f->log[i] = (FestivalMeal){get64(data),get64(data+8),get_int(data+16)};
    }
    // A later house or branch may already have advanced the shared cursor
    // past this prize. The saved upper bound applies to each array.
    for (uint64_t i = 0; i < pennants; ++i) {
        uint8_t data[PENNANT_SIZE];
        if (!read_bytes(s,data,sizeof data) || get32(data+20) > 1) return false;
        CityPennant p = {
            .id = get64(data), .at = {get_int(data+8),get_int(data+12)},
            .facing = get_int(data+16), .placed = get32(data+20) != 0
        };
        if (p.id >= next || !city_pennant_restore(city,town,p)) return false;
    }
    return true;
}

// BBCh keeps the Glove World rides here, in front of the checksum. BBCi counts
// them as well, so towns of any size can get their rides without a new version.
static bool write_rides(Stream *s)
{
    return write_bytes(s,(uint8_t[4]){0},4);
}

static bool read_rides(Stream *s)
{
    uint8_t count[4];
    return read_bytes(s,count,sizeof count) && !get32(count);
}

// Select the earliest lossless encoding. Zero rejects invalid wishes or purchases.
static uint8_t home_version(const City *city)
{
    uint8_t version = '4';
    const FirstDay *day = city->story;
    // Reserve both pantry and counter stock before counting civilian tastings.
    // Any remainder can have been sold or discarded.
    int64_t spare = (int64_t)day->shakes_made-day->shakes_served-
                    day->kitchen.stock[KELP_SHAKE]-counter_held(city,KELP_SHAKE);
    bool drinks = false;
    for (size_t i = 0; i < city->home_count; ++i) {
        const CityHome *home = &city->homes[i];
        if (!city_wish_valid(day,home) || home->wish.shakes > spare) return 0;
        spare -= home->wish.shakes;
        drinks |= home->wish.shakes || home->wish.food == KELP_SHAKE;
        if (home->look != city_fish_look(home->appearance)) version = '6';
        else if (home->wish.offer && version == '4') version = '5';
    }
    bool grill = city_second(city,GRILL) != NULL;
    bool shake = city_second(city,SHAKE_BAR) != NULL;
    if (day->city_plots > city_plot_limit(city,day)-day_plot_limit(day)) return 0;
    int pots = day_slots(day,POTS);
    if (pots > city_pot_limit(city,day)) return 0;
    // Both the format and the household gate depend on the count of each
    // kind across the Story image and its continuation.
    int most_trees = 0;
    for (int i = 0; i < TREE_TYPES; ++i) {
        int kind = APPLE_TREE+i, trees = day_trees(day,kind);
        if (trees && trees > city_tree_limit(city,day,kind)) return 0;
        if (trees > most_trees) most_trees = trees;
    }
    int highest = 1;
    for (size_t i = 0; i < city->branch_count; ++i)
        if (city->branches[i].number > highest) highest = city->branches[i].number;
    size_t i = 0, tiers = sizeof grower_limits / sizeof *grower_limits;
    for (; i < tiers; ++i) {
        GrowerLimit cap = grower_limits[i];
        if (day->city_plots <= cap.plots && most_trees <= cap.trees_per_kind && pots <= POT_COUNT+cap.pots)
            break;
    }
    if (highest > BRANCH_LIMIT) return 0;
    if (i == tiers || highest > MASKED_LOCATIONS) return 'i';
    if (city->sections) return 'g';
    uint8_t needed = location_versions[highest];
    if (needed < 'R' && pending_retry(city)) needed = 'R';
    if (grower_limits[i].version > needed) return grower_limits[i].version;
    if (needed >= 'P') return needed;
    if (city->festival.started || city->pennant_count) return 'O';
    if (pots > POT_COUNT+CITY_POT_STEP) return 'N';
    if (most_trees > BBCL_TREES_PER_KIND) return 'M';
    if (day->city_plots > BBCK_PLOTS) return 'L';
    if (needed) return needed; // Third or fourth location.
    if (pots > POT_COUNT) return 'I';
    if (most_trees > STORY_TREES_PER_KIND) return 'H';
    if (day->city_plots > BBC9_PLOTS) return 'G';
    // Branch validation has already checked each chain, number and allowance.
    if (city_second(city,FLORIST) || city_second(city,PERFUMERY)) return 'F';
    if (city_second(city,JUICER) || city_second(city,FREEZER)) return 'E';
    if (city->branch_count > (size_t)grill + shake) return 'D';
    for (int index = BBCC_COUNTERS; index > 0; --index) {
        if (!counter_count(city,index,-1)) continue;
        // Wave 37 cannot resume counter orders until the second grill opens.
        const CityBranch *second = city_second(city,GRILL);
        return index > BBCB_COUNTERS || !second || second->construction || second->opening ? 'C' : 'B';
    }
    if (drinks) return 'A';
    return day->city_plots ? '9' : shake ? '8' : grill ? '7' : version;
}

// BBC2 keeps the 16 clearing slots shared with the original town. The first
// bit marks an outer clear. Other bits identify jobs requiring signed cells.
static bool clear_state(const City *city)
{
    const FirstDay *d = city->story;
    bool cleared = false;
    for (size_t i = 0; i < city->count; ++i) {
        const CityParcel *p = city->parcels+i;
        if ((unsigned)p->at.x < 4 && (unsigned)p->at.y < 4) continue;
        for (int j = 0; j < CITY_CELLS; ++j) {
            // Planks hold the road bit themselves and never take asphalt.
            if (p->edits[j] & (CITY_CLEAR_1 | p->planks)) return false;
            if (!(p->edits[j] & CITY_CLEAR_0)) continue;
            if (!p->roots[j]) return false;
            cleared = true;
        }
    }
    if (cleared != d->outer_cleared) return false;
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        ClearingJob job = d->clearing[i];
        if (!job.kind || town_inside(job.cell)) continue;
        if (job.part || !city_owned(city,job.cell) || city_at(city,job.cell) ||
            city_paved(city,job.cell) || city_root_kind(city,job.cell) != (int)job.kind) return false;
    }
    return true;
}

static bool write_clearing(Stream *s, const FirstDay *day)
{
    uint32_t mask = day->outer_cleared;
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i)
        if (day->clearing[i].kind && !town_inside(day->clearing[i].cell)) mask |= 2u << i;
    uint8_t bytes[16];
    put32(bytes,mask);
    if (!write_bytes(s,bytes,4)) return false;
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        if (!(mask & (2u << i))) continue;
        ClearingJob job = day->clearing[i];
        put32(bytes,(uint32_t)job.cell.x);
        put32(bytes+4,(uint32_t)job.cell.y);
        put32(bytes+8,job.kind);
        put32(bytes+12,(uint32_t)job.ticks);
        if (!write_bytes(s,bytes,sizeof bytes)) return false;
    }
    return true;
}

// The first LE32 plot word precedes the campus flag. Later words follow it.
static unsigned plot_words(uint8_t version)
{
    return (version >= '3') + (version >= 'L') + (version >= 'T') +
           (version >= 'Z') + (version >= 'd');
}

// Whatever stands at (-1,-1) has to be told from the lots and plots that
// don't exist, which are kept there too. Only one origin fits.
static int corner(const FirstDay *day)
{
    for (int lot = 0; lot < SEAM_LOTS; ++lot)
        if ((day->seam_lots >> lot) & 1u) return lot+1;
    for (int plot = 0; plot < EXTRA_PLOTS; ++plot)
        if (plot_mask_has(day->seam_plots,plot)) return -1-plot;
    return 0;
}

static bool write_layout(Stream *s, const City *city, uint8_t version)
{
    const FirstDay *day = city->story;
    uint8_t bytes[16];
    if (version >= 'i') {
        put32(bytes,(uint32_t)corner(day));
        put32(bytes+4,day->outer_campus);
        put32(bytes+8,city->sections ? (uint32_t)city->boardwalk : 0);
        return write_bytes(s,bytes,12);
    }
    unsigned words = plot_words(version);
    if (!plot_mask_fits(day->seam_plots,32*words)) return false;
    if (!words) return true;
    put64(bytes,day_seam_word(day));
    put32(bytes+8,(uint32_t)day->seam_plots.words[0]);
    put32(bytes+12,day->outer_campus);
    if (!write_bytes(s,bytes,sizeof bytes)) return false;
    for (unsigned i = 1; i < words; ++i) {
        put32(bytes,(uint32_t)(day->seam_plots.words[i/2] >> (32*(i%2))));
        if (!write_bytes(s,bytes,4)) return false;
    }
    if (version < 'g') return true;
    put32(bytes,(uint32_t)city->boardwalk);
    return write_bytes(s,bytes,4);
}

static bool read_layout(Stream *s, DayLayout *layout, int *column, uint8_t version)
{
    uint8_t bytes[16];
    if (version >= 'i') {
        if (!read_bytes(s,bytes,12) || get32(bytes+4) > 1) return false;
        int at = get_int(bytes);
        if (at > SEAM_LOTS || at < -EXTRA_PLOTS) return false;
        if (at > 0) layout->seam_lots = UINT64_C(1) << (at-1);
        if (at < 0) plot_mask_set(&layout->seam_plots,(unsigned)(-1-at),true);
        layout->outer_campus = get32(bytes+4) != 0;
        *column = get_int(bytes+8);
        return true;
    }
    if (!read_bytes(s,bytes,sizeof bytes) || get32(bytes+12) > 1) return false;
    layout->seam_lots = get64(bytes);
    layout->seam_plots.words[0] = get32(bytes+8);
    layout->outer_campus = get32(bytes+12) != 0;
    for (unsigned i = 1; i < plot_words(version); ++i) {
        if (!read_bytes(s,bytes,4)) return false;
        layout->seam_plots.words[i/2] |= (uint64_t)get32(bytes) << (32*(i%2));
    }
    if (version < 'g') return true;
    if (!read_bytes(s,bytes,4)) return false;
    *column = get_int(bytes);
    return true;
}

static bool write_city(Stream *s, const City *city, const uint8_t *story, size_t size, uint8_t version)
{
    const FirstDay *day = city->story;
    size_t base = 4 + (size_t)(day_expansions(day)-day->outer_parcels);
    if (city->count < base) return false;
    size_t first = 0;
    while (first < city->used && city->records[first].id < CITY_DYNAMIC) ++first;

    if (city->attached && (city->count-base != (size_t)day->outer_parcels ||
                           !city_connected(city) || !clear_state(city))) return false;
    uint8_t header[HEADER_SIZE] = "BBC";
    header[3] = version;
    put32(header + STORY_SIZE, (uint32_t)size);
    put64(header + SEED, city->seed);
    put32(header + GENERATION, city->generation);
    put64(header + NEXT_ID, city->next_id);
    put64(header + PARCELS, city->count - base);
    put64(header + RECORDS, city->used - first);
    if (!write_bytes(s, header, sizeof header) || !write_bytes(s, story, size) ||
        !write_layout(s, city, version)) return false;
    if (version >= '4') {
        uint8_t count[8];
        put64(count,city->home_count);
        if (!write_bytes(s,count,sizeof count)) return false;
        if (version >= '7') {
            put64(count,city->branch_count);
            if (!write_bytes(s,count,sizeof count)) return false;
        }
        if (version >= '9' && !write_garden(s,day,version)) return false;
        if (version >= 'H' && !write_orchard(s,day)) return false;
        if (version >= 'I' && !write_pots(s,day)) return false;
    }
    if (city->attached && !write_clearing(s,day)) return false;
    size_t saved = 0;
    for (size_t i = 0; i < city->count; ++i) {
        const CityParcel *p = &city->parcels[i];
        // Live purchases may alternate between the original mask and a
        // new strip of land. Only the latter needs a separate edit block.
        if (day_owned(day,(Cell){p->at.x*DAY_EDGE,p->at.y*DAY_EDGE})) continue;
        ++saved;
        uint8_t at[8];
        put32(at, (uint32_t)p->at.x);
        put32(at + 4, (uint32_t)p->at.y);
        if (!write_bytes(s, at, sizeof at) || !write_bytes(s, p->edits, CITY_CELLS)) return false;
    }
    if (saved != city->count-base) return false;
    for (size_t i = first; i < city->used; ++i)
        if (!write_record(s, &city->records[i])) return false;
    for (size_t i = 0; i < city->home_count; ++i)
        if (!write_home(s, &city->homes[i])) return false;
    if (version >= '5') {
        for (size_t i = 0; i < city->home_count; ++i)
            if (!write_wish(s, &city->homes[i].wish)) return false;
    }
    if (version >= '6') {
        for (size_t i = 0; i < city->home_count; ++i)
            if (!write_bytes(s, &city->homes[i].look, 1)) return false;
    }
    for (size_t i = 0; i < city->branch_count; ++i)
        if (!write_branch(s,&city->branches[i],city->story->builder)) return false;
    if (version >= 'A') {
        for (size_t i = 0; i < city->home_count; ++i) {
            const CivilianWish *w = &city->homes[i].wish;
            uint8_t data[12];
            put32(data,(uint32_t)w->shakes);
            put32(data+4,(uint32_t)w->shake_window);
            put32(data+8,(uint32_t)w->fur_ticks);
            if (!write_bytes(s,data,sizeof data)) return false;
        }
    }
    if (!write_counters(s,city,version)) return false;
    if (version >= 'R') {
        uint8_t delay[4];
        put32(delay,(uint32_t)pending_retry(city));
        if (!write_bytes(s,delay,sizeof delay)) return false;
    }
    if (version >= 'O' && !write_festival(s,city)) return false;
    if (version >= 'h' && !write_rides(s)) return false;
    uint8_t sum[4];
    put32(sum, s->hash);
    return fwrite(sum, 1, sizeof sum, s->file) == sizeof sum && !ferror(s->file);
}

static bool read_extension(Stream *s, City *city, const uint8_t *header, int column,
                           uint64_t homes, uint64_t branches)
{
    uint64_t parcels = get64(header + PARCELS), records = get64(header + RECORDS);
    CityId next = get64(header + NEXT_ID);
    if (get32(header + GENERATION) != city_generation(city) ||
        parcels > SIZE_MAX / sizeof *city->parcels - city->count ||
        records > SIZE_MAX / sizeof *city->records - city->used ||
        next < city->next_id || records > next - city->next_id ||
        branches > next - city->next_id - records ||
        homes > (next - city->next_id - records - branches) / 2 || homes > SIZE_MAX / sizeof *city->homes ||
        homes > (city->count + parcels) * CITY_CELLS / 4) return false;

    for (uint64_t i = 0; i < parcels; ++i) {
        uint8_t data[8 + CITY_CELLS];
        if (!read_bytes(s, data, sizeof data)) return false;
        for (int j = 0; j < CITY_CELLS; ++j)
            if (data[8 + j] & ~(CITY_ROAD | CITY_CLEAR_0 | CITY_CLEAR_1)) return false;
        Cell p = {get_int(data),get_int(data + 4)};
        if (city->expanded_save && (unsigned)p.x < 4 && (unsigned)p.y < 4) return false;
        // The first section has to find the strip in the saved column, given
        // only the sand bought before it. Nothing else may follow it there.
        // The strip never reaches column 0, which stands for no section.
        bool section = column && p.x == column && p.y >= BOARDWALK_TOP &&
                       p.y < BOARDWALK_TOP+BOARDWALK_SECTIONS;
        if (!(section ? city_extend_section(city,p) : city_extend(city,p))) return false;
        memcpy(city->parcels[city->count - 1].edits, data + 8, CITY_CELLS);
        for (int j = 0; j < CITY_CELLS; ++j) {
            if (!(data[8+j] & CITY_ROAD)) continue;
            Cell c = {p.x*DAY_EDGE+j%DAY_EDGE,p.y*DAY_EDGE+j/DAY_EDGE};
            if (city_obstacle(city,c)) return false;
        }
    }
    if (header[3] >= 'i' && column != (city->sections ? city->boardwalk : 0)) return false;
    for (uint64_t i = 0; i < records; ++i)
        if (!read_record(s, city)) return false;
    // Install land and all earlier occupants before validating the 2x2 sites
    // and walking cells. Each restored pair advances the shared ID cursor.
    if (city->expanded_save) {
        Town town;
        if (!day_town(city->story,&town) || !city_sync_story(city,&town) || !clear_state(city))
            return false;
        CityLayout layout = city_layout(city,&town);
        for (uint64_t i = 0; i < homes; ++i)
            if (!read_home(s,city,&layout,next)) return false;
        if (header[3] >= '5') {
            for (size_t i = 0; i < city->home_count; ++i)
                if (!read_wish(s,&city->homes[i].wish)) return false;
        }
        if (header[3] >= '6') {
            for (size_t i = 0; i < city->home_count; ++i)
                if (!read_bytes(s,&city->homes[i].look,1)) return false;
        }
        // Branches and pennants can occupy gaps between household pairs.
        // Validate the shared cursor only after restoring all three arrays.
        CityProgress progress = city_progress(city);
        for (uint64_t i = 0; i < branches; ++i)
            if (!read_branch(s,city,&layout,progress,next,header[3])) return false;
        if (header[3] >= 'A') {
            for (size_t i = 0; i < city->home_count; ++i) {
                uint8_t data[12];
                if (!read_bytes(s,data,sizeof data)) return false;
                CivilianWish *w = &city->homes[i].wish;
                w->shakes = get_int(data);
                w->shake_window = get_int(data+4);
                w->fur_ticks = get_int(data+8);
            }
        }
        // Check shared ingredients again with all held portions and jobs present.
        if (!read_counters(s,city,header[3])) return false;
        if (header[3] >= 'R') {
            uint8_t delay[4];
            if (!read_bytes(s,delay,sizeof delay) || get32(delay) > SIM_HZ) return false;
            city->counter_retry = get_int(delay);
            if (city->counter_retry != pending_retry(city)) return false;
        }
        if (header[3] >= 'O' && !read_festival(s,city,&town,next,header[3])) return false;
        if (header[3] >= 'h' && !read_rides(s)) return false;
        if (header[3] >= '4' && (!city_houses_valid(city,&town) || !counters_valid(city) ||
                                 !city_branches_valid(city,&town) || !city_pennants_valid(city,&town) ||
                                 !festival_valid(city) || (homes && next != city->next_id) ||
                                 home_version(city) != header[3])) return false;
    }
    if (next < city->next_id) return false;
    city->next_id = next;
    uint8_t sum[4];
    return fread(sum, 1, sizeof sum, s->file) == sizeof sum && get32(sum) == s->hash &&
           city_connected(city);
}

static City *read_city(FILE *file, uint64_t legacy_seed, bool live)
{
    Stream s = {file, fnv_basis};
    uint8_t header[HEADER_SIZE], data[DAY_SAVE_BYTES];
    FirstDay story;
    if (!read_bytes(&s, header, 4)) return NULL;
    bool bbc3 = live && !memcmp(header,"BBC3",4);
    // Versions are case-sensitive. Never accept punctuation between ranges.
    bool has_homes = live && !memcmp(header,"BBC",3) &&
                     ((header[3] >= '4' && header[3] <= '9') ||
                      (header[3] >= 'A' && header[3] <= 'Z') ||
                      (header[3] >= 'a' && header[3] <= 'g') || header[3] == 'i');
    bool boardwalk = has_homes && header[3] >= 'g';
    if (!bbc3 && !has_homes && memcmp(header, live ? "BBC2" : "BBC1", 4)) {
        memcpy(data, header, 4);
        size_t size = 4 + fread(data + 4, 1, sizeof data - 4, file);
        if (!day_decode(&story, data, size)) return NULL;
        City *city = city_import(&story, legacy_seed);
        if (city && live) {
            // An older Story can upgrade on decode. Keep its verified on-disk checksum.
            city->slot_hash = get32(data + size - 4);
            city->has_story_hash = true;
        }
        return city;
    }
    if (!read_bytes(&s, header + 4, sizeof header - 4)) return NULL;
    uint32_t size = get32(header + STORY_SIZE);
    uint64_t extra = live ? get64(header+PARCELS) : 0;
    if (extra > INT_MAX-12 || (bbc3 && !extra) || size > sizeof data ||
        !read_bytes(&s, data, size)) return NULL;
    DayLayout layout = {0};
    int column = 0;
    bool signed_save = bbc3 || (has_homes && extra);
    if (bbc3 || has_homes) {
        if (!read_layout(&s,&layout,&column,header[3])) return NULL;
        if (!extra && (layout.seam_lots || plot_mask_any(layout.seam_plots) || layout.outer_campus))
            return NULL;
    }
    uint64_t homes = 0, branches = 0;
    if (has_homes) {
        uint8_t count[8];
        if (!read_bytes(&s,count,sizeof count)) return NULL;
        homes = get64(count);
        // Sections need no households. Every earlier version was written for them.
        if (!boardwalk && (!homes || (header[3] >= 'O' && header[3] != 'R' && homes < FESTIVAL_HOMES)))
            return NULL;
        if (header[3] >= '7') {
            if (!read_bytes(&s,count,sizeof count)) return NULL;
            branches = get64(count);
            // Even with all eight chains, the shared progression allows fewer
            // extra locations than occupied homes. Restore checks each exact gate.
            if ((!branches && header[3] < '9') || branches > homes ||
                branches > branch_count_limit(header[3])) return NULL;
        }
        if (header[3] >= '9' && !read_garden(&s,&layout,header[3])) return NULL;
        if (header[3] >= 'H' && !read_orchard(&s,&layout,header[3])) return NULL;
        if (header[3] >= 'I' && !read_pots(&s,&layout,header[3])) return NULL;
    }
    uint8_t fields[16] = {0};
    if (live && !read_bytes(&s,fields,4)) return NULL;
    uint32_t mask = get32(fields);
    bool use_layout = signed_save || layout.city_plots || layout.orchard_count || layout.city_pots;
    if ((!extra && mask) || mask >> (CLEAR_JOB_COUNT+1) ||
        !day_decode_city(&story,data,size,(int)extra,(mask&1) != 0,
                         use_layout ? &layout : NULL) ||
        (homes && day_housing_status(&story) != HOUSING_READY)) return NULL;
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        if (!(mask & (2u << i))) continue;
        if (story.clearing[i].kind || !read_bytes(&s,fields,sizeof fields)) return NULL;
        Cell c = {get_int(fields),get_int(fields+4)};
        uint32_t kind = get32(fields+8);
        if (town_inside(c) || !kind || kind >= KIND_COUNT || get32(fields+12) > INT_MAX) return NULL;
        story.clearing[i] = (ClearingJob){c,0,(Kind)kind,get_int(fields+12)};
    }
    City *city = city_import(&story, get64(header + SEED));
    if (!city) return NULL;
    city->expanded_save = live;
    city->signed_save = signed_save;
    if (!read_extension(&s, city, header, column, homes, branches)) {
        city_free(city);
        return NULL;
    }
    city->slot_hash = s.hash;
    city->has_slot_hash = live;
    return city;
}

static City *read_and_close(FILE *file, uint64_t legacy_seed, bool live)
{
    City *city = read_city(file, legacy_seed, live);
    bool ok = city && fgetc(file) == EOF && !ferror(file);
    if (fclose(file) != 0 || !ok) {
        city_free(city);
        return NULL;
    }
    return city;
}

static bool load(City **out, const char *path, uint64_t legacy_seed, bool live)
{
    if (!out || !path || !*path) return false;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    City *city = read_and_close(file, legacy_seed, live);
    if (!city) return false;
    city_free(*out);
    *out = city;
    return true;
}

bool city_load(City **out, const char *path, uint64_t legacy_seed)
{
    return load(out,path,legacy_seed,false);
}

bool city_slot_load(City **out, const char *path, uint64_t legacy_seed)
{
    return load(out,path,legacy_seed,true);
}

// Tag the verified checksum so a plain Story cannot be mistaken for an
// expanded town with the same checksum. Zero means no version was read.
static uint64_t slot_revision(const City *city)
{
    if (!city->has_slot_hash && !city->has_story_hash) return 0;
    return ((uint64_t)(city->has_slot_hash ? 2 : 1) << 32) | city->slot_hash;
}

StoryFileState city_slot_inspect(FirstDay *day, const char *path, uint64_t *revision)
{
    if (revision) *revision = 0;
    if (!day || !path || !*path) return STORY_UNREADABLE;
    FILE *file = fopen(path,"rb");
    if (!file) return errno == ENOENT ? STORY_ABSENT : STORY_UNREADABLE;
    City *city = read_and_close(file,0,true);
    if (!city) return STORY_UNREADABLE;
    *day = *city->story;
    if (revision) *revision = slot_revision(city);
    city_free(city);
    return STORY_SAVED;
}

bool city_slot_summary(FirstDay *day, const char *path)
{
    return city_slot_inspect(day,path,NULL) == STORY_SAVED;
}

bool city_slot_delete(const char *path, uint64_t revision)
{
    SaveLock lock;
    if (!revision || save_lock(&lock,path) != SAVE_LOCKED) return false;
    FirstDay day;
    uint64_t current;
    bool ok = city_slot_inspect(&day,path,&current) == STORY_SAVED &&
              current == revision && remove(path) == 0;
    save_unlock(&lock);
    return ok;
}

bool city_slot_conflict(const City *city)
{
    return city && city->slot_conflict;
}

bool city_slot_busy(const City *city)
{
    return city && city->slot_lock == SAVE_BUSY;
}

bool city_slot_lock_error(const City *city)
{
    return city && city->slot_lock == SAVE_LOCK_ERROR;
}

static bool can_create(City *city, bool updating)
{
    if (errno != ENOENT) return false;
    city->slot_conflict = updating;
    return !updating;
}

static bool keeps_growers(const City *city, const City *previous)
{
    if (day_slots(city->story,POTS) < day_slots(previous->story,POTS)) return false;
    // Permanent tree IDs follow planting order, even after a move.
    for (int i = 0; i < TREE_LIMIT && previous->story->trees[i].kind; ++i)
        if (city->story->trees[i].kind != previous->story->trees[i].kind) return false;
    return true;
}

static bool write_plain_locked(City *city, const char *path, bool updating)
{
    if (!counters_valid(city) || city->pennant_count || !festival_valid(city)) return false;

    FILE *old = fopen(path,"rb");
    if (old) {
        City *previous = read_and_close(old,city->seed,true);
        if (!previous) return false;
        city->slot_conflict = !previous->has_story_hash || slot_revision(city) != slot_revision(previous) ||
                              !keeps_growers(city,previous);
        city_free(previous);
        if (city->slot_conflict) return false;
    } else if (!can_create(city,updating)) return false;

    if (!day_write_locked(city->story,path,&city->slot_hash)) return false;
    city->has_slot_hash = false;
    city->has_story_hash = true;
    return true;
}

static bool needs_signed_layout(const Town *town)
{
    for (int i = 0; i < town->count; ++i) {
        Object o = town->objects[i];
        Footprint f = town_footprint(town,footprints,i);
        if (o.x < 0 || o.y < 0 || o.x > TOWN_SIZE-f.w || o.y > TOWN_SIZE-f.h) return true;
    }
    return false;
}

// Homes are append-only. An older session can have just as many homes,
// or even newer offers from expiry, while missing a committed delivery.
static bool keeps_households(const City *city, const City *previous)
{
    if (city->home_count < previous->home_count) return false;
    for (size_t i = 0; i < previous->home_count; ++i) {
        const CityHome *a = &previous->homes[i], *b = &city->homes[i];
        // Even a site without an offer already owns its resident and look.
        if (city->seed != previous->seed || a->fish != b->fish || a->look != b->look ||
            a->appearance != b->appearance || a->name != b->name || a->favorite != b->favorite ||
            b->construction > a->construction) return false;
        const CivilianWish *old = &a->wish, *now = &b->wish;
        if (!old->offer) continue;
        if (!now->offer || now->served < old->served || now->shakes < old->shakes ||
            now->shakes-old->shakes > now->served-old->served) return false;
        if (now->shakes == old->shakes &&
            (now->shake_window > old->shake_window || now->fur_ticks > old->fur_ticks)) return false;
        // Compare serials across wrap (UINT64_MAX advances to 1). During
        // one offer age can only increase and both countdowns can only fall.
        if (now->offer - old->offer > UINT64_MAX/2) return false;
        if (now->offer == old->offer &&
            (now->age < old->age || now->wait > old->wait || now->eating > old->eating)) return false;
    }
    return true;
}

static bool keeps_branches(const City *city, const City *previous)
{
    if (city->branch_count < previous->branch_count ||
        city->story->extra_freezers < previous->story->extra_freezers) return false;
    for (int i = 0; i < 2; ++i) {
        const GiftOrder *old = &previous->story->gifts[i], *now = &city->story->gifts[i];
        if (now->extra_slots < old->extra_slots || now->delivered < old->delivered) return false;
        if (old->recipient && now->delivered == old->delivered &&
            (now->recipient != old->recipient || now->cooldown > old->cooldown)) return false;
    }
    for (size_t i = 0; i < previous->branch_count; ++i) {
        const CityBranch *a = &previous->branches[i], *b = &city->branches[i];
        if (a->id != b->id || a->station != b->station || a->number != b->number ||
            b->slots < a->slots || b->construction > a->construction ||
            (!a->construction && !a->opening && b->opening))
            return false;
    }
    return true;
}

// Canceling an accepted round can remove the BBCO extension. A claimed
// pennant, including one returned to storage, always keeps its original ID.
static bool keeps_pennants(const City *city, const City *previous)
{
    if (city->pennant_count < previous->pennant_count) return false;
    for (size_t i = 0; i < previous->pennant_count; ++i)
        if (city->pennants[i].id != previous->pennants[i].id) return false;
    if (city->pennant_count > previous->pennant_count)
        return city->pennants[previous->pennant_count].id >= previous->next_id;
    // A completed round stays claimable until a new prize takes its place.
    return !previous->festival.started || !festival_progress(&previous->festival).complete ||
           festival_progress(&city->festival).complete;
}

static bool write_city_locked(City *city, const char *path, bool updating)
{
    if (city->count > city->capacity || city->used > city->reserved ||
        city->branch_count > city->home_count ||
        (!city->home_count && (city->pennant_count || city->story->city_plots || city_orchard(city->story) ||
                              day_placed(city->story,FIRST_CITY_POT)))) return false;
    if (!city->attached && (city->expanded_save || city->home_count || city->branch_count || city->sections ||
                            city->story->outer_parcels || city->story->signed_layout)) return false;
    char tmp[4096];
    int n = snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof tmp) return false;
    uint8_t story[DAY_SAVE_BYTES];
    size_t size = day_encode(city->story, story);
    if (!size) return false;
    bool signed_save = city->signed_save;
    if (city->attached) {
        Town town;
        if (!day_town(city->story,&town) || !city_houses_valid(city,&town) ||
            !city_branches_valid(city,&town) || !city_pennants_valid(city,&town) ||
            !city_validate_layout(city,&town)) return false;
        signed_save = signed_save || needs_signed_layout(&town);
    }
    if (!counters_valid(city) || !festival_valid(city)) return false;

    // The standalone review can import Story for comparison, but may
    // replace only a previous review file. Live migration is explicit.
    FILE *old = fopen(path, "rb");
    if (old) {
        if (!city->attached) {
            uint8_t magic[4];
            if (fread(magic,1,4,old) != 4 || memcmp(magic,"BBC1",4) ||
                fseek(old,0,SEEK_SET) != 0) {
                fclose(old);
                return false;
            }
        }
        City *previous = read_and_close(old, city->seed, city->attached);
        if (!previous) return false;
        bool kept = (!city->attached || (slot_revision(city) == slot_revision(previous) &&
                                         keeps_growers(city,previous))) &&
                    keeps_households(city,previous) && keeps_branches(city,previous) &&
                    keeps_pennants(city,previous) &&
                    city->story->city_plots >= previous->story->city_plots &&
                    day_story_plots(city->story) >= day_story_plots(previous->story);
        signed_save = signed_save || previous->signed_save;
        city_free(previous);
        if (!kept) {
            city->slot_conflict = true;
            return false;
        }
    } else if (!can_create(city,updating)) return false;

    if (signed_save && (!city->attached || !city->story->outer_parcels)) return false;
    uint8_t version = !city->attached ? '1' : signed_save ? '3' : '2';
    if (city->home_count || city->sections) {
        version = home_version(city);
        if (!version) return false;
    }
    FILE *file = fopen(tmp, "wb");
    if (!file) return false;
    Stream s = {file, fnv_basis};
    if (!save_finish(file, write_city(&s, city, story, size, version), tmp, path)) return false;
    city->slot_hash = s.hash;
    city->has_slot_hash = city->attached;
    city->has_story_hash = false;
    return true;
}

typedef enum { CITY_FILE, SLOT_SAVE, SLOT_UPDATE } SaveMode;

static bool save_session(City *city, const char *path, SaveMode mode)
{
    if (!city) return false;
    city->slot_conflict = false;
    city->slot_lock = SAVE_LOCKED;
    if (mode != CITY_FILE && !city->attached) return false;
    SaveLock lock;
    city->slot_lock = save_lock(&lock,path);
    if (city->slot_lock != SAVE_LOCKED) return false;
    // Both formats share a pathname and a staging file. Keep the same
    // lock through the previous-file check, replacement and hash update.
    bool plain = mode != CITY_FILE && !city->expanded_save && !city->home_count && !city->branch_count;
    bool ok = plain ? write_plain_locked(city,path,mode == SLOT_UPDATE) :
                      write_city_locked(city,path,mode == SLOT_UPDATE);
    save_unlock(&lock);
    return ok;
}

bool city_slot_save(City *city, const char *path)
{
    return save_session(city,path,SLOT_SAVE);
}

bool city_slot_update(City *city, const char *path)
{
    return save_session(city,path,SLOT_UPDATE);
}

bool city_save(City *city, const char *path)
{
    return save_session(city,path,CITY_FILE);
}
