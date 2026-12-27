/* The boardwalk's planks, water and clutter (HEX-283).
 *
 *   boardwalk_render_test                      silent checks in a hidden window
 *   boardwalk_render_test --measure            brightness of owned and locked planks
 *   boardwalk_render_test --time WIDTH HEIGHT  frame times without and with the strip
 *   boardwalk_render_test --pictures FOLDER    review images
 *   boardwalk_render_test --clip FOLDER        ten seconds of water, 25 frames each
 *
 * No audio device and no save files. Without a display only the checks that need
 * no window run, and CTest reports the test as skipped. */
#include "editor.h"
#include "core/city_internal.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "render/homes.h"
#include "render/lighting.h"

#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

/* ---- stand-ins for the rules ---------------------------------------------- */

static struct { bool there, bare; int column; unsigned owned, cleared; } rules;

// Supplied positions (DebrisPlacement.csv, slots 42 to 47), one piece per cell.
// Shore on the left; digits are debris 2300 to 2309.
static const char *const debris[] = {
    ".........", ".6..57.1.", "34.76..2.", ".67....3.", ".5.......",
    ".....5...", "3........", ".4.....40", ".........",
    ".3.......", "0837.615.", ".64..14..", "7........", ".........",
    "3....4...", ".2.......", "5.5......", "......90.",
    "......0..", ".3674.23.", "89.......", "4......0.", ".67......",
    "..5....5.", ".........", "34..1.15.", ".........",
    ".........", "7.759..0.", ".6....50.", "......4..", ".11....5.",
    "3........", "..34...4.", ".238.6...", ".........",
    "......0..", ".3674.23.", "89.......", "4......0.", ".67......",
    "..5....5.", ".........", "34..1.15.", ".........",
    "...3.....", ".6.18..2.", ".6...394.", "0.3...5..", ".7....0..",
    ".........", "15..7....", ".44....5.", "........."
};

// The rules bring the ten pieces into the catalog. Until then ten kinds that
// never stand in these towns lend them their slots. Sizes come from the supplied
// meshes: .13 units per texel, at the 2.75 pixels per unit of our buildings.
static const struct { Kind kind; float width, anchor; int w, h; } pieces[] = {
    {TICKI_SIGN,25,.85f,70,79}, {CHUMINATOR,36,.66f,101,85}, {WORKSHOP,29,.86f,80,107},
    {LIFEGUARD_TOWER,42,.76f,118,124}, {MUSSEL_SIGN,42,.76f,118,122}, {MERMAID_STATUE,52,.68f,145,121},
    {BARNACLE_STATUE,66,.73f,183,167}, {JUKEBOX,48,.80f,133,153}, {GLOVE_BALLOON,65,.79f,180,220},
    {DUTCHMAN_STATUE,61,.84f,170,260}
};
enum { PIECES = sizeof pieces/sizeof *pieces };
static Definition shelf[KIND_COUNT];

bool strip_placed(const City *city, int *column, unsigned *owned)
{
    (void)city;
    *column = rules.column;
    *owned = rules.owned;
    return rules.there;
}

int strip_debris(const City *city, Cell cell)
{
    (void)city;
    int a = cell.y+DAY_EDGE, d = cell.x-rules.column*DAY_EDGE;
    CHECK(rules.there && a >= 0 && a < STRIP_LONG && d >= 0 && d < STRIP_DEEP);
    if (rules.bare || rules.cleared >> a/DAY_EDGE & 1 || debris[a][d] == '.') return -1;
    return pieces[debris[a][d]-'0'].kind;
}

#include "render/projection.c" // For a view just wider than the game's.

// Only the sand's ripples are drawn in these two strengths. Checking them takes
// longer with a strip than without, so frame times leave it out.
static bool rippling, timed;
static int ripples;
static void sand_vertex(float x, float y);
static void sand_color(unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    rippling = !timed && (a == 115 || a == 60);
    rlColor4ub(r,g,b,a);
}

#define catalog shelf
#define rlColor4ub sand_color
#define rlVertex2f sand_vertex
#include "render/landscape.c"
#undef catalog
#undef rlColor4ub
#undef rlVertex2f

// Every batch the strip starts.
static int batches;
static void count_batch(int mode) { ++batches; rlBegin(mode); }
#define rlBegin count_batch
#include "render/boardwalk.c"
#undef rlBegin

/* ---- a town to stand it in ------------------------------------------------- */

enum { MIDDAY = 300*SIM_HZ, DUSK = DAYLIGHT_TICKS, NIGHT = 750*SIM_HZ, DAWN = SKY_TICKS };

static Game game;
static Art art;

static int free_lot(const FirstDay *day, int kind)
{
    for (int i = 0; i < LOT_COUNT; ++i)
        if (lot_kinds[i] == kind && !day_placed(day,i)) return i;
    return -1;
}

static void decorate(int kind, int x, int y)
{
    Cell c = {x,y};
    CHECK(game.town.count < MAX_OBJECTS && town_at(&game.town,footprints,c) < 0 && !city_at(game.city,c));
    game.town.flipped[game.town.count] = false;
    game.town.objects[game.town.count++] = (Object){kind,x,y};
}

// The Sandbox starter streets as a fully bought Story town, with the main
// streets carried on to the shore.
static void stage(unsigned owned)
{
    if (game.city) city_free(game.city);
    game_init(&game);
    static Town plan, starter;
    plan = game.town;
    for (int i = 0; i < TOWN_SIZE; ++i) plan.paths[21][i] |= i > 31, plan.paths[i][20] = true;

    FirstDay *day = &game.day;
    day_init(day);
    CHECK(day_town(day,&starter));
    game.mode = STORY;
    game.sky_ticks = MIDDAY;
    game.walk_seed = 1357;
    game.bubbles = false;
    day->sectors = 0xffff;
    int plot = 3, lights = 0, extras = 0;
    static Object extra[MAX_OBJECTS];
    for (int i = 0; i < plan.count; ++i) {
        Object o = plan.objects[i];
        Cell at = {o.x,o.y};
        int lot = free_lot(day,o.kind);
        if (o.kind == KRUSTY_KRAB) day->opening[0] = at;
        else if (o.kind == CONE_HOME) day->opening[1] = at;
        else if (o.kind == SEED_SHOP) day->opening[2] = at;
        else if (o.kind == GARDEN) { if (plot < DAY_OPENING) day->opening[plot++] = at; }
        else if (light_type(o.kind) >= 0) day->lights[lights++] = o;
        else if (lot >= 0) day->lots[lot] = at;
        else extra[extras++] = o;
    }
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (plan.paths[y][x] != starter.paths[y][x]) {
                int bit = y*TOWN_SIZE+x;
                day->paving[bit/8] ^= (unsigned char)(1u << bit%8);
            }
    CHECK(day_town(day,&game.town));

    rules.there = true;
    rules.bare = false;
    rules.column = TOWN_SIZE/DAY_EDGE;
    rules.owned = owned;
    rules.cleared = 0;
    // An import checks that every lot was earned. Adopt an empty town with the
    // same land and then lay out the stage.
    static FirstDay staged, empty;
    staged = *day;
    day_init(&empty);
    empty.sectors = 0xffff;
    City *city = game.city = city_import(&empty,11);
    CHECK(city && city_attach(city,day));
    *day = staged;
    story_neighbors(&game);
    for (int i = 0; i < extras; ++i) decorate(extra[i].kind,extra[i].x,extra[i].y);
}

// Give the City all six parcels, so that something can stand on them. The
// renderer keeps asking rules.owned.
static void settle(void)
{
    static const int order[STRIP_SECTIONS] = {1,2,3,4,0,5}; // Each touches owned land.
    for (int i = 0; i < STRIP_SECTIONS; ++i) {
        CHECK(city_extend(game.city,(Cell){rules.column,order[i]-1}));
        CityParcel *parcel = &game.city->parcels[game.city->count-1];
        memset(parcel->roots,0,sizeof parcel->roots);
        ++game.day.outer_parcels;
        game.day.signed_layout = true;
    }
}

static Cell deck(int a, int d) { return (Cell){rules.column*DAY_EDGE+d,STRIP_TOP+a}; }

static void stage_shop(Station station, int number, int a, int d)
{
    City *city = game.city;
    int kind = chain_kind(station);
    Footprint f = footprints[kind];
    CityBranch b = {.id=city->next_id,.station=station,.number=number,.at=deck(a,d),.slots=branch_slots(station)};
    CHECK(city_dynamic_site(city,&game.town,b.at,f,0,false) == PLACE_OK);
    for (int i = 0; i < BRANCH_JOB_COUNT; ++i) b.jobs[i].food = -1;
    CHECK(city->branches = realloc(city->branches,++city->branch_count*sizeof b));
    city->branches[city->branch_count-1] = b;
    city->branch_capacity = city->branch_count;
    city->next_id = b.id+1;
    city_occupy(city,(Object){kind,b.at.x,b.at.y},f,b.id);
}

// The household's fish strolls from one deck cell to the next.
static void stage_home(int a, int d, int fish_a, int fish_d, bool left)
{
    City *city = game.city;
    size_t n = city->home_count;
    CityHome h = {.id=city->next_id,.fish=city->next_id+1,.at=deck(a,d),.rent=HOUSE_RENT,
                  .appearance=27+31*(uint32_t)n,.random=1,.name=(int)n,.favorite=BURGER,.phase=HOUSE_STROLL,
                  .look=city_next_fish_look(city),.left=left};
    CHECK(city_dynamic_site(city,&game.town,h.at,footprints[CIVILIAN_HOME],0,false) == PLACE_OK);
    h.cell = deck(fish_a,fish_d);
    h.next = deck(fish_a+(left ? 1 : -1),fish_d);
    h.elapsed = (int)(n*7%HOUSE_STEP);
    CHECK(city->homes = realloc(city->homes,(n+1)*sizeof h));
    city->homes[n] = h;
    city->home_count = city->home_capacity = n+1;
    city->next_id = h.fish+1;
    city_house_occupy(city,h.at,h.id);
}

static void visitor(int who, int a, int d)
{
    Cell c = deck(a,d);
    game.neighbors[who] = c;
    game.walkers[who].cell = c;
    game.walkers[who].position = (Vector2){c.x,c.y};
}

// Sections 2 to 4, with the shops backing onto the town and a promenade along
// the water. The street arrives at cell 30, so leave the planks open there.
enum { FURNISHED = 0x1c };
static void furnish(void)
{
    settle();
    rules.cleared = FURNISHED;
    stage_home(18,2,19,5,true);
    stage_shop(GRILL,2,21,1);
    stage_home(27,2,30,4,false);
    stage_shop(SHAKE_BAR,2,35,1);
    stage_home(39,2,38,4,true);
    stage_shop(FREEZER,2,42,2);
    const struct { int kind, a; } fittings[] = {
        {STREET_LIGHT,19}, {BENCH,22}, {STREET_LIGHT,25}, {TWIN_LIGHT,31}, {BENCH,35},
        {STREET_LIGHT,37}, {BEACH_UMBRELLA,40}, {STREET_LIGHT,44}
    };
    for (size_t i = 0; i < sizeof fittings/sizeof *fittings; ++i) {
        Cell c = deck(fittings[i].a,7);
        decorate(fittings[i].kind,c.x,c.y);
    }
    visitor(SPONGEBOB,28,6);
    visitor(PATRICK,33,5);
    visitor(LARRY,30,-7);
    game.clock.ticks = 36; // Patrick dances while idle. Catch him with a foot on the planks.
    CHECK(art_sync_civilians(&art,game.city,false));
}

/* ---- checks without a window ------------------------------------------------ */

static void states(void)
{
    stage(5);
    Strip strip = boardwalk_state(&game);
    CHECK(strip.left == TOWN_SIZE && strip.reach == STRIP_DEEP+STRIP_BANK && strip.owned == 5);
    game.mode = SANDBOX;
    CHECK(!boardwalk_state(&game).reach);
    game.mode = STORY;
    City *city = game.city;
    game.city = NULL;
    CHECK(!boardwalk_state(&game).reach);
    game.city = city;
    rules.there = false;
    CHECK(!boardwalk_state(&game).reach);
    rules.there = true;

    static const int columns[] = {4,200000,(INT_MAX-600)/DAY_EDGE};
    for (int i = 0; i < 3; ++i) {
        rules.column = columns[i];
        strip = boardwalk_state(&game);
        const int x = columns[i]*DAY_EDGE;
        const struct { Cell c; bool near, deck; } cells[] = {
            {{x-1,0},false,false}, {{x,-9},true,true}, {{x+8,44},true,true}, {{x+9,0},true,false},
            {{x+11,0},true,false}, {{x+12,0},false,false}, {{x,-11},true,false}, {{x,-12},false,false},
            {{x+8,47},true,false}, {{x+8,48},false,false}, {{INT_MIN,0},false,false}, {{INT_MAX,0},false,false},
            {{x,INT_MIN},false,false}, {{x,INT_MAX},false,false}
        };
        for (size_t j = 0; j < sizeof cells/sizeof *cells; ++j) {
            CHECK(boardwalk_near(&strip,cells[j].c) == cells[j].near);
            CHECK(boardwalk_deck(&strip,cells[j].c) == cells[j].deck);
            CHECK(!boardwalk_near(&(Strip){0},cells[j].c));
        }
        for (int s = 0; s < STRIP_SECTIONS; ++s)
            for (int a = 0; a < DAY_EDGE; ++a)
                CHECK(boardwalk_owned(&strip,(Cell){x,STRIP_TOP+s*DAY_EDGE+a}) == (s == 0 || s == 2));
    }
}

// Full, opaque sprites are enough to tell which piece answers a click.
static void flat_art(void)
{
    static Color solid = {255,255,255,255};
    for (int k = 0; k < KIND_COUNT; ++k) {
        art.objects[k] = (Texture2D){.id=k+1,.width=40,.height=40};
        art.masks[k] = art.rear_masks[k] = (Image){&solid,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    }
}

static int rooted(Cell c, SceneryHit found[2])
{
    Strip strip = boardwalk_state(&game);
    return cluster(&game,&art,&strip,c,found,true);
}

static bool same_piece(SceneryHit a, SceneryHit b)
{
    return a.cell.x == b.cell.x && a.cell.y == b.cell.y && a.part == b.part && a.kind == b.kind &&
           a.mirror == b.mirror && !memcmp(&a.box,&b.box,sizeof a.box);
}

// Nothing grows on planks, in the water or on its bank. Everything else stays.
static void plants(void)
{
    int gone = 0, kept = 0;
    for (int y = -30; y < 70; ++y)
        for (int x = -30; x < 80; ++x) {
            SceneryHit with[2], without[2];
            Cell c = {x,y};
            Strip strip = boardwalk_state(&game);
            int n = rooted(c,with);
            rules.there = false;
            int before = rooted(c,without);
            rules.there = true;
            if (boardwalk_deck(&strip,c)) {
                CHECK(n == (debris[y-STRIP_TOP][x-strip.left] != '.'));
            } else if (boardwalk_near(&strip,c)) {
                CHECK(!n);
                gone += before;
            } else {
                CHECK(n == before);
                for (int i = 0; i < n; ++i) CHECK(same_piece(with[i],without[i]));
                kept += n;
            }
        }
    CHECK(gone > 10 && kept > 1000);
}

static void clicks(void)
{
    int locked = 0, open = 0;
    for (int a = 0; a < STRIP_LONG; ++a)
        for (int d = 0; d < STRIP_DEEP; ++d) {
            if (debris[a][d] == '.') continue;
            Cell c = deck(a,d);
            for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
                game.camera = (TownCamera){project(c.x,c.y),zoom};
                SceneryHit piece[2], hit;
                CHECK(rooted(c,piece) == 1 && !piece->part && !piece->mirror);
                const float z = zoom_scale(zoom);
                const Rectangle b = piece->box;
                CHECK(fabsf(b.width-shelf[piece->kind].width*z) < .001f && fabsf(b.height-b.width) < .001f);
                CHECK(fabsf(b.x+b.width/2-VIEW_W/2) < .001f);
                CHECK(fabsf(b.y+b.height*shelf[piece->kind].anchor-VIEW_H/2) < .001f);
                bool owned = rules.owned >> a/DAY_EDGE & 1;
                CHECK(scenery_piece(&game,&art,c,0,&hit) == owned);
                // Pieces of the next section can stand in front near its border.
                if (a%DAY_EDGE > 4) continue;
                Vector2 point = {VIEW_W/2,VIEW_H/2};
                CHECK(pick_scenery(&game,&art,point,&hit) == owned);
                CHECK(!owned || boardwalk_deck(&(Strip){TOWN_SIZE,12,rules.owned},hit.cell));
                owned ? ++open : ++locked;
            }
        }
    CHECK(locked > 100 && open > 100);
}

// A crate in front of a shop never covers its floor, like the plants elsewhere.
static void beside_a_roof(void)
{
    Cell root = {0}, behind = {0};
    for (int a = STRIP_LONG-1; a > 0; --a)
        for (int d = 1; d < STRIP_DEEP; ++d)
            if (rules.owned >> a/DAY_EDGE & 1 && debris[a][d] == '9' && debris[a-1][d-1] == '.')
                root = deck(a,d), behind = deck(a-1,d-1);
    CHECK(root.x);
    settle();
    game.camera = (TownCamera){project(root.x,root.y),ZOOM_HOME};
    SceneryHit piece[2];
    CHECK(rooted(root,piece) == 1 && piece->box.height > 60);
    Vector2 foot = {VIEW_W/2,VIEW_H/2-4}, top = {VIEW_W/2,VIEW_H/2-24};
    CHECK(pick_scenery(&game,&art,foot,NULL) && pick_scenery(&game,&art,top,NULL));
    CityId id = city_add(game.city,(CityRecord){.type=CITY_BUILDING,
        .building={.object={BENCH,behind.x,behind.y},.placement=CITY_PLACED}});
    CHECK(id && pick_scenery(&game,&art,foot,NULL) && !pick_scenery(&game,&art,top,NULL));
    CHECK(city_remove(game.city,id));
}

// Foam stays on the wet sand, moves slowly and meets itself after an hour.
static void tides(void)
{
    const float wet = bank[WET].at, step = 1.f/SIM_HZ;
    float low = 1, high = -1, fastest = 0;
    for (int i = 0; i <= OUTLINE; i += 5) {
        CHECK(fabsf(swash(i,0)-swash(i,3600)) < .001f);
        for (float t = 0; t < 120; t += step) {
            float at = swash(i,t);
            low = fminf(low,at);
            high = fmaxf(high,at);
            fastest = fmaxf(fastest,fabsf(swash(i,t+step)-at));
        }
    }
    CHECK(fabsf(swash(0,17)-swash(OUTLINE,17)) < .001f);
    // One cell across the bank is 29 pixels at 100%.
    CHECK(high+bank[WET-1].at < wet-.01f && low > -.12f && high-low > .1f);
    CHECK(fastest*29*zoom_scale(ZOOM_MAX) < .25f);
}

// Noon keeps the supplied colors.
static void dims(void)
{
    for (int t = 0; t <= SKY_TICKS; ++t) CHECK(boardwalk_dim(t).a == 255);
    Color noon = boardwalk_dim(MIDDAY), night = boardwalk_dim(NIGHT);
    CHECK(noon.r == 255 && noon.g == 255 && noon.b == 255 && night.r < 200 && night.g < 200 && night.b < 220);
}

/* ---- checks in a hidden window ------------------------------------------------ */

static void look(float a, float d, int zoom)
{
    // Whole cells far out: a float camera cannot hold more.
    game.camera = (TownCamera){project((float)rules.column*DAY_EDGE-.5f+d,STRIP_TOP-.5f+a),zoom};
}

static Image taken(void)
{
    rlDrawRenderBatchActive();
    Image image = LoadImageFromScreen();
    CHECK(image.width == GetRenderWidth() && image.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    EndDrawing();
    return image;
}

static void draw_strip(void)
{
    draw_boardwalk(boardwalk_state(&game),game.camera,&game.clock,game.sky_ticks,&art);
}

static void draw_ground(void)
{
    draw_landscape(&game,&art);
    draw_strip();
}

static void draw_world(void)
{
    draw_ground();
    draw_scenery(&game,&art);
    draw_town(&game,&art);
}

static Image shot(void (*draw)(void), Color back)
{
    if (draw == draw_world) pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(back);
    draw();
    return taken();
}

static void strip_point(double x, double y, float *a, float *d)
{
    float z = zoom_scale(game.camera.zoom);
    double sx = (x-VIEW_W/2)/z+game.camera.center.x, sy = (y-VIEW_H/2)/z+game.camera.center.y;
    double gx = (sy/16+sx/32)/2, gy = (sy/16-sx/32)/2;
    *a = (float)(gy-STRIP_TOP+.5);
    *d = (float)(gx-(double)rules.column*DAY_EDGE+.5);
}

static void strip_at(int x, int y, float *a, float *d) { strip_point(x+.5,y+.5,a,d); }

static Cell strip_cell(float a, float d)
{
    return (Cell){rules.column*DAY_EDGE+(int)floorf(d),STRIP_TOP+(int)floorf(a)};
}

// No ripple anywhere on the planks, in the water or on its bank.
static void sand_vertex(float x, float y)
{
    if (rippling) {
        float a, d;
        Strip strip = boardwalk_state(&game);
        strip_point(x,y,&a,&d);
        CHECK(!boardwalk_near(&strip,strip_cell(a,d)));
        ++ripples;
    }
    rlVertex2f(x,y);
}

static bool magenta(Color c) { return c.r > c.g+60 && c.b > c.g+60; }

// The supplied tiles alone.
static void draw_tiles(void)
{
    Strip strip = boardwalk_state(&game);
    Sight s;
    if (!in_sight(strip.left,game.camera,&s)) return;
    if (!shape.ready || shape.left != strip.left) build(strip.left);
    for (int i = 0; i < shape.above; ++i)
        if (shape.runs[i].tile != PAINT) draw_runs(&s,&art,i,i+1,strip.owned,WHITE);
}

// Magenta left between the shore and the outer edge is a gap, and so is any at
// all once the sand is there. The outer tiles hold a little water of their own
// that must stay behind the beams. Fractional pans move the joins across the pixels.
static void gaps(void)
{
    int looked = 0;
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom)
        for (int k = 0; k < 24; ++k) {
            look(k%8*STRIP_LONG/7.f,k%3*STRIP_DEEP/2.f,zoom);
            game.camera.center.x += k*.37f;
            game.camera.center.y += k*.61f;
            for (int sand = 0; sand < 2; ++sand) {
                Image image = shot(sand ? draw_ground : draw_tiles,MAGENTA);
                const Color *pixels = image.data;
                const float m = .06f/zoom_scale(zoom);
                for (int y = 0; y < VIEW_H; ++y)
                    for (int x = 0; x < VIEW_W; ++x) {
                        float a, d;
                        strip_at(x,y,&a,&d);
                        bool deck = a >= m && a <= STRIP_LONG+1-m && d >= m && d <= BEAMS-m;
                        // Beyond the sand, up to the lip of the beams. Their far tip is cut short.
                        bool wood = deck && d > .3f && a <= STRIP_LONG+.2f-m && d <= (a < 1 ? BEAMS-1 : BEAMS-.8f)-m;
                        if (!sand && !deck) continue;
                        ++looked;
                        Color c = pixels[y*VIEW_W+x];
                        if (!magenta(c) && !(wood && c.g > c.r+40)) continue;
                        fprintf(stderr,"gap at zoom %d, %.2f along, %.2f out (%s)\n",zoom,a,d,sand ? "ground" : "tiles");
                        CHECK(0 && "Expected closed ground");
                    }
                UnloadImage(image);
            }
        }
    CHECK(looked > 50000000);
}

static int median(const int *count)
{
    int total = 0, seen = 0, i = 0;
    for (int j = 0; j < 256; ++j) total += count[j];
    CHECK(total > 200);
    while (i < 255 && (seen += count[i]) <= total/2) ++i;
    return i;
}

// The town's sand against the sand drawn into the shore tiles, on owned planks by
// day and on locked ones at night, when only the planks are dimmed.
static void shore_step(void)
{
    static const struct { int from, to, ticks; } shores[] = {{19,43,MIDDAY},{10,17,NIGHT}};
    static int count[2][3][256];
    for (int i = 0; i < 2; ++i) {
        look((shores[i].from+shores[i].to)/2.f,0,ZOOM_MAX);
        game.sky_ticks = shores[i].ticks;
        Image image = shot(draw_ground,BLACK);
        const Color *pixels = image.data;
        memset(count,0,sizeof count);
        for (int y = 0; y < VIEW_H; ++y)
            for (int x = 0; x < VIEW_W; ++x) {
                float a, d;
                strip_at(x,y,&a,&d);
                int tile = d > .01f && d < .045f;
                if (a < shores[i].from || a > shores[i].to || (!tile && (d < -.12f || d > -.04f))) continue;
                Color c = pixels[y*VIEW_W+x];
                ++count[tile][0][c.r];
                ++count[tile][1][c.g];
                ++count[tile][2][c.b];
            }
        UnloadImage(image);
        for (int j = 0; j < 3; ++j) CHECK(abs(median(count[0][j])-median(count[1][j])) <= 3);
    }
    game.sky_ticks = MIDDAY;
}

typedef struct { int most; long over; } Difference;
static Difference compare(Image p, Image q, int allowed)
{
    Difference found = {0};
    const Color *a = p.data, *b = q.data;
    for (int i = 0; i < p.width*p.height; ++i) {
        int step = abs(a[i].r-b[i].r);
        step = abs(a[i].g-b[i].g) > step ? abs(a[i].g-b[i].g) : step;
        step = abs(a[i].b-b[i].b) > step ? abs(a[i].b-b[i].b) : step;
        if (step > found.most) found.most = step;
        found.over += step > allowed;
    }
    return found;
}

// The light bands nearly repeat after 71000 columns (the periods are multiples
// of pi), which leaves nothing but the geometry to compare.
static void far_out(void)
{
    static const struct { int column, allowed; } far[] = {{213004,3},{200000,40}};
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom)
        for (int k = 0; k < 6; ++k) {
            const float a = 4.5f+k*9, d = k%3*4+.5f;
            rules.column = TOWN_SIZE/DAY_EDGE;
            look(a,d,zoom);
            Image near = shot(draw_strip,DARKGRAY);
            for (int i = 0; i < 2; ++i) {
                rules.column = far[i].column;
                look(a,d,zoom);
                Image image = shot(draw_strip,DARKGRAY);
                // A few pixels sit exactly on a sample edge and may round either way.
                CHECK(compare(near,image,far[i].allowed).over <= 10);
                UnloadImage(image);
            }
            UnloadImage(near);
        }
    rules.column = TOWN_SIZE/DAY_EDGE;
}

static void set_clock(double seconds)
{
    double ticks = seconds*SIM_HZ;
    game.clock.ticks = (unsigned long long)ticks;
    game.clock.remainder = ticks-(double)game.clock.ticks;
}

static void moving_water(void)
{
    Strip strip = boardwalk_state(&game);
    look(50,8.5f,ZOOM_MAX);
    set_clock(100);
    Image first = shot(draw_ground,BLACK), again = shot(draw_ground,BLACK);
    CHECK(!compare(first,again,0).most);
    UnloadImage(again);
    set_clock(102);
    Image later = shot(draw_ground,BLACK);
    CHECK(compare(first,later,24).over > 2000);
    // Only the water moves: no plank, beam or grain of sand.
    const Color *p = first.data, *q = later.data;
    for (int i = 0; i < VIEW_W*VIEW_H; ++i) {
        if (!memcmp(&p[i],&q[i],sizeof *p)) continue;
        float a, d;
        strip_at(i%VIEW_W,i/VIEW_W,&a,&d);
        CHECK(boardwalk_near(&strip,strip_cell(a,d)));
        CHECK(a < 0 || a > STRIP_LONG+1 || d > BEAMS || d < .5f);
    }
    UnloadImage(first);
    UnloadImage(later);

    // The clock's hour ends between two ticks. That step is like any other.
    int usual = 0;
    for (int i = 0; i < 3; ++i) {
        const double from[] = {1000,2345,3600-1./SIM_HZ};
        set_clock(from[i]);
        first = shot(draw_strip,BLACK);
        ++game.clock.ticks;
        later = shot(draw_strip,BLACK);
        int most = compare(first,later,0).most;
        if (i < 2) usual = most > usual ? most : usual;
        else {
            CHECK(game.clock.ticks == SIM_HZ*3600 && most <= usual+8);
            set_clock(0);
            again = shot(draw_strip,BLACK);
            CHECK(!compare(later,again,0).most);
            UnloadImage(again);
        }
        UnloadImage(first);
        UnloadImage(later);
    }
    game.clock = (SimClock){0};
}

// Average brightness of the planks a few cells either side of a section border.
static float planks(Image image, int border, bool south)
{
    double sum = 0;
    long n = 0;
    const Color *pixels = image.data;
    for (int y = 0; y < VIEW_H; ++y)
        for (int x = 0; x < VIEW_W; ++x) {
            float a, d;
            strip_at(x,y,&a,&d);
            a = south ? a-border : border-a;
            if (a < .2f || a > 4 || d < 1 || d > 8.5f) continue;
            Color c = pixels[y*VIEW_W+x];
            sum += .299*c.r+.587*c.g+.114*c.b;
            ++n;
        }
    CHECK(n > 1000);
    return (float)(sum/n);
}

typedef struct { float owned, locked; } Pair;
static Pair brightness(int ticks, int zoom, bool bare)
{
    enum { BORDER = 45 }; // Section 4 is owned here and section 5 is not.
    rules.bare = bare;
    look(BORDER,4.5f,zoom);
    game.sky_ticks = ticks;
    Image image = shot(draw_world,BLACK);
    Pair p = {planks(image,BORDER,false),planks(image,BORDER,true)};
    UnloadImage(image);
    rules.bare = false;
    return p;
}

static void locked_sections(bool print)
{
    static const struct { const char *name; int ticks; } skies[] = {
        {"day",MIDDAY}, {"dusk",DUSK}, {"night",NIGHT}, {"dawn",DAWN}
    };
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_HOME; zoom += ZOOM_HOME)
        for (int i = 0; i < 4; ++i)
            for (int bare = 1; bare >= 0; --bare) {
                Pair p = brightness(skies[i].ticks,zoom,bare);
                if (print) printf("%3.0f%% %-5s %-12s  owned %5.1f  locked %5.1f  difference %4.1f  ratio %.2f\n",
                                  100*zoom_scale(zoom),skies[i].name,bare ? "planks" : "with clutter",
                                  p.owned,p.locked,p.owned-p.locked,p.locked/p.owned);
                else if (bare) CHECK(p.owned-p.locked > 18 && p.locked < .8f*p.owned);
                else CHECK(p.owned-p.locked > 14 && p.locked < .86f*p.owned);
            }
    game.sky_ticks = MIDDAY;
}

// The strip changes its own cells and the pale rim beside them, nothing else.
static void surroundings(void)
{
    long rims = 0;
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom)
        for (int k = 0; k < 5; ++k) {
            look(k*13.5f,k%2*STRIP_DEEP,zoom);
            Image with = shot(draw_ground,BLACK);
            rules.there = false;
            Image without = shot(draw_ground,BLACK);
            rules.there = true;
            Strip strip = boardwalk_state(&game);
            const Color *p = with.data, *q = without.data;
            long changed = 0;
            for (int i = 0; i < VIEW_W*VIEW_H; ++i) {
                if (!memcmp(&p[i],&q[i],sizeof *p)) continue;
                ++changed;
                float a, d;
                strip_at(i%VIEW_W,i/VIEW_W,&a,&d);
                bool rim = d > -1.06f && d < 0 && a > -2 && a < STRIP_LONG+3; // One cell and a pixel.
                CHECK(boardwalk_near(&strip,strip_cell(a,d)) || rim);
                // Wild sand, clear of the bank and of the planks' own edge.
                rims += rim && d < -.08f && ((a > 1 && a < 8) || (a > 46 && a < 53));
            }
            CHECK(changed > 10000);
            UnloadImage(with);
            UnloadImage(without);
        }
    CHECK(rims > 1000 && ripples > 10000);
}

static void nothing_to_draw(void)
{
    // Sandbox, with a City still at hand.
    look(27,4.5f,ZOOM_MIN);
    batches = 0;
    game.mode = SANDBOX;
    Image with = shot(draw_ground,BLACK);
    rules.there = false;
    Image without = shot(draw_ground,BLACK);
    CHECK(!batches && !compare(with,without,0).most);
    UnloadImage(with);
    UnloadImage(without);
    rules.there = true;
    game.mode = STORY;

    // Out of view it costs nothing, not even the geometry of a new column.
    static const Vector2 away[] = {{27,-40},{27,50},{-60,4},{120,4},{-20,30},{80,-25}};
    shape.ready = false;
    for (size_t i = 0; i < sizeof away/sizeof *away; ++i) {
        look(away[i].x,away[i].y,ZOOM_HOME);
        UnloadImage(shot(draw_strip,BLACK));
        CHECK(!batches && !shape.ready);
    }
    look(27,4.5f,ZOOM_HOME);
    UnloadImage(shot(draw_strip,BLACK));
    CHECK(batches > 5 && shape.ready && shape.left == TOWN_SIZE);
    CHECK(shape.quad_count <= QUADS && shape.run_count <= RUNS);
    shape.ready = false;
}

/* ---- pictures and timings ------------------------------------------------------ */

static void load_clutter(bool supplied)
{
    for (int i = 0; i < PIECES; ++i) {
        Kind k = pieces[i].kind;
        Image image = supplied ?
            LoadImage(TextFormat("%s/shared/frames/debrisdeco/valentines_debris%02d.png",TOWN_LIBRARY,i+1)) :
            GenImageColor(pieces[i].w,pieces[i].h,(Color){135,95,60,255});
        CHECK(IsImageValid(image) && image.width == pieces[i].w && image.height == pieces[i].h);
        ImageFormat(&image,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        UnloadTexture(art.objects[k]);
        UnloadImage(art.masks[k]);
        art.masks[k] = image;
        art.objects[k] = LoadTextureFromImage(image);
        GenTextureMipmaps(&art.objects[k]);
        SetTextureFilter(art.objects[k],TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(art.objects[k],TEXTURE_WRAP_CLAMP);
        rlTextureParameters(art.objects[k].id,RL_TEXTURE_MIPMAP_BIAS_RATIO,-50);
    }
}

static void keep(Image image, const char *folder, const char *name)
{
    CHECK(ExportImage(image,TextFormat("%s/%s.png",folder,name)));
    UnloadImage(image);
}

// shrink < 1 shows a little more than the widest zoom of the game.
static Image picture(float a, float d, int zoom, float shrink, int ticks)
{
    look(a,d,zoom);
    game.sky_ticks = ticks;
    float w = VIEW_W/shrink, h = VIEW_H/shrink;
    visible = (Rectangle){(VIEW_W-w)/2,(VIEW_H-h)/2,w,h};
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    BeginMode2D((Camera2D){.offset={-visible.x*shrink,-visible.y*shrink},.zoom=shrink});
    draw_world();
    EndMode2D();
    Image image = taken();
    viewport_fit(VIEW_W,VIEW_H);
    return image;
}

static void pictures(const char *folder)
{
    stage(0);
    keep(picture(27.5f,4.8f,ZOOM_MIN,.9f,MIDDAY),folder,"1-whole-locked");
    stage(FURNISHED);
    furnish();
    keep(picture(27.5f,4.8f,ZOOM_MIN,.9f,MIDDAY),folder,"2-whole-furnished-day");
    keep(picture(27.5f,4.8f,ZOOM_MIN,.9f,NIGHT),folder,"3-whole-furnished-night");
    keep(picture(45,5,ZOOM_HOME,1,MIDDAY),folder,"4-border-day");
    keep(picture(45,5,ZOOM_HOME,1,NIGHT),folder,"5-border-night");
    keep(picture(1.6f,8.6f,ZOOM_MAX,1,MIDDAY),folder,"6-corner-north");
    keep(picture(53.4f,6,ZOOM_MAX,1,MIDDAY),folder,"7-corner-south");

    // Four moments of one stretch of shore, a second and a half apart.
    Image sheet = GenImageColor(VIEW_W,VIEW_H,(Color){10,52,72,255});
    for (int i = 0; i < 4; ++i) {
        set_clock(100+1.5*i);
        Image image = picture(51,9,ZOOM_MAX,1,MIDDAY);
        ImageDrawImageRec(&sheet,image,(Rectangle){322,182,636,356},(Vector2){2+640*(i%2),2+360*(i/2)},WHITE);
        UnloadImage(image);
    }
    keep(sheet,folder,"8-water");
}

static void clip(const char *folder)
{
    stage(FURNISHED);
    furnish();
    for (int i = 0; i < 250; ++i) {
        set_clock(100+i/25.);
        char name[8];
        snprintf(name,sizeof name,"%03d",i);
        keep(picture(47,8,ZOOM_HOME+1,1,MIDDAY),folder,name);
    }
}

static int compare_times(const void *p, const void *q)
{
    double x = *(const double *)p, y = *(const double *)q;
    return (x > y)-(x < y);
}

// Reading one pixel back waits for the GPU, so this is the cost of the whole frame.
static void timings(int width, int height)
{
    enum { WARM = 20, FRAMES = 600 }; // Of each kind, taken in turns.
    static double ms[2][FRAMES];
    static const struct { const char *name; float a, d; int zoom; } views[] = {
        {"minimum zoom",27,4.5f,ZOOM_MIN}, {"100%",31,4.5f,ZOOM_HOME}, {"out of view",27,-60,ZOOM_HOME}
    };
    stage(FURNISHED);
    furnish();
    game.sky_ticks = MIDDAY;
    const Viewport view = viewport_fit(width,height);
    timed = true;
    for (int v = 0; v < 3; ++v) {
        look(views[v].a,views[v].d,views[v].zoom);
        for (int i = 0; i < 2*(WARM+FRAMES); ++i) {
            // Every other frame is a little slower by itself, so every other pair swaps.
            const bool with = (i ^ i/2) & 1;
            rules.there = with;
            ++game.clock.ticks;
            pose_actors(&game,&art);
            double from = GetTime();
            BeginDrawing();
            ClearBackground(BLACK);
            BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
            draw_world();
            EndMode2D();
            rlDrawRenderBatchActive();
            free(rlReadScreenPixels(1,1));
            if (i >= 2*WARM) ms[with][i/2-WARM] = 1000*(GetTime()-from);
            EndDrawing();
        }
        rules.there = true;
        CHECK(GetRenderWidth() == width && GetRenderHeight() == height);
        for (int i = 0; i < 2; ++i) qsort(ms[i],FRAMES,sizeof ms[i][0],compare_times);
        printf("%4dx%-4d  %-12s  without %.3f ms, with %.3f ms, extra %+.3f ms (medians); 95th %.3f, %.3f\n",
               width,height,views[v].name,ms[0][FRAMES/2],ms[1][FRAMES/2],ms[1][FRAMES/2]-ms[0][FRAMES/2],
               ms[0][FRAMES*95/100],ms[1][FRAMES*95/100]);
    }
    // The strip's own calls, without the GPU.
    enum { CALLS = 2000 };
    for (int v = 0; v < 3; ++v) {
        look(views[v].a,views[v].d,views[v].zoom);
        double spent = 0;
        for (int i = 0; i < CALLS; ++i) {
            BeginDrawing();
            double from = GetTime();
            draw_strip();
            spent += GetTime()-from;
            EndDrawing();
        }
        printf("%4dx%-4d  %-12s  draw_boardwalk takes %.1f us of CPU time\n",width,height,views[v].name,1e6*spent/CALLS);
    }
    double from = GetTime();
    for (int i = 0; i < 100; ++i) build(TOWN_SIZE);
    printf("Geometry of a new column: %.2f ms, once\n",10*(GetTime()-from));
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    memcpy(shelf,catalog,sizeof shelf);
    for (int i = 0; i < PIECES; ++i) {
        shelf[pieces[i].kind].width = pieces[i].width;
        shelf[pieces[i].kind].anchor = pieces[i].anchor;
    }
    const char *mode = argc > 1 ? argv[1] : "";
    const bool measure = argc == 2 && !strcmp(mode,"--measure"), time = argc == 4 && !strcmp(mode,"--time");
    const bool review = argc == 3 && !strcmp(mode,"--pictures"), film = argc == 3 && !strcmp(mode,"--clip");
    CHECK(argc == 1 || measure || time || review || film);
    if (argc == 1) {
        viewport_fit(VIEW_W,VIEW_H);
        states();
        stage(0x2a);
        flat_art();
        plants();
        clicks();
        beside_a_roof();
        tides();
        dims();
    }

    const int width = time ? atoi(argv[2]) : VIEW_W, height = time ? atoi(argv[3]) : VIEW_H;
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Boardwalk");
    if (!IsWindowReady()) {
        city_free(game.city);
        fprintf(stderr,"No display: skipped the checks that look at pictures\n");
        return 77;
    }
    // raylib caps a new window at the monitor's size, but not a later change. The
    // window system may answer several frames later.
    for (int i = 0, steady = 0; time && i < 200 && steady < 5; ++i) {
        bool fits = GetRenderWidth() == width && GetRenderHeight() == height;
        steady = fits ? steady+1 : 0;
        if (!fits) SetWindowSize(width,height);
        BeginDrawing();
        EndDrawing();
        WaitTime(.01);
    }
    CHECK(GetRenderWidth() == width && GetRenderHeight() == height);
    art = (Art){0};
    CHECK(art_load(&art));
    load_clutter(argc > 1);
    viewport_fit(VIEW_W,VIEW_H);
    if (review) pictures(argv[2]);
    else if (film) clip(argv[2]);
    else if (time) timings(width,height);
    else {
        stage(FURNISHED);
        if (measure) locked_sections(true);
        else {
            nothing_to_draw();
            gaps();
            shore_step();
            far_out();
            moving_water();
            surroundings();
            locked_sections(false);
        }
    }
    art_sync_civilians(&art,NULL,false);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return EXIT_SUCCESS;
}
