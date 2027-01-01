/* HEX-304: real Story visitors, including the serving panel and street hit
 * tests. No sound, no file saves. The separate art test still uses models
 * posed by hand. Here even the review film uses the simulation's walkers. */
#include "core/day_codec.h"
#include "core/halloween.h"
#include "core/level.h"
#include "core/prizes.h"
#include "editor.h"
#include "render/haunts.h"
#include "render/scenery.h"
#include "ui/widgets.h"

#include <limits.h>
#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Game game;
static FirstDay *const day = &game.day;
static Art art;
static Cell rib;
static void save_image(const char *folder, const char *name, bool hud);
enum { MIDDAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr,"%s:%d: %s (goal %d, done %d, visible %d, tick %llu)\n", \
            __FILE__,__LINE__,#test,day->season.goal,day->season.done,haunt_count(&game), \
            (unsigned long long)game.clock.ticks); exit(EXIT_FAILURE); \
} } while (0)

static HauntWalk *walker(int kind) { return &game.haunts.guests[kind]; }

static int index_of(int kind)
{
    for (int i = 0; i < haunt_count(&game); ++i)
        if ((int)haunt_at(&game,i).kind == kind) return i;
    return -1;
}

static void tick(void)
{
    ++game.clock.ticks;
    animate_steps(&game,1);
    if (game.message_time > 0) game.message_time -= 1.f/SIM_HZ;
}

// Skip the story to a specific trial checkpoint. No hand-coded animation,
// meal acceptance, or goal transition after handing a dish to a visitor.
static void checkpoint(int goal)
{
    if (goal >= H_CASPER && !day->halloween.first) {
        // A later checkpoint includes the spent wood, table and ten
        // Ectoplasm from the earlier Jenkins episode, even on a reload.
        day->halloween.spent = 3;
        day->halloween.first = 1;
        CHECK(prize_win(day,FORTUNE_TABLE));
        season_earn(day,10);
    }
    day->season.goal = goal;
    day->season.told = 1;
    day->season.done = day->halloween.served = 0;
    haunts_step(&game);
}

static void roster(int n)
{
    CHECK(haunt_count(&game) == n);
    CHECK(!haunt_at(&game,-1).opacity && !haunt_at(&game,n).opacity);
    int seen = 0;
    for (int i = 0; i < n; ++i) {
        Haunt h = haunt_at(&game,i);
        CHECK(h.opacity > 0 && h.opacity <= 1 && !(seen & (1 << h.kind)));
        CHECK(halloween_guest(day,h.kind));
        seen |= 1 << h.kind;
        HauntWalk *w = walker(h.kind);
        CHECK(walk_surface(&game,w->from) && walk_surface(&game,w->to));
        CHECK(abs(w->from.x-w->to.x)+abs(w->from.y-w->to.y) <= 1);
        for (int j = 0; j < i; ++j) {
            Haunt other = haunt_at(&game,j);
            CHECK(other.x != h.x || other.y != h.y);
        }
    }
}

static void start(bool outer)
{
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    game.bubbles = false;
    game.sky_ticks = MIDDAY;
    game.walk_seed = 1357;
    game.pointer = (Vector2){-1,-1};
    day_init(day);
    Town *town = &game.town;
    CHECK(day_town(day,town) && day_build(day,town,(Object){PINEAPPLE,11,22}));
    day->harvests = 63;
    day->kitchen.coins = 50000;
    day->kitchen.stock[BURGER] = 1;
    CHECK(day_build(day,town,(Object){DAVE_HOME,20,21}) && day_deliver(day,DAVE,0,NULL));
    CHECK(day_build(day,town,(Object){BAKERY,20,9}) && day_expand(day,1));
    CHECK(day_start_clearing(day,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(day,town,(Object){MOAI,10,1}) && day_build(day,town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(day,town,(Object){NET_STORE,12,5}) && day_build(day,town,(Object){MARKET,15,5}));
    day->sectors = 0xffff;
    day->kitchen.xp = 800000;
    CHECK(day_town(day,town));
    rib = outer ? (Cell){-6,12} : (Cell){5,26};
    if (outer) {
        game.city = city_import(day,13);
        CHECK(game.city && city_attach(game.city,day));
        static const Cell parcels[] = {{-1,1},{-2,1},{-1,0},{-1,2},{-2,0}};
        for (size_t i = 0; i < sizeof parcels/sizeof parcels[0]; ++i) {
            CityQuote quote;
            CHECK(city_quote(game.city,parcels[i],&quote) && city_purchase(game.city,quote));
        }
        for (int y = 6; y <= 20; ++y)
            for (int x = -15; x < 0; ++x)
                if (city_owned(game.city,(Cell){x,y}) && city_obstacle(game.city,(Cell){x,y}))
                    CHECK(city_clear(game.city,(Cell){x,y},0));
        CHECK(day_town(day,town));
    }
    story_neighbors(&game);
    CHECK(!haunt_count(&game));
    CHECK(season_date(day,20261001) == SEASON_STARTED);
    tick();
    roster(1);
    CHECK(haunt_at(&game,0).kind == H_JENKINS_GUEST);
    checkpoint(H_SITE);
    roster(1);
    CHECK(season_place(day,town,(Object){RIB_EYE,rib.x,rib.y}));
    CHECK(city_finds_step(game.city,day,town,20*SIM_HZ) & (1 << FIND_WOOD));
    CHECK(day_find_claim(day,FIND_WOOD,NULL) && day_driftwood(day) == 4);
    CHECK(story_layout_changed(&game,RIB_EYE));
    roster(7);
    CHECK(!city_home_count(game.city));
}

static void roads(void)
{
    for (int y = -2; y <= 5; ++y)
        for (int x = -3; x <= 5; ++x) {
            if (x != -1 && x != 3 && y != -1 && y != 3) continue;
            Cell c = {rib.x+x,rib.y+y};
            if (walk_surface(&game,c) != 3) continue;
            if (town_inside(c)) CHECK(day_road(day,&game.town,c,true));
            else CHECK(city_pave(game.city,c,true));
        }
    CHECK(day_build(day,&game.town,(Object){STREET_LIGHT,rib.x+5,rib.y+1}));
    CHECK(day_build(day,&game.town,(Object){GAS_LAMP,rib.x,rib.y+4}));
    CHECK(story_layout_changed(&game,STREET_LIGHT));
}

static void patrol(bool outer)
{
    start(outer);
    int site = season_index(day,&game.town);
    CHECK(site >= 0);
    if (!outer) {
        // The extra turns exist only for drawing until Story can save them.
        const Cell doors[] = {{2,1},{1,2},{-1,1},{1,-1}};
        for (int f = 3; f >= 0; --f) {
            game.town.flipped[site] = f;
            haunts_refresh(&game);
            CHECK(game.haunts.door.x == rib.x+doors[f].x && game.haunts.door.y == rib.y+doors[f].y);
            CHECK(walker(HAUNT_RUSTY)->pose.left == (!f || f == 3));
            roster(7);
        }
    }
    roads();
    checkpoint(H_HOUSE);
    roster(7);
    checkpoint(H_BURGERS);
    roster(8);
    CHECK(index_of(H_SLASHER_GUEST) >= 0 && index_of(H_ANGLER_GUEST) < 0);
    checkpoint(H_BOAT);
    roster(8);
    checkpoint(H_GRAVE1);
    roster(9);
    int people = day_population(day), moving = 0;
    const Season before = day->season;
    for (int t = 0; t < 900; ++t) {
        game.sky_ticks = t < 450 ? MIDDAY : NIGHT;
        tick();
        roster(9);
        for (int i = 0; i < H_GUESTS; ++i) {
            Haunt h = haunt_at(&game,i);
            if (h.moving && walker(h.kind)->step > .1f) moving |= 1 << h.kind;
        }
    }
    CHECK(moving == (1 << H_GUESTS)-2 && !memcmp(&before,&day->season,sizeof before));
    CHECK(day_population(day) == people && !city_home_count(game.city));
    game.mode = SANDBOX;
    CHECK(!haunt_count(&game) && !haunt_serve(&game,H_JENKINS_GUEST));
    game.mode = STORY;
    CHECK(season_date(day,20261101) == SEASON_SAME && day->halloween.expired);
    CHECK(!haunt_count(&game));
    tick();
    CHECK(!game.haunts.count);
}

static void cook(bool kebob)
{
    int xp = day->kitchen.xp;
    if (kebob) day->kitchen.stock[KETCHUP] = 4;
    else {
        if (day_driftwood(day) < 3) day->finds.driftwood += 3;
        day->halloween.shellac = 3;
        day->halloween.spackle = 2;
    }
    CHECK(halloween_start(day,kebob ? H_KEBOB : H_RYE));
    CHECK(!halloween_run(day,day->halloween.ticks-1));
    CHECK(!halloween_collect(day) && !haunt_serve(&game,HAUNT_CASPER));
    CHECK(halloween_run(day,1));
    CHECK(halloween_collect(day) == !kebob);
    CHECK(day->kitchen.xp == xp+(kebob ? 0 : 24));
}

static void rounds(bool kebob)
{
    start(false);
    int goal = kebob ? H_KEBOBS : H_ROUND;
    checkpoint(goal);
    int served = 0;
    for (int i = 0; i < 5; ++i) {
        int guest = HAUNT_CASPER+(i+1)%5;
        cook(kebob);
        if (i) CHECK(!haunt_serve(&game,HAUNT_CYCLOPS));
        int xp = day->kitchen.xp, coins = day->kitchen.coins, count = day->season.count;
        day->kitchen.coins = INT_MAX;
        CHECK(!haunt_serve(&game,guest) && !walker(guest)->pose.meal);
        day->kitchen.coins = coins;
        CHECK(haunt_serve(&game,guest) && !haunt_serve(&game,guest));
        CHECK(day->kitchen.coins == coins+(kebob ? 50 : 130) && day->kitchen.xp == xp+(kebob ? 19 : 1));
        CHECK(day->season.count == count+(kebob ? 0 : 30));
        served |= 1 << (guest-HAUNT_CASPER);
        CHECK(day->halloween.served == (i == 4 ? 0 : served));
        CHECK(day->season.goal == (i == 4 ? goal+1 : goal));
        CHECK(day->halloween.order == H_EMPTY && !day->halloween.rye);
        HauntWalk *w = walker(guest);
        CHECK(w->dish == (kebob ? KEBOB_DISH : RYE_DISH));
        Haunt h = w->pose;
        CHECK(h.meal == HAUNT_EATS && !h.ticks);
        for (int t = 1; t < haunt_meal_ticks(guest,HAUNT_EATS); ++t) {
            tick();
            CHECK(w->pose.ticks == t && w->pose.x == h.x && w->pose.y == h.y);
        }
        tick();
        CHECK(!w->pose.meal && !w->dish);
    }
}

static void interruptions(void)
{
    start(false);
    checkpoint(H_COOK);
    cook(false);
    CHECK(day->season.goal == H_FIRST);
    day->season.told = 0;
    CHECK(!haunt_serve(&game,H_JENKINS_GUEST));
    day->season.told = 1;
    int xp = day->kitchen.xp;
    CHECK(haunt_serve(&game,H_JENKINS_GUEST) && day->kitchen.xp == xp+101);
    CHECK(day->season.goal == H_CASPER && walker(H_JENKINS_GUEST)->dish == RYE_DISH);
    int paid = day->kitchen.coins;
    static uint8_t bytes[DAY_SAVE_BYTES];
    size_t size = day_encode(day,bytes);
    CHECK(size > 0);
    tick();
    CHECK(story_layout_changed(&game,-1) && walker(H_JENKINS_GUEST)->pose.ticks == 1);
    CHECK(day_decode(day,bytes,size) && day_town(day,&game.town));
    story_neighbors(&game);
    CHECK(!walker(H_JENKINS_GUEST)->pose.meal && !haunt_serve(&game,H_JENKINS_GUEST));
    CHECK(day->kitchen.coins == paid && day->kitchen.xp == xp+101);
    checkpoint(H_SLASHER);
    day->season.done = 4;
    day->kitchen.stock[BURGER] = 1;
    CHECK(haunt_serve(&game,H_SLASHER_GUEST) && day->season.goal == H_CLOCK);
    CHECK(walker(H_SLASHER_GUEST)->dish == PATTY_DISH && day->kitchen.coins == paid+47);
    CHECK(!day->kitchen.stock[BURGER] && day->kitchen.xp == xp+102);
    CHECK(season_date(day,20261101) == SEASON_SAME && day->halloween.expired);
    tick();
    CHECK(!haunt_count(&game) && !walker(H_SLASHER_GUEST)->pose.meal && day->kitchen.coins == paid+47);
}

static void click(Vector2 p, ActionType type)
{
    game.pointer = p;
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == type);
    editor_action(&game,hit);
}

static void blocked(const char *folder)
{
    start(false);
    checkpoint(H_ROUND);
    cook(false);
    Cell door = game.haunts.door;
    CHECK(day_build(day,&game.town,(Object){GAS_LAMP,door.x,door.y}));
    CHECK(story_layout_changed(&game,GAS_LAMP));
    CHECK(!haunt_count(&game));
    int paid = day->kitchen.coins;
    click((Vector2){640,650},ACT_HAUNT_PANEL);
    CHECK(game.panel == HAUNT_PANEL && game.haunt_guest == HAUNT_CASPER);
    click((Vector2){700,313},ACT_HAUNT_PANEL);
    CHECK(game.haunt_guest == HAUNT_GODZILLA);
    editor_action(&game,(Action){ACT_HAUNT_SERVE,HAUNT_CASPER+H_GUESTS*RYE_DISH});
    CHECK(day->halloween.rye && day->kitchen.coins == paid);
    if (folder) {
        game.camera = (TownCamera){project(rib.x,rib.y),ZOOM_HOME};
        save_image(folder,"blocked",true);
    } else pose_actors(&game,&art);
    CHECK(!haunt_count(&game) && !walker(HAUNT_GODZILLA)->pose.opacity);
    click((Vector2){640,520},ACT_HAUNT_SERVE);
    CHECK(game.panel == NO_PANEL && game.dirty && day->halloween.served == 8);
    CHECK(day->kitchen.coins == paid+130 && !haunt_count(&game));
    CHECK(day_remove_light(day,&game.town,game.town.count-1) && story_layout_changed(&game,GAS_LAMP));
    roster(8);
    CHECK(!walker(HAUNT_GODZILLA)->pose.meal && day->kitchen.coins == paid+130+light_prices[light_type(GAS_LAMP)]);
    story_click(&game,season_index(day,&game.town));
    CHECK(game.panel == HAUNT_PANEL);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == NO_PANEL);
}

static void decorate(void)
{
    static const Object props[] = {
        {PUMPKIN_PATCH,-3,1},{HAUNTED_HOUSE,-5,-4},{SPOOKY_HOUSE,1,-4},
        {SCARY_TREE_1,-2,4},{SCARY_TREE_2,4,-2},{GRAVESTONE_1,-2,0},
        {GRAVESTONE_2,4,0},{GRAVESTONE_3,-2,-2},{WITCH_CAULDRON,1,4},
        {BLACK_PUMPKIN,4,2},{SKULL_POLE,2,-2},
        {JACK_LANTERN,2,0},{JACK_LANTERN,0,5},{GAS_LAMP,-2,0},
        {JACK_LANTERN,4,5},{GAS_LAMP,2,-3}
    };
    for (size_t i = 0; i < sizeof props/sizeof props[0]; ++i) {
        Object o = props[i];
        o.x += rib.x;
        o.y += rib.y;
        if (game.city && city_check_story(game.city,&game.town,o,-1,0) != PLACE_OK) continue;
        if (day_check_facing(day,&game.town,o,-1,0) != PLACE_OK) continue;
        if (light_type(o.kind) >= 0) CHECK(day_build(day,&game.town,o));
        else {
            int slot = prize_count(day,-1);
            CHECK(prize_win(day,o.kind) && prize_place(day,&game.town,slot,o,0));
        }
        CHECK(story_layout_changed(&game,o.kind));
    }
}

static void stage(bool outer, int goal)
{
    start(outer);
    roads();
    decorate();
    checkpoint(goal);
    game.camera = (TownCamera){project(rib.x+1.5f,rib.y+1.5f),ZOOM_MAX};
    game.camera.center.y -= 24;
    game.over_world = true;
}

static Image picture(bool hud)
{
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(BLACK);
    draw_landscape(&game,&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    if (hud) menus(&game,&art,true);
    rlDrawRenderBatchActive();
    Image frame = LoadImageFromScreen();
    EndDrawing();
    CHECK(frame.width == VIEW_W && frame.height == VIEW_H && frame.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return frame;
}

static void save_image(const char *folder, const char *name, bool hud)
{
    char path[1024];
    snprintf(path,sizeof path,"%s/%s.png",folder,name);
    Image frame = picture(hud);
    CHECK(ExportImage(frame,path));
    UnloadImage(frame);
}

// Compare the CPU hits to the native rendered sheet, including outstretched
// arms. Ignore the filtered edge, where a texel can be only partly covered.
static void silhouettes(bool mirror)
{
    pose_haunts(&game,&art);
    Image sheet = LoadImageFromTexture(art.cast->haunt_sheet.texture);
    CHECK(sheet.data && sheet.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    const Color *pixels = sheet.data;
    const int width = sheet.width/3, height = sheet.height/3;
    for (int i = 0; i < H_GUESTS; ++i) {
        Haunt h = walker(i)->pose;
        h.left = mirror;
        Rectangle box = haunt_reach(&game,&h);
        const int x0 = (i%3)*width, y0 = sheet.height-1-(i/3)*height;
        int solid = 0, misses = 0, extra = 0;
        for (int y = 8; y < height-2; y += 17)
            for (int x = 8; x < width-2; x += 17) {
                const Color *p = pixels+(y0-y)*sheet.width+x0+x;
                if (p->a != p[-2].a || p->a != p[2].a ||
                    p->a != p[-2*sheet.width].a || p->a != p[2*sheet.width].a) continue;
                float u = (x+.5f)/width, v = (y+.5f)/height;
                Vector2 point = {box.x+box.width*(mirror ? 1-u : u),box.y+box.height*v};
                bool hit = haunt_hit(&game,&art,&h,point);
                solid += !!p->a;
                misses += p->a && !hit;
                extra += !p->a && hit;
            }
        CHECK(solid > 12 && misses <= 1+solid/20 && extra <= 1+solid/20);
    }
    UnloadImage(sheet);
}

// For this check alone, overlap two visitors, a resident and the restaurant.
// Check opaque and empty points inside the very same body rectangle.
static void picking(bool outer)
{
    stage(outer,H_GRAVE1);
    for (int i = 0; i < 30; ++i) tick();
    silhouettes(outer);
    int site = season_index(day,&game.town);
    Haunt *ghost = &walker(HAUNT_CASPER)->pose;
    Haunt *angler = &walker(H_ANGLER_GUEST)->pose;
    for (int i = 0; i < H_GUESTS; ++i) walker(i)->pose.opacity = 0;
    ghost->opacity = 1;
    ghost->moving = 0;
    ghost->left = outer;
    const int zooms[] = {ZOOM_MIN,ZOOM_HOME,ZOOM_MAX};
    for (int i = 0; i < 3; ++i) {
        game.camera.zoom = zooms[i];
        game.sky_ticks = i == 1 ? MIDDAY : NIGHT;
        ghost->x = rib.x+1;
        ghost->y = rib.y+1.5f;
        Rectangle box = haunt_box(&game,ghost);
        Vector2 solid = {0}, gap = {0};
        for (int row = 1; row < 9; ++row)
            for (int col = 1; col < 9; ++col) {
                Vector2 p = {box.x+box.width*col/10,box.y+box.height*row/10};
                if (pick_haunt(&game,&art,p) == HAUNT_CASPER) solid = p;
                else if (pick_object(&game,&art,p) == site) gap = p;
            }
        CHECK(solid.x && gap.x && haunt_hit(&game,&art,ghost,solid) && !haunt_hit(&game,&art,ghost,gap));
        CHECK(pick_haunt(&game,&art,gap) == -1 && pick_object(&game,&art,solid) == -1);
        ghost->opacity = 0;
        CHECK(pick_haunt(&game,&art,solid) == -1 && pick_object(&game,&art,solid) == site);
        ghost->opacity = 1;
        *angler = (Haunt){.kind=H_ANGLER_GUEST,.x=ghost->x,.y=ghost->y,.opacity=1};
        Vector2 overlap = {box.x+box.width*.5f,box.y+box.height*.52f};
        CHECK(haunt_hit(&game,&art,ghost,overlap) && haunt_hit(&game,&art,angler,overlap));
        CHECK(pick_haunt(&game,&art,overlap) == H_ANGLER_GUEST);
        angler->x -= .25f;
        angler->y -= .25f;
        CHECK(pick_haunt(&game,&art,overlap) == HAUNT_CASPER);
        angler->opacity = 0;
        Vector2 saved = game.walkers[SPONGEBOB].position;
        game.walkers[SPONGEBOB].position = (Vector2){ghost->x+.25f,ghost->y+.25f};
        game.pointer = overlap;
        CHECK(menus(&game,&art,false).type == ACT_RESIDENT);
        game.walkers[SPONGEBOB].position = (Vector2){ghost->x-.25f,ghost->y-.25f};
        Action action = menus(&game,&art,false);
        CHECK(action.type == ACT_HAUNT && action.value == HAUNT_CASPER);
        game.walkers[SPONGEBOB].position = saved;
        ghost->x -= .75f;
        ghost->y -= .75f;
        overlap.y -= 24*zoom_scale(game.camera.zoom);
        CHECK(haunt_hit(&game,&art,ghost,overlap) && pick_object(&game,&art,overlap) == site);
        CHECK(pick_haunt(&game,&art,overlap) < 0);
    }
}

static void meals(void)
{
    stage(false,H_KEBOBS);
    cook(true);
    CHECK(haunt_serve(&game,HAUNT_GOOBER));
    tick();
    CHECK(walker(HAUNT_GOOBER)->dish == KEBOB_DISH && !haunt_dish(&game,&art,index_of(HAUNT_GOOBER)).id);
    CHECK(!haunt_dish_box(&game,&art,index_of(HAUNT_GOOBER)).width);
    // On a late first order Jenkins still gets rye, even during the Kebob goal.
    day->halloween.first = 0;
    cook(false);
    CHECK(haunt_serve(&game,H_JENKINS_GUEST) && day->season.goal == H_KEBOBS && day->season.done == 1);
    CHECK(haunt_dish(&game,&art,index_of(H_JENKINS_GUEST)).id == art.ui[UI_RUSTY_ON_RYE].id);
    int paid = day->kitchen.coins;
    click((Vector2){640,650},ACT_HAUNT_PANEL);
    for (int i = 0; i < 70; ++i) tick();
    CHECK(game.panel == HAUNT_PANEL && !walker(H_JENKINS_GUEST)->dish && !walker(HAUNT_GOOBER)->dish);
    CHECK(day->kitchen.coins == paid);
    editor_action(&game,(Action){ACT_CLOSE,0});
    // A canceled/stale confirmation must not spend another patty even
    // when the same guest could legitimately accept a second order.
    checkpoint(H_SLASHER);
    day->kitchen.stock[BURGER] = 2;
    editor_action(&game,(Action){ACT_HAUNT_PANEL,-1});
    editor_action(&game,(Action){ACT_HAUNT_PANEL,H_SLASHER_GUEST});
    game.pointer = (Vector2){640,520};
    Action sale = menus(&game,&art,false);
    CHECK(sale.type == ACT_HAUNT_SERVE);
    editor_action(&game,sale);
    tick();
    editor_action(&game,sale);
    CHECK(day->season.done == 1 && day->kitchen.stock[BURGER] == 1 && day->kitchen.coins == paid+47);
    CHECK(walker(H_SLASHER_GUEST)->pose.ticks == 1);
    editor_action(&game,(Action){ACT_HAUNT_PANEL,-1});
    CHECK(season_date(day,20261101) == SEASON_SAME);
    editor_action(&game,sale);
    CHECK(day->kitchen.stock[BURGER] == 1 && day->kitchen.coins == paid+47 && !haunt_count(&game));
}

static void patty(void)
{
    int slot = job_slot(GRILL,0), xp = day->kitchen.xp;
    for (int i = 0; i < FOOD_COUNT; ++i)
        if (recipes[BURGER].needs[i]) day->kitchen.stock[i] = recipes[BURGER].needs[i];
    CHECK(day_start(day,slot,BURGER));
    day_advance(day,recipes[BURGER].seconds*SIM_HZ,false);
    CHECK(day_collect(day,slot) && day->kitchen.xp == xp+12 && day->kitchen.stock[BURGER] == 1);
}

// Two staged checkpoints, just before the fifth serving. The last plate
// is prepared through the real kitchen and sent via the same two clicks
// as in Story. The panel remains open for two seconds of walking.
static void handoff(bool rye, const char *folder, bool film, int *frame)
{
    int guest = rye ? HAUNT_CASPER : H_SLASHER_GUEST;
    stage(rye,rye ? H_ROUND : H_SLASHER);
    day->season.done = 4;
    if (rye) {
        day->halloween.served = 30;
        cook(false);
        game.sky_ticks = NIGHT;
        game.camera.center.y += 32;
    } else {
        patty();
        game.camera.center.x += 110;
        game.camera.center.y -= 42;
    }
    CHECK(halloween_valid(day) && day_valid(day));
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    const int sale = rye ? 420 : 390;
    for (int t = 1; t < sale+(rye ? 144 : 102); ++t) {
        tick();
        if (t < sale-120) continue;
        Haunt h = walker(guest)->pose;
        int elapsed = t-sale;
        if (elapsed >= -78 && elapsed <= -60) {
            Vector2 p = haunt_foot(&game,&h);
            p.y -= rye ? 74 : 112;
            game.pointer = p;
            if (elapsed == -60) {
                click(p,ACT_HAUNT);
                CHECK(game.panel == HAUNT_PANEL && game.haunt_guest == guest);
            }
        } else if (elapsed >= -19 && elapsed < 0) game.pointer = (Vector2){640,520};
        else game.pointer = (Vector2){-1,-1};
        if (!elapsed) {
            click((Vector2){640,520},ACT_HAUNT_SERVE);
            CHECK(game.panel == NO_PANEL && game.dirty && day->season.goal == (rye ? H_TENT : H_CLOCK));
            CHECK(day->kitchen.coins == coins+(rye ? 130 : 47) && day->kitchen.xp == xp+1);
            CHECK(!day->halloween.served && !day->halloween.rye && !day->kitchen.stock[BURGER]);
            CHECK(halloween_valid(day) && day_valid(day));
            game.pointer = (Vector2){-1,-1};
        }
        if (elapsed >= 0) {
            int index = index_of(guest);
            bool eating = elapsed < haunt_meal_ticks(guest,HAUNT_EATS);
            CHECK(haunt_at(&game,index).meal == (eating ? HAUNT_EATS : HAUNT_NO_MEAL));
            unsigned id = rye ? art.ui[UI_RUSTY_ON_RYE].id : art.food[BURGER].id;
            CHECK(id && haunt_dish(&game,&art,index).id == (eating ? id : 0));
            CHECK((haunt_dish_box(&game,&art,index).width > 0) == (elapsed < haunt_bite_tick(guest)));
        }
        if (!folder) continue;
        if (film) save_image(folder,TextFormat("%04d",(*frame)++),true);
        else if (elapsed == -63 || elapsed == -10 || elapsed == (rye ? 12 : 5))
            save_image(folder,TextFormat("%s-%s",rye ? "rye" : "patty",
                                        elapsed == -63 ? "pick" : elapsed == -10 ? "panel" : "handoff"),true);
    }
}

static void street(bool outer, const char *folder, bool film, int *frame)
{
    stage(outer,H_GRAVE1);
    game.camera.center.y += 6;
    game.sky_ticks = outer ? NIGHT : MIDDAY;
    int middle = outer ? 2130 : 1540;
    for (int t = 1; t < middle+60; ++t) {
        tick();
        if (t < middle-60) continue;
        game.camera.center.x = project(rib.x,rib.y).x + (outer ? 1 : -1)*40*cosf(PI*(t-middle+60)/119);
        if (film) save_image(folder,TextFormat("%04d",(*frame)++),false);
        else if (t == middle) save_image(folder,outer ? "night" : "day",false);
    }
    if (!film) {
        for (int z = ZOOM_MIN; z <= ZOOM_HOME; z += 2) {
            game.camera.zoom = z;
            save_image(folder,TextFormat("%s-zoom-%d",outer ? "night" : "day",z),false);
        }
    }
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    patrol(false);
    patrol(true);
    rounds(false);
    rounds(true);
    interruptions();
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"October guests");
    if (!IsWindowReady()) return 77;
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    const char *folder = argc == 3 ? argv[2] : NULL;
    bool film = folder && !strcmp(argv[1],"--clip");
    CHECK(argc == 1 || film || (folder && !strcmp(argv[1],"--pictures")));
    blocked(film ? NULL : folder);
    picking(false);
    picking(true);
    meals();
    int frame = 0;
    if (folder) street(false,folder,film,&frame);
    handoff(false,folder,film,&frame);
    handoff(true,folder,film,&frame);
    if (folder) street(true,folder,film,&frame);
    city_free(game.city);
    art_unload(&art);
    CloseWindow();
    return 0;
}
