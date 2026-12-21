/* Live civilian footprints, using CPU scenery masks and no playback or saves. */
#include "clear_brush.h"
#include "core/city_clear.h"
#include "core/housing.h"
#include "core/level.h"
#include "editor.h"
#include "render/scenery.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static const Cell clam = {26,9}, seam = {0,14};

// Keep the northern half of the grid free for the scenery and find tests.
static void place(Kind kind)
{
    for (int y = TOWN_SIZE-1; y >= 18; --y)
        for (int x = TOWN_SIZE-1; x >= 0; --x) {
            Object o = {kind,x,y};
            if (day_check(&game.day,&game.town,o,-1) != PLACE_OK) continue;
            CHECK(day_build(&game.day,&game.town,o));
            return;
        }
    CHECK(false);
}

static void setup(void)
{
    static unsigned char pixel[4] = {255,255,255,255};
    for (int k = KELP; k <= DRIFTWOOD; ++k) {
        art.objects[k] = (Texture2D){.id=1,.width=1,.height=1};
        art.masks[k] = (Image){pixel,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    }
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    day_init(d);
    d->sectors = 0xffff;
    d->kitchen.coins = 200000;
    d->kitchen.xp = passport_xp(35);
    d->jelly = CAKE_JELLY_PRICE;
    CHECK(day_town(d,&game.town));
    place(PINEAPPLE);
    d->harvests = 63;
    d->kitchen.stock[BURGER] = 1;
    place(DAVE_HOME);
    CHECK(day_deliver(d,DAVE,0,NULL));
    place(BAKERY);
    CHECK(day_start_clearing(d,(Cell){10,24},0,CLAM,NULL));
    const Kind lots[] = {ROCK_HOME,MOAI,NET_STORE,TREEDOME,JUDY_HOME,HARRY_HOME,
        CHUM_BUCKET,GOO_SIGN,BOATING_SCHOOL,PUFF_HOME,MUSEUM,POLICE_STATION,ANCHOR_HOME,CINEMA,JAIL};
    for (size_t i = 0; i < sizeof lots/sizeof *lots; ++i) place(lots[i]);
    d->larry_met = 1;
    place(GYM);
    CHECK(day_welcome_gene(d) && day_welcome_neptune(d) && passport_claim(d,35,NULL));
    CHECK(day_valid(d) && day_cake_unlocked(d));
    game.city = city_import(d,11);
    CHECK(city_attach(game.city,d));
    game.camera = (TownCamera){project(clam.x,clam.y),ZOOM_HOME};
}

// Leave only the house's original-grid cells as candidate sand. Compare
// the same search without a City, then check the live five-second retry.
static Town blocked_finds(CityId id)
{
    Town t = game.town;
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Cell c = {x,y};
            t.paths[y][x] = city_at(game.city,c) != id && town_at(&t,footprints,c) < 0;
        }
    FirstDay legacy = game.day;
    CHECK(day_finds_step(&legacy,&t,30*SIM_HZ));
    CHECK(!city_finds_step(game.city,&game.day,&t,30*SIM_HZ));
    for (int i = 0; i < FIND_COUNT; ++i) {
        GroundFind item = game.day.finds.item[i];
        CHECK(!item.tile && !item.amount && !item.xp && item.ticks == 5*SIM_HZ);
    }
    return t;
}

static CityId classic(void)
{
    SceneryHit sprout;
    CHECK(scenery_piece(&game,&art,clam,1,&sprout));
    Vector2 canopy = cell_screen(game.camera,clam.x,clam.y);
    canopy.y -= 20*zoom_scale(game.camera.zoom);
    SceneryHit hit;
    CHECK(pick_scenery(&game,&art,canopy,&hit) && hit.kind == CLAM);
    Rectangle b = sprout.box;
    game.pointer = (Vector2){b.x+b.width/2,b.y+b.height/2};
    game.tool = CLEAR_BRUSH;
    brush_begin(&game);
    brush_sample(&game,&art,game.pointer,game.pointer);
    CHECK(game.brush.count == 1 && game.brush.items[0].part == 1);
    game.tool = BROWSE;
    CHECK(story_scenery(&game,&art,true) && game.panel == CLEAR_PANEL);
    game.cake.area = story_cake_area(&game,&art);
    CHECK(game.cake.area.parts[CAKE_RADIUS][CAKE_RADIUS] == 3);

    CityId id = city_house_buy(game.city,&game.town,(Cell){25,8},0);
    CHECK(id && city_at(game.city,clam) == id && town_at(&game.town,footprints,clam) < 0);
    FirstDay before = game.day;
    CHECK(!scenery_piece(&game,&art,clam,0,NULL) && !scenery_piece(&game,&art,clam,1,NULL));
    CHECK(!pick_scenery(&game,&art,game.pointer,NULL));
    CHECK(!city_cake_parts(game.city,&game.day,&game.town,clam));
    CHECK(!city_start_clearing(game.city,&game.day,clam,1,SPROUT,NULL));
    CHECK(!city_use_cake(game.city,&game.day,&game.town,&game.cake.area));
    game.cake.preview = true;
    CHECK(!story_use_cake(&game,&art));
    game.cake.preview = false;
    story_clear(&game);
    CHECK(game.panel == CLEAR_PANEL && !game.dirty);
    game.tool = CLEAR_BRUSH;
    game.panel = BRUSH_PANEL;
    CHECK(!brush_confirm(&game,&art));
    brush_begin(&game);
    game.panel = NO_PANEL;
    brush_sample(&game,&art,game.pointer,game.pointer);
    CHECK(!game.brush.count && !memcmp(&before,&game.day,sizeof before));
    game.tool = BROWSE;
    CHECK(!story_scenery(&game,&art,true));
    blocked_finds(id);
    city_houses_away(game.city,HOUSE_BUILD,false);
    CHECK(!scenery_piece(&game,&art,clam,0,NULL));

    // Move off the root but keep the neighboring tile beneath its canopy
    // occupied. A transparent mask isolates tile clipping from roof picking.
    static unsigned char house_pixel[4];
    art.masks[CIVILIAN_HOME] = (Image){house_pixel,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    CHECK(city_house_move(game.city,&game.town,id,(Cell){24,7},0));
    CHECK(scenery_piece(&game,&art,clam,0,NULL) && !pick_scenery(&game,&art,canopy,NULL));
    CHECK(pick_scenery(&game,&art,game.pointer,NULL));
    game.panel = CLEAR_PANEL;
    CakeArea updated = story_cake_area(&game,&art);
    CHECK(updated.count && updated.count < game.cake.area.count);
    game.cake.preview = true;
    CHECK(!story_use_cake(&game,&art) && !day_cleared(&game.day,clam,1));
    game.cake.preview = false;
    game.panel = NO_PANEL;

    // The roof extends beyond its tiles. The brush and single click must
    // agree on which pixels of the sprout are still visible.
    CHECK(city_house_move(game.city,&game.town,id,(Cell){27,10},0));
    CHECK(pick_scenery(&game,&art,game.pointer,NULL));
    house_pixel[3] = 255;
    CHECK(!pick_scenery(&game,&art,game.pointer,NULL));
    game.tool = CLEAR_BRUSH;
    brush_sample(&game,&art,game.pointer,game.pointer);
    CHECK(!game.brush.count);
    game.tool = BROWSE;
    house_pixel[3] = 0;
    return id;
}

static void move_across_edge(CityId id)
{
    CityQuote q;
    CHECK(city_quote(game.city,(Cell){-1,1},&q) && city_purchase(game.city,q));
    CHECK(scenery_piece(&game,&art,seam,0,NULL));
    CHECK(city_house_move(game.city,&game.town,id,(Cell){-1,13},0));
    CHECK(city_at(game.city,(Cell){-1,14}) == id && city_at(game.city,seam) == id);
    CHECK(!scenery_piece(&game,&art,seam,0,NULL));
    CHECK(scenery_piece(&game,&art,clam,0,NULL) && scenery_piece(&game,&art,clam,1,NULL));
    Town blocked = blocked_finds(id);

    // The coral stays rooted on clearable land. Clip only its canopy where
    // it crosses the new footprint, and release the old cells immediately.
    Cell coral = {-4,10};
    game.camera.center = project(coral.x,coral.y);
    Vector2 base = cell_screen(game.camera,coral.x,coral.y);
    Vector2 canopy = {base.x,base.y-20*zoom_scale(game.camera.zoom)};
    CHECK(pick_scenery(&game,&art,canopy,NULL));
    CHECK(city_house_move(game.city,&game.town,id,(Cell){-6,9},1));
    CHECK(!pick_scenery(&game,&art,canopy,NULL) && pick_scenery(&game,&art,base,NULL));
    CHECK(scenery_piece(&game,&art,seam,0,NULL));

    // A fixed Town slot is authoritative even before the City index syncs.
    Cell sand = {0,13};
    CHECK(town_place(&blocked,footprints,(Object){GARDEN,sand.x,sand.y},-1));
    CHECK(!city_finds_step(game.city,&game.day,&blocked,5*SIM_HZ));
    CHECK(town_remove(&blocked,blocked.count-1));
    CHECK(city_finds_step(game.city,&game.day,&blocked,5*SIM_HZ) == 1u<<FIND_CHEST);
    CHECK(day_find_at(&game.day,sand) == FIND_CHEST && day_valid(&game.day));
}

int main(void)
{
    setup();
    CityId id = classic();
    move_across_edge(id);
    city_free(game.city);
    return 0;
}
