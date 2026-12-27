/* HEX-594 / HEX-586 / HEX-593: every step of the city is like the one before: a shop
 * of each chain, ten homes, twelve plots, six trees of each kind and six pots. One town
 * takes them all, from the first shops to CITY_LOCATIONS, and comes back from disk after
 * each. BBCi has to carry it from the thirteenth on. At the end it asks for one more. */
#include "core/city_internal.h"
#include "core/city_route.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// The whole town uses this copy of the counter walker. It counts the cells that
// each tick looks at, and can run out of memory once.
static size_t cells_seen, longest_search;
static bool fail_queue;

static CityRoute measured_route(const City *city, Cell start, CityId id, CityBlockedFn blocked,
                                void *context, CityRouteCosts *costs)
{
    CityRoute route = city_route_candidate(city,start,id,blocked,context,costs);
    cells_seen += route.visited;
    if (route.visited > longest_search) longest_search = route.visited;
    return route;
}

static void *scarce_malloc(size_t bytes)
{
    if (!fail_queue) return malloc(bytes);
    fail_queue = false;
    return NULL;
}

#define malloc scarce_malloc
#define city_route_candidate measured_route
#include "core/counter_walk.c"
#undef city_route_candidate
#undef malloc

// Eighteen parcels a side hold 50 shops of each chain with their homes and suppliers.
enum { CHAINS = 8, SIDE = 18, RINGS = (SIDE-4)/2, NORTH_BLOCK = 16+2, CORNER_BLOCK = 16+4*4,
       SHOP_BLOCKS = 4*(CITY_LOCATIONS-1), SAVE_LIMIT = 1 << 20,
       MASKED = 12, // The last step of BBCf and BBCg.
       // BBCi, see city_save.c. The Story image has its own length in the header.
       PARCELS = 28, RECORDS = 36, HEADER = 44, PARCEL = 8+CITY_CELLS, PLOT = 16, TREE = 20, POT = 20,
       HOME = 84, WISH = 44, TASTING = 12, BRANCH = 100, COUNTER = 88, FESTIVAL = 36, MEAL = 20, PENNANT = 24 };
static const Station chains[CHAINS] = {GRILL,OVEN,JUICER,SHAKE_BAR,FREEZER,FRUIT,FLORIST,PERFUMERY};
static const char path[] = "city-growth-test.town1", other[] = "city-growth-test.town2";
static const Cell corner = {-1,-1};
static const char versions[] = "-6RRRRTVXZbdf"; // Of the steps up to MASKED.
static FirstDay day;
static Town town;
static City *city;
static uint8_t saved[SAVE_LIMIT], again[SAVE_LIMIT], kept[SAVE_LIMIT];
static size_t size, kept_size;
static int planted; // Growers in the shop blocks so far.

static uint32_t word_at(const uint8_t *p)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= (uint32_t)p[i] << (8*i);
    return v;
}

static uint64_t long_at(const uint8_t *p) { return word_at(p) | (uint64_t)word_at(p+4) << 32; }

static void set_word(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static void sign(uint8_t *data, size_t n)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i+4 < n; ++i) hash = (hash ^ data[i])*16777619u;
    set_word(data+n-4,hash);
}

static size_t read_file(const char *name, uint8_t *data)
{
    FILE *f = fopen(name,"rb");
    CHECK(f);
    size_t n = fread(data,1,SAVE_LIMIT,f);
    CHECK(n < SAVE_LIMIT && !ferror(f) && !fclose(f));
    return n;
}

static void write_file(const uint8_t *data, size_t n)
{
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,n,f) == n && !fclose(f));
}

static void put_down(int kind)
{
    // Leave room at the north-western corner for whatever moves there later.
    for (int y = 5; y < TOWN_SIZE; ++y)
        for (int x = 1; x < TOWN_SIZE; ++x) {
            Object o = {kind,x,y};
            if (day_check(&day,&town,o,-1) != PLACE_OK) continue;
            CHECK(day_build(&day,&town,o));
            return;
        }
    CHECK(false);
}

// Streets along the north and west edge of every block, sand cleared.
static void add_block(int x, int y)
{
    CHECK(city_extend(city,(Cell){x,y}));
    ++day.outer_parcels;
    day.signed_layout = city->expanded_save = true;
    for (int i = 0; i < CITY_CELLS; ++i) {
        Cell c = {x*DAY_EDGE+i%DAY_EDGE,y*DAY_EDGE+i/DAY_EDGE};
        if (city_obstacle(city,c)) {
            CHECK(city_clear(city,c,0));
            day.outer_cleared = true;
        }
        if (!(i%DAY_EDGE) || i < DAY_EDGE) CHECK(city_pave(city,c,true));
    }
}

static void begin(void)
{
    city_free(city);
    city = NULL;
    planted = 0;
    day_init(&day);
    day.random = 4173;
    day.sectors = 0xffff;
    day.kitchen.coins = 80000000;
    day.kitchen.xp = passport_xp(PASSPORT_LAST);
    CHECK(day_town(&day,&town));
    put_down(PINEAPPLE);
    day.harvests = 63;
    day.kitchen.stock[BURGER] = 1;
    put_down(DAVE_HOME);
    CHECK(day_deliver(&day,DAVE,0,NULL) && day_clear(&day,(Cell){26,9},0));
    const int sites[] = {BAKERY,MOAI,ROCK_HOME,NET_STORE,JUDY_HOME,HARRY_HOME,TREEDOME,POLICE_STATION,
                         CHUM_BUCKET,CHUMINATOR,ANCHOR_HOME,JAIL,CINEMA,FRANK_HOME,MARTHA_HOME,TOMMY_HOME};
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) put_down(sites[i]);
    CHECK(day_welcome_gene(&day));
    day.chum_made = day.chum_served = day.wishes[PLANKTON].served = 1;
    day.lab_done = day.work_done[PLANKTON] = 1;
    put_down(WORKSHOP);
    CHECK(passport_claim(&day,PASSPORT_LAST,NULL));
    day.jelly = 10000;
    day.kelp_harvests = 4000;
    const int shops[] = {KELPSHAKE,MARKET,JUICE_BAR,ICE_CREAM,FLOWER_SHOP,FLOWER_POT,PERFUME_SHOP};
    for (size_t i = 0; i < sizeof shops/sizeof *shops; ++i) put_down(shops[i]);
    put_down(ORANGE_TREE);
    put_down(LANTERN);
    day.learned[0] = recipes[CROUTONS].did;
    day.learned[1] = recipes[SEA_SIR_SALAD].did;
    day.wishes[KRABS].served = day.growth_orders = 150;
    day.wishes[SPONGEBOB].served = 1;
    day.croutons_made = day.jelly_toast_made = 1;
    day.wishes[DAVE] = (Wish){SALAD,0,3};
    day.shakes_made = day.shakes_served = 2;
    day.kelp_furry = day.kelp_recovered = 1;
    CHECK(day_valid(&day));
    city = city_import(&day,9981);
    CHECK(city && city_attach(city,&day));
    // Rings around the original town. They cross the boardwalk, so they are sand
    // from an older version. Its strip lies east of them all.
    for (int r = 1; r <= RINGS; ++r) {
        int low = -r, high = 3+r;
        for (int i = low+1; i < high; ++i) {
            add_block(low,i);
            add_block(high,i);
            add_block(i,low);
            add_block(i,high);
        }
        add_block(low,low);
        add_block(high,low);
        add_block(low,high);
        add_block(high,high);
    }
    CHECK(city_parcel_count(city) == SIDE*SIDE);
}

// Blocks in the order of purchase. The one that ends at (-1,-1) stays empty, and so
// does its neighbor: something large on that cell reaches into it.
static Cell block_at(int i)
{
    Cell at;
    i += 16;
    i += i >= NORTH_BLOCK;
    i += i >= CORNER_BLOCK;
    CHECK(city_parcel_origin(city,(size_t)i,&at));
    return at;
}

static void place_grower(int kind)
{
    // Front and back row of the shop blocks, twelve a block. Two aisles stay open.
    static const int columns[] = {1,2,3,5,6,7};
    int i = planted++;
    CHECK(i/12 < SHOP_BLOCKS);
    Cell at = block_at(i/12);
    Object o = {kind,at.x+columns[i%6],at.y+(i%12 < 6 ? 1 : 8)};
    CHECK(city_begin_build(city,&day,&town,o,0) && city_sync_story(city,&town));
}

static Cell shop_site(int chain, int number)
{
    int i = (number-2)*CHAINS+chain;
    Cell at = block_at(i/2);
    return (Cell){at.x+1+4*(i%2),at.y+2};
}

static void add_homes(int count)
{
    while ((int)city_home_count(city) < count) {
        int i = (int)city_home_count(city);
        if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
        Cell at = block_at(SHOP_BLOCKS+i/9);
        // The last column of a block turns away from the edge of the town.
        CHECK(city_house_buy(city,&town,(Cell){at.x+1+3*(i%3),at.y+1+3*(i/3%3)},i%3 == 2 ? 2 : 0));
    }
    city_houses_away(city,HOUSE_BUILD,false);
    city_houses_step(city,HOUSE_DOOR,false);
    city_wishes_init(city);
}

static void set_meals(int meals)
{
    CivilianWish *w = &city->homes[0].wish;
    int rest = meals-(int)city_progress(city).meals;
    if (rest) w->previous = w->food;
    w->served += rest;
    w->offer += (uint64_t)rest;
    CHECK(city_progress(city).meals == (uint64_t)meals && city_wish_valid(&day,city->homes));
}

static CityProgress goal(int number)
{
    return (CityProgress){5+10*(uint64_t)(number-1),100*(uint64_t)(number-1)};
}

static void allowances(int number)
{
    // As HEX-586 and HEX-593 have it: 2+min((H-15)/10,(S-100)/100) shops.
    CityProgress now = city_progress(city);
    uint64_t homes = now.homes < 15 ? 0 : (now.homes-15)/10+2, meals = now.meals < 100 ? 0 : (now.meals-100)/100+2;
    CHECK(number < 2 || (homes < meals ? homes : meals) == (uint64_t)number);
    for (int i = 0; i < CHAINS; ++i) CHECK(city_allowance(now,chains[i]) == (uint64_t)number);
    int room = number < CITY_LOCATIONS ? number : CITY_LOCATIONS;
    CHECK(city_plot_limit(city,&day) == 12*room && city_pot_limit(city,&day) == 6*room);
    CHECK(city_orchard_capacity(city,&day) == 24*room);
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind) CHECK(city_tree_limit(city,&day,kind) == 6*room);
}

// Nothing of the next step is for sale, and trying doesn't change the town.
static void refuse_step(int number, PlaceResult why)
{
    static FirstDay before;
    before = day;
    size_t shops = city_branch_count(city);
    for (int i = 0; i < CHAINS; ++i) {
        Cell at = {4,1};
        CHECK(city_branch_check(city,&town,chains[i],at,0,0) == why);
        CHECK(!city_branch_buy(city,&town,chains[i],number,at,0));
        CHECK(city_locations(city,chains[i],true) == number-1);
    }
    CHECK(!city_plot_price(city,&day) && !city_pot_available(city,&day,pot_lot(6*(number-1))));
    const int growers[] = {GARDEN,FLOWER_POT,APPLE_TREE,ORANGE_TREE,LEMON_TREE,LIME_TREE};
    for (size_t i = 0; i < sizeof growers/sizeof *growers; ++i) {
        Object o = {growers[i],1,1};
        CHECK(city_check_story(city,&town,o,-1,0) == PLACE_OK && !city_begin_build(city,&day,&town,o,0));
    }
    CHECK(shops == city_branch_count(city) && !memcmp(&before,&day,sizeof day));
}

static void plant_all(int number)
{
    int plot = 12*(number-1), pot = 6*(number-1);
    while (day_slots(&day,FARM) < 12*number) {
        CHECK(number == 1 || city_plot_price(city,&day) == CITY_PLOT_PRICE);
        place_grower(GARDEN);
    }
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind)
        while (day_trees(&day,kind) < 6*number) place_grower(kind);
    while (day_slots(&day,POTS) < 6*number) place_grower(FLOWER_POT);
    for (; plot < 12*number; ++plot) CHECK(day_start(&day,job_slot(FARM,plot),plot%2 ? ONION : LETTUCE));
    for (; pot < 6*number; ++pot) CHECK(day_start(&day,job_slot(POTS,pot),pot%2 ? CUP_CORAL : SEA_FLOWER));
}

static void stock_counter(int index, int food, int portions)
{
    int *stock = &day.kitchen.stock[food], before = *stock;
    while (counter_available(city,food) < portions) ++*stock; // Story wishes come first.
    if (food == KELP_SHAKE) day.shakes_made += *stock-before;
    CHECK(counter_change(city,index,food,portions));
}

static void open_shops(int number)
{
    static const int dishes[CHAINS] = {PATTY,BUN,APPLE_JUICE,KELP_SHAKE,SEA_SALT,APPLE,BOUQUET,CAPSIZE};
    for (int i = 0; i < CHAINS; ++i) {
        CityId id = city_branch_buy(city,&town,chains[i],number,shop_site(i,number),0);
        CHECK(id && branch_building(&day,chains[i]));
        // The first of each step opens by itself, the rest take the shortcut.
        if (i) CHECK(city_branch_finish(city,id,branch_skip_cost(city_location(city,id))));
        else CHECK(city_branches_step(city,SECOND_GRILL_BUILD,false));
        CHECK(!city_location(city,id)->opening || city_branch_welcome(city,id));
        for (int food = 0; food < FOOD_COUNT; ++food)
            day.kitchen.stock[food] += recipes[dishes[i]].needs[food];
        CHECK(branch_start(city,id,0,dishes[i]));
    }
    static const int menu[] = {KELP_FRIES,BANANA_BREAD,APPLE_JUICE,KELP_SHAKE,SEA_SALT};
    for (int i = 0; i < 5; ++i) stock_counter(counter_index(chains[i],number),menu[i],3);
}

// A minute of a shop's work for everybody: meals, walks, counters and production.
static void play(int ticks)
{
    bool large = counter_held(city,-1) > SMALL_CITY;
    for (int i = 0; i < ticks; ++i) {
        cells_seen = longest_search = 0;
        day_wish_step(&day,1);
        city_street_step(city,1,false);
        day_advance(&day,1,false);
        city_branches_step(city,1,false);
        // The search that uses up the cells still comes to its end.
        if (large) CHECK(cells_seen < CELLS_PER_TICK+longest_search);
    }
    CHECK(counters_valid(city) && city_validate_layout(city,&town));
}

static void reload(void)
{
    CHECK(city_slot_load(&city,path,99) && city_attach(city,&day) && day_town(&day,&town));
    CHECK(city_validate_layout(city,&town) && city_branches_valid(city,&town) && counters_valid(city));
}

// Saves the town, goes on with the one from disk and gets the same bytes from it.
static void round_trip(char version)
{
    CHECK(city_slot_save(city,path));
    size = read_file(path,saved);
    CHECK(!memcmp(saved,"BBC",3) && saved[3] == (uint8_t)version);
    reload();
    CHECK(city_slot_update(city,path) && read_file(path,again) == size && !memcmp(saved,again,size));
}

// Where everything is in a BBCi file. Each count is followed by exactly its records.
typedef struct {
    size_t corner, campus, column, homes, shops, plots, trees, pots, clearing, land, residents, branches,
           counters, retry, festival, rides;
} Sections;

static Sections sections(const uint8_t *data, size_t n)
{
    Sections s = {.corner=HEADER+word_at(data+4)};
    uint64_t homes, shops;
    CHECK(data[3] == 'i' && !long_at(data+RECORDS));
    s.campus = s.corner+4;
    s.column = s.campus+4;
    s.homes = s.column+4;
    s.shops = s.homes+8;
    s.plots = s.shops+8;
    homes = long_at(data+s.homes);
    shops = long_at(data+s.shops);
    s.trees = s.plots+4+PLOT*word_at(data+s.plots);
    uint32_t trees = word_at(data+s.trees), clearing;
    s.pots = s.trees+4+(trees ? TREE*(trees-STORY_TREES) : 0);
    s.clearing = s.pots+4+POT*word_at(data+s.pots);
    s.land = s.clearing+4;
    for (clearing = word_at(data+s.clearing) >> 1; clearing; clearing >>= 1) s.land += 16*(clearing & 1);
    s.residents = s.land+PARCEL*long_at(data+PARCELS);
    s.branches = s.residents+(HOME+WISH+1)*homes;
    s.counters = s.branches+BRANCH*shops+TASTING*homes;
    s.retry = s.counters+4+COUNTER*word_at(data+s.counters);
    s.festival = s.retry+4;
    s.rides = s.festival+FESTIVAL+MEAL*word_at(data+s.festival+24)+PENNANT*long_at(data+s.festival+28);
    CHECK(s.rides+8 == n && !word_at(data+s.rides));
    return s;
}

static void counts_match(void)
{
    Sections s = sections(saved,size);
    CHECK(long_at(saved+s.homes) == city_home_count(city) && long_at(saved+s.shops) == city_branch_count(city));
    CHECK(word_at(saved+s.plots) == (uint32_t)day.city_plots && word_at(saved+s.trees) == (uint32_t)day_trees(&day,-1));
    CHECK(word_at(saved+s.pots) == (uint32_t)(day_slots(&day,POTS)-POT_COUNT));
    CHECK(!word_at(saved+s.corner) && !word_at(saved+s.campus) && !word_at(saved+s.column));
}

static void step(int number)
{
    CityProgress next = goal(number);
    if (number > 2) {
        // One household short, then one meal.
        add_homes((int)next.homes-1);
        set_meals((int)next.meals);
        allowances(number-1);
        refuse_step(number,PLACE_INVALID);
        set_meals((int)next.meals-1);
    }
    add_homes((int)next.homes);
    if (number > 2) {
        allowances(number-1);
        refuse_step(number,PLACE_INVALID);
    }
    set_meals((int)next.meals);
    allowances(number);
    if (number == MASKED+1) round_trip('f'); // Earned, but nothing bought yet.
    plant_all(number);
    if (number > 1) open_shops(number);
    play(40);
    round_trip(number > MASKED ? 'i' : versions[number]);
    if (number > MASKED) counts_match();
}

// Everything a plan of the town can point to has its own address, below those of
// homes and shops. Every job belongs to the building that shows it.
static void addresses(void)
{
    int buildings = 0, plots = day_slots(&day,FARM), pots = day_slots(&day,POTS);
    CityRecord r, at;
    for (CityId id = 1; id < CITY_DYNAMIC; ++id) {
        if (!city_get(city,id,&r) || r.type != CITY_BUILDING) continue;
        CHECK(r.building.placement == CITY_PLACED && id < JOB_ID);
        CHECK(city_at(city,(Cell){r.building.object.x,r.building.object.y}) == id);
        ++buildings;
    }
    CHECK(buildings == town.count && JOB_ID+JOB_COUNT <= CITY_DYNAMIC);
    for (int slot = 0; slot < JOB_COUNT; ++slot) {
        int n;
        Station s = job_address(slot,&n);
        CHECK(job_slot(s,n) == slot);
        if (s != FARM && s != POTS) continue;
        CHECK((day.kitchen.jobs[slot].food >= 0) == (n < (s == FARM ? plots : pots)));
        if (day.kitchen.jobs[slot].food < 0) continue;
        CHECK(city_get(city,JOB_ID+slot,&r) && r.type == CITY_ORDER && r.order.job.food == day.kitchen.jobs[slot].food);
        CHECK(city_get(city,r.order.kitchen,&at) && at.building.object.kind == (s == FARM ? GARDEN : FLOWER_POT));
        Cell c = s == POTS ? day.lots[pot_lot(n)] : n < START_PLOTS ? day.opening[3+n] : day.extra_plots[n-START_PLOTS];
        CHECK(at.building.object.x == c.x && at.building.object.y == c.y);
    }
}

// What the file calls the object at (-1,-1): a lot below 52 by its number, a plot by
// a negative one, zero for everything with a record or flags of its own.
static void check_corner(int name, CityId id)
{
    CHECK(city_at(city,corner) == id);
    city_houses_replan(city);
    round_trip('i');
    CHECK(word_at(saved+sections(saved,size).corner) == (uint32_t)name && city_at(city,corner) == id);
}

static void story_corner(Cell from, int name)
{
    CityId id = city_at(city,from);
    int index = town_at(&town,footprints,from), facing = town.flipped[index];
    CHECK(day_move_facing(&day,&town,index,corner,facing) && city_sync_story(city,&town));
    check_corner(name,id);
    index = town_at(&town,footprints,corner);
    CHECK(day_move_facing(&day,&town,index,from,facing) && city_sync_story(city,&town));
    CHECK(city_at(city,from) == id && !city_at(city,corner));
}

static void corners(void)
{
    CHECK(city_pave(city,(Cell){0,-1},false) && city_pave(city,(Cell){-1,0},false));
    check_corner(0,0);
    int lots = 0;
    for (int lot = 0; lot < LOT_COUNT; ++lot) {
        if (!day_built(&day,lot)) continue;
        story_corner(day.lots[lot],lot < SEAM_LOTS ? lot+1 : 0);
        ++lots;
    }
    CHECK(lots == 25+POT_COUNT+6*MASKED && day_built(&day,JAIL_LOT) && day_built(&day,TOMMY_LOT));
    // Paid plots, trees and pots on both sides of every word that older masks had.
    for (int i = 0; i < DAY_OPENING; ++i) story_corner(day.opening[i],0);
    for (int plot = 0; plot < day.city_plots+STORY_EXTRA_PLOTS; ++plot) story_corner(day.extra_plots[plot],-1-plot);
    for (int i = 0; i < day_trees(&day,-1); i += 23) story_corner((Cell){day.trees[i].x,day.trees[i].y},0);
    story_corner((Cell){day.lights[0].x,day.lights[0].y},0);

    const CityBranch *shop = city_numbered(city,FREEZER,MASKED+1);
    Cell at = shop->at;
    CityId id = shop->id;
    CHECK(city_branch_move(city,&town,id,corner,0));
    check_corner(0,id);
    CHECK(city_branch_move(city,&town,id,at,0));
    CityHome home = *city_home(city,9);
    CHECK(city_house_move(city,&town,home.id,corner,home.facing));
    check_corner(0,home.id);
    CHECK(city_house_move(city,&town,home.id,home.at,home.facing));
    check_corner(0,0);
}

// The open town stays as it is, and so does the file, even for a save.
static void refuse(const uint8_t *data, size_t n)
{
    City *open = city;
    write_file(data,n);
    CHECK(!city_slot_load(&city,path,99) && city == open && !city_slot_save(city,path));
    CHECK(read_file(path,again) == n && !memcmp(data,again,n));
}

static void refuse_word(size_t at, uint32_t value)
{
    uint32_t was = word_at(kept+at);
    CHECK(was != value);
    set_word(kept+at,value);
    sign(kept,kept_size);
    refuse(kept,kept_size);
    set_word(kept+at,was);
    sign(kept,kept_size);
}

static void keep(void)
{
    memcpy(kept,saved,size);
    kept_size = size;
}

static void restore(void)
{
    write_file(kept,kept_size);
    reload();
}

static void boardwalk_sections(void)
{
    // Older sand moved the strip to the first column east of the town.
    int column = city_boardwalk(city).column;
    CHECK(column == BOARDWALK_COLUMN+RINGS && !city_boardwalk(city).owned);
    for (int y = BOARDWALK_TOP; y < BOARDWALK_TOP+BOARDWALK_SECTIONS; ++y) {
        CityQuote q;
        CHECK(city_quote(city,(Cell){column,y},&q) && q.section == y+2 && city_purchase(city,q));
        round_trip('i');
        Boardwalk b = city_boardwalk(city);
        CHECK(word_at(saved+sections(saved,size).column) == (uint32_t)column);
        CHECK(b.column == column && b.count == y+2 && b.owned == (1u << b.count)-1);
        if (y > BOARDWALK_TOP) continue;
        // Zero would be a town of its own: one with old sand on this parcel.
        keep();
        const int wrong[] = {-1,1,BOARDWALK_COLUMN,column-1,column+1,INT_MIN,INT_MAX};
        for (size_t i = 0; i < sizeof wrong/sizeof *wrong; ++i)
            refuse_word(sections(saved,size).column,(uint32_t)wrong[i]);
        restore();
    }
}

// The same town with the masks of BBCf or BBCg, which end at twelve of each shop.
static size_t with_masks(uint8_t version, uint8_t *out)
{
    size_t masks = version >= 'g' ? 36 : 32, at = sections(kept,kept_size).corner, rest = sections(kept,kept_size).rides;
    memcpy(out,kept,at);
    memset(out+at,0,masks);
    memcpy(out+at+masks,kept+sections(kept,kept_size).homes,rest-sections(kept,kept_size).homes);
    out[3] = version;
    size_t n = at+masks+rest-sections(kept,kept_size).homes+4;
    sign(out,n);
    return n;
}

static void damaged(void)
{
    static uint8_t bad[SAVE_LIMIT];
    Sections s = sections(kept,kept_size);
    // A changed byte anywhere breaks the checksum, all the more in the counts.
    for (size_t i = 0; i < kept_size; i += i < 48 || (i >= s.corner && i < s.plots+4) ? 1 : 1009) {
        memcpy(bad,kept,kept_size);
        bad[i] ^= 1u << i%8;
        refuse(bad,kept_size);
    }
    const size_t ends[] = {0,3,4,HEADER-1,HEADER,s.corner,s.campus,s.column,s.homes,s.shops,s.plots,s.plots+4,s.trees,
                           s.pots,s.clearing,s.land,s.residents,s.branches,s.counters,s.retry,s.festival,s.rides,
                           s.rides+4,kept_size-1};
    memcpy(bad,kept,kept_size);
    for (size_t i = 0; i < sizeof ends/sizeof *ends; ++i) {
        refuse(bad,ends[i]);
        if (ends[i] < 8) continue;
        sign(bad,ends[i]);
        refuse(bad,ends[i]);
        memcpy(bad,kept,kept_size);
    }
    bad[kept_size] = 0;
    refuse(bad,kept_size+1);
    sign(bad,kept_size+1);
    refuse(bad,kept_size+1);

    // Every version that isn't this one, among them BBCh of the Glove World rides.
    for (int c = 1; c < 256; ++c) {
        if (c == 'i') continue;
        memcpy(bad,kept,kept_size);
        bad[3] = (uint8_t)c;
        sign(bad,kept_size);
        refuse(bad,kept_size);
    }
    refuse(bad,with_masks('f',bad));
    refuse(bad,with_masks('g',bad));

    // Only what stands at (-1,-1) can be named, and here nothing does.
    const int names[] = {1,2,MARKET_LOT+1,FIRST_POT+1,JAIL_LOT+1,SEAM_LOTS,SEAM_LOTS+1,64,INT_MAX,
                         -1,-2,-9,-10,-64,-65,-128,-129,-(day.city_plots+STORY_EXTRA_PLOTS),
                         -(day.city_plots+STORY_EXTRA_PLOTS)-1,-EXTRA_PLOTS,-EXTRA_PLOTS-1,INT_MIN};
    for (size_t i = 0; i < sizeof names/sizeof *names; ++i) refuse_word(s.corner,(uint32_t)names[i]);
    refuse_word(s.campus,1);
    refuse_word(s.campus,2);
    refuse_word(s.column,(uint32_t)city_boardwalk(city).column);
    // One too few, one too many, and more than any town can have.
    const size_t counts[] = {s.homes,s.shops,s.plots,s.trees,s.pots,s.counters};
    const uint32_t most[] = {UINT32_MAX,8*(CITY_LOCATIONS-1)+1,CITY_PLOTS+1,TREE_LIMIT+1,CITY_POTS+1,COUNTER_SHOPS+1};
    for (size_t i = 0; i < sizeof counts/sizeof *counts; ++i) {
        uint32_t n = word_at(kept+counts[i]);
        CHECK(n && n < most[i]);
        const uint32_t wrong[] = {0,n-1,n+1,most[i],INT_MAX,(uint32_t)INT_MIN,UINT32_MAX};
        for (size_t j = 0; j < sizeof wrong/sizeof *wrong; ++j) refuse_word(counts[i],wrong[j]);
        if (i < 2) refuse_word(counts[i]+4,1);
    }
    // The first shop of the thirteenth step under other numbers.
    size_t shop = s.branches+BRANCH*(size_t)CHAINS*(MASKED-1)+12;
    CHECK(word_at(kept+shop) == MASKED+1);
    const int numbers[] = {0,1,2,MASKED,MASKED+2,CITY_LOCATIONS,CITY_LOCATIONS+1,-1,INT_MAX};
    for (size_t i = 0; i < sizeof numbers/sizeof *numbers; ++i) refuse_word(shop,(uint32_t)numbers[i]);

    // The place of the rides. This build has none, so it can't load a town with them.
    for (uint32_t rides = 1; rides; rides <<= 3) refuse_word(s.rides,rides);
    memcpy(bad,kept,s.rides);
    memset(bad+s.rides,0,64);
    set_word(bad+s.rides,1);
    for (size_t n = s.rides+8; n <= s.rides+4+36+4; n += 4) {
        sign(bad,n);
        refuse(bad,n);
        memset(bad+n-4,0,4);
    }
    restore();
    CHECK(city_slot_save(city,path) && read_file(path,again) == kept_size && !memcmp(kept,again,kept_size));
}

// The town from disk goes on exactly like the one that was never closed.
static void resumes(int ticks)
{
    round_trip('i');
    keep();
    play(ticks);
    CHECK(city_slot_save(city,other));
    size = read_file(other,saved);
    CHECK(!remove(other));
    restore();
    play(ticks);
    CHECK(city_slot_save(city,other) && read_file(other,again) == size && !memcmp(saved,again,size));
    CHECK(!remove(other));
    restore(); // The rest of the way starts from the file again.
}

static void town_limit(void)
{
    enum { LAST = CITY_LOCATIONS, ONE_MORE = LAST+1 };
    CHECK(LAST >= 24 && city_branch_count(city) == (size_t)CHAINS*(LAST-1));
    refuse_step(ONE_MORE,PLACE_FULL);
    // The goal of one more step changes nothing, and the town can still be saved.
    CityProgress next = goal(ONE_MORE);
    add_homes((int)next.homes);
    set_meals((int)next.meals);
    allowances(ONE_MORE);
    refuse_step(ONE_MORE,PLACE_FULL);
    for (int i = 0; i < CHAINS; ++i) {
        CHECK(city_locations(city,chains[i],false) == LAST && city_numbered(city,chains[i],LAST));
        CHECK(!branch_target(chains[i],ONE_MORE) && !counter_index(chains[i],ONE_MORE));
        CHECK(branch_builder_number(branch_target(chains[i],LAST)) == LAST);
    }
    addresses();
    round_trip('i');
    counts_match();

    // Every bed, tree and pot gives its harvest, and the pantry has room for all of it.
    CHECK(day_slots(&day,FARM) == 12*LAST && day_trees(&day,-1) == 24*LAST && day_slots(&day,POTS) == 6*LAST);
    CHECK(city_stock_limit(city,&day,ONION) == 40+10*(12*LAST-START_PLOTS));
    CHECK(city_stock_limit(city,&day,CUP_CORAL) == 40+10*(6*LAST-1) && city_stock_limit(city,&day,APPLE) == 36*LAST);
    CHECK(day_production_step(&day,900*SIM_HZ,false) && orchard_step(&day,INT_MAX));
    for (int food = 0; food < FOOD_COUNT; ++food) day.kitchen.stock[food] = 0;
    day.shakes_made = day.shakes_served+counter_held(city,KELP_SHAKE);
    for (size_t i = 0; i < city->home_count; ++i) day.shakes_made += city->homes[i].wish.shakes;
    for (int i = 0; i < 12*LAST; ++i) CHECK(city_original_collect(city,&day,job_slot(FARM,i)));
    for (int i = 0; i < 6*LAST; ++i) CHECK(city_original_collect(city,&day,job_slot(POTS,i)));
    for (int i = 0; i < 24*LAST; ++i) CHECK(city_harvest_tree(city,&day,i));
    CHECK(day.kitchen.stock[ONION] == 6*LAST*recipes[ONION].yield && day.kitchen.stock[CUP_CORAL] == 3*LAST*recipes[CUP_CORAL].yield);
    CHECK(day_valid(&day));
}

static int claimed(void)
{
    int n = 0;
    for (int i = 1; i <= COUNTER_SHOPS; ++i) n += counter_claimed(city,i,-1);
    return n;
}

// A new wish for everybody at once, and a thousand portions on 250 counters.
static void open_counters(void)
{
    static const int menu[] = {KELP_FRIES,BANANA_BREAD,APPLE_JUICE,KELP_SHAKE,SEA_SALT};
    int dish = 0;
    for (size_t i = 0; i < city->home_count; ++i) {
        CivilianWish *w = &city->homes[i].wish;
        counter_release(city,city->homes[i].fish);
        do w->food = menu[dish++%5]; while (w->food == w->excluded);
        ++w->offer;
        w->age = w->wait = w->eating = 0;
    }
    for (int i = 0; i < 5; ++i)
        for (int n = 1; n <= CITY_LOCATIONS; ++n) {
            int index = counter_index(chains[i],n), room = COUNTER_SIZE-counter_count(city,index,-1);
            if (room) stock_counter(index,menu[i],room);
        }
    CHECK(counter_held(city,-1) == COUNTER_SHOPS*COUNTER_SIZE && !claimed());
}

static void rush(void)
{
    // Without memory for the queue, a tick offers what twelve shops of a chain hold.
    open_counters();
    fail_queue = true;
    CHECK(counter_step(city) && !fail_queue && claimed() > 0 && claimed() <= SMALL_CITY && counters_valid(city));

    // One tick can't look at all the ways. The next ones go on where it stopped,
    // without the second that usually lies between two searches.
    open_counters();
    int homes = (int)city->home_count, ticks = 0, seated = 0;
    do {
        play(1);
        CHECK(claimed() > seated && counter_held(city,-1) == COUNTER_SHOPS*COUNTER_SIZE);
        seated = claimed();
        ++ticks;
    } while (!city->counter_retry);
    CHECK(ticks > 1 && ticks < 10 && seated > homes*9/10);

    // The rest live too far away for now. In the end everybody gets a meal.
    static int served[SIDE*SIDE*9];
    int left = homes, seconds = 0;
    for (int i = 0; i < homes; ++i) served[i] = city->homes[i].wish.served;
    for (; left && seconds < WISH_TICKS/SIM_HZ; ++seconds) {
        play(SIM_HZ);
        left = 0;
        for (int i = 0; i < homes; ++i) left += city->homes[i].wish.served == served[i];
    }
    CHECK(!left);
}

int main(void)
{
    remove(path);
    remove(other);
    begin();
    for (int n = 1; n <= MASKED+1; ++n) step(n);
    keep();
    corners();
    restore();
    boardwalk_sections();
    // Back to the town without planks. Nobody can sell land, so it needs a new file.
    CHECK(!remove(path));
    begin();
    for (int n = 1; n <= MASKED+1; ++n) step(n);
    keep();
    damaged();
    resumes(20*SIM_HZ);
    for (int n = MASKED+2; n <= CITY_LOCATIONS; ++n) step(n);
    town_limit();
    rush();
    resumes(5*SIM_HZ);
    CHECK(!remove(path));
    city_free(city);
    return 0;
}
