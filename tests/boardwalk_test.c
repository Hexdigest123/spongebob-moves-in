/* HEX-283: the boardwalk, from the column it takes to its debris, walks and BBCg. */
#include "clear_brush.h"
#include "core/boardwalk.h"
#include "core/city_clear.h"
#include "core/city_internal.h"
#include "core/city_route.h"
#include "core/city_stroke.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/terrain.h"
#include "game.h"
#include "render/scenery.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { ALL = 0xffff, COINS = 1000000000,
       // BBCg, see city_save.c. The Story image has its own length in the header.
       NEXT = 20, HEADER = 44, COLUMN = 32, PARCEL = 8+CITY_CELLS, JOB = 16, HOME = 84, WISH = 44,
       BRANCH = 100, TASTING = 12, COUNTER = 88, FESTIVAL = 36, LIMIT = DAY_SAVE_BYTES+32768 };
static const char path[] = "boardwalk-test.town1";
static Game game;
static Art art;
static FirstDay *const day = &game.day;
static Town *const town = &game.town;
static City *city;
static uint8_t saved[LIMIT];
static size_t size;

static void begin(int sectors)
{
    city_free(city);
    game_init(&game);
    game.mode = STORY;
    day_init(day);
    CHECK(day_town(day,town) && day_build(day,town,(Object){PINEAPPLE,11,22}));
    if (sectors) day->sectors = sectors;
    day->kitchen.coins = COINS;
    city = game.city = city_import(day,11);
    CHECK(city && city_attach(city,day) && day_town(day,town));
}

static Cell cell_in(Cell parcel, int i)
{
    return (Cell){parcel.x*DAY_EDGE+i%DAY_EDGE,parcel.y*DAY_EDGE+i/DAY_EDGE};
}

static int buy(int x, int y)
{
    CityQuote q;
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    CHECK(city_quote(city,(Cell){x,y},&q) && city_purchase(city,q));
    CHECK(day->kitchen.coins == q.balance);
    if (!q.first_bonus) CHECK(day->kitchen.coins == coins-q.cost && day->kitchen.xp == xp);
    CHECK(!city_purchase(city,q)); // The quote is used up.
    return q.cost;
}

// Sand on the strip can only come from an older version. Record it as
// that version's purchase did.
static void old_sand(int x, int y)
{
    CHECK(city_extend(city,(Cell){x,y}));
    ++day->outer_parcels;
    day->signed_layout = city->expanded_save = true;
}

static void clear_site(int x, int y, int w, int h)
{
    for (int i = 0; i < w*h; ++i) {
        Cell c = {x+i%w,y+i/w};
        if (!city_obstacle(city,c)) continue;
        CHECK(city_clear(city,c,0));
        day->outer_cleared = true;
    }
}

static uint32_t get32(const uint8_t *p)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= (uint32_t)p[i] << (8*i);
    return v;
}

static uint64_t get64(const uint8_t *p) { return get32(p) | (uint64_t)get32(p+4) << 32; }

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static size_t read_file(uint8_t *data)
{
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t n = fread(data,1,LIMIT,f);
    CHECK(feof(f) && !ferror(f) && !fclose(f));
    return n;
}

static void write_file(const uint8_t *data, size_t n)
{
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,n,f) == n && !fclose(f));
}

static void resume(void)
{
    CHECK(city_slot_load(&city,path,99) && city_attach(city,day) && day_town(day,town));
    CHECK(city_validate_layout(city,town));
    game.city = city;
}

// Save under this version, load it and write the same bytes again.
static void roundtrip(char version)
{
    Boardwalk before = city_boardwalk(city);
    FirstDay summary;
    CHECK(city_slot_save(city,path));
    size = read_file(saved);
    CHECK(!memcmp(saved,"BBC",3) && saved[3] == version);
    CHECK(city_slot_summary(&summary,path) && summary.outer_parcels == day->outer_parcels);
    resume();
    Boardwalk after = city_boardwalk(city);
    CHECK(after.column == before.column && after.owned == before.owned && after.count == before.count);
    CHECK(city_slot_save(city,path));
    static uint8_t again[LIMIT];
    CHECK(read_file(again) == size && !memcmp(saved,again,size));
}

static void restart(void)
{
    CHECK(!remove(path));
}

// Every cell and parcel of the strip and of the sand around it.
static void check_strip(int column, unsigned owned)
{
    Boardwalk b = city_boardwalk(city);
    CHECK(b.column == column && b.owned == owned);
    for (int y = -3; y <= 6; ++y)
        for (int x = column-1; x <= column+2; ++x) {
            Cell at = {x,y};
            bool deck = x == column && y >= -1 && y <= 4;
            bool water = !deck && (x == column || x == column+1) && y >= -2 && y <= 5;
            bool mine = deck && (owned >> (y+1) & 1);
            b.count -= mine;
            CityGround ground = water ? GROUND_WATER : !deck ? GROUND_SAND : mine ? GROUND_PLANKS : GROUND_LOCKED;
            for (int i = 0; i < CITY_CELLS; ++i) {
                Cell c = cell_in(at,i);
                int root = city_base_kind(city,c);
                CHECK(city_ground(city,c) == ground);
                CHECK(root < 0 || (!water && deck_debris(root) == deck));
                if (deck || water) CHECK(city_owned(city,c) == mine);
            }
            LandStatus status = city_land_status(city,at);
            CityQuote q;
            if (water) CHECK(status == LAND_WATER);
            if (mine) CHECK(status == LAND_OWNED);
            CHECK(city_quote(city,at,&q) == (status == LAND_FOR_SALE));
            if (status == LAND_FOR_SALE) CHECK(q.section == (deck ? y+2 : 0));
        }
    CHECK(!b.count);
}

static unsigned roll(unsigned *seed, unsigned range)
{
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return *seed%range;
}

// The first free column straight from the land, in no particular order.
static int free_column(void)
{
    for (int x = BOARDWALK_COLUMN;; ++x) {
        int taken = 0;
        for (int i = 0; i < 16; ++i) taken += city_owned(city,cell_in((Cell){x+i%2,i/2-2},0));
        if (!taken) return x;
    }
}

static void columns(void)
{
    Boardwalk none = city_boardwalk(NULL);
    CHECK(!none.column && !none.owned && !none.count);
    CHECK(city_ground(NULL,(Cell){40,0}) == GROUND_SAND && city_base_kind(NULL,(Cell){40,0}) < 0);
    CHECK(city_land_status(NULL,(Cell){4,0}) == LAND_APART && !city_extend_section(NULL,(Cell){4,0}));
    // On the map before anything is bought, in a new town and in a full one.
    begin(0);
    check_strip(4,0);
    begin(ALL);
    check_strip(4,0);
    const int far[] = {INT_MIN,INT_MIN+1,-1000,1000,INT_MAX-1,INT_MAX};
    for (int i = 0; i < 36; ++i) {
        Cell c = {far[i%6],far[i/6]};
        CHECK(city_ground(city,c) == GROUND_SAND && city_land_status(city,c) == LAND_APART);
        CHECK(!city_extend(city,c) && !city_extend_section(city,c));
        TerrainSample wild;
        CHECK(terrain_sample(city_seed(city),city_generation(city),c,&wild));
        CHECK(city_root_kind(city,c) == terrain_plant(wild) && city_base_kind(city,c) == terrain_plant(wild));
    }

    // Any of the 16 parcels moves the strip.
    for (int y = -2; y <= 5; ++y) {
        begin(ALL);
        for (int row = -1; row >= y; --row) buy(3,row);
        for (int row = 4; row <= y; ++row) buy(3,row);
        CHECK(city_boardwalk(city).column == 4);
        old_sand(4,y);
        check_strip(5,0);
    }
    begin(ALL);
    for (int y = -1; y >= -3; --y) buy(3,y);
    buy(4,-3);
    buy(5,-3);
    CHECK(city_boardwalk(city).column == 4);
    for (int y = -2; y <= 5; ++y) {
        old_sand(5,y);
        CHECK(city_boardwalk(city).column == 6);
    }
    check_strip(6,0);

    // Nothing around them does, so a town can grow right around it.
    begin(ALL);
    for (int y = -1; y >= -3; --y) buy(3,y);
    for (int x = 4; x <= 6; ++x) buy(x,-3);
    for (int y = -2; y <= 6; ++y) buy(6,y);
    for (int x = 5; x >= 3; --x) buy(x,6);
    for (int y = 5; y >= 4; --y) buy(3,y);
    check_strip(4,0);
    old_sand(4,1); // The far side of the ring now blocks columns 5 and 6.
    check_strip(7,0);

    // Any order of purchases ends at the column of the finished map.
    for (unsigned seed = 1; seed <= 40; ++seed) {
        begin(ALL);
        unsigned random = seed*2654435761u;
        for (int n = 0; n < 60;) {
            Cell p = {(int)roll(&random,13)-2,(int)roll(&random,13)-5};
            if (!city_extend(city,p)) continue;
            ++n;
            CHECK(city_boardwalk(city).column == free_column());
        }
        check_strip(free_column(),0);
    }
}

static void sales(void)
{
    // The first purchase is always sand. Until then every section says so.
    begin(0);
    for (int y = -1; y <= 4; ++y) CHECK(city_land_status(city,(Cell){4,y}) == LAND_EARLY);
    CHECK(city_land_status(city,(Cell){1,1}) == LAND_OWNED);
    CHECK(city_land_status(city,(Cell){3,1}) == LAND_FOR_SALE);
    CHECK(city_land_status(city,(Cell){3,3}) == LAND_APART);
    buy(3,1);
    check_strip(4,0);
    for (int y = -1; y <= 4; ++y)
        CHECK(city_land_status(city,(Cell){4,y}) == (y == 1 ? LAND_FOR_SALE : LAND_APART));

    // Planks cost what the next parcel of sand would.
    CityQuote q, sand;
    CHECK(city_quote(city,(Cell){4,1},&q) && city_quote(city,(Cell){3,2},&sand));
    CHECK(q.section == 3 && !sand.section && q.purchased == 1 && !q.first_bonus);
    CHECK(q.cost == city_price(1) && q.next_cost == city_price(2) && q.balance == day->kitchen.coins-q.cost);
    CHECK(sand.cost == q.cost && sand.next_cost == q.next_cost && sand.balance == q.balance);
    CityQuote wrong = q;
    wrong.section = 0;
    CHECK(!city_purchase(city,wrong));
    wrong.section = 2;
    CHECK(!city_purchase(city,wrong));
    wrong = sand;
    wrong.section = 3;
    CHECK(!city_purchase(city,wrong));
    --day->kitchen.coins;
    CHECK(!city_purchase(city,q)); // The balance has changed.
    day->kitchen.coins = q.cost-1;
    CHECK(city_quote(city,(Cell){4,1},&q) && q.balance == -1 && !city_purchase(city,q));
    day->kitchen.coins = COINS;
    CHECK(city_quote(city,(Cell){4,1},&q));
    buy(3,2);
    CHECK(!city_purchase(city,q)); // Another purchase came first.
    check_strip(4,0);
    CHECK(buy(4,1) == city_price(2));
    CHECK(day_expansions(day) == 3 && city_purchases(city) == 3 && day->outer_parcels == 1);
    check_strip(4,1u << 2);

    // North to south, back, and out from the middle, with sand in between.
    static const int orders[][6] = {{1,2,3,4,5,6},{6,5,4,3,2,1},{3,4,2,5,1,6}};
    for (int i = 0; i < 3; ++i) {
        begin(ALL);
        int bought = day_expansions(day);
        unsigned owned = 0;
        CHECK(buy(3,i == 1 ? 4 : -1) == city_price(bought++));
        for (int j = 0; j < 6; ++j) {
            int section = orders[i][j];
            CHECK(city_land_status(city,(Cell){4,section-2}) == LAND_FOR_SALE);
            CHECK(buy(4,section-2) == city_price(bought++));
            owned |= 1u << (section-1);
            check_strip(4,owned);
            CHECK(city_boardwalk(city).count == j+1);
            if (j%2) CHECK(buy(-1-j/2,1) == city_price(bought++));
        }
        CHECK(owned == 63 && city_purchases(city) == (size_t)bought && day_expansions(day) == bought);
        // Not even a loader may put sand on the strip now.
        for (int y = -2; y <= 5; ++y)
            for (int x = 4; x <= 5; ++x) CHECK(!city_extend(city,(Cell){x,y}));
        CHECK(city_connected(city));
    }

    // Whatever the player buys, the strip stays where it is.
    for (unsigned seed = 1; seed <= 12; ++seed) {
        begin(seed%2 ? ALL : 0);
        unsigned random = seed*2654435761u, owned = 0;
        for (int n = 0; n < 90;) {
            Cell p = {(int)roll(&random,12)-3,(int)roll(&random,13)-4};
            if (!city_quote(city,p,&q)) continue;
            CHECK(city_purchase(city,q));
            if (q.section) owned |= 1u << (q.section-1);
            ++n;
            Boardwalk b = city_boardwalk(city);
            CHECK(b.column == 4 && b.owned == owned);
        }
        check_strip(4,owned);
        roundtrip(owned ? 'g' : '2');
        check_strip(4,owned);
        restart();
    }
}

static int cost_of(Cell from, Cell to)
{
    CityRoute r = city_route_cell(city,from,to);
    CHECK(r.status == CITY_ROUTE_ENTRANCE);
    int cost = 0;
    for (size_t i = 0; i < r.count; ++i) {
        int step = city_step_cost(city,r.hops[i]);
        CHECK(step);
        cost += step;
    }
    city_route_free(&r);
    return cost;
}

// Relax a whole map until nothing improves. The route search has to find
// the same prices in spite of the bounds it keeps on useful streets.
static void check_routes(unsigned seed)
{
    enum { LEFT = -9, TOP = -18, SIDE = 8*DAY_EDGE };
    static int best[SIDE*SIDE], queue[SIDE*SIDE];
    static bool queued[SIDE*SIDE];
    for (int trip = 0; trip < 12; ++trip) {
        Cell from;
        do from = (Cell){LEFT+(int)roll(&seed,SIDE),TOP+(int)roll(&seed,SIDE)};
        while (!city_step_cost(city,from));
        for (int i = 0; i < SIDE*SIDE; ++i) best[i] = INT_MAX;
        int first = (from.y-TOP)*SIDE+from.x-LEFT, head = 0, count = 1;
        best[first] = 0;
        queue[0] = first;
        while (count) {
            int i = queue[head];
            head = (head+1)%(SIDE*SIDE);
            --count;
            queued[i] = false;
            for (int k = 0; k < 4; ++k) {
                int x = i%SIDE+(k == 0)-(k == 1), y = i/SIDE+(k == 2)-(k == 3), j = y*SIDE+x;
                if (x < 0 || y < 0 || x >= SIDE || y >= SIDE) continue;
                int step = city_step_cost(city,(Cell){LEFT+x,TOP+y});
                if (!step || best[i]+step >= best[j]) continue;
                best[j] = best[i]+step;
                if (queued[j]) continue;
                queued[j] = true;
                queue[(head+count++)%(SIDE*SIDE)] = j;
            }
        }
        for (int n = 0; n < 40;) {
            int i = (int)roll(&seed,SIDE*SIDE);
            Cell to = {LEFT+i%SIDE,TOP+i/SIDE};
            if (best[i] == INT_MAX) continue;
            CHECK(cost_of(from,to) == best[i]);
            ++n;
        }
    }
}

static void surface(void)
{
    begin(ALL);
    buy(3,-1);
    buy(4,-1);
    buy(4,0);
    // Planks count as a road from end to end, except under debris.
    for (int i = 0; i < 2*CITY_CELLS; ++i) {
        Cell c = cell_in((Cell){4,-1},i);
        CHECK(city_ground(city,c) == GROUND_PLANKS && !city_paved(city,c));
        CHECK(city_step_cost(city,c) == !city_obstacle(city,c));
        CHECK(!city_pave(city,c,true) && !city_pave(city,c,false));
        size_t mark = city_road_mark(city);
        CHECK(!city_paint_road(city,c,true) && !city_paint_road(city,c,false) && city_road_mark(city) == mark);
    }
    Cell shore = {35,-5}, deck = {36,-5};
    CHECK(city_step_cost(city,shore) == 3 && city_step_cost(city,deck) == 1);
    CHECK(!city_step_cost(city,(Cell){36,13}) && !city_step_cost(city,(Cell){45,-5})); // Locked, water.
    CHECK(city_route_cell(city,shore,(Cell){36,13}).status == CITY_ROUTE_INVALID);
    CHECK(city_route_cell(city,shore,(Cell){45,-5}).status == CITY_ROUTE_INVALID);

    // A stroke across the shore paves the sand only. Starting on planks
    // must not choose the direction for the sand that follows.
    CityStroke stroke = {.city=city};
    clear_site(30,-5,6,1);
    CHECK(city_stroke_line(&stroke,(Cell){30,-5},(Cell){42,-5}) && stroke.count == 6 && stroke.paved);
    city_stroke_forget(&stroke);
    CHECK(city_paved(city,shore) && !city_paved(city,deck));
    stroke = (CityStroke){.city=city};
    CHECK(city_stroke_line(&stroke,(Cell){42,-5},(Cell){30,-5}) && stroke.count == 6 && !stroke.paved);
    city_stroke_forget(&stroke);
    CHECK(!city_paved(city,shore));

    // Two steps over cleared planks and back beat a straight walk on sand.
    CHECK(city_obstacle(city,(Cell){36,1}));
    clear_site(36,0,1,9);
    CHECK(cost_of((Cell){35,0},(Cell){35,8}) == 1+8+3);
    for (int y = 1; y <= 4; ++y) buy(4,y);
    check_routes(5);
    for (int i = 0; i < 6; ++i) clear_site(36,9*(i-1),9,i%2 ? 9 : 5);
    for (int x = 4; x < 35; ++x) CHECK(day_road(day,town,(Cell){x,30},true));
    city_sync_roads(city,town);
    check_routes(6);
}

static void placement(void)
{
    begin(ALL);
    buy(4,0);
    const int planted[] = {GARDEN,APPLE_TREE,ORANGE_TREE,LEMON_TREE,LIME_TREE};
    for (int i = 0; i < 5; ++i) {
        CHECK(city_check_story(city,town,(Object){planted[i],36,4},-1,0) == PLACE_PLANKS);
        CHECK(city_check_story(city,town,(Object){planted[i],36,1},-1,0) == PLACE_PLANKS); // On debris too.
        CHECK(city_check_story(city,town,(Object){planted[i],36,13},-1,0) == PLACE_OUTSIDE);
        CHECK(city_check_story(city,town,(Object){planted[i],45,4},-1,0) == PLACE_OUTSIDE);
        CHECK(city_check_story(city,town,(Object){planted[i],35,4},-1,0) == PLACE_OK);
    }
    // The opening plots can't move there either, and the preview says why.
    int plot = town_at(town,footprints,day->opening[3]);
    CHECK(plot >= 0 && town->objects[plot].kind == GARDEN);
    CHECK(city_check_story(city,town,(Object){GARDEN,36,4},plot,0) == PLACE_PLANKS);
    game.moving = plot;
    game.preview = (Object){GARDEN,36,4};
    CHECK(preview_result(&game) == PLACE_PLANKS);
    game.moving = -1;

    // Debris has to go first. A footprint may lie across the shore, but
    // not reach the water or a section that is still for sale.
    CHECK(city_obstacle(city,(Cell){36,1}) && !city_obstacle(city,(Cell){36,0}));
    CHECK(city_check_story(city,town,(Object){SIGN,36,1},-1,0) == PLACE_OCCUPIED);
    CHECK(city_check_story(city,town,(Object){SIGN,36,0},-1,0) == PLACE_OK);
    CHECK(city_check_story(city,town,(Object){KRUSTY_KRAB,34,0},0,0) == PLACE_OCCUPIED);
    clear_site(36,0,9,9);
    CHECK(city_check_story(city,town,(Object){SIGN,36,1},-1,0) == PLACE_OK);
    CHECK(city_check_story(city,town,(Object){KRUSTY_KRAB,34,0},0,0) == PLACE_OK);
    CHECK(city_check_story(city,town,(Object){KRUSTY_KRAB,43,0},0,0) == PLACE_OUTSIDE);
    CHECK(city_check_story(city,town,(Object){KRUSTY_KRAB,38,5},0,0) == PLACE_OUTSIDE);
    for (int lot = 0; lot < LOT_COUNT; ++lot)
        CHECK(city_check_story(city,town,(Object){lot_kinds[lot],37,1},-1,0) == PLACE_OK);
    for (int i = 0; i < LIGHT_COUNT; ++i)
        CHECK(city_check_story(city,town,(Object){light_kinds[i],37,1},-1,0) == PLACE_OK);

    // An existing shop moves over and stays there.
    CHECK(day_move_facing(day,town,0,(Cell){34,0},0) && city_sync_story(city,town));
    CityId shop = city_at(city,(Cell){35,2});
    CHECK(shop && city_at(city,(Cell){36,2}) == shop && !city_step_cost(city,(Cell){36,2}));
    roundtrip('g');
    CHECK(day->opening[0].x == 34 && city_at(city,(Cell){36,4}) == shop);
    CHECK(day_move_facing(day,town,0,(Cell){38,2},2) && city_sync_story(city,town));
    roundtrip('g');
    CHECK(city_at(city,(Cell){38,2}) == shop && !city_at(city,(Cell){36,2}) && city_step_cost(city,(Cell){36,2}) == 1);
    CHECK(day_build(day,town,(Object){SIGN,36,0}) && city_sync_story(city,town));
    roundtrip('g');

    // Whoever skips the check still can't save a plot on planks.
    CHECK(day_move(day,town,plot,(Cell){36,4}));
    CHECK(!city_validate_layout(city,town) && !city_slot_save(city,path));
    CHECK(day_move(day,town,plot,(Cell){35,5}) && city_sync_story(city,town));
    roundtrip('g');
    restart();

    // Engineering records follow the same rules, but their format ends
    // before the boardwalk.
    begin(ALL);
    FirstDay story = *day;
    City *review = city_import(&story,11);
    CityQuote q;
    CHECK(review && city_quote(review,(Cell){4,1},&q) && q.section == 3);
    CityBuilding bench = {.object={BENCH,36,13},.placement=CITY_PLACED}, garden = bench;
    garden.object.kind = GARDEN;
    CHECK(!city_can_place(review,bench,0) && city_purchase(review,q));
    CHECK(city_can_place(review,bench,0) && !city_can_place(review,garden,0));
    CHECK(!city_save(review,path) && !fopen(path,"rb"));
    city_free(review);
}

// Both are part of BBCg: an update that moves a piece or renumbers the kinds
// refuses towns that have cleared, built on or are clearing one.
enum { FIRST_DEBRIS = 108 }; // DECK_BUCKET. Final once a BBCg build is released.
static const char maps[6][CITY_CELLS+1] = { // Sections 1 to 6, row by row.
    "..........6..57.1.34.76..2..67....3..5............5...3.........4.....40.........",
    ".3.......0837.615..64..14..7.................3....4....2.......5.5............90.",
    "......0...3674.23.89.......4......0..67........5....5..........34..1.15..........",
    ".........7.759..0..6....50.......4...11....5.3..........34...4..238.6............",
    "......0...3674.23.89.......4......0..67........5....5..........34..1.15..........",
    "...3......6.18..2..6...394.0.3...5...7....0...........15..7.....44....5.........."
};

// Debris.csv 2300 to 2309 and how often DebrisPlacement.csv uses each.
static const struct { Kind kind; int cost, seconds, xp, jelly, placed; } pieces[] = {
    {DECK_BUCKET,15,15,5,1,11}, {DECK_ROPE,15,15,5,1,11}, {DECK_BARREL,75,60,5,3,6},
    {DECK_CRATE,75,60,5,1,18}, {DECK_OLD_CRATE,75,60,5,1,18}, {DECK_DRUM,150,600,25,0,18},
    {DECK_LARGE_CRATE,300,300,25,3,13}, {DECK_BARRELS,300,6000,25,3,13},
    {DECK_CARGO,300,6000,25,3,5}, {DECK_STACK,750,43200,100,10,5}
};
enum { PIECES = sizeof pieces/sizeof *pieces };

static void debris(void)
{
    // No menu offers a piece and no lot holds one.
    for (int i = 0; i < PIECES; ++i) {
        Kind kind = pieces[i].kind;
        CHECK((int)kind == FIRST_DEBRIS+i);
        CHECK(deck_debris(kind) && !catalog_placeable(kind) && !catalog_flippable(kind) && !catalog_rotatable(kind));
        for (int tab = 0; tab < TAB_COUNT; ++tab)
            for (int slot = 0; slot < TAB_SIZE; ++slot) CHECK(catalog_item(tab,slot) != (int)kind);
        for (int lot = 0; lot < LOT_COUNT; ++lot) CHECK(lot_kinds[lot] != (int)kind);
    }

    // The supplied pieces lie there before the sale and stay after it.
    begin(ALL);
    int count[KIND_COUNT] = {0}, before[6*CITY_CELLS];
    for (int i = 0; i < 6*CITY_CELLS; ++i) {
        const char piece = maps[i/CITY_CELLS][i%CITY_CELLS];
        before[i] = city_root_kind(city,cell_in((Cell){4,-1},i));
        CHECK(before[i] == (piece == '.' ? -1 : FIRST_DEBRIS+piece-'0'));
        if (before[i] >= 0) ++count[before[i]];
        if (i%CITY_CELLS == CITY_CELLS-1) {
            int total = 0;
            for (int kind = 0; kind < KIND_COUNT; ++kind) total += count[kind];
            CHECK(total == 18+20*(i/CITY_CELLS));
        }
    }
    for (int i = 0; i < PIECES; ++i) CHECK(count[pieces[i].kind] == pieces[i].placed);

    // Whichever section comes first, all four of its edges can be reached
    // from the shore, and from there the sections beyond them.
    for (int section = 1; section <= 6; ++section) {
        begin(ALL);
        int y = section-2;
        if (y < 0 || y > 3) buy(3,y);
        buy(4,y);
        const Cell gates[] = {{36,9*y+4},{44,9*y+4},{40,9*y},{40,9*y+8}};
        for (int i = 0; i < 4; ++i) CHECK(cost_of((Cell){35,9*y+4},gates[i]) > 0);
        for (int i = 0; i < CITY_CELLS; ++i) {
            Cell c = cell_in((Cell){4,y},i);
            CHECK(city_root_kind(city,c) == before[(section-1)*CITY_CELLS+i]);
        }
    }
    begin(ALL);
    for (int y = 0; y <= 4; ++y) buy(4,y);
    buy(4,-1);
    CHECK(cost_of((Cell){40,-9},(Cell){40,44}) >= 53);
}

static Cell find(Kind kind)
{
    for (int i = 0; i < 6*CITY_CELLS; ++i) {
        Cell c = cell_in((Cell){4,-1},i);
        if (city_owned(city,c) && city_root_kind(city,c) == (int)kind && day_clearing(day,c,0) < 0) return c;
    }
    CHECK(false);
    return (Cell){0};
}

static void blocked(Cell c, bool blocks)
{
    CHECK(city_step_cost(city,c) == !blocks && city_obstacle(city,c) == blocks);
    CHECK(city_check_story(city,town,(Object){SIGN,c.x,c.y},-1,0) == (blocks ? PLACE_OCCUPIED : PLACE_OK));
}

static void clearing(void)
{
    // A piece can be the first thing a town ever clears.
    begin(ALL);
    CHECK(!city_start_clearing(city,day,(Cell){37,10},0,DECK_CRATE,NULL)); // Not bought yet.
    buy(4,1);
    Cell c = find(DECK_STACK);
    int coins = day->kitchen.coins;
    Payout paid;
    CHECK(city_start_clearing(city,day,c,0,DECK_STACK,&paid) && paid.coins == 25);
    CHECK(day->kitchen.coins == coins-5+25 && city_cleared(city,c,0));
    blocked(c,false);
    roundtrip('g');
    blocked(c,false);
    restart();

    // Section 3 has all ten kinds. Half of the time passes in another
    // session, and each piece pays exactly once.
    begin(ALL);
    day->kitchen.xp = passport_xp(PASSPORT_LAST); // No level pays anything in between.
    buy(4,1);
    clear_site(38,14,1,1);
    for (int i = 0; i < PIECES; ++i) {
        Kind kind = pieces[i].kind;
        ClearOffer offer = day_clear_offer(day,kind);
        CHECK(offer.cost == pieces[i].cost && offer.seconds == pieces[i].seconds);
        CHECK(offer.xp == pieces[i].xp && offer.jelly_max == pieces[i].jelly && !offer.jelly_min);
        c = find(kind);
        blocked(c,true);
        day->kitchen.coins = offer.cost-1;
        CHECK(!city_start_clearing(city,day,c,0,kind,NULL));
        day->kitchen.coins = offer.cost;
        CHECK(!city_start_clearing(city,day,c,1,kind,NULL));
        CHECK(!city_start_clearing(city,day,c,0,pieces[(i+1)%PIECES].kind,NULL));
        CHECK(!day_start_clearing(day,c,0,kind,NULL));
        CHECK(city_start_clearing(city,day,c,0,kind,NULL) && !day->kitchen.coins);
        day->kitchen.coins = COINS;
        CHECK(!city_start_clearing(city,day,c,0,kind,NULL));
        int job = day_clearing(day,c,0), half = offer.seconds*SIM_HZ/2;
        CHECK(job >= 0 && day->clearing[job].ticks == 2*half);
        day_step(day,half);
        CHECK(!city_collect_clearing(city,day,job,NULL));
        roundtrip('g');
        CHECK(day_clearing(day,c,0) == job && day->clearing[job].ticks == half);
        blocked(c,true);
        day_step(day,half);
        blocked(c,true); // Until the star is collected.
        roundtrip('g');
        int xp = day->kitchen.xp, jelly = day->jelly;
        CHECK(!day_collect_clearing(day,job,NULL) && city_collect_clearing(city,day,job,&paid));
        CHECK(!paid.coins && paid.xp == offer.xp && paid.jelly >= 0 && paid.jelly <= offer.jelly_max);
        CHECK(day->kitchen.coins == COINS && day->kitchen.xp == xp+paid.xp && day->jelly == jelly+paid.jelly);
        CHECK(!city_collect_clearing(city,day,job,NULL) && !city_start_clearing(city,day,c,0,kind,NULL));
        CHECK(city_root_kind(city,c) < 0 && city_base_kind(city,c) == (int)kind);
        blocked(c,false);
        roundtrip('g');
        blocked(c,false);
        CHECK(city_base_kind(city,c) == (int)kind && !city_start_clearing(city,day,c,0,kind,NULL));
    }

    // The two shared workers are the limit here as well.
    CHECK(city_start_clearing(city,day,find(DECK_BUCKET),0,DECK_BUCKET,NULL));
    CHECK(city_start_clearing(city,day,find(DECK_DRUM),0,DECK_DRUM,NULL));
    CHECK(!city_work_slots(city,day) && !city_start_clearing(city,day,find(DECK_ROPE),0,DECK_ROPE,NULL));
    // Deck debris never lies in the original town.
    FirstDay bad = *day;
    bad.clearing[CLEAR_JOB_COUNT-1] = (ClearingJob){{26,9},0,CLAM,SIM_HZ};
    CHECK(day_valid(&bad));
    for (int i = 0; i < PIECES; ++i) {
        bad.clearing[CLEAR_JOB_COUNT-1].kind = pieces[i].kind;
        CHECK(!day_valid(&bad));
    }
    day_step(day,INT_MAX);
    CHECK(city_work_slots(city,day) == 2 && !city_start_clearing(city,day,(Cell){26,9},0,DECK_BUCKET,NULL));
    restart();
}

static Vector2 center(Cell c)
{
    SceneryHit hit;
    CHECK(scenery_piece(&game,&art,c,0,&hit) && (int)hit.kind == city_root_kind(city,c));
    return (Vector2){hit.box.x+hit.box.width/2,hit.box.y+hit.box.height/2};
}

// Brush and cake find the pieces through the ordinary scenery hits.
static void tools(void)
{
    static unsigned char pixel[4] = {255,255,255,255};
    for (int kind = 0; kind < KIND_COUNT; ++kind) {
        art.objects[kind] = (Texture2D){.id=1,.width=1,.height=1};
        art.masks[kind] = (Image){pixel,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    }
    begin(ALL);
    buy(4,1);
    clear_site(38,14,1,1);
    game.camera = (TownCamera){project(40,13),ZOOM_HOME};
    game.tool = CLEAR_BRUSH;
    brush_begin(&game);
    const Cell pick[] = {{42,10},{43,12}};
    int cost = 0;
    for (int i = 0; i < 2; ++i) {
        Vector2 p = center(pick[i]);
        cost += day_clear_offer(day,(Kind)city_root_kind(city,pick[i])).cost;
        brush_sample(&game,&art,p,p);
        CHECK(game.brush.count == i+1 && game.brush.cost == cost);
    }
    game.panel = BRUSH_PANEL;
    CHECK(brush_confirm(&game,&art) && day->kitchen.coins < COINS-cost && !city_work_slots(city,day));
    CHECK(day_clearing(day,pick[0],0) >= 0 && day_clearing(day,pick[1],0) >= 0);
    day_step(day,INT_MAX);
    for (int i = 0; i < 2; ++i) CHECK(city_collect_clearing(city,day,day_clearing(day,pick[i],0),NULL));

    day->harvests = 63;
    day->kitchen.stock[BURGER] = 1;
    CHECK(day_build(day,town,(Object){DAVE_HOME,24,13}) && day_deliver(day,DAVE,0,NULL));
    CHECK(day_build(day,town,(Object){BAKERY,20,9}) && city_sync_story(city,town));
    day->kitchen.xp = passport_xp(PASSPORT_LAST);
    day->jelly = CAKE_JELLY_PRICE;
    CHECK(day_cake_unlocked(day));
    CakeArea area = {.center={37,11}};
    for (int i = 0; i < CAKE_SIDE*CAKE_SIDE; ++i) {
        Cell c = {area.center.x+i%CAKE_SIDE-CAKE_RADIUS,area.center.y+i/CAKE_SIDE-CAKE_RADIUS};
        if (c.x < 36) continue; // The sand beside it has roots of its own.
        area.parts[i/CAKE_SIDE][i%CAKE_SIDE] = city_cake_parts(city,day,town,c);
        CHECK(area.parts[i/CAKE_SIDE][i%CAKE_SIDE] == city_obstacle(city,c));
        area.count += area.parts[i/CAKE_SIDE][i%CAKE_SIDE];
    }
    Kitchen kitchen = day->kitchen;
    CHECK(area.count == 8 && city_use_cake(city,day,town,&area) && !day->jelly);
    CHECK(!memcmp(&kitchen,&day->kitchen,sizeof kitchen) && !city_use_cake(city,day,town,&area));
    for (int i = 0; i < 4*CAKE_SIDE; ++i) blocked((Cell){36+i%4,9+i/4},false);
    roundtrip('g');
    for (int i = 0; i < 4*CAKE_SIDE; ++i) blocked((Cell){36+i%4,9+i/4},false);
    restart();
}

// Mr. Krabs goes to work across the shore, around the debris.
static void resident(void)
{
    begin(ALL);
    buy(4,1);
    clear_site(39,10,3,5);
    CHECK(day_move_facing(day,town,0,(Cell){39,10},0) && city_sync_story(city,town));
    roundtrip('g');
    restart();
    game.neighbors[KRABS] = (Cell){30,13};
    walk_reset(&game);
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (i != KRABS) game.walkers[i].rest = 100000;
    Walker *w = &game.walkers[KRABS];
    CHECK(day_work_start(day,KRABS));
    int sand = 0, planks = 0;
    for (int t = 0; t < 2*TRIP_LIMIT && w->phase != ENTER_HOUSE; ++t) {
        walk_step(&game,1);
        CHECK(!w->teleport && city_step_cost(city,w->cell));
        sand += city_ground(city,w->cell) == GROUND_SAND;
        planks += city_ground(city,w->cell) == GROUND_PLANKS;
    }
    CHECK(w->phase == ENTER_HOUSE && sand && planks && city_ground(city,w->cell) == GROUND_PLANKS);
    walk_step(&game,DOOR_TICKS);
    CHECK(w->at_work && day->work[KRABS].phase == WORK_INSIDE);
    CHECK(work_step(day,COUNT_TICKS));
    walk_step(&game,1);
    CHECK(w->phase == EXIT_HOUSE && city_step_cost(city,w->cell));
}

// The full neighborhood: households, chains, growers and a prize.
static void neighborhood(void)
{
    begin(ALL);
    day->kitchen.xp = passport_xp(PASSPORT_LAST);
    day->harvests = 63;
    day->jelly = 100;
    day->kitchen.stock[BURGER] = 21;
    CHECK(day_build(day,town,(Object){DAVE_HOME,20,21}) && day_deliver(day,DAVE,0,NULL));
    CHECK(day_build(day,town,(Object){BAKERY,20,9}) && day_clear(day,(Cell){26,9},0));
    const Object sites[] = {
        {JAIL,9,9}, {MOAI,10,1}, {ROCK_HOME,15,1}, {NET_STORE,12,5}, {GOO_SIGN,16,4},
        {CINEMA,23,17}, {JUDY_HOME,0,0}, {HARRY_HOME,2,0}, {TREEDOME,18,0},
        {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9},
        {PUFF_HOME,0,16}, {MUSEUM,0,20}, {CHUM_BUCKET,0,29}, {MARKET,31,0}, {FLOWER_SHOP,5,22}
    };
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(day,town,sites[i]));
    day->larry_met = 1;
    day->kelp_harvests = 4;
    day->kitchen.stock[FOOD_KELP] = 8;
    CHECK(day_build(day,town,(Object){GYM,0,25}) && day_build(day,town,(Object){KELPSHAKE,5,0}));
    CHECK(day_welcome_gene(day) && day_welcome_neptune(day) && passport_claim(day,PASSPORT_LAST,NULL));
    CHECK(city_sync_story(city,town));
    for (int i = 0; i < 15; ++i) {
        CHECK(city_house_buy(city,town,(Cell){3+3*(i%10),i < 10 ? 33 : 29},0));
        city_houses_away(city,HOUSE_BUILD,false);
    }
    city_street_step(city,HOUSE_DOOR,false);
    CHECK(city_occupied_homes(city) == 15);
    // Enough diners and meals behind them for the first prize.
    for (int i = 0; i < FESTIVAL_DINERS; ++i) {
        CivilianWish *w = &city->homes[i].wish;
        w->served = FESTIVAL_SERVED;
        w->offer = FESTIVAL_SERVED+1;
        w->previous = w->food;
    }
}

static Object spot(int kind)
{
    for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i) {
        Object o = {kind,i%TOWN_SIZE,i/TOWN_SIZE};
        if (city_check_story(city,town,o,-1,0) == PLACE_OK) return o;
    }
    CHECK(false);
    return (Object){0};
}

// A home and a shop on planks, and a diner who crosses the shore to eat.
static void civilians(void)
{
    neighborhood();
    CHECK(city_house_check(city,town,(Cell){39,21},0,0) == PLACE_OUTSIDE);
    CHECK(city_branch_check(city,town,GRILL,(Cell){39,29},0,0) == PLACE_OUTSIDE);
    buy(4,2);
    buy(4,3);
    CHECK(city_house_check(city,town,(Cell){38,19},0,0) == PLACE_OCCUPIED); // Debris.
    CHECK(city_house_check(city,town,(Cell){44,21},0,0) == PLACE_OUTSIDE); // Water.
    CityId home = city_house_buy(city,town,(Cell){39,21},0);
    CHECK(home && city_house_buy(city,town,(Cell){32,24},0));
    city_houses_away(city,HOUSE_BUILD,false); // Both workers are busy until then.
    CityId grill = city_branch_buy(city,town,GRILL,2,(Cell){39,29},0);
    CHECK(grill && city_at(city,(Cell){41,33}) == grill);
    city_houses_away(city,branch_duration(GRILL),false);
    CHECK(city_branch_welcome(city,grill) && counter_open(city));
    roundtrip('g');

    // The household on the planks strolls ashore and its neighbor comes over.
    int walked[2][2] = {{0}};
    for (int t = 0; t < 10*60*SIM_HZ; ++t) {
        city_houses_step(city,1,false);
        for (int i = 0; i < 2; ++i) {
            const CityHome *h = city_home(city,15+i);
            if (h->phase != HOUSE_STROLL) continue;
            CHECK(city_step_cost(city,h->cell) && city_step_cost(city,h->next));
            ++walked[i][city_ground(city,h->cell) == GROUND_PLANKS];
        }
    }
    CHECK(walked[0][0] && walked[0][1] && walked[1][0] && walked[1][1]);
    const CityHome *h = city_address(city,home);
    city_houses_away(city,h->rent,false);
    CHECK(h->phase == HOUSE_RETURN);
    for (int t = 0; t < 40*HOUSE_STEP && h->phase == HOUSE_RETURN; ++t) city_houses_step(city,1,false);
    CHECK(h->phase == HOUSE_ENTER && h->cell.x == 41 && city_house_collect(city,home,NULL));

    for (size_t i = 0; i < city_home_count(city); ++i) {
        CivilianWish *w = &city->homes[i].wish;
        w->offer += w->offer == 0;
        w->food = w->excluded == BURGER ? SALAD : BURGER;
    }
    CHECK(counter_change(city,COUNTER_GRILL_2,BURGER,1));
    uint64_t served = city_served(city);
    city_street_step(city,1,false);
    CityId diner = city->counters[COUNTER_GRILL_2-1][0].fish;
    CHECK(diner);
    h = city_address(city,diner);
    bool sand = false, planks = false;
    for (int t = 0; t < WISH_TICKS && city_served(city) == served; ++t) {
        CHECK(city_step_cost(city,h->cell) && city_step_cost(city,h->next));
        sand |= city_ground(city,h->cell) == GROUND_SAND;
        planks |= city_ground(city,h->cell) == GROUND_PLANKS;
        city_street_step(city,1,false);
    }
    CHECK(city_served(city) == served+1 && planks && (sand || h->id == home));
    restart();
}

// Two lamps close the way back from the planks, so it leads past the usual walks.
static void detour(void)
{
    neighborhood();
    buy(4,1);
    clear_site(36,9,DAY_EDGE,DAY_EDGE);
    CHECK(city_house_buy(city,town,(Cell){33,14},2));
    city_houses_away(city,HOUSE_BUILD,false);
    city_houses_step(city,HOUSE_DOOR,false);
    CityHome *h = city->homes+city_home_count(city)-1;
    CHECK(h->phase == HOUSE_STROLL);
    h->cell = h->next = (Cell){38,10};
    h->elapsed = h->rest = 0;
    CHECK(day_build(day,town,(Object){STREET_LIGHT,37,10}) && day_build(day,town,(Object){STREET_LIGHT,38,11}));
    CHECK(city_sync_story(city,town) && city_ground(city,h->cell) == GROUND_PLANKS);
    for (int t = 0, still = 0; t < 5*60*SIM_HZ; ++t) {
        Cell from = h->cell;
        city_houses_step(city,1,false);
        still = h->cell.x == from.x && h->cell.y == from.y ? still+1 : 0;
        CHECK(still <= 5*SIM_HZ+HOUSE_STEP);
    }
}

typedef struct { size_t layout, counts, clearing, parcels, homes, branches, festival; } Fields;

// Walk a BBCg file by its documented layout, down to the last byte.
static Fields fields(void)
{
    Fields f = {.layout=HEADER+get32(saved+4)};
    CHECK(!memcmp(saved,"BBCg",4) && get32(saved+f.layout+COLUMN) == (uint32_t)city_boardwalk(city).column);
    CHECK(get64(saved+f.layout) == day->seam_lots && get32(saved+f.layout+12) == day->outer_campus);
    size_t at = f.counts = f.layout+COLUMN+4;
    size_t homes = get64(saved+at), branches = get64(saved+at+8);
    CHECK(homes == city_home_count(city) && branches == city_branch_count(city));
    at += 16;
    CHECK(get32(saved+at) == (uint32_t)day->city_plots);
    at += 4+16*(size_t)day->city_plots;
    uint32_t trees = get32(saved+at), pots = get32(saved+at+4);
    CHECK(trees == (city_orchard(day) ? (uint32_t)day_trees(day,-1) : 0) && trees <= STORY_TREES);
    at += 8+20*pots;
    f.clearing = at;
    int jobs = 0;
    for (uint32_t bits = get32(saved+at) >> 1; bits; bits &= bits-1) ++jobs;
    f.parcels = at += 4+JOB*(size_t)jobs;
    CHECK(get64(saved+28) == (uint64_t)day->outer_parcels && !get64(saved+36));
    f.homes = at += PARCEL*(size_t)day->outer_parcels;
    f.branches = at += homes*(HOME+WISH+1);
    at += branches*BRANCH+homes*TASTING;
    at += 4+COUNTER*get32(saved+at)+4;
    f.festival = at;
    CHECK(get64(saved+at+28) == city_pennant_count(city));
    at += FESTIVAL+20*get32(saved+at+24)+24*get64(saved+at+28);
    CHECK(at+4 == size);
    return f;
}

static void sign(uint8_t *data, size_t n)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < n-4; ++i) hash = (hash ^ data[i])*16777619u;
    put32(data+n-4,hash);
}

// A damaged file must leave the open town and its own bytes alone.
static void reject_file(const uint8_t *bad, size_t n)
{
    static uint8_t disk[LIMIT];
    City *before = city;
    FirstDay summary = {.name="keep"};
    write_file(bad,n);
    CHECK(!city_slot_summary(&summary,path) && !strcmp(summary.name,"keep"));
    CHECK(!city_slot_load(&city,path,1) && city == before && city_story(city) == day);
    CHECK(!city_slot_save(city,path) && read_file(disk) == n && !memcmp(bad,disk,n));
}

static void reject(uint8_t *bad, size_t n)
{
    sign(bad,n);
    reject_file(bad,n);
}

static uint8_t bad[LIMIT+PARCEL];

static void fault(size_t offset, uint32_t value)
{
    memcpy(bad,saved,size);
    if (offset == 3) bad[3] = (uint8_t)value;
    else put32(bad+offset,value);
    reject(bad,size);
}

// Replace the Story image. Jobs outside the original town are not part of it.
static void with_story(FirstDay story)
{
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i)
        if (!town_inside(story.clearing[i].cell)) story.clearing[i] = (ClearingJob){0};
    static uint8_t image[DAY_SAVE_BYTES]; // The encoder clears all of it first.
    memcpy(bad,saved,size);
    CHECK(day_encode(&story,image) == get32(saved+4));
    memcpy(bad+HEADER,image,get32(saved+4));
}

static void reject_story(const FirstDay *other)
{
    with_story(*other);
    reject(bad,size);
}

// Insert another purchase after the first n parcels.
static size_t with_parcel(size_t parcels, int n, int x, int y)
{
    size_t at = parcels+PARCEL*(size_t)n;
    memcpy(bad,saved,at);
    memset(bad+at,0,PARCEL);
    put32(bad+at,(uint32_t)x);
    put32(bad+at+4,(uint32_t)y);
    memcpy(bad+at+PARCEL,saved+at,size-at);
    put32(bad+28,get32(saved+28)+1);
    return size+PARCEL;
}

// Load a file the test has built, and check that saving keeps its bytes.
static void accept(uint8_t *data, size_t n)
{
    static uint8_t again[LIMIT];
    sign(data,n);
    write_file(data,n);
    resume();
    CHECK(city_slot_save(city,path) && read_file(again) == n && !memcmp(data,again,n));
    memcpy(saved,data,n);
    size = n;
}

static void migration(void)
{
    // A saved town without sections keeps its old version and has no column.
    begin(ALL);
    buy(3,-1);
    roundtrip('2');
    size_t layout = HEADER+get32(saved+4);
    CHECK(size == layout+4+PARCEL+4 && get32(saved+28) == 1);
    check_strip(4,0);

    // An older version opens it and sells sand on the strip. That moves
    // the strip at the next load, but never the land.
    accept(bad,with_parcel(layout+4,1,4,-1));
    CHECK(saved[3] == '2' && city_ground(city,(Cell){36,-5}) == GROUND_SAND);
    check_strip(5,0);
    accept(bad,with_parcel(layout+4,2,4,0));
    check_strip(5,0);
    accept(bad,with_parcel(layout+4,3,5,0));
    check_strip(6,0);

    // IDs may run ahead of what an old town still has. Nothing resets them.
    memcpy(bad,saved,size);
    put32(bad+NEXT,5000);
    accept(bad,size);

    // The first section settles it. Older sand stays in front of it.
    buy(6,0);
    check_strip(6,1u << 1);
    roundtrip('g');
    Fields f = fields();
    const int land[][2] = {{3,-1},{4,-1},{4,0},{5,0},{6,0}};
    for (int i = 0; i < 5; ++i) {
        CHECK(get32(saved+f.parcels+PARCEL*i) == (uint32_t)land[i][0]);
        CHECK(get32(saved+f.parcels+PARCEL*i+4) == (uint32_t)land[i][1]);
    }
    for (int column = 3; column <= 8; ++column)
        if (column != 6) fault(f.layout+COLUMN,(uint32_t)column);
    reject(bad,with_parcel(f.parcels,4,6,-2)); // Sand that would have moved it on.
    write_file(saved,size);
    resume();
    check_strip(6,1u << 1);
    buy(6,1);
    roundtrip('g');
    restart();

    // Every older version may bring sand from all over the strip.
    begin(ALL);
    for (int y = 4; y <= 5; ++y) buy(3,y);
    for (int y = -1; y >= -2; --y) buy(3,y);
    for (int y = -2; y <= 5; ++y)
        for (int x = 4; x <= 5; ++x) old_sand(x,y);
    for (int y = -2; y <= 5; ++y) clear_site(36,y*DAY_EDGE,18,9);
    CHECK(city_pave(city,(Cell){40,4},true) && city_check_story(city,town,(Object){GARDEN,40,13},3,0) == PLACE_OK);
    roundtrip('2');
    CHECK(day_move(day,town,3,(Cell){40,13}) && city_sync_story(city,town));
    CHECK(day_move_facing(day,town,0,(Cell){43,20},0) && city_sync_story(city,town));
    roundtrip('3');
    CHECK(city_paved(city,(Cell){40,4}) && city_at(city,(Cell){45,24}));
    check_strip(6,0);
    restart();

    // But no debris: those formats never had any.
    begin(ALL);
    buy(3,-1);
    old_sand(4,-1);
    Cell plants[2];
    int found = 0;
    for (int i = 0; i < CITY_CELLS && found < 2; ++i) {
        Cell c = cell_in((Cell){4,-1},i);
        if (city_obstacle(city,c)) plants[found++] = c;
    }
    CHECK(found == 2 && city_start_clearing(city,day,plants[0],0,(Kind)city_root_kind(city,plants[0]),NULL));
    uint32_t plant = (uint32_t)city_root_kind(city,plants[1]);
    CHECK(city_start_clearing(city,day,plants[1],0,(Kind)plant,NULL) && city_work_slots(city,day) == 1);
    roundtrip('2');
    size_t kind = HEADER+get32(saved+4)+4+8;
    CHECK(get32(saved+kind) == plant);
    for (int i = 0; i < PIECES; ++i) fault(kind,pieces[i].kind);
    restart();
}

// The new field can't be left out, and no older version takes sections.
static void without_column(size_t layout)
{
    memcpy(bad,saved,layout+COLUMN);
    memcpy(bad+layout+COLUMN,saved+layout+COLUMN+4,size-layout-COLUMN-4);
    for (int version = '1'; version <= 'g'; ++version) {
        bad[3] = (uint8_t)version;
        reject(bad,size-4);
    }
}

// Whatever a single byte turns into, a file that still loads must describe a
// valid town with the same strip.
static void scramble(size_t step)
{
    Boardwalk before = city_boardwalk(city);
    size_t layout = HEADER+get32(saved+4);
    int loaded = 0;
    for (size_t i = 0; i < size; i += i < HEADER+4 ? 1 : i < layout ? 13 : step)
        for (int k = 0; k < 3; ++k) {
            memcpy(bad,saved,size);
            bad[i] ^= (uint8_t)(k == 0 ? 1 : k == 1 ? 0x82 : 0xff);
            sign(bad,size);
            write_file(bad,size);
            City *other = NULL;
            FirstDay copy;
            Town map;
            if (!city_slot_load(&other,path,1)) {
                CHECK(!other);
                continue;
            }
            CHECK(city_attach(other,&copy) && day_town(&copy,&map) && city_validate_layout(other,&map));
            Boardwalk after = city_boardwalk(other);
            CHECK(after.column == before.column && after.count == before.count && city_slot_save(other,path));
            city_free(other);
            ++loaded;
        }
    CHECK(loaded);
}

// Every rule of the format, one damaged field at a time.
static void hostile(void)
{
    // A column without a section to go with it, or without any land at all.
    begin(ALL);
    buy(3,-1);
    buy(4,-1);
    roundtrip('g');
    Fields f = fields();
    for (size_t parcels = 2; parcels-- > 0;) {
        size_t at = f.parcels+PARCEL*parcels;
        memcpy(bad,saved,at);
        put32(bad+28,(uint32_t)parcels);
        memcpy(bad+at,saved+f.homes,size-f.homes);
        reject(bad,at+size-f.homes);
    }
    restart();

    begin(ALL);
    buy(3,-1);
    buy(4,-1);
    buy(4,0);
    buy(4,1);
    buy(-1,1);
    clear_site(38,14,1,1);
    const Cell job = {37,10};
    CHECK(city_start_clearing(city,day,job,0,DECK_CRATE,NULL));
    CHECK(day_move_facing(day,town,0,(Cell){33,18},0) && city_sync_story(city,town));
    CHECK(day_build(day,town,(Object){SIGN,36,-5}) && city_sync_story(city,town));
    roundtrip('g');
    f = fields();
    CHECK(!city_home_count(city) && f.homes+4+4+FESTIVAL+4 == size && get32(saved+f.clearing) == 3);

    // The column and the version.
    const uint32_t columns[] = {0,1,3,5,6,7,UINT32_MAX,INT32_MAX,(uint32_t)INT32_MIN,4u << 8};
    for (size_t i = 0; i < sizeof columns/sizeof *columns; ++i) fault(f.layout+COLUMN,columns[i]);
    for (int version = 0; version < 256; ++version)
        if (version != 'g') fault(3,(uint32_t)version);
    without_column(f.layout);
    // Counts for things only households can bring.
    for (size_t i = 0; i < 7; ++i) fault(f.counts+4*i,1);
    fault(f.festival,1);
    fault(f.festival+28,1);

    // Water and shore, land twice, and sections without a way to them.
    for (int y = -2; y <= 5; ++y)
        for (int x = 4; x <= 5; ++x) {
            bool deck = x == 4 && y >= -1 && y <= 4;
            if (!deck || y <= 1) reject(bad,with_parcel(f.parcels,5,x,y));
        }
    reject(bad,with_parcel(f.parcels,5,4,4));
    reject(bad,with_parcel(f.parcels,5,6,1));
    reject(bad,with_parcel(f.parcels,1,4,-2)); // Sold before the first section.
    memcpy(bad,saved,size);
    memcpy(bad+f.parcels,saved+f.parcels+PARCEL,2*PARCEL);
    memcpy(bad+f.parcels+2*PARCEL,saved+f.parcels,PARCEL);
    reject(bad,size); // Section 1 before the sand that leads to it.

    // Edits: asphalt, a second piece, unknown bits, and clearing bare planks.
    for (int section = 0; section < 3; ++section)
        for (int i = 0; i < CITY_CELLS; ++i) {
            Cell c = cell_in((Cell){4,section-1},i);
            size_t at = f.parcels+PARCEL*(size_t)(1+section)+8+(size_t)i;
            for (int bit = 0; bit < 8; ++bit) {
                bool root = city_obstacle(city,c), taken = c.x == job.x && c.y == job.y;
                if (bit == 1 && root && !taken) continue;
                if (bit == 1 && city_cleared(city,c,0)) continue;
                memcpy(bad,saved,size);
                bad[at] |= (uint8_t)(1 << bit);
                reject(bad,size);
            }
        }
    memcpy(bad,saved,size);
    bad[f.parcels+3*PARCEL+8+5*DAY_EDGE+2] = 0;
    reject(bad,size); // Something was cleared, but nothing is.

    // The job in progress.
    for (uint32_t kind = 0; kind <= KIND_COUNT; ++kind)
        if (kind != DECK_CRATE) fault(f.clearing+12,kind);
    fault(f.clearing+12,UINT32_MAX);
    fault(f.clearing+16,60*SIM_HZ+1);
    fault(f.clearing+16,UINT32_MAX);
    const Cell bare[] = {{36,13},{38,14},{37,19},{46,10},{36,-19},{INT_MAX,10},{INT_MIN,10}};
    for (size_t i = 0; i < sizeof bare/sizeof *bare; ++i) {
        memcpy(bad,saved,size);
        put32(bad+f.clearing+4,(uint32_t)bare[i].x);
        put32(bad+f.clearing+8,(uint32_t)bare[i].y);
        reject(bad,size);
    }

    // Story lots on water, on a locked section, under debris or on the job.
    with_story(*day);
    CHECK(!memcmp(bad,saved,size));
    const Cell sites[] = {{45,10},{36,-10},{36,22},{37,-8},{37,10}};
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) {
        FirstDay other = *day;
        other.lots[SIGN_LOT] = sites[i];
        reject_story(&other);
    }
    // The first plot may stand beside the shore, but not on it.
    FirstDay other = *day;
    other.opening[3] = (Cell){36,13};
    reject_story(&other);
    other.opening[3] = (Cell){35,13};
    with_story(other);
    accept(bad,size);

    // Cut off anywhere, or with something attached.
    f = fields();
    for (size_t n = 0; n < size; n += n < f.layout-4 ? 97 : 1) reject_file(saved,n);
    for (size_t n = f.layout; n < size; n += 7) {
        memcpy(bad,saved,n);
        reject(bad,n);
    }
    memcpy(bad,saved,size);
    bad[size] = 0;
    reject_file(bad,size+1);
    bad[size-1] ^= 1;
    reject_file(bad,size);

    scramble(1);
    restart();
}

static void full_town(void)
{
    neighborhood();
    for (int y = 0; y <= 4; ++y) buy(4,y);
    buy(4,-1);
    CHECK(city_house_buy(city,town,(Cell){39,21},0));
    CityId grill = city_branch_buy(city,town,GRILL,2,(Cell){39,29},0), shake;
    CHECK(grill);
    city_houses_away(city,HOUSE_BUILD+branch_duration(GRILL),false);
    CHECK(city_branch_welcome(city,grill));
    CHECK((shake = city_branch_buy(city,town,SHAKE_BAR,2,(Cell){37,14},0)) == 0); // Debris in the way.
    clear_site(37,13,3,3);
    CHECK((shake = city_branch_buy(city,town,SHAKE_BAR,2,(Cell){37,13},0)) != 0 && city_send_builder(city,shake));
    // A purchase goes through the same check as the preview.
    CHECK(!city_begin_build(city,day,town,(Object){GARDEN,36,22},0));
    CHECK(!city_begin_build(city,day,town,(Object){ORANGE_TREE,36,20},0));
    // Only plots beyond the original twelve have records of their own.
    while (day_slots(day,FARM) < PLOT_COUNT+2)
        CHECK(city_begin_build(city,day,town,spot(GARDEN),0) && city_sync_story(city,town));
    CHECK(day_start(day,job_slot(FARM,PLOT_COUNT+1),FOOD_KELP));
    for (int i = 0; i < 7; ++i)
        CHECK(city_begin_build(city,day,town,spot(ORANGE_TREE),0) && city_sync_story(city,town));
    // Pots are no plots: the first paid one stands on planks.
    for (int i = 0; i <= POT_COUNT; ++i) {
        Object pot = i < POT_COUNT ? spot(FLOWER_POT) : (Object){FLOWER_POT,44,27};
        CHECK(city_check_story(city,town,pot,-1,0) == PLACE_OK);
        CHECK(city_begin_build(city,day,town,pot,0) && city_sync_story(city,town));
    }
    CHECK(counter_change(city,COUNTER_GRILL_2,BURGER,2));
    CityId prize = city_pennant_award(city);
    CHECK(prize && city_pennant_check(city,town,prize,(Cell){44,20},0) == PLACE_OK);
    CHECK(city_pennant_check(city,town,prize,(Cell){45,20},0) == PLACE_OUTSIDE);
    CHECK(city_pennant_check(city,town,prize,(Cell){43,19},0) == PLACE_OCCUPIED);
    CHECK(city_pennant_place(city,town,prize,(Cell){44,20},1));
    CHECK(city_start_clearing(city,day,(Cell){43,19},0,DECK_BUCKET,NULL));
    roundtrip('g');
    Fields f = fields();
    CHECK(city_home_count(city) == 16 && city_branch_count(city) == 2 && city_pennant_count(city) == 1);
    CHECK(city_at(city,(Cell){41,33}) == grill && city_at(city,(Cell){38,14}) == shake);
    CHECK(city_at(city,(Cell){44,20}) == prize && city_at(city,(Cell){44,27}) && day_slots(day,POTS) == POT_COUNT+1);
    CHECK(day_clearing(day,(Cell){43,19},0) >= 0 && city_boardwalk(city).count == 6);

    // The same rules with the households in the file.
    for (int column = 0; column <= 6; ++column)
        if (column != 4) fault(f.layout+COLUMN,(uint32_t)column);
    for (int version = 'a'; version <= 'z'; ++version)
        if (version != 'g') fault(3,(uint32_t)version);
    without_column(f.layout);
    fault(f.counts,0);
    fault(f.counts,15);
    fault(f.counts+8,1);
    size_t last = f.homes+15*HOME;
    CHECK(get32(saved+last+16) == 39 && get32(saved+f.branches+16) == 39);
    fault(last+16,44); // Half in the water.
    fault(last+20,19); // On debris.
    fault(f.branches+16,43);
    fault(f.branches+20,28);
    // The thirteenth plot and the first tree may stand beside the shore too.
    CHECK(get32(saved+f.counts+20) == (uint32_t)day->extra_plots[STORY_EXTRA_PLOTS].x);
    CHECK(get32(saved+f.counts+24) == (uint32_t)day->extra_plots[STORY_EXTRA_PLOTS].y);
    for (int x = 36; x >= 35; --x) {
        memcpy(bad,saved,size);
        put32(bad+f.counts+20,(uint32_t)x);
        put32(bad+f.counts+24,22);
        if (x == 36) reject(bad,size);
        else accept(bad,size);
    }
    for (int x = 36; x >= 35; --x) {
        FirstDay other = *day;
        other.trees[0].x = x;
        other.trees[0].y = 20;
        with_story(other);
        if (x == 36) reject(bad,size);
        else accept(bad,size);
    }
    for (size_t n = f.layout; n < size; n += 53) {
        memcpy(bad,saved,n);
        reject(bad,n);
    }
    scramble(3);
    write_file(saved,size);
    CHECK(city_slot_save(city,path));

    // The strip outlives a second session that never saw the last purchase.
    City *stale = NULL;
    FirstDay old;
    CHECK(city_slot_load(&stale,path,1) && city_attach(stale,&old));
    buy(3,4);
    roundtrip('g');
    CHECK(!city_slot_save(stale,path) && city_slot_conflict(stale));
    city_free(stale);
    restart();
}

int main(void)
{
    remove(path); // A failed run may have left it behind.
    columns();
    sales();
    surface();
    placement();
    debris();
    clearing();
    tools();
    resident();
    civilians();
    detour();
    migration();
    hostile();
    full_town();
    city_free(city);
    remove("boardwalk-test.town1.lck");
    return 0;
}
