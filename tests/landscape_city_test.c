/* Signed terrain and road joins, using CPU masks without a window or audio. */
#include "render/scenery.h"
#include "core/city_internal.h"
#include "core/terrain.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static const Cell parcels[] = {{-1,1},{1,-1},{4,1},{1,4},{-1,0},{-1,-1}};

static void setup(void)
{
    static unsigned char pixel[4] = {255,255,255,255};
    for (int k = KELP; k <= DRIFTWOOD; ++k) {
        art.objects[k] = (Texture2D){.id=k,.width=2,.height=k%2 ? 3 : 1};
        art.masks[k] = (Image){pixel,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    }
    game.mode = STORY;
    camera_home(&game.camera);
    day_init(&game.day);
    game.day.kitchen.coins = 100000;
    game.day.sectors = 0xffff;
    game.city = city_import(&game.day,11);
    CHECK(game.city && city_attach(game.city,&game.day));
    CHECK(day_town(&game.day,&game.town));
    CHECK(!scenery_piece(&game,&art,(Cell){-5,-3},0,NULL));
    for (size_t i = 0; i < sizeof parcels/sizeof *parcels; ++i) {
        if (parcels[i].x == 4) {
            // Only a town from before the boardwalk has sand on its east edge.
            CHECK(city_extend(game.city,parcels[i]));
            ++game.day.outer_parcels;
            continue;
        }
        CityQuote quote;
        CHECK(city_quote(game.city,parcels[i],&quote) && city_purchase(game.city,quote));
    }
}

static void classic(void)
{
    City *city = game.city;
    CHECK(day_clear(&game.day,(Cell){26,9},0));
    CHECK(!scenery_piece(&game,&art,(Cell){26,9},0,NULL));
    CHECK(scenery_piece(&game,&art,(Cell){26,9},1,NULL));
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            for (int part = 0; part < 2; ++part) {
                Cell c = {x,y};
                SceneryHit a, b;
                game.city = NULL;
                bool found = scenery_piece(&game,&art,c,part,&a);
                game.city = city;
                CHECK(scenery_piece(&game,&art,c,part,&b) == found);
                if (!found) continue;
                CHECK(a.kind == b.kind && a.mirror == b.mirror && a.part == b.part);
                CHECK(a.box.x == b.box.x && a.box.y == b.box.y &&
                      a.box.width == b.box.width && a.box.height == b.box.height);
            }
}

static void streets(void)
{
    // The inside edits happen after import. A stale City copy has no connecting street.
    const Cell inside[] = {{0,13},{13,35},{35,13},{13,0}};
    const Cell outside[] = {{-1,13},{13,36},{36,13},{13,-1}};
    for (int i = 0; i < 4; ++i) {
        Cell a = inside[i], b = outside[i];
        CHECK(city_pave(game.city,b,true));
        CHECK(!landscape_path_mask(&game,b));
        game.town.paths[a.y][a.x] = true;
        CHECK(landscape_path_mask(&game,b) == (1 << ((i+2)%4)));
        CHECK(landscape_path_mask(&game,a) == (1 << i));
        game.mode = SANDBOX;
        CHECK(!landscape_path_mask(&game,a) && !landscape_path_mask(&game,b));
        game.mode = STORY;
        game.town.paths[a.y][a.x] = false;
        CHECK(city_pave(game.city,b,false));
    }
    CHECK(!landscape_path_mask(&game,(Cell){INT_MIN,INT_MAX}));
    CHECK(!landscape_path_mask(&game,(Cell){INT_MAX,INT_MIN}));
}

static void terrain(void)
{
    static const Kind variants[][3] = {
        [TERRAIN_CORAL] = {PINK_CORAL,FAN_CORAL,BLUE_CORAL},
        [TERRAIN_KELP] = {DARK_KELP,SEAWEED,KELP},
        [TERRAIN_SMALL_ROCK] = {BLUE_ROCK,PURPLE_ROCK,KELP_ROCK}
    };
    for (size_t i = 0; i < sizeof parcels/sizeof *parcels; ++i) {
        Cell p = parcels[i];
        for (int n = 0; n < DAY_EDGE*DAY_EDGE; ++n) {
            Cell c = {p.x*DAY_EDGE+n%DAY_EDGE,p.y*DAY_EDGE+n/DAY_EDGE};
            TerrainSample s;
            SceneryHit hit;
            CHECK(terrain_sample(11,TERRAIN_VERSION,c,&s));
            CHECK(!scenery_piece(&game,&art,c,1,NULL));
            CHECK(scenery_piece(&game,&art,c,0,&hit) == (s.kind != TERRAIN_SAND));
            if (s.kind == TERRAIN_SAND) continue;
            CHECK(!hit.part && !hit.mirror && hit.kind == variants[s.kind][s.variant%3]);
            CHECK(hit.cell.x == c.x && hit.cell.y == c.y);
            Vector2 base = cell_screen(game.camera,c.x,c.y);
            float side = zoom_scale(game.camera.zoom)*(30+(s.variant>>8)%18);
            Rectangle b = hit.box;
            CHECK(fabsf(fmaxf(b.width,b.height)-side) < .001f);
            CHECK(fabsf(b.x+b.width/2-base.x) < .001f);
            CHECK(fabsf(b.y+b.height/2-base.y+side*.34f) < .001f);
        }
    }
}

static void pick(void)
{
    Cell root = {-5,-3}, behind = {-6,-4};
    SceneryHit hit;
    CHECK(scenery_piece(&game,&art,root,0,&hit));
    art.objects[hit.kind].height = 2;
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
        game.camera = (TownCamera){project(-5.4f,-3.15f),zoom};
        float z = zoom_scale(zoom);
        Vector2 p = cell_screen(game.camera,root.x,root.y);
        Vector2 base = {p.x,p.y-4*z}, canopy = {p.x,p.y-20*z};
        CHECK(pick_scenery(&game,&art,canopy,&hit) && hit.cell.x == root.x && hit.cell.y == root.y);
        CHECK(city_pave(game.city,behind,true));
        CHECK(!pick_scenery(&game,&art,canopy,NULL));
        CHECK(pick_scenery(&game,&art,base,&hit) && hit.cell.x == root.x && hit.cell.y == root.y);
        CHECK(city_pave(game.city,behind,false));
        CityId id = city_add(game.city,(CityRecord){.type=CITY_BUILDING,
            .building={.object={BENCH,behind.x,behind.y},.placement=CITY_PLACED}});
        CHECK(id && !pick_scenery(&game,&art,canopy,NULL));
        CHECK(pick_scenery(&game,&art,base,NULL) && city_remove(game.city,id));
    }
    CHECK(city_clear(game.city,root,0));
    CHECK(!scenery_piece(&game,&art,root,0,NULL));
    CHECK(city_pave(game.city,root,true) && city_pave(game.city,root,false));
    CHECK(!scenery_piece(&game,&art,root,0,NULL));
    CHECK(!scenery_piece(&game,&art,(Cell){INT_MIN,INT_MAX},0,NULL));
    game.camera.center = project(-500000,1000000);
    CHECK(!pick_scenery(&game,&art,(Vector2){VIEW_W/2,VIEW_H/2},NULL));
    game.camera.center = (Vector2){INFINITY,0};
    CHECK(!pick_scenery(&game,&art,(Vector2){VIEW_W/2,VIEW_H/2},NULL));
}

int main(void)
{
    setup();
    classic();
    streets();
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
        game.camera = (TownCamera){project(12.75f+zoom,6.25f-zoom),zoom};
        terrain();
    }
    pick();
    city_free(game.city);
    return 0;
}
