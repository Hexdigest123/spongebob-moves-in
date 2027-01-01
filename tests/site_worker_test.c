/* HEX-792. No audio or save files. --pictures DIR, --small DIR and --clip DIR
 * capture the same street using the town's hidden-window renderer. */
#include "editor.h"
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "render/homes.h"
#include "render/scenery.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static FirstDay *const day = &game.day;
static Art art;
static SitePose poses[TOWN_WORK_LIMIT];
enum { MIDDAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

static void reset(void)
{
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = 1357;
    game.bubbles = false;
    game.sky_ticks = MIDDAY;
    day_init(day);
    day->sectors = 0xffff;
    day->kitchen.coins = 200000;
    day->kitchen.xp = passport_xp(18);
    CHECK(day_town(day,&game.town));
}

static void buy(Object o)
{
    CHECK(day_build(day,&game.town,o));
}

static void start(Object o, int facing)
{
    game.tool = PLACE;
    game.pinned = true;
    game.preview = o;
    game.preview_flipped = facing;
    CHECK(preview_result(&game) == PLACE_OK);
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.tool == BROWSE);
}

static void tick(int n)
{
    for (int i = 0; i < n; ++i) {
        CHECK(sim_advance(&game.clock,1./SIM_HZ,false) == 1);
        mood_step(&game,1);
        animate_steps(&game,1);
        city_street_step(game.city,1,game.fast);
        day_advance_meal(day,1,game.fast,0);
        story_build_step(&game,production_ticks(1,game.fast));
    }
}

// Use Conch Street's roads and the real Story unlocks, two paid sites and
// Patrick's normal walk. Both purchases must survive a save round-trip.
static void conch_street(void)
{
    reset();
    Town plan;
    starter_town(&plan);
    buy((Object){PINEAPPLE,11,22});
    for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i) {
        int x = i%TOWN_SIZE, y = i/TOWN_SIZE;
        if (game.town.paths[y][x] != plan.paths[y][x])
            day->paving[i/8] ^= (unsigned char)(1u << (i%8));
    }
    day->lots[PINEAPPLE_LOT] = (Cell){17,18};
    Cell opening[] = {{22,11},{30,18},{8,26},{12,26},{12,27},{13,27}};
    memcpy(day->opening,opening,sizeof opening);
    CHECK(day_town(day,&game.town));
    day->harvests = 63;
    day->kitchen.stock[BURGER] = 4;
    buy((Object){DAVE_HOME,14,14});
    CHECK(day_deliver(day,DAVE,0,NULL));
    buy((Object){BAKERY,9,12});
    CHECK(day_clear(day,(Cell){26,9},0));
    buy((Object){ROCK_HOME,9,18});
    buy((Object){MOAI,13,18});
    buy((Object){NET_STORE,22,6});
    buy((Object){STREET_LIGHT,12,20});
    buy((Object){STREET_LIGHT,21,17});
    buy((Object){STREET_LIGHT,16,22});
    buy((Object){STREET_LIGHT,26,15});
    buy((Object){STREET_LIGHT,26,22});
    buy((Object){SIGN,18,27});
    CHECK(day_valid(day));
    game.city = city_import(day,11);
    CHECK(game.city && city_attach(game.city,day));
    story_neighbors(&game);
}

static void neighborhood(void)
{
    conch_street();
    start((Object){CHUM_BUCKET,15,23},1);
    start((Object){MARKET,22,17},1);
    CHECK(!city_work_slots(game.city,day) && day_valid(day));
    CHECK(site_poses(&game,poses) == 2);
}

static bool same(SitePose a, SitePose b)
{
    return a.position.x == b.position.x && a.position.y == b.position.y &&
           a.left == b.left && a.walking == b.walking && a.frame == b.frame;
}

static void check_pair(const SitePose ref[2])
{
    CHECK(site_poses(&game,poses) == 2);
    const Walker *p = &game.walkers[PATRICK];
    for (int i = 0; i < 2; ++i) {
        CHECK(same(poses[i],ref[i]));
        Vector2 v = poses[i].position;
        if (day->builder && day->builder == p->build_site) {
            Vector2 d = project(v.x-p->build_mark.x,v.y-p->build_mark.y);
            CHECK(fabsf(d.x) >= 92 || fabsf(d.y) >= 90);
        }
        if (game.winter.guided) {
            Vector2 d = project(v.x-game.winter.post.x,v.y-game.winter.post.y);
            CHECK(fabsf(d.x) >= 74 || fabsf(d.y) >= 80);
        }
    }
}

static void toggle_builder(int lot)
{
    story_click(&game,day_lot_index(day,lot));
    CHECK(game.panel == CONSTRUCTION_PANEL && game.construction_lot == lot);
    editor_action(&game,(Action){ACT_BUILDER,lot});
    CHECK(game.panel == NO_PANEL);
}

static void hammering(const SitePose ref[2])
{
    SitePose current[2] = {ref[0],ref[1]};
    const int lots[] = {MARKET_LOT,CHUM_LOT};
    for (int i = 0; i < 2; ++i)
        current[i].frame = (game.clock.ticks+37*(lots[i]+1))%WORKER_HAMMER;
    check_pair(current);
}

static void reload(void)
{
    uint8_t bytes[DAY_SAVE_BYTES];
    size_t n = day_encode(day,bytes);
    CHECK(n && day_decode(day,bytes,n) && day_town(day,&game.town));
    game.clock.ticks = 0;
    game.winter = (Winter){0};
    story_neighbors(&game);
    season_opened(&game);
}

static void place_shooter(void)
{
    day->season.goal = 7;
    day->season.told = 1;
    CHECK(season_place(day,&game.town,(Object){BOTTLE_SHOOTER,19,22}));
    CHECK(story_layout_changed(&game,BOTTLE_SHOOTER));
    season_opened(&game);
    day->season.told = 1;
    CHECK(game.winter.guided && stan_ready(&game.winter));
}

// The Market worker used to jump 224 projected pixels on tick 77, then
// jump back on tick 78. Exercise both buttons and a second, longer trip.
static void dispatch(bool fast, bool shooter)
{
    conch_street();
    game.local_date = 20261223;
    season_opened(&game);
    game.neighbors[PATRICK] = (Cell){24,22};
    walk_reset(&game);
    // Building the Chum Bucket after the shooter changes Stan's usual
    // approach even though his post stays put. Test both purchase orders.
    if (shooter && fast) place_shooter();
    start((Object){MARKET,22,17},1);
    tick(6);
    start((Object){CHUM_BUCKET,15,23},1);
    if (shooter && !fast) place_shooter();
    game.fast = fast;
    tick(70);
    SitePose ref[2];
    CHECK(game.clock.ticks == 76 && site_poses(&game,ref) == 2);
    CHECK(!ref[0].walking && !ref[1].walking && ref[0].frame == 203 && ref[1].frame == 140);
    int left = day->construction[MARKET_LOT], jelly = day->jelly;
    toggle_builder(MARKET_LOT);
    tick(1);
    CHECK(day->builder == -(MARKET_LOT+1) && game.walkers[PATRICK].build_site == day->builder);
    hammering(ref);
    toggle_builder(MARKET_LOT);
    hammering(ref); // Recall can precede release of the walker's reservation.
    tick(1);
    CHECK(!day->builder && day->jelly == jelly && day->construction[MARKET_LOT] == left-(fast ? 40 : 2));
    hammering(ref);

    game.fast = false;
    toggle_builder(MARKET_LOT);
    tick(2);
    CHECK(day->builder < 0);
    reload();
    CHECK(game.winter.guided == shooter);
    hammering(ref);
    for (int i = 0; day->builder < 0 && i < 30*SIM_HZ; ++i) {
        tick(1);
        hammering(ref);
    }
    CHECK(day->builder == MARKET_LOT+1);
    reload();
    CHECK(game.winter.guided == shooter && game.walkers[PATRICK].build_site == MARKET_LOT+1);
    hammering(ref);
    left = day->construction[MARKET_LOT];
    tick(30);
    CHECK(day->construction[MARKET_LOT] == left-60);
    hammering(ref);
    toggle_builder(MARKET_LOT);
    tick(1);
    CHECK(!day->builder);
    hammering(ref);
}

// Compare the same animation ticks with no helper, with a reservation at
// either address and after recall. Include the interior of the walk edge.
static void check_lanes(void)
{
    SitePose ref[WORKER_WALK+1][2];
    for (int t = 0; t <= WORKER_WALK; ++t) {
        game.clock.ticks = t;
        CHECK(site_poses(&game,ref[t]) == 2);
    }
    const int lots[] = {MARKET_LOT,CHUM_LOT};
    for (int i = 0; i < 2; ++i) {
        walk_reset(&game);
        toggle_builder(lots[i]);
        walk_step(&game,1);
        CHECK(day->builder && day->builder == game.walkers[PATRICK].build_site);
        for (int t = 0; t <= WORKER_WALK; ++t) {
            game.clock.ticks = t;
            check_pair(ref[t]);
        }
        toggle_builder(lots[i]);
        CHECK(!day->builder);
        check_pair(ref[WORKER_WALK]);
    }
}

static void tight_sites(void)
{
    // At the rear-facing corner Patrick has to use the other side of
    // the site. At (21,22) only the middle of the approach was lost.
    const struct { Cell at; int facing; } edits[] = {
        {{0,0},2},{{0,0},3},{{15,5},0},{{7,22},0},{{14,15},1},{{21,22},1},{{12,11},3}
    };
    neighborhood();
    int index = day_lot_index(day,MARKET_LOT);
    for (size_t i = 0; i < sizeof edits/sizeof edits[0]; ++i) {
        CHECK(day_move_facing(day,&game.town,index,edits[i].at,edits[i].facing));
        CHECK(story_layout_changed(&game,MARKET));
        check_lanes();
    }

    // Let pedestrians take the usual seat and the nearby alternatives.
    // Even the other site's worker has to keep the same hammering spot.
    const struct { Cell at; int facing, wait, lot; } waits[] = {
        {{14,11},1,108,MARKET_LOT},{{12,31},2,1200,CHUM_LOT},{{25,1},0,1800,MARKET_LOT},
        {{16,13},3,76,MARKET_LOT}
    };
    for (size_t i = 0; i < sizeof waits/sizeof waits[0]; ++i) {
        CHECK(day_move_facing(day,&game.town,index,waits[i].at,waits[i].facing));
        CHECK(story_layout_changed(&game,MARKET));
        walk_reset(&game);
        game.clock.ticks = 0;
        walk_step(&game,waits[i].wait);
        game.clock.ticks = waits[i].wait;
        SitePose before[2];
        CHECK(site_poses(&game,before) == 2);
        toggle_builder(waits[i].lot);
        walk_step(&game,1);
        CHECK(day->builder && day->builder == game.walkers[PATRICK].build_site);
        check_pair(before);
        toggle_builder(waits[i].lot);
        CHECK(!day->builder);
        check_pair(before);
    }

    // Include the full trip, seated work and the first tick after recall.
    neighborhood();
    CHECK(day_move_facing(day,&game.town,index,(Cell){1,6},0));
    CHECK(story_layout_changed(&game,MARKET));
    walk_reset(&game);
    tick(60*SIM_HZ);
    SitePose ref[2];
    CHECK(site_poses(&game,ref) == 2);
    toggle_builder(CHUM_LOT);
    for (int i = 0; i < 10*SIM_HZ; ++i) {
        tick(1);
        hammering(ref);
    }
    CHECK(day->builder == CHUM_LOT+1);
    toggle_builder(CHUM_LOT);
    tick(1);
    hammering(ref);
}

static void first_site(void)
{
    reset();
    day_init(day);
    CHECK(day_town(day,&game.town));
    start((Object){PINEAPPLE,11,22},0);
    CHECK(site_poses(&game,poses) == 1 && poses[0].walking);
    CHECK(!day_present(day,SPONGEBOB) && !day_present(day,PATRICK));
    // Reload on the very tick of purchase, then refresh the layout.
    story_neighbors(&game);
    CHECK(story_layout_changed(&game,-1));
    CHECK(site_poses(&game,poses) == 1 && !poses[0].walking);
    game.mode = SANDBOX;
    CHECK(!site_poses(&game,poses));
    game.mode = STORY;
    int coins = day->kitchen.coins;
    story_build_step(&game,day->construction[PINEAPPLE_LOT]-1);
    CHECK(site_poses(&game,poses) == 1 && day->kitchen.coins == coins);
    story_build_step(&game,1);
    CHECK(!site_poses(&game,poses) && day->kitchen.coins == coins+10);
    CHECK(day_present(day,SPONGEBOB) && !day->builder);
    // At the last corner of the original land the only approaches are
    // uphill. Keep the worker on owned ground in every orientation.
    for (int facing = 0; facing < 4; ++facing) {
        reset();
        day_init(day);
        CHECK(day_town(day,&game.town));
        start((Object){PINEAPPLE,25,25},facing);
        CHECK(site_poses(&game,poses) == 1 && poses[0].walking);
        CHECK(day_owned(day,(Cell){(int)poses[0].position.x,(int)poses[0].position.y}));
    }
}

static void crowded(void)
{
    reset();
    start((Object){PINEAPPLE,11,22},0);
    CHECK(site_poses(&game,poses) == 1 && poses[0].walking);
    tick(WORKER_WALK);
    CHECK(site_poses(&game,poses) == 1);
    SitePose planted = poses[0];
    // Fill the perimeter, leaving a pocket with no free approach edge.
    Town *t = &game.town;
    for (int y = 18; y <= 28; ++y)
        for (int x = 7; x <= 17; ++x) {
            if (town_at(t,footprints,(Cell){x,y}) >= 0 || (x == planted.position.x && y == planted.position.y))
                continue;
            CHECK(t->count < MAX_OBJECTS);
            t->objects[t->count++] = (Object){MAILBOX,x,y};
        }
    CHECK(site_poses(&game,poses) == 1 && same(planted,poses[0]));
    CHECK(t->count < MAX_OBJECTS);
    t->objects[t->count++] = (Object){BENCH,(int)planted.position.x,(int)planted.position.y};
    CHECK(!site_poses(&game,poses));
    --t->count;
    CHECK(site_poses(&game,poses) == 1 && same(planted,poses[0]));
}

// Try every legal shooter position around this pair of sites. Begin each
// walk outside the scene, as on first placement, with no previous post.
static void winter_post(void)
{
    neighborhood();
    game.local_date = 20261224;
    season_opened(&game);
    place_shooter();
    int index = season_index(day,&game.town), legal = 0;
    for (int y = 14; y <= 29; ++y) {
        for (int x = 11; x <= 28; ++x) {
            if (!day_move_facing(day,&game.town,index,(Cell){x,y},0)) continue;
            ++legal;
            CHECK(story_layout_changed(&game,BOTTLE_SHOOTER));
            game.winter = (Winter){0};
            season_live(&game,1,true);
            CHECK(game.winter.visitor && game.winter.guided);
            if (x == 19 && y == 22) CHECK(!stan_ready(&game.winter));
            game.clock.ticks = 0;
            CHECK(site_poses(&game,poses) == 2 && poses[0].walking && poses[1].walking);
            check_lanes();
            SitePose ref[2] = {poses[0],poses[1]};
            // Start the walks together, then hold the last worker frame
            // while Stan finishes his longer approach.
            for (int t = 1; t <= 250 && !stan_ready(&game.winter); ++t) {
                winter_step(&game.winter);
                if (t <= WORKER_WALK) {
                    game.clock.ticks = t;
                    CHECK(site_poses(&game,poses) == 2);
                }
                if (t % SIM_HZ == 0) check_pair(ref);
                if (game.winter.faint) continue;
                for (int i = 0; i < 2; ++i) {
                    Vector2 v = poses[i].position, s = game.winter.position;
                    Vector2 d = project(v.x-s.x,v.y-s.y);
                    CHECK(fabsf(d.x) >= 48 || fabsf(d.y) >= 73);
                }
            }
            CHECK(stan_ready(&game.winter));
            check_pair(ref);
        }
    }
    CHECK(legal == 185);
}

static void checks(void)
{
    first_site();
    crowded();
    dispatch(false,false);
    dispatch(true,false);
    dispatch(false,true);
    dispatch(true,true);
    tight_sites();
    winter_post();
    neighborhood();
    CHECK(poses[0].walking && poses[1].walking);
    SitePose first = poses[0];
    CHECK(sim_advance(&game.clock,3,true) == 0);
    CHECK(site_poses(&game,poses) == 2 && same(first,poses[0]));
    tick(14);
    CHECK(site_poses(&game,poses) == 2 && poses[0].frame == 14);
    SitePose halfway = poses[0];
    tick(14);
    CHECK(site_poses(&game,poses) == 2 && !poses[0].walking && !poses[1].walking);
    Vector2 a = first.position, b = poses[0].position;
    CHECK(fabsf(a.x-b.x)+fabsf(a.y-b.y) == 1);
    CHECK(halfway.position.x == (a.x+b.x)*.5f && halfway.position.y == (a.y+b.y)*.5f);
    CHECK(poses[0].frame != poses[1].frame);
    uint8_t before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
    size_t size = day_encode(day,before);
    CHECK(size);
    SitePose p = poses[0];
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        game.camera = (TownCamera){project(-100,300),z};
        CHECK(site_poses(&game,poses) == 2 && same(p,poses[0]));
    }
    CHECK(day_encode(day,after) == size && !memcmp(before,after,size));
    int left = day->construction[MARKET_LOT];
    game.fast = true;
    tick(1);
    CHECK(day->construction[MARKET_LOT] == left-20);
    CHECK(site_poses(&game,poses) == 2 && poses[0].frame == fmodf(p.frame+1,280));
    game.fast = false;
    CHECK(day_decode(day,before,size) && day_town(day,&game.town));
    story_neighbors(&game);
    CHECK(site_poses(&game,poses) == 2 && !poses[0].walking && !poses[1].walking);
    CHECK(day_send_builder(day,CHUM_LOT));
    for (int i = 0; i < 12*SIM_HZ && day->builder < 0; ++i) tick(1);
    CHECK(day->builder == CHUM_LOT+1 && site_poses(&game,poses) == 2);
    Vector2 pat = game.walkers[PATRICK].position;
    for (int i = 0; i < 2; ++i) {
        Vector2 v = project(poses[i].position.x-pat.x,poses[i].position.y-pat.y);
        CHECK(fabsf(v.x) >= 92 || fabsf(v.y) >= 90);
    }
    CHECK(site_eta(&game,60,CHUM_LOT+1) == 30 && site_eta(&game,60,MARKET_LOT+1) == 60);
    day->jelly = 30;
    CHECK(day_skip_build(day,CHUM_LOT) && !day->builder && site_poses(&game,poses) == 1);
    CHECK(day_skip_build(day,MARKET_LOT) && !site_poses(&game,poses));
}

// Earn the second grill, then buy a house and branch through the editor.
static void city_sites(void)
{
    reset();
    day->kitchen.xp = passport_xp(PASSPORT_LAST);
    day->jelly = 100;
    buy((Object){PINEAPPLE,11,22});
    day->harvests = 63;
    day->kitchen.stock[BURGER] = 4;
    buy((Object){DAVE_HOME,20,21});
    CHECK(day_deliver(day,DAVE,0,NULL));
    buy((Object){BAKERY,20,9});
    CHECK(day_clear(day,(Cell){26,9},0));
    const Object sites[] = {
        {JAIL,9,9}, {MOAI,10,1}, {ROCK_HOME,15,1}, {NET_STORE,12,5}, {GOO_SIGN,16,4},
        {CINEMA,23,17}, {JUDY_HOME,0,0}, {HARRY_HOME,2,0}, {TREEDOME,18,0},
        {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9},
        {PUFF_HOME,0,16}, {MUSEUM,0,20}, {CHUM_BUCKET,0,29}
    };
    for (size_t i = 0; i < sizeof sites/sizeof sites[0]; ++i) buy(sites[i]);
    day->larry_met = 1;
    buy((Object){GYM,0,25});
    CHECK(day_welcome_gene(day) && day_welcome_neptune(day) && passport_claim(day,PASSPORT_LAST,NULL));
    game.city = city_import(day,11);
    City *city = game.city;
    CHECK(city && city_attach(city,day));
    for (int i = 0; i < 5; ++i) {
        CHECK(city_house_buy(city,&game.town,(Cell){6+4*i,31},1));
        city_houses_away(city,HOUSE_BUILD,false);
    }
    city_houses_step(city,HOUSE_DOOR,false);
    city_wishes_init(city);
    const CityHome *h = city_home(city,0);
    for (int i = 0; i < 20; ++i) {
        CHECK(civilian_hungry(h));
        ++day->kitchen.stock[h->wish.food];
        CHECK(city_deliver(city,h->fish,h->wish.offer,h->wish.food,NULL));
        city_wishes_step(city,h->wish.wait,false);
    }
    story_neighbors(&game);
    start((Object){city_next_house_kind(city),15,25},1);
    tick(7);
    game.branch_preview = true;
    game.branch_station = GRILL;
    game.branch_number = 2;
    start((Object){KRUSTY_KRAB,22,23},0);
    CHECK(site_poses(&game,poses) == 2 && poses[0].walking && poses[1].walking);
    CHECK(poses[0].frame == 7 && poses[1].frame == 0);
    CHECK(city_home_count(city) == 6 && city_branch_count(city) == 1);
    CHECK(!city_work_slots(city,day) && !city_house_buy(city,&game.town,(Cell){31,31},1));
    game.camera = (TownCamera){project(20,25),ZOOM_HOME+1};
    game.camera.center.y -= 55;
    CHECK(art_sync_civilians(&art,city,false));
}

static Image street(void)
{
    Viewport v = viewport_fit(GetScreenWidth(),GetScreenHeight());
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    BeginMode2D((Camera2D){.offset={v.x,v.y},.zoom=v.scale});
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    EndMode2D();
    rlDrawRenderBatchActive();
    Image img = LoadImageFromScreen();
    EndDrawing();
    CHECK(img.data && img.width == GetRenderWidth() && img.height == GetRenderHeight());
    return img;
}

static Image picture(void)
{
    pose_actors(&game,&art);
    return street();
}

// Compare the painted bodies above their shadows, with the same lighting
// and pedestrians. A worker can have a valid pose and still be hidden.
static void check_painted(Image img, Image ref, bool walking)
{
    const Cast *cast = art.cast;
    CHECK(cast->site_count == 2);
    for (int i = 0; i < 2; ++i) {
        Vector2 p = cast->sites[i].position;
        Vector2 foot = cell_screen(game.camera,p.x,p.y);
        float z = zoom_scale(game.camera.zoom);
        int different = 0;
        for (int y = -55; y < -16; ++y)
            for (int x = -18; x < 18; ++x) {
                int u = (int)(foot.x+x*z), v = (int)(foot.y+y*z);
                CHECK(u >= 0 && u < img.width && v >= 0 && v < img.height);
                different += ColorToInt(GetImageColor(img,u,v)) != ColorToInt(GetImageColor(ref,u,v));
            }
        CHECK(different > 200 && cast->sites[i].walking == walking);
    }
}

static Image without_workers(void)
{
    CHECK(art.cast->site_count == 2);
    art.cast->site_count = 0;
    Image blank = street();
    art.cast->site_count = 2;
    return blank;
}

static void check_hammers(void)
{
    Image img = picture();
    Image blank = without_workers();
    check_painted(img,blank,false);
    UnloadImage(blank);
    UnloadImage(img);
}

// Backing away from the alternate seats here used to put the Market
// worker directly behind the Pineapple. Both bodies should still show.
static void behind_houses(void)
{
    neighborhood();
    int index = day_lot_index(day,MARKET_LOT);
    CHECK(day_move_facing(day,&game.town,index,(Cell){16,14},3));
    CHECK(story_layout_changed(&game,MARKET));
    walk_reset(&game);
    game.clock.ticks = 76;
    game.camera = (TownCamera){project(17,21),ZOOM_HOME};
    SitePose ref[2];
    CHECK(site_poses(&game,ref) == 2);
    check_hammers();
    toggle_builder(MARKET_LOT);
    tick(1);
    CHECK(day->builder == -(MARKET_LOT+1));
    hammering(ref);
    check_hammers();
}

// With these gifts and lamps in place both workers switched sides on
// dispatch. Check what actually shows at 125%, including after a reload.
static void furnished_street(void)
{
    neighborhood();
    game.local_date = 20270106;
    season_opened(&game);
    place_shooter();
    CHECK(season_launch(day,NULL));
    day->season.count = 1079;
    season_told(day);
    season_told(day);
    const Cell gifts[] = {
        {17,27},{25,24},{10,22},{15,30},{13,16},{8,22},{19,28},
        {17,15},{28,17},{26,17},{16,28},{17,30},{26,24}
    };
    for (int i = 0; i < 13; ++i) {
        CHECK(season_claim(day,i));
        Object o = {day->prizes[i].kind,gifts[i].x,gifts[i].y};
        CHECK(prize_place(day,&game.town,i,o,i == 12 || i%2));
        CHECK(story_layout_changed(&game,o.kind));
    }
    buy((Object){SUNSET_LIGHT,10,24});
    buy((Object){TWIN_LIGHT,19,30});
    buy((Object){SUNSET_LIGHT,24,24});
    CHECK(story_layout_changed(&game,-1));
    CHECK(outfit_earn(day,OUTFIT_SANTA) && outfit_wear(day,SPONGEBOB,OUTFIT_SANTA));
    CHECK(outfit_earn(day,OUTFIT_TREE) && outfit_wear(day,PATRICK,OUTFIT_TREE));
    CHECK(outfit_earn(day,OUTFIT_SQUIDWARD_SANTA) && outfit_wear(day,SQUIDWARD,OUTFIT_SQUIDWARD_SANTA));
    CHECK(day_valid(day) && prizes_placed(day) == 13);
    game.neighbors[PATRICK] = (Cell){24,22};
    walk_reset(&game);
    game.clock.ticks = 533;
    game.camera = (TownCamera){project(19,20),ZOOM_HOME+1};
    game.camera.center.y -= 22;
    SitePose ref[2];
    CHECK(site_poses(&game,ref) == 2 && game.winter.guided && stan_ready(&game.winter));
    check_hammers();
    toggle_builder(MARKET_LOT);
    for (int i = 1; i <= 130; ++i) {
        tick(1);
        CHECK(!game.walkers[PATRICK].teleport && day->builder == (i == 130 ? 1 : -1)*(MARKET_LOT+1));
        hammering(ref);
        if (i == 1 || i == 130) check_hammers();
    }
    reload();
    CHECK(game.winter.guided && day->builder == MARKET_LOT+1);
    check_hammers();
    hammering(ref);
    toggle_builder(MARKET_LOT);
    tick(1);
    CHECK(!day->builder);
    hammering(ref);
    check_hammers();
}

static void render_checks(void)
{
    neighborhood();
    int lot = MARKET_LOT;
    int index = day_lot_index(day,lot);
    for (int pass = 0; pass < 3; ++pass) {
        tick(pass ? 39 : 13);
        game.camera = (TownCamera){project(17,22),pass == 0 ? ZOOM_HOME : pass == 1 ? ZOOM_MIN : ZOOM_MAX};
        game.sky_ticks = pass == 2 ? NIGHT : MIDDAY;
        uint8_t before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES];
        size_t bytes = day_encode(day,before);
        Image img = picture();
        Image ref = without_workers();
        CHECK(bytes && day_encode(day,after) == bytes && !memcmp(before,after,bytes));
        check_painted(img,ref,pass == 0);
        // The two workers and the Market timer can span more than a full
        // screen at maximum zoom. Pan back to check its digits and hit box.
        if (pass == 2) {
            UnloadImage(ref);
            UnloadImage(img);
            game.camera.center = project(24,18);
            img = picture();
            ref = without_workers();
        }
        Rectangle box = object_box(&game,&art,game.town.objects[index],game.town.flipped[index]);
        float s = .72f+zoom_scale(game.camera.zoom)*.28f;
        Vector2 click = {box.x+.5f*box.width,box.y+catalog[MARKET].anchor*box.height+.18f*box.width-29*s};
        CHECK(pick_object(&game,&art,click) == index);
        for (int x = -24; x <= 24; ++x) {
            int u = (int)(click.x+x*s), v = (int)click.y;
            CHECK(u >= 0 && u < img.width && v >= 0 && v < img.height);
            CHECK(ColorToInt(GetImageColor(img,u,v)) == ColorToInt(GetImageColor(ref,u,v)));
        }
        UnloadImage(ref);
        UnloadImage(img);
    }
    story_click(&game,index);
    CHECK(game.panel == CONSTRUCTION_PANEL && game.construction_lot == lot);
    editor_action(&game,(Action){ACT_SKIP_BUILD,lot});
    pose_actors(&game,&art);
    CHECK(day_built(day,lot) && art.cast->site_count == 1);
    reset();
    pose_actors(&game,&art);
    CHECK(!art.cast->site_count);
}

static void city_checks(const char *dir)
{
    city_sites();
    City *city = game.city;
    const CityBranch *b = city_branch(city,0);
    const CityHome *h = city_home(city,5);
    tick(55);
    Image img = picture();
    CHECK(art.cast->site_count == 2);
    if (dir) CHECK(ExportImage(img,TextFormat("%s/city.png",dir)));
    UnloadImage(img);
    HomeView view = scene_homes(&game,&art);
    int signs = 0;
    for (size_t i = 0; i < view.count; ++i) {
        HomeSprite s = view.items[i];
        if (s.fish || (s.home != h && s.branch != b)) continue;
        Rectangle box = home_barricade(&game,s,(ShopBadge){0});
        bool fish = false;
        CHECK(pick_house(&game,&art,(Vector2){box.x+.5f*box.width,box.y+.5f*box.height},&fish)
              == home_sprite_id(s) && !fish);
        ++signs;
    }
    free_home_view(view);
    CHECK(signs == 2);
    restaurant_select(&game,b->id);
    CHECK(game.panel == RESTAURANT_PANEL && game.branch_selected == b->id);
    editor_action(&game,(Action){ACT_CLOSE,0});
    // Model an inherited queue. One clearing takes the earlier slot,
    // pushing the branch off the active list. No extra crew for debris.
    day->clearing[0] = (ClearingJob){{30,30},0,CLAM,8};
    int remaining = b->construction;
    CHECK(site_poses(&game,poses) == 1 && same(poses[0],art.cast->sites[0]));
    city_street_step(city,1,false);
    CHECK(b->construction == remaining);
    day->clearing[0] = (ClearingJob){0};
    CHECK(site_poses(&game,poses) == 2 && !poses[1].walking);
    for (int facing = 0; facing < 4; ++facing) {
        CHECK(city_house_move(city,&game.town,h->id,h->at,facing));
        CHECK(city_branch_move(city,&game.town,b->id,b->at,facing));
        CHECK(story_layout_changed(&game,-1) && site_poses(&game,poses) == 2);
        for (int i = 0; i < 2; ++i) {
            Object o = i ? branch_object(b) : home_object(h);
            Footprint f = oriented(footprints[o.kind],facing);
            Vector2 p = poses[i].position, door = building_door(o,facing);
            Vector2 d = project(p.x-door.x,p.y-door.y);
            CHECK(!city_at(city,(Cell){(int)p.x,(int)p.y}) && !poses[i].walking);
            CHECK(fabsf(d.x) >= 76 || fabsf(d.y) >= 95);
            CHECK(poses[i].left == (2*(p.x-p.y-o.x+o.y) > f.w-f.h));
        }
    }
    CityQuote q;
    CHECK(city_quote(city,(Cell){-1,0},&q) && city_purchase(city,q));
    for (int y = 0; y < DAY_EDGE; ++y)
        for (int x = -DAY_EDGE; x < 0; ++x)
            if (city_obstacle(city,(Cell){x,y})) CHECK(city_clear(city,(Cell){x,y},0));
    CHECK(city_branch_move(city,&game.town,b->id,(Cell){-8,1},3));
    CHECK(story_layout_changed(&game,-1) && site_poses(&game,poses) == 2 && poses[1].position.x < 0);
    // Replay both entrances on the outer parcels. The Grill's potential
    // seats used to cut the neighboring house's walk short.
    CHECK(city_quote(city,(Cell){-2,0},&q) && city_purchase(city,q));
    for (int y = 0; y < DAY_EDGE; ++y)
        for (int x = -2*DAY_EDGE; x < -DAY_EDGE; ++x)
            if (city_obstacle(city,(Cell){x,y})) CHECK(city_clear(city,(Cell){x,y},0));
    CHECK(city_house_move(city,&game.town,h->id,(Cell){-14,6},1));
    CHECK(city_branch_move(city,&game.town,b->id,b->at,0));
    CHECK(story_layout_changed(&game,-1));
    game.clock.ticks = 9;
    SitePose pair[2];
    CHECK(site_poses(&game,pair) == 2 && pair[0].walking && pair[1].walking);
    int target = branch_target(b->station,b->number);
    restaurant_select(&game,b->id);
    editor_action(&game,(Action){ACT_BRANCH_BUILDER,target});
    walk_step(&game,1);
    CHECK(day->builder == -target && game.walkers[PATRICK].build_site == day->builder);
    check_pair(pair);
    restaurant_select(&game,b->id);
    editor_action(&game,(Action){ACT_BRANCH_BUILDER,-target});
    CHECK(!day->builder);
    check_pair(pair);
    CHECK(city_branch_finish(city,b->id,branch_skip_cost(b)));
    CHECK(site_poses(&game,poses) == 1 && !b->construction);
    city_houses_away(city,h->construction,false);
    pose_actors(&game,&art);
    CHECK(!art.cast->site_count && city_work_slots(city,day) == 2 && city_home_count(city) == 6);
    CHECK(art_sync_civilians(&art,NULL,false));
}

static void review(const char *dir, bool film)
{
    neighborhood();
    // Start Patrick on the cross street, within walking distance of his seat.
    game.neighbors[PATRICK] = (Cell){24,22};
    walk_reset(&game);
    CHECK(day_send_builder(day,MARKET_LOT));
    tick(1);
    for (int i = 0; i < 570; ++i) {
        if (i == 150) CHECK(day->builder == MARKET_LOT+1);
        if (i == 150) game.fast = true;
        if (i == 221) game.fast = false;
        if (i > 208 && i <= 343) game.sky_ticks = (550+i-208)*SIM_HZ;
        game.camera = (TownCamera){project(19,20),ZOOM_HOME+1};
        game.camera.center.y -= 55;
        if (!film && (i == 12 || i == 75 || i == 238 || i == 375)) {
            game.camera = (TownCamera){i == 12 ? project(16,23) : project(24,18),ZOOM_MAX};
            game.camera.center.y -= 40;
        }
        if (!film && (i == 100 || i == 300)) game.camera.zoom = ZOOM_MIN;
        if (!film && (i == 80 || i == 320)) game.camera.zoom = ZOOM_HOME;
        if (film || i == 12 || i == 75 || i == 80 || i == 100 || i == 210 || i == 238 ||
            i == 300 || i == 320 || i == 375 || i == 410 || i == 560) {
            Image image = picture();
            CHECK(art.cast->site_count == 1+!!day->construction[MARKET_LOT]);
            CHECK(ExportImage(image,TextFormat("%s/%04d.png",dir,i)));
            UnloadImage(image);
        }
        tick(1);
        CHECK(!game.walkers[PATRICK].teleport);
    }
    CHECK(day_built(day,MARKET_LOT) && !day->builder);
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    checks();
    bool small = argc == 3 && !strcmp(argv[1],"--small");
    bool film = argc == 3 && !strcmp(argv[1],"--clip");
    CHECK(argc == 1 || small || film || (argc == 3 && !strcmp(argv[1],"--pictures")));
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(small ? VIEW_W/2 : VIEW_W,small ? VIEW_H/2 : VIEW_H,"Construction");
    if (!IsWindowReady()) return 77;
    CHECK(art_load(&art));
    if (!film) city_checks(argc == 3 ? argv[2] : NULL);
    if (argc == 3) review(argv[2],film);
    else {
        render_checks();
        behind_houses();
        furnished_street();
    }
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return 0;
}
