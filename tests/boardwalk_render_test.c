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
#include "core/city_clear.h"
#include "core/city_internal.h"
#include "core/terrain.h"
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

// Draws the same town as if it had no strip, to compare.
static bool hidden;
static Strip shown(const Game *g) { return hidden ? (Strip){0} : boardwalk_state(g); }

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

#define boardwalk_state shown
#define rlColor4ub sand_color
#define rlVertex2f sand_vertex
#include "render/landscape.c"
#undef boardwalk_state
#undef rlColor4ub
#undef rlVertex2f

// Every batch the strip starts.
static int batches;
static void count_batch(int mode) { ++batches; rlBegin(mode); }
#define rlBegin count_batch
#include "render/boardwalk.c"
#define BEAMS (STRIP_DEEP+1-TUCK) // Far side of the long row of beams.
#undef rlBegin

/* ---- a town to stand it in ------------------------------------------------- */

enum { MIDDAY = 300*SIM_HZ, DUSK = DAYLIGHT_TICKS, NIGHT = 750*SIM_HZ, DAWN = SKY_TICKS };

static Game game;
static Art art;
static bool bare; // Leave out crates and plants.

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

static Cell deck(int a, int d) { return (Cell){boardwalk_state(&game).left+d,STRIP_TOP+a}; }

static bool owned(int a) { return city_boardwalk(game.city).owned >> a/DAY_EDGE & 1; }

static void buy(int x, int y)
{
    CityQuote q;
    CHECK(city_quote(game.city,(Cell){x,y},&q) && city_purchase(game.city,q));
}

// Only sand leads to the two ends of the strip.
static void buy_sections(unsigned sections)
{
    if (sections & 1) buy(BOARDWALK_COLUMN-1,BOARDWALK_TOP);
    if (sections >> (BOARDWALK_SECTIONS-1) & 1) buy(BOARDWALK_COLUMN-1,BOARDWALK_TOP+BOARDWALK_SECTIONS-1);
    for (int i = 0; i < BOARDWALK_SECTIONS; ++i)
        if (sections >> i & 1) buy(BOARDWALK_COLUMN,BOARDWALK_TOP+i);
    CHECK(city_boardwalk(game.city).owned == sections);
}

// The Sandbox starter streets as a fully bought Story town, with the main
// streets carried on to the shore.
static void stage(unsigned sections)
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

    day->kitchen.coins = 1000000000;
    hidden = bare = false;
    // An import checks that every lot was earned. Adopt an empty town with the
    // same land and then lay out the stage.
    static FirstDay staged, empty;
    staged = *day;
    day_init(&empty);
    empty.sectors = 0xffff;
    City *city = game.city = city_import(&empty,11);
    CHECK(city && city_attach(city,day));
    *day = staged;
    buy_sections(sections);
    story_neighbors(&game);
    for (int i = 0; i < extras; ++i) decorate(extra[i].kind,extra[i].x,extra[i].y);
}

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
    for (int i = 0; i < STRIP_LONG*STRIP_DEEP; ++i) {
        Cell c = deck(i/STRIP_DEEP,i%STRIP_DEEP);
        if (owned(i/STRIP_DEEP) && city_obstacle(game.city,c)) CHECK(city_clear(game.city,c,0));
    }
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

    static const int columns[] = {4,200000,(INT_MAX-600)/DAY_EDGE};
    for (int i = 0; i < 3; ++i) {
        city->boardwalk = columns[i];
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
        for (int s = 0; s < BOARDWALK_SECTIONS; ++s)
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
    Strip strip = shown(&game);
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
            hidden = true;
            int before = rooted(c,without);
            hidden = false;
            if (boardwalk_deck(&strip,c)) {
                CHECK(n == city_obstacle(game.city,c) && (!n || (int)with->kind == city_root_kind(game.city,c)));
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

// The water's parcels are wider than the water. Wild plants carry on past its
// bank, but nobody can pick, clear or build on anything there.
static void beyond_the_bank(void)
{
    int plants = 0, rows = 0;
    Strip strip = boardwalk_state(&game);
    for (int y = STRIP_TOP-DAY_EDGE; y < STRIP_TOP+STRIP_LONG+DAY_EDGE; ++y) {
        int row = 0;
        for (int x = strip.left; x < strip.left+2*DAY_EDGE; ++x) {
            Cell c = {x,y};
            if (boardwalk_near(&strip,c)) continue;
            CHECK(city_ground(game.city,c) == GROUND_WATER);
            TerrainSample s;
            CHECK(terrain_sample(city_seed(game.city),city_generation(game.city),c,&s));
            const int kind = terrain_plant(s);
            SceneryHit piece[2];
            CHECK(rooted(c,piece) == (kind >= 0));
            if (kind < 0) continue;
            CHECK((int)piece->kind == kind && !city_obstacle(game.city,c));
            CHECK(!scenery_piece(&game,&art,c,0,NULL));
            CHECK(!city_start_clearing(game.city,&game.day,c,0,(Kind)kind,NULL));
            for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
                game.camera = (TownCamera){project(c.x,c.y),zoom};
                CHECK(rooted(c,piece) == 1);
                const Rectangle b = piece->box;
                CHECK(!pick_scenery(&game,&art,(Vector2){b.x+b.width/2,b.y+b.height/2},NULL));
            }
            ++row;
        }
        plants += row;
        rows += row > 0;
    }
    CHECK(plants > 80 && rows > 35);
}

// A street runs on to planks the town owns and ends before all others.
static void street_ends(void)
{
    enum { EAST = 4 };
    const int shore = boardwalk_state(&game).left-1;
    for (int a = 0; a < STRIP_LONG; ++a) {
        Cell c = {shore,STRIP_TOP+a};
        CHECK((landscape_path_mask(&game,c) & EAST) == (owned(a) ? EAST : 0));
        // No other side of any cell around the strip.
        for (int d = -2; d <= STRIP_DEEP+STRIP_BANK; ++d) {
            int mask = landscape_path_mask(&game,deck(a,d));
            for (int i = 0; i < 4; ++i) {
                static const Cell way[] = {{-1,0},{0,1},{1,0},{0,-1}};
                Cell n = deck(a+way[i].y,d+way[i].x);
                CHECK((mask >> i & 1) == (paved(&game,n) || (i == 2 && city_ground(game.city,n) == GROUND_PLANKS)));
            }
        }
    }
    game.mode = SANDBOX;
    CHECK(!(landscape_path_mask(&game,(Cell){shore,STRIP_TOP+DAY_EDGE}) & EAST));
    game.mode = STORY;
}

static void clicks(void)
{
    int locked = 0, open = 0;
    for (int a = 0; a < STRIP_LONG; ++a)
        for (int d = 0; d < STRIP_DEEP; ++d) {
            Cell c = deck(a,d);
            if (!city_obstacle(game.city,c)) continue;
            for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
                game.camera = (TownCamera){project(c.x,c.y),zoom};
                SceneryHit piece[2], hit;
                CHECK(rooted(c,piece) == 1 && !piece->part && !piece->mirror);
                const float z = zoom_scale(zoom);
                const Rectangle b = piece->box;
                CHECK(fabsf(b.width-catalog[piece->kind].width*z) < .001f && fabsf(b.height-b.width) < .001f);
                CHECK(fabsf(b.x+b.width/2-VIEW_W/2) < .001f);
                CHECK(fabsf(b.y+b.height*catalog[piece->kind].anchor-VIEW_H/2) < .001f);
                const bool ours = owned(a);
                CHECK(scenery_piece(&game,&art,c,0,&hit) == ours);
                // Pieces of the next section can stand in front near its border.
                if (a%DAY_EDGE > 4) continue;
                Vector2 point = {VIEW_W/2,VIEW_H/2};
                CHECK(pick_scenery(&game,&art,point,&hit) == ours);
                CHECK(!ours || city_ground(game.city,hit.cell) == GROUND_PLANKS);
                ours ? ++open : ++locked;
            }
        }
    CHECK(locked > 100 && open > 100);
}

// Unlike wild plants, crates stand in front of a street that ends behind them.
static void before_a_street(void)
{
    const Vector2 top = {VIEW_W/2,VIEW_H/2-24};
    int looked = 0;
    for (int a = 1; a < STRIP_LONG; ++a) {
        const Cell root = deck(a,0), behind = {root.x-1,root.y-1};
        if (!owned(a) || !town_inside(behind) || !city_obstacle(game.city,root)) continue;
        game.camera = (TownCamera){project(root.x,root.y),ZOOM_HOME};
        SceneryHit piece[2], hit;
        CHECK(rooted(root,piece) == 1 && town_at(&game.town,footprints,behind) < 0);
        if (!CheckCollisionPointRec(top,piece->box)) continue;
        bool *road = &game.town.paths[behind.y][behind.x], before = *road;
        for (int paved = 0; paved < 2; ++paved) {
            *road = paved;
            CHECK(pick_scenery(&game,&art,top,&hit) && same_piece(hit,*piece));
        }
        *road = before;
        ++looked;
    }
    CHECK(looked > 2);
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
    game.camera = (TownCamera){project((float)boardwalk_state(&game).left-.5f+d,STRIP_TOP-.5f+a),zoom};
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
    draw_boardwalk(&game,shown(&game),&art);
}

static void draw_ground(void)
{
    draw_landscape(&game,&art);
    draw_strip();
}

static void draw_world(void)
{
    draw_ground();
    if (!bare) draw_scenery(&game,&art);
    const bool strip = hidden;
    hidden |= bare;
    draw_town(&game,&art);
    hidden = strip;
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
    *d = (float)(gx-(double)boardwalk_state(&game).left+.5);
}

static void strip_at(int x, int y, float *a, float *d) { strip_point(x+.5,y+.5,a,d); }

static Cell strip_cell(float a, float d)
{
    return (Cell){boardwalk_state(&game).left+(int)floorf(d),STRIP_TOP+(int)floorf(a)};
}

// No ripple anywhere on the planks, in the water or on its bank.
static void sand_vertex(float x, float y)
{
    if (rippling) {
        float a, d;
        Strip strip = shown(&game);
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
    if (!in_sight(town_deck(strip),game.camera,&s)) return;
    if (!same_deck(shape.deck,town_deck(strip))) build(town_deck(strip));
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

// Sand between the middle of a street's last cell and the planks. One lane and two.
static long sand_left(int zoom, int row, int lanes)
{
    look(row+lanes/2.f,0,zoom);
    Image image = shot(draw_ground,BLACK);
    const Color *pixels = image.data;
    long sand = 0, seen = 0;
    for (int y = 0; y < VIEW_H; ++y)
        for (int x = 0; x < VIEW_W; ++x) {
            float a, d;
            strip_at(x,y,&a,&d);
            // Where four paved cells meet, every broad street shows a speck of it.
            if (a < row+.2f || a > row+lanes-.2f || fabsf(a-roundf(a)) < .2f || d < -.5f || d > .4f) continue;
            Color c = pixels[y*VIEW_W+x];
            ++seen;
            sand += c.r > 190 && c.b > 140; // Planks can shine, but never this pale.
        }
    CHECK(seen > 100);
    UnloadImage(image);
    return sand;
}

static void street_joints(void)
{
    const int shore = deck(0,0).x-1;
    static Town before;
    before = game.town;
    int tiles = 0;
    for (int row = 0; row < STRIP_LONG; ++row) {
        const Cell c = {shore,STRIP_TOP+row};
        if (!town_inside(c) || !town_inside((Cell){shore,c.y+1})) continue;
        for (int lanes = 1; lanes < 3; ++lanes) {
            memset(game.town.paths,0,sizeof game.town.paths);
            for (int i = 0; i < lanes; ++i) game.town.paths[c.y+i][shore] = true;
            for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
                long sand = sand_left(zoom,row,lanes);
                CHECK(owned(row) && owned(row+lanes-1) ? !sand : sand > 0);
            }
        }
        if (owned(row)) tiles |= 1 << plank(row,0);
    }
    CHECK(tiles == (1 << PLANK_SHORE | 1 << PLANK_SHORE2));
    game.town = before;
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
    static Town before; // Without its streets, which only reach the near one.
    before = game.town;
    memset(game.town.paths,0,sizeof game.town.paths);
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom)
        for (int k = 0; k < 6; ++k) {
            const float a = 4.5f+k*9, d = k%3*4+.5f;
            game.city->boardwalk = BOARDWALK_COLUMN;
            look(a,d,zoom);
            Image near = shot(draw_strip,DARKGRAY);
            for (int i = 0; i < 2; ++i) {
                game.city->boardwalk = far[i].column;
                look(a,d,zoom);
                Image image = shot(draw_strip,DARKGRAY);
                // A few pixels sit exactly on a sample edge and may round either way.
                CHECK(compare(near,image,far[i].allowed).over <= 10);
                UnloadImage(image);
            }
            UnloadImage(near);
        }
    game.city->boardwalk = BOARDWALK_COLUMN;
    game.town = before;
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
static Pair brightness(int ticks, int zoom, bool planks_only)
{
    enum { BORDER = 45 }; // Section 5 is owned here and section 6 is not.
    bare = planks_only;
    look(BORDER,4.5f,zoom);
    game.sky_ticks = ticks;
    Image image = shot(draw_world,BLACK);
    Pair p = {planks(image,BORDER,false),planks(image,BORDER,true)};
    UnloadImage(image);
    bare = false;
    return p;
}

static void locked_sections(bool print)
{
    static const struct { const char *name; int ticks; } skies[] = {
        {"day",MIDDAY}, {"dusk",DUSK}, {"night",NIGHT}, {"dawn",DAWN}
    };
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_HOME; zoom += ZOOM_HOME)
        for (int i = 0; i < 4; ++i)
            for (int clear = 1; clear >= 0; --clear) {
                Pair p = brightness(skies[i].ticks,zoom,clear);
                if (print) printf("%3.0f%% %-5s %-12s  owned %5.1f  locked %5.1f  difference %4.1f  ratio %.2f\n",
                                  100*zoom_scale(zoom),skies[i].name,clear ? "planks" : "with clutter",
                                  p.owned,p.locked,p.owned-p.locked,p.locked/p.owned);
                else if (clear) CHECK(p.owned-p.locked > 18 && p.locked < .8f*p.owned);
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
            hidden = true;
            Image without = shot(draw_ground,BLACK);
            hidden = false;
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
    hidden = true;
    Image without = shot(draw_ground,BLACK);
    CHECK(!batches && !compare(with,without,0).most);
    UnloadImage(with);
    UnloadImage(without);
    hidden = false;
    game.mode = STORY;

    // Out of view it costs nothing, not even the geometry of a new column.
    static const Vector2 away[] = {{27,-40},{27,50},{-60,4},{120,4},{-20,30},{80,-25}};
    shape.deck = (Deck){0};
    for (size_t i = 0; i < sizeof away/sizeof *away; ++i) {
        look(away[i].x,away[i].y,ZOOM_HOME);
        UnloadImage(shot(draw_strip,BLACK));
        CHECK(!batches && !shape.deck.side);
    }
    look(27,4.5f,ZOOM_HOME);
    UnloadImage(shot(draw_strip,BLACK));
    CHECK(batches > 5 && shape.deck.shore == TOWN_SIZE);
    CHECK(shape.quad_count <= QUADS && shape.run_count <= RUNS);
    shape.deck = (Deck){0};
}

/* ---- crates among everything else ---------------------------------------------- */

typedef enum { HOUSE, SHOP, UMBRELLA, FISH, RESIDENT, OTHERS } Other;
typedef enum { BEHIND, BESIDE, BEFORE } Side; // Of the crates.

// Straight up or down the screen. Beside: half a cell to the left on the same row.
static void put_next(Other other, Side side, int a, int d)
{
    const int kind = other == HOUSE ? CIVILIAN_HOME : other == SHOP ? KRUSTY_KRAB : BEACH_UMBRELLA;
    const Footprint f = footprints[kind];
    const int along = side == BEFORE ? a+1 : a-f.h, out = side == BEFORE ? d+1 : d-f.w;
    const Cell c = deck(along,out);
    switch (other) {
    case HOUSE: stage_home(along,out,40,6,true); break;
    case SHOP: stage_shop(GRILL,2,along,out); break;
    case UMBRELLA: decorate(BEACH_UMBRELLA,c.x,c.y); break;
    case FISH: {
        stage_home(39,2,40,6,true);
        CityHome *h = &game.city->homes[game.city->home_count-1];
        h->cell = h->next = side == BESIDE ? deck(a+1,d-1) : c;
        if (side == BESIDE) h->next = deck(a,d), h->elapsed = HOUSE_STEP/2;
        break;
    }
    case RESIDENT:
        visitor(SQUIDWARD,along,out);
        if (side == BESIDE) game.walkers[SQUIDWARD].position = (Vector2){c.x+.5f,c.y+1.5f};
        break;
    default: CHECK(false);
    }
    CHECK(art_sync_civilians(&art,game.city,false));
}

static bool solid(SceneryHit piece, Vector2 p)
{
    for (int i = 0; i < 9; ++i) {
        const Vector2 q = {p.x+(i%3-1)*2,p.y+(i/3-1)*2};
        if (!opaque(art.masks[piece.kind],piece,q)) return false;
    }
    return true;
}

static bool differs(Image p, Image q, int i)
{
    return memcmp((const Color *)p.data+i,(const Color *)q.data+i,sizeof(Color));
}

// Whoever is closer covers the other, and a click goes to the one that shows.
static void in_order(Other other, Side side)
{
    stage(FURNISHED);
    int a = 0, d = 0;
    for (int i = 0; i < STRIP_LONG*STRIP_DEEP; ++i) {
        const Cell c = deck(i/STRIP_DEEP,i%STRIP_DEEP);
        if (!owned(i/STRIP_DEEP) || !city_obstacle(game.city,c)) continue;
        const bool room = i/STRIP_DEEP > 21 && i/STRIP_DEEP < 36 && i%STRIP_DEEP > 2 && i%STRIP_DEEP < 6;
        if (!a && room && city_root_kind(game.city,c) == DECK_STACK) a = i/STRIP_DEEP, d = i%STRIP_DEEP;
        else CHECK(city_clear(game.city,c,0));
    }
    CHECK(a);
    look(a+.5f,d+.5f,ZOOM_HOME);
    SceneryHit crate, hit;
    CHECK(scenery_piece(&game,&art,deck(a,d),0,&crate));

    Image images[4]; // Nothing, the crates, the other, both.
    for (int i = 0; i < 4; ++i) {
        if (i == 2) put_next(other,side,a,d);
        bare = !(i & 1);
        images[i] = shot(draw_world,BLACK);
    }
    bare = false;
    int meet = 0, covered = 0, wrong = 0;
    for (int y = (int)crate.box.y; y < crate.box.y+crate.box.height; ++y)
        for (int x = (int)crate.box.x; x < crate.box.x+crate.box.width; ++x) {
            const Vector2 p = {x+.5f,y+.5f};
            if (!solid(crate,p)) continue;
            const int i = y*VIEW_W+x;
            const bool shows = differs(images[1],images[3],i);
            meet += differs(images[0],images[2],i);
            covered += shows;
            if (other == RESIDENT) continue; // The user interface looks for them first.
            const bool picked = pick_house(&game,&art,p,NULL) || pick_object(&game,&art,p) >= 0;
            wrong += picked != shows;
            CHECK(picked || (pick_scenery(&game,&art,p,&hit) && same_piece(hit,crate)));
        }
    for (int i = 0; i < 4; ++i) UnloadImage(images[i]);
    CHECK(meet > 60);
    if (side == BEFORE) CHECK(covered > 60 && wrong*10 < covered); // Soft edges.
    else CHECK(!covered && !wrong);
}

// Exactly the pieces that touch the area, from back to front.
static void nothing_missing(void)
{
    static SceneryHit found[CLUTTER_MAX];
    int listed = 0;
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom)
        for (int k = 0; k < 40; ++k) {
            look(k*1.5f-3,k*7%23-7.f,zoom);
            const float w = k%4 ? 2.f+k*3 : VIEW_W, h = k%4 ? 2.f+k*2 : VIEW_H;
            const Rectangle area = {VIEW_W/2-w/2,VIEW_H/2-h/2,w,h};
            const int n = boardwalk_clutter(&game,&art,area,true,found);
            int expected = 0;
            for (int i = 0; i < STRIP_LONG*STRIP_DEEP; ++i) {
                SceneryHit piece[2];
                if (!rooted(deck(i/STRIP_DEEP,i%STRIP_DEEP),piece)) continue;
                expected += CheckCollisionRecs(piece->box,area);
            }
            CHECK(n == expected);
            for (int i = 0; i < n; ++i) {
                CHECK(CheckCollisionRecs(found[i].box,area) && !found[i].mirror);
                CHECK(!i || clutter_depth(found[i-1]) <= clutter_depth(found[i]));
            }
            listed += n;
        }
    CHECK(listed > 2000);
}

/* ---- pictures and timings ------------------------------------------------------ */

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
            hidden = !with;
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
        hidden = false;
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
    for (int i = 0; i < 100; ++i) build(town_deck((Strip){.left=TOWN_SIZE}));
    printf("Geometry of a new column: %.2f ms, once\n",10*(GetTime()-from));
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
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
        beyond_the_bank();
        street_ends();
        clicks();
        before_a_street();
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
            street_joints();
            shore_step();
            far_out();
            moving_water();
            surroundings();
            locked_sections(false);
            nothing_missing();
            for (int i = 0; i < OTHERS*3; ++i)
                if (i%3 != BESIDE || i/3 >= FISH) in_order((Other)(i/3),(Side)(i%3));
        }
    }
    art_sync_civilians(&art,NULL,false);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return EXIT_SUCCESS;
}
